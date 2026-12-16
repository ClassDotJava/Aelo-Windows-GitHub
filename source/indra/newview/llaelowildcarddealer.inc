// SPDX-License-Identifier: LGPL-2.1-only
// Sleight of Hand. Shared input and rendering geometry, local per-avatar saves.
S32 Hud::mergeTarget(S32 x,S32 y) const
{
    if(mDrag<0 || mDrag>=handSize || mDealer->tool(mDrag)==none)return none;
    if(std::abs(x-mStartX)<9 && std::abs(y-mStartY)<9)return none;
    for(S32 id=0;id<handSize;++id)
    {
        if(id==mDrag || mDealer->tool(id)==none || mDealer->tool(id)==mDealer->tool(mDrag))continue;
        const auto& c=mCards[id];
        if(std::abs(c.x-x)<mSize*.39f && std::abs(c.y-y)<mSize*.63f)return id;
    }
    return none;
}
void Hud::trackPair(S32 x,S32 y)
{
    const S32 next=mergeTarget(x,y);
    if(next==mPair)return;
    mPair=next;
    mPairSince=LLFrameTimer::getElapsedSeconds();
    if(next!=none)playSignature("meld");
}
S32 Dealer::tool(S32 id) const
{
    if(id<0 || id>=handSize)return none;
    if(!h.mHand)return id;
    const auto* extra=h.extra(id);
    if(!extra)return none;
    const std::string key=extra->id;
    for(S32 i=0;i<Tools;++i)if(key==commands[i])return i;
    if(key=="camera")return Camera;
    if(key=="inventory" || key=="aelo_inventory_flow")return Inventory;
    if(key=="world_map")return Atlas;
    return none;
}
bool Dealer::contains(const Picks& ids,S32 id)
{
    return std::find(ids.begin(),ids.end(),id)!=ids.end();
}
S32 Dealer::recipe(const Picks& ids)
{
    if(ids.size()==2)
    {
        constexpr S32 pairs[][2]={{Outfits,Camera},{Camera,Light},{Friends,Chat},
                                  {Inventory,Outfits},{Atlas,Places},{Graphics,Light}};
        for(S32 i=0;i<6;++i)if(contains(ids,pairs[i][0]) && contains(ids,pairs[i][1]))return i;
    }
    return 6;
}
std::string Dealer::summary(const Picks& ids)
{
    std::string result;
    for(S32 id:ids){if(!result.empty())result+=" + ";result+=names[id];}
    return result;
}
std::string Dealer::clean(std::string text)
{
    LLStringUtil::trim(text);
    if(text.size()>64 || text.find_first_of("\r\n\t")!=std::string::npos)return {};
    return text;
}

Dealer::Dealer(const LLPanel::Params& params,Hud& hud):LLPanel(params),h(hud)
{
    setFollowsAll();
    setFocusRoot(true);
    const char* tips[]={"Combine","My deck","Hands","Pockets","Sleeve","Return to world","Flip card faces",
        "Change back","Previous","Next","Save","Play","Delete","Clear choices"};
    static_assert(sizeof(tips)/sizeof(tips[0])==Pick);
    for(S32 i=0;i<Total;++i)
    {
        const std::string name=i<Pick?tips[i]:i<Quick?names[i-Pick]:
            i==Quick?"Play saved card · scroll to cycle":i==Trick?"Joker":"Double click to play your Ace";
        buttons[i]=headerHitControl(*this,name,[this,i]{press(i);},false);
        buttons[i]->setVisible(false);
    }
    LLLineEditor::Params edit;
    edit.name("Wild Card name");
    edit.max_length.bytes(64);
    edit.commit_on_focus_lost(false);
    edit.font(LLFontGL::getFontSansSerif());
    field=LLUICtrlFactory::create<LLLineEditor>(edit);
    field->setLabel(LLStringExplicit("Name your card"));
    field->setVisible(false);
    field->setCommitCallback([this](LLUICtrl*,const LLSD&){if(field->getVisible())saveEntry();});
    addChild(field);
}

void Dealer::loadLibrary()
{
    owner=gAgentID;
    library.clear();saved.clear();featured=0;ace=Camera;
    if(owner.isNull())return;
    const LLSD data=gSavedPerAccountSettings.getLLSD(storage);
    if(data["owner"].asUUID()!=owner)return;
    const LLSD& cards=data["cards"];
    for(S32 i=0;cards.isArray() && i<llmin(S32(cards.size()),maxPlays);++i)
    {
        const LLSD& src=cards[i];
        Play play{clean(src["name"].asString()),{},src["look"]};
        const LLSD& ids=src["tools"];
        if(play.title.empty() || !ids.isArray() || ids.size()<2 || ids.size()>handSize)continue;
        for(S32 j=0;j<S32(ids.size());++j)
        {
            S32 id=ids[j].asInteger();
            if(!ids[j].isInteger() || id<0 || id>=Tools || contains(play.tools,id))break;
            play.tools.push_back(id);
        }
        if(S32(play.tools.size())==S32(ids.size()))library.push_back(play);
    }
    const LLSD& setups=data["hands"];
    for(S32 i=0;setups.isArray() && i<llmin(S32(setups.size()),maxHands);++i)
    {
        const LLSD& src=setups[i];
        Setup setup;
        setup.title=clean(src["name"].asString());
        const auto order=src["order"].asString();
        auto sorted=order;std::sort(sorted.begin(),sorted.end());
        if(setup.title.empty() || sorted!="01234")continue;
        for(S32 j=0;j<handSize;++j)setup.order[j]=order[j]-'0';
        const LLSD& pins=src["pins"];
        for(S32 j=0;pins.isArray() && j<llmin(pinLimit,S32(pins.size()));++j)
        {
            const auto* pin=RPToolCatalog::find(pins[j].asString());
            if(pin && std::find(setup.pins.begin(),setup.pins.end(),pin)==setup.pins.end())setup.pins.push_back(pin);
        }
        setup.hand=llclamp(src["hand"].asInteger(),0,(S32(setup.pins.size())+handSize-1)/handSize);
        setup.back=llclamp(src["back"].asInteger(),0,2);
        setup.dark=src["dark"].asBoolean();
        saved.push_back(setup);
    }
    featured=llclamp(data["top"].asInteger(),0,llmax(0,S32(library.size())-1));
    if(data["ace"].isInteger())ace=llclamp(data["ace"].asInteger(),0,Tools+S32(library.size()));
}
void Dealer::persist()
{
    if(owner.isNull() || owner!=gAgentID)return;
    LLSD data=LLSD::emptyMap();
    data["owner"]=owner;data["ace"]=ace;data["top"]=featured;
    for(const auto& play:library)
    {
        LLSD item;item["name"]=play.title;item["look"]=play.look;
        for(S32 id:play.tools)item["tools"].append(id);
        data["cards"].append(item);
    }
    for(const auto& setup:saved)
    {
        LLSD item;
        item["name"]=setup.title;item["hand"]=setup.hand;item["dark"]=setup.dark;item["back"]=setup.back;
        std::string order;
        for(S32 id:setup.order)order.push_back(char('0'+id));
        item["order"]=order;
        for(const auto* pin:setup.pins)item["pins"].append(std::string(pin->id));
        data["hands"].append(item);
    }
    gSavedPerAccountSettings.setLLSD(storage,data);
}

// Only the local offset is recorded. Replaying a portrait at another location
// can never send the user back to the original region.
LLSD Dealer::capture(const Picks& ids) const
{
    LLSD look;
    if(contains(ids,Camera) && !AurexaRLV::blocked("setcam") && !AurexaRLV::blocked("camunlock"))
    {
        const auto origin=gAgent.getPositionGlobal();
        const auto eye=gAgentCamera.getCameraPositionGlobal()-origin,focus=gAgentCamera.getFocusGlobal()-origin;
        if(eye.length()<128. && focus.length()<128. && (eye-focus).length()>.1)
        {
            look["eye"]=ll_sd_from_vector3d(eye);look["focus"]=ll_sd_from_vector3d(focus);
            look["lens"]=F64(LLViewerCamera::getInstance()->getView());
        }
    }
    if(contains(ids,Light) && !AurexaRLV::blocked("setenv"))
        if(auto sky=LLEnvironment::instance().getCurrentSky())look["sky"]=sky->getSettings();
    if(contains(ids,Graphics))
    {
        look["exposure"]=F64(gSavedSettings.getF32("RenderExposure"));
        look["sharp"]=F64(gSavedSettings.getF32("RenderCASSharpness"));
        look["dof"]=bool(gSavedSettings.getBOOL("RenderDepthOfField"));
    }
    return look;
}
void Dealer::apply(const LLSD& look)
{
    if(!look.isMap() || !gAgent.getRegion() || gAgent.getTeleportState()!=LLAgent::TELEPORT_NONE)return;
    if(look["eye"].isArray() && look["focus"].isArray() && look["eye"].size()==3 && look["focus"].size()==3 &&
       !AurexaRLV::blocked("setcam") && !AurexaRLV::blocked("camunlock") && !gAgentCamera.cameraMouselook() &&
       !gAgentCamera.isAurexaTracking() && !LLViewerJoystick::instance().getOverrideCamera())
    {
        const auto eye=ll_vector3d_from_sd(look["eye"]),focus=ll_vector3d_from_sd(look["focus"]);
        const F64 lens=look["lens"].asReal();
        if(eye.length()<128. && focus.length()<128. && (eye-focus).length()>.1 && lens>=.1 && lens<=2.5)
        {
            const auto origin=gAgent.getPositionGlobal();
            if(AeloFlycam::active())
            {
                auto frame=AeloFlycam::sampleFrame();
                const auto dir=focus-eye;
                frame.position=origin+eye;frame.focusDistance=F32(dir.length());
                frame.fov=F32(lens);frame.yaw=F32(std::atan2(dir.mdV[1],dir.mdV[0]));
                frame.pitch=llclamp(F32(std::asin(dir.mdV[2]/dir.length())),-1.5f,1.5f);
                AeloFlycam::applyFrame(frame);
            }
            else
            {
            gAgentCamera.setFocusOnAvatar(false,false);
            gAgentCamera.setCameraPosAndFocusGlobal(origin+eye,origin+focus,LLUUID::null);
            LLViewerCamera::getInstance()->setView(F32(lens));
            }
        }
    }
    if(look["sky"].isMap() && !AurexaRLV::blocked("setenv"))
    {
        if(auto sky=LLSettingsVOSky::buildSky(look["sky"]))
        {
            auto& env=LLEnvironment::instance();
            env.setEnvironment(LLEnvironment::ENV_LOCAL,sky);
            env.setSelectedEnvironment(LLEnvironment::ENV_LOCAL,LLEnvironment::TRANSITION_INSTANT);
        }
    }
    if(look["exposure"].isReal() && look["sharp"].isReal() && look["dof"].isBoolean())
    {
        const F64 exposure=look["exposure"].asReal(),sharp=look["sharp"].asReal();
        if(exposure>=.5 && exposure<=4. && sharp>=0. && sharp<=1.)
        {
            gSavedSettings.setF32("RenderExposure",F32(exposure));
            gSavedSettings.setF32("RenderCASSharpness",F32(sharp));
            gSavedSettings.setBOOL("RenderDepthOfField",look["dof"].asBoolean());
        }
    }
}

void Dealer::launch(Play play)
{
    if(owner!=gAgentID || owner.isNull() || play.tools.empty())return;
    if(!gAgent.getRegion() || gAgent.getTeleportState()!=LLAgent::TELEPORT_NONE)return message("Wait for arrival before playing a card");
    for(S32 id:play.tools)
    {
        if(((id==Inventory || id==Outfits || id==Places) && AurexaRLV::blocked("showinv")) ||
           ((id==Atlas || id==Places) && AurexaRLV::blocked("showloc")) ||
           (id==Atlas && AurexaRLV::blocked("showworldmap")) ||
           (id==Friends && AurexaRLV::blocked("shownames")) ||
           (id==Light && AurexaRLV::blocked("setenv")) ||
           (id==Camera && (AurexaRLV::blocked("setcam") || AurexaRLV::blocked("camunlock"))))
            return message(std::string(names[id])+" unavailable");
    }
    const S32 style=recipe(play.tools);
    leave();
    h.close(0);h.close(1);
    playSignature("reveal");
    played=h.mClock;
    const bool restore=play.look.isMap();
    if(style==1)
    {
        // Let Studio capture its own rollback state before changing sky/lens.
        auto* photo=LLFloaterReg::showInstance("aelo_photo_studio",LLSD("lighting"),true);
        if(photo && photo->isShown() && AeloFlycam::active())apply(play.look);
        else h.hint("Photo Studio unavailable");
        return;
    }
    constexpr const char* windows[]={"aelo_inventory_flow","appearance","camera","im_container","places",
                                    "aurexa_environment","aelo_people","world_map","aurexa_graphics"};
    std::vector<LLHandle<LLFloater>> opened;
    bool missing=false;
    for(S32 id:play.tools)
    {
        // People is already a pane of the unified chat window. Open both
        // panes once, independent of the order in which the cards were picked.
        if(id==Friends && contains(play.tools,Chat))continue;
        const bool social=id==Chat && contains(play.tools,Friends);
        LLSD key;
        const char* window=windows[id];
        if(social)key["aelo_tab"]="friends";
        if(style==4 && id==Places && gInventory.isInventoryUsable())
        {
            const auto folder=gInventory.findCategoryUUIDForType(LLFolderType::FT_FAVORITE);
            if(folder.notNull()){window="aelo_inventory_flow";key["folder"]=folder;key["search"]="";}
        }
        auto* w=LLFloaterReg::showInstance(window,key,true);
        if(!w){missing=true;continue;}
        if(w->isMinimized())w->setMinimized(false);
        if(social)if(auto* im=dynamic_cast<LLFloaterIMContainer*>(w))im->collapseMessagesPane(false);
        if(w->getParent()==gFloaterView && !w->getHost() && w->isShown())opened.push_back(w->getHandle());
    }
    // Keep normal viewer sizing and docking. Cascade with exposed title bars
    // when two windows cannot fit side by side at their current width.
    if(gFloaterView && opened.size()>1)
    {
        const auto area=gFloaterView->getLocalRect();
        const S32 n=S32(opened.size());
        S32 width=0;
        for(const auto& item:opened)if(auto* w=item.get())width+=w->getRect().getWidth()+12;
        const bool fits=width<area.getWidth()-24;
        S32 x=fits?(area.getWidth()-width)/2:14;
        for(S32 k=0;k<n;++k)if(auto* w=opened[k].get())
        {
            const auto rect=w->getRect();
            if(!fits)x=14+llmax(0,area.getWidth()-28-rect.getWidth())*k/(n-1);
            const S32 y=area.getHeight()-85-(fits?0:k*34);
            w->translate(x-rect.mLeft,y-rect.mTop);
            gFloaterView->adjustToFitScreen(w,false);
            x+=rect.getWidth()+12;
        }
    }
    if(restore)
    {
        undo=capture(play.tools);
        apply(play.look);
    }
    if(missing)h.hint("Some tools are unavailable");
    else if(restore)h.hint("Look applied · undo from My deck");
}

S32 Dealer::available() const
{
    if(page==Library)return S32(library.size());
    if(page==Hands)return 1+S32(saved.size());
    if(page==Pockets)return h.mPocket->pocketCount();
    if(page==Sleeve)return Tools+1+S32(library.size());
    return 0;
}
std::string Dealer::aceName(S32 value) const
{
    if(value>=0 && value<Tools)return names[value];
    if(value>Tools && value<=Tools+S32(library.size()))return library[value-Tools-1].title;
    return "Photo Studio";
}
void Dealer::useAce()
{
    playSignature("sleeve");
    if(ace<Tools)launch({names[ace],{ace},{}});
    else if(ace==Tools)launch({"Photo Studio",{Camera,Light},{}});
    else if(ace<=Tools+S32(library.size()))launch(library[ace-Tools-1]);
}
void Dealer::saveEntry()
{
    if(owner!=gAgentID || owner.isNull())return;
    const auto title=clean(field->getText());
    if(title.empty()){field->setFocus(true);return message("Give it a name first");}
    if(page==Combine && chosen.size()>=2)
    {
        if(S32(library.size())>=maxPlays)return message("Deck full · remove a saved card first");
        library.push_back({title,chosen,capture(chosen)});
        featured=S32(library.size())-1;
        draftName.clear();chosen.clear();persist();selectPage(Library,featured);
        message("Saved · play it from your hand");
    }
    else if(page==Hands && !index)
    {
        if(S32(saved.size())>=maxHands)return message("Remove a saved hand first");
        saved.push_back({title,h.mOrder,h.mExtras,h.mBack,h.mHand,h.mDark});
        persist();selectPage(Hands,S32(saved.size()));
        message("Hand saved with your pinned tools");
    }
    else return;
    playSignature("reveal");
}
void Dealer::removeEntry()
{
    if(!confirm || h.mNow>=confirmUntil)
    {
        confirm=true;confirmUntil=h.mNow+3.;
        return message("Press Delete again to confirm");
    }
    if(page==Library && index<S32(library.size()))
    {
        library.erase(library.begin()+index);
        if(ace==Tools+index+1)ace=Camera;
        else if(ace>Tools+index+1)--ace;
        if(featured>index)--featured;
        featured=llclamp(featured,0,llmax(0,S32(library.size())-1));
    }
    else if(page==Hands && index>0 && index<=S32(saved.size()))saved.erase(saved.begin()+index-1);
    else return;
    persist();selectPage(page,llmax(0,index-1));playSignature("fold");
}
void Dealer::useHand()
{
    if(index<=0 || index>S32(saved.size()))return;
    const Setup setup=saved[index-1];
    h.mOrder=setup.order;h.mExtras=setup.pins;
    h.mBack=setup.back;h.mDark=setup.dark;
    gSavedSettings.setS32("AeloWildCardBack",h.mBack);
    h.saveHand();h.saveExtras();h.selectHand(setup.hand);
    leave();
    AurexaThemePalette::setWildCardDark(setup.dark);
}
void Dealer::suggest()
{
    if(h.mNow<suggestAt)return;
    suggestAt=h.mNow+.45;
    const auto outfit=LLAppearanceMgr::instance().getBaseOutfitUUID();
    if(outfit.notNull() && outfit!=currentOutfit)
    {
        if(AeloSidekickCollection::Detail::savedFolder(currentOutfit))
        {
            previousOutfit=currentOutfit;
            outfitUntil=h.mNow+120.;
        }
        currentOutfit=outfit;
    }
    const auto visible=[](const char* key){auto* w=LLFloaterReg::findInstance(key);return w && w->isShown();};
    if(visible("camera") || visible("snapshot") || h.open(Camera))lightingUntil=h.mNow+15.;
    S32 next=Browse;
    if(h.mUnread>0)next=Mail;
    else if(visible("aurexa_shop") && !AurexaRLV::blocked("showinv"))next=Purchases;
    else if(h.mNow<lightingUntil && !AurexaRLV::blocked("setenv"))next=Lighting;
    else if((h.mNow<outfitUntil || visible("appearance") || h.open(Outfits)) && AeloSidekickCollection::Detail::savedFolder(previousOutfit))next=Rewear;
    else if(gObjectList.getAvatarCount()>=25)next=Crowd;
    if(next==tip)return;
    oldTip=tip;tip=next;inkAt=h.mClock;
    buttons[Trick]->setToolTip(std::string("Joker · ")+suggestions[tip]);
    if(!active() && shown && h.mMotion && h.mNow>noticeUntil)playSignature("ink");
}
void Dealer::joker()
{
    if(tip==Mail){h.activate(Inbox);return;}
    if(tip==Purchases && !AurexaRLV::blocked("showinv") && gInventory.isInventoryUsable())
    {
        const auto inbox=gInventory.findCategoryUUIDForType(LLFolderType::FT_INBOX);
        if(inbox.notNull())return h.openFloater("aelo_inventory_flow",LLSD().with("folder",inbox));
    }
    if(tip==Rewear)
    {
        if(auto* folder=AeloSidekickCollection::Detail::savedFolder(previousOutfit))
            if(AeloSidekickCollection::wear({previousOutfit,folder->getName()}))return;
        return message("Previous outfit unavailable");
    }
    if(tip==Lighting)
    {
        if(AurexaRLV::blocked("setenv"))return message("Lighting unavailable");
        // Prefer the resident's top card, then the last sky they saved.
        const auto hasSky=[](const Play& play){return contains(play.tools,Light) && play.look["sky"].isMap();};
        const Play* favorite=featured<S32(library.size()) && hasSky(library[featured])?&library[featured]:nullptr;
        if(!favorite)for(auto i=library.crbegin();i!=library.crend();++i)if(hasSky(*i)){favorite=&*i;break;}
        if(favorite)
        {
            undo=capture({Light});apply(LLSD().with("sky",favorite->look["sky"]));
            return message(favorite->title+" · light applied");
        }
        return h.openFloater("aurexa_environment");
    }
    if(tip==Crowd)return h.openFloater("aelo_flow");
    enter();
}
void Dealer::message(const std::string& s)
{
    if(!active()){h.hint(s);return;}
    notice=s;noticeUntil=h.mNow+2.35;
}
void Dealer::deal()
{
    start=h.mClock;rare=h.mMotion && ll_rand(12)==0;
    confirm=false;noticeUntil=0.;
    revealPending=h.mMotion && page==Combine && chosen.size()>=2;
}
void Dealer::choose(Picks ids)
{
    if(chosen.size()>=2 && field->getText()!=scenes[recipe(chosen)])draftName=clean(field->getText());
    chosen=std::move(ids);
    if(chosen.empty())draftName.clear();
    field->setText(!draftName.empty()?draftName:chosen.size()>=2?std::string(scenes[recipe(chosen)]):std::string());
    deal();
    playSignature(chosen.size()>=2?"meld":"flick");
    arrange();
}
void Dealer::selectPage(S32 next,S32 position)
{
    if(page==Combine && chosen.size()>=2 && field->getText()!=scenes[recipe(chosen)])
        draftName=clean(field->getText());
    cancel();
    page=next;
    index=llclamp(position,0,llmax(0,available()-1));
    if(next==Hands && !index)field->setText("Hand "+std::to_string(saved.size()+1));
    if(next==Combine)field->setText(!draftName.empty()?draftName:chosen.size()>=2?std::string(scenes[recipe(chosen)]):std::string());
    deal();arrange();
}
void Dealer::enter(S32 next,S32 first,S32 second)
{
    if(owner.isNull() || owner!=gAgentID)return;
    h.cancelDrag();h.stopVoice();h.close(0);h.close(1);h.mHover=none;
    assignAt=0.;sleeveAt=-1.f;
    setMouseOpaque(true);
    draftName.clear();
    if(first!=none && second!=none && first!=second)chosen={first,second};
    else chosen={Inventory,Outfits};
    selectPage(next,next==Sleeve?ace:next==Library?featured:0);
    h.layout(0.f);
    LLUI::getInstance()->addPopup(this);
    buttons[next]->setFocus(true);
    playSignature("felt");
}
void Dealer::cancel()
{
    dragging=none;
    if(gFocusMgr.getMouseCapture()==this)gFocusMgr.setMouseCapture(nullptr);
}
void Dealer::leave(bool removePopup)
{
    cancel();
    if(!active())return;
    page=none;revealPending=false;setMouseOpaque(false);
    if(removePopup)LLUI::getInstance()->removePopup(this);
    if(gFocusMgr.childHasKeyboardFocus(this))gFocusMgr.setKeyboardFocus(nullptr);
    arrange();h.layout(0.f);
}
void Dealer::sleep()
{
    leave();cancel();owner.setNull();previousOutfit.setNull();currentOutfit.setNull();
    art.texture=nullptr;suits.texture=nullptr;draftName.clear();library.clear();chosen.clear();saved.clear();undo=LLSD();
    sleeveAt=-1.f;outfitUntil=lightingUntil=assignAt=suggestAt=0.;tip=oldTip=Browse;inkAt=played=flipped=-1.f;
    field->setText(std::string());
}

void Dealer::press(S32 id)
{
    if(id<0 || id>=Total || zones[id].isEmpty() || owner!=gAgentID)return;
    if(id==Edge){assignAt=LLFrameTimer::getElapsedSeconds()+.52;return;}
    if(id==Trick){joker();return;}
    if(id==Quick){if(featured<S32(library.size()))launch(library[featured]);return;}
    if(!active())return;
    if(id==Exit){leave();playSignature("fold");return;}
    if(id<Exit)
    {
        selectPage(id,id==Sleeve?ace:id==Library?featured:0);
        playSignature("felt");return;
    }
    if(id==Faces)
    {
        h.mDark=!h.mDark;flipped=h.mClock;
        AurexaThemePalette::setWildCardDark(h.mDark);playSignature("flick");return;
    }
    if(id==Back)
    {
        h.mBack=(h.mBack+1)%3;
        gSavedSettings.setS32("AeloWildCardBack",h.mBack);playSignature("select",h.mBack);return;
    }
    if((id==Previous || id==Next) && available()>1)
    {
        selectPage(page,(index+available()+(id==Next?1:-1))%available());playSignature("flick");return;
    }
    if(id==Remove){removeEntry();return;}
    if(id==Clear)
    {
        if(page==Library && undo.isMap()){apply(undo);undo=LLSD();leave();h.hint("Previous look restored");}
        else if(page==Combine)choose({});
        return;
    }
    if(id>=Pick && id<Quick)
    {
        const S32 value=id-Pick;
        if(page==Combine)
        {
            Picks ids=chosen;
            if(contains(ids,value))ids.erase(std::find(ids.begin(),ids.end(),value));
            else if(ids.size()<handSize)ids.push_back(value);
            else return message("Five cards selected · remove one first");
            choose(std::move(ids));
        }
        else if(page==Hands && !index)
        {
            const S32 card=h.mOrder[value];
            h.moveCard(card,(value+1)%handSize);
            deal();
        }
        else if(page==Sleeve)selectPage(Sleeve,value);
        return;
    }
    if(id!=Primary && id!=Secondary)return;
    if(page==Combine)
    {
        if(id==Primary)saveEntry();
        else if(chosen.size()>=2)launch({scenes[recipe(chosen)],chosen,{}});
    }
    else if(page==Library)
    {
        if(library.empty()){selectPage(Combine);return;}
        if(id==Primary){featured=index;persist();launch(library[index]);}
        else {ace=Tools+1+index;persist();selectPage(Sleeve,ace);message("Saved to sleeve");playSignature("sleeve");}
    }
    else if(page==Hands)
    {
        if(index){if(id==Primary)useHand();else selectPage(Hands);}
        else if(id==Primary)saveEntry();
        else {leave();h.show(Deck);}
    }
    else if(page==Pockets)
    {
        if(index>=available()){leave();return;}
        if(h.mPocket->restoreCard(index))leave();
        else message("Window unavailable");
    }
    else if(page==Sleeve)
    {
        ace=index;persist();
        if(id==Primary){leave();h.hint(aceName(ace)+" · double-click the Ace at the left edge");playSignature("sleeve");}
        else useAce();
    }
}
S32 Dealer::target(S32 x,S32 y) const
{
    for(S32 i=0;i<Total;++i)if(!zones[i].isEmpty() && zones[i].pointInRect(x,y))return i;
    return none;
}
bool Dealer::key(KEY code,MASK mask,bool repeated)
{
    if(!active() || repeated || mask!=MASK_NONE || gFocusMgr.getTopCtrl() || LLModalDialog::activeCount())return false;
    if(code==KEY_ESCAPE){press(Exit);return true;}
    if(field->hasFocus() || !gFocusMgr.childHasKeyboardFocus(this))return false;
    if(code>='1' && code<='9'){press(Pick+code-'1');return true;}
    if(code==KEY_RIGHT || code==KEY_LEFT)
    {
        const S32 d=code==KEY_RIGHT?1:-1;
        press(available()>1?(d>0?S32(Next):S32(Previous)):(page+Pages+d)%Pages);
        return true;
    }
    return false;
}
bool Dealer::handleDoubleClick(S32 x,S32 y,MASK mask)
{
    if(!active() && target(x,y)==Edge)
    {
        assignAt=0.;
        if(!h.mMotion)useAce();
        else if(sleeveAt<0.f){sleeveAt=h.mClock;playSignature("felt");}
        return true;
    }
    if(active() && field->getVisible() && field->getRect().pointInRect(x,y))return LLPanel::handleDoubleClick(x,y,mask);
    return handles(x,y);
}
bool Dealer::handleScrollWheel(S32 x,S32 y,S32 clicks)
{
    if(!active() && target(x,y)==Quick && !library.empty())
    {
        const S32 count=S32(library.size());featured=(featured+count+(clicks>0?1:-1))%count;
        playSignature("flick");return true;
    }
    if(active()){press(clicks>0?Next:Previous);return true;}
    return false;
}
bool Dealer::handleMouseDown(S32 x,S32 y,MASK mask)
{
    if(!handles(x,y))return false;
    const S32 id=target(x,y);
    if(id!=none)AurexaAudio::reserveSignatureClick();
    if(id>=Pick && id<Quick && (page==Combine || page==Hands))
    {
        dragging=id;px=dragX=x;py=dragY=y;
        buttons[id]->setFocus(true);
        gFocusMgr.setMouseCapture(this);playSignature("felt");return true;
    }
    return LLPanel::handleMouseDown(x,y,mask) || active();
}
bool Dealer::handleHover(S32 x,S32 y,MASK mask)
{
    if(dragging!=none){px=x;py=y;return true;}
    if(!handles(x,y))return false;
    return LLPanel::handleHover(x,y,mask) || active();
}
bool Dealer::handleMouseUp(S32 x,S32 y,MASK mask)
{
    if(dragging==none)return LLPanel::handleMouseUp(x,y,mask) || active();
    const S32 from=dragging,to=target(x,y);
    cancel();
    if(!gFocusMgr.getAppHasFocus() || LLModalDialog::activeCount() || gFocusMgr.getTopCtrl())return true;
    if(from==to)press(from);
    else if(to>=Pick && to<Quick)
    {
        if(page==Combine)choose({from-Pick,to-Pick});
        else if(page==Hands && !index){h.moveCard(h.mOrder[from-Pick],to-Pick);deal();}
    }
    else if(page==Combine && y>rail && y<head && !contains(chosen,from-Pick))press(from);
    return true;
}
void Dealer::tick(bool fresh,bool covered,F32 elapsed)
{
    if(fresh || owner!=gAgentID){sleep();loadLibrary();}
    shown=!h.mFolded && !h.overlayOpen();
    const bool focus=gFocusMgr.getAppHasFocus() && !gFocusMgr.getTopCtrl() && !LLModalDialog::activeCount();
    if(!focus){cancel();assignAt=0.;sleeveAt=-1.f;}
    if(revealPending && (!h.mMotion || h.mClock-start>=.54f))
    {
        revealPending=false;
        if(focus && active())playSignature("reveal");
    }
    if(sleeveAt>=0.f)
    {
        if(h.overlayOpen() || h.mDrag!=none || h.mHoldDeck)sleeveAt=-1.f;
        else if(!h.mMotion || h.mClock-sleeveAt>=.32f)
        {
            sleeveAt=-1.f;
            useAce();
            return;
        }
    }
    if(assignAt>0. && h.mNow>=assignAt)
    {
        assignAt=0.;
        if(!active() && !h.overlayOpen() && !covered)enter(Sleeve);
    }
    if(confirm && h.mNow>=confirmUntil)confirm=false;
    if(!active() && focus)suggest();
    if(active() && index>=available())index=llmax(0,available()-1);
    arrange();
    hoverID=(!focus || (covered && !active()))?none:target(h.mX,h.mY);
    const F32 speed=h.mMotion?1.f-std::exp(-elapsed*19.f):1.f;
    for(S32 i=0;i<Total;++i)heat[i]+=((i==hoverID || buttons[i]->hasFocus()?1.f:0.f)-heat[i])*speed;
}
void Dealer::arrange()
{
    std::fill_n(zones,S32(Total),LLRect{});
    const S32 w=h.mWidth,y=h.mHeight,cx=w/2;
    const bool naming=(page==Combine && chosen.size()>=2) || (page==Hands && !index);
    if(!naming && field->hasFocus())field->setFocus(false);
    if(field->getVisible()!=naming)field->setVisible(naming);
    if(!active())
    {
        if(!h.overlayOpen() && y>=340)
        {
            zones[Edge]=centered(13,y/2,26,70);
            if(!h.mFolded)
            {
                // Keep both corners, the center hand selector, and the
                // pocket rack clear even when the outer cards lift.
                const bool wide=w>=1360;
                const S32 cw=wide?100:74;
                const S32 x=wide?h.mBox[Deck].mRight+58:70;
                const S32 cy=wide?74:h.mBox[Deck].mTop+51;
                if(wide || cy+46<y-87)
                {
                    zones[Trick]=centered(x,cy,cw,wide?119:90);
                    if(!library.empty() && (wide || x+cw*2+14<cx-135))
                        zones[Quick]=centered(x+cw+6,cy,cw,wide?119:90);
                    else if(!library.empty() && cy+138<y-87)zones[Quick]=centered(x,cy+94,cw,90);
                }
            }
        }
    }
    else
    {
        const bool compact=y<600 || w<820;
        const S32 titleY=y-(compact?35:57);
        head=y-(compact?94:132);
        const S32 tabs=llmax(47,llmin(128,(w-32)/Pages));
        for(S32 i=0;i<Pages;++i)zones[i]=centered(cx+(i-2)*tabs,head+18,tabs-2,35);
        zones[Exit]=centered(w-61,titleY,78,32);
        zones[Faces]=centered(w<750?72:w-157,titleY,96,32);
        rail=llmin((y-head/12)*35/100,llmin(300,w*21/100+47));
        rail=llmax(96,llmin(rail,head-150));
        mid=(head+rail)/2;
        face=llmax(35.f,llmin(218.f,llmin((head-rail-20)*.67f,w*.154f)));
        formW=llmax(130,llmin(268,w/4));
        form=cx+ll_round(w*.205f)+formW/2;
        form=llmin(w-27-formW/2,form);
        const S32 step=llmin(46,(head-rail-12)/4);
        const S32 bar=llmax(22,step-6),left=form-formW/4,right=form+formW/4;
        const S32 actions=mid-step;
        const S32 pair=formW/2-4;
        if(naming)
        {
            const auto rect=centered(form,mid+step/2,formW,bar);
            if(field->getRect()!=rect)field->setShape(rect);
        }
        const bool both=(page==Combine && naming) || (page==Library && available()) || page==Hands || page==Sleeve;
        if(page!=Combine || naming)zones[Primary]=centered(both?left:form,actions,both?pair:formW,bar);
        if(both)zones[Secondary]=centered(right,actions,pair,bar);
        if((page==Library && available()) || (page==Hands && index))
            zones[Remove]=centered(form,mid+step+(step/2),formW,bar);
        if(page==Hands && !index)zones[Back]=centered(form,mid+step+step/2,formW,bar);
        if(available()>1)
        {
            zones[Previous]=centered(cx-81,rail-22,46,32);
            zones[Next]=centered(cx+81,rail-22,46,32);
        }
        if(page==Combine || (page==Library && undo.isMap()))
            zones[Clear]=centered(w-(page==Library && w<490?45:84),rail-22,page==Library && w<490?65:116,31);
        const S32 count=page==Combine || page==Sleeve?S32(Tools):page==Hands && !index?handSize:0;
        if(count)
        {
            const S32 pitch=llmin(157,(w-38)/count);
            for(S32 i=0;i<count;++i)
            {
                const S32 x=cx+(2*i-count+1)*pitch/2;
                zones[Pick+i]=centered(x,(rail-28)/2,pitch-4,rail-49);
            }
        }
    }
    for(S32 i=0;i<Total;++i)
    {
        const bool visible=!zones[i].isEmpty();
        if(visible && zones[i]!=buttons[i]->getRect())buttons[i]->setShape(zones[i]);
        if(buttons[i]->getVisible()!=visible)buttons[i]->setVisible(visible);
    }
}

void Dealer::action(S32 id,const std::string& text,bool primary)
{
    LLRect r=zones[id];if(r.isEmpty())return;
    const bool focused=buttons[id]->hasFocus();
    const F32 t=heat[id];
    const bool down=gFocusMgr.getMouseCapture()==buttons[id];
    const auto ink=rgb(0x071c19);
    if(down && h.mMotion)r.translate(0,-2);
    plate(r,8.f,focused?cream:primary?gold:gold%(.45f+t*.50f));
    r.stretch(-1);
    plate(r,7.f,AurexaProfileDraw::mix(primary?rgb(0xe7bc6d):ink,primary?cream:rgb(0x245747),t));
    label(text,r.getCenterX(),r.getCenterY(),r.getWidth()-4,primary?ink:cream,.99f);
}
void Dealer::drawFelt()
{
    const S32 w=h.mWidth,y=h.mHeight,cx=w/2;
    const S32 titleY=zones[Exit].getCenterY();
    // Layered felt with a soft pool of light around the face-up cards.
    gl_rect_2d(getLocalRect(),rgb(0x031714));
    const LLColor4 edge=rgb(0x06241e),center=rgb(0x174c3d);
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.begin(LLRender::TRIANGLES);
    for(S32 i=0;i<36;++i)
    {
        gGL.color4fv(center.mV);gGL.vertex2f(w*.49f,F32(mid));
        gGL.color4fv(edge.mV);
        for(S32 j=i;j<=i+1;++j)
        {
            const F32 a=j*(2.f*F_PI/36.f);
            gGL.vertex2f(w*(.49f+std::cos(a)*.79f),mid+y*.94f*std::sin(a));
        }
    }
    gGL.end();
    gGL.color4f(1.f,1.f,1.f,1.f);
    for(S32 side:{-1,1})for(S32 end:{-1,1})
    {
        const S32 x=side>0?0:w,yy=end>0?0:y;
        for(S32 i:{10,14})
        {
            const S32 radius=32-i;
            const auto line=gold%(i==10?.64f:.29f);
            gl_line_2d(x+side*32,yy+end*i,cx,yy+end*i,line);
            gl_line_2d(x+side*i,yy+end*32,x+side*i,y/2,line);
            for(S32 k=0;k<10;++k)
            {
                const F32 a=F_PI*k/20.f,b=F_PI*(k+1)/20.f;
                gl_line_2d(x+side*(32-ll_round(radius*std::cos(a))),yy+end*(32-ll_round(radius*std::sin(a))),
                           x+side*(32-ll_round(radius*std::cos(b))),yy+end*(32-ll_round(radius*std::sin(b))),line);
            }
        }
        for(S32 i=0;i<8;++i)
            gl_line_2d(x+side*(16+4*i),yy+end*16,x+side*16,yy+end*(44-4*i),gold%.25f);
        label("✦",x+side*25,yy+end*25,17,gold);
    }
    for(S32 row:{head,rail})gl_line_2d(32,row,w-32,row,gold%.43f);
    if(w>=800)
    {
        drawCard(1,8,Card{69.f,F32(titleY),29.f,39.f,.18f});
        label("Wild Card",95,titleY,129,gold,1.34f,true,true);
    }
    label("Dealer’s Table",cx,titleY,llmax(64,llmin(w-252,w<750?300:w-454)),cream,
          w<600?1.15f:w<850?1.55f:2.02f,false,true);
    for(S32 i=0;i<Pages;++i)
    {
        const auto& r=zones[i];
        if(i==page || heat[i]>.03f)
        {
            const S32 len=ll_round(llmin(45,r.getWidth()/2-2)*(i==page?1.f:heat[i]));
            gl_line_2d(r.getCenterX()-len,head,r.getCenterX()+len,head,gold);
            label("✦",r.getCenterX(),head,16,gold,.86f);
        }
        label(pages[i],r.getCenterX(),r.getCenterY()+1,r.getWidth()-3,
              page==i?gold:cream%(.78f+.22f*heat[i]),w<600?.91f:1.13f);
    }
    action(Exit,"Close  ×");action(Faces,h.mDark?"Ivory faces":"Dark faces");
}
// kind 0 = tool, 1 = original illustration, 2 = patterned reverse.
void Dealer::drawCard(S32 kind,S32 value,Card c,F32 phase,F32 shine)
{
    const bool turning=h.mMotion && kind!=2 && flipped>=0.f && h.mClock-flipped<.42f;
    if(turning)
    {
        const F32 t=smooth((h.mClock-flipped)/.42f);
        c.w*=llmax(.02f,std::abs(std::cos(t*F_PI)));
        if(t<.5f){kind=2;value=h.mBack;}
    }
    if(c.w<1.f || c.h<1.f)return;
    Card shade=c;
    shade.y-=c.w*.047f+3.f;shade.x+=c.w*.055f*std::sin(c.angle*4.f);
    h.mArt.image(14,shade,shadow%.37f);
    if(kind==2)h.mArt.image(10+value,c);
    else if(kind==0 && value<handSize)h.mArt.image(value+(h.mDark?5:0),c);
    else
    {
        if(kind==0)suits.image(value-handSize+(h.mDark?10:0),c);
        else art.image(value+(h.mDark?10:0),c,LLColor4::white,phase);
    }
    if(h.mMotion && shine>0.f)h.mArt.glint(c,phase<1.f?phase:std::fmod(h.mClock*.47f+c.x*.0013f,1.7f),shine);
}

void Dealer::flourish(const Card& c,F32 t)
{
    // An engraved rose curve, traced behind the card as its corners unfold.
    const F32 r=c.w*.83f;
    const F32 clock=h.mMotion?h.mClock:0.f;
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.begin(LLRender::LINES);
    for(S32 k=0;k<420;++k)
    {
        for(S32 n=k;n<=k+1;++n)
        {
            const F32 a=n*(2.f*F_PI/420.f)+clock*.047f;
            const F32 b=a*21.f-clock*.42f;
            const F32 len=r*(.82f+.18f*std::cos(b))*smooth(t*2.4f);
            gGL.color4f(.97f,.78f,.42f,.16f+.08f*std::sin(b));
            gGL.vertex2f(c.x+len*std::cos(a),c.y+len*std::sin(a));
        }
    }
    gGL.end();gGL.color4f(1.f,1.f,1.f,1.f);
    for(S32 i=0;i<(rare?26:12);++i)
    {
        const F32 a=i*2.39996f+clock*.135f;
        const F32 d=r*(.83f+.18f*std::sin(i*2.f+clock)+.32f*std::sin(t*F_PI));
        const F32 k=(.56f+.44f*std::sin(a*2.f+clock*2.1f))*smooth(t*3.f);
        if(k>.13f)label("✦",ll_round(c.x+d*std::cos(a)),ll_round(c.y+d*std::sin(a)),23,
                       (i%3?gold:cream)%k,.62f+.6f*k);
    }
}
void Dealer::paintMix()
{
    const S32 n=S32(chosen.size());
    const F32 t=h.mMotion?unit((h.mClock-start)/.83f):1.f;
    const F32 turn=smooth((t-.36f)/.64f),stack=std::sin(F_PI*smooth(t/.70f));
    const F32 room=form-formW*.5f;
    const F32 size=llmin(face*.82f,room*.187f);
    const F32 left=room*.363f,spread=n<2?0.f:llmin(size*1.22f,room*.399f/(n-1));
    const F32 result=(form-formW*.5f)*.814f;
    const F32 reach=llmin(face,(form-formW*.5f-result)*1.69f);
    Card hero{result,F32(mid),reach,reach*4.f/3.f,h.mMotion?.024f*std::sin(h.mClock*1.25f):0.f};
    if(n>1)
    {
        flourish(hero,t);
        for(S32 j=0;j<3;++j)
        {
            const S32 x=ll_round(left+(n-1)*spread*.5f+size*.45f),y=mid+(j-1)*11,to=ll_round(result-reach*.45f);
            gl_line_2d(x,y,to,mid,gold%.35f);
            const F32 p=h.mMotion?std::fmod(h.mClock*.66f+j*.32f,1.f):j*.26f+.2f;
            label("✦",ll_round(x+p*(to-x)),ll_round(y+p*(mid-y)),18,cream,.85f);
        }
    }
    for(S32 i=0;i<n;++i)
    {
        const F32 u=i-(n-1)*.5f;
        const F32 x=left+spread*u;
        const F32 spin=i%2==0?1.f:-1.f;
        const F32 arc=stack*std::sin(F_PI*(t+i*.11f));
        Card c{x+(left-x)*stack*.86f+stack*spin*size*.11f,mid+arc*size*.14f*spin,
               size,size*4.f/3.f,-u*.088f+spin*arc*.32f,size*stack*.047f};
        drawCard(0,chosen[i],c,1.f,.19f);
    }
    if(n==2 && stack<.25f && spread-size>9.f)label("+",ll_round(left),mid,22,gold%(1.f-4.f*stack),1.56f);
    if(n>1)
    {
        const F32 fly=smooth(t*1.95f);
        hero.x=left+(result-left)*fly;hero.y+=std::sin(fly*F_PI)*reach*.13f;
        hero.w*=llmax(.025f,std::abs(std::cos(F_PI*turn)))*(.75f+.25f*fly);
        hero.angle+=(1.f-fly)*-.38f;
        hero.bend=reach*.067f*std::sin(turn*F_PI);
        drawCard(turn<.5f?2:1,turn<.5f?h.mBack:recipe(chosen),hero,1.f,.34f);
        if(h.mMotion && turn>.5f && turn<1.f)h.mArt.glint(hero,(turn-.5f)*2.f,.75f);
        const S32 step=llmin(46,(head-rail-12)/4);
        label("YOUR NEW CARD",form,mid+step*3/2,formW,gold,.91f);
        label(summary(chosen),form,mid-step/4,formW,cream,.94f);
        action(Primary,"Save card",true);action(Secondary,"Play now");
        if(head-rail>206)
        {
            const char* detail=contains(chosen,Graphics)?"Saves your current graphics look":
                contains(chosen,Light)?(contains(chosen,Camera)?"Saves your sky and lens":"Saves your sky"):
                contains(chosen,Camera)?"Saves your camera angle":"Opens your tools together";
            label(detail,form,mid-step*2,formW,cream%.83f,.87f);
        }
    }
    else
    {
        drawCard(2,h.mBack,hero);
        label(n?"Choose one more":"Pick two cards",form,mid,formW,cream,1.16f,false,true);
        if(!n)label("1  +  2",ll_round(left),mid,ll_round(size*2),gold,1.6f);
    }
    action(Clear,"Clear  ·  "+std::to_string(n)+" / 5");
}

void Dealer::paintPage()
{
    const S32 w=h.mWidth,cx=w/2,n=available();
    const F32 t=h.mMotion?smooth((h.mClock-start)/.42f):1.f;
    const F32 x=(form-formW*.5f)*.54f;
    const S32 step=llmin(46,(head-rail-12)/4);
    Card card{x,F32(mid),face,face*4.f/3.f,(t-1.f)*.26f};
    card.w*=llmax(.01f,std::abs(std::cos(F_PI*t)));
    std::string title,sub,main,other,desc;
    S32 illustration=9;
    if(page==Library)
    {
        if(!n)
        {
            title="Your deck is empty";sub="Pair two or more tools";main="Combine";illustration=6;
        }
        else
        {
            const auto& play=library[index];
            title=play.title;sub=summary(play.tools);main="Play";other="Set Ace";
            illustration=recipe(play.tools);
            desc=play.look.isMap()?"Your look is saved with this card":"Your tools will open together";
        }
        action(Clear,w<490?"Undo":"Undo look");
    }
    if(page==Hands)
    {
        if(!index)
        {
            title="Current hand";main="Save hand";other="Pin tools";
            action(Back,std::string("Back · ")+finishes[h.mBack]);
        }
        else
        {
            const auto& setup=saved[index-1];
            title=setup.title;sub=std::to_string(setup.pins.size())+" pinned tools";
            main="Use hand";other="New hand";
            desc=std::string(finishes[setup.back])+(setup.dark?" · Midnight":" · Ivory");
        }
    }
    if(page==Pockets)
    {
        title=n?h.mPocket->pocketName(index):"No pockets yet";
        main=n?"Restore":"Return to world";sub=n?"Restore the original window":"Drag a title bar onto your hand";
        illustration=6;
    }
    if(page==Sleeve)
    {
        title=aceName(index);sub=ace==index?"Currently in your sleeve":"Double-click the left Ace";
        illustration=8;main="Set Ace";other="Set + play";
        desc="Cycle to reach saved cards and Photo Studio";
    }
    if(page==Pockets && n)
    {
        const LLRect frame=centered(ll_round(x),mid,ll_round(face*2.2f),ll_round(face*1.31f));
        plate(frame,12.f,gold);auto inner=frame;inner.stretch(-3);plate(inner,10.f,rgb(0x091c1a));
        inner.stretch(-9);h.mPocket->paintPreview(index,inner);
    }
    else
    {
        flourish(card,t);
        for(S32 k=2;k>0;--k)
        {
            Card back=card;back.w=face;back.x-=k*face*.24f*t;back.angle+=k*.12f*t;
            drawCard(2,page==Hands && index?saved[index-1].back:h.mBack,back);
        }
        drawCard(t<.5f?2:1,t<.5f?h.mBack:illustration,card,1.f,.48f);
    }
    action(Primary,main,true);action(Secondary,other);
    action(Remove,confirm?"Delete again to confirm":"Delete");
    if(page!=Hands || index)
    {
        label(title,form,mid+step/2,formW,cream,1.37f,false,true);
        label(sub,form,mid-step/4,formW,gold,.97f);
    }
    if(n>1)
    {
        action(Previous,"‹");action(Next,"›");
        label(std::to_string(index+1)+"  /  "+std::to_string(n),cx,rail-22,105,cream);
    }
    if(page==Hands && index)
    {
        const auto& setup=saved[index-1];
        const F32 size=llmin((rail-70)*.68f,w*.15f);
        for(S32 k=0;k<handSize;++k)
            handCard(k,Card{cx+(k-2)*1.09f*size,(rail-34)*.5f,size,size*4.f/3.f,0.f},&setup);
    }
    else if(page==Pockets || page==Library)
    {
        if(n && page==Library)
        {
            const auto& ids=library[index].tools;
            const F32 size=llmin((rail-97)*.70f,w*.143f);
            if(size>14)for(S32 k=0;k<S32(ids.size());++k)
                drawCard(0,ids[k],Card{cx+(k-(S32(ids.size())-1)*.5f)*size*1.19f,(rail-12)*.5f,size,size*4.f/3.f,0.f});
        }
        else desc="Drag a supported window by its title bar onto your open hand. Click or flick the card up to restore it.";
        if(page==Library && !n)desc="Save your first combination on the Combine tab.";
        label(desc,cx,n && page==Library?30:rail/2-8,w-70,gold,.95f);
    }
    else if(page==Sleeve && head-rail>212)label(desc,form,mid-step*2,formW,cream%.8f,.86f);
}
std::string Dealer::handCaption(S32 slot) const
{
    if(!h.mHand)return names[h.mOrder[slot]];
    const auto* item=h.extra(h.mOrder[slot]);
    return item?std::string(item->title):"Add tool";
}
void Dealer::handCard(S32 slot,const Card& card,const Setup* savedHand)
{
    const auto& order=savedHand?savedHand->order:h.mOrder;
    const auto& pins=savedHand?savedHand->pins:h.mExtras;
    const S32 hand=savedHand?savedHand->hand:h.mHand;
    const bool dark=savedHand?savedHand->dark:h.mDark;
    if(!hand)
    {
        if(savedHand)h.mArt.image(order[slot]+(dark?5:0),card);
        else drawCard(0,order[slot],card,1.f,heat[Pick+slot]*.52f);
        return;
    }
    const S32 pos=(hand-1)*handSize+slot;
    h.paintTool(card,pos<S32(pins.size())?pins[pos]:nullptr,slot,dark,savedHand?0.f:heat[Pick+slot]);
}
void Dealer::paintRail()
{
    if(zones[Pick].isEmpty())return;
    const S32 w=h.mWidth;
    if(w>596)
    {
        label(page==Hands?"Reorder hand":"Tool cards",42,rail-22,158,cream,1.32f,true,true);
        if(page==Combine)label("Tap to add or remove. Drag two cards together to start a pair.",w/2,rail-22,w-402,cream%.83f);
        else if(w>880)label(page==Sleeve?"Choose an Ace":"Drag to move",w-122,rail-22,178,cream%.87f);
    }
    const bool draggingCard=dragging!=none && std::abs(px-dragX)+std::abs(py-dragY)>4;
    for(S32 id=Pick;id<Quick;++id)
    {
        const LLRect& r=zones[id];if(r.isEmpty())continue;
        const S32 slot=id-Pick,cardID=page==Hands?h.mOrder[slot]:slot;
        const bool selected=page==Combine?contains(chosen,slot):page==Sleeve && index==slot;
        const F32 hot=heat[id];
        const F32 amount=h.mMotion?smooth((h.mClock-start-.022f*slot+.22f)/.35f):1.f;
        const bool tall=r.getHeight()>103;
        const F32 size=llmax(13.f,llmin((r.getHeight()-(tall?28:10))*.745f,r.getWidth()*.89f));
        const F32 cx=F32(r.getCenterX()),cy=F32(r.getCenterY())+(tall?6.f:0.f)+(selected?3.f:0.f);
        Card c{cx,cy-(1.f-amount)*size*.22f+(h.mMotion?hot*4.f:0.f),size,size*4.f/3.f,0.f};
        if(h.mMotion)
        {
            c.angle=hot*llclamp((h.mX-cx)/size,-.5f,.5f)*.12f+(1.f-amount)*.12f;
            c.bend=size*hot*.032f;
        }
        if(selected || hot>.02f || (draggingCard && hoverID==id))
        {
            Card halo=c;halo.w+=6.f;halo.h+=6.f;
            h.mArt.image(14,halo,gold%(selected?1.f:hot*.85f));
        }
        if(page==Hands)handCard(slot,c);else drawCard(0,cardID,c,1.f,hot*.52f);
        if(tall)label(page==Hands?handCaption(slot):std::string(names[cardID]),r.getCenterX(),r.mBottom+6,r.getWidth()-2,selected?gold:cream,.94f);
        if(selected)
        {
            const S32 x=ll_round(c.x+c.w*.39f),y=ll_round(c.y+c.h*.41f);
            plate(centered(x,y,21,21),10.f,gold);plate(centered(x,y,19,19),9.f,garnet);
            label("✓",x,y,18,cream,.91f);
        }
    }
    if(draggingCard)
    {
        const F32 size=face*.64f;
        const S32 slot=dragging-Pick;
        const Card c{F32(px),F32(py),size,size*4.f/3.f,h.mMotion?llclamp((dragX-px)*.001f,-.21f,.21f):0.f};
        if(page==Hands)handCard(slot,c);else drawCard(0,slot,c,1.f,.5f);
    }
}

void Dealer::paintQuick()
{
    if(!zones[Edge].isEmpty())
    {
        const auto& edge=zones[Edge];
        const F32 slide=h.mMotion?heat[Edge]:0.f;
        if(sleeveAt>=0.f)
        {
            const F32 p=unit((h.mClock-sleeveAt)/.32f),rise=std::sin(F_PI*p);
            const F32 x=8.f+llmin(158.f,h.mWidth*.36f)*smooth(p*1.6f);
            Card aceCard{x,edge.getCenterY()+rise*47.f,46.f+rise*56.f,63.f+rise*74.f,-.25f+p*.45f,9.f*rise};
            aceCard.w*=llmax(.02f,std::abs(std::cos(p*F_PI)));
            if(p<.5f)drawCard(1,8,aceCard);
            else if(ace<Tools)drawCard(0,ace,aceCard);
            else drawCard(1,ace==Tools?1:recipe(library[ace-Tools-1].tools),aceCard);
            h.mArt.glint(aceCard,p,.78f);
            label(aceName(ace),ll_round(x),edge.getCenterY()-49,147,gold);
        }
        else drawCard(1,8,Card{2.f+slide*10.f,F32(edge.getCenterY()),46.f,63.f,-.055f},1.f,.38f);
        if(sleeveAt<0.f && (hoverID==Edge || buttons[Edge]->hasFocus()))
        {
            plate(centered(132,edge.getCenterY(),195,31),7.f,shadow%.93f);
            label("Ace · "+aceName(ace),132,edge.getCenterY(),180,gold);
        }
    }
    for(S32 id:{S32(Quick),S32(Trick)})
    {
        const LLRect& r=zones[id];if(r.isEmpty())continue;
        const S32 x=r.getCenterX(),y=r.getCenterY()+10;
        const F32 size=(r.getHeight()-21.f)*.75f;
        const F32 hot=h.mMotion?heat[id]:0.f;
        const F32 shine=h.mMotion?.23f+hot*.36f:0.f;
        Card c{F32(x),y+hot*5.f,size,size*4.f/3.f,(id==Trick?.062f:-.04f)+hot*.05f,hot*size*.04f};
        std::string caption;
        if(id==Trick)
        {
            const F32 t=h.mMotion && inkAt>=0.f?smooth((h.mClock-inkAt)/.62f):1.f;
            if(t<1.f)suits.image(4+oldTip+(h.mDark?10:0),c);
            suits.image(4+tip+(h.mDark?10:0),c,LLColor4::white,t);
            if(h.mMotion)art.glint(c,t<1.f?t:std::fmod(h.mClock*.5f,2.4f),shine);
            caption=suggestions[t<.5f?oldTip:tip];
            if(tip!=Browse)
            {
                constexpr Icon icons[]={Icon::Sparkles,Icon::Chat,Icon::Shop,Icon::Outfit,Icon::Photo,Icon::Settings};
                const S32 dx=x+ll_round(size*.37f),dy=y+ll_round(size*.48f);
                plate(centered(dx,dy,24,24),12.f,gold);plate(centered(dx,dy,22,22),11.f,garnet);
                AeloRPDraw::icon(icons[tip],centered(dx,dy,15,15),cream,1.35f);
            }
        }
        else if(featured<S32(library.size()))
        {
            const auto& play=library[featured];
            drawCard(1,recipe(play.tools),c,1.f,shine);
            caption=play.title;
        }
        const S32 width=r.getWidth()-1,cy=r.mBottom+10;
        plate(centered(x,cy,width,21),7.f,shadow%.90f);
        label(caption,x,cy,width-5,hot>.25f?gold:cream,.91f);
    }
    if(h.mHoldDeck)
    {
        const auto& r=h.mBox[Deck];
        const S32 y=r.mTop+8;
        plate(centered(r.getCenterX(),y,r.getWidth(),5),2.f,shadow%.8f);
        const S32 n=ll_round(r.getWidth()*unit(F32(h.mNow-h.mDeckDown)/.48f));
        plate(centered(r.mLeft+n/2,y,n,4),2.f,gold);
    }
    if(h.mMotion && played>=0.f && h.mClock-played<.54f)
    {
        const F32 p=smooth((h.mClock-played)/.54f);
        for(S32 i=0;i<9;++i)
            label("✦",ll_round(h.mWidth*.5f+(i-4)*p*37.f),ll_round(h.mSize*(1.3f+p*(1.4f-.045f*(i-4)*(i-4)))),
                  23,gold%(1.f-p),1.25f);
    }
}
void Dealer::draw()
{
    if(!h.getVisible() || owner!=gAgentID || h.mWidth<=0 || h.mHeight<=0)return;
    art.bind();suits.bind();
    if(active())
    {
        h.mArt.bind();
        drawFelt();
        if(page==Combine)paintMix();else paintPage();
        paintRail();
        if(h.mNow<noticeUntil)
        {
            const S32 width=llmin(364,h.mWidth-40);
            plate(centered(h.mWidth/2,head-23,width,35),14.f,shadow%.96f);
            label(notice,h.mWidth/2,head-23,width-10,gold);
        }
    }
    else paintQuick();
    LLPanel::draw();
}
