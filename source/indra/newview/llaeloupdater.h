/** Aelo updates: find, download, check and install new versions from inside the viewer. SPDX-License-Identifier: LGPL-2.1-only
 *
 * Asks the Aelo website which build is newest for this computer
 * (/api/viewer/latest, only the channel and platform are sent), downloads the
 * installer from Aelo's GitHub release, and checks its SHA-256 fingerprint
 * against the one published with the release before it may install. A file
 * that does not match, or a release without a fingerprint, is never run.
 * Installs on "Restart and update" or when you quit. */
#pragma once
#include "llaelomotionmath.h"
#include "llfloater.h"
#include <functional>
#include <string>
#include <vector>

// The Aelo release this viewer is. Change it BEFORE starting the build, and
// publish on the website under the same number: a viewer that thinks it is
// older than the website says keeps asking to update. The installer build
// reads it back from the finished viewer and stops if the two differ.
#define AELO_RELEASE_NUMBER "1.6.2"
inline constexpr const char* AELO_RELEASE_VERSION = AELO_RELEASE_NUMBER;

namespace AeloUpdater
{
enum class State { Idle, Checking, UpToDate, Available, Downloading, Ready, Failed };
State state();
// Every frame from the viewer window: checks once, a little after login.
void update();
// Ask the website now; `show` opens the Updates window with the result.
void checkNow(bool show);
// Called as a quit starts: runs a downloaded, checked installer.
void launchOnQuit();
// Version text "0.84" and the release notes, once known.
std::string latestVersion();
std::string notes();
}

class LLFloaterAeloUpdater final : public LLFloater
{
public:
    explicit LLFloaterAeloUpdater(const LLSD& key) : LLFloater(key) {}
    void onOpen(const LLSD& key) override;
    void draw() override;
    bool handleMouseDown(S32 x, S32 y, MASK mask) override;
private:
    struct Hit { LLRect box; std::function<void()> click; };
    void button(const LLRect& box, const std::string& label, bool primary, std::function<void()> click);
    std::vector<Hit> mHits;
    AeloMotion::Presence mOpen;
    S32 mMouseX = -1, mMouseY = -1;
};
