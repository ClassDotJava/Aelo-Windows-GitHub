/** Local Spotify metadata only. No account tokens, network or broadcasting.
 * SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaelonowplaying.h"
#include "llviewercontrol.h"
#include "lltextbox.h"
#include "llframetimer.h"
#include <future>
#include <chrono>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <sstream>
#if LL_DARWIN
#include <spawn.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/wait.h>
#include <signal.h>
#include <thread>
extern char** environ;
#endif
#if LL_WINDOWS && __has_include(<winrt/Windows.Media.Control.h>)
#define AELO_MEDIA_WINRT 1
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Media.Control.h>
#endif
namespace {
struct Track {std::string title,artist,status="Open Spotify desktop and play a song.";};
std::future<Track> pending;
Track current;
F64 nextPoll=0.;
std::string clean(std::string text){
 for(auto& c:text)if(static_cast<unsigned char>(c)<32 || c==127)c=' ';
 // UI already clips/ellipsizes; cap metadata without cutting a UTF-8 sequence.
 if(text.size()>1024){size_t end=1024;while(end>0 && (static_cast<unsigned char>(text[end])&0xc0)==0x80)--end;text.resize(end);}
 return text;
}
Track readSpotify(){
 Track result;
#if defined(AELO_MEDIA_WINRT)
 bool apartment=false;
 try {
  winrt::init_apartment(winrt::apartment_type::multi_threaded);apartment=true;
  { // Release WinRT objects before uninitializing their apartment.
   using namespace winrt::Windows::Media::Control;
   using winrt::Windows::Foundation::AsyncStatus;
   auto request=GlobalSystemMediaTransportControlsSessionManager::RequestAsync();
   if(request.wait_for(std::chrono::seconds(2))!=AsyncStatus::Completed){request.Cancel();result.status="Windows media service timed out. Retrying shortly.";}
   else {
    auto manager=request.GetResults();
    for(const auto& session:manager.GetSessions()) {
     std::string app=winrt::to_string(session.SourceAppUserModelId());
     std::transform(app.begin(),app.end(),app.begin(),[](unsigned char c){return static_cast<char>(std::tolower(c));});
     if(app.find("spotify")==std::string::npos)continue;
     auto metadata=session.TryGetMediaPropertiesAsync();
     if(metadata.wait_for(std::chrono::seconds(2))!=AsyncStatus::Completed){metadata.Cancel();result.status="Spotify metadata timed out. Retrying shortly.";break;}
     auto info=metadata.GetResults();
     result.title=clean(winrt::to_string(info.Title()));result.artist=clean(winrt::to_string(info.Artist()));
     auto playback=session.GetPlaybackInfo();
     result.status=playback && playback.PlaybackStatus()==GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing?"Playing on Spotify":"Paused on Spotify";
     if(result.title.empty())result.status="Spotify has not published song details yet.";
     break;
    }
   }
  }
 } catch(...) {result=Track();result.status="Cannot read Spotify. Check Windows media access and try again.";}
 if(apartment)winrt::uninit_apartment();
#elif LL_DARWIN
 // Constant AppleScript; no song text or user input is interpolated into a command.
 // Check running before sending Apple events so opening this window never launches Spotify.
 const char* script="with timeout of 2 seconds\nif application \"Spotify\" is running then\ntell application \"Spotify\"\nreturn (player state as text) & linefeed & (name of current track as text) & linefeed & (artist of current track as text)\nend tell\nend if\nend timeout";
 int fd[2];
 if(pipe(fd)==0){
  posix_spawn_file_actions_t actions;posix_spawn_file_actions_init(&actions);
  posix_spawn_file_actions_adddup2(&actions,fd[1],STDOUT_FILENO);
  posix_spawn_file_actions_addopen(&actions,STDERR_FILENO,"/dev/null",O_WRONLY,0);
  posix_spawn_file_actions_addclose(&actions,fd[0]);posix_spawn_file_actions_addclose(&actions,fd[1]);
  char* args[]={const_cast<char*>("/usr/bin/osascript"),const_cast<char*>("-e"),const_cast<char*>(script),nullptr};
  pid_t child=0;const int launched=posix_spawn(&child,args[0],&actions,nullptr,args,environ);
  posix_spawn_file_actions_destroy(&actions);close(fd[1]);
  if(launched==0){
   fcntl(fd[0],F_SETFL,O_NONBLOCK);std::string output;int code=0;bool finished=false;
   const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(4);
   auto readPipe=[&](){char buffer[512];ssize_t n;while((n=read(fd[0],buffer,sizeof(buffer)))>0)if(output.size()<8192)output.append(buffer,static_cast<size_t>(n));};
   while(std::chrono::steady_clock::now()<deadline){readPipe();if(waitpid(child,&code,WNOHANG)==child){finished=true;break;}std::this_thread::sleep_for(std::chrono::milliseconds(25));}
   if(!finished){kill(child,SIGKILL);waitpid(child,&code,0);}readPipe();
   if(finished && WIFEXITED(code) && WEXITSTATUS(code)==0 && !output.empty()){
    std::istringstream lines(output);std::string state;std::getline(lines,state);std::getline(lines,result.title);std::getline(lines,result.artist);
    result.title=clean(result.title);result.artist=clean(result.artist);result.status=state=="playing"?"Playing on Spotify":"Paused on Spotify";
   }else if(!finished || !WIFEXITED(code) || WEXITSTATUS(code)!=0) result.status="Allow Aelo for Spotify in macOS Privacy > Automation. Reads stop when disabled.";
  }
  close(fd[0]);
 }

#else
 result.status="Spotify desktop metadata is available on Windows 10/11 and macOS. This build lacks the required platform API.";
#endif
 return result;
}
}
void AeloMusic::update(){
 const bool enabled=gSavedSettings.getBOOL("AeloSpotifyNowPlaying");
 if(pending.valid() && pending.wait_for(std::chrono::seconds(0))==std::future_status::ready){auto result=pending.get();if(enabled)current=result;}
 if(!enabled){current=Track();return;}
 if(!pending.valid() && LLFrameTimer::getElapsedSeconds()>=nextPoll){nextPoll=LLFrameTimer::getElapsedSeconds()+3.;pending=std::async(std::launch::async,readSpotify);}
}
LLSD AeloMusic::metadata(){
 LLSD data=LLSD::emptyMap();if(!gSavedSettings.getBOOL("AeloSpotifyNowPlaying") || current.status!="Playing on Spotify")return data;
 auto bounded=[](const std::string& value){auto text=utf8str_to_wstring(value);if(text.size()>160)text.resize(160);return wstring_to_utf8str(text);};
 data["title"]=bounded(current.title);data["artist"]=bounded(current.artist);return data;
}
void LLFloaterAeloNowPlaying::draw(){
 AeloMusic::update();const bool enabled=gSavedSettings.getBOOL("AeloSpotifyNowPlaying");
 getChild<LLTextBox>("song")->setText(enabled?current.title:std::string("Your music, here."));
 getChild<LLTextBox>("artist")->setText(enabled?current.artist:std::string());
 getChild<LLTextBox>("status")->setText(enabled?current.status:std::string("Off. Enable below to read Spotify desktop."));
 LLFloater::draw();
}
