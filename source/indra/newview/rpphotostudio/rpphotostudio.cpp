/** Phone camera UI over the existing native camera/render paths. LGPL-2.1-only. */
#include "llviewerprecompiledheaders.h"
#include "rpphotostudio.h"
#include "llaeloface.h"
#include "llaelotrack.h"
#include "llaelocamerafollow.h"
#include "rpphotolayout.h"
#include "rpphotosheet.h"
#include "rpphotosky.h"
#include "llaelophotofx.h"
#include "llaelophotostudio.h"
#include "llaelophotovault.h"
#include "llaelophotopolicy.h"
#include "llsdutil_math.h"
#include "llinventorysettings.h"
#include "llinventoryfunctions.h"
#include "llaelomotionrender.h"
#include "llaeloappearance.h"
#include "llaurexaprofiledraw.h"
#include "lleventtimer.h"
#include "llaeloflycam.h"
#include "llaeloposestand.h"
#include "llaurexapose.h"
#include "llaurexarlv.h"
#include "llaelooriginmotion.h"
#include "llagent.h"
#include "llviewerregion.h"
#include "llviewercontrol.h"
#include "llviewerwindow.h"
#include "llfeaturemanager.h"
#include "llgl.h"
#include "llviewertexture.h"
#include "llviewertexturelist.h"
#include "llimage.h"
#include "llbutton.h"
#include "llcheckboxctrl.h"
#include "llcombobox.h"
#include "lllineeditor.h"
#include "llsliderctrl.h"
#include "llslider.h"
#include "llspinctrl.h"
#include "llscrolllistctrl.h"
#include "llscrollcontainer.h"
#include "lltabcontainer.h"
#include "lltextbox.h"
#include "llfloaterreg.h"
#include "llinventorymodel.h"
#include "llinventorymodelbackgroundfetch.h"
#include "llviewerinventory.h"
#include "llenvironment.h"
#include "llsettingsvo.h"
#include "llfocusmgr.h"
#include "llfontgl.h"
#include "llrender.h"
#include "llrender2dutils.h"
#include "lluicolortable.h"
#include "lluictrlfactory.h"
#include "llui.h"
#include "lldir.h"
#include "lldirpicker.h"
#include "llfile.h"
#include "llfilepicker.h"
#include "workqueue.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <functional>
#include <map>
#include <utility>

namespace
{
void photoDisc(F32 cx,F32 cy,F32 radius,const LLColor4& color)
{
    gGL.color4fv(color.mV);gGL.begin(LLRender::TRIANGLE_FAN);gGL.vertex2f(cx,cy);
    for(S32 i=0;i<=64;++i){const F32 angle=F_TWO_PI*F32(i)/64.f;gGL.vertex2f(cx+radius*std::cos(angle),cy+radius*std::sin(angle));}
    gGL.end();
}
void photoRing(F32 cx,F32 cy,F32 inner,F32 outer,const LLColor4& color)
{
    gGL.color4fv(color.mV);gGL.begin(LLRender::TRIANGLE_STRIP);
    for(S32 i=0;i<=64;++i){const F32 angle=F_TWO_PI*F32(i)/64.f;gGL.vertex2f(cx+outer*std::cos(angle),cy+outer*std::sin(angle));gGL.vertex2f(cx+inner*std::cos(angle),cy+inner*std::sin(angle));}
    gGL.end();
}
void photoPill(S32 x,S32 y,S32 w,S32 h,const LLColor4& color)
{
    const F32 r=F32(h)*.5f;
    gl_rect_2d(x+h/2,y+h,x+w-h/2,y,color,true);
    photoDisc(F32(x)+r,F32(y)+r,r,color);photoDisc(F32(x+w)-r,F32(y)+r,r,color);
}
LLPointer<LLViewerTexture> uploadPreview(const LLPointer<LLImageRaw>& raw)
{
    if(raw.isNull()||raw->isBufferInvalid())return nullptr;
    auto texture=LLViewerTextureManager::getLocalTexture(raw.get(),false);
    if(texture.isNull()||!texture->hasGLTexture())return nullptr;
    texture->setAddressMode(LLTexUnit::TAM_CLAMP);texture->setFilteringOption(LLTexUnit::TFO_BILINEAR);
    return texture;
}
LLRectf uvRect(const RPPhotoCapturePolicy::UV& uv){return LLRectf(uv.left,uv.top,uv.right,uv.bottom);}
class Shutter final : public LLButton
{
public:
    explicit Shutter(const Params& p):LLButton(p){}
    std::function<bool()> busy;
    std::function<F32()> progress; // a strip or loop being taken, 0 to 1
    void draw() override
    {
        const auto r=getLocalRect();const F32 cx=F32(r.getWidth())*.5f,cy=F32(r.getHeight())*.5f;
        const LLColor4 accent=LLUIColorTable::instance().getColor("AurexaAccent");
        const F32 alpha=getDrawContext().mAlpha*(getEnabled()?1.f:.45f),radius=F32(llmin(r.getWidth(),r.getHeight()))*.48f;
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        // Soft shadow, white ring, then the button itself.
        photoDisc(cx,cy-1.f,radius+2.f,LLColor4(0.f,0.f,0.f,.22f*alpha));
        photoRing(cx,cy,radius-4.f,radius,LLColor4(1.f,1.f,1.f,.96f*alpha));
        const bool pressed=gFocusMgr.getMouseCapture()==this;
        const F32 grey=pressed?.78f:isHighlighted()?.92f:1.f;
        photoDisc(cx,cy,radius-(pressed?10.f:7.f),LLColor4(grey,grey,grey,alpha));
        if(const F32 done=progress?progress():0.f;done>0.f)
        {
            gGL.color4f(.96f,.27f,.30f,alpha);gGL.begin(LLRender::TRIANGLE_STRIP);
            const S32 steps=llmax(2,S32(llmin(done,1.f)*64.f));
            for(S32 i=0;i<=steps;++i){const F32 angle=F_PI*.5f-F_TWO_PI*llmin(done,1.f)*F32(i)/F32(steps);gGL.vertex2f(cx+(radius-4.f)*std::cos(angle),cy+(radius-4.f)*std::sin(angle));gGL.vertex2f(cx+radius*std::cos(angle),cy+radius*std::sin(angle));}
            gGL.end();
        }
        // A travelling arc while earlier photos are still being developed or saved.
        if(busy&&busy()&&!AeloAppearance::tokens.reduceMotion)
        {
            const F32 start=F32(std::fmod(F64(LLFrameTimer::getElapsedSeconds())*4.,F64(F_TWO_PI))),inner=radius-2.f,outer=radius+2.f;
            gGL.color4fv((accent%alpha).mV);gGL.begin(LLRender::TRIANGLE_STRIP);
            for(S32 i=0;i<=24;++i){const F32 angle=start+F_PI*.6f*F32(i)/24.f;gGL.vertex2f(cx+inner*std::cos(angle),cy+inner*std::sin(angle));gGL.vertex2f(cx+outer*std::cos(angle),cy+outer*std::sin(angle));}
            gGL.end();
        }
        gGL.color4f(1,1,1,1);
    }
};
// The last few photos as a small pile of prints.
class Thumb final : public LLButton
{
public:
    explicit Thumb(const Params& p):LLButton(p){}
    std::function<void(const LLRect&)> paint;
    void draw() override {if(paint)paint(getLocalRect());}
};
class Preview final : public LLPanel
{
public:
    Preview():LLPanel(LLPanel::Params()){}
    std::function<LLViewerTexture*()> texture;
    std::function<LLRectf()> region;
    std::function<F64()> aspect;
    void release(){mChecker=nullptr;}
    void draw() override
    {
        const auto r=getLocalRect();const LLColor4 a=LLUIColorTable::instance().getColor("FloaterDefaultBackgroundColor"),ink=LLUIColorTable::instance().getColor("AurexaText");LLColor4 b=a*.85f+ink*.15f;b.mV[3]=1.f;
        if(mChecker.isNull()||a!=mA||b!=mB){
            LLPointer<LLImageRaw> pixels=new LLImageRaw(2,2,4);if(!pixels->isBufferInvalid()){
                for(S32 pixel=0;pixel<4;++pixel){const auto color=(pixel==0||pixel==3)?a:b;for(S32 channel=0;channel<4;++channel)pixels->getData()[pixel*4+channel]=U8(llclamp(color.mV[channel],0.f,1.f)*255.f+.5f);}
                mChecker=LLViewerTextureManager::getLocalTexture(pixels.get(),false);mChecker->setAddressMode(LLTexUnit::TAM_WRAP);mChecker->setFilteringOption(LLTexUnit::TFO_POINT);mA=a;mB=b;}
        }
        const LLColor4 white=LLColor4::white%getDrawContext().mAlpha;
        if(mChecker.notNull())gl_draw_scaled_image(0,0,r.getWidth(),r.getHeight(),mChecker,white,LLRectf(0.f,F32(r.getHeight())/40.f,F32(r.getWidth())/40.f,0.f));
        if(auto* image=texture?texture():nullptr){const auto fit=AeloPhotoPolicy::frame(r.getWidth(),r.getHeight(),aspect?aspect():F64(image->getWidth())/llmax(1,image->getHeight()));gl_draw_scaled_image(fit.left,fit.bottom,fit.width,fit.height,image,white,region?region():LLRectf(0.f,1.f,1.f,0.f));}
        LLPanel::draw();
    }
private:
    LLPointer<LLViewerTexture> mChecker;
    LLColor4 mA,mB;
};
// This session's photos, newest first; click to view one.
class Filmstrip final : public LLPanel
{
public:
    Filmstrip():LLPanel(LLPanel::Params()){}
    std::function<S32()> count,selected;
    std::function<LLViewerTexture*(S32)> texture;
    std::function<RPPhotoCapturePolicy::UV(S32)> uv;
    std::function<F64(S32)> aspect;
    std::function<void(S32)> pick;
    void draw() override
    {
        const auto r=getLocalRect();const S32 cell=r.getHeight(),n=count?count():0;const F32 alpha=getDrawContext().mAlpha;
        const LLColor4 ink=LLUIColorTable::instance().getColor("AurexaText"),surface=LLUIColorTable::instance().getColor("FloaterDefaultBackgroundColor"),accent=LLUIColorTable::instance().getColor("AurexaAccent");
        LLColor4 well=surface*.8f+ink*.2f;well.mV[3]=alpha;
        for(S32 i=0;i<n;++i)
        {
            const S32 x=i*(cell+8);if(x+cell>r.getWidth())break;
            gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);gl_rect_2d(x,cell,x+cell,0,well,true);
            if(auto* image=texture?texture(i):nullptr){const auto c=RPPhotoCapturePolicy::cover(uv?uv(i):RPPhotoCapturePolicy::UV(),aspect?aspect(i):1.,1.);gl_draw_scaled_image(x+2,2,cell-4,cell-4,image,LLColor4::white%alpha,uvRect(c));}
            gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
            if(selected&&selected()==i){const LLColor4 edge=accent%alpha;gl_rect_2d(x,cell,x+cell,0,edge,false);gl_rect_2d(x+1,cell-1,x+cell-1,1,edge,false);gl_rect_2d(x+2,cell-2,x+cell-2,2,edge,false);}
        }
        if(!n){LLColor4 muted=ink;muted.mV[3]=.6f*alpha;LLFontGL::getFontSansSerif()->renderUTF8(std::string("Photos you take this session appear here."),0,8,cell/2,muted,LLFontGL::LEFT,LLFontGL::VCENTER);}
        gGL.color4f(1,1,1,1);
    }
    bool handleMouseDown(S32 x,S32 y,MASK mask) override
    {
        const S32 cell=getRect().getHeight();
        if(cell>0&&x>=0){const S32 i=x/(cell+8);if(x-i*(cell+8)<cell&&count&&i<count()){if(pick)pick(i);return true;}}
        return LLPanel::handleMouseDown(x,y,mask);
    }
};
// Flash, countdown and developing notices; never takes the mouse.
class Overlay final : public LLPanel
{
public:
    Overlay():LLPanel(LLPanel::Params()){setMouseOpaque(false);}
    std::function<void(const LLRect&)> paint;
    void draw() override {if(paint)paint(getLocalRect());}
};
class InventoryKind final : public LLInventoryCollectFunctor
{
public:
    explicit InventoryKind(LLAssetType::EType type):mType(type){}
    bool operator()(LLInventoryCategory*,LLInventoryItem* item) override {return item&&item->getType()==mType;}
private:LLAssetType::EType mType;
};
constexpr const char* graphicKeys[]={"RenderHDREnabled","RenderExposure","RenderCASSharpness","RenderDepthOfField","CameraFNumber","RenderShadowDetail","RenderShadowResolutionScale","RenderDeferredSSAO","RenderReflectionProbeDetail","RenderGlow",
 "AeloStableShadowFilter","AeloShadowSharpness","RenderShadowBlurSize","AeloPrecisionAO","AeloContactDepth","AeloMaterialGlints","RenderGlowStrength"};
constexpr const char* contents[]={"camera_content","posing_content","composition_content","lighting_content","effects_content","scenes_content","output_content","rp_library_content","rp_graphics_content","rp_windlight_content"};
constexpr S32 galleryLimit=8;
}

RPPhotoStudio::Controller::Controller(LLFloaterAeloPhotoStudio& host):mHost(host)
{
    LLPanel::Params panelParams;
    auto* ui=LLUICtrlFactory::create<LLPanel>(panelParams);
    if(!ui->buildFromFile("panel_rp_photo_studio.xml")){delete ui;return;}
    mUI=ui->getHandle();mHost.addChild(ui);ui->setVisible(false);
    ui->getChild<LLButton>("rp_photo_vault")->setClickedCallback([this](LLUICtrl*,const LLSD&){command("photo-vault");});
    for(const auto& entry:std::map<std::string,std::string>{{"rp_drawer_close","close"},{"rp_retake","back"},{"rp_save","save"},{"rp_share","share"},{"rp_open_folder","open-folder"},{"rp_change_folder","change-folder"},{"rp_play_preset","preset"},{"rp_play_animation","animation"},{"rp_stop_animation","stop-animation"},{"rp_edit_joints","posing"},{"rp_refresh_library","refresh-library"},{"rp_reset_graphics","reset-graphics"}})
        ui->getChild<LLButton>(entry.first)->setClickedCallback([this,action=entry.second](LLUICtrl*,const LLSD&){command(action);});
    ui->getChild<LLComboBox>("rp_timer")->setCommitCallback([this](LLUICtrl* ctrl,const LLSD&){mHost.getChild<LLSpinCtrl>("countdown")->setValue(ctrl->getValue().asInteger());});
    ui->getChild<LLCheckBoxCtrl>("rp_guides")->setCommitCallback([](LLUICtrl* ctrl,const LLSD&){gSavedSettings.setBOOL("AurexaCreatorPhotoGuides",ctrl->getValue().asBoolean());});
    ui->getChild<LLComboBox>("rp_aspect")->setCommitCallback([this](LLUICtrl* ctrl,const LLSD&){
        if(!active())return;mHost.getChild<LLComboBox>("aspect")->setValue(ctrl->getValue());mHost.syncAspect();
        const auto p=plan();if(p.valid())notify("Frame "+std::to_string(p.width)+" × "+std::to_string(p.height)+(p.instant?" · instant":" · full-size render"));});
    ui->getChild<LLComboBox>("rp_quality")->setCommitCallback([this](LLUICtrl*,const LLSD&){
        if(!active())return;const auto p=plan();if(!p.valid())return;
        notify(std::to_string(p.width)+" × "+std::to_string(p.height)+(p.instant?" · instant, no pause":" · rendered at full size, may pause briefly"));});
    ui->getChild<LLComboBox>("rp_format")->setCommitCallback([this](LLUICtrl* ctrl,const LLSD&){notify(ctrl->getValue().asString()=="jpg"?"New photos save as JPEG. Transparent photos still save as PNG.":"New photos save as lossless PNG.");});
    ui->getChild<LLCheckBoxCtrl>("rp_autosave")->setCommitCallback([this](LLUICtrl*,const LLSD&){refreshGallery();});
    ui->getChild<LLLineEditor>("rp_animation_search")->setCommitCallback([this](LLUICtrl*,const LLSD&){mLibraryDirty=true;library();});
    ui->getChild<LLScrollListCtrl>("rp_animations")->setDoubleClickCallback([this](){playAnimation(false);});
    for(const char* key:graphicKeys){auto* ctrl=ui->getChild<LLUICtrl>(std::string("rp_")+key);const std::string name=key;
        ctrl->setCommitCallback([this,name](LLUICtrl* source,const LLSD&){if(!active())return;if(auto setting=gSavedSettings.getControl(name)){
            setting->setValue(source->getValue());
            if(name=="AeloShadowSharpness"||(name=="AeloStableShadowFilter"&&source->getValue().asBoolean())){
                auto* features=LLFeatureManager::getInstance();gSavedSettings.setBOOL("AeloStableShadowFilter",true);
                if(features->isFeatureAvailable("RenderDeferredSSAO"))gSavedSettings.setBOOL("RenderDeferredSSAO",true);
                if(gSavedSettings.getS32("RenderShadowDetail")==0&&features->isFeatureAvailable("RenderShadowDetail"))gSavedSettings.setS32("RenderShadowDetail",1);
            }
            if(name=="RenderGlowStrength"&&source->getValue().asReal()>0.)gSavedSettings.setBOOL("RenderGlow",true);
            graphics();mHost.status("Graphics updated for this photo session. Exit restores your settings.");}});}
    // Each of these changes only its own part of the sky, in place, as the Sky tool does. This page counts the sun's direction from east.
    for(const auto& [key,dial]:std::map<std::string,int>{{"rp_sun_elevation",RPPhotoSkyPolicy::SunHeight},{"rp_sun_azimuth",RPPhotoSkyPolicy::SunCompass},{"rp_clouds",RPPhotoSkyPolicy::CloudCover},{"rp_haze",RPPhotoSkyPolicy::Haze}})ui->getChild<LLUICtrl>(key)->setCommitCallback([this,dial=dial](LLUICtrl* ctrl,const LLSD&){
        if(!active()||!skyAllowed())return;
        const F32 value=F32(ctrl->getValue().asReal());RPPhotoSky::set(dial,dial==RPPhotoSkyPolicy::SunCompass?90.f-value:value);
        mHost.status("Personal Windlight updated. Your previous environment is restored on exit.");});
    for(const char* id:{"rp_sky","rp_water","rp_day"})ui->getChild<LLComboBox>(id)->setCommitCallback([this](LLUICtrl* ctrl,const LLSD&){
        if(!active()||AurexaRLV::blocked("setenv")){mHost.status("Environment changes are restricted.");return;}
        LLUUID asset(ctrl->getValue().asString());if(asset.isNull())return;
        const std::string control=ctrl->getName();const S32 kind=control=="rp_sky"?0:control=="rp_water"?1:2;
        const auto ticket=++mHost.mLookRequest;const auto handle=mHost.getHandle();const auto account=mHost.mAccount,region=mHost.mRegion;
        mEnvironmentTickets[kind]=ticket;for(S32 other=0;other<3;++other)if(other!=kind&&(kind==2||other==2))mEnvironmentTickets[other]=0;
        LLSettingsVOBase::getSettingsAsset(asset,[handle,ticket,account,region,kind,asset](LLUUID,LLSettingsBase::ptr_t settings,S32 status,LLExtStat){
            auto* host=dynamic_cast<LLFloaterAeloPhotoStudio*>(handle.get());if(!host||!host->mStudio||!host->mSession||ticket!=host->mStudio->mEnvironmentTickets[kind]||account!=gAgent.getID()||!gAgent.getRegion()||region!=gAgent.getRegion()->getRegionID()||AurexaRLV::blocked("setenv"))return;
            if(status||!settings){host->status("This preset could not load. Current lighting is unchanged.");return;}
            auto& env=LLEnvironment::instance();env.setEnvironment(LLEnvironment::ENV_LOCAL,settings);env.setSelectedEnvironment(LLEnvironment::ENV_LOCAL,LLEnvironment::TRANSITION_FAST);
            auto& applied=host->mStudio->mAppliedEnvironment;applied[kind]=asset.asString();for(S32 other=0;other<3;++other)if(other!=kind&&(kind==2||other==2))applied[other].clear();
            host->mStudio->windlight();host->status("Personal environment preset applied.");});});
    auto* anchor=ui->getChild<LLPanel>("rp_shutter_anchor");LLButton::Params params;params.name="rp_shutter";params.rect=anchor->getLocalRect();params.label="";
    auto* shutter=new Shutter(params);mShutter=shutter->getHandle();anchor->addChild(shutter);shutter->setFollowsAll();shutter->setToolTip(std::string("Take photo · Space / Enter. Hold to change the timer."));shutter->setHeldDownDelay(.45f);
    shutter->busy=[this](){return mJobs>0;};
    shutter->progress=[this](){return mSequence==Sequence::Loop?F32((LLFrameTimer::getElapsedSeconds()-mSequenceAt)/3.):mSequence==Sequence::Strip?F32(mSequenceShots.size())/4.f:0.f;};
    shutter->setMouseDownCallback([this](LLUICtrl*,const LLSD&){mHeld=false;});
    shutter->setHeldDownCallback([this](LLUICtrl*,const LLSD&){if(mHeld)return;mHeld=true;cycleTimer();});
    shutter->setClickedCallback([this](LLUICtrl*,const LLSD&){if(!mHeld)mHost.capture(false);mHeld=false;});
    auto* galleryAnchor=ui->getChild<LLPanel>("rp_gallery_anchor");LLButton::Params thumbParams;thumbParams.name="rp_gallery";thumbParams.rect=galleryAnchor->getLocalRect();thumbParams.label="";
    auto* thumb=new Thumb(thumbParams);mThumb=thumb->getHandle();galleryAnchor->addChild(thumb);thumb->setFollowsAll();thumb->setToolTip(std::string("Gallery · this session's photos"));
    thumb->paint=[this](const LLRect& rect){drawPrints(rect);};
    thumb->setClickedCallback([this](LLUICtrl*,const LLSD&){command("review");});
    auto* surface=ui->getChild<LLPanel>("rp_review_surface");auto* preview=new Preview;mReviewPreview=preview->getHandle();preview->setRect(surface->getLocalRect());preview->setFollowsAll();preview->texture=[this](){return selectedTexture();};preview->region=[this](){return selectedRegion();};preview->aspect=[this](){return selectedAspect();};surface->addChild(preview);
    auto* stripAnchor=ui->getChild<LLPanel>("rp_filmstrip_anchor");auto* strip=new Filmstrip;mFilmstrip=strip->getHandle();strip->setRect(stripAnchor->getLocalRect());strip->setFollowsAll();stripAnchor->addChild(strip);
    strip->count=[this](){return S32(mShots.size());};strip->selected=[this](){return mSelected;};
    strip->texture=[this](S32 i)->LLViewerTexture*{return i>=0&&i<S32(mShots.size())?mShots[size_t(i)].thumb.get():nullptr;};
    strip->uv=[this](S32 i){return i>=0&&i<S32(mShots.size())?mShots[size_t(i)].thumbUV:RPPhotoCapturePolicy::UV();};
    strip->aspect=[this](S32 i){return i>=0&&i<S32(mShots.size())?mShots[size_t(i)].aspect:1.;};
    strip->pick=[this](S32 i){if(i>=0&&i<S32(mShots.size())){mSelected=i;refreshGallery();}};
    for(const char* id:contents)if(auto* panel=mHost.findChild<LLPanel>(id)){mPanels.push_back({panel->getHandle(),panel->getRect()});for(auto* child:*panel->getChildList()){
        mOriginal.push_back({child->getHandle(),child->getRect()});if(dynamic_cast<LLSpinCtrl*>(child)||dynamic_cast<LLSliderCtrl*>(child))for(auto* part:*child->getChildList())mFieldChildren.push_back({part->getHandle(),part->getRect()});}}
    // Native pages over the classic forms: each control finds its classic widget on the
    // same page first, then anywhere in the studio.
    for(const char* id:{"camera_content","posing_content","composition_content","lighting_content","effects_content","scenes_content","output_content","rp_graphics_content"})
    {
        LLPanel* page=mHost.findChild<LLPanel>(id);if(!page)page=ui->findChild<LLPanel>(id);if(!page)continue;
        const auto pageHandle=page->getHandle();
        auto* sheet=new Sheet(Sheet::page(id),[this,pageHandle](const std::string& name)->LLUICtrl*
        {
            if(name.empty())return nullptr;
            if(auto* page=pageHandle.get())if(auto* found=page->findChild<LLUICtrl>(name))return found;
            if(auto* found=mHost.findChild<LLUICtrl>(name))return found;
            auto* ui=mUI.get();return ui?ui->findChild<LLUICtrl>(name):nullptr;
        });
        sheet->setVisible(false);page->addChildInBack(sheet);mSheets.emplace_back(id,sheet->getHandle());
    }
    // The full sky editor, without leaving the camera.
    ui->getChild<LLButton>("rp_fine_tune_sky")->setClickedCallback([this](LLUICtrl*,const LLSD&){if(AurexaRLV::blocked("setenv")){mHost.status("Environment changes are restricted.");return;}mHost.showHelper("env_adjust_snapshot");mHost.status("Fine-tune sky and water is open. Your changes are personal to your view.");});
    ui->getChild<LLButton>("rp_refresh_eep")->setClickedCallback([this](LLUICtrl*,const LLSD&){LLInventoryModelBackgroundFetch::instance().start(gInventory.getRootFolderID(),true);mLibraryDirty=true;windlight();mHost.status("Loading your inventory EEP presets. Built-in lighting remains available.");});
    mStatusPill=ui->getChild<LLView>("rp_status_pill")->getHandle();
    {
        auto* chrome=createChrome(Layer::Back);chrome->setRect(ui->getLocalRect());chrome->setFollowsAll();mChrome=chrome->getHandle();ui->addChildInBack(chrome);
        auto* front=createChrome(Layer::Front);front->setRect(ui->getLocalRect());front->setFollowsAll();mChromeFront=front->getHandle();ui->addChild(front);
        // The tool pages' dock belongs to the Studio window, under this panel: its glass goes beneath it there.
        auto* dockGlass=createChrome(Layer::Dock);dockGlass->setRect(mHost.getLocalRect());dockGlass->setFollowsAll();mDockGlass=dockGlass->getHandle();mHost.addChildInBack(dockGlass);
        // Glass replaces the flat panel backgrounds; the drawn keys replace these classic buttons and lists.
        for(const char* id:{"rp_phone_bottom","rp_status_pill","rp_phone_drawer","rp_phone_review"})if(auto* panel=ui->findChild<LLPanel>(id))panel->setBackgroundVisible(false);
        ui->getChild<LLView>("rp_phone_bottom")->setMouseOpaque(false);
        for(const char* id:{"rp_timer","rp_guides","rp_aspect","rp_quality","rp_drawer_close","rp_retake","rp_open_folder","rp_save","rp_share"})ui->getChild<LLView>(id)->setVisible(false);
    }
    // Added last, so it draws above every Studio control.
    auto* overlay=new Overlay;mOverlay=overlay->getHandle();overlay->setRect(ui->getLocalRect());overlay->setFollowsAll();overlay->paint=[this](const LLRect& rect){drawOverlay(rect);};ui->addChild(overlay);
}
RPPhotoStudio::Controller::~Controller(){finish();if(auto* dockGlass=mDockGlass.get())delete dockGlass;if(auto* ui=mUI.get())delete ui;}
bool RPPhotoStudio::Controller::begin()
{
    if(!mUI.get()||active())return active();
    if(!mRestore.begin()){mHost.status("The photo recovery journal could not be saved. Classic Photo Mode is available.");return false;}
    mAnchor=AeloOriginMotion::resolve({},"aelo_photo_studio",mHost.calcScreenRect()).bounds();
    mState.send(Event::Open);cancelEnvironment();mAccount=gAgent.getID();mKeepView=mReview=mHeld=mForceRender=false;mPage.clear();mMode="Photo";mBounds=LLRect();mContentWidth=0;mLibraryDirty=true;
    mShots.clear();mSelected=0;mJobs=0;++mVisit;mFastTicket=0;mFlashAt=-1.;mStatusAt=0.;mPlan={};mCancel=std::make_shared<std::atomic<bool>>(false);mFolder=RPPhotoCapture::folder();
    mUI.get()->setVisible(true);gInventory.addObserver(this);mObserved=true;
    AeloPhoto::setPointerTest([this](S32 x,S32 y){return coversPoint(x,y);});
    AeloTrack::setPointerTest([this](S32 x,S32 y){return coversPoint(x,y);});
    mUI.get()->getChild<LLComboBox>("rp_timer")->setValue("0");
    mUI.get()->getChild<LLComboBox>("rp_builtin_pose")->setValue("t_pose");
    mFly=false;mTool.clear();mBackTool.clear();mLabelKey.clear();mScroll=mFilmShown=0.f;mFilmTo=-10000.f;mModeShown=-1.f;mDialShown=-1000.f;mFlyAt=0.;mSequence=Sequence::None;mSequenceShots.clear();mSplitKept=-1.f;
    AeloPhotoFX::begin();
    AeloFace::clear();AeloTrack::clear();AeloCameraFollow::stop();mFaceView=false;
    RPPhotoSky::begin();mSkyPart=SkyWhole;mSkyGrab=-1;
    if(mHost.getChild<LLCheckBoxCtrl>("cutout")->getValue().asBoolean())mMode="Cut-out";
    mUI.get()->getChild<LLLineEditor>("rp_words")->setText(AeloPhotoFX::state().words);mUI.get()->getChild<LLLineEditor>("rp_caption")->setText(AeloPhotoFX::state().caption);mUI.get()->getChild<LLLineEditor>("rp_look_name")->setText(std::string());
    std::string aspect=gSavedSettings.getString("RPPhotoStudioAspect");if(aspect.empty())aspect="screen";
    mUI.get()->getChild<LLComboBox>("rp_aspect")->setValue(aspect);mHost.getChild<LLComboBox>("aspect")->setValue(aspect);
    mHost.getChild<LLSpinCtrl>("countdown")->setValue(0);mHost.getChild<LLCheckBoxCtrl>("keep_look")->setValue(false);
    refreshGallery();
    return true;
}
void RPPhotoStudio::Controller::ready()
{
    mState.send(Event::Ready);showPage("");
    // A clean picture first; guide lines are one key away.
    auto* guides=mUI.get()->getChild<LLCheckBoxCtrl>("rp_guides");guides->setValue(false);guides->onCommit();
    AeloMotionRender::open(*mUI.get(),nullptr,mAnchor);
    if(AeloPhotoVault::enabled())notify("Space or Enter takes a photo · Auto-save to Photo Vault is on");
    else notify(gSavedSettings.getBOOL("RPPhotoStudioAutoSave")?"Space or Enter takes a photo · saved to "+RPPhotoCapturePolicy::shortPath(mFolder,48):"Space or Enter takes a photo · auto-save is off");
}
void RPPhotoStudio::Controller::stopAnimation(){if(mPosePlayback&&mPosePlayback==AeloPoseStand::playbackGeneration())AeloPoseStand::stop();mPosePlayback=0;}
void RPPhotoStudio::Controller::finish()
{
    if(!active())return;AeloPhoto::setPointerTest({});AeloTrack::setPointerTest({});mState.send(Event::Exit);stopAnimation();if(mObserved){gInventory.removeObserver(this);mObserved=false;}
    // Cancel session previews, folder exports and outstanding GPU readbacks.
    // Already captured vault photos finish developing independently.
    if(mCancel)mCancel->store(true);RPPhotoCapture::release();mFastTicket=0;mJobs=0;mShots.clear();mSelected=0;mPlan={};
    RPPhotoSky::finish();AeloPhotoFX::finish();AeloFace::clear();AeloTrack::clear();AeloCameraFollow::stop();mDrag=nullptr;mLive.clear();mTool.clear();mSequence=Sequence::None;mSequenceShots.clear();mLabels=RPPhotoCard::Labels();mLabelTextures.fill(nullptr);
    mRestore.finish();if(auto* ui=mUI.get())ui->setVisible(false);
    if(auto* preview=dynamic_cast<Preview*>(mReviewPreview.get()))preview->release();
    for(const auto& [id,handle]:mSheets)if(auto* sheet=dynamic_cast<Sheet*>(handle.get()))sheet->restore();
    for(const auto& entry:mPanels)if(auto* view=entry.view.get())view->setShape(entry.rect);
    if(auto* dock=mHost.findChild<LLPanel>("settings_dock"))dock->setBackgroundVisible(true);
    if(auto* collapse=mHost.findChild<LLView>("collapse"))collapse->setVisible(true);
    mMenu.clear();mChromeHits.clear();
    for(const auto& entry:mOriginal)if(auto* view=entry.view.get())view->setShape(entry.rect);
    for(const auto& entry:mFieldChildren)if(auto* view=entry.view.get())view->setShape(entry.rect);
    for(auto& frame:AeloMotionRender::frames)if(auto* view=frame.view.get();view&&(view==mUI.get()||view->hasAncestor(&mHost))){frame.target.release();frame.view.markDead();frame.captured=-1.;}
    mState.send(Event::Restored);mPage.clear();mReview=false;mLibraryDirty=true;
}
void RPPhotoStudio::Controller::requestExit(bool keep,bool classic)
{
    if(!active()||mState.state()==State::Exiting)return;
    mHost.mCaptureAt=0.;++mHost.mCaptureGeneration;if(mHost.mEncodeCancel)mHost.mEncodeCancel->store(true);mHost.mEncoding=false;
    RPPhotoCapture::cancel();mFastTicket=0;
    AeloPhoto::stop();AeloFlycam::setNavigation(false);
    mKeepView=keep;cancelEnvironment();++mHost.mLookRequest;mState.send(Event::Exit);const auto ticket=mState.generation();const auto handle=mHost.getHandle();
    AeloMotionRender::close(*mUI.get());AeloMotionRender::close(*mHost.getChild<LLView>("settings_dock"));
    const F32 duration=AeloOriginMotion::available()?llmin(.18f,AeloOriginMotion::configuredSettings(AeloAppearance::tokens.reduceMotion).close):0.f;
    LLEventTimer::run_after(duration,[handle,ticket,classic](){auto* host=dynamic_cast<LLFloaterAeloPhotoStudio*>(handle.get());if(!host||!host->mStudio||host->mStudio->mState.state()!=State::Exiting||host->mStudio->mState.generation()!=ticket)return;
        host->closeFloater();if(classic)LLFloaterReg::showInstance("aelo_photo_studio",LLSD("classic"));});
}
void RPPhotoStudio::Controller::command(const std::string& action)
{
    if(!active()||mState.state()==State::Exiting)return;
    if(action=="classic"){requestExit(false,true);return;}
    if(action=="exit"||action=="keep-view"){requestExit(action=="keep-view");return;}
    if(action=="save"){saveCopy();return;}
    if(action=="photo-vault"){mHost.showHelper("aelo_inventory_flow",LLSD().with("photo_vault",true));return;}
    if(action=="open-folder"){openFolder();return;}
    if(action=="change-folder"){chooseFolder();return;}
    if(action=="share"){mHost.showHelper("snapshot");mHost.status("Standard sharing tools take their own snapshot; your photo stays in the gallery.");return;}
    if(action=="preset"||action=="animation"){playAnimation(action=="preset");return;}
    if(action=="stop-animation"){stopAnimation();mHost.status("Studio animation stopped. Your AO can resume.");return;}
    if(action=="refresh-library"){LLInventoryModelBackgroundFetch::instance().start(gInventory.getRootFolderID(),true);mLibraryDirty=true;library();return;}
    if(action=="reset-graphics"){mRestore.resetSection("graphics");mRestore.resetSection("lens");graphics();return;}
    if(action=="shared"){mHost.showHelper("aelo_photo_session");return;}
    if(action=="review"){
        if(mShots.empty()&&mHost.mPhoto.isNull()){notify("Take a photo first. Your photos from this session appear in the gallery.");return;}
        if(mState.state()==State::Live)mState.send(Event::Review);mSelected=0;showPage("review");return;}
    if(action=="back"||action=="close"){if(mState.state()==State::Reviewing||mState.state()==State::Editing)mState.send(Event::Back);const auto before=action=="close"?mBackTool:std::string();showPage("");
        if(!before.empty())openTool(before);return;}
    if(!mTool.empty()||mPage.empty())mBackTool=mTool;
    if(action=="posing")stopAnimation();showPage(action);
}
void RPPhotoStudio::Controller::mode(const std::string& name)
{
    if(mState.state()==State::Capturing||mMode==name)return;
    if(mState.state()==State::Reviewing||mState.state()==State::Editing)mState.send(Event::Back);
    const bool cut=name=="Cut-out",wasCut=mMode=="Cut-out",strip=name=="Strip",wasStrip=mMode=="Strip";
    mMode=name;
    AeloPhotoFX::state().trails=name=="Trails";
    // These two need movement, so people held still are let go.
    if(name=="Trails"||name=="Loop")if(auto* still=mHost.getChild<LLCheckBoxCtrl>("freeze_avatars");still->getValue().asBoolean()){still->setValue(false);still->onCommit();}
    if(cut||wasCut)
    {
        mHost.getChild<LLCheckBoxCtrl>("cutout")->setValue(cut);
        if(cut){mHost.getChild<LLCheckBoxCtrl>("keep_self")->setValue(true);AurexaVisibility::keptSubjects().insert(gAgent.getID());}
        mHost.isolate();
    }
    // Booth strips are always 4:3; your own shape comes back afterwards.
    if(strip||wasStrip){mHost.getChild<LLComboBox>("aspect")->setValue(strip?LLSD("classic"):mUI.get()->getChild<LLComboBox>("rp_aspect")->getValue());mHost.syncAspect();}
    notify(strip?"Four shots, each with its own effect. Change your pose between them.":name=="Trails"?"Your movement leaves coloured echoes. Dance, then shoot.":name=="Loop"?"A three second moving picture. Loops always save to your photo folder.":cut?"Just you, no background. Choose who stays under More.":"One photo");
}
void RPPhotoStudio::Controller::quickShot(const std::string& name)
{
    if(mState.state()==State::Capturing)return;
    if(name=="Pro"){command("camera");return;}
    mHost.getChild<LLButton>("focus_self")->onCommit();
    if(name=="Portrait")
    {
        setLens(85.f);auto& fx=AeloPhotoFX::state();fx.now.fx[AeloPhotoLooks::Blur]=.9f;fx.hidden[AeloPhotoLooks::Blur]=false;
        if(mMode!="Strip"){auto* aspect=mUI.get()->getChild<LLComboBox>("rp_aspect");aspect->setValue("portrait");aspect->onCommit();}
        notify("Portrait: 85 mm, soft background, 4:5.");return;
    }
    auto state=AeloFlycam::capture();LLVector3d target;
    if(AeloPhoto::focusTarget(target)){const auto forward=gAgent.getAtAxis();const LLVector3d position=target+LLVector3d(forward)*2.;const auto delta=target-position;state["position"]=ll_sd_from_vector3d(position);state["yaw"]=std::atan2(delta.mdV[1],delta.mdV[0]);state["pitch"]=0.;state["focus_distance"]=2.;AeloFlycam::restore(state);}
    notify("Selfie: the camera faces you.");
}
void RPPhotoStudio::Controller::cycleTimer()
{
    auto* timer=mUI.get()->getChild<LLComboBox>("rp_timer");const S32 now=timer->getValue().asInteger();
    timer->setValue(now==0?"3":now==3?"10":"0");timer->onCommit();
    notify(now==0?"Timer: 3 seconds":now==3?"Timer: 10 seconds":"Timer off");
}
bool RPPhotoStudio::Controller::closeTool()
{
    if(!active()||mReview)return false;
    if(mSequence!=Sequence::None){captured(false);notify("Stopped. Nothing was saved.");return true;}
    if(!mMenu.empty()){mMenu.clear();return true;}
    if(!mTool.empty()){mTool.clear();return true;}
    if(!mPage.empty()){command("close");return true;}
    return false;
}
F64 RPPhotoStudio::Controller::frameAspect() const
{
    const S32 w=mHost.getChild<LLSpinCtrl>("resolution")->getValue().asInteger(),h=mHost.getChild<LLSpinCtrl>("image_height")->getValue().asInteger();
    return w>0&&h>0?F64(w)/F64(h):1.;
}
RPPhotoCapturePolicy::Plan RPPhotoStudio::Controller::plan() const
{
    const LLRect view=gViewerWindow?gViewerWindow->getWorldViewRectRaw():LLRect();
    const S32 w=mHost.getChild<LLSpinCtrl>("resolution")->getValue().asInteger(),h=mHost.getChild<LLSpinCtrl>("image_height")->getValue().asInteger();
    const auto quality=RPPhotoCapturePolicy::quality(gSavedSettings.getString("RPPhotoStudioQuality"));
    return RPPhotoCapturePolicy::plan(quality,frameAspect(),view.getWidth(),view.getHeight(),w,h,mHost.getChild<LLCheckBoxCtrl>("cutout")->getValue().asBoolean());
}
bool RPPhotoStudio::Controller::capture()
{
    if(mState.state()==State::Reviewing||mState.state()==State::Editing)mState.send(Event::Back);
    if(mState.state()!=State::Live)return false;
    mPlan=plan();
    if(!mPlan.valid()){notify("The camera view is not ready yet. Try again in a moment.");return false;}
    if(mJobs>=RPPhotoCapturePolicy::jobLimit(mPlan.width,mPlan.height)){notify("Still developing your last photo…");return false;}
    if(!mState.send(Event::Capture))return false;
    mForceRender=false;
    if(mReview)showPage("");else layout();
    return true;
}
bool RPPhotoStudio::Controller::shoot(bool cutout,S32& width,S32& height)
{
    if(mState.state()!=State::Capturing)return false;
    auto& fx=AeloPhotoFX::state();fx.peek.reset();
    // The before and after line is never in a photo.
    if(mSplitKept<0.f)mSplitKept=fx.split;
    fx.split=0.f;
    if(mMode=="Strip"||mMode=="Loop"){beginSequence(mMode=="Strip"?Sequence::Strip:Sequence::Loop);return false;}
    mPlan=plan();
    if(!mPlan.valid()){captured(false);notify("The camera view is not ready yet. Try again in a moment.");return false;}
    if(!mForceRender)
    {
        mFlashAt=LLFrameTimer::getElapsedSeconds();
        if(!gSavedSettings.getBOOL("QuietSnapshotsToDisk"))make_ui_sound("UISndSnapshot");
    }
    // Read back the frame the viewer already finished; no extra scene render.
    if(mPlan.instant&&!cutout&&!mForceRender)
    {
        mFastTicket=mState.generation();
        if(RPPhotoCapture::arm(mFastTicket,frameAspect()))return false;
        mFastTicket=0;
    }
    mForceRender=false;width=mPlan.width;height=mPlan.height;
    return true;
}
void RPPhotoStudio::Controller::developed(LLPointer<LLImageRaw> photo,bool cutout)
{
    if(mState.state()!=State::Capturing)return;
    if(photo.isNull()){captured(false);notify(cutout?"Transparent capture failed. Keep at least one subject and try a smaller size.":"Capture failed. Choose a smaller photo size and try again.");return;}
    develop(photo);captured(true);
}
void RPPhotoStudio::Controller::captured(bool success)
{
    AeloPhotoBoost::end();
    if(mState.state()!=State::Capturing)return;
    if(!success){RPPhotoCapture::cancel();mFastTicket=0;mForceRender=false;}
    auto& fx=AeloPhotoFX::state();fx.only.reset();if(mSplitKept>=0.f)fx.split=mSplitKept;mSplitKept=-1.f;
    mSequence=Sequence::None;mSequenceShots.clear();
    // The shot is in hand; developing continues in the background, so the camera is live again.
    mState.send(success?Event::Complete:Event::Fail);if(success)mState.send(Event::Back);
    layout();
}
void RPPhotoStudio::Controller::develop(LLPointer<LLImageRaw> photo)
{
    if(photo.isNull())return;
    RPPhotoCapture::Job job;job.raw=photo;job.width=mPlan.width;job.height=mPlan.height;
    if((mMode=="Photo"||mMode=="Trails")&&photo->getComponents()==3){job.frame=RPPhotoCard::Frame(AeloPhotoFX::state().frame);job.labels=mLabels;job.style={AeloPhotoFX::state().frameInk,AeloPhotoFX::state().framePaper,AeloPhotoFX::state().frameInkRGB,AeloPhotoFX::state().framePaperRGB};}
    post(std::move(job));
}
// Four shots or a short film, read from finished frames one after another.
void RPPhotoStudio::Controller::beginSequence(Sequence kind)
{
    const F64 now=LLFrameTimer::getElapsedSeconds();
    mSequence=kind;mSequenceShots.clear();mSequenceAt=mSequenceNext=now;mFastTicket=0;
    if(kind==Sequence::Strip)AeloPhotoFX::state().only=AeloPhotoLooks::stripFx[0];
    else if(!gSavedSettings.getBOOL("QuietSnapshotsToDisk"))make_ui_sound("UISndSnapshot");
}
void RPPhotoStudio::Controller::stepSequence()
{
    if(mState.state()!=State::Capturing){mSequence=Sequence::None;mSequenceShots.clear();return;}
    const bool strip=mSequence==Sequence::Strip;const F64 now=LLFrameTimer::getElapsedSeconds();
    constexpr size_t loopFrames=30;constexpr F64 loopLength=3.;
    if(mFastTicket)
    {
        U64 ticket=0;LLPointer<LLImageRaw> image;const auto result=RPPhotoCapture::poll(ticket,image);
        if(result==RPPhotoCapture::Poll::Waiting)return;
        mFastTicket=0;
        auto kept=result==RPPhotoCapture::Poll::Ready?RPPhotoCapture::shrink(image.get(),strip?1440:540):LLPointer<LLImageRaw>();
        if(kept.isNull()){captured(false);notify("The view stopped before this was finished. Try again.");return;}
        mSequenceShots.push_back(kept);
        if(strip&&mSequenceShots.size()<4){AeloPhotoFX::state().only=AeloPhotoLooks::stripFx[mSequenceShots.size()];mSequenceNext=now+AeloPhotoLooks::stripGap;}
    }
    if(strip?mSequenceShots.size()>=4:(mSequenceShots.size()>=loopFrames||(now-mSequenceAt>loopLength&&mSequenceShots.size()>=4))){endSequence();return;}
    if(now<mSequenceNext)return;
    mFastTicket=mState.generation();
    if(!RPPhotoCapture::arm(mFastTicket,frameAspect())){mFastTicket=0;return;}
    if(strip){mFlashAt=now;if(!gSavedSettings.getBOOL("QuietSnapshotsToDisk"))make_ui_sound("UISndSnapshot");}
    else mSequenceNext=llmax(mSequenceNext+loopLength/F64(loopFrames),now);
}
void RPPhotoStudio::Controller::endSequence()
{
    RPPhotoCapture::Job job;
    if(mSequence==Sequence::Strip){job.strip=mSequenceShots;job.labels=mLabels;job.style={AeloPhotoFX::state().frameInk,AeloPhotoFX::state().framePaper,AeloPhotoFX::state().frameInkRGB,AeloPhotoFX::state().framePaperRGB};}
    else{job.loop=mSequenceShots;job.hundredths=llclamp(S32(std::lround((LLFrameTimer::getElapsedSeconds()-mSequenceAt)*100./F64(mSequenceShots.size()))),4,40);}
    post(std::move(job));captured(true);
}
void RPPhotoStudio::Controller::post(RPPhotoCapture::Job job)
{
    job.cancel=mCancel;const bool moving=!job.loop.empty();
    // A loop's photo is only its poster frame. A strip is one finished photo.
    job.keepForVault=!moving&&!mHost.mSessionPreview&&AeloPhotoVault::enabled();
    const S32 components=job.raw.notNull()?job.raw->getComponents():3;
    job.save=moving||gSavedSettings.getBOOL("RPPhotoStudioAutoSave");
    if(job.save){mFolder=RPPhotoCapture::folder();job.path=RPPhotoCapture::reserve(mFolder,moving?std::string("gif"):RPPhotoCapturePolicy::extension(gSavedSettings.getString("RPPhotoStudioFormat"),components==4));job.save=!job.path.empty();}
    ++mJobs;
    const auto main=LL::WorkQueue::getInstance("mainloop"),worker=LL::WorkQueue::getInstance("General");
    const auto handle=mHost.getHandle();const auto account=mAccount;const U64 visit=mVisit;const std::string reserved=job.path;
    const auto complete=[handle,account,visit,reserved,vault=job.keepForVault](RPPhotoCapture::Developed result)
    {
        RPPhotoCapture::forget(reserved);
        if(account.isNull()||account!=gAgent.getID())return;
        // The full-resolution result is final here. Keep this independent of
        // the transient gallery, which can disappear while the worker runs.
        if(vault&&result.photo.notNull()&&AeloPhotoVault::enabled())
        {
            const bool png=result.saved&&result.path.size()>4&&result.path.compare(result.path.size()-4,4,".png")==0;
            if(png)AeloPhotoVault::capture(result.photo,result.path);
            else AeloPhotoVault::capture(result.photo);
        }
        auto* host=dynamic_cast<LLFloaterAeloPhotoStudio*>(handle.get());
        if(host&&host->mStudio)host->mStudio->finished(visit,std::move(result));
    };
    const bool posted=main&&worker&&main->postTo(worker,[job](){return RPPhotoCapture::develop(job);},complete);
    if(!posted)complete(RPPhotoCapture::develop(job));
}
void RPPhotoStudio::Controller::finished(U64 visit,RPPhotoCapture::Developed result)
{
    if(visit!=mVisit||!active())return;
    if(mJobs>0)--mJobs;
    if(!result.ok){notify(result.error.empty()?"This photo could not be developed. Try again.":result.error);return;}
    mHost.mPhoto=result.photo;mHost.mPreview=uploadPreview(result.preview);
    mHost.mPreviewUV=uvRect(RPPhotoCapturePolicy::used(result.previewFit));mHost.mPreviewAspect=result.previewFit.aspect;
    // Only saved photos stay in the session filmstrip; an unsaved photo lives until the next shot.
    mShots.erase(std::remove_if(mShots.begin(),mShots.end(),[](const Shot& shot){return shot.path.empty();}),mShots.end());
    Shot shot;shot.path=result.path;shot.view=uploadPreview(result.view);shot.thumb=uploadPreview(result.thumb);
    shot.viewUV=RPPhotoCapturePolicy::used(result.viewFit);shot.thumbUV=RPPhotoCapturePolicy::used(result.thumbFit);shot.aspect=result.previewFit.aspect;
    mShots.insert(mShots.begin(),shot);if(S32(mShots.size())>galleryLimit)mShots.resize(size_t(galleryLimit));mSelected=0;mFlyAt=LLFrameTimer::getElapsedSeconds();
    const std::string size=std::to_string(result.photo->getWidth())+" × "+std::to_string(result.photo->getHeight());
    if(result.saved)notify("Saved "+gDirUtilp->getBaseFileName(result.path)+" · "+size);
    else if(!gSavedSettings.getBOOL("RPPhotoStudioAutoSave"))notify("Photo ready · "+size+" · open the gallery to save a copy");
    else notify((result.error.empty()?std::string("Could not save to the photo folder."):result.error)+" Use Save a copy in the gallery.");
    refreshGallery();
    if(gSavedSettings.getBOOL("RPPhotoStudioReviewAfterShot")&&mState.state()==State::Live)command("review");
}
void RPPhotoStudio::Controller::saveCopy()
{
    const auto isGif=[](const std::string& path){return path.size()>4&&path.compare(path.size()-4,4,".gif")==0;};
    if(mSelected==0&&mHost.mPhoto.notNull()&&(mShots.empty()||!isGif(mShots.front().path))){mHost.savePhoto();return;}
    if(mSelected<0||mSelected>=S32(mShots.size())||mShots[size_t(mSelected)].path.empty()){notify("Take a photo first. Your saved photos from this session appear here.");return;}
    const std::string from=mShots[size_t(mSelected)].path;
    const bool jpeg=from.size()>4&&from.compare(from.size()-4,4,".jpg")==0;
    auto& picker=LLFilePicker::instance();
    if(!picker.getSaveFile(jpeg?LLFilePicker::FFSAVE_JPEG:isGif(from)?LLFilePicker::FFSAVE_ALL:LLFilePicker::FFSAVE_PNG,gDirUtilp->getBaseFileName(from)))return;
    const std::string to=picker.getFirstFile();if(to.empty()||to==from)return;
    const auto main=LL::WorkQueue::getInstance("mainloop"),worker=LL::WorkQueue::getInstance("General");
    const auto handle=mHost.getHandle();
    const bool posted=main&&worker&&main->postTo(worker,[from,to](){std::error_code code;return std::filesystem::copy_file(fsyspath(from),fsyspath(to),std::filesystem::copy_options::overwrite_existing,code)&&!code;},
        [handle,to](bool copied){auto* host=dynamic_cast<LLFloaterAeloPhotoStudio*>(handle.get());if(host&&host->mStudio&&host->mStudio->active())host->mStudio->notify(copied?"Copy saved to "+RPPhotoCapturePolicy::shortPath(to,60):"The copy could not be saved there. Choose another folder.");});
    notify(posted?"Saving a copy…":"Could not start the copy. Try again.");
}
void RPPhotoStudio::Controller::openFolder()
{
    std::string where=mFolder.empty()?RPPhotoCapture::folder():mFolder;
    if(mReview&&mSelected>=0&&mSelected<S32(mShots.size())&&!mShots[size_t(mSelected)].path.empty())where=gDirUtilp->getDirName(mShots[size_t(mSelected)].path);
    notify(RPPhotoCapture::openFolder(where)?"Opening "+RPPhotoCapturePolicy::shortPath(where,60):"Could not open "+RPPhotoCapturePolicy::shortPath(where,60));
}
void RPPhotoStudio::Controller::chooseFolder()
{
    const auto handle=mHost.getHandle();
    (new LLDirPickerThread([handle](const std::vector<std::string>& folders,std::string){
        if(folders.empty()||folders.front().empty())return;
        gSavedSettings.setString("RPPhotoStudioFolder",folders.front());
        auto* host=dynamic_cast<LLFloaterAeloPhotoStudio*>(handle.get());
        if(host&&host->mStudio&&host->mStudio->active()){host->mStudio->mFolder=RPPhotoCapture::folder();host->mStudio->refreshGallery();host->mStudio->notify("New photos save to "+RPPhotoCapturePolicy::shortPath(host->mStudio->mFolder,60));}
    },RPPhotoCapture::folder()))->getFile();
}
LLViewerTexture* RPPhotoStudio::Controller::selectedTexture() const
{
    if(mSelected>0&&mSelected<S32(mShots.size()))return mShots[size_t(mSelected)].view.get();
    return mHost.mPreview.get();
}
LLRectf RPPhotoStudio::Controller::selectedRegion() const
{
    if(mSelected>0&&mSelected<S32(mShots.size()))return uvRect(mShots[size_t(mSelected)].viewUV);
    return mHost.mPreviewUV;
}
F64 RPPhotoStudio::Controller::selectedAspect() const
{
    if(mSelected>0&&mSelected<S32(mShots.size()))return mShots[size_t(mSelected)].aspect;
    return mHost.mPreviewAspect;
}
void RPPhotoStudio::Controller::refreshGallery()
{
    auto* ui=mUI.get();if(!ui)return;
    const bool autosave=gSavedSettings.getBOOL("RPPhotoStudioAutoSave");
    const S32 n=S32(mShots.size());
    std::string heading=n?"Gallery · "+std::to_string(n)+(n==1?" photo":" photos")+" this session":"Gallery";
    if(mSelected>=0&&mSelected<n&&!mShots[size_t(mSelected)].path.empty())heading+=" · "+gDirUtilp->getBaseFileName(mShots[size_t(mSelected)].path);
    ui->getChild<LLTextBox>("rp_review_heading")->setText(heading);
    if(mFolder.empty())mFolder=RPPhotoCapture::folder();
    mVaultAuto=AeloPhotoVault::enabled();
    const std::string vault=mVaultAuto?"Photo Vault on":"Photo Vault off";
    ui->getChild<LLTextBox>("rp_review_folder")->setText(vault+(autosave?" · Folder copies in "+RPPhotoCapturePolicy::shortPath(mFolder,80):" · Folder copies off"));
    const bool saved=mSelected>=0&&mSelected<n&&!mShots[size_t(mSelected)].path.empty();
    ui->getChild<LLButton>("rp_save")->setLabel(saved||!(mSelected==0&&mHost.mPhoto.notNull())?"Save a copy…":"Save…");
    ui->getChild<LLButton>("rp_save")->setEnabled(saved||(mSelected==0&&mHost.mPhoto.notNull()));
}
void RPPhotoStudio::Controller::showPage(const std::string& page)
{
    if(!page.empty())AeloFlycam::setNavigation(false);
    if(!page.empty())mTool.clear();
    mPage=page;mReview=page=="review";mHost.mClean=false;mHost.mDockOpen=false;
    auto* ui=mUI.get();ui->getChild<LLView>("rp_phone_review")->setVisible(mReview);
    if(mReview)refreshGallery();
    const bool extra=page=="library"||page=="windlight"||page=="graphics";
    ui->getChild<LLView>("rp_phone_drawer")->setVisible(extra);
    if(extra){ui->getChild<LLTabContainer>("rp_extra_tabs")->selectTabByName("rp_tab_"+page);ui->getChild<LLTextBox>("rp_drawer_heading")->setText(std::string(page=="library"?"Poses & animations":page=="windlight"?"Windlight / EEP":"Graphics"));if(page=="library")library();else if(page=="windlight")windlight();else graphics();}
    else if(!page.empty()&&!mReview)mHost.selectPage(page);
    layout();
    if(extra)AeloMotionRender::open(*ui->getChild<LLView>("rp_phone_drawer"));
    else if(!page.empty()&&!mReview)AeloMotionRender::open(*mHost.getChild<LLView>("settings_dock"));
}
void RPPhotoStudio::Controller::legacyPage(const std::string& page,bool open)
{
    if(!active()||!open)return;mPage=page;mReview=false;mTool.clear();
    mUI.get()->getChild<LLView>("rp_phone_review")->setVisible(false);mUI.get()->getChild<LLView>("rp_phone_drawer")->setVisible(false);
}
void RPPhotoStudio::Controller::graphics()
{
    auto* ui=mUI.get();for(const char* key:graphicKeys){auto* ctrl=ui->getChild<LLUICtrl>(std::string("rp_")+key);auto setting=gSavedSettings.getControl(key);const std::string name=key;
        bool enabled=bool(setting);if(name=="RenderHDREnabled")enabled=enabled&&gGLManager.mGLVersion>4.05f;if(name=="RenderExposure")enabled=enabled&&gSavedSettings.getBOOL("RenderHDREnabled");
        ctrl->setEnabled(enabled);if(setting)ctrl->setValue(setting->getValue());}
}
void RPPhotoStudio::Controller::library()
{
    if(!active())return;mLibraryDirty=false;mLibraryRefreshAt=LLFrameTimer::getElapsedSeconds()+.5;auto* ui=mUI.get();auto* list=ui->getChild<LLScrollListCtrl>("rp_animations");const auto selected=list->getSelectedValue();list->deleteAllItems();
    std::string filter=ui->getChild<LLLineEditor>("rp_animation_search")->getText();LLStringUtil::toLower(filter);
    LLInventoryModel::cat_array_t categories;LLInventoryModel::item_array_t items;InventoryKind animations(LLAssetType::AT_ANIMATION);
    gInventory.collectDescendentsIf(gInventory.getRootFolderID(),categories,items,LLInventoryModel::EXCLUDE_TRASH,animations);
    S32 count=0,shown=0;
    for(const auto& item:items){if(!item||!item->isFinished())continue;auto name=item->getName();LLStringUtil::toLower(name);if(!filter.empty()&&name.find(filter)==std::string::npos)continue;++count;if(shown>=200)continue;
        LLSD row;row["value"]=item->getUUID();row["columns"][0]["column"]="name";row["columns"][0]["value"]=item->getName();list->addElement(row);++shown;}
    list->selectByValue(selected);ui->getChild<LLTextBox>("rp_library_status")->setText(std::to_string(shown)+" of "+std::to_string(count)+" loaded animations. Search and press Enter; Load inventory fetches missing items.");
}
void RPPhotoStudio::Controller::playAnimation(bool preset)
{
    const auto value=preset?mUI.get()->getChild<LLComboBox>("rp_builtin_pose")->getValue():mUI.get()->getChild<LLScrollListCtrl>("rp_animations")->getSelectedValue();
    if(value.isUndefined()||value.asString().empty()){mHost.status("Select a built-in pose or an animation from your inventory.");return;}
    if(AeloPoseStand::active()&&(!mPosePlayback||mPosePlayback!=AeloPoseStand::playbackGeneration())){mHost.status("Another Pose Stand session is active. Stop it there before starting a Studio pose.");return;}
    const bool ok=preset?AeloPoseStand::playPreset(value.asString()):AeloPoseStand::playInventoryAnimation(value.asUUID());
    if(ok)mPosePlayback=AeloPoseStand::playbackGeneration();mHost.status(ok?"Playing your pose. Stop it here, or exit Studio to return to your AO.":"Pose unavailable: wait for your avatar, finish local joint posing, or load the animation first.");
}
bool RPPhotoStudio::Controller::skyAllowed()
{
    if(AurexaRLV::blocked("setenv")){mHost.status("Environment changes are restricted.");return false;}
    cancelEnvironment();++mHost.mLookRequest;return true;
}
void RPPhotoStudio::Controller::windlight()
{
    if(!active())return;mLibraryDirty=false;mLibraryRefreshAt=LLFrameTimer::getElapsedSeconds()+.5;auto* ui=mUI.get();
    if(auto sky=LLEnvironment::instance().getCurrentSky()){
        const auto direction=sky->getSunDirection();ui->getChild<LLSpinCtrl>("rp_sun_elevation")->setValue(F64(std::asin(llclamp(direction.mV[2],-1.f,1.f))*RAD_TO_DEG));
        ui->getChild<LLSpinCtrl>("rp_sun_azimuth")->setValue(F64(std::atan2(direction.mV[1],direction.mV[0])*RAD_TO_DEG));
        ui->getChild<LLSliderCtrl>("rp_clouds")->setValue(sky->getCloudShadow());ui->getChild<LLSliderCtrl>("rp_haze")->setValue(sky->getHazeDensity());}
    for(const char* id:{"rp_sky","rp_water","rp_day"})ui->getChild<LLComboBox>(id)->removeall();
    auto* sky=ui->getChild<LLComboBox>("rp_sky");sky->add("Daylight",LLEnvironment::KNOWN_SKY_MIDDAY.asString());sky->add("Golden hour",LLEnvironment::KNOWN_SKY_SUNSET.asString());sky->add("Midnight",LLEnvironment::KNOWN_SKY_MIDNIGHT.asString());
    ui->getChild<LLComboBox>("rp_water")->add("Default water",LLSettingsWater::GetDefaultAssetId().asString());ui->getChild<LLComboBox>("rp_day")->add("Default day cycle",LLSettingsDay::GetDefaultAssetId().asString());
    LLInventoryModel::cat_array_t categories;LLInventoryModel::item_array_t items;InventoryKind collector(LLAssetType::AT_SETTINGS);gInventory.collectDescendentsIf(gInventory.getRootFolderID(),categories,items,LLInventoryModel::EXCLUDE_TRASH,collector);
    for(const auto& item:items){if(!item||!item->isFinished())continue;const auto* resolved=gInventory.getLinkedItem(item->getUUID());if(!resolved||!resolved->isFinished())continue;const auto subtype=resolved->getSettingsType();const char* id=subtype==LLSettingsType::ST_SKY?"rp_sky":subtype==LLSettingsType::ST_WATER?"rp_water":subtype==LLSettingsType::ST_DAYCYCLE?"rp_day":nullptr;if(id)ui->getChild<LLComboBox>(id)->add(item->getName(),resolved->getAssetUUID().asString());}
    const bool allowed=!AurexaRLV::blocked("setenv");for(const char* id:{"rp_sky","rp_water","rp_day","rp_sun_elevation","rp_sun_azimuth","rp_clouds","rp_haze"})ui->getChild<LLUICtrl>(id)->setEnabled(allowed);
    const char* ids[]={"rp_sky","rp_water","rp_day"};for(S32 kind=0;kind<3;++kind)ui->getChild<LLComboBox>(ids[kind])->setValue(mAppliedEnvironment[kind]);
}
void RPPhotoStudio::Controller::reflow(S32 width)
{
    if(mContentWidth==width)return;mContentWidth=width;
    for(const auto& entry:mFieldChildren)if(auto* view=entry.view.get())view->setShape(entry.rect);
    for(const char* id:contents){auto* panel=mHost.findChild<LLPanel>(id);if(!panel)panel=mUI.get()?mUI.get()->findChild<LLPanel>(id):nullptr;if(!panel)continue;
        const auto native=std::find_if(mSheets.begin(),mSheets.end(),[id](const auto& entry){return entry.first==id;});
        if(native!=mSheets.end())if(auto* sheet=dynamic_cast<Sheet*>(native->second.get()))
        {
            // Twice: the first pass measures, the second places inside the resized page.
            panel->reshape(width,sheet->arrange(width));sheet->arrange(width);continue;
        }
        std::vector<const Placement*> rows;
        // Always reflow the immutable original geometry, never the previous
        // resize result. This avoids cumulative drift between UI scales.
        for(const auto& entry:mOriginal)if(auto* view=entry.view.get();view&&view->getParent()==panel)rows.push_back(&entry);
        std::sort(rows.begin(),rows.end(),[](const Placement* a,const Placement* b){return a->rect.mTop==b->rect.mTop?a->rect.mLeft<b->rect.mLeft:a->rect.mTop>b->rect.mTop;});
        S32 top=16,lastTop=-1,rowHeight=0,total=16;std::vector<std::pair<LLView*,LLRect>> placed;
        for(const auto* entry:rows){auto* view=entry->view.get();if(!view)continue;const auto r=entry->rect;S32 h=r.getHeight();
            const bool narrow=width<460;
            if(!narrow&&lastTop==r.mTop){}else{if(lastTop!=-1)top+=rowHeight+12;rowHeight=0;lastTop=r.mTop;}
            const S32 left=narrow?12:S32(F32(r.mLeft)*F32(width)/484.f);
            const S32 w=narrow?width-24:llmin(width-left-12,S32(F32(r.getWidth())*F32(width)/484.f));
            if(auto* text=dynamic_cast<LLTextBox*>(view))h=llmax(h,S32(text->getText().size())*7/llmax(w,1)*18+24);
            if(narrow&&(dynamic_cast<LLSpinCtrl*>(view)||dynamic_cast<LLSliderCtrl*>(view)))h=60;
            placed.emplace_back(view,LLRect(left,top+h,left+llmax(w,1),top));rowHeight=llmax(rowHeight,h);total=llmax(total,top+h+16);
            if(narrow){top+=rowHeight+12;rowHeight=0;lastTop=-1;}
        }
        panel->reshape(width,total);for(const auto& item:placed){auto r=item.second;item.first->setShape(LLRect(r.mLeft,total-r.mBottom,r.mRight,total-r.mTop));}
        if(width<460)for(const auto* entry:rows){auto* field=entry->view.get();if(!field||!(dynamic_cast<LLSpinCtrl*>(field)||dynamic_cast<LLSliderCtrl*>(field)))continue;
            const S32 w=field->getRect().getWidth();const bool spin=dynamic_cast<LLSpinCtrl*>(field)!=nullptr;
            for(const auto& part:mFieldChildren)if(auto* child=part.view.get();child&&child->getParent()==field){
                if(dynamic_cast<LLTextBox*>(child)&&part.rect.getWidth()>80)child->setShape(LLRect(0,60,w,38));
                else if(dynamic_cast<LLSlider*>(child))child->setShape(LLRect(0,28,llmax(1,w-70),4));
                else if(dynamic_cast<LLLineEditor*>(child))child->setShape(LLRect(spin?0:llmax(1,w-64),30,spin?w-32:w,2));
                else if(dynamic_cast<LLTextBox*>(child))child->setShape(LLRect(llmax(1,w-64),28,w,2));
                else if(spin&&dynamic_cast<LLButton*>(child)){const S32 y=part.rect.mBottom>=12?16:0;child->setShape(LLRect(w-28,y+14,w,y));}
            }
        }
    }
}
void RPPhotoStudio::Controller::layout()
{
    if(!active()||!mHost.getParent())return;auto* ui=mUI.get();const auto bounds=mHost.getParent()->getLocalRect();const S32 w=bounds.getWidth(),h=bounds.getHeight();
    if(mHost.getRect()!=bounds)mHost.setShape(bounds);ui->setShape(bounds);const auto plan=RPPhotoStudio::layout(w,h,!mPage.empty());mLayout=plan;
    // A full-screen frame follows the window's shape.
    if(mBounds!=bounds&&mHost.getChild<LLComboBox>("aspect")->getValue().asString()=="screen")mHost.syncAspect();
    if(auto* canvas=mHost.mPoseOverlay.get()){const bool show=!mHost.mClean&&!mHost.mSubjectPick&&mPage=="posing";if(!show&&gFocusMgr.childHasMouseCapture(canvas))gFocusMgr.setMouseCapture(nullptr);canvas->setVisible(show);}
    auto place=[&](const char* id,const Rect& r){ui->getChild<LLView>(id)->setShape(LLRect(r.x,r.y+r.h,r.x+r.w,r.y));};
    place("rp_phone_bottom",plan.bottom);
    place("rp_shutter_anchor",plan.shutter);place("rp_gallery_anchor",plan.gallery);
    place("rp_status_pill",plan.status);ui->getChild<LLView>("rp_status")->setShape(LLRect(14,plan.status.h-5,llmax(15,plan.status.w-14),3));
    place("rp_phone_drawer",plan.drawer);place("rp_drawer_heading",plan.drawerTitle);place("rp_drawer_close",plan.drawerClose);place("rp_extra_tabs",plan.tabs);
    const S32 drawerW=plan.drawer.w,drawerH=plan.drawer.h,dx=plan.drawer.x,dy=plan.drawer.y;
    auto* dock=mHost.getChild<LLView>("settings_dock");dock->setShape(LLRect(dx,dy+drawerH,dx+drawerW,dy));dock->setVisible(!mPage.empty()&&mPage!="library"&&mPage!="windlight"&&mPage!="graphics"&&!mReview&&!mHost.mClean&&!mHost.mSubjectPick);
    mHost.getChild<LLView>("studio_tabs")->setShape(LLRect(8,drawerH-60,drawerW-8,8));
    mHost.getChild<LLView>("heading")->setShape(LLRect(plan.drawerTitle.x,plan.drawerTitle.y+plan.drawerTitle.h,plan.drawerTitle.x+plan.drawerTitle.w,plan.drawerTitle.y));
    mHost.getChild<LLView>("collapse")->setShape(LLRect(plan.drawerClose.x,plan.drawerClose.y+plan.drawerClose.h,plan.drawerClose.x+plan.drawerClose.w,plan.drawerClose.y));
    // The chrome draws the dock's glass and its close key.
    mHost.getChild<LLView>("collapse")->setVisible(false);if(auto* panel=dynamic_cast<LLPanel*>(dock))panel->setBackgroundVisible(false);
    for(const char* id:{"workspace_topbar","workspace_rail","workspace_capturebar","workspace_restore"})mHost.getChild<LLView>(id)->setVisible(false);
    // The bar and tool keys are drawn; the deck panel only carries the shutter and gallery key.
    ui->getChild<LLView>("rp_phone_bottom")->setVisible(!mHost.mClean&&!mReview);
    if(mReview||mHost.mClean)mMenu.clear();
    if(auto* status=mStatusPill.get())status->setVisible(!mHost.mClean&&!mReview&&mStatusAt>0.&&LLFrameTimer::getElapsedSeconds()-mStatusAt<4.5);
    ui->getChild<LLView>("rp_phone_drawer")->setVisible(!mHost.mClean&&!mHost.mSubjectPick&&(mPage=="library"||mPage=="windlight"||mPage=="graphics"));
    mHost.getChild<LLView>("workspace_restore")->setVisible(false); // hidden view shows only the picture
    place("rp_phone_review",plan.review);place("rp_review_heading",plan.reviewTitle);place("rp_photo_vault",plan.reviewVault);place("rp_review_surface",plan.reviewSurface);place("rp_filmstrip_anchor",plan.filmstrip);place("rp_review_folder",plan.folder);
    S32 n=0;for(const char* id:{"rp_autosave","rp_review_after","rp_format","rp_change_folder"})place(id,plan.reviewOptions[n++]);
    n=0;for(const char* id:{"rp_retake","rp_open_folder","rp_save","rp_share"})place(id,plan.reviewActions[n++]);
    if(auto* overlay=mOverlay.get())overlay->setShape(LLRect(0,h,w,0));
    if(auto* chrome=mChrome.get())chrome->setShape(LLRect(0,h,w,0));
    if(auto* front=mChromeFront.get())front->setShape(LLRect(0,h,w,0));
    if(auto* dockGlass=mDockGlass.get())dockGlass->setShape(LLRect(0,h,w,0));
    reflow(drawerW-32);mBounds=bounds;
}
void RPPhotoStudio::Controller::update()
{
    if(!active())return;
    if(mReview&&mVaultAuto!=AeloPhotoVault::enabled())refreshGallery();
    if(mHost.getParent()&&mBounds!=mHost.getParent()->getLocalRect())layout();
    if(mLibraryDirty&&mPage=="library"&&LLFrameTimer::getElapsedSeconds()>=mLibraryRefreshAt)library();
    if(mLibraryDirty&&mPage=="windlight"&&LLFrameTimer::getElapsedSeconds()>=mLibraryRefreshAt)windlight();
    if(mPosePlayback&&mPosePlayback!=AeloPoseStand::playbackGeneration()){mPosePlayback=0;mHost.status("The Studio animation ended or another pose took over. Choose a pose to play again.");}
    // Collect an instant shot as soon as its pixel copy has finished on the GPU.
    if(mSequence!=Sequence::None)stepSequence();
    else if(mFastTicket)
    {
        U64 ticket=0;LLPointer<LLImageRaw> image;
        const auto result=RPPhotoCapture::poll(ticket,image);
        if(result==RPPhotoCapture::Poll::Ready)
        {
            const bool current=ticket==mFastTicket&&mState.state()==State::Capturing&&mState.generation()==mFastTicket;mFastTicket=0;
            if(current){develop(image);captured(true);}
        }
        else if(result!=RPPhotoCapture::Poll::Waiting)
        {
            // No finished frame was available: render the photo the classic way instead.
            mFastTicket=0;if(mState.state()==State::Capturing){mForceRender=true;mHost.mCaptureAt=LLFrameTimer::getElapsedSeconds();}
        }
    }
    if(auto* shutter=mShutter.get())shutter->setEnabled(mState.state()==State::Live||mState.state()==State::Reviewing);
    const F64 now=LLFrameTimer::getElapsedSeconds();
    if(auto* status=mStatusPill.get()){const bool show=!mHost.mClean&&!mReview&&mStatusAt>0.&&now-mStatusAt<4.5;if(status->getVisible()!=show)status->setVisible(show);}
    // Keep the retained UI buffer repainting while something on screen moves.
    const bool moving=(mFlashAt>0.&&now-mFlashAt<.3)||mState.state()==State::Capturing||mJobs>0||(!mHost.mClean&&!mReview);
    if(moving)if(auto* overlay=mOverlay.get())overlay->dirtyRect();
}
void RPPhotoStudio::Controller::drawOverlay(const LLRect& rect)
{
    if(!active())return;
    const F64 now=LLFrameTimer::getElapsedSeconds();
    const LLColor4 ink=LLUIColorTable::instance().getColor("AurexaText"),surface=LLUIColorTable::instance().getColor("FloaterDefaultBackgroundColor"),accent=LLUIColorTable::instance().getColor("AurexaAccent");
    const S32 cx=rect.getWidth()/2,cy=rect.getHeight()/2;
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    if(mState.state()==State::Capturing&&mHost.mCaptureAt>0.)
    {
        const F64 remaining=mHost.mCaptureAt-now-settleDelay()-AeloPhotoBoost::settle();
        if(remaining>.05&&mHost.getChild<LLSpinCtrl>("countdown")->getValue().asInteger()>0)
        {
            LLColor4 backing=surface;backing.mV[3]=.78f;photoDisc(F32(cx),F32(cy),58.f,backing);
            const F32 part=F32(remaining-std::floor(remaining));
            gGL.color4fv(accent.mV);gGL.begin(LLRender::TRIANGLE_STRIP);
            for(S32 i=0;i<=48;++i){const F32 angle=F_PI*.5f-F_TWO_PI*part*F32(i)/48.f;gGL.vertex2f(F32(cx)+54.f*std::cos(angle),F32(cy)+54.f*std::sin(angle));gGL.vertex2f(F32(cx)+58.f*std::cos(angle),F32(cy)+58.f*std::sin(angle));}
            gGL.end();
            LLFontGL::getFontSansSerifHuge()->renderUTF8(std::to_string(S32(std::ceil(remaining))),0,cx,cy,ink,LLFontGL::HCENTER,LLFontGL::VCENTER);
        }
    }
    if(mState.state()==State::Capturing&&(!mPlan.instant||mForceRender))
    {
        const std::string text="Developing a "+std::to_string(mPlan.width)+" × "+std::to_string(mPlan.height)+" photo…";
        const S32 tw=LLFontGL::getFontSansSerif()->getWidth(text)+32;LLColor4 backing=surface;backing.mV[3]=.86f;
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);photoPill(cx-tw/2,cy-120,tw,34,backing);
        LLFontGL::getFontSansSerif()->renderUTF8(text,0,cx,cy-103,ink,LLFontGL::HCENTER,LLFontGL::VCENTER);
    }
    if(mFlashAt>0.&&!AeloAppearance::tokens.reduceMotion)
    {
        const F64 t=(now-mFlashAt)/.24;
        if(t>=0.&&t<1.){gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);gl_rect_2d(0,rect.getHeight(),rect.getWidth(),0,LLColor4(1.f,1.f,1.f,F32(.55*(1.-t))),true);}
    }
    gGL.color4f(1,1,1,1);
}
void RPPhotoStudio::Controller::setStatus(const std::string& message)
{
    if(auto* ui=mUI.get()){ui->getChild<LLTextBox>("rp_status")->setText(message);mStatusAt=LLFrameTimer::getElapsedSeconds();
        if(auto* status=mStatusPill.get())status->setVisible(!message.empty()&&!mHost.mClean&&!mReview);}
}
void RPPhotoStudio::Controller::notify(const std::string& message)
{
    mHost.status(message);
    // The host skips repeated text; still bring the message back into view.
    setStatus(message);
}
