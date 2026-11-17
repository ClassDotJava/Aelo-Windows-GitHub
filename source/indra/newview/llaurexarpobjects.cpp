/** Local home-object registry and bounded interactions. LGPL-2.1-only. */
#include "llviewerprecompiledheaders.h"
#include "llaurexarpobjects.h"
#include "llaurexarpobjectpicker.h"
#include "llaurexarp.h"
#include "llaurexathemepalette.h"
#include "llviewerparcelmgr.h"
#include "llviewercamera.h"
#include "llrender2dutils.h"
#include "llfontgl.h"
#include <ctime>
#include "llviewercontrol.h"
#include "llsdutil.h"
#include "llagent.h"
#include "llagentcamera.h"
#include "llviewerregion.h"
#include "llviewerobjectlist.h"
#include "llviewerobject.h"
#include "llviewerwindow.h"
#include "llvoavatarself.h"
#include "llselectmgr.h"
#include "llframetimer.h"
#include "llsdutil_math.h"
#include "message.h"
#include <set>
namespace {
std::string activeID,activeLabel;double elapsed=0,amount=0,nextFallback=0;LLUUID region;
std::map<LLUUID,std::string> names;std::set<LLUUID> requested;std::vector<LLUUID> queue;
std::map<LLUUID,LLUUID> owners;
std::string objectName(LLViewerObject* object){
 if(auto* node=LLSelectMgr::instance().getSelection()->findNode(object);node&&!node->mName.empty())return node->mName;
 auto it=names.find(object->getID());return it==names.end()?std::string():it->second;
}
void ask(LLViewerObject* object){if(object&&requested.size()<512&&requested.insert(object->getID()).second)queue.push_back(object->getID());}
LLViewerObject* resolve(LLSD& entry){
 if(!gAgent.getRegion()||entry["region"].asUUID()!=gAgent.getRegion()->getRegionID())return nullptr;
 auto* object=gObjectList.findObject(entry["object"].asUUID());
 if(!object){
  const auto origin=ll_vector3d_from_sd(entry["position"]);double best=std::clamp(AurexaRP::config()["fallback_radius"].asReal(),1.,32.);const auto original=entry["original_name"].asString();
  if(original.empty())return nullptr;
  for(const auto& pair:names)if(pair.second==original)if(auto* candidate=gObjectList.findObject(pair.first)){
   if(candidate->getRegion()!=gAgent.getRegion()||candidate->isAvatar()||candidate->isAttachment())continue;
   const double distance=(candidate->getPositionGlobal()-origin).length();if(distance<best){best=distance;object=candidate;}
  }
  if(object)entry["object"]=object->getID();
 }
 if(!object||object->isDead()||object->getRegion()!=gAgent.getRegion()||object->isAvatar()||object->isAttachment())return nullptr;
 entry["position"]=ll_sd_from_vector3d(object->getPositionGlobal());return object;
}
bool sittingOn(LLViewerObject* object){auto* parent=isAgentAvatarValid()?dynamic_cast<LLViewerObject*>(gAgentAvatarp->getParent()):nullptr;return parent&&parent->getRootEdit()==object->getRootEdit();}
}
namespace AurexaRPObjects {
std::string name(LLViewerObject* object){if(!object)return "";ask(object);return objectName(object);}
LLUUID owner(LLViewerObject* object)
{
    if (!object) return LLUUID::null;
    ask(object);
    const auto found=owners.find(object->getID());
    return found==owners.end()?LLUUID::null:found->second;
}
void properties(const LLUUID& object,const std::string& name,const LLUUID& owner){
 if(!requested.count(object))return;
 if(names.size()<512||names.count(object))names[object]=name.substr(0,255);
 if(owners.size()<512||owners.count(object))owners[object]=owner;
 auto& entries=AurexaRP::data()["objects"];for(S32 i=0;i<entries.size();++i)if(entries[i]["object"].asUUID()==object)entries[i]["original_name"]=name.substr(0,255);
}
LLSD nearby(){
 LLSD out=LLSD::emptyArray();if(!gAgent.getRegion())return out;std::vector<std::pair<double,LLViewerObject*>> found;
 for(S32 i=0;i<gObjectList.getNumObjects();++i)if(auto* o=gObjectList.getObject(i)){
  if(o->isDead()||o->isAvatar()||o->isAttachment()||o->getRootEdit()!=o||o->getRegion()!=gAgent.getRegion())continue;
  const double distance=(o->getPositionGlobal()-gAgent.getPositionGlobal()).length();if(distance<=32.)found.emplace_back(distance,o);
 }
 std::sort(found.begin(),found.end(),[](const auto& a,const auto& b){return a.first<b.first;});
 for(size_t i=0;i<std::min(size_t(128),found.size());++i){auto* o=found[i].second;ask(o);LLSD row;row["id"]=o->getID();row["name"]=objectName(o);row["distance"]=found[i].first;out.append(row);}return out;
}
bool assign(LLViewerObject* object,const std::string& type,const std::string& label,const LLSD& effects){
 if(!AurexaRP::active()||!object||object->isDead()||object->isAvatar()||object->isAttachment()||object->getRegion()!=gAgent.getRegion()||!AurexaRP::config()["objects"].has(type))return false;
 object=object->getRootEdit();if(!object)return false;auto& entries=AurexaRP::data()["objects"];if(entries.size()>=64){AurexaRP::setStatus("Remove an assignment before adding more (64 maximum).");return false;}
 for(S32 i=0;i<entries.size();++i)if(entries[i]["object"].asUUID()==object->getID()&&entries[i]["type"].asString()==type){AurexaRP::setStatus("That object already has this role.");return false;}
 ask(object);LLSD entry;entry["id"]=LLUUID::generateNewID();entry["object"]=object->getID();entry["region"]=gAgent.getRegion()->getRegionID();entry["position"]=ll_sd_from_vector3d(object->getPositionGlobal());entry["original_name"]=objectName(object);entry["name"]=label.empty()?type:label.substr(0,80);entry["type"]=type;
 entry["radius"]=AurexaRP::config()["interaction_radius"];entry["duration"]=AurexaRP::config()["interaction_seconds"];entry["mode"]="either";entry["effects"]=effects.isArray()&&effects.size()==4?effects:AurexaRP::config()["objects"][type];entries.append(entry);AurexaRP::save();AurexaRP::setStatus(type+" assigned. Move near it to interact.");return true;
}
void remove(const std::string& id){auto& entries=AurexaRP::data()["objects"];for(S32 i=0;i<entries.size();++i)if(entries[i]["id"].asString()==id){entries.erase(i);break;}AurexaRP::save();}
void rename(const std::string& id,const std::string& name){auto& entries=AurexaRP::data()["objects"];for(S32 i=0;i<entries.size();++i)if(entries[i]["id"].asString()==id)entries[i]["name"]=name.substr(0,80);AurexaRP::save();}
void beginPick(const std::string& type)
{
    if (!AurexaRP::config()["objects"].has(type)) return;
    AurexaRPObjectPicker::begin({"Assign " + type, {}, false}, [type](const AurexaRPObjectPicker::Hit* hit)
    {
        if (hit) assign(gObjectList.findObject(hit->object), type, type);
    });
}
void reset(){cancelPick();region.setNull();names.clear();owners.clear();requested.clear();queue.clear();nextFallback=0;}
void cancelPick(){AurexaRPObjectPicker::cancel();activeID.clear();activeLabel.clear();elapsed=amount=0;}
bool nearType(const std::string& type){if(!AurexaRP::active())return false;auto& entries=AurexaRP::data()["objects"];for(S32 i=0;i<entries.size();++i)if(entries[i]["type"].asString()==type)if(auto* object=resolve(entries[i])){
 const double radius=type=="Wardrobe"?gSavedPerAccountSettings.getF32("AurexaRPWardrobeRadius"):std::clamp(entries[i]["radius"].asReal(),.5,20.);
 if(AurexaRPStats::withinRange((object->getPositionGlobal()-gAgent.getPositionGlobal()).length(),radius,true))return true;
 }return false;}
void update(double dt){
 if(!gAgent.getRegion())return;
 if(region!=gAgent.getRegion()->getRegionID()){region=gAgent.getRegion()->getRegionID();names.clear();owners.clear();requested.clear();queue.clear();if(AurexaRP::data()["objects"].size())nearby();}
 const double now=LLFrameTimer::getElapsedSeconds();if(now>=nextFallback){nextFallback=now+15.;bool missing=false;for(const auto& e:llsd::inArray(AurexaRP::data()["objects"]))if(e["region"].asUUID()==region&&!gObjectList.findObject(e["object"].asUUID()))missing=true;if(missing){requested.clear();queue.clear();nearby();}}
 for(int n=0;n<4&&!queue.empty();++n){const auto id=queue.back();queue.pop_back();if(auto* object=gObjectList.findObject(id)){LLMessageSystem* msg=gMessageSystem;msg->newMessageFast(_PREHASH_RequestObjectPropertiesFamily);msg->nextBlockFast(_PREHASH_AgentData);msg->addUUIDFast(_PREHASH_AgentID,gAgent.getID());msg->addUUIDFast(_PREHASH_SessionID,gAgent.getSessionID());msg->nextBlockFast(_PREHASH_ObjectData);msg->addU32Fast(_PREHASH_RequestFlags,0);msg->addUUIDFast(_PREHASH_ObjectID,id);msg->sendReliable(object->getRegion()->getHost());}}
 auto& entries=AurexaRP::data()["objects"];S32 chosen=-1;double best=1.e9;
 for(S32 i=0;i<entries.size()&&i<64;++i){auto& e=entries[i];if(e["type"].asString()=="Wardrobe"||e["type"].asString()=="Fridge/Kitchen")continue;
 if(auto* object=resolve(e)){const double distance=(object->getPositionGlobal()-gAgent.getPositionGlobal()).length();const bool seated=sittingOn(object);const auto mode=e["mode"].asString();if((mode=="sit"&&!seated)||(mode=="near"&&!AurexaRPStats::withinRange(distance,std::clamp(e["radius"].asReal(),.5,20.),true)))continue;
 if((seated||AurexaRPStats::withinRange(distance,std::clamp(e["radius"].asReal(),.5,20.),true))&&distance<best){chosen=i;best=distance;}}
 }
 if(chosen<0){activeID.clear();activeLabel.clear();elapsed=amount=0;return;}
 auto& entry=entries[chosen];if(activeID!=entry["id"].asString()){activeID=entry["id"].asString();elapsed=0;}
 activeLabel=entry["name"].asString();
 const auto type=entry["type"].asString();
 const double speed=AurexaRP::interactionSpeed(AurexaRP::InteractionKind::Object,type);
 elapsed+=std::clamp(dt,0.,2.)*speed;
 const double duration=std::clamp(entry["duration"].asReal(),1.,300.);
 amount=std::min(1.,elapsed/duration);
 if(amount>=1.){double bonus=type=="TV"&&isAgentAvatarValid()&&gAgentAvatarp->isSitting()?std::clamp(AurexaRP::config()["tv_seated_bonus"].asReal(),1.,3.):1.;AurexaRP::restore(entry["effects"],dt*bonus);}
}
double progress(){return AurexaRPZones::interaction().empty()?amount:AurexaRPZones::progress();}
std::string interaction(){const auto zone=AurexaRPZones::interaction();return zone.empty()?activeLabel:zone;}
}

namespace
{
using Ring=std::vector<LLVector3>;
constexpr int zoneLimit=128, cornerLimit=64;
constexpr F32 grid=.5f;
struct Draft
{
    LLUUID region;
    int parcel=0;
    std::string type,label;
    bool polygon=false,dragging=false;
    Ring points,redo,original;
    LLVector3 cursor,dragStart;
    std::string editMode;
    LLSD zone;
    int handle=-1;
};
struct Outline
{
    LLSD zone;
    Ring points;
};
Draft draft;
struct CameraReturn
{
    LLUUID region;
    LLAgentCamera::PhotoView view;
};
CameraReturn setupView;
struct ZoneEdit
{
    LLSD before,after;
};
std::vector<ZoneEdit> undoEdits,redoEdits;
std::vector<Outline> outlines,studioPreview;
LLSD selectedZone;
LLUUID zoneRegion,touched;
int zoneParcel=0;
double zoneElapsed=0.,zoneProgress=0.,lastTouch=0.;
std::string zoneLabel;

double zoneDuration(const LLSD& zone)
{
    const auto& duration=zone["duration"];
    return duration.isDefined()?std::clamp(duration.asReal(),1.,300.):12.;
}

int parcelID(){return LLViewerParcelMgr::instance().getAgentParcelId();}

bool currentParcel(const LLSD& zone)
{
    return gAgent.getRegion()&&parcelID()>0&&zone["region"].asUUID()==gAgent.getRegion()->getRegionID()
        &&zone["parcel"].asInteger()==parcelID();
}

Ring rectangle(const LLVector3& a,const LLVector3& b)
{
    return {{a.mV[VX],a.mV[VY],a.mV[VZ]},{b.mV[VX],a.mV[VY],a.mV[VZ]},
            {b.mV[VX],b.mV[VY],a.mV[VZ]},{a.mV[VX],b.mV[VY],a.mV[VZ]}};
}

F32 cross(const LLVector3& a,const LLVector3& b,const LLVector3& c)
{
    return (b.mV[VX]-a.mV[VX])*(c.mV[VY]-a.mV[VY])-(b.mV[VY]-a.mV[VY])*(c.mV[VX]-a.mV[VX]);
}

bool onEdge(const LLVector3& a,const LLVector3& b,const LLVector3& c)
{
    return std::abs(cross(a,b,c))<.0001f
        &&c.mV[VX]>=std::min(a.mV[VX],b.mV[VX])&&c.mV[VX]<=std::max(a.mV[VX],b.mV[VX])
        &&c.mV[VY]>=std::min(a.mV[VY],b.mV[VY])&&c.mV[VY]<=std::max(a.mV[VY],b.mV[VY]);
}

F32 area(const Ring& points)
{
    if(points.size()<3) return 0;
    F32 sum=0;
    for(size_t i=0,j=points.size()-1;i<points.size();j=i++)
        sum+=points[j].mV[VX]*points[i].mV[VY]-points[i].mV[VX]*points[j].mV[VY];
    return std::abs(sum)*.5f;
}

bool validRing(const Ring& points,F32 width)
{
    if(points.size()<3||points.size()>cornerLimit||area(points)<.25f) return false;
    for(size_t i=0;i<points.size();++i)
    {
        const auto& a=points[i];
        const auto& b=points[(i+1)%points.size()];
        if(!a.isFinite()||a.mV[VX]<0||a.mV[VY]<0||a.mV[VX]>=width||a.mV[VY]>=width
           ||a.mV[VZ]<-64||a.mV[VZ]>4096||(b-a).lengthSquared()<.0625f) return false;
        for(size_t j=i+2;j<points.size();++j)
        {
            if(i==0&&j+1==points.size()) continue;
            const auto& c=points[j];
            const auto& d=points[(j+1)%points.size()];
            if(onEdge(a,b,c)||onEdge(a,b,d)||onEdge(c,d,a)||onEdge(c,d,b)) return false;
            if(cross(a,b,c)*cross(a,b,d)<0&&cross(c,d,a)*cross(c,d,b)<0) return false;
        }
    }
    return true;
}

Ring pointsFor(const LLSD& zone)
{
    Ring points;
    const auto list=zone["points"];
    if(!list.isArray()||list.size()<3||list.size()>cornerLimit) return points;
    for(const auto& item:llsd::inArray(list))
    {
        if(!item.isArray()||item.size()!=3) return {};
        for(int i=0;i<3;++i)
            if((!item[i].isInteger()&&!item[i].isReal())||!std::isfinite(item[i].asReal())) return {};
        points.push_back(ll_vector3_from_sd(item));
    }
    return points;
}

LLSD encodeRing(const Ring& points)
{
    LLSD list=LLSD::emptyArray();
    for(const auto& point:points) list.append(ll_sd_from_vector3(point));
    return list;
}

bool isLocalFurniture(const LLViewerObject* object)
{
    return object&&!object->isDead()&&!object->isAvatar()&&!object->isAttachment()
        &&object->getRegion()==gAgent.getRegion();
}

LLViewerObject* localRoot(const LLUUID& id)
{
    auto* object=gObjectList.findObject(id);
    return isLocalFurniture(object)?object->getRootEdit():nullptr;
}

LLViewerObject* currentSeat()
{
    if(!isAgentAvatarValid()||!gAgentAvatarp->isSitting()) return nullptr;
    auto* seat=dynamic_cast<LLViewerObject*>(gAgentAvatarp->getParent());
    return isLocalFurniture(seat)?seat:nullptr;
}

Ring worldPoints(const LLSD& zone)
{
    auto points=pointsFor(zone);
    if(auto* anchor=localRoot(zone["anchor"].asUUID());anchor&&zone["anchor_origin"].isArray())
    {
        const auto shift=anchor->getPositionRegion()-ll_vector3_from_sd(zone["anchor_origin"]);
        for(auto& point:points) point+=shift;
    }
    return points;
}

F32 zoneHeight(const LLSD& zone)
{
    return zone["height"].isDefined()?llclamp(F32(zone["height"].asReal()),.5f,30.f):3.f;
}

bool inside(const Ring& points,const LLVector3& pos,F32 height,bool bedSeat=false)
{
    if(points.size()<3||!AurexaRPStats::withinZoneHeight(pos.mV[VZ],points.front().mV[VZ],height,bedSeat))
        return false;
    bool hit=false;
    for(size_t i=0,j=points.size()-1;i<points.size();j=i++)
    {
        const auto& a=points[j];
        const auto& b=points[i];
        if(onEdge(a,b,pos)) return true;
        if((a.mV[VY]>pos.mV[VY])!=(b.mV[VY]>pos.mV[VY])
           &&pos.mV[VX]<(b.mV[VX]-a.mV[VX])*(pos.mV[VY]-a.mV[VY])/(b.mV[VY]-a.mV[VY])+a.mV[VX])
            hit=!hit;
    }
    return hit;
}

bool bedPartInside(const Ring& points,F32 height,const LLViewerObject* part)
{
    return part&&LLViewerParcelMgr::instance().inAgentParcel(part->getPositionGlobal())
        &&inside(points,part->getPositionRegion(),height,true);
}

bool insideParcel(const Ring& points)
{
    auto* region=gAgent.getRegion();
    if(!region) return false;
    for(const auto& point:points)
        if(!LLViewerParcelMgr::instance().inAgentParcel(region->getPosGlobalFromRegion(point))) return false;
    return true;
}

bool addZone(LLSD zone,const Ring& points)
{
    auto* region=gAgent.getRegion();
    if(!AurexaRP::active()||!region||parcelID()<=0||!validRing(points,region->getWidth())
        ||!AurexaRP::config()["objects"].has(zone["type"].asString())
        ||AurexaRP::savedData()["zones"].size()>=zoneLimit||!insideParcel(points)) return false;
    zone["id"]=LLUUID::generateNewID();
    zone["region"]=region->getRegionID();
    zone["parcel"]=parcelID();
    zone["points"]=encodeRing(points);
    zone["enabled"]=true;
    AurexaRP::data()["zones"].append(zone);
    AurexaRP::save();
    AurexaRP::setStatus("Zone saved for this parcel.");
    return true;
}

LLVector3 centerOf(const Ring& ring)
{
    LLVector3 center;
    for(const auto& point:ring) center+=point;
    if(!ring.empty()) center*=1.f/F32(ring.size());
    return center;
}

bool saveEdit(const LLSD& row)
{
    const auto& zones=AurexaRP::savedData()["zones"];
    for(int i=0;i<zones.size();++i)
        if(zones[i]["id"].asUUID()==row["id"].asUUID())
        {
            AurexaRP::data()["zones"][i]=row;
            AurexaRP::save();
            return true;
        }
    return false;
}

void restoreSetupView()
{
    const auto saved=setupView;
    setupView=CameraReturn();
    if(saved.region.isNull()||!gAgent.getRegion()||saved.region!=gAgent.getRegion()->getRegionID()
       ||gAgentCamera.cameraMouselook()||gAgent.getTeleportState()!=LLAgent::TELEPORT_NONE) return;
    gAgentCamera.restorePhotoView(saved.view);
}

bool sample(S32 x,S32 y,LLVector3& point)
{
    auto* region=gAgent.getRegion();
    if(!gViewerWindow||!region||draft.region!=region->getRegionID()||draft.parcel!=parcelID()) return false;
    LLVector3d position;
    if(draft.points.empty())
    {
        const auto pick=gViewerWindow->pickImmediate(x,y,false,true);
        const auto object=pick.getObject();
        if(pick.mPickType!=LLPickInfo::PICK_LAND&&(!object||object->isAvatar()||object->isAttachment()
           ||object->getRegion()!=region)) return false;
        position=pick.mPosGlobal;
    }
    else if(!gViewerWindow->mousePointOnPlaneGlobal(position,x,y,region->getPosGlobalFromRegion(draft.points.front()),
                                                    LLVector3(0,0,1))) return false;
    point=region->getPosRegionFromGlobal(position);
    for(int i=0;i<2;++i) point.mV[i]=std::round(point.mV[i]/grid)*grid;
    return point.isFinite()&&point.mV[VX]>=0&&point.mV[VY]>=0
        &&point.mV[VX]<region->getWidth()&&point.mV[VY]<region->getWidth();
}

LLColor4 zoneColor(const LLSD& zone)
{
    const auto& p=AurexaThemePalette::current();
    const auto color=zone["color"].asString();
    if(color.size()==6&&color.find_first_not_of("0123456789abcdefABCDEF")==std::string::npos)
    {
        const auto rgb=std::stoul(color,nullptr,16);
        return LLColor4(F32(rgb>>16)/255.f,F32((rgb>>8)&255)/255.f,F32(rgb&255)/255.f,1);
    }
    const auto type=zone["type"].asString();
    if(type=="Bed") return p.fills[0];
    if(type=="Fridge/Kitchen") return p.fills[1];
    if(type=="Shower"||type=="Toilet/Bath") return p.fills[2];
    if(type=="TV") return p.fills[3];
    return p.accent;
}

bool project(const LLVector3& p,LLCoordGL& screen)
{
    return LLViewerCamera::getInstance()->projectPosAgentToScreen(gAgent.getRegion()->getPosAgentFromRegion(p),screen,false);
}

void edge(const LLVector3& a,const LLVector3& b,const LLColor4& color)
{
    LLCoordGL x,y;
    if(project(a,x)&&project(b,y)) gl_line_2d(x.mX,x.mY,y.mX,y.mY,color);
}

void drawVolume(const Ring& points,const LLSD& zone,F32 opacity)
{
    if(points.empty()) return;
    const auto color=zoneColor(zone);
    const LLVector3 up(0,0,zoneHeight(zone));
    for(size_t i=0,j=points.size()-1;i<points.size();j=i++)
    {
        edge(points[j],points[i],color%opacity);
        edge(points[j]+up,points[i]+up,color%(opacity*.8f));
        edge(points[i],points[i]+up,color%(opacity*.64f));
    }
    LLCoordGL title;
    if(project(points.front()+up,title))
        LLFontGL::getFontSansSerifSmall()->renderUTF8(zone["name"].asString(),0,F32(title.mX+7),F32(title.mY+6),
            AurexaThemePalette::current().text,LLFontGL::LEFT,LLFontGL::BASELINE,LLFontGL::BOLD,LLFontGL::DROP_SHADOW);
    if(AurexaRPZones::setupActive())
        for(const auto& spot:llsd::inArray(zone["serving"]))
        {
            LLCoordGL marker;
            if(!project(points.front()+ll_vector3_from_sd(spot["offset"]),marker)) continue;
            gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
            const auto ink=color%opacity;
            gGL.color4fv(ink.mV);
            gl_circle_2d(F32(marker.mX),F32(marker.mY),5,16,false);
            LLFontGL::getFontSansSerifSmall()->renderUTF8(spot["name"].asString(),0,F32(marker.mX+9),F32(marker.mY),
                AurexaThemePalette::current().text,LLFontGL::LEFT,LLFontGL::BASELINE,LLFontGL::NORMAL,LLFontGL::DROP_SHADOW);
        }
}
}

namespace AurexaRPZones
{
bool begin(const std::string& type,const std::string& label,bool polygon)
{
    if(!AurexaRP::active()||!gAgent.getRegion()||parcelID()<=0||!AurexaRP::config()["objects"].has(type)) return false;
    studioPreview.clear();
    draft=Draft();
    draft.region=gAgent.getRegion()->getRegionID();
    draft.parcel=parcelID();
    draft.type=type;
    draft.label=label.empty()?type:label.substr(0,80);
    draft.polygon=polygon;
    AurexaRP::setStatus(polygon?"Click corners. Use Finish polygon to save or Esc to cancel.":
        "Drag across the floor to draw the zone. Press Esc to cancel.");
    return true;
}

bool drawing(){return !draft.type.empty();}
bool setupActive(){return drawing()||setupView.region.notNull()||!studioPreview.empty();}
void cancel(){draft=Draft();studioPreview.clear();restoreSetupView();}

bool overhead()
{
    if(!AurexaRP::active()||!gAgent.getRegion()||gAgentCamera.cameraMouselook()) return false;
    if(setupView.region.notNull()){restoreSetupView();return true;}
    setupView.region=gAgent.getRegion()->getRegionID();
    setupView.view=gAgentCamera.capturePhotoView();
    const auto focus=gAgent.getPositionGlobal();
    gAgentCamera.setFocusOnAvatar(false,false,false);
    // Slight offset keeps the world-up orientation stable directly above the avatar.
    gAgentCamera.setCameraPosAndFocusGlobal(focus+LLVector3d(0.,-1.,16.),focus,LLUUID::null);
    return true;
}

bool beginEdit(const LLSD& zone,const std::string& mode)
{
    if(!currentParcel(zone)||(mode!="move"&&mode!="resize"&&mode!="rotate")) return false;
    const auto points=worldPoints(zone);
    if(points.size()<3||!begin(zone["type"].asString(),zone["name"].asString(),false)) return false;
    draft.points=points;
    draft.original=points;
    draft.zone=zone;
    draft.editMode=mode;
    draft.cursor=points.front();
    AurexaRP::setStatus(mode=="resize"?"Drag a corner handle on the floor. Press Esc to finish editing.":
        mode=="rotate"?"Drag around the center handle to rotate. Press Esc to finish editing.":
        "Drag on the zone’s floor plane to move it. Press Esc to finish editing.");
    return true;
}
bool finish()
{
    if(!draft.editMode.empty()){cancel();return true;}
    const auto ring=draft.polygon?draft.points:draft.points.empty()?Ring():rectangle(draft.points.front(),draft.cursor);
    LLSD row;
    row["type"]=draft.type;
    row["name"]=draft.label;
    row["height"]=3.;
    if(!drawing()||!gAgent.getRegion()||draft.region!=gAgent.getRegion()->getRegionID()||draft.parcel!=parcelID()
        ||!addZone(row,ring))
    {
        AurexaRP::setStatus("Draw a valid zone with at least three non-crossing corners on this parcel.");
        return false;
    }
    cancel();
    return true;
}

bool pointer(S32 x,S32 y,bool down)
{
    if(!drawing()||!AurexaRP::active()) return false;
    LLVector3 point;
    if(!draft.editMode.empty())
    {
        if(down)
        {
            if(!sample(x,y,point)) return true;
            draft.dragStart=point;
            draft.handle=-1;
            if(draft.editMode=="resize")
            {
                F32 best=19.f*19.f;
                for(int i=0;i<int(draft.points.size());++i)
                {
                    LLCoordGL screen;
                    if(!project(draft.points[i],screen)) continue;
                    const F32 dx=F32(x-screen.mX),dy=F32(y-screen.mY);
                    if(dx*dx+dy*dy<best){best=dx*dx+dy*dy;draft.handle=i;}
                }
                if(draft.handle<0) return true;
            }
            draft.original=draft.points;
            draft.dragging=true;
        }
        else if(draft.dragging)
        {
            hover(x,y);
            draft.dragging=false;
            if(!validRing(draft.points,gAgent.getRegion()->getWidth())||!insideParcel(draft.points))
            {
                draft.points=draft.original;
                AurexaRP::setStatus("Keep the zone inside the current parcel with a valid shape.");
                return true;
            }
            auto updated=draft.zone;
            updated["points"]=encodeRing(draft.points);
            if(auto* anchor=localRoot(updated["anchor"].asUUID()))
                updated["anchor_origin"]=ll_sd_from_vector3(anchor->getPositionRegion());
            if(saveEdit(updated))
            {
                if(undoEdits.size()>=32) undoEdits.erase(undoEdits.begin());
                undoEdits.push_back({draft.zone,updated});
                redoEdits.clear();
                draft.zone=updated;
                AurexaRP::setStatus("Zone adjusted. Ctrl+Z undoes the change.");
            }
        }
        return true;
    }
    if(!down)
    {
        if(draft.dragging)
        {
            draft.dragging=false;
            if(sample(x,y,point))
            {
                draft.cursor=point;
                if(finish()) return true;
            }
            draft.points.clear();
        }
        return true;
    }
    if(!sample(x,y,point)) return true;
    if(!draft.polygon)
    {
        draft.points={point};
        draft.dragging=true;
    }
    else if(draft.points.size()<cornerLimit&&(draft.points.empty()||(point-draft.points.back()).lengthSquared()>=.25f))
    {
        draft.points.push_back(point);
        draft.redo.clear();
    }
    draft.cursor=point;
    return true;
}

void hover(S32 x,S32 y)
{
    if(!drawing()||draft.points.empty()||!sample(x,y,draft.cursor)) return;
    if(!draft.dragging||draft.editMode.empty()) return;
    draft.points=draft.original;
    if(draft.editMode=="resize")
    {
        const auto index=size_t(draft.handle);
        if(index>=draft.points.size()) return;
        const bool box=draft.points.size()==4&&
            (draft.points[0].mV[VX]==draft.points[3].mV[VX]&&draft.points[0].mV[VY]==draft.points[1].mV[VY]);
        if(box)
        {
            const auto opposite=draft.points[(index+2)%4];
            draft.points=rectangle(draft.cursor,opposite);
        }
        else draft.points[index]=draft.cursor;
    }
    else if(draft.editMode=="move")
    {
        const auto shift=draft.cursor-draft.dragStart;
        for(auto& point:draft.points) point+=shift;
    }
    else
    {
        const auto center=centerOf(draft.original);
        const auto start=draft.dragStart-center,target=draft.cursor-center;
        if(start.lengthSquared()<.1f||target.lengthSquared()<.1f) return;
        const F32 angle=std::round((std::atan2(target.mV[VY],target.mV[VX])-std::atan2(start.mV[VY],start.mV[VX]))
                                   /(5.f*DEG_TO_RAD))*5.f*DEG_TO_RAD;
        for(auto& point:draft.points)
        {
            const auto delta=point-center;
            point.mV[VX]=center.mV[VX]+std::cos(angle)*delta.mV[VX]-std::sin(angle)*delta.mV[VY];
            point.mV[VY]=center.mV[VY]+std::sin(angle)*delta.mV[VX]+std::cos(angle)*delta.mV[VY];
        }
    }
}

bool undo(bool redo)
{
    if(!drawing()||draft.dragging) return false;
    if(draft.polygon)
    {
        auto& from=redo?draft.redo:draft.points;
        auto& to=redo?draft.points:draft.redo;
        if(!from.empty()){to.push_back(from.back());from.pop_back();}
        return true;
    }
    if(draft.editMode.empty()) return false;
    auto& from=redo?redoEdits:undoEdits;
    auto& to=redo?undoEdits:redoEdits;
    if(from.empty()) return true;
    const auto operation=from.back();
    const auto& row=redo?operation.after:operation.before;
    if(!currentParcel(row)||!saveEdit(row)) return true;
    from.pop_back();
    to.push_back(operation);
    if(draft.zone["id"].asUUID()==row["id"].asUUID())
    {
        draft.zone=row;
        draft.points=worldPoints(row);
    }
    return true;
}

void reset()
{
    cancel();
    outlines.clear();
    undoEdits.clear();
    redoEdits.clear();
    selectedZone=LLSD();
    zoneElapsed=zoneProgress=lastTouch=0.;
    zoneLabel.clear();
    zoneRegion.setNull();
    touched.setNull();
    zoneParcel=0;
}

bool hasClosets()
{
    for(const auto& zone:llsd::inArray(AurexaRP::savedData()["zones"]))
        if(zone["type"].asString()=="Wardrobe"&&zone["enabled"].asBoolean()) return true;
    return false;
}

bool contains(const std::string& type)
{
    auto* region=gAgent.getRegion();
    if(!region) return false;
    const auto pos=region->getPosRegionFromGlobal(gAgent.getPositionGlobal());
    const auto* seat=type=="Bed"?currentSeat():nullptr;
    for(const auto& zone:llsd::inArray(AurexaRP::savedData()["zones"]))
    {
        if(zone["type"].asString()!=type||!zone["enabled"].asBoolean()||!currentParcel(zone)) continue;
        const auto points=worldPoints(zone);
        const auto height=zoneHeight(zone);
        const bool requiresBed=type=="Bed"&&zone["activation"].asString()=="sit";
        auto* assigned=requiresBed?localRoot(zone["object"].asUUID()):nullptr;
        if(requiresBed&&(!assigned||!sittingOn(assigned))) continue;
        if(inside(points,pos,height)||bedPartInside(points,height,seat)||bedPartInside(points,height,assigned))
            return true;
    }
    return false;
}

LLSD current(){return selectedZone;}
LLSD servingSpots(bool nearby)
{
    LLSD result=LLSD::emptyArray();
    if(!gAgent.getRegion()||!currentParcel(selectedZone)||selectedZone["type"].asString()!="Fridge/Kitchen") return result;
    const auto points=worldPoints(selectedZone);
    if(points.empty()) return result;
    const auto position=gAgent.getRegion()->getPosRegionFromGlobal(gAgent.getPositionGlobal());
    for(const auto& spot:llsd::inArray(selectedZone["serving"]))
    {
        const auto point=points.front()+ll_vector3_from_sd(spot["offset"]);
        if(!nearby||(position-point).lengthSquared()<=6.25f) result.append(spot);
    }
    return result;
}

bool setServingSpot(const std::string& label,const std::string& recipe,const LLUUID& remove,const LLVector3d* point)
{
    if(!AurexaRP::active()||selectedZone["type"].asString()!="Fridge/Kitchen"||!currentParcel(selectedZone)) return false;
    const auto& zones=AurexaRP::savedData()["zones"];
    for(int i=0;i<zones.size();++i)
    {
        if(zones[i]["id"].asUUID()!=selectedZone["id"].asUUID()) continue;
        LLSD zone=zones[i];
        auto& spots=zone["serving"];
        if(remove.notNull())
        {
            for(int j=0;j<spots.size();++j) if(spots[j]["id"].asUUID()==remove){spots.erase(j);break;}
        }
        else
        {
            if(recipe.empty()||spots.size()>=32) return false;
            size_t total=0;
            for(const auto& other:llsd::inArray(zones)) total+=other["serving"].size();
            if(total>=256) return false;
            const auto points=worldPoints(zone);
            if(points.empty()) return false;
            LLSD spot;
            spot["id"]=LLUUID::generateNewID();
            spot["name"]=label.empty()?"Serving spot":label.substr(0,80);
            spot["recipe"]=recipe;
            const auto position=gAgent.getRegion()->getPosRegionFromGlobal(point?*point:gAgent.getPositionGlobal());
            if(point&&!inside(points,position,zoneHeight(zone))) return false;
            spot["offset"]=ll_sd_from_vector3(position-points.front());
            spots.append(spot);
        }
        AurexaRP::data()["zones"][i]=zone;
        selectedZone=zone;
        AurexaRP::save();
        return true;
    }
    return false;
}

std::string interaction(){return zoneLabel;}
double progress(){return zoneProgress;}

void touch(S32 x,S32 y)
{
    if(!AurexaRP::active()||!gViewerWindow) return;
    for(const auto& zone:llsd::inArray(AurexaRP::savedData()["zones"]))
    {
        if(!currentParcel(zone)||!zone["enabled"].asBoolean()||zone["activation"].asString()!="touch") continue;
        const auto pick=gViewerWindow->pickImmediate(x,y,true,true).getObject();
        if(pick&&pick->getRootEdit())
        {
            touched=pick->getRootEdit()->getID();
            lastTouch=LLFrameTimer::getElapsedSeconds();
        }
        return;
    }
}

void update(double dt)
{
    auto* region=gAgent.getRegion();
    if(!region){reset();return;}
    if(zoneRegion!=region->getRegionID()||zoneParcel!=parcelID())
    {
        reset();
        zoneRegion=region->getRegionID();
        zoneParcel=parcelID();
    }
    outlines.clear();
    LLSD chosen;
    std::string bedHint;
    F32 bestArea=0;
    bool bestResting=false;
    const auto* seat=currentSeat();
    const auto pos=region->getPosRegionFromGlobal(gAgent.getPositionGlobal());
    for(const auto& zone:llsd::inArray(AurexaRP::savedData()["zones"]))
    {
        if(!currentParcel(zone)||!zone["enabled"].asBoolean()) continue;
        const auto points=worldPoints(zone);
        if(setupActive()||AurexaRP::savedData()["options"]["show_zones"].asBoolean())
            if(!points.empty()&&(centerOf(points)-pos).lengthSquared()<2304.f) outlines.push_back({zone,points});
        const auto height=zoneHeight(zone);
        const bool bed=zone["type"].asString()=="Bed";
        const bool inZone=inside(points,pos,height)||(bed&&bedPartInside(points,height,seat));
        const auto mode=zone["activation"].asString();
        if(mode=="sit")
        {
            auto* object=localRoot(zone["object"].asUUID());
            if(!object||!sittingOn(object))
            {
                if(bed&&inZone) bedHint=object?"Sit on the assigned bed":"Assign a bed in Zones";
                continue;
            }
            if(!inZone&&!(bed&&bedPartInside(points,height,object))) continue;
        }
        else if(!inZone) continue;
        if(mode=="touch")
        {
            if(touched.isNull()||touched!=zone["object"].asUUID()||!localRoot(touched)) continue;
            const bool inProgress=zoneElapsed>0.&&zone["id"].asString()==selectedZone["id"].asString();
            const double touchWindow=std::max(14.,zoneDuration(zone)+2.);
            if(!inProgress&&LLFrameTimer::getElapsedSeconds()-lastTouch>touchWindow) continue;
        }
        const F32 size=area(points);
        const bool resting=bed&&seat;
        const auto priority=zone["priority"].asInteger();
        const auto chosenPriority=chosen.isUndefined()?0:static_cast<const LLSD&>(chosen)["priority"].asInteger();
        if(chosen.isUndefined()||priority>chosenPriority
           ||(priority==chosenPriority&&((resting&&!bestResting)||(resting==bestResting&&size<bestArea))))
        {
            chosen=zone;
            bestArea=size;
            bestResting=resting;
        }
    }
    if(chosen["id"].asString()!=selectedZone["id"].asString()) zoneElapsed=zoneProgress=0.;
    selectedZone=chosen;
    zoneLabel.clear();
    if(AurexaRP::paused()) return;
    if(chosen["id"].asUUID().isNull())
    {
        zoneLabel=std::move(bedHint);
        return;
    }
    const auto type=chosen["type"].asString();
    if(type=="Wardrobe") return;
    const auto id=chosen["id"].asString();
    const auto now=double(std::time(nullptr));
    const double prior=AurexaRP::savedData()["zone_cooldowns"][id].asReal();
    const double cooldown=chosen["cooldown"].isDefined()?std::clamp(chosen["cooldown"].asReal(),15.,3600.):60.;
    const bool bed=type=="Bed";
    if(prior>0.&&now>=prior&&now-prior<cooldown)
    {
        if(bed)
        {
            zoneLabel=llformat("Rested · next rest in %.0fs",std::ceil(cooldown-(now-prior)));
            zoneProgress=1.;
        }
        return;
    }
    const double duration=zoneDuration(chosen);
    const double speed=AurexaRP::interactionSpeed(AurexaRP::InteractionKind::Zone,type);
    zoneLabel=(bed?"Resting · ":"")+chosen["name"].asString();
    zoneElapsed+=dt*speed;
    zoneProgress=std::clamp(zoneElapsed/duration,0.,1.);
    if(zoneProgress>=1.)
    {
        const bool custom=chosen["effects"].isMap();
        const double strength=chosen["strength"].isDefined()?std::clamp(chosen["strength"].asReal(),0.,2.):1.;
        const double recoveryScale=strength*(prior>0&&now-prior<cooldown*2.?.65:1.);
        if(!bed||custom)
        {
            const auto effects=custom?chosen["effects"]:AurexaRP::config()["objects"][type];
            AurexaRP::restore(effects,duration*recoveryScale);
        }
        if(bed)
        {
            const auto amount=AurexaRP::config()["bed_zone_recovery"];
            const double recovery=amount.isDefined()?AurexaRPStats::finite(amount.asReal(),3.):3.;
            LLSD rest;
            if(!custom)
            {
                rest["health"]=recovery;
                rest["sanity"]=recovery;
            }
            if(AurexaRP::energyEnabled()&&(!custom||!chosen["effects"].has("energy"))) rest["energy"]=recovery;
            if(rest.isMap()) AurexaRP::restore(rest,recoveryScale);
            zoneLabel=llformat("Rested · next rest in %.0fs",std::ceil(cooldown));
            AurexaRP::setStatus("Bed rest complete. Check your needs and the HUD cooldown.");
        }
        auto& cooldowns=AurexaRP::data()["zone_cooldowns"];
        if(cooldowns.size()>=zoneLimit&&!cooldowns.has(id)) cooldowns.erase(cooldowns.beginMap()->first);
        cooldowns[id]=now;
        if(chosen["activation"].asString()=="touch") touched.setNull();
        zoneElapsed=0.;
        zoneProgress=bed?1.:0.;
        AurexaRP::save();
    }
}

void draw()
{
    if(!AurexaRP::active()||!gAgent.getRegion()||zoneRegion!=gAgent.getRegion()->getRegionID()||zoneParcel!=parcelID()) return;
    if(!setupActive()&&!AurexaRP::savedData()["options"]["show_zones"].asBoolean()) return;
    for(const auto& outline:outlines) drawVolume(outline.points,outline.zone,setupActive()?.82f:.34f);
    for(const auto& preview:studioPreview) drawVolume(preview.points,preview.zone,.9f);
    if(!drawing()||draft.points.empty()) return;
    const auto tint=AurexaThemePalette::current().accent;
    const auto origin=draft.points.front();
    for(int i=-8;i<=8;++i)
    {
        const F32 offset=i*grid;
        const auto color=tint%(i==0?.55f:.23f);
        edge(origin+LLVector3(offset,-4,0),origin+LLVector3(offset,4,0),color);
        edge(origin+LLVector3(-4,offset,0),origin+LLVector3(4,offset,0),color);
    }
    if(!draft.editMode.empty())
    {
        drawVolume(draft.points,draft.zone,1.f);
        const auto handles=draft.editMode=="resize"?draft.points:Ring{centerOf(draft.points)};
        for(const auto& handle:handles)
        {
            LLCoordGL screen;
            if(project(handle,screen))
            {
                gl_rect_2d(screen.mX-6,screen.mY+6,screen.mX+6,screen.mY-6,tint);
                gl_rect_2d(screen.mX-3,screen.mY+3,screen.mX+3,screen.mY-3,
                           AurexaThemePalette::current().surface);
            }
        }
        return;
    }
    auto ring=draft.polygon?draft.points:rectangle(origin,draft.cursor);
    if(draft.polygon&&ring.size()<cornerLimit) ring.push_back(draft.cursor);
    LLSD row;
    row["type"]=draft.type;
    row["name"]=draft.label;
    drawVolume(ring,row,1.f);
}

LLSD portable(const LLSD& zone)
{
    auto points=pointsFor(zone);
    if(points.empty()) return LLSD();
    const auto base=points.front();
    for(auto& point:points) point-=base;
    LLSD output;
    for(const auto* field:{"type","name","height","priority","effects","duration","cooldown","strength","color"})
        if(zone.has(field)) output[field]=zone[field];
    output["points"]=encodeRing(points);
    return output;
}

bool importZone(const LLSD& source)
{
    if(!source.isMap()||!gAgent.getRegion()) return false;
    const auto name=source["name"].asString();
    if(name.empty()||name.size()>80||!AurexaRP::config()["objects"].has(source["type"].asString())) return false;
    auto points=pointsFor(source);
    if(points.empty()) return false;
    const auto origin=gAgent.getRegion()->getPosRegionFromGlobal(gAgent.getPositionGlobal())+LLVector3(0,0,-.9f);
    for(auto& point:points) point+=origin;
    LLSD row;
    row["type"]=source["type"];
    row["name"]=name;
    row["height"]=zoneHeight(source);
    row["priority"]=llclamp(source["priority"].asInteger(),-20,20);
    row["duration"]=source["duration"].isDefined()?std::clamp(source["duration"].asReal(),1.,300.):12.;
    row["cooldown"]=source["cooldown"].isDefined()?std::clamp(source["cooldown"].asReal(),15.,3600.):60.;
    row["strength"]=source["strength"].isDefined()?std::clamp(source["strength"].asReal(),0.,2.):1.;
    if(source["color"].asString().size()==6) row["color"]=source["color"];
    if(source["effects"].isMap())
        for(int i=0;i<AurexaRPStats::Count;++i)
            row["effects"][AurexaRPStats::keys[i]]=std::clamp(source["effects"][AurexaRPStats::keys[i]].asReal(),-.25,.25);
    return addZone(row,points);
}

bool starter(const std::string& type)
{
    LLSD zone;
    zone["type"]=type;
    zone["name"]=type;
    zone["points"]=encodeRing(rectangle(LLVector3(-1,-1,0),LLVector3(1,1,0)));
    return importZone(zone);
}

bool studio(bool apply)
{
    auto* region=gAgent.getRegion();
    if(!AurexaRP::active()||!region||parcelID()<=0||AurexaRP::savedData()["zones"].size()>zoneLimit-5) return false;
    if(apply)
    {
        if(studioPreview.size()!=5||zoneRegion!=region->getRegionID()||zoneParcel!=parcelID()) return false;
        for(const auto& entry:studioPreview)
            if(!insideParcel(entry.points)) return false;
        auto& zones=AurexaRP::data()["zones"];
        for(auto entry:studioPreview)
        {
            entry.zone["id"]=LLUUID::generateNewID();
            entry.zone["region"]=region->getRegionID();
            entry.zone["parcel"]=parcelID();
            entry.zone["points"]=encodeRing(entry.points);
            entry.zone["enabled"]=true;
            zones.append(entry.zone);
        }
        cancel();
        AurexaRP::save();
        AurexaRP::setStatus("Studio Apartment zones saved. Adjust any room from Manage Zones.");
        return true;
    }
    draft=Draft();
    studioPreview.clear();
    const auto origin=region->getPosRegionFromGlobal(gAgent.getPositionGlobal())+LLVector3(0,0,-.9f);
    struct Room{const char* name;const char* type;F32 x,y,w,h;};
    const std::array<Room,5> rooms{{
        {"Closet","Wardrobe",-3,-2,2,2},{"Kitchen","Fridge/Kitchen",0,-2,3,2},
        {"Shower","Shower",3.5f,-2,1.5f,2},{"Bedroom","Bed",-3,1,3,2.5f},
        {"Entertainment","TV",.5f,1,4.5f,2.5f}}};
    for(const auto& room:rooms)
    {
        auto points=rectangle(origin+LLVector3(room.x,room.y,0),origin+LLVector3(room.x+room.w,room.y+room.h,0));
        if(!validRing(points,region->getWidth())||!insideParcel(points)){studioPreview.clear();return false;}
        LLSD zone;
        zone["name"]=room.name;
        zone["type"]=room.type;
        zone["height"]=3.;
        studioPreview.push_back({zone,points});
    }
    AurexaRP::setStatus("Studio Apartment preview. Apply the preset to save it or press Esc to dismiss.");
    return true;
}

bool transform(LLSD& zone,double dx,double dy,double dz,double degrees,double scale)
{
    if(!currentParcel(zone)) return false;
    auto points=worldPoints(zone);
    if(points.empty()) return false;
    LLVector3 center;
    for(const auto& point:points) center+=point;
    center*=1.f/F32(points.size());
    const F32 radians=F32(degrees)*DEG_TO_RAD;
    const F32 cosine=std::cos(radians),sine=std::sin(radians);
    for(auto& point:points)
    {
        const auto delta=(point-center)*F32(scale);
        point=LLVector3(center.mV[VX]+F32(dx)+delta.mV[VX]*cosine-delta.mV[VY]*sine,
                        center.mV[VY]+F32(dy)+delta.mV[VX]*sine+delta.mV[VY]*cosine,point.mV[VZ]+F32(dz));
    }
    if(!validRing(points,gAgent.getRegion()->getWidth())||!insideParcel(points)) return false;
    if(auto* anchor=localRoot(zone["anchor"].asUUID())) zone["anchor_origin"]=ll_sd_from_vector3(anchor->getPositionRegion());
    zone["points"]=encodeRing(points);
    return true;
}

bool assign(LLSD& zone,const LLUUID& id,bool anchor)
{
    auto* object=localRoot(id);
    if(!currentParcel(zone)||!object) return false;
    const auto points=worldPoints(zone);
    const auto height=zoneHeight(zone);
    const bool bed=zone["type"].asString()=="Bed";
    const auto* selected=gObjectList.findObject(id);
    const auto* seat=bed&&sittingOn(object)?currentSeat():nullptr;
    if(!inside(points,object->getPositionRegion(),height,bed)
       &&!(bed&&(bedPartInside(points,height,selected)||bedPartInside(points,height,seat)))) return false;
    if(anchor)
    {
        zone["points"]=encodeRing(worldPoints(zone));
        zone["anchor"]=object->getID();
        zone["anchor_origin"]=ll_sd_from_vector3(object->getPositionRegion());
    }
    else zone["object"]=object->getID();
    return true;
}
}
