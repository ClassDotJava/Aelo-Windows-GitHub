/** Aelo updates. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaeloupdater.h"
#include "llaelomotion.h"
#include "llappviewer.h"
#include "llaurexaprofiledraw.h"
#include "llcorehttputil.h"
#include "llcoros.h"
#include "lldir.h"
#include "llfile.h"
#include "llfloateraurexarp.h" // AeloRPDraw
#include "llfloaterreg.h"
#include "llnotificationsutil.h"
#include "llframetimer.h"
#include "llprocess.h"
#include "llrender2dutils.h"
#include "llstartup.h"
#include "llui.h"
#include "llversioninfo.h"
#include "llviewercontrol.h"
#include <openssl/evp.h>
#include <cctype>
#include <fstream>
#include <sstream>

namespace AeloUpdater
{
namespace
{
State current = State::Idle;
std::string version, releaseNotes, url, fingerprint, file, problem;
bool checkedThisSession = false, installOnQuit = false, launched = false;
F64 loggedInAt = 0.;

const char* slot()
{
#if LL_WINDOWS
    return "windows-x64";
#elif LL_DARWIN
    return "macos-universal";
#else
    return "linux-x64";
#endif
}

// "0.84" > "0.83", "1.0" > "0.99"; any text after the numbers is ignored.
int compareVersions(const std::string& a, const std::string& b)
{
    std::istringstream x(a), y(b);
    for (int i = 0; i < 6; ++i)
    {
        long p = 0, q = 0;
        std::string part;
        if (std::getline(x, part, '.')) p = std::strtol(part.c_str(), nullptr, 10);
        if (std::getline(y, part, '.')) q = std::strtol(part.c_str(), nullptr, 10);
        if (p != q) return p < q ? -1 : 1;
    }
    return 0;
}

std::string sha256(const std::vector<U8>& data)
{
    unsigned char digest[EVP_MAX_MD_SIZE];
    unsigned int length = 0;
    if (!EVP_Digest(data.data(), data.size(), digest, &length, EVP_sha256(), nullptr)) return {};
    static const char* hex = "0123456789abcdef";
    std::string out;
    for (unsigned int i = 0; i < length; ++i) { out += hex[digest[i] >> 4]; out += hex[digest[i] & 15]; }
    return out;
}

std::string folder() { return gDirUtilp->getExpandedFilename(LL_PATH_CACHE, "aelo_updates"); }

// The installer's own name from the release link, made safe for a file name.
std::string fileName()
{
    std::string name = url.substr(url.find_last_of('/') + 1);
    std::string safe;
    for (char ch : name) safe += std::isalnum(static_cast<unsigned char>(ch)) || ch == '.' || ch == '-' || ch == '_' ? ch : '_';
    if (safe.empty()) safe = "AeloSetup";
    return gDirUtilp->getExpandedFilename(LL_PATH_CACHE, "aelo_updates", safe);
}

void openWindow() { LLFloaterReg::showInstance("aelo_updater", LLSD(), false); }

void download()
{
    if (current == State::Downloading || url.empty()) return;
    if (fingerprint.size() != 64)
    {
        // Without a published fingerprint the file can't be checked: never install it.
        current = State::Failed;
        problem = "This release has no fingerprint, so it can't be checked here. Download it from the Aelo website.";
        return;
    }
    current = State::Downloading;
    LLCoros::instance().launch("AeloUpdaterDownload", []
    {
        LLCoreHttpUtil::HttpCoroutineAdapter::ptr_t adapter(
            new LLCoreHttpUtil::HttpCoroutineAdapter("AeloUpdaterDownload", LLCore::HttpRequest::DEFAULT_POLICY_ID));
        LLCore::HttpRequest::ptr_t request(new LLCore::HttpRequest);
        LLCore::HttpOptions::ptr_t options(new LLCore::HttpOptions);
        options->setFollowRedirects(true);
        options->setTransferTimeout(1800);
        const LLSD result = adapter->getRawAndSuspend(request, url, options);
        const auto status = LLCoreHttpUtil::HttpCoroutineAdapter::getStatusFromLLSD(
            result[LLCoreHttpUtil::HttpCoroutineAdapter::HTTP_RESULTS]);
        if (!status)
        {
            current = State::Failed;
            problem = "The download didn't finish. Check your connection and try again.";
            return;
        }
        const auto& raw = result[LLCoreHttpUtil::HttpCoroutineAdapter::HTTP_RESULTS_RAW].asBinary();
        if (raw.empty() || sha256(raw) != fingerprint)
        {
            current = State::Failed;
            problem = "The downloaded file didn't match the release's fingerprint, so it was thrown away. Nothing was installed.";
            return;
        }
        LLFile::mkdir(folder());
        file = fileName();
        {
            std::ofstream out(file, std::ios::binary | std::ios::trunc);
            out.write(reinterpret_cast<const char*>(raw.data()), std::streamsize(raw.size()));
            if (!out) { current = State::Failed; problem = "The update couldn't be saved on this computer."; return; }
        }
        current = State::Ready;
        installOnQuit = gSavedSettings.getBOOL("AeloUpdateInstallOnQuit");
        openWindow();
    });
}

// The installer that ran last, and the build that ran it. Once another build
// is running that installer did its job, so it is never offered again, even
// if it was published under a newer number than it has inside.
bool alreadyInstalled()
{
    const std::string last = gSavedSettings.getString("AeloUpdateInstalled");
    return fingerprint.size() == 64 && last.rfind(fingerprint + " ", 0) == 0
        && last.substr(fingerprint.size() + 1) != LLVersionInfo::instance().getVersion();
}

void launchInstaller()
{
    if (launched || file.empty() || !LLFile::isfile(file)) return;
    LLProcess::Params params;
#if LL_DARWIN
    params.executable = "/usr/bin/open";
    params.args.add(file);
#else
    params.executable = file;
#endif
    params.autokill = false;
    launched = LLProcess::create(params) != nullptr;
    if (launched) gSavedSettings.setString("AeloUpdateInstalled", fingerprint + " " + LLVersionInfo::instance().getVersion());
}
}

State state() { return current; }
std::string latestVersion() { return version; }
std::string notes() { return releaseNotes; }

void checkNow(bool show)
{
    if (current == State::Checking || current == State::Downloading) { if (show) openWindow(); return; }
    current = State::Checking;
    checkedThisSession = true;
    if (show) openWindow();
    LLCoros::instance().launch("AeloUpdaterCheck", [show]
    {
        std::string server = gSavedSettings.getString("AeloUpdateServer");
        while (!server.empty() && server.back() == '/') server.pop_back();
        LL_INFOS("AeloUpdater") << "This is Aelo release " AELO_RELEASE_NUMBER "." << LL_ENDL;
        const std::string channel = gSavedSettings.getString("AeloUpdateChannel") == "preview" ? "preview" : "stable";
        LLCoreHttpUtil::HttpCoroutineAdapter::ptr_t adapter(
            new LLCoreHttpUtil::HttpCoroutineAdapter("AeloUpdaterCheck", LLCore::HttpRequest::DEFAULT_POLICY_ID));
        LLCore::HttpRequest::ptr_t request(new LLCore::HttpRequest);
        const LLSD result = adapter->getJsonAndSuspend(request, server + "/api/viewer/latest?channel=" + channel + "&slot=" + slot());
        const auto status = LLCoreHttpUtil::HttpCoroutineAdapter::getStatusFromLLSD(
            result[LLCoreHttpUtil::HttpCoroutineAdapter::HTTP_RESULTS]);
        if (!status || !result.has("version") || !result.has("url"))
        {
            current = status.getType() == 404 ? State::UpToDate : State::Failed;
            problem = current == State::Failed ? "Couldn't reach the Aelo website. Try again later." : std::string();
            return;
        }
        version = result["version"].asString();
        releaseNotes = result["notes"].asString();
        url = result["url"].asString();
        fingerprint = result["sha256"].asString();
        LLStringUtil::toLower(fingerprint);
        if (url.rfind("https://", 0) != 0 || compareVersions(AELO_RELEASE_VERSION, version) >= 0 || alreadyInstalled())
        {
            current = State::UpToDate;
            return;
        }
        current = State::Available;
        // Turning automatic downloads on in Settings is also a clear OK.
        if (!gSavedSettings.getBOOL("AeloUpdateAutoAsked") && !gSavedSettings.getBOOL("AeloUpdateAutoDownload"))
        {
            // Second Life's viewer rules: automatic updating needs the user's clear OK.
            // Ask once; until then nothing downloads or installs by itself.
            LLSD args;
            args["VERSION"] = version;
            LLNotificationsUtil::add("AeloAutoUpdateConsent", args, LLSD(), [show](const LLSD& notice, const LLSD& response)
            {
                const bool yes = LLNotificationsUtil::getSelectedOption(notice, response) == 0;
                gSavedSettings.setBOOL("AeloUpdateAutoAsked", true);
                gSavedSettings.setBOOL("AeloUpdateAutoDownload", yes);
                gSavedSettings.setBOOL("AeloUpdateInstallOnQuit", yes);
                if (yes) download();
                else if (!show) openWindow();
                return false;
            });
        }
        else if (gSavedSettings.getBOOL("AeloUpdateAutoDownload")) download();
        else if (!show) openWindow();
    });
}

void update()
{
    if (checkedThisSession || LLStartUp::getStartupState() != STATE_STARTED) return;
    const F64 now = LLFrameTimer::getElapsedSeconds();
    if (loggedInAt <= 0.) loggedInAt = now;
    // A little after login, so it never competes with your world loading.
    if (now - loggedInAt < 45. || !gSavedSettings.getBOOL("AeloUpdateCheck")) return;
    checkNow(false);
}

void launchOnQuit()
{
    if (current == State::Ready && installOnQuit) launchInstaller();
}

void startDownload() { download(); }
void restartAndInstall()
{
    launchInstaller();
    if (launched) LLAppViewer::instance()->requestQuit();
}
void setInstallOnQuit(bool on) { installOnQuit = on; }
bool installsOnQuit() { return installOnQuit; }
std::string failure() { return problem; }
}

// ---- The Updates window ----------------------------------------------------------
namespace AeloUpdater
{
void startDownload();
void restartAndInstall();
void setInstallOnQuit(bool on);
bool installsOnQuit();
std::string failure();
}

void LLFloaterAeloUpdater::onOpen(const LLSD& key)
{
    LLFloater::onOpen(key);
    mOpen.spring.snap(0.f);
    mOpen.show(true);
}

void LLFloaterAeloUpdater::button(const LLRect& box, const std::string& label, bool primary, std::function<void()> click)
{
    const auto c = AeloRPDraw::colors();
    const bool over = box.pointInRect(mMouseX, mMouseY);
    if (primary)
    {
        const LLColor4 face = over ? AurexaProfileDraw::mix(c.accent, LLColor4::white, .1f) : c.accent;
        AurexaProfileDraw::rounded(box, 10.f, face, face);
        AeloRPDraw::text(label, box.getCenterX(), box.getCenterY(), c.light ? LLColor4::white : LLColor4(.05f, .06f, .08f, 1.f), true, box.getWidth() - 8, 1);
    }
    else
    {
        AurexaProfileDraw::rounded(box, 10.f, c.text % (over ? .3f : .16f), c.text % (over ? .3f : .16f));
        LLRect hole(box);
        hole.stretch(-1);
        AurexaProfileDraw::rounded(hole, 9.f, c.surface, c.surface);
        AeloRPDraw::text(label, box.getCenterX(), box.getCenterY(), c.text, false, box.getWidth() - 8, 1);
    }
    mHits.push_back({box, std::move(click)});
}

void LLFloaterAeloUpdater::draw()
{
    if (isMinimized()) { LLFloater::draw(); return; }
    using AeloUpdater::State;
    const auto c = AeloRPDraw::colors();
    const S32 W = getRect().getWidth(), H = getRect().getHeight();
    S32 mx = 0, my = 0;
    LLUI::getInstance()->getMousePositionLocal(this, &mx, &my);
    mMouseX = mx;
    mMouseY = my;
    mHits.clear();
    AeloMotion::step(mOpen);
    AurexaProfileDraw::rounded(getLocalRect(), 14.f, c.rim, c.rim);
    LLRect inner = getLocalRect();
    inner.stretch(-1);
    AurexaProfileDraw::rounded(inner, 13.f, c.surface, c.surface);
    AeloRPDraw::text("Aelo updates", 20, H - 26, c.text, true, 200, 0, false);
    AeloRPDraw::text(gSavedSettings.getString("AeloUpdateChannel") == "preview" ? "Preview channel" : "Stable channel",
        20 + AeloRPDraw::textWidth("Aelo updates", true, false) + 12, H - 26, c.muted, false, 160);
    button(LLRect(W - 44, H - 12, W - 12, H - 40), "\xC3\x97", false, [this] { closeFloater(); });
    gl_rect_2d(1, H - 52, W - 1, H - 53, c.text % .07f);

    const S32 cx = W / 2, mid = H / 2 + 20;
    const std::string mine = std::string("You have Aelo ") + AELO_RELEASE_VERSION;
    const std::string latest = AeloUpdater::latestVersion();
    switch (AeloUpdater::state())
    {
    case State::Idle:
    case State::Checking:
        AeloRPDraw::text("Checking for updates\xE2\x80\xA6", cx, mid, c.text, true, W - 40, 1, false);
        AeloRPDraw::text(mine, cx, mid - 26, c.muted, false, W - 40, 1);
        break;
    case State::UpToDate:
        AeloRPDraw::text("You're up to date", cx, mid, c.text, true, W - 40, 1, false);
        AeloRPDraw::text(mine + " \xC2\xB7 the newest on this channel", cx, mid - 26, c.muted, false, W - 40, 1);
        button(LLRect(cx - 80, 100, cx + 80, 60), "Check again", false, [] { AeloUpdater::checkNow(true); });
        break;
    case State::Available:
        AeloRPDraw::text("Aelo " + latest + " is available", cx, mid + 40, c.text, true, W - 40, 1, false);
        AeloRPDraw::text(mine, cx, mid + 14, c.muted, false, W - 40, 1);
        AeloRPDraw::text(AeloUpdater::notes().substr(0, 200), cx, mid - 20, c.muted, false, W - 60, 1);
        button(LLRect(W - 200, 76, W - 20, 36), "Download update", true, [] { AeloUpdater::startDownload(); });
        button(LLRect(W - 360, 76, W - 210, 36), "Remind me later", false, [this] { closeFloater(); });
        break;
    case State::Downloading:
    {
        AeloRPDraw::text("Downloading Aelo " + latest, cx, mid + 24, c.text, true, W - 40, 1, false);
        AeloRPDraw::text("Keep playing; it downloads in the background.", cx, mid, c.muted, false, W - 40, 1);
        // An indeterminate bar: a soft accent band gliding along the track.
        const LLRect track(40, mid - 30, W - 40, mid - 38);
        AurexaProfileDraw::rounded(track, 4.f, c.text % .1f, c.text % .1f);
        const F32 t = F32(std::fmod(LLFrameTimer::getElapsedSeconds() * .5, 1.0));
        const S32 band = track.getWidth() / 4, x = track.mLeft + ll_round(t * F32(track.getWidth() + band)) - band;
        LLRect glide(llmax(track.mLeft, x), track.mTop, llmin(track.mRight, x + band), track.mBottom);
        if (glide.getWidth() > 2) AurexaProfileDraw::rounded(glide, 4.f, c.accent, c.accent);
        AeloRPDraw::text("Step 1 Download \xC2\xB7 Step 2 Check fingerprint \xC2\xB7 Step 3 Install", cx, mid - 60, c.muted, false, W - 40, 1);
        break;
    }
    case State::Ready:
        AeloRPDraw::text("Aelo " + latest + " is ready", cx, mid + 24, c.text, true, W - 40, 1, false);
        AeloRPDraw::text("Downloaded and checked: its fingerprint matches the release.", cx, mid, c.muted, false, W - 40, 1);
        AeloRPDraw::text("Your settings, saved logins and themes are kept.", cx, mid - 20, c.muted, false, W - 40, 1);
        button(LLRect(W - 220, 76, W - 20, 36), "Restart and update", true, [] { AeloUpdater::restartAndInstall(); });
        button(LLRect(W - 400, 76, W - 230, 36), AeloUpdater::installsOnQuit() ? "Installs when you quit" : "Install when I quit", false,
            [] { AeloUpdater::setInstallOnQuit(true); });
        break;
    case State::Failed:
        AeloRPDraw::text("The update couldn't finish", cx, mid + 14, c.text, true, W - 40, 1, false);
        AeloRPDraw::text(AeloUpdater::failure(), cx, mid - 12, c.muted, false, W - 40, 1);
        button(LLRect(cx - 80, 100, cx + 80, 60), "Try again", false, [] { AeloUpdater::checkNow(true); });
        break;
    }
    if (AeloUpdater::state() == State::Downloading || AeloUpdater::state() == State::Checking) dirtyRect();
    LLFloater::draw();
}

bool LLFloaterAeloUpdater::handleMouseDown(S32 x, S32 y, MASK mask)
{
    for (auto it = mHits.rbegin(); it != mHits.rend(); ++it)
        if (it->box.pointInRect(x, y))
        {
            const auto click = it->click;
            click();
            return true;
        }
    return LLFloater::handleMouseDown(x, y, mask);
}
