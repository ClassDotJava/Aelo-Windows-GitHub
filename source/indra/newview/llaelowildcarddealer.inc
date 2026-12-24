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
    const char* tips[]={"Combine","My deck","Hands","Pockets","Sleeve","Return to world","Clear choices",
        "Garnet backs","Emerald backs","Onyx backs","Midnight backs","Flip card faces","Keep my look with the card",
        "Previous","Next","Save","Play","Surprise me","Joker · click to play his trick"};
    static_assert(sizeof(tips)/sizeof(tips[0])==Pick);
    for(S32 i=0;i<Total;++i)
    {
        const std::string name=i<Pick?tips[i]:i<Slot?names[i-Pick]:i<Ace?"Card "+std::to_string(i-Slot+1):
            i==Ace?"Make this your ace":i==Remove?"Delete":i==Quick?"Play saved card · scroll to change · right-click for your deck":
            i==Hare?"Double-click the hare to play your ace · right-click to change it":"The hare has an idea";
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
        setup.back=llclamp(src["back"].asInteger(),0,Backs-1);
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
    if(contains(ids,Outfits) && !AurexaRLV::blocked("showinv"))
    {
        const auto outfit=LLAppearanceMgr::instance().getBaseOutfitUUID();
        if(AeloSidekickCollection::Detail::savedFolder(outfit))look["outfit"]=outfit;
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
    if(look["outfit"].isUUID() && !AurexaRLV::blocked("showinv"))
    {
        // Your clothes only change after you say yes.
        const auto outfit=look["outfit"].asUUID();
        const auto* folder=AeloSidekickCollection::Detail::savedFolder(outfit);
        if(folder && outfit!=LLAppearanceMgr::instance().getBaseOutfitUUID())
            AeloSidekickCollection::wear({outfit,folder->getName()});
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
    const bool table=active();
    const LLVector2 from_(table?bx+heroX*bs:h.mHareAt.mV[VX]+100.f*h.mK,table?by:150.f*h.mK);
    leave();
    h.close(0);h.close(1);
    playSignature("reveal");
    // He throws it up, and everyone on it jumps out.
    h.pose(3,.8f);
    for(S32 j=0;j<S32(play.tools.size());++j)
        h.after(.10f+j*.12f,[this,id=play.tools[j],from_,j]{h.mAir.burst(id,from_.mV[VX]+(j%2?46.f:-46.f)*h.mK,from_.mV[VY]+60.f*h.mK,h.mK,true);});
    h.after(.34f,[id=play.tools.front()]{playSignature("select",id);});
    const bool restore=play.look.isMap();
    if(style==1)
    {
        // Let Studio capture its own rollback state before changing sky/lens.
        auto* photo=LLFloaterReg::showInstance("aelo_photo_studio",LLSD("lighting"),true);
        if(photo && photo->isShown() && AeloFlycam::active())apply(play.look);
        else h.hint("Photo Studio unavailable");
        return;
    }
    constexpr const char* windows[]={"aelo_inventory_flow","aelo_outfits","camera","im_container","places",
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
    if(page==Hands)return S32(saved.size());
    if(page==Sleeve)return Tools+1+S32(library.size());
    return 0;
}
std::string Dealer::aceName(S32 value) const
{
    if(value>=0 && value<Tools)return names[value];
    if(value>Tools && value<=Tools+S32(library.size()))return library[value-Tools-1].title;
    return "Photo Studio";
}
Dealer::Picks Dealer::aceTools(S32 value) const
{
    if(value>=0 && value<Tools)return {value};
    if(value>Tools && value<=Tools+S32(library.size()))return library[value-Tools-1].tools;
    return {Camera,Light};
}
void Dealer::useAce()
{
    playSignature("sleeve");
    if(ace<Tools)launch({names[ace],{ace},{}});
    else if(ace==Tools)launch({"Photo Studio",{Camera,Light},{}});
    else if(ace<=Tools+S32(library.size()))launch(library[ace-Tools-1]);
}
// Whether a card with these tools has anything of yours to remember.
bool Dealer::remembers(const Picks& ids)
{
    return contains(ids,Camera) || contains(ids,Light) || contains(ids,Graphics) || contains(ids,Outfits);
}
void Dealer::saveEntry()
{
    if(owner!=gAgentID || owner.isNull())return;
    const auto title=clean(field->getText());
    if(title.empty()){field->setFocus(true);return message("Give it a name first");}
    if(page==Combine && chosen.size()>=2)
    {
        if(S32(library.size())>=maxPlays)return message("Deck full · remove a saved card first");
        library.push_back({title,chosen,keep?capture(chosen):LLSD()});
        featured=S32(library.size())-1;
        // Sealed with wax, and off it flies to its place beside the hare.
        flying=library.back();flyAt=h.mClock;landed=!h.mMotion;
        h.mAir.puff(Petal,bx+heroX*bs,by,12,bs,[](Flying& f,S32){f.vx=Air::any(-130,130);f.tint=ruby;});
        draftName.clear();chosen.clear();revealPending=false;join.put(0.f);
        persist();selectPage(Combine);
        message("Saved to My deck");
        playSignature("ink");
        return;
    }
    if(page==Hands)
    {
        if(S32(saved.size())>=maxHands)return message("Remove a saved hand first");
        saved.push_back({title,h.mOrder,h.mExtras,h.mBack,h.mHand,h.mDark});
        persist();selectPage(Hands,S32(saved.size())-1);
        message("Hand saved with its tools, order and card back");
        playSignature("ink");
    }
}
void Dealer::removeEntry(S32 item)
{
    if(item<0 || item>=available() || (page!=Library && page!=Hands))return;
    if(sure!=item || h.mNow>=confirmUntil)
    {
        sure=item;confirmUntil=h.mNow+3.;playSignature("off");
        return message("Click × again to delete it");
    }
    if(page==Library)
    {
        library.erase(library.begin()+item);
        if(ace==Tools+item+1)ace=Camera;
        else if(ace>Tools+item+1)--ace;
        if(featured>item)--featured;
        featured=llclamp(featured,0,llmax(0,S32(library.size())-1));
    }
    else saved.erase(saved.begin()+item);
    persist();selectPage(page,from);playSignature("fold");
}
void Dealer::useHand(S32 item)
{
    if(item<0 || item>=S32(saved.size()))return;
    const Setup setup=saved[item];
    const bool same=h.mHand==setup.hand && !h.mFolded;
    h.mOrder=setup.order;h.mExtras=setup.pins;
    h.mBack=setup.back;h.mDark=setup.dark;
    gSavedSettings.setS32("AeloWildCardBack",h.mBack);
    leave();
    h.saveHand();h.saveExtras();h.selectHand(setup.hand);
    if(same)h.redeal(true);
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
    if(visible("camera") || visible("aelo_photo_studio") || h.open(Camera))lightingUntil=h.mNow+15.;
    S32 next=Browse;
    if(h.mUnread>0)next=Mail;
    else if(visible("aurexa_shop") && !AurexaRLV::blocked("showinv"))next=Purchases;
    else if(h.mNow<lightingUntil && !AurexaRLV::blocked("setenv"))next=Lighting;
    else if((h.mNow<outfitUntil || visible("aelo_outfits") || h.open(Outfits)) && AeloSidekickCollection::Detail::savedFolder(previousOutfit))next=Rewear;
    else if(gObjectList.getAvatarCount()>=25)next=Crowd;
    if(next==tip)return;
    tip=next;inkAt=h.mClock;
    buttons[Trick]->setToolTip(std::string("The hare has an idea · ")+tricks[tip]);
    // He writes it on a card and holds it up.
    if(!active() && shown && tip!=Browse && h.mMotion && h.mNow>h.mHintUntil){playSignature("ink");h.pose(6,1.4f);}
}
void Dealer::joker(S32 which)
{
    if(which==Mail){leave();h.activate(Inbox);return;}
    if(which==Purchases && !AurexaRLV::blocked("showinv") && gInventory.isInventoryUsable())
    {
        const auto inbox=gInventory.findCategoryUUIDForType(LLFolderType::FT_INBOX);
        if(inbox.notNull()){leave();return h.openFloater("aelo_inventory_flow",LLSD().with("folder",inbox));}
    }
    if(which==Rewear)
    {
        if(auto* folder=AeloSidekickCollection::Detail::savedFolder(previousOutfit))
            if(AeloSidekickCollection::wear({previousOutfit,folder->getName()})){leave();return;}
        return message("Previous outfit unavailable");
    }
    if(which==Lighting)
    {
        if(AurexaRLV::blocked("setenv"))return message("Lighting unavailable");
        // Prefer the resident's top card, then the last sky they saved.
        const auto hasSky=[](const Play& play){return contains(play.tools,Light) && play.look["sky"].isMap();};
        const Play* favorite=featured<S32(library.size()) && hasSky(library[featured])?&library[featured]:nullptr;
        if(!favorite)for(auto i=library.crbegin();i!=library.crend();++i)if(hasSky(*i)){favorite=&*i;break;}
        if(favorite)
        {
            undo=capture({Light});apply(LLSD().with("sky",favorite->look["sky"]));
            const auto title=favorite->title;
            leave();
            return message(title+" · light applied");
        }
        leave();
        return h.openFloater("aurexa_environment");
    }
    if(which==Crowd){leave();return h.openFloater("aelo_flow");}
    if(active())selectPage(Combine);else enter();
}
// The joker's card spins, and stops at a trick that can be played right now.
void Dealer::surprise()
{
    Picks all{Browse,Mail,Crowd};
    if(!AurexaRLV::blocked("showinv") && gInventory.isInventoryUsable())all.push_back(Purchases);
    if(!AurexaRLV::blocked("setenv"))all.push_back(Lighting);
    if(AeloSidekickCollection::Detail::savedFolder(previousOutfit))all.push_back(Rewear);
    all.erase(std::remove(all.begin(),all.end(),trick),all.end());
    trick=all[ll_rand(S32(all.size()))];
    fool.v+=14.f;spinAt=h.mClock;spun=!h.mMotion;
    h.pose(5,1.8f);h.mHare.lean.v+=170.f;
    playSignature("reveal");
}
void Dealer::message(const std::string& s)
{
    if(!active()){h.hint(s);return;}
    notice=s;noticeUntil=h.mNow+2.6;
}
void Dealer::choose(Picks ids)
{
    if(chosen.size()>=2 && field->getText()!=scenes[recipe(chosen)])draftName=clean(field->getText());
    const S32 before=S32(chosen.size());
    chosen=std::move(ids);
    const S32 count=S32(chosen.size());
    if(chosen.empty())draftName.clear();
    field->setText(!draftName.empty()?draftName:count>=2?std::string(scenes[recipe(chosen)]):std::string());
    join.to=count>1?1.f:0.f;
    revealPending=false;
    if(count<2){join.put(0.f);playSignature(count>before?"flick":"fold");}
    else
    {
        playSignature("meld");
        // The first two slide into each other before the new card turns over.
        if(before<2 && h.mMotion){revealPending=true;start=h.mClock;}
        else reveal(false);
    }
    arrange();
}
void Dealer::reveal(bool first)
{
    revealPending=false;
    if(!h.mMotion)return;
    rare=ll_rand(12)==0;
    const F32 x=bx+heroX*bs,y=by;
    bump.v+=9.f;flip.x=first?F_PI:0.f;flip.to=0.f;
    h.flash(x,y,.45f);
    h.mAir.sparks(x,y,rare?70:26,bs,60,rare?380.f:260.f);
    for(S32 j=0;j<2 && j<S32(chosen.size());++j)
    {
        const S32 id=chosen[j];
        h.after(.10f+j*.12f,[this,id,x,y,j]{h.mAir.burst(id,x,y+(j?-52.f:48.f)*bs,bs,rare);});
    }
    h.pose(rare?5:6,1.2f);
    if(rare)playSignature("laugh");
}
void Dealer::selectPage(S32 next,S32 position)
{
    if(page==Combine && chosen.size()>=2 && field->getText()!=scenes[recipe(chosen)])
        draftName=clean(field->getText());
    cancel();
    page=seen=next;
    const S32 sheet=perSheet();
    from=next==Library || next==Hands?llclamp(position,0,llmax(0,available()-1))/sheet*sheet:0;
    sure=none;chip=none;
    if(next==Hands)field->setText("Hand "+std::to_string(saved.size()+1));
    if(next==Combine)field->setText(!draftName.empty()?draftName:chosen.size()>=2?std::string(scenes[recipe(chosen)]):std::string());
    if(next==Sleeve)trick=tip;
    for(S32 i=0;i<Tools;++i)buttons[Pick+i]->setToolTip(next==Hands && i<handSize?"Drag to change the order · click to move it on":std::string(names[i]));
    arrange();
}
void Dealer::enter(S32 next,S32 first,S32 second)
{
    if(owner.isNull() || owner!=gAgentID)return;
    h.cancelDrag();h.stopVoice();h.close(0);h.close(1);h.mHover=none;
    setMouseOpaque(true);
    draftName.clear();chosen.clear();revealPending=false;join.put(0.f);
    selectPage(next,next==Library?featured:0);
    h.layout(0.f);
    LLUI::getInstance()->addPopup(this);
    buttons[next]->setFocus(true);
    h.pose(5,.9f);
    if(first!=none && second!=none && first!=second)choose({first,second});
    else playSignature("felt");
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
    loose.clear();
    arrange();h.layout(0.f);
}
void Dealer::sleep()
{
    leave();cancel();owner.setNull();previousOutfit.setNull();currentOutfit.setNull();
    draftName.clear();library.clear();chosen.clear();saved.clear();undo=LLSD();
    outfitUntil=lightingUntil=suggestAt=noticeUntil=0.;tip=trick=Browse;
    inkAt=flyAt=spinAt=-9.f;landed=spun=true;open.put(0.f);rise.put(0.f);
    field->setText(std::string());
}

void Dealer::press(S32 id)
{
    if(id<0 || id>=Total || zones[id].isEmpty() || owner!=gAgentID)return;
    if(id==Hare)
    {
        // Poke him and he laughs, or puts a finger to his lips.
        h.mLaugh=!h.mLaugh;
        h.pose(h.mLaugh?5:6,1.6f);h.mHare.hop();h.mHare.lean.v+=h.mLaugh?170.f:-90.f;
        playSignature(h.mLaugh?"laugh":"hush");
        return;
    }
    if(id==Trick){joker(tip);return;}
    if(id==Quick){if(featured<S32(library.size())){quick.v+=6.f;launch(library[featured]);}return;}
    if(!active())return;
    if(id==Exit){leave();playSignature("close");h.pose(6,.9f);return;}
    if(id<Exit)
    {
        if(id==page)return;
        selectPage(id,id==Library?featured:0);
        h.pose(id==Sleeve?6:1,.8f);
        playSignature("felt");return;
    }
    if(id==Clear)
    {
        if(page==Library && undo.isMap()){apply(undo);undo=LLSD();leave();h.hint("Previous look restored");playSignature("flick");}
        else if(page==Combine && !chosen.empty())choose({});
        return;
    }
    if(id>=Back && id<Back+Backs)
    {
        h.mBack=id-Back;h.mPack.v+=6.f;
        gSavedSettings.setS32("AeloWildCardBack",h.mBack);playSignature("flick");return;
    }
    if(id==Faces)
    {
        h.mDark=!h.mDark;h.turnFaces();
        AurexaThemePalette::setWildCardDark(h.mDark);playSignature("flick");return;
    }
    if(id==Look){keep=!keep;playSignature(keep?"on":"off");return;}
    if(id==Previous || id==Next)
    {
        const S32 way=id==Next?1:-1,count=available();
        if(page==Sleeve){ace=(ace+count+way)%count;quick.v+=5.f;persist();playSignature("flick");}
        else if(count>perSheet())
        {
            const S32 sheets=(count+perSheet()-1)/perSheet();
            selectPage(page,(from/perSheet()+sheets+way)%sheets*perSheet());playSignature("flick");
        }
        return;
    }
    if(id==Ace)
    {
        if(page!=Library || chip==none || from+chip>=S32(library.size()))return;
        ace=Tools+1+from+chip;persist();
        message("Your ace · double-click the hare to play it");playSignature("sleeve");
        return;
    }
    if(id==Remove){if(chip!=none)removeEntry(from+chip);return;}
    if(id==Joker){joker(trick);return;}
    if(id==Surprise){surprise();return;}
    if(id>=Pick && id<Slot)
    {
        const S32 value=id-Pick;
        if(page==Combine)
        {
            Picks ids=chosen;
            if(contains(ids,value))ids.erase(std::find(ids.begin(),ids.end(),value));
            else if(ids.size()<handSize)ids.push_back(value);
            else {playSignature("off");return message("Five animals fit on one card · take one off first");}
            choose(std::move(ids));
        }
        else if(page==Hands && value<handSize)h.moveCard(h.mOrder[value],(value+1)%handSize);
        return;
    }
    if(id>=Slot && id<Slot+slots)
    {
        const S32 item=id-Slot;
        if(page==Library && from+item<S32(library.size())){featured=from+item;persist();launch(library[featured]);}
        else if(page==Hands)useHand(from+item);
        else if(page==Pockets)
        {
            if(item<windowsShown)
            {
                if(item<S32(loose.size()) && !h.mPocket->tuck(loose[item].window))
                    message(h.mPocket->pocketCount()>=perPage?"Both pockets are full · take one out first":"This window cannot go in a pocket");
            }
            else if(!h.mPocket->restoreCard(item-windowsShown))message("Window unavailable");
        }
        return;
    }
    if(id!=Primary && id!=Secondary)return;
    if(page==Combine)
    {
        if(id==Primary)saveEntry();
        else if(chosen.size()>=2)launch({scenes[recipe(chosen)],chosen,{}});
    }
    else if(page==Library && library.empty()){selectPage(Combine);playSignature("felt");}
    else if(page==Hands)
    {
        if(id==Primary)saveEntry();
        else {leave();h.show(Deck);}
    }
    else if(page==Sleeve)useAce();
}
S32 Dealer::target(S32 x,S32 y) const
{
    for(S32 i=Total-1;i>=0;--i)if(!zones[i].isEmpty() && zones[i].pointInRect(x,y))return i;
    return none;
}
bool Dealer::key(KEY code,MASK mask,bool repeated)
{
    if(!active() || repeated || mask!=MASK_NONE || gFocusMgr.getTopCtrl() || LLModalDialog::activeCount())return false;
    if(code==KEY_ESCAPE){press(Exit);return true;}
    if(field->hasFocus() || !gFocusMgr.childHasKeyboardFocus(this))return false;
    if(code>='1' && code<='9'){press((page==Combine?S32(Pick):S32(Slot))+code-'1');return true;}
    if(code==KEY_RIGHT || code==KEY_LEFT)
    {
        const S32 d=code==KEY_RIGHT?1:-1;
        const bool turn=!zones[Next].isEmpty();
        press(turn?(d>0?S32(Next):S32(Previous)):(page+Pages+d)%Pages);
        return true;
    }
    return false;
}
bool Dealer::handleDoubleClick(S32 x,S32 y,MASK mask)
{
    if(!active() && target(x,y)==Hare){useAce();return true;}
    if(active() && field->getVisible() && field->getRect().pointInRect(x,y))return LLPanel::handleDoubleClick(x,y,mask);
    return handles(x,y);
}
bool Dealer::handleRightMouseDown(S32 x,S32 y,MASK mask)
{
    if(active())
    {
        if(field->getVisible() && field->getRect().pointInRect(x,y))LLPanel::handleRightMouseDown(x,y,mask);
        return true;
    }
    const S32 id=target(x,y);
    if(id==Hare)enter(Sleeve);
    else if(id==Quick)enter(Library);
    return id!=none;
}
bool Dealer::handleScrollWheel(S32 x,S32 y,S32 clicks)
{
    if(!active() && target(x,y)==Quick && !library.empty())
    {
        const S32 count=S32(library.size());featured=(featured+count+(clicks>0?1:-1))%count;
        turned=1.f;persist();playSignature("flick");return true;
    }
    if(active()){press(clicks>0?Next:Previous);return true;}
    return false;
}
bool Dealer::handleMouseDown(S32 x,S32 y,MASK mask)
{
    if(!handles(x,y))return false;
    const S32 id=target(x,y);
    if(id!=none)AurexaAudio::reserveSignatureClick();
    if(id>=Pick && id<Slot && (page==Combine || page==Hands))
    {
        dragging=id;px=dragX=x;py=dragY=y;
        buttons[id]->setFocus(true);
        gFocusMgr.setMouseCapture(this);return true;
    }
    // Anywhere off the table is the way back.
    if(active() && id==none && !zone(0.f,0.f,848.f,428.f).pointInRect(x,y)){AurexaAudio::reserveSignatureClick();press(Exit);return true;}
    return LLPanel::handleMouseDown(x,y,mask) || active();
}
bool Dealer::handleHover(S32 x,S32 y,MASK mask)
{
    if(dragging!=none){px=x;py=y;return true;}
    if(!handles(x,y))return false;
    if(target(x,y)!=none)gViewerWindow->setCursor(UI_CURSOR_HAND);
    return LLPanel::handleHover(x,y,mask) || active();
}
bool Dealer::handleMouseUp(S32 x,S32 y,MASK mask)
{
    if(dragging==none)return LLPanel::handleMouseUp(x,y,mask) || active();
    const S32 picked=dragging,to=target(x,y);
    cancel();
    if(!gFocusMgr.getAppHasFocus() || LLModalDialog::activeCount() || gFocusMgr.getTopCtrl())return true;
    if(picked==to)press(picked);
    else if(to>=Pick && to<Slot)
    {
        if(page==Combine)choose({picked-Pick,to-Pick});
        else if(page==Hands){h.moveCard(h.mOrder[picked-Pick],to-Pick);playSignature("flick");}
    }
    else if(page==Combine && zone(heroX,0.f,250.f,300.f).pointInRect(x,y) && !contains(chosen,picked-Pick))press(picked);
    return true;
}
void Dealer::tick(bool fresh,bool covered,F32 elapsed)
{
    if(fresh || owner!=gAgentID){sleep();loadLibrary();}
    shown=!h.mFolded && !h.overlayOpen();
    const bool focus=gFocusMgr.getAppHasFocus() && !gFocusMgr.getTopCtrl() && !LLModalDialog::activeCount();
    if(!focus)cancel();
    open.to=active()?1.f:0.f;rise.to=h.mFolded || h.mRise.x<.5f?0.f:1.f;
    for(auto* s:{&open,&join,&bump,&flip,&fool,&quick,&rise})s->go(elapsed,h.mMotion);
    turned=h.mMotion?llmax(0.f,turned-elapsed*4.f):0.f;
    if(revealPending && (!h.mMotion || h.mClock-start>=.20f))
    {
        if(focus && active())reveal(true);else revealPending=false;
    }
    if(!landed && (!h.mMotion || h.mClock-flyAt>=.45f)){landed=true;quick.v+=8.f;if(focus)playSignature("flick");}
    if(!spun && (!h.mMotion || h.mClock-spinAt>=.46f)){spun=true;h.mAir.sparks(bx+101.f*bs,by+8.f*bs,30,bs,80,280);}
    if(sure!=none && h.mNow>=confirmUntil)sure=none;
    if(!active() && focus)suggest();
    if(active() && (page==Library || page==Hands) && from>=llmax(1,available()))from=0;
    if(page==Pockets)loose=h.mPocket->loose(windowsShown);
    arrange();
    const S32 last=hoverID;
    hoverID=(!focus || (covered && !active()))?none:target(h.mX,h.mY);
    if(hoverID==Hare && last!=Hare)h.pose(1,.6f);
    const F32 speed=h.mMotion?1.f-std::exp(-elapsed*19.f):1.f;
    for(S32 i=0;i<Total;++i)heat[i]+=((i==hoverID || buttons[i]->hasFocus()?1.f:0.f)-heat[i])*speed;
}

Spot Dealer::board() const
{
    const F32 q=llmax(0.f,open.x);
    return {bx,by-(1.f-q)*170.f*bs,0.f,bs*mixed(.8f,1.f,q),bs*mixed(.12f,1.f,q)};
}
LLRect Dealer::zone(F32 x,F32 y,F32 w,F32 tall) const
{
    return centered(ll_round(bx+x*bs),ll_round(by+y*bs),ll_round(w*bs),ll_round(tall*bs));
}
LLVector2 Dealer::pickAt(S32 i) const
{
    return seen==Hands?LLVector2(-200.f+66.f*i,86.f):LLVector2(-196.f+70.f*(i%3),81.f-96.f*(i/3));
}
LLVector2 Dealer::slotAt(S32 i) const
{
    if(seen==Library)
    {
        const bool two=S32(library.size())-from>5;
        return LLVector2(-177.f+112.f*(i%5),two?82.f-144.f*(i/5):24.f);
    }
    if(seen==Hands)return LLVector2(-168.f+146.f*i,-16.f);
    if(i<windowsShown)return LLVector2(-166.f+128.f*i,86.f);
    const S32 k=i-windowsShown;
    return LLVector2((k/3?180.f:-120.f)+58.f*(k%3-1),-26.f);
}
LLVector2 Dealer::quickAt() const {return LLVector2(.5f*h.mWidth-537.f*h.mK,58.f*h.mK);}
void Dealer::arrange()
{
    std::fill_n(zones,S32(Total),LLRect{});
    const F32 w=F32(h.mWidth),tall=F32(h.mHeight),k=h.mK;
    // The table lies between the top row and the hand. In a low window it may
    // reach over the hand, which rests while the table is open.
    const F32 roof=tall-(tall>520.f?84.f:30.f),floor=llmin(224.f*k+10.f,roof-300.f);
    bs=llclamp(llmin((w-16.f)/848.f,(roof-llmax(6.f,floor))/428.f),.40f,1.f);
    bx=.5f*w;by=llmin(roof-214.f*bs,llmax(6.f,floor)+.5f*(roof-llmax(6.f,floor))+20.f);
    const bool naming=(page==Combine && chosen.size()>=2) || page==Hands;
    const bool typing=naming && (!h.mMotion || open.x>.8f);
    if(!naming && field->hasFocus())field->setFocus(false);
    if(field->getVisible()!=typing)field->setVisible(typing);
    if(!active())
    {
        const bool whole=h.mRoom==Hud::Room::Full;
        if(h.mHeight>=340 && (whole || !h.overlayOpen()))
        {
            const F32 cx=.5f*w;
            if(h.mRoom!=Hud::Room::Small)
                zones[Hare]=centered(ll_round(cx-425.f*k),ll_round(116.f*k),ll_round(112.f*k),ll_round(164.f*k));
            if(!h.mFolded)
            {
                const auto at=quickAt();
                if(whole && !library.empty())zones[Quick]=centered(ll_round(at.mV[VX]),ll_round(at.mV[VY]),ll_round(84.f*k),ll_round(114.f*k));
                if(tip!=Browse)
                {
                    if(h.mRoom!=Hud::Room::Small)zones[Trick]=centered(ll_round(cx-425.f*k),ll_round(19.f*k+3.f),ll_round(116.f*k),ll_round(llmax(24.f,26.f*k)));
                    else if(224.f*k+100.f<tall-140.f)zones[Trick]=centered(ll_round(cx),ll_round(224.f*k)+56,132,26);
                }
            }
        }
    }
    else
    {
        const auto button=[&](S32 id,F32 x,F32 y,F32 wide){zones[id]=zone(x,y,wide,28.f);};
        for(S32 i=0;i<Pages;++i)button(i,-309.f,126.f-37.f*i,108.f);
        button(Exit,-309.f,-59.f,108.f);
        if((page==Combine && !chosen.empty()) || (page==Library && undo.isMap()))button(Clear,-309.f,-96.f,108.f);
        const S32 picks=page==Combine?S32(Tools):page==Hands?handSize:0;
        for(S32 i=0;i<picks;++i)
        {
            const auto at=pickAt(i);
            zones[Pick+i]=zone(at.mV[VX],at.mV[VY],62.f,88.f);
        }
        if(page==Combine && naming)
        {
            if(remembers(chosen))zones[Look]=zone(289.f,-46.f,140.f,22.f);
            button(Primary,289.f,-76.f,132.f);button(Secondary,289.f,-108.f,112.f);
        }
        else if(page==Library)
        {
            const S32 count=llmin(slots,S32(library.size())-from);
            for(S32 i=0;i<count;++i)
            {
                const auto at=slotAt(i);
                const F32 s=S32(library.size())-from>5?.70f:.80f;
                zones[Slot+i]=zone(at.mV[VX],at.mV[VY],CW*s+8.f,CH*s);
            }
            if(library.empty())button(Primary,47.f,-60.f,150.f);
        }
        else if(page==Hands)
        {
            for(S32 i=0;i<llmin(handsShown,S32(saved.size())-from);++i)
            {
                const auto at=slotAt(i);
                zones[Slot+i]=zone(at.mV[VX],at.mV[VY]-20.f,136.f,104.f);
            }
            button(Primary,262.f,78.f,150.f);button(Secondary,262.f,44.f,150.f);
            for(S32 i=0;i<Backs;++i)zones[Back+i]=zone(-196.f+56.f*i,-122.f,48.f,68.f);
            button(Faces,92.f,-122.f,128.f);
        }
        else if(page==Pockets)
        {
            for(S32 i=0;i<S32(loose.size());++i)zones[Slot+i]=zone(slotAt(i).mV[VX],86.f,116.f,82.f);
            for(S32 i=0;i<llmin(h.mPocket->pocketCount(),slots-windowsShown);++i)
            {
                const auto at=slotAt(windowsShown+i);
                zones[Slot+windowsShown+i]=zone(at.mV[VX],at.mV[VY],54.f,74.f);
            }
        }
        else if(page==Sleeve)
        {
            button(Previous,-203.f,-130.f,34.f);button(Primary,-139.f,-130.f,84.f);button(Next,-75.f,-130.f,34.f);
            zones[Joker]=zone(101.f,-4.f,148.f,214.f);button(Surprise,273.f,12.f,130.f);
        }
        if((page==Library || page==Hands) && available()>perSheet())
        {
            if(page==Library){button(Previous,344.f,40.f,34.f);button(Next,344.f,-20.f,34.f);}
            else {button(Previous,186.f,-122.f,34.f);button(Next,262.f,-122.f,34.f);}
        }
        // The marks belong to the card under the pointer.
        if(page==Library || page==Hands)
        {
            const S32 on=target(h.mX,h.mY);
            if(on>=Slot && on<Slot+slots)chip=on-Slot;
            else if(chip!=none && (zones[Slot+chip].isEmpty() || !(buttons[Slot+chip]->hasFocus() || buttons[Remove]->hasFocus() || buttons[Ace]->hasFocus())))chip=none;
            for(S32 i=0;i<slots;++i)if(!zones[Slot+i].isEmpty() && buttons[Slot+i]->hasFocus())chip=i;
            if(chip!=none)
            {
                const auto& r=zones[Slot+chip];
                const S32 d=ll_round(24.f*bs),x=r.mRight-d/2+ll_round(4.f*bs),y=r.mTop-d/2+ll_round(2.f*bs);
                zones[Remove]=centered(x,y,d,d);
                if(page==Library)zones[Ace]=centered(x,y-d-2,d,d);
            }
        }
        if(naming)
        {
            const auto rect=page==Hands?zone(262.f,112.f,150.f,24.f):zone(289.f,-18.f,140.f,24.f);
            if(field->getRect()!=rect)field->setShape(rect);
        }
    }
    for(S32 i=0;i<Total;++i)
    {
        const bool visible=!zones[i].isEmpty();
        if(visible && zones[i]!=buttons[i]->getRect())buttons[i]->setShape(zones[i]);
        if(buttons[i]->getVisible()!=visible)buttons[i]->setVisible(visible);
    }
}

void Dealer::action(const Spot& p,S32 id,const std::string& text,F32 x,F32 y,F32 w,bool on,F32 size)
{
    const bool down=active() && gFocusMgr.getMouseCapture()==buttons[id];
    button(p,text,x,y-(down?1.5f:0.f),w,28.f,heat[id],on,size);
}
// A star makes it the ace, a cross takes it away.
void Dealer::chips(const Spot& p,S32 item,F32 x,F32 y,bool star)
{
    if(!active() || chip==none || from+chip!=item)return;
    const auto one=[&](S32 id,F32 dy,Icon icon,const LLColor4& fill)
    {
        {const Ink ink;ink.round(p,x,y+dy,12.f+heat[id],rgb(0xf0cc7a));ink.round(p,x,y+dy,10.6f+heat[id],fill);}
        mark(icon,p,x,y+dy,13.f,LLColor4::white,1.9f);
    };
    one(Remove,0.f,Icon::Close,sure==item?ruby:AurexaProfileDraw::mix(navy,ruby,heat[Remove]));
    if(star)one(Ace,-26.f,Icon::Star,AurexaProfileDraw::mix(navy,rgb(0xb9791b),ace==Tools+1+item?1.f:heat[Ace]));
}
void Dealer::paintMix(const Spot& p)
{
    auto& art=h.mArt;
    // The nine lie apart, so all rooms go out together, then all animals.
    {
    const Hold last;
    for(const S32 layer:{Theatre::Room,Theatre::Animal,Theatre::Trim})for(S32 i=0;i<Tools;++i)
    {
        const auto at=std::find(chosen.begin(),chosen.end(),i);
        const bool in=at!=chosen.end(),carried=dragging==Pick+i && std::abs(px-dragX)+std::abs(py-dragY)>4;
        const F32 hot=heat[Pick+i];
        const auto cell=pickAt(i);
        Face f;
        f.animal=i;f.name=names[i];f.live=in || hot>.5f;f.gold=in?1.f:.75f*hot;
        f.count=in?S32(at-chosen.begin())+1:0;f.dim=carried?.6f:0.f;
        art.small(p.in(cell.mV[VX],cell.mV[VY]+5.f*hot,.47f*(1.f+.07f*hot)),f,true,layer);
    }
    }
    const S32 count=S32(chosen.size());
    const F32 j=unit(join.x);
    if(!made())for(S32 s=0;s<2;++s)
    {
        const F32 x=heroX+mixed(s?60.f:-60.f,0.f,j);
        if(s>=count){art.empty(p.in(x,0.f),108.f,156.f,s?"+":"?",44.f,.75f);continue;}
        Face f;
        f.animal=chosen[s];f.name=names[chosen[s]];f.live=true;f.gold=.5f;
        art.small(p.in(x,0.f,.84f,mixed(s?-.05f:.05f,s?-.25f:.25f,j)),f,true);
    }
    else
    {
        const F32 co=std::cos(flip.x),k=1.12f*(1.f+bump.x*.06f);
        Spot hero=p.in(heroX,0.f,k);
        art.shade(hero);
        hero.sx*=llmax(.03f,std::abs(co));
        if(co<0.f)art.back(hero,h.mBack);
        else art.pair(hero,chosen,clean(field->getText()).empty()?std::string(scenes[recipe(chosen)]):clean(field->getText()),
            .55f+(h.mMotion?.25f*std::sin(h.mClock*2.4f):0.f),true);
    }
    const Hold last;
    const auto quiet=rgb(0xe6d6ab),clear=rgb(0xfff3d6);
    say(count>1?"Opens together":"Your new card",p,289.f,102.f,150.f,17.f,rgb(0xffe7ae));
    for(S32 i=0;i<count;++i)say(names[chosen[i]],p,289.f,80.f-18.f*i,150.f,15.5f,clear,false);
    if(count<2)say(count?"Pick one more":"Pick two or more",p,289.f,count?60.f:80.f,150.f,15.f,quiet,false);
    if(count>1)
    {
        if(remembers(chosen))
        {
            {
                const Ink ink;
                ink.plate(p,229.f,-46.f,18.f,18.f,5.f,keep?rgb(0xe9bf68):navy,keep?rgb(0xe9bf68):navy,AurexaProfileDraw::mix(brass,bright,heat[Look]),1.5f);
                if(keep){ink.box(p.in(226.2f,-48.f,1.f,-.80f),0.f,0.f,6.4f,2.6f,1.2f,sepia);ink.box(p.in(231.2f,-45.6f,1.f,.95f),0.f,0.f,11.f,2.6f,1.2f,sepia);}
            }
            say("Keep my look",p,244.f,-45.5f,112.f,14.5f,AurexaProfileDraw::mix(clear,LLColor4::white,heat[Look]),false,LLFontGL::LEFT);
        }
        action(p,Primary,"Seal and save",289.f,-76.f,132.f,true);
        action(p,Secondary,"Play it",289.f,-108.f,112.f);
    }
    if(!chosen.empty())action(p,Clear,"Start over",-309.f,-96.f,108.f);
}
void Dealer::paintDeck(const Spot& p)
{
    auto& art=h.mArt;
    if(library.empty())
    {
        art.empty(p.in(47.f,46.f),112.f,162.f,"?",44.f,.8f);
        action(p,Primary,"Make a card",47.f,-60.f,150.f,true);
        return;
    }
    const S32 count=llmin(slots,S32(library.size())-from);
    const F32 s=S32(library.size())-from>5?.70f:.80f;
    const Hold last;
    for(const S32 layer:{Theatre::Room,Theatre::Animal,Theatre::Trim})for(S32 i=0;i<count;++i)
    {
        const auto& play=library[from+i];
        const auto at=slotAt(i);
        const F32 hot=heat[Slot+i];
        const bool best=ace==Tools+1+from+i;
        art.pair(p.in(at.mV[VX],at.mV[VY]+5.f*hot,s*(1.f+.06f*hot)),play.tools,play.title,llmax(best?.55f:0.f,.9f*hot),hot>.5f,play.title.size()>11?16.f:18.f,layer);
        if(layer!=Theatre::Trim)continue;
        const F32 x=at.mV[VX]+.5f*CW*s,y=at.mV[VY]+.5f*CH*s;
        if(best && !(active() && chip==i))
        {
            const Ink ink;
            ink.star(p,x-6.f,y-8.f,15.f,rgb(0x5a3a12),5,.45f,h.mMotion?.2f*std::sin(h.mClock*1.4f):0.f);
            ink.star(p,x-6.f,y-8.f,12.f,rgb(0xffe28a),5,.45f,h.mMotion?.2f*std::sin(h.mClock*1.4f):0.f);
        }
        chips(p,from+i,x-4.f,y-10.f,true);
    }
    if(undo.isMap())action(p,Clear,"Undo look",-309.f,-96.f,108.f);
}
void Dealer::fan(const Spot& p,F32 x,F32 y,F32 k,const Setup& setup,F32 hot,S32 i,S32 layer)
{
    const S32 pos=(setup.hand-1)*handSize+i;
    const S32 who=!setup.hand?setup.order[i]:pos<S32(setup.pins.size())?courtier(*setup.pins[pos]):none;
    const F32 u=i-2.f;
    const Spot at=p.in(x+u*22.5f*(1.f+.10f*hot),y-u*u*2.f+4.f*hot,k,-u*.13f*(1.f+.15f*hot));
    if(who==none){if(layer==Theatre::Room)h.mArt.back(at,setup.back);return;}
    Face f;f.animal=who;f.gold=.4f*hot;f.live=hot>.5f;
    h.mArt.small(at,f,false,layer);
}
void Dealer::paintHands(const Spot& p)
{
    auto& art=h.mArt;
    const Hold last;
    for(const S32 layer:{Theatre::Room,Theatre::Animal,Theatre::Trim})for(S32 i=0;i<handSize;++i)
    {
        const S32 id=h.mOrder[i],who=h.animal(h.mHand,id);
        const auto at=pickAt(i);
        const F32 hot=heat[Pick+i];
        const bool carried=dragging==Pick+i && std::abs(px-dragX)+std::abs(py-dragY)>4;
        const Spot q=p.in(at.mV[VX],at.mV[VY]+4.f*hot,.45f*(1.f+.05f*hot));
        if(who==none){if(layer==Theatre::Trim)art.empty(q,CW-6.f,CH-6.f,"+",50.f,.6f+.4f*hot);continue;}
        Face f=h.faceOf(h.mHand,id);
        f.count=0;f.gold=.75f*hot;f.live=hot>.5f;f.dim=carried?.6f:0.f;
        art.small(q,f,true,layer);
    }
    const auto quiet=rgb(0xe6d6ab);
    action(p,Primary,"Save this hand",262.f,78.f,150.f,true);
    action(p,Secondary,"Pin tools",262.f,44.f,150.f);
    if(saved.empty())say("Hands you save wait here. One click deals them.",p,51.f,-34.f,460.f,15.f,quiet,false);
    const S32 shownHands=llmin(handsShown,S32(saved.size())-from);
    for(S32 card=0;card<handSize;++card)for(const S32 layer:{Theatre::Room,Theatre::Animal,Theatre::Trim})for(S32 i=0;i<shownHands;++i)
        fan(p,slotAt(i).mV[VX],slotAt(i).mV[VY],.325f,saved[from+i],heat[Slot+i],card,layer);
    for(S32 i=0;i<shownHands;++i)
    {
        const auto& setup=saved[from+i];
        const auto at=slotAt(i);
        const F32 hot=heat[Slot+i];
        button(p,setup.title,at.mV[VX],at.mV[VY]-52.f,130.f,26.f,hot,false,14.f);
        chips(p,from+i,at.mV[VX]+60.f,at.mV[VY]+22.f,false);
    }
    for(S32 i=0;i<Backs;++i)
    {
        const F32 x=-196.f+56.f*i,y=-122.f+3.f*heat[Back+i];
        if(h.mBack==i){const Ink ink;ink.box(p,x,y,53.f,73.f,7.f,rgb(0xffe28a));}
        art.back(p.in(x,y,.365f),i);
    }
    action(p,Faces,h.mDark?"Night faces":"Day faces",92.f,-122.f,128.f,h.mDark);
}
void Dealer::paintPockets(const Spot& p)
{
    const Hold last;
    const auto clear=rgb(0xfff3d6),quiet=rgb(0xe6d6ab);
    const S32 kept=h.mPocket->pocketCount();
    if(loose.empty())say("Open a window in the viewer, then come back to tuck it in.",p,30.f,86.f,470.f,15.f,quiet,false);
    for(S32 i=0;i<S32(loose.size());++i)
    {
        const F32 x=slotAt(i).mV[VX],hot=heat[Slot+i],y=86.f+4.f*hot;
        {
            const Ink ink;
            ink.box(p,x+2.f,y-5.f,118.f,84.f,9.f,LLColor4(0.f,0.f,.01f,.4f));
            ink.plate(p,x,y,114.f,80.f,8.f,rgb(0x1d2444),rgb(0x141931),AurexaProfileDraw::mix(rgb(0x8f97c4),bright,hot),1.6f);
            ink.box(p,x,y+28.f,111.f,21.f,6.f,rgb(0x2b335c));
            for(S32 j=0;j<3;++j)ink.box(p,x+18.f-6.f*j,y+7.f-13.f*j,60.f-12.f*j,6.f,3.f,LLColor4(1.f,1.f,1.f,.15f));
        }
        say(loose[i].name,p,x,y+28.f,104.f,14.f,clear);
        mark(loose[i].icon,p,x-34.f,y-7.f,26.f,bright,1.7f);
    }
    for(S32 s=0;s<2;++s)
    {
        const F32 x=s?180.f:-120.f,y=-92.f;
        const S32 first=s*3,count=llclamp(kept-first,0,3);
        for(S32 i=0;i<count;++i)
        {
            const S32 item=first+i;
            const auto at=slotAt(windowsShown+item);
            const F32 hot=heat[Slot+windowsShown+item],cy=at.mV[VY]+6.f*hot;
            {
                const Ink ink;
                ink.plate(p,at.mV[VX],cy,53.f,74.f,7.f,rgb(0x1a2146),navy,AurexaProfileDraw::mix(brass,bright,hot),1.5f);
            }
            say(h.mPocket->pocketName(item),p,at.mV[VX],cy+27.f,48.f,12.f,clear);
            const auto mid=p.at(at.mV[VX],cy-4.f);
            h.mPocket->paintPreview(item,centered(ll_round(mid.mV[VX]),ll_round(mid.mV[VY]),ll_round(44.f*p.sx),ll_round(38.f*p.sy)));
        }
        // Red velvet with a gold hem and a line of stitches.
        LLVector2 pts[26],hem[26];
        S32 n=0;
        const auto curve=[&](F32 ax,F32 ay,F32 bx_,F32 by_,F32 cx_,F32 cy_)
        {
            for(S32 i=0;i<13;++i)
            {
                const F32 t=i/12.f,u=1.f-t;
                pts[n]=LLVector2(x+u*u*ax+2.f*u*t*bx_+t*t*cx_,y+u*u*ay+2.f*u*t*by_+t*t*cy_);
                hem[n]=LLVector2(x+(pts[n].mV[VX]-x)*1.025f,y+(pts[n].mV[VY]-y)*1.05f);
                ++n;
            }
        };
        curve(-92.f,40.f,0.f,22.f,92.f,40.f);curve(84.f,-30.f,0.f,-86.f,-84.f,-30.f);
        {
            const Ink ink;
            ink.fan(p,hem,n,rgb(0xf0c86f),rgb(0xa9762c));
            ink.fan(p,pts,n,rgb(0x8d1730),rgb(0x4b0a1a));
            for(S32 i=0;i<15;++i)
            {
                const F32 t=(i+.5f)/15.f,u=1.f-t;
                ink.box(p.in(x-84.f*u*u+84.f*t*t,y+29.f*u*u+24.f*u*t+29.f*t*t,1.f,.21f*(2.f*t-1.f)),0.f,0.f,6.f,1.6f,.8f,rgb(0xffe296)%.85f);
            }
        }
        say(count?std::to_string(count)+(count==1?" window":" windows"):s?"Right pocket":"Left pocket",p,x,y-14.f,150.f,16.f,rgb(0xffeec4));
    }
}
void Dealer::paintSleeve(const Spot& p)
{
    auto& art=h.mArt;
    const Hold last;
    const auto clear=rgb(0xfff3d6),quiet=rgb(0xe6d6ab),warm=rgb(0xffe7ae);
    {
        const auto ids=aceTools(ace);
        Spot at=p.in(-139.f,-2.f,.98f*(1.f+.04f*quick.x));
        art.shade(at);
        say("Your ace",p,-139.f,106.f,160.f,17.f,warm);
        if(ids.size()>1)art.pair(at,ids,aceName(ace),.45f,false,aceName(ace).size()>11?15.f:16.f);
        else {Face f;f.animal=ids[0];f.name=aceName(ace);f.gold=.45f;f.live=true;art.halo(at,.45f);art.card(at,f);}
        action(p,Previous,"‹",-203.f,-130.f,34.f,false,18.f);
        action(p,Primary,"Play it",-139.f,-130.f,84.f,true);
        action(p,Next,"›",-75.f,-130.f,34.f,false,18.f);
    }
    const F32 age=h.mMotion?h.mClock-spinAt:9.f,hot=heat[Joker];
    const F32 face=age<.46f?std::cos(age/.46f*F_PI*3.f):1.f;
    Spot at=p.in(101.f,-4.f+3.f*hot,1.16f*(1.f+.04f*fool.x),h.mMotion?hot*.02f*std::sin(h.mClock*14.f)+(age<.46f?.03f*std::sin(h.mClock*60.f):0.f):0.f);
    art.shade(at);
    art.halo(at,.6f+(h.mMotion?.3f*std::sin(h.mClock*3.f):0.f));
    at.sx*=llmax(.03f,std::abs(face));
    if(face<0.f)art.back(at,h.mBack);
    else art.joker(at,hot>.4f || age<2.f?5:6,"Joker");
    say("His trick",p,273.f,82.f,150.f,15.5f,quiet,false);
    if(age>=.46f)say(tricks[trick],p,273.f,60.f,158.f,17.f,warm);
    action(p,Surprise,"Surprise me",273.f,12.f,130.f,true);
    say("Click the joker",p,273.f,-28.f,150.f,14.5f,clear,false);
    say("to play his trick",p,273.f,-46.f,150.f,14.5f,clear,false);
}
void Dealer::paintTable()
{
    auto& art=h.mArt;
    const Spot p=board();
    const auto& felt=Props::Felt;
    const F32 k=848.f/felt.w;
    SignaturePiece::stain(p.x,p.y-14.f*p.sy,560.f*p.sx,250.f*p.sy,0.f,.62f*unit(2.f*open.x));
    art.prop(felt,p,0.f,0.f,k);
    if(h.mMotion && open.x>.9f)
    {
        // A light runs along the brass now and then.
        const F32 t=std::fmod(h.mClock*.13f,1.f);
        if(t<.12f){const Glow glow;glow.add(p,-380.f+t*6300.f,204.f,40.f,rgb(0xffecaa)%.8f);}
    }
    // While it unfolds the cards are still coming.
    if(h.mMotion && open.x<.5f)return;
    {
        const Hold last;
        for(S32 i=0;i<Pages;++i)action(p,i,pages[i],-309.f,126.f-37.f*i,108.f,seen==i);
        action(p,Exit,"Close",-309.f,-59.f,108.f);
    }
    if(seen==Combine)paintMix(p);
    else if(seen==Library)paintDeck(p);
    else if(seen==Hands)paintHands(p);
    else if(seen==Pockets)paintPockets(p);
    else paintSleeve(p);
    if((seen==Library || seen==Hands) && active() && available()>perSheet())
    {
        const Hold last;
        const bool deck=seen==Library;
        action(p,Previous,"‹",deck?344.f:186.f,deck?40.f:-122.f,34.f,false,18.f);action(p,Next,"›",deck?344.f:262.f,deck?-20.f:-122.f,34.f,false,18.f);
        say(std::to_string(from/perSheet()+1)+" / "+std::to_string((available()+perSheet()-1)/perSheet()),p,deck?344.f:224.f,deck?10.f:-122.f,42.f,14.f,rgb(0xfff3d6));
    }
    const bool news=h.mNow<noticeUntil;
    const std::string hint=news?notice:seen==Combine?"Two or more animals make one card. One click opens them all.":
        seen==Library?library.empty()?std::string("Cards you make wait here."):std::to_string(library.size())+" of "+std::to_string(maxPlays)+" cards. Click one to play it. The star marks your ace.":
        seen==Hands?"Drag to change the order. A saved hand keeps its tools and card back.":
        seen==Pockets?"A window in a pocket keeps running and comes back where it was.":
        "Your ace waits up the hare’s sleeve. Double-click him to play it.";
    say(hint,p,13.f,-170.f,560.f,14.5f,news?bright:rgb(0xe6d6ab),news);
    if(dragging!=none && std::abs(px-dragX)+std::abs(py-dragY)>4)
    {
        const S32 slot=dragging-Pick;
        const Spot at{F32(px),F32(py),h.mMotion?llclamp((dragX-px)*.001f,-.21f,.21f):0.f,.62f*bs,.62f*bs};
        art.shade(at);
        Face f;
        if(seen==Hands)
        {
            const S32 id=h.mOrder[llclamp(slot,0,handSize-1)];
            if(h.animal(h.mHand,id)==none){art.back(at,h.mBack);return;}
            f=h.faceOf(h.mHand,id);f.count=0;
        }
        else {f.animal=slot;f.name=names[slot];}
        f.live=true;f.gold=.9f;
        art.small(at,f,true);
    }
}
void Dealer::paintQuick()
{
    const F32 k=h.mK;
    if(h.mRoom==Hud::Room::Full && featured<S32(library.size()) && rise.x>.02f && landed)
    {
        const auto& play=library[featured];
        const auto at=quickAt();
        const F32 hot=heat[Quick];
        Spot p{at.mV[VX],at.mV[VY]-(1.f-rise.x)*200.f*k+(4.f*quick.x+10.f*hot)*k,.12f-.08f*hot+(h.mMotion?.008f*std::sin(h.mClock*.9f):0.f),.62f*k*(1.f+.10f*hot),.62f*k*(1.f+.10f*hot)};
        p.sx*=llmax(.03f,std::abs(std::cos(turned*F_PI)));
        h.mArt.shade(p,.45f);
        h.mArt.pair(p,play.tools,play.title,.8f*hot,hot>.5f,play.title.size()>11?16.f:18.f);
    }
    if(tip!=Browse && !zones[Trick].isEmpty())
    {
        // A card with his idea on it, held up where you can see it.
        const auto& r=zones[Trick];
        const F32 t=h.mMotion?SignaturePiece::land((h.mClock-inkAt)/.6f):1.f,hot=heat[Trick];
        const Spot p{.5f*(r.mLeft+r.mRight),.5f*(r.mBottom+r.mTop)-(1.f-t)*46.f*k+2.f*hot,h.mMotion?.03f*std::sin(h.mClock*2.2f):0.f,1.f,1.f};
        const F32 w=F32(r.getWidth()),tall=F32(r.getHeight());
        const Hold last;
        constexpr Icon icons[]={Icon::Sparkles,Icon::Chat,Icon::Shop,Icon::Outfit,Icon::Photo,Icon::Settings};
        {
            const Ink ink;
            ink.box(p,1.f,-3.f,w+3.f,tall+2.f,7.f,LLColor4(0.f,0.f,.01f,.45f));
            ink.plate(p,0.f,0.f,w,tall,6.f,AurexaProfileDraw::mix(rgb(0xfdf4dc),LLColor4::white,hot),rgb(0xecd8ac),rgb(0x9c6f2c),1.6f);
        }
        mark(icons[tip],p,-.5f*w+14.f,0.f,15.f,rgb(0x9a1b30),1.9f);
        say(suggestions[tip],p,9.f,.5f,w-32.f,14.f,rgb(0x2b2014));
    }
}
// A newly sealed card on its way to its place.
void Dealer::paintFlight()
{
    if(landed)return;
    const F32 t=unit((h.mClock-flyAt)/.45f),k=h.mK;
    const auto to=h.mRoom==Hud::Room::Full?quickAt():LLVector2(h.mDeckAt.mV[VX],h.mDeckAt.mV[VY]+50.f*k);
    const F32 size=mixed(1.12f*bs,.55f*k,t);
    Spot p{mixed(bx+heroX*bs,to.mV[VX],t),mixed(by,to.mV[VY],t)+std::sin(t*F_PI)*110.f*bs,t*F_TWO_PI,size,size};
    p.sx*=.35f+.65f*std::abs(std::cos(t*9.f));
    h.mArt.pair(p,flying.tools,flying.title,.8f,true);
}
void Dealer::draw()
{
    if(!h.getVisible() || owner!=gAgentID || h.mWidth<=0 || h.mHeight<=0)return;
    // Open, it lies above every window: only the popup layer draws it then.
    if(active() && h.mSelf)return;
    if(!active())paintQuick();
    if(active() || open.x>.03f)paintTable();
    if(!active()){LLPanel::draw();return;}
    paintFlight();
    LLPanel::draw();
    h.paintAir();
}
