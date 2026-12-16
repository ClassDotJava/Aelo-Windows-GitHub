/** Aelo Settings: the redesigned preferences window. LGPL-2.1-only. */
#pragma once

#include "llaeloscrollfloater.h"
#include "llrect.h"
#include "llsd.h"
#include <functional>
#include <map>
#include <string>
#include <vector>

class LLColorSwatchCtrl;
class LLLineEditor;
class LLPanel;

// One window for every setting. Each setting the classic Preferences window
// offers is here as a native row (generated from the classic panels), along
// with its side effects, the classic buttons as native actions, notification
// pop-ups, chat colours, upload folders and click actions. Key bindings and
// the game controller keep their classic editors, hosted inside this window.
// Settings save as they change; Undo puts back what this window changed.
class LLFloaterAeloSettings final : public LLAeloScrollFloater
{
public:
    explicit LLFloaterAeloSettings(const LLSD& key) : LLAeloScrollFloater(key) {}
    bool postBuild() override;
    void onOpen(const LLSD& key) override;
    void onClose(bool quitting) override;
    void draw() override;
    bool handleMouseDown(S32 x, S32 y, MASK mask) override;
    bool handleMouseUp(S32 x, S32 y, MASK mask) override;
    void onMouseCaptureLost() override;
    bool handleHover(S32 x, S32 y, MASK mask) override;
    bool handleScrollWheel(S32 x, S32 y, S32 clicks) override;

private:
    struct Hit
    {
        LLRect rect;
        std::function<void()> click;
        std::function<void(S32)> drag;
    };
    void hit(const LLRect& box, std::function<void()> click);
    void drag(const LLRect& box, std::function<void(S32)> move);
    bool over(const LLRect& box) const;
    void remember(const std::string& setting, bool account);
    void changed(const std::string& setting);
    void undo();
    void toast(const std::string& text);
    void runAction(const std::string& id);
    void editText(const std::string& setting, bool account, const LLRect& box);
    LLPanel* hosted(const char* panelClass, const char* file, LLPanel*& slot);
    void applyHosted();

    void drawSidebar(const LLRect& area);
    void drawSection(const LLRect& area);
    void drawGraphicsLooks(const LLRect& area, S32& y);
    void drawSearch(const LLRect& area);
    S32 drawCard(const std::string& title, const std::vector<size_t>& entries, const LLRect& box, bool measureOnly);
    S32 drawEntry(size_t index, S32 left, S32 right, S32 y, bool measureOnly);
    S32 drawColors(const LLRect& area, S32 y);
    S32 drawPopups(const LLRect& area, S32 y);
    S32 drawUploads(const LLRect& area, S32 y);
    S32 drawClickActions(const LLRect& area, S32 y);
    S32 drawControls(const LLRect& area, S32 y);
    S32 drawVoiceDevices(const LLRect& area, S32 y);

    std::string mSection = "general";
    std::string mControlsTab = "keys";
    LLLineEditor* mSearch = nullptr;
    LLLineEditor* mEdit = nullptr;
    LLColorSwatchCtrl* mColorPicker = nullptr;
    std::string mEditing;
    bool mEditingAccount = false;
    LLPanel* mKeys = nullptr;
    LLPanel* mGamepad = nullptr;
    LLPanel* mVoice = nullptr;
    bool mVoiceReady = false;
    std::vector<Hit> mHits;
    std::function<void(S32)> mDrag;
    std::map<std::string, LLSD> mBefore; // "c:" or "a:" + setting -> value before this window changed it
    std::map<std::string, LLSD> mColorsBefore;
    S32 mScroll = 0, mMaxScroll = 0, mMouseX = -1, mMouseY = -1;
    S32 mSidebarScroll = 0, mSidebarMaxScroll = 0;
    std::string mToast;
    F64 mToastUntil = 0.;
};

// Search everything: settings whose name or explanation matches, with the
// section that shows them (open aelo_settings with that section as its key).
struct AeloSettingsMatch { std::string label, detail, section; };
std::vector<AeloSettingsMatch> aeloSearchSettings(const std::string& query, size_t limit);
