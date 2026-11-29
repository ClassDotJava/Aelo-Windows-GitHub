/** Aelo Pose Studio. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llfloateraurexapose.h"
#include "llaurexapose.h"
#include "rpposer.h"
#include "rpposergizmo.h"
#include "llvoavatar.h"
#include "llvoavatarself.h"
#include "llagent.h"
#include "llworld.h"
#include "lljoint.h"
#include "llviewerwindow.h"
#include "llviewercamera.h"
#include "llrootview.h"
#include "llbutton.h"
#include "llcheckboxctrl.h"
#include "llcombobox.h"
#include "llscrolllistctrl.h"
#include "lllineeditor.h"
#include "llsliderctrl.h"
#include "lltextbox.h"
#include "llfocusmgr.h"
#include "llrender.h"
#include "llfontgl.h"
#include "llrender2dutils.h"
#include "lluicolortable.h"
#include "llavatarnamecache.h"
#include "llavatarname.h"
#include "llviewercontrol.h"
#include "llfilepicker.h"
#include "llfile.h"
#include "llsdserialize.h"
#include <cmath>
#include <map>
namespace {
using RPPoser::Point;
F32 distance(Point a,Point b){return RPPoser::distanceSquared(a,b);}
bool covered(S32 x,S32 y){
 if(!gFloaterView)return false;
 for(auto* view:*gFloaterView->getChildList())if(auto* f=dynamic_cast<LLFloater*>(view))if(f->getVisible()){
  S32 lx,ly;f->screenPointToLocal(x,y,&lx,&ly);if(f->pointInView(lx,ly))return true;
 }
 return false;
}
std::string boneLabel(const std::string& name) {
 static const std::map<std::string,std::string> labels={
  {"mPelvis","Hips"},{"mTorso","Waist"},{"mChest","Chest"},{"mNeck","Neck"},{"mHead","Head"},
  {"mCollarLeft","Left collarbone"},{"mCollarRight","Right collarbone"},
  {"mShoulderLeft","Left upper arm"},{"mShoulderRight","Right upper arm"},
  {"mElbowLeft","Left elbow"},{"mElbowRight","Right elbow"},
  {"mWristLeft","Left wrist"},{"mWristRight","Right wrist"},
  {"mHipLeft","Left thigh"},{"mHipRight","Right thigh"},
  {"mKneeLeft","Left knee"},{"mKneeRight","Right knee"},
  {"mAnkleLeft","Left ankle"},{"mAnkleRight","Right ankle"},
  {"mFootLeft","Left foot"},{"mFootRight","Right foot"}};
 auto found=labels.find(name);if(found!=labels.end())return found->second;
 std::string label;
 for(size_t i=(name.size()>1 && name[0]=='m'?1:0);i<name.size();++i){
  char c=name[i];if(!label.empty() && c>='A' && c<='Z')label+=' ';label+=c;
 }
 return label;
}
class PoseCanvas final:public LLPanel {
public:
 struct Params:public LLInitParam::Block<Params,LLPanel::Params>{};
 PoseCanvas(const Params& p,bool world,bool studio=false):LLPanel(p),mWorld(world),mStudio(studio){}
 void draw() override {
  LLPanel::draw();rebuild();const auto& s=AurexaPose::session();auto* av=AurexaPose::avatar();
  const LLColor4 accent=LLUIColorTable::instance().getColor("AurexaAccent");
  const LLColor4 ink=LLUIColorTable::instance().getColor("AurexaText");
  if(av)for(size_t i=0;i<mPointCount;++i){
   const auto& entry=mPoints[i];
   if(auto* parent=entry.joint->getParent())if(const auto* p=findPoint(parent->getName()))
    gl_line_2d(ll_round(entry.point.x),ll_round(entry.point.y),ll_round(p->point.x),ll_round(p->point.y),accent);
   const bool selected=entry.joint->getName()==s.selected;
   const F32 radius=selected?7.f:4.f;
   gGL.color4f(0.f,0.f,0.f,.85f);gl_circle_2d(entry.point.x,entry.point.y,radius+2.f,16,true);
   const LLColor4 fill=selected?accent:(mWorld?LLColor4::white:ink);
   gGL.color4fv(fill.mV);gl_circle_2d(entry.point.x,entry.point.y,radius,16,true);
  }
  const auto* selected=findPoint(s.selected);if(!selected)return;
  const Point center=gFocusMgr.getMouseCapture()==this?mCenter:controlCenter(selected->point);
  if(distance(center,selected->point)>1.f)gl_line_2d(ll_round(selected->point.x),ll_round(selected->point.y),ll_round(center.x),ll_round(center.y),accent);
  if(mProjected){drawProjected(center);return;}
  for(S32 i=0;i<3;++i){
   LLColor4 color(i==0?1.f:.3f,i==1?1.f:.3f,i==2?1.f:.3f,1.f);
   Point label=mAxes[i];
   if(s.move){
    gl_line_2d(ll_round(center.x),ll_round(center.y),ll_round(label.x),ll_round(label.y),color);
    gGL.color4fv(color.mV);gl_circle_2d(label.x,label.y,9.f,20,true);
   }else{
    F32 radius=ringRadius(i);
    gGL.color4f(0.f,0.f,0.f,.8f);gl_circle_2d(center.x,center.y,radius-1.f,64,false);gl_circle_2d(center.x,center.y,radius+1.f,64,false);
    gGL.color4fv(color.mV);gl_circle_2d(center.x,center.y,radius,64,false);
    // Labels sit on separate quadrants; color is not the only axis identifier.
    F32 angle=static_cast<F32>(i)*2.0943951f;
    label={center.x+radius*std::cos(angle),center.y+radius*std::sin(angle)};
    gGL.color4f(0.f,0.f,0.f,.85f);gl_circle_2d(label.x,label.y,10.f,20,true);
   }
   const char* labels[]={"X","Y","Z"};
   LLFontGL::getFontSansSerifSmall()->renderUTF8(labels[i],0,ll_round(label.x),ll_round(label.y),s.move?LLColor4::black:color,LLFontGL::HCENTER,LLFontGL::VCENTER,LLFontGL::BOLD,LLFontGL::NO_SHADOW);
  }
 }
 bool handleMouseDown(S32 x,S32 y,MASK mask) override {
  if(RPPoser::enabled()&&(mask&MASK_ALT))return false;
  rebuild();if(mWorld && covered(x,y))return false;
  if(mWorld&&!canvasVisible())return false;
  Point p{static_cast<F32>(x),static_cast<F32>(y)};auto& s=AurexaPose::session();
  const auto* selected=findPoint(s.selected);
  if(selected){
   const Point center=controlCenter(selected->point);
   if(mProjected&&beginProjectedDrag(p,center,*selected->joint))return true;
   F32 radius=std::sqrt(distance(p,center));
   for(S32 i=0;!mProjected&&i<3;++i)if(s.move?distance(p,mAxes[i])<144.f:std::abs(radius-ringRadius(i))<6.f){
    mAxis=i;mLast=p;mCenter=center;mValues=AurexaPose::values();mBone=s.selected;mTarget=s.target;mMove=s.move;
    AurexaPose::checkpoint();gFocusMgr.setMouseCapture(this);return true;
   }
  }
  F32 best=144.f;LLJoint* pick=nullptr;
  for(size_t i=0;i<mPointCount;++i){const auto& entry=mPoints[i];const F32 d=distance(p,entry.point);if(d<best){best=d;pick=entry.joint;}}
  if(!pick)return !mWorld;
  s.selected=pick->getName();
  return true;
 }
 bool handleHover(S32 x,S32 y,MASK mask) override {
  if(mProjectedDrag)return projectedHover(x,y,mask);
  if(gFocusMgr.getMouseCapture()!=this){
   if(mProjected&&(!mWorld||!covered(x,y))){
    const Point point{static_cast<F32>(x),static_cast<F32>(y)};
    mHoveredAxis=(mask&MASK_ALT)?-1:hitProjected(point,mProjectedCenter,mHoverPhase);
    if(mHoveredAxis>=0){
     gViewerWindow->setCursor(UI_CURSOR_HAND);
     return true;
    }
   }
   mHoveredAxis=-1;
   return false;
  }
  return handleLegacyHover(x,y,mask);
 }
 bool handleLegacyHover(S32 x,S32 y,MASK mask) {
  auto& s=AurexaPose::session();
  if(s.selected!=mBone || s.target!=mTarget || s.move!=mMove){gFocusMgr.setMouseCapture(nullptr);return true;}
  Point p{static_cast<F32>(x),static_cast<F32>(y)};
  F32 factor=(s.fine || (mask & MASK_SHIFT))?.1f:1.f;
  if(mMove)mValues.mV[mAxis]+=(p.x-mLast.x+p.y-mLast.y)*.002f*factor;
  else if(distance(p,mCenter)>64.f && distance(mLast,mCenter)>64.f){
   F32 angle=std::atan2(p.y-mCenter.y,p.x-mCenter.x)-std::atan2(mLast.y-mCenter.y,mLast.x-mCenter.x);
   // Shortest signed arc prevents jumps when crossing the -pi/pi seam.
   angle=std::atan2(std::sin(angle),std::cos(angle));
   mValues.mV[mAxis]+=angle*RAD_TO_DEG*factor;
   if(mValues.mV[mAxis]>180.f)mValues.mV[mAxis]-=360.f;
   if(mValues.mV[mAxis]<-180.f)mValues.mV[mAxis]+=360.f;
  }
  mLast=p;AurexaPose::edit(mValues);return true;
 }
 bool handleMouseUp(S32,S32,MASK) override {
  if(gFocusMgr.getMouseCapture()!=this)return false;
  if(mProjectedDrag)finishProjectedDrag(true);
  gFocusMgr.setMouseCapture(nullptr);
  return true;
 }
 void onMouseCaptureLost() override {
  if(mProjectedDrag)finishProjectedDrag(false);
  LLPanel::onMouseCaptureLost();
 }
private:
 struct JointPoint {LLJoint* joint=nullptr;Point point;};
 const JointPoint* findPoint(const std::string& name) const {
  const auto end=mPoints.begin()+mPointCount;
  const auto point=std::lower_bound(mPoints.begin(),end,name,[](const JointPoint& entry,const std::string& key){return entry.joint->getName()<key;});
  return point!=end&&point->joint->getName()==name?&*point:nullptr;
 }
 bool canvasVisible() const {
  if(mStudio)return RPPoser::enabled()&&AeloPhoto::cameraMode();
  return !mWorld||!RPPoser::enabled()||!AeloPhoto::cameraMode();
 }
 Point controlCenter(Point p) const {
  if(!mWorld||mProjected){
   const LLRect bounds=mWorld?gViewerWindow->getWorldViewRectScaled():getLocalRect();
   const F32 margin=llmin(72.f,.5f*F32(llmin(bounds.getWidth(),bounds.getHeight())));
   p.x=llclamp(p.x,F32(bounds.mLeft)+margin,F32(bounds.mRight)-margin);
   p.y=llclamp(p.y,F32(bounds.mBottom)+margin,F32(bounds.mTop)-margin);
  }
  return p;
 }
 static F32 ringRadius(S32 axis){return 30.f+static_cast<F32>(axis)*17.f;}
 void rebuild(){
  mPointCount=0;mProjected=false;
  auto& s=AurexaPose::session();
  auto* av=AurexaPose::avatar();
  if(!av||!canvasVisible()||(mWorld&&!s.handles))return;
  mProjected=RPPoser::enabled()&&s.target==gAgent.getID();
  const auto& camera=LLViewerCamera::instance();
  const auto worldBounds=gViewerWindow->getWorldViewRectScaled();
  for(const auto& e:s.bones)if(AurexaPose::included(e.first))if(auto* j=av->getJoint(e.first)){
   if(mPointCount==mPoints.size())break;
   const LLVector3 position=j->getWorldPosition();
   if((position-camera.getOrigin())*camera.getAtAxis()<=camera.getNear())continue;
   LLCoordGL screen;
   const bool visible=camera.projectPosAgentToScreen(position,screen,false);
   const bool selected=mProjected&&e.first==s.selected;
   if(!visible&&(!selected||!mWorld||screen.mX<worldBounds.mLeft-64||screen.mX>worldBounds.mRight+64||
      screen.mY<worldBounds.mBottom-64||screen.mY>worldBounds.mTop+64))continue;
   if(mWorld&&covered(screen.mX,screen.mY))continue;
   mPoints[mPointCount++]={j,{F32(screen.mX),F32(screen.mY)}};
  }
  if(!mWorld&&mPointCount){
   F32 left=mPoints[0].point.x,right=left,bottom=mPoints[0].point.y,top=bottom;
   for(size_t i=0;i<mPointCount;++i){const auto p=mPoints[i].point;left=llmin(left,p.x);right=llmax(right,p.x);bottom=llmin(bottom,p.y);top=llmax(top,p.y);}
   F32 scale=llmin((getRect().getWidth()-96.f)/llmax(1.f,right-left),(getRect().getHeight()-96.f)/llmax(1.f,top-bottom));
   for(size_t i=0;i<mPointCount;++i){auto& p=mPoints[i].point;p.x=(p.x-(left+right)*.5f)*scale+getRect().getWidth()*.5f;p.y=(p.y-(bottom+top)*.5f)*scale+getRect().getHeight()*.5f;}
  }
  const auto* point=findPoint(s.selected);if(!point){mProjected=false;return;}
  const Point center=controlCenter(point->point);
  if(mProjected){
   mProjectedCenter=center;
   buildProjected(*point->joint,camera);
   return;
  }
  mAxes[0]={center.x+42.f,center.y};
  mAxes[1]={center.x,center.y+42.f};
  mAxes[2]={center.x-30.f,center.y-30.f};
 }
 void buildProjected(LLJoint& joint,const LLViewerCamera& camera){
  const LLQuaternion rotation=joint.getWorldRotation();
  for(S32 axis=0;axis<3;++axis){
   LLVector3 direction;
   direction.mV[axis]=1.f;
   mWorldAxes[axis]=direction*rotation;
   const LLVector3& world=mWorldAxes[axis];
   mProjectedAxes[axis]={{-(world*camera.getLeftAxis()),world*camera.getUpAxis()},world*camera.getAtAxis()};
  }
  const bool move=AurexaPose::session().move;
  for(S32 axis=0;axis<3;++axis){
   if(move){
    mAxes[axis]=mProjectedAxes[axis].screen*56.f;
    continue;
   }
   auto& ring=mRings[axis];
   ring.build(mProjectedAxes[(axis+1)%3],mProjectedAxes[(axis+2)%3],49.f+4.f*F32(axis));
   // Keep labels away from the pivot and separate edge-on axis labels.
   const F32 angle=F32(axis)*2.0943951f;
   const Point direction{std::cos(angle),std::sin(angle)};
   F32 best=-1.e20f;
   for(const Point point:ring.points){
    F32 score=RPPoser::dot(point,direction)+.35f*std::sqrt(RPPoser::dot(point,point));
    for(S32 previous=0;previous<axis;++previous)if(distance(point,mAxes[previous])<324.f)score-=150.f;
    if(score>best){best=score;mAxes[axis]=point;}
   }
  }
 }
 S32 hitProjected(Point cursor,Point center,F32& phase) const {
  const Point relative=cursor-center;
  S32 axis=-1;
  F32 best=100.f;
  for(S32 i=0;i<3;++i){
   if(AurexaPose::session().move&&RPPoser::dot(mAxes[i],mAxes[i])<36.f)continue;
   const F32 d=distance(relative,mAxes[i]);
   if(d<best){best=d;axis=i;}
  }
  if(AurexaPose::session().move)return axis;
  if(axis>=0){mRings[axis].distanceTo(mAxes[axis],phase);return axis;}
  best=36.f;
  for(S32 i=0;i<3;++i){
   F32 candidate=0.f;
   const F32 d=mRings[i].distanceTo(relative,candidate);
   if(d<best){best=d;axis=i;phase=candidate;}
  }
  return axis;
 }
 void drawProjected(Point center) const {
  const bool move=AurexaPose::session().move;
  const LLColor4 colors[]={{1.f,.35f,.4f,1.f},{.35f,.9f,.5f,1.f},{.35f,.65f,1.f,1.f}};
  const S32 highlighted=mProjectedDrag?mAxis:mHoveredAxis;
  gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
  gGL.begin(LLRender::LINES);
  for(S32 axis=0;axis<3;++axis){
   if(move){
    gGL.color4fv(colors[axis].mV);
    gGL.vertex2f(center.x,center.y);
    gGL.vertex2f(center.x+mAxes[axis].x,center.y+mAxes[axis].y);
   }else{
    const auto& ring=mRings[axis];
    for(S32 i=0;i<RPPoser::RotationRing::segments;++i){
     LLColor4 color=colors[axis];
     if(axis!=highlighted&&ring.depth[i]+ring.depth[i+1]>0.f)color.mV[VALPHA]=.43f;
     gGL.color4fv(color.mV);
     gGL.vertex2f(center.x+ring.points[i].x,center.y+ring.points[i].y);
     gGL.vertex2f(center.x+ring.points[i+1].x,center.y+ring.points[i+1].y);
    }
   }
  }
  gGL.end();
  const char* labels[]={"X","Y","Z"};
  for(S32 axis=0;axis<3;++axis){
   if(move&&RPPoser::dot(mAxes[axis],mAxes[axis])<36.f)continue;
   const Point label=center+mAxes[axis];
   gGL.color4f(0.f,0.f,0.f,.85f);
   gl_circle_2d(label.x,label.y,axis==highlighted?12.f:9.f,20,true);
   LLFontGL::getFontSansSerifSmall()->renderUTF8(labels[axis],0,ll_round(label.x),ll_round(label.y),colors[axis],
       LLFontGL::HCENTER,LLFontGL::VCENTER,LLFontGL::BOLD,LLFontGL::NO_SHADOW);
  }
  if(mProjectedDrag){
   const LLColor4 text=LLUIColorTable::instance().getColor("AurexaText");
   LLFontGL::getFontSansSerifSmall()->renderUTF8(mReadout,0,ll_round(center.x),ll_round(center.y-68.f),text,
       LLFontGL::HCENTER,LLFontGL::VCENTER,LLFontGL::BOLD,LLFontGL::DROP_SHADOW_SOFT);
  }
 }
 bool beginProjectedDrag(Point cursor,Point center,LLJoint& joint){
  F32 phase=0.f;
  const S32 axis=hitProjected(cursor,center,phase);
  if(axis<0)return false;
  auto& session=AurexaPose::session();
  const auto bone=session.bones.find(session.selected);
  if(bone==session.bones.end())return false;
  mAxis=axis;mLast=cursor;mCenter=center;mMove=session.move;mBone=session.selected;mTarget=session.target;
  mGeneration=session.generation;
  mBefore=AurexaPose::snapshot();
  mInitialRotation=bone->second.rotation;
  mInitialOffset=bone->second.offset;
  mDragAxis=mWorldAxes[axis];
  if(auto* parent=joint.getParent())mDragAxis=mDragAxis*~parent->getWorldRotation();
  mDragAxis.normalize();
  mDragRing=mRings[axis];mDragScreen=mAxes[axis];mPhase=phase;mDragAmount=0.f;
  mReadout=mMove?"0.000 m":"0.0 deg";
  mProjectedDrag=true;
  gFocusMgr.setMouseCapture(this);
  return true;
 }
 bool projectedHover(S32 x,S32 y,MASK mask){
  auto& session=AurexaPose::session();
  auto bone=session.bones.find(mBone);
  if(session.target!=mTarget||session.generation!=mGeneration||session.selected!=mBone||
     session.move!=mMove||bone==session.bones.end()||!canvasVisible()){
   gFocusMgr.setMouseCapture(nullptr);
   return true;
  }
  const Point point{F32(x),F32(y)};
  const Point delta=point-mLast;
  mLast=point;
  const F32 sensitivity=session.fine?.1f:1.f;
  if(mMove){
   const F32 length=std::sqrt(RPPoser::dot(mDragScreen,mDragScreen));
   if(length<6.f)return true;
   mDragAmount=llclamp(mDragAmount+RPPoser::dot(delta,mDragScreen)/length*.002f*sensitivity,-2.f,2.f);
   LLVector3 offset=mInitialOffset+mDragAxis*mDragAmount;
   for(F32& component:offset.mV)component=llclamp(component,-2.f,2.f);
   bone->second.offset=offset;
   mReadout=llformat("%.3f m",F64(mDragAmount));
  }else{
   const F32 radians=mDragRing.dragRadians(mPhase,delta)*sensitivity;
   mPhase=std::remainder(mPhase+radians,RPPoser::RotationRing::turn);
   mDragAmount=std::remainder(mDragAmount+radians,RPPoser::RotationRing::turn);
   F32 angle=mDragAmount*RAD_TO_DEG;
   if(mask&MASK_SHIFT){
    static LLCachedControl<F32> snap(gSavedSettings,"RPPoserSnapAngle");
    const F32 interval=llclamp(F32(snap),1.f,90.f);
    angle=std::round(angle/interval)*interval;
   }
   bone->second.rotation=mInitialRotation*LLQuaternion(angle*DEG_TO_RAD,mDragAxis);
   bone->second.rotation.normalize();
   mReadout=llformat("%.1f deg",F64(angle));
  }
  return true;
 }
 void finishProjectedDrag(bool commit){
  auto& session=AurexaPose::session();
  if(session.target==mTarget&&session.generation==mGeneration){
   if(auto bone=session.bones.find(mBone);bone!=session.bones.end()){
    if(commit){
     if(bone->second.rotation!=mInitialRotation||bone->second.offset!=mInitialOffset)AurexaPose::checkpoint(mBefore);
    }else{
     bone->second.rotation=mInitialRotation;
     bone->second.offset=mInitialOffset;
    }
   }
  }
  mBefore=LLSD();
  mProjectedDrag=false;
 }
 bool mWorld,mStudio,mMove=false,mProjected=false,mProjectedDrag=false;
 S32 mAxis=0,mHoveredAxis=-1;
 Point mLast,mCenter,mProjectedCenter,mDragScreen;
 LLVector3 mValues,mDragAxis,mInitialOffset;
 LLQuaternion mInitialRotation;
 LLUUID mTarget;
 std::string mBone,mReadout;
 LLSD mBefore;
 U32 mGeneration=0;
 F32 mPhase=0.f,mDragAmount=0.f,mHoverPhase=0.f;
 std::array<JointPoint,512> mPoints{};
 size_t mPointCount=0;
 Point mAxes[3];
 LLVector3 mWorldAxes[3];
 RPPoser::ProjectedAxis mProjectedAxes[3];
 RPPoser::RotationRing mRings[3],mDragRing;
};
}
LLHandle<LLView> RPPoser::addStudioCanvas(){
 auto* root=gViewerWindow->getRootView();
 PoseCanvas::Params params;
 params.name="snapshot_pose_handles";
 params.rect=root->getLocalRect();
 params.follows.flags=FOLLOWS_ALL;
 params.mouse_opaque=false;
 auto* canvas=new PoseCanvas(params,true,true);
 root->addChildInBack(canvas);
 return canvas->getHandle();
}
LLFloaterAurexaPose::~LLFloaterAurexaPose(){end();}
void LLFloaterAurexaPose::end(){
 if(gFocusMgr.childHasMouseCapture(this))gFocusMgr.setMouseCapture(nullptr);
 if(auto* overlay=mOverlay.get()){if(gFocusMgr.childHasMouseCapture(overlay))gFocusMgr.setMouseCapture(nullptr);delete overlay;}mOverlay.markDead();AurexaPose::stop();
}
void LLFloaterAurexaPose::onClose(bool){end();}
void LLFloaterAurexaPose::targets(){
 auto* combo=getChild<LLComboBox>("target");combo->removeall();combo->add("My avatar",gAgent.getID());
 uuid_vec_t ids;LLWorld::getInstance()->getAvatars(&ids,nullptr,gAgent.getPositionGlobal(),96.f);
 for(const auto& id:ids)if(id!=gAgent.getID()){LLAvatarName name;std::string label=id.asString();if(LLAvatarNameCache::get(id,&name))label=name.getDisplayName();combo->add(label,id);}
 combo->setValue(gAgent.getID());
}
void LLFloaterAurexaPose::bones(){
 auto* list=getChild<LLScrollListCtrl>("bones");list->deleteAllItems();std::string search=getChild<LLLineEditor>("search")->getText();LLStringUtil::toLower(search);
 for(const auto& e:AurexaPose::session().bones){std::string lower=e.first+" "+boneLabel(e.first);LLStringUtil::toLower(lower);if(!AurexaPose::included(e.first) || (!search.empty() && lower.find(search)==std::string::npos))continue;LLSD row;row["value"]=e.first;row["columns"][0]["column"]="bone";row["columns"][0]["value"]=boneLabel(e.first);list->addElement(row);}
 list->setValue(AurexaPose::session().selected);
}
void LLFloaterAurexaPose::saved(){auto* combo=getChild<LLComboBox>("saved");combo->removeall();LLSD library=gSavedSettings.getLLSD("AurexaSavedPoses");for(auto i=library.beginMap();i!=library.endMap();++i)combo->add(i->first,i->first);}
void LLFloaterAurexaPose::controls(){
 auto v=AurexaPose::values();mDisplayed=v;bool move=AurexaPose::session().move;const char* ids[]={"x","y","z"};
 for(S32 i=0;i<3;++i){auto* slider=getChild<LLSliderCtrl>(ids[i]);slider->setMinValue(move?-2.f:-180.f);slider->setMaxValue(move?2.f:180.f);slider->setIncrement(move?.001f:.5f);slider->setValue(v.mV[i]);}
 getChild<LLTextBox>("selected")->setText(AurexaPose::session().selected.empty()?std::string("Select a joint"):boneLabel(AurexaPose::session().selected)+"  /  "+AurexaPose::session().selected);
 getChild<LLTextBox>("units")->setText(std::string(move ? "Position offset in metres - small changes recommended" : "Rotation in degrees - drag a ring or use the +/- buttons"));
 const char* rotateLabels[]={"X / Roll","Y / Pitch","Z / Yaw"};
 const char* moveLabels[]={"X offset","Y offset","Z offset"};
 for(S32 i=0;i<3;++i){
  auto* slider=getChild<LLSliderCtrl>(ids[i]);
  slider->setLabel(std::string(move?moveLabels[i]:rotateLabels[i]));
  slider->setToolTip(std::string(move?"Local position offset in metres. Small changes avoid stretching.":"Local joint rotation in degrees. Orientation depends on the joint. Drag a ring, use +/- or type a value."));
 }
}
bool LLFloaterAurexaPose::postBuild(){
 auto* host=getChild<LLPanel>("preview");PoseCanvas::Params p;p.name="skeleton_preview";p.rect=host->getLocalRect();p.follows.flags=FOLLOWS_ALL;p.mouse_opaque=true;host->addChild(new PoseCanvas(p,false));
 getChild<LLButton>("refresh")->setClickedCallback([this](LLUICtrl*,const LLSD&){targets();});
 getChild<LLButton>("start")->setClickedCallback([this](LLUICtrl*,const LLSD&){AurexaPose::start(getChild<LLComboBox>("target")->getValue().asUUID());getChild<LLComboBox>("group")->setValue(AurexaPose::session().group);getChild<LLLineEditor>("search")->setValue(std::string());bones();controls();});
 getChild<LLButton>("end")->setClickedCallback([](LLUICtrl*,const LLSD&){AurexaPose::stop();});
 getChild<LLCheckBoxCtrl>("fine")->setCommitCallback([this](LLUICtrl*,const LLSD&){AurexaPose::session().fine=getChild<LLCheckBoxCtrl>("fine")->getValue().asBoolean();});
 getChild<LLComboBox>("group")->setCommitCallback([this](LLUICtrl*,const LLSD&){auto& state=AurexaPose::session();state.group=getChild<LLComboBox>("group")->getValue().asString();
  if(!AurexaPose::included(state.selected)){
   state.selected.clear();for(const auto& e:state.bones)if(AurexaPose::included(e.first)){state.selected=e.first;break;}
  }
  bones();controls();});
 getChild<LLScrollListCtrl>("bones")->setCommitCallback([this](LLUICtrl*,const LLSD&){AurexaPose::session().selected=getChild<LLScrollListCtrl>("bones")->getSelectedValue().asString();controls();});
 getChild<LLButton>("rotate_mode")->setClickedCallback([this](LLUICtrl*,const LLSD&){AurexaPose::session().move=false;controls();});
 getChild<LLButton>("move_mode")->setClickedCallback([this](LLUICtrl*,const LLSD&){AurexaPose::session().move=true;controls();});
 const char* axes[]={"x","y","z"};
 for(S32 axis=0;axis<3;++axis)for(S32 direction:{-1,1}){
  std::string id=std::string(axes[axis])+(direction<0?"_less":"_more");
  getChild<LLButton>(id)->setClickedCallback([this,axis,direction](LLUICtrl*,const LLSD&){
   auto& state=AurexaPose::session();auto v=AurexaPose::values();
   F32 step=state.move?(state.fine?.001f:.01f):(state.fine?.5f:5.f);
   v.mV[axis]+=static_cast<F32>(direction)*step;AurexaPose::checkpoint();AurexaPose::edit(v);controls();
  });
 }
 getChild<LLCheckBoxCtrl>("handles")->setCommitCallback([this](LLUICtrl*,const LLSD&){AurexaPose::session().handles=getChild<LLCheckBoxCtrl>("handles")->getValue().asBoolean();});
 // One click hides the dots and rings for a clean picture; H does the same.
 getChild<LLButton>("hide_controls")->setClickedCallback([](LLUICtrl*,const LLSD&){auto& s=AurexaPose::session();s.handles=!s.handles;});
 for(const char* id:{"x","y","z"})getChild<LLSliderCtrl>(id)->setCommitCallback([this](LLUICtrl*,const LLSD&){
  if(!mSliderTransaction)AurexaPose::checkpoint();mSliderTransaction=gFocusMgr.getMouseCapture()!=nullptr;
  AurexaPose::edit(LLVector3(static_cast<F32>(getChild<LLSliderCtrl>("x")->getValue().asReal()),static_cast<F32>(getChild<LLSliderCtrl>("y")->getValue().asReal()),static_cast<F32>(getChild<LLSliderCtrl>("z")->getValue().asReal())));
 });
 getChild<LLButton>("undo")->setClickedCallback([](LLUICtrl*,const LLSD&){AurexaPose::undo();});getChild<LLButton>("redo")->setClickedCallback([](LLUICtrl*,const LLSD&){AurexaPose::undo(true);});
 getChild<LLButton>("reset_bone")->setClickedCallback([](LLUICtrl*,const LLSD&){AurexaPose::reset(false);});getChild<LLButton>("reset_all")->setClickedCallback([](LLUICtrl*,const LLSD&){AurexaPose::reset(true);});getChild<LLButton>("mirror")->setClickedCallback([](LLUICtrl*,const LLSD&){AurexaPose::mirror();});
 getChild<LLButton>("save")->setClickedCallback([this](LLUICtrl*,const LLSD&){
  std::string name=getChild<LLLineEditor>("pose_name")->getText();LLStringUtil::trim(name);if(name.empty() || name.size()>80 || AurexaPose::session().bones.empty()){AurexaPose::session().message="Start a pose and enter a name (up to 80 characters).";return;}
  LLSD library=gSavedSettings.getLLSD("AurexaSavedPoses");if(library.has(name)){AurexaPose::session().message="That name exists. Choose a new name to keep both poses.";return;}if(library.size()>=128){AurexaPose::session().message="Pose library full (128). Export and remove an old pose.";return;}
  library[name]=AurexaPose::snapshot();gSavedSettings.setLLSD("AurexaSavedPoses",library);gSavedSettings.saveToFile(gSavedSettings.getString("ClientSettingsFile"),true);saved();getChild<LLComboBox>("saved")->setValue(name);AurexaPose::session().message="Saved locally: "+name;
 });
 getChild<LLButton>("load")->setClickedCallback([this](LLUICtrl*,const LLSD&){if(AurexaPose::session().bones.empty()){AurexaPose::session().message="Start posing an avatar first.";return;}AurexaPose::load(gSavedSettings.getLLSD("AurexaSavedPoses")[getChild<LLComboBox>("saved")->getValue().asString()]);});
 getChild<LLButton>("delete")->setClickedCallback([this](LLUICtrl*,const LLSD&){LLSD library=gSavedSettings.getLLSD("AurexaSavedPoses");library.erase(getChild<LLComboBox>("saved")->getValue().asString());gSavedSettings.setLLSD("AurexaSavedPoses",library);gSavedSettings.saveToFile(gSavedSettings.getString("ClientSettingsFile"),true);saved();});
 getChild<LLButton>("import")->setClickedCallback([this](LLUICtrl*,const LLSD&){file(true);});getChild<LLButton>("export")->setClickedCallback([this](LLUICtrl*,const LLSD&){file(false);});
 // Whole-pose tools.
 getChild<LLButton>("mirror_pose")->setClickedCallback([this](LLUICtrl*,const LLSD&){AurexaPose::mirrorPose();controls();});
 getChild<LLButton>("look_camera")->setClickedCallback([this](LLUICtrl*,const LLSD&){if(!AurexaPose::lookAtCamera())AurexaPose::session().message="Look at camera needs a posed avatar with a head joint.";controls();});
 getChild<LLButton>("ground_pose")->setClickedCallback([this](LLUICtrl*,const LLSD&){AurexaPose::checkpoint();AurexaPose::session().message=AurexaPose::groundPose()?"The pose now rests on the floor.":"No floor found under the pose.";controls();});
 getChild<LLComboBox>("hand_side")->setValue("-1");
 getChild<LLComboBox>("hand_preset")->setCommitCallback([this](LLUICtrl* ctrl,const LLSD&){
  AurexaPose::handPreset(ctrl->getValue().asString(),getChild<LLComboBox>("hand_side")->getValue().asInteger());controls();});
 getChild<LLCheckBoxCtrl>("symmetric")->setCommitCallback([](LLUICtrl* ctrl,const LLSD&){AurexaPose::session().symmetric=ctrl->getValue().asBoolean();});
 return true;
}
void LLFloaterAurexaPose::onOpen(const LLSD&){
 if(!mPositioned){const LLRect bounds=gViewerWindow->getRootView()->getLocalRect();setOrigin(llmax(0,bounds.getWidth()-getRect().getWidth()-12),llmax(0,bounds.getHeight()-getRect().getHeight()-40));mPositioned=true;}
 targets();saved();getChild<LLComboBox>("group")->setValue(AurexaPose::session().group);controls();if(gFloaterView)gFloaterView->adjustToFitScreen(this,false);if(mOverlay.isDead()){
  auto* root=gViewerWindow->getRootView();PoseCanvas::Params p;p.name="aurexa_pose_handles";p.rect=root->getLocalRect();p.follows.flags=FOLLOWS_ALL;p.mouse_opaque=false;auto* overlay=new PoseCanvas(p,true);root->addChildInBack(overlay);mOverlay=overlay->getHandle();
 }
}
bool LLFloaterAurexaPose::handleKeyHere(KEY key, MASK mask){
 // H toggles the markers, except while typing in a field.
 if(key=='H'&&mask==MASK_NONE&&!dynamic_cast<LLLineEditor*>(gFocusMgr.getKeyboardFocus())){
  auto& s=AurexaPose::session();s.handles=!s.handles;return true;
 }
 return LLFloater::handleKeyHere(key,mask);
}
void LLFloaterAurexaPose::draw(){
 auto& s=AurexaPose::session();if(s.target.notNull() && !AurexaPose::avatar()){AurexaPose::stop();s.message="Avatar left view. Pose session ended.";}
 std::string editing="Ready - choose an avatar, then Start posing";
 if(s.target.notNull()){LLAvatarName name;editing="Movement locked / Local only / "+(LLAvatarNameCache::get(s.target,&name)?name.getDisplayName():s.target.asString());}
 getChild<LLTextBox>("intro")->setText(editing);
 std::string search=getChild<LLLineEditor>("search")->getText();
 if(mTarget!=s.target || mGroup!=s.group || mSearch!=search){mTarget=s.target;mGroup=s.group;mSearch=search;bones();}
 if(mSelected!=s.selected){mSelected=s.selected;getChild<LLScrollListCtrl>("bones")->setValue(s.selected);controls();}
 if(!gFocusMgr.getMouseCapture())mSliderTransaction=false;
 if(!mSliderTransaction && AurexaPose::values()!=mDisplayed)controls();
 getChild<LLTextBox>("status")->setText(s.message);
 getChild<LLButton>("rotate_mode")->setToggleState(!s.move);
 getChild<LLButton>("move_mode")->setToggleState(s.move);
 bool active=!s.bones.empty();
 getChild<LLCheckBoxCtrl>("fine")->setValue(s.fine);
 getChild<LLCheckBoxCtrl>("handles")->setValue(s.handles);
 {
  auto* hide=getChild<LLButton>("hide_controls");
  const std::string label=s.handles?"Hide markers":"Show markers";
  if(hide->getLabelUnselected()!=label){hide->setLabel(label);hide->setLabelSelected(label);}
  hide->setToggleState(!s.handles);
 }
 getChild<LLButton>("end")->setEnabled(active);
 for(const char* id:{"x_less","x_more","y_less","y_more","z_less","z_more"})getChild<LLButton>(id)->setEnabled(active && !s.selected.empty());
 for(const char* id:{"undo","redo","reset_all","save","load","export","import"})getChild<LLUICtrl>(id)->setEnabled(active);
 for(const char* id:{"x","y","z","reset_bone","mirror"})getChild<LLUICtrl>(id)->setEnabled(active && !s.selected.empty());
 for(const char* id:{"mirror_pose","look_camera","ground_pose","hand_preset","hand_side","symmetric","keep_grounded"})getChild<LLUICtrl>(id)->setEnabled(active);
 getChild<LLCheckBoxCtrl>("symmetric")->setValue(s.symmetric);
 LLFloater::draw();
}
void LLFloaterAurexaPose::file(bool importing){
 if(AurexaPose::session().bones.empty()){AurexaPose::session().message="Start posing an avatar first.";return;}
 auto& picker=LLFilePicker::instance();
 if(importing){
  if(!picker.getOpenFile(LLFilePicker::FFLOAD_XML))return;llifstream input(picker.getFirstFile(),std::ios::binary);input.seekg(0,std::ios::end);auto size=input.tellg();if(size<0 || size>1024*1024){AurexaPose::session().message="Pose file rejected: maximum size is 1 MB.";return;}input.seekg(0);
  LLSD pose;if(LLSDSerialize::fromXML(pose,input)>0 && AurexaPose::load(pose))AurexaPose::session().message="Imported pose. Save with a name to keep it in your library.";else AurexaPose::session().message="Import failed: invalid or incompatible Aelo pose XML.";
 }else{
  if(!picker.getSaveFile(LLFilePicker::FFSAVE_XML,"Aurexa-pose.xml"))return;llofstream output(picker.getFirstFile(),std::ios::binary);LLSDSerialize::toPrettyXML(AurexaPose::snapshot(),output);output.flush();AurexaPose::session().message=output.good()?"Pose exported as Aelo XML (not an uploaded SL animation).":"Could not write pose file.";
 }
}
