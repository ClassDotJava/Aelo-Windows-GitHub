// SPDX-License-Identifier: LGPL-2.1-only
// Included by llrptopbar.cpp so the scene shares the viewer's HUD, focus and input lifetime.
namespace TraceCity
{
namespace Style = AeloNativePremium::TraceStyle;
using AeloAppearance::rgb;
using AeloSidekickCollection::Entry;
using AurexaAudio::playTrace;
using Plate = AeloSidekickArt::Flight::Plate;
using AeloNativePremium::Isoline::dot;
constexpr S32 destinations = 6;
enum Control : S32
{
    Inventory, Looks, WorldMap, Places, People, Chat,
    Find, Options, Account, Enter, Face, Tools, Code, Location, Messages,
    Close, More, Item0, Item1, Item2, Item3, Item4, Previous, Next, Use,
    Home, ScriptsFolder, ToggleExplorer, Scene, Skyline, Recent0, Recent1,
    Roof0, Roof1, Roof2, Roof3, Roof4, Roof5, Count
};
constexpr const char* names[Count] = {
    "Inventory","Outfits","Map","Places","People","Chat",
    "Commands","Settings","My profile","Enter world","Disturb projection","Terminal","Code view","Location","Messages",
    "Back","Open full window","First option","Second option","Third option","Fourth option","Fifth option",
    "Previous","Next","Select","TRACE home","Scripts","Toggle explorer","World scene","Open TRACE city",
    "Recent tool","Previous tool",
    "Inventory tower","Outfits tower","Map tower","Places tower","People tower","Chat tower"
};
// Logical destinations and glyphs have different orders in the shared atlas.
constexpr S32 glyph(S32 id)
{
    switch(id)
    {
        case ScriptsFolder:return 22;
        case Account:return 26;
        case Home:return 23;
        case Code:return 10;
        default:return id==WorldMap?28:id;
    }
}
constexpr S32 explorerRows[]={Inventory,Looks,ScriptsFolder,WorldMap,Places,People,Chat};
constexpr S32 statusHeight=36;
constexpr S32 titleHeight=52;
constexpr S32 inspectorHeight=158;
constexpr S32 minSky=48;
constexpr S32 tabWidth=122;
constexpr F32 dx[] = {-.63f,-1.f,-.63f,.63f,1.f,.63f};
constexpr F32 dy[] = {.78f,0.f,-.78f,.78f,0.f,-.78f};
constexpr F32 roofX[] = {.28f,.168f,.325f,.72f,.832f,.675f};
constexpr F32 roofY[] = {.369f,.557f,.765f,.369f,.557f,.765f};
constexpr S32 none = -1;
const auto ink = rgb(0xeafff5);
const auto soft = rgb(0xb7d6c7);
const auto night = rgb(0x020a07);
const auto rule = rgb(0x23493a);
const auto editor = AeloAppearance::traceSurface(false);
const auto tab = AeloAppearance::traceSurface(true);
const auto seam = rgb(0x30363e);
const auto comment = rgb(0x9ba8b7);
const auto keyword = rgb(0xc5a4ff);
const auto fieldInk = rgb(0x83ccff);
const auto literal = rgb(0xffb889);

void mono(const std::string& s,S32 x,S32 y,S32 width,const LLColor4& color)
{
    if(!s.empty() && width>4)
        print(utf8str_to_wstring(s),x,y,color,width,1.25f,LLFontGL::LEFT,LLFontGL::getFontMonospace(),true);
}

F32 unit(F32 n) { return llclamp(n,0.f,1.f); }
F32 ease(F32 n) { n=1.f-unit(n); return 1.f-n*n*n; }
void textAt(const std::string& s,S32 x,S32 y,S32 width,const LLColor4& color,
            F32 scale=1.f,bool bold=false,bool middle=false)
{
    if (s.empty() || width<5) return;
    print(utf8str_to_wstring(s),x,y,color,width,scale,middle?LLFontGL::HCENTER:LLFontGL::LEFT,
          bold?LLFontGL::getFontSansSerifBold():LLFontGL::getFontSansSerifSmall(),true);
}

// All cells in a sheet share one bind. The projection can break along a scan
// line without translating or filtering the rest of the UI.
struct Sheet
{
    Plate art;
    S32 columns, rows;
    template<class Draw> void batch(Draw emit)
    {
        const auto image=art.get();
        if(!image || !gGL.getTexUnit(0)->bind(image->getImage().get()))return;
        const auto& uv=image->getClipRegion();
        gGL.begin(LLRender::TRIANGLES);
        emit([&](S32 cell,F32 x,F32 y,F32 w,F32 h,const LLColor4& color,F32 low=0.f,F32 high=1.f)
        {
            gGL.color4fv(color.mV);
            const auto vertex=[&](F32 u,F32 v)
            {
                const F32 tx=(cell%columns+u)/columns,ty=(rows-1-cell/columns+v)/rows;
                gGL.texCoord2f(uv.mLeft+tx*uv.getWidth(),uv.mBottom+ty*uv.getHeight());
                gGL.vertex2f(x+(u-.5f)*w,y+(v-.5f)*h);
            };
            vertex(0,low); vertex(1,low); vertex(1,high);
            vertex(0,low); vertex(1,high); vertex(0,high);
        });
        gGL.end();
        gGL.color4f(1.f,1.f,1.f,1.f);
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    }
    void at(S32 cell,F32 x,F32 y,F32 size,const LLColor4& tint)
    {
        batch([&](auto quad){quad(cell,x,y,size,size,tint);});
    }
};

class Hud final : public LLPanel
{
    Sheet mGrid{{"aurexa/signature/trace-city.png"},1,1};
    Sheet mFace{{"aurexa/signature/trace-portrait.png"},8,8};
    Sheet mRift{{"aurexa/signature/trace-rift.png"},8,8};
    Sheet mGlyph{{"aurexa/signature/trace-glyphs.png"},16,4};
    Sheet mLooks{{"aurexa/signature/trace-looks.png"},8,8};
    Sheet mIcons{{"aurexa/signature/trace-icons.png"},8,4};
    Sheet mLogo{{"aurexa/signature/trace-logo.png"},1,1};

    LLButton* mButton[Count]{};
    LLLineEditor* mQuery=nullptr;
    bool mOpeningSlash=false;
    struct PaletteQuery { std::string text; bool commandsOnly; };
    struct Match { S32 page, index; std::string label; };
    std::vector<Match> mMatches;
    static constexpr S32 resultRows=4;
    S32 mResult=0,mFirstResult=0;
    void selectResult(S32 index)
    {
        const S32 count=S32(mMatches.size());
        mResult=llclamp(index,0,llmax(0,count-1));
        const S32 lastStart=llmax(0,count-resultRows);
        mFirstResult=llclamp(mFirstResult,llmax(0,mResult-resultRows+1),llmin(lastStart,mResult));
    }
    struct ResultBar
    {
        LLRect track,thumb;
        S32 travel() const {return track.getHeight()-thumb.getHeight();}
        bool hit(S32 x,S32 y) const
        {
            if(travel()<=0)return false;
            // Keep the 3px line, but use the gutter beside the rows for input.
            LLRect target=track;
            target.stretch(8,0);
            return target.pointInRect(x,y);
        }
    };
    struct ResultDrag {S32 grab,offset;};
    std::optional<ResultDrag> mResultDrag;
    bool mResultBarHot=false;
    ResultBar resultBar() const
    {
        const S32 count=S32(mMatches.size());
        if(mPage!=Find || count<=resultRows)return {};
        const S32 right=mPanel.mRight,top=mBox[Item0].mTop,bottom=mBox[Item3].mBottom;
        const S32 length=top-bottom;
        if(length<2)return {};
        const S32 height=llclamp(ll_round(F32(length)*resultRows/count),1,length-1);
        const S32 travel=length-height;
        const S32 offset=mResultDrag?llclamp(mResultDrag->offset,0,travel):
            ll_round(F32(travel)*mFirstResult/(count-resultRows));
        return {LLRect(right-13,top,right-10,bottom),LLRect(right-13,top-offset,right-10,top-offset-height)};
    }
    void scrollResults(S32 first)
    {
        mFirstResult=llclamp(first,0,llmax(0,S32(mMatches.size())-resultRows));
        selectResult(llclamp(mResult,mFirstResult,mFirstResult+resultRows-1));
        dirtyRect();
    }
    void stopResultDrag()
    {
        if(!mResultDrag)return;
        mResultDrag.reset();
        if(gFocusMgr.getMouseCapture()==this)gFocusMgr.setMouseCapture(nullptr);
        dirtyRect();
    }
    void dragResults(S32 y)
    {
        const auto bar=resultBar();
        if(bar.travel()<=0 || gFocusMgr.getMouseCapture()!=this)return stopResultDrag();
        // Events with capture already use local, scaled UI coordinates.
        // Follow the pointer between rows, then snap on release.
        const S32 offset=llclamp(bar.track.mTop-y-mResultDrag->grab,0,bar.travel());
        if(offset==mResultDrag->offset)return;
        mResultDrag->offset=offset;
        scrollResults(ll_round(F32(offset)*(S32(mMatches.size())-resultRows)/bar.travel()));
    }
    std::array<LLRect,Count> mBox{};
    LLRect mPanel, mChatAtPress;
    LLUUID mAccount, mConfirm;
    std::vector<Entry> mOutfits, mFriends, mPlaces, mChats;
    LLUUID mWorn;
    std::string mName, mBalance, mRegion, mParcel, mHint, mClock, mFps;
    std::array<F32,60> mFrames{};
    F64 mSampleAt=0.;
    S32 mW=0, mH=0, mX=0, mY=0, mStartX=0, mStartY=0, mAimX=0, mAimY=0;
    S32 mPage=none, mHover=none, mPick=none, mShot=none, mIndex=0, mUnread=0;
    F64 mNow=0., mRefresh=0., mConfirmUntil=0., mHintUntil=0.;
    F32 mTime=0, mBurst=-9.f, mClick=-9.f, mOpen=-9.f, mSummon=-9.f, mLook=0, mTilt=0;
    F32 mHeat[Count]{};
    bool mCity=true, mMotion=true, mCode=false, mFan=false;
    enum class Press { Idle, World, Launcher };
    Press mPress=Press::Idle;
    LLTimer mPressTimer;
    static constexpr F32 holdSeconds=.210f;
    static constexpr S32 dragSlop=8;
    bool mHold=true, mExplorer=true;
    std::array<S32,2> mRecent{{none,none}};
    S32 mPeek=none;
    F32 mPeekAt=0.f, mExitAt=-1.f;
    // Only tool IDs can be queued. Chat, search text and selected data never
    // enter the terminal, and a later click replaces the entire operation.
    S32 mPending=none, mEcho=none;
    LLHandle<LLView> mLaunchFocus;
    F64 mTypedAt=0., mLaunchedAt=0.;
    F32 mTypeFor=0.f;
    LLColor4 mSignal=ink;

    bool compact() const { return mW<820 || mH<550; }
    bool sheet() const { return mPage!=none; }
    bool hasPanel() const { return mCity || mPage!=none; }
    bool hit(S32 id) const { return mBox[id].pointInRect(mX,mY); }
    bool hot(S32 id) const { return id==mHover || mButton[id]->hasFocus(); }
    S32 cx(S32 id) const { return mBox[id].getCenterX(); }
    S32 cy(S32 id) const { return mBox[id].getCenterY(); }
    void put(S32 id,S32 x,S32 y,S32 width,S32 height) { mBox[id]=centered(x,y,width,height); }
    void hint(const std::string& message) { mHint=message; mHintUntil=mNow+2.5; }
    bool canExpand() const { return mW>=900 && mH>=556; }
    bool wideExplorer() const { return mExplorer && canExpand(); }
    S32 rail() const { return wideExplorer()?(mW>=1250?228:208):52; }
    // A new place is typed into the scene, under the tabs.
    SignatureRest::Arrival mPlace;
    S32 mRow=-1;
    bool signClear() const { return !hasPanel() && !mFan && mH>=titleHeight+statusHeight+220; }
    bool chromeAt(S32 x,S32 y) const
    {
        return !hasPanel() && !mFan && (x<rail() || y<statusHeight || y>=mH-titleHeight);
    }
    bool hudPress() const { return mPress==Press::Launcher; }
    // The command palette and tool sheets leave the editor chrome interactive
    // only where the entire sheet fits inside the scene.
    bool dockedPanel() const { return !mCity && sheet() && canExpand(); }
    void rememberTool(S32 id)
    {
        if(mCity || id==Find || id==mRecent[0])return;
        mRecent[1]=mRecent[0];
        mRecent[0]=id;
    }
    bool canAim() const
    {
        return mHold && !hasPanel() && gFocusMgr.getAppHasFocus() &&
            !gFocusMgr.getTopCtrl() && !LLModalDialog::activeCount() &&
            gAgent.getTeleportState()==LLAgent::TELEPORT_NONE;
    }
    S32 travelSquared() const
    {
        const S32 x=mX-mStartX,y=mY-mStartY;
        return x*x+y*y;
    }
    bool readyToOpen() const
    {
        return mPressTimer.getElapsedTimeF32()>=holdSeconds || (hudPress() && travelSquared()>19*19);
    }
    void inputPosition(const LLCoordGL& pos)
    {
        // Match LLViewerWindow::handleAnyMouseClick, even between hover updates.
        const auto& scale=gViewerWindow->getDisplayScale();
        screenPointToLocal(ll_round(F32(pos.mX)/scale.mV[VX]),ll_round(F32(pos.mY)/scale.mV[VY]),&mX,&mY);
    }
    bool beginPress(Press source,S32 x,S32 y);
    void openFan();
    void stopAim()
    {
        mPress=Press::Idle;
        mFan=false;
        mPick=none;
        if(gFocusMgr.getMouseCapture()==this)gFocusMgr.setMouseCapture(nullptr);
    }
    void closePage()
    {
        if(mPage==Find)
        {
            stopResultDrag();
            mResultBarHot=false;
            if(mQuery->hasFocus())mQuery->setFocus(false);
            mQuery->setVisible(false);
            mMatches.clear();
        }
        mPage=none;
        mHint.clear();
        mIndex=0;
        mConfirm.setNull();
        mRefresh=0.;
        setMouseOpaque(mCity);
    }
    void world()
    {
        stopAim();
        mCity=false;
        closePage();
    }
    void open(const std::string& floater,const LLSD& key=LLSD())
    {
        world();
        LLFloaterReg::showInstance(floater,key,true);
    }
    void refresh();
    // Palette suggestions, completion and launch all use the same local actions.
    struct Command { S32 id; std::string_view word; };
    static constexpr Command commands[] = {
        {Inventory,"inventory"},{Looks,"outfits"},{WorldMap,"map"},{Places,"places"},
        {People,"people"},{Chat,"chat"},{Options,"settings"},{Account,"profile"},
        {Home,"city"},{Code,"code"},{ScriptsFolder,"scripts"}
    };
    static std::string commandText(S32 id)
    {
        for(const auto& action:commands)
            if(action.id==id)return "open."+std::string(action.word)+"()";
        return {};
    }
    PaletteQuery paletteQuery() const
    {
        std::string text=mQuery->getText();
        LLStringUtil::trim(text);
        bool commandsOnly=!text.empty() && text.front()=='>';
        if(commandsOnly)
        {
            text.erase(0,1);
            LLStringUtil::trim(text);
        }
        if(LLStringUtil::compareInsensitive(text.substr(0,5),"open.")==0)
        {
            commandsOnly=true;
            if(text.ends_with(");"))text.pop_back();
        }
        return {std::move(text),commandsOnly};
    }
    void search();
    void choose(S32 id);
    void cancelLaunch() { mPending=mEcho=none; }
    void requestTool(S32 id);
    void advanceLaunch();
    F32 typed() const { return mPending==none?1.f:unit(F32(mNow-mTypedAt)/mTypeFor); }
    F32 assembly() const
    {
        return mMotion && mPending==none && mEcho!=none && mPage==mEcho
            ?unit(F32(mNow-mLaunchedAt)/.28f):1.f;
    }
    void runAction(S32 id);
    void activate(S32 id)
    {
        if(!getVisible() || mFan)return;
        cancelLaunch();
        requestTool(id>=Roof0?id-Roof0:id);
        if(getVisible())layout();
    }
    void layout();
    void layoutWorkspace();
    void aim();
    void line(S32 x,S32 y,S32 x2,S32 y2,const LLColor4& color);
    void ring(F32 x,F32 y,F32 rx,F32 ry,const LLColor4& color,F32 span=1.f);
    void rain(F32 coverage,bool whole);
    void trains();
    void projection();
    void breach(S32 id,S32 x,S32 y,F32 size,F32 heat);
    void cityPaint();
    void fanPaint();
    void signaturePaint();
    void worldIcon(S32 id,S32 icon,S32 x,S32 y,const LLColor4& color);
    void wave(S32 x,S32 y,F32 heat);
    void explorerPaint();
    void inspectorPaint(S32 top);
    void peekPaint();
    void editorTabs();
    void terminalPaint();
    void terminalEcho();
    void callPaint(S32 id,S32 x,S32 y,S32 width,F32 reveal=1.f,F32 alpha=1.f);
    void worldPaint();
    void assemblePanel();
    void panelPaint();
    void button(S32 id,const std::string& title,S32 icon=none,bool primary=false);
public:
    S32 workspaceInset() const { return mCity?0:rail(); }
    bool overlayOpen() const { return sheet() || mFan; }
    // Tools dropped on this HUD: where they sit in its artwork, and how each is painted.
    void toolSeats(S32 places,std::vector<LLRect>& seats) const;
    void drawToolSeat(const LLRect& seat,const std::string& title,AeloIcons::Icon glyph,const AeloToolSeat::Face& face);
    LLRect allToolsBox() const
    {
        const auto& terminal=mBox[Tools];
        return hasPanel() || mFan || terminal.isEmpty()?LLRect():
            LLRect(terminal.mRight,statusHeight,mBox[Location].mLeft,0);
    }
    explicit Hud(const LLPanel::Params& p) : LLPanel(p)
    {
        setFollowsAll();
        setFocusRoot(true);
        for(S32 i=0;i<Count;++i)
        {
            mButton[i]=headerHitControl(*this,names[i],[this,i]{activate(i);},false);
            mButton[i]->setVisible(false);
        }
        LLLineEditor::Params q;
        q.name("Find in TRACE");
        q.max_length.bytes(254);
        q.commit_on_focus_lost(false);
        q.font(LLFontGL::getFontSansSerif());
        q.text_color(LLUIColorTable::instance().getColor("AurexaText"));
        q.cursor_color(LLUIColorTable::instance().getColor("AurexaText"));
        mQuery=LLUICtrlFactory::create<LLLineEditor>(q);
        mQuery->setLabel(LLStringExplicit("Search or type open.inventory()"));
        mQuery->setVisible(false);
        addChild(mQuery);
        mQuery->setKeystrokeCallback([](LLLineEditor* field,void* data)
        {
            auto* hud=static_cast<Hud*>(data);
            // Windows delivers a separate character after the shortcut keydown.
            if(hud->mOpeningSlash)
            {
                hud->mOpeningSlash=false;
                if(field->getText()=="/")field->setText(std::string());
            }
            hud->mHint.clear();
            hud->mResult=0;
            hud->search();
            hud->layout();
        },this);
        mQuery->setCommitCallback([this](LLUICtrl*,const LLSD&)
        {
            if(mPage==Find)activate(mMatches.empty()?More:Item0+mResult-mFirstResult);
        });
    }
    void sleep()
    {
        cancelLaunch();
        stopAim();
        closePage();
        AeloTraceView::coverage=0.f;
        mCode=false;
        mNow=0.;
        mSampleAt=0.;
        mFrames.fill(0.f);
        mFriends.clear();mPlaces.clear();mOutfits.clear();mChats.clear();
    }
    void city()
    {
        cancelLaunch();
        stopAim();
        mCity=true;
        closePage();
        mCode=false;
        mSummon=mTime;
        playTrace("back");
    }
    bool arm(const LLCoordGL& pos);
    bool releaseTap(const LLCoordGL& pos,bool worldRelease);
    bool key(KEY key,MASK mask,bool repeated);
    bool handleKeyHere(KEY key,MASK mask) override;
    bool handleScrollWheel(S32 x,S32 y,S32 clicks) override
    {
        if(mPage!=Find || !mPanel.pointInRect(x,y))return LLPanel::handleScrollWheel(x,y,clicks);
        if(clicks && S32(mMatches.size())>resultRows)
        {
            stopResultDrag();
            scrollResults(mFirstResult+llclamp(clicks,-resultRows,resultRows));
        }
        return true;
    }
    void tick(const LLCoordGL& mouse,bool covered,bool fresh);
    void draw() override;
    void onMouseCaptureLost() override
    {
        if(mResultDrag){mResultDrag.reset();dirtyRect();}
        mPress=Press::Idle;
        mFan=false;
        mPick=none;
        LLPanel::onMouseCaptureLost();
    }
    bool handleMouseDown(S32 x,S32 y,MASK mask) override
    {
        if(mPending!=none)cancelLaunch();
        const auto bar=resultBar();
        if(mButton[Item3]->getVisible() && bar.hit(x,y))
        {
            if(y>=bar.thumb.mTop)scrollResults(mFirstResult-resultRows);
            else if(y<bar.thumb.mBottom)scrollResults(mFirstResult+resultRows);
            else
            {
                gFocusMgr.setMouseCapture(this);
                if(gFocusMgr.getMouseCapture()==this)
                {
                    mResultDrag=ResultDrag{bar.thumb.mTop-y,bar.track.mTop-bar.thumb.mTop};
                    dirtyRect();
                }
            }
            return true;
        }
        // Take the press before the transparent Tools button or the world can own it.
        if(mask==MASK_NONE && mHold && !hasPanel())
        {
            if(mBox[Tools].pointInRect(x,y) && beginPress(Press::Launcher,x,y))return true;
        }
        for(const auto& r:mBox)if(r.pointInRect(x,y)){AurexaAudio::reserveTraceClick();break;}
        return LLPanel::handleMouseDown(x,y,mask) || hasPanel() || chromeAt(x,y);
    }
    bool handleHover(S32 x,S32 y,MASK mask) override
    {
        if(mResultDrag || (mButton[Item3]->getVisible() && resultBar().hit(x,y)))
        {
            if(mResultDrag)dragResults(y);
            gViewerWindow->setCursor(UI_CURSOR_HAND);
            return true;
        }
        if(mPress!=Press::Idle)
        {
            // tick() releases early world drags to camera steering. Do not let
            // the world tool start steering during the remaining hold slop.
            mX=x;mY=y;
            if(mFan)aim();
            gViewerWindow->setCursor(UI_CURSOR_ARROW);
            return true;
        }
        if(!hasPanel() && mBox[Tools].pointInRect(x,y))
        {
            gViewerWindow->setCursor(UI_CURSOR_HAND);
            return true;
        }
        return LLPanel::handleHover(x,y,mask) || hasPanel() || chromeAt(x,y);
    }
    bool handleMouseUp(S32 x,S32 y,MASK mask) override
    {
        if(mResultDrag)
        {
            dragResults(y);
            stopResultDrag();
            return true;
        }
        if(!mFan && !hudPress())return LLPanel::handleMouseUp(x,y,mask) || hasPanel();
        mX=x;mY=y;
        S32 destination=none;
        if(mask==MASK_NONE && canAim() && gFocusMgr.getMouseCapture()==this)
        {
            // Down, slide and release can all arrive between two rendered frames.
            if(mFan || readyToOpen())
            {
                aim();
                destination=mPick;
            }
            else if(mPress==Press::Launcher && hit(Tools))destination=Tools;
        }
        stopAim();
        if(destination!=none)
        {
            const AeloAppearance::ScopedWindowOrigin origin(calcScreenRect());
            activate(destination);
        }
        else playTrace("back");
        return true;
    }
    bool handleRightMouseDown(S32 x,S32 y,MASK mask) override
    {
        if(mResultDrag){stopResultDrag();return true;}
        if(mPress!=Press::Idle){stopAim();return true;}
        return LLPanel::handleRightMouseDown(x,y,mask) || hasPanel() || chromeAt(x,y);
    }
};


constexpr LLFolderType::EType folders[] = {LLFolderType::FT_CLOTHING, LLFolderType::FT_OBJECT,
                                          LLFolderType::FT_BODYPART, LLFolderType::FT_LANDMARK};
constexpr const char* folderLabels[] = {"Clothing","Objects","Body parts","Landmarks"};
constexpr const char* settings[] = {"AeloTraceSounds","AeloTraceMotion","AeloTraceHold"};
constexpr const char* settingLabels[] = {"Sound cues","Motion","Hold and slide"};
constexpr const char* full[] = {"aelo_inventory_flow","appearance","world_map","places",
                                "aelo_people","im_container"};

void Hud::refresh()
{
    const bool loc=!AurexaRLV::blocked("showloc");
    mRegion=loc && gAgent.getRegion()?gAgent.getRegion()->getName():"Location hidden";
    auto* mgr=LLViewerParcelMgr::getInstance();
    mParcel=loc && mgr?mgr->getAgentParcelName():"";
    mUnread=gIMMgr?gIMMgr->getNumberOfUnreadIM():0;
    LLSD time;
    time["datetime"]=S32(time_corrected());
    mClock=gSavedSettings.getBOOL("Use24HourClock")?"[hour, datetime, slt]:[min, datetime, slt] SLT"
        :"[hour12, datetime, slt]:[min, datetime, slt] [ampm, datetime, slt] SLT";
    LLStringUtil::format(mClock,time);
    const F32 fps=F32(LLTrace::get_frame_recording().getPeriodMeanPerSec(LLStatViewer::FPS));
    mFps=std::isfinite(fps) && fps>0.f?std::to_string(ll_round(fps)):"";
    if(mNow>=mSampleAt)
    {
        mSampleAt=mNow+1.;
        std::rotate(mFrames.begin(),mFrames.begin()+1,mFrames.end());
        mFrames.back()=mFps.empty()?0.f:fps;
    }
    if(!mCity && !sheet())return;

    LLAvatarName name;
    mName=LLAvatarNameCache::get(gAgentID,&name)?name.getDisplayName():"My profile";
    mBalance=gStatusBar && !gSavedSettings.getBOOL("ObscureBalanceInStatusBar")
        ?AeloWallet::shown("L$ "+std::to_string(gStatusBar->getBalance())):"L$ ••••";
    mWorn=gInventory.isInventoryUsable()?LLAppearanceMgr::instance().getBaseOutfitUUID():LLUUID::null;
    // Freeze list order while a panel is open. Actions recheck the live item
    // and permissions, so a change to online status cannot retarget a click.
    if((mPage!=People && mPage!=Find) || mFriends.empty())mFriends=AeloSidekickCollection::friendsOnline();
    if(mPage!=Looks || mOutfits.empty())mOutfits=AeloSidekickCollection::outfits();
    if(mPage!=Chat || mChats.empty())
    {
        mChats.clear();
        auto* container=LLFloaterIMContainer::findInstance();
        if(container && LLIMModel::instanceExists() && !AurexaRLV::blocked("shownames"))
        {
            // Only read conversation titles and counters. Opening the list
            // must not mark a conversation read or expose a message preview.
            auto& model=LLIMModel::instance();
            for(const auto& [id,item]:container->aeloConversations())
            {
                if(!item || id.isNull() || !model.findIMSession(id))continue;
                mChats.push_back({id,item->getDisplayName()});
            }
            std::stable_sort(mChats.begin(),mChats.end(),[&](const Entry& a,const Entry& b)
                {return model.getNumUnread(a.id)>model.getNumUnread(b.id);});
            if(mChats.size()>4)mChats.resize(4);
        }
    }
    if((mPage==Places || mPage==Find) && !mPlaces.empty())return;
    mPlaces.clear();
    if(!loc || AurexaRLV::blocked("showinv") || !gInventory.isInventoryUsable())return;
    for(auto kind:{LLFolderType::FT_FAVORITE,LLFolderType::FT_LANDMARK})
    {
        std::vector<LLUUID> pending{gInventory.findCategoryUUIDForType(kind)};
        for(size_t n=0;n<pending.size() && mPlaces.size()<40;++n)
        {
            if(pending[n].isNull())continue;
            LLInventoryModel::cat_array_t* subs=nullptr;
            LLInventoryModel::item_array_t* items=nullptr;
            gInventory.getDirectDescendentsOf(pending[n],subs,items);
            if(subs)for(const auto& sub:*subs)
                if(sub && pending.size()<64)pending.push_back(sub->getUUID());
            if(items)for(const auto& item:*items)
            {
                if(item && !item->getIsLinkType() && item->getType()==LLAssetType::AT_LANDMARK &&
                   item->getAssetUUID().notNull())mPlaces.push_back({item->getUUID(),item->getName()});
                if(mPlaces.size()==40)break;
            }
        }
    }
}

void Hud::search()
{
    auto parsed=paletteQuery();
    auto& query=parsed.text;
    LLStringUtil::toLower(query);
    const auto previousCount=mMatches.size();
    mMatches.clear();
    const bool call=query.starts_with("open.");
    for(const auto& action:commands)
    {
        if(!parsed.commandsOnly && S32(mMatches.size())>=resultRows)break;
        if(action.id==Code && mCity)continue;
        if(call)
        {
            if(!commandText(action.id).starts_with(query))continue;
        }
        else if(parsed.commandsOnly ? !action.word.starts_with(query) : action.word.find(query)==std::string_view::npos)continue;
        const char* label=action.id==Home?"TRACE city":action.id==Code?
            (mCode?"Disable code view":"Enable code view"):names[action.id];
        mMatches.push_back({action.id,none,label});
    }
    const auto add=[&](S32 page,S32 index,const std::string& label)
    {
        auto key=label;
        LLStringUtil::toLower(key);
        if(key.find(query)!=std::string::npos)mMatches.push_back({page,index,label});
    };
    if(!parsed.commandsOnly && !query.empty())
    {
        if(!AurexaRLV::blocked("shownames"))
            for(S32 i=0;i<S32(mFriends.size()) && mMatches.size()<4;++i)add(People,i,mFriends[i].name);
        if(!AurexaRLV::blocked("showloc") && !AurexaRLV::blocked("showinv"))
            for(S32 i=0;i<S32(mPlaces.size()) && mMatches.size()<4;++i)add(Places,i,mPlaces[i].name);
    }
    if(previousCount!=mMatches.size())stopResultDrag();
    selectResult(mResult);
}

void Hud::choose(S32 id)
{
    if(id==WorldMap)
    {
        if(AurexaRLV::blocked("showloc") || AurexaRLV::blocked("showworldmap"))
            return hint("Map unavailable");
        rememberTool(WorldMap);
        playTrace("focus");
        return open(full[WorldMap]);
    }
    if((id==Inventory || id==Looks || id==Places) && AurexaRLV::blocked("showinv"))
        return hint("Inventory unavailable");
    if(id==Places && AurexaRLV::blocked("showloc"))return hint("Location hidden");
    if(id==People && AurexaRLV::blocked("shownames"))return hint("Names hidden");
    rememberTool(id);
    closePage();
    mPage=id;
    setMouseOpaque(true);
    mOpen=mClick=mTime;
    mShot=id;
    playTrace("focus");
    refresh();
    if(id==Find)
    {
        mOpeningSlash=false;
        mQuery->setText(std::string());
        mResult=0;
        search();
        layout();
        mQuery->setVisible(true);
        mQuery->setFocus(true);
    }
}

void Hud::requestTool(S32 id)
{
    if(id==Recent0 || id==Recent1)
    {
        id=mRecent[id-Recent0];
        if(id==none)return;
        if(id==mPage)id=Close;
    }
    if(id==Location)id=Places;
    if(id==Messages)id=Chat;
    if(id==Scene)id=sheet()?Close:WorldMap;
    // Toggles, navigation and actions inside a sheet stay immediate.
    if(!mMotion || id==Home || id==Code || id==mPage)return runAction(id);
    const auto call=commandText(id);
    if(call.empty())return runAction(id);
    closePage();
    mPeek=none;
    mPending=mEcho=id;
    auto* focus=dynamic_cast<LLView*>(gFocusMgr.getKeyboardFocus());
    mLaunchFocus=focus?focus->getHandle():LLHandle<LLView>();
    mTypedAt=LLFrameTimer::getElapsedSeconds();
    mTypeFor=.11f+.016f*F32(call.size());
}

void Hud::advanceLaunch()
{
    if(mEcho==none)return;
    if(!gFocusMgr.getAppHasFocus() || LLModalDialog::activeCount() ||
       gAgent.getTeleportState()!=LLAgent::TELEPORT_NONE)return cancelLaunch();
    if(mPending==none)
    {
        if(!mMotion || mNow-mLaunchedAt>=.74)cancelLaunch();
        return;
    }
    // A menu or another floater may have handled a click before the HUD.
    // Mere pointer movement over a window should not cancel the request.
    const auto* focus=dynamic_cast<LLView*>(gFocusMgr.getKeyboardFocus());
    if(gFocusMgr.getTopCtrl() ||
       (gFocusMgr.getMouseCapture() && !gFocusMgr.childHasMouseCapture(this)) ||
       (focus && focus!=mLaunchFocus.get() && !gFocusMgr.childHasKeyboardFocus(this)))
        return cancelLaunch();
    // Leave the completed command on screen for one beat. Use elapsed time,
    // since the decorative animation clock is clamped on slow frames.
    if(mMotion && mNow-mTypedAt<mTypeFor+.045f)return;
    const S32 id=mPending;
    mPending=none;
    mLaunchedAt=mNow;
    LLRect bounds;
    localRectToScreen(LLRect(0,statusHeight,llmin(228,mW),0),&bounds);
    const AeloAppearance::ScopedWindowOrigin origin(bounds);
    runAction(id);
    if(!mMotion || !mHint.empty())cancelLaunch();
}

void Hud::runAction(S32 id)
{
    if(id<destinations || id==Options)return choose(id);
    if(id==Close)
    {
        playTrace("back");
        closePage();
        return;
    }
    if(id==Tools || id==Find)
    {
        if(mPage!=Find)return choose(Find);
        mQuery->setFocus(true);
        return;
    }
    if(id==Home || id==Skyline)return city();
    if(id==ToggleExplorer)
    {
        mExplorer=!mExplorer;
        playTrace("select",0);
        return;
    }
    if(id==ScriptsFolder)
    {
        if(AurexaRLV::blocked("showinv"))return hint("Inventory unavailable");
        const auto folder=gInventory.findCategoryUUIDForType(LLFolderType::FT_LSL_TEXT);
        if(folder.isNull())return hint("Scripts folder unavailable");
        rememberTool(id);
        return open(full[Inventory],LLSD().with("folder",folder));
    }
    if(id==Code || id==Face)
    {
        if(id==Code)mCode=!mCode;
        else if(!mMotion)hint("Motion paused");
        mBurst=mTime;
        playTrace("glitch");
        return;
    }
    if(id==Enter)
    {
        world();
        mCode=false;
        if(mMotion)AeloTraceView::coverage=1.f;
        playTrace("travel");
        return;
    }
    // Enter on an unknown command and the palette's Run button both stay local.
    if(id==More && mPage==Find && paletteQuery().commandsOnly)
    {
        if(mMatches.empty())return hint("Unknown command. Try open.inventory()");
        return runAction(Item0+mResult-mFirstResult);
    }
    if(!(mPage==Options && id==Item0))playTrace("select",0);
    if(id==Account){world();LLAvatarActions::showProfile(gAgentID);return;}
    if(id==More)
    {
        if(mPage==Find)return open("aelo_search_everything",LLSD().with("query",paletteQuery().text));
        if(mPage==Options)return open("aelo_settings");
        if(mPage>=0 && mPage<destinations)return open(full[mPage]);
        return;
    }
    const S32 row=id-Item0;
    if(mPage==Find && row>=0 && row<resultRows && mFirstResult+row<S32(mMatches.size()))
    {
        const auto match=mMatches[mFirstResult+row];
        if(match.index==none)
        {
            if(match.page==Code)
            {
                if(mCity)return;
                closePage();
            }
            return requestTool(match.page);
        }
        choose(match.page);
        if(mPage!=match.page)return;
        mIndex=match.index/4*4;
        // A landmark result prompts for confirmation just like the Places panel.
        runAction(Item0+match.index%4);
    }
    else if(mPage==Options && row>=0 && row<=4)
    {
        if(row<3)
        {
            const bool value=!gSavedSettings.getBOOL(settings[row]);
            gSavedSettings.setBOOL(settings[row],value);
            if(!row)playTrace(value?"on":"off");
        }
        else if(row==3)gSavedSettings.setS32("AeloTraceSignal",(Style::signalIndex+1)%3);
        else open("aurexa_theme");
    }
    else if(mPage==Inventory && row>=0 && row<4 && !AurexaRLV::blocked("showinv"))
    {
        const auto folder=gInventory.findCategoryUUIDForType(folders[row]);
        if(folder.isNull())return hint("Folder unavailable");
        open(full[Inventory],LLSD().with("folder",folder));
    }
    else if(mPage==Chat && row>=0 && row<=S32(mChats.size()))
    {
        if(!row)return open(full[Chat],LLSD().with("aelo_tab","nearby_chat"));
        const LLUUID session=mChats[row-1].id;
        if(AurexaRLV::blocked("shownames") || !LLIMModel::instance().findIMSession(session))
            return hint("Conversation unavailable");
        world();
        if(auto* chat=LLFloaterIMSession::show(session))chat->setFocus(true);
        else open(full[Chat]);
    }
    else if(mPage==Looks || mPage==People || mPage==Places)
    {
        const auto& entries=mPage==Looks?mOutfits:mPage==People?mFriends:mPlaces;
        const S32 count=S32(entries.size());
        if(!count)return;
        const S32 step=mPage==Looks?1:4;
        if(id==Previous || id==Next)
        {
            const S32 pages=(count+step-1)/step;
            mIndex=((mIndex/step+pages+(id==Next?1:-1))%pages)*step;
            mConfirm.setNull();
            mOpen=mTime;
            return;
        }
        const S32 idx=mIndex+(id==Use?0:row);
        if(idx<0 || idx>=count)return;
        const auto entry=entries[idx];
        if(mPage==People)
        {
            if(AeloSidekickCollection::message(entry))world();
            else hint("Friend unavailable");
        }
        else if(mPage==Looks)
        {
            if(entry.id==mWorn)return;
            if(AeloSidekickCollection::wear(entry))hint("Check the outfit confirmation");
            else hint("Outfit unavailable");
        }
        else
        {
            auto* item=gInventory.getItem(entry.id);
            const auto trash=gInventory.findCategoryUUIDForType(LLFolderType::FT_TRASH);
            if(!item || item->getIsLinkType() || item->getType()!=LLAssetType::AT_LANDMARK ||
               item->getName()!=entry.name || item->getAssetUUID().isNull() || !gAgent.getRegion() ||
               (trash.notNull() && gInventory.isObjectDescendentOf(entry.id,trash)) ||
               gAgent.getTeleportState()!=LLAgent::TELEPORT_NONE || AurexaRLV::blocked("tplm") ||
               AurexaRLV::blocked("showloc") || AurexaRLV::blocked("showinv"))
                return hint("Teleport unavailable");
            const LLUUID asset=item->getAssetUUID();
            if(mConfirm!=entry.id || mNow>=mConfirmUntil)
            {
                mConfirm=entry.id;
                mConfirmUntil=mNow+5.;
                return;
            }
            world();
            playTrace("travel");
            gAgent.teleportViaLandmark(asset);
        }
    }
}

bool Hud::key(KEY key,MASK mask,bool repeated)
{
    if(mPending!=none && mask==MASK_NONE && !repeated && key==KEY_ESCAPE)
    {
        cancelLaunch();
        return true;
    }
    if(mask!=MASK_NONE || repeated || (mPress==Press::Idle && gFocusMgr.getKeyboardFocus() && !gFocusMgr.childHasKeyboardFocus(this)))
        return false;
    if(key==KEY_ESCAPE)
    {
        if(mPress!=Press::Idle)stopAim();
        else if(mPage!=none)activate(Close);
        else if(mCity)activate(Enter);
        else city();
    }
    else if(key=='/' && mPage!=Find && mPress==Press::Idle)
    {
        activate(Find);
        mOpeningSlash=true;
    }
    else if(mPage==Looks && (key==KEY_LEFT || key==KEY_RIGHT))
    {
        const S32 id=key==KEY_LEFT?Previous:Next;
        if(mButton[id]->getVisible())activate(id);
    }
    else return false;
    return true;
}

bool Hud::handleKeyHere(KEY key,MASK mask)
{
    if(mask==MASK_NONE && key==KEY_TAB && mPage==Find && mQuery->hasFocus() && !mMatches.empty())
    {
        const auto parsed=paletteQuery();
        const auto& match=mMatches[mResult];
        if(parsed.commandsOnly && match.index==none)
        {
            const auto completion=commandText(match.page);
            if(!completion.empty() && LLStringUtil::compareInsensitive(parsed.text,completion)!=0)
            {
                mQuery->setText(completion);
                mQuery->deselect();
                mQuery->setCursorToEnd();
                mHint.clear();
                mResult=0;
                search();
                layout();
                playTrace("select",0);
                return true;
            }
        }
    }
    // Bubble up from the editor so LLViewerInput marks the arrows handled
    // before it scans for avatar movement. Keep ordinary focus traversal.
    if(mask==MASK_NONE && mPage==Find && mQuery->hasFocus() && (key==KEY_UP || key==KEY_DOWN))
    {
        stopResultDrag();
        const S32 count=S32(mMatches.size());
        if(count>1)
        {
            selectResult((mResult+(key==KEY_UP?count-1:1))%count);
            playTrace("select",mResult%destinations);
        }
        return true;
    }
    return LLPanel::handleKeyHere(key,mask);
}

bool Hud::beginPress(Press source,S32 x,S32 y)
{
    if(mPress!=Press::Idle || !canAim() || gFocusMgr.getMouseCapture())return false;
    if(source!=Press::World)
    {
        gFocusMgr.setMouseCapture(this);
        if(gFocusMgr.getMouseCapture()!=this)return false;
        // Freeze this obstacle for the gesture. A chat resize must not move a
        // target out from under the pointer halfway through a slide.
        mChatAtPress=LLRect();
        auto* chat=LLFloaterReg::findInstance("nearby_chat");
        if(chat && chat->isInVisibleChain() && !chat->isMinimized() && chat->getParent()==gFloaterView)
            screenRectToLocal(chat->calcScreenRect(),&mChatAtPress);
    }
    cancelLaunch();
    mPress=source;
    mStartX=mX=x;mStartY=mY=y;
    mPressTimer.reset();
    AurexaAudio::reserveTraceClick();
    return true;
}
bool Hud::arm(const LLCoordGL& pos)
{
    inputPosition(pos);
    if(chromeAt(mX,mY))return false;
    return beginPress(Press::World,mX,mY);
}
bool Hud::releaseTap(const LLCoordGL& pos,bool worldRelease)
{
    if(mPress!=Press::World || mFan)return false;
    inputPosition(pos);
    const bool valid=worldRelease && canAim() && !gFocusMgr.getMouseCapture();
    const bool held=readyToOpen();
    // A slow frame can contain the entire slide. LLToolPie has already
    // processed the physical release, so do not synthesize another one here.
    if(valid && held)aim();
    const S32 destination=mPick;
    const bool tap=valid && !held && travelSquared()<=dragSlop*dragSlop;
    stopAim();
    if(destination!=none)activate(destination);
    return tap;
}
void Hud::openFan()
{
    if(mPress==Press::World)
    {
        // Only a world press went through LLToolPie. End its pending click
        // exactly once, then take over the physical release for the fan.
        const auto screen=gViewerWindow->getCurrentMouse();
        LLToolPie::getInstance()->handleMouseUp(screen.mX,screen.mY,MASK_NONE);
        if(gFocusMgr.getMouseCapture()){stopAim();return;}
        gFocusMgr.setMouseCapture(this);
    }
    if(gFocusMgr.getMouseCapture()!=this){stopAim();return;}
    mFan=true;
    mOpen=mTime;
    playTrace("focus");
}
void Hud::aim()
{
    const S32 rx=llclamp(mW/2-54,1,175);
    const S32 ry=llmin(llmax(1,mH/2-54),llclamp(ll_round(mH*.27f),114,162));
    mAimX=llclamp(mStartX,rx+52,llmax(rx+52,mW-rx-52));
    mAimY=llclamp(mStartY,ry+54,llmax(ry+54,mH-ry-54));
    // Keep the bottom two labels above the launcher and out of its dead zone.
    if(hudPress())mAimY=llmax(mAimY,llmin(ry+140,mH-ry-54));
    if(hudPress() && !mChatAtPress.isEmpty())
    {
        const auto& r=mChatAtPress;
        const S32 span=rx+52,rise=ll_round(.78f*ry)+56;
        if(r.mLeft<mAimX+span && r.mRight>mAimX-span && r.mBottom<mAimY+rise && r.mTop>mAimY-rise)
        {
            if(r.mTop+2*rise<=mH)mAimY=r.mTop+rise;
            else if(r.mRight+2*span<=mW)mAimX=r.mRight+span;
        }
    }
    // The terminal uses the visible hub. A world flick uses its original
    // press direction even if the fan shifts away from a screen edge.
    const F32 x=F32(mX-(hudPress()?mAimX:mStartX)),y=F32(mY-(hudPress()?mAimY:mStartY));
    const bool cancel=travelSquared()<=19*19 ||
        (std::abs(mX-mAimX)<17 && std::abs(mY-mAimY)<17);
    for(S32 i=0;i<destinations;++i)
        put(i,mAimX+ll_round(dx[i]*rx),mAimY+ll_round(dy[i]*ry),84,88);
    F32 best=0.f;
    S32 next=none;
    for(S32 i=0;!cancel && i<destinations;++i)
    {
        if(hit(i)){next=i;break;}
        if(hudPress() && (std::abs(x)>rx || std::abs(y)>ry))continue;
        const F32 score=x*dx[i]+y*dy[i];
        if(score>best){best=score;next=i;}
    }
    if(next!=mPick && next!=none)playTrace("select",next);
    mPick=next;
}


void Hud::layoutWorkspace()
{
    const S32 y=mH-titleHeight/2, side=rail();
    const bool expandable=canExpand();
    const S32 brand=wideExplorer()?side:expandable?156:mW>=640?112:84;
    put(Home,54,y,108,44);
    if(mW<640)put(Home,40,y,80,44);
    if(expandable)put(ToggleExplorer,brand-24,y,40,40);
    put(Account,mW-27,y,42,42);
    put(Options,mW-72,y,40,40);
    const S32 mode=mW>=720?128:40;
    put(Code,mW-102-mode/2,y,mode,36);
    const S32 end=mBox[Code].mLeft-12;
    S32 begin=brand+12;
    if(mW>=720)
    {
        put(Scene,brand+74,y,148,titleHeight);
        begin=mBox[Scene].mRight+12;
    }
    // Reserve tab slots before there is any history. Opening a tool must not
    // shift the search field under the user's pointer.
    const S32 slots=mW>=1520?2:mW>=1130?1:0;
    begin+=slots*tabWidth;
    const S32 width=llclamp(end-begin,36,390);
    put(Find,llclamp(mW/2,begin+width/2,llmax(begin+width/2,end-width/2)),y,width,34);
    if(mBox[Scene].getWidth())
    {
        S32 edge=mBox[Scene].mRight;
        for(S32 id=Recent0;id<Recent0+slots;++id)
        {
            if(mRecent[id-Recent0]==none || edge+tabWidth+10>mBox[Find].mLeft)break;
            put(id,edge+tabWidth/2,y,tabWidth,titleHeight);
            edge+=tabWidth;
        }
    }

    const S32 top=mH-titleHeight;
    const S32 step=wideExplorer()?38:llclamp((top-statusHeight-6)/7,24,46);
    S32 row=top-(wideExplorer()?86:step/2+3);
    for(S32 id:explorerRows)
    {
        if(wideExplorer() && (id==WorldMap || id==People))row-=36;
        put(id,side/2,row,side-12,step-2);
        row-=step;
    }
    if(wideExplorer())
    {
        const S32 space=mBox[Chat].mBottom-15-statusHeight;
        const S32 sky=llmin(side,space>=inspectorHeight+minSky?space-inspectorHeight:space);
        if(sky>=minSky)mBox[Skyline]=LLRect(0,statusHeight+sky,side,statusHeight);
    }
    const S32 terminal=wideExplorer()?side:mW<480?52:158;
    put(Tools,terminal/2,statusHeight/2,terminal,statusHeight);
    put(Messages,mW-46,statusHeight/2,92,statusHeight);
    const S32 edge=mW>=960?mW-326:mW>=760?mW-226:mBox[Messages].mLeft;
    // The launcher is a separate cell. The terminal keeps its complete
    // click, hold and slide target even when the explorer is folded.
    const S32 start=terminal+(mW>=640?104:40);
    mBox[Location]=LLRect(start,statusHeight,llmin(edge,start+310),0);
}

void Hud::layout()
{
    mBox={};
    const S32 x=mW/2, y=mH/2;
    const bool tight=compact();
    const S32 pad=tight?10:26;
    if(mFan)aim();
    else
    {
        if(mCity)
        {
            const S32 width=llclamp(mW/5,110,186);
            const S32 height=llclamp(mH/8,52,86);
            if(!sheet() || mW>=760)
            {
                for(S32 i=0;i<destinations;++i)
                {
                    const S32 n=i%3;
                    S32 inset=ll_round(mW*(n==1?.115f:.224f));
                    if(sheet())inset=llmin(inset,ll_round(mW*.24f)-width/2-4);
                    inset=llmax(inset,width/2+5);
                    put(i,i<3?inset:mW-inset,ll_round(mH*(.776f-.217f*n)),width,height);
                    // The illuminated rooftop itself is a second route to the
                    // same tool. Keep it out of the central sheet's hit area.
                    if(!sheet() && mW>=760 && mH>=540)
                        put(Roof0+i,ll_round(mW*roofX[i]),ll_round(mH*(1.f-roofY[i])),44,34);
                }
            }
            if(!sheet())
            {
                put(Face,x,ll_round(mH*.68f),llmin(mW/4,ll_round(mH*.27f)),ll_round(mH*.34f));
                put(Enter,x,ll_round(mH*.17f),llmin(208,mW/3),tight?40:48);
                put(Account,pad+88,pad+24,176,48);
                put(Options,mW-pad-56,pad+20,112,40);
                put(Find,mW-pad-71,mH-pad-20,142,40);
            }
        }
        else
        {
            layoutWorkspace();
        }
        if(sheet())
        {
            const S32 width=llmin(568,mW>=760?ll_round(.48f*mW):mW-26);
            const S32 height=llmin(mH-20,llclamp(ll_round(mH*.68f),354,482));
            const S32 leftInset=dockedPanel()?rail():0;
            mPanel=centered(x+leftInset/2,y,width,height);
            const S32 mid=mPanel.getCenterX();
            const S32 top=mPanel.mTop,bottom=mPanel.mBottom;
            put(Close,mPanel.mRight-36,top-34,42,42);
            put(More,mPanel.mRight-98,bottom+31,156,40);
            if(mPage==Find)
            {
                const auto field=centered(mid,top-88,width-44,36);
                if(mQuery->getRect()!=field)mQuery->setShape(field);
                const S32 step=llmin(60,(height-176)/resultRows);
                for(S32 i=0;i<resultRows && mFirstResult+i<S32(mMatches.size());++i)
                    put(Item0+i,mid,top-112-step/2-i*step,width-44,step-5);
            }
            else if(mPage==Looks && !mOutfits.empty())
            {
                const S32 start=mid+8;
                put(Previous,start+22,y-13,44,40);
                put(Next,start+74,y-13,44,40);
                put(Use,start+(width/2-28)/2,y-66,width/2-28,42);
            }
            else
            {
                const bool list=mPage==People || mPage==Places;
                const S32 count=mPage==People?S32(mFriends.size()):S32(mPlaces.size());
                const S32 rows=list?llclamp(count-mIndex,0,4):mPage==Options?5:
                    mPage==Chat?1+S32(mChats.size()):mPage==Inventory?4:0;
                const S32 step=llmin(63,(height-132)/llmax(1,rows));
                for(S32 i=0;i<rows;++i)put(Item0+i,mid,top-70-step/2-i*step,width-44,step-5);
                if(list && count>4)
                {
                    put(Previous,mPanel.mLeft+40,bottom+31,40,40);
                    put(Next,mPanel.mLeft+86,bottom+31,40,40);
                }
            }
        }
    }
    const F32 progress=assembly();
    const S32 scan=progress<1.f?Style::scanY(mPanel,progress):0;
    for(S32 i=0;i<Count;++i)
    {
        // A row becomes usable as soon as its whole hit area is visible.
        const bool behindScan=progress<1.f && i>=More && i<=Use && mBox[i].mBottom<scan;
        const bool visible=!mFan && !behindScan &&
            mBox[i].getWidth()>0 && (mCity || !sheet() ||
            dockedPanel() || (i>=Close && i<=Use));
        if(visible && mButton[i]->getRect()!=mBox[i])mButton[i]->setShape(mBox[i]);
        if(mButton[i]->getVisible()!=visible)mButton[i]->setVisible(visible);
    }
}

void Hud::tick(const LLCoordGL& mouse,bool covered,bool fresh)
{
    const F64 now=LLFrameTimer::getElapsedSeconds();
    const F32 dt=mNow>0.?llclamp(F32(now-mNow),0.f,.075f):0.f;
    mNow=now;
    mX=mouse.mX;mY=mouse.mY;
    if(mW!=getRect().getWidth() || mH!=getRect().getHeight())stopAim();
    mW=getRect().getWidth();mH=getRect().getHeight();
    Style::signalIndex=llclamp(gSavedSettings.getS32("AeloTraceSignal"),0,2);
    mSignal=Style::accent();
    mHold=gSavedSettings.getBOOL("AeloTraceHold");
    const bool focused=gFocusMgr.getAppHasFocus();
    if(mResultDrag && (!focused || !gViewerWindow->getLeftMouseDown() ||
       gFocusMgr.getMouseCapture()!=this || gFocusMgr.getTopCtrl() || LLModalDialog::activeCount()))stopResultDrag();
    mMotion=gSavedSettings.getBOOL("AeloTraceMotion") && AeloAppearance::tokens.premiumMotion &&
        !AeloAppearance::tokens.reduceMotion && !AeloHudPack::reduceDockMotion();
    Style::moving=mMotion;
    const F32 elapsed=focused && mMotion?dt:0.f;
    mTime+=elapsed;
    if(fresh || mAccount!=gAgentID)
    {
        cancelLaunch();
        mAccount=gAgentID;
        mRecent.fill(none);
        mPeek=none;
        mCity=true;
        mCode=false;
        stopAim();
        closePage();
        mSummon=mTime;
        mPlace.reset();
        mRow=-1;
        playTrace("on");
    }
    advanceLaunch();
    // What is read in the city has been read: it isn't announced again later.
    if(mPlace.step(now,dt))
    {
        mRow+=2;
        if(signClear())playTrace("arrive");
        else mPlace.age=SignatureRest::Arrival::stay;
    }
    if(mPress!=Press::Idle)
    {
        // Actual click dispatch already tested UI coverage, including transparent
        // floaters. A bounding rectangle is only useful for idle hover feedback.
        const bool worldPending=mPress==Press::World && !mFan;
        if(!canAim() || !gViewerWindow->getLeftMouseDown() ||
           (gKeyboard && gKeyboard->currentMask(true)!=MASK_NONE) ||
           (!worldPending && gFocusMgr.getMouseCapture()!=this) ||
           (worldPending && (gFocusMgr.getMouseCapture() ||
            LLToolMgr::instance().getCurrentTool()!=LLToolPie::getInstance())))stopAim();
        // Resolve the deadline before testing motion. The first slide often
        // arrives on the same frame as the hold, especially at a low frame rate.
        else if(!mFan && readyToOpen())openFan();
        else if(worldPending && travelSquared()>dragSlop*dragSlop)stopAim();
    }
    if((mPage==People && AurexaRLV::blocked("shownames")) ||
       (mPage==Places && AurexaRLV::blocked("showloc")) ||
       ((mPage==Places || mPage==Inventory || mPage==Looks) && AurexaRLV::blocked("showinv")))closePage();
    if(!mChats.empty() && AurexaRLV::blocked("shownames"))mChats.clear();
    if(mPage==Find && (AurexaRLV::blocked("shownames") || AurexaRLV::blocked("showloc") ||
                       AurexaRLV::blocked("showinv")))search();
    if(now>=mRefresh){refresh();mRefresh=now+1.;}
    layout();
    const S32 previous=mHover;
    mHover=none;
    const bool overBar=focused && !covered && mButton[Item3]->getVisible() && resultBar().hit(mX,mY);
    if(overBar!=mResultBarHot){mResultBarHot=overBar;dirtyRect();}
    const F32 blend=mMotion?1.f-std::exp(-elapsed*15.f):1.f;
    for(S32 i=0;i<Count;++i)
    {
        if(focused && !covered && !mFan && !mResultDrag && mButton[i]->getVisible() && hit(i))mHover=i>=Roof0?i-Roof0:i;
    }
    for(S32 i=0;i<Count;++i)
    {
        const bool illuminated=mFan?mPick==i:hot(i) || (i<destinations && mButton[Roof0+i]->hasFocus());
        mHeat[i]+=((illuminated?1.f:0.f)-mHeat[i])*blend;
    }
    if(mHover!=previous && mHover>=0 && mHover<destinations && !fresh)playTrace("select",mHover);
    const bool peek=mEcho==none && !hasPanel() && !mFan && !covered && focused && mPress==Press::Idle &&
        (mHover==ScriptsFolder || (mHover>=0 && mHover<destinations));
    if(peek)
    {
        if(mPeek!=mHover || mExitAt>=0.f)mPeekAt=mTime;
        mPeek=mHover;
        mExitAt=-1.f;
    }
    else if(mPeek!=none)
    {
        if(mExitAt<0.f)mExitAt=mTime;
        if(!mMotion || !focused || covered || hasPanel() || mFan || mTime-mExitAt>.115f)mPeek=none;
    }
    mLook+=(unit(F32(mX)/llmax(1,mW))-.5f-mLook)*blend;
    mTilt+=(unit(F32(mY)/llmax(1,mH))-.5f-mTilt)*blend;
    const F32 target=mCode && !mCity?1.f:0.f;
    auto& coverage=AeloTraceView::coverage;
    if(!mMotion || mCity)coverage=target;
    else coverage+=llclamp(target-coverage,-elapsed*1.55f,elapsed*1.55f);
    AeloTraceView::seconds=mTime;
    AeloTraceView::signal=Style::signalIndex;
}

#include "llaelotracepaint.inc"
#include "llaelotracepanel.inc"

void Hud::draw()
{
    if(mW<1 || mH<1)return;
    if(mCity)cityPaint();
    else
    {
        if(AeloTraceView::coverage>0.f && !AeloTraceView::rendered)
        {
            gl_rect_2d(getLocalRect(),night%(.75f*AeloTraceView::coverage));
            rain(AeloTraceView::coverage,true);
        }
        if(mFan)fanPaint();
        else
        {
            worldPaint();
            if(dockedPanel())
            {
                gl_rect_2d(LLRect(rail(),mH-titleHeight,mW,statusHeight),night%.5f);
            }
            else if(sheet())gl_rect_2d(getLocalRect(),night%.53f);
        }
    }
    AeloTraceView::rendered=false;
    if(signClear())PlaceSigns::trace(mPlace,(rail()+mW)/2,mH-titleHeight-14,llmin(760,mW-rail()-28),mRow,mSignal,mMotion);
    if(sheet())assemblePanel();
    if(mEcho!=none)terminalEcho();
    if(!mHint.empty() && mNow<mHintUntil)
    {
        const auto r=centered(mW/2,32,llmin(320,mW-12),38);
        Style::plate(r,mSignal,night,1.f);
        textAt(mHint,mW/2,32,r.getWidth()-16,ink,1.f,true,true);
    }
    LLPanel::draw();
}
} // namespace TraceCity

void Orbit::sleepTrace()
{
    if(!mTraceActive)return;
    if(mPage==Page::Tools)show(Page::None);
    mTrace->sleep();
    mTrace->setVisible(false);
    mTraceActive=false;
    mLayoutDirty=true;
    mNextSnapshot=0.;
    mHudTheme.clear();
    AeloNearbyRibbon::setCalm(false);
}

bool Orbit::updateTrace(const LLCoordGL& mouse)
{
    if(AeloHudPack::active() || !AeloNativePremium::isTrace(AurexaGlass::premiumStyle()))
    {
        sleepTrace();
        mTraceReturning=false;
        return false;
    }
    const bool first=!mTraceActive;
    if(!mTrace)
    {
        LLPanel::Params p;
        p.name("TRACE");
        p.rect(getLocalRect());
        p.mouse_opaque(false);
        mTrace=new TraceCity::Hud(p);
        addChildInBack(mTrace);
    }
    if(first)
    {
        if(mSidekick && mBotProjected)LLFloaterReg::hideInstance("aelo_sidekick");
        mSidekick=false;
        stopVoice();
        if(gFocusMgr.getMouseCapture()==this)gFocusMgr.setMouseCapture(nullptr);
        mHeld=KEY_NONE;
        show(Page::None);
        sRoleplayInBar=false;
        AeloNearbyRibbon::setCalm(true);
        mTraceActive=true;
        mTrace->setVisible(true);
    }
    for(auto* child:*getChildList())
        if(child!=mTrace && child->getVisible() && !launcherChild(child) && !dynamic_cast<LLChicletBar*>(child))child->setVisible(false);
    const S32 w=getRect().getWidth(),h=getRect().getHeight();
    mTrace->tick(mouse,pointerCoveredAt(mouse.mX,mouse.mY),first && !mTraceReturning);
    // A conversation icon can otherwise steal the close button or a fan
    // destination on short windows. Restore its normal order in the world.
    if(mTrace->overlayOpen())
    {
        if(getChildList()->front()!=mTrace)sendChildToFront(mTrace);
    }
    else if(getChildList()->back()!=mTrace)sendChildToBack(mTrace);
    const S32 inset=mTrace->workspaceInset();
    mManaged={};
    mManaged.actions={0,0,w,TraceCity::statusHeight};
    mManaged.chiclets={llmax(4,w-194),h-112,w-12,h-82};
    mManaged.walk={llmax(4,w/2-92),86,w/2+92,152};
    mManaged.chat={inset+12,54,llmin(inset+422,w-12),llmin(h-80,482)};
    mNoticeZone={llmax(8,w-372),llmax(8,h-470),w-12,h-114};
    mTraceReturning=false;
    return true;
}
