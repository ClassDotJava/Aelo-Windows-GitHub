/** File operations here are called exclusively on the General worker queue. */
#include "llviewerprecompiledheaders.h"
#include "llaelobulkmeshqueue.h"
#include "llaurexacreatorpolicy.h"
#include "llsdjson.h"
#include "llfile.h"
#include "llmd5.h"
#include <filesystem>
#include <fstream>
#include <set>
namespace fs=std::filesystem;
namespace {
std::string utf8(const fs::path& p){const auto text=p.u8string();return std::string(text.begin(),text.end());}
fs::path fromUTF8(const std::string& value){
#if defined(__cpp_char8_t)
 return fs::path(std::u8string(value.begin(),value.end()));
#else
 return fs::u8path(value);
#endif
}
}
std::string AeloBulkMeshQueue::textureWarnings(const std::string& mesh,const std::vector<std::string>& textures){
 std::string warning;std::set<std::string> seen;int missing=0;
 for(const auto& name:textures){if(name.empty()||!seen.insert(name).second)continue;auto path=fromUTF8(name);if(path.is_relative())path=fromUTF8(mesh).parent_path()/path;std::error_code error;if(!fs::is_regular_file(path,error)||error){++missing;if(missing<=3){if(!warning.empty())warning+=", ";warning+=utf8(path.filename());}}}
 if(!missing)return "";
 return " Missing texture files ("+std::to_string(missing)+"): "+warning+". Put these images beside the model or relink materials in Review before uploading textures.";
}
LLSD AeloBulkMeshQueue::fileInfo(const std::string& value){
 LLSD out;out["file"]=value;std::error_code error;const fs::path path=fromUTF8(value);const auto stat=fs::symlink_status(path,error);
 if(error||!fs::is_regular_file(stat)||fs::is_symlink(stat)){out["error"]="Use a regular local file, not a link or missing path.";return out;}
 llstat info;if(LLFile::stat(value,&info)!=0){out["error"]="The file cannot be read.";return out;}
 out["bytes"]=F64(info.st_size);out["modified"]=F64(info.st_mtime);out["name"]=utf8(path.filename());
 std::string extension=utf8(path.extension());LLStringUtil::toLower(extension);
 if(extension!=".dae")out["error"]="Export Collada (.dae). Other formats cannot use the grid mesh uploader.";
 else if(info.st_size<=0||info.st_size>64LL*1024*1024)out["error"]="Use a non-empty mesh file no larger than 64 MB.";
 if(!out.has("error")){std::ifstream stream(fromUTF8(value),std::ios::binary);if(!stream){out["error"]="The file cannot be opened for validation.";return out;}LLMD5 checksum(stream);char hash[33];checksum.hex_digest(hash);out["hash"]=std::string(hash);if(stream.bad())out["error"]="The file could not be fully read. Copy it to a readable local folder.";}
 return out;
}
LLSD AeloBulkMeshQueue::scan(const std::vector<std::string>& paths){
 LLSD result=LLSD::emptyArray();std::set<std::string> seen;int visited=0;S64 total=0;
 auto add=[&](const fs::path& p){if(result.size()>=50)return;const auto file=utf8(p);if(!seen.insert(file).second)return;auto info=fileInfo(file);if(!info.has("error")){total+=S64(info["bytes"].asReal());if(total>256LL*1024*1024)info["error"]="The combined batch exceeds 256 MB. Choose fewer files.";}result.append(info);};
 for(const auto& input:paths){
  if(result.size()>=50)break;std::error_code ec;const fs::path p=fromUTF8(input);if(input.size()>4096||!p.is_absolute()||input.rfind("\\\\",0)==0){LLSD row;row["file"]=input;row["error"]="Choose a file on a local disk.";result.append(row);continue;}
  if(fs::is_directory(fs::symlink_status(p,ec))){
   for(fs::recursive_directory_iterator i(p,fs::directory_options::skip_permission_denied,ec),end;i!=end&&!ec&&result.size()<50&&visited<2000;i.increment(ec)){
    ++visited;if(i.depth()>3){i.disable_recursion_pending();continue;}if(i->is_symlink(ec)){i.disable_recursion_pending();continue;}if(!i->is_regular_file(ec))continue;auto ext=utf8(i->path().extension());LLStringUtil::toLower(ext);if(ext==".dae")add(i->path());
   }
  }else add(p);
 }return result;
}
bool AeloBulkMeshQueue::report(const std::string& file,const LLSD& rows){
 std::ofstream stream(fromUTF8(file),std::ios::binary|std::ios::trunc);if(!stream)return false;
 const auto text=boost::json::serialize(LlsdToJson(rows));stream.write(text.data(),std::streamsize(text.size()));stream.close();return !stream.fail();
}
std::string AeloBulkMeshQueue::name(const std::string& pattern,const std::string& stem,int index){const auto value=AurexaCreatorPolicy::rename(pattern,stem,index);return AurexaCreatorPolicy::validName(value)?value:"Mesh "+std::to_string(index);}
F32 AeloBulkMeshQueue::stage(AeloBulkMeshPolicy::State state){using S=AeloBulkMeshPolicy::State;switch(state){case S::Preparing:return .25f;case S::Ready:return .5f;case S::Uploading:return .75f;case S::Done:return 1.f;case S::Failed:case S::Uncertain:case S::Cancelled:return 0.f;default:return 0.f;}}
