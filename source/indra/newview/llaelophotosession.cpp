// SPDX-License-Identifier: LGPL-2.1-only
#include "llviewerprecompiledheaders.h"
#include "llaelophotosession.h"
#include "llaeloflycam.h"
#include "llaelophotostudio.h"
#include "llaeloposestand.h"
#include "llaurexapose.h"
#include "llsdserialize.h"
#include "llaurexarlv.h"
#include "llfloateraurexarp.h" // AeloRPDraw: shared redesign drawing
#include "llaurexaprofiledraw.h"
#include "llaeloavatarportrait.h"
#include "llrender2dutils.h"
#include <array>
#include "llaurexashopaccount.h"
#include "llaurexashopapi.h"
#include "llagent.h"
#include "llagentcamera.h"
#include "llagentui.h"
#include "llavatarnamecache.h"
#include "llbutton.h"
#include "llcheckboxctrl.h"
#include "llcombobox.h"
#include "llcommandhandler.h"
#include "lldate.h"
#include "llfloaterreg.h"
#include "llfontgl.h"
#include "llframetimer.h"
#include "llinstantmessage.h"
#include "lllineeditor.h"
#include "llmutelist.h"
#include "llnotificationsutil.h"
#include "llscrolllistctrl.h"
#include "llsdjson.h"
#include "llsdutil.h"
#include "llsdutil_math.h"
#include "llstartup.h"
#include "lltextbox.h"
#include "llviewerobjectlist.h"
#include "llviewerobject.h"
#include "llviewerregion.h"
#include "llviewermessage.h"
#include "llworld.h"
#include <cmath>
#include <map>
#include <set>

namespace AeloPhotoSession
{
namespace
{
struct Session
{
    LLUUID id,host,agent,login,region,lastShot;
    LLUUID pendingInvite;
    std::map<LLUUID,F64> invited,guests;
    LLSD desired,beforeCamera;
    LLAgentCamera::PhotoView beforeNative;
    bool following=false,beforeFlycam=false,online=false,busy=false,awaitingLink=false;
    std::string base;
    F64 shotAt=0.;
    F64 nextFrame=0.,lastHost=0.,lastTick=0.,nextPong=0.,countdown=0.;
    S32 sequence=0,lastSequence=-1;
    U32 poseGeneration=0;
    std::string requestedPose;
    // Custom poses: mine as last sent, and whose poses are shown here.
    std::string sentPose;
    F64 nextPose=0.;
    bool poseBusy=false;
    std::set<LLUUID> shownPoses;
} session;
std::string statusText="Create a private session, then invite up to four nearby Aelo residents.";
std::map<LLUUID,F64> offers;

F64 now(){return LLFrameTimer::getElapsedSeconds();}
bool current()
{
    return session.id.notNull()&&session.agent==gAgent.getID()&&session.login==gAgent.getSessionID()&&
        gAgent.getRegion()&&session.region==gAgent.getRegion()->getRegionID()&&session.base==AurexaShopAPI::endpoint()&&!gDisconnected;
}
bool hosting(){return current()&&session.host==gAgent.getID();}
Floater* ui(){return dynamic_cast<Floater*>(LLFloaterReg::findInstance("aelo_photo_session"));}
bool choice(const char* key){auto* view=ui();return view&&view->getChild<LLCheckBoxCtrl>(key)->get();}
void resetChoices()
{
    auto* view=LLFloaterReg::getInstance("aelo_photo_session");if(!view)return;
    view->getChild<LLCheckBoxCtrl>("follow_camera")->setValue(false);
    view->getChild<LLCheckBoxCtrl>("follow_pose")->setValue(false);
}
std::string name(const LLUUID& id)
{
    LLAvatarName found;if(LLAvatarNameCache::get(id,&found))return found.getDisplayName();
    return "Resident "+id.asString().substr(0,8);
}
void received(const LLSD& value);
// Members' Pose Studio poses, shown on their avatars here when "See everyone's poses" is on.
void showPoses(const LLSD& poses)
{
    std::set<LLUUID> now;
    if(choice("show_poses")&&poses.isMap())
        for(auto it=poses.beginMap();it!=poses.endMap();++it)
        {
            const LLUUID id(it->first);
            if(id.isNull()||id==gAgent.getID()||LLMuteList::getInstance()->isMuted(id))continue;
            AurexaPose::setShared(id,it->second);now.insert(id);
        }
    for(const auto& id:session.shownPoses)if(!now.count(id))AurexaPose::setShared(id,LLSD());
    session.shownPoses=std::move(now);
}
// Sends my pose when it changed (at most once a second), or withdraws it.
void sharePose(bool force=false)
{
    if(!current()||!session.online||session.poseBusy||AurexaShopAccount::token().empty())return;
    const F64 time=now();
    if(!force&&time<session.nextPose)return;
    session.nextPose=time+1.;
    const LLSD pose=choice("share_my_pose")?AurexaPose::shareable():LLSD();
    std::ostringstream text;LLSDSerialize::toNotation(pose,text);
    if(!force&&text.str()==session.sentPose)return;
    LLSD body;body["room"]=session.id;body["pose"]=pose;
    session.poseBusy=true;
    const auto id=session.id,agent=session.agent;const auto sent=text.str();
    AurexaShopAPI::request(session.base,"/v1/photo-sessions/pose",AurexaShopAccount::token(),body,[id,agent,sent](LLSD result)
    {
        if(session.id!=id||session.agent!=agent)return;
        session.poseBusy=false;
        if(result.has("error")){statusText=result["error"].asString();return;}
        session.sentPose=sent;showPoses(result["poses"]);
    });
}
void request(const std::string& action,LLSD body=LLSD::emptyMap())
{
    if(!current()||session.busy||AurexaShopAccount::token().empty())return;
    const auto id=session.id,agent=session.agent,login=session.login;
    const auto base=session.base,token=AurexaShopAccount::token();body["room"]=id;session.busy=true;
    const auto target=body["avatar"].asUUID();
    const auto path=action=="state"?"/v1/photo-sessions/state/"+id.asString():"/v1/photo-sessions/"+action;
    AurexaShopAPI::request(base,path,AurexaShopAccount::token(),action=="state"?LLSD():body,
        [id,agent,login,base,token,action,target](LLSD result)
    {
        if(!current()||session.id!=id||session.agent!=agent||session.login!=login||session.base!=base)return;
        session.busy=false;
        if(token!=AurexaShopAccount::token())return;
        if(result.has("error"))
        {
            statusText=result["error"].asString();
            const auto code=result["http_status"].asInteger();
            if(code==401||(action!="invite"&&(code==404||code==409)))
            {leave();statusText=result["error"].asString();}
            else session.nextFrame=now()+2.;
            return;
        }
        if(action=="invite")
        {
            if(result["invited"].asUUID()!=target||result["room"].asUUID()!=id)return;
            session.invited[target]=now()+60.;std::string fullName;LLAgentUI::buildFullname(fullName);
            const auto link="secondlife:///app/aelo_photo/"+id.asString()+"/"+session.host.asString()+"/"+session.region.asString();
            send_improved_im(target,fullName,"Join my private Aelo photo session (same region; camera and poses are optional): "+link,IM_ONLINE,IM_NOTHING_SPECIAL,LLUUID::null);
            statusText="Invitation sent to "+name(target)+". It expires in one minute.";
        }
        else received(result);
    });
}

void releaseCamera(bool restore=true)
{
    if(!session.following)return;
    if(restore&&session.agent==gAgent.getID()&&session.login==gAgent.getSessionID())
    {
        if(session.beforeFlycam)AeloFlycam::restore(session.beforeCamera);
        else{AeloFlycam::stop(false);gAgentCamera.restorePhotoView(session.beforeNative);}
    }
    session.following=false;
}
void releasePose()
{
    if(session.poseGeneration&&session.poseGeneration==AeloPoseStand::playbackGeneration())AeloPoseStand::stop();
    session.poseGeneration=0;
}
void pose(const std::string& key)
{
    if(!choice("follow_pose"))return;
    if(key.empty()){releasePose();return;}
    // An unrelated pose tool owns its animation until the resident ends it.
    if(AeloPoseStand::active()&&session.poseGeneration!=AeloPoseStand::playbackGeneration())
    {statusText="End your existing Pose Stand session before following the group pose.";return;}
    if(AeloPoseStand::playPreset(key))session.poseGeneration=AeloPoseStand::playbackGeneration();
}
bool camera(const LLSD& value)
{
    if(!value.isMap()||value["region"].asUUID()!=session.region||!value["position"].isArray()||value["position"].size()!=3)return false;
    const auto position=ll_vector3d_from_sd(value["position"]);
    if(!position.isFinite()||(position-gAgent.getPositionGlobal()).length()>256.)return false;
    for(const auto* key:{"yaw","pitch","roll","fov","focus_distance"})if(!value[key].isReal()||!std::isfinite(value[key].asReal()))return false;
    return std::abs(value["yaw"].asReal())<=F_TWO_PI&&std::abs(value["pitch"].asReal())<=1.5&&
        std::abs(value["roll"].asReal())<=F_TWO_PI&&value["fov"].asReal()>=.1&&value["fov"].asReal()<=2.5&&
        value["focus_distance"].asReal()>=.1&&value["focus_distance"].asReal()<=256.;
}
void nearby()
{
    auto* view=ui();if(!view)return;auto* box=view->getChild<LLComboBox>("nearby");box->removeall();
    uuid_vec_t ids;std::vector<LLVector3d> positions;LLWorld::getInstance()->getAvatars(&ids,&positions);
    for(std::size_t i=0;i<ids.size()&&i<positions.size();++i)
        if(ids[i]!=gAgent.getID()&&(positions[i]-gAgent.getPositionGlobal()).length()<96.&&!LLMuteList::getInstance()->isMuted(ids[i]))
            if(auto* avatar=gObjectList.findObject(ids[i]);avatar&&avatar->getRegion()==gAgent.getRegion())box->add(name(ids[i]),ids[i]);
}
void create()
{
    if(active()||!gAgent.getRegion()||gDisconnected||LLStartUp::getStartupState()!=STATE_STARTED)return;
    session={};session.id=LLUUID::generateNewID();session.host=session.agent=gAgent.getID();session.login=gAgent.getSessionID();session.region=gAgent.getRegion()->getRegionID();session.lastTick=session.lastHost=now();session.base=AurexaShopAPI::endpoint();
    resetChoices();
    statusText="Session ready. Invite a resident; they must accept before any camera or pose requests are used.";
}
class Invitation final:public LLCommandHandler
{
public:
    Invitation():LLCommandHandler("aelo_photo",UNTRUSTED_CLICK_ONLY){}
    bool handle(const LLSD& tokens,const LLSD&,const std::string&,LLMediaCtrl*) override
    {
        if(tokens.size()!=3)return false;
        const LLUUID room(tokens[0].asString()),host(tokens[1].asString()),region(tokens[2].asString());
        if(room.isNull()||host.isNull()||host==gAgent.getID()||region.isNull()||!gAgent.getRegion()||
           region!=gAgent.getRegion()->getRegionID()||LLMuteList::getInstance()->isMuted(host))return false;
        if(active()){statusText="Leave your current photo session before joining another.";LLFloaterReg::showInstance("aelo_photo_session");return true;}
        if(offers.size()>64)offers.clear();
        if(offers.count(host)&&now()-offers[host]<30.)return true;
        offers[host]=now();const auto deadline=now()+60.;const auto account=gAgent.getID(),login=gAgent.getSessionID();
        LLSD args;args["HOST"]=name(host);
        LLNotificationsUtil::add("AeloPhotoSessionInvite",args,LLSD(),[room,host,region,deadline,account,login](const LLSD& notice,const LLSD& reply)
        {
            if(LLNotificationsUtil::getSelectedOption(notice,reply)!=0||active()||now()>deadline||account!=gAgent.getID()||login!=gAgent.getSessionID()||
               !gAgent.getRegion()||region!=gAgent.getRegion()->getRegionID()||LLMuteList::getInstance()->isMuted(host))return false;
            session={};session.id=room;session.host=host;session.region=region;session.agent=account;session.login=login;session.lastHost=session.lastTick=now();session.base=AurexaShopAPI::endpoint();
            LLFloaterReg::showInstance("aelo_photo_session");resetChoices();statusText="Joining the photo session. Camera and pose following remain your choice.";return false;
        });return true;
    }
} invitation;
}

bool active(){return current();}
void leave()
{
    if(current()&&session.online&&!AurexaShopAccount::token().empty())
    {LLSD body;body["room"]=session.id;AurexaShopAPI::request(session.base,"/v1/photo-sessions/leave",AurexaShopAccount::token(),body,[](LLSD){});}
    releaseCamera();releasePose();AurexaPose::clearShared();session={};statusText="Left the photo session. Your camera and session-owned pose were restored.";
}
namespace
{
void received(const LLSD& value)
{
    if(value["room"].asUUID()!=session.id||value["host"].asUUID()!=session.host||value["region"].asUUID()!=session.region||
       value["viewer"].asUUID()!=gAgent.getID()||!value["seq"].isInteger()||!value["members"].isArray()||value["members"].size()>5)
    {leave();statusText="The photo session response could not be verified.";return;}
    std::vector<LLUUID> members;bool self=false,host=false;
    for(const auto& entry:llsd::inArray(value["members"]))
    {
        const auto id=entry.asUUID();if(id.isNull()){leave();return;}
        members.push_back(id);self=self||id==gAgent.getID();host=host||id==session.host;
    }
    if(!self||!host){leave();statusText="You are no longer in this photo session.";return;}
    const bool newlyConnected=!session.online;session.online=true;session.lastHost=now();
    session.sequence=llmax(session.sequence,value["seq"].asInteger());
    session.guests.clear();for(const auto& id:members)if(id!=session.host){session.guests[id]=now();session.invited.erase(id);}
    showPoses(value["poses"]);
    if(newlyConnected)statusText="Photo session connected. Camera and group poses remain optional.";
    const auto state=value["state"];
    if(!hosting())
    {
        if(state["camera"].isMap()&&camera(state["camera"]))session.desired=state["camera"];
        else{session.desired.clear();releaseCamera();}
        const auto key=state["pose"].asString();
        if(key.size()<=32&&key!=session.requestedPose){session.requestedPose=key;pose(key);}
    }
    const auto shot=state["shot"];
    if(shot["id"].asUUID().notNull()&&shot["id"].asUUID()!=session.lastShot&&shot["at"].isReal())
    {
        const F64 delay=shot["at"].asReal()-LLDate::now().secondsSinceEpoch();
        if(std::isfinite(delay)&&delay>=-1.&&delay<=10.){session.lastShot=shot["id"].asUUID();session.countdown=now()+llmax(.05,delay);}
    }
}
}
void tick()
{
    if(session.id.isNull())return;
    if(!current()||LLMuteList::getInstance()->isMuted(session.host)){leave();return;}
    const F64 time=now();const F32 dt=F32(llclamp(time-session.lastTick,0.,.1));session.lastTick=time;
    for(auto it=session.invited.begin();it!=session.invited.end();)
        if(it->second<time)it=session.invited.erase(it);else ++it;
    if(!session.online)
    {
        if(!AurexaShopAccount::linked())
        {
            if(!session.awaitingLink){session.awaitingLink=true;AurexaShopAccount::connect();}
            statusText="Connect your Aelo account with the native prompt to join the private photo service.";return;
        }
        if(!session.busy&&time>=session.nextFrame)
        {session.nextFrame=time+2.;LLSD body;body["region"]=session.region;request(hosting()?"create":"join",body);}
        return;
    }
    if(!session.busy&&time>=session.nextFrame)
    {
        session.nextFrame=time+.5;
        if(hosting()&&session.pendingInvite.notNull())
        {LLSD body;body["avatar"]=session.pendingInvite;session.pendingInvite.setNull();request("invite",body);}
        else if(hosting())
        {
            LLSD value;value["seq"]=++session.sequence;value["pose"]=session.requestedPose;
            if(choice("share_camera"))
            {
                auto frame=AeloFlycam::capture();
                for(const auto* key:{"yaw","roll"})frame[key]=std::remainder(frame[key].asReal(),F64(F_TWO_PI));
                frame["pitch"]=llclamp(frame["pitch"].asReal(),-1.5,1.5);
                if(camera(frame))value["camera"]=frame;
            }
            if(session.shotAt>=LLDate::now().secondsSinceEpoch()-1.)
            {value["shot"]["id"]=session.lastShot;value["shot"]["at"]=session.shotAt;}
            request("publish",value);
        }
        else request("state");
    }
    if(!hosting())
    {
        if(time-session.lastHost>20.){leave();statusText="The host stopped responding. Your camera and pose were restored.";return;}
        if(session.following&&(!AeloFlycam::active()||AeloFlycam::navigating()))
        {
            if(auto* view=ui())view->getChild<LLCheckBoxCtrl>("follow_camera")->setValue(false);
            releaseCamera(false);statusText="Camera following stopped because you took camera control.";
        }
        const bool follow=choice("follow_camera")&&session.desired.isMap()&&!AurexaRLV::active()&&!gAgentCamera.cameraMouselook()&&!gAgentCamera.cameraCustomizeAvatar();
        if(!follow)releaseCamera();
        else
        {
            if(!session.following)
            {
                session.beforeCamera=AeloFlycam::capture();session.beforeFlycam=AeloFlycam::active();session.beforeNative=gAgentCamera.capturePhotoView();session.following=true;
            }
            auto next=AeloFlycam::capture();const F32 blend=1.f-std::exp(-dt*8.f);
            next["position"]=ll_sd_from_vector3d(ll_vector3d_from_sd(next["position"])*(1.-blend)+ll_vector3d_from_sd(session.desired["position"])*F64(blend));
            for(const auto* key:{"yaw","pitch","roll"}){const F64 start=next[key].asReal();next[key]=start+std::remainder(session.desired[key].asReal()-start,F64(F_TWO_PI))*blend;}
            for(const auto* key:{"fov","focus_distance"})next[key]=next[key].asReal()+(session.desired[key].asReal()-next[key].asReal())*blend;
            AeloFlycam::restore(next);
        }
    }
    if(!choice("follow_pose"))releasePose();
    sharePose();
    if(session.countdown>0.&&time>=session.countdown)
    {
        session.countdown=0.;
        statusText=choice("capture_preview")?(AeloPhoto::captureSessionPreview()?"Photo preview captured in Snapshot Studio. Save it when ready.":"Countdown finished. Open Snapshot Studio before the next shot to capture a preview."):"Countdown finished.";
    }
}
void drawCountdown(S32 width,S32 height)
{
    if(!current()||session.countdown<=now())return;
    const auto text=std::to_string(S32(std::ceil(session.countdown-now())));
    LLFontGL::getFontSansSerifHuge()->renderUTF8(text,0,F32(width)*.5f,F32(height)*.66f,LLColor4::white,
        LLFontGL::HCENTER,LLFontGL::VCENTER,LLFontGL::NORMAL,LLFontGL::DROP_SHADOW);
}
bool Floater::postBuild()
{
    setBackgroundVisible(false);
    const std::array<const char*,4> poses{"t_pose","down_together","forward_apart","straight_sitting"};
    for(S32 i=0;i<4;++i)
        getChild<LLButton>("pose_"+std::to_string(i))->setClickedCallback([this,key=poses[i]](LLUICtrl*,const LLSD&)
        { getChild<LLComboBox>("pose_preset")->setValue(LLSD(key)); });
    getChild<LLButton>("pose_stop")->setClickedCallback([](LLUICtrl*,const LLSD&)
    {
        if(!hosting())return;
        session.requestedPose.clear();session.nextFrame=0.;pose(std::string());
        statusText="Group pose ended for everyone.";
    });
    getChild<LLButton>("create")->setClickedCallback([](LLUICtrl*,const LLSD&){create();});
    getChild<LLButton>("leave")->setClickedCallback([](LLUICtrl*,const LLSD&){leave();});
    getChild<LLButton>("refresh")->setClickedCallback([](LLUICtrl*,const LLSD&){nearby();});
    getChild<LLButton>("studio")->setClickedCallback([](LLUICtrl*,const LLSD&){LLFloaterReg::showInstance("aelo_photo_studio",LLSD("photo_session"));});
    getChild<LLButton>("invite")->setClickedCallback([this](LLUICtrl*,const LLSD&)
    {
        if(!hosting()||!session.online)return;auto typed=getChild<LLLineEditor>("avatar_uuid")->getText();LLStringUtil::trim(typed);
        const LLUUID id(typed.empty()?getChild<LLComboBox>("nearby")->getValue().asString():typed);
        auto* avatar=gObjectList.findObject(id);
        if(id.isNull()||id==gAgent.getID()||!avatar||!avatar->isAvatar()||avatar->getRegion()!=gAgent.getRegion()||
           LLMuteList::getInstance()->isMuted(id)||session.guests.size()>=4||session.invited.size()>=16){statusText="Choose a nearby resident. A session supports four guests plus its host.";return;}
        if(session.invited.count(id)&&session.invited[id]>now()+45.){statusText="An invitation was just sent to this resident.";return;}
        session.pendingInvite=id;session.nextFrame=0.;statusText="Preparing a private invitation for "+name(id)+"…";
    });
    getChild<LLButton>("pose")->setClickedCallback([this](LLUICtrl*,const LLSD&)
    {
        if(!hosting())return;session.requestedPose=getChild<LLComboBox>("pose_preset")->getValue().asString();
        session.nextFrame=0.;pose(session.requestedPose);
    });
    getChild<LLCheckBoxCtrl>("follow_pose")->setCommitCallback([](LLUICtrl*,const LLSD&){if(choice("follow_pose"))pose(session.requestedPose);else releasePose();});
    getChild<LLCheckBoxCtrl>("follow_camera")->setCommitCallback([](LLUICtrl*,const LLSD&){if(!choice("follow_camera"))releaseCamera();});
    getChild<LLCheckBoxCtrl>("share_my_pose")->setCommitCallback([](LLUICtrl*,const LLSD&){sharePose(true);});
    getChild<LLCheckBoxCtrl>("show_poses")->setCommitCallback([](LLUICtrl*,const LLSD&){if(!choice("show_poses")){AurexaPose::clearShared();session.shownPoses.clear();}});
    getChild<LLButton>("countdown")->setClickedCallback([](LLUICtrl*,const LLSD&)
    {
        if(!hosting()||session.countdown>now())return;
        LLSD body;body["id"]=LLUUID::generateNewID();body["at"]=LLDate::now().secondsSinceEpoch()+5.;
        session.lastShot=body["id"].asUUID();session.shotAt=body["at"].asReal();session.countdown=now()+5.;session.nextFrame=0.;
    });return true;
}
void Floater::onOpen(const LLSD& value){LLFloater::onOpen(value);nearby();}
void Floater::onClose(bool quitting)
{
    if(quitting){releaseCamera();releasePose();AurexaPose::clearShared();session={};}else leave();
    LLFloater::onClose(quitting);
}
void Floater::draw()
{
    const bool host=hosting(),joined=active();
    const auto c=AeloRPDraw::colors();
    const S32 W=getRect().getWidth(),H=getRect().getHeight();
    // Show only what fits: nothing yet, hosting, or joined as a guest.
    getChildView("create")->setVisible(!joined);
    for(const auto* key:{"nearby","refresh","invite","avatar_uuid","pose_0","pose_1","pose_2","pose_3","pose","pose_stop","countdown","share_camera"})
        getChildView(key)->setVisible(host);
    getChildView("follow_camera")->setVisible(joined&&!host);
    getChildView("follow_pose")->setVisible(joined);
    getChildView("capture_preview")->setVisible(joined);
    getChildView("share_my_pose")->setVisible(joined);
    getChildView("show_poses")->setVisible(joined);
    getChildView("leave")->setVisible(joined);
    for(const auto* key:{"invite","pose","pose_stop","countdown"})getChild<LLButton>(key)->setEnabled(host&&session.online);
    getChild<LLButton>("countdown")->setEnabled(host&&session.online&&session.countdown<=now());
    getChild<LLTextBox>("status")->setText(statusText);
    if(auto* close=findChild<LLButton>("llfloater_close_btn")){const LLRect box(W-40,H-12,W-12,H-40);if(close->getRect()!=box)close->setShape(box);}
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    {
        LLColor4 face=c.surface,rim=c.rim;face.mV[VALPHA]=.98f;rim.mV[VALPHA]=1.f;
        AurexaProfileDraw::rounded(getLocalRect(),14.f,rim,rim);
        LLRect inner=getLocalRect();inner.stretch(-1);
        AurexaProfileDraw::rounded(inner,13.f,face,face);
    }
    gl_rect_2d(1,H-52,W-1,H-53,c.text%.08f);
    LLFloater::draw();

    // Header and state
    AeloRPDraw::icon("path:3,8 3,19 21,19 21,8 16.5,8 15,5 9,5 7.5,8 3,8|c12,13,3.5",LLRect(16,H-16,36,H-36),c.text);
    AeloRPDraw::text("Photo session",44,H-26,c.text,true,160,0,false);
    {
        const std::string pill=!joined?std::string("No session"):host?
            llformat("Hosting \xC2\xB7 %d / 4 guests",S32(session.guests.size())):"Joined";
        const bool live=joined&&session.online;
        const S32 w=AeloRPDraw::textWidth(pill,true)+30,x=W-48-w;
        const LLRect box(x,H-14,x+w,H-38);
        const LLColor4 tone=live?c.bar:c.muted;
        AurexaProfileDraw::rounded(box,12.f,tone%.16f,tone%.16f);
        AurexaProfileDraw::ellipse(LLRect(box.mLeft+10,box.getCenterY()+4,box.mLeft+18,box.getCenterY()-4),tone);
        AeloRPDraw::text(pill,box.mLeft+24,box.getCenterY(),live?c.bar:c.muted,true,w-28);
    }
    if(auto* close=findChild<LLButton>("llfloater_close_btn");close&&close->getVisible())
    {
        const auto& b=close->getRect();
        if(AeloRPDraw::hovered(this,close))AurexaProfileDraw::rounded(b,8.f,c.text%.1f,c.text%.1f);
        AeloRPDraw::icon("close",LLRect(b.getCenterX()-8,b.getCenterY()+8,b.getCenterX()+8,b.getCenterY()-8),c.text,2.f);
    }
    // Nothing yet: what it is and one button.
    if(!joined)
    {
        AeloRPDraw::text("Shoot together",12,H-78,c.text,true,W-24,0,false);
        AeloRPDraw::text("Host a private shoot with up to four friends in this region.",12,H-100,c.muted,false,W-24);
        AeloRPDraw::text("Guests can follow your camera and the pose you ask for, if they want.",12,H-118,c.muted,false,W-24);
        AeloRPDraw::primary(this,getChild<LLButton>("create"),"Start a session");
        const std::array<const char*,3> steps{"Invite people nearby: they accept in IM.","Pick a group pose, then start the countdown.","Everyone gets a preview to save in Snapshot Studio."};
        S32 y=H-206;
        for(std::size_t i=0;i<steps.size();++i)
        {
            const LLRect dot(12,y+11,34,y-11);
            AurexaProfileDraw::ellipse(dot,c.accent%.18f);
            AeloRPDraw::text(std::to_string(i+1),dot.getCenterX(),dot.getCenterY(),c.accent,true,22,1);
            AeloRPDraw::text(steps[i],44,y,c.text,false,W-56);
            y-=34;
        }
        AeloRPDraw::outlined(this,getChild<LLButton>("studio"),"Open Snapshot Studio");
        return;
    }
    // People
    {
        AeloRPDraw::text("PEOPLE",12,H-70,c.muted,true,200);
        std::vector<std::pair<LLUUID,std::string>> rows{{session.host,"Host"}};
        for(const auto& guest:session.guests)rows.emplace_back(guest.first,guest.first==gAgent.getID()?"You":"Joined");
        for(const auto& invite:session.invited)if(!session.guests.count(invite.first))rows.emplace_back(invite.first,"Invited");
        S32 top=H-84;
        for(std::size_t i=0;i<rows.size()&&i<8;++i)
        {
            const auto& [id,role]=rows[i];
            const std::string who=name(id)+(id==gAgent.getID()&&role=="Host"?" (you)":"");
            const LLRect face(12,top-4,40,top-32);
            AeloAvatarPortrait::draw(id,who,face);
            AeloRPDraw::text(who,50,face.getCenterY(),c.text,false,W-160);
            const S32 w=AeloRPDraw::textWidth(role,true)+16;
            const LLRect tag(W-12-w,face.getCenterY()+10,W-12,face.getCenterY()-10);
            const LLColor4 tone=role=="Host"?c.accent:role=="Invited"?c.warn:c.bar;
            AurexaProfileDraw::rounded(tag,10.f,tone%.16f,tone%.16f);
            AeloRPDraw::text(role,tag.getCenterX(),tag.getCenterY(),tone,true,w,1);
            top-=36;
        }
        if(!session.online)AeloRPDraw::text("Connecting to the photo service\xE2\x80\xA6",12,top-10,c.muted,false,W-24);
    }
    if(host)
    {
        auto* refresh=getChild<LLButton>("refresh");
        const auto& r=refresh->getRect();
        AeloRPDraw::outlined(this,refresh,"");
        AeloRPDraw::icon("path:20,12 19,15.5 16.5,18.5 12,20 7.5,18.5 4.5,15 4,11 6,7 9.5,4.5 14,4.3 18,6.5|18,3 18,6.5 14.5,6.5",
            LLRect(r.getCenterX()-8,r.getCenterY()+8,r.getCenterX()+8,r.getCenterY()-8),c.text,1.8f);
        auto* invite=getChild<LLButton>("invite");
        if(invite->getEnabled())AeloRPDraw::primary(this,invite,"Invite");else AeloRPDraw::outlined(this,invite,"Invite");
        AeloRPDraw::text("GROUP POSE",12,getChild<LLButton>("pose_0")->getRect().mTop+14,c.muted,true,200);
        const std::array<std::pair<const char*,const char*>,4> chips{{{"T-pose","t_pose"},{"Arms down","down_together"},{"Arms out","forward_apart"},{"Seated","straight_sitting"}}};
        const auto chosen=getChild<LLComboBox>("pose_preset")->getValue().asString();
        for(std::size_t i=0;i<chips.size();++i)
        {
            auto* chip=getChild<LLButton>("pose_"+std::to_string(i));
            const auto& b=chip->getRect();
            const bool on=chosen==chips[i].second;
            if(on)AurexaProfileDraw::rounded(b,15.f,c.text,c.text);
            else{const LLColor4 line=c.text%(AeloRPDraw::hovered(this,chip)?.3f:.16f);AurexaProfileDraw::rounded(b,15.f,line,line);LLRect hole(b);hole.stretch(-1);AurexaProfileDraw::rounded(hole,14.f,c.surface,c.surface);}
            AeloRPDraw::text(chips[i].first,b.getCenterX(),b.getCenterY(),on?c.surface:c.muted,on,b.getWidth(),1);
        }
        AeloRPDraw::outlined(this,getChild<LLButton>("pose"),"Ask everyone");
        AeloRPDraw::outlined(this,getChild<LLButton>("pose_stop"),"Stop group pose");
        auto* countdown=getChild<LLButton>("countdown");
        const bool counting=session.countdown>now();
        const std::string label=counting?llformat("Photo in %d\xE2\x80\xA6",S32(std::ceil(session.countdown-now()))):"Start 5-second countdown";
        if(countdown->getEnabled())AeloRPDraw::primary(this,countdown,label);else AeloRPDraw::outlined(this,countdown,label);
    }
    else
    {
        AeloRPDraw::text("Follow along if you like. Moving your camera stops following.",12,getChildView("follow_camera")->getRect().mTop+16,c.muted,false,W-24);
    }
    AeloRPDraw::outlined(this,getChild<LLButton>("studio"),"Snapshot Studio");
    auto* leave=getChild<LLButton>("leave");
    {
        const auto& b=leave->getRect();
        const LLColor4 line=c.bad%(AeloRPDraw::hovered(this,leave)?.6f:.35f);
        AurexaProfileDraw::rounded(b,9.f,line,line);
        LLRect hole(b);hole.stretch(-1);AurexaProfileDraw::rounded(hole,8.f,c.surface,c.surface);
        AeloRPDraw::text(host?"End session":"Leave session",b.getCenterX(),b.getCenterY(),c.bad,true,b.getWidth(),1);
    }
}
}
