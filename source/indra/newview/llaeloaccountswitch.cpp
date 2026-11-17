#include "llviewerprecompiledheaders.h"

#include "llaeloaccountswitch.h"
#include "llappviewer.h"
#include "lldir.h"
#include "llfloaterreg.h"
#include "llnotificationsutil.h"
#include "llpanellogin.h"
#include "llprocess.h"
#include "llscrolllistctrl.h"
#include "llsecapi.h"
#include "llslurl.h"
#include "llstartup.h"
#include "lltextbox.h"
#include "llversioninfo.h"
#include "llviewercontrol.h"
#include "llviewernetwork.h"

#include <ctime>

namespace
{
constexpr char pendingSetting[] = "AeloNextAccount";
constexpr char loginStore[] = "login_list";
constexpr S32 selectionLifetime = 120;
LLSD pendingAccount;

std::string monogram(const std::string& name)
{
    auto letters = utf8str_to_wstring(name);
    if (letters.empty()) return "–";
    LLWStringUtil::toUpper(letters);
    return wstring_to_utf8str(letters.substr(0, 1));
}

class AeloAccountSwitcher final : public LLFloater
{
public:
    explicit AeloAccountSwitcher(const LLSD& key) : LLFloater(key) {}

    bool postBuild() override
    {
        mAccounts = getChild<LLScrollListCtrl>("accounts");
        mAccounts->setCommitOnSelectionChange(true);
        mAccounts->setCommitCallback([this](LLUICtrl*, const LLSD&) { showSelected(); });
        childSetAction("switch_account", [this](LLUICtrl*, const LLSD&) {
            if (const auto* row = mAccounts->getFirstSelected())
                confirmSwitch(row->getValue(), row->getColumn(0)->getValue().asString());
        });
        childSetAction("add_account", [this](LLUICtrl*, const LLSD&) {
            confirmSwitch(LLSD().with("grid", mCurrentGrid), {});
        });
        childSetAction("manage_accounts", [](LLUICtrl*, const LLSD&) {
            LLFloaterReg::showInstance("forget_username", LLSD(), true);
        });
        return LLFloater::postBuild();
    }

    void onOpen(const LLSD& key) override
    {
        LLFloater::onOpen(key);
        mAccounts->deleteAllItems();
        auto* grids = LLGridManager::getInstance();
        mCurrentGrid = grids->getGrid();
        mCurrentUser = LLStartUp::getUserId();
        mReady = LLStartUp::getStartupState() == STATE_STARTED &&
            !LLAppViewer::instance()->isSecondInstance() && gSecAPIHandler;
        std::string currentName = mCurrentUser;
        if (mReady)
        {
            for (const auto& [grid, label] : grids->getKnownGrids())
            {
                LLSecAPIHandler::credential_map_t saved;
                gSecAPIHandler->loadCredentialMap(loginStore, grid, saved);
                for (auto& [user, credential] : saved)
                {
                    if (credential.isNull()) continue;
                    const auto name = LLPanelLogin::getUserName(credential);
                    if (grid == mCurrentGrid && user == mCurrentUser)
                    {
                        currentName = name;
                        continue;
                    }
                    LLSD row;
                    row["value"] = LLSD().with("grid", grid).with("user", user);
                    row["columns"][0]["column"] = "account";
                    row["columns"][0]["value"] = name;
                    row["columns"][1]["column"] = "grid";
                    row["columns"][1]["value"] = label;
                    mAccounts->addElement(row);
                }
            }
        }
        getChild<LLTextBox>("current_name")->setValue(currentName);
        getChild<LLTextBox>("current_monogram")->setValue(monogram(currentName));
        getChild<LLTextBox>("grid_name")->setValue(grids->getGridLabel());
        mAccounts->selectFirstItem();
        showSelected();
    }

private:
    void showSelected()
    {
        const auto* row = mAccounts->getFirstSelected();
        const auto name = row ? row->getColumn(0)->getValue().asString() : std::string();
        getChild<LLTextBox>("selected_name")->setValue(name.empty() ? "Choose an account" : name);
        getChild<LLTextBox>("selected_monogram")->setValue(monogram(name));
        getChild<LLTextBox>("selected_grid")->setValue(row ? row->getColumn(1)->getValue() : LLSD(""));
        getChild<LLTextBox>("status")->setValue(!mReady ? "Open from your primary viewer session." :
            (mAccounts->getItemCount() ? "Aelo reopens at sign-in with your selection." :
                "Sign in with another account and select Remember username to add it here."));
        getChildView("switch_account")->setEnabled(mReady && row);
        getChildView("add_account")->setEnabled(mReady);
    }

    void confirmSwitch(const LLSD& selection, const std::string& name)
    {
        if (!mReady) return;
        LLSD args;
        args["ACCOUNT"] = name;
        LLNotificationsUtil::add(name.empty() ? "AeloConfirmAddAccount" : "AeloConfirmAccountSwitch", args, LLSD(),
            [selection, fromGrid = mCurrentGrid, fromUser = mCurrentUser](const LLSD& notification, const LLSD& response) {
                if (LLNotificationsUtil::getSelectedOption(notification, response) != 0 ||
                    LLStartUp::getStartupState() != STATE_STARTED || LLStartUp::getUserId() != fromUser ||
                    LLGridManager::getInstance()->getGrid() != fromGrid || !gSecAPIHandler) return false;
                if (selection.has("user") && gSecAPIHandler->loadFromCredentialMap(
                    loginStore, selection["grid"].asString(), selection["user"].asString()).isNull()) return false;
                pendingAccount = selection;
                LLAppViewer::instance()->requestQuit();
                return false;
            });
    }

    LLScrollListCtrl* mAccounts = nullptr;
    std::string mCurrentGrid, mCurrentUser;
    bool mReady = false;
};
}

void AeloAccountSwitch::registerFloater()
{
    LLFloaterReg::add("aelo_switch_accounts", "floater_aelo_switch_accounts.xml",
        &LLFloaterReg::build<AeloAccountSwitcher>);
}

bool AeloAccountSwitch::savePending()
{
    if (!pendingAccount.isMap()) return false;
    pendingAccount["expires"] = static_cast<S32>(std::time(nullptr)) + selectionLifetime;
    gSavedSettings.setLLSD(pendingSetting, pendingAccount);
    return true;
}

void AeloAccountSwitch::cancel()
{
    pendingAccount = LLSD();
}

void AeloAccountSwitch::relaunch()
{
    LLProcess::Params params;
    params.executable = gDirUtilp->getExecutablePathAndName();
    params.cwd = gDirUtilp->getExecutableDir();
    params.autokill = false;
    params.attached = false;
    const auto settings = gDirUtilp->getBaseFileName(gSavedSettings.getString("ClientSettingsFile"));
    if (!settings.empty()) params.args.add("--settings").add(settings);
    params.args.add("--channel").add(LLVersionInfo::instance().getChannel());
    if (!LLProcess::create(params))
    {
        gSavedSettings.setLLSD(pendingSetting, LLSD::emptyMap());
        gSavedSettings.saveToFile(gSavedSettings.getString("ClientSettingsFile"), true);
        LL_WARNS("AccountSwitch") << "Unable to reopen viewer at sign-in" << LL_ENDL;
    }
}

bool AeloAccountSwitch::takeSelection(LLPointer<LLCredential>& account)
{
    const auto selected = gSavedSettings.getLLSD(pendingSetting);
    if (selected.size() == 0 || LLAppViewer::instance()->isSecondInstance()) return false;
    gSavedSettings.setLLSD(pendingSetting, LLSD::emptyMap());
    gSavedSettings.saveToFile(gSavedSettings.getString("ClientSettingsFile"), true);
    if (!gSecAPIHandler || selected["expires"].asInteger() < std::time(nullptr)) return false;
    const auto grid = selected["grid"].asString();
    auto* grids = LLGridManager::getInstance();
    if (!grids->getKnownGrids().contains(grid) && grid != grids->getGrid()) return false;
    LLPointer<LLCredential> chosen;
    if (selected.has("user"))
    {
        chosen = gSecAPIHandler->loadFromCredentialMap(loginStore, grid, selected["user"].asString());
        if (chosen.isNull()) return false;
    }
    if (grid != grids->getGrid())
    {
        grids->setGridChoice(grid);
        LLStartUp::setStartSLURL(LLSLURL(LLSLURL::SIM_LOCATION_LAST));
    }
    account = chosen;
    return true;
}
