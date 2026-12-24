/** Inventory / Photos. Local per-account originals and a virtualized contact sheet.
 * SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaelophotovault.h"
#include "llaelophotostudio.h"
#include "llaeloscrollfloater.h"
#include "llaurexaprofiledraw.h"
#include "llaurexarlv.h"
#include "llagent.h"
#include "llfile.h"
#include "llfloateraurexarp.h"
#include "llfloaterreg.h"
#include "llfontgl.h"
#include "llframetimer.h"
#include "llpngwrapper.h"
#include "llinventorymodel.h"
#include "lllineeditor.h"
#include "lllocalcliprect.h"
#include "llnotificationsutil.h"
#include "llrender2dutils.h"
#include "lltooltip.h"
#include "llui.h"
#include "lluictrlfactory.h"
#include "llviewercontrol.h"
#include "llviewerregion.h"
#include "llviewertexture.h"
#include "rpphotostudio/rpphotocapture.h"
#include "workqueue.h"

#include <algorithm>
#include <chrono>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <set>
#include <utility>
#include <vector>

namespace AeloPhotoVault
{
#include "llaelophotovaultstorage.inc"

namespace
{
using Icon = AeloIcons::Icon;
using AeloRPDraw::text;
using AeloRPDraw::icon;
using AurexaProfileDraw::rounded;
using AurexaProfileDraw::mix;

enum class Tab { All, Favorite, Albums };
enum class By { Album, Date, Place, Session };
enum class Job { Browse, Detail, Previous, Next, Back, Star, Assign, Apply, Discard, Folder,
                 Camera, Upload, Remove, Auto, Reload, View, Group, Clear };

struct Target
{
    LLRect box;
    Job job;
    std::string key, tip;
};

struct Tile
{
    std::string id, title, subtitle, group;
    bool favorite = false;
    S32 count = 1;
};

struct Bitmap
{
    LLPointer<LLViewerTexture> texture;
    Fit::Fit fit;
    U64 touched = 0;
    bool pending = false;
};

std::string amount(size_t n)
{
    return std::to_string(n) + (n == 1 ? " photo" : " photos");
}

LLRect around(S32 x, S32 y, S32 half)
{
    return LLRect(x - half, y + half, x + half, y - half);
}

class Gallery final : public LLAeloScrollPanel
{
public:
    explicit Gallery(const LLPanel::Params& params);
    void draw() override;
    void onVisibilityChange(bool visible) override;
    bool handleMouseDown(S32 x, S32 y, MASK mask) override;
    bool handleMouseUp(S32 x, S32 y, MASK mask) override;
    bool handleHover(S32 x, S32 y, MASK mask) override;
    bool handleScrollWheel(S32 x, S32 y, S32 clicks) override;
    bool handleToolTip(S32 x, S32 y, MASK mask) override;
    bool handleKeyHere(KEY key, MASK mask) override;

private:
    void resetAccount();
    void rebuild();
    void clearFilter();
    void jump(S32 delta);
    void click(Job job, const std::string& id);
    void back();
    void drawHeader(S32 width, S32& top);
    void drawFooter(S32 width);
    void grid(S32 width, S32 top);
    void detail(S32 width, S32 top, const Photo& photo);
    void button(LLRect box, Job job, Icon mark, const std::string& label, const std::string& tip,
                bool selected = false, const std::string& id = {});
    void paint(const std::string& id, const LLRect& bounds, bool full);
    Bitmap* load(const std::string& id, bool full);
    const Photo* findPhoto(const std::string& id) const;
    const Target* hit(S32 x, S32 y) const;
    bool folders() const { return mTab == Tab::Albums && mGroup.empty(); }
    bool over(const LLRect& rect) const { return rect.pointInRect(mX, mY); }
    void fill(const LLRect& rect, const LLColor4& color, F32 radius = 8.f)
    {
        if (rect.getWidth() > 0 && rect.getHeight() > 0) rounded(rect, radius, color, color);
    }

    Book mBook;
    AeloRPDraw::Colors mColors{};
    LLLineEditor* mSearch = nullptr;
    LLLineEditor* mAlbum = nullptr;
    Tab mTab = Tab::All;
    By mBy = By::Album;
    std::string mGroup, mGroupName, mSelected, mFilter;
    std::vector<Tile> mTiles;
    std::vector<Target> mTargets;
    std::map<std::string, Bitmap> mBitmaps;
    U64 mSerial = 0, mRevision = 0, mEpoch = 0;
    S32 mX = 0, mY = 0, mOffset = 0, mMax = 0, mStep = 0, mViewport = 0, mColumns = 1, mIndex = 0, mActive = -1, mRequests = 0;
    bool mDirty = true, mEditing = false, mPrivate = false;
};

Gallery::Gallery(const LLPanel::Params& params) : LLAeloScrollPanel(params)
{
    const auto field = [this](const char* name, const char* hint)
    {
        LLLineEditor::Params p;
        p.name(name);
        p.label(std::string(hint));
        p.max_length.bytes(96);
        p.rect(LLRect(0, 30, 160, 0));
        p.text_pad_left(10);
        p.commit_on_focus_lost(false);
        p.select_on_focus(true);
        auto* editor = LLUICtrlFactory::create<LLLineEditor>(p);
        editor->setVisible(false);
        addChild(editor);
        return editor;
    };
    mSearch = field("vault_find", "Find a place, date or album");
    mAlbum = field("vault_album", "Name an album");
    mSearch->setCommitCallback([this](LLUICtrl*, const LLSD&){ gFocusMgr.setKeyboardFocus(this); });
    mAlbum->setCommitCallback([this](LLUICtrl*, const LLSD&){ if (mEditing) click(Job::Apply, mSelected); });
    setBackgroundVisible(false);
    setMouseOpaque(true);
}

void Gallery::onVisibilityChange(bool visible)
{
    LLAeloScrollPanel::onVisibilityChange(visible);
    if (!visible)
    {
        ++mEpoch;
        mRequests = 0;
        mBitmaps.clear();
        mTargets.clear();
        clearScrollBars();
    }
}

void Gallery::resetAccount()
{
    ++mEpoch;
    mRequests = 0;
    mBitmaps.clear();
    mTargets.clear();
    mSelected.clear();
    mGroup.clear();
    mGroupName.clear();
    mAlbum->clear();
    mEditing = false;
    mTab = Tab::All;
    mBy = By::Album;
    clearFilter();
    mBook = book();
}

void Gallery::clearFilter()
{
    mSearch->clear();
    mFilter.clear();
    mOffset = mIndex = 0;
    mDirty = true;
}

const Photo* Gallery::findPhoto(const std::string& id) const
{
    if (!mBook || id.empty()) return nullptr;
    const auto& items = mBook->photos;
    auto it = std::lower_bound(items.begin(), items.end(), id, [](const Photo& p, const std::string& key){ return p.id > key; });
    return it != items.end() && it->id == id ? &*it : nullptr;
}

// Group using only local metadata. Neither the inventory model nor asset
// service sees these rows, even when the user has a real inventory search open.
void Gallery::rebuild()
{
    mDirty = false;
    mRevision = mBook->revision;
    mTiles.clear();
    mActive = -1;
    std::map<std::string, size_t> groups;
    for (const auto& photo : mBook->photos)
    {
        if (mTab == Tab::Favorite && !photo.favorite) continue;
        const std::string region = mPrivate ? std::string() : photo.region;
        const std::string day = photo.day(), time = photo.time();
        std::string name, key;
        if (mTab == Tab::Albums)
        {
            switch (mBy)
            {
                case By::Album: name = key = photo.album; break;
                case By::Place: name = key = region; break;
                case By::Date: name = key = day; break;
                case By::Session: key = photo.session; name = day + "  " + time; break;
            }
            if (key.empty() || (!folders() && key != mGroup)) continue;
        }
        if (!mFilter.empty() && utf8str_tolower(day + " " + time + " " + region + " " + photo.album).find(mFilter) == std::string::npos) continue;
        if (folders())
        {
            auto pos = groups.emplace(key, mTiles.size());
            if (!pos.second) { ++mTiles[pos.first->second].count; continue; }
            mTiles.push_back({photo.id, name, {}, key});
        }
        else
        {
            if (photo.id == mSelected) mActive = S32(mTiles.size());
            mTiles.push_back({photo.id, region.empty() ? day : region, (region.empty() ? "" : day + "   ") + time,
                              {}, photo.favorite});
        }
    }
    for (auto& tile : mTiles) if (folders()) tile.subtitle = amount(tile.count);
    if (!mSelected.empty() && !findPhoto(mSelected))
    {
        mSelected.clear();
        mEditing = false;
    }
    if (mActive >= 0) mIndex = mActive;
    mIndex = llclamp(mIndex, 0, llmax(0, S32(mTiles.size()) - 1));
}

Bitmap* Gallery::load(const std::string& id, bool full)
{
    const std::string key = full ? "+" + id : id;
    auto found = mBitmaps.find(key);
    if (found != mBitmaps.end())
    {
        found->second.touched = mSerial;
        return &found->second;
    }
    if (mRequests >= (full ? 4 : 3)) return nullptr;
    // Keep only the current large image. A quick sweep through many photos
    // must not leave full-size textures on the GPU.
    if (full)
    {
        for (auto it = mBitmaps.begin(); it != mBitmaps.end(); )
        {
            if (it->first.front() == '+') it = mBitmaps.erase(it);
            else ++it;
        }
    }
    auto& slot = mBitmaps[key];
    slot.pending = true;
    slot.touched = mSerial;
    ++mRequests;
    const auto handle = getHandle();
    if (!background([folder = mBook->folder, id, full]{ return preview(folder, id, full); },
        [handle, key, epoch = mEpoch](Preview data)
    {
        auto* panel = dynamic_cast<Gallery*>(handle.get());
        if (!panel || epoch != panel->mEpoch) return;
        --panel->mRequests;
        auto it = panel->mBitmaps.find(key);
        if (it == panel->mBitmaps.end()) return;
        auto& target = it->second;
        target.pending = false;
        if (data.pixels.isNull() || !panel->isInVisibleChain() || panel->mBook->owner != gAgent.getID()) return;
        target.fit = data.fit;
        auto texture = LLViewerTextureManager::getLocalTexture(data.pixels.get(), false);
        if (texture.isNull() || !texture->hasGLTexture()) return;
        texture->setAddressMode(LLTexUnit::TAM_CLAMP);
        texture->setFilteringOption(LLTexUnit::TFO_BILINEAR);
        target.texture = texture;
    }))
    {
        --mRequests;
        slot.pending = false;
    }
    return &slot;
}

void Gallery::paint(const std::string& id, const LLRect& area, bool full)
{
    const auto* image = load(id, full);
    const bool waiting = !image || image->pending;
    if (full && waiting) image = load(id, false);
    fill(area, mix(mColors.surface, mColors.text, .055f));
    if (!image || image->texture.isNull())
    {
        if (waiting) icon(Icon::Image, around(area.getCenterX(), area.getCenterY(), 12), mColors.muted);
        else text("Unavailable", area.getCenterX(), area.getCenterY(), mColors.muted, false, area.getWidth() - 6, 1);
        return;
    }
    const auto& fit = image->fit;
    const auto aspect = double(area.getWidth()) / double(llmax(1, area.getHeight()));
    auto uv = Fit::used(fit);
    S32 w = area.getWidth(), h = area.getHeight();
    if (!full) uv = Fit::cover(uv, fit.aspect, aspect);
    else if (fit.aspect > aspect) h = llmax(1, ll_round(F32(w / fit.aspect)));
    else w = llmax(1, ll_round(F32(h * fit.aspect)));
    gl_draw_scaled_image(area.getCenterX() - w / 2, area.getCenterY() - h / 2, w, h,
                         image->texture.get(), LLColor4::white, LLRectf(uv.left, uv.top, uv.right, uv.bottom));
}

void Gallery::button(LLRect box, Job job, Icon mark, const std::string& label, const std::string& tip,
                     bool selected, const std::string& id)
{
    const bool hot = over(box);
    const auto& c = mColors;
    const auto ink = selected ? c.on : c.text;
    fill(box, selected ? c.accent : mix(c.surface, c.text, hot ? .15f : .065f), 9.f);
    const bool hasIcon = mark != Icon::None;
    S32 x = box.mLeft + 7;
    if (hasIcon)
    {
        const S32 center = label.empty() ? box.getCenterX() : x + 9;
        icon(mark, around(center, box.getCenterY(), 9), ink);
        x += 22;
    }
    if (!label.empty())
    {
        if (hasIcon) text(label, x, box.getCenterY(), ink, true, box.mRight - x - 4);
        else text(label, box.getCenterX(), box.getCenterY(), ink, true, box.getWidth() - 6, 1);
    }
    mTargets.push_back({box, job, id, tip});
}

void Gallery::drawHeader(S32 width, S32& top)
{
    const auto& c = mColors;
    const bool deep = !mSelected.empty() || !mGroup.empty();
    const bool wide = width >= 490;
    const S32 right = width - 12;
    const S32 camera = right - (wide ? 126 : 34);
    button(LLRect(camera, top, right, top - 32), Job::Camera, Icon::Photo, wide ? "Photo Studio" : "",
        AeloPhoto::cameraMode() ? "Return to Photo Studio" : "Open Photo Studio", true);
    button(LLRect(camera - 40, top, camera - 6, top - 32), Job::Folder, Icon::Folder, "", "Open this account’s photo folder");
    S32 left = 14;
    if (deep)
    {
        button(LLRect(12, top, 44, top - 32), Job::Back, Icon::Back, "", "Back");
        left = 52;
    }
    const auto title = mSelected.empty() ? (mGroup.empty() ? std::string("Photo Vault") : mGroupName) :
        (mEditing ? std::string("Save to album") : std::string("Photo"));
    text(title, left, top - 9, c.text, true, camera - 45 - left, 0, false);
    text("On this device", left, top - 27, c.muted, false, camera - 45 - left);
    top -= 47;
    mSearch->setVisible(mSelected.empty());
    mAlbum->setVisible(mEditing);
    if (!mSelected.empty()) return;

    const S32 tabs = width >= 530 ? 265 : width - 24;
    const char* labels[] = {"All photos", "Favorites", "Albums"};
    for (S32 i = 0; i < 3; ++i)
    {
        LLRect box(12 + tabs * i / 3, top, 8 + tabs * (i + 1) / 3, top - 30);
        button(box, Job::View, Icon::None, labels[i], labels[i], i == int(mTab), std::to_string(i));
    }
    if (width < 530) top -= 37;
    const S32 start = width >= 530 ? tabs + 18 : 12;
    const bool canClear = !mFilter.empty();
    const LLRect input(start, top, right - (canClear ? 34 : 0), top - 30);
    if (mSearch->getRect() != input) mSearch->setShape(input);
    if (canClear) button(LLRect(right - 30, top, right, top - 30), Job::Clear, Icon::Close, "", "Clear search");
    top -= 41;
    if (folders())
    {
        const char* groups[] = {"Custom", "Dates", "Places", "Sessions"};
        for (S32 i = 0; i < 4; ++i)
        {
            const S32 x = 12 + (width - 24) * i / 4, end = 12 + (width - 24) * (i + 1) / 4;
            const LLRect box(x, top, end, top - 28);
            const bool active = int(mBy) == i;
            text(groups[i], box.getCenterX(), box.getCenterY() + 2, (active || over(box)) ? c.text : c.muted, active, end - x - 3, 1);
            if (active) fill(LLRect(x + 6, top - 25, end - 6, top - 28), c.accent, 1.5f);
            mTargets.push_back({box, Job::Group, std::to_string(i), groups[i]});
        }
        top -= 37;
    }
}

void Gallery::drawFooter(S32 width)
{
    const auto& c = mColors;
    const S32 right = width - 12, y = 24;
    gl_rect_2d(12, 47, right, 46, c.rim);
    const bool on = enabled();
    button(LLRect(right - 117, 39, right, 9), Job::Auto, Icon::None,
        on ? "Auto-save on" : "Auto-save off", "Keep a local PNG for each new photo. Independent of Save to folder.", on);
    button(LLRect(right - 155, 39, right - 123, 9), Job::Reload, Icon::Restore, "", "Refresh local photos");
    const std::string status = !mBook->error.empty() ? "Save issue" :
        mBook->saving ? "Saving " + std::to_string(mBook->saving) + "…" :
        mBook->loading ? "Loading…" :
        folders() ? std::to_string(mTiles.size()) + (mTiles.size() == 1 ? " album" : " albums") :
        mActive >= 0 ? std::to_string(mActive + 1) + " of " + std::to_string(mTiles.size()) : amount(mTiles.size());
    text(status, 13, y, c.muted, false, right - 174);
    if (!mBook->error.empty()) mTargets.push_back({LLRect(12, 43, right - 158, 6), Job::Reload, {}, mBook->error});
}

void Gallery::grid(S32 width, S32 top)
{
    const auto& c = mColors;
    const S32 bottom = 55, space = top - bottom;
    if (space < 24) return;
    mViewport = space;
    if (mTiles.empty())
    {
        const S32 x = width / 2, center = bottom + space / 2;
        const bool empty = mBook->photos.empty();
        const bool custom = folders() && mBy == By::Album;
        const std::string title = mBook->loading ? "Opening photos…" : !mFilter.empty() ? "No matching photos" :
            empty ? "Your photos will appear here" : mTab == Tab::Favorite ? "No favorites yet" : custom ? "Start an album" : "No photos here";
        const std::string note = !mFilter.empty() ? "Try another date, place or album." :
            empty ? (enabled() ? "Take a photo in Photo Studio." : "Turn on Auto-save to keep photos here.") :
            mTab == Tab::Favorite ? "Select the star on a photo." : custom ? "Open a photo and choose Album." : "Browse all photos.";
        if (space > 110) icon(custom ? Icon::Folder : Icon::Image, around(x, center + 26, 18), c.muted);
        text(title, x, center - 6, c.text, true, width - 24, 1, false);
        if (!mBook->loading && space > 65) text(note, x, center - 28, c.muted, false, width - 24, 1);
        mMax = mOffset = 0;
        return;
    }
    const S32 gap = 10, use = width - 29;
    mColumns = llclamp((use + gap) / 158, width < 290 ? 1 : 2, 10);
    const S32 cell = (use - gap * (mColumns - 1)) / mColumns;
    const S32 picture = llclamp(cell * 2 / 3, 80, 170);
    mStep = picture + 55 + gap;
    mMax = llmax(0, (S32(mTiles.size()) + mColumns - 1) / mColumns * mStep - gap - space);
    mOffset = llclamp(mOffset, 0, mMax);
    const LLRect clip(10, top, width - 13, bottom);
    const S32 first = (mOffset / mStep) * mColumns;
    {
        LLLocalClipRect scissor(clip);
        for (S32 i = first; i < S32(mTiles.size()); ++i)
        {
            const auto& tile = mTiles[i];
            const S32 x = 12 + (i % mColumns) * (cell + gap);
            const S32 y = top + mOffset - (i / mColumns) * mStep;
            if (y <= bottom) break;
            const LLRect box(x, y, x + cell, y - mStep + gap);
            if (box.mBottom >= top) continue;
            const bool hot = clip.pointInRect(mX, mY) && over(box);
            const bool focus = i == mIndex && gFocusMgr.getKeyboardFocus() == this;
            if (focus) fill(box, c.accent, 11.f);
            fill(LLRect(x + 2, y - 2, x + cell - 2, box.mBottom + 2), mix(c.surface, c.text, hot ? .12f : .055f), 9.f);
            paint(tile.id, LLRect(x + 7, y - 7, x + cell - 7, y - 7 - picture), false);
            const S32 label = y - picture - 21;
            const S32 room = cell - (folders() ? 20 : 48);
            text(tile.title, x + 10, label, c.text, true, room);
            text(tile.subtitle, x + 10, label - 17, c.muted, false, cell - 18);
            const LLRect target(x, llmin(top, y), x + cell, llmax(bottom, box.mBottom));
            mTargets.push_back({target, folders() ? Job::Browse : Job::Detail, tile.id, tile.title + " · " + tile.subtitle});
            if (!folders())
            {
                const LLRect star = around(x + cell - 20, label - 2, 15);
                if (tile.favorite || over(star)) fill(star, tile.favorite ? c.accent : mix(c.surface, c.text, .17f), 15.f);
                icon(Icon::Star, around(star.getCenterX(), star.getCenterY(), 9), tile.favorite ? c.on : c.text);
                if (star.mBottom < top && star.mTop > bottom)
                    mTargets.push_back({LLRect(star.mLeft, llmin(top, star.mTop), star.mRight, llmax(bottom, star.mBottom)),
                        Job::Star, tile.id, tile.favorite ? "Remove favorite" : "Add to favorites"});
            }
        }
    }
    scrollBar(clip, width - 7, mMax, mOffset, c.text);
}

void Gallery::detail(S32 width, S32 top, const Photo& photo)
{
    const auto& c = mColors;
    const S32 right = width - 12, y = 72;
    const bool wide = width >= 475;
    const S32 edge = mEditing ? 153 : 117;
    if (top > edge + 10) paint(photo.id, LLRect(12, top, right, edge), true);
    const std::string size = photo.width > 0 ? "    " + std::to_string(photo.width) + " × " + std::to_string(photo.height) : "";
    const std::string location = mPrivate || photo.region.empty() ? "" : photo.region + "    ";
    text(location + photo.day() + "   " + photo.time() + size, 14, edge - 13, c.muted, false, width - 28);
    if (mEditing)
    {
        const LLRect area(12, 117, right, 87);
        if (area != mAlbum->getRect()) mAlbum->setShape(area);
        button(LLRect(12, 82, width / 2 - 3, 52), Job::Discard, Icon::None, "Cancel", "Keep existing album");
        button(LLRect(width / 2 + 3, 82, right, 52), Job::Apply, Icon::None,
            mAlbum->getText().empty() ? "No album" : "Save album", "Use an existing name or type a new name. Clear to remove.", true, photo.id);
        return;
    }
    const S32 base = wide ? 118 : 83;
    button(LLRect(12, y + 16, 44, y - 16), Job::Previous, Icon::Back, "", "Previous photo");
    button(LLRect(48, y + 16, 80, y - 16), Job::Next, Icon::Forward, "", "Next photo");
    button(LLRect(85, y + 16, 117, y - 16), Job::Star, Icon::Star, "", photo.favorite ? "Remove favorite" : "Add to favorites", photo.favorite, photo.id);
    const S32 upload = right - 37 - base;
    button(LLRect(122, y + 16, upload - 5, y - 16), Job::Assign, wide ? Icon::Folder : Icon::None,
        photo.album.empty() ? "Album" : photo.album, photo.album.empty() ? "Add to an album" : "Album · " + photo.album, false, photo.id);
    button(LLRect(upload, y + 16, right - 37, y - 16), Job::Upload, wide ? Icon::Upload : Icon::None,
        wide ? "SL upload…" : "Upload…", "Review the Second Life upload price before confirming", false, photo.id);
    button(LLRect(right - 32, y + 16, right, y - 16), Job::Remove, Icon::Close, "", "Move local copy to Removed…", false, photo.id);
}

void Gallery::draw()
{
    if (gAgent.getID().isNull()) return;
    if (!mBook || mBook->owner != gAgent.getID()) resetAccount();
    if (!mBook->loaded && !mBook->loading) AeloPhotoVault::refresh(mBook);
    const bool restricted = AurexaRLV::blocked("showloc");
    if (mPrivate != restricted)
    {
        mPrivate = restricted;
        if (mBy == By::Place) { mGroup.clear(); mGroupName.clear(); }
        mDirty = true;
    }
    const auto filter = utf8str_tolower(mSearch->getText());
    if (filter != mFilter) { mFilter = filter; mOffset = mIndex = 0; mDirty = true; }
    if (mDirty || mRevision != mBook->revision) rebuild();
    ++mSerial;
    clearScrollBars();
    mTargets.clear();
    LLUI::getInstance()->getMousePositionLocal(this, &mX, &mY);
    mColors = colors();
    const S32 width = getRect().getWidth();
    S32 top = getRect().getHeight() - 11;
    if (width < 272 || top < 185) return;
    drawHeader(width, top);
    if (const auto* photo = findPhoto(mSelected)) detail(width, top, *photo);
    else grid(width, top);
    drawFooter(width);
    // Drop off-screen thumbnails first. Even at large sizes only visible
    // rows can grow the cache past this budget.
    for (auto it = mBitmaps.begin(); it != mBitmaps.end(); )
    {
        const bool full = it->first.front() == '+';
        if (it->second.touched != mSerial && (full || mBitmaps.size() > 48) && !it->second.pending) it = mBitmaps.erase(it);
        else ++it;
    }
    LLAeloScrollPanel::draw();
}

void Gallery::back()
{
    if (mEditing)
    {
        mEditing = false;
        mAlbum->setVisible(false);
    }
    else if (!mSelected.empty()) mSelected.clear();
    else if (!mGroup.empty()) { mGroup.clear(); mGroupName.clear(); clearFilter(); }
    else if (!mFilter.empty()) clearFilter();
    mDirty = true;
    gFocusMgr.setKeyboardFocus(this);
}

void Gallery::jump(S32 delta)
{
    if (mEditing || mTiles.empty()) return;
    if (!mSelected.empty())
    {
        const S32 n = S32(mTiles.size());
        mIndex = (llmax(0, mActive) + delta + n) % n;
        mSelected = mTiles[mIndex].id;
        mActive = mIndex;
    }
    else mIndex = llclamp(mIndex + delta, 0, S32(mTiles.size()) - 1);
    const S32 y = mIndex / mColumns * mStep;
    mOffset = llclamp(mOffset, llmax(0, y + mStep - mViewport), y);
    mOffset = llclamp(mOffset, 0, mMax);
}

void Gallery::click(Job job, const std::string& id)
{
    if (!mBook || mBook->owner != gAgent.getID()) return;
    const Photo* photo = findPhoto(id);
    switch (job)
    {
        case Job::Camera:
            if (AeloPhoto::cameraMode())
            {
                if (auto* window = getParentByType<LLFloater>()) window->setVisible(false);
                gFocusMgr.setKeyboardFocus(nullptr);
            }
            else LLFloaterReg::showInstance("aelo_photo_studio");
            break;
        case Job::Folder:
            if (!RPPhotoCapture::openFolder(fsyspath(mBook->folder).string()))
                problem(mBook, "Could not open the Photos folder.");
            break;
        case Job::Reload:
            ++mEpoch;
            mRequests = 0;
            mBitmaps.clear();
            AeloPhotoVault::refresh(mBook);
            break;
        case Job::Back: case Job::Discard: back(); break;
        case Job::Clear: clearFilter(); break;
        case Job::View: case Job::Group:
            if (id.empty()) break;
            if (job == Job::View) mTab = Tab(id[0] - '0');
            else mBy = By(id[0] - '0');
            mGroup.clear();
            mGroupName.clear();
            clearFilter();
            break;
        case Job::Browse: case Job::Detail:
        {
            const auto it = std::find_if(mTiles.begin(), mTiles.end(), [&](const Tile& item){ return item.id == id; });
            if (it == mTiles.end() || !photo) break;
            if (job == Job::Browse)
            {
                mGroup = it->group;
                mGroupName = it->title;
                clearFilter();
            }
            else
            {
                mSelected = id;
                mActive = mIndex = S32(it - mTiles.begin());
                mSearch->setVisible(false);
            }
            break;
        }
        case Job::Previous: jump(-1); break;
        case Job::Next: jump(1); break;
        case Job::Star:
            if (photo)
            {
                auto changed = *photo;
                changed.favorite = !changed.favorite;
                changePhoto(mBook, changed, false);
            }
            break;
        case Job::Assign:
            if (photo)
            {
                mEditing = true;
                mAlbum->setText(photo->album);
                mAlbum->setVisible(true);
                mAlbum->setFocus(true);
                mAlbum->selectAll();
            }
            break;
        case Job::Apply:
            if (photo && mEditing && !mBook->editing.count(id))
            {
                auto changed = *photo;
                changed.album = mAlbum->getText();
                LLStringUtil::trim(changed.album);
                changePhoto(mBook, changed, false);
                back();
            }
            break;
        case Job::Auto:
            gSavedPerAccountSettings.setBOOL(autoSetting, !enabled());
            break;
        case Job::Remove:
            if (photo)
            {
                LLSD args;
                args["MESSAGE"] = "Move this local photo to the Removed folder? Its album and favorite settings will be cleared. Other copies stay where they are.";
                LLNotificationsUtil::add("GenericAlertYesCancel", args, LLSD(),
                    [library = mBook, shot = *photo](const LLSD& note, const LLSD& answer)
                {
                    if (library->owner == gAgent.getID() && LLNotificationsUtil::getSelectedOption(note, answer) == 0)
                        changePhoto(library, shot, true);
                    return false;
                });
            }
            break;
        case Job::Upload:
            // Always go through Second Life's normal price/permissions review.
            // No charge or transfer occurs until its own confirmation button.
            if (photo)
            {
                const auto path = original(mBook->folder, id);
                if (!regular(path)) { problem(mBook, "Photo no longer found. Refresh to check the folder."); return; }
                LLSD args;
                args["filename"] = fsyspath(path).string();
                args["dest"] = gInventory.findCategoryUUIDForType(LLFolderType::FT_SNAPSHOT_CATEGORY);
                auto* upload = LLFloaterReg::showInstance("upload_image", args, true);
                // Studio keeps only helper windows and their dependents visible.
                if (upload && AeloPhoto::cameraMode())
                    if (auto* window = getParentByType<LLFloater>()) window->addDependentFloater(upload, false);
            }
            break;
    }
}

const Target* Gallery::hit(S32 x, S32 y) const
{
    for (auto it = mTargets.rbegin(); it != mTargets.rend(); ++it)
        if (it->box.pointInRect(x, y)) return &*it;
    return nullptr;
}

bool Gallery::handleMouseDown(S32 x, S32 y, MASK mask)
{
    if ((mSearch->getVisible() && mSearch->getRect().pointInRect(x, y)) ||
        (mAlbum->getVisible() && mAlbum->getRect().pointInRect(x, y)))
        return LLAeloScrollPanel::handleMouseDown(x, y, mask);
    if (grabScrollBar(x, y)) return true;
    gFocusMgr.setKeyboardFocus(this);
    if (auto* action = hit(x, y))
    {
        const auto target = *action;
        click(target.job, target.key);
    }
    return true;
}

bool Gallery::handleMouseUp(S32 x, S32 y, MASK mask)
{
    LLAeloScrollPanel::handleMouseUp(x, y, mask);
    return true;
}

bool Gallery::handleHover(S32 x, S32 y, MASK mask)
{
    if (!isScrolling() && hit(x, y))
    {
        getWindow()->setCursor(UI_CURSOR_HAND);
        return true;
    }
    return LLAeloScrollPanel::handleHover(x, y, mask);
}

bool Gallery::handleScrollWheel(S32, S32, S32 clicks)
{
    if (mSelected.empty()) mOffset = llclamp(mOffset + clicks * llmax(35, mStep / 3), 0, mMax);
    else if (clicks) jump(clicks > 0 ? 1 : -1);
    return true;
}

bool Gallery::handleToolTip(S32 x, S32 y, MASK mask)
{
    if (auto* action = hit(x, y))
    {
        LLToolTipMgr::instance().show(action->tip);
        return true;
    }
    return LLAeloScrollPanel::handleToolTip(x, y, mask);
}

bool Gallery::handleKeyHere(KEY key, MASK mask)
{
    if (isScrolling()) return LLAeloScrollPanel::handleKeyHere(key, mask);
    if (!mBook || mBook->owner != gAgent.getID()) return false;
    if (mask == MASK_CONTROL && key == 'F' && mSelected.empty())
    {
        mSearch->setFocus(true);
        mSearch->selectAll();
        return true;
    }
    if (mask != MASK_NONE) return false;
    if (key == KEY_ESCAPE)
    {
        if (mSelected.empty() && mGroup.empty() && mFilter.empty())
        {
            if (!AeloPhoto::cameraMode()) return false;
            click(Job::Camera, {});
            return true;
        }
        back();
        return true;
    }
    if (mEditing) return false;
    if (mSearch->hasFocus())
    {
        if (key != KEY_DOWN) return false;
        gFocusMgr.setKeyboardFocus(this);
        return true;
    }
    switch (key)
    {
        case KEY_LEFT: jump(-1); break;
        case KEY_RIGHT: jump(1); break;
        case KEY_UP: jump(mSelected.empty() ? -mColumns : -1); break;
        case KEY_DOWN: jump(mSelected.empty() ? mColumns : 1); break;
        case KEY_RETURN:
            if (mSelected.empty() && mIndex < S32(mTiles.size())) click(folders() ? Job::Browse : Job::Detail, mTiles[mIndex].id);
            else if (!mSelected.empty()) back();
            break;
        case 'F':
            if (!mSelected.empty()) click(Job::Star, mSelected);
            else if (!folders() && mIndex < S32(mTiles.size())) click(Job::Star, mTiles[mIndex].id);
            break;
        default: return false;
    }
    return true;
}
}

bool handleStudioEscape(LLView* focus)
{
    if (!focus || !focus->isInVisibleChain()) return false;
    auto* panel = dynamic_cast<Gallery*>(focus);
    if (!panel) panel = focus->getParentByType<Gallery>();
    return panel && panel->handleKeyHere(KEY_ESCAPE, MASK_NONE);
}

LLPanel* createPanel(const LLRect& area)
{
    LLPanel::Params p;
    p.name("aelo_photo_vault");
    p.rect(area);
    return new Gallery(p);
}
} // namespace AeloPhotoVault
