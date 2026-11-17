/** Local mesh exchange. SPDX-License-Identifier: LGPL-2.1-only */
#ifndef LL_AUREXA_LIVE_PROTOCOL_H
#define LL_AUREXA_LIVE_PROTOCOL_H
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <istream>
#include <string>
#include <vector>
#include <utility>
namespace AurexaLiveProtocol {
constexpr std::uint32_t MAX_VERTICES=600000,MAX_BATCHES=256,MAX_TEXTURES=8;
constexpr std::size_t MAX_BYTES=32*1024*1024;
struct Vertex {std::array<float,3> position,normal;std::array<float,2> uv;};
struct Batch {std::array<float,4> color;std::uint32_t texture;std::vector<Vertex> vertices;};
struct Mesh {std::string revision;std::uint32_t textures=0,vertices=0;std::vector<Batch> batches;};
inline bool u32(std::istream& in,std::uint32_t& v){unsigned char b[4];if(!in.read(reinterpret_cast<char*>(b),4))return false;v=std::uint32_t(b[0])|(std::uint32_t(b[1])<<8)|(std::uint32_t(b[2])<<16)|(std::uint32_t(b[3])<<24);return true;}
inline bool scalar(std::istream& in,float& v,float bound){std::uint32_t bits;if(!u32(in,bits))return false;static_assert(sizeof(float)==4,"32-bit float required");std::memcpy(&v,&bits,4);return std::isfinite(v)&&std::abs(v)<=bound;}
inline bool revision(std::istream& in,std::string& out){char magic[8],id[32];if(!in.read(magic,8)||std::memcmp(magic,"AURXLP01",8)!=0||!in.read(id,32))return false;out.assign(id,32);for(char c:out)if(!((c>='0'&&c<='9')||(c>='a'&&c<='f')))return false;return true;}
inline bool read(std::istream& in,Mesh& out,std::string& error){
 Mesh m;std::uint32_t count=0;error="Invalid or unsupported preview file.";
 if(!revision(in,m.revision)||!u32(in,count)||!u32(in,m.textures)||count>MAX_BATCHES||m.textures>MAX_TEXTURES||(!count&&m.textures))return false;
 for(std::uint32_t i=0;i<count;++i){Batch b;std::uint32_t size=0;
  for(float& c:b.color)if(!scalar(in,c,1.f)||c<0.f)return false;
  if(!u32(in,b.texture)||(b.texture!=0xffffffffu&&b.texture>=m.textures)||!u32(in,size)||!size||size>60000||size%3||size>MAX_VERTICES-m.vertices)return false;
  m.vertices+=size;b.vertices.resize(size);
  for(auto& v:b.vertices){
   for(float& c:v.position)if(!scalar(in,c,256.f))return false;
   float norm=0.f;for(float& c:v.normal){if(!scalar(in,c,1.01f))return false;norm+=c*c;}
   if(norm<.5f||norm>1.5f)return false;
   for(float& c:v.uv)if(!scalar(in,c,100000.f))return false;
  }m.batches.push_back(std::move(b));
 }
 if(in.peek()!=std::char_traits<char>::eof())return false;
 out=std::move(m);error.clear();return true;
}
}
#endif
