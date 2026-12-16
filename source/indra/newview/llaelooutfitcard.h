// SPDX-License-Identifier: LGPL-2.1-only
#pragma once

#include "llaurexathemepalette.h"
#include "llaurexashop.h"
#include "llaurexashopaccount.h"
#include "llaurexashopapi.h"
#include "rpoutfitcatalog/llrpoutfitcatalog.h"
#include "rpoutfitcatalog/llrpoutfitcatalogpolicy.h"
#include "rpoutfitcards/llrpoutfitcapture.h"
#include "llagent.h"
#include "llappearancemgr.h"
#include "llaurexaprofiledraw.h"
#include "llfloateraurexarp.h"
#include "llaeloscrollfloater.h"
#include "llfocusmgr.h"
#include "lllandmark.h"
#include "lllandmarkactions.h"
#include "lllandmarklist.h"
#include "lllocalcliprect.h"
#include "llrender2dutils.h"
#include "llwindow.h"
#include "lluri.h"
#include "llavatarnamecache.h"
#include "llbase64.h"
#include "llbutton.h"
#include "llcheckboxctrl.h"
#include "llclipboard.h"
#include "llcombobox.h"
#include "llfile.h"
#include "llfloater.h"
#include "llfloaterreg.h"
#include "llframetimer.h"
#include "lliconctrl.h"
#include "llimagepng.h"
#include "llimagejpeg.h"
#include "llinventorymodel.h"
#include "llinventoryobserver.h"
#include "lllineeditor.h"
#include "llscrolllistctrl.h"
#include "llscrolllistitem.h"
#include "llsdserialize.h"
#include "lltextbox.h"
#include "lluiimage.h"
#include "llviewercontrol.h"
#include "llviewerinventory.h"
#include "llviewermenufile.h"
#include "llviewertexture.h"
#include "llweb.h"
#include "workqueue.h"

#include <array>
#include <functional>
#include <map>
#include <set>
#include <sstream>

namespace AeloOutfitCard
{
inline bool validCode(std::string_view code)
{
    return code.size() == 12 && code.find_first_not_of("23456789ABCDEFGHJKLMNPQRSTUVWXYZ") == std::string_view::npos;
}

struct Photo
{
    LLPointer<LLImageRaw> pixels;
    std::string encoded;
    std::string hosted, hostedDigest;
};

inline Photo preparePhoto(const LLPointer<LLImageRaw>& pixels)
{
    if (pixels.isNull() || pixels->isBufferInvalid()) return {};
    LLPointer<LLImagePNG> png = new LLImagePNG;
    Photo photo;
    photo.pixels = pixels;
    if (!png->encode(photo.pixels, 0.f)) return {};
    photo.encoded = LLBase64::encode(png->getData(), png->getDataSize());
    for (const S32 maxSide : {880, 660, 460})
    {
        auto resized = photo.pixels->duplicate();
        if (resized.isNull()) continue;
        const auto longSide = llmax(resized->getWidth(), resized->getHeight());
        if (longSide > maxSide && !resized->scale(
            llmax(1, resized->getWidth() * maxSide / longSide),
            llmax(1, resized->getHeight() * maxSide / longSide))) continue;
        LLPointer<LLImageRaw> rgb = resized;
        if (resized->getComponents() != 3)
        {
            rgb = new LLImageRaw(resized->getWidth(), resized->getHeight(), 3);
            if (rgb->isBufferInvalid()) continue;
            const auto components = resized->getComponents();
            if (components == 4) rgb->copy(resized.get());
            else if (components == 1 || components == 2)
            {
                const auto* source = resized->getData();
                auto* destination = rgb->getData();
                const S32 count = static_cast<S32>(resized->getWidth()) * resized->getHeight();
                for (S32 i = 0; i < count; ++i)
                    destination[3 * i] = destination[3 * i + 1] = destination[3 * i + 2] = source[components * i];
            }
            else continue;
        }
        LLPointer<LLImageJPEG> jpeg = new LLImageJPEG;
        jpeg->setEncodeQuality(84);
        if (jpeg->encode(rgb, 0.f) && jpeg->getDataSize() <= 320 * 1024)
        {
            photo.hosted = LLBase64::encode(jpeg->getData(), jpeg->getDataSize());
            photo.hostedDigest = AurexaShopAPI::sha256(photo.hosted);
            break;
        }
    }
    return photo;
}

inline Photo readPhoto(const std::string& path)
{
    llifstream file(fsyspath(path), std::ios::binary | std::ios::ate);
    const auto length = file.tellg();
    if (length < 33 || length > 16 * 1024 * 1024) return {};
    auto bytes = std::make_unique<U8[]>(static_cast<std::size_t>(length));
    file.seekg(0);
    if (!file.read(reinterpret_cast<char*>(bytes.get()), static_cast<std::streamsize>(length))) return {};
    constexpr std::array<U8, 16> header{137, 80, 78, 71, 13, 10, 26, 10, 0, 0, 0, 13, 73, 72, 68, 82};
    if (!std::equal(header.begin(), header.end(), bytes.get())) return {};
    const auto dimension = [&bytes](int index)
    {
        return (static_cast<U32>(bytes[index]) << 24) | (static_cast<U32>(bytes[index + 1]) << 16) |
            (static_cast<U32>(bytes[index + 2]) << 8) | static_cast<U32>(bytes[index + 3]);
    };
    const auto width = dimension(16), height = dimension(20);
    if (!width || !height || width > 4096 || height > 4096 || width * height > 16u * 1024 * 1024) return {};
    LLPointer<LLImagePNG> png = new LLImagePNG;
    auto* encoded = png->allocateData(static_cast<S32>(length));
    if (!encoded) return {};
    std::copy_n(bytes.get(), static_cast<std::size_t>(length), encoded);
    LLPointer<LLImageRaw> pixels = new LLImageRaw;
    return png->decode(pixels, 0.f) ? preparePhoto(pixels) : Photo{};
}

inline std::string escape(std::string_view value)
{
    std::string result;
    for (unsigned char c : value)
    {
        switch (c)
        {
        case '&': result += "&amp;"; break;
        case '<': result += "&lt;"; break;
        case '>': result += "&gt;"; break;
        case '"': result += "&quot;"; break;
        case '\'': result += "&apos;"; break;
        default: if (c >= 32) result += static_cast<char>(c); break;
        }
    }
    return result;
}

inline bool storeLink(const std::string& url)
{
    return url.size() <= 600 && url.find_first_of("\r\n\t \\") == std::string::npos &&
        (url.starts_with("https://marketplace.secondlife.com/p/") ||
         url.starts_with("https://marketplace.secondlife.com/stores/") ||
         url.starts_with("https://maps.secondlife.com/secondlife/"));
}

struct Piece
{
    std::string name, link;
    LLUUID creator;
    bool restricted = false;
    std::string creatorName{};
    bool free = false;
    // Shown on the look; body parts start switched off.
    bool included = true;
    bool bodyPart = false;
    // Where it's from: found automatically, or still looking.
    bool found = false, searched = false, looking = false;
    int tries = 0;
};

inline std::string color(const LLColor4& value)
{
    const auto channel = [&](int i) { return ll_round(255.f * llclamp(value.mV[i], 0.f, 1.f)); };
    return llformat("#%02x%02x%02x", channel(0), channel(1), channel(2));
}

inline std::string svg(const std::string& title, const std::string& photo, const std::vector<Piece>& pieces,
    std::string_view style, bool transparent, const LLColor4& surface, const LLColor4& ink, const LLColor4& accent)
{
    const bool editorial = style == "editorial";
    const bool portrait = style == "portrait";
    const int width = editorial ? 1200 : portrait ? 860 : 1040;
    const int photoWidth = editorial ? 640 : width - 88;
    const int photoHeight = portrait ? 870 : 640;
    const int column = editorial ? 718 : 44;
    const int top = editorial ? 116 : photoHeight + 117;
    const int height = llmax(editorial ? 730 : photoHeight + 165, top + 56 + static_cast<int>(pieces.size()) * 36);
    std::string result = "<svg xmlns=\"http://www.w3.org/2000/svg\" xmlns:xlink=\"http://www.w3.org/1999/xlink\" "
        "width=\"" + std::to_string(width) + "\" height=\"" + std::to_string(height) + "\" role=\"img\"><title>" + escape(title) + "</title>";
    if (!transparent) result += "<rect width=\"100%\" height=\"100%\" rx=\"22\" fill=\"" + color(surface) + "\"/>";
    result += "<image x=\"44\" y=\"44\" width=\"" + std::to_string(photoWidth) + "\" height=\"" + std::to_string(photoHeight) +
        "\" preserveAspectRatio=\"xMidYMid meet\" xlink:href=\"data:image/png;base64," + photo + "\"/>";
    result += "<g font-family=\"system-ui,sans-serif\" fill=\"" + color(ink) + "\">";
    const auto label = [&](const std::string& text, int y, int size, const std::string& prefix)
    {
        result += "<text x=\"" + std::to_string(column) + "\" y=\"" + std::to_string(y) +
            "\" font-size=\"" + std::to_string(size) + "\" " + prefix + ">" + escape(text) + "</text>";
    };
    label(utf8str_truncate(title, editorial ? 32 : 64), top, editorial ? 29 : 34, "font-weight=\"600\"");
    int y = top + 40;
    for (const auto& piece : pieces)
    {
        if (!piece.link.empty()) result += "<a xlink:href=\"" + escape(piece.link) + "\">";
        const auto name = piece.creatorName.empty() ? piece.name : piece.name + " · " + piece.creatorName;
        label(utf8str_truncate(name, editorial ? 44 : 84), y, 19,
            piece.link.empty() ? "" : "fill=\"" + color(accent) + "\" text-decoration=\"underline\"");
        if (!piece.link.empty()) result += "</a>";
        y += 36;
    }
    return result + "</g></svg>\n";
}

inline std::string marketplaceIn(const std::string& text)
{
    // A Marketplace listing pasted in an item's description, with or without https://.
    const auto at = text.find("marketplace.secondlife.com/p/");
    if (at == std::string::npos) return {};
    auto end = text.find_first_of(" \t\r\n\"'<>)", at);
    std::string url = "https://" + text.substr(at, end == std::string::npos ? std::string::npos : end - at);
    while (!url.empty() && (url.back() == '.' || url.back() == ',')) url.pop_back();
    return storeLink(url) ? url : std::string();
}

// The viewer only makes textures with power-of-two sides (256, 512...):
// a 384 x 512 frame is scaled into one. Drawing keeps the real proportions.
inline LLPointer<LLImageRaw> powerOfTwo(const LLPointer<LLImageRaw>& raw)
{
    if (raw.isNull() || raw->isBufferInvalid()) return {};
    const auto up = [](S32 value) { S32 size = 1; while (size < value && size < 1024) size <<= 1; return size; };
    const S32 w = up(raw->getWidth()), h = up(raw->getHeight());
    if (w == raw->getWidth() && h == raw->getHeight()) return raw;
    LLPointer<LLImageRaw> source = raw; // a writable handle: duplicate() is not const
    LLPointer<LLImageRaw> copy = source->duplicate();
    if (copy.isNull() || !copy->scale(w, h)) return {};
    return copy;
}

inline LLPointer<LLImageRaw> decodeFrame(const std::string& encoded)
{
    if (encoded.empty() || encoded.size() > 3 * 1024 * 1024) return {};
    const auto bytes = LLBase64::decodeAsString(encoded);
    if (bytes.size() < 24 || bytes.size() > 2 * 1024 * 1024) return {};
    LLPointer<LLImageFormatted> image;
    if (bytes.starts_with("\x89PNG")) image = new LLImagePNG;
    else if (static_cast<U8>(bytes[0]) == 255 && static_cast<U8>(bytes[1]) == 216) image = new LLImageJPEG;
    else return {};
    auto* data = image->allocateData(static_cast<S32>(bytes.size()));
    if (!data) return {};
    std::copy(bytes.begin(), bytes.end(), data);
    if (!image->updateData() || image->getWidth() > 1024 || image->getHeight() > 1024) return {};
    LLPointer<LLImageRaw> raw = new LLImageRaw;
    return image->decode(raw, 0.f) ? raw : LLPointer<LLImageRaw>{};
}

// "Share your look": your look turning in 3D on the left; on the right the
// pieces you are wearing, found automatically with where each one is from,
// then a name, a style and who sees it.
class Floater final : public LLAeloScrollFloater
{
public:
    explicit Floater(const LLSD& key): LLAeloScrollFloater(key) {}
    bool postBuild() override
    {
        const auto bind = [this](const char* name, auto callback)
        { getChild<LLButton>(name)->setClickedCallback([callback](LLUICtrl*, const LLSD&){ callback(); }); };
        bind("outfit_back", [] { RPOutfitCatalog::open(); });
        bind("outfit_photo", [this] { choosePhoto(); });
        bind("outfit_load", [this] { requestOutfit(); });
        bind("outfit_metadata", [this] { auto* panel=getChild<LLPanel>("metadata_panel");panel->setVisible(!panel->getVisible());sendChildToFront(panel); });
        bind("metadata_done", [this] { getChild<LLPanel>("metadata_panel")->setVisible(false); });
        getChild<LLComboBox>("metadata_maturity")->setCommitCallback([this](LLUICtrl*,const LLSD&)
        {
            if(getChild<LLComboBox>("metadata_maturity")->getValue().asString()!="general")
            {
                mAudience = "private";
                status("This rating stays private until account maturity grants are supported.");
            }
            updateShare();
        });
        bind("outfit_save", [this] { save(); });
        bind("outfit_store", [this] { linkPiece(); });
        bind("outfit_clear_store", [this]
        {
            if (auto* piece = selected())
            {
                piece->link.clear();
                piece->free = false;
                piece->found = false;
            }
            getChild<LLLineEditor>("outfit_url")->clear();
            getChild<LLCheckBoxCtrl>("outfit_free")->setValue(false);
            status("This piece will show who made it instead of a store.");
        });
        bind("outfit_photo_studio", []{ LLFloaterReg::showInstance("aelo_photo_studio"); });
        bind("outfit_capture", [this] { record(false); });
        getChild<LLButton>("outfit_capture")->setVisible(gSavedSettings.getBOOL("AeloOutfitSpinCards"));
        bind("outfit_publish", [this] { publish(mAudience); });
        bind("outfit_secondary", [this] { publish("private"); });
        bind("outfit_copy_link", [this]
        {
            if (mHostedLink.empty()) return;
            const auto text = utf8str_to_wstring(mHostedLink);
            LLClipboard::instance().copyToClipboard(text, 0, static_cast<S32>(text.size()));
            status("Outfit link copied. Access follows this look's sharing setting.");
        });
        bind("outfit_catalog", [this]
        {
            RPOutfitCatalog::openMyUploads(mHostedCode);
        });
        bind("outfit_copy_code", [this]
        {
            if (!validCode(mHostedCode)) return;
            const auto code = utf8str_to_wstring(mHostedCode);
            LLClipboard::instance().copyToClipboard(code, 0, static_cast<S32>(code.size()));
            status("Outfit code copied.");
        });
        for (std::size_t i = 0; i < sections.size(); ++i)
        {
            const std::string value = sections[i].second;
            getChild<LLButton>("style_" + std::to_string(i))->setClickedCallback([this, value](LLUICtrl*, const LLSD&) { mSection = value; });
        }
        for (const auto* audience : {"private", "friends", "public"})
        {
            const std::string value = audience;
            getChild<LLButton>("aud_" + value)->setClickedCallback([this, value](LLUICtrl*, const LLSD&)
            {
                if (value != "private" && getChild<LLComboBox>("metadata_maturity")->getValue().asString() != "general")
                { status("Moderate and Adult looks stay private for now."); return; }
                mAudience = value; updateShare();
            });
        }
        getChild<LLCheckBoxCtrl>("outfit_free")->setCommitCallback([this](LLUICtrl*, const LLSD& value)
        {
            if (auto* piece = selected(); piece && piece->link.starts_with("https://marketplace.secondlife.com/p/"))
                piece->free = value.asBoolean();
        });
        getChild<LLCheckBoxCtrl>("outfit_consent")->setCommitCallback([this](LLUICtrl*, const LLSD&) { updateShare(); });
        getChild<LLLineEditor>("outfit_url")->setCommitCallback([this](LLUICtrl*, const LLSD&) { linkPiece(); });
        mAudience = "private";
        return true;
    }

    void onOpen(const LLSD& key) override
    {
        LLFloater::onOpen(key);
        const bool worn = key.asUUID().isNull();
        const auto folder = worn ? LLAppearanceMgr::instance().getCOF() : key.asUUID();
        if (mFolder == folder && mSession == gAgent.getSessionID() && mFolder.notNull())
        {
            requestOutfit();
            return;
        }
        mWorn = worn;
        mFolder = folder;
        mAccount = gAgent.getID();
        mSession = gAgent.getSessionID();
        ++mPhotoTicket; ++mFrameTicket;
        mPhoto.clear();
        mPhotoImage = nullptr;
        mPhotoTexture = nullptr;
        mPhotoRaw = nullptr;
        mUsedPhoto = false;
        mFrames.clear();
        mFrameTextures.clear();
        mFrameRaws.clear();
        mFrameSizes.clear();
        mSpin = LLSD();
        mHostedPhoto.clear();
        mHostedDigest.clear();
        mHostedLink.clear();
        mHostedCode.clear();
        ++mPublishTicket;
        mPublishing = false;
        mPublishAfterCapture.clear();
        mGalleryTexture = nullptr;
        mTriedSavedPhoto = false;
        mFolderRequested = false;
        mCofVersion = -1;
        getChild<LLLineEditor>("outfit_title")->clear();
        getChild<LLLineEditor>("outfit_url")->clear();
        mPieces.clear();
        mOrder.clear();
        mListScroll = 0;
        for(const auto* field:{"metadata_body_fit","metadata_occasion","metadata_season","metadata_tags"})getChild<LLLineEditor>(field)->clear();
        getChild<LLComboBox>("metadata_presentation")->setCurrentByIndex(0);
        getChild<LLComboBox>("metadata_maturity")->setCurrentByIndex(0);
        getChild<LLPanel>("metadata_panel")->setVisible(false);
        mSelected.setNull();
        // Nothing uploads until you agree; new looks start private.
        mAudience = "private";
        mSection = "other";
        getChild<LLCheckBoxCtrl>("outfit_consent")->setValue(false);
        updateShare();
        status(worn ? "Your pieces are found from what you're wearing now." : "Your pieces are found from this saved outfit.");
        requestOutfit();
    }

    void draw() override
    {
        clearScrollBars();
        if (isMinimized()) { LLFloater::draw(); return; }
        const auto now = LLFrameTimer::getElapsedSeconds();
        if (mLoading && now >= mNextPoll && mSession == gAgent.getSessionID()) loadPieces();
        // What you are wearing changes as you change: keep the list current.
        if (mWorn && !mLoading && now >= mNextPoll && mSession == gAgent.getSessionID())
        {
            mNextPoll = now + 1.;
            const auto* cof = gInventory.getCategory(mFolder);
            if (cof && cof->getVersion() != mCofVersion) requestOutfit();
        }
        if (now >= mNextSourceSearch) { mNextSourceSearch = now + .5; searchSources(); }
        if (mGalleryTexture.notNull() && now >= mNextPhotoPoll)
        {
            mNextPhotoPoll = now + 0.25;
            updateSavedPhoto();
        }
        if (!mFrames.empty() && !mDragging && now >= mNextTurn && now >= mTurnPausedUntil)
        {
            mNextTurn = now + .11;
            mFrame = (mFrame + 1) % S32(mFrames.size());
        }
        place();
        drawChrome();
        LLFloater::draw();
        drawContent();
    }

    void onClose(bool quitting) override
    {
        ++mPhotoTicket; ++mPublishTicket; ++mFrameTicket; mPublishing=false; mGalleryTexture=nullptr; mPublishAfterCapture.clear();
        LLAeloScrollFloater::onClose(quitting);
    }

    bool handleMouseDown(S32 x, S32 y, MASK mask) override
    {
        if (isMinimized() || overlay(x, y)) return LLAeloScrollFloater::handleMouseDown(x, y, mask);
        if (grabScrollBar(x, y)) return true;
        if (mListBox.pointInRect(x, y))
        {
            LLAeloScrollFloater::handleMouseDown(x, y, mask);
            const S32 index = (mListBox.mTop - y + mListScroll) / row;
            if (index >= 0 && index < S32(mOrder.size()))
            {
                const auto id = mOrder[index];
                auto& piece = mPieces[id];
                if (switchBox(index).pointInRect(x, y)) piece.included = !piece.included;
                else
                {
                    mSelected = mSelected == id ? LLUUID::null : id;
                    getChild<LLLineEditor>("outfit_url")->setText(mSelected.notNull() ? piece.link : std::string());
                    getChild<LLCheckBoxCtrl>("outfit_free")->setValue(piece.free);
                }
            }
            return true;
        }
        if (mStageBox.pointInRect(x, y) && !mFrames.empty())
        {
            LLAeloScrollFloater::handleMouseDown(x, y, mask);
            mDragging = true; mDragX = x; mTurnPausedUntil = LLFrameTimer::getElapsedSeconds() + 5.;
            gFocusMgr.setMouseCapture(this);
            return true;
        }
        return LLAeloScrollFloater::handleMouseDown(x, y, mask);
    }
    void onMouseCaptureLost() override
    {
        mDragging = false;
        LLAeloScrollFloater::onMouseCaptureLost();
    }
    bool handleHover(S32 x, S32 y, MASK mask) override
    {
        if (isScrolling()) return LLAeloScrollFloater::handleHover(x, y, mask);
        if (mDragging && hasMouseCapture())
        {
            if (std::abs(x - mDragX) >= 8 && !mFrames.empty())
            {
                const S32 count = S32(mFrames.size());
                mFrame = ((mFrame + (mDragX - x) / 8) % count + count) % count;
                mDragX = x; mTurnPausedUntil = LLFrameTimer::getElapsedSeconds() + 5.;
            }
            getWindow()->setCursor(UI_CURSOR_HAND);
            return true;
        }
        const bool handled = LLAeloScrollFloater::handleHover(x, y, mask);
        if (!overlay(x, y) && ((mStageBox.pointInRect(x, y) && !mFrames.empty()) || mListBox.pointInRect(x, y)))
            getWindow()->setCursor(UI_CURSOR_HAND);
        return handled;
    }
    bool handleMouseUp(S32 x, S32 y, MASK mask) override
    {
        if (mDragging) { mDragging = false; if (hasMouseCapture()) gFocusMgr.setMouseCapture(nullptr); return true; }
        return LLAeloScrollFloater::handleMouseUp(x, y, mask);
    }
    bool handleScrollWheel(S32 x, S32 y, S32 clicks) override
    {
        if (isScrolling()) return true;
        LLRect view = mListBox;
        view.mRight += 14;
        if (view.pointInRect(x, y) && !overlay(x, y))
        {
            mListScroll = llclamp(mListScroll + clicks * row, 0, llmax(0, S32(mOrder.size()) * row - mListBox.getHeight()));
            return true;
        }
        return LLFloater::handleScrollWheel(x, y, clicks);
    }

private:
    static constexpr S32 row = 50;
    static constexpr std::array<std::pair<const char*, const char*>, 6> sections{{
        {"Emo", "emo"}, {"Gothic", "gothic"}, {"Cute", "cute"}, {"Kawaii", "kawaii"}, {"Streetwear", "streetwear"}, {"Other", "other"}}};

    void status(const std::string& value) { getChild<LLTextBox>("outfit_status")->setText(value); }

    bool overlay(S32 x, S32 y)
    {
        auto* panel = getChild<LLPanel>("metadata_panel");
        return panel->getVisible() && panel->getRect().pointInRect(x, y);
    }
    LLRect switchBox(S32 index) const
    {
        const S32 top = mListBox.mTop - index * row + mListScroll;
        return LLRect(mListBox.mRight - 40, top - 14, mListBox.mRight, top - 36);
    }

    void updateShare()
    {
        const bool general=getChild<LLComboBox>("metadata_maturity")->getValue().asString()=="general";
        if (!general) mAudience = "private";
        const bool consent = getChild<LLCheckBoxCtrl>("outfit_consent")->getValue().asBoolean();
        const bool picture = !mHostedPhoto.empty() || gSavedSettings.getBOOL("AeloOutfitSpinCards");
        getChild<LLButton>("outfit_publish")->setEnabled(picture && !mPublishing && consent);
        getChild<LLButton>("outfit_secondary")->setEnabled(picture && !mPublishing && consent);
        getChild<LLButton>("outfit_copy_link")->setEnabled(!mHostedLink.empty());
        getChild<LLButton>("outfit_copy_code")->setEnabled(validCode(mHostedCode));
        getChild<LLButton>("outfit_save")->setEnabled(!mPhoto.empty());
    }

    // Records your look's 360-degree turn in the recorder, which shows you
    // live in 3D with pose and light. Then, if asked, publishes.
    void record(bool thenPublish)
    {
        if (!gSavedSettings.getBOOL("AeloOutfitSpinCards")) { status("Turn on 360\xC2\xB0 outfit cards in Preferences to record a turn."); return; }
        const auto handle = getHandle(); const auto session = mSession;
        mPublishAfterCapture = thenPublish ? mPendingAudience : std::string();
        RPOutfitCards::openCapture(mWorn ? LLUUID::null : mFolder, [handle, session](const LLSD& spin, const LLPointer<LLImageRaw>& raw)
        {
            auto* self = dynamic_cast<Floater*>(handle.get());
            if (!self || self->mSession != session || session != gAgent.getSessionID()) return;
            const auto main = LL::WorkQueue::getInstance("mainloop"), worker = LL::WorkQueue::getInstance("General");
            if (!main || !worker) return;
            const auto ticket = ++self->mPhotoTicket;
            // Plain copies for the worker thread: the first frames, as fallbacks.
            std::vector<std::string> firstFrames;
            for (S32 i = 0; i < spin["frames"].size() && i < 4; ++i) firstFrames.push_back(spin["frames"][i].asString());
            main->postTo(worker, [raw, firstFrames]
            {
                // The first frame of the turn is the picture; if it can't be
                // prepared, try the next frames before giving up.
                auto photo = preparePhoto(raw);
                for (std::size_t i = 0; photo.encoded.empty() && i < firstFrames.size(); ++i)
                    photo = preparePhoto(decodeFrame(firstFrames[i]));
                return photo;
            }, [handle, session, ticket, spin](const Photo& photo)
            {
                auto* current = dynamic_cast<Floater*>(handle.get());
                if (!current || current->mSession != session || session != gAgent.getSessionID() || current->mPhotoTicket != ticket) return;
                if (photo.encoded.empty())
                {
                    current->mPublishAfterCapture.clear();
                    current->status("Your turn was recorded but its picture couldn't be prepared. Record again, or try Draft quality.");
                    return;
                }
                const auto audience = current->mPublishAfterCapture;
                current->mPublishAfterCapture.clear();
                current->showPhoto(photo); current->mSpin = spin; current->mUsedPhoto = false;
                current->loadFrames();
                // You already agreed to upload when you chose Publish.
                if (!audience.empty()) { current->getChild<LLCheckBoxCtrl>("outfit_consent")->setValue(true); current->publish(audience); }
                else current->status("Your 360\xC2\xB0 turn is ready. Drag it to look around.");
            });
        });
        status(thenPublish ? "Record your 360\xC2\xB0 turn in the recorder. Publishing continues right after." :
            "Set your pose and light in the recorder, then record your 360\xC2\xB0 turn.");
    }

    void loadFrames()
    {
        mFrames.clear(); mFrameTextures.clear(); mFrameRaws.clear(); mFrameSizes.clear(); mFrame = 0;
        std::vector<std::string> encoded;
        for (const auto& frame : llsd::inArray(mSpin["frames"])) encoded.push_back(frame.asString());
        if (encoded.empty() || encoded.size() > 48) return;
        const auto main = LL::WorkQueue::getInstance("mainloop"), worker = LL::WorkQueue::getInstance("General");
        if (!main || !worker) return;
        const auto handle = getHandle(); const auto ticket = ++mFrameTicket;
        main->postTo(worker, [encoded]
        {
            std::vector<LLPointer<LLImageRaw>> raws;
            for (const auto& frame : encoded) raws.push_back(decodeFrame(frame));
            return raws;
        }, [handle, ticket](const std::vector<LLPointer<LLImageRaw>>& raws)
        {
            auto* self = dynamic_cast<Floater*>(handle.get());
            if (!self || self->mFrameTicket != ticket || !gGLManager.mInited) return;
            std::vector<LLUIImagePtr> frames;
            std::vector<LLPointer<LLViewerTexture>> textures;
            std::vector<LLPointer<LLImageRaw>> pixels;
            std::vector<std::pair<S32, S32>> sizes;
            for (const auto& raw : raws)
            {
                if (raw.isNull() || raw->isBufferInvalid()) continue;
                const auto square = powerOfTwo(raw);
                if (square.isNull()) continue;
                auto texture = LLViewerTextureManager::getLocalTexture(square.get(), false);
                if (!texture || !texture->hasGLTexture()) continue;
                texture->setAddressMode(LLTexUnit::TAM_CLAMP); texture->setFilteringOption(LLTexUnit::TFO_BILINEAR);
                frames.push_back(new LLUIImage("aelo-outfit-turn", texture.get()));
                textures.push_back(texture);
                pixels.push_back(square);
                sizes.emplace_back(raw->getWidth(), raw->getHeight());
            }
            if (frames.empty()) self->status("Your turn couldn't be shown here, but its picture is ready to publish.");
            self->mFrames = std::move(frames);
            self->mFrameTextures = std::move(textures);
            self->mFrameRaws = std::move(pixels);
            self->mFrameSizes = std::move(sizes);
        });
    }

    void requestOutfit()
    {
        mRequestedItems.clear();
        mFolderRequested = false;
        mLoadUntil = LLFrameTimer::getElapsedSeconds() + 20.0;
        mLoading = true;
        loadPieces();
    }

    void loadPieces()
    {
        const auto now = LLFrameTimer::getElapsedSeconds();
        mNextPoll = now + 0.35;
        auto* category = gInventory.getCategory(mFolder);
        const auto expected = mWorn ? LLFolderType::FT_CURRENT_OUTFIT : LLFolderType::FT_OUTFIT;
        if (mAccount != gAgent.getID() || mFolder.isNull() ||
            (category && (category->getOwnerID() != mAccount || category->getPreferredType() != expected)))
        {
            mLoading = false;
            status("Open Share your look from the catalog or from one of your saved outfits.");
            return;
        }
        if (!category)
        {
            mLoading = now < mLoadUntil;
            status(mLoading ? "Finding what you're wearing\xE2\x80\xA6" : "Your outfit is unavailable right now. Try Refresh.");
            return;
        }
        mCofVersion = category->getVersion();
        auto* title = getChild<LLLineEditor>("outfit_title");
        if (title->getText().empty())
        {
            const auto* base = mWorn ? gInventory.getCategory(LLAppearanceMgr::instance().getBaseOutfitUUID()) : category;
            title->setText(base ? base->getName() : std::string("My look"));
        }
        const bool complete = gInventory.isCategoryComplete(mFolder);
        if (!complete && !mFolderRequested) mFolderRequested = category->fetch();
        LLInventoryModel::cat_array_t* folders = nullptr;
        LLInventoryModel::item_array_t* items = nullptr;
        gInventory.getDirectDescendentsOf(mFolder, folders, items);
        bool missing = !complete;
        uuid_vec_t fetch;
        std::set<LLUUID> current;
        LLUUID photo = category->getThumbnailUUID();
        if (items)
            for (const auto& link : *items)
            {
                if (!link || link->getActualType() == LLAssetType::AT_LINK_FOLDER) continue;
                const auto* item = gInventory.getItem(link->getLinkedUUID());
                if (!item || !item->isFinished())
                {
                    missing = true;
                    if (mRequestedItems.insert(link->getLinkedUUID()).second) fetch.push_back(link->getLinkedUUID());
                    continue;
                }
                const auto type = item->getType();
                if (type == LLAssetType::AT_TEXTURE && photo.isNull()) photo = item->getAssetUUID();
                if (type != LLAssetType::AT_CLOTHING && type != LLAssetType::AT_OBJECT && type != LLAssetType::AT_BODYPART) continue;
                current.insert(item->getUUID());
                if (mPieces.contains(item->getUUID()) || mPieces.size() >= 100) continue;
                const auto& perm = item->getPermissions();
                Piece piece{item->getName(), {}, item->getCreatorUUID(),
                    !perm.allowCopyBy(mAccount) || !perm.allowModifyBy(mAccount)};
                // Body parts (shape, skin, eyes) are usually left out.
                piece.included = type != LLAssetType::AT_BODYPART;
                piece.bodyPart = type == LLAssetType::AT_BODYPART;
                mPieces.emplace(item->getUUID(), piece);
                mOrder.push_back(item->getUUID());
                if(item->getCreatorUUID().notNull())
                {
                    const auto handle=getHandle();const auto session=mSession;const auto itemID=item->getUUID();
                    LLAvatarNameCache::get(item->getCreatorUUID(),[handle,session,itemID](const LLUUID&,const LLAvatarName& name)
                    {
                        auto* self=dynamic_cast<Floater*>(handle.get());
                        if(!self||self->mSession!=session||session!=gAgent.getSessionID())return;
                        if(auto found=self->mPieces.find(itemID);found!=self->mPieces.end())found->second.creatorName=name.getDisplayName();
                    });
                }
            }
        if (!missing)
            for (auto entry = mPieces.begin(); entry != mPieces.end();)
            {
                if (current.contains(entry->first)) { ++entry; continue; }
                std::erase(mOrder, entry->first);
                if (mSelected == entry->first) mSelected.setNull();
                entry = mPieces.erase(entry);
            }
        // Body parts last, the clothes you chose first.
        std::stable_sort(mOrder.begin(), mOrder.end(), [this](const LLUUID& a, const LLUUID& b) { return !mPieces[a].bodyPart && mPieces[b].bodyPart; });
        if (!fetch.empty()) LLInventoryFetchItemsObserver(fetch).startFetch();
        if (!mWorn && photo.notNull() && mPhoto.empty() && !mTriedSavedPhoto)
        {
            mTriedSavedPhoto = true;
            mGalleryTexture = LLViewerTextureManager::getFetchedTexture(photo);
            if (mGalleryTexture.notNull())
            {
                mGalleryTexture->forceToSaveRawImage(1, 35.f);
                mGalleryTexture->addTextureStats(262144.f);
                mSavedPhotoUntil = now + 25.0;
            }
        }
        mLoading = missing && now < mLoadUntil;
        if (!mLoading && missing) status("Some pieces are still loading. Choose Refresh to try again.");
    }

    // Where each piece is from: a Marketplace link in its description or a
    // neighbour's, or the store landmark that came in the same folder.
    // Otherwise the piece shows who made it.
    void searchSources()
    {
        int budget = 4;
        for (const auto& id : mOrder)
        {
            auto& piece = mPieces[id];
            if (piece.searched || !piece.link.empty() || budget <= 0) continue;
            --budget;
            const auto* item = gInventory.getItem(id);
            if (!item) continue;
            if (auto url = marketplaceIn(item->getDescription()); !url.empty()) { piece.link = url; piece.found = true; piece.searched = true; continue; }
            LLUUID folder = item->getParentUUID();
            bool waiting = false, done = false;
            for (int depth = 0; depth < 2 && folder.notNull() && !done; ++depth)
            {
                auto* parent = gInventory.getCategory(folder);
                // Stop at system folders like Clothing or Objects: their other contents are unrelated.
                if (!parent || folder == gInventory.getRootFolderID() || parent->getPreferredType() != LLFolderType::FT_NONE) break;
                if (!gInventory.isCategoryComplete(folder)) { parent->fetch(); waiting = true; break; }
                LLInventoryModel::cat_array_t* subfolders = nullptr;
                LLInventoryModel::item_array_t* siblings = nullptr;
                gInventory.getDirectDescendentsOf(folder, subfolders, siblings);
                if (siblings)
                {
                    for (const auto& sibling : *siblings)
                        if (sibling) if (auto url = marketplaceIn(sibling->getDescription()); !url.empty()) { piece.link = url; piece.found = true; done = true; break; }
                    if (!done)
                        for (const auto& sibling : *siblings)
                            if (sibling && sibling->getType() == LLAssetType::AT_LANDMARK) { loadLandmark(id, sibling->getAssetUUID()); done = true; break; }
                }
                folder = parent->getParentUUID();
            }
            piece.searched = !waiting || ++piece.tries >= 6;
        }
    }

    void loadLandmark(const LLUUID& itemID, const LLUUID& asset)
    {
        const auto handle = getHandle(); const auto session = mSession;
        mPieces[itemID].looking = true;
        auto* landmark = gLandmarkList.getAsset(asset, [handle, session, itemID](LLLandmark* loaded)
        {
            auto* self = dynamic_cast<Floater*>(handle.get());
            if (self && self->mSession == session && loaded) self->landmarkLoaded(itemID, loaded);
        });
        LLVector3d position;
        if (landmark && landmark->getGlobalPos(position)) landmarkLoaded(itemID, landmark);
    }

    void landmarkLoaded(const LLUUID& itemID, LLLandmark* landmark)
    {
        LLVector3d position;
        if (!landmark->getGlobalPos(position) || position.isExactlyZero()) { mPieces[itemID].looking = false; return; }
        const auto handle = getHandle(); const auto session = mSession;
        LLLandmarkActions::getSLURLfromPosGlobal(position, [handle, session, itemID](std::string& slurl)
        {
            auto* self = dynamic_cast<Floater*>(handle.get());
            if (!self || self->mSession != session) return;
            const auto found = self->mPieces.find(itemID);
            if (found == self->mPieces.end()) return;
            found->second.looking = false;
            if (found->second.link.empty() && storeLink(slurl)) { found->second.link = slurl; found->second.found = true; }
        }, true);
    }

    Piece* selected()
    {
        if (mSelected.isNull()) return nullptr;
        const auto piece = mPieces.find(mSelected);
        return piece == mPieces.end() ? nullptr : &piece->second;
    }

    void linkPiece()
    {
        auto* piece = selected();
        if (!piece) { status("Choose a piece first."); return; }
        auto url = getChild<LLLineEditor>("outfit_url")->getText();
        LLStringUtil::trim(url);
        if (url.empty()) { status("Paste a Marketplace link or an in-world store's map link."); return; }
        if (!storeLink(url)) { status("Use a Marketplace link or a maps.secondlife.com link for the store."); return; }
        piece->link = std::move(url);
        piece->free = false;
        piece->found = false;
        getChild<LLCheckBoxCtrl>("outfit_free")->setValue(false);
        status("Store link saved for " + piece->name + ".");
    }

    void showPhoto(const Photo& photo)
    {
        mSpin = LLSD(); mFrames.clear(); mFrameTextures.clear(); mFrameRaws.clear(); mFrameSizes.clear(); ++mFrameTicket;
        const auto square = powerOfTwo(photo.pixels);
        auto texture = square.notNull() ? LLViewerTextureManager::getLocalTexture(square.get(), false) : LLPointer<LLViewerTexture>{};
        if (!texture) { status("Choose a smaller picture."); return; }
        mPhotoTexture = texture;
        mPhotoRaw = square;
        mPhotoSize = {photo.pixels->getWidth(), photo.pixels->getHeight()};
        mPhoto = photo.encoded;
        mHostedPhoto = photo.hosted;
        mHostedDigest = photo.hostedDigest;
        getChild<LLCheckBoxCtrl>("outfit_consent")->setValue(false);
        mPhotoImage = new LLUIImage("aelo-outfit-photo", texture.get());
        updateShare();
        status("Picture ready.");
    }

    void updateSavedPhoto()
    {
        if (mSession != gAgent.getSessionID() || mGalleryTexture->isMissingAsset() ||
            LLFrameTimer::getElapsedSeconds() >= mSavedPhotoUntil)
        {
            mGalleryTexture = nullptr;
            return;
        }
        auto* raw = mGalleryTexture->getSavedRawImage();
        if (!raw || raw->isBufferInvalid()) return;
        const auto main = LL::WorkQueue::getInstance("mainloop");
        const auto worker = LL::WorkQueue::getInstance("General");
        if (!main || !worker) return;
        const auto handle = getHandle();
        const auto ticket = ++mPhotoTicket;
        auto copy = raw->duplicate();
        mGalleryTexture = nullptr;
        main->postTo(worker, [copy] { return preparePhoto(copy); }, [handle, ticket](const Photo& photo)
        {
            auto* owner = dynamic_cast<Floater*>(handle.get());
            if (!owner || ticket != owner->mPhotoTicket || owner->mSession != gAgent.getSessionID() || photo.encoded.empty()) return;
            owner->showPhoto(photo);
        });
    }

    void choosePhoto()
    {
        const auto handle = getHandle();
        LLFilePickerReplyThread::startPicker([handle](const std::vector<std::string>& paths, auto, auto)
        {
            auto* owner = dynamic_cast<Floater*>(handle.get());
            if (!owner || paths.empty() || owner->mAccount != gAgent.getID()) return;
            const auto main = LL::WorkQueue::getInstance("mainloop");
            const auto worker = LL::WorkQueue::getInstance("General");
            if (!main || !worker) return;
            const auto ticket = ++owner->mPhotoTicket;
            owner->mGalleryTexture = nullptr;
            owner->mTriedSavedPhoto = true;
            owner->status("Opening your picture\xE2\x80\xA6");
            main->postTo(worker, [path = paths.front()] { return readPhoto(path); }, [handle, ticket](const Photo& photo)
            {
                auto* floater = dynamic_cast<Floater*>(handle.get());
                if (!floater || ticket != floater->mPhotoTicket || floater->mAccount != gAgent.getID()) return;
                if (photo.pixels.isNull() || photo.encoded.empty()) { floater->status("Choose a readable PNG up to 4096 pixels per side and 16 MB."); return; }
                floater->showPhoto(photo);
                floater->mUsedPhoto = true;
            });
        }, LLFilePicker::FFLOAD_IMAGE, false);
    }

    bool selectedPieces(std::vector<Piece>& included)
    {
        for (const auto& id : mOrder)
        {
            const auto piece = mPieces.find(id);
            if (piece == mPieces.end() || !piece->second.included) continue;
            if (included.size() >= 100) { status("A look can show up to 100 pieces."); return false; }
            auto entry = piece->second;
            LLAvatarName creator;
            if (LLAvatarNameCache::get(entry.creator, &creator)) entry.creatorName = creator.getDisplayName();
            included.push_back(std::move(entry));
        }
        return true;
    }

    void publish(const std::string& audience)
    {
        if (mPublishing || mAccount != gAgent.getID()) return;
        const auto token = AurexaShopAccount::token();
        const auto base = AurexaShopAPI::endpoint();
        if (token.empty() || base.empty())
        {
            status("Sign in to the catalog to share your look, then come back and choose Publish.");
            RPOutfitCatalog::openSignIn();
            return;
        }
        if (!getChild<LLCheckBoxCtrl>("outfit_consent")->getValue().asBoolean())
        {
            status("Tick the upload box first so your pictures and piece list can be uploaded.");
            return;
        }
        auto title = getChild<LLLineEditor>("outfit_title")->getText();
        LLStringUtil::trim(title);
        if (title.empty()) { status("Give your look a name first."); return; }
        // Publishing records a smooth 360-degree turn first, so others see it in 3D.
        if (!mSpin.isMap() && !mUsedPhoto && gSavedSettings.getBOOL("AeloOutfitSpinCards"))
        {
            mPendingAudience = audience;
            record(true);
            return;
        }
        if (mHostedPhoto.empty()) { status("Add a picture of your look first: record a 360\xC2\xB0 turn or use a photo."); return; }
        std::vector<Piece> included;
        if (!selectedPieces(included)) return;
        LLSD body;
        body["title"] = title;
        body["layout"] = "lookbook";
        body["style"] = mSection;
        body["audience"] = audience;
        body["days"] = 30;
        body["listed"] = audience == "public";
        body["consent"] = true;
        LLAvatarName publisher;
        if (LLAvatarNameCache::get(gAgent.getID(), &publisher)) body["publisher"] = publisher.getDisplayName();
        body["maturity"] = getChild<LLComboBox>("metadata_maturity")->getValue();
        if(body["maturity"].asString()!="general") { body["audience"]="private";body["listed"]=false; }
        body["body_fit"]=getChild<LLLineEditor>("metadata_body_fit")->getText();
        body["presentation"]=getChild<LLComboBox>("metadata_presentation")->getValue();
        body["occasion"]=getChild<LLLineEditor>("metadata_occasion")->getText();
        body["season"]=getChild<LLLineEditor>("metadata_season")->getText();
        body["tags"]=LLSD::emptyArray();
        std::istringstream tags(getChild<LLLineEditor>("metadata_tags")->getText());
        std::string tag;
        while(std::getline(tags,tag,',')&&body["tags"].size()<16)
        { LLStringUtil::trim(tag);if(!tag.empty())body["tags"].append(utf8str_truncate(tag,32)); }
        if (mSpin.isMap()) body["spin"] = mSpin;
        body["pieces"] = LLSD::emptyArray();
        for (const auto& piece : included)
        {
            LLSD row;
            row["name"] = utf8str_truncate(piece.name, 160);
            // When no store was found, the creator's name is how people find the piece.
            row["creator"] = utf8str_truncate(piece.creatorName, 80);
            row["url"] = piece.link;
            row["free"] = piece.free;
            body["pieces"].append(row);
        }
        std::ostringstream fingerprint;
        LLSDSerialize::toNotation(body, fingerprint);
        body["request"] = AurexaShopAPI::sha256(mHostedDigest + fingerprint.str()).substr(0, 32);
        body["photo"] = mHostedPhoto;
        const auto handle = getHandle();
        const auto ticket = ++mPublishTicket;
        const auto session = gAgent.getSessionID();
        mPublishing = true;
        updateShare();
        status(audience == "public" ? "Publishing your look\xE2\x80\xA6" : "Saving your look\xE2\x80\xA6");
        AurexaShopAPI::request(base, "/v1/outfits/publish", token, body, [handle, ticket, session](const LLSD& result)
        {
            auto* self = dynamic_cast<Floater*>(handle.get());
            if (!self || ticket != self->mPublishTicket || session != gAgent.getSessionID()) return;
            self->mPublishing = false;
            const auto code = result["card"]["code"].asString();
            if (validCode(code))
            {
                self->mHostedCode = code;
                self->mHostedLink = RPOutfitCatalog::Policy::viewerLink(code);
                self->getChild<LLCheckBoxCtrl>("outfit_consent")->setValue(false);
                const auto& card=result["card"];
                const auto visibility=RPOutfitCatalog::Policy::visibility(card["audience"].asString(),card["review"].asString(),card["listed"].asBoolean());
                self->status("Upload succeeded · Code "+code+" · "+visibility+". Choose View in My uploads to see it.");
            }
            else
            {
                const auto error = result["error"].asString();
                const auto http = result["http_status"].asInteger();
                if (http == 413) self->status("The catalog server rejected the picture upload. Try again after the service is updated.");
                else if (http == 404) self->status("Sharing looks is unavailable on this account server. You can still save the image.");
                else self->status(error.empty() ? "Couldn't share your look. Save the image or try again." : error);
            }
            self->updateShare();
        });
    }

    void save()
    {
        if (mPhoto.empty() || mAccount != gAgent.getID()) return;
        auto title = getChild<LLLineEditor>("outfit_title")->getText();
        LLStringUtil::trim(title);
        if (title.empty()) { status("Give your look a name first."); return; }
        std::vector<Piece> included;
        if (!selectedPieces(included)) return;
        const auto palette = AurexaThemePalette::current();
        const std::string style = "lookbook";
        const auto handle = getHandle();
        LLFilePickerReplyThread::startPicker([handle, included, title, photo = mPhoto, palette, style]
            (const std::vector<std::string>& paths, auto, auto)
        {
            if (paths.empty()) return;
            const auto main = LL::WorkQueue::getInstance("mainloop");
            const auto worker = LL::WorkQueue::getInstance("General");
            if (!main || !worker) return;
            main->postTo(worker, [path = paths.front(), included, title, photo, palette, style]
            {
                auto file = fsyspath(path);
                if (file.extension() != ".svg") file += ".svg";
                const auto contents = svg(title, photo, included, style, /*transparent*/ false, palette.surface, palette.text, palette.accent);
                llofstream output(file, std::ios::binary);
                output.write(contents.data(), static_cast<std::streamsize>(contents.size()));
                output.close();
                return static_cast<bool>(output);
            }, [handle](bool ok)
            {
                if (auto* floater = dynamic_cast<Floater*>(handle.get())) floater->status(ok ? "Look image saved." : "Could not write the image.");
            });
        }, LLFilePicker::FFSAVE_ALL, "aelo-outfit.svg");
    }

    // ---- Layout and drawing --------------------------------------------------
    void put(const char* name, const LLRect& box)
    {
        auto* view = getChildView(name);
        if (view->getRect() != box) view->setShape(box);
    }

    void place()
    {
        const S32 W = getRect().getWidth(), H = getRect().getHeight();
        const S32 rx0 = 492, rx1 = W - 22, mid = (rx0 + rx1) / 2;
        if (auto* close = findChild<LLButton>("llfloater_close_btn")) { const LLRect box(W - 44, H - 18, W - 16, H - 46); if (close->getRect() != box) close->setShape(box); }
        put("outfit_back", LLRect(14, H - 14, 50, H - 50));
        // Left: the turn view and how to make it
        mStageBox = LLRect(1, H - 65, 470, 150);
        const bool spin = gSavedSettings.getBOOL("AeloOutfitSpinCards");
        const S32 recordW = AeloRPDraw::textWidth(mSpin.isMap() ? "Record again" : "Record 360\xC2\xB0 turn", true) + 30;
        put("outfit_capture", LLRect(22, 136, 22 + recordW, 100));
        const S32 after = spin ? 22 + recordW + 8 : 22;
        const S32 photoW = AeloRPDraw::textWidth("Use a photo", false) + 28;
        put("outfit_photo", LLRect(after, 136, after + photoW, 100));
        put("outfit_photo_studio", LLRect(after + photoW + 8, 136, llmin(448, after + photoW + 8 + AeloRPDraw::textWidth("Photo Studio", false) + 28), 100));
        put("outfit_save", LLRect(22, 84, 22 + AeloRPDraw::textWidth("Save as image\xE2\x80\xA6", false) + 28, 52));
        put("metadata_panel", LLRect(84, H - 80, 386, H - 565));
        // Right: pieces
        put("outfit_load", LLRect(rx1 - 34, H - 76, rx1, H - 106));
        const S32 listBottom = 380;
        mListBox = LLRect(rx0, H - 124, rx1, listBottom);
        mListScroll = llclamp(mListScroll, 0, llmax(0, S32(mOrder.size()) * row - mListBox.getHeight()));
        auto* piece = selected();
        const bool editing = piece != nullptr;
        for (const auto* name : {"outfit_url", "outfit_store", "outfit_clear_store"}) getChildView(name)->setVisible(editing);
        put("outfit_url", LLRect(rx0, listBottom - 10, rx1 - 190, listBottom - 40));
        put("outfit_store", LLRect(rx1 - 182, listBottom - 8, rx1 - 92, listBottom - 42));
        put("outfit_clear_store", LLRect(rx1 - 84, listBottom - 8, rx1, listBottom - 42));
        getChildView("outfit_free")->setVisible(editing && piece->link.starts_with("https://marketplace.secondlife.com/p/"));
        put("outfit_free", LLRect(rx0, listBottom - 46, rx0 + 300, listBottom - 68));
        // Name, style and who sees it
        const S32 top = 300;
        put("outfit_title", LLRect(rx0, top - 12, mid - 12, top - 50));
        // Six styles in two rows of three, so they fit at any window width.
        const S32 chipW = (rx1 - (mid + 4) - 12) / 3;
        for (std::size_t i = 0; i < sections.size(); ++i)
        {
            const S32 x = mid + 4 + S32(i % 3) * (chipW + 6), y = top - 14 - S32(i / 3) * 34;
            put(("style_" + std::to_string(i)).c_str(), LLRect(x, y, x + chipW, y - 30));
        }
        const S32 segW = (rx1 - rx0 - 16) / 3;
        const std::array<const char*, 3> segs{"aud_private", "aud_friends", "aud_public"};
        for (S32 i = 0; i < 3; ++i) put(segs[i], LLRect(rx0 + i * (segW + 8), top - 104, rx0 + i * (segW + 8) + segW, top - 152));
        // Footer
        put("outfit_consent", LLRect(rx0, 140, rx1, 116));
        put("outfit_status", LLRect(rx0, 112, rx1, 70));
        const bool shared = validCode(mHostedCode);
        const S32 publishW = AeloRPDraw::textWidth(publishLabel(), true) + 32;
        put("outfit_publish", LLRect(rx1 - publishW, 58, rx1, 22));
        getChildView("outfit_secondary")->setVisible(mAudience != "private");
        const S32 secondW = AeloRPDraw::textWidth("Save privately", false) + 28;
        put("outfit_secondary", LLRect(rx1 - publishW - 8 - secondW, 58, rx1 - publishW - 8, 22));
        getChildView("outfit_metadata")->setVisible(!shared);
        put("outfit_metadata", LLRect(rx0, 58, rx0 + AeloRPDraw::textWidth("More details\xE2\x80\xA6", false) + 28, 22));
        for (const auto* name : {"outfit_copy_link", "outfit_copy_code", "outfit_catalog"}) getChildView(name)->setVisible(shared);
        S32 bx = rx0;
        for (const auto& [name, label] : std::array<std::pair<const char*, const char*>, 3>{{
                 {"outfit_copy_link", "Copy link"}, {"outfit_copy_code", "Copy code"}, {"outfit_catalog", "View in My uploads"}}})
        {
            const S32 w = AeloRPDraw::textWidth(label, false) + 26;
            put(name, LLRect(bx, 58, bx + w, 22));
            bx += w + 8;
        }
    }

    std::string publishLabel() const
    {
        return mAudience == "public" ? "Publish" : mAudience == "friends" ? "Create share link" : "Save to my uploads";
    }

    void drawChrome()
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
        gl_rect_2d(1, H - 64, W - 1, H - 65, c.text % .08f);
        gl_rect_2d(470, H - 65, 471, 1, c.text % .08f);
        gl_rect_2d(1, H - 65, 470, 14, c.text % .03f);
        // Studio glow and a floor ring under the figure.
        const S32 cx = 235;
        AurexaProfileDraw::ellipse(LLRect(cx - 200, H - 150, cx + 200, 180), c.accent % .16f, c.accent % .02f);
        AurexaProfileDraw::ellipse(LLRect(cx - 130, 214, cx + 130, 174), c.accent % .18f, c.accent % .18f);
        LLRect hole(cx - 128, 212, cx + 128, 176);
        AurexaProfileDraw::ellipse(hole, c.surface % .9f, c.surface % .9f);
    }

    // Draws a picture fitted in the box. Sized from its own pixels; if its
    // texture lost its picture on the graphics card, it is rebuilt from them
    // (otherwise the viewer shows a flat grey stand-in).
    void drawImage(const LLUIImagePtr& image, LLViewerTexture* texture, const LLImageRaw* pixels, std::pair<S32, S32> size, const LLRect& box)
    {
        if (image.isNull()) return;
        if (texture && pixels && !pixels->isBufferInvalid() && !texture->hasGLTexture())
        {
            LL_WARNS("AeloOutfit") << "Rebuilding a look picture that lost its texture" << LL_ENDL;
            texture->createGLTexture(0, pixels);
        }
        const S32 iw = size.first > 1 ? size.first : image->getWidth();
        const S32 ih = size.second > 1 ? size.second : image->getHeight();
        if (iw <= 1 || ih <= 1) return;
        const F32 fit = llmin(F32(box.getWidth()) / iw, F32(box.getHeight()) / ih);
        const S32 w = ll_round(iw * fit), h = ll_round(ih * fit);
        const S32 x = box.mLeft + (box.getWidth() - w) / 2, y = box.mBottom + (box.getHeight() - h) / 2;
        image->draw(LLRect(x, y + h, x + w, y), LLColor4::white);
    }

    void drawContent()
    {
        const auto c = AeloRPDraw::colors();
        const S32 W = getRect().getWidth(), H = getRect().getHeight();
        const S32 rx0 = 492, rx1 = W - 22, mid = (rx0 + rx1) / 2;
        const LLColor4 glass(0.f, 0.f, 0.f, .45f);
        // Header
        {
            auto* back = getChild<LLButton>("outfit_back");
            const auto& b = back->getRect();
            if (AeloRPDraw::hovered(this, back)) AurexaProfileDraw::rounded(b, 8.f, c.text % .1f, c.text % .1f);
            AeloRPDraw::icon("path:15,6 9,12 15,18", LLRect(b.getCenterX() - 8, b.getCenterY() + 8, b.getCenterX() + 8, b.getCenterY() - 8), c.text, 2.f);
            AeloRPDraw::text("Share your look", 60, H - 32, c.text, true, 160, 0, false);
            if (auto* close = findChild<LLButton>("llfloater_close_btn"); close && close->getVisible())
            {
                const auto& cb = close->getRect();
                if (AeloRPDraw::hovered(this, close)) AurexaProfileDraw::rounded(cb, 8.f, c.text % .1f, c.text % .1f);
                AeloRPDraw::icon("close", LLRect(cb.getCenterX() - 8, cb.getCenterY() + 8, cb.getCenterX() + 8, cb.getCenterY() - 8), c.text, 2.f);
            }
            // Steps
            const bool lookDone = mSpin.isMap() || !mPhoto.empty();
            bool anyIncluded = false;
            for (const auto& [id, piece] : mPieces) anyIncluded = anyIncluded || piece.included;
            const bool piecesDone = anyIncluded && !mLoading;
            const bool shareDone = validCode(mHostedCode);
            const std::array<std::pair<const char*, bool>, 3> steps{{
                {"Your look", lookDone}, {"Pieces & where they're from", piecesDone}, {"Name & who sees it", shareDone}}};
            S32 x = 230;
            bool nowShown = false;
            for (std::size_t i = 0; i < steps.size(); ++i)
            {
                const bool done = steps[i].second;
                const bool now = !done && !nowShown;
                if (now) nowShown = true;
                const LLRect dot(x, H - 20, x + 24, H - 44);
                const LLColor4 fill = done ? c.bar % .22f : now ? c.accent : c.text % .08f;
                AurexaProfileDraw::ellipse(dot, fill);
                if (done) AeloRPDraw::icon("path:6,12.5 10,16.5 18,8", LLRect(dot.mLeft + 5, dot.mTop - 5, dot.mRight - 5, dot.mBottom + 5), c.bar, 2.4f);
                else AeloRPDraw::text(std::to_string(i + 1), dot.getCenterX(), dot.getCenterY(), now ? LLColor4::white : c.muted, true, 24, 1);
                AeloRPDraw::text(steps[i].first, dot.mRight + 10, dot.getCenterY(), now ? c.text : c.muted, now, 220);
                x = dot.mRight + 10 + AeloRPDraw::textWidth(steps[i].first, now) + 28;
            }
        }
        // Left: your look
        {
            LLRect figure(mStageBox);
            figure.stretch(-24);
            figure.mTop -= 40;
            if (!mFrames.empty())
            {
                const S32 at = llclamp(mFrame, 0, S32(mFrames.size()) - 1);
                drawImage(mFrames[at], at < S32(mFrameTextures.size()) ? mFrameTextures[at].get() : nullptr,
                    at < S32(mFrameRaws.size()) ? mFrameRaws[at].get() : nullptr,
                    at < S32(mFrameSizes.size()) ? mFrameSizes[at] : std::pair<S32, S32>{0, 0}, figure);
            }
            else if (mPhotoImage.notNull()) drawImage(mPhotoImage, mPhotoTexture.get(), mPhotoRaw.get(), mPhotoSize, figure);
            else
            {
                // A soft figure until your turn is recorded.
                const S32 cx = mStageBox.getCenterX();
                const LLRect body(cx - 60, mStageBox.mTop - 90, cx + 60, 200);
                AurexaProfileDraw::rounded(body, 60.f, c.text % .12f, c.text % .05f);
                AeloRPDraw::text("Record a 360\xC2\xB0 turn of you", cx, (body.mTop + body.mBottom) / 2 + 10, c.text, true, 300, 1, false);
                AeloRPDraw::text("so others can see your look in 3D", cx, (body.mTop + body.mBottom) / 2 - 12, c.muted, false, 300, 1);
            }
            const std::string chip = !mFrames.empty() ? "360\xC2\xB0 turn \xC2\xB7 you, as you look now" : mPhotoImage.notNull() ? "Photo of your look" :
                "Live 3D in the recorder";
            const S32 w = AeloRPDraw::textWidth(chip, true) + 34;
            const LLRect pill(16, H - 80, 16 + w, H - 106);
            const LLColor4 red(1.f, .23f, .19f, .2f);
            AurexaProfileDraw::rounded(pill, 13.f, !mFrames.empty() ? red : glass, !mFrames.empty() ? red : glass);
            AurexaProfileDraw::ellipse(LLRect(pill.mLeft + 10, pill.getCenterY() + 4, pill.mLeft + 18, pill.getCenterY() - 4),
                !mFrames.empty() ? LLColor4(1.f, .42f, .38f, 1.f) : c.muted);
            AeloRPDraw::text(chip, pill.mLeft + 24, pill.getCenterY(), !mFrames.empty() ? LLColor4(1.f, .62f, .6f, 1.f) : LLColor4::white, true, w - 28);
            if (!mFrames.empty()) AeloRPDraw::text("Drag to turn", mStageBox.getCenterX(), 162, c.muted, false, 300, 1);
            auto* capture = getChild<LLButton>("outfit_capture");
            if (capture->getVisible()) AeloRPDraw::primary(this, capture, mSpin.isMap() ? "Record again" : "Record 360\xC2\xB0 turn");
            AeloRPDraw::outlined(this, getChild<LLButton>("outfit_photo"), "Use a photo");
            AeloRPDraw::outlined(this, getChild<LLButton>("outfit_photo_studio"), "Photo Studio");
            AeloRPDraw::outlined(this, getChild<LLButton>("outfit_save"), "Save as image\xE2\x80\xA6");
            AeloRPDraw::text("Pose, light and framing are set in the recorder.", 22 + getChild<LLButton>("outfit_save")->getRect().getWidth() + 12, 68, c.muted, false, 220);
        }
        // Right: what you're wearing
        {
            AeloRPDraw::text("What you're wearing", rx0, H - 90, c.text, true, 260, 0, false);
            AeloRPDraw::text(mLoading ? "Finding your pieces\xE2\x80\xA6" : "Found automatically \xC2\xB7 switch off anything to leave it out",
                rx0 + AeloRPDraw::textWidth("What you're wearing", true, false) + 12, H - 90, c.muted, false, rx1 - rx0 - 300);
            auto* refresh = getChild<LLButton>("outfit_load");
            const auto& rb = refresh->getRect();
            if (AeloRPDraw::hovered(this, refresh)) AurexaProfileDraw::rounded(rb, 8.f, c.text % .1f, c.text % .1f);
            AeloRPDraw::icon("path:20,12 19,15.5 16.5,18.5 12,20 7.5,18.5 4.5,15 4,11 6,7 9.5,4.5 14,4.3 18,6.5|18,3 18,6.5 14.5,6.5",
                LLRect(rb.getCenterX() - 8, rb.getCenterY() + 8, rb.getCenterX() + 8, rb.getCenterY() - 8), c.text, 1.8f);
            scrollBar(mListBox, mListBox.mRight + 8, S32(mOrder.size()) * row - mListBox.getHeight(), mListScroll, c.text);
            LLLocalClipRect clip(mListBox);
            if (mOrder.empty())
                AeloRPDraw::text(mLoading ? "Loading\xE2\x80\xA6" : "Nothing worn was found. Put on your look, then choose Refresh.",
                    rx0, mListBox.mTop - 26, c.muted, false, rx1 - rx0);
            for (S32 i = 0; i < S32(mOrder.size()); ++i)
            {
                const S32 rowTop = mListBox.mTop - i * row + mListScroll;
                if (rowTop < mListBox.mBottom) break;
                if (rowTop - row > mListBox.mTop) continue;
                const auto id = mOrder[i];
                const auto& piece = mPieces[id];
                if (id == mSelected) AurexaProfileDraw::rounded(LLRect(rx0 - 6, rowTop - 2, rx1 + 6, rowTop - row + 2), 8.f, c.accent % .12f, c.accent % .12f);
                gl_rect_2d(rx0, rowTop, rx1, rowTop - 1, c.text % .07f);
                const auto hash = std::hash<std::string>{}(piece.name);
                const LLColor4 tint(.35f + F32(hash % 7) * .06f, .3f + F32((hash >> 3) % 7) * .05f, .4f + F32((hash >> 6) % 7) * .06f, piece.included ? 1.f : .4f);
                const LLRect swatch(rx0, rowTop - 8, rx0 + 34, rowTop - 42);
                AurexaProfileDraw::rounded(swatch, 8.f, tint, tint % .7f);
                AeloRPDraw::icon(piece.bodyPart ? "path:c12,7,3.5|5,21 5.5,16 8.5,13 12,12.5 15.5,13 18.5,16 19,21" : "path:12,7 12,5.5 13.4,4.2 12,3 10.6,4.2|12,7 3,15 3,17 21,17 21,15 12,7",
                    LLRect(swatch.mLeft + 8, swatch.mTop - 8, swatch.mRight - 8, swatch.mBottom + 8), LLColor4(1.f, 1.f, 1.f, piece.included ? .85f : .4f), 1.6f);
                // Source: store link, the store's landmark, or who made it.
                std::string source;
                const auto creator = piece.creatorName.empty() ? std::string() : piece.creatorName;
                const auto by = creator.empty() ? std::string() : creator + " \xC2\xB7 ";
                if (piece.link.starts_with("https://marketplace.secondlife.com/"))
                    source = by + (piece.found ? "Marketplace listing found" : "Marketplace link");
                else if (piece.link.starts_with("https://maps.secondlife.com/secondlife/"))
                {
                    auto region = piece.link.substr(std::string("https://maps.secondlife.com/secondlife/").size());
                    region = LLURI::unescape(region.substr(0, region.find('/')));
                    source = by + "in-world store, " + region;
                }
                else if (piece.bodyPart && !piece.included) source = "Usually left out";
                else if (piece.looking) source = by + "finding its store\xE2\x80\xA6";
                else source = creator.empty() ? std::string("Finding who made it\xE2\x80\xA6") : "Made by " + creator;
                const std::string tag = !piece.included ? "Hidden" : !piece.link.empty() ? "Linked" : "Creator";
                const S32 tagW = AeloRPDraw::textWidth(tag, true) + 18;
                const LLRect tagBox(rx1 - 52 - tagW, rowTop - 14, rx1 - 52, rowTop - 36);
                const LLColor4 tagInk = tag == "Linked" ? c.bar : c.muted;
                AurexaProfileDraw::rounded(tagBox, 11.f, tagInk % .16f, tagInk % .16f);
                AeloRPDraw::text(tag, tagBox.getCenterX(), tagBox.getCenterY(), tag == "Linked" ? c.bar : c.text, true, tagW, 1);
                const S32 textW = tagBox.mLeft - rx0 - 56;
                AeloRPDraw::text(piece.name, rx0 + 46, rowTop - 17, piece.included ? c.text : c.muted, false, textW);
                AeloRPDraw::text(source, rx0 + 46, rowTop - 34, c.muted, false, textW);
                const auto sw = switchBox(i);
                const LLColor4 track = piece.included ? c.accent : c.track;
                AurexaProfileDraw::rounded(sw, 11.f, track, track);
                const S32 knob = piece.included ? sw.mRight - 11 : sw.mLeft + 11;
                AurexaProfileDraw::ellipse(LLRect(knob - 8, sw.getCenterY() + 8, knob + 8, sw.getCenterY() - 8), LLColor4::white);
            }
        }
        if (selected())
        {
            AeloRPDraw::outlined(this, getChild<LLButton>("outfit_store"), "Set link");
            AeloRPDraw::outlined(this, getChild<LLButton>("outfit_clear_store"), "No link");
        }
        else
        {
            AeloRPDraw::text("Aelo links each piece to its Marketplace listing or in-world store landmark.", rx0, 360, c.muted, false, rx1 - rx0);
            AeloRPDraw::text("When it can't find either, the piece shows who made it. Click a piece to add a link.", rx0, 342, c.muted, false, rx1 - rx0);
        }
        // Name, style, who sees it
        {
            const S32 top = 300;
            gl_rect_2d(rx0, top + 22, rx1, top + 21, c.text % .08f);
            AeloRPDraw::text("NAME", rx0, top, c.muted, true, 200);
            AeloRPDraw::text("STYLE", mid + 4, top, c.muted, true, 200);
            for (std::size_t i = 0; i < sections.size(); ++i)
            {
                auto* chip = getChild<LLButton>("style_" + std::to_string(i));
                const auto& b = chip->getRect();
                const bool on = mSection == sections[i].second;
                if (on) AurexaProfileDraw::rounded(b, 15.f, c.text, c.text);
                else
                {
                    const LLColor4 line = c.text % (AeloRPDraw::hovered(this, chip) ? .3f : .16f);
                    AurexaProfileDraw::rounded(b, 15.f, line, line);
                    LLRect hole(b); hole.stretch(-1);
                    AurexaProfileDraw::rounded(hole, 14.f, c.surface, c.surface);
                }
                AeloRPDraw::text(sections[i].first, b.getCenterX(), b.getCenterY(), on ? c.surface : c.muted, on, b.getWidth(), 1);
            }
            AeloRPDraw::text("WHO SEES IT", rx0, top - 92, c.muted, true, 200);
            if (gSavedSettings.getBOOL("AeloOutfitSpinCards") && !mSpin.isMap())
                AeloRPDraw::text("Publishing records a smooth 360\xC2\xB0 turn of your look, so others see it in 3D.",
                    rx0 + AeloRPDraw::textWidth("WHO SEES IT", true) + 12, top - 92, c.muted, false, rx1 - rx0 - 110);
            const std::array<std::array<const char*, 3>, 3> segs{{
                {"aud_private", "Only me", "Saved to your uploads"},
                {"aud_friends", "Friends", "Anyone with the link"},
                {"aud_public", "Everyone", "Listed in Discover after a quick review"}}};
            for (const auto& seg : segs)
            {
                auto* button = getChild<LLButton>(seg[0]);
                const auto& b = button->getRect();
                const bool on = mAudience == std::string(seg[0]).substr(4);
                const LLColor4 line = on ? c.accent : c.text % (AeloRPDraw::hovered(this, button) ? .3f : .14f);
                AurexaProfileDraw::rounded(b, 10.f, line, line);
                LLRect hole(b); hole.stretch(on ? -2 : -1);
                const LLColor4 fill = on ? AurexaProfileDraw::mix(c.surface, c.accent, .1f) : c.surface;
                AurexaProfileDraw::rounded(hole, on ? 8.f : 9.f, fill, fill);
                AeloRPDraw::text(seg[1], b.mLeft + 12, b.getCenterY() + 9, on ? c.text : c.muted, on, b.getWidth() - 20);
                AeloRPDraw::text(seg[2], b.mLeft + 12, b.getCenterY() - 9, c.muted, false, b.getWidth() - 20);
            }
        }
        // Footer
        {
            auto* publish = getChild<LLButton>("outfit_publish");
            AeloRPDraw::primary(this, publish, mPublishing ? "Sharing\xE2\x80\xA6" : publishLabel());
            if (getChildView("outfit_secondary")->getVisible()) AeloRPDraw::outlined(this, getChild<LLButton>("outfit_secondary"), "Save privately");
            if (getChildView("outfit_metadata")->getVisible()) AeloRPDraw::outlined(this, getChild<LLButton>("outfit_metadata"), "More details\xE2\x80\xA6");
            for (const auto& [name, label] : std::array<std::pair<const char*, const char*>, 3>{{
                     {"outfit_copy_link", "Copy link"}, {"outfit_copy_code", "Copy code"}, {"outfit_catalog", "View in My uploads"}}})
                if (getChildView(name)->getVisible()) AeloRPDraw::outlined(this, getChild<LLButton>(name), label);
        }
    }

    LLUUID mAccount, mSession, mFolder, mSelected;
    LLSD mSpin;
    U64 mPhotoTicket = 0, mPublishTicket = 0, mFrameTicket = 0;
    bool mPublishing = false, mLoading = false, mTriedSavedPhoto = false, mFolderRequested = false;
    bool mWorn = false, mDragging = false, mUsedPhoto = false;
    F64 mLoadUntil = 0., mNextPoll = 0., mNextPhotoPoll = 0., mSavedPhotoUntil = 0., mNextSourceSearch = 0.;
    F64 mNextTurn = 0., mTurnPausedUntil = 0.;
    S32 mCofVersion = -1, mFrame = 0, mDragX = 0, mListScroll = 0;
    LLRect mStageBox, mListBox;
    LLPointer<LLViewerFetchedTexture> mGalleryTexture;
    LLUIImagePtr mPhotoImage;
    // The pictures' own pixels and textures, kept so a lost texture can be rebuilt.
    LLPointer<LLViewerTexture> mPhotoTexture;
    LLPointer<LLImageRaw> mPhotoRaw;
    std::vector<LLPointer<LLViewerTexture>> mFrameTextures;
    std::vector<LLPointer<LLImageRaw>> mFrameRaws;
    std::vector<std::pair<S32, S32>> mFrameSizes;
    std::pair<S32, S32> mPhotoSize{0, 0};
    std::vector<LLUIImagePtr> mFrames;
    std::set<LLUUID> mRequestedItems;
    std::string mPhoto, mHostedPhoto, mHostedDigest, mHostedLink, mHostedCode;
    std::string mAudience = "private", mSection = "other", mPendingAudience, mPublishAfterCapture;
    std::map<LLUUID, Piece> mPieces;
    std::vector<LLUUID> mOrder;
};
}
