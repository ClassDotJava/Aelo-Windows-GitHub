#ifndef LL_AELO_GO_TO_H
#define LL_AELO_GO_TO_H

#include "llagent.h"
#include "llagentui.h"
#include "llnotificationsutil.h"
#include "llaurexarlv.h"
#include "llclipboard.h"
#include "llcombobox.h"
#include "llcommandhandler.h"
#include "llfloaterreg.h"
#include "llfloaterworldmap.h"
#include "llframetimer.h"
#include "llinventorymodel.h"
#include "llinventorymodelbackgroundfetch.h"
#include "llinventoryobserver.h"
#include "lllandmarkactions.h"
#include "lllineeditor.h"
#include "llscrolllistctrl.h"
#include "llslurl.h"
#include "llteleporthistory.h"
#include "lltextbox.h"
#include "lluri.h"
#include "llurldispatcher.h"
#include "llviewercontrol.h"
#include "llviewernetwork.h"
#include "llworldmap.h"
#include "llworldmapmessage.h"
#include <cctype>
#include <cmath>
#include <deque>
#include <iomanip>
#include <locale>
#include <optional>
#include <sstream>
#include <utility>

class LLAeloGoTo final : public LLFloater, private LLInventoryObserver
{
public:
    explicit LLAeloGoTo(const LLSD& key) : LLFloater(key) {}

    ~LLAeloGoTo() override
    {
        if (mObservingInventory) gInventory.removeObserver(this);
    }

    static bool enabled()
    {
        return gAgent.getRegion() && gSavedSettings.getBOOL("AeloGoToEnabled");
    }

    static bool open(const std::string& input = {})
    {
        if (!enabled())
        {
            return false;
        }
        return LLFloaterReg::showInstance("aelo_go_to", input, true) != nullptr;
    }

    static bool isLocationLink(const std::string& input)
    {
        if (input.size() > 1024 || input.find("://") == std::string::npos ||
            LLStringUtil::containsNonprintable(input))
        {
            return false;
        }
        return input.rfind("hop://", 0) == 0 || LLSLURL(input).getType() == LLSLURL::LOCATION;
    }

    static bool clipboardEnabled()
    {
        return enabled() && gSavedSettings.getBOOL("AeloGoToClipboard") &&
            !AurexaRLV::blocked("showloc");
    }

    static void captureClipboard(const LLWString& value)
    {
        auto& suggestion = clipboard();
        if (!clipboardEnabled())
        {
            suggestion = {};
            return;
        }
        if (suggestion.account != gAgent.getID())
        {
            suggestion = {};
            suggestion.account = gAgent.getID();
        }
        if (value.size() > 1024)
        {
            return;
        }
        std::string link = wstring_to_utf8str(value);
        LLStringUtil::trim(link);
        if (!isLocationLink(link))
        {
            return;
        }
        const auto hash = std::hash<std::string>{}(link);
        if (suggestion.lastHash && *suggestion.lastHash == hash)
        {
            return;
        }
        suggestion.lastHash = hash;
        suggestion.link = std::move(link);
        suggestion.expires = LLFrameTimer::getElapsedSeconds() + 120.;
        ++suggestion.revision;
    }

    static unsigned clipboardRevision()
    {
        clipboardLink();
        return clipboard().revision;
    }

    static std::string clipboardLabel()
    {
        const auto& link = clipboardLink();
        if (link.empty()) return {};
        const auto region = LLSLURL(link).getRegion();
        return region.empty() ? "Preview copied location" : "Go to " + region + "?";
    }

    // Copies a location link. The viewer does not offer it back as a
    // "Go to?" suggestion, since you copied it yourself.
    static bool copyLink(const std::string& link)
    {
        if (link.empty() || AurexaRLV::blocked("showloc")) return false;
        const auto value = utf8str_to_wstring(link);
        if (!LLClipboard::instance().copyToClipboard(value, 0, static_cast<S32>(value.size()))) return false;
        auto& suggestion = clipboard();
        suggestion.account = gAgent.getID();
        suggestion.lastHash = std::hash<std::string>{}(link);
        return true;
    }

    // Where you are now, as a Second Life map link.
    static std::string hereLink()
    {
        if (!gAgent.getRegion()) return {};
        LLSLURL slurl;
        LLAgentUI::buildSLURL(slurl);
        return slurl.getSLURLString();
    }

    static void tip(const std::string& message)
    {
        LLSD args;
        args["MESSAGE"] = message;
        LLNotificationsUtil::add("SystemMessageTip", args);
    }

    static void copyHere()
    {
        if (AurexaRLV::blocked("showloc")) { tip("Your location is hidden right now (RLV)."); return; }
        tip(copyLink(hereLink()) ? "Location link copied. Paste it in chat or a notecard." : "Couldn't copy your location. Try again.");
    }

    // A place link copied a moment ago, or nothing.
    static std::string copiedLink() { return clipboardLink(); }

    static void useClipboard(bool preview)
    {
        std::string link = std::exchange(clipboardLink(), std::string());
        if (!link.empty()) ++clipboard().revision;
        if (preview && !link.empty())
        {
            open(link);
        }
    }

    bool postBuild() override
    {
        mInput = getChild<LLLineEditor>("destination");
        mStatus = getChild<LLTextBox>("destination_status");
        mRecent = getChild<LLComboBox>("recent_destinations");
        mSaved = getChild<LLComboBox>("saved_destinations");
        mLandmarkSearch = getChild<LLLineEditor>("landmark_search");
        mLandmarkResults = getChild<LLScrollListCtrl>("landmark_results");
        mLandmarkSearch->setCommitOnFocusLost(false);
        mLandmarkSearch->setKeystrokeCallback([this](LLLineEditor*, void*) { scheduleLandmarks(); }, nullptr);
        mLandmarkSearch->setCommitCallback([this](LLUICtrl*, const LLSD&) { startLandmarkSearch(); });
        mLandmarkResults->setCommitOnSelectionChange(true);
        mLandmarkResults->setCommitCallback([this](LLUICtrl*, const LLSD&)
        {
            getChild<LLUICtrl>("preview_landmark")->setEnabled(mLandmarkResults->getFirstSelected() != nullptr);
        });
        mLandmarkResults->setDoubleClickCallback([this] { selectLandmark(); });
        getChild<LLUICtrl>("preview_landmark")->setCommitCallback(
            [this](LLUICtrl*, const LLSD&) { selectLandmark(); });
        mInput->setCommitOnFocusLost(false);
        mInput->setCommitCallback([this](LLUICtrl*, const LLSD&) { resolve(); });
        mInput->setKeystrokeCallback([this](LLLineEditor*, void*) { changed(); }, nullptr);
        mRecent->setCommitCallback([this](LLUICtrl*, const LLSD& value)
        {
            if (value.isArray() && value.size() == 3 && !AurexaRLV::blocked("showloc"))
            {
                mInput->setText(std::string());
                changed();
                mGlobal.setValue(value);
                beginLookup();
            }
        });
        mSaved->setCommitCallback([this](LLUICtrl*, const LLSD& value)
        {
            mInput->setText(value.asString());
            resolve();
        });
        getChild<LLUICtrl>("check_destination")->setCommitCallback(
            [this](LLUICtrl*, const LLSD&) { resolve(); });
        getChild<LLUICtrl>("travel")->setCommitCallback(
            [this](LLUICtrl*, const LLSD&) { travel(); });
        getChild<LLUICtrl>("destination_map")->setCommitCallback(
            [this](LLUICtrl*, const LLSD&) { showMap(); });
        getChild<LLUICtrl>("save_destination")->setCommitCallback(
            [this](LLUICtrl*, const LLSD&) { save(); });
        getChild<LLUICtrl>("copy_link")->setCommitCallback(
            [this](LLUICtrl*, const LLSD&) { copyDestination(); });
        getChild<LLUICtrl>("places")->setCommitCallback(
            [](LLUICtrl*, const LLSD&) { LLFloaterReg::showInstance("places"); });
        changed();
        return true;
    }

    void onOpen(const LLSD& key) override
    {
        mSession = gAgent.getSessionID();
        if (!mObservingInventory)
        {
            gInventory.addObserver(this);
            mObservingInventory = true;
        }
        mFetchLandmarkFolders = true;
        scheduleLandmarks();
        refreshLists();
        if (!key.asString().empty())
        {
            mInput->setText(key.asString());
            resolve();
        }
        mInput->setFocus(true);
        mInput->selectAll();
    }

    void onClose(bool) override
    {
        if (mObservingInventory)
        {
            gInventory.removeObserver(this);
            mObservingInventory = false;
        }
        mLandmarkFolders.clear();
        changed();
    }

    void draw() override
    {
        const F64 now = LLFrameTimer::getElapsedSeconds();
        if (mSession != gAgent.getSessionID() || !enabled())
        {
            closeFloater();
            return;
        }
        updateLandmarks(now);
        if (mValidateAt && now >= mValidateAt)
        {
            resolve();
        }
        if (mPending && now >= mCheckAt)
        {
            mCheckAt = now + .25;
            if (mLandmarkPending)
            {
                const auto* item = landmarkItem(mLandmark);
                if (!item || item->getAssetUUID() != mLandmarkAsset)
                {
                    changed();
                    status("This landmark is no longer available.");
                }
                else if (LLLandmarkActions::getLandmarkGlobalPos(mLandmark, mGlobal))
                {
                    mLandmarkPending = false;
                    beginLookup();
                }
                else if (now >= mTimeout)
                {
                    mLandmarkPending = mPending = false;
                    status("Could not load the landmark. Select it again to retry.");
                }
            }
            else if (auto* sim = region())
            {
                inspect(*sim);
            }
            else if (now >= mTimeout)
            {
                mPending = false;
                status("Region unavailable. Check the name or try again.");
            }
        }
        LLFloater::draw();
    }

private:
    struct LandmarkFolder
    {
        LLUUID id;
        size_t item = 0;
        size_t category = 0;
    };

    static bool landmarksRestricted()
    {
        return AurexaRLV::blocked("showloc") || AurexaRLV::blocked("showinv");
    }

    static const LLViewerInventoryItem* landmarkItem(const LLUUID& id)
    {
        const auto* item = gInventory.getItem(id);
        const auto trash = gInventory.findCategoryUUIDForType(LLFolderType::FT_TRASH);
        return item && item->getType() == LLAssetType::AT_LANDMARK &&
            item->getAssetUUID().notNull() &&
            (trash.isNull() || !gInventory.isObjectDescendentOf(id, trash)) ? item : nullptr;
    }

    void changed(U32 mask) override
    {
        if (mask & (ADD | REMOVE | LABEL | STRUCTURE | INTERNAL))
            scheduleLandmarks();
    }

    void scheduleLandmarks()
    {
        mLandmarkFolders.clear();
        mLandmarkSearchAt = LLFrameTimer::getElapsedSeconds() + .25;
    }

    void startLandmarkSearch()
    {
        mLandmarkFolders.clear();
        mLandmarkResults->clearRows();
        getChild<LLUICtrl>("preview_landmark")->setEnabled(false);
        mLandmarkSearchAt = 0.;
        if (landmarksRestricted())
        {
            mLandmarkResults->setCommentText("Landmarks are hidden by RLV.");
            return;
        }
        if (!gInventory.isInventoryUsable())
        {
            mLandmarkResults->setCommentText("Loading inventory…");
            scheduleLandmarks();
            return;
        }
        mLandmarkFilter = utf8str_tolower(utf8str_trim(mLandmarkSearch->getText()));
        for (const auto folder : {LLFolderType::FT_LANDMARK, LLFolderType::FT_FAVORITE})
        {
            const auto id = gInventory.findCategoryUUIDForType(folder);
            if (id.isNull()) continue;
            mLandmarkFolders.push_back({id});
            if (mFetchLandmarkFolders)
                LLInventoryModelBackgroundFetch::instance().start(id);
        }
        mFetchLandmarkFolders = false;
        mLandmarkResults->setCommentText(mLandmarkFolders.empty()
            ? "Landmarks and Favorites are unavailable." : "Searching Landmarks and Favorites…");
    }

    void updateLandmarks(F64 now)
    {
        const bool restricted = landmarksRestricted();
        if (restricted != mLandmarksHidden)
        {
            mLandmarksHidden = restricted;
            startLandmarkSearch();
            if (restricted && mLandmark.notNull())
            {
                changed();
                status("Landmark preview is blocked by RLV.");
            }
        }
        if (mLandmarkSearchAt && now >= mLandmarkSearchAt) startLandmarkSearch();
        if (mLandmarkFolders.empty()) return;
        constexpr S32 limit = 60;
        for (size_t step = 0; step < 160 && !mLandmarkFolders.empty(); ++step)
        {
            // Re-read native arrays every slice. Inventory can change between frames.
            auto& folder = mLandmarkFolders.front();
            LLInventoryModel::cat_array_t* cats = nullptr;
            LLInventoryModel::item_array_t* items = nullptr;
            gInventory.getDirectDescendentsOf(folder.id, cats, items);
            if (items && folder.item < items->size())
            {
                const auto* item = (*items)[folder.item++].get();
                if (!item || item->getType() != LLAssetType::AT_LANDMARK ||
                    utf8str_tolower(item->getName()).find(mLandmarkFilter) == std::string::npos)
                    continue;
                LLSD row;
                row["value"] = item->getUUID();
                row["columns"][0]["column"] = "name";
                row["columns"][0]["value"] = item->getName();
                mLandmarkResults->addElement(row);
                if (mLandmarkResults->getItemCount() >= limit)
                {
                    mLandmarkFolders.clear();
                    return;
                }
            }
            else if (cats && folder.category < cats->size())
            {
                const auto child = (*cats)[folder.category++];
                if (child.notNull() && child->getUUID() != folder.id)
                    mLandmarkFolders.push_back({child->getUUID()});
            }
            else mLandmarkFolders.pop_front();
        }
        if (mLandmarkFolders.empty())
            mLandmarkResults->setCommentText("No matching landmarks in Landmarks or Favorites.");
    }

    void selectLandmark()
    {
        if (landmarksRestricted()) return;
        const LLUUID selected = mLandmarkResults->getSelectedValue().asUUID();
        const auto* item = landmarkItem(selected);
        if (!item)
        {
            status("This landmark is no longer available.");
            scheduleLandmarks();
            return;
        }
        mInput->setText(std::string());
        changed();
        mLandmark = selected;
        mLandmarkAsset = item->getAssetUUID();
        mLandmarkPending = mPending = true;
        const F64 now = LLFrameTimer::getElapsedSeconds();
        mCheckAt = now;
        mTimeout = now + 12.;
        status("Loading landmark…");
    }

    struct ClipboardSuggestion
    {
        LLUUID account;
        std::optional<size_t> lastHash;
        std::string link;
        F64 expires = 0.;
        unsigned revision = 0;
    };

    static ClipboardSuggestion& clipboard()
    {
        static ClipboardSuggestion suggestion;
        return suggestion;
    }

    static std::string& clipboardLink()
    {
        auto& suggestion = clipboard();
        if (!clipboardEnabled() || suggestion.account != gAgent.getID() ||
            LLFrameTimer::getElapsedSeconds() >= suggestion.expires)
        {
            if (!suggestion.link.empty())
            {
                suggestion.link.clear();
                ++suggestion.revision;
            }
        }
        return suggestion.link;
    }

    // Copy link: the chosen landmark, else the place looked up, else where you are.
    void copyDestination()
    {
        if (AurexaRLV::blocked("showloc")) { tip("Locations are hidden right now (RLV)."); return; }
        const LLUUID selected = mLandmarkResults->getFirstSelected() ? mLandmarkResults->getSelectedValue().asUUID() : LLUUID::null;
        LLVector3d where;
        if (selected.notNull() && !landmarksRestricted())
        {
            if (!LLLandmarkActions::getLandmarkGlobalPos(selected, where))
            {
                tip("That landmark is still loading. Click Copy link again in a moment.");
                return;
            }
        }
        else if (!mLink.empty())
        {
            tip(copyLink(mLink) ? "Link copied." : "Couldn't copy the link. Try again.");
            return;
        }
        else if (!mGlobal.isExactlyZero()) where = mGlobal;
        else { copyHere(); return; }
        LLLandmarkActions::getSLURLfromPosGlobal(where, [](std::string& slurl)
        {
            tip(copyLink(slurl) ? "Landmark link copied. Paste it in chat or a notecard." : "Couldn't copy the link. Try again.");
        });
    }

    void status(const std::string& message, bool travel = false, bool map = false)
    {
        mStatus->setText(message);
        const std::string label = mApp ? "Open link" : mCrossGrid ? "Copy start location" : "Teleport";
        getChild<LLUICtrl>("travel")->setLabelArg("[ACTION]", label);
        getChild<LLUICtrl>("travel")->setEnabled(travel);
        getChild<LLUICtrl>("destination_map")->setEnabled(map && !AurexaRLV::blocked("showworldmap"));
        getChild<LLUICtrl>("save_destination")->setEnabled(travel && map);
    }

    void changed()
    {
        mPending = mReady = mApp = mCrossGrid = false;
        mLandmarkPending = false;
        mLandmark.setNull();
        mLandmarkAsset.setNull();
        mRegion.clear();
        mLink.clear();
        mGlobal.clear();
        const F64 now = LLFrameTimer::getElapsedSeconds();
        mValidateAt = mInput->getText().empty() ? 0. : now + .45;
        status("Enter a region name or paste a Second Life map link.");
    }

    static bool parseCoordinate(const std::string& text, F32& coordinate)
    {
        if (text.empty() || text.size() > 16 ||
            text.find_first_not_of("0123456789.") != std::string::npos)
        {
            return false;
        }
        std::istringstream stream(text);
        stream.imbue(std::locale::classic());
        return (stream >> coordinate) && stream.eof() && std::isfinite(coordinate);
    }

    static bool validEscapes(const std::string& text)
    {
        for (auto pos = text.find('%'); pos != std::string::npos; pos = text.find('%', pos + 3))
        {
            if (text.size() - pos < 3 || !std::isxdigit(static_cast<unsigned char>(text[pos + 1])) ||
                !std::isxdigit(static_cast<unsigned char>(text[pos + 2])))
            {
                return false;
            }
        }
        return true;
    }

    void resolve()
    {
        changed();
        mValidateAt = 0.;
        std::string input = mInput->getText();
        LLStringUtil::trim(input);
        if (input.empty())
        {
            return;
        }
        if (AurexaRLV::blocked("showloc"))
        {
            status("Location preview is blocked by RLV.");
            return;
        }
        if (input.size() > 1024 || LLStringUtil::containsNonprintable(input) ||
            input.find_first_of("\\#") != std::string::npos || !validEscapes(input))
        {
            status("Enter a valid region name or Second Life link.");
            return;
        }
        const std::string grid = LLGridManager::getInstance()->getGridId();
        std::string destination_grid = grid;
        LLSD parts;
        if (input.find("://") == std::string::npos)
        {
            if (input.find('?') != std::string::npos || input.find("//") != std::string::npos)
            {
                status("Use a region name or Region/X/Y/Z with valid coordinates.");
                return;
            }
            parts = LLURI("secondlife:///secondlife/" + input).pathArray();
            parts.erase(0);
        }
        else
        {
            const bool hop = input.rfind("hop://", 0) == 0;
            const LLURI uri(hop ? "x-grid-location-info://" + input.substr(6) : input);
            if (uri.escapedPath().find("//") != std::string::npos ||
                uri.authority().find('@') != std::string::npos)
            {
                status("Enter a valid Second Life link.");
                return;
            }
            parts = uri.pathArray();
            if (hop)
            {
                const auto target = LLGridManager::getInstance()->getGridId(uri.hostName());
                if (target.empty())
                {
                    status("This link points to a grid that is unavailable in the viewer.");
                    return;
                }
                destination_grid = target;
            }
            else
            {
                const LLSLURL url(input);
                if (url.getGrid() != grid && url.getType() == LLSLURL::APP)
                {
                    status("This link points to another grid. Sign in there before travelling.");
                    return;
                }
                if (url.getType() == LLSLURL::APP)
                {
                    const std::string cmd = url.getAppCmd();
                    const LLSD path = url.getAppPath();
                    if ((cmd != "agent" && cmd != "group") || path.size() != 2 ||
                        !LLUUID::validate(path[0].asString()) || path[1].asString() != "about" ||
                        !url.getAppQuery().empty())
                    {
                        status("This app link is unavailable here. Open it through its original viewer link.");
                        return;
                    }
                    mApp = true;
                    mLink = input;
                    status(cmd == "agent" ? "Open an avatar profile." : "Open a group profile.", true);
                    return;
                }
                if (url.getType() != LLSLURL::LOCATION)
                {
                    status("Enter a Second Life location link.");
                    return;
                }
                destination_grid = url.getGrid();
                if (parts.size() && (parts[0].asString() == "secondlife" ||
                                     parts[0].asString() == "region"))
                {
                    parts.erase(0);
                }
                else if (uri.scheme() == "secondlife")
                {
                    parts.insert(0, uri.hostName());
                }
            }
        }
        mRegion = LLURI::unescape(parts[0].asString());
        LLStringUtil::trim(mRegion);
        mLocal.set(128.f, 128.f, 0.f);
        if (mRegion.empty() || mRegion.size() > 128 || LLStringUtil::containsNonprintable(mRegion) ||
            mRegion.find_first_of("/\\%?#") != std::string::npos ||
            (parts.size() != 1 && parts.size() != 3 && parts.size() != 4) ||
            (parts.size() >= 3 &&
                (!parseCoordinate(parts[1].asString(), mLocal.mV[VX]) ||
                 !parseCoordinate(parts[2].asString(), mLocal.mV[VY]))) ||
            (parts.size() == 4 && !parseCoordinate(parts[3].asString(), mLocal.mV[VZ])) ||
            mLocal.mV[VX] >= REGION_WIDTH_METERS || mLocal.mV[VY] >= REGION_WIDTH_METERS ||
            mLocal.mV[VZ] > REGION_HEIGHT_METERS)
        {
            status("Use a region name or Region/X/Y/Z with valid coordinates.");
            return;
        }
        if (destination_grid != grid)
        {
            const auto label = LLGridManager::getInstance()->getGridLabel(destination_grid);
            if (label.empty() || !LLGridManager::getInstance()->isSystemGrid(destination_grid))
            {
                status("This link points to a grid that is unavailable in the viewer.");
                return;
            }
            std::ostringstream start;
            start.imbue(std::locale::classic());
            start << mRegion << '/' << mLocal.mV[VX] << '/' << mLocal.mV[VY] << '/' << mLocal.mV[VZ];
            mCrossGrid = true;
            mLink = start.str();
            status(mRegion + " · " + label + "\nCopy the start location and select " + label +
                " on the viewer's login screen.", true);
            return;
        }
        beginLookup();
    }

    LLSimInfo* region() const
    {
        auto& map = LLWorldMap::instance();
        return mRegion.empty() ? map.simInfoFromPosGlobal(mGlobal) : map.simInfoFromName(mRegion);
    }

    void beginLookup()
    {
        mValidateAt = 0.;
        if (auto* sim = region())
        {
            inspect(*sim);
            return;
        }
        auto& messages = LLWorldMapMessage::instance();
        if (!mRegion.empty())
        {
            // Use the map cache so the viewer's native SLURL callback stays available.
            messages.sendNamedRegionRequest(mRegion);
        }
        else
        {
            const U16 x = static_cast<U16>(mGlobal.mdV[VX] / REGION_WIDTH_METERS);
            const U16 y = static_cast<U16>(mGlobal.mdV[VY] / REGION_WIDTH_METERS);
            messages.sendMapBlockRequest(x, y, x, y, true);
        }
        mPending = true;
        mCheckAt = LLFrameTimer::getElapsedSeconds() + .25;
        mTimeout = mCheckAt + 8.;
        status("Checking the destination…");
    }

    void inspect(const LLSimInfo& sim)
    {
        mPending = false;
        mReady = false;
        if (AurexaRLV::blocked("showloc"))
        {
            status("Location preview is blocked by RLV.");
            return;
        }
        const bool history = mRegion.empty();
        const LLVector3d origin = sim.getGlobalOrigin();
        if (history)
        {
            mLocal = LLVector3(mGlobal - origin);
        }
        else
        {
            mGlobal = origin + LLVector3d(mLocal);
        }
        if (sim.isDown())
        {
            status("This region is offline.");
            return;
        }
        const std::string destination = sim.getName() + " (" +
            std::to_string(ll_round(mLocal.mV[VX])) + ", " +
            std::to_string(ll_round(mLocal.mV[VY])) + ", " +
            std::to_string(ll_round(mLocal.mV[VZ])) + ") · " + sim.getAccessString();
        if ((sim.isAdult() && !gAgent.canAccessAdult()) ||
            (!sim.isPG() && !sim.isAdult() && !gAgent.canAccessMature()))
        {
            status(destination + "\nYour current maturity access blocks teleporting here.", false, true);
            return;
        }
        mReady = !AurexaRLV::blocked(mLandmark.notNull() ? "tplm" : "tploc");
        status(destination + (mReady ? "" : "\nTeleporting is blocked by RLV."), mReady, true);
    }

    void travel()
    {
        if (!enabled() || AurexaRLV::blocked("showloc"))
        {
            return;
        }
        if (mApp)
        {
            LLURLDispatcher::dispatch(mLink, LLCommandHandler::NAV_TYPE_CLICKED, nullptr, false);
            return;
        }
        if (mCrossGrid)
        {
            const auto value = utf8str_to_wstring(mLink);
            const bool copied = LLClipboard::instance().copyToClipboard(value, 0, static_cast<S32>(value.size()));
            status(copied ? "Start location copied. Paste it into the location field at sign-in."
                          : "The clipboard is unavailable. Try copying again.", true);
            return;
        }
        if (auto* sim = region(); mReady && sim)
        {
            inspect(*sim);
            if (mReady)
            {
                if (mLandmark.notNull())
                {
                    const auto* item = landmarkItem(mLandmark);
                    if (!item || item->getAssetUUID() != mLandmarkAsset || landmarksRestricted())
                    {
                        status("This landmark is unavailable.");
                        return;
                    }
                    gAgent.teleportViaLandmark(item->getAssetUUID());
                }
                else gAgent.teleportViaLocation(mGlobal);
                closeFloater();
            }
        }
    }

    void showMap()
    {
        if (!enabled() || AurexaRLV::blocked("showloc") || AurexaRLV::blocked("showworldmap"))
        {
            return;
        }
        if (auto* map = LLFloaterReg::showTypedInstance<LLFloaterWorldMap>("world_map"))
        {
            map->trackLocation(mGlobal);
        }
    }

    void save()
    {
        const auto* sim = region();
        if (!mReady || !sim || AurexaRLV::blocked("showloc"))
        {
            return;
        }
        const std::string link = LLSLURL(LLGridManager::getInstance()->getGridId(),
            sim->getName(), mLocal).getSLURLString();
        LLSD saved = gSavedPerAccountSettings.getLLSD("AeloGoToBookmarks");
        for (const LLSD& item : llsd::inArray(saved))
        {
            if (item.asString() == link)
            {
                return;
            }
        }
        if (saved.size() >= 40)
        {
            saved.erase(0);
        }
        saved.append(link);
        gSavedPerAccountSettings.setLLSD("AeloGoToBookmarks", saved);
        refreshLists();
        mStatus->setText(std::string("Saved to Go to bookmarks."));
    }

    void refreshLists()
    {
        mRecent->removeall();
        mSaved->removeall();
        if (AurexaRLV::blocked("showloc"))
        {
            return;
        }
        const auto& items = LLTeleportHistory::getInstance()->getItems();
        const S32 count = static_cast<S32>(items.size());
        for (S32 index = count - 1; index >= 0 && index >= count - 30; --index)
        {
            mRecent->add(items[index].mTitle, items[index].mGlobalPos.getValue());
        }
        const LLSD saved = gSavedPerAccountSettings.getLLSD("AeloGoToBookmarks");
        for (const LLSD& item : llsd::inArray(saved))
        {
            const LLSLURL url(item.asString());
            if (url.getType() == LLSLURL::LOCATION)
            {
                mSaved->add(url.getLocationString(), item);
            }
        }
    }

    LLLineEditor* mInput = nullptr;
    LLTextBox* mStatus = nullptr;
    LLComboBox* mRecent = nullptr;
    LLComboBox* mSaved = nullptr;
    LLLineEditor* mLandmarkSearch = nullptr;
    LLScrollListCtrl* mLandmarkResults = nullptr;
    std::deque<LandmarkFolder> mLandmarkFolders;
    std::string mLandmarkFilter;
    LLUUID mLandmark, mLandmarkAsset, mSession;
    LLVector3 mLocal;
    LLVector3d mGlobal;
    std::string mRegion;
    std::string mLink;
    F64 mValidateAt = 0., mCheckAt = 0., mTimeout = 0.;
    F64 mLandmarkSearchAt = 0.;
    bool mReady = false, mPending = false, mApp = false, mCrossGrid = false;
    bool mObservingInventory = false, mFetchLandmarkFolders = false;
    bool mLandmarkPending = false, mLandmarksHidden = false;
};

#endif
