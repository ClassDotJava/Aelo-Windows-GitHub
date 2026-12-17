/** Blender local preview. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaurexalivepreview.h"
#include "llaurexaliveprotocol.h"
#include "llaurexapose.h"
#include "llagent.h"
#include "llvoavatarself.h"
#include "llcheckboxctrl.h"
#include "llbutton.h"
#include "llcallbacklist.h"
#include "lllineeditor.h"
#include "llspinctrl.h"
#include "lltextbox.h"
#include "llfilepicker.h"
#include "llfile.h"
#include "llimage.h"
#include "llviewercontrol.h"
#include "llviewertexturelist.h"
#include "llviewershadermgr.h"
#include "llweb.h"
#include "llvertexbuffer.h"
#include "llrender.h"
#include "llsdserialize.h"
#include "pipeline.h"
#include "workqueue.h"
#include <ctime>
#include <filesystem>
extern bool gCubeSnapshot;
namespace {
struct Face {LLPointer<LLVertexBuffer> buffer;LLPointer<LLViewerTexture> texture;LLColor4 color;};
struct Scene {std::vector<Face> faces;std::vector<LLPointer<LLViewerTexture>> textures;LLVector3d anchor;LLVector3 offset;F32 scale=1.f,yaw=0.f;bool follow=false;};
Scene& scene(){static Scene value;return value;}
std::filesystem::path fromUTF8(const std::string& value)
{
#if defined(__cpp_char8_t)
 return std::filesystem::path(std::u8string(value.begin(),value.end()));
#else
 return std::filesystem::u8path(value);
#endif
}
LLPointer<LLImageRaw> readTexture(const std::filesystem::path& path){
 llstat stat;
 if(LLFile::stat(path,&stat)!=0||stat.st_size<33||stat.st_size>8*1024*1024)return nullptr;
 const auto filename=path.u8string();
 LLPointer<LLImageFormatted> image=LLImageFormatted::createFromExtension("png");
 if(!image||!image->load(std::string(filename.begin(),filename.end()))||image->getWidth()<=0||image->getHeight()<=0||image->getWidth()>1024||image->getHeight()>1024)return nullptr;
 LLPointer<LLImageRaw> raw=new LLImageRaw;if(!image->decode(raw,0.f))return nullptr;
 raw->biasedScaleToPowerOfTwo(1024);return raw;
}

struct MeshFrame
{
 AurexaLiveProtocol::Mesh mesh;
 // A null image means the currently displayed texture at this index is unchanged.
 std::vector<LLPointer<LLImageRaw>> images;
 std::string status;
};

MeshFrame readMesh(const std::string& path,const std::string& previous,U32 previousTextures)
{
 MeshFrame frame;
 try
 {
  llstat stat;
  if(LLFile::stat(path,&stat)!=0){frame.status="Waiting for Blender to send preview.aurx…";return frame;}
  if(stat.st_size<48||static_cast<U64>(stat.st_size)>AurexaLiveProtocol::MAX_BYTES)
  {
   frame.status="Preview exceeds 32 MB or is incomplete. Previous mesh retained.";
   return frame;
  }
  {
   llifstream in(path,std::ios::binary);
   std::string revision;
   if(!AurexaLiveProtocol::revision(in,revision)){frame.status="Invalid preview header. Previous mesh retained.";return frame;}
   if(revision==previous)return frame;
   in.seekg(0);
   if(!AurexaLiveProtocol::read(in,frame.mesh,frame.status))
   {
    frame.status+=" Previous mesh retained.";
    return frame;
   }
  }
  const auto folder=fromUTF8(path).parent_path();
  for(U32 i=0;i<frame.mesh.textures;++i)
  {
   const auto suffix="_"+std::to_string(i)+".png";
   const auto file=folder/("tex_"+frame.mesh.revision+suffix);
   std::error_code ec;
   if(i<previousTextures && std::filesystem::equivalent(file,folder/("tex_"+previous+suffix),ec))
   {
    frame.images.emplace_back();
    continue;
   }
   auto image=readTexture(file);
   if(image.isNull()){frame.status="Waiting for valid PNG textures (up to 1024 px). Previous mesh retained.";return frame;}
   frame.images.push_back(std::move(image));
  }
 }
 catch(const std::exception&)
 {
  frame.status="Could not load the new Blender preview. Previous mesh retained.";
 }
 return frame;
}

bool displayMesh(const MeshFrame& frame)
{
 auto& current=scene();
 std::vector<LLPointer<LLViewerTexture>> textures;
 for(size_t i=0;i<frame.images.size();++i)
 {
  const auto& image=frame.images[i];
  LLPointer<LLViewerTexture> texture;
  if(image.notNull())texture=LLViewerTextureManager::getLocalTexture(image.get(),true);
  else texture=current.textures[i];
  if(texture.isNull())return false;
  textures.push_back(std::move(texture));
 }
 std::vector<Face> faces;
 for(const auto& batch:frame.mesh.batches)
 {
  Face face;
  face.color=LLColor4(batch.color.data());face.color.mV[3]=1.f;
  if(batch.texture!=0xffffffffu)face.texture=textures[batch.texture];
  face.buffer=new LLVertexBuffer(LLVertexBuffer::MAP_VERTEX|LLVertexBuffer::MAP_NORMAL|LLVertexBuffer::MAP_TEXCOORD0);
  const U32 count=static_cast<U32>(batch.vertices.size());
  if(!face.buffer->allocateBuffer(count,0))return false;
  LLStrider<LLVector3> pos,norm;
  LLStrider<LLVector2> uv;
  if(!face.buffer->getVertexStrider(pos)||!face.buffer->getNormalStrider(norm)||!face.buffer->getTexCoord0Strider(uv))return false;
  for(U32 i=0;i<count;++i)
  {
   pos[i]=LLVector3(batch.vertices[i].position.data());
   norm[i]=LLVector3(batch.vertices[i].normal.data());
   uv[i]=LLVector2(batch.vertices[i].uv.data());
  }
  face.buffer->unmapBuffer();
  faces.push_back(std::move(face));
 }
 current.faces.swap(faces);
 current.textures.swap(textures);
 return true;
}
}
void AurexaLivePreview::render(){
 auto& s=scene();
 if(s.faces.empty()||!gAgent.getRegion()||LLPipeline::sRenderingHUDs||LLPipeline::sReflectionRender||LLPipeline::sShadowRender||gCubeSnapshot)return;
 LLVector3 origin;F32 yaw=s.yaw;
 if(s.follow&&isAgentAvatarValid())
 {
  // Follow me: the preview stands at your feet and turns with you, drawn from the
  // avatar's smoothed render position so it never lags or jitters behind you.
  LLVector3 at=LLVector3::x_axis*gAgentAvatarp->getRenderRotation();at.mV[VZ]=0.f;
  const F32 heading=at.lengthSquared()>1e-6f?atan2f(at.mV[VY],at.mV[VX]):0.f;
  origin=gAgentAvatarp->getRenderPosition()-LLVector3(0.f,0.f,gAgentAvatarp->getPelvisToFoot())+s.offset*LLQuaternion(heading,LLVector3::z_axis);
  yaw+=heading*RAD_TO_DEG;
 }
 else origin=gAgent.getPosAgentFromGlobal(s.anchor)+s.offset;
 LLGLDepthTest depth(GL_TRUE,GL_TRUE);LLGLDisable cull(GL_CULL_FACE);LLGLDisable blend(GL_BLEND);
 gGL.flush();gObjectPreviewProgram.bind();gPipeline.enableLightsPreview();
 gGL.matrixMode(LLRender::MM_MODELVIEW);gGL.pushMatrix();
 gGL.translatef(origin.mV[0],origin.mV[1],origin.mV[2]);gGL.rotatef(yaw,0.f,0.f,1.f);gGL.scalef(s.scale,s.scale,s.scale);
 gGL.matrixMode(LLRender::MM_TEXTURE);gGL.pushMatrix();gGL.loadIdentity();gGL.matrixMode(LLRender::MM_MODELVIEW);
 // Opaque studio-lit preview; not SL PBR material equivalence.
 for(auto& face:s.faces){
  gGL.getTexUnit(0)->bind(face.texture.notNull()?face.texture.get():LLViewerFetchedTexture::sWhiteImagep.get());
  gGL.getTexUnit(0)->setTextureAddressMode(LLTexUnit::TAM_WRAP);
  gGL.diffuseColor4fv(face.color.mV);face.buffer->setBuffer();face.buffer->drawArrays(LLRender::TRIANGLES,0,face.buffer->getNumVerts());
 }
 LLVertexBuffer::unbind();gGL.matrixMode(LLRender::MM_TEXTURE);gGL.popMatrix();gGL.matrixMode(LLRender::MM_MODELVIEW);gGL.popMatrix();
 gObjectPreviewProgram.unbind();gPipeline.setupHWLights();
}
LLFloaterAurexaLivePreview::~LLFloaterAurexaLivePreview(){clear();}
void LLFloaterAurexaLivePreview::clear()
{
 gIdleCallbacks.deleteFunction(idle,this);
 ++mReadGeneration;
 mReading=false;
 if(mOwnPose&&mPoseGeneration==AurexaPose::session().generation&&AurexaPose::session().target==gAgent.getID())AurexaPose::stop();
 mOwnPose=mAnimation=mConnected=mPaused=false;
 scene().faces.clear();
 scene().textures.clear();
 mRevision.clear();
 mStatus="Preview cleared. Choose Connect to receive again.";
 acknowledge();
 mPath.clear();
}
void LLFloaterAurexaLivePreview::onClose(bool){clear();}
void LLFloaterAurexaLivePreview::place(){scene().anchor=gAgent.getPositionGlobal()+LLVector3d(gAgent.getAtAxis()*2.f);}
void LLFloaterAurexaLivePreview::connect(){
 const std::string path=getChild<LLLineEditor>("path")->getText();
 const auto file=fromUTF8(path).filename();if(file!="preview.aurx"&&file!="animation.xml"){mStatus="Choose preview.aurx for meshes or animation.xml for bones.";return;}
 if(!gAgent.getRegion()){mStatus="Log into a region before connecting.";return;}
 if(mConnected&&path!=mPath)clear();
 if(mOwnPose)clear();
 mAnimation=file=="animation.xml";
 if(mAnimation){if(AurexaPose::session().target.notNull()){mStatus="End your current Pose Studio session before live animation.";mAnimation=false;return;}if(!AurexaPose::start(gAgent.getID())){mStatus="Wait for your avatar to finish loading.";mAnimation=false;return;}mOwnPose=true;mPoseGeneration=AurexaPose::session().generation;mLastAnimation=LLFrameTimer::getTotalSeconds();}
 ++mReadGeneration;
 mReading=false;
 if(!mConnected){place();gIdleCallbacks.addFunction(idle,this);}
 mPath=path;mConnected=true;mPaused=false;mRevision.clear();
 mStatus=mAnimation?"Waiting for Blender's animation stream…":"Waiting for Blender's mesh preview…";
 gSavedSettings.setString("AurexaLivePreviewFile",path);
 const std::string settings=gSavedSettings.getString("ClientSettingsFile");if(!settings.empty())gSavedSettings.saveToFile(settings,true);
 acknowledge();poll();
}
void LLFloaterAurexaLivePreview::acknowledge(){
 if(mPath.empty())return;
 mHeartbeat.reset();
 LLSD status;status["state"]=mConnected?(mPaused?"Paused":"Connected"):"Disconnected";status["message"]=mStatus;status["revision"]=mRevision;status["time"]=static_cast<F64>(std::time(nullptr));
 const auto file=fromUTF8(mPath).parent_path()/"viewer_status.xml";
 auto temp=file;
 temp+="."+LLUUID::generateNewID().asString()+".tmp";
 llofstream out(temp,std::ios::binary|std::ios::trunc);
 if(!out)return;
 LLSDSerialize::toPrettyXML(status,out);
 out.close();
 std::error_code ec;
 if(out)std::filesystem::rename(temp,file,ec);
 if(!out||ec)std::filesystem::remove(temp,ec);
}
void LLFloaterAurexaLivePreview::idle(void* data)
{
 auto& self=*static_cast<LLFloaterAurexaLivePreview*>(data);
 if(self.mPoll.getElapsedTimeF32()>=(self.mAnimation?.08f:.1f))self.poll();
}
void LLFloaterAurexaLivePreview::poll(){
 mPoll.reset();if(!mConnected)return;
 if(!gAgent.getRegion()){clear();return;}
 if(mHeartbeat.getElapsedTimeF32()>=2.f)acknowledge();
 if(mPaused){mLastAnimation=LLFrameTimer::getTotalSeconds();return;}
 if(mAnimation){
  if(!mOwnPose||mPoseGeneration!=AurexaPose::session().generation||AurexaPose::session().target!=gAgent.getID()){clear();mStatus="Pose session ended. Reconnect to resume live animation.";return;}
  const F64 now=LLFrameTimer::getTotalSeconds();llstat st;
  if(now-mLastAnimation>10.){clear();mStatus="Animation stream timed out. Normal avatar animation restored.";return;}
  if(LLFile::stat(mPath,&st)!=0||st.st_size<=0||st.st_size>131072){mStatus="Waiting for a valid animation.xml (up to 128 KB).";return;}
  llifstream input(mPath,std::ios::binary);LLSD frame;
  if(LLSDSerialize::fromXML(frame,input)<=0){mStatus="Incomplete animation frame; previous frame retained.";return;}
  const auto revision=frame["revision"].asString();if(revision==mRevision)return;
  if(revision.empty()||revision.size()>80||!AurexaPose::stream(frame)){mStatus="Invalid or incompatible SL bone animation frame.";return;}
  mRevision=revision;mLastAnimation=now;mStatus="Live bones • local avatar only • movement locked. Pause to hold; Clear to restore.";acknowledge();return;
 }
 if(mReading)return;
 auto main=LL::WorkQueue::getInstance("mainloop"),worker=LL::WorkQueue::getInstance("General");
 if(!main||!worker)return;
 const auto path=mPath,revision=mRevision;
 const auto textures=static_cast<U32>(scene().textures.size());
 const auto handle=getHandle();
 const auto generation=mReadGeneration;
 mReading=main->postTo(worker,[path,revision,textures]{return readMesh(path,revision,textures);},
  [handle,generation](const MeshFrame& frame)
  {
   auto* self=dynamic_cast<LLFloaterAurexaLivePreview*>(handle.get());
   if(!self||self->mReadGeneration!=generation)return;
   self->mReading=false;
   if(!self->mConnected||self->mPaused||!gAgent.getRegion())return;
   if(!frame.status.empty())self->mStatus=frame.status;
   else if(!frame.mesh.revision.empty())
   {
    if(!displayMesh(frame))
    {
     self->mStatus="Could not upload preview geometry to the GPU. Previous mesh retained.";
     return;
    }
    self->mRevision=frame.mesh.revision;
    self->mStatus=frame.mesh.vertices?"Live: "+std::to_string(frame.mesh.vertices/3)+" triangles. Local only; studio lighting.":
     "Blender cleared the preview. Waiting for the next send.";
    self->acknowledge();
   }
  });
}
bool LLFloaterAurexaLivePreview::postBuild(){
 getChild<LLButton>("download_addon")->setClickedCallback([](LLUICtrl*,const LLSD&){
  LLWeb::loadURLExternal("https://www.aeloviewer.com/download/blender-live-preview");
 });
 getChild<LLButton>("choose")->setClickedCallback([this](LLUICtrl*,const LLSD&){auto& picker=LLFilePicker::instance();if(picker.getOpenFile(LLFilePicker::FFLOAD_ALL)){getChild<LLLineEditor>("path")->setText(picker.getFirstFile());connect();}});
 getChild<LLButton>("connect")->setClickedCallback([this](LLUICtrl*,const LLSD&){connect();});
 getChild<LLButton>("pause")->setClickedCallback([this](LLUICtrl*,const LLSD&){
  ++mReadGeneration;
  mReading=false;
  mPaused=!mPaused;
  acknowledge();
  if(!mPaused)poll();
 });
 getChild<LLButton>("clear")->setClickedCallback([this](LLUICtrl*,const LLSD&){clear();});
 getChild<LLButton>("place")->setClickedCallback([this](LLUICtrl*,const LLSD&){place();});
 getChild<LLCheckBoxCtrl>("follow")->setCommitCallback([this](LLUICtrl* ctrl,const LLSD&){
  scene().follow=ctrl->getValue().asBoolean();
  gSavedSettings.setBOOL("AeloLivePreviewFollow",scene().follow);
  getChild<LLButton>("place")->setEnabled(!scene().follow);
 });
 for(const char* id:{"x","y","z","scale","yaw"})getChild<LLSpinCtrl>(id)->setCommitCallback([this](LLUICtrl*,const LLSD&){
  auto& s=scene();s.offset=LLVector3(static_cast<F32>(getChild<LLSpinCtrl>("x")->getValue().asReal()),static_cast<F32>(getChild<LLSpinCtrl>("y")->getValue().asReal()),static_cast<F32>(getChild<LLSpinCtrl>("z")->getValue().asReal()));
  s.scale=static_cast<F32>(getChild<LLSpinCtrl>("scale")->getValue().asReal());s.yaw=static_cast<F32>(getChild<LLSpinCtrl>("yaw")->getValue().asReal());
 });
 return true;
}
void LLFloaterAurexaLivePreview::onOpen(const LLSD&){getChild<LLLineEditor>("path")->setText(gSavedSettings.getString("AurexaLivePreviewFile"));scene().follow=gSavedSettings.getBOOL("AeloLivePreviewFollow");getChild<LLCheckBoxCtrl>("follow")->set(scene().follow);getChild<LLButton>("place")->setEnabled(!scene().follow);if(gFloaterView)gFloaterView->adjustToFitScreen(this,false);}
void LLFloaterAurexaLivePreview::draw(){getChild<LLTextBox>("status")->setText(mStatus);getChild<LLButton>("pause")->setToggleState(mPaused);getChild<LLButton>("pause")->setEnabled(mConnected);LLFloater::draw();}
