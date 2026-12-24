// SPDX-License-Identifier: LGPL-2.1-only
// Wild Card is a child of the live HUD. Nine animals live in the cards and a
// hare deals them. The place where a card lies takes the click, however high
// its animal jumps.
namespace WildCard
{
using AeloAppearance::rgb;
using AurexaAudio::playSignature;
using Icon = AeloIcons::Icon;
using Entry = AeloSidekickCollection::Entry;
enum Control : S32
{
    Inventory, Outfits, Camera, Chat, Places,
    Profile, Location, Talk, Sound, Options, Deck, Fold, Hand0, Hand1, Hand2, Hand3, Hand4, PinTools,
    Wallet, Inbox,
    LeftClose, LeftBack, LeftNext, LeftRow,
    RightClose=LeftRow+6, RightBack, RightNext, RightRow, PinRow=RightRow+6, Count=PinRow+6
};
constexpr const char* titles[] = {
    "Inventory", "Outfits", "Camera", "Chat", "Places", "My profile",
    "Current region and landmarks", "Microphone", "Card sounds", "Wild Card settings",
    "All tools", "Fold hand", "First hand", "Second hand", "Third hand", "Fourth hand", "Fifth hand", "Pin tools to your hand",
    "L$ balance · buy L$", "Conversations and unread messages"
};
static_assert(sizeof(titles)/sizeof(titles[0])==LeftClose);
constexpr S32 none=-1;
constexpr S32 handSize=5;
constexpr S32 pinLimit=4*handSize;
static_assert(Hand4-Hand0==pinLimit/handSize);
constexpr S32 perPage=6;
constexpr S32 base[] = {LeftClose,RightClose};
constexpr const char* finishes[] = {"Garnet","Emerald","Onyx","Midnight"};
const auto gold=rgb(0xf4d28f);
const auto cream=rgb(0xfff2cf);
const auto shadow=rgb(0x08080a);
const auto garnet=rgb(0x8b1826);
F32 unit(F32 t) { return llclamp(t,0.f,1.f); }
F32 smooth(F32 t) { t=unit(t);return t*t*(3.f-2.f*t); }

void label(const std::string& text,S32 x,S32 y,S32 space,const LLColor4& color,
           F32 size=1.f,bool left=false,bool display=false)
{
    if(space<6 || text.empty())return;
    const auto* font=display?LLFontGL::getFont(LLFontDescriptor("AurexaCafe","Medium",LLFontGL::BOLD))
                            :LLFontGL::getFontSansSerifBold();
    print(utf8str_to_wstring(text),x,y,color,space,size,left?LLFontGL::LEFT:LLFontGL::HCENTER,font,true);
}
void plate(const LLRect& r,F32 radius,const LLColor4& fill)
{
    if(!r.isEmpty())AurexaProfileDraw::rounded(r,radius,fill,fill);
}

#include "llaelowildcardcourt.inc"

// Where a card lies. Its hit surface is this place, turned as the card is.
struct Card
{
    F32 x=0.f,y=0.f,w=0.f,h=0.f,angle=0.f;
    bool contains(S32 px,S32 py) const
    {
        const F32 c=std::cos(angle),s=std::sin(angle);
        const F32 a=std::abs((px-x)*c+(py-y)*s),b=std::abs((py-y)*c-(px-x)*s);
        return w>1.f && a<w*.49f && b<h*.495f;
    }
    LLRect bounds() const {return centered(ll_round(x),ll_round(y),ll_round(.96f*w),ll_round(.97f*h));}
    Spot spot(F32 more=1.f) const {return {x,y,angle,more*w/CW,more*h/CH};}
};
// The nine court tools have an animal of their own. Every other tool borrows
// one from its family.
S32 courtier(const RPToolCatalog::Tool& tool)
{
    static constexpr std::pair<std::string_view,S32> own[]={
        {"classic_inventory",0},{"aurexa_rp_inventory",0},{"aelo_inventory_sort",0},{"aurexa_packer",0},{"aurexa_shop",0},{"marketplace",0},{"rp_creator_stores",0},
        {"appearance",1},{"aelo_outfit_catalog",1},{"aelo_wear_favorites",1},{"aurexa_decorate",1},{"aurexa_stickers",1},
        {"snapshot",2},{"snapshot_native",2},{"aelo_photo_session",2},{"aelo_flycam",2},{"aurexa_pose",2},
        {"chat",3},{"nearby_chat",3},{"voice_controls",3},{"notification_well_window",3},{"places",4},{"destinations",4},{"aelo_go_to",4},
        {"aurexa_environment",5},{"aelo_weather",5},{"aelo_events",5},{"people",6},{"aelo_together",6},{"aelo_whos_nearby",6},{"aelo_friends_only",6},
        {"minimap",7},{"aelo_land_estate",7},{"aurexa_creator",7},{"build",0},{"aurexa_graphics",8},{"aurexa_experience",8},{"aurexa_theme",8},{"aelo_volume_mixer",8},{"aelo_now_playing",8}};
    for(const auto& [id,animal]:own)if(id==tool.id)return animal;
    using Group=RPToolCatalog::Group;
    const S32 turn=S32(&tool-RPToolCatalog::tools.data())%3;
    static constexpr S32 day[]={6,4,0},lens[]={2,8,5},craft[]={7,0,8},story[]={3,4,1},friends[]={6,3,5};
    return tool.group==Group::Camera?lens[turn]:tool.group==Group::Create?craft[turn]:tool.group==Group::Roleplay?story[turn]:
        tool.group==Group::Social?friends[turn]:day[turn];
}
// A card on its way through the air.
struct Thrown
{
    F32 t,time,x0,y0,x1,y1,arc,size,spin;
    std::function<void()> end;
};
struct Later {F32 at;std::function<void()> act;};
// One of the five places in the hand, and the animal that lives there now.
struct Seat
{
    Actor actor;
    Spring go{9.5f,.72f},lift{13.f,.55f},turn{12.f,.62f},kick{18.f,.30f};
    F32 act=0.f,did=-9.f;
    S32 hand=0;
};

struct Window
{
    struct Row
    {
        Icon icon;
        std::string text,detail;
        std::function<void()> action;
        const RPToolCatalog::Tool* pin;
    };
    S32 id=none,offset=0,visible=0;
    F32 opened=0.f;
    LLRect area;
    std::string title,caption;
    std::vector<Row> rows;
    void add(Icon icon,const std::string& text,std::function<void()> fn,const std::string& detail={},
             const RPToolCatalog::Tool* pin=nullptr)
    {
        rows.push_back({icon,text,detail,std::move(fn),pin});
    }
};
#include "llaelowildcardpocket.inc"
#include "llaelowildcarddealer.h"

class Hud final : public LLPanel
{
    friend class Dealer;
    Theatre mArt;
    Air mAir;
    Pocket* mPocket=nullptr;
    Dealer* mDealer=nullptr;
    S32 mPair=none;
    F64 mPairSince=0.,mDeckDown=0.;
    bool mHoldDeck=false;
    S32 mergeTarget(S32 x,S32 y) const;
    void trackPair(S32 x,S32 y);
    using Launch=std::function<bool(const std::string&,bool)>;
    Launch mRun;
    LLButton* mButton[Count]{};
    LLRect mBox[Count]{};
    Window mWindow[2];
    RPToolCatalog::Group mGroup=RPToolCatalog::Group::All;
    std::array<S32,handSize> mOrder{{0,1,2,3,4}},mStack{{0,1,2,3,4}};
    // The first hand is permanent. Extra hands contain only stable catalog
    // entries, never user supplied commands, targets or floater parameters.
    std::vector<const RPToolCatalog::Tool*> mExtras;
    S32 mHand=0;
    Card mCards[handSize]{};
    Seat mSeat[handSize];
    // The dealer, his deck, the seal that folds the hand and the coins above.
    Actor mHare;
    Spring mRise{11.f,.5f},mPack{20.f,.3f},mMoon{9.f,.7f},mCoin[4]{{13.f,.45f},{13.f,.45f},{13.f,.45f},{13.f,.45f}};
    std::vector<Thrown> mThrown;
    std::vector<Later> mLater;
    std::vector<std::string> mNames;
    LLUUID mUser;
    enum class Room { Full, Middle, Small } mRoom=Room::Full;
    LLVector2 mHareAt,mDeckAt,mCoinAt,mCandleAt;
    F32 mK=1.f;
    S32 mWidth=0,mHeight=0,mBack=0,mBottom=0,mUnread=0,mHover=none,mDrag=none,mFront=0,mCrowd=0,mLast=none;
    S32 mStartX=0,mStartY=0,mX=0,mY=0;
    F32 mClock=0.f,mSize=0.f,mHeading=0.f,mHoverAt=0.f,mSlots[handSize]{},mHeat[Count]{};
    F32 mHareBusy=0.f,mAmbient=0.f,mMoved=0.f,mThrewAt=-9.f,mLean=0.f,mFlash=0.f,mFlashX=0.f,mFlashY=0.f;
    F64 mNow=0.,mRefresh=0.,mHintUntil=0.;
    bool mFolded=false,mMotion=false,mDark=false,mVoice=false,mNarrow=false,mCompact=false,mQuiet=false,mSelf=false,mLaugh=false;
    std::string mRegion,mHint;
    SignatureRest::Arrival mPlace;
    void hint(const std::string& s) {mHint=s;mHintUntil=mNow+2.5;}
    void stopVoice()
    {
        if(mVoice)mRun("speak",true);
        mVoice=false;
    }
    void cancelDrag()
    {
        if(mDrag!=none)mSeat[mDrag].go.x=llmin(mSeat[mDrag].go.x,.9f);
        mDrag=mPair=none;mHoldDeck=false;
        if(gFocusMgr.getMouseCapture()==this)gFocusMgr.setMouseCapture(nullptr);
    }
    S32 hands() const {return 1+(S32(mExtras.size())+handSize-1)/handSize;}
    S32 slotOf(S32 id) const {return S32(std::find(mOrder.begin(),mOrder.end(),id)-mOrder.begin());}
    const RPToolCatalog::Tool* extraIn(S32 hand,S32 id) const
    {
        const S32 pos=(hand-1)*handSize+slotOf(id);
        return hand>0 && pos>=0 && pos<S32(mExtras.size())?mExtras[pos]:nullptr;
    }
    const RPToolCatalog::Tool* extra(S32 id) const {return extraIn(mHand,id);}
    // The animal on a card, or none where a tool can still be pinned.
    S32 animal(S32 hand,S32 id) const
    {
        if(!hand)return id;
        const auto* tool=extraIn(hand,id);
        return tool?courtier(*tool):none;
    }
    bool pinned(const RPToolCatalog::Tool* tool) const
    {
        return std::find(mExtras.begin(),mExtras.end(),tool)!=mExtras.end();
    }
    static std::string shortName(const RPToolCatalog::Tool& tool)
    {
        // As much of the name as a card has room for. The tooltip has it all.
        const std::string title=tool.title;
        if(title.size()<=10)return title;
        std::string brief=dockCaption(tool.id);
        if(brief.size()<=10)return brief;
        if(const auto cut=title.find_first_of("&/,(");cut!=std::string::npos && cut>3)
        {
            brief=title.substr(0,title.find_last_not_of(' ',cut-1)+1);
            if(brief.size()<=10)return brief;
        }
        return brief.substr(0,brief.find(' '));
    }
    // A hand is called after the family most of its tools come from.
    static std::vector<std::string> handNames(const std::vector<const RPToolCatalog::Tool*>& pins)
    {
        using Group=RPToolCatalog::Group;
        std::vector<std::string> names{"Everyday"};
        for(S32 from=0;from<S32(pins.size());from+=handSize)
        {
            std::map<Group,S32> votes;
            for(S32 i=from;i<llmin(from+handSize,S32(pins.size()));++i)++votes[pins[i]->group];
            auto best=votes.begin();
            for(auto i=votes.begin();i!=votes.end();++i)if(i->second>best->second)best=i;
            const auto group=best->first;
            std::string name=group==Group::Camera?"Photo":group==Group::Create?"Creator":group==Group::Roleplay?"Story":group==Group::Social?"Social":"Handy";
            const S32 same=S32(std::count_if(names.begin(),names.end(),[&](const std::string& n){return n.compare(0,name.size(),name)==0;}));
            names.push_back(same?name+" "+std::to_string(same+1):name);
        }
        return names;
    }
    void cardTips()
    {
        mNames=handNames(mExtras);
        for(S32 i=0;i<=pinLimit/handSize;++i)
            if(i<S32(mNames.size()))mButton[Hand0+i]->setToolTip(mNames[i]+" hand");
        for(S32 id=0;id<handSize;++id)
        {
            const auto* tool=extra(id);
            std::string tip;
            if(tool)tip=std::string(tool->title)+" · flick up to open · drag to move · right-click to unpin";
            else if(mHand)tip="Choose a tool and click its star";
            else if(id==Camera)tip="Photo Studio · full camera and capture settings";
            else tip=std::string(titles[id])+" · flick up to open · drag to move · right-click for the full window";
            mButton[id]->setToolTip(tip);
        }
    }

    // What happens a moment from now. Without motion it happens at once.
    void after(F32 seconds,std::function<void()> act)
    {
        if(mMotion)mLater.push_back({mClock+seconds,std::move(act)});
        else act();
    }
    void pose(S32 to,F32 hold=0.f,F32 kick=1.f)
    {
        mHare.set(to,mMotion,kick);
        mHareBusy=mClock+hold;
    }
    void flash(F32 x,F32 y,F32 strength){if(mMotion){mFlash=strength;mFlashX=x;mFlashY=y;}}
    // An animal comes out of its card and plays its part.
    void perform(S32 id,bool big,F32 hold)
    {
        auto& seat=mSeat[id];
        const S32 who=animal(seat.hand,id);
        if(who==none || !mMotion || seat.go.x<.9f)return;
        if(mClock-seat.did>.5f)
        {
            seat.did=mClock;
            const auto& c=mCards[id];
            mAir.burst(who,c.x,c.y+(big?58.f:30.f)*mK,mK,big);
            if(who==2)flash(c.x-14.f*mK,c.y+(big?46.f:18.f)*mK,big?1.f:.6f);
        }
        seat.actor.set(1,mMotion);
        seat.actor.lean.v+=Air::any(-40,40);
        seat.act=mClock+hold;
    }
    void turnFaces()
    {
        for(S32 i=0;i<handSize;++i)after(i*.05f,[this,id=mOrder[i]]{mSeat[id].turn.x+=F_TWO_PI;});
    }
    void opening(bool heard);
    void riffle()
    {
        if(!mMotion || mRoom==Room::Small)return;
        for(S32 i=0;i<11;++i)after(i*.05f,[this]{
            mThrown.push_back({0.f,.36f,mHareAt.mV[VX]+16.f*mK,64.f*mK,mHareAt.mV[VX]+112.f*mK,118.f*mK,52.f*mK,.164f,1.f,{}});});
    }
    // The five come off the deck face down, land, and turn over one by one.
    void dealOut(F32 first,F32 step,bool sound)
    {
        for(auto& seat:mSeat)seat.hand=mHand;
        if(!mMotion)
        {
            for(auto& seat:mSeat){seat.go.put(mFolded?0.f:1.f);seat.turn.put(0.f);seat.actor=Actor();}
            if(sound)playSignature("deal");
            return;
        }
        for(auto& seat:mSeat){seat.go.put(0.f);seat.turn.put(F_PI);seat.actor.pose=0;seat.act=0.f;}
        if(sound)after(first,[]{playSignature("deal");});
        for(S32 i=0;i<handSize;++i)
        {
            const S32 id=mOrder[i];
            after(first+i*step,[this,id,i]{mSeat[id].go.to=1.f;mPack.v-=3.f;mHare.lean.v+=70.f;pose(i%2?3:2,.3f,.7f);});
            after(first+i*step+.34f,[this,id]{mSeat[id].turn.to=0.f;mSeat[id].kick.v+=2.f;mAir.sparks(mCards[id].x,mCards[id].y+60.f*mK,4,mK,20,70);});
            after(first+i*step+.64f,[this,id]{mSeat[id].actor.hop();});
        }
        after(first+1.1f,[this]{pose(6,1.2f);});
    }
    // Everything back in the deck.
    void gather()
    {
        mLater.clear();mThrown.clear();
        pose(4,.9f);
        for(S32 i=0;i<handSize;++i)
        {
            const S32 id=mOrder[i];
            if(!mMotion){mSeat[id].go.put(0.f);continue;}
            after(i*.045f,[this,id]{mSeat[id].turn.to=F_PI;});
            after(i*.045f+.09f,[this,id]{mSeat[id].go.to=0.f;});
        }
    }
    void redeal(bool mix)
    {
        const bool out=mSeat[0].go.x>.3f;
        if(out)gather();
        if(mix){playSignature("shuffle");after(.12f,[this]{riffle();});}
        dealOutLater(out?(mix?.72f:.46f):.05f,mix?.08f:.06f);
    }
    void dealOutLater(F32 wait,F32 step)
    {
        if(!mMotion){dealOut(0.f,step,true);return;}
        after(wait,[this,step]{dealOut(0.f,step,true);});
    }
    // He throws a card at yours, and yours turns over once and opens.
    void throwAt(S32 id)
    {
        const S32 who=animal(mHand,id);
        if(who==none)return;
        if(!mMotion || mClock-mThrewAt<.15f){playSignature("select",who);return;}
        mThrewAt=mClock;
        playSignature("throw");
        pose(3,.8f,.8f);mHare.lean.v+=130.f;
        const auto& c=mCards[id];
        const bool here=mRoom!=Room::Small;
        const auto land=[this,id,who]{
            playSignature("select",who);
            auto& seat=mSeat[id];
            // One whole turn, and it ends face up.
            if(seat.turn.to<.1f){seat.turn.x+=F_TWO_PI;seat.kick.v+=5.f;}
            seat.did=-9.f;perform(id,true,2.2f);
            mAir.sparks(mCards[id].x,mCards[id].y+30.f*mK,16,mK,80,240);};
        mThrown.push_back({0.f,.16f,here?mHareAt.mV[VX]+130.f*mK:F32(mWidth/2),here?150.f*mK:-30.f,c.x,c.y+20.f*mK,(70.f+slotOf(id)*16.f)*mK,.19f,3.f,land});
    }
    void selectHand(S32 index)
    {
        cancelDrag();
        const S32 next=(index+hands())%hands();
        const bool same=next==mHand && !mFolded;
        mHand=next;
        if(mFolded)
        {
            gSavedSettings.setBOOL("AeloWildCardFolded",false);
            mFolded=false;
            mButton[Fold]->setToolTip(std::string("Fold hand"));
        }
        mHover=none;
        cardTips();
        if(!same)redeal(false);
    }
    void saveExtras()
    {
        std::string value;
        for(const auto* tool:mExtras)
        {
            if(!value.empty())value+=' ';
            value+=tool->id;
        }
        gSavedSettings.setString("AeloWildCardExtras",value);
    }
    void togglePin(const RPToolCatalog::Tool* tool)
    {
        if(!tool)return;
        const auto it=std::find(mExtras.begin(),mExtras.end(),tool);
        if(it!=mExtras.end())
        {
            mExtras.erase(it);
            if(mHand>=hands())selectHand(hands()-1);
            else {cardTips();playSignature("off");}
            hint(std::string(tool->title)+" unpinned");
        }
        else
        {
            if(S32(mExtras.size())>=pinLimit)return hint("20 cards pinned · unpin one first");
            mExtras.push_back(tool);
            if(mHand!=hands()-1 || mFolded)selectHand(hands()-1);
            else {cardTips();playSignature("chip");mSeat[mOrder[(mExtras.size()-1)%handSize]].turn.x+=F_TWO_PI;}
            hint(std::string(tool->title)+" · Hand "+std::to_string(mHand+1));
        }
        saveExtras();
    }
    void readHand()
    {
        const auto value=gSavedSettings.getString("AeloWildCardOrder");
        auto sorted=value;
        std::sort(sorted.begin(),sorted.end());
        for(S32 i=0;i<handSize;++i)
        {
            mOrder[i]=sorted=="01234"?value[i]-'0':i;
            mSlots[mOrder[i]]=F32(i-2);
        }
        mHand=0;
        mExtras.clear();
        std::istringstream input(gSavedSettings.getString("AeloWildCardExtras"));
        std::string name;
        while(S32(mExtras.size())<pinLimit && input>>name)
            if(const auto* tool=RPToolCatalog::find(name);tool && !pinned(tool))mExtras.push_back(tool);
        cardTips();
    }
    void saveHand()
    {
        std::string value;
        for(S32 id:mOrder)value.push_back(char('0'+id));
        gSavedSettings.setString("AeloWildCardOrder",value);
    }
    void moveCard(S32 id,S32 to)
    {
        if(mHand)
        {
            if(!extra(id) || to<0 || to>=handSize)return;
            const S32 firstSlot=(mHand-1)*handSize;
            auto start=mExtras.begin()+firstSlot;
            auto from=start+slotOf(id);
            auto target=start+llmin(to,S32(mExtras.size())-firstSlot-1);
            if(target==from)return;
            if(target<from)std::rotate(target,from,from+1);
            else std::rotate(from,from+1,target+1);
            saveExtras();
            cardTips();
            playSignature("flick");
            return;
        }
        auto first=mOrder.begin();
        const auto from=std::find(first,mOrder.end(),id);
        if(from==mOrder.end() || to<0 || to>=handSize || first+to==from)return;
        if(first+to<from)std::rotate(first+to,from,from+1);
        else std::rotate(from,from+1,first+to+1);
        saveHand();
        playSignature("flick");
    }
    void newHand(bool shuffle)
    {
        if(mHand && shuffle)
        {
            const S32 start=(mHand-1)*handSize;
            for(S32 i=llmin(handSize,S32(mExtras.size())-start)-1;i>0;--i)
                std::swap(mExtras[start+i],mExtras[start+ll_rand(i+1)]);
            saveExtras();
        }
        else
        {
            mHand=0;
            for(S32 i=0;i<handSize;++i)mOrder[i]=i;
            if(shuffle)for(S32 i=handSize-1;i>0;--i)std::swap(mOrder[i],mOrder[ll_rand(i+1)]);
            saveHand();
        }
        cardTips();
        mButton[Fold]->setToolTip(std::string("Fold hand"));
        gSavedSettings.setBOOL("AeloWildCardFolded",false);
        mFolded=false;
        redeal(shuffle);
    }
    bool open(S32 id) const {return mWindow[0].id==id || mWindow[1].id==id;}
    void close(S32 side)
    {
        mWindow[side]=Window{};
        if(mFront==side)mFront=1-side;
    }
    void openFloater(const std::string& name,const LLSD& key=LLSD())
    {
        close(mFront);
        if(!mQuiet)playSignature("open");
        LLFloaterReg::showInstance(name,key,true);
    }
    void run(const std::string& name)
    {
        if(!mRun(name,false)){ hint("This tool is currently unavailable");return; }
        close(mFront);
        if(!mQuiet)playSignature(name=="snapshot"?"shutter":"open");
    }
    void show(S32 id,bool refresh=false);
    void populate(Window& window);
    void activate(S32 id);
    void play(S32 id)
    {
        if(id<0 || id>=Count)return;
        // A card answers with its animal's own voice.
        const bool card=id<handSize && !(!mHand && open(id));
        if(card)throwAt(id);
        const bool quiet=mQuiet;
        mQuiet=card && animal(mHand,id)!=none;
        playCard(id);
        mQuiet=quiet;
    }
    void playCard(S32 id)
    {
        if(!mHand || id>=handSize)activate(id);
        else if(const auto* tool=extra(id))run(tool->id);
        else if(!open(Deck))activate(Deck);
    }
    void layout(F32 dt);
    void stage(F32 dt);
    void paintDealer();
    void paintCards();
    void paintSeat(S32 id);
    void paintHints();
    void paintPills();
    void paintTop();
    void paintWindow(S32 side);
    void paintAir();
    Face faceOf(S32 hand,S32 id) const;
    S32 hit(S32 x,S32 y) const
    {
        for(S32 side:{mFront,1-mFront})
        {
            if(!mWindow[side].area.pointInRect(x,y))continue;
            if(!side)for(S32 i=PinRow;i<Count;++i)if(mBox[i].pointInRect(x,y))return i;
            for(S32 i=base[side];i<base[side]+3+perPage;++i)
                if(mBox[i].pointInRect(x,y))return i;
            return none;
        }
        for(S32 id=Profile;id<=Inbox;++id)if(mBox[id].pointInRect(x,y))return id;
        if(!mFolded)
        {
            // The card under the pointer also keeps the strip it rose into.
            if(mHover>=0 && mHover<handSize && !mBox[mHover].isEmpty())
            {
                Card up=mCards[mHover];
                up.y+=mMotion?24.f*mK:0.f;
                if(up.contains(x,y) && y>mCards[mHover].y)return mHover;
            }
            for(auto i=mStack.rbegin();i!=mStack.rend();++i)
                if(!mBox[*i].isEmpty() && mCards[*i].contains(x,y))return *i;
        }
        return none;
    }
    bool inside(S32 x,S32 y) const
    {
        return mWindow[0].area.pointInRect(x,y)||mWindow[1].area.pointInRect(x,y);
    }
public:
    Hud(const LLPanel::Params& p,Launch launch) : LLPanel(p),mRun(std::move(launch))
    {
        setFollowsAll();
        setFocusRoot(true);
        for(S32 i=0;i<Count;++i)
        {
            const S32 item=(i-LeftClose)%(perPage+3);
            const std::string name=i<LeftClose?titles[i]:i>=PinRow?"Pin or unpin":item==0?"Close":item==1?"Previous":
                item==2?"Next":"Option "+std::to_string(item-2);
            mButton[i]=headerHitControl(*this,name,[this,i]{play(i);},false);
            mButton[i]->setVisible(false);
        }
        mButton[Talk]->setMouseDownCallback([this](LLUICtrl*,const LLSD&){mVoice=mRun("speak",false);});
        mButton[Talk]->setMouseUpCallback([this](LLUICtrl*,const LLSD&){stopVoice();});
        mButton[Talk]->setToolTip(std::string("Talk · right-click for voice settings"));
        mButton[Sound]->setToolTip(std::string("Card sounds · right-click for the volume mixer"));
        mButton[Deck]->setToolTip(std::string("Click for the Dealer’s Table · hold for all tools · right-click to shuffle"));
        mPocket=Pocket::attach(*this,mArt);
        LLPanel::Params dealer;
        dealer.name("Dealer's Table");dealer.rect(getLocalRect());dealer.mouse_opaque(false);
        mDealer=new Dealer(dealer,*this);
        addChild(mDealer);
        cardTips();
    }
    void sleep()
    {
        cancelDrag();
        stopVoice();
        mDealer->sleep();mPocket->sleep();
        close(0);close(1);
        mHover=none;mHint.clear();mHintUntil=0.;
        mNow=0.;
        mLater.clear();mThrown.clear();mAir.all.clear();
    }
    void settings(){activate(Options);}
    bool overlayOpen() const {return mDealer->active() || mWindow[0].id!=none || mWindow[1].id!=none;}
    S32 height() const {return mBottom;}
    LLRect voiceBox() const {return mBox[Talk];}
    // Tools dropped on this HUD: where they sit in its artwork, and how each is painted.
    void toolSeats(S32 places,std::vector<LLRect>& seats) const;
    void drawToolSeat(const LLRect& seat,const std::string& title,AeloIcons::Icon glyph,const AeloToolSeat::Face& face);
    LLRect allToolsBox() const
    {
        if(overlayOpen() || mBox[Options].isEmpty())return {};
        auto box=mBox[Options];
        box.translate(box.getCenterX()-mBox[Sound].getCenterX(),0);
        return box;
    }
    void drawAllTools(const LLRect& box,bool over,bool down);
    // The corner where he sits stays free, even while the hand is folded.
    S32 cornerEnd() const {return mRoom==Room::Full?ll_round(205.f*mK):mBottom;}
    bool key(KEY key,MASK mask,bool repeated);
    bool handleKeyHere(KEY code,MASK mask) override
    {
        return key(code,mask,false)||LLPanel::handleKeyHere(code,mask);
    }
    bool handleMouseDown(S32 x,S32 y,MASK mask) override;
    bool handleMouseUp(S32 x,S32 y,MASK mask) override;
    bool handleHover(S32 x,S32 y,MASK mask) override;
    bool handleRightMouseDown(S32 x,S32 y,MASK mask) override;
    bool handleDoubleClick(S32 x,S32 y,MASK mask) override
    {
        if(mDealer->active() || mDealer->handles(x,y))return mDealer->handleDoubleClick(x,y,mask);
        if(hit(x,y)!=none || inside(x,y))return true;
        return LLPanel::handleDoubleClick(x,y,mask);
    }
    bool handleScrollWheel(S32 x,S32 y,S32 clicks) override
    {
        if(mDealer->active())return mDealer->handleScrollWheel(x,y,clicks);
        if(mDealer->handles(x,y))return mDealer->handleScrollWheel(x,y,clicks);
        if(mPocket->handles(x,y))return LLPanel::handleScrollWheel(x,y,clicks);
        for(S32 side:{0,1})if(mWindow[side].area.pointInRect(x,y))
        {
            const S32 id=base[side]+(clicks>0?2:1);
            if(clicks && !mBox[id].isEmpty())activate(id);
            return true;
        }
        const S32 id=hit(x,y);
        if(hands()>1 && clicks && mDrag==none && ((id>=0 && id<handSize) || (id>=Hand0 && id<=PinTools)))
        {
            selectHand(mHand+(clicks>0?1:-1));
            return true;
        }
        return LLPanel::handleScrollWheel(x,y,clicks);
    }
    void onMouseCaptureLost() override
    {
        if(mDrag!=none)mSeat[mDrag].go.x=llmin(mSeat[mDrag].go.x,.9f);
        mDrag=mPair=none;mHoldDeck=false;LLPanel::onMouseCaptureLost();
    }
    void tick(const LLCoordGL& mouse,bool covered,bool fresh);
    void draw() override;
};

#include "llaelowildcarddealer.inc"

void Hud::show(S32 id,bool refresh)
{
    if((id==Inventory || id==Outfits) && AurexaRLV::blocked("showinv"))return hint("Inventory is hidden");
    if(id==Places && AurexaRLV::blocked("showloc"))return hint("Location is hidden");
    const S32 side=(id==Options || id==Chat || id==Places)?1:0;
    auto& w=mWindow[side];
    if(!refresh && w.id==id)
    {
        close(side);
        playSignature("close");
        return;
    }
    if(mNarrow)close(1-side);
    mFront=side;
    const F32 started=w.opened;
    w=Window{};
    w.id=id;
    w.opened=refresh?started:mClock;
    if(id==Deck && !refresh)mGroup=RPToolCatalog::Group::All;
    populate(w);
    if(!refresh && !mQuiet)playSignature("open");
}

void Hud::populate(Window& w)
{
    w.title=titles[w.id];w.caption="THE WILD COURT";
    auto folder=[this](LLFolderType::EType kind)
    {
        if(!gInventory.isInventoryUsable() || AurexaRLV::blocked("showinv"))return hint("Inventory unavailable");
        const auto target=gInventory.findCategoryUUIDForType(kind);
        if(target.isNull())return hint("Folder unavailable");
        openFloater("aelo_inventory_flow",LLSD().with("folder",target));
    };
    if(w.id==Options)
    {
        w.title="Table options";
        w.add(Icon::Moon,"Card faces",[this]{
            mDark=!mDark;
            AurexaThemePalette::setWildCardDark(mDark);
            turnFaces();
            show(Options,true);
            playSignature("flick");
        },mDark?"Midnight":"Ivory");
        w.add(Icon::Palette,"Card backs",[this]{
            mBack=(mBack+1)%Backs;
            gSavedSettings.setS32("AeloWildCardBack",mBack);
            show(Options,true);
            playSignature("flick");mPack.v+=6.f;
        },finishes[mBack]);
        w.add(Icon::Speaker,"Card sounds",[this]{activate(Sound);},
            gSavedSettings.getBOOL("AeloWildCardSounds")?"On":"Off");
        w.add(Icon::Sparkles,"Motion",[this]{
            const bool next=!gSavedSettings.getBOOL("AeloWildCardMotion");
            gSavedSettings.setBOOL("AeloWildCardMotion",next);
            show(Options,true);
            playSignature(next?"on":"off");
        },gSavedSettings.getBOOL("AeloWildCardMotion")?"Full":"Reduced");
        w.add(Icon::Sort,"Shuffle hand",[this]{newHand(true);});
        w.add(Icon::Restore,"Reset first hand",[this]{newHand(false);});
        w.add(Icon::Settings,"Viewer settings",[this]{openFloater("aelo_settings");});
        w.add(Icon::Palette,"Themes & appearance",[this]{openFloater("aurexa_theme");});
    }
    else if(w.id==Deck)
    {
        using Group=RPToolCatalog::Group;
        const auto browse=[this](Group group){
            mGroup=group;
            show(Deck,true);
            playSignature("chip");
        };
        if(mGroup!=Group::All)
        {
            w.caption="ALL TOOLS";
            for(const auto& section:RPToolCatalog::sections)
                if(section.group==mGroup)w.title=section.title;
            w.add(Icon::Back,"Back to all tools",[browse]{browse(Group::All);});
            for(const auto& item:RPToolCatalog::tools)
            {
                if(item.group!=mGroup || !toolAvailable(item.id))continue;
                const std::string name=item.id;
                w.add(AeloHaloIcons::forTool(name),item.title,[this,name]{run(name);},{},&item);
            }
            return;
        }
        w.caption="BUILD A HAND";
        w.add(Icon::Sparkles,"Dealer’s Table",[this]{mDealer->enter();},"Combine cards");
        w.add(Icon::Home,"Everyday & appearance",[browse]{browse(Group::Everyday);});
        w.add(Icon::Photo,"Camera & graphics",[browse]{browse(Group::Camera);});
        w.add(Icon::Build,"Creator tools & building",[browse]{browse(Group::Create);});
        w.add(Icon::Roleplay,"Roleplay & inventory",[browse]{browse(Group::Roleplay);});
        w.add(Icon::Shop,"Social & Decoration Shop",[browse]{browse(Group::Social);});
        w.add(Icon::People,"People & groups",[this]{openFloater("aelo_people");},{},RPToolCatalog::find("people"));
        w.add(Icon::Search,"Search everything",[this]{openFloater("aelo_search_everything");});
        w.add(Icon::Bell,"Notifications",[this]{openFloater("notification_well_window");},{},RPToolCatalog::find("notification_well_window"));
        w.add(Icon::Palette,"Themes & appearance",[this]{openFloater("aurexa_theme");},{},RPToolCatalog::find("aurexa_theme"));
        w.add(Icon::Settings,"Viewer settings",[this]{openFloater("aelo_settings");},{},RPToolCatalog::find("preferences"));
        w.add(Icon::Map,"World map",[this]{
            if(AurexaRLV::blocked("showworldmap") || AurexaRLV::blocked("showloc"))return hint("Map unavailable");
            openFloater("world_map");
        });
        for(S32 i=0;i<handSize;++i)
        {
            constexpr Icon icons[]={Icon::Folder,Icon::Outfit,Icon::Photo,Icon::Chat,Icon::Pin};
            w.add(icons[i],titles[i],[this,i]{close(0);activate(i);});
        }
    }
    else if(w.id==Profile)
    {
        w.caption="MEMBER";
        LLAvatarName avatar;
        if(LLAvatarNameCache::get(gAgentID,&avatar))w.title=avatar.getDisplayName();
        w.add(Icon::Profile,"My profile",[this]{close(0);LLAvatarActions::showProfile(gAgentID);});
        w.add(Icon::Shop,"Buy L$",[this]{close(0);LLBuyCurrencyHTML::openCurrencyFloater();},
              gStatusBar && !gSavedSettings.getBOOL("ObscureBalanceInStatusBar")?
                  "L$ "+std::to_string(gStatusBar->getBalance()):"L$ ••••");
        w.add(Icon::Image,"Snapshots",[folder]{folder(LLFolderType::FT_SNAPSHOT_CATEGORY);});
        w.add(Icon::People,"Friends & groups",[this]{openFloater("aelo_people");});
        w.add(Icon::Pin,"My landmarks",[this]{show(Places);});
        w.add(Icon::Speaker,"Volume mixer",[this]{openFloater("aelo_volume_mixer");});
        w.add(Icon::Settings,"Viewer settings",[this]{openFloater("aelo_settings");});
    }
    else if(w.id==Inventory)
    {
        w.caption="COLLECTION";
        w.add(Icon::FolderOpen,"Open inventory",[this]{openFloater("aelo_inventory_flow");});
        w.add(Icon::Outfit,"Clothing",[folder]{folder(LLFolderType::FT_CLOTHING);});
        w.add(Icon::Package,"Objects & accessories",[folder]{folder(LLFolderType::FT_OBJECT);});
        w.add(Icon::Profile,"Body parts",[folder]{folder(LLFolderType::FT_BODYPART);});
        w.add(Icon::Image,"Snapshots",[folder]{folder(LLFolderType::FT_SNAPSHOT_CATEGORY);});
        w.add(Icon::Star,"Favorites",[folder]{folder(LLFolderType::FT_FAVORITE);});
    }
    else if(w.id==Outfits)
    {
        w.caption="SAVED LOOKS";
        w.add(Icon::Outfit,"Outfits & appearance",[this]{openFloater("appearance");});
        const auto current=LLAppearanceMgr::instance().getBaseOutfitUUID();
        for(const auto& look:AeloSidekickCollection::outfits())
            w.add(Icon::Outfit,look.name,[this,look]{
                if(LLAppearanceMgr::instance().getBaseOutfitUUID()==look.id)return hint("Already wearing this outfit");
                if(!AeloSidekickCollection::wear(look))hint("Outfit unavailable");
                else close(0);
            },look.id==current?"Wearing":"Wear");
    }
    else if(w.id==Chat)
    {
        w.caption="MESSAGES";
        w.add(Icon::Chat,"All conversations",[this]{openFloater("im_container");});
        w.add(Icon::Nearby,"Nearby chat",[this]{openFloater("im_container",LLSD().with("aelo_tab","nearby_chat"));});
        auto* list=LLFloaterIMContainer::findInstance();
        if(!list || !LLIMModel::instanceExists() || AurexaRLV::blocked("shownames"))return;
        auto& model=LLIMModel::instance();
        std::vector<Entry> sessions;
        for(const auto& [id,item]:list->aeloConversations())
            if(item && id.notNull() && model.findIMSession(id))sessions.push_back({id,item->getDisplayName()});
        std::stable_sort(sessions.begin(),sessions.end(),[&](const Entry& a,const Entry& b)
            {return model.getNumUnread(a.id)>model.getNumUnread(b.id);});
        for(const auto& session:sessions)
        {
            const S32 count=model.getNumUnread(session.id);
            w.add(Icon::Chat,session.name,[this,id=session.id]{
                if(AurexaRLV::blocked("shownames") || !LLIMModel::instanceExists() ||
                    !LLIMModel::instance().findIMSession(id))return hint("Conversation unavailable");
                close(1);
                if(auto* chat=LLFloaterIMSession::show(id))chat->setFocus(true);
                else LLFloaterReg::showInstance("im_container");
            },count>0?std::to_string(count)+" new":"");
        }
    }
    else if(w.id==Places)
    {
        w.caption="LANDMARKS";
        w.add(Icon::Pin,"Places & landmarks",[this]{openFloater("places");});
        w.add(Icon::Discover,"Go to…",[this]{run("aelo_go_to");});
        if(AurexaRLV::blocked("showinv") || !gInventory.isInventoryUsable())return;
        // Read direct favorites only. Opening a card never walks or fetches the
        // inventory tree. Leave teleport permission and confirmation to Places.
        const auto parent=gInventory.findCategoryUUIDForType(LLFolderType::FT_FAVORITE);
        if(parent.isNull())return;
        LLInventoryModel::cat_array_t* children=nullptr;
        LLInventoryModel::item_array_t* items=nullptr;
        gInventory.getDirectDescendentsOf(parent,children,items);
        if(items)for(const auto& item:*items)
        {
            if(!item || item->getIsLinkType() || item->getType()!=LLAssetType::AT_LANDMARK)continue;
            w.add(Icon::Star,item->getName(),[this,id=item->getUUID(),parent]{
                const auto* current=gInventory.getItem(id);
                if(!current || current->getParentUUID()!=parent || current->getType()!=LLAssetType::AT_LANDMARK ||
                   AurexaRLV::blocked("showloc") || AurexaRLV::blocked("showinv"))return hint("Landmark unavailable");
                close(1);
                LLFloaterSidePanelContainer::showPanel("places",LLSD().with("type","landmark").with("id",id));
            });
            if(w.rows.size()>=42)break;
        }
    }
}

void Hud::activate(S32 id)
{
    if(!getVisible() || id<0 || id>=Count)return;
    if(id==Camera)
    {
        // Same native Snapshot Studio as the viewer command, with the entire
        // camera, lighting, pose and export workspace.
        run("snapshot");
    }
    else if(id==Fold)
    {
        cancelDrag();
        mFolded=!mFolded;mCoin[3].v+=9.f;
        gSavedSettings.setBOOL("AeloWildCardFolded",mFolded);
        if(mFolded){close(0);close(1);gather();playSignature("fold");}
        else {mLater.clear();dealOut(.05f,.07f,true);}
        mButton[Fold]->setToolTip(std::string(mFolded?"Deal hand":"Fold hand"));
    }
    else if(id==Sound)
    {
        const bool next=!gSavedSettings.getBOOL("AeloWildCardSounds");
        gSavedSettings.setBOOL("AeloWildCardSounds",next);
        playSignature(next?"on":"off");
        if(open(Options))show(Options,true);
    }
    else if(id==Talk)
    {
        if(!LLVoiceClient::getInstance()->voiceEnabled())openFloater("chat_voice");
    }
    else if(id>=PinRow)
    {
        const auto& w=mWindow[0];
        const S32 index=w.offset+id-PinRow;
        if(w.id==Deck && index<S32(w.rows.size()))togglePin(w.rows[index].pin);
    }
    else if(id==Wallet){playSignature("chip");mAir.puff(Coin,F32(mBox[Wallet].getCenterX()),F32(mBox[Wallet].getCenterY()),14,1.f,[](Flying& f,S32){f.fall=520;});LLBuyCurrencyHTML::openCurrencyFloater();}
    else if(id==Inbox)
    {
        playSignature("sleeve");
        mAir.puff(Bird,F32(mBox[Inbox].getCenterX()),F32(mBox[Inbox].getCenterY()),5,1.f,[](Flying& f,S32){f.vx=Air::any(-120,-20);f.vy=Air::any(-60,-10);f.fall=0;f.life=2.f;});
        const bool quiet=mQuiet;mQuiet=true;show(Chat);mQuiet=quiet;
    }
    else if(id==Location)
    {
        playSignature("travel");
        const bool quiet=mQuiet;mQuiet=true;show(Places);mQuiet=quiet;
    }
    else if(id==PinTools)show(Deck);
    else if(id>=Hand0 && id<=Hand4)selectHand(id-Hand0);
    else if(id<LeftClose)show(id);
    else
    {
        const S32 side=id>=RightClose?1:0;
        mFront=side;
        auto& w=mWindow[side];
        if(w.id==none)return;
        const S32 action=id-base[side];
        if(action==0){close(side);playSignature("close");}
        else if(action==1 || action==2)
        {
            if(w.visible>0)
            {
                const S32 step=action==1?-w.visible:w.visible;
                w.offset=llclamp(w.offset+step,0,((S32(w.rows.size())-1)/w.visible)*w.visible);
                playSignature("chip");
            }
        }
        else
        {
            const S32 row=w.offset+action-3;
            if(row<S32(w.rows.size()))
            {
                // The action may replace or close this very window.
                const auto fn=w.rows[row].action;
                fn();
            }
        }
    }
    if(getVisible())layout(0.f);
}

bool Hud::key(KEY code,MASK mask,bool repeated)
{
    if(mDealer->active())return mDealer->key(code,mask,repeated);
    if(code==KEY_ESCAPE && mHoldDeck){cancelDrag();return true;}
    if(repeated || (gFocusMgr.getKeyboardFocus() && !gFocusMgr.childHasKeyboardFocus(this)))return false;
    if(code==KEY_ESCAPE && mask==MASK_NONE)
    {
        if(mDrag!=none)cancelDrag();
        else if(overlayOpen())activate(base[mFront]);
        else return false;
        return true;
    }
    // Never take movement or chat shortcuts while the world owns the keyboard.
    if(!gFocusMgr.childHasKeyboardFocus(this))return false;
    if(mask==MASK_NONE && code=='F'){activate(Fold);return true;}
    if(mask==MASK_NONE && code>='1' && code<='5'){play(mOrder[code-'1']);return true;}
    if(mask==MASK_NONE && hands()>1 && (code==KEY_LEFT || code==KEY_RIGHT || code==KEY_HOME))
    {
        selectHand(code==KEY_HOME?0:mHand+(code==KEY_LEFT?-1:1));
        return true;
    }
    if(mask==MASK_SHIFT && (code==KEY_LEFT || code==KEY_RIGHT))
        for(S32 i=0;i<handSize;++i)if(mButton[mOrder[i]]->hasFocus())
        {
            moveCard(mOrder[i],i+(code==KEY_LEFT?-1:1));return true;
        }
    return false;
}

bool Hud::handleMouseDown(S32 x,S32 y,MASK mask)
{
    if(mDealer->active() || mDealer->handles(x,y) || mPocket->handles(x,y))return LLPanel::handleMouseDown(x,y,mask);
    const S32 id=hit(x,y);
    if(id==Deck)
    {
        AurexaAudio::reserveSignatureClick();
        mHoldDeck=true;mDeckDown=LLFrameTimer::getElapsedSeconds();
        gFocusMgr.setMouseCapture(this);return true;
    }
    if(id==none)
    {
        if(inside(x,y))return true;
        if(overlayOpen()){close(0);close(1);layout(0.f);return true;}
        return false;
    }
    AurexaAudio::reserveSignatureClick();
    if(id<handSize)
    {
        mDrag=id;mStartX=mX=x;mStartY=mY=y;
        gFocusMgr.setMouseCapture(this);
        return true;
    }
    return LLPanel::handleMouseDown(x,y,mask);
}
bool Hud::handleMouseUp(S32 x,S32 y,MASK mask)
{
    if(mHoldDeck)
    {
        const bool held=LLFrameTimer::getElapsedSeconds()-mDeckDown>=.48;
        cancelDrag();
        if(hit(x,y)==Deck && gFocusMgr.getAppHasFocus() && !LLModalDialog::activeCount() && !gFocusMgr.getTopCtrl())
        {
            if(held)activate(Deck);else mDealer->enter();
        }
        return true;
    }
    if(mDrag==none)return LLPanel::handleMouseUp(x,y,mask) || inside(x,y);
    const S32 id=mDrag,dx=x-mStartX,dy=y-mStartY;
    trackPair(x,y);
    const S32 pair=mPair!=none && LLFrameTimer::getElapsedSeconds()-mPairSince>=.22?mPair:none;
    cancelDrag();
    if(!gFocusMgr.getAppHasFocus() || LLModalDialog::activeCount() || gFocusMgr.getTopCtrl())return true;
    if(pair!=none){mDealer->enter(0,mDealer->tool(id),mDealer->tool(pair));return true;}
    if(std::abs(dx)<9 && std::abs(dy)<9)
    {
        const AeloAppearance::ScopedWindowOrigin origin(mButton[id]->calcScreenRect());
        play(id);
    }
    else if(dy>llmax(22.f,mSize*.26f) && dy>std::abs(dx))
    {
        const AeloAppearance::ScopedWindowOrigin origin(mButton[id]->calcScreenRect());
        if(mHand || !open(id))play(id);
    }
    else if(std::abs(dx)>mSize*.34f && std::abs(dx)>std::abs(dy))
        moveCard(id,llclamp(ll_round((x-mWidth*.5f)/(113.f*mK))+2,0,4));
    else if(!mHand && dy<-.24f*mSize && open(id))activate(id);
    return true;
}
bool Hud::handleHover(S32 x,S32 y,MASK mask)
{
    if(mDealer->active() || (mDrag==none && (mPocket->handles(x,y) || mDealer->handles(x,y))))
        return LLPanel::handleHover(x,y,mask);
    if(mDrag!=none)trackPair(x,y);
    if(mDrag!=none || hit(x,y)!=none)
    {
        mX=x;mY=y;
        gViewerWindow->setCursor(UI_CURSOR_HAND);
        return true;
    }
    return inside(x,y) || LLPanel::handleHover(x,y,mask);
}
bool Hud::handleRightMouseDown(S32 x,S32 y,MASK mask)
{
    if(mDealer->active() || mDealer->handles(x,y))return mDealer->handleRightMouseDown(x,y,mask);
    if(mDrag!=none || mHoldDeck){cancelDrag();return true;}
    const S32 id=hit(x,y);
    if(id==Talk)openFloater("chat_voice");
    else if(id==Sound)openFloater("aelo_volume_mixer");
    else if(id==Deck)newHand(true);
    else if(mHand && id>=0 && id<handSize)togglePin(extra(id));
    else if(id==Inventory || id==Outfits || id==Chat || id==Places)
    {
        if((id==Inventory || id==Outfits) && AurexaRLV::blocked("showinv"))return true;
        if(id==Places && AurexaRLV::blocked("showloc"))return true;
        openFloater(id==Inventory?"aelo_inventory_flow":id==Outfits?"appearance":id==Chat?"im_container":"places");
    }
    else return inside(x,y)||LLPanel::handleRightMouseDown(x,y,mask);
    return true;
}

void Hud::layout(F32 dt)
{
    if(mWidth<=0 || mHeight<=0)return;
    std::fill_n(mBox,Count,LLRect{});
    mNarrow=mWidth<700;
    mCompact=mWidth<850 || mHeight<590;
    if(mNarrow && mWindow[1-mFront].id!=none)close(1-mFront);
    const F32 w=F32(mWidth),h=F32(mHeight),cx=.5f*w;
    // One unit of the plan is one unit of the interface. A low or narrow window
    // makes everything a little smaller, then the parts beside the hand move.
    const F32 usual=llclamp(h/760.f,.42f,1.f);
    mRoom=w>=llmax(1180.f*usual,2.f*(llmax(459.f*usual,415.f*usual+34.f)+llmax(90.f,96.f*usual)+10.f))?Room::Full:w>=713.f?Room::Middle:Room::Small;
    mK=mRoom==Room::Full?usual:mRoom==Room::Middle?llmin(usual,w/990.f):llclamp(llmin(usual,w/644.f),.42f,1.f);
    mSize=118.f*mK;
    const F32 k=mK,above=224.f*k;
    const bool small=mRoom==Room::Small;
    const auto box=[](F32 x,F32 y,F32 a,F32 b){return centered(ll_round(x),ll_round(y),ll_round(a),ll_round(b));};

    const F32 step=w<1000.f?50.f:58.f,d=step-10.f,edge=w<1000.f?31.f:50.f;
    for(S32 i=0;i<3;++i)mBox[Talk+i]=box(w-edge-(3-i)*step,h-40.f,d,d);
    const F32 brand=llmin(182.f,mBox[Talk].mLeft-28.f);
    if(brand>48.f)mBox[Profile]=box(14.f+.5f*brand,h-38.f,brand,brand*.32f);
    const F32 plaque=llmin(346.f,w-24.f);
    const bool beside=cx-.5f*plaque>brand+20.f && cx+.5f*plaque<mBox[Talk].mLeft-6.f;
    mBox[Location]=box(cx,beside?h-44.f:h-112.f,.92f*plaque,72.f*plaque/346.f);
    const F32 purse=F32(mBox[Location].mLeft-mBox[Profile].mRight);
    if(beside && purse>=66.f)mBox[Wallet]=purse>=192.f?box(mBox[Profile].mRight+22.f+83.f,h-39.f,166,42):box(mBox[Profile].mRight+32.f,h-39.f,46,42);
    if(beside && mBox[Talk].mLeft-mBox[Location].mRight>=76)mBox[Inbox]=box(mBox[Talk].mLeft-40.f,h-39.f,60,46);

    mHareAt.set(cx-425.f*k,-3.f*k);
    mDeckAt.set(small?46.f*k+6.f:cx-329.f*k,small?above+8.f:2.f*k);
    mCoinAt.set(small?w-46.f*k-6.f:cx+415.f*k,small?above+8.f:0.f);
    mCandleAt.set(cx+341.f*k,4.f*k);
    if(!small || !overlayOpen())
    {
        mBox[Deck]=box(mDeckAt.mV[VX],mDeckAt.mV[VY]+52.f*k,76.f*k,108.f*k);
        mBox[Fold]=box(mCoinAt.mV[VX],mCoinAt.mV[VY]+43.f*k,74.f*k,84.f*k);
    }
    mBottom=mFolded?8:ll_round(above)+4;
    if(!small || (!mFolded && !overlayOpen()))
    {
        const S32 rows=hands()+1;
        for(S32 i=0;i<rows;++i)
        {
            const S32 id=i<hands()?Hand0+i:S32(PinTools);
            if(small)
            {
                const F32 pitch=llmin(42.f,(w-190.f*k-24.f)/rows);
                mBox[id]=box(cx+(i-.5f*(rows-1))*pitch,above+18.f,pitch-4.f,26.f);
            }
            else
            {
                const F32 tall=llmax(21.f,24.f*k),up=(mRoom==Room::Full?14.f:112.f)*k;
                const F32 broad=llmax(90.f,96.f*k);
                mBox[id]=box(cx+(mRoom==Room::Full?llmax(459.f*k,415.f*k+34.f)+.5f*broad:415.f*k),up+(rows-1-i)*(tall+5.f),broad,tall);
            }
        }
        if(small)mBottom+=34;
    }

    const F32 ease=mMotion?1.f-std::exp(-dt*16.f):1.f;
    for(S32 i=0;i<handSize;++i)
    {
        const S32 id=mOrder[i];
        auto& slot=mSlots[id];
        slot+=(i-2.f-slot)*ease;
        mCards[id]={cx+slot*113.f*k,(129.f-6.4f*slot*slot)*k,CW*k,CH*k,-slot*9.5f*DEG};
        if(!mFolded)mBox[id]=mCards[id].bounds();
        mStack[i]=id;
    }
    const S32 active=mDrag!=none?mDrag:mHover;
    if(active>=0 && active<handSize)
    {
        auto found=std::find(mStack.begin(),mStack.end(),active);
        std::rotate(found,found+1,mStack.end());
    }
    const S32 half=mWidth/2,pad=mNarrow?10:llclamp(mWidth/32,16,38);
    for(S32 side=0;side<2;++side)
    {
        auto& wd=mWindow[side];
        if(wd.id==none)continue;
        // With room above it, the card's animal looks over the top edge.
        const S32 top=mHeight-(!beside?162:mHeight>=680?152:88);
        const S32 bottom=llmin(mBottom+7,llmax(8,top-180));
        const S32 room=llmax(130,top-bottom);
        const S32 width=llmin(mCompact?316:344,(mNarrow?mWidth:half)-pad*2);
        const S32 stride=llclamp((room-134)/perPage,30,46);
        wd.visible=llclamp((room-134)/stride,1,perPage);
        const S32 count=S32(wd.rows.size());
        // Resizing changes the page length. Keep the previous first tool
        // in view and start at the boundary for the new number of rows.
        wd.offset=llmin(wd.offset/wd.visible,(llmax(1,count)-1)/wd.visible)*wd.visible;
        const S32 rows=llmin(wd.visible,count);
        const S32 height=96+rows*stride+(count>wd.visible?38:0);
        const F32 slide=mMotion?1.f-smooth((mClock-wd.opened)/.26f):0.f;
        const S32 mid=(mNarrow?half:side?mWidth-pad-width/2:pad+width/2);
        const S32 cy=top-height/2-llmax(0,(room-height)/3)-ll_round(slide*12.f);
        wd.area=centered(mid,cy,width,height);
        const S32 id=base[side];
        mBox[id]=centered(wd.area.mRight-36,wd.area.mTop-38,30,30);
        if(count>wd.visible)
        {
            if(wd.offset>0)mBox[id+1]=centered(mid-72,wd.area.mBottom+32,42,28);
            if(wd.offset+wd.visible<count)mBox[id+2]=centered(mid+72,wd.area.mBottom+32,42,28);
        }
        for(S32 j=0;j<rows && j+wd.offset<count;++j)
        {
            const S32 item=id+3+j;
            mBox[item]=centered(mid,wd.area.mTop-72-stride/2-stride*j,width-46,stride-3);
            const auto& row=wd.rows[j+wd.offset];
            if(!side && row.pin)
            {
                auto& line=mBox[item];
                mBox[PinRow+j]=LLRect(line.mRight-36,line.mTop,line.mRight,line.mBottom);
                line.mRight-=38;
                mButton[PinRow+j]->setToolTip(std::string(pinned(row.pin)?"Unpin ":"Pin ")+row.text);
            }
            mButton[item]->setToolTip(row.text);
        }
    }
    for(S32 i=0;i<Count;++i)
    {
        const bool visible=!mDealer->active() && !mBox[i].isEmpty();
        if(visible && mButton[i]->getRect()!=mBox[i])mButton[i]->setShape(mBox[i]);
        if(visible!=mButton[i]->getVisible())mButton[i]->setVisible(visible);
    }
}

void Hud::opening(bool heard)
{
    mLater.clear();mThrown.clear();mAir.all.clear();
    for(auto& seat:mSeat){seat=Seat();seat.turn.put(F_PI);seat.hand=mHand;}
    mHare=Actor();mHareBusy=0.f;mAmbient=mClock+5.4f;mMoved=mClock;mThrewAt=-9.f;mFlash=0.f;
    if(!mMotion)
    {
        mRise.put(1.f);dealOut(0.f,0.f,false);
        return;
    }
    // He comes up from behind the edge, riffles the deck and deals.
    mRise.put(0.f);
    after(.15f,[this]{mRise.to=1.f;mHare.lean.v=160.f;});
    if(heard)after(.42f,[]{playSignature("arrive");});
    after(.46f,[this]{pose(4,.6f);riffle();});
    if(!mFolded)dealOut(1.1f,.094f,false);
}

// Everything that moves, one step further.
void Hud::stage(F32 dt)
{
    const auto due=std::stable_partition(mLater.begin(),mLater.end(),[this](const Later& l){return mMotion && l.at>mClock;});
    std::vector<Later> now(std::make_move_iterator(due),std::make_move_iterator(mLater.end()));
    mLater.erase(due,mLater.end());
    for(auto& l:now)l.act();
    std::vector<std::function<void()>> landed;
    for(auto& f:mThrown)if((f.t+=dt/f.time)>=1.f && f.end)landed.push_back(std::move(f.end));
    mThrown.erase(std::remove_if(mThrown.begin(),mThrown.end(),[this](const Thrown& f){return f.t>=1.f || !mMotion;}),mThrown.end());
    for(auto& end:landed)end();

    const bool over=mHover>=0 && mHover<handSize;
    for(S32 id=0;id<handSize;++id)
    {
        auto& seat=mSeat[id];
        const bool on=mHover==id || mButton[id]->hasFocus() || mPair==id;
        if(on)seat.act=llmax(seat.act,mClock+.25f);
        seat.lift.to=!mMotion?0.f:on?1.f:mClock<seat.act?.62f:!mHand && open(id)?.34f:0.f;
        if(mClock>seat.act && seat.actor.pose==1 && seat.actor.next==none)seat.actor.set(0,mMotion);
        if(!mMotion){seat.turn.to=0.f;seat.go.to=mFolded?0.f:1.f;seat.hand=mHand;seat.actor.pose=0;}
        seat.lift.go(dt,mMotion);seat.go.go(dt,mMotion);seat.turn.go(dt,mMotion);seat.kick.go(dt,mMotion);seat.actor.go(dt,mMotion);
    }
    const F32 idle=mClock-mMoved;
    if(mMotion && !mFolded && !over && !overlayOpen() && mClock>mAmbient)
    {
        // Left alone, one of them always has something to do.
        mAmbient=mClock+Air::any(3.f,4.6f);
        S32 id=ll_rand(handSize);
        if(id==mLast)id=(id+1)%handSize;
        mLast=id;
        perform(id,false,1.5f);
    }
    if(mClock>=mHareBusy && mLater.empty())mHare.set(idle>9.f && mMotion?7:over?1:0,mMotion);
    const bool asleep=mHare.pose==7;
    if(asleep && mMotion && ll_frand()<dt*.8f)
        mAir.puff(Snore,mHareAt.mV[VX]+40.f*mK,160.f*mK,1,mK,[](Flying& f,S32){f.vx=14;f.vy=26;f.fall=0;f.life=2.4f;f.size=1.f;});
    mHare.lean.to=asleep || !mMotion?0.f:llclamp((mX-mHareAt.mV[VX])/700.f,-1.f,1.f)*11.f;
    mHare.go(dt,mMotion);
    mRise.go(dt,mMotion);mPack.go(dt,mMotion);
    mMoon.to=mHover==Location?1.f:0.f;mMoon.go(dt,mMotion);
    constexpr S32 coin[]={Talk,Sound,Options,Fold};
    for(S32 i=0;i<4;++i){mCoin[i].to=mMotion && mHover==coin[i]?1.f:0.f;mCoin[i].go(dt,mMotion);}
    mAir.go(dt);
    mFlash*=std::exp(-dt*7.f);
    mLean+=((mDrag!=none?llclamp(F32(mX-mStartX)*.0016f,-.3f,.3f):0.f)-mLean)*(mMotion?1.f-std::exp(-dt*12.f):1.f);
}

void Hud::tick(const LLCoordGL& mouse,bool covered,bool fresh)
{
    const F64 now=LLFrameTimer::getElapsedSeconds();
    const F32 dt=mNow>0.?llclamp(F32(now-mNow),0.f,.075f):0.f;
    mNow=now;
    const bool focused=gFocusMgr.getAppHasFocus();
    if(!focused || gFocusMgr.getTopCtrl() || LLModalDialog::activeCount() ||
       mWidth!=getRect().getWidth() || mHeight!=getRect().getHeight())
    {
        cancelDrag();
        stopVoice();
    }
    if(mVoice && gFocusMgr.getMouseCapture()!=mButton[Talk])stopVoice();
    mWidth=getRect().getWidth();mHeight=getRect().getHeight();
    const bool moved=mX!=mouse.mX || mY!=mouse.mY;
    mX=mouse.mX;mY=mouse.mY;
    mMotion=gSavedSettings.getBOOL("AeloWildCardMotion") && AeloAppearance::tokens.premiumMotion &&
        !AeloAppearance::tokens.reduceMotion && !AeloHudPack::reduceDockMotion();
    const F32 elapsed=focused?dt:0.f;
    if(mMotion)mClock+=elapsed;
    if(moved)
    {
        if(mMotion && mClock-mMoved>9.f){mHare.hop(2.f);mHare.lean.v+=150.f;}
        mMoved=mClock;
    }
    if(fresh || mUser!=gAgentID)
    {
        close(0);close(1);
        mUser=gAgentID;
        readHand();
        mFolded=gSavedSettings.getBOOL("AeloWildCardFolded");
        mBack=llclamp(gSavedSettings.getS32("AeloWildCardBack"),0,Backs-1);
        mButton[Fold]->setToolTip(std::string(mFolded?"Deal hand":"Fold hand"));
        mHover=none;mRefresh=0.;mPlace.reset();
        std::fill_n(mHeat,Count,0.f);
        layout(0.f);
        opening(focused);
    }
    mDark=gSavedSettings.getBOOL("AeloWildCardDark");
    const bool hidden=AurexaRLV::blocked("showloc");
    if((open(Inventory) || open(Outfits)) && AurexaRLV::blocked("showinv"))close(0);
    if(open(Places) && (hidden || AurexaRLV::blocked("showinv")))close(1);
    if(open(Chat) && AurexaRLV::blocked("shownames") && mWindow[1].rows.size()>2)close(1);
    if(now>=mRefresh)
    {
        const S32 before=mUnread;
        mUnread=gIMMgr?gIMMgr->getNumberOfUnreadIM():0;
        mCrowd=AurexaRLV::blocked("shownames")?-1:llmax(0,S32(gObjectList.getAvatarCount())-1);
        mRefresh=now+.45;
        // The lion reads out a new letter.
        if(mUnread>before && !fresh && !mHand && !mFolded)perform(Chat,true,2.f);
    }
    mRegion=!hidden && gAgent.getRegion()?gAgent.getRegion()->getName():"Location hidden";
    const auto f=LLViewerCamera::getInstance()->getAtAxis();
    const F32 bearing=std::atan2(f.mV[0],f.mV[1])/DEG;
    mHeading=RPTopBarPolicy::easedHeading(mHeading,bearing,(mMotion&&!fresh)?1.f-std::exp(-elapsed*18.f):1.f);
    const S32 prev=mHover;
    mHover=focused && !covered && !mDealer->handles(mX,mY) && !mPocket->handles(mX,mY)?hit(mX,mY):none;
    if(mDrag!=none)mHover=mDrag;
    if(mHover!=prev && mHover>=0 && !fresh)
    {
        mHoverAt=mClock;
        if(mHover<handSize)
        {
            playSignature("focus",mHover);
            perform(mHover,true,.4f);
            mHare.lean.v+=50.f;
        }
    }
    const F32 speed=mMotion?1.f-std::exp(-elapsed*19.f):1.f;
    for(S32 i=0;i<Count;++i)
    {
        const bool hot=mHover==i || (mButton[i]->getVisible() && mButton[i]->hasFocus());
        mHeat[i]+=((hot?1.f:0.f)-mHeat[i])*speed;
    }
    if(mHoldDeck && hit(mX,mY)!=Deck)cancelDrag();
    if(mHoldDeck && now-mDeckDown>=.48){cancelDrag();activate(Deck);}
    if(mDrag!=none)trackPair(mX,mY);
    layout(elapsed);
    stage(elapsed);
    // Where the pocket hangs, over whatever stands in that corner.
    S32 corner=0;
    for(S32 id=0;id<Count;++id)if((id==Fold || (id>=Hand0 && id<=PinTools)) && mBox[id].mRight>mWidth-118)corner=llmax(corner,mBox[id].mTop);
    mPocket->tick(mBottom,corner,mSize,mBack,mMotion,mDark,overlayOpen(),mClock);
    mDealer->tick(fresh,covered,elapsed);
    // A place card is dealt across the table, then turned over.
    const bool clear=!overlayOpen() && !mDealer->active();
    const F32 before=mPlace.age;
    if(mPlace.step(now,elapsed)){if(clear)playSignature("flick");}
    else if(mMotion && clear && before<.62f && mPlace.age>=.62f)playSignature("reveal");
}

Face Hud::faceOf(S32 hand,S32 id) const
{
    Face f;
    f.animal=llmax(0,animal(hand,id));
    f.seed=F32(id);
    if(!hand)
    {
        f.name=titles[id];
        if(id==Chat)f.count=mUnread;
        return f;
    }
    if(const auto* tool=extraIn(hand,id))
    {
        // A borrowed animal carries the tool's own mark, so two never look alike.
        f.name=shortName(*tool);
        f.rank=std::to_string(slotOf(id)+1);
        f.glyph=AeloHaloIcons::forTool(tool->id);
    }
    return f;
}

void Hud::paintSeat(S32 id)
{
    const auto& seat=mSeat[id];
    const F32 e=seat.go.x,k=mK;
    if(e<.02f)return;
    const Card& rest=mCards[id];
    const F32 h=llclamp(seat.lift.x,0.f,1.25f),ee=unit(e),co=std::cos(seat.turn.x);
    const F32 breathe=mMotion?std::sin(mClock*1.5f+slotOf(id)*1.3f):0.f;
    Spot p;
    p.x=mixed(mDeckAt.mV[VX],rest.x,e);
    p.y=mixed(mDeckAt.mV[VY]+50.f*k,rest.y,e)+std::sin(ee*F_PI)*96.f*k+h*26.f*k+breathe*1.2f*k;
    p.turn=mixed(3.4f,rest.angle*(1.f-.6f*llmin(h,1.f)),e)+(mMotion?std::sin(mClock*.9f+slotOf(id))*.006f:0.f);
    if(id==mDrag)
    {
        p.x+=mX-mStartX;p.y+=mY-mStartY;p.turn=mLean;
        if(mPair!=none)
        {
            const F32 pull=mMotion?smooth(F32(mNow-mPairSince)/.22f):1.f;
            p.x+=(mCards[mPair].x+16.f*k-p.x)*pull;
            p.y+=(mCards[mPair].y+34.f*k-p.y)*pull;
            p.turn=-.12f*pull;
        }
    }
    p.sx=p.sy=k*mixed(.52f,1.f,e)*(1.f+.09f*h+seat.kick.x*.05f);
    p.sx*=llmax(.02f,std::abs(co));
    mArt.shade(p);
    mArt.halo(p,llmax(llmax(h*.85f,mMotion?0.f:mHeat[id]),!mHand && open(id)?.8f:0.f));
    if(co<0.f){mArt.back(p,mBack);return;}
    if(animal(seat.hand,id)==none)
    {
        mArt.back(p,mBack,.5f);
        {const Ink ink;ink.round(p,0,8,25,rgb(0xe0b45a));ink.round(p,0,8,23,navy);ink.suit(p,Star,0,8,13,bright);}
        mArt.nameplate("Add a tool",p,-.5f*CH+24.f,14.5f,CW-14.f);
        return;
    }
    Face f=faceOf(seat.hand,id);
    f.actor=&seat.actor;f.lift=h;f.seed=F32(slotOf(id));
    if(mMotion)
    {
        f.lookX=llclamp((mX-p.x)/420.f,-1.f,1.f);
        f.lookY=llclamp((mY-p.y)/420.f,-1.f,1.f);
    }
    mArt.card(p,f);
}

void Hud::paintCards()
{
    // The one that leans out furthest lies on top.
    auto order=mStack;
    std::stable_sort(order.begin(),order.end(),[this](S32 a,S32 b)
    {
        const auto front=[this](S32 id){return id==mDrag?9.f:id==mHover?5.f:std::floor(4.f*mSeat[id].lift.x);};
        return front(a)<front(b);
    });
    for(const S32 id:order)paintSeat(id);
    for(const auto& f:mThrown)
    {
        const F32 t=unit(f.t);
        Spot p{mixed(f.x0,f.x1,t),mixed(f.y0,f.y1,t)+std::sin(t*F_PI)*f.arc,-t*f.spin*F_TWO_PI,f.size*mK,f.size*mK};
        p.sx*=.35f+.65f*std::abs(std::cos(t*9.f));
        mArt.back(p,mBack);
    }
}

void Hud::paintDealer()
{
    const F32 k=mK,down=(1.f-mRise.x);
    if(mRoom!=Room::Small && mRise.x>.01f)
    {
        const F32 breath=mMotion?std::sin(mClock*(mHare.pose==7?1.2f:1.9f)):0.f;
        const Spot p{mHareAt.mV[VX],mHareAt.mV[VY]-down*260.f*k,0.f,k,k};
        mArt.stand(Court::Hare[mHare.pose],&mHare,p,0,0,.455f,breath*(mHare.pose==7?2.f:3.2f),1.f+breath*.011f);
    }
    if(!mBox[Deck].isEmpty())
    {
        const auto& c=Props::Deck[mBack];
        const F32 fat=1.f+mPack.x*.06f+mHeat[Deck]*.05f,wide=c.w*.40f*(2.f-fat)*k,tall=c.h*.40f*fat*k;
        SignaturePiece::stain(mDeckAt.mV[VX],mDeckAt.mV[VY]+2.f*k-down*200.f*k,64.f*k,13.f*k,0.f,.62f*unit(mRise.x));
        SignaturePiece::put(mArt.table(),c,{mDeckAt.mV[VX],mDeckAt.mV[VY]+.5f*tall-down*200.f*k,wide,0.f,1.f,tall/(wide*c.h/c.w)},LLColor4::white);
        if(mHoldDeck)
        {
            const F32 t=unit(F32(mNow-mDeckDown)/.48f),y=mDeckAt.mV[VY]+112.f*k;
            const Ink ink;const Spot p{mDeckAt.mV[VX],y,0.f,1.f,1.f};
            ink.plate(p,0,0,72.f*k,6,3,navy,navy,brass,1.f);
            ink.box(p,-36.f*k*(1.f-t),0,72.f*k*t,4,2,bright);
        }
    }
}

void Hud::paintPills()
{
    const Hold last;
    const F32 k=mK,down=(1.f-mRise.x)*160.f*k;
    if(mRoom!=Room::Small)
    {
        const Spot p{mCandleAt.mV[VX],mCandleAt.mV[VY]-down,0.f,k,k};
        mArt.prop(Props::Candle,p,0,40,.62f);
        if(mRise.x>.5f)
        {
            const F32 fl=mMotion?1.f+.10f*std::sin(mClock*13.f)+.08f*std::sin(mClock*21.f):1.f;
            const Glow glow;
            glow.add(p,-6.f,66.f,78.f*fl,rgb(0xffb046)%.5f);glow.add(p,-6.f,67.f,20.f*fl,rgb(0xffecaa)%.8f);
        }
    }
    const Spot one{0.f,-down,0.f,1.f,1.f};
    if(!mBox[Fold].isEmpty())
    {
        const auto& c=Props::Seal;
        const F32 a=mCoin[3].x,r=(64.f/c.h)*(1.f+.08f*llclamp(a,-1.f,1.5f))*k;
        Spot p{mCoinAt.mV[VX],mCoinAt.mV[VY]+(52.f+4.f*a)*k-down,0.f,1.f,1.f};
        p.sx=std::abs(std::cos(a*F_PI))*.96f+.04f;
        mArt.prop(c,p,0,0,r);
        button(one,mFolded?"Deal":"Fold",mCoinAt.mV[VX],mCoinAt.mV[VY]+14.f*k,llmax(52.f,56.f*k),llmax(20.f,23.f*k),mHeat[Fold],false,13.f);
        button(one,mRoom==Room::Small?"Deck":"Deck",mDeckAt.mV[VX],mDeckAt.mV[VY]+12.f*k,llmax(52.f,56.f*k),llmax(20.f,23.f*k),mHeat[Deck],false,13.f);
    }
    for(S32 id=Hand0;id<=PinTools;++id)
    {
        const auto& r=mBox[id];
        if(r.isEmpty())continue;
        const F32 x=.5f*(r.mLeft+r.mRight),y=.5f*(r.mBottom+r.mTop);
        const bool tiny=r.getWidth()<60;
        if(id==PinTools)button(one,tiny?"":"Pin tools",x,y,F32(r.getWidth()),F32(r.getHeight()),mHeat[id],false,13.f,Icon::Star,true);
        else
        {
            const S32 hand=id-Hand0;
            button(one,tiny || hand>=S32(mNames.size())?std::to_string(hand+1):mNames[hand],x,y,F32(r.getWidth()),F32(r.getHeight()),mHeat[id],mHand==hand,13.f);
        }
    }
}

void Hud::paintHints()
{
    const auto note=[&](const std::string& words,F32 y,F32 most)
    {
        const Spot p{.5f*mWidth,y,0.f,1.f,1.f};
        const F32 w=llmin(most,wide(words,14.f)+36.f);
        {
            const Ink ink;
            ink.box(p,0,-3,w+4.f,31,15,LLColor4(0.f,0.f,.01f,.42f));
            ink.plate(p,0,0,w,28,13,rgb(0x1a2146),navy,brass);
        }
        say(words,p,0,.5f,w-20.f,14.f,cream);
    };
    if(!mHint.empty() && mNow<mHintUntil && (!open(Deck) || mWidth>=1120))
    {
        note(mHint,F32(llmin(mHeight-115,llmax(142,mBottom+26))),llmin(420.f,mWidth-18.f));
        return;
    }
    // Keep the intended gesture visible even while a captured card is off its
    // original slot. The labels mirror the mouse-up thresholds.
    if(mFolded || overlayOpen() || mHover<0 || mHover>=handSize || (mDrag==none && mMotion && mClock-mHoverAt<=.6f))return;
    const auto* tool=extra(mHover);
    const std::string title=tool?tool->title:mHand?"Choose a tool":titles[mHover];
    const S32 dx=mX-mStartX,dy=mY-mStartY;
    std::string action;
    if(mDrag!=none)
    {
        if(mPair!=none)action=mNow-mPairSince>=.22?"Release to combine":"Hold to combine";
        else if(dy>llmax(22.f,mSize*.26f) && dy>std::abs(dx))action="Release to open";
        else if(std::abs(dx)>mSize*.34f && std::abs(dx)>std::abs(dy) && (!mHand || tool))
        {
            const S32 last=mHand?llmin(handSize,S32(mExtras.size())-(mHand-1)*handSize):handSize;
            const S32 to=llclamp(ll_round((mX-mWidth*.5f)/(113.f*mK))+2,0,last-1);
            if(to!=slotOf(mDrag))action="Move to "+std::to_string(to+1);
        }
        else if(std::abs(dx)<9 && std::abs(dy)<9)action=mHand && !tool?"Star to pin":"Flick up, drag sideways or onto a card";
        else action="Release to cancel";
    }
    else action=tool?"Right-click to unpin":mHand?"Star to pin":"Drag onto a card to combine";
    // Above the head of the tallest animal.
    note(action.empty()?title:title+"   ·   "+action,llmin(mHeight-126.f,266.f*mK+28.f),llmin(440.f,mWidth-22.f));
}

void Hud::drawAllTools(const LLRect& box,bool over,bool down)
{
    const Spot p{.5f*(box.mLeft+box.mRight),.5f*(box.mBottom+box.mTop)-(down?1.f:0.f),0.f,1.f,1.f};
    const F32 r=.5f*box.getWidth()*(down?.94f:over?1.03f:1.f);
    {
        const Ink ink;
        ink.round(p,0,-2.f,r+1.f,LLColor4(0.f,0.f,.01f,.4f));
        ink.round(p,0,0,r,rgb(0x7d5420));ink.round(p,0,0,r-1.4f,over?bright:rgb(0xdca94c));
        ink.round(p,0,0,r-4.6f,rgb(0x5a3a12));ink.round(p,0,0,r-5.6f,rgb(over?0x1f2b5e:0x111738));
    }
    mark(Icon::Apps,p,0,0,r*.82f,over?LLColor4::white:bright,1.8f);
}

void Hud::paintTop()
{
    const Hold last;
    const F32 drop=mMotion?(1.f-smooth(mRise.x))*110.f:0.f;
    const Spot up{0.f,drop,0.f,1.f,1.f};
    const auto middle=[](const LLRect& r){return LLVector2(.5f*(r.mLeft+r.mRight),.5f*(r.mBottom+r.mTop));};
    if(!mBox[Profile].isEmpty())
    {
        const auto& c=Props::Word;
        const auto at=middle(mBox[Profile]);
        const Spot p=up.in(at.mV[VX],at.mV[VY],1.f+.02f*mHeat[Profile]);
        const F32 k=mBox[Profile].getWidth()/F32(c.w);
        SignaturePiece::shadow(mArt.table(),c,p.pose(c,0,0,k),.5f,3.f);
        mArt.prop(c,p,0,0,k);
        SignaturePiece::lift(mArt.table(),c,p.pose(c,0,0,k),LLColor4::white%(.16f*mHeat[Profile]));
        if(mMotion)SignaturePiece::gleam(mArt.table(),c,p.pose(c,0,0,k),std::fmod(mClock*.16f,1.f)*7.f-.3f,.42f,.1f);
    }
    const auto metal=[&](const LLRect& r,F32 heat)
    {
        const auto at=middle(r);
        const Ink ink;
        ink.box(up,at.mV[VX],at.mV[VY]-3.f,r.getWidth()+2.f,F32(r.getHeight()),.5f*r.getHeight(),LLColor4(0.f,0.f,.01f,.4f));
        ink.plate(up,at.mV[VX],at.mV[VY],F32(r.getWidth()),F32(r.getHeight()),.5f*r.getHeight(),rgb(0x1a2146),navy,AurexaProfileDraw::mix(brass,bright,heat),1.7f);
    };
    if(!mBox[Wallet].isEmpty())
    {
        const auto& r=mBox[Wallet];
        const F32 hot=mHeat[Wallet];
        const bool full=r.getWidth()>60;
        metal(r,hot);
        mArt.prop(Props::Money,up,full?r.mLeft+24.f:.5f*(r.mLeft+r.mRight),middle(r).mV[VY]+4.f*hot,full?.44f:.38f,LLColor4::white,.1f*hot);
        if(full)
        {
            const std::string value=gStatusBar && !gSavedSettings.getBOOL("ObscureBalanceInStatusBar")?
                std::to_string(gStatusBar->getBalance()):"••••";
            say(AeloWallet::shown("L$ "+value),up,.5f*(r.mLeft+r.mRight)+17.f,middle(r).mV[VY],F32(r.getWidth())-62.f,16.f,rgb(0xfff0c9));
        }
    }
    {
        const auto& r=mBox[Location];
        const auto& c=Props::Plaque;
        const F32 k=r.getWidth()/(.92f*c.w);
        // In a small window the table needs its place, so the sign goes up.
        const F32 away=mDealer->crest()>F32(r.mBottom)?mDealer->out()*(mHeight-r.mBottom+40.f):0.f;
        const Spot p=up.in(.5f*(r.mLeft+r.mRight),.5f*(r.mBottom+r.mTop)-2.f+away,1.f);
        {const Ink ink;ink.box(p,0,-14.f*k,c.w*.95f*k,82.f*k,16.f*k,LLColor4(0.f,0.f,.01f,.36f));}
        mArt.prop(c,p,0,0,k);
        {
            // The moon between his antlers, brighter while you look for a place.
            const Glow glow;
            glow.add(p,0.f,37.f*k,48.f*k,rgb(0xffdc82)%(.26f+.45f*mMoon.x+(mMotion?.07f*std::sin(mClock*2.f):0.f)));
        }
        const F32 room=c.w*.80f*k,y=p.y-13.f*k;
        say(mRegion,{p.x,y+4.f,0.f,1.f,1.f},0,0,room,17.5f,AurexaProfileDraw::mix(rgb(0xfff3d6),LLColor4::white,mHeat[Location]));
        constexpr const char* points[]={"North","North-east","East","South-east","South","South-west","West","North-west"};
        std::string line=points[(ll_round(mHeading/45.f)%8+8)%8];
        if(mCrowd>=0)line+="   ·   "+(mCrowd==1?std::string("1 person nearby"):std::to_string(mCrowd)+" people nearby");
        say(line,{p.x,y-13.f,0.f,1.f,1.f},0,0,room,12.5f,rgb(0xe4d3a6),false);
    }
    if(!mBox[Inbox].isEmpty())
    {
        const auto at=middle(mBox[Inbox]);
        const F32 hot=mHeat[Inbox];
        const Spot p=up.in(at.mV[VX]-2.f,at.mV[VY]+5.f*hot,1.f,mMotion && hot>.1f?std::sin(mClock*18.f)*.06f*hot:.04f);
        {const Ink ink;ink.box(p,2,-3,54,34,4,LLColor4(0.f,0.f,.01f,.4f));}
        mArt.prop(Props::Letter,p,0,0,.46f);
        if(mUnread>0)mArt.seal(up,at.mV[VX]+24.f,at.mV[VY]+15.f+5.f*hot,10.f,mUnread>99?"99":std::to_string(mUnread));
    }
    for(S32 i=0;i<3;++i)
    {
        const S32 id=Talk+i;
        const auto& r=mBox[id];
        const auto& c=Props::Coin[i];
        const auto at=middle(r);
        const F32 a=mCoin[i].x,k=r.getHeight()/F32(c.h)*(1.f+.08f*llclamp(a,-1.f,1.5f));
        const bool sound=gSavedSettings.getBOOL("AeloWildCardSounds"),on=id==Talk?voiceOn():id==Options && open(Options);
        Spot p=up.in(at.mV[VX],at.mV[VY]+4.f*a);
        {
            const Ink ink;
            ink.round(p,0,-3.f,.5f*r.getHeight(),LLColor4(0.f,0.f,.01f,.42f));
            if(on)ink.round(p,0,0,.5f*r.getHeight()+3.f,rgb(0xff5a4a)%(.75f+(mMotion?.2f*std::sin(mClock*6.f):0.f)));
        }
        // It flips on its edge and shows its face again.
        p.sx=mMotion?std::abs(std::cos(a*F_PI))*.96f+.04f:1.f;
        mArt.prop(c,p,0,0,k,id==Sound && !sound?LLColor4(.55f,.55f,.62f,1.f):LLColor4::white);
        if((id==Sound && !sound) || (id==Talk && !on))
        {
            const Ink ink;
            const Spot s=p.in(0,0,1.f,.785f);
            ink.box(s,0,0,.62f*r.getHeight(),5,2,rgb(0x0b0e22));ink.box(s,0,0,.58f*r.getHeight(),2.4f,1,id==Talk?rgb(0xffe3a0):rgb(0xff7a6a));
        }
    }
}

void Hud::paintWindow(S32 side)
{
    const auto& w=mWindow[side];
    if(w.id==none || w.area.isEmpty())return;
    const S32 id=base[side];
    const auto& r=w.area;
    const auto ink=mDark?cream:rgb(0x2b2014);
    const auto edge=mDark?gold:rgb(0x9c6f2c);
    const auto accent=mDark?rgb(0xffc36b):rgb(0x9a1b30);
    const auto shade=mDark?rgb(0x2c376c):rgb(0xe9d8b2);
    const F32 cx=.5f*(r.mLeft+r.mRight),cy=.5f*(r.mBottom+r.mTop);
    if(r.mTop+72<=mHeight-78)
    {
        const S32 who=w.id<handSize?w.id:w.id==Options?8:w.id==Profile?6:7;
        const F32 t=mMotion?SignaturePiece::land((mClock-w.opened-.10f)/.62f):1.f;
        const Spot p{side?r.mLeft+74.f:r.mRight-84.f,r.mTop-54.f-(1.f-t)*92.f,0.f,1.f,1.f};
        const F32 look=mMotion?llclamp((mX-p.x)/420.f,-1.f,1.f)*6.f+std::sin(mClock*1.6f)*2.f:0.f;
        const F32 floor=r.mTop-14.f-p.y;
        mArt.figure(mArt.court(),Court::Pop[who],p,0,0,.42f,.42f*(1.f+(mMotion?.012f*std::sin(mClock*1.9f):0.f)),look,LLColor4::white,
            [floor](F32&,F32& y){y=llmax(y,floor);});
    }
    const Spot one{cx,cy,0.f,1.f,1.f};
    {
        const Ink shape;
        const F32 a=F32(r.getWidth()),b=F32(r.getHeight());
        shape.box(one,3,-7,a+6,b+4,20,LLColor4(0.f,0.f,.01f,.26f));shape.box(one,1,-3,a+2,b+2,17,LLColor4(0.f,0.f,.01f,.34f));
        shape.box(one,0,0,a-2,b-2,15,mDark?rgb(0x1b2350):rgb(0xfcf4e0),mDark?rgb(0x0c1130):rgb(0xefdfbd));
    }
    static constexpr std::array<S32,6> across{0,52,92,234,274,328};
    static constexpr std::array<S32,4> down{0,88,128,226};
    SignaturePiece::frame(mArt.table(),Props::Rim,r.mLeft-4.f,r.mTop+4.f,r.mRight+4.f,r.mBottom-4.f,across,down,.60f,LLColor4::white);
    const bool pinMessage=w.id==Deck && mWidth<1120 && !mHint.empty() && mNow<mHintUntil;
    const auto caption=pinMessage?mHint:w.id==Deck?"STAR TO PIN   ·   "+std::to_string(mExtras.size())+" / "+
        std::to_string(pinLimit):w.caption;
    const S32 space=r.getWidth()-112;
    label(caption,ll_round(cx),r.mTop-33,space,accent,.90f);
    label(w.title,ll_round(cx),r.mTop-53,space,ink,1.42f,false,true);
    const auto& closeBox=mBox[id];
    plate(closeBox,15.f,mHeat[id]>.2f?edge:shade);
    AeloRPDraw::icon(Icon::Close,centered(closeBox.getCenterX(),closeBox.getCenterY(),14,14),ink);
    const S32 count=S32(w.rows.size());
    for(S32 i=0;i<w.visible && i+w.offset<count;++i)
    {
        const auto& row=w.rows[i+w.offset];
        const S32 item=id+i+3;
        const auto& entry=mBox[item];
        const S32 y=entry.getCenterY();
        if(mHeat[item]>.01f)plate(entry,8.f,shade%mHeat[item]);
        const S32 detail=row.detail.empty()?0:75;
        const S32 end=entry.mRight-26;
        const auto color=mHover==item?accent:ink;
        AeloRPDraw::icon(row.icon,centered(entry.mLeft+15,y,18,18),color);
        label(row.text,entry.mLeft+32,y,entry.getWidth()-60-detail,color,1.f,true);
        if(detail)label(row.detail,end-detail/2,y,detail,accent,.96f);
        AeloRPDraw::icon(Icon::Forward,centered(entry.mRight-12,y,13,13),edge);
        if(!side && row.pin)
        {
            const auto& chip=mBox[PinRow+i];
            const S32 x=chip.getCenterX();
            const bool pin=pinned(row.pin);
            const F32 over=mHeat[PinRow+i];
            const S32 d=llmin(29,chip.getHeight()-1);
            plate(centered(x,y,d,d),d*.5f,pin?garnet:shade);
            const S32 star=16+(mMotion?ll_round(over*3.f):0);
            AeloRPDraw::icon(Icon::Star,centered(x,y,star,star),pin?gold:over>.25f?accent:ink);
        }
        if(i+1<w.visible && i+w.offset+1<count)
            gl_rect_2d(LLRect(entry.mLeft+7,entry.mBottom,entry.mRight-7,entry.mBottom-1),edge%.30f);
    }
    if(count>w.visible && w.visible)
    {
        label(std::to_string(w.offset/w.visible+1)+" / "+std::to_string((count+w.visible-1)/w.visible),
              ll_round(cx),r.mBottom+32,90,ink);
        for(S32 i=1;i<=2;++i)
        {
            const auto& nav=mBox[id+i];
            if(nav.isEmpty())continue;
            plate(nav,12.f,mHeat[id+i]>.2f?edge:shade);
            AeloRPDraw::icon(i==1?Icon::Back:Icon::Forward,centered(nav.getCenterX(),nav.getCenterY(),16,16),ink);
        }
    }
}

void Hud::paintAir()
{
    mAir.draw();
    if(mFlash>.01f)
    {
        const Glow glow;
        glow.add(Spot{mFlashX,mFlashY,0.f,1.f,1.f},0.f,0.f,260.f*mK,LLColor4::white%unit(mFlash));
    }
}

void Hud::draw()
{
    if(mWidth<=0 || mHeight<=0)return;
    mArt.clock=mClock;mArt.motion=mMotion;mArt.night=mDark;
    paintTop();
    if(!overlayOpen() && mHeight>=430)
        PlaceSigns::wildCard(mPlace,mWidth/2,mHeight-164,llmin(720,mWidth-24),mDark,mMotion,
            [this](bool face,F32 x,F32 y,F32 w,F32 h,F32 angle,F32,F32,F32 alpha)
            {
                if(alpha<.5f)return;
                const Spot p{x,y,angle,w/CW,h/CH};
                mArt.shade(p);
                if(!face)return mArt.back(p,mBack);
                Face f;
                f.animal=Places;
                mArt.card(p,f,false);
            });
    paintDealer();
    paintCards();
    paintPills();
    paintWindow(1-mFront);paintWindow(mFront);
    paintHints();
    // The table is drawn once, by the popup layer above every window.
    mSelf=true;
    LLPanel::draw();
    mSelf=false;
    if(!mDealer->active())paintAir();
}
} // namespace WildCard

void Orbit::sleepWildCard()
{
    if(!mWildCardActive)return;
    if(mPage==Page::Tools)show(Page::None);
    mWildCard->sleep();
    mWildCard->setVisible(false);
    mWildCardActive=false;
    mLayoutDirty=true;
    mNextSnapshot=0.;
    mHudTheme.clear();
    AeloNearbyRibbon::setCalm(false);
}

bool Orbit::updateWildCard(const LLCoordGL& mouse)
{
    if(AeloHudPack::active() || !AeloNativePremium::isWildCard(AurexaGlass::premiumStyle()))
    {
        sleepWildCard();
        return false;
    }
    const bool first=!mWildCardActive;
    if(!mWildCard)
    {
        LLPanel::Params p;
        p.name("Wild Card");
        p.rect(getLocalRect());
        p.mouse_opaque(false);
        mWildCard=new WildCard::Hud(p,[this](const std::string& command,bool stop)
        {
            return runSignatureCommand(command,stop);
        });
        addChildInBack(mWildCard);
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
        mWildCardActive=true;
        mWildCard->setVisible(true);
    }
    for(auto* child:*getChildList())
        if(child!=mWildCard && child!=mVoiceAnchor && child->getVisible() && !launcherChild(child) && !dynamic_cast<LLChicletBar*>(child))child->setVisible(false);
    mWildCard->tick(mouse,pointerCoveredAt(mouse.mX,mouse.mY),first);
    if(mWildCard->overlayOpen())
    {
        if(getChildList()->front()!=mWildCard)sendChildToFront(mWildCard);
    }
    else if(getChildList()->back()!=mWildCard)sendChildToBack(mWildCard);

    const S32 w=getRect().getWidth(),h=getRect().getHeight(),floor=mWildCard->height();
    mManaged={};
    mManaged.actions={0,0,w,floor};
    mManaged.chiclets={llmax(4,w-194),h-120,w-12,h-90};
    mManaged.walk={llmax(4,w/2-92),floor+8,w/2+92,floor+74};
    const S32 chatBottom=llmin(h-160,llmax(128,llmax(floor,mWildCard->cornerEnd())+20));
    mManaged.chat={12,chatBottom,llmin(406,w-12),llmin(h-82,chatBottom+302)};
    mNoticeZone={llmax(8,w-372),llmax(floor+18,h-470),w-12,h-124};
    mVoiceAnchor->setShape(mWildCard->voiceBox());
    mVoiceAnchor->setVisible(!mWildCard->voiceBox().isEmpty());
    return true;
}

