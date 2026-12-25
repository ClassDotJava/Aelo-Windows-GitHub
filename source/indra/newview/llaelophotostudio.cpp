/** Region-bound photo scenes, no simulator objects or avatar teleports.
 * SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaelophotostudio.h"
#include "llaelophotofx.h"
#include "llaelovoid.h"
#include "llaeloparadox.h"
#include "llaelotriopass.h"
#include "llaelophotovault.h"
#include "llaelomotion.h"
#include "rpphotostudio/rpphotostudio.h"
#include "rpphotostudio/rpphotocapturepolicy.h"
#include "llaurexarlv.h"
#include "llaurexavisibility.h"
#include "llaelophotopolicy.h"
#include "llaeloflycam.h"
#include "llaelocamerafollow.h"
#include "rpposer.h"
#include "lltoolfocus.h"
#include "llwindow.h"
#include "llaeloflycampolicy.h"
#include "llagent.h"
#include "llviewerregion.h"
#include "llviewercontrol.h"
#include "llviewercamera.h"
#include "llbutton.h"
#include "lllineeditor.h"
#include "llcombobox.h"
#include "llcheckboxctrl.h"
#include "llspinctrl.h"
#include "lltextbox.h"
#include "llfontgl.h"
#include "llfloaterreg.h"
#include "llframetimer.h"
#include "llfilepicker.h"
#include "llsdserialize.h"
#include "llsdutil_math.h"
#include "llenvironment.h"
#include "llsettingsvo.h"
#include "llviewerwindow.h"
#include "llimagepng.h"
#include "workqueue.h"
#include "llfile.h"
#include "lluicolortable.h"
#include "llselectmgr.h"
#include "llscrolllistctrl.h"
#include "llviewerobjectlist.h"
#include "llviewerobject.h"
#include "llsnapshotmodel.h"
#include "llagentcamera.h"
#include "lltabcontainer.h"
#include "llsliderctrl.h"
#include "llviewertexturelist.h"
#include "llviewershadermgr.h"
#include "llrender.h"
#include "llrender2dutils.h"
#include "llrendertarget.h"
#include "pipeline.h"
#include "lldrawable.h"
#include "llspatialpartition.h"
#include "llaurexapose.h"
#include "llaurexaworkspace.h"
#include "llfocusmgr.h"
#include "llavatarnamecache.h"
#include "llcharacter.h"
#include <algorithm>
#include "llrootview.h"
#include "llmodaldialog.h"
#include "lltoolmgr.h"
#include "llnotificationsutil.h"
#include <set>
#include <map>
#include <vector>
#include <new>
#include <limits>
#include <fstream>
#include <cmath>
#include <filesystem>
#if LL_WINDOWS
#include <windows.h>
#endif

LLFloaterAeloPhotoStudio::LLFloaterAeloPhotoStudio(const LLSD& key):LLFloater(key){}
namespace {
bool suppressTags=false;
bool studioActive=false,phoneStudio=false,isolating=false,capturing=false,choosingSubject=false,alphaGrading=false;
S32 matte=-1,readWidth=0,readHeight=0;
// Render buffers sized for the picture, kept between the two matte passes.
S32 heldWidth=0,heldHeight=0,heldOriginalWidth=0,heldOriginalHeight=0;
void releaseHeldBuffers(){if(!heldWidth)return;heldWidth=heldHeight=0;gPipeline.allocateScreenBuffer(heldOriginalWidth,heldOriginalHeight);}
std::set<LLUUID>& subjects=AurexaVisibility::keptSubjects();std::set<LLUUID>& excludedSubjects=AurexaVisibility::excludedSubjects();
bool keepAttachments=true;
std::vector<F32> mattePixels[2];
F32 frameAspect=1.f,guideOpacity=.65f;
std::string guideKind="thirds";
LLSD path;
S32 segment=0;
F64 began=0.,pausedAt=0.;
bool moving=false,paused=false,looping=false;
LLUUID trackedObject;
LLUUID focusObject;
LLUUID heldHead;F64 headSince=0.;bool blurOffered=false; // the head auto focus stays on
// Turning depth of field on rebuilds the render buffers, which leaves no shader
// bound. Heads are picked while the screen is drawn, so it waits for the next idle.
bool blurWanted=false;
void wantBlur(){blurWanted=true;}
void turnOnBlur(){
 if(!blurWanted)return;blurWanted=false;
 if(studioActive&&!gSavedSettings.getBOOL("RenderDepthOfField"))gSavedSettings.setBOOL("RenderDepthOfField",true);
}
bool focusLocked=false,followSubject=false;
const char* lookKeys[]={"RenderHDREnabled","RenderExposure","RenderCASSharpness","RenderDepthOfField","CameraFNumber","CameraFocalLength",
 "AurexaGraphicsEnabled","AurexaGraphicsContrast","AurexaGraphicsSaturation","AurexaGraphicsWarmth","AurexaGraphicsStrength","AurexaGraphicsToneMix",
 "AurexaEffectsLUT","AurexaEffectsLUTStrength","AurexaEffectsVignette","AurexaEffectsGrain","AurexaEffectsChromatic","AurexaEffectsVibrance","AurexaEffectsBlackPoint","AurexaEffectsWhitePoint","AurexaEffectsGamma","AurexaEffectsFade",
 "RenderGlow","RenderGlowStrength","AurexaEffectsCompare","AurexaCreatorPhotoGuides","AeloPhotoHideTags"};
void rebuildObjects(const std::vector<LLViewerObject*>& objects,bool immediate){
 std::set<LLSpatialGroup*> groups;
 for(auto* object:objects)
  if(object&&!object->isDead()&&object->mDrawable){
   gPipeline.markRebuild(object->mDrawable,LLDrawable::REBUILD_ALL);
   if(auto* group=object->mDrawable->getSpatialGroup())if(!group->isDead())groups.insert(group);
  }
 // Drawables alone can take the mesh-only path, retaining the old shared draw
 // batches. Invalidate their groups so hidden faces are removed from every pass.
 for(auto* group:groups){group->setState(LLSpatialGroup::GEOM_DIRTY);gPipeline.markRebuild(group);}
 if(immediate)for(auto* group:groups)group->rebuildGeom();
}
void rebuildSubjects(bool immediate=false){
 std::vector<LLViewerObject*> all;all.reserve(size_t(gObjectList.getNumObjects()));
 for(S32 i=0;i<gObjectList.getNumObjects();++i)if(auto* object=gObjectList.getObject(i))all.push_back(object);
 rebuildObjects(all,immediate);
}
class PhotoPreview final:public LLPanel {
public:
 std::function<LLViewerTexture*()> texture;
 std::function<LLRectf()> region;
 std::function<F64()> aspect;
 PhotoPreview():LLPanel(LLPanel::Params()){}
 void draw() override {
  LLPanel::draw();const auto r=getLocalRect();
  const LLColor4 a=LLUIColorTable::instance().getColor("FloaterDefaultBackgroundColor"),ink=LLUIColorTable::instance().getColor("AurexaText");LLColor4 b=a*.85f+ink*.15f;b.mV[3]=1.f;
  for(S32 y=0;y<r.getHeight();y+=20)for(S32 x=0;x<r.getWidth();x+=20)
   gl_rect_2d(x,llmin(y+20,r.getHeight()),llmin(x+20,r.getWidth()),y,((x/20+y/20)&1)?a:b);
  if(auto* image=texture?texture():nullptr){
   const auto fit=AeloPhotoPolicy::frame(r.getWidth(),r.getHeight(),aspect?aspect():F64(image->getWidth())/llmax(1,image->getHeight()));
   gl_draw_scaled_image(fit.left,fit.bottom,fit.width,fit.height,image,LLColor4::white,region?region():LLRectf(0.f,1.f,1.f,0.f));
  }
 }
};
LLPointer<LLViewerTexture> photoPreviewTexture(const LLImageRaw* photo,LLRectf& uv,F64& aspect){
 if(!photo||photo->isBufferInvalid()||(photo->getComponents()!=3&&photo->getComponents()!=4))return nullptr;
 const auto plan=AeloPhotoPolicy::previewLayout(photo->getWidth(),photo->getHeight());
 if(!plan.width||!plan.height)return nullptr;
 // Keep the PNG pixels untouched. LLImageGL rejects non-power-of-two sizes,
 // so resize a separate bounded review image and pad only its texture canvas.
 LLPointer<LLImageRaw> pixels=new LLImageRaw(U16(plan.width),U16(plan.height),photo->getComponents());
 if(pixels->isBufferInvalid())return nullptr;
 pixels->copyScaled(photo);
 if(!pixels->scale(plan.texture_width,plan.texture_height,false)||pixels->isBufferInvalid())return nullptr;
 auto texture=LLViewerTextureManager::getLocalTexture(pixels.get(),false);
 if(texture.isNull()||!texture->hasGLTexture())return nullptr;
 texture->setAddressMode(LLTexUnit::TAM_CLAMP);texture->setFilteringOption(LLTexUnit::TFO_BILINEAR);
 uv=LLRectf(0.f,F32(plan.height)/F32(plan.texture_height),F32(plan.width)/F32(plan.texture_width),0.f);
 aspect=plan.aspect;return texture;
}
LLSD scenes(){auto s=gSavedPerAccountSettings.getLLSD("AeloPhotoScenes");return s.isMap()?s:LLSD::emptyMap();}
void store(const LLSD& s){gSavedPerAccountSettings.setLLSD("AeloPhotoScenes",s);}
std::string title(LLFloater* f){auto name=f->getChild<LLLineEditor>("scene_name")->getText();LLStringUtil::trim(name);return name;}
bool validFrame(const LLSD& s){
 if(!s.isMap() || s["region"].asUUID().isNull() || !s["position"].isArray() || s["position"].size()!=3 || !ll_vector3d_from_sd(s["position"]).isFinite())return false;
 for(const char* k:{"yaw","pitch","roll","fov","seconds","hold"})if(!s[k].isReal() || !std::isfinite(s[k].asReal()))return false;
 if(s.has("look")){
  if(!s["look"].isMap())return false;
  for(const char* key:lookKeys)if(s["look"].has(key)){
   const auto value=s["look"][key];auto control=gSavedSettings.getControl(key);
   if(!control || value.type()!=control->getValue().type())return false;
   if(value.isReal() && (!std::isfinite(value.asReal()) || std::abs(value.asReal())>1000.))return false;
  }
 }
 if(s.has("focus_distance") && (!s["focus_distance"].isReal() || !std::isfinite(s["focus_distance"].asReal()) || s["focus_distance"].asReal()<.1 || s["focus_distance"].asReal()>256.))return false;
 return std::abs(s["pitch"].asReal())<=1.5 && s["fov"].asReal()>=.1 && s["fov"].asReal()<=2.5 && s["seconds"].asReal()>=.1 && s["seconds"].asReal()<=120. && s["hold"].asReal()>=0. && s["hold"].asReal()<=120.;
}
void applyLook(const LLSD& frame){
 const LLSD values=frame["look"];
 for(const char* key:lookKeys)if(values.has(key))if(auto c=gSavedSettings.getControl(key))c->setValue(values[key]);
 if(frame["sky"].isMap()){
  auto sky=LLSettingsVOSky::buildSky(frame["sky"]);
  if(sky){auto& env=LLEnvironment::instance();env.setEnvironment(LLEnvironment::ENV_LOCAL,sky);env.setSelectedEnvironment(LLEnvironment::ENV_LOCAL,LLEnvironment::TRANSITION_INSTANT);}
 }
 gSavedSettings.setBOOL("AurexaEffectsCompare",false);
}
LLSD interpolate(const LLSD& a,const LLSD& b,F32 t){
 LLSD s=a;
 s["position"]=ll_sd_from_vector3d(ll_vector3d_from_sd(a["position"])*(1.-t)+ll_vector3d_from_sd(b["position"])*F64(t));
 for(const char* k:{"yaw","roll"})s[k]=AeloFlycamPolicy::angle(F32(a[k].asReal()),F32(b[k].asReal()),t);
 for(const char* k:{"pitch","fov"})s[k]=F32(a[k].asReal()*(1.-t)+b[k].asReal()*t);
 if(trackedObject.notNull()){
  if(auto* object=gObjectList.findObject(trackedObject)){
   const auto delta=gAgent.getPosGlobalFromAgent(object->getRenderPosition())-ll_vector3d_from_sd(s["position"]);
   const F64 distance=delta.length();if(distance>.1){s["yaw"]=std::atan2(delta.mdV[1],delta.mdV[0]);s["pitch"]=F64(AeloFlycamPolicy::pitch(F32(std::asin(llclamp(delta.mdV[2]/distance,-1.,1.)))));s["focus_distance"]=distance;}
  }
 }
 return s;
}
void gradeCutout(LLRenderTarget& source,LLRenderTarget& target){
 gGL.flush();
 struct GradeScope {
  bool before=alphaGrading;GLfloat clear[4];
  LLGLDisable blend{GL_BLEND},scissor{GL_SCISSOR_TEST},stencil{GL_STENCIL_TEST},cull{GL_CULL_FACE};
  GradeScope(){glGetFloatv(GL_COLOR_CLEAR_VALUE,clear);alphaGrading=true;}
  ~GradeScope(){alphaGrading=before;glClearColor(clear[0],clear[1],clear[2],clear[3]);}
 } scope;
 // UI clip/stencil state must not leave an ungraded frame around the export.
 // Initialize every pixel even if a later draw fails or misses a raster edge.
 target.bindTarget();glClearColor(0.f,0.f,0.f,0.f);target.clear(GL_COLOR_BUFFER_BIT);target.flush();
 // The final image stores straight RGB. UI alpha blending would premultiply
 // soft edges against an uninitialized target and can leave colored fringes.
 gPipeline.tonemap(&source,&target,true);
}
// external: a cutout for Aelo's avatar pictures, isolated by AurexaVisibility
// rather than by the Studio's own subject list.
LLPointer<LLImageRaw> capturePhoto(S32 width,S32 height,bool cutout,bool external=false){
 if(choosingSubject)return nullptr;
 const auto isolated=[external]{return external?AurexaVisibility::active():isolating;};
 if(cutout){if(!isolated()||!LLPipeline::sRenderDeferred)return nullptr;if(!external)rebuildSubjects(true);} // external: the scene was rebuilt once when its Studio opened
 gGL.flush();
 struct Guard {
  bool before=suppressTags;
  LLGLDisable scissor{GL_SCISSOR_TEST},stencil{GL_STENCIL_TEST};
  GLfloat clear[4];
  GLint viewport[4];LLGLSLShader* shader=LLGLSLShader::sCurBoundShaderPtr;
  Guard(){gGL.flush();glGetFloatv(GL_COLOR_CLEAR_VALUE,clear);glGetIntegerv(GL_VIEWPORT,viewport);gGL.matrixMode(LLRender::MM_PROJECTION);gGL.pushMatrix();gGL.matrixMode(LLRender::MM_MODELVIEW);gGL.pushMatrix();capturing=true;suppressTags=true;}
  ~Guard(){
   releaseHeldBuffers();capturing=false;alphaGrading=false;suppressTags=before;matte=-1;for(auto& pixels:mattePixels)std::vector<F32>().swap(pixels);
   gGL.flush();gGL.matrixMode(LLRender::MM_PROJECTION);gGL.popMatrix();gGL.matrixMode(LLRender::MM_MODELVIEW);gGL.popMatrix();
   for(int i=0;i<4;++i)gGLViewport[i]=viewport[i];glViewport(viewport[0],viewport[1],viewport[2],viewport[3]);
   glClearColor(clear[0],clear[1],clear[2],clear[3]);
   gGL.setSceneBlendType(LLRender::BT_ALPHA);if(shader)shader->bind();else gUIProgram.bind();
  }
 } guard;
 LLPointer<LLImageRaw> rgb=new LLImageRaw;
 if(!cutout){
  if(!gViewerWindow->rawSnapshot(rgb,width,height,false,false,false,false,true,false,false,LLSnapshotModel::SNAPSHOT_TYPE_COLOR))return nullptr;
  return rgb;
 }
 if(!isolated()||!LLPipeline::sRenderDeferred)return nullptr;
 for(matte=0;matte<2;++matte){
  if(!gViewerWindow->rawSnapshot(rgb,width,height,false,false,false,false,matte==0,true,false,LLSnapshotModel::SNAPSHOT_TYPE_COLOR))return nullptr;
  if(readWidth!=width||readHeight!=height||!std::all_of(mattePixels[matte].begin(),mattePixels[matte].end(),[](F32 value){return std::isfinite(value);}))return nullptr;
 }
 matte=-1;
 const size_t count=size_t(width)*height;
 std::vector<F32> straight(count*4);
 for(size_t i=0;i<count;++i)straight[i*4+3]=AeloPhotoPolicy::unmatte(&mattePixels[0][i*3],&mattePixels[1][i*3],&straight[i*4]);
 for(auto& pixels:mattePixels)std::vector<F32>().swap(pixels);
 // Grade straight RGB, then restore its coverage. Color filters must never
 // color the clear pixels or turn semi-transparent hair into a dark fringe.
 LLRenderTarget source,target;
 if(!source.allocate(width,height,GL_RGBA16F,false)||!target.allocate(width,height,GL_RGBA,false))return nullptr;
 gGL.getTexUnit(0)->bind(&source);
 glTexSubImage2D(GL_TEXTURE_2D,0,0,0,width,height,GL_RGBA,GL_FLOAT,straight.data());
 gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
 GLint viewport[4];glGetIntegerv(GL_VIEWPORT,viewport);
 gradeCutout(source,target);
 LLRenderTarget styled;
 const bool looked=!external&&AeloPhotoFX::open()&&styled.allocate(width,height,GL_RGBA,false)&&AeloPhotoFX::renderCutout(target,styled);
 LLRenderTarget& graded=looked?styled:target;
 LLPointer<LLImageRaw> output=new LLImageRaw(width,height,4);
 if(output->isBufferInvalid()){glViewport(viewport[0],viewport[1],viewport[2],viewport[3]);return nullptr;}
 graded.bindTarget();glReadPixels(0,0,width,height,GL_RGBA,GL_UNSIGNED_BYTE,output->getData());graded.flush();
 glViewport(viewport[0],viewport[1],viewport[2],viewport[3]);
 for(size_t i=0;i<count;++i){U8* pixel=output->getData()+i*4;pixel[3]=U8(llclamp(straight[i*4+3]*255.f,0.f,255.f)+.5f);if(!pixel[3])pixel[0]=pixel[1]=pixel[2]=0;}
 return output;
}
}
bool AeloPhoto::hidingTags(){return AurexaVisibility::active()||AeloVoid::hidesTags()||AeloParadox::hidesTags()||AeloTrio::hidesTags()||suppressTags||(studioActive&&gSavedSettings.getBOOL("AeloPhotoHideTags"));}
bool AeloPhoto::cameraMode(){return studioActive;}
bool AeloPhoto::hideKey(KEY key,MASK mask){
 return (key=='U'&&mask==(MASK_CONTROL|MASK_SHIFT))||(key==KEY_F1&&(mask==(MASK_CONTROL|MASK_SHIFT)||mask==(MASK_CONTROL|MASK_ALT)));
}
namespace {F64 hiddenAt=-1.;}
bool AeloPhoto::cleanView(){
 if(!studioActive)return false;
 auto* studio=LLFloaterReg::findTypedInstance<LLFloaterAeloPhotoStudio>("aelo_photo_studio");
 return studio&&studio->cleanView();
}
bool AeloPhoto::hideLoadingEffects()
{
 if(AurexaVisibility::active())return true;
 if(!studioActive)return false;
 if(gSavedSettings.getBOOL("AeloPhotoHideTags"))return true;
 const auto* studio=LLFloaterReg::findTypedInstance<LLFloaterAeloPhotoStudio>("aelo_photo_studio");
 return studio&&studio->cleanView();
}
bool AeloPhoto::studioMotion(){return phoneStudio&&!capturing;}
bool AeloPhoto::takeNativeCamera(){
 if(!studioActive)return false;
 auto* studio=LLFloaterReg::findTypedInstance<LLFloaterAeloPhotoStudio>("aelo_photo_studio");
 return studio&&studio->takeNativeCamera();
}
bool LLFloaterAeloPhotoStudio::takeNativeCamera(){
 const bool overriding=AeloFlycam::controlsCamera();
 if(overriding)AeloFlycam::setNavigation(false);
 AeloPhoto::stop();
 focusObject.setNull();heldHead.setNull();focusLocked=followSubject=false;
 getChild<LLCheckBoxCtrl>("focus_lock")->setValue(false);
 getChild<LLCheckBoxCtrl>("follow_target")->setValue(false);
 return overriding;
}
void AeloPhoto::updateWorkspace(){
 turnOnBlur();
 if(studioActive)if(auto* studio=LLFloaterReg::findTypedInstance<LLFloaterAeloPhotoStudio>("aelo_photo_studio"))studio->updateWorkspace();
}
// Following turns the camera, so it only ever follows a subject you locked.
bool AeloPhoto::followingTarget(){return studioActive&&followSubject&&focusLocked&&!AeloCameraFollow::on();}
namespace {
bool manualFocus=false;
std::function<bool(S32,S32)> pointerTest;
F64 nextAutoFocus=0.;bool autoHave=false;LLVector3d autoPoint;
LLVector3 facePoint(LLVOAvatar* avatar){
 auto* left=avatar->getJoint("mFaceEyeAltLeft");auto* right=avatar->getJoint("mFaceEyeAltRight");
 if(left&&right)return (left->getWorldPosition()+right->getWorldPosition())*.5f;
 if(auto* head=avatar->getJoint("mHead"))return head->getWorldPosition();
 return avatar->getRenderPosition();
}
// Half the head's height on screen, in interface pixels.
F32 headPixels(const LLVector3& point){
 auto* camera=LLViewerCamera::getInstance();const F32 distance=(point-camera->getOrigin())*camera->getAtAxis();
 return distance<.05f?0.f:.14f/(distance*std::tan(camera->getView()*.5f))*F32(gViewerWindow->getWorldViewRectScaled().getHeight())*.5f;
}
// Something solid stands between the camera and this head.
bool headHidden(const LLVector3& point,S32 x,S32 y){
 LLVector4a hit;hit.clear();
 if(!gViewerWindow->cursorIntersect(x,y,512.f,nullptr,-1,false,true,true,false,nullptr,nullptr,nullptr,&hit))return false;
 const LLVector3 eye=LLViewerCamera::getInstance()->getOrigin(),at(hit.getF32ptr());
 return !at.isExactlyZero()&&(at-eye).length()<(point-eye).length()-.6f; // hair and hats are nearer than this
}
LLVOAvatar* heldAvatar(){auto* avatar=heldHead.isNull()?nullptr:dynamic_cast<LLVOAvatar*>(gObjectList.findObject(heldHead));return avatar&&!avatar->isDead()?avatar:nullptr;}
struct Face{LLUUID id;LLVector3 point;F32 screen=0.f;S32 x=0,y=0;};
// The heads you chose. focusObject is always the first of them, so everything
// that locks or releases a single subject keeps working without knowing.
std::vector<LLUUID>& heads(){
 static std::vector<LLUUID> chosen;
 if(!studioActive||!focusLocked||focusObject.isNull()){chosen.clear();return chosen;}
 if(chosen.empty()||chosen.front()!=focusObject)chosen.assign(1,focusObject);
 if(chosen.size()>1){
  chosen.erase(std::remove_if(chosen.begin(),chosen.end(),[](const LLUUID& id){auto* object=gObjectList.findObject(id);return !object||object->isDead();}),chosen.end());
  if(chosen.empty())chosen.assign(1,focusObject);else focusObject=chosen.front();
 }
 return chosen;
}
LLVOAvatar* avatarOf(const LLUUID& id){auto* avatar=id.isNull()?nullptr:dynamic_cast<LLVOAvatar*>(gObjectList.findObject(id));return avatar&&!avatar->isDead()?avatar:nullptr;}
// Faces in view, nearest the screen point (x,y) first.
std::vector<Face> facesNear(S32 x,S32 y,bool chosenOnly){
 std::vector<Face> found;auto* camera=LLViewerCamera::getInstance();const LLRect view=gViewerWindow->getWorldViewRectScaled();
 for(auto* character:LLCharacter::sInstances){
  auto* avatar=dynamic_cast<LLVOAvatar*>(character);if(!avatar||avatar->isDead()||!avatar->isVisible())continue;
  if(chosenOnly&&!subjects.count(avatar->getID()))continue;
  if(AeloPhoto::isolatingSubjects()&&AeloPhoto::hideObject(avatar))continue;
  const LLVector3 point=facePoint(avatar);LLCoordGL screen;
  if(!camera->projectPosAgentToScreen(point,screen,false)||!view.pointInRect(screen.mX,screen.mY))continue;
  const F32 dx=F32(screen.mX-x),dy=F32(screen.mY-y);found.push_back({avatar->getID(),point,std::sqrt(dx*dx+dy*dy),screen.mX,screen.mY});
 }
 std::sort(found.begin(),found.end(),[](const Face& a,const Face& b){return a.screen<b.screen;});
 return found;
}
bool autoFocus(LLVector3d& target){
 static LLCachedControl<bool> on(gSavedSettings,"RPPhotoStudioAutoFocus",true);
 if(!on()||manualFocus||!gViewerWindow)return false;
 const F64 now=LLFrameTimer::getElapsedSeconds();
 if(now>=nextAutoFocus&&!capturing){
  nextAutoFocus=now+.12;
  const LLRect view=gViewerWindow->getWorldViewRectScaled();
  const S32 mx=gViewerWindow->getCurrentMouseX(),my=gViewerWindow->getCurrentMouseY();
  const bool pointer=gFocusMgr.getAppHasFocus()&&!gFocusMgr.getMouseCapture()&&view.pointInRect(mx,my)&&!(pointerTest&&pointerTest(mx,my));
  const S32 x=pointer?mx:view.getCenterX(),y=pointer?my:view.getCenterY();
  bool found=false;LLVector3 point;
  // 0. A head the pointer came near. It keeps the focus while it is in view.
  if(pointer)for(const auto& face:facesNear(mx,my,!subjects.empty())){
   if(!AeloPhotoPolicy::nearHead(face.screen,headPixels(face.point)))continue;
   if(face.id!=heldHead&&headHidden(face.point,face.x,face.y))continue;
   if(face.id!=heldHead){heldHead=face.id;headSince=now;}
   break;
  }
  if(heldHead.notNull()){
   LLCoordGL screen;auto* avatar=heldAvatar();
   if(!avatar||!LLViewerCamera::getInstance()->projectPosAgentToScreen(facePoint(avatar),screen,false)||!view.pointInRect(screen.mX,screen.mY))heldHead.setNull();
   // Focus only shows with depth of field. Turned on once; switching it off again is respected.
   else if(!blurOffered&&now-headSince>.25){blurOffered=true;wantBlur();}
  }
  if(heldHead.isNull()){
  // 1. The subjects you chose: the one nearest the pointer (or the centre).
  if(!subjects.empty()){
   const auto chosen=facesNear(x,y,true);
   if(!chosen.empty()){point=chosen.front().point;found=true;}
   else{F32 best=1e9f;auto* camera=LLViewerCamera::getInstance();
    for(const auto& id:subjects)if(auto* object=gObjectList.findObject(id);object&&!object->isDead()){LLCoordGL screen;const LLVector3 at=object->getRenderPosition();
     if(!camera->projectPosAgentToScreen(at,screen,false))continue;const F32 dx=F32(screen.mX-x),dy=F32(screen.mY-y),d=dx*dx+dy*dy;if(d<best){best=d;point=at;found=true;}}}
  }
  // 2. Whatever is under the pointer.
  if(!found&&pointer){LLVector4a hit;hit.clear();
   if(gViewerWindow->cursorIntersect(mx,my,512.f,nullptr,-1,true,true,true,false,nullptr,nullptr,nullptr,&hit)){point.set(hit.getF32ptr());found=!point.isExactlyZero();}}
  }
  if(found){autoPoint=gAgent.getPosGlobalFromAgent(point);autoHave=true;}
 }
 // Follow the head itself every frame, so a dancer stays sharp.
 if(auto* avatar=heldAvatar()){autoPoint=gAgent.getPosGlobalFromAgent(facePoint(avatar));autoHave=true;}
 if(!autoHave)return false;target=autoPoint;return true;
}
}
void AeloPhoto::setPointerTest(std::function<bool(S32,S32)> test){pointerTest=std::move(test);}
bool AeloPhoto::faceLocked(){return studioActive&&focusLocked&&focusObject.notNull()&&dynamic_cast<LLVOAvatar*>(gObjectList.findObject(focusObject));}
bool AeloPhoto::headHeld(){return autoFocusing()&&heldAvatar()!=nullptr;}
bool AeloPhoto::autoFocusing(){static LLCachedControl<bool> on(gSavedSettings,"RPPhotoStudioAutoFocus",true);return studioActive&&!focusLocked&&!manualFocus&&on();}
namespace {
void showLock(bool on){if(auto* studio=LLFloaterReg::findTypedInstance<LLFloaterAeloPhotoStudio>("aelo_photo_studio"))studio->getChild<LLCheckBoxCtrl>("focus_lock")->setValue(on);}
void releaseHeads(){focusLocked=false;focusObject.setNull();heads();heldHead.setNull();manualFocus=false;autoHave=false;nextAutoFocus=0.;showLock(false);}
void keepHead(const LLUUID& id){
 auto& chosen=heads();
 // A locked object gives way to people.
 if(!chosen.empty()&&!avatarOf(chosen.front()))chosen.clear();
 if(std::find(chosen.begin(),chosen.end(),id)==chosen.end()){
  if(chosen.size()>=16)return;
  chosen.push_back(id);
 }
 focusObject=chosen.front();focusLocked=true;manualFocus=false;showLock(true);
 wantBlur();
}
void dropHead(const LLUUID& id){
 auto& chosen=heads();chosen.erase(std::remove(chosen.begin(),chosen.end(),id),chosen.end());
 if(chosen.empty())releaseHeads();else focusObject=chosen.front();
}
std::string whose(const LLUUID& id){LLAvatarName name;return id==gAgent.getID()?std::string("your"):LLAvatarNameCache::get(id,&name)?name.getDisplayName()+"'s":std::string("this avatar's");}
std::vector<Face> facesInView(){
 const LLRect view=gViewerWindow->getWorldViewRectScaled();
 auto faces=facesNear(view.getCenterX(),view.getCenterY(),!subjects.empty());
 if(faces.empty()&&!subjects.empty())faces=facesNear(view.getCenterX(),view.getCenterY(),false);
 return faces;
}
const char* noHeads="No heads in view \xC2\xB7 turn the camera toward someone";
// The head under the pointer, unless something solid is in front of it.
LLUUID headAt(S32 x,S32 y){
 for(const auto& face:facesNear(x,y,false))if(AeloPhotoPolicy::onHead(face.screen,headPixels(face.point))&&!headHidden(face.point,face.x,face.y))return face.id;
 return LLUUID::null;
}
S32 pressX=0,pressY=0;F64 pressedAt=0.;
// A click, not a drag: dragging from a face still turns the camera.
void finishPress(){
 if(pressedAt<=0.||!gViewerWindow)return;
 const S32 x=gViewerWindow->getCurrentMouseX(),y=gViewerWindow->getCurrentMouseY();
 if(std::abs(x-pressX)>4||std::abs(y-pressY)>4||std::abs(gViewerWindow->getCurrentMouseDX())>4||std::abs(gViewerWindow->getCurrentMouseDY())>4||LLFrameTimer::getElapsedSeconds()-pressedAt>.6){pressedAt=0.;return;}
 if(gViewerWindow->getLeftMouseDown())return;
 pressedAt=0.;
 const LLUUID id=headAt(pressX,pressY);if(id.isNull())return;
 const auto& chosen=heads();const bool had=std::find(chosen.begin(),chosen.end(),id)!=chosen.end();
 if(had)dropHead(id);else keepHead(id);
 const S32 count=AeloPhoto::headsInFocus();
 if(auto* studio=LLFloaterReg::findTypedInstance<LLFloaterAeloPhotoStudio>("aelo_photo_studio"))
  studio->say(count==0?std::string("Head focus off"):count==1?"Focus on "+whose(heads().front())+" head \xC2\xB7 click another head to add it":
   std::to_string(count)+" heads in focus \xC2\xB7 click a head to add or remove it");
}
}
void AeloPhoto::pressHead(S32 x,S32 y){if(studioActive&&!capturing){pressX=x;pressY=y;pressedAt=LLFrameTimer::getElapsedSeconds();}}
S32 AeloPhoto::headsInFocus(){const auto& chosen=heads();return S32(std::count_if(chosen.begin(),chosen.end(),[](const LLUUID& id){return avatarOf(id)!=nullptr;}));}
void AeloPhoto::peopleInFocus(std::vector<LLVOAvatar*>& people){
 people.clear();if(!studioActive)return;
 for(const auto& id:heads())if(auto* avatar=avatarOf(id))people.push_back(avatar);
 if(people.empty()&&!focusLocked)if(auto* avatar=heldAvatar())people.push_back(avatar);
}
bool AeloPhoto::focusReach(F32& nearest,F32& farthest){
 if(!studioActive)return false;
 auto* camera=LLViewerCamera::getInstance();AeloPhotoPolicy::Reach reach;
 for(const auto& id:heads())if(auto* avatar=avatarOf(id)){
  const LLVector3 away=facePoint(avatar)-camera->getOrigin();const F32 depth=away*camera->getAtAxis();
  // Someone beside or behind the camera has no say in the picture.
  if(depth>away.length()*.5f)AeloPhotoPolicy::include(reach,depth);
 }
 nearest=reach.nearest;farthest=reach.farthest;return reach.valid();
}
std::string AeloPhoto::focusEveryone(){
 if(!studioActive||!gViewerWindow)return {};
 const auto faces=facesInView();if(faces.empty())return noHeads;
 for(const auto& face:faces)keepHead(face.id);
 const S32 count=headsInFocus();
 return count==1?"Focus on "+whose(heads().front())+" head":std::to_string(count)+" heads in focus \xC2\xB7 click a head to add or remove it";
}
void AeloPhoto::releaseFocus(){if(studioActive)releaseHeads();}
std::string AeloPhoto::focusFace(){
 if(!studioActive||!gViewerWindow)return {};
 auto faces=facesInView();
 const bool locked=faceLocked();
 // The head already in focus comes first.
 if(!locked&&heldHead.notNull())std::stable_partition(faces.begin(),faces.end(),[](const Face& face){return face.id==heldHead;});
 if(locked){const auto& chosen=heads();faces.erase(std::remove_if(faces.begin(),faces.end(),[&chosen](const Face& face){return std::find(chosen.begin(),chosen.end(),face.id)!=chosen.end();}),faces.end());}
 if(faces.empty()){
  if(!locked)return noHeads;
  releaseHeads();return "Head focus off \xC2\xB7 click a head to focus on it";
 }
 keepHead(faces.front().id);
 const S32 count=headsInFocus();const bool more=faces.size()>1;
 return (count==1?"Focus on "+whose(faces.front().id)+" head":std::to_string(count)+" heads in focus")+
  (more?" \xC2\xB7 press again to add the next person":" \xC2\xB7 press again to turn off");
}
bool AeloPhoto::focusTarget(LLVector3d& target){
 if(!studioActive)return false;
 if(!focusLocked||focusObject.isNull())return autoFocus(target);
 // Several heads: the middle of the group.
 if(const auto& chosen=heads();chosen.size()>1){
  LLVector3 sum;S32 count=0;
  for(const auto& id:chosen)if(auto* avatar=avatarOf(id)){sum+=facePoint(avatar);++count;}
  if(count>0){target=gAgent.getPosGlobalFromAgent(sum/F32(count));return target.isFinite();}
 }
 auto* object=gObjectList.findObject(focusObject);if(!object||object->isDead())return false;
 LLVector3 point=object->getRenderPosition();
 if(auto* avatar=dynamic_cast<LLVOAvatar*>(object)){
  auto* left=avatar->getJoint("mFaceEyeAltLeft");auto* right=avatar->getJoint("mFaceEyeAltRight");
  if(left&&right)point=(left->getWorldPosition()+right->getWorldPosition())*.5f;
  else if(auto* head=avatar->getJoint("mHead"))point=head->getWorldPosition();
 }
 target=gAgent.getPosGlobalFromAgent(point);return target.isFinite();
}
bool AeloPhoto::mattePass(){return capturing&&matte>=0&&matte<2;}
bool AeloPhoto::heldBuffers(S32 width,S32 height,S32& originalWidth,S32& originalHeight){
 if(!mattePass()||heldWidth!=width||heldHeight!=height)return false;
 originalWidth=heldOriginalWidth;originalHeight=heldOriginalHeight;return true;
}
void AeloPhoto::holdBuffers(S32 originalWidth,S32 originalHeight,S32 width,S32 height){
 if(!mattePass())return;heldOriginalWidth=originalWidth;heldOriginalHeight=originalHeight;heldWidth=width;heldHeight=height;
}
bool AeloPhoto::holdingBuffers(){return mattePass()&&heldWidth>0;}
void AeloPhoto::readBlock(S32 x,S32 y,S32 width,S32 height,S32 pixelOffset,S32 rowPixels){
 if(!mattePass()||pixelOffset<0||height<1||size_t(pixelOffset)+size_t(rowPixels)*size_t(height-1)+size_t(width)>mattePixels[matte].size()/3)return;
 if(width!=rowPixels){for(S32 row=0;row<height;++row)readLine(x,y+row,width,pixelOffset+row*rowPixels);return;}
 // One read instead of one per row: each glReadPixels waits for the GPU.
 glReadPixels(x,y,width,height,GL_RGB,GL_FLOAT,mattePixels[matte].data()+size_t(pixelOffset)*3);
}
bool AeloPhoto::backgroundColor(LLColor4& color){
 if(!isolatingSubjects()||choosingSubject||LLPipeline::sShadowRender||LLPipeline::sReflectionRender||LLPipeline::sRenderingHUDs)return false;
 const F32 shade=mattePass()?F32(matte):0.f;
 color=LLColor4(shade,shade,shade,0.f);return true;
}
bool AeloPhoto::gradingCutout(){return alphaGrading;}
LLPointer<LLImageRaw> AeloPhoto::captureCutout(S32 width,S32 height){if(choosingSubject||!AurexaVisibility::active())return nullptr;return capturePhoto(width,height,true,true);}
bool AeloPhoto::prepareRead(S32 width,S32 height){
 if(!mattePass())return true;
 if(width<1||height<1||width>4096||height>4096)return false;
 try{mattePixels[matte].assign(size_t(width)*height*3,std::numeric_limits<F32>::quiet_NaN());}catch(const std::bad_alloc&){return false;}
 readWidth=width;readHeight=height;return true;
}
void AeloPhoto::readLine(S32 x,S32 y,S32 width,S32 pixelOffset){
 if(!mattePass()||pixelOffset<0||size_t(pixelOffset+width)*3>mattePixels[matte].size())return;
 glReadPixels(x,y,width,1,GL_RGB,GL_FLOAT,mattePixels[matte].data()+size_t(pixelOffset)*3);
}
void AeloPhoto::refreshVisibility(){rebuildSubjects(true);}
void AeloPhoto::refreshVisibility(const std::vector<LLUUID>& roots){
 std::vector<LLViewerObject*> objects;
 for(const auto& id:roots)if(auto* root=gObjectList.findObject(id);root&&!root->isDead()){
  objects.push_back(root);
  for(const auto& child:root->getChildren())if(child.notNull())objects.push_back(child.get());
 }
 rebuildObjects(objects,true);
}
bool AeloPhoto::isolatingSubjects(){return AurexaVisibility::active()||(studioActive&&isolating);}
bool AeloPhoto::hideObject(LLViewerObject* object){
 if(AurexaVisibility::active())return choosingSubject?false:AurexaVisibility::hidden(object);
 if(!studioActive||!isolating||choosingSubject||!object)return false;
 // Exclusions win, including an attachment below a retained avatar/linkset.
 for(auto* current=object;current;current=dynamic_cast<LLViewerObject*>(current->getParent()))if(excludedSubjects.count(current->getID()))return true;
 if(object->isAttachment()){
  if(auto* avatar=object->getAvatar();avatar&&excludedSubjects.count(avatar->getID()))return true;
  if(!keepAttachments){for(auto* current=object;current&&!current->isAvatar();current=dynamic_cast<LLViewerObject*>(current->getParent()))if(subjects.count(current->getID()))return false;return true;}
  if(auto* avatar=object->getAvatar()){if(excludedSubjects.count(avatar->getID()))return true;if(subjects.count(avatar->getID()))return false;}
 }
 for(auto* current=object;current;current=dynamic_cast<LLViewerObject*>(current->getParent()))if(subjects.count(current->getID()))return false;
 auto* root=object->getRootEdit();return !root||!subjects.count(root->getID());
}
bool AeloPhoto::pickSubject(S32 x,S32 y,MASK mask){
 if(!studioActive)return false;
 // Choosing who or what the camera follows comes first.
 if(std::string words;AeloCameraFollow::pick(x,y,words)){if(auto* studio=LLFloaterReg::findTypedInstance<LLFloaterAeloPhotoStudio>("aelo_photo_studio"))studio->say(words);return true;}
 if(auto* studio=LLFloaterReg::findTypedInstance<LLFloaterAeloPhotoStudio>("aelo_photo_studio");studio&&studio->pickSubject(x,y,mask))return true;
 pressHead(x,y);
 return false;
}
AeloPhoto::RenderScope::RenderScope(){
 const bool local=AurexaVisibility::active();mActive=!choosingSubject&&(local||(studioActive&&isolating&&!LLPipeline::sReflectionRender&&!LLPipeline::sShadowRender));
 if(!mActive)return;mOcclusion=LLPipeline::sUseOcclusion;LLPipeline::sUseOcclusion=0;gPipeline.pushRenderTypeMask();
 using namespace AurexaVisibilityPolicy;
 if(local&&AurexaVisibility::empty()){gPipeline.andRenderTypeMask(LLPipeline::END_RENDER_TYPES);return;}
 if(!local||!AurexaVisibility::category(Sky))gPipeline.clearRenderTypeMask(LLPipeline::RENDER_TYPE_SKY,LLPipeline::RENDER_TYPE_WL_SKY,LLPipeline::RENDER_TYPE_CLOUDS,LLPipeline::END_RENDER_TYPES);
 if(!local||!AurexaVisibility::category(Terrain))gPipeline.clearRenderTypeMask(LLPipeline::RENDER_TYPE_TERRAIN,LLPipeline::RENDER_TYPE_GRASS,LLPipeline::RENDER_TYPE_TREE,LLPipeline::END_RENDER_TYPES);
 if(!local||!AurexaVisibility::category(Water))gPipeline.clearRenderTypeMask(LLPipeline::RENDER_TYPE_VOIDWATER,LLPipeline::RENDER_TYPE_WATER,LLPipeline::END_RENDER_TYPES);
 if(!local||!AurexaVisibility::category(Particles))gPipeline.clearRenderTypeMask(LLPipeline::RENDER_TYPE_PARTICLES,LLPipeline::RENDER_TYPE_HUD_PARTICLES,LLPipeline::END_RENDER_TYPES);
 gPipeline.clearRenderTypeMask(LLPipeline::RENDER_TYPE_HUD,LLPipeline::RENDER_TYPE_HUD_PARTICLES,LLPipeline::END_RENDER_TYPES);
}
AeloPhoto::RenderScope::~RenderScope(){if(mActive){gPipeline.popRenderTypeMask();LLPipeline::sUseOcclusion=mOcclusion;}}
namespace {
// Four small corners around each head in focus. They close in as the focus
// lands, then rest faintly; chosen heads keep them in the theme's accent. A
// head you could click shows them faintly under the pointer.
void drawFocusMarks(){
 enum class Kind{Pointed,Held,Chosen};
 struct Mark{AeloMotion::Spring shown;F64 since=0.;Kind kind=Kind::Pointed;bool wanted=false;};
 static std::map<LLUUID,Mark> marks;static LLUUID pointed;static F64 nextLook=0.;
 finishPress();
 if(AeloPhoto::cleanView()){marks.clear();pointed.setNull();return;}
 const F64 now=LLFrameTimer::getElapsedSeconds();
 const LLRect view=gViewerWindow->getWorldViewRectScaled();
 if(now>=nextLook){
  nextLook=now+.12;
  const S32 x=gViewerWindow->getCurrentMouseX(),y=gViewerWindow->getCurrentMouseY();
  const bool free=gFocusMgr.getAppHasFocus()&&!gFocusMgr.getMouseCapture()&&view.pointInRect(x,y)&&!(pointerTest&&pointerTest(x,y));
  pointed=free?headAt(x,y):LLUUID::null;
 }
 for(auto& [id,mark]:marks)mark.wanted=false;
 const auto want=[now](const LLUUID& id,Kind kind){
  auto [at,fresh]=marks.try_emplace(id);auto& mark=at->second;
  if(fresh||mark.kind!=kind){if(fresh||kind==Kind::Chosen)mark.shown.snap(0.f);mark.since=now;mark.kind=kind;}
  mark.wanted=true;
 };
 if(pointed.notNull())want(pointed,Kind::Pointed);
 if(AeloPhoto::headHeld())want(heldHead,Kind::Held);
 for(const auto& id:heads())if(avatarOf(id))want(id,Kind::Chosen);
 gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
 for(auto it=marks.begin();it!=marks.end();){
  auto& mark=it->second;auto* avatar=avatarOf(it->first);
  AeloMotion::step(mark.shown,mark.wanted?1.f:0.f);
  if(!avatar||(!mark.wanted&&mark.shown.value<.03f)){it=marks.erase(it);continue;}
  ++it;
  const LLVector3 point=facePoint(avatar);LLCoordGL at;
  if(!LLViewerCamera::getInstance()->projectPosAgentToScreen(point,at,false)||!view.pointInRect(at.mX,at.mY))continue;
  const F32 amount=llclamp(mark.shown.value,0.f,1.f);
  const S32 half=S32(std::lround(AeloPhotoPolicy::markSize(headPixels(point),F32(view.getHeight()))*(1.f+.3f*(1.f-amount))));
  const S32 arm=llclamp(half/3,6,20);
  // Bright for a moment, then quiet.
  const F32 rest=mark.kind==Kind::Chosen?.9f:mark.kind==Kind::Pointed?.5f:lerp(.95f,.45f,llclamp(F32(now-mark.since-1.2)/.4f,0.f,1.f));
  LLColor4 ink=mark.kind==Kind::Chosen?LLUIColorTable::instance().getColor("AurexaAccent").get():LLColor4::white;ink.mV[VALPHA]=amount*rest;
  const LLColor4 shade(0.f,0.f,0.f,amount*rest*.45f);
  for(S32 pass=0;pass<2;++pass){
   const LLColor4& color=pass?ink:shade;const S32 drop=pass?0:1;
   for(const S32 sx:{-1,1})for(const S32 sy:{-1,1}){
    const S32 x=at.mX+sx*half+drop,y=at.mY+sy*half-drop;
    gl_rect_2d(llmin(x,x-sx*arm),llmax(y,y-sy*2),llmax(x,x-sx*arm),llmin(y,y-sy*2),color,true);
    gl_rect_2d(llmin(x,x-sx*2),llmax(y-sy*2,y-sy*arm),llmax(x,x-sx*2),llmin(y-sy*2,y-sy*arm),color,true);
   }
  }
 }
}
}
void AeloPhoto::renderBackground(){
 LLColor4 background;if(!backgroundColor(background))return;
 gGL.flush();LLGLDisable blend(GL_BLEND);LLGLDisable cull(GL_CULL_FACE);LLGLDepthTest depth(AurexaVisibility::active()&&AurexaVisibility::empty()?GL_FALSE:GL_TRUE,GL_FALSE,GL_LEQUAL);
 gGL.matrixMode(LLRender::MM_PROJECTION);gGL.pushMatrix();gGL.loadIdentity();
 gGL.matrixMode(LLRender::MM_MODELVIEW);gGL.pushMatrix();gGL.loadIdentity();
 gDebugProgram.bind();gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
 const int tiles=1;
 for(int y=0;y<tiles;++y)for(int x=0;x<tiles;++x){
  gGL.diffuseColor4fv(background.mV);
  const F32 left=-1.f+2.f*x/tiles,right=-1.f+2.f*(x+1)/tiles,bottom=-1.f+2.f*y/tiles,top=-1.f+2.f*(y+1)/tiles;
  gGL.begin(LLRender::TRIANGLES);gGL.vertex3f(left,bottom,1.f);gGL.vertex3f(right,bottom,1.f);gGL.vertex3f(right,top,1.f);
  gGL.vertex3f(left,bottom,1.f);gGL.vertex3f(right,top,1.f);gGL.vertex3f(left,top,1.f);gGL.end();
 }
 gGL.flush();gDebugProgram.unbind();gGL.popMatrix();gGL.matrixMode(LLRender::MM_PROJECTION);gGL.popMatrix();gGL.matrixMode(LLRender::MM_MODELVIEW);
}
void AeloPhoto::drawGuides(S32 width,S32 height){
 if(AeloPhoto::cleanView()){
  // Hidden means hidden: no guides, marks or buttons. A short note says how to come back.
  const F64 age=LLFrameTimer::getElapsedSeconds()-hiddenAt;
  if(capturing||hiddenAt<0.||age>=2.6)return;
  const F32 alpha=AeloMotion::reduced()?(age<2.?1.f:0.f):F32(llclamp((2.6-age)/.8,0.,1.));
  if(alpha<=0.f)return;
#if LL_DARWIN
  const std::string text="Controls hidden · Cmd+Shift+U, Tab or Esc shows them";
#else
  const std::string text="Controls hidden · Ctrl+Shift+U, Tab or Esc shows them";
#endif
  const LLFontGL* font=LLFontGL::getFontSansSerif();
  const S32 tw=font->getWidth(text)+36,x=(width-tw)/2,y=40;
  gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
  gl_rect_2d(x,y+34,x+tw,y,LLColor4(0.f,0.f,0.f,.55f*alpha),true);
  font->renderUTF8(text,0,width/2,y+17,LLColor4(1.f,1.f,1.f,alpha),LLFontGL::HCENTER,LLFontGL::VCENTER);
  return;
 }
 if(studioActive&&!capturing)drawFocusMarks();
 if(capturing||!gAgent.getRegion()||gAgentCamera.cameraMouselook()||!gSavedSettings.getBOOL("AurexaCreatorPhotoGuides"))return;
 const auto f=AeloPhotoPolicy::frame(width,height,studioActive?frameAspect:F64(width)/llmax(1,height));
 const LLColor4 ink(1,1,1,studioActive?guideOpacity:.6f),shadow(0,0,0,.6f);
 auto line=[&](S32 x,S32 y,S32 xx,S32 yy){gl_line_2d(x+1,y-1,xx+1,yy-1,shadow);gl_line_2d(x,y,xx,yy,ink);};
 gl_rect_2d(f.left,f.bottom+f.height,f.left+f.width,f.bottom,ink,false);
 const std::string kind=studioActive?guideKind:"thirds";
 if(kind=="thirds")for(int i=1;i<=2;++i){line(f.left+f.width*i/3,f.bottom,f.left+f.width*i/3,f.bottom+f.height);line(f.left,f.bottom+f.height*i/3,f.left+f.width,f.bottom+f.height*i/3);}
 if(kind=="center"){line(f.left+f.width/2,f.bottom,f.left+f.width/2,f.bottom+f.height);line(f.left,f.bottom+f.height/2,f.left+f.width,f.bottom+f.height/2);}
 if(kind=="diagonal"){line(f.left,f.bottom,f.left+f.width,f.bottom+f.height);line(f.left,f.bottom+f.height,f.left+f.width,f.bottom);}
}
bool AeloPhoto::playing(){return moving && !paused;}
void AeloPhoto::pause(){if(moving&&!paused){paused=true;pausedAt=LLFrameTimer::getElapsedSeconds();}}
void AeloPhoto::stop(){moving=paused=false;path=LLSD();trackedObject.setNull();}
void AeloPhoto::shutdown(){
 if(auto* studio=LLFloaterReg::findTypedInstance<LLFloaterAeloPhotoStudio>("aelo_photo_studio"))studio->restoreSession(true);
 stop();
}
void AeloPhoto::tick(){
 if(!playing() || path.size()<2)return;
 if(trackedObject.notNull() && !gObjectList.findObject(trackedObject)){pause();return;}
 const auto& a=path[segment];const auto& b=path[segment+1];
 const F64 elapsed=LLFrameTimer::getElapsedSeconds()-began-a["hold"].asReal();
 const F32 fraction=llclamp(F32(elapsed/b["seconds"].asReal()),0.f,1.f);
 if(!AeloFlycam::restore(interpolate(a,b,b["ease"].asBoolean()?AeloFlycamPolicy::ease(fraction):fraction))){stop();return;}
 if(fraction>=1.f){
  if(segment==path.size()-2 && elapsed<b["seconds"].asReal()+b["hold"].asReal())return;
  ++segment;began=LLFrameTimer::getElapsedSeconds();
  if(segment>=path.size()-1){if(looping){segment=0;AeloFlycam::restore(path[0]);}else stop();}
 }
}
void LLFloaterAeloPhotoStudio::status(const std::string& message){if(mStatusText==message)return;mStatusText=message;getChild<LLTextBox>("status")->setText(message);if(mStudio&&mStudio->active())mStudio->setStatus(message);}
void LLFloaterAeloPhotoStudio::refresh(){
 const auto selected=getChild<LLComboBox>("scenes")->getValue();auto* list=getChild<LLComboBox>("scenes");list->removeall();const LLSD all=scenes();
 for(auto i=all.beginMap();i!=all.endMap();++i)list->add(i->first,i->first);list->setValue(selected);
 auto* frames=getChild<LLComboBox>("frames");const auto frame=frames->getValue();frames->removeall();const auto data=all[title(this)]["frames"];
 for(S32 i=0;i<data.size();++i)frames->add(std::to_string(i+1)+" · "+data[i]["name"].asString(),LLSD(i));frames->setValue(frame);
}
void LLFloaterAeloPhotoStudio::saveFrame(){
 if(!gAgent.getRegion()){status("Sign in and wait for the region to load.");return;}
 const auto name=title(this);if(name.empty() || utf8str_to_wstring(name).size()>48){status("Name your scene (1–48 characters).");return;}
 auto all=scenes();if(all.size()>=32&&!all.has(name)){status("You have 32 scenes. Delete one first.");return;}
 auto& frames=all[name]["frames"];if(!frames.isArray())frames=LLSD::emptyArray();if(frames.size()>=64){status("Maximum 64 viewpoints per scene.");return;}
 auto s=AeloFlycam::capture();
 if(frames.size() && frames[0]["region"].asUUID()!=s["region"].asUUID()){status("Use a new scene for this region.");return;}
 s["name"]=getChild<LLLineEditor>("frame_name")->getText().substr(0,96);s["seconds"]=getChild<LLSpinCtrl>("seconds")->getValue().asReal();s["hold"]=getChild<LLSpinCtrl>("hold")->getValue().asReal();s["ease"]=getChild<LLCheckBoxCtrl>("easing")->getValue().asBoolean();
 for(const auto* key:lookKeys)if(auto c=gSavedSettings.getControl(key))s["look"][key]=c->getValue();
 if(auto sky=LLEnvironment::instance().getCurrentSky())s["sky"]=sky->getSettings();
 if(AurexaPose::session().target==gAgent.getID())s["pose"]=AurexaPose::snapshot();
 frames.append(s);store(all);refresh();getChild<LLComboBox>("frames")->setValue(frames.size()-1);status("Saved viewpoint with lens, roll, sky and color settings. Recall stays local to this region.");
}
void LLFloaterAeloPhotoStudio::recall(){
 const auto data=scenes()[title(this)]["frames"];const S32 n=getChild<LLComboBox>("frames")->getValue().asInteger();
 if(n<0||n>=data.size()){status("Select a saved viewpoint.");return;}
 AeloPhoto::stop();if(!AeloFlycam::restore(data[n])){status("Return to this viewpoint's region, within 256 m. Exit native joystick flycam or appearance editing.");return;}
 if(getChild<LLCheckBoxCtrl>("restore_look")->getValue().asBoolean())applyLook(data[n]);
 restorePose(data[n]);
 status("Viewpoint recalled. Flycam holds your framing; Esc returns to your avatar.");
}
void LLFloaterAeloPhotoStudio::play(){
 if(moving && paused){began+=LLFrameTimer::getElapsedSeconds()-pausedAt;paused=false;return;}
 auto data=scenes()[title(this)]["frames"];if(data.size()<2){status("Save at least two viewpoints to make a camera path.");return;}
 for(const auto& s:llsd::inArray(data))if(!validFrame(s) || !gAgent.getRegion() || s["region"].asUUID()!=gAgent.getRegion()->getRegionID() || (ll_vector3d_from_sd(s["position"])-gAgent.getPositionGlobal()).length()>256.){status("All viewpoints must be in this region and within 256 m.");return;}
 if(!AeloFlycam::restore(data[0])){status("Exit appearance editing or native joystick flycam first.");return;}
 if(getChild<LLCheckBoxCtrl>("restore_look")->getValue().asBoolean())applyLook(data[0]);
 restorePose(data[0]);
 trackedObject.setNull();
 if(getChild<LLCheckBoxCtrl>("track_selected")->getValue().asBoolean()){
  auto selected=LLSelectMgr::instance().getSelection();
  for(auto it=selected->begin();it!=selected->end();++it)if(auto* object=(*it)->getObject()){trackedObject=object->getID();break;}
  if(trackedObject.isNull()){status("Select a world object before enabling target tracking.");return;}
 }
 path=data;segment=0;began=LLFrameTimer::getElapsedSeconds();moving=true;paused=false;looping=getChild<LLCheckBoxCtrl>("loop")->getValue().asBoolean();status("Playing camera path. Pause to inspect; Stop holds the current view. Esc returns to avatar.");
}
void LLFloaterAeloPhotoStudio::transfer(bool importing){
 auto& picker=LLFilePicker::instance();
 if(importing){
  if(!picker.getOpenFile(LLFilePicker::FFLOAD_XML))return;
  std::ifstream in(picker.getFirstFile(),std::ios::binary|std::ios::ate);if(!in || in.tellg()>1024*1024){status("Scene file must be smaller than 1 MB.");return;}in.seekg(0);LLSD doc;
  if(LLSDSerialize::fromXML(doc,in)<=0 || doc["format"].asString()!="aelo-scene-1" || !doc["scene"]["frames"].isArray() || doc["scene"]["frames"].size()<1 || doc["scene"]["frames"].size()>64){status("Invalid Aelo scene file.");return;}
  for(const auto& s:llsd::inArray(doc["scene"]["frames"]))if(!validFrame(s)){status("Invalid camera values. Nothing imported.");return;}
  const auto name=title(this);auto all=scenes();if(name.empty()||name.size()>96||all.has(name)||all.size()>=32){status("Enter a new scene name; existing scenes are never overwritten on import.");return;}
  // Only allowlisted graphics values will ever be applied. No paths, commands or network URLs.
  all[name]=doc["scene"];store(all);refresh();status("Scene imported. Select a viewpoint to recall in its original region.");
 }else{
  const auto scene=scenes()[title(this)];if(!scene["frames"].isArray()){status("Save or select a scene first.");return;}
  if(!picker.getSaveFile(LLFilePicker::FFSAVE_XML,"Aelo-scene.xml"))return;
  std::ofstream out(picker.getFirstFile());LLSD doc;doc["format"]="aelo-scene-1";doc["scene"]=scene;LLSDSerialize::toPrettyXML(doc,out);status(out?"Scene exported. It contains camera locations and your saved sky settings.":"Could not write scene file.");
 }
}
void LLFloaterAeloPhotoStudio::applyLens(){
 AeloPhoto::stop();auto state=AeloFlycam::capture();
 gSavedSettings.setF32("CameraFocalLength",F32(getChild<LLSpinCtrl>("lens_mm")->getValue().asReal()));
 state["fov"]=2.*std::atan(12./getChild<LLSpinCtrl>("lens_mm")->getValue().asReal());
 state["roll"]=getChild<LLSpinCtrl>("roll")->getValue().asReal()*DEG_TO_RAD;
 state["focus_distance"]=getChild<LLSpinCtrl>("focus_distance")->getValue().asReal();
 status(AeloFlycam::restore(state)?"Lens and focus updated.":"Wait for the region to load and exit native joystick flycam or appearance editing.");
}
void LLFloaterAeloPhotoStudio::syncAspect(){
 auto* width=getChild<LLSpinCtrl>("resolution");auto* height=getChild<LLSpinCtrl>("image_height");
 const auto aspect=getChild<LLComboBox>("aspect")->getValue().asString();
 const LLRect view=gViewerWindow?gViewerWindow->getWorldViewRectRaw():LLRect();
 const F64 ratio=RPPhotoCapturePolicy::ratio(aspect,view.getHeight()>0?F64(view.getWidth())/F64(view.getHeight()):16./9.);
 const auto size=AeloPhotoPolicy::dimensions(width->getValue().asInteger(),height->getValue().asInteger(),aspect=="custom"?0.:ratio);
 width->setValue(size.width);height->setValue(size.height);frameAspect=F32(size.width)/size.height;
}
void LLFloaterAeloPhotoStudio::isolate(){
 const bool next=getChild<LLCheckBoxCtrl>("cutout")->getValue().asBoolean();
 keepAttachments=getChild<LLCheckBoxCtrl>("keep_attachments")->getValue().asBoolean();isolating=next;
 AurexaVisibility::enable(next);AurexaVisibility::setCategory(AurexaVisibilityPolicy::MyAvatar,getChild<LLCheckBoxCtrl>("keep_self")->getValue().asBoolean());
 AurexaVisibility::subjects(subjects,excludedSubjects,keepAttachments);rebuildSubjects();refreshSubjects();
}
void LLFloaterAeloPhotoStudio::refreshSubjects(){
 auto* list=getChild<LLScrollListCtrl>("subject_list");uuid_vec_t selected;
 for(auto* row:list->getAllSelected())selected.push_back(row->getValue().asUUID());list->deleteAllItems();
 auto append=[list](const LLUUID& id,bool hidden){
  auto* object=gObjectList.findObject(id);std::string label=id.asString();
  if(object&&object->isAvatar()){LLAvatarName name;if(LLAvatarNameCache::get(id,&name))label=name.getCompleteName();}
  else if(object){if(auto* node=LLSelectMgr::instance().getSelection()->findNode(object);node&&!node->mName.empty())label=node->mName;}
  LLSD row;row["value"]=id;row["columns"][0]["column"]="subject";row["columns"][0]["value"]=(hidden?"HIDE · ":"KEEP · ")+label;list->addElement(row);
 };
 for(const auto& id:subjects)append(id,false);for(const auto& id:excludedSubjects)append(id,true);list->selectMultiple(selected);
 getChild<LLCheckBoxCtrl>("keep_self")->setValue(AurexaVisibility::active()?AurexaVisibility::category(AurexaVisibilityPolicy::MyAvatar)||subjects.count(gAgent.getID())!=0:subjects.count(gAgent.getID())!=0);
 const std::string text=isolating?std::to_string(subjects.size())+" explicit keeps; "+std::to_string(excludedSubjects.size())+" hidden. Use Show only for render categories.":"Full scene. Your keep-list is retained for the next transparent photo.";
 getChild<LLTextBox>("subject_status")->setText(text);
}
bool LLFloaterAeloPhotoStudio::addSubject(LLViewerObject* object,bool exclude,bool update){
 if(!object||object->isDead())return false;
 if(!object->isAvatar())object=object->getRootEdit();if(!object)return false;
 if(subjects.size()+excludedSubjects.size()>=128&&!subjects.count(object->getID())&&!excludedSubjects.count(object->getID())){status("Keep-list limit: remove an entry before adding another.");return false;}
 const auto id=object->getID();if(exclude){subjects.erase(id);excludedSubjects.insert(id);}else{excludedSubjects.erase(id);subjects.insert(id);}
 if(update){getChild<LLCheckBoxCtrl>("cutout")->setValue(true);isolate();}
 return true;
}
bool LLFloaterAeloPhotoStudio::pickSubject(S32 x,S32 y,MASK){
 if(!mSession||!mSubjectPick)return false;
 const bool exclude=mSubjectPick==2;mSubjectPick=0;
 const auto pick=gViewerWindow->pickImmediate(x,y,true,true);auto object=pick.getObject();choosingSubject=false;
 if(object){LLViewerObject* chosen=object.get();if(!exclude&&object->isAttachment()&&object->getAvatar())chosen=object->getAvatar();
  if(addSubject(chosen,exclude,false)){getChild<LLCheckBoxCtrl>("cutout")->setValue(true);status(exclude?"Hidden from transparent photos. Remove its HIDE entry to restore it.":"Added to your keep-list. Pick again to add another person or object.");}
 }else status("No person or object was hit. Choose Pick in world and try again.");
 // Reapply geometry even after an empty hit, a dead object or the list limit.
 isolate();
 selectPage("output");return true;
}
void LLFloaterAeloPhotoStudio::startFraming(const std::string& page){
 if(!mSession||(!AeloFlycam::active()&&!AeloFlycam::start()))return;
 AeloFlycam::setNavigation(true);
 mReturnPage=page;if(mSubjectPick){mSubjectPick=0;choosingSubject=false;rebuildSubjects();}AeloPhoto::stop();focusLocked=followSubject=false;
 getChild<LLCheckBoxCtrl>("focus_lock")->setValue(false);getChild<LLCheckBoxCtrl>("follow_target")->setValue(false);
 setCleanView(true);AeloFlycam::setMouseLook(true);
 status("WASD moves, E and C go up and down, Z and X tilt. Tab releases the cursor. Esc stops free camera.");
}
void LLFloaterAeloPhotoStudio::poseControls(){
 auto& pose=AurexaPose::session();auto* list=getChild<LLComboBox>("pose_bone");list->removeall();
 if(pose.target==gAgent.getID())for(const auto& bone:pose.bones)list->add(bone.first,bone.first);
 list->setValue(pose.selected);
 const auto values=AurexaPose::values();
 const bool move=pose.move;
 for(S32 i=0;i<3;++i){
  const char axis=char('X'+i);
  auto* slider=getChild<LLSliderCtrl>(std::string("pose_")+char('x'+i));
  slider->setLabel(std::string(move?"Move ":"Rotate ")+axis+(move?" · metres":" · degrees"));
  slider->setMinValue(move?-2.f:-180.f);slider->setMaxValue(move?2.f:180.f);
  slider->setIncrement(move?.001f:.5f);slider->setPrecision(move?3:1);
  slider->setValue(values.mV[i]);
 }
 for(const char* id:{"pose_rotate","pose_move"})getChild<LLButton>(id)->setVisible(RPPoser::enabled());
 getChild<LLButton>("pose_rotate")->setToggleState(!move);
 getChild<LLButton>("pose_move")->setToggleState(move);
}
void LLFloaterAeloPhotoStudio::restorePose(const LLSD& frame){
 if(!getChild<LLCheckBoxCtrl>("restore_pose")->getValue().asBoolean()||!frame["pose"].isMap())return;
 auto& pose=AurexaPose::session();if(pose.target.notNull()&&pose.target!=gAgent.getID()){status("The saved pose was skipped because another avatar has an active pose session.");return;}
 if(pose.target.isNull()){if(!AurexaPose::start(gAgent.getID()))return;mOwnPose=true;mPoseGeneration=pose.generation;}
 AurexaPose::checkpoint();if(!AurexaPose::load(frame["pose"]))status("The saved pose was invalid and was not applied.");poseControls();
}
void LLFloaterAeloPhotoStudio::capture(bool save){
 if(mSubjectPick){status("Finish choosing a subject, or press Esc, before capturing.");return;}
 if(!mSession||!gAgent.getRegion()||gAgent.getID()!=mAccount||gAgent.getRegion()->getRegionID()!=mRegion){status("Sign in and open Camera Mode in your current region first.");return;}
 const bool phoneShot=mStudio&&mStudio->active();
 if(mCaptureAt>0.||(mEncoding&&!phoneShot))return;
 isolate(); // Read the current export choice even if a checkbox commit is pending.
 if(getChild<LLCheckBoxCtrl>("cutout")->getValue().asBoolean()&&!std::any_of(subjects.begin(),subjects.end(),[](const LLUUID& id){auto* o=gObjectList.findObject(id);return o&&!o->isDead();})){status("No retained subject is loaded. Add a person or object before capturing.");return;}
 AeloFlycam::setNavigation(false);syncAspect();mCaptureFile.clear();
 if(save){auto& picker=LLFilePicker::instance();if(!picker.getSaveFile(LLFilePicker::FFSAVE_PNG,"Aelo-photo.png"))return;mCaptureFile=picker.getFirstFile();}
 if(phoneShot&&!mStudio->capture())return;
 mSessionPreview=false;
 // Instant phone shots need no settling frame; full renders keep a short one for the notice.
 mSaveCapture=save&&!phoneShot;AeloPhoto::pause();mCaptureAt=LLFrameTimer::getElapsedSeconds()+getChild<LLSpinCtrl>("countdown")->getValue().asReal()+(phoneShot?mStudio->settleDelay():.15)+AeloPhotoBoost::settle();
 if(!phoneShot)status(save?"Preparing your PNG…":"Preparing the exported-image preview…");
}
void LLFloaterAeloPhotoStudio::savePhoto(bool choose)
{
 if(mPhoto.isNull()||mEncoding){status(mEncoding?"A PNG is already being saved.":"Take a photo before saving.");return;}
 if(choose){auto& picker=LLFilePicker::instance();if(!picker.getSaveFile(LLFilePicker::FFSAVE_PNG,"Aelo-photo.png"))return;mCaptureFile=picker.getFirstFile();}
 if(mCaptureFile.empty())return;
 const auto main=LL::WorkQueue::getInstance("mainloop"),worker=LL::WorkQueue::getInstance("General");
 if(!main||!worker){status("The image worker is unavailable. Your captured photo remains in review; retry saving.");return;}
 const auto raw=mPhoto;const auto destination=mCaptureFile;const auto account=mAccount;const auto handle=getHandle();const U64 ticket=++mCaptureGeneration;
 mEncodeCancel=std::make_shared<std::atomic<bool>>(false);const auto cancel=mEncodeCancel;
 mEncoding=main->postTo(worker,[raw,destination,cancel](){
  std::string temporary;
  try{
  if(cancel->load())return false;
  LLPointer<LLImagePNG> png=new LLImagePNG;if(!png->encode(raw,0.f)||cancel->load())return false;
  temporary=destination+".aelo-"+LLUUID::generateNewID().asString()+".tmp";
  if(!png->save(temporary)){LLFile::remove(temporary);return false;}
  if(cancel->load()){LLFile::remove(temporary);return false;}
  bool saved=false;
#if LL_WINDOWS
  auto path=[](const std::string& value){return std::filesystem::path(std::u8string(reinterpret_cast<const char8_t*>(value.data()),value.size()));};
  saved=MoveFileExW(path(temporary).c_str(),path(destination).c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=0;
#else
  saved=LLFile::rename(temporary,destination)==0;
#endif
  if(!saved)LLFile::remove(temporary);return saved;
  }catch(const std::exception&){if(!temporary.empty())LLFile::remove(temporary);return false;}
 },[handle,ticket,account](bool saved){auto* self=dynamic_cast<LLFloaterAeloPhotoStudio*>(handle.get());
  if(!self||ticket!=self->mCaptureGeneration||account!=gAgent.getID())return;
  self->mEncoding=false;self->mEncodeCancel.reset();if(self->mSession)self->status(saved?"PNG saved locally. The original remains in review.":"Could not save this PNG. Your captured original remains in review; choose another location.");});
 status(mEncoding?"Saving PNG in the background…":"Could not queue the PNG. Your captured original remains in review.");
}
bool LLFloaterAeloPhotoStudio::sessionPreview()
{
 if(!mSession||mSubjectPick||mCaptureAt>0.||!getVisible())return false;
 capture(false);
 if(mCaptureAt<=0.)return false;
 // The shared countdown requests a preview, not a local shutter press.
 mSessionPreview=true;mCaptureAt=LLFrameTimer::getElapsedSeconds()+.02;return true;
}
bool AeloPhoto::captureSessionPreview()
{
 auto* studio=dynamic_cast<LLFloaterAeloPhotoStudio*>(LLFloaterReg::findInstance("aelo_photo_studio"));
 return studio&&studio->sessionPreview();
}
void LLFloaterAeloPhotoStudio::collapse(){if(mStudio&&mStudio->active())mStudio->showPage("");else{mDockOpen=false;layoutWorkspace();}gFocusMgr.setKeyboardFocus(nullptr);}
void LLFloaterAeloPhotoStudio::rememberView(LLView* view,bool initial){
 if(!view||view==this)return;
 if(std::any_of(mBeforeViews.begin(),mBeforeViews.end(),[view](const ViewState& state){return state.view.get()==view;}))return;
 ViewState state;state.view=view->getHandle();state.visible=initial&&view->getVisible();state.rect=view->getRect();
 if(auto* floater=dynamic_cast<LLFloater*>(view)){state.floater=true;state.minimized=floater->isMinimized();}
 mBeforeViews.push_back(state);
}
void LLFloaterAeloPhotoStudio::hideWorkspaceViews(bool initial){
 if(!gViewerWindow)return;
 // Hide holders, not their contents: toolbars may refresh their own visibility.
 // Menus, tooltips, progress and modal dialogs retain their native hosts.
 auto& views=mWorkspaceScratch;views.clear();
 for(const char* name:{"topinfo_bar_container","toolbar_view_holder","hint_holder","DebugView","console"}){
  if(auto* view=gViewerWindow->getRootView()->findChild<LLView>(name))views.push_back(view);
 }
 // Keep the layout panel's height stable so existing window positions do not
 // drift when its animation finishes. The workspace itself lives at root size.
 if(auto* status=mStatusContainer.get()){
  status->setMouseOpaque(false);for(auto* child:*status->getChildList())views.push_back(child);
 }
 if(gFloaterView)for(auto* view:*gFloaterView->getChildList()){
  if(view==this)continue;
  if(auto* modal=dynamic_cast<LLModalDialog*>(view);modal&&modal->isModal())continue;
  views.push_back(view);
 }
 // Snapshot the entire set before a parent's visibility can affect dependents.
 for(auto* view:views)rememberView(view,initial);
 for(auto* view:views){
  bool helper=false;S32 depth=0;
  for(auto* current=view;current&&depth++<64;){
   if(std::any_of(mHelpers.begin(),mHelpers.end(),[current](const LLHandle<LLView>& handle){return handle.get()==current;})){helper=true;break;}
   auto* floater=dynamic_cast<LLFloater*>(current);current=floater?floater->getDependee():nullptr;
  }
  if(!helper){
   // Bypass LLFloater's saved-visibility controls while temporarily hiding it.
   if(dynamic_cast<LLFloater*>(view))view->LLView::setVisible(false);else view->setVisible(false);
  }
 }
}
void LLFloaterAeloPhotoStudio::beginWorkspace(){
 if(mWorkspace)return;mWorkspace=true;mDockOpen=mClean=false;mBeforeViews.clear();mHelpers.clear();
 if(auto* focus=dynamic_cast<LLView*>(gFocusMgr.getKeyboardFocus()))mBeforeFocus=focus->getHandle();else mBeforeFocus=LLHandle<LLView>();
 if(auto* parent=getParent())mBeforeParent=parent->getHandle();
 if(auto* status=gViewerWindow->getRootView()->findChild<LLView>("status_bar_container")){mStatusContainer=status->getHandle();mBeforeStatusMouse=status->getMouseOpaque();}
 if(getParent())getParent()->removeChild(this);
 // Below the native main UI: progress, tooltips, menus and modal/helper windows
 // remain above the camera chrome, while the scene canvas spans the whole root.
 gViewerWindow->getRootView()->addChildInBack(this);
 // This workspace is no longer drawn by LLFloaterView. Its phone chrome owns
 // the surface transition; retain no stale floater transform for hit testing.
 finishOriginOpening();
 if(RPPoser::enabled())mPoseOverlay=RPPoser::addStudioCanvas();
 mBeforeHUD=LLPipeline::sShowHUDAttachments;mBeforeUIFeature=gPipeline.hasRenderDebugFeatureMask(LLPipeline::RENDER_DEBUG_FEATURE_UI);
 auto& tools=LLToolMgr::instance();mBeforeToolset=tools.getCurrentToolset();mBeforeTool=mBeforeToolset?mBeforeToolset->getSelectedTool():nullptr;
 hideWorkspaceViews(true);
 if(gBasicToolset){tools.setCurrentToolset(gBasicToolset);gBasicToolset->selectFirstTool();mWorkspaceTool=gBasicToolset->getSelectedTool();}
 gFocusMgr.setKeyboardFocus(nullptr);setCanDrag(false);setCanResize(false);setBorderVisible(false);setBackgroundVisible(false);
 getChild<LLCheckBoxCtrl>("workspace_huds")->setValue(gSavedSettings.getBOOL("AeloPhotoShowHUDs"));
 gSavedSettings.setBOOL("AeloPhotoHideTags",true);
 updateWorkspace();
}
void LLFloaterAeloPhotoStudio::restoreWorkspace(){
 if(!mWorkspace)return;mWorkspace=false;
 const bool sameAccount=gAgent.getID()==mAccount;
 if(auto* parent=mBeforeParent.get();parent&&getParent()!=parent){if(getParent())getParent()->removeChild(this);parent->addChild(this);}
 if(auto* status=mStatusContainer.get())status->setMouseOpaque(mBeforeStatusMouse);
 mBeforeParent=mStatusContainer=LLHandle<LLView>();
 if(sameAccount&&mBeforeToolset&&LLToolMgr::instanceExists()){
  LLToolMgr::instance().setCurrentToolset(mBeforeToolset);if(mBeforeTool)mBeforeToolset->selectTool(mBeforeTool);
 }
 // Visibility is recorded once, before hiding. Repeated frames never replace it.
 // Parents must restore first; LLFloater::setVisible also changes dependents.
 auto depth=[](const ViewState& state){S32 count=0;std::set<LLFloater*> seen;auto* floater=dynamic_cast<LLFloater*>(state.view.get());
  while(floater&&floater->getDependee()&&seen.insert(floater).second){++count;floater=floater->getDependee();}return count;};
 std::stable_sort(mBeforeViews.begin(),mBeforeViews.end(),[&](const ViewState& a,const ViewState& b){return depth(a)<depth(b);});
 for(const auto& state:mBeforeViews)if(auto* view=state.view.get()){
  if(auto* floater=dynamic_cast<LLFloater*>(view);state.floater&&floater){
   if(sameAccount){floater->setMinimized(state.minimized);floater->setShape(state.rect);}
  }
  view->setVisible(sameAccount&&state.visible);
 }
 mBeforeViews.clear();mHelpers.clear();mWorkspaceScratch.clear();
 LLPipeline::sShowHUDAttachments=mBeforeHUD;
 if(gPipeline.hasRenderDebugFeatureMask(LLPipeline::RENDER_DEBUG_FEATURE_UI)!=mBeforeUIFeature)LLPipeline::toggleRenderDebugFeature(LLPipeline::RENDER_DEBUG_FEATURE_UI);
 mBeforeToolset=nullptr;mBeforeTool=mWorkspaceTool=nullptr;
 if(sameAccount&&LLModalDialog::activeCount()==0){
  if(auto* view=mBeforeFocus.get();view&&view->isInVisibleChain()){if(auto* control=dynamic_cast<LLUICtrl*>(view))control->setFocus(true);}
  else gFocusMgr.setKeyboardFocus(nullptr);
 }
 mBeforeFocus=LLHandle<LLView>();
 if(gViewerWindow)gViewerWindow->updateWorldViewRect();
}
void LLFloaterAeloPhotoStudio::selectPage(const std::string& name,bool open){
 const auto key=name.find("tab_")==0?name:"tab_"+name;
 if(!getChild<LLTabContainer>("studio_tabs")->selectTabByName(key))return;
 if(open){AeloFlycam::setNavigation(false);if(mSubjectPick){mSubjectPick=0;choosingSubject=false;rebuildSubjects();}mDockOpen=true;mClean=false;}
 const std::string id=key.substr(4);mReturnPage=id;
 if(open&&id=="camera"){const auto state=AeloFlycam::capture();getChild<LLSpinCtrl>("lens_mm")->setValue(12./std::tan(state["fov"].asReal()/2.));getChild<LLSpinCtrl>("roll")->setValue(state["roll"].asReal()*RAD_TO_DEG);getChild<LLSpinCtrl>("focus_distance")->setValue(state["focus_distance"]);}
 const std::map<std::string,std::string> labels{{"camera","Camera"},{"posing","Pose"},{"composition","Frame"},{"lighting","Light"},{"effects","Effects"},{"scenes","Scenes"},{"output","Export"}};
 auto found=labels.find(id);if(found!=labels.end())getChild<LLTextBox>("heading")->setText(found->second);
 for(const auto& entry:labels)getChild<LLButton>("workspace_"+entry.first)->setToggleState(entry.first==id&&mDockOpen);
 if(mStudio&&mStudio->active())mStudio->legacyPage(id,open);
 layoutWorkspace();
}
void LLFloaterAeloPhotoStudio::showHelper(const std::string& name,const LLSD& key){
 if(!mSession)return;AeloFlycam::setNavigation(false);
 if(mStudio&&(name=="aurexa_environment"||name=="aelo_weather"||name=="env_adjust_snapshot"))mStudio->cancelEnvironment();
 auto* helper=LLFloaterReg::getInstance(name);if(!helper)return;rememberView(helper,false);
 if(!std::any_of(mHelpers.begin(),mHelpers.end(),[helper](const LLHandle<LLView>& handle){return handle.get()==helper;}))mHelpers.push_back(static_cast<LLView*>(helper)->getHandle());
 LLFloaterReg::showInstance(name,key);
}
void LLFloaterAeloPhotoStudio::setCleanView(bool clean)
{
    if (clean && !mClean) hiddenAt = LLFrameTimer::getElapsedSeconds();
    mClean = clean;
    layoutWorkspace();
    if (clean) gFocusMgr.setKeyboardFocus(nullptr);
}

void LLFloaterAeloPhotoStudio::layoutWorkspace(){
 if(!mWorkspace||!getParent())return;
 if(mStudio&&mStudio->active()){mStudio->layout();mWorkspaceBounds=getParent()->getLocalRect();return;}
 const auto bounds=getParent()->getLocalRect();if(getRect()!=bounds)setShape(bounds);
 const auto plan=AeloPhotoPolicy::workspace(bounds.getWidth(),bounds.getHeight(),mDockOpen,mClean);
 if(auto* canvas=mPoseOverlay.get()){
  const bool show=!mClean&&!mSubjectPick&&mReturnPage=="posing";
  if(!show&&gFocusMgr.childHasMouseCapture(canvas))gFocusMgr.setMouseCapture(nullptr);
  canvas->setVisible(show);
 }
 auto place=[this](const char* id,const AeloPhotoPolicy::Frame& rect){getChild<LLView>(id)->setShape(LLRect(rect.left,rect.bottom+rect.height,rect.left+rect.width,rect.bottom));};
 place("workspace_topbar",plan.top);place("workspace_capturebar",plan.bottom);place("workspace_rail",plan.rail);place("settings_dock",plan.dock);place("workspace_restore",plan.restore);
 getChild<LLView>("workspace_topbar")->setVisible(!mClean);getChild<LLView>("workspace_capturebar")->setVisible(!mClean);
 getChild<LLView>("workspace_rail")->setVisible(plan.showRail);getChild<LLView>("settings_dock")->setVisible(plan.showDock);getChild<LLView>("workspace_restore")->setVisible(false); // keys bring the controls back
 const S32 width=bounds.getWidth(),top=plan.top.height,bottom=plan.bottom.height;
 if(plan.compact){
  place("workspace_brand",{16,top-34,width-32,26});
  const S32 button=(width-48)/3;
  place("workspace_clean",{16,10,button,32});place("workspace_controls",{24+button,10,button,32});place("exit",{32+2*button,10,button,32});
  place("status",{16,bottom-54,width-32,40});const S32 half=(width-48)/2;
  place("preview_capture",{16,12,half,34});place("capture",{32+half,12,half,34});
 }else{
  place("workspace_brand",{16,14,width-428,28});place("workspace_clean",{width-408,12,112,32});place("workspace_controls",{width-284,12,104,32});place("exit",{width-168,12,152,32});
  place("status",{16,18,width-316,38});place("preview_capture",{width-284,20,112,34});place("capture",{width-160,20,144,34});
 }
 place("heading",{12,plan.dock.height-42,plan.dock.width-104,28});place("collapse",{plan.dock.width-88,plan.dock.height-42,76,28});
 place("studio_tabs",{12,12,plan.dock.width-24,llmax(1,plan.dock.height-68)});
 const S32 gap=llmin(8,plan.rail.height/14),height=llmin(40,(plan.rail.height-6*gap)/7);S32 row=0;
 for(const char* id:{"camera","posing","composition","lighting","effects","scenes","output"}){
  const auto name="workspace_"+std::string(id);place(name.c_str(),{0,plan.rail.height-height-row*(height+gap),plan.rail.width,height});++row;
 }
 const S32 restoreWidth=plan.restore.width;place("workspace_show",{8,6,restoreWidth-124,32});place("exit_clean",{restoreWidth-108,6,100,32});
}
void LLFloaterAeloPhotoStudio::updateWorkspace(){
 if(!mSession||!mWorkspace||capturing)return;
 if(mAccount!=gAgent.getID()||!gAgent.getRegion()||mRegion!=gAgent.getRegion()->getRegionID()||!AeloFlycam::active()){
  restoreSession();setVisible(false);return;
 }
 hideWorkspaceViews(false);setCanDrag(false);setCanResize(false);
 if(mWorkspaceTool&&gBasicToolset&&!LLToolMgr::instance().usingTransientTool()){
  auto& tools=LLToolMgr::instance();if(tools.getCurrentToolset()!=gBasicToolset||gBasicToolset->getSelectedTool()!=mWorkspaceTool){tools.setCurrentToolset(gBasicToolset);gBasicToolset->selectTool(mWorkspaceTool);}
 }
 if(LLModalDialog::activeCount()==0&&!getVisible())setVisible(true);
 {
  // Your HUDs, as you left them last time. They are drawn after the photo is read, so they are never in it.
  const bool huds=getChild<LLCheckBoxCtrl>("workspace_huds")->getValue().asBoolean();
  LLPipeline::sShowHUDAttachments=huds;
  if(gSavedSettings.getBOOL("AeloPhotoShowHUDs")!=huds)gSavedSettings.setBOOL("AeloPhotoShowHUDs",huds);
 }
 if(!gPipeline.hasRenderDebugFeatureMask(LLPipeline::RENDER_DEBUG_FEATURE_UI))LLPipeline::toggleRenderDebugFeature(LLPipeline::RENDER_DEBUG_FEATURE_UI);
 if(getParent()&&getParent()->getLocalRect()!=mWorkspaceBounds){layoutWorkspace();mWorkspaceBounds=getParent()->getLocalRect();}
 if(mStudio&&mStudio->active())mStudio->update();
}
bool LLFloaterAeloPhotoStudio::handleScrollWheel(S32 x,S32 y,S32 clicks){
 return LLPanel::handleScrollWheel(x,y,clicks);
}
bool LLFloaterAeloPhotoStudio::postBuild(){
 for(const char* page:{"camera","posing","composition","lighting","effects","scenes","output"}){
  const std::string name=page;getChild<LLButton>("workspace_"+name)->setClickedCallback([this,name](LLUICtrl*,const LLSD&){selectPage(name);});
 }
 getChild<LLButton>("workspace_controls")->setClickedCallback([this](LLUICtrl*,const LLSD&){mDockOpen=!mDockOpen;mClean=false;layoutWorkspace();});
 getChild<LLButton>("workspace_clean")->setClickedCallback([this](LLUICtrl*,const LLSD&){setCleanView(true);});
 getChild<LLButton>("workspace_show")->setClickedCallback([this](LLUICtrl*,const LLSD&){setCleanView(false);});
 getChild<LLButton>("exit_clean")->setClickedCallback([this](LLUICtrl*,const LLSD&){closeFloater();});
 auto* preview=new PhotoPreview;preview->setName("photo_preview_surface");preview->setRect(getChild<LLPanel>("photo_preview")->getLocalRect());preview->setFollowsAll();
 preview->texture=[this](){return mPreview.get();};preview->region=[this](){return mPreviewUV;};preview->aspect=[this](){return mPreviewAspect;};getChild<LLPanel>("photo_preview")->addChild(preview);
 getChild<LLComboBox>("scenes")->setCommitCallback([this](LLUICtrl* c,const LLSD&){getChild<LLLineEditor>("scene_name")->setText(c->getValue().asString());refresh();});
 getChild<LLButton>("apply_lens")->setClickedCallback([this](LLUICtrl*,const LLSD&){applyLens();});
 for(const char* id:{"lens_mm","roll","focus_distance"})getChild<LLSpinCtrl>(id)->setCommitCallback([this,id](LLUICtrl*,const LLSD&){if(std::string(id)=="focus_distance"){focusLocked=false;manualFocus=true;getChild<LLCheckBoxCtrl>("focus_lock")->setValue(false);}applyLens();});
 getChild<LLButton>("level_roll")->setClickedCallback([this](LLUICtrl*,const LLSD&){getChild<LLSpinCtrl>("roll")->setValue(0.f);applyLens();});
 getChild<LLButton>("flycam")->setClickedCallback([this](LLUICtrl*,const LLSD&){if(AeloFlycam::navigating()){AeloFlycam::setNavigation(false);selectPage("camera");}else startFraming("camera");});
 getChild<LLButton>("scene_setup")->setClickedCallback([this](LLUICtrl*,const LLSD&){startFraming("scenes");});
 getChild<LLButton>("open_photo_vault")->setClickedCallback([this](LLUICtrl*,const LLSD&){
  showHelper("aelo_inventory_flow",LLSD().with("photo_vault",true));
 });
 getChild<LLButton>("standard_snapshot")->setClickedCallback([this](LLUICtrl*,const LLSD&){
  if(getChild<LLCheckBoxCtrl>("cutout")->getValue().asBoolean()){selectPage("output");status("Use Transparent PNG here. Standard sharing tools export a full-scene photo.");return;}
  showHelper("snapshot");
 });
 getChild<LLButton>("focus_self")->setClickedCallback([this](LLUICtrl*,const LLSD&){
  auto* avatar=gObjectList.findObject(gAgent.getID());if(!avatar){status("Wait for your avatar to finish loading.");return;}
  focusObject=gAgent.getID();focusLocked=true;getChild<LLCheckBoxCtrl>("focus_lock")->setValue(true);
  AeloPhoto::stop();auto state=AeloFlycam::capture();LLVector3d target=gAgent.getPosGlobalFromAgent(avatar->getRenderPosition());AeloPhoto::focusTarget(target);
  auto position=ll_vector3d_from_sd(state["position"]);auto delta=target-position;F64 distance=delta.length();
  if(distance<.2){position=target-LLVector3d(2,0,0);delta=target-position;distance=2.;}
  state["position"]=ll_sd_from_vector3d(position);state["yaw"]=std::atan2(delta.mdV[1],delta.mdV[0]);state["pitch"]=F64(AeloFlycamPolicy::pitch(F32(std::asin(llclamp(delta.mdV[2]/distance,-1.,1.)))));state["focus_distance"]=distance;
  status(AeloFlycam::restore(state)?"Focused on your avatar. Orbit controls now move around this point.":"Camera control is unavailable right now.");
 });
 getChild<LLButton>("focus_everyone")->setClickedCallback([this](LLUICtrl*,const LLSD&){status(AeloPhoto::focusEveryone());});
 getChild<LLButton>("focus_selected")->setClickedCallback([this](LLUICtrl*,const LLSD&){
  auto selection=LLSelectMgr::instance().getSelection();LLViewerObject* chosen=nullptr;for(auto it=selection->begin();it!=selection->end();++it)if(auto* object=(*it)->getObject()){chosen=object;break;}
  if(!chosen&&subjects.size()==1)chosen=gObjectList.findObject(*subjects.begin());
  if(!chosen){status("Select an object in the world or choose one isolated subject first.");return;}focusObject=chosen->getID();focusLocked=true;getChild<LLCheckBoxCtrl>("focus_lock")->setValue(true);
  LLVector3d target;if(!AeloPhoto::focusTarget(target))return;auto state=AeloFlycam::capture();const auto delta=target-ll_vector3d_from_sd(state["position"]);const F64 distance=delta.length();if(distance<=.1)return;
  state["yaw"]=std::atan2(delta.mdV[1],delta.mdV[0]);state["pitch"]=F64(AeloFlycamPolicy::pitch(F32(std::asin(llclamp(delta.mdV[2]/distance,-1.,1.)))));state["focus_distance"]=distance;AeloPhoto::stop();status(AeloFlycam::restore(state)?"Subject focused. Enable camera following to keep it centered.":"Camera control is unavailable.");
 });
 for(const auto& entry:std::vector<std::pair<std::string,LLVector3>>{{"orbit_left",{1,0,0}},{"orbit_right",{-1,0,0}},{"orbit_up",{0,1,0}},{"orbit_down",{0,-1,0}},{"zoom_in",{0,0,-1}},{"zoom_out",{0,0,1}}}){
  const auto direction=entry.second;auto* button=getChild<LLButton>(entry.first);
  button->setClickedCallback([direction](LLUICtrl*,const LLSD&){AeloPhoto::stop();AeloFlycam::orbit(direction.mV[0]*.06f,direction.mV[1]*.04f,direction.mV[2]*.06f);});
  button->setHeldDownCallback([direction](LLUICtrl*,const LLSD&){AeloPhoto::stop();const F32 dt=llclamp(LLFrameTimer::getFrameDeltaTimeF32(),0.f,.1f);AeloFlycam::orbit(direction.mV[0]*dt,direction.mV[1]*dt,direction.mV[2]*dt);});
 }
 for(const char* id:{"resolution","image_height"})getChild<LLSpinCtrl>(id)->setCommitCallback([this](LLUICtrl*,const LLSD&){syncAspect();});
 getChild<LLComboBox>("aspect")->setValue("square");getChild<LLComboBox>("aspect")->setCommitCallback([this](LLUICtrl*,const LLSD&){syncAspect();});
 getChild<LLComboBox>("grid_kind")->setValue("thirds");getChild<LLComboBox>("isolation_subject")->setValue("self");
 getChild<LLButton>("show_only")->setClickedCallback([](LLUICtrl*,const LLSD&){LLFloaterReg::showInstance("aurexa_visibility");});
 getChild<LLCheckBoxCtrl>("cutout")->setCommitCallback([this](LLUICtrl*,const LLSD&){isolate();});
 getChild<LLButton>("add_subject")->setClickedCallback([this](LLUICtrl*,const LLSD&){const auto id=getChild<LLComboBox>("isolation_subject")->getValue().asString();addSubject(gObjectList.findObject(id=="self"?gAgent.getID():LLUUID(id)),false);});
 getChild<LLCheckBoxCtrl>("keep_self")->setCommitCallback([this](LLUICtrl* c,const LLSD&){excludedSubjects.erase(gAgent.getID());if(c->getValue().asBoolean())subjects.insert(gAgent.getID());else subjects.erase(gAgent.getID());isolate();});
 getChild<LLCheckBoxCtrl>("keep_attachments")->setCommitCallback([this](LLUICtrl*,const LLSD&){isolate();});
 getChild<LLButton>("use_selection")->setClickedCallback([this](LLUICtrl*,const LLSD&){auto selection=LLSelectMgr::instance().getSelection();bool any=false;for(auto it=selection->begin();it!=selection->end();++it)if(auto* object=(*it)->getObject()){any=addSubject(object,false,false)||any;}if(any){getChild<LLCheckBoxCtrl>("cutout")->setValue(true);isolate();}else status("Select objects first or use Pick in world.");});
 for(const auto& entry:std::vector<std::pair<std::string,S32>>{{"pick_subject",1},{"exclude_subject",2}}){const auto mode=entry.second;getChild<LLButton>(entry.first)->setClickedCallback([this,mode](LLUICtrl*,const LLSD&){AeloFlycam::setNavigation(false);mCaptureAt=0.;if(mStudio)mStudio->captured(false);mSubjectPick=mode;choosingSubject=true;rebuildSubjects();mDockOpen=false;mClean=false;layoutWorkspace();gFocusMgr.setKeyboardFocus(nullptr);status(mode==1?"Full scene shown for picking. Click a person or object to keep it. Capture waits until picking ends.":"Full scene shown for picking. Click an object or attachment to hide it. Esc cancels.");});}
 getChild<LLButton>("remove_subject")->setClickedCallback([this](LLUICtrl*,const LLSD&){for(auto* row:getChild<LLScrollListCtrl>("subject_list")->getAllSelected()){const auto id=row->getValue().asUUID();subjects.erase(id);excludedSubjects.erase(id);}isolate();});
 getChild<LLButton>("reset_subjects")->setClickedCallback([this](LLUICtrl*,const LLSD&){subjects.clear();subjects.insert(gAgent.getID());excludedSubjects.clear();getChild<LLCheckBoxCtrl>("keep_attachments")->setValue(true);isolate();});
 getChild<LLButton>("pose_start")->setClickedCallback([this](LLUICtrl*,const LLSD&){
  auto& pose=AurexaPose::session();if(pose.target.notNull()&&pose.target!=gAgent.getID()){status("End the other avatar's pose session before posing yourself here.");return;}
  if(pose.target.isNull()){if(!AurexaPose::start(gAgent.getID())){status(pose.message);return;}mOwnPose=true;mPoseGeneration=pose.generation;}
  poseControls();status(RPPoser::enabled()?"Select a joint on your avatar. Drag a colored ring to rotate or switch to Move. Alt-drag orbits the camera.":"Local pose started. Select a joint and adjust its rotation.");
 });
 getChild<LLButton>("pose_stop")->setClickedCallback([this](LLUICtrl*,const LLSD&){if(mOwnPose&&AurexaPose::session().generation==mPoseGeneration)AurexaPose::stop();mOwnPose=false;poseControls();});
 getChild<LLComboBox>("pose_bone")->setCommitCallback([this](LLUICtrl* c,const LLSD&){auto& pose=AurexaPose::session();if(pose.target==gAgent.getID()&&pose.bones.count(c->getValue().asString())){pose.selected=c->getValue().asString();poseControls();}});
 for(const char* id:{"pose_rotate","pose_move"})getChild<LLButton>(id)->setClickedCallback([this,move=std::string(id)=="pose_move"](LLUICtrl*,const LLSD&){
  auto& pose=AurexaPose::session();if(pose.target!=gAgent.getID()||pose.bones.empty())return;
  pose.move=move;poseControls();
 });
 for(const char* id:{"pose_x","pose_y","pose_z"})getChild<LLSliderCtrl>(id)->setCommitCallback([this](LLUICtrl*,const LLSD&){if(AurexaPose::session().target!=gAgent.getID())return;AurexaPose::checkpoint();AurexaPose::edit(LLVector3(F32(getChild<LLSliderCtrl>("pose_x")->getValue().asReal()),F32(getChild<LLSliderCtrl>("pose_y")->getValue().asReal()),F32(getChild<LLSliderCtrl>("pose_z")->getValue().asReal())));});
 getChild<LLButton>("pose_undo")->setClickedCallback([this](LLUICtrl*,const LLSD&){if(AurexaPose::session().target==gAgent.getID()){AurexaPose::undo();poseControls();}});
 // Whole-pose tools, as in Pose Studio.
 const auto posing=[](){return AurexaPose::session().target==gAgent.getID()&&!AurexaPose::session().bones.empty();};
 getChild<LLButton>("pose_mirror_all")->setClickedCallback([this,posing](LLUICtrl*,const LLSD&){if(!posing()){status("Start posing your avatar first.");return;}AurexaPose::mirrorPose();poseControls();status(AurexaPose::session().message);});
 getChild<LLButton>("pose_look")->setClickedCallback([this,posing](LLUICtrl*,const LLSD&){if(!posing()){status("Start posing your avatar first.");return;}status(AurexaPose::lookAtCamera()?"Your head now turns toward the camera.":"Look at camera needs a head joint.");poseControls();});
 getChild<LLButton>("pose_ground")->setClickedCallback([this,posing](LLUICtrl*,const LLSD&){if(!posing()){status("Start posing your avatar first.");return;}AurexaPose::checkpoint();status(AurexaPose::groundPose()?"Your pose now rests on the floor.":"No floor found under your pose.");poseControls();});
 getChild<LLComboBox>("pose_hands")->setCommitCallback([this,posing](LLUICtrl* ctrl,const LLSD&){if(!posing()){status("Start posing your avatar first.");return;}AurexaPose::handPreset(ctrl->getValue().asString(),-1);status(AurexaPose::session().message);poseControls();});
 getChild<LLCheckBoxCtrl>("pose_symmetric")->setCommitCallback([](LLUICtrl* ctrl,const LLSD&){AurexaPose::session().symmetric=ctrl->getValue().asBoolean();});
 getChild<LLButton>("pose_reset")->setClickedCallback([this](LLUICtrl*,const LLSD&){if(AurexaPose::session().target==gAgent.getID()){AurexaPose::checkpoint();AurexaPose::reset(false);poseControls();}});
 getChild<LLCheckBoxCtrl>("freeze_avatars")->setCommitCallback([this](LLUICtrl* c,const LLSD&){mPausedAvatars.clear();if(c->getValue().asBoolean())for(auto* character:LLCharacter::sInstances)if(auto* avatar=dynamic_cast<LLVOAvatar*>(character))if(!avatar->isDead())mPausedAvatars.push_back(avatar->requestPause());});
 for(const auto* key:lookKeys)if(auto* control=findChild<LLUICtrl>(key))if(auto setting=gSavedSettings.getControl(key)){
  control->setValue(setting->getValue());const std::string name=key;
  if(name=="AurexaEffectsCompare"||name=="AurexaCreatorPhotoGuides"||name=="AeloPhotoHideTags")continue;
  control->setCommitCallback([name](LLUICtrl* ctrl,const LLSD&){if(auto setting=gSavedSettings.getControl(name))setting->setValue(ctrl->getValue());if(name.find("Aurexa")==0){gSavedSettings.setBOOL("AurexaGraphicsEnabled",true);gSavedSettings.setF32("AurexaGraphicsStrength",1.f);gSavedSettings.setBOOL("AurexaEffectsCompare",false);if(gGLManager.mGLVersion>4.05f)gSavedSettings.setBOOL("RenderHDREnabled",true);}});
 }
 getChild<LLButton>("apply_look")->setClickedCallback([this](LLUICtrl*,const LLSD&){gSavedSettings.setString("AurexaEffectsLUT",getChild<LLComboBox>("look")->getValue().asString());gSavedSettings.setF32("AurexaEffectsLUTStrength",.8f);getChild<LLUICtrl>("AurexaEffectsLUTStrength")->setValue(.8f);gSavedSettings.setBOOL("AurexaGraphicsEnabled",true);gSavedSettings.setF32("AurexaGraphicsStrength",1.f);gSavedSettings.setBOOL("AurexaEffectsCompare",false);if(gGLManager.mGLVersion>4.05f)gSavedSettings.setBOOL("RenderHDREnabled",true);status("Palette added. Adjust its strength and combine it with the other effect sliders.");});
 for(const auto& entry:std::vector<std::pair<std::string,LLUUID>>{{"light_day",LLEnvironment::KNOWN_SKY_MIDDAY},{"light_sunset",LLEnvironment::KNOWN_SKY_SUNSET},{"light_night",LLEnvironment::KNOWN_SKY_MIDNIGHT}}){
  const auto asset=entry.second;getChild<LLButton>(entry.first)->setClickedCallback([this,asset](LLUICtrl*,const LLSD&){
   if(AurexaRLV::blocked("setenv")){status("Environment changes are restricted.");return;}if(mStudio)mStudio->cancelEnvironment();
   const U64 ticket=++mLookRequest;const auto handle=getHandle();const auto account=mAccount;const auto region=mRegion;
   LLSettingsVOBase::getSettingsAsset(asset,[handle,ticket,account,region](LLUUID,LLSettingsBase::ptr_t settings,S32 code,LLExtStat){
    auto* self=dynamic_cast<LLFloaterAeloPhotoStudio*>(handle.get());if(!self||!self->mSession||ticket!=self->mLookRequest||account!=gAgent.getID()||!gAgent.getRegion()||region!=gAgent.getRegion()->getRegionID())return;
    if(AurexaRLV::blocked("setenv")){self->status("Environment changes are restricted.");return;}
    if(code||!settings){self->status("Lighting could not load. The current sky is unchanged.");return;}
    auto& env=LLEnvironment::instance();env.setEnvironment(LLEnvironment::ENV_LOCAL,settings);env.setSelectedEnvironment(LLEnvironment::ENV_LOCAL,LLEnvironment::TRANSITION_INSTANT);self->status("Personal lighting applied. Your original environment is kept for exit.");
   });
  });
 }
 getChild<LLButton>("light_shared")->setClickedCallback([this](LLUICtrl*,const LLSD&){if(AurexaRLV::blocked("setenv")){status("Environment changes are restricted.");return;}++mLookRequest;LLEnvironment::instance().setSharedEnvironment();});
 for(const auto& entry:std::vector<std::pair<std::string,std::string>>{{"controller_setup","aelo_flycam"},{"classic_camera","camera"},{"advanced_pose","aurexa_pose"},{"lighting","aurexa_environment"},{"sky_tune","env_adjust_snapshot"},{"graphics","aurexa_experience"},{"shared_photo","aelo_photo_session"},{"weather_studio","aelo_weather"}}){const auto target=entry.second;getChild<LLButton>(entry.first)->setClickedCallback([this,target](LLUICtrl*,const LLSD&){if(target=="env_adjust_snapshot"&&AurexaRLV::blocked("setenv")){status("Environment changes are restricted.");return;}if(target=="camera"){closeFloater();LLFloaterReg::showInstance(target);}else showHelper(target,target=="aurexa_experience"?LLSD("graphics"):LLSD());});}
 getChild<LLButton>("save")->setClickedCallback([this](LLUICtrl*,const LLSD&){saveFrame();});getChild<LLButton>("recall")->setClickedCallback([this](LLUICtrl*,const LLSD&){recall();});
 getChild<LLButton>("legacy_bookmarks")->setClickedCallback([this](LLUICtrl*,const LLSD&){closeFloater();LLFloaterReg::showInstance("aurexa_creator",LLSD(5));});
 getChild<LLButton>("play")->setClickedCallback([this](LLUICtrl*,const LLSD&){play();});getChild<LLButton>("pause")->setClickedCallback([](LLUICtrl*,const LLSD&){AeloPhoto::pause();});getChild<LLButton>("stop")->setClickedCallback([](LLUICtrl*,const LLSD&){AeloPhoto::stop();});
 getChild<LLButton>("remove")->setClickedCallback([this](LLUICtrl*,const LLSD&){auto all=scenes();const auto name=title(this);const S32 i=getChild<LLComboBox>("frames")->getValue().asInteger();if(!all.has(name)||i<0||i>=all[name]["frames"].size())return;AeloPhoto::stop();all[name]["frames"].erase(i);if(all[name]["frames"].size()==0)all.erase(name);store(all);refresh();status("Viewpoint removed.");});
 for(const auto* name:{"import","export"})getChild<LLButton>(name)->setClickedCallback([this,name](LLUICtrl*,const LLSD&){transfer(std::string(name)=="import");});
 getChild<LLButton>("capture")->setClickedCallback([this](LLUICtrl*,const LLSD&){capture(true);});getChild<LLButton>("preview_capture")->setClickedCallback([this](LLUICtrl*,const LLSD&){capture(false);});
 getChild<LLButton>("collapse")->setClickedCallback([this](LLUICtrl*,const LLSD&){collapse();});getChild<LLButton>("exit")->setClickedCallback([this](LLUICtrl*,const LLSD&){closeFloater();});
 return true;
}
void LLFloaterAeloPhotoStudio::onOpen(const LLSD& key){
 LLFloater::onOpen(key);setMinimized(false);
 if(mSession&&(mAccount!=gAgent.getID()||!gAgent.getRegion()||mRegion!=gAgent.getRegion()->getRegionID()))restoreSession();
 if(!mSession&&gAgent.getRegion()){
  mPhoneRequested=gSavedSettings.getBOOL("RPPhotoStudioEnabled")&&key.asString()!="classic";
  if(mPhoneRequested){if(!mStudio)mStudio=std::make_unique<RPPhotoStudio::Controller>(*this);mPhoneRequested=mStudio->begin();}
  if(mAccount!=gAgent.getID()){mPhoto=nullptr;mPreview=nullptr;}
  mAccount=gAgent.getID();mRegion=gAgent.getRegion()->getRegionID();mBeforeLook=LLSD::emptyMap();for(const char* name:lookKeys)if(auto setting=gSavedSettings.getControl(name))mBeforeLook[name]=setting->getValue();
  auto& env=LLEnvironment::instance();mBeforeEnvironment=env.getSelectedEnvironment();
  mBeforeSky=env.getEnvironmentFixedSky(LLEnvironment::ENV_LOCAL);if(mBeforeSky)mBeforeSky=mBeforeSky->buildClone();
  mBeforeWater=env.getEnvironmentFixedWater(LLEnvironment::ENV_LOCAL);if(mBeforeWater)mBeforeWater=mBeforeWater->buildClone();
  mBeforeDay=env.getEnvironmentDay(LLEnvironment::ENV_LOCAL);if(mBeforeDay)mBeforeDay=mBeforeDay->buildClone();
  mBeforeDayLength=env.getEnvironmentDayLength(LLEnvironment::ENV_LOCAL);mBeforeDayOffset=env.getEnvironmentDayOffset(LLEnvironment::ENV_LOCAL);
  mBeforeCamera=AeloFlycam::capture();mWasFlycam=AeloFlycam::active();mBeforeMouseLook=AeloFlycam::mouseLooking();mBeforeNavigation=AeloFlycam::navigating();
  mRestoreNativeView=RPPoser::enabled()||mPhoneRequested;
  if(mRestoreNativeView)mBeforeNativeView=gAgentCamera.capturePhotoView();
  if(!mWasFlycam&&!AeloFlycam::start(false,true)){if(mStudio)mStudio->finish();LLSD args;args["MESSAGE"]="Camera Mode is unavailable during teleport, avatar editing or joystick camera override. Finish that action and reopen Camera Mode.";LLNotificationsUtil::add("GenericAlert",args);setVisible(false);return;}
  mSession=studioActive=true;manualFocus=false;autoHave=false;nextAutoFocus=0.;heldHead.setNull();blurOffered=false;phoneStudio=mPhoneRequested;AeloFlycam::setNavigation(false);choosingSubject=false;mSubjectPick=0;if(!AurexaVisibility::active()){subjects.clear();excludedSubjects.clear();}getChild<LLCheckBoxCtrl>("keep_attachments")->setValue(true);
  getChild<LLCheckBoxCtrl>("cutout")->setValue(AurexaVisibility::active());getChild<LLCheckBoxCtrl>("keep_self")->setValue(AurexaVisibility::category(AurexaVisibilityPolicy::MyAvatar)||subjects.count(gAgent.getID())!=0);getChild<LLCheckBoxCtrl>("keep_look")->setValue(false);getChild<LLCheckBoxCtrl>("freeze_avatars")->setValue(false);
  auto* subject=getChild<LLComboBox>("isolation_subject");subject->removeall();subject->add("My avatar and all attachments",LLSD("self"));
  for(S32 i=0;i<gObjectList.getNumObjects();++i)if(auto* object=gObjectList.getObject(i))if(object->isAvatar()&&!object->isDead()&&object->getID()!=gAgent.getID()){
   LLAvatarName name;const std::string label=LLAvatarNameCache::get(object->getID(),&name)?name.getCompleteName():object->getID().asString();subject->add("Avatar · "+label,LLSD(object->getID().asString()));
  }
  subject->setValue("self");
  focusObject.setNull();focusLocked=followSubject=false;getChild<LLCheckBoxCtrl>("focus_lock")->setValue(false);getChild<LLCheckBoxCtrl>("follow_target")->setValue(false);
  gSavedSettings.setBOOL("AurexaCreatorPhotoGuides",true);
  const auto state=AeloFlycam::capture();getChild<LLSpinCtrl>("lens_mm")->setValue(12./std::tan(state["fov"].asReal()/2.));getChild<LLSpinCtrl>("roll")->setValue(state["roll"].asReal()*RAD_TO_DEG);getChild<LLSpinCtrl>("focus_distance")->setValue(state["focus_distance"]);
  for(const char* name:lookKeys)if(auto* control=findChild<LLUICtrl>(name))if(auto setting=gSavedSettings.getControl(name))control->setValue(setting->getValue());
  getChild<LLComboBox>("look")->setValue(gSavedSettings.getString("AurexaEffectsLUT"));
  beginWorkspace();refreshSubjects();status("Snapshot ready. Free camera is off. Enable it in Camera when you want WASD / mouse movement.");
 }
 if(!mSession){LLSD args;args["MESSAGE"]="Sign in and wait for a region before starting Camera Mode.";LLNotificationsUtil::add("GenericAlert",args);setVisible(false);return;}
 refresh();poseControls();syncAspect();selectPage(key.asString()=="photo_session"?"scenes":key.asString()=="classic"?"camera":key.isString()?key.asString():"camera");layoutWorkspace();
 if(mStudio&&mStudio->active()){mStudio->ready();const auto page=key.asString();if(page=="lighting")mStudio->showPage("windlight");else if(page=="effects"||page=="output"||page=="posing"||page=="scenes")mStudio->showPage(page);}
 if(key.asString()=="photo_session")showHelper("aelo_photo_session");
}
void LLFloaterAeloPhotoStudio::restoreSession(bool disconnecting){
 if(!mSession){if(mStudio)mStudio->finish();return;}
 const bool sameAccount=gAgent.getID()==mAccount;
 const bool same=sameAccount&&gAgent.getRegion()&&gAgent.getRegion()->getRegionID()==mRegion&&
                 gAgent.getTeleportState()==LLAgent::TELEPORT_NONE;
 const bool cameraAvailable=!disconnecting&&LLViewerCamera::instanceExists()&&sameAccount&&gAgent.getRegion();
 const bool phone=mStudio&&mStudio->active(),keepView=cameraAvailable&&same&&phone&&mStudio->keepingView();
 // A disconnect restores settings, not a viewpoint. The destructor can run
 // after LLViewerCamera has been deleted, so never capture a camera just to exit.
 LLAgentCamera::PhotoView keptView;
 if(keepView){keptView=gAgentCamera.capturePhotoView();const auto camera=AeloFlycam::capture();const F64 yaw=camera["yaw"].asReal(),pitch=camera["pitch"].asReal();const LLVector3d forward(std::cos(pitch)*std::cos(yaw),std::cos(pitch)*std::sin(yaw),std::sin(pitch));
  keptView.position=ll_vector3d_from_sd(camera["position"]);keptView.viewFocus=keptView.position+forward*camera["focus_distance"].asReal();keptView.focus=keptView.focusTarget=keptView.viewFocus;
  keptView.focusOffset=keptView.focusOffsetTarget=keptView.position-keptView.viewFocus;keptView.focusOnAvatar=keptView.allowFollow=keptView.trackFocus=false;keptView.focusObject.setNull();keptView.trackingTarget.setNull();keptView.mode=CAMERA_MODE_THIRD_PERSON;keptView.animating=false;}
 mSession=studioActive=phoneStudio=false;++mLookRequest;++mCaptureGeneration;if(mEncodeCancel)mEncodeCancel->store(true);mEncoding=false;mEncodeCancel.reset();mCaptureAt=0.;AeloPhotoBoost::end();AeloPhoto::stop();mPausedAvatars.clear();
 if(gViewerWindow&&gFocusMgr.getMouseCapture()==LLToolCamera::getInstance()){
  gFocusMgr.setMouseCapture(nullptr);
  gViewerWindow->getWindow()->setMouseClipping(false);
  gViewerWindow->getWindow()->releaseMouse();
 }
 if(auto* canvas=mPoseOverlay.get()){
  if(gFocusMgr.childHasMouseCapture(canvas))gFocusMgr.setMouseCapture(nullptr);
  delete canvas;
  mPoseOverlay.markDead();
 }
 if(mOwnPose&&AurexaPose::session().generation==mPoseGeneration&&AurexaPose::session().target==mAccount)AurexaPose::stop();mOwnPose=false;
 AeloFlycam::setNavigation(false);mSubjectPick=0;choosingSubject=false;isolating=false;if(!AurexaVisibility::active()){subjects.clear();excludedSubjects.clear();}if(cameraAvailable)rebuildSubjects();
 if(auto* presets=LLFloaterReg::findTypedInstance<LLFloaterAurexaEnvironment>("aurexa_environment"))presets->cancelPendingPresets();
 focusObject.setNull();focusLocked=followSubject=false;
 if(!getChild<LLCheckBoxCtrl>("keep_look")->getValue().asBoolean()){
  for(const char* name:lookKeys)if(mBeforeLook.has(name))if(auto setting=gSavedSettings.getControl(name))setting->setValue(mBeforeLook[name]);
  if(sameAccount&&LLEnvironment::instanceExists()){auto& env=LLEnvironment::instance();env.clearEnvironment(LLEnvironment::ENV_LOCAL);if(mBeforeDay)env.setEnvironment(LLEnvironment::ENV_LOCAL,mBeforeDay,mBeforeDayLength,mBeforeDayOffset);else if(mBeforeSky||mBeforeWater)env.setEnvironment(LLEnvironment::ENV_LOCAL,mBeforeSky,mBeforeWater);env.setSelectedEnvironment(mBeforeEnvironment,LLEnvironment::TRANSITION_INSTANT);}
 }
 if(mBeforeLook.has("AurexaCreatorPhotoGuides"))gSavedSettings.setBOOL("AurexaCreatorPhotoGuides",mBeforeLook["AurexaCreatorPhotoGuides"].asBoolean());
 if(mBeforeLook.has("AeloPhotoHideTags"))gSavedSettings.setBOOL("AeloPhotoHideTags",mBeforeLook["AeloPhotoHideTags"].asBoolean());
 if(mRestoreNativeView&&cameraAvailable){
  gAgent.stopAutoPilot(true);
  gAgent.setControlFlags(AGENT_CONTROL_STOP);
 }
 const bool resumedFlycam=cameraAvailable&&same&&mWasFlycam&&AeloFlycam::restore(mBeforeCamera);
 if(!resumedFlycam){
  AeloFlycam::stop(cameraAvailable&&!mRestoreNativeView);
  if(cameraAvailable&&!mRestoreNativeView)gAgentCamera.setAurexaRoll(F32(mBeforeCamera["roll"].asReal())*RAD_TO_DEG);
 }
 mBeforeSky.reset();mBeforeWater.reset();mBeforeDay.reset();
 restoreWorkspace();
 if(resumedFlycam){
  AeloFlycam::setNavigation(mBeforeNavigation);
  if(mBeforeMouseLook)AeloFlycam::setMouseLook(true);
 }else if(mRestoreNativeView&&cameraAvailable){
  if(!same||!gAgentCamera.restorePhotoView(mBeforeNativeView)){
   gAgentCamera.setAurexaRoll(0.f);
   gAgentCamera.setFocusOnAvatar(true,false,false);
  }
 }
 mRestoreNativeView=false;
 if(phone){
  mStudio->finish();mPhoto=nullptr;mPreview=nullptr;
  for(auto& pixels:mattePixels)std::vector<F32>().swap(pixels);readWidth=readHeight=0;
  if(keepView&&same){AeloFlycam::stop(false);gAgentCamera.restorePhotoView(keptView);}
 }
}
void LLFloaterAeloPhotoStudio::draw(){
 if(mSession){getChild<LLCheckBoxCtrl>("cutout")->setValue(AurexaVisibility::active());getChild<LLCheckBoxCtrl>("keep_self")->setValue(AurexaVisibility::category(AurexaVisibilityPolicy::MyAvatar)||subjects.count(gAgent.getID())!=0);isolating=AurexaVisibility::active();}
 // The viewer's UI update owns enter/exit/reparent operations, before drawing.
 if(!mSession||!AeloFlycam::active())return;
 if(mDockOpen&&mReturnPage=="posing"){
  const auto& pose=AurexaPose::session();
  if(getChild<LLComboBox>("pose_bone")->getValue().asString()!=pose.selected||
     getChild<LLButton>("pose_move")->getToggleState()!=pose.move)poseControls();
  if(gFocusMgr.getMouseCapture()==mPoseOverlay.get()&&mPoseOverlay.get()){
   const auto values=AurexaPose::values();
   for(S32 i=0;i<3;++i)getChild<LLSliderCtrl>(std::string("pose_")+char('x'+i))->setValue(values.mV[i]);
  }
 }
 if(mSession&&isolating&&!std::any_of(subjects.begin(),subjects.end(),[](const LLUUID& id){auto* object=gObjectList.findObject(id);return object&&!object->isDead();})){
  mCaptureAt=0.;if(mStudio)mStudio->captured(false);status("Your retained subjects are no longer loaded. Transparent mode stays on; add a subject before capturing.");
 }
 focusLocked=getChild<LLCheckBoxCtrl>("focus_lock")->getValue().asBoolean();followSubject=getChild<LLCheckBoxCtrl>("follow_target")->getValue().asBoolean();
 guideKind=getChild<LLComboBox>("grid_kind")->getValue().asString();guideOpacity=F32(getChild<LLSliderCtrl>("guide_opacity")->getValue().asReal());
 AeloPhotoBoost::tick();
 if(mCaptureAt>0.&&mSession){
  const F64 remaining=mCaptureAt-LLFrameTimer::getElapsedSeconds();
  const bool phoneShot=mStudio&&mStudio->active();
  if(remaining>0.){if(remaining<=AeloPhotoBoost::settle()+.05&&remaining>.25)AeloPhotoBoost::begin();if(!phoneShot)status("Capture in "+std::to_string(S32(std::ceil(remaining)))+"…");}
  else if(phoneShot){mCaptureAt=0.;try{
   // Instant shots read back the finished frame; larger or transparent photos render here.
   const bool cutout=getChild<LLCheckBoxCtrl>("cutout")->getValue().asBoolean();S32 width=0,height=0;
   if(mStudio->shoot(cutout,width,height))mStudio->developed(capturePhoto(width,height,cutout),cutout);
  }catch(const std::bad_alloc&){mStudio->captured(false);status("Not enough memory for this capture. Choose a smaller photo size and retry.");}}
  else {mCaptureAt=0.;try{
   const S32 width=AeloPhotoPolicy::pixels(getChild<LLSpinCtrl>("resolution")->getValue().asInteger()),height=AeloPhotoPolicy::pixels(getChild<LLSpinCtrl>("image_height")->getValue().asInteger());
   auto photo=capturePhoto(width,height,getChild<LLCheckBoxCtrl>("cutout")->getValue().asBoolean());AeloPhotoBoost::end();
   if(photo.isNull()){if(mStudio)mStudio->captured(false);status("Capture failed. Reduce resolution, check your subject selection, and try again.");}
   else {
    // Only the classic shutter reaches this path. Preview and Save a copy
    // never create additional vault entries.
    if(mSaveCapture&&mAccount==gAgent.getID()&&AeloPhotoVault::enabled())AeloPhotoVault::capture(photo);
    auto preview=photoPreviewTexture(photo.get(),mPreviewUV,mPreviewAspect);mPhoto=photo;mPreview=preview;
    if(mStudio&&mStudio->active())mStudio->captured(true);else selectPage("output");
    status(mPreview.notNull()?"Photo ready. Checkerboard shows transparent pixels; it is not included in the PNG.":"Photo captured, but its preview could not upload. Save PNG still saves the original image.");if(mSaveCapture)savePhoto(false);
   }
  }catch(const std::bad_alloc&){if(mStudio)mStudio->captured(false);status("Not enough memory for this capture. Reduce the export dimensions and retry.");}}
 }
 getChild<LLButton>("flycam")->setToggleState(AeloFlycam::navigating());
 getChild<LLButton>("capture")->setLabel(getChild<LLCheckBoxCtrl>("cutout")->getValue().asBoolean()?"Transparent PNG":"Save photo PNG");
 for(const char* id:{"capture","preview_capture"})getChild<LLButton>(id)->setEnabled(mSession&&mCaptureAt==0.&&!mSubjectPick);
 LLPanel::draw();
}
bool LLFloaterAeloPhotoStudio::handleKeyHere(KEY key,MASK mask){
 auto* focus=dynamic_cast<LLUICtrl*>(gFocusMgr.getKeyboardFocus());
 if(key==KEY_ESCAPE&&mask==MASK_NONE&&AeloPhotoVault::handleStudioEscape(focus))return true;
 const bool worldFocus=!focus||!focus->isInVisibleChain()||focus==this;
 if(key==KEY_TAB&&mask==MASK_NONE&&worldFocus){
  if (AeloFlycam::navigating())
  {
      const bool release = AeloFlycam::mouseLooking();
      AeloFlycam::setMouseLook(!release);
      setCleanView(!release);
  }
  else if (mClean) setCleanView(false);
  else startFraming(getChild<LLTabContainer>("studio_tabs")->getCurrentPanel()->getName().substr(4));
  return true;
 }
 if(AeloPhoto::hideKey(key,mask)){setCleanView(!mClean);return true;}
 if(key==KEY_ESCAPE&&mask==MASK_NONE&&mClean&&mCaptureAt==0.){setCleanView(false);return true;}
 const bool phone=mStudio&&mStudio->active();
 const bool captureKeyAllowed=phone?worldFocus:!(focus&&focus->isInVisibleChain()&&focus->acceptsTextInput());
 if((key==KEY_RETURN||(key==' '&&phone))&&mask==MASK_NONE&&captureKeyAllowed){capture(!phone);return true;}
 if(key==KEY_ESCAPE){if(phone&&mCaptureAt==0.&&!mSubjectPick&&mStudio->closeTool()){}else if(phone&&mStudio->reviewing()&&mCaptureAt==0.)mStudio->showPage("");else if(mSubjectPick){mSubjectPick=0;choosingSubject=false;rebuildSubjects();selectPage("output");status("Subject picking cancelled.");}else if(AeloFlycam::navigating()){AeloFlycam::setNavigation(false);selectPage(mReturnPage);}else if(mCaptureAt>0.){mCaptureAt=0.;if(mStudio)mStudio->captured(false);status("Capture cancelled.");}else closeFloater();return true;}
 return LLFloater::handleKeyHere(key,mask);
}
void LLFloaterAeloPhotoStudio::onClose(bool quitting){
 if(!quitting&&mStudio&&mStudio->active()&&mStudio->state().state()!=RPPhotoStudio::State::Exiting){mStudio->requestExit();return;}
 restoreSession(quitting);LLFloater::onClose(quitting);
}
LLFloaterAeloPhotoStudio::~LLFloaterAeloPhotoStudio(){restoreSession();}
