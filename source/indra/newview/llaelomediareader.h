/** Reads what a music app on this computer is playing, from the operating
 * system: Windows' media controls, or the Spotify and Music apps on a Mac.
 * No account, no sign-in, no network. Only the music apps named in
 * llaeloactivityrules.h are read. Nothing of the viewer is used here, so the
 * reader is tried as it is. Each reading waits on the system: read on a
 * thread of its own.
 * SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include "llaeloactivityrules.h"
#include <chrono>
#include <cstdlib>
#include <string>

#if defined(_WIN32) && __has_include(<winrt/Windows.Media.Control.h>)
#define AELO_MEDIA_WINRT 1
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Media.h>
#include <winrt/Windows.Media.Control.h>
#elif defined(__APPLE__)
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <sstream>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>
extern char** environ;
#endif

namespace AeloMediaReader
{
struct Reading
{
    AeloActivity::Song song;
    std::string note;   // one plain line for the window
    bool answered = false;
};

#if defined(AELO_MEDIA_WINRT)
inline constexpr bool kAvailable = true;
class Reader
{
public:
    Reader()
    {
        try { winrt::init_apartment(winrt::apartment_type::multi_threaded); }
        catch (...) {}
    }
    Reading read()
    {
        Reading result;
        try
        {
            using namespace winrt::Windows::Media::Control;
            using winrt::Windows::Foundation::AsyncStatus;
            if (!mManager)
            {
                auto request = GlobalSystemMediaTransportControlsSessionManager::RequestAsync();
                if (request.wait_for(std::chrono::seconds(3)) != AsyncStatus::Completed)
                {
                    request.Cancel();
                    result.note = "Windows did not answer. Trying again.";
                    return result;
                }
                mManager = request.GetResults();
            }
            GlobalSystemMediaTransportControlsSession best{nullptr};
            int bestRank = -1;
            bool bestPlaying = false;
            for (const auto& session : mManager.GetSessions())
            {
                bool playing = false, video = false;
                if (const auto info = session.GetPlaybackInfo())
                {
                    playing = info.PlaybackStatus() == GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing;
                    const auto kind = info.PlaybackType();
                    video = kind && kind.Value() == winrt::Windows::Media::MediaPlaybackType::Video;
                }
                const int rank = AeloActivity::musicRank(winrt::to_string(session.SourceAppUserModelId()), video);
                if (!AeloActivity::betterSession(playing, rank, bestPlaying, bestRank)) continue;
                best = session;
                bestRank = rank;
                bestPlaying = playing;
            }
            result.answered = true;
            if (!best)
            {
                result.note = "Play a song in Spotify or another music app.";
                return result;
            }
            auto asked = best.TryGetMediaPropertiesAsync();
            if (asked.wait_for(std::chrono::seconds(3)) != AsyncStatus::Completed)
            {
                asked.Cancel();
                result.note = "The music app did not answer. Trying again.";
                return result;
            }
            const auto media = asked.GetResults();
            auto& song = result.song;
            song.app = std::string(AeloActivity::musicName(bestRank));
            song.playing = bestPlaying;
            song.title = AeloActivity::tidy(winrt::to_string(media.Title()));
            song.artist = AeloActivity::tidy(winrt::to_string(media.Artist()));
            song.album = AeloActivity::tidy(winrt::to_string(media.AlbumTitle()));
            if (const auto timeline = best.GetTimelineProperties())
            {
                using std::chrono::duration_cast;
                using std::chrono::milliseconds;
                const long long length = duration_cast<milliseconds>(timeline.EndTime() - timeline.StartTime()).count();
                long long position = duration_cast<milliseconds>(timeline.Position() - timeline.StartTime()).count();
                if (bestPlaying) position += duration_cast<milliseconds>(winrt::clock::now() - timeline.LastUpdatedTime()).count();
                if (length > 0 && length <= 86400000)
                {
                    song.length = length;
                    song.position = position < 0 ? 0 : position > length ? length : position;
                }
            }
            result.note = song.title.empty() ? song.app + " has not said what is playing yet." :
                          (bestPlaying ? "Playing on " : "Paused on ") + song.app;
        }
        catch (...)
        {
            mManager = nullptr;
            result = Reading();
            result.note = "Windows could not read the music app. Trying again.";
        }
        return result;
    }

private:
    winrt::Windows::Media::Control::GlobalSystemMediaTransportControlsSessionManager mManager{nullptr};
};

#elif defined(__APPLE__)
inline constexpr bool kAvailable = true;
class Reader
{
public:
    Reading read()
    {
        // The scripts are fixed: no song text and nothing typed is put in a
        // command. Each asks first whether the app is running, so reading
        // never starts Spotify or Music.
        static const char* const spotify =
            "with timeout of 2 seconds\nif application \"Spotify\" is running then\ntell application \"Spotify\"\n"
            "return (player state as text) & linefeed & (name of current track as text) & linefeed & "
            "(artist of current track as text) & linefeed & (album of current track as text) & linefeed & "
            "(duration of current track as text) & linefeed & (player position as text) & linefeed & "
            "(spotify url of current track as text) & linefeed & (artwork url of current track as text)\n"
            "end tell\nend if\nend timeout";
        static const char* const music =
            "with timeout of 2 seconds\nif application \"Music\" is running then\ntell application \"Music\"\n"
            "return (player state as text) & linefeed & (name of current track as text) & linefeed & "
            "(artist of current track as text) & linefeed & (album of current track as text) & linefeed & "
            "(duration of current track as text) & linefeed & (player position as text)\n"
            "end tell\nend if\nend timeout";
        Reading result;
        result.answered = true;
        result.note = "Play a song in Spotify or Music.";
        bool refused = false;
        Reading paused;
        for (const bool first : {true, false})
        {
            std::string output;
            const int ran = run(first ? spotify : music, output);
            if (ran < 0) { refused = refused || first; continue; }
            if (output.empty()) continue; // not running
            std::istringstream lines(output);
            std::string state, length, position, link, cover;
            Reading found;
            found.answered = true;
            auto& song = found.song;
            std::getline(lines, state);
            std::getline(lines, song.title);
            std::getline(lines, song.artist);
            std::getline(lines, song.album);
            std::getline(lines, length);
            std::getline(lines, position);
            std::getline(lines, link);
            std::getline(lines, cover);
            song.app = first ? "Spotify" : "Apple Music";
            song.playing = state == "playing";
            song.title = AeloActivity::tidy(song.title);
            song.artist = AeloActivity::tidy(song.artist);
            song.album = AeloActivity::tidy(song.album);
            // Spotify gives a length in milliseconds and Music in seconds; both a place in seconds.
            const double total = number(length) * (first ? 1. : 1000.), at = number(position) * 1000.;
            if (total > 0. && total <= 86400000.)
            {
                song.length = static_cast<long long>(total);
                song.position = at < 0. ? 0 : at > total ? song.length : static_cast<long long>(at);
            }
            constexpr std::string_view track = "spotify:track:";
            if (first && link.compare(0, track.size(), track) == 0) song.link = link.substr(track.size());
            if (first) song.cover = cover;
            if (song.title.empty()) continue;
            found.note = (song.playing ? "Playing on " : "Paused on ") + song.app;
            if (song.playing) return found;
            if (paused.song.title.empty()) paused = found;
        }
        if (!paused.song.title.empty()) return paused;
        if (refused) result.note = "Allow Aelo to read Spotify in System Settings, Privacy & Security, Automation.";
        return result;
    }

private:
    static double number(std::string text)
    {
        for (auto& c : text)
            if (c == ',') c = '.'; // some languages write 12,5
        return std::atof(text.c_str());
    }
    // 0 when the script ran, -1 when it could not or was refused.
    static int run(const char* script, std::string& output)
    {
        int fd[2];
        if (pipe(fd) != 0) return -1;
        posix_spawn_file_actions_t actions;
        posix_spawn_file_actions_init(&actions);
        posix_spawn_file_actions_adddup2(&actions, fd[1], STDOUT_FILENO);
        posix_spawn_file_actions_addopen(&actions, STDERR_FILENO, "/dev/null", O_WRONLY, 0);
        posix_spawn_file_actions_addclose(&actions, fd[0]);
        posix_spawn_file_actions_addclose(&actions, fd[1]);
        char* args[] = {const_cast<char*>("/usr/bin/osascript"), const_cast<char*>("-e"), const_cast<char*>(script), nullptr};
        pid_t child = 0;
        const int launched = posix_spawn(&child, args[0], &actions, nullptr, args, environ);
        posix_spawn_file_actions_destroy(&actions);
        close(fd[1]);
        if (launched != 0)
        {
            close(fd[0]);
            return -1;
        }
        fcntl(fd[0], F_SETFL, O_NONBLOCK);
        int code = 0;
        bool finished = false;
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(4);
        const auto drain = [&]
        {
            char buffer[512];
            ssize_t count = 0;
            while ((count = ::read(fd[0], buffer, sizeof(buffer))) > 0)
                if (output.size() < 8192) output.append(buffer, static_cast<size_t>(count));
        };
        while (std::chrono::steady_clock::now() < deadline)
        {
            drain();
            if (waitpid(child, &code, WNOHANG) == child)
            {
                finished = true;
                break;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(25));
        }
        if (!finished)
        {
            kill(child, SIGKILL);
            waitpid(child, &code, 0);
        }
        drain();
        close(fd[0]);
        while (!output.empty() && (output.back() == '\n' || output.back() == '\r')) output.pop_back();
        return finished && WIFEXITED(code) && WEXITSTATUS(code) == 0 ? 0 : -1;
    }
};

#else
inline constexpr bool kAvailable = false;
class Reader
{
public:
    Reading read()
    {
        Reading result;
        result.note = "Reading a music app works on Windows 10 or 11 and on macOS.";
        return result;
    }
};
#endif
}
