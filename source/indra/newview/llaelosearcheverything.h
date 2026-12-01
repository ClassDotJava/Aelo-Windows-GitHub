/** Halo: Search everything. SPDX-License-Identifier: LGPL-2.1-only
 *
 * One box over places (landmarks and where you have been), your inventory,
 * friends, tools and settings. Results are grouped, each with what Enter will
 * do (Teleport, Wear, Open, Chat). Filter chips narrow it to one kind; the
 * arrow keys move, Enter acts, Esc closes. "Go to a place" opens the full Go
 * to window for coordinates and region names. */
#pragma once
#include "llaelomotionmath.h"
#include "llfloater.h"
#include <functional>
#include <string>
#include <vector>

class LLLineEditor;

class LLFloaterAeloSearchEverything final : public LLFloater
{
public:
    explicit LLFloaterAeloSearchEverything(const LLSD& key) : LLFloater(key) {}
    bool postBuild() override;
    void onOpen(const LLSD& key) override;
    void draw() override;
    bool handleMouseDown(S32 x, S32 y, MASK mask) override;
    bool handleKeyHere(KEY key, MASK mask) override;
    bool handleScrollWheel(S32 x, S32 y, S32 clicks) override;
    // Opens it (Ctrl+Shift+K and the Halo search button).
    static void show();

private:
    enum class Kind { Place, Inventory, Person, Tool, Setting };
    struct Result
    {
        Kind kind;
        std::string title, detail, verb;
        std::function<void()> act;
    };
    struct Hit { LLRect box; std::function<void()> click; };

    void search();
    void run(size_t index);
    void move(S32 by);

    std::vector<Result> mResults;
    std::vector<Hit> mHits;
    LLLineEditor* mQuery = nullptr;
    std::string mLastQuery = "\x01";
    S32 mFilter = -1; // -1: everything, else a Kind
    S32 mSelected = 0, mScroll = 0, mMouseX = -1, mMouseY = -1;
    AeloMotion::Presence mOpen;
    AeloMotion::Spring mSelectY;
};
