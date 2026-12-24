/** Native chat presentation; delivery and transcript logging stay in the viewer.
 * SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llrender2dutils.h"
#include "llaurexaconversation.h"
#include "llaurexaworkspace.h"
#include "llaurexasocial.h"
#include "llaurexaglass.h"
#include "llaurexaprofiledraw.h"
#include "llaurexathemepalette.h"
#include "llrptopbar.h"
#include "llaurexachatstyle.h"
#include "llaurexachatfont.h"
#include "llaurexashop.h"
#include "rpsocial.h"
#include "llchatentry.h"
#include "llaurexaoverhead.h"
#include "llagent.h"
#include "llavatarnamecache.h"
#include "llavataractions.h"
#include "llavatariconctrl.h"
#include "llcallingcard.h"
#include "llchat.h"
#include "llbutton.h"
#include "llcheckboxctrl.h"
#include "llcolorswatch.h"
#include "llcombobox.h"
#include "llfloateravatarpicker.h"
#include "llfloaterreg.h"
#include "lllineeditor.h"
#include "llscrollcontainer.h"
#include "llscrolllistctrl.h"
#include "lltextbox.h"
#include "llvoavatar.h"
#include "llsdutil.h"
#include "lluictrlfactory.h"
#include <deque>
#include <map>
#include <set>

F32 AurexaConversation::windowOpacity()
{
    static LLCachedControl<F32> opacity(gSavedSettings, "AurexaChatWindowOpacity", 1.f);
    return llclamp(F32(opacity), 0.f, 1.f);
}

bool AurexaConversation::compactRows()
{
    static LLCachedControl<bool> compact(gSavedSettings, "AurexaCompactChatRows", true);
    return RPTopBar::enabled() && compact;
}

LLColor4 AurexaConversation::messageInk()
{
    return AurexaThemePalette::current().text;
}

void AurexaConversation::drawMessageSurface(const LLRect& box, bool mine, F32 alpha)
{
    if (AurexaGlass::standard()) { AeloStandard::bubble(box, mine, alpha); return; }
    const auto& theme = AurexaThemePalette::current();
    const LLColor4 fill = AurexaProfileDraw::mix(theme.surface,
        mine ? theme.accent : theme.text, mine ? .13f : .055f);
    const LLColor4 shade = AurexaProfileDraw::mix(fill, theme.surface, .45f);
    AurexaProfileDraw::rounded(box, 8.f, fill % alpha, shade % alpha);
    if (mine)
    {
        const S32 x = box.mRight - 3;
        gl_line_2d(x, box.mBottom + 8, x, box.mTop - 8, theme.accent % (.65f * alpha));
    }
}

namespace
{
class ChatCanvas final : public LLPanel
{
public:
    ChatCanvas():LLPanel(LLPanel::Params()){setMouseOpaque(false);setFollows(FOLLOWS_ALL);}
    void draw() override
    {
        if (AurexaShop::chatStyled())
        {
            const F32 opacity = RPTopBar::enabled() ? AurexaConversation::windowOpacity() : 1.f;
            gl_rect_2d(getLocalRect(), AurexaShop::chatSurface() % (opacity * getDrawContext().mAlpha));
        }
    }
};
struct Message { U64 serial; LLChat chat; F64 arrived; };
std::deque<Message> messages;
U64 revision=1, sequence=0;
LLUUID account;
std::map<LLUUID,F64> arrivals;
void checkAccount()
{
    if(account!=gAgent.getID()) { account=gAgent.getID();messages.clear();arrivals.clear();++revision; }
}
// Text is never animated character by character; every message is readable at arrival.
class Bubble final : public LLPanel
{
public:
    Bubble(const Message& entry):LLPanel(LLPanel::Params()),mEntry(entry)
    {
        LLTextBox::Params p;
        p.name="aurexa_pack_text_sender";p.font=LLFontGL::getFontSansSerifSmall();p.use_ellipses=true;
        p.mouse_opaque=false;p.text_color=LLUIColorTable::instance().getColor("AurexaText");
        p.text_readonly_color=LLUIColorTable::instance().getColor("AurexaText");
        mSender=LLUICtrlFactory::create<LLTextBox>(p);addChild(mSender);
        p.name="aurexa_pack_text_time";
        mTimestamp=LLUICtrlFactory::create<LLTextBox>(p);addChild(mTimestamp);
        mTimestamp->setText(mEntry.chat.mTimeStr);
        p.name="aurexa_pack_text_body";p.mouse_opaque=true;p.font=LLFontGL::getFontSansSerif();p.wrap=true;p.use_ellipses=false;
        p.clip_partial=false;
        p.parse_urls=true;p.trusted_content=false;p.use_emoji=true;p.max_text_length=65536;p.allow_scroll=false;p.read_only=true;
        mBody=LLUICtrlFactory::create<LLTextBox>(p);addChild(mBody);
        mBody->setText(mEntry.chat.mText);
        if (mEntry.chat.mSourceType == CHAT_SOURCE_AGENT && mEntry.chat.mFromID.notNull())
        {
            LLAvatarIconCtrl::Params icon;
            icon.name("message_avatar");
            icon.mouse_opaque(false);
            icon.visible(false);
            mPortrait = LLUICtrlFactory::create<LLAvatarIconCtrl>(icon);
            mPortrait->setValue(mEntry.chat.mFromID);
            addChild(mPortrait);
        }
        setToolTip(mEntry.chat.mFromName+" · "+mEntry.chat.mTimeStr);
    }
    S32 arrange(S32 width, bool grouped, bool bottomCap, const LLFontGL* face, const LLFontGL* caption)
    {
        const bool orbit = RPTopBar::enabled();
        const bool compact = AurexaConversation::compactRows();
        const auto spacing=AurexaShop::chatInsets(width,compact,!grouped,bottomCap);
        const S32 padding=spacing[0];
        const S32 minBody = llmax(compact ? 16 : 20, face->getLineHeight()+4);
        const S32 bodyWidth = llmax(1, width - padding-spacing[2]);
        const S32 gap = grouped ? 0 : 5;
        if(width!=mWidth || grouped!=mGrouped || face!=mFont || caption!=mCaption ||
            orbit!=mOrbit || compact!=mCompact || spacing!=mSpacing || bottomCap!=mBottomCap ||
            llmax(minBody,mBody->getTextPixelHeight()+2)!=mBody->getRect().getHeight())
        {
            mWidth=width;mGrouped=grouped;mFont=face;mCaption=caption;mOrbit=orbit;mCompact=compact;mPadding=padding;
            mSpacing=spacing;mBottomCap=bottomCap;
            mBody->setFont(face);mBody->reshape(bodyWidth,minBody);
            mSender->setFont(caption);
            mTimestamp->setFont(caption);
            const S32 body_height=llmax(minBody,mBody->getTextPixelHeight()+2);
            mCaptionHeight = llmax(compact ? 20 : 24, caption->getLineHeight() + 6);
            const S32 header=grouped?0:mCaptionHeight;
            reshape(width,body_height+spacing[1]+spacing[3]+header+gap);
            mBody->reshape(bodyWidth,body_height);mBody->setOrigin(padding,spacing[3]);
            const S32 senderLeft = padding + (mPortrait && orbit ? 20 : 0);
            mSender->reshape(llmax(1, bodyWidth - (senderLeft - padding)),mCaptionHeight);
            mSender->setOrigin(senderLeft,getRect().getHeight()-mCaptionHeight-spacing[1]);
            mSender->setVisible(!grouped);
            mTimestamp->setVisible(!orbit&&!grouped&&!mEntry.chat.mTimeStr.empty());
            if (mPortrait)
            {
                const S32 center=mSender->getRect().mBottom+mCaptionHeight/2;
                mPortrait->setShape(LLRect(padding,center+8,padding+16,center-8));
                mPortrait->setVisible(orbit && !grouped);
            }
        }
        const bool agent=mEntry.chat.mSourceType==CHAT_SOURCE_AGENT;
        const bool favorite=agent && AurexaSocial::favorite(mEntry.chat.mFromID);
        mFavorite=favorite;
        std::string label=(favorite?"★ ":"")+mEntry.chat.mFromName;
        if(mSender->getText()!=label)mSender->setText(label);
        return getRect().getHeight();
    }
    void draw() override
    {
        const bool mine=mEntry.chat.mFromID==gAgent.getID() && mEntry.chat.mSourceType==CHAT_SOURCE_AGENT;
        const F32 elapsed=F32(LLFrameTimer::getTotalSeconds()-mEntry.arrived);
        const bool detached=!mGrouped&&mBottomCap;
        const F32 offset=detached?AurexaShop::chatArrival(elapsed):0.f;
        LLViewDrawContext arrival_context(detached?AurexaShop::chatFade(elapsed):1.f);
        LLUI::pushMatrix();LLUI::translate(0.f,-offset);
        const F32 alpha = getDrawContext().mAlpha;
        const bool styled = AurexaShop::chatStyled();
        if(mCompact)gl_rect_2d(getLocalRect(),AurexaThemePalette::current().surface%alpha);
        else if (styled) AurexaShop::drawChatBubble(getLocalRect(), elapsed, mine, alpha,!mGrouped,mBottomCap);
        else if (mOrbit) AurexaConversation::drawMessageSurface(getLocalRect(), mine, alpha);
        else if (AurexaGlass::standard()) AeloStandard::bubble(getLocalRect(), mine, alpha);
        else
        {
            const bool solid = AurexaGlass::solidStyle();
            auto image = solid ? AurexaGlass::themedImage("Card") : LLUI::getUIImage("AurexaConversationBubble");
            if (image) image->draw(getLocalRect(), (!solid && mine ? LLColor4(.66f,.82f,1.f,1.f) : LLColor4::white) % alpha);
            else if (!AurexaGlass::nativeSurface(AeloNativePremium::Surface::Chat, getLocalRect(), alpha))
                AurexaConversation::drawMessageSurface(getLocalRect(), mine, alpha);
        }
        const S32 bodyY = mSpacing[3] + ll_round(AurexaShop::chatTextShift(mine,elapsed));
        const S32 bodyX = mPadding;
        if (mBody->getRect().mLeft != bodyX || mBody->getRect().mBottom != bodyY) mBody->setOrigin(bodyX, bodyY);
        const LLColor4 bodyInk = mCompact?AurexaThemePalette::current().text:mOrbit && !styled ? AurexaConversation::messageInk() : AurexaShop::chatText(mine,elapsed);
        if(bodyInk!=mBodyInk){mBodyInk=bodyInk;mBody->setColor(bodyInk);mBody->setReadOnlyColor(bodyInk);}
        LLColor4 ink=LLUIColorTable::instance().getColor("AurexaText").get();
        if(mEntry.chat.mSourceType==CHAT_SOURCE_AGENT)
            AurexaSocial::nameColor(mEntry.chat.mFromID,LLAvatarTracker::instance().isBuddy(mEntry.chat.mFromID),ink);
        const bool favorite=mEntry.chat.mSourceType==CHAT_SOURCE_AGENT && AurexaSocial::favorite(mEntry.chat.mFromID);
        if (favorite!=mFavorite)
        {
            mFavorite=favorite;
            mSender->setText((favorite?"★ ":"")+mEntry.chat.mFromName);
        }
        if(mCompact)ink=AurexaThemePalette::current().text;
        else if(styled)ink=AurexaShop::chatInk();
        else if (mOrbit) ink = AurexaProfileDraw::mix(AurexaConversation::messageInk(), ink, .24f);
        else ink=AurexaGlass::lightSurface()?AurexaGlass::ink(ink):AurexaChat::floatingInk(ink);
        if(!mHasInk || ink!=mInk)
        {
            mInk=ink;mHasInk=true;
            for(auto* box:{mSender,mTimestamp}){box->setColor(ink);box->setReadOnlyColor(ink);}
        }
        RPSocial::BadgeRow badges;
        if (!mGrouped)
        {
            const S32 width=llmax(0,getRect().getWidth()-mSender->getRect().mLeft-mSpacing[2]);
            const S32 timeWidth=mTimestamp->getVisible()
                    ? llmin(width/3,mCaption->getWidth(mEntry.chat.mTimeStr)
                    +2*mTimestamp->getHPad()+2) : 0;
            const S32 room=llmax(0,width-(timeWidth?timeWidth+8:0));
            if (mEntry.chat.mSourceType==CHAT_SOURCE_AGENT)
                badges=RPSocial::nameBadges(mEntry.chat.mFromID,RPSocial::BadgePlacement::Chat);
            badges.beside(room,mSender->getTextPixelWidth()+mSender->getHPad());
            const S32 nameWidth=llmax(0,room-badges.space());
            if (mSender->getRect().getWidth()!=nameWidth) mSender->reshape(nameWidth,mCaptionHeight);
            if (timeWidth)
            {
                if (mTimestamp->getRect().getWidth()!=timeWidth) mTimestamp->reshape(timeWidth,mCaptionHeight);
                mTimestamp->setOrigin(getRect().getWidth()-mSpacing[2]-timeWidth,mSender->getRect().mBottom);
            }
        }
        AurexaTextFX::Scope body_ink(AurexaShop::chatGlyphEffect(mEntry.chat.mSourceType==CHAT_SOURCE_AGENT?mEntry.chat.mFromID:LLUUID::null,styled&&!mCompact?AurexaShop::chatSurface(mine):AurexaThemePalette::current().surface));
        LLPanel::draw();
        if(badges)
        {
            const auto& name=mSender->getRect();
            RPSocial::drawBadges(badges,name.mLeft+llmin(name.getWidth(),mSender->getTextPixelWidth()+mSender->getHPad()),
                name.getCenterY(),getDrawContext().mAlpha);
        }
        LLUI::popMatrix();
        if(llmax(llmax(mCompact?16:20,mFont->getLineHeight()+4),mBody->getTextPixelHeight()+2)!=mBody->getRect().getHeight())++revision;
        if(AurexaShop::chatInsets(mWidth,mCompact,!mGrouped,mBottomCap)!=mSpacing)++revision;
    }
    U64 serial() const {return mEntry.serial;}
private:
    Message mEntry;
    LLTextBox *mSender=nullptr,*mTimestamp=nullptr,*mBody=nullptr;
    LLAvatarIconCtrl* mPortrait=nullptr;
    LLColor4 mInk,mBodyInk;bool mHasInk=false;
    S32 mWidth=0, mCaptionHeight=20, mPadding=16;
    bool mGrouped=false,mFavorite=false,mOrbit=false,mCompact=false,mBottomCap=true;
    std::array<S32,4> mSpacing{16,16,16,16};
    const LLFontGL* mFont=nullptr;
    const LLFontGL* mCaption=nullptr;
};
LLUUID selectedPerson(LLFloater* floater)
{
    auto* item=floater->getChild<LLScrollListCtrl>("favorites")->getFirstSelected();
    return item?item->getValue().asUUID():LLUUID::null;
}
}
bool AurexaConversation::readable()
{
    auto* window=LLFloaterReg::findTypedInstance<LLFloaterAurexaNearby>("aurexa_nearby");
    if(!window || !window->isInVisibleChain() || window->isMinimized() || !gFloaterView)return false;
    if(!window->getChild<LLLineEditor>("search")->getText().empty())return false;
    auto* timeline=window->getChild<LLScrollContainer>("timeline");
    if(!timeline->isAtBottom())return false;
    const LLRect rect=timeline->calcScreenRect();
    for(auto* view:*gFloaterView->getChildList())
        if(view->isInVisibleChain() && view->calcScreenRect().overlaps(rect))return view==window;
    return false;
}
void AurexaConversation::noteSpeech(const LLUUID& id)
{
    checkAccount();const F64 now=LLFrameTimer::getTotalSeconds();
    for(auto it=arrivals.begin();it!=arrivals.end();)
        if(now-it->second>1.)it=arrivals.erase(it);else ++it;
    if(arrivals.size()<256 || arrivals.count(id))arrivals[id]=now;
}
F32 AurexaConversation::arrivalOffset(const LLUUID& id)
{
    const auto it=arrivals.find(id);
    return it==arrivals.end()?0.f:AurexaChat::arrivalOffset(F32(LLFrameTimer::getTotalSeconds()-it->second),gSavedSettings.getBOOL("AurexaReducedMotion"));
}
F32 AurexaConversation::arrivalAlpha(const LLUUID& id){const auto it=arrivals.find(id);return gSavedSettings.getBOOL("AurexaReducedMotion")||it==arrivals.end()?1.f:AurexaChat::arrivalAlpha(F32(LLFrameTimer::getTotalSeconds()-it->second));}
void AurexaConversation::pickConversation(bool teleport){
 LLFloaterAvatarPicker::show([teleport](const uuid_vec_t& picked,const std::vector<LLAvatarName>&){uuid_vec_t ids;for(const auto& id:picked)if(id.notNull()&&id!=gAgent.getID()&&ids.size()<20)ids.push_back(id);if(ids.empty())return;if(teleport)LLAvatarActions::offerTeleport(ids);else LLAvatarActions::startConference(ids);},true,true,true);
}
void AurexaConversation::receive(const LLChat& chat)
{
    checkAccount();
    Message message{++sequence,chat,chat.mChatStyle==CHAT_STYLE_HISTORY?0.:LLFrameTimer::getTotalSeconds()};
    messages.push_back(message);if(messages.size()>200)messages.pop_front();++revision;
}
void LLFloaterAurexaNearby::setupConversation()
{
    auto* canvas=new ChatCanvas;
    canvas->setRect(LLRect(8,getRect().getHeight()-28,getRect().getWidth()-8,8));
    addChildInBack(canvas);
    getChild<LLButton>("emoji")->setClickedCallback([this](LLUICtrl*,const LLSD&){auto* input=getChild<LLChatEntry>("message");input->setFocus(true);input->showEmojiHelper();});
    getChild<LLButton>("latest")->setClickedCallback([this](LLUICtrl*,const LLSD&){
        getChild<LLLineEditor>("search")->setText(std::string());
        mConversationLatest=true;mConversationRevision=0;
    });
    getChild<LLButton>("people")->setClickedCallback([](LLUICtrl*,const LLSD&){LLFloaterReg::showInstance("aurexa_people");});
    getChild<LLButton>("appearance")->setClickedCallback([](LLUICtrl*,const LLSD&){LLFloaterReg::showInstance("aurexa_experience");});
}
void LLFloaterAurexaNearby::refreshConversation()
{
    checkAccount();
    auto* scroller=getChild<LLScrollContainer>("timeline");
    auto* content=getChild<LLPanel>("messages");
    std::string filter=getChild<LLLineEditor>("search")->getText();LLStringUtil::toLower(filter);
    static LLCachedControl<std::string> fontSize(gSavedSettings, "AurexaConversationFontSize", "Medium");
    static LLCachedControl<std::string> fontFamily(gSavedSettings, "AurexaConversationFontFamily", "SansSerif");
    const F32 scale = getAurexaViewScale();
    const bool orbit = RPTopBar::enabled();
    const bool compact = AurexaConversation::compactRows();
    const S32 width=llmax(36,scroller->getContentWindowRect().getWidth()-12);
    if(mConversationRevision==revision && width==mConversationWidth && filter==mConversationFilter &&
        fontSize() == mConversationFontSize && fontFamily() == mConversationFontFamily &&
        scale == mConversationScale && orbit == mConversationOrbit && compact == mConversationCompact)
    {
        getChild<LLButton>("latest")->setVisible(!scroller->isAtBottom()||!filter.empty());return;
    }
    const bool follow=mConversationLatest || (filter==mConversationFilter && scroller->isAtBottom());
    const S32 old_pos=scroller->getDocPosVertical();
    const bool filtering=filter!=mConversationFilter;
    const auto* bodyFont = LLFontGL::scaledWindowFont(AurexaChat::font(), scale);
    const auto* captionFont = LLFontGL::scaledWindowFont(LLFontGL::getFontSansSerifSmall(), scale);
    std::map<U64,Bubble*> existing;
    for(auto* child:*content->getChildList())if(auto* row=dynamic_cast<Bubble*>(child))existing[row->serial()]=row;
    U64 anchor=0;S32 anchor_offset=0;
    const LLRect visible=scroller->getVisibleContentRect();
    for(const auto& pair:existing)
        if(pair.second->getRect().mTop>=visible.mBottom && pair.second->getRect().mBottom<=visible.mTop)
        {anchor=pair.first;anchor_offset=pair.second->getRect().mTop-visible.mTop;break;}
    std::set<U64> kept;std::vector<Bubble*> rows;std::vector<S32> gaps;std::vector<bool> groupedRows;
    LLUUID previous;std::string previous_name;F64 previous_time=0.;S32 height=12;
    for(const auto& entry:messages)
    {
        std::string haystack=entry.chat.mFromName+" "+entry.chat.mText;LLStringUtil::toLower(haystack);
        if(!filter.empty() && haystack.find(filter)==std::string::npos)continue;
        const bool grouped=entry.chat.mFromID.notNull() && previous==entry.chat.mFromID && previous_name==entry.chat.mFromName && entry.arrived>0. && entry.arrived-previous_time<90.;
        Bubble* row=existing.count(entry.serial)?existing[entry.serial]:new Bubble(entry);
        if(!existing.count(entry.serial))content->addChild(row);
        kept.insert(entry.serial);rows.push_back(row);groupedRows.push_back(grouped);
        previous=entry.chat.mFromID;previous_name=entry.chat.mFromName;previous_time=entry.arrived;
    }
    for(size_t i=0;i<rows.size();++i){
        const bool bottomCap=i+1==rows.size()||!groupedRows[i+1];
        gaps.push_back(bottomCap?12:0);
        height+=rows[i]->arrange(llmax(1,width-34),groupedRows[i],bottomCap,bodyFont,captionFont)+gaps.back();
    }
    for(const auto& entry:existing)if(!kept.count(entry.first)){content->removeChild(entry.second);delete entry.second;}
    height=llmax(height,scroller->getRect().getHeight()-4);content->reshape(width,height);
    S32 top=height-12;
    for(size_t i=0;i<rows.size();++i)
    {
        const auto found=std::find_if(messages.begin(),messages.end(),[&](const Message& e){return e.serial==rows[i]->serial();});
        const bool mine=found!=messages.end() && found->chat.mFromID==gAgent.getID() && found->chat.mSourceType==CHAT_SOURCE_AGENT;
        const S32 h=rows[i]->getRect().getHeight();rows[i]->setOrigin(mine?30:4,top-h);top-=h+gaps[i];
    }
    if(follow)scroller->goToBottom();
    else if(filtering)scroller->goToTop();
    else
    {
        // Preserve the reader's distance from the top, including after reflow.
        const S32 position=llmin(old_pos,llmax(0,height-scroller->getRect().getHeight()));
        S32 top_edge=height-position;
        for(auto* row:rows)if(row->serial()==anchor){top_edge=row->getRect().mTop-anchor_offset;break;}
        scroller->scrollToShowRect(LLRect(0,top_edge,width,llmax(0,top_edge-scroller->getContentWindowRect().getHeight())));
    }
    getChild<LLTextBox>("aurexa_pack_text_empty")->setVisible(rows.empty());
    getChild<LLTextBox>("aurexa_pack_text_empty")->setText(std::string(filter.empty()?"Messages appear here as nearby chat arrives.":"No messages match your search."));
    mConversationLatest=false;mConversationRevision=revision;mConversationWidth=width;mConversationFilter=filter;
    mConversationFontSize=fontSize();mConversationFontFamily=fontFamily();mConversationScale=scale;
    mConversationOrbit=orbit;mConversationCompact=compact;
}
bool LLFloaterAurexaPeople::postBuild()
{
    getChild<LLButton>("add")->setClickedCallback([](LLUICtrl*,const LLSD&){
        LLFloaterAvatarPicker::show([](const uuid_vec_t& ids,const std::vector<LLAvatarName>&){
            for(const auto& id:ids)if(id!=gAgent.getID()&&!AurexaSocial::favorite(id))AurexaSocial::toggleFavorite(id);
            LLVOAvatar::invalidateNameTags();
        },true,true,true);
    });
    getChild<LLButton>("remove")->setClickedCallback([this](LLUICtrl*,const LLSD&){
        const LLUUID id=selectedPerson(this);if(AurexaSocial::favorite(id))AurexaSocial::toggleFavorite(id);LLVOAvatar::invalidateNameTag(id);
    });
    getChild<LLButton>("message")->setClickedCallback([this](LLUICtrl*,const LLSD&){const LLUUID id=selectedPerson(this);if(id.notNull())LLAvatarActions::startIM(id);});
    getChild<LLButton>("profile")->setClickedCallback([this](LLUICtrl*,const LLSD&){const LLUUID id=selectedPerson(this);if(id.notNull())LLAvatarActions::showProfile(id);});
    getChild<LLCheckBoxCtrl>("highlight")->setCommitCallback([](LLUICtrl* c,const LLSD&){gSavedPerAccountSettings.setBOOL("AurexaHighlightPeople",c->getValue().asBoolean());LLVOAvatar::invalidateNameTags();});
    for(const auto& entry:std::map<std::string,std::string>{{"friend_color","AurexaFriendColor"},{"favorite_color","AurexaFavoriteColor"}})
    {
        auto* swatch=getChild<LLColorSwatchCtrl>(entry.first);swatch->setCanApplyImmediately(false);
        const std::string setting=entry.second;
        swatch->setOnSelectCallback([setting](LLUICtrl* c,const LLSD&){LLColor4 color(c->getValue());color.mV[3]=1.f;gSavedPerAccountSettings.setColor4(setting,color);LLVOAvatar::invalidateNameTags();});
    }
    auto* individual=getChild<LLColorSwatchCtrl>("person_color");individual->setCanApplyImmediately(false);
    individual->setOnSelectCallback([this](LLUICtrl* c,const LLSD&){
        const LLUUID id=selectedPerson(this);if(id.isNull())return;
        LLSD colors=gSavedPerAccountSettings.getLLSD("AurexaPersonColors");
        LLColor4 color(c->getValue());color.mV[3]=1.f;colors[id.asString()]=color.getValue();
        gSavedPerAccountSettings.setLLSD("AurexaPersonColors",colors);LLVOAvatar::invalidateNameTag(id);
    });
    getChild<LLButton>("reset_color")->setClickedCallback([this](LLUICtrl*,const LLSD&){
        const LLUUID id=selectedPerson(this);LLSD colors=gSavedPerAccountSettings.getLLSD("AurexaPersonColors");colors.erase(id.asString());
        gSavedPerAccountSettings.setLLSD("AurexaPersonColors",colors);LLVOAvatar::invalidateNameTag(id);
    });
    getChild<LLScrollListCtrl>("favorites")->setCommitCallback([this](LLUICtrl*,const LLSD&){
        LLColor4 color=LLColor4::white;AurexaSocial::nameColor(selectedPerson(this),true,color);getChild<LLColorSwatchCtrl>("person_color")->setOriginal(color);
    });
    return true;
}
void LLFloaterAurexaPeople::onOpen(const LLSD& key)
{
    LLFloater::onOpen(key);mSnapshot=LLSD();refreshPeople();
    getChild<LLCheckBoxCtrl>("highlight")->setValue(gSavedPerAccountSettings.getBOOL("AurexaHighlightPeople"));
    getChild<LLColorSwatchCtrl>("friend_color")->setOriginal(gSavedPerAccountSettings.getColor4("AurexaFriendColor"));
    getChild<LLColorSwatchCtrl>("favorite_color")->setOriginal(gSavedPerAccountSettings.getColor4("AurexaFavoriteColor"));
}
void LLFloaterAurexaPeople::refreshPeople()
{
    const LLSD data=AurexaSocial::people();if(llsd_equals(data,mSnapshot))return;
    const LLUUID selected=selectedPerson(this);auto* list=getChild<LLScrollListCtrl>("favorites");list->deleteAllItems();
    for(auto it=data.beginMap();it!=data.endMap();++it)
    {
        LLUUID id(it->first);if(id.isNull())continue;
        LLAvatarName name;
        const bool cached=LLAvatarNameCache::get(id,&name);
        std::string label=cached?name.getCompleteName():it->second.isString()?it->second.asString():it->first;
        if(!cached)
        {
            const LLUUID owner=gAgent.getID();
            LLAvatarNameCache::get(id,[owner](const LLUUID& who,const LLAvatarName& resolved){
                if(owner!=gAgent.getID())return;
                LLSD current=AurexaSocial::people();
                if(current.has(who.asString())){current[who.asString()]=resolved.getCompleteName();gSavedPerAccountSettings.setLLSD("AurexaFavoritePeople",current);}
            });
        }
        LLSD row;row["value"]=id;row["columns"][0]["column"]="name";row["columns"][0]["value"]="★ "+label;list->addElement(row);
    }
    list->selectByID(selected);mSnapshot=data;
}
void LLFloaterAurexaPeople::draw()
{
    refreshPeople();const bool selected=selectedPerson(this).notNull();
    getChild<LLColorSwatchCtrl>("person_color")->setEnabled(selected);getChild<LLButton>("reset_color")->setEnabled(selected);
    for(const auto* name:{"remove","message","profile"})getChild<LLButton>(name)->setEnabled(selected);
    LLFloater::draw();
}
