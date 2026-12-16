// SPDX-License-Identifier: LGPL-2.1-only
#include "llviewerprecompiledheaders.h"
#include "llrpoutfitcatalog.h"
#include "llrpoutfitcatalogpolicy.h"
#include "llaurexashopaccount.h"
#include "llaurexashopapi.h"
#include "llaurexarp.h"
#include "llfloateraurexarp.h" // AeloRPDraw: shared redesign drawing
#include "llaurexaprofiledraw.h"
#include "llaeloavatarportrait.h"
#include "llaeloscrollfloater.h"
#include "lldir.h"
#include "llagent.h"
#include "llagentui.h"
#include "llavatarnamecache.h"
#include "llbase64.h"
#include "llbutton.h"
#include "llappearancemgr.h"
#include "llcommandhandler.h"
#include "llclipboard.h"
#include "llcombobox.h"
#include "llfloaterreg.h"
#include "llframetimer.h"
#include "llfocusmgr.h"
#include "lliconctrl.h"
#include "llimagepng.h"
#include "llimagejpeg.h"
#include "llinventoryfunctions.h"
#include "llinventorymodel.h"
#include "lllineeditor.h"
#include "lllocalcliprect.h"
#include "llmutelist.h"
#include "llnotifications.h"
#include "llnotificationsutil.h"
#include "llrender2dutils.h"
#include "llscrollcontainer.h"
#include "llsdutil.h"
#include "lltextbox.h"
#include "lltexteditor.h"
#include "llurlentry.h"
#include "llurlregistry.h"
#include "llviewercontrol.h"
#include "llviewerinventory.h"
#include "llviewertexture.h"
#include "llweb.h"
#include "llwindow.h"
#include "lluri.h"
#include "workqueue.h"
#include <cctype>
#include <functional>
#include <set>

namespace RPOutfitCatalog
{
namespace
{
class OutfitLink final : public LLCommandHandler
{
public:
    OutfitLink() : LLCommandHandler("aelo_outfit", UNTRUSTED_THROTTLE) {}
    bool canHandleUntrusted(const LLSD& tokens, const LLSD&, LLMediaCtrl* web, const std::string& nav) override
    { return tokens.size() == 1 && Policy::navigation(tokens[0].asString(), nav, web != nullptr); }
    bool handle(const LLSD& tokens, const LLSD&, const std::string&, LLMediaCtrl*) override
    {
        if (tokens.size() != 1) return false;
        const auto id = Policy::reference(tokens[0].asString());
        if (id.empty()) return false;
        open(id);
        return true;
    }
} outfitLink;

class OutfitUrl final : public LLUrlEntryBase
{
public:
    OutfitUrl()
    {
        mPattern = boost::regex("(?:secondlife:///app/aelo_outfit/|https://(?:(?:outfits|shop)\\.aeloviewer\\.com|aelo-outfit-catalog-production\\.up\\.railway\\.app|decoration-shop-production-94e1\\.up\\.railway\\.app)/outfits/)(?:[2-9A-HJ-NP-Z]{12}|[A-Za-z0-9_-]{22})/?(?![A-Za-z0-9_/-])", boost::regex::icase);
        mMenuName = "menu_url_slapp.xml";
        mTooltip = "Open this outfit in Aelo's native Outfit Catalog";
    }
    std::string getUrl(const std::string& value) const override { return Policy::viewerLink(Policy::fromLink(value)); }
    std::string getLabel(const std::string& value, const LLUrlLabelCallback&) override { return "Outfit · " + Policy::fromLink(value); }
};
// Fit pixels while drawing; never move a control to fit its image. Scroll
// containers reshape their document independently of the selected card.
class Poster : public LLIconCtrl
{
public:
    explicit Poster(const Params& p) : LLIconCtrl(p) {}
    // The picture's real size: its texture may be stretched to power-of-two sides.
    void sourceSize(S32 width, S32 height) { mSourceW = width; mSourceH = height; }
    void draw() override
    {
        const auto image=getImage();
        if(image.notNull())
        {
            const auto box=getLocalRect();
            const S32 sourceW=mSourceW>1?mSourceW:image->getWidth(),sourceH=mSourceH>1?mSourceH:image->getHeight();
            const F32 fit=llmin(static_cast<F32>(box.getWidth())/llmax(1,sourceW),
                               static_cast<F32>(box.getHeight())/llmax(1,sourceH));
            const S32 width=ll_round(sourceW*fit),height=ll_round(sourceH*fit);
            const S32 x=(box.getWidth()-width)/2,y=(box.getHeight()-height)/2;
            image->draw(LLRect(x,y+height,x+width,y),LLColor4::white % getDrawContext().mAlpha);
        }
        LLUICtrl::draw();
    }
private:
    S32 mSourceW = 0, mSourceH = 0;
};
// The look's 360-degree turn: drag sideways to turn it.
class Spin final : public Poster
{
public:
    Spin(const Params& p, Catalog& catalog) : Poster(p), mCatalog(catalog) {}
    bool handleMouseDown(S32 x, S32, MASK) override { mX=x; mCatalog.grabbed(); gFocusMgr.setMouseCapture(this); return true; }
    bool handleMouseUp(S32, S32, MASK) override { if(hasMouseCapture())gFocusMgr.setMouseCapture(nullptr); return true; }
    bool handleHover(S32 x, S32 y, MASK mask) override
    {
        if(getImage().notNull())getWindow()->setCursor(UI_CURSOR_HAND);
        if(hasMouseCapture() && std::abs(x-mX)>=8) { mCatalog.grabbed(); mCatalog.rotate((mX-x)/8); mX=x; return true; }
        Poster::handleHover(x,y,mask);
        return true;
    }
private: Catalog& mCatalog; S32 mX=0;
};

const char* const heartPath = "path:12,20 4.2,12.3 3.2,9.3 4.4,6.2 7.2,4.6 10,5 12,7.2 14,5 16.8,4.6 19.6,6.2 20.8,9.3 19.8,12.3 12,20";
const char* const hangerPath = "path:12,7 12,5.5 13.4,4.2 12,3 10.6,4.2|12,7 3,15 3,17 21,17 21,15 12,7";

bool over(const LLView* view, const LLRect& box)
{
    S32 x = 0, y = 0;
    LLUI::getInstance()->getMousePositionLocal(view, &x, &y);
    return box.pointInRect(x, y);
}

// One look in the grid: its picture, name, creator and a heart to save it.
class TileView final : public LLPanel
{
public:
    TileView(const Params& p, Catalog& catalog, const LLSD& card) : LLPanel(p), mCatalog(catalog), mCard(card) {}
    LLRect photoBox() const { return LLRect(8, getRect().getHeight() - 8, getRect().getWidth() - 8, 56); }
    LLRect heartBox() const { const auto b = photoBox(); return LLRect(b.mRight - 40, b.mTop - 8, b.mRight - 8, b.mTop - 40); }
    void draw() override
    {
        const auto c = AeloRPDraw::colors();
        const bool hover = over(this, getLocalRect());
        const bool chosen = mCatalog.tileSelected(mCard);
        AeloRPDraw::card(getLocalRect(), chosen, 14.f, 1.f);
        if (hover && !chosen) AurexaProfileDraw::rounded(getLocalRect(), 14.f, c.text % .05f, c.text % .05f);
        if (chosen)
        {
            LLRect ring = getLocalRect();
            ring.stretch(-1);
            gl_rect_2d(ring, c.accent, false);
        }
        const auto photo = photoBox();
        AurexaProfileDraw::rounded(photo, 10.f, c.accent % .22f, c.text % .05f);
        LLPanel::draw();
        // Heart
        const auto heart = heartBox();
        const bool saved = mCatalog.saved(mCard);
        AurexaProfileDraw::ellipse(heart, LLColor4(0.f, 0.f, 0.f, over(this, heart) ? .62f : .45f));
        LLRect glyph(heart);
        glyph.stretch(-8);
        if (saved) AeloRPDraw::icon(heartPath, glyph, LLColor4(.95f, .55f, .68f, 1.f), 3.2f);
        else AeloRPDraw::icon(heartPath, glyph, LLColor4::white, 1.9f);
        // Name and credit
        const S32 w = getRect().getWidth() - 24;
        AeloRPDraw::text(mCard["title"].asString(), 12, 38, c.text, true, w, 0, false);
        std::string credit;
        if (mCard["mine"].asBoolean())
            credit = Policy::visibility(mCard["audience"].asString(), mCard["review"].asString(), mCard["listed"].asBoolean());
        else
        {
            credit = "by " + mCard["publisher"].asString();
            auto style = mCard["style"].asString();
            if (!style.empty() && style != "other") { style[0] = static_cast<char>(toupper(style[0])); credit += " \xC2\xB7 " + style; }
        }
        AeloRPDraw::text(credit, 12, 18, c.muted, false, w);
    }
    bool handleMouseDown(S32 x, S32 y, MASK) override
    {
        if (heartBox().pointInRect(x, y)) mCatalog.heart(mCard);
        else mCatalog.openCard(mCard);
        return true;
    }
    bool handleHover(S32, S32, MASK) override { getWindow()->setCursor(UI_CURSOR_HAND); return true; }
private:
    Catalog& mCatalog;
    LLSD mCard;
};

std::string pieceSource(const LLSD& piece)
{
    std::string creator = piece["creator"].asString();
    const auto url = piece["url"].asString();
    if (url.starts_with("https://marketplace.secondlife.com/p/"))
        return (creator.empty() ? std::string() : creator + " \xC2\xB7 ") + "Marketplace" + (piece["free"].asBoolean() ? " \xC2\xB7 Free" : "");
    if (url.starts_with("https://marketplace.secondlife.com/stores/"))
        return (creator.empty() ? std::string() : creator + " \xC2\xB7 ") + "Marketplace store";
    if (url.starts_with("https://maps.secondlife.com/secondlife/"))
    {
        auto region = url.substr(std::string("https://maps.secondlife.com/secondlife/").size());
        region = LLURI::unescape(region.substr(0, region.find('/')));
        return (creator.empty() ? std::string() : creator + " \xC2\xB7 ") + "in-world store" + (region.empty() ? "" : ", " + region);
    }
    return creator.empty() ? std::string("Creator unknown") : "Made by " + creator;
}

// The look's pieces: what each is, who made it, and either "Owned · Wear",
// "Where to buy" or the creator when no store was found.
class PieceList final : public LLAeloScrollPanel
{
public:
    PieceList(const Params& p, Catalog& catalog) : LLAeloScrollPanel(p), mCatalog(catalog) {}
    static constexpr S32 row = 50;
    S32 contentRight() const { return getRect().getWidth() - (mMaxScroll > 0 ? 16 : 0); }
    LLRect tagBox(int index, const std::string& tag) const
    {
        const S32 top = getRect().getHeight() - index * row + mScroll;
        const S32 w = AeloRPDraw::textWidth(tag, true) + 18;
        return LLRect(contentRight() - w, top - 14, contentRight(), top - 36);
    }
    std::string tag(int index) const
    {
        if (mCatalog.ownedPieces().count(index)) return "Owned \xC2\xB7 Wear";
        const auto url = mCatalog.detail()["pieces"][index]["url"].asString();
        return url.empty() ? std::string("Creator") : std::string("Where to buy");
    }
    void draw() override
    {
        clearScrollBars();
        const auto c = AeloRPDraw::colors();
        const auto& pieces = mCatalog.detail()["pieces"];
        const S32 count = static_cast<S32>(pieces.size());
        const S32 H = getRect().getHeight();
        mMaxScroll = llmax(0, count * row - H);
        mScroll = llclamp(mScroll, 0, mMaxScroll);
        LLLocalClipRect clip(getLocalRect());
        for (S32 i = 0; i < count; ++i)
        {
            const S32 top = H - i * row + mScroll;
            if (top < 0) break;
            if (top - row > H) continue;
            const auto& piece = pieces[i];
            gl_rect_2d(0, top, contentRight(), top - 1, c.text % .07f);
            // A swatch tinted from the piece's name so each piece is easy to tell apart.
            const auto hash = std::hash<std::string>{}(piece["name"].asString());
            const LLColor4 tint(.35f + F32(hash % 7) * .06f, .3f + F32((hash >> 3) % 7) * .05f, .4f + F32((hash >> 6) % 7) * .06f, 1.f);
            const LLRect swatch(0, top - 9, 32, top - 41);
            AurexaProfileDraw::rounded(swatch, 8.f, tint, tint % .7f);
            AeloRPDraw::icon(hangerPath, LLRect(swatch.mLeft + 7, swatch.mTop - 7, swatch.mRight - 7, swatch.mBottom + 7), LLColor4(1.f, 1.f, 1.f, .8f), 1.6f);
            const auto label = tag(i);
            const auto box = tagBox(i, label);
            const S32 textW = box.mLeft - 52;
            AeloRPDraw::text(piece["name"].asString(), 42, top - 17, c.text, false, textW);
            AeloRPDraw::text(pieceSource(piece), 42, top - 34, c.muted, false, textW);
            const bool owned = mCatalog.ownedPieces().count(i) > 0;
            const bool link = !owned && !piece["url"].asString().empty();
            const LLColor4 ink = owned ? c.bar : link ? c.accent : c.muted;
            const bool hot = (owned || link) && over(this, box);
            AurexaProfileDraw::rounded(box, 11.f, ink % (hot ? .3f : .16f), ink % (hot ? .3f : .16f));
            AeloRPDraw::text(label, box.getCenterX(), box.getCenterY(), owned || link ? ink : c.text, true, box.getWidth(), 1);
        }
        scrollBar(getLocalRect(), getRect().getWidth() - 7, mMaxScroll, mScroll, c.text);
        LLAeloScrollPanel::draw();
    }
    bool handleScrollWheel(S32, S32, S32 clicks) override
    {
        if (isScrolling()) return true;
        mScroll = llclamp(mScroll + clicks * row, 0, mMaxScroll);
        return true;
    }
    bool handleMouseDown(S32 x, S32 y, MASK) override
    {
        if (grabScrollBar(x, y)) return true;
        const S32 count = static_cast<S32>(mCatalog.detail()["pieces"].size());
        for (S32 i = 0; i < count; ++i)
            if (tagBox(i, tag(i)).pointInRect(x, y)) { mCatalog.pieceAction(i); return true; }
        return true;
    }
    bool handleHover(S32 x, S32 y, MASK mask) override
    {
        if (isScrolling() || x >= contentRight()) return LLAeloScrollPanel::handleHover(x, y, mask);
        const S32 count = static_cast<S32>(mCatalog.detail()["pieces"].size());
        for (S32 i = 0; i < count; ++i)
            if (tagBox(i, tag(i)).pointInRect(x, y) && tag(i) != "Creator") { getWindow()->setCursor(UI_CURSOR_HAND); break; }
        return true;
    }
    bool handleToolTip(S32 x, S32 y, MASK mask) override
    {
        if (isScrolling() || x >= contentRight()) return false;
        const auto& pieces = mCatalog.detail()["pieces"];
        const S32 index = (getRect().getHeight() - y + mScroll) / row;
        if (index < 0 || index >= static_cast<S32>(pieces.size())) return false;
        const auto label = tag(index);
        std::string tip = label == "Creator" ? "No store link was found for this piece. Look up its creator to find it."
            : label == "Where to buy" ? "Open the store for this piece in the viewer browser" : "You own this piece. Click to wear it.";
        setToolTip(tip);
        return LLAeloScrollPanel::handleToolTip(x, y, mask);
    }
    void reset()
    {
        if (isScrolling()) gFocusMgr.setMouseCapture(nullptr);
        clearScrollBars();
        mScroll = mMaxScroll = 0;
    }
private:
    Catalog& mCatalog;
    S32 mScroll = 0, mMaxScroll = 0;
};

bool localBlocked(const LLSD& card)
{
    const LLUUID owner(card["owner_key"].asString());
    return owner.notNull() && LLMuteList::getInstance()->isMuted(owner);
}
LLPointer<LLImageRaw> decode(const std::string& encoded)
{
    if (encoded.empty() || encoded.size() > 3 * 1024 * 1024) return {};
    const auto bytes = LLBase64::decodeAsString(encoded);
    if (bytes.size() < 24 || bytes.size() > 2 * 1024 * 1024) return {};
    const auto dimension = [&bytes](int offset)
    {
        U32 result = 0;
        for (int i = 0; i < 4; ++i) result = (result << 8) | static_cast<U8>(bytes[offset + i]);
        return result;
    };
    LLPointer<LLImageFormatted> image;
    if (bytes.starts_with("\x89PNG"))
    {
        if (dimension(16) > 1024 || dimension(20) > 1024) return {};
        image = new LLImagePNG;
    }
    else if (static_cast<U8>(bytes[0]) == 255 && static_cast<U8>(bytes[1]) == 216) image = new LLImageJPEG;
    else return {};
    auto* data = image->allocateData(static_cast<S32>(bytes.size()));
    if (!data) return {};
    std::copy(bytes.begin(), bytes.end(), data);
    if (!image->updateData() || image->getWidth() > 1024 || image->getHeight() > 1024) return {};
    LLPointer<LLImageRaw> raw = new LLImageRaw;
    return image->decode(raw, 0.f) ? raw : LLPointer<LLImageRaw>{};
}

// Inventory items whose names match the look's pieces.
class PieceNames final : public LLInventoryCollectFunctor
{
public:
    explicit PieceNames(const std::set<std::string>& names) : mNames(names) {}
    bool operator()(LLInventoryCategory*, LLInventoryItem* item) override
    {
        if (!item) return false;
        const auto type = item->getType();
        if (type != LLAssetType::AT_CLOTHING && type != LLAssetType::AT_OBJECT && type != LLAssetType::AT_BODYPART) return false;
        auto name = item->getName();
        LLStringUtil::toLower(name);
        return mNames.contains(name);
    }
private:
    const std::set<std::string>& mNames;
};

std::vector<LLUUID> wornItems()
{
    LLInventoryModel::cat_array_t folders;
    LLInventoryModel::item_array_t links;
    gInventory.collectDescendents(LLAppearanceMgr::instance().getCOF(), folders, links, LLInventoryModel::EXCLUDE_TRASH);
    std::vector<LLUUID> worn;
    for (const auto& link : links)
        if (link) worn.push_back(link->getLinkedUUID());
    return worn;
}
}

void registerLinks()
{
    // Called by initBase after common fonts load. URL registry construction
    // parses control rows whose default font parameters need that registry.
    static bool registered = false;
    if (!registered) { registered = true; LLUrlRegistry::instance().registerUrl(new OutfitUrl, true); }
}
void open(const std::string& reference)
{
    if (!gSavedSettings.getBOOL("AeloNativeOutfitCatalog")) { LLFloaterReg::showInstance("appearance"); return; }
    LLSD key;
    const auto id = Policy::reference(reference);
    if (!id.empty()) key["reference"] = id;
    if (auto* catalog = LLFloaterReg::getTypedInstance<Catalog>("aelo_outfit_catalog")) catalog->openFloater(key);
}
void openSignIn()
{
    if (!gSavedSettings.getBOOL("AeloNativeOutfitCatalog")) { LLFloaterReg::showInstance("appearance"); return; }
    LLSD key; key["sign_in"] = true;
    if (auto* catalog = LLFloaterReg::getTypedInstance<Catalog>("aelo_outfit_catalog")) catalog->openFloater(key);
}
void openMyUploads(const std::string& reference)
{
    if (!gSavedSettings.getBOOL("AeloNativeOutfitCatalog")) { LLFloaterReg::showInstance("appearance"); return; }
    LLSD key; key["category"] = "mine";
    const auto id = Policy::reference(reference);
    if (!id.empty()) key["reference"] = id;
    if (auto* catalog = LLFloaterReg::getTypedInstance<Catalog>("aelo_outfit_catalog")) catalog->openFloater(key);
}

namespace
{
const std::array<std::pair<const char*, const char*>, 7> styles{{
    {"All styles", ""}, {"Emo", "emo"}, {"Gothic", "gothic"}, {"Cute", "cute"}, {"Kawaii", "kawaii"}, {"Streetwear", "streetwear"}, {"Other", "other"}}};
const std::array<std::pair<const char*, const char*>, 6> collections{{
    {"nav_new", "new"}, {"nav_trending", "trending"}, {"nav_staff", "staff"}, {"nav_following", "following"},
    {"nav_favorites", "favorites"}, {"my_uploads", "mine"}}};
}

bool Catalog::postBuild()
{
    auto* oldPreview=getChild<LLIconCtrl>("preview");
    auto* parent=oldPreview->getParent();
    LLIconCtrl::Params preview; preview.name="preview"; preview.rect=oldPreview->getRect();
    preview.follows.flags=FOLLOWS_LEFT|FOLLOWS_TOP;
    preview.interactable=true; preview.mouse_opaque=true;
    parent->removeChild(oldPreview); delete oldPreview;
    parent->addChild(new Spin(preview,*this));
    // Keep the arrows and "Try on me" above the turn view.
    for (const auto* name : {"left", "right", "try", "try_undo"}) sendChildToFront(getChildView(name));
    {
        LLPanel::Params list; list.name = "piece_list"; list.rect = LLRect(0, 100, 300, 0);
        list.background_visible = false; list.mouse_opaque = true;
        mPieces = new PieceList(list, *this);
        addChild(mPieces);
    }
    const auto bind = [this](const char* name, auto callback)
    { getChild<LLButton>(name)->setClickedCallback([callback](LLUICtrl*, const LLSD&) { callback(); }); };
    bind("search", [this] { mCreatorFilter.clear();browse(); });
    bind("retry", [this] { browse(); });
    bind("sign_in", [this] { if (mSignIn != Policy::SignIn::SignedIn) signIn(); });
    bind("cancel_sign_in", [this] { stopSignIn(Policy::SignIn::SignedOut, "Sign-in canceled. Choose Sign in when ready."); });
    bind("anonymous", [this] { clear(); mPendingReference.clear(); mAnonymous=true; mToken.clear();authentication(Policy::SignIn::SignedOut);setReviewer(false);home(); });
    bind("home", [this] { home(); });
    bind("create", [this] { createCard(); });
    for (const auto& [name, category] : collections)
    {
        const std::string value = category;
        getChild<LLButton>(name)->setClickedCallback([this, value](LLUICtrl*, const LLSD&) { setCategory(value); });
    }
    for (std::size_t i = 0; i < styles.size(); ++i)
    {
        const std::string value = styles[i].second;
        getChild<LLButton>("chip_" + std::to_string(i))->setClickedCallback([this, value](LLUICtrl*, const LLSD&) { mStyle = value; browse(); });
    }
    bind("surprise", [this] { if (!mTiles.empty()) { const auto i = ll_rand(static_cast<S32>(mTiles.size())); select(mTiles[i].card); } });
    bind("filters", [this] { auto* panel=getChild<LLPanel>("filters_panel");panel->setVisible(!panel->getVisible());sendChildToFront(panel); });
    bind("apply_filters", [this] { getChild<LLPanel>("filters_panel")->setVisible(false);browse(); });
    bind("clear_filters", [this]
    {
        mCreatorFilter.clear();
        for(const auto* name:{"filter_body_fit","filter_occasion","filter_season"})getChild<LLLineEditor>(name)->clear();
        getChild<LLComboBox>("filter_presentation")->setCurrentByIndex(0);
        getChild<LLPanel>("filters_panel")->setVisible(false);browse();
    });
    getChild<LLLineEditor>("query")->setCommitCallback([this](LLUICtrl*, const LLSD&) { mCreatorFilter.clear(); browse(); });
    bind("save", [this] { action(saved(mDetail)?"unsave":"save"); });
    bind("follow", [this] { action(mDetail["following"].asBoolean() ? "unfollow" : "follow"); });
    bind("report", [this]
    {
        auto* panel = getChild<LLPanel>("report_panel"); panel->setVisible(true); sendChildToFront(panel);
        getChild<LLTextEditor>("report_reason")->setFocus(true);
    });
    bind("send_report", [this] { action("report"); });
    bind("cancel_report", [this] { getChild<LLPanel>("report_panel")->setVisible(false); getChild<LLTextEditor>("report_reason")->setText(std::string{}); });
    bind("unpublish", [this] { action("unpublish"); });
    bind("edit", [this] { action("edit"); });
    bind("delete", [this] { action("delete"); });
    bind("submit", [this]
    {
        if (!mDetail["mine"].asBoolean()) return;
        const auto handle=getHandle(); const auto selection=mSelection;
        LLSD args;args["TITLE"]=mDetail["title"];
        LLNotificationsUtil::add("AeloOutfitSubmitCatalog",args,LLSD(),[handle,selection](const LLSD& notice,const LLSD& response)
        {
            auto* self=dynamic_cast<Catalog*>(handle.get());
            if(self&&self->current()&&self->mSelection==selection&&LLNotificationsUtil::getSelectedOption(notice,response)==0)
                self->action("submit");
            return false;
        });
    });
    bind("more", [this]
    {
        mCreatorFilter=mDetail["creator_key"].asString();mCreatorName=mDetail["publisher"].asString();
        getChild<LLLineEditor>("query")->clear();browse();
    });
    bind("copy", [this]
    {
        if (mDetail["code"].asString().empty()) return;
        const auto text = utf8str_to_wstring(Policy::viewerLink(mDetail["code"].asString()));
        LLClipboard::instance().copyToClipboard(text, 0, static_cast<S32>(text.size()));
        status("Outfit link copied. Paste it in Aelo chat to open this look here.");
    });
    bind("left", [this] { grabbed(); angle(mFrame - 1); });
    bind("right", [this] { grabbed(); angle(mFrame + 1); });
    bind("try", [this] { wearOwned(true); });
    bind("try_undo", [this] { undoTry(); });
    bind("wear_owned", [this] { wearOwned(false); });
    mBuilt = true;
    return true;
}

void Catalog::status(const std::string& text) { mStatus = text; getChild<LLTextBox>("status")->setText(text); }
bool Catalog::current() const { return mSession == gAgent.getSessionID() && mBase == AurexaShopAPI::endpoint(); }
void Catalog::authentication(Policy::SignIn state,const std::string& message)
{
    mSignIn=state;
    std::string text=message;
    if(text.empty())
    {
        if(state==Policy::SignIn::SignedIn) { std::string name;LLAgentUI::buildFullname(name);text=name.empty()?"Signed in to Aelo":"Signed in as "+name; }
        else if(state==Policy::SignIn::Checking) text="Checking your Aelo sign-in…";
        else if(state==Policy::SignIn::Confirming) text="Waiting for you to approve the avatar verification prompt.";
        else if(state==Policy::SignIn::Waiting) text="Verification sent. Waiting for the account service…";
        else text="Sign in to open looks, save them and see your uploads.";
    }
    getChild<LLTextBox>("auth_state")->setText(text);
    getChild<LLTextBox>("auth_state")->setToolTip(text);
    getChild<LLButton>("sign_in")->setEnabled(!Policy::signingIn(state));
}
void Catalog::stopSignIn(Policy::SignIn state,const std::string& message)
{
    ++mAuth; mDevice.clear();mVerifier.clear();mPolling=false;
    const auto id=mProofNotification;mProofNotification.setNull();
    if(id.notNull())if(auto notice=LLNotifications::instance().find(id))LLNotifications::instance().cancel(notice);
    authentication(state,message);
}
// Reviewers approve submissions on the website; the viewer only remembers
// that this account may see review details on cards.
void Catalog::setReviewer(bool enabled) { mReviewer = enabled; }
void Catalog::home()
{
    resetSearch("new");browse();
}
void Catalog::resetSearch(const std::string& category)
{
    mPendingReference.clear(); mCreatorFilter.clear(); mCreatorName.clear();
    getChild<LLLineEditor>("query")->clear();
    mCategory = category; mStyle.clear();
    for (const auto* name : {"filter_body_fit", "filter_occasion", "filter_season"}) getChild<LLLineEditor>(name)->clear();
    getChild<LLComboBox>("filter_presentation")->setCurrentByIndex(0);
}
void Catalog::setCategory(const std::string& category)
{
    mCategory = category; mCreatorFilter.clear(); mCreatorName.clear();
    browse();
    if (category == "mine" && mToken.empty() && !Policy::signingIn(mSignIn)) signIn();
}
void Catalog::uploads() { resetSearch("mine");browse();if(mToken.empty()&&!Policy::signingIn(mSignIn))signIn(); }
void Catalog::createCard()
{
    if (!gSavedSettings.getBOOL("AeloOutfitCards")) { status("Turn on Outfit Cards in Preferences to share a look."); return; }
    // Share what you are wearing now; pieces are found from your current look.
    LLFloaterReg::showInstance("aelo_outfit_card", LLSD());
}
int Catalog::filterCount() const
{
    int count = mCreatorFilter.empty() ? 0 : 1;
    for (const auto* name : {"filter_body_fit", "filter_occasion", "filter_season"})
        if (!getChild<LLLineEditor>(name)->getText().empty()) ++count;
    if (!getChild<LLComboBox>("filter_presentation")->getValue().asString().empty()) ++count;
    return count;
}
void Catalog::controls(bool loaded)
{
    const LLSD& detail=mDetail;
    for(const auto* name:{"save","follow","report","unpublish","delete","edit","more","copy","try","submit","left","right","wear_owned"})
        getChild<LLButton>(name)->setEnabled(loaded);
    const bool mine=loaded&&detail["mine"].asBoolean();
    const bool listed=detail["audience"].asString()=="public"&&detail["listed"].asBoolean();
    const bool pendingPublic=listed&&detail["review"].asString()=="pending";
    const bool published=listed&&detail["review"].asString()=="approved";
    const bool general=detail["maturity"].asString()!="adult"&&detail["maturity"].asString()!="moderate";
    auto* publish=getChild<LLButton>("submit");
    publish->setEnabled(mine&&general&&!pendingPublic&&!published);
    publish->setToolTip(std::string(published?"This look is already listed in the catalog.":pendingPublic?"The owner approves submissions on the website: Owner Studio → Outfit Catalog.":!general?"The catalog lists General-rated looks only.":"Ask to list this look in the catalog. Your outfit code stays the same."));
    getChild<LLLineEditor>("detail_title")->setEnabled(mine);
    for(const auto* name:{"left","right"})getChild<LLButton>(name)->setEnabled(loaded&&detail["spin_frames"].asInteger()>0);
}
void Catalog::clear()
{
    const bool keepSignIn=current()&&!mToken.empty()&&mSignIn==Policy::SignIn::SignedIn;
    ++mRevision; ++mSelection; ++mLifetime;
    stopSignIn(keepSignIn?Policy::SignIn::SignedIn:Policy::SignIn::SignedOut);
    mDevice.clear(); mVerifier.clear(); mImages.clear(); mPendingImages.clear(); mFailedImages.clear();
    for (auto& tile : mTiles) tile.panel->die();
    mTiles.clear(); mDetail = LLSD(); mPage = LLSD(); mOwned.clear();
    mPendingReference.clear();
    controls(false);
    getChild<LLLineEditor>("detail_title")->clear();
    getChild<LLIconCtrl>("preview")->setImage(LLUIImagePtr{});
    if (mPieces) static_cast<PieceList*>(mPieces)->reset();
    getChild<LLPanel>("report_panel")->setVisible(false);
    getChild<LLTextEditor>("report_reason")->setText(std::string{});
    mBusy = mPolling = mAppending = false;
}
void Catalog::onOpen(const LLSD& key)
{
    if(!gSavedSettings.getBOOL("AeloNativeOutfitCatalog")) { LLFloaterReg::showInstance("appearance"); closeFloater(); return; }
    LLFloater::onOpen(key); clear();
    mAnonymous=false;
    setReviewer(false);
    mSession = gAgent.getSessionID(); mBase = AurexaShopAPI::endpoint(); mToken = AurexaShopAccount::token();
    if(key["category"].asString()=="mine")resetSearch("mine");
    mPendingReference=Policy::reference(key["reference"].asString());
    authentication(mToken.empty()?Policy::SignIn::SignedOut:Policy::SignIn::Checking);
    mOffline=false; mDisk=LLSD(); loadCache();
    browse();
    if (!mPendingReference.empty()) { LLSD card; card["id"] = mPendingReference; select(card); }
    if (key["sign_in"].asBoolean()) signIn();
}
void Catalog::onClose(bool quitting) { if(current())saveCache(); clear(); mPendingReference.clear(); LLFloater::onClose(quitting); }

void Catalog::loadCache()
{
    const auto main=LL::WorkQueue::getInstance("mainloop"), worker=LL::WorkQueue::getInstance("General");
    if(!main||!worker)return;
    const auto handle=getHandle();const auto session=mSession;const auto base=mBase;
    const auto path=gDirUtilp->getExpandedFilename(LL_PATH_CACHE,"aelo-outfit-thumbnails-"+AurexaShopAPI::sha256(base+gAgent.getID().asString())+".json");
    main->postTo(worker,[path] { return AurexaRP::readJSON(path,4*1024*1024); },[handle,session,base](LLSD cache)
    {
        auto* self=dynamic_cast<Catalog*>(handle.get());
        if(!self||!self->current()||!self->isInVisibleChain()||self->mSession!=session||self->mBase!=base||!cache["page"]["cards"].isArray()||cache["page"]["cards"].size()>24)return;
        if(LLDate::now().secondsSinceEpoch()-cache["saved_at"].asReal()>86400.)return;
        if(!self->mPage["cards"].isArray())self->mDisk=cache;
        if(self->mOffline) { self->populate(cache["page"]); self->status("Offline · Showing saved pictures. Reconnect to open looks and turn them in 3D."); }
    });
}
void Catalog::saveCache()
{
    if(!mCacheDirty||mCacheBusy||!mDisk["page"]["cards"].isArray())return;
    const auto main=LL::WorkQueue::getInstance("mainloop"), worker=LL::WorkQueue::getInstance("General");
    if(!main||!worker)return;
    const auto handle=getHandle();const auto session=mSession;
    const auto path=gDirUtilp->getExpandedFilename(LL_PATH_CACHE,"aelo-outfit-thumbnails-"+AurexaShopAPI::sha256(mBase+gAgent.getID().asString())+".json");
    mCacheDirty=false;mCacheBusy=true;
    if(!main->postTo(worker,[path,data=mDisk] { return AurexaRP::writeJSON(path,data); },[handle,session](bool)
    {
        if(auto* self=dynamic_cast<Catalog*>(handle.get());self&&self->mSession==session)self->mCacheBusy=false;
    })) { mCacheBusy=false; mCacheDirty=true; }
}

void Catalog::browse(bool reset, bool append)
{
    if (!current()) return;
    const auto code=Policy::code(getChild<LLLineEditor>("query")->getText());
    if(!code.empty())
    { LLSD card;card["id"]=code;select(card);return; }
    if (reset) { mCursor.clear(); mBack.clear(); }
    const auto revision = ++mRevision;
    const auto handle = getHandle();
    const auto requestToken = mToken;
    std::string path = "/v1/outfits/browse?category=" + mCategory;
    path += "&q=" + LLURI::escape(getChild<LLLineEditor>("query")->getText());
    path += "&style=" + LLURI::escape(mStyle);
    if(!mCreatorFilter.empty())path+="&creator="+mCreatorFilter;
    for(const auto* field:{"body_fit","occasion","season"})
        path+="&"+std::string(field)+"="+LLURI::escape(getChild<LLLineEditor>("filter_"+std::string(field))->getText());
    path+="&presentation="+LLURI::escape(getChild<LLComboBox>("filter_presentation")->getValue().asString());
    if (!mCursor.empty()) path += "&cursor=" + LLURI::escape(mCursor);
    if (!append) status("Loading looks…");
    mBusy = true; mAppending = append; mFailed = false;
    AurexaShopAPI::request(mBase, path, requestToken, LLSD(), [handle, revision, requestToken, append](LLSD page)
    {
        auto* self = dynamic_cast<Catalog*>(handle.get());
        if (!self || !self->current() || revision != self->mRevision || requestToken != self->mToken) return;
        self->mBusy = false; self->mAppending = false;
        if (page.has("error"))
        {
            self->mOffline=page["http_status"].asInteger()==0||page["http_status"].asInteger()>=500;
            if(append) { self->mNextCursor.clear(); self->status("More looks could not load. Scroll again or try later."); return; }
            if(self->mOffline&&self->mDisk["page"]["cards"].isArray())
            { self->populate(self->mDisk["page"]); self->status("Offline · Showing saved pictures. Reconnect to open looks and turn them in 3D."); }
            else { self->mFailed = true; self->status(page["error"].asString()+" · Try again in a moment."); }
            if(page["http_status"].asInteger()==401&&!requestToken.empty()) { self->stopSignIn(Policy::SignIn::Failed,"Your sign-in expired. Choose Sign in again.");AurexaShopAccount::refresh(); }
            else if(!requestToken.empty()&&self->mSignIn==Policy::SignIn::Checking)self->stopSignIn(Policy::SignIn::Failed,"Could not check your account. Try Sign in again when the service is available.");
            return;
        }
        if (!page["cards"].isArray() || page["cards"].size() > 24) { self->status("This catalog page could not be validated.");if(!requestToken.empty())self->stopSignIn(Policy::SignIn::Failed,"Could not check your account. Try Sign in again.");return; }
        if (!append) self->mPage = page;
        if(!self->mToken.empty())
        {
            if(page["account_avatar"].asString()!=gAgent.getID().asString())
            { self->stopSignIn(Policy::SignIn::Failed,"The account service could not confirm this avatar. Refresh or sign in again.");return; }
            self->authentication(Policy::SignIn::SignedIn);
        }
        self->setReviewer(page["can_review"].asBoolean());
        self->mOffline=false;
        const auto category=self->mCategory;
        if(!append && category!="mine" && category!="review")
        {
            self->mDisk=LLSD();self->mDisk["saved_at"]=LLDate::now().secondsSinceEpoch();
            self->mDisk["page"]["cards"]=LLSD::emptyArray();
            for(const auto& card:llsd::inArray(page["cards"]))
            {
                LLSD summary;
                for(const auto* field:{"id","title","publisher","body_fit","style","hearts","thumbnail","owner_key"})summary[field]=card[field];
                self->mDisk["page"]["cards"].append(summary);
            }
            self->mCacheDirty=true; self->mCacheAt=LLFrameTimer::getElapsedSeconds()+2.;
        }
        self->mNextCursor = page["next_cursor"].asString();
        self->populate(page, append);
        if (append) self->status(self->mNextCursor.empty() ? "That's every look here." : "");
        else if(page["cards"].size())self->status(category=="mine"?"Your uploads · Private and pending looks appear here too.":self->mToken.empty()?"Sign in to open a look, turn it in 3D and see where its pieces are from.":"");
        else self->status(category=="mine"?"No uploads yet. Choose Share my look to share what you're wearing.":"No looks match yet. Try another style or clear your filters.");
        if(self->mSignIn==Policy::SignIn::SignedIn&&!self->mPendingReference.empty()&&!self->mDetail.has("id"))
        { LLSD card;card["id"]=self->mPendingReference;self->select(card); }
    });
}

void Catalog::populate(const LLSD& page, bool append)
{
    if (!append)
    {
        for (auto& tile : mTiles) tile.panel->die();
        mTiles.clear();
    }
    auto* content = getChild<LLPanel>("cards");
    for (const auto& card : llsd::inArray(page["cards"]))
    {
        if (localBlocked(card)) continue;
        if (mTiles.size() >= 240) break;
        Tile tile; tile.card = card;
        if (card.has("saved")) mSaved[card["id"].asString()] = card["saved"].asBoolean();
        LLPanel::Params p; p.name = "outfit_tile"; p.background_visible = false; p.mouse_opaque = true;
        tile.panel = new TileView(p, *this, card); content->addChild(tile.panel);
        LLIconCtrl::Params image; image.name = "poster"; image.mouse_opaque = false;
        tile.photo = new Poster(image); tile.panel->addChild(tile.photo);
        tile.panel->setToolTip("Open " + card["title"].asString());
        mTiles.push_back(tile);
    }
    layout();
    if (!append) getChild<LLScrollContainer>("grid")->goToTop();
}

bool Catalog::saved(const LLSD& card) const
{
    const auto found = mSaved.find(card["id"].asString());
    return found != mSaved.end() ? found->second : card["saved"].asBoolean();
}

void Catalog::heart(const LLSD& card)
{
    const auto id = card["id"].asString();
    if (id.empty()) return;
    if (mToken.empty() || mSignIn != Policy::SignIn::SignedIn)
    {
        status("Sign in to save looks to your Lookbook.");
        if (!Policy::signingIn(mSignIn)) signIn();
        return;
    }
    const bool was = saved(card);
    mSaved[id] = !was;
    if (mDetail["id"].asString() == id) mDetail["saved"] = !was;
    const auto handle = getHandle();
    LLSD body; body["id"] = id;
    AurexaShopAPI::request(mBase, std::string("/v1/outfits/") + (was ? "unsave" : "save"), mToken, body, [handle, id, was](LLSD result)
    {
        auto* self = dynamic_cast<Catalog*>(handle.get());
        if (!self || !self->current()) return;
        if (result.has("error"))
        {
            self->mSaved[id] = was;
            if (self->mDetail["id"].asString() == id) self->mDetail["saved"] = was;
            self->status(result["error"].asString());
            return;
        }
        self->mSaved[id] = result["saved"].asBoolean();
        if (self->mDetail["id"].asString() == id) self->mDetail["saved"] = result["saved"];
        self->status(result["saved"].asBoolean() ? "Saved to your Lookbook." : "Removed from your Lookbook.");
    });
}

void Catalog::select(const LLSD& card)
{
    if (card.isUndefined() || localBlocked(card)) return;
    const auto reference = Policy::reference(card["id"].asString());
    if (reference.empty()) return;
    mPendingReference = reference;
    if(mOffline) { status("Reconnect to open this look."); return; }
    if (mToken.empty()) { status("Sign in to open looks, turn them in 3D and see where their pieces are from."); if(!Policy::signingIn(mSignIn))signIn(); return; }
    if(mSignIn!=Policy::SignIn::SignedIn) { status("Checking your sign-in before opening this look…");return; }
    const auto selection = ++mSelection;
    const auto handle = getHandle();
    const bool sameCard = mDetail["id"].asString() == card["id"].asString();
    if (!sameCard) { mDetail = LLSD(); mFrame = 0; mOwned.clear(); if (mPieces) static_cast<PieceList*>(mPieces)->reset(); }
    controls(sameCard);
    if (!sameCard)
    {
        getChild<LLLineEditor>("detail_title")->clear();
        getChild<LLIconCtrl>("preview")->setImage(LLUIImagePtr{});
        getChild<LLPanel>("report_panel")->setVisible(false);
        getChild<LLTextEditor>("report_reason")->setText(std::string{});
        status("Opening look…");
    }
    AurexaShopAPI::request(mBase, "/v1/outfits/card/" + card["id"].asString(), mToken, LLSD(), [handle, selection, sameCard](LLSD result)
    {
        auto* self = dynamic_cast<Catalog*>(handle.get());
        if (!self || !self->current() || self->mSelection != selection) return;
        if (result.has("error") || localBlocked(result["card"]))
        {
            if(result["http_status"].asInteger()==401) { self->clear();self->stopSignIn(Policy::SignIn::Failed,"Your sign-in expired. Choose Sign in again.");AurexaShopAccount::refresh(); }
            self->status("This look is unavailable. Refresh the catalog or check your sign-in.");return;
        }
        const int frame = self->mFrame;
        self->mDetail = result["card"];
        self->setReviewer(self->mReviewer || self->mDetail["can_review"].asBoolean());
        self->controls(true);
        self->mDetail["saved"]=result["saved"];
        self->mSaved[self->mDetail["id"].asString()] = result["saved"].asBoolean();
        self->mAccessUntil=LLFrameTimer::getElapsedSeconds()+30.;
        if (sameCard) self->mFrame = frame;
        else
        {
            self->getChild<LLLineEditor>("detail_title")->setText(self->mDetail["title"].asString());
            self->status("");
        }
        self->findOwned();
        self->images();
    });
}

// Which of the look's pieces are already in your inventory, by name.
void Catalog::findOwned()
{
    mOwned.clear();
    std::set<std::string> names;
    for (const auto& piece : llsd::inArray(mDetail["pieces"]))
    {
        auto name = piece["name"].asString();
        LLStringUtil::toLower(name);
        if (!name.empty()) names.insert(name);
    }
    if (names.empty()) return;
    LLInventoryModel::cat_array_t folders;
    LLInventoryModel::item_array_t items;
    PieceNames match(names);
    gInventory.collectDescendentsIf(gInventory.getRootFolderID(), folders, items, LLInventoryModel::EXCLUDE_TRASH, match);
    int index = 0;
    for (const auto& piece : llsd::inArray(mDetail["pieces"]))
    {
        auto name = piece["name"].asString();
        LLStringUtil::toLower(name);
        const auto creator = piece["creator"].asString();
        LLUUID best;
        for (const auto& item : items)
        {
            if (!item) continue;
            auto itemName = item->getName();
            LLStringUtil::toLower(itemName);
            if (itemName != name) continue;
            // Prefer the copy made by the same creator, then any copy.
            LLAvatarName maker;
            if (!creator.empty() && LLAvatarNameCache::get(item->getCreatorUUID(), &maker) && maker.getDisplayName() == creator)
            { best = item->getUUID(); break; }
            if (best.isNull()) best = item->getUUID();
        }
        if (best.notNull()) mOwned[index] = best;
        ++index;
    }
}

void Catalog::wearOwned(bool trying)
{
    if (mOwned.empty()) { status("You don't own any pieces of this look yet. Use Where to buy on each piece."); return; }
    uuid_vec_t wear;
    for (const auto& [index, item] : mOwned)
        if (!get_is_item_worn(item)) wear.push_back(item);
    if (wear.empty()) { status("You're already wearing every piece of this look that you own."); return; }
    if (trying)
    {
        // Remember the current look so it can be put back.
        if (mTried.empty()) mBeforeTry = wornItems();
        for (const auto& item : wear)
            if (std::find(mTried.begin(), mTried.end(), item) == mTried.end()) mTried.push_back(item);
    }
    LLAppearanceMgr::instance().wearItemsOnAvatar(wear, true, false);
    status(trying ? llformat("Trying on %d piece%s you own. Choose Put my look back when you're done.", S32(wear.size()), wear.size() == 1 ? "" : "s")
                  : llformat("Wearing %d piece%s you own.", S32(wear.size()), wear.size() == 1 ? "" : "s"));
}

void Catalog::undoTry()
{
    if (mTried.empty()) return;
    uuid_vec_t remove;
    for (const auto& item : mTried)
        if (std::find(mBeforeTry.begin(), mBeforeTry.end(), item) == mBeforeTry.end()) remove.push_back(item);
    const auto before = mBeforeTry;
    mTried.clear(); mBeforeTry.clear();
    const auto restore = [before]
    {
        // Anything the try-on replaced, like hair or a skin, goes back on.
        uuid_vec_t missing;
        for (const auto& item : before)
            if (!get_is_item_worn(item) && gInventory.getItem(item)) missing.push_back(item);
        if (!missing.empty()) LLAppearanceMgr::instance().wearItemsOnAvatar(missing, true, false);
    };
    if (remove.empty()) restore();
    else LLAppearanceMgr::instance().removeItemsFromAvatar(remove, restore);
    status("Your own look is back.");
}

void Catalog::pieceAction(int index)
{
    if (index < 0 || index >= mDetail["pieces"].size()) return;
    const auto& piece = mDetail["pieces"][index];
    if (const auto owned = mOwned.find(index); owned != mOwned.end())
    {
        LLAppearanceMgr::instance().wearItemOnAvatar(owned->second, true, false);
        status("Wearing " + piece["name"].asString() + ".");
        return;
    }
    const auto url = piece["url"].asString();
    if (!url.starts_with("https://marketplace.secondlife.com/p/") &&
        !url.starts_with("https://marketplace.secondlife.com/stores/") &&
        !url.starts_with("https://maps.secondlife.com/secondlife/")) return;
    status("Opening " + LLURI(url).hostName() + " in the viewer browser.");
    LLWeb::loadURLInternal(url);
}

void Catalog::action(const std::string& name)
{
    if (!mDetail.has("id") || mToken.empty()) return;
    const auto handle = getHandle(); const auto selection = mSelection;
    LLSD body; body["id"] = mDetail["id"];
    if(name=="submit")body["consent"]=true;
    if(name=="edit") { body["title"]=getChild<LLLineEditor>("detail_title")->getText();body["revision"]=mDetail["revision"]; }
    if (name == "report")
    {
        auto reason = getChild<LLTextEditor>("report_reason")->getText(); LLStringUtil::trim(reason);
        if (reason.empty()) { status("Tell the reviewer what needs attention before sending your report."); return; }
        body["reason"] = reason;
    }
    if (name == "delete")
    {
        // A second deliberate click is required for permanent removal.
        if (!mDetail["confirm_delete"].asBoolean()) { mDetail["confirm_delete"] = true; status("Click Delete again to permanently remove your look and its pictures."); return; }
    }
    AurexaShopAPI::request(mBase, "/v1/outfits/" + name, mToken, body, [handle, selection, name](LLSD result)
    {
        auto* self = dynamic_cast<Catalog*>(handle.get());
        if (!self || !self->current() || self->mSelection != selection) return;
        if (result.has("error")) { self->status(result["error"].asString());if(result["http_status"].asInteger()==401){self->stopSignIn(Policy::SignIn::Failed,"Your sign-in expired. Choose Sign in again.");AurexaShopAccount::refresh();}return; }
        if(name=="submit") { self->resetSearch("mine");self->browse();self->select(result["card"]);self->status("Sent for review. Your look stays under My uploads meanwhile.");return; }
        if (name == "follow" || name == "unfollow") self->mDetail["following"] = result["following"];
        if(name=="edit") { self->mDetail["revision"]=result["revision"];self->mDetail["title"]=self->getChild<LLLineEditor>("detail_title")->getText(); }
        if(name=="save"||name=="unsave") { self->mDetail["saved"]=result["saved"];self->mSaved[self->mDetail["id"].asString()]=result["saved"].asBoolean(); }
        if(name=="report") { self->getChild<LLPanel>("report_panel")->setVisible(false);self->getChild<LLTextEditor>("report_reason")->setText(std::string{}); }
        self->status(name == "save" ? "Saved to your Lookbook." : name == "unsave" ? "Removed from your Lookbook." :
            name == "follow" ? "Following " + self->mDetail["publisher"].asString() + "." : name == "unfollow" ? "Unfollowed." :
            name == "report" ? "Thanks. Your report went to the reviewers." : name == "edit" ? "Name saved." : "Updated.");
        if (name == "delete" || name == "unpublish") { self->clear(); self->browse(); }
    });
}

void Catalog::signIn()
{
    if (!current() || gAgent.getID().isNull()) { status("Log into your avatar first, then sign in here."); return; }
    if(Policy::signingIn(mSignIn)||mSignIn==Policy::SignIn::SignedIn)return;
    mAnonymous=false;
    const auto existing=AurexaShopAccount::token();
    if(!existing.empty())
    {
        mToken=existing;authentication(Policy::SignIn::Checking);AurexaShopAccount::refresh();browse();
        if (!mPendingReference.empty()) { LLSD card;card["id"]=mPendingReference;select(card); }
        return;
    }
    const auto auth = ++mAuth; const auto handle = getHandle();
    authentication(Policy::SignIn::Checking);
    mVerifier = AurexaShopAPI::sha256(LLUUID::generateNewID().asString() + LLUUID::generateNewID().asString());
    LLSD body; body["avatar"] = gAgent.getID().asString(); body["mode"] = "link";
    body["code_challenge_method"] = "S256"; body["code_challenge"] = AurexaShopAPI::challenge(mVerifier);
    status("Checking the trusted account service…");
    AurexaShopAPI::request(mBase, "/v1/auth/device", "", body, [handle, auth](LLSD result)
    {
        auto* self = dynamic_cast<Catalog*>(handle.get());
        if (!self || !self->current() || self->mAuth != auth) return;
        if (result.has("error")) { self->stopSignIn(Policy::SignIn::Failed,result["error"].asString());return; }
        self->mDevice = result["device_code"].asString();
        if(self->mDevice.empty()||self->mDevice.size()>128) { self->stopSignIn(Policy::SignIn::Failed,"The sign-in service returned an invalid code. Try again.");return; }
        self->mExpires = LLFrameTimer::getElapsedSeconds() + 600.; self->mNextPoll = LLFrameTimer::getElapsedSeconds() + 5.;
        self->authentication(Policy::SignIn::Confirming,"Code "+result["user_code"].asString()+" · Approve the avatar verification prompt to continue.");
        self->status("");
        AurexaShopAccount::sendProof(result["service_avatar"].asString(), result["user_code"].asString(),[handle,auth](LLSD proof)
        {
            auto* target=dynamic_cast<Catalog*>(handle.get());
            if(!target||!target->current()||target->mAuth!=auth)
            {
                if(proof["notification"].asUUID().notNull())if(auto notice=LLNotifications::instance().find(proof["notification"].asUUID()))LLNotifications::instance().cancel(notice);
                return;
            }
            if(proof.has("error")) { target->stopSignIn(Policy::SignIn::Failed,proof["error"].asString());return; }
            const auto state=proof["status"].asString();
            if(state=="confirmation_required")target->mProofNotification=proof["notification"].asUUID();
            else if(state=="sent") { target->mProofNotification.setNull();target->authentication(Policy::SignIn::Waiting);target->mNextPoll=LLFrameTimer::getElapsedSeconds()+1.; }
            else if(state=="cancelled") { target->mProofNotification.setNull();target->stopSignIn(Policy::SignIn::SignedOut,"Sign-in canceled. Choose Sign in to try again."); }
        });
    });
}
void Catalog::poll()
{
    const auto now = LLFrameTimer::getElapsedSeconds();
    if (mDevice.empty() || mPolling || now < mNextPoll) return;
    if (now >= mExpires) { stopSignIn(Policy::SignIn::Failed,"That verification code expired. Choose Sign in to try again.");return; }
    if(mSignIn!=Policy::SignIn::Waiting)return;
    mPolling = true; mNextPoll = now + 5.;
    const auto handle = getHandle(); const auto auth = mAuth;
    LLSD body; body["device_code"] = mDevice; body["code_verifier"] = mVerifier;
    AurexaShopAPI::request(mBase, "/v1/auth/token", "", body, [handle, auth](LLSD result)
    {
        auto* self = dynamic_cast<Catalog*>(handle.get());
        if (!self || !self->current() || self->mAuth != auth) return;
        self->mPolling = false;
        if (result.has("error")) { self->stopSignIn(Policy::SignIn::Failed,result["error"].asString());return; }
        const auto state=result["status"].asString();
        if(state=="authorization_pending"||state=="slow_down")
        { self->mNextPoll=LLFrameTimer::getElapsedSeconds()+llclamp(result["interval"].asInteger(),5,30);self->authentication(Policy::SignIn::Waiting);return; }
        if (result["avatar"].asString() != gAgent.getID().asString() || result["access_token"].asString().empty())
        { self->stopSignIn(Policy::SignIn::Failed,"The sign-in response did not match this avatar. Try signing in again.");return; }
        if (!AurexaShopAccount::adopt(result["access_token"].asString())) { self->stopSignIn(Policy::SignIn::Failed,"The account token could not be saved. Try signing in again.");return; }
        self->mToken = AurexaShopAccount::token();self->stopSignIn(Policy::SignIn::SignedIn);
        AurexaShopAccount::refresh(); self->browse();
        if (!self->mPendingReference.empty()) { LLSD card;card["id"]=self->mPendingReference;self->select(card); }
    });
}

// Loads a picture into the cache; with a control, shows it there once ready.
// Without one it only fetches ahead (the next angles of a turn).
void Catalog::image(const std::string& path, LLIconCtrl* control)
{
    const auto cached = mImages.find(path);
    if (cached != mImages.end())
    {
        cached->second.touched=LLFrameTimer::getElapsedSeconds();
        if (control)
        {
            control->setImage(cached->second.texture);
            if (auto* poster = dynamic_cast<Poster*>(control)) poster->sourceSize(cached->second.width, cached->second.height);
        }
        return;
    }
    const auto failed=mFailedImages.find(path);
    if(failed!=mFailedImages.end()&&LLFrameTimer::getElapsedSeconds()<failed->second)return;
    if (mPendingImages.contains(path) || mPendingImages.size() >= 4) return;
    mPendingImages[path] = true;
    const auto handle = getHandle(); const auto session = mSession; const auto token = mToken; const auto lifetime=mLifetime;
    const auto received=[handle, session, token, lifetime, path](LLSD result)
    {
        auto* self = dynamic_cast<Catalog*>(handle.get());
        if (!self || !self->current() || session != self->mSession || token != self->mToken || lifetime!=self->mLifetime) return;
        if(!self->isInVisibleChain()||self->isMinimized()) { self->mPendingImages.erase(path);return; }
        const auto main = LL::WorkQueue::getInstance("mainloop"), worker = LL::WorkQueue::getInstance("General");
        if (result.has("error") || !main || !worker)
        {
            self->mPendingImages.erase(path); self->mFailedImages[path]=LLFrameTimer::getElapsedSeconds()+30.;
            if(path.starts_with("/v1/outfits/spin/")&&result["http_status"].asInteger()==403) { self->clear(); self->status("This look's 3D turn is no longer shared with you. Refresh the catalog."); }
            return;
        }
        if(path.starts_with("/v1/outfits/thumbnail/")&&path.ends_with("?tier=256")&&self->mDisk["page"]["cards"].isArray()&&!self->mOffline)
        {
            constexpr std::string_view prefix="/v1/outfits/thumbnail/";
            const auto id=path.substr(prefix.size(),path.find('?')-prefix.size());
            for(const auto& card:llsd::inArray(self->mDisk["page"]["cards"]))if(card["id"].asString()==id)
            { self->mDisk["posters"][path]=result["image"];self->mCacheDirty=true;self->mCacheAt=LLFrameTimer::getElapsedSeconds()+2.;break; }
        }
        main->postTo(worker, [encoded = result["image"].asString()] { return decode(encoded); },
            [handle, session, token, lifetime, path](const LLPointer<LLImageRaw>& raw)
            {
                auto* current = dynamic_cast<Catalog*>(handle.get());
                if (!current || !current->current() || current->mSession != session || current->mToken != token || current->mLifetime!=lifetime) return;
                current->mPendingImages.erase(path);
                if(!current->isInVisibleChain()||current->isMinimized()||!gGLManager.mInited)return;
                if (raw.isNull()) { current->mFailedImages[path]=LLFrameTimer::getElapsedSeconds()+30.; return; }
                // Textures need power-of-two sides; the real size is kept for drawing.
                LLPointer<LLImageRaw> square = raw;
                {
                    const auto up = [](S32 value) { S32 size = 1; while (size < value && size < 1024) size <<= 1; return size; };
                    const S32 w = up(raw->getWidth()), h = up(raw->getHeight());
                    if (w != raw->getWidth() || h != raw->getHeight())
                    {
                        LLPointer<LLImageRaw> source = raw; // duplicate() is not const
                        square = source->duplicate();
                        if (square.isNull() || !square->scale(w, h)) { current->mFailedImages[path]=LLFrameTimer::getElapsedSeconds()+30.; return; }
                    }
                }
                auto texture = LLViewerTextureManager::getLocalTexture(square.get(), false);
                if(!texture)return;
                texture->setAddressMode(LLTexUnit::TAM_CLAMP); texture->setFilteringOption(LLTexUnit::TFO_BILINEAR);
                const auto bytes=static_cast<std::size_t>(raw->getWidth())*raw->getHeight()*4;
                std::size_t used=0;for(const auto& [key,entry]:current->mImages)used+=entry.bytes;
                // Room for a whole 24-angle turn as well as the grid's pictures.
                while (!current->mImages.empty() && (current->mImages.size() >= 80 || used+bytes>96*1024*1024))
                {
                    auto oldest = std::min_element(current->mImages.begin(), current->mImages.end(), [](const auto& a, const auto& b) { return a.second.touched < b.second.touched; });
                    used-=oldest->second.bytes;
                    current->mImages.erase(oldest);
                }
                current->mImages[path] = {new LLUIImage("outfit_pixels", texture.get()), LLFrameTimer::getElapsedSeconds(), bytes, raw->getWidth(), raw->getHeight()};
                current->mNextImages = 0.;
            });
    };
    if(mOffline)
    {
        mPendingImages.erase(path);
        if(mDisk["posters"][path].isString()) { LLSD result;result["image"]=mDisk["posters"][path]; received(result); }
    }
    else AurexaShopAPI::request(mBase,path,mToken,LLSD(),received);
}
void Catalog::images()
{
    // The chosen look first, then the angles just ahead of it, then the grid.
    if (mDetail.has("id"))
    {
        const int frames = mDetail["spin_frames"].asInteger();
        if (frames > 0 && frames <= 48)
        {
            const auto spin = [&](int frame) { return "/v1/outfits/spin/" + mDetail["id"].asString() + "/" + std::to_string((frame % frames + frames) % frames); };
            image(spin(mFrame), getChild<LLIconCtrl>("preview"));
            for (int ahead = 1; ahead <= 3; ++ahead) image(spin(mFrame + ahead), nullptr);
        }
        else image(mDetail["thumbnail"].asString() + "?tier=512", getChild<LLIconCtrl>("preview"));
    }
    const auto visible = getChild<LLScrollContainer>("grid")->getVisibleContentRect();
    for (auto& tile : mTiles)
        if (tile.panel->getRect().overlaps(visible))
        {
            const auto box=tile.photo->getRect();
            const F32 physical=box.getWidth()*LLUI::getScaleFactor().mV[0];
            const int tier=mOffline?256:physical>512.f?1024:physical>256.f?512:256;
            image(tile.card["thumbnail"].asString()+"?tier="+std::to_string(tier),tile.photo);
        }
        else tile.photo->setImage(LLUIImagePtr{});
}
void Catalog::angle(int frame)
{
    if(!mDetail.has("id"))return;
    const int count = mDetail["spin_frames"].asInteger();
    if (count <= 0 || count > 48) return;
    mFrame = (frame % count + count) % count; mNextImages = 0.;
}
void Catalog::layout()
{
    if (!mBuilt) return;
    const int width = llmax(200, getChild<LLScrollContainer>("grid")->getRect().getWidth() - 18);
    const int columns = llclamp(width / 200, 2, 8), gap = 14;
    const int tileWidth = (width - gap * (columns - 1)) / columns;
    const int tileHeight = tileWidth * 5 / 4 + 56;
    const int rows = (static_cast<int>(mTiles.size()) + columns - 1) / columns;
    const int height = llmax(1, rows * (tileHeight + gap));
    getChild<LLPanel>("cards")->reshape(width, height);
    for (std::size_t i = 0; i < mTiles.size(); ++i)
    {
        auto& tile = mTiles[i]; const int x = static_cast<int>(i % columns) * (tileWidth + gap);
        const int y = height - static_cast<int>(i / columns) * (tileHeight + gap);
        tile.panel->setShape(LLRect(x, y, x + tileWidth, y - tileHeight));
        tile.photo->setShape(LLRect(8, tileHeight - 8, tileWidth - 8, 56));
    }
}
void Catalog::reshape(S32 w, S32 h, bool parent) { LLFloater::reshape(w, h, parent); place(); layout(); }
bool Catalog::handleKeyHere(KEY key, MASK mask)
{
    if (mask == MASK_NONE && !dynamic_cast<LLLineEditor*>(gFocusMgr.getKeyboardFocus()) && !dynamic_cast<LLTextEditor*>(gFocusMgr.getKeyboardFocus()))
    {
        if (key == KEY_LEFT) { grabbed(); angle(mFrame - 1); return true; }
        if (key == KEY_RIGHT) { grabbed(); angle(mFrame + 1); return true; }
    }
    return LLFloater::handleKeyHere(key, mask);
}

// Every control's place, from the window's size. Labels are drawn in draw().
void Catalog::place()
{
    if (!mBuilt) return;
    const S32 W = getRect().getWidth(), H = getRect().getHeight();
    const auto put = [this](const char* name, const LLRect& box)
    {
        auto* view = getChildView(name);
        if (view->getRect() != box) view->setShape(box);
    };
    const S32 ax = W - 380, gx0 = 224, gx1 = ax - 18;
    // Header
    if (auto* close = findChild<LLButton>("llfloater_close_btn")) { const LLRect box(W - 44, H - 18, W - 16, H - 46); if (close->getRect() != box) close->setShape(box); }
    put("home", LLRect(16, H - 14, 190, H - 50));
    const S32 createW = AeloRPDraw::textWidth("Share my look", true) + 30;
    put("create", LLRect(W - 56 - createW, H - 14, W - 56, H - 50));
    const S32 signW = mSignIn == Policy::SignIn::SignedIn ? AeloRPDraw::textWidth("Signed in", false) + 52 : AeloRPDraw::textWidth("Signing in\xE2\x80\xA6", false) + 30;
    const S32 signRight = W - 56 - createW - 12;
    put("sign_in", LLRect(signRight - signW, H - 14, signRight, H - 50));
    const bool signing = Policy::signingIn(mSignIn) && mToken.empty();
    auto* cancel = getChildView("cancel_sign_in");
    cancel->setVisible(signing);
    put("cancel_sign_in", LLRect(signRight - signW - 76, H - 18, signRight - signW - 8, H - 46));
    put("query", LLRect(214, H - 12, llmax(420, llmin(214 + 620, (signing ? signRight - signW - 88 : signRight - signW) - 16)), H - 52));
    // Collections
    S32 y = H - 78;
    for (const auto& [name, category] : collections)
    {
        if (std::string(name) == "my_uploads") y -= 21;
        put(name, LLRect(10, y, 196, y - 40));
        y -= 44;
    }
    put("auth_state", LLRect(18, 156, 190, 92));
    getChildView("auth_state")->setVisible(mSignIn != Policy::SignIn::SignedIn);
    // Styles
    S32 x = gx0;
    for (std::size_t i = 0; i < styles.size(); ++i)
    {
        const S32 w = AeloRPDraw::textWidth(styles[i].first, i == 0 || mStyle == styles[i].second) + 28;
        put(("chip_" + std::to_string(i)).c_str(), LLRect(x, H - 80, x + w, H - 112));
        x += w + 8;
    }
    const S32 surpriseW = AeloRPDraw::textWidth("Surprise me", false) + 28;
    const S32 filterW = AeloRPDraw::textWidth("Filters \xC2\xB7 9", false) + 28;
    put("surprise", LLRect(gx1 - surpriseW, H - 78, gx1, H - 114));
    put("filters", LLRect(gx1 - surpriseW - 8 - filterW, H - 78, gx1 - surpriseW - 8, H - 114));
    put("filters_panel", LLRect(llmax(gx0, gx1 - surpriseW - 8 - 414), H - 120, llmax(gx0, gx1 - surpriseW - 8 - 414) + 414, H - 495));
    put("grid", LLRect(gx0, H - 124, gx1 + 10, 44));
    put("status", LLRect(gx0, 38, mFailed ? gx1 - 112 : gx1, 6));
    getChildView("retry")->setVisible(mFailed);
    put("retry", LLRect(gx1 - 100, 38, gx1, 10));
    // The chosen look
    const bool loaded = mDetail.has("id");
    const bool mine = loaded && mDetail["mine"].asBoolean();
    const S32 previewTop = H - 64, previewBottom = H - 364, cy = (previewTop + previewBottom) / 2;
    put("preview", LLRect(ax + 1, previewTop, W - 1, previewBottom));
    const bool turns = loaded && mDetail["spin_frames"].asInteger() > 0;
    getChildView("left")->setVisible(turns);
    getChildView("right")->setVisible(turns);
    put("left", LLRect(ax + 12, cy + 16, ax + 44, cy - 16));
    put("right", LLRect(W - 44, cy + 16, W - 12, cy - 16));
    const bool tried = !mTried.empty();
    getChildView("try")->setVisible(loaded && !tried && !mine);
    getChildView("try_undo")->setVisible(tried);
    const S32 tryW = AeloRPDraw::textWidth(tried ? "Put my look back" : "Try on me", true) + 28;
    put("try", LLRect(ax + 12, previewTop - 12, ax + 12 + tryW, previewTop - 42));
    put("try_undo", LLRect(ax + 12, previewTop - 12, ax + 12 + tryW, previewTop - 42));
    getChildView("detail_title")->setVisible(mine);
    getChildView("edit")->setVisible(mine);
    put("detail_title", LLRect(ax + 18, previewBottom - 12, W - 18 - 70, previewBottom - 44));
    put("edit", LLRect(W - 18 - 62, previewBottom - 12, W - 18, previewBottom - 44));
    const bool following = mDetail["following"].asBoolean();
    const S32 followW = AeloRPDraw::textWidth(following ? "Following" : "Follow", false) + 28;
    getChildView("follow")->setVisible(loaded && !mine);
    put("follow", LLRect(W - 18 - followW, previewBottom - 14, W - 18, previewBottom - 46));
    getChildView("save")->setVisible(loaded);
    getChildView("copy")->setVisible(loaded);
    put("save", LLRect(ax + 18, previewBottom - 64, W - 18 - 52, previewBottom - 100));
    put("copy", LLRect(W - 18 - 44, previewBottom - 64, W - 18, previewBottom - 100));
    const S32 mid = ax + 190;
    getChildView("wear_owned")->setVisible(loaded && !mine);
    getChildView("more")->setVisible(loaded && !mine);
    getChildView("report")->setVisible(loaded && !mine);
    put("wear_owned", LLRect(ax + 18, 80, mid - 4, 44));
    put("more", LLRect(mid + 4, 80, W - 18, 44));
    put("report", LLRect(ax + 110, 34, W - 110, 12));
    getChildView("unpublish")->setVisible(mine && mDetail["audience"].asString() != "private");
    getChildView("delete")->setVisible(mine);
    getChildView("submit")->setVisible(mine);
    put("unpublish", LLRect(ax + 18, 80, mid - 4, 44));
    put("delete", LLRect(mine && mDetail["audience"].asString() == "private" ? ax + 18 : mid + 4, 80, W - 18, 44));
    put("submit", LLRect(ax + 18, 124, W - 18, 88));
    if (mPieces)
    {
        mPieces->setVisible(loaded);
        const LLRect box(ax + 18, previewBottom - 134, W - 18, mine ? 136 : 92);
        if (mPieces->getRect() != box) mPieces->setShape(box);
    }
    put("report_panel", LLRect(ax + 11, H - 200, ax + 369, H - 486));
}

void Catalog::drawChrome()
{
    const auto c = AeloRPDraw::colors();
    const S32 W = getRect().getWidth(), H = getRect().getHeight();
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    LLColor4 face = c.surface, rim = c.rim;
    face.mV[VALPHA] = .98f; rim.mV[VALPHA] = 1.f;
    AurexaProfileDraw::rounded(getLocalRect(), 14.f, rim, rim);
    LLRect inner = getLocalRect();
    inner.stretch(-1);
    AurexaProfileDraw::rounded(inner, 13.f, face, face);
    const S32 ax = W - 380;
    gl_rect_2d(1, H - 64, W - 1, H - 65, c.text % .08f);
    gl_rect_2d(206, H - 65, 207, 1, c.text % .08f);
    gl_rect_2d(ax, H - 65, ax + 1, 1, c.text % .08f);
    gl_rect_2d(ax + 1, H - 65, W - 1, 14, c.text % .02f);
    // The turn view's backdrop: a soft studio glow.
    const LLRect stage(ax + 1, H - 65, W - 1, H - 364);
    gl_rect_2d(stage, c.text % .03f);
    AurexaProfileDraw::ellipse(LLRect(stage.getCenterX() - 150, stage.mBottom + 230, stage.getCenterX() + 150, stage.mBottom - 30), c.accent % .14f, c.accent % .02f);
}

void Catalog::drawDetail()
{
    const auto c = AeloRPDraw::colors();
    const S32 W = getRect().getWidth(), H = getRect().getHeight();
    const S32 ax = W - 380, previewBottom = H - 364;
    const bool loaded = mDetail.has("id");
    const LLColor4 glass(0.f, 0.f, 0.f, .45f);
    if (!loaded)
    {
        const S32 cx = ax + 190;
        AeloRPDraw::icon(hangerPath, LLRect(cx - 28, H - 170, cx + 28, H - 226), c.muted, 1.6f);
        AeloRPDraw::text("Choose a look", cx, H - 260, c.text, true, 320, 1, false);
        AeloRPDraw::text("Turn it around in 3D, try on what you own,", cx, H - 290, c.muted, false, 340, 1);
        AeloRPDraw::text("and see where every piece is from.", cx, H - 308, c.muted, false, 340, 1);
        return;
    }
    // Turn controls over the picture.
    const int frames = mDetail["spin_frames"].asInteger();
    for (const auto* name : {"left", "right"})
    {
        auto* button = getChild<LLButton>(name);
        if (!button->getVisible()) continue;
        const auto& b = button->getRect();
        AurexaProfileDraw::ellipse(b, LLColor4(0.f, 0.f, 0.f, AeloRPDraw::hovered(this, button) ? .62f : .45f));
        AeloRPDraw::icon(std::string(name) == "left" ? "path:15,6 9,12 15,18" : "path:9,6 15,12 9,18",
            LLRect(b.getCenterX() - 8, b.getCenterY() + 8, b.getCenterX() + 8, b.getCenterY() - 8), LLColor4::white, 2.f);
    }
    {
        const std::string hint = frames > 0 ? "Drag to turn \xC2\xB7 full 360\xC2\xB0 3D" : "Outfit photo";
        const S32 w = AeloRPDraw::textWidth(hint, false) + 24, cx = ax + 190;
        const LLRect pill(cx - w / 2, previewBottom + 38, cx + w / 2, previewBottom + 12);
        AurexaProfileDraw::rounded(pill, 13.f, glass, glass);
        AeloRPDraw::text(hint, cx, pill.getCenterY(), LLColor4::white, false, w, 1);
        if (frames > 0)
        {
            // Where in the turn you are.
            const S32 dotsW = 60, left = cx - dotsW / 2, dy = previewBottom + 48;
            gl_rect_2d(left, dy + 1, left + dotsW, dy - 1, LLColor4(1.f, 1.f, 1.f, .25f));
            const S32 at = left + S32(F32(dotsW) * F32(mFrame) / F32(llmax(1, frames - 1)));
            AurexaProfileDraw::ellipse(LLRect(at - 3, dy + 3, at + 3, dy - 3), LLColor4::white);
        }
    }
    for (const auto* name : {"try", "try_undo"})
    {
        auto* button = getChild<LLButton>(name);
        if (!button->getVisible()) continue;
        const auto& b = button->getRect();
        const LLColor4 fill(0.f, 0.f, 0.f, AeloRPDraw::hovered(this, button) ? .65f : .48f);
        AurexaProfileDraw::rounded(b, 9.f, fill, fill);
        AeloRPDraw::text(std::string(name) == "try" ? "Try on me" : "Put my look back", b.getCenterX(), b.getCenterY(), LLColor4::white, true, b.getWidth(), 1);
    }
    const bool mine = mDetail["mine"].asBoolean();
    // Name and credit
    if (!mine)
    {
        const S32 followLeft = getChild<LLButton>("follow")->getRect().mLeft;
        AeloRPDraw::text(mDetail["title"].asString(), ax + 18, previewBottom - 24, c.text, true, followLeft - ax - 28, 0, false);
        std::string credit = "by " + mDetail["publisher"].asString();
        auto style = mDetail["style"].asString();
        if (!style.empty() && style != "other") { style[0] = static_cast<char>(toupper(style[0])); credit += " \xC2\xB7 " + style; }
        if (mDetail.has("hearts")) credit += " \xC2\xB7 " + mDetail["hearts"].asString() + " saves";
        AeloRPDraw::text(credit, ax + 18, previewBottom - 44, c.muted, false, followLeft - ax - 28);
        AeloRPDraw::outlined(this, getChild<LLButton>("follow"), mDetail["following"].asBoolean() ? "Following" : "Follow");
    }
    else
    {
        AeloRPDraw::outlined(this, getChild<LLButton>("edit"), "Save");
        const auto visibility = Policy::visibility(mDetail["audience"].asString(), mDetail["review"].asString(), mDetail["listed"].asBoolean());
        AeloRPDraw::text(visibility, ax + 18, previewBottom - 54, c.muted, false, 340);
    }
    // Lookbook and link
    {
        auto* save = getChild<LLButton>("save");
        if (saved(mDetail)) AeloRPDraw::outlined(this, save, "\xE2\x99\xA5 In your Lookbook");
        else AeloRPDraw::primary(this, save, "Save to Lookbook");
        auto* copy = getChild<LLButton>("copy");
        AeloRPDraw::outlined(this, copy, "");
        const auto& b = copy->getRect();
        AeloRPDraw::icon("path:9,9 20,9 20,20 9,20 9,9|5,15 4,15 4,4 15,4 15,5",
            LLRect(b.getCenterX() - 8, b.getCenterY() + 8, b.getCenterX() + 8, b.getCenterY() - 8), c.text, 1.8f);
    }
    // Pieces
    {
        const S32 count = static_cast<S32>(mDetail["pieces"].size());
        std::string heading = llformat("%d PIECE%s", count, count == 1 ? "" : "S");
        if (!mine) heading += llformat(" \xC2\xB7 YOU OWN %d", S32(mOwned.size()));
        AeloRPDraw::text(heading, ax + 18, previewBottom - 120, c.muted, true, 340);
        if (!count) AeloRPDraw::text("The creator didn't list the pieces of this look.", ax + 18, previewBottom - 150, c.muted, false, 340);
    }
    if (!mine)
    {
        auto* wear = getChild<LLButton>("wear_owned");
        wear->setEnabled(!mOwned.empty());
        AeloRPDraw::outlined(this, wear, mOwned.empty() ? "Wear what I own" : llformat("Wear what I own (%d)", S32(mOwned.size())));
        auto creator = mDetail["publisher"].asString();
        AeloRPDraw::outlined(this, getChild<LLButton>("more"), creator.empty() ? "More from creator" : "More from " + creator);
        auto* report = getChild<LLButton>("report");
        const auto& r = report->getRect();
        AeloRPDraw::text("Report this outfit", r.getCenterX(), r.getCenterY(), AeloRPDraw::hovered(this, report) ? c.text : c.muted, false, r.getWidth(), 1);
    }
    else
    {
        const bool listed = mDetail["audience"].asString() == "public" && mDetail["listed"].asBoolean();
        const bool pendingPublic = listed && mDetail["review"].asString() == "pending";
        const bool published = listed && mDetail["review"].asString() == "approved";
        const bool general = mDetail["maturity"].asString() != "adult" && mDetail["maturity"].asString() != "moderate";
        auto* submit = getChild<LLButton>("submit");
        const std::string label = published ? "Published in Discover" : pendingPublic ? "Awaiting website review" :
            !general ? "Private \xC2\xB7 General-rated looks only" : "Publish to Discover\xE2\x80\xA6";
        if (submit->getEnabled()) AeloRPDraw::primary(this, submit, label);
        else AeloRPDraw::outlined(this, submit, label);
        if (getChild<LLButton>("unpublish")->getVisible()) AeloRPDraw::outlined(this, getChild<LLButton>("unpublish"), "Make private");
        AeloRPDraw::outlined(this, getChild<LLButton>("delete"), mDetail["confirm_delete"].asBoolean() ? "Click again to delete" : "Delete");
    }
}

void Catalog::draw()
{
    if (!current()) { clear(); closeFloater(); return; }
    if(isMinimized()) { LLFloater::draw(); return; }
    if (!mAnonymous && mToken != AurexaShopAccount::token()) { const auto pending=mPendingReference;clear();mPendingReference=pending;setReviewer(false);mToken=AurexaShopAccount::token();authentication(mToken.empty()?Policy::SignIn::SignedOut:Policy::SignIn::Checking);browse(); }
    if(mDetail.has("id") && (localBlocked(mDetail) || LLFrameTimer::getElapsedSeconds()>=mAccessUntil))
    {
        const auto card=mDetail;
        if(localBlocked(card))clear();
        else select(card);
    }
    poll();
    if(mCacheDirty&&LLFrameTimer::getElapsedSeconds()>=mCacheAt)saveCache();
    const auto now = LLFrameTimer::getElapsedSeconds();
    // The look turns by itself until you grab it; it waits for each angle to arrive.
    if (const int frames = mDetail["spin_frames"].asInteger(); frames > 0 && frames <= 48 && now >= mNextTurn && now >= mTurnPausedUntil &&
        !getChildView("preview")->hasMouseCapture())
    {
        mNextTurn = now + .11;
        const int next = (mFrame + 1) % frames;
        if (mImages.contains("/v1/outfits/spin/" + mDetail["id"].asString() + "/" + std::to_string(next))) { mFrame = next; mNextImages = 0.; }
    }
    // More looks load as you scroll near the end.
    if (!mBusy && !mAppending && !mOffline && !mNextCursor.empty() && !mTiles.empty())
    {
        const auto visible = getChild<LLScrollContainer>("grid")->getVisibleContentRect();
        if (visible.mBottom <= 260) { mBack.push_back(mCursor); mCursor = mNextCursor; browse(false, true); }
    }
    if (now >= mNextImages) { mNextImages = now + .15; images(); }
    place();
    drawChrome();
    LLFloater::draw();

    const auto c = AeloRPDraw::colors();
    const S32 W = getRect().getWidth(), H = getRect().getHeight();
    // Header
    AeloRPDraw::icon(hangerPath, LLRect(20, H - 20, 44, H - 44), c.text, 1.75f);
    AeloRPDraw::text("Outfit Catalog", 52, H - 32, c.text, true, 140, 0, false);
    {
        auto* sign = getChild<LLButton>("sign_in");
        const auto& b = sign->getRect();
        if (mSignIn == Policy::SignIn::SignedIn)
        {
            const LLRect face(b.mLeft + 4, b.getCenterY() + 13, b.mLeft + 30, b.getCenterY() - 13);
            std::string name; LLAgentUI::buildFullname(name);
            AeloAvatarPortrait::draw(gAgent.getID(), name, face);
            AeloRPDraw::text("Signed in", face.mRight + 8, b.getCenterY(), c.muted, false, b.getWidth() - 40);
        }
        else AeloRPDraw::outlined(this, sign, Policy::signingIn(mSignIn) ? "Signing in\xE2\x80\xA6" : "Sign in");
        if (getChildView("cancel_sign_in")->getVisible()) AeloRPDraw::outlined(this, getChild<LLButton>("cancel_sign_in"), "Cancel");
    }
    AeloRPDraw::primary(this, getChild<LLButton>("create"), "Share my look");
    if (auto* close = findChild<LLButton>("llfloater_close_btn"); close && close->getVisible())
    {
        const auto& b = close->getRect();
        if (AeloRPDraw::hovered(this, close)) AurexaProfileDraw::rounded(b, 8.f, c.text % .1f, c.text % .1f);
        AeloRPDraw::icon("close", LLRect(b.getCenterX() - 8, b.getCenterY() + 8, b.getCenterX() + 8, b.getCenterY() - 8), c.text, 2.f);
    }
    // Collections
    {
        const std::array<const char*, 6> labels{"New", "Trending", "Staff picks", "Following", "Lookbook", "My uploads"};
        const std::array<const char*, 6> icons{
            "path:12,3 14.5,9 21,9.5 16,13.8 17.6,20.5 12,17 6.4,20.5 8,13.8 3,9.5 9.5,9 12,3",
            "path:3,17 9,11 13,15 21,7|15,7 21,7 21,13",
            "path:12,15 12,21|8,21 16,21|7,4 17,4 17,9 15.5,12.5 12,14 8.5,12.5 7,9 7,4",
            "path:c12,8,4|4,21 4.6,17.5 7,15 12,14 17,15 19.4,17.5 20,21",
            heartPath,
            "path:12,16 12,4|7,9 12,4 17,9|4,15 4,20 20,20 20,15"};
        for (std::size_t i = 0; i < collections.size(); ++i)
        {
            auto* button = getChild<LLButton>(collections[i].first);
            const bool on = mCategory == collections[i].second && mCreatorFilter.empty();
            AeloRPDraw::wash(this, button, on, 10.f);
            const auto& b = button->getRect();
            AeloRPDraw::icon(icons[i], LLRect(b.mLeft + 12, b.getCenterY() + 9, b.mLeft + 30, b.getCenterY() - 9), on ? c.text : c.muted, 1.75f);
            AeloRPDraw::text(labels[i], b.mLeft + 40, b.getCenterY(), on ? c.text : c.muted, on, b.getWidth() - 50, 0, false);
        }
        const auto& mine = getChild<LLButton>("my_uploads")->getRect();
        gl_rect_2d(14, mine.mTop + 11, 192, mine.mTop + 10, c.text % .08f);
        if (!mCreatorFilter.empty())
            AeloRPDraw::text("Showing looks by " + (mCreatorName.empty() ? std::string("this creator") : mCreatorName), 18, mine.mBottom - 22, c.accent, false, 176);
        AeloRPDraw::text("Paste an outfit code like", 18, 64, c.muted, false, 176);
        AeloRPDraw::text("K7QH-2M4P-9XZ3 in search", 18, 46, c.text, true, 176);
        AeloRPDraw::text("to open it.", 18, 28, c.muted, false, 176);
    }
    // Styles and tools
    for (std::size_t i = 0; i < styles.size(); ++i)
    {
        auto* chip = getChild<LLButton>("chip_" + std::to_string(i));
        const auto& b = chip->getRect();
        const bool on = mStyle == styles[i].second;
        if (on) AurexaProfileDraw::rounded(b, 16.f, c.text, c.text);
        else
        {
            const LLColor4 line = c.text % (AeloRPDraw::hovered(this, chip) ? .3f : .16f);
            AurexaProfileDraw::rounded(b, 16.f, line, line);
            LLRect hole(b); hole.stretch(-1);
            AurexaProfileDraw::rounded(hole, 15.f, c.surface, c.surface);
        }
        AeloRPDraw::text(styles[i].first, b.getCenterX(), b.getCenterY(), on ? c.surface : c.muted, on, b.getWidth(), 1);
    }
    const int filters = filterCount();
    AeloRPDraw::outlined(this, getChild<LLButton>("filters"), filters ? llformat("Filters \xC2\xB7 %d", filters) : std::string("Filters"));
    AeloRPDraw::outlined(this, getChild<LLButton>("surprise"), "Surprise me");
    if (getChildView("retry")->getVisible()) AeloRPDraw::outlined(this, getChild<LLButton>("retry"), "Try again");
    if (mTiles.empty() && !mBusy && mStatus.empty())
        AeloRPDraw::text("No looks here yet.", (224 + W - 398) / 2, H / 2, c.muted, false, 400, 1);
    if (mBusy && mAppending)
        AeloRPDraw::text("Loading more looks\xE2\x80\xA6", (224 + W - 398) / 2, 24, c.muted, false, 300, 1);
    drawDetail();
}
}
