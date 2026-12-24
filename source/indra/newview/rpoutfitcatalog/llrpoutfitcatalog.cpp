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
#include "llurlaction.h"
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

// One look in the grid: its picture, a heart to save it, and under it the
// name, who shared it and how much of it can be shopped.
class TileView final : public LLPanel
{
public:
    static constexpr S32 foot = 70;
    TileView(const Params& p, Catalog& catalog, const LLSD& card) : LLPanel(p), mCatalog(catalog), mCard(card) {}
    LLRect photoBox() const { return LLRect(6, getRect().getHeight() - 6, getRect().getWidth() - 6, foot); }
    LLRect heartBox() const { const auto b = photoBox(); return LLRect(b.mRight - 40, b.mTop - 8, b.mRight - 8, b.mTop - 40); }
    void draw() override
    {
        const auto c = AeloRPDraw::colors();
        const LLSD& card = mCard;
        const bool hover = over(this, getLocalRect());
        const bool chosen = mCatalog.tileSelected(card);
        AeloRPDraw::card(getLocalRect(), chosen, 14.f, 1.f);
        if (hover && !chosen) AeloRPDraw::rounded(getLocalRect(), 14.f, c.text % .05f, c.text % .05f);
        if (chosen)
        {
            LLRect ring = getLocalRect();
            ring.stretch(-1);
            gl_rect_2d(ring, c.accent, false);
        }
        const auto photo = photoBox();
        AeloRPDraw::rounded(photo, 10.f, c.accent % .22f, c.text % .05f);
        LLPanel::draw();
        const S32 w = getRect().getWidth() - 24;
        // Its style, on the picture.
        auto style = card["style"].asString();
        if (!style.empty() && style != "other")
        {
            style[0] = static_cast<char>(toupper(style[0]));
            const S32 tagW = AeloRPDraw::textWidth(style, true) + 18;
            const LLRect tag(photo.mLeft + 8, photo.mTop - 10, photo.mLeft + 8 + tagW, photo.mTop - 32);
            const LLColor4 glass(0.f, 0.f, 0.f, .5f);
            AeloRPDraw::rounded(tag, 11.f, glass, glass);
            AeloRPDraw::text(style, tag.getCenterX(), tag.getCenterY(), LLColor4::white, true, tagW, 1);
        }
        // Heart
        const auto heart = heartBox();
        const bool saved = mCatalog.saved(card);
        AurexaProfileDraw::ellipse(heart, LLColor4(0.f, 0.f, 0.f, over(this, heart) ? .62f : .45f));
        LLRect glyph(heart);
        glyph.stretch(-8);
        if (saved) AeloRPDraw::icon(heartPath, glyph, LLColor4(.95f, .55f, .68f, 1.f), 3.2f);
        else AeloRPDraw::icon(heartPath, glyph, LLColor4::white, 1.9f);
        // Name and credit
        AeloRPDraw::text(card["title"].asString(), 12, foot - 16, c.text, true, w, 0, false);
        std::string credit;
        if (card["mine"].asBoolean())
            credit = Policy::visibility(card["audience"].asString(), card["review"].asString(), card["listed"].asBoolean());
        else
        {
            credit = "by " + card["publisher"].asString();
            if (const S32 hearts = card["hearts"].asInteger(); hearts > 0) credit += llformat(" \xC2\xB7 %d save%s", hearts, hearts == 1 ? "" : "s");
        }
        AeloRPDraw::text(credit, 12, foot - 36, c.muted, false, w);
        // What can be shopped: the piece a search found, else how many pieces have a store.
        if (const auto& matches = card["matches"]; matches.size())
        {
            std::string found = "Has " + matches[0].asString();
            if (matches.size() > 1) found += llformat(" +%d", S32(matches.size()) - 1);
            AeloRPDraw::text(found, 12, foot - 54, c.accent, true, w);
        }
        else if (const S32 pieces = card["piece_count"].asInteger(); pieces > 0)
        {
            std::string shop = llformat("%d piece%s", pieces, pieces == 1 ? "" : "s");
            if (const S32 stores = card["store_count"].asInteger(); stores > 0) shop += llformat(" \xC2\xB7 %d in stores", stores);
            AeloRPDraw::text(shop, 12, foot - 54, c.muted, false, w);
        }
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

const char* const searchPath = "path:c10.5,10.5,6.5|15.5,15.5 21,21";
const char* const checkPath = "path:5,12.5 10,17.5 19,7";

// What the button of a piece says: wear it, go to its store, or look for it.
std::string shopLabel(const LLSD& piece, bool owned)
{
    if (owned) return "Wear";
    const auto url = piece["url"].asString();
    if (url.starts_with("https://marketplace.secondlife.com/p/")) return piece["free"].asBoolean() ? "Free on Marketplace" : "Marketplace";
    if (url.starts_with("https://marketplace.secondlife.com/stores/")) return "Marketplace store";
    if (url.starts_with("https://maps.secondlife.com/secondlife/")) return "Visit store";
    return "Search Marketplace";
}
std::string shopTip(const LLSD& piece, bool owned)
{
    if (owned) return "You own this piece. Click to wear it.";
    const auto url = piece["url"].asString();
    if (url.starts_with("https://maps.secondlife.com/secondlife/")) return "Show the store on the map, ready to teleport there";
    if (!url.empty()) return "Open this piece on the Marketplace in the viewer browser";
    return "No store link was shared for this piece. Search the Marketplace for its name.";
}
// The two things to press on a product: its button, and "looks that wear it".
struct ShopZones { LLRect tag, looks; };
ShopZones shopZones(const LLRect& row, const LLSD& piece, bool owned)
{
    const S32 w = AeloRPDraw::textWidth(shopLabel(piece, owned), true) + 28, cy = row.getCenterY();
    ShopZones zones;
    zones.tag = LLRect(row.mRight - 10 - w, cy + 16, row.mRight - 10, cy - 16);
    zones.looks = LLRect(zones.tag.mLeft - 40, cy + 16, zones.tag.mLeft - 8, cy - 16);
    return zones;
}
// One product: a swatch, its name, where it is from, and its buttons.
void drawProduct(const LLView* view, const LLRect& row, const LLSD& piece, bool owned, const std::string& from)
{
    const auto c = AeloRPDraw::colors();
    const auto zones = shopZones(row, piece, owned);
    const F32 lit = over(view, row) ? .075f : .04f;
    AeloRPDraw::rounded(row, 12.f, c.text % lit, c.text % lit);
    // A swatch tinted from the piece's name so each piece is easy to tell apart.
    const auto hash = std::hash<std::string>{}(piece["name"].asString());
    const LLColor4 tint(.35f + F32(hash % 7) * .06f, .3f + F32((hash >> 3) % 7) * .05f, .4f + F32((hash >> 6) % 7) * .06f, 1.f);
    const S32 cy = row.getCenterY();
    const LLRect swatch(row.mLeft + 10, cy + 19, row.mLeft + 48, cy - 19);
    AeloRPDraw::rounded(swatch, 10.f, owned ? c.good % .85f : tint, owned ? c.good % .6f : tint % .7f);
    AeloRPDraw::icon(owned ? checkPath : hangerPath, LLRect(swatch.mLeft + 9, swatch.mTop - 9, swatch.mRight - 9, swatch.mBottom + 9), LLColor4(1.f, 1.f, 1.f, .9f), owned ? 2.4f : 1.6f);
    const S32 textLeft = swatch.mRight + 12, textW = zones.looks.mLeft - 10 - textLeft;
    AeloRPDraw::text(piece["name"].asString(), textLeft, cy + 9, c.text, true, textW);
    AeloRPDraw::text(from, textLeft, cy - 10, c.muted, false, textW);
    {
        const bool hot = over(view, zones.looks);
        AeloRPDraw::rounded(zones.looks, 10.f, c.text % (hot ? .16f : .07f), c.text % (hot ? .16f : .07f));
        AeloRPDraw::icon(searchPath, LLRect(zones.looks.mLeft + 8, zones.looks.mTop - 8, zones.looks.mRight - 8, zones.looks.mBottom + 8), hot ? c.text : c.muted, 1.9f);
    }
    const bool hot = over(view, zones.tag);
    const bool link = !piece["url"].asString().empty();
    const LLColor4 fill = owned ? c.good % (hot ? .36f : .22f) : link ? c.accent % (hot ? 1.f : .88f) : c.text % (hot ? .18f : .09f);
    AeloRPDraw::rounded(zones.tag, 16.f, fill, fill);
    AeloRPDraw::text(shopLabel(piece, owned), zones.tag.getCenterX(), zones.tag.getCenterY(), owned ? c.good : link ? c.on : c.text, true, zones.tag.getWidth(), 1);
}

// The shop of the open look: every piece on its own row. The chips above it
// choose all of them, those still to buy, those you own or the free ones,
// and "Find a piece" narrows them by name or maker.
class ShopList final : public LLAeloScrollPanel
{
public:
    ShopList(const Params& p, Catalog& catalog) : LLAeloScrollPanel(p), mCatalog(catalog) {}
    static constexpr S32 row = 62;
    S32 contentRight() const { return getRect().getWidth() - (mMaxScroll > 0 ? 16 : 0); }
    std::vector<S32> shown() const
    {
        std::vector<S32> rows;
        const auto& pieces = mCatalog.detail()["pieces"];
        const auto words = mCatalog.pieceFilter();
        const int which = mCatalog.shopFilter();
        for (S32 i = 0; i < static_cast<S32>(pieces.size()); ++i)
        {
            const bool owned = mCatalog.ownedPieces().count(i) > 0;
            if ((which == 1 && owned) || (which == 2 && !owned) || (which == 3 && !pieces[i]["free"].asBoolean())) continue;
            if (!words.empty())
            {
                auto text = pieces[i]["name"].asString() + " " + pieces[i]["creator"].asString();
                LLStringUtil::toLower(text);
                if (text.find(words) == std::string::npos) continue;
            }
            rows.push_back(i);
        }
        return rows;
    }
    LLRect rowBox(S32 at) const
    {
        const S32 top = getRect().getHeight() - at * row + mScroll;
        return LLRect(0, top, contentRight(), top - row + 6);
    }
    void draw() override
    {
        clearScrollBars();
        const auto c = AeloRPDraw::colors();
        const auto rows = shown();
        const auto& pieces = mCatalog.detail()["pieces"];
        const S32 count = static_cast<S32>(rows.size()), H = getRect().getHeight();
        mMaxScroll = llmax(0, count * row - H);
        mScroll = llclamp(mScroll, 0, mMaxScroll);
        LLLocalClipRect clip(getLocalRect());
        for (S32 at = 0; at < count; ++at)
        {
            const auto box = rowBox(at);
            if (box.mTop < 0) break;
            if (box.mBottom > H) continue;
            const S32 i = rows[at];
            drawProduct(this, box, pieces[i], mCatalog.ownedPieces().count(i) > 0, pieceSource(pieces[i]));
        }
        if (!count && pieces.size())
            AeloRPDraw::text("No pieces here. Choose All, or clear Find a piece.", getRect().getWidth() / 2, H - 36, c.muted, false, getRect().getWidth() - 20, 1);
        scrollBar(getLocalRect(), getRect().getWidth() - 7, mMaxScroll, mScroll, c.text);
        LLAeloScrollPanel::draw();
    }
    bool handleScrollWheel(S32, S32, S32 clicks) override
    {
        if (isScrolling()) return true;
        mScroll = llclamp(mScroll + clicks * row, 0, mMaxScroll);
        return true;
    }
    // Which piece and which of its two buttons is under a point: 0 its button, 1 looks that wear it.
    bool pressed(S32 x, S32 y, S32& piece, S32& what) const
    {
        const auto rows = shown();
        const auto& pieces = mCatalog.detail()["pieces"];
        for (S32 at = 0; at < static_cast<S32>(rows.size()); ++at)
        {
            const S32 i = rows[at];
            const auto zones = shopZones(rowBox(at), pieces[i], mCatalog.ownedPieces().count(i) > 0);
            if (zones.tag.pointInRect(x, y)) { piece = i; what = 0; return true; }
            if (zones.looks.pointInRect(x, y)) { piece = i; what = 1; return true; }
        }
        return false;
    }
    bool handleMouseDown(S32 x, S32 y, MASK) override
    {
        if (grabScrollBar(x, y)) return true;
        S32 piece = 0, what = 0;
        if (!pressed(x, y, piece, what)) return true;
        if (what) mCatalog.findLooksWith(mCatalog.detail()["pieces"][piece]["name"].asString());
        else mCatalog.pieceAction(piece);
        return true;
    }
    bool handleHover(S32 x, S32 y, MASK mask) override
    {
        if (isScrolling() || x >= contentRight()) return LLAeloScrollPanel::handleHover(x, y, mask);
        S32 piece = 0, what = 0;
        if (pressed(x, y, piece, what)) getWindow()->setCursor(UI_CURSOR_HAND);
        return true;
    }
    bool handleToolTip(S32 x, S32 y, MASK mask) override
    {
        S32 piece = 0, what = 0;
        if (isScrolling() || x >= contentRight() || !pressed(x, y, piece, what)) return false;
        setToolTip(what ? std::string("Find more looks that wear this piece")
                        : shopTip(mCatalog.detail()["pieces"][piece], mCatalog.ownedPieces().count(piece) > 0));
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

// Products found across every listed look: the same rows, two side by side
// when there is room, each with the number of looks that wear it.
class ProductList final : public LLAeloScrollPanel
{
public:
    ProductList(const Params& p, Catalog& catalog) : LLAeloScrollPanel(p), mCatalog(catalog) {}
    static constexpr S32 row = 62;
    S32 across() const { return getRect().getWidth() >= 900 ? 2 : 1; }
    S32 contentRight() const { return getRect().getWidth() - (mMaxScroll > 0 ? 16 : 0); }
    LLRect rowBox(S32 index) const
    {
        const S32 gap = 12, w = (contentRight() - gap * (across() - 1)) / across();
        const S32 left = (index % across()) * (w + gap), top = getRect().getHeight() - (index / across()) * row + mScroll;
        return LLRect(left, top, left + w, top - row + 6);
    }
    static std::string from(const LLSD& product)
    {
        const S32 looks = product["looks"].asInteger();
        return pieceSource(product) + llformat(" \xC2\xB7 in %d look%s", looks, looks == 1 ? "" : "s");
    }
    void draw() override
    {
        clearScrollBars();
        const auto c = AeloRPDraw::colors();
        const auto& products = mCatalog.products();
        const S32 count = static_cast<S32>(products.size()), H = getRect().getHeight();
        mMaxScroll = llmax(0, (count + across() - 1) / across() * row - H);
        mScroll = llclamp(mScroll, 0, mMaxScroll);
        {
            LLLocalClipRect clip(getLocalRect());
            for (S32 i = 0; i < count; ++i)
            {
                const auto box = rowBox(i);
                if (box.mTop < 0) break;
                if (box.mBottom > H) continue;
                drawProduct(this, box, products[i], mCatalog.productOwned(i), from(products[i]));
            }
        }
        scrollBar(getLocalRect(), getRect().getWidth() - 7, mMaxScroll, mScroll, c.text);
        LLAeloScrollPanel::draw();
        // More arrive as the end comes near.
        if (count && mMaxScroll - mScroll < row * 3) mCatalog.moreProducts();
    }
    bool handleScrollWheel(S32, S32, S32 clicks) override
    {
        if (isScrolling()) return true;
        mScroll = llclamp(mScroll + clicks * row, 0, mMaxScroll);
        return true;
    }
    bool pressed(S32 x, S32 y, S32& product, S32& what) const
    {
        const auto& products = mCatalog.products();
        for (S32 i = 0; i < static_cast<S32>(products.size()); ++i)
        {
            const auto zones = shopZones(rowBox(i), products[i], mCatalog.productOwned(i));
            if (zones.tag.pointInRect(x, y)) { product = i; what = 0; return true; }
            if (zones.looks.pointInRect(x, y)) { product = i; what = 1; return true; }
        }
        return false;
    }
    bool handleMouseDown(S32 x, S32 y, MASK) override
    {
        if (grabScrollBar(x, y)) return true;
        S32 product = 0, what = 0;
        if (pressed(x, y, product, what)) mCatalog.productAction(product, what);
        return true;
    }
    bool handleHover(S32 x, S32 y, MASK mask) override
    {
        if (isScrolling() || x >= contentRight()) return LLAeloScrollPanel::handleHover(x, y, mask);
        S32 product = 0, what = 0;
        if (pressed(x, y, product, what)) getWindow()->setCursor(UI_CURSOR_HAND);
        return true;
    }
    bool handleToolTip(S32 x, S32 y, MASK mask) override
    {
        S32 product = 0, what = 0;
        if (isScrolling() || x >= contentRight() || !pressed(x, y, product, what)) return false;
        setToolTip(what ? std::string("See the looks that wear this product")
                        : shopTip(mCatalog.products()[product], mCatalog.productOwned(product)));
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
const std::array<const char*, 6> collectionLabels{"New", "Trending", "Staff picks", "Following", "Lookbook", "My uploads"};
const std::array<const char*, 6> collectionIcons{
    "path:12,3 14.5,9 21,9.5 16,13.8 17.6,20.5 12,17 6.4,20.5 8,13.8 3,9.5 9.5,9 12,3",
    "path:3,17 9,11 13,15 21,7|15,7 21,7 21,13",
    "path:12,15 12,21|8,21 16,21|7,4 17,4 17,9 15.5,12.5 12,14 8.5,12.5 7,9 7,4",
    "path:c12,8,4|4,21 4.6,17.5 7,15 12,14 17,15 19.4,17.5 20,21",
    heartPath,
    "path:12,16 12,4|7,9 12,4 17,9|4,15 4,20 20,20 20,15"};
const std::array<const char*, 4> shopButtons{"shop_all", "shop_buy", "shop_owned", "shop_free"};
const std::array<const char*, 4> shopLabels{"All", "To buy", "Owned", "Free"};

// Where everything stands. The looks fill the window; with a look open they
// become a strip on the left, the look turns on a stage beside it and its
// pieces fill the rest: the shop of that look.
struct Frame
{
    S32 top = 0, strip = 0, stage0 = 0, stage1 = 0, panel0 = 0, panel1 = 0;
};
constexpr S32 stageBase = 52;
Frame frame(S32 W, S32 H)
{
    Frame f;
    f.top = H - 156;
    f.strip = W >= 1240 ? 190 : 160;
    f.stage0 = 20 + f.strip + 26;
    f.stage1 = f.stage0 + llclamp((W - f.stage0 - 20) * 42 / 100, 340, 520);
    f.panel0 = f.stage1 + 22;
    f.panel1 = W - 20;
    return f;
}
// How many pieces each shop chip keeps: all, to buy, owned, free.
std::array<int, 4> shopCounts(const Catalog& catalog)
{
    const auto& pieces = catalog.detail()["pieces"];
    int freebies = 0;
    for (const auto& piece : llsd::inArray(pieces)) if (piece["free"].asBoolean()) ++freebies;
    const int count = static_cast<int>(pieces.size()), owned = static_cast<int>(catalog.ownedPieces().size());
    return {count, count - owned, owned, freebies};
}
std::string shopChip(int index, const std::array<int, 4>& counts) { return std::string(shopLabels[index]) + llformat(" %d", counts[index]); }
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
        mPieces = new ShopList(list, *this);
        addChild(mPieces);
    }
    {
        LLPanel::Params list; list.name = "product_list"; list.rect = LLRect(0, 100, 300, 0);
        list.background_visible = false; list.mouse_opaque = true;
        mProductList = new ProductList(list, *this);
        addChild(mProductList);
        mProductList->setVisible(false);
    }
    const auto bind = [this](const char* name, auto callback)
    { getChild<LLButton>(name)->setClickedCallback([callback](LLUICtrl*, const LLSD&) { callback(); }); };
    bind("search", [this] { mCreatorFilter.clear();refresh(); });
    bind("retry", [this] { refresh(); });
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
        getChild<LLButton>("chip_" + std::to_string(i))->setClickedCallback([this, value](LLUICtrl*, const LLSD&) { mStyle = value; refresh(); });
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
    getChild<LLLineEditor>("query")->setCommitCallback([this](LLUICtrl*, const LLSD&) { mCreatorFilter.clear(); refresh(); });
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
    bind("back", [this] { closeLook(); });
    bind("scope_looks", [this] { setScope(false); });
    bind("scope_products", [this] { setScope(true); });
    bind("creator_clear", [this] { mCreatorFilter.clear(); mCreatorName.clear(); browse(); });
    for (int i = 0; i < 4; ++i)
        getChild<LLButton>(shopButtons[i])->setClickedCallback([this, i](LLUICtrl*, const LLSD&)
        { mShop = i; if (mPieces) static_cast<ShopList*>(mPieces)->reset(); });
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
    closeLook();mProductScope=false;resetSearch("new");browse();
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
    mCategory = category; mCreatorFilter.clear(); mCreatorName.clear(); mProductScope = false;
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
    mLookOpen = false; mShop = 0; mProducts = LLSD::emptyArray(); mProductOwned.clear(); mProductCursor.clear();
    if (mProductList) static_cast<ProductList*>(mProductList)->reset();
    getChild<LLLineEditor>("piece_query")->clear();
    mPendingReference.clear();
    controls(false);
    getChild<LLLineEditor>("detail_title")->clear();
    getChild<LLIconCtrl>("preview")->setImage(LLUIImagePtr{});
    if (mPieces) static_cast<ShopList*>(mPieces)->reset();
    getChild<LLPanel>("report_panel")->setVisible(false);
    getChild<LLTextEditor>("report_reason")->setText(std::string{});
    mBusy = mPolling = mAppending = false;
}
void Catalog::onOpen(const LLSD& key)
{
    if(!gSavedSettings.getBOOL("AeloNativeOutfitCatalog")) { LLFloaterReg::showInstance("appearance"); closeFloater(); return; }
    LLFloater::onOpen(key); clear();
    mAnonymous=false; mProductScope=false;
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
                for(const auto* field:{"id","title","publisher","body_fit","style","hearts","thumbnail","owner_key","piece_count","store_count"})summary[field]=card[field];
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
        // The sign-in is known now: the product search can run.
        if(self->mProductScope&&!append)self->browseProducts(false);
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
    if (!sameCard)
    {
        mDetail = LLSD(); mFrame = 0; mOwned.clear(); mShop = 0;
        if (mPieces) static_cast<ShopList*>(mPieces)->reset();
        getChild<LLLineEditor>("piece_query")->clear();
    }
    // The window turns to the look at once; its pieces follow when they arrive.
    mLookOpen = true;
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
            self->mLookOpen=self->mDetail.has("id");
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
    if (mOwned.empty()) { status("You don't own any pieces of this look yet. Each piece has a button to its store."); return; }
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
    const auto owned = mOwned.find(index);
    shop(mDetail["pieces"][index], owned != mOwned.end() ? owned->second : LLUUID::null);
}

// The way to a piece: wear it if you own it, else its store, else a
// Marketplace search for its name.
void Catalog::shop(const LLSD& piece, const LLUUID& owned)
{
    const auto name = piece["name"].asString();
    if (owned.notNull())
    {
        LLAppearanceMgr::instance().wearItemOnAvatar(owned, true, false);
        status("Wearing " + name + ".");
        return;
    }
    const auto url = piece["url"].asString();
    constexpr std::string_view maps = "https://maps.secondlife.com/secondlife/";
    if (url.starts_with(maps))
    {
        // Region/x/y/z as the link wrote it: the map opens on the store.
        auto where = url.substr(maps.size());
        where = where.substr(0, where.find_first_of("?#"));
        LLUrlAction::executeSLURL("secondlife:///app/worldmap/" + where);
        status("The map shows the store. Choose Teleport to go there.");
        return;
    }
    if (url.starts_with("https://marketplace.secondlife.com/p/") || url.starts_with("https://marketplace.secondlife.com/stores/"))
    {
        status("Opening the Marketplace in the viewer browser.");
        LLWeb::loadURLInternal(url);
        return;
    }
    if (!url.empty() || name.empty()) return;
    status("Searching the Marketplace for \"" + name + "\".");
    LLWeb::loadURLInternal("https://marketplace.secondlife.com/products/search?search%5Bkeywords%5D=" + LLURI::escape(name));
}

std::string Catalog::pieceFilter() const
{
    auto words = getChild<LLLineEditor>("piece_query")->getText();
    LLStringUtil::trim(words);
    LLStringUtil::toLower(words);
    return words;
}

// Back to all the looks.
void Catalog::closeLook()
{
    if (!mLookOpen) return;
    ++mSelection;
    mLookOpen = false; mShop = 0;
    mDetail = LLSD(); mOwned.clear(); mPendingReference.clear(); mFrame = 0;
    controls(false);
    getChild<LLLineEditor>("detail_title")->clear();
    getChild<LLLineEditor>("piece_query")->clear();
    getChild<LLIconCtrl>("preview")->setImage(LLUIImagePtr{});
    if (mPieces) static_cast<ShopList*>(mPieces)->reset();
    getChild<LLPanel>("report_panel")->setVisible(false);
    getChild<LLTextEditor>("report_reason")->setText(std::string{});
    status("");
}

void Catalog::refresh() { if (mProductScope) browseProducts(false); else browse(); }

// The search looks for looks, or for the products they wear.
void Catalog::setScope(bool on)
{
    if (mProductScope == on) return;
    mProductScope = on;
    if (on) closeLook();
    refresh();
}

// Every look that wears a piece: the search reads the pieces of looks.
void Catalog::findLooksWith(const std::string& piece)
{
    if (piece.empty()) return;
    mProductScope = false;
    resetSearch("new");
    getChild<LLLineEditor>("query")->setText(utf8str_truncate(piece, 80));
    browse();
}

void Catalog::browseProducts(bool append)
{
    if (!current()) return;
    if (mToken.empty() || mSignIn != Policy::SignIn::SignedIn)
    {
        mProducts = LLSD::emptyArray(); mProductOwned.clear(); mProductCursor.clear();
        status(mToken.empty() ? "Sign in to search products: pieces and their stores are shown to members." : "Checking your sign-in\xE2\x80\xA6");
        if (mToken.empty() && !Policy::signingIn(mSignIn)) signIn();
        return;
    }
    const auto revision = ++mRevision;
    const auto handle = getHandle();
    const auto requestToken = mToken;
    std::string path = "/v1/outfits/products?q=" + LLURI::escape(getChild<LLLineEditor>("query")->getText());
    path += "&style=" + LLURI::escape(mStyle);
    if (append) path += "&cursor=" + LLURI::escape(mProductCursor);
    else status("Finding products\xE2\x80\xA6");
    mBusy = true; mAppending = append; mFailed = false;
    AurexaShopAPI::request(mBase, path, requestToken, LLSD(), [handle, revision, requestToken, append](LLSD page)
    {
        auto* self = dynamic_cast<Catalog*>(handle.get());
        if (!self || !self->current() || revision != self->mRevision || requestToken != self->mToken) return;
        self->mBusy = false; self->mAppending = false;
        if (page.has("error") || !page["products"].isArray() || page["products"].size() > 60)
        {
            self->mProductCursor.clear();
            if (append) return;
            self->mProducts = LLSD::emptyArray(); self->mProductOwned.clear();
            const int code = page["http_status"].asInteger();
            self->mFailed = page.has("error") && code != 404 && code != 401;
            self->status(code == 404 ? "Product search arrives with the next catalog update. Search looks meanwhile: it reads their pieces too."
                : code == 401 ? "Your sign-in expired. Choose Sign in again."
                : page.has("error") ? page["error"].asString() + " \xC2\xB7 Try again in a moment." : "These products could not be validated.");
            if (code == 401) { self->stopSignIn(Policy::SignIn::Failed, "Your sign-in expired. Choose Sign in again."); AurexaShopAccount::refresh(); }
            return;
        }
        if (!append)
        {
            self->mProducts = LLSD::emptyArray();
            if (self->mProductList) static_cast<ProductList*>(self->mProductList)->reset();
        }
        for (const auto& product : llsd::inArray(page["products"]))
            if (self->mProducts.size() < 600) self->mProducts.append(product);
        self->mProductCursor = self->mProducts.size() < 600 ? page["next_cursor"].asString() : std::string();
        self->findOwnedProducts();
        const S32 total = page["total"].asInteger();
        self->status(self->mProducts.size() ? llformat("%d product%s worn in listed looks.", total, total == 1 ? "" : "s")
            : std::string("No products match. Try fewer words, or another style."));
    });
}

void Catalog::moreProducts() { if (mProductScope && !mBusy && !mProductCursor.empty()) browseProducts(true); }

// Which of the products are already in your inventory, by name.
void Catalog::findOwnedProducts()
{
    mProductOwned.clear();
    std::set<std::string> names;
    for (const auto& product : llsd::inArray(mProducts))
    {
        auto name = product["name"].asString();
        LLStringUtil::toLower(name);
        if (!name.empty()) names.insert(name);
    }
    if (names.empty()) return;
    LLInventoryModel::cat_array_t folders;
    LLInventoryModel::item_array_t items;
    PieceNames match(names);
    gInventory.collectDescendentsIf(gInventory.getRootFolderID(), folders, items, LLInventoryModel::EXCLUDE_TRASH, match);
    std::map<std::string, LLUUID> have;
    for (const auto& item : items)
    {
        if (!item) continue;
        auto name = item->getName();
        LLStringUtil::toLower(name);
        have.emplace(name, item->getUUID());
    }
    int index = 0;
    for (const auto& product : llsd::inArray(mProducts))
    {
        auto name = product["name"].asString();
        LLStringUtil::toLower(name);
        if (const auto found = have.find(name); found != have.end()) mProductOwned[index] = found->second;
        ++index;
    }
}

void Catalog::productAction(int index, int what)
{
    if (index < 0 || index >= mProducts.size()) return;
    const LLSD product = mProducts[index];
    if (what) { findLooksWith(product["name"].asString()); return; }
    const auto owned = mProductOwned.find(index);
    shop(product, owned != mProductOwned.end() ? owned->second : LLUUID::null);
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
    const int width = llmax(120, getChild<LLScrollContainer>("grid")->getRect().getWidth() - 18);
    const int columns = llclamp(width / 200, 1, 8), gap = 14;
    const int tileWidth = (width - gap * (columns - 1)) / columns;
    const int tileHeight = tileWidth * 5 / 4 + TileView::foot;
    const int rows = (static_cast<int>(mTiles.size()) + columns - 1) / columns;
    const int height = llmax(1, rows * (tileHeight + gap));
    getChild<LLPanel>("cards")->reshape(width, height);
    for (std::size_t i = 0; i < mTiles.size(); ++i)
    {
        auto& tile = mTiles[i]; const int x = static_cast<int>(i % columns) * (tileWidth + gap);
        const int y = height - static_cast<int>(i / columns) * (tileHeight + gap);
        tile.panel->setShape(LLRect(x, y, x + tileWidth, y - tileHeight));
        tile.photo->setShape(LLRect(6, tileHeight - 6, tileWidth - 6, TileView::foot));
    }
}
void Catalog::reshape(S32 w, S32 h, bool parent) { LLFloater::reshape(w, h, parent); place(); layout(); }
bool Catalog::handleKeyHere(KEY key, MASK mask)
{
    if (mask == MASK_NONE && !dynamic_cast<LLLineEditor*>(gFocusMgr.getKeyboardFocus()) && !dynamic_cast<LLTextEditor*>(gFocusMgr.getKeyboardFocus()))
    {
        if (key == KEY_LEFT) { grabbed(); angle(mFrame - 1); return true; }
        if (key == KEY_RIGHT) { grabbed(); angle(mFrame + 1); return true; }
        if (key == KEY_ESCAPE && mLookOpen) { closeLook(); return true; }
    }
    return LLFloater::handleKeyHere(key, mask);
}

// Every control's place, from the window's size and whether a look is open.
// Labels are drawn in draw().
void Catalog::place()
{
    if (!mBuilt) return;
    const S32 W = getRect().getWidth(), H = getRect().getHeight();
    const auto put = [this](const char* name, const LLRect& box)
    {
        auto* view = getChildView(name);
        if (view->getRect() != box) view->setShape(box);
    };
    const auto show = [this](const char* name, bool on)
    {
        auto* view = getChildView(name);
        if (view->getVisible() != on) view->setVisible(on);
    };
    const Frame f = frame(W, H);
    const LLSD& detail = mDetail;
    const bool look = mLookOpen, loaded = look && detail.has("id");
    const bool mine = loaded && detail["mine"].asBoolean();
    const bool signedIn = mSignIn == Policy::SignIn::SignedIn;
    // Header
    if (auto* close = findChild<LLButton>("llfloater_close_btn")) { const LLRect box(W - 44, H - 18, W - 16, H - 46); if (close->getRect() != box) close->setShape(box); }
    put("home", LLRect(16, H - 14, 190, H - 50));
    const S32 createW = AeloRPDraw::textWidth("Share my look", true) + 30;
    put("create", LLRect(W - 56 - createW, H - 14, W - 56, H - 50));
    const S32 signW = signedIn ? AeloRPDraw::textWidth("Signed in", false) + 52 : AeloRPDraw::textWidth("Signing in\xE2\x80\xA6", false) + 30;
    const S32 signRight = W - 56 - createW - 12;
    put("sign_in", LLRect(signRight - signW, H - 14, signRight, H - 50));
    const bool signing = Policy::signingIn(mSignIn) && mToken.empty();
    show("cancel_sign_in", signing);
    put("cancel_sign_in", LLRect(signRight - signW - 76, H - 18, signRight - signW - 8, H - 46));
    // One search, for looks or for the products they wear.
    const S32 looksW = AeloRPDraw::textWidth("Looks", true) + 28, productsW = AeloRPDraw::textWidth("Products", true) + 28;
    const S32 room = (signing ? signRight - signW - 88 : signRight - signW) - 16;
    const S32 queryRight = llmax(400, llmin(214 + 520, room - looksW - productsW - 10));
    put("query", LLRect(214, H - 12, queryRight, H - 52));
    put("scope_looks", LLRect(queryRight + 10, H - 16, queryRight + 10 + looksW, H - 48));
    put("scope_products", LLRect(queryRight + 10 + looksW, H - 16, queryRight + 10 + looksW + productsW, H - 48));
    // Collections, as tabs
    S32 x = 20;
    for (std::size_t i = 0; i < collections.size(); ++i)
    {
        if (i + 1 == collections.size()) x += 16;
        const S32 w = AeloRPDraw::textWidth(collectionLabels[i], true, false) + 48;
        put(collections[i].first, LLRect(x, H - 70, x + w, H - 106));
        x += w + 4;
    }
    const S32 surpriseW = AeloRPDraw::textWidth("Surprise me", false) + 28;
    const S32 filterW = AeloRPDraw::textWidth("Filters \xC2\xB7 9", false) + 28;
    show("surprise", !mProductScope);
    show("filters", !mProductScope);
    put("surprise", LLRect(W - 20 - surpriseW, H - 72, W - 20, H - 104));
    put("filters", LLRect(W - 28 - surpriseW - filterW, H - 72, W - 28 - surpriseW, H - 104));
    put("filters_panel", LLRect(W - 434, H - 110, W - 20, H - 485));
    if (mProductScope) show("filters_panel", false);
    // Back to the looks, the creator whose looks are shown, and styles
    x = 20;
    show("back", look);
    if (look)
    {
        const S32 w = AeloRPDraw::textWidth("All looks", true) + 46;
        put("back", LLRect(x, H - 114, x + w, H - 148));
        x += w + 12;
    }
    const bool byCreator = !mCreatorFilter.empty() && !mProductScope;
    show("creator_clear", byCreator);
    if (byCreator)
    {
        const S32 w = llmin(260, AeloRPDraw::textWidth("Looks by " + (mCreatorName.empty() ? std::string("this creator") : mCreatorName), true) + 46);
        put("creator_clear", LLRect(x, H - 116, x + w, H - 146));
        x += w + 8;
    }
    for (std::size_t i = 0; i < styles.size(); ++i)
    {
        const S32 w = AeloRPDraw::textWidth(styles[i].first, i == 0 || mStyle == styles[i].second) + 28;
        put(("chip_" + std::to_string(i)).c_str(), LLRect(x, H - 116, x + w, H - 146));
        x += w + 8;
    }
    // The looks, or the products they wear
    const S32 gridRight = look ? 20 + f.strip + 10 : W - 10;
    show("grid", !mProductScope);
    put("grid", LLRect(20, f.top, gridRight, 44));
    if (mGridRight != gridRight)
    {
        mGridRight = gridRight;
        layout();
        // The strip stays on the look that is open.
        if (look)
            for (const auto& tile : mTiles)
                if (tile.card["id"].asString() == mPendingReference) { getChild<LLScrollContainer>("grid")->scrollToShowRect(tile.panel->getRect()); break; }
    }
    if (mProductList)
    {
        if (mProductList->getVisible() != mProductScope) mProductList->setVisible(mProductScope);
        const LLRect box(20, f.top - 34, W - 20, 44);
        if (mProductList->getRect() != box) mProductList->setShape(box);
    }
    // The line at the bottom: what is happening, and how the sign-in stands
    const bool tried = !mTried.empty();
    const S32 tryW = AeloRPDraw::textWidth(tried ? "Put my look back" : "Try on me", true) + 28;
    S32 statusRight = signedIn ? W - 20 : W / 2 + 40;
    if (tried && !look) statusRight -= tryW + 12;
    if (mFailed) statusRight -= 112;
    show("auth_state", !signedIn);
    put("auth_state", LLRect(W / 2 + 60, 38, W - 20, 6));
    put("status", LLRect(20, 38, statusRight, 6));
    show("retry", mFailed);
    put("retry", LLRect(statusRight + 12, 38, statusRight + 112, 10));
    const S32 undoLeft = statusRight + (mFailed ? 124 : 12);
    // The open look: its stage
    const S32 cy = (f.top + stageBase) / 2;
    const bool turns = loaded && detail["spin_frames"].asInteger() > 0;
    show("preview", look);
    put("preview", LLRect(f.stage0, f.top, f.stage1, stageBase));
    show("left", turns);
    show("right", turns);
    put("left", LLRect(f.stage0 + 12, cy + 18, f.stage0 + 48, cy - 18));
    put("right", LLRect(f.stage1 - 48, cy + 18, f.stage1 - 12, cy - 18));
    show("try", loaded && !tried && !mine);
    show("try_undo", tried && (loaded || !look));
    put("try", LLRect(f.stage0 + 12, f.top - 12, f.stage0 + 12 + tryW, f.top - 44));
    put("try_undo", look ? LLRect(f.stage0 + 12, f.top - 12, f.stage0 + 12 + tryW, f.top - 44) : LLRect(undoLeft, 40, undoLeft + tryW, 8));
    // Its name, and what you can do with it
    const S32 p0 = f.panel0, p1 = f.panel1;
    show("detail_title", mine);
    show("edit", mine);
    put("detail_title", LLRect(p0, f.top, p1 - 70, f.top - 32));
    put("edit", LLRect(p1 - 62, f.top, p1, f.top - 32));
    const S32 followW = AeloRPDraw::textWidth(detail["following"].asBoolean() ? "Following" : "Follow", false) + 28;
    show("follow", loaded && !mine);
    put("follow", LLRect(p1 - followW, f.top - 2, p1, f.top - 34));
    const S32 keys = f.top - 58;
    const S32 saveW = mine ? p1 - 52 - p0 : llclamp((p1 - p0 - 60) * 45 / 100, 170, 240);
    show("save", loaded);
    show("copy", loaded);
    show("more", loaded && !mine);
    put("save", LLRect(p0, keys, p0 + saveW, keys - 38));
    put("more", LLRect(p0 + saveW + 8, keys, p1 - 52, keys - 38));
    put("copy", LLRect(p1 - 44, keys, p1, keys - 38));
    // The shop of this look: which pieces to show, and a search among them
    const S32 chipTop = f.top - 138;
    const auto counts = shopCounts(*this);
    S32 at = p0;
    for (int i = 0; i < 4; ++i)
    {
        const S32 w = AeloRPDraw::textWidth(shopChip(i, counts), mShop == i) + 26;
        show(shopButtons[i], loaded);
        put(shopButtons[i], LLRect(at, chipTop, at + w, chipTop - 30));
        at += w + 6;
    }
    show("piece_query", loaded);
    put("piece_query", LLRect(llmax(at + 6, p1 - 190), chipTop + 1, p1, chipTop - 31));
    if (mPieces)
    {
        if (mPieces->getVisible() != loaded) mPieces->setVisible(loaded);
        const LLRect box(p0, chipTop - 42, p1, mine ? 142 : 100);
        if (mPieces->getRect() != box) mPieces->setShape(box);
    }
    const S32 wearW = AeloRPDraw::textWidth("Wear what I own (00)", false) + 30;
    show("wear_owned", loaded && !mine);
    show("report", loaded && !mine);
    put("wear_owned", LLRect(p0, 90, p0 + wearW, 54));
    put("report", LLRect(p1 - 150, 84, p1, 60));
    const bool shared = mine && detail["audience"].asString() != "private";
    const S32 mid = (p0 + p1) / 2;
    show("submit", mine);
    show("unpublish", shared);
    show("delete", mine);
    put("submit", LLRect(p0, 134, p1, 98));
    put("unpublish", LLRect(p0, 90, mid - 4, 54));
    put("delete", LLRect(shared ? mid + 4 : p0, 90, p1, 54));
    put("report_panel", LLRect(p1 - 358, f.top - 60, p1, f.top - 346));
}

void Catalog::drawChrome()
{
    const auto c = AeloRPDraw::colors();
    const S32 W = getRect().getWidth(), H = getRect().getHeight();
    AeloRPDraw::window(this, 14.f);
    gl_rect_2d(1, H - 64, W - 1, H - 65, c.text % .08f);
    gl_rect_2d(20, H - 108, W - 20, H - 109, c.text % .06f);
    if (!mLookOpen) return;
    // The stage the look turns on: a soft studio glow.
    const Frame f = frame(W, H);
    const LLRect stage(f.stage0, f.top, f.stage1, stageBase);
    AeloRPDraw::rounded(stage, 16.f, c.text % .06f, c.text % .025f);
    LLLocalClipRect clip(stage);
    const S32 reach = stage.getWidth() * 2 / 5;
    AurexaProfileDraw::ellipse(LLRect(stage.getCenterX() - reach, stage.mBottom + stage.getHeight() * 2 / 5, stage.getCenterX() + reach, stage.mBottom - 40), c.accent % .16f, c.accent % .02f);
}

// The open look: the turn view on its stage, and beside it the name, the
// keys and the shop of the look.
void Catalog::drawDetail()
{
    const auto c = AeloRPDraw::colors();
    const S32 W = getRect().getWidth(), H = getRect().getHeight();
    const Frame f = frame(W, H);
    const LLSD& detail = mDetail;
    const LLColor4 glass(0.f, 0.f, 0.f, .45f);
    const S32 cx = (f.stage0 + f.stage1) / 2;
    if (!detail.has("id"))
    {
        const S32 cy = (f.top + stageBase) / 2;
        AeloRPDraw::icon(hangerPath, LLRect(cx - 28, cy + 44, cx + 28, cy - 12), c.muted, 1.6f);
        AeloRPDraw::text("Opening look\xE2\x80\xA6", cx, cy - 36, c.muted, true, f.stage1 - f.stage0 - 24, 1, false);
        return;
    }
    // Turn controls over the picture.
    const int frames = detail["spin_frames"].asInteger();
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
        const S32 w = AeloRPDraw::textWidth(hint, false) + 24;
        const LLRect pill(cx - w / 2, stageBase + 40, cx + w / 2, stageBase + 14);
        AeloRPDraw::rounded(pill, 13.f, glass, glass);
        AeloRPDraw::text(hint, cx, pill.getCenterY(), LLColor4::white, false, w, 1);
        if (frames > 0)
        {
            // Where in the turn you are.
            const S32 dotsW = 80, left = cx - dotsW / 2, dy = stageBase + 52;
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
        AeloRPDraw::rounded(b, 9.f, fill, fill);
        AeloRPDraw::text(std::string(name) == "try" ? "Try on me" : "Put my look back", b.getCenterX(), b.getCenterY(), LLColor4::white, true, b.getWidth(), 1);
    }
    const bool mine = detail["mine"].asBoolean();
    const S32 p0 = f.panel0, p1 = f.panel1;
    // Name and credit
    if (!mine)
    {
        const S32 followLeft = getChild<LLButton>("follow")->getRect().mLeft;
        AeloRPDraw::text(detail["title"].asString(), p0, f.top - 14, c.text, true, followLeft - p0 - 12, 0, false);
        std::string credit = "by " + detail["publisher"].asString();
        auto style = detail["style"].asString();
        if (!style.empty() && style != "other") { style[0] = static_cast<char>(toupper(style[0])); credit += " \xC2\xB7 " + style; }
        if (detail.has("hearts")) credit += " \xC2\xB7 " + detail["hearts"].asString() + " saves";
        AeloRPDraw::text(credit, p0, f.top - 38, c.muted, false, followLeft - p0 - 12);
        AeloRPDraw::outlined(this, getChild<LLButton>("follow"), detail["following"].asBoolean() ? "Following" : "Follow");
    }
    else
    {
        AeloRPDraw::outlined(this, getChild<LLButton>("edit"), "Save");
        const auto visibility = Policy::visibility(detail["audience"].asString(), detail["review"].asString(), detail["listed"].asBoolean());
        AeloRPDraw::text(visibility, p0, f.top - 45, c.muted, false, p1 - p0);
    }
    // Lookbook, link, and more from the same creator
    {
        auto* save = getChild<LLButton>("save");
        if (saved(detail)) AeloRPDraw::outlined(this, save, "\xE2\x99\xA5 In your Lookbook");
        else AeloRPDraw::primary(this, save, "Save to Lookbook");
        auto* copy = getChild<LLButton>("copy");
        AeloRPDraw::outlined(this, copy, "");
        const auto& b = copy->getRect();
        AeloRPDraw::icon("path:9,9 20,9 20,20 9,20 9,9|5,15 4,15 4,4 15,4 15,5",
            LLRect(b.getCenterX() - 8, b.getCenterY() + 8, b.getCenterX() + 8, b.getCenterY() - 8), c.text, 1.8f);
        if (!mine)
        {
            const auto creator = detail["publisher"].asString();
            AeloRPDraw::outlined(this, getChild<LLButton>("more"), creator.empty() ? "More from creator" : "More from " + creator);
        }
    }
    // The shop of this look
    {
        const auto counts = shopCounts(*this);
        AeloRPDraw::text("SHOP THIS LOOK", p0, f.top - 118, c.muted, true, 200);
        std::string have = llformat("%d piece%s", counts[0], counts[0] == 1 ? "" : "s");
        if (!mine && counts[0]) have += llformat(" \xC2\xB7 you own %d", counts[2]);
        AeloRPDraw::text(have, p1, f.top - 118, c.muted, false, p1 - p0 - 150, 2);
        for (int i = 0; i < 4; ++i)
        {
            auto* chip = getChild<LLButton>(shopButtons[i]);
            const auto& b = chip->getRect();
            const bool on = mShop == i;
            if (on) AeloRPDraw::rounded(b, 15.f, c.text, c.text);
            else
            {
                const LLColor4 line = c.text % (AeloRPDraw::hovered(this, chip) ? .3f : .16f);
                AeloRPDraw::rounded(b, 15.f, line, line);
                LLRect hole(b); hole.stretch(-1);
                AeloRPDraw::rounded(hole, 14.f, c.surface, c.surface);
            }
            AeloRPDraw::text(shopChip(i, counts), b.getCenterX(), b.getCenterY(), on ? c.surface : c.muted, on, b.getWidth(), 1);
        }
        if (!counts[0]) AeloRPDraw::text("The creator didn't list the pieces of this look.", p0, f.top - 200, c.muted, false, p1 - p0);
    }
    if (!mine)
    {
        auto* wear = getChild<LLButton>("wear_owned");
        wear->setEnabled(!mOwned.empty());
        AeloRPDraw::outlined(this, wear, mOwned.empty() ? "Wear what I own" : llformat("Wear what I own (%d)", S32(mOwned.size())));
        auto* report = getChild<LLButton>("report");
        const auto& r = report->getRect();
        AeloRPDraw::text("Report this outfit", r.mRight, r.getCenterY(), AeloRPDraw::hovered(this, report) ? c.text : c.muted, false, r.getWidth(), 2);
    }
    else
    {
        const bool listed = detail["audience"].asString() == "public" && detail["listed"].asBoolean();
        const bool pendingPublic = listed && detail["review"].asString() == "pending";
        const bool published = listed && detail["review"].asString() == "approved";
        const bool general = detail["maturity"].asString() != "adult" && detail["maturity"].asString() != "moderate";
        auto* submit = getChild<LLButton>("submit");
        const std::string label = published ? "Published in Discover" : pendingPublic ? "Awaiting website review" :
            !general ? "Private \xC2\xB7 General-rated looks only" : "Publish to Discover\xE2\x80\xA6";
        if (submit->getEnabled()) AeloRPDraw::primary(this, submit, label);
        else AeloRPDraw::outlined(this, submit, label);
        if (getChild<LLButton>("unpublish")->getVisible()) AeloRPDraw::outlined(this, getChild<LLButton>("unpublish"), "Make private");
        AeloRPDraw::outlined(this, getChild<LLButton>("delete"), detail["confirm_delete"].asBoolean() ? "Click again to delete" : "Delete");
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
    if (!mProductScope && !mBusy && !mAppending && !mOffline && !mNextCursor.empty() && !mTiles.empty())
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
        // What the search looks for.
        auto* looks = getChild<LLButton>("scope_looks");
        auto* wares = getChild<LLButton>("scope_products");
        LLRect both(looks->getRect());
        both.unionWith(wares->getRect());
        AeloRPDraw::rounded(both, 16.f, c.text % .09f, c.text % .09f);
        for (auto* button : {looks, wares})
        {
            const bool on = (button == wares) == mProductScope;
            LLRect b(button->getRect());
            b.stretch(-3);
            if (on) AeloRPDraw::rounded(b, 13.f, c.accent, c.accent);
            else if (AeloRPDraw::hovered(this, button)) AeloRPDraw::rounded(b, 13.f, c.text % .1f, c.text % .1f);
            AeloRPDraw::text(button == looks ? "Looks" : "Products", b.getCenterX(), b.getCenterY(), on ? c.on : c.muted, true, b.getWidth(), 1);
        }
    }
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
        if (AeloRPDraw::hovered(this, close)) AeloRPDraw::rounded(b, 8.f, c.text % .1f, c.text % .1f);
        AeloRPDraw::icon("close", LLRect(b.getCenterX() - 8, b.getCenterY() + 8, b.getCenterX() + 8, b.getCenterY() - 8), c.text, 2.f);
    }
    // Collections, as tabs: the chosen one is underlined.
    for (std::size_t i = 0; i < collections.size(); ++i)
    {
        auto* button = getChild<LLButton>(collections[i].first);
        const bool on = !mProductScope && mCategory == collections[i].second && mCreatorFilter.empty();
        AeloRPDraw::wash(this, button, on, 10.f);
        const auto& b = button->getRect();
        AeloRPDraw::icon(collectionIcons[i], LLRect(b.mLeft + 12, b.getCenterY() + 9, b.mLeft + 30, b.getCenterY() - 9), on ? c.text : c.muted, 1.75f);
        AeloRPDraw::text(collectionLabels[i], b.mLeft + 38, b.getCenterY(), on ? c.text : c.muted, on, b.getWidth() - 44, 0, false);
        if (on) gl_rect_2d(b.mLeft + 12, b.mBottom + 1, b.mRight - 12, b.mBottom - 1, c.accent);
        if (i + 1 == collections.size()) gl_rect_2d(b.mLeft - 9, b.mTop - 8, b.mLeft - 8, b.mBottom + 8, c.text % .12f);
    }
    // Back to the looks, and whose looks these are
    if (mLookOpen)
    {
        auto* back = getChild<LLButton>("back");
        const auto& b = back->getRect();
        const F32 lit = AeloRPDraw::hovered(this, back) ? .17f : .09f;
        AeloRPDraw::rounded(b, 17.f, c.text % lit, c.text % lit);
        AeloRPDraw::icon("path:14,6 8,12 14,18", LLRect(b.mLeft + 10, b.getCenterY() + 8, b.mLeft + 26, b.getCenterY() - 8), c.text, 2.f);
        AeloRPDraw::text("All looks", b.mLeft + 30, b.getCenterY(), c.text, true, b.getWidth() - 36);
    }
    if (auto* chip = getChild<LLButton>("creator_clear"); chip->getVisible())
    {
        const auto& b = chip->getRect();
        const F32 lit = AeloRPDraw::hovered(this, chip) ? .34f : .22f;
        AeloRPDraw::rounded(b, 15.f, c.accent % lit, c.accent % lit);
        AeloRPDraw::text("Looks by " + (mCreatorName.empty() ? std::string("this creator") : mCreatorName), b.mLeft + 12, b.getCenterY(), c.text, true, b.getWidth() - 40);
        AeloRPDraw::icon("close", LLRect(b.mRight - 25, b.getCenterY() + 6, b.mRight - 13, b.getCenterY() - 6), c.text, 2.f);
    }
    // Styles and tools
    for (std::size_t i = 0; i < styles.size(); ++i)
    {
        auto* chip = getChild<LLButton>("chip_" + std::to_string(i));
        const auto& b = chip->getRect();
        const bool on = mStyle == styles[i].second;
        if (on) AeloRPDraw::rounded(b, 16.f, c.text, c.text);
        else
        {
            const LLColor4 line = c.text % (AeloRPDraw::hovered(this, chip) ? .3f : .16f);
            AeloRPDraw::rounded(b, 16.f, line, line);
            LLRect hole(b); hole.stretch(-1);
            AeloRPDraw::rounded(hole, 15.f, c.surface, c.surface);
        }
        AeloRPDraw::text(styles[i].first, b.getCenterX(), b.getCenterY(), on ? c.surface : c.muted, on, b.getWidth(), 1);
    }
    if (!mProductScope)
    {
        const int filters = filterCount();
        AeloRPDraw::outlined(this, getChild<LLButton>("filters"), filters ? llformat("Filters \xC2\xB7 %d", filters) : std::string("Filters"));
        AeloRPDraw::outlined(this, getChild<LLButton>("surprise"), "Surprise me");
    }
    if (getChildView("retry")->getVisible()) AeloRPDraw::outlined(this, getChild<LLButton>("retry"), "Try again");
    if (mProductScope)
    {
        const S32 top = frame(W, H).top;
        AeloRPDraw::text("PRODUCTS WORN IN LISTED LOOKS", 20, top - 14, c.muted, true, 400);
        AeloRPDraw::text("Open a product's store, or see the looks that wear it", W - 20, top - 14, c.muted, false, 460, 2);
        if (!mProducts.size() && !mBusy && mStatus.empty())
            AeloRPDraw::text("No products here yet.", W / 2, H / 2 - 40, c.muted, false, 400, 1);
    }
    else if (!mLookOpen)
    {
        if (mTiles.empty() && !mBusy && mStatus.empty())
            AeloRPDraw::text("No looks here yet.", W / 2, H / 2 - 40, c.muted, false, 400, 1);
        if (mBusy && mAppending)
            AeloRPDraw::text("Loading more looks\xE2\x80\xA6", W / 2, 24, c.muted, false, 300, 1);
    }
    if (mLookOpen) drawDetail();
    else if (getChildView("try_undo")->getVisible()) AeloRPDraw::outlined(this, getChild<LLButton>("try_undo"), "Put my look back");
}
}
