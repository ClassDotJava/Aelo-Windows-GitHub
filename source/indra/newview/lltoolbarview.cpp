/**
 * @file lltoolbarview.cpp
 * @author Merov Linden
 * @brief User customizable toolbar class
 *
 * $LicenseInfo:firstyear=2011&license=viewerlgpl$
 * Second Life Viewer Source Code
 * Copyright (C) 2011, Linden Research, Inc.
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation;
 * version 2.1 of the License only.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301  USA
 *
 * Linden Research, Inc., 945 Battery Street, San Francisco, CA  94111  USA
 * $/LicenseInfo$
 */

#include "llviewerprecompiledheaders.h"

#include "lltoolbarview.h"
#include "llrptopbar.h"
#include "llaurexaglass.h"
#include "llaurexalayout.h"
#include "llaurexaradial.h"
#include "lltextbox.h"
#include "lltrans.h"
#include "llaurexaao.h"

#include "llappviewer.h"
#include "llbutton.h"
#include "llclipboard.h"
#include "lldir.h"
#include "lldockablefloater.h"
#include "lldockcontrol.h"
#include "llimview.h"
#include "lltransientfloatermgr.h"
#include "lltoolbar.h"
#include "lltooldraganddrop.h"
#include "llxmlnode.h"

#include "llagent.h"  // HACK for destinations guide on startup
#include "llfloaterreg.h"  // HACK for destinations guide on startup
#include "llviewercontrol.h"  // HACK for destinations guide on startup
#include "llinventorymodel.h" // HACK to disable starter avatars button for NUX
#include "llfloater.h"

LLToolBarView* gToolBarView = NULL;

static LLDefaultChildRegistry::Register<LLToolBarView> r("toolbar_view");

bool isToolDragged()
{
    return (LLToolDragAndDrop::getInstance()->getSource() == LLToolDragAndDrop::SOURCE_VIEWER);
}

LLToolBarView::Toolbar::Toolbar()
:   button_display_mode("button_display_mode"),
    commands("command")
{}

LLToolBarView::ToolbarSet::ToolbarSet()
:   left_toolbar("left_toolbar"),
    right_toolbar("right_toolbar"),
    bottom_toolbar("bottom_toolbar")
{}


LLToolBarView::LLToolBarView(const LLToolBarView::Params& p)
:   LLUICtrl(p),
    mDragStarted(false),
    mShowToolbars(true),
    mDragToolbarButton(NULL),
    mDragItem(NULL),
    mToolbarsLoaded(false),
    mBottomToolbarPanel(NULL)
{
    for (S32 i = 0; i < LLToolBarEnums::TOOLBAR_COUNT; i++)
    {
        mToolbars[i] = NULL;
    }
}

void LLToolBarView::initFromParams(const LLToolBarView::Params& p)
{
    // Initialize the base object
    LLUICtrl::initFromParams(p);
}

LLToolBarView::~LLToolBarView()
{
    saveToolbars();
}

bool LLToolBarView::postBuild()
{
    mToolbars[LLToolBarEnums::TOOLBAR_LEFT] = getChild<LLToolBar>("toolbar_left");
    mToolbars[LLToolBarEnums::TOOLBAR_LEFT]->getCenterLayoutPanel()->setLocationId(LLToolBarEnums::TOOLBAR_LEFT);

    mToolbars[LLToolBarEnums::TOOLBAR_RIGHT] = getChild<LLToolBar>("toolbar_right");
    mToolbars[LLToolBarEnums::TOOLBAR_RIGHT]->getCenterLayoutPanel()->setLocationId(LLToolBarEnums::TOOLBAR_RIGHT);

    mToolbars[LLToolBarEnums::TOOLBAR_BOTTOM] = getChild<LLToolBar>("toolbar_bottom");
    mToolbars[LLToolBarEnums::TOOLBAR_BOTTOM]->getCenterLayoutPanel()->setLocationId(LLToolBarEnums::TOOLBAR_BOTTOM);

    mBottomToolbarPanel = getChild<LLView>("bottom_toolbar_panel");
    auto* wheel = getChild<LLToolBar>("toolbar_radial");
    mToolbars[LLToolBarEnums::TOOLBAR_RADIAL] = wheel;
    wheel->getCenterLayoutPanel()->setLocationId(LLToolBarEnums::TOOLBAR_RADIAL);
    getChild<LLButton>("wheel_toggle")->setClickedCallback([this](LLUICtrl*, const LLSD&) { mWheelOpen = !mWheelOpen; });
    getChild<LLButton>("wheel_customize")->setClickedCallback([](LLUICtrl*, const LLSD&) { LLFloaterReg::showInstance("aurexa_toolbar_tools"); });
    getChild<LLButton>("wheel_edit")->setClickedCallback([](LLUICtrl*, const LLSD&) { LLFloaterReg::showInstance("aurexa_toolbar_tools"); });
    getChild<LLButton>("wheel_previous")->setClickedCallback([wheel](LLUICtrl*, const LLSD&) { wheel->setRadialPage(wheel->getRadialPage() - 1); });
    getChild<LLButton>("wheel_next")->setClickedCallback([wheel](LLUICtrl*, const LLSD&) { wheel->setRadialPage(wheel->getRadialPage() + 1); });
    wheel->setButtonEnterCallback([this](LLView* button) {
        auto* tool = dynamic_cast<LLToolBarButton*>(button);
        if (tool)
            if (auto* command = LLCommandManager::instance().getCommand(tool->getCommandId()))
                getChild<LLTextBox>("wheel_label")->setText(LLTrans::getString(command->labelRef()));
    });

    for (int i = LLToolBarEnums::TOOLBAR_FIRST; i <= LLToolBarEnums::TOOLBAR_LAST; i++)
    {
        mToolbars[i]->setStartDragCallback(boost::bind(LLToolBarView::startDragTool,_1,_2,_3));
        mToolbars[i]->setHandleDragCallback(boost::bind(LLToolBarView::handleDragTool,_1,_2,_3,_4));
        mToolbars[i]->setHandleDropCallback(boost::bind(LLToolBarView::handleDropTool,_1,_2,_3,_4,_5));
        mToolbars[i]->setButtonAddCallback(boost::bind(LLToolBarView::onToolBarButtonAdded,_1));
        mToolbars[i]->setButtonRemoveCallback(boost::bind(LLToolBarView::onToolBarButtonRemoved,_1));
    }

    return true;
}

S32 LLToolBarView::hasCommand(const LLCommandId& commandId) const
{
    if (useRadial())
        return mToolbars[LLToolBarEnums::TOOLBAR_RADIAL]->hasCommand(commandId) ?
            LLToolBarEnums::TOOLBAR_RADIAL : LLToolBarEnums::TOOLBAR_NONE;
    S32 command_location = LLToolBarEnums::TOOLBAR_NONE;

    for (S32 loc = LLToolBarEnums::TOOLBAR_FIRST; loc <= LLToolBarEnums::TOOLBAR_BOTTOM; loc++)
    {
        if (mToolbars[loc]->hasCommand(commandId))
        {
            command_location = loc;
            break;
        }
    }

    return command_location;
}

S32 LLToolBarView::addCommand(const LLCommandId& commandId, LLToolBarEnums::EToolBarLocation toolbar, int rank)
{
    if (mOrbitLayout || toolbar < LLToolBarEnums::TOOLBAR_FIRST || toolbar > LLToolBarEnums::TOOLBAR_LAST ||
        !LLCommandManager::instance().getCommand(commandId)) return LLToolBarEnums::TOOLBAR_NONE;
    if (toolbar == LLToolBarEnums::TOOLBAR_RADIAL)
        mToolbars[toolbar]->removeCommand(commandId);
    else
        for (S32 i = LLToolBarEnums::TOOLBAR_FIRST; i <= LLToolBarEnums::TOOLBAR_BOTTOM; ++i)
            mToolbars[i]->removeCommand(commandId);
    const bool added = mToolbars[toolbar]->addCommand(commandId, rank);
    if (added) saveToolbars();
    return added ? toolbar : LLToolBarEnums::TOOLBAR_NONE;
}

S32 LLToolBarView::removeCommand(const LLCommandId& commandId, int& rank)
{
    S32 command_location = hasCommand(commandId);
    rank = LLToolBar::RANK_NONE;

    if (command_location != LLToolBarEnums::TOOLBAR_NONE)
    {
        rank = mToolbars[command_location]->removeCommand(commandId);
    }

    return command_location;
}

S32 LLToolBarView::enableCommand(const LLCommandId& commandId, bool enabled)
{
    S32 command_location = hasCommand(commandId);

    if (command_location != LLToolBarEnums::TOOLBAR_NONE)
    {
        mToolbars[command_location]->enableCommand(commandId, enabled);
    }

    return command_location;
}

S32 LLToolBarView::stopCommandInProgress(const LLCommandId& commandId)
{
    S32 command_location = hasCommand(commandId);

    if (command_location != LLToolBarEnums::TOOLBAR_NONE)
    {
        mToolbars[command_location]->stopCommandInProgress(commandId);
    }

    return command_location;
}

S32 LLToolBarView::flashCommand(const LLCommandId& commandId, bool flash, bool force_flashing/* = false */)
{
    S32 command_location = hasCommand(commandId);

    if (command_location != LLToolBarEnums::TOOLBAR_NONE)
    {
        mToolbars[command_location]->flashCommand(commandId, flash, force_flashing);
    }

    return command_location;
}

bool LLToolBarView::addCommandInternal(const LLCommandId& command, LLToolBar* toolbar)
{
    LLCommandManager& mgr = LLCommandManager::instance();
    if (mgr.getCommand(command))
    {
        toolbar->addCommand(command);
    }
    else
    {
        LL_WARNS()  << "Toolbars creation : the command with id " << command.uuid().asString() << " cannot be found in the command manager" << LL_ENDL;
        return false;
    }
    return true;
}

bool LLToolBarView::readToolbars(ToolbarSet& toolbar_set, bool force_default) const
{
    bool err = false;

    // Each new workspace keeps its own native command arrangement per account.
    const std::string layout_file = AurexaLayout::toolbarFile(AurexaGlass::decorativeStyle());
    std::string toolbar_file = gDirUtilp->getExpandedFilename(LL_PATH_PER_SL_ACCOUNT, layout_file);
    if (force_default)
    {
        toolbar_file = gDirUtilp->getExpandedFilename(LL_PATH_APP_SETTINGS, layout_file);
    }
    else if (!gDirUtilp->fileExists(toolbar_file))
    {
        LL_WARNS() << "User toolbars def not found -> use default" << LL_ENDL;
        toolbar_file = gDirUtilp->getExpandedFilename(LL_PATH_APP_SETTINGS, layout_file);
    }

    LLXMLNodePtr root;
    if(!LLXMLNode::parseFile(toolbar_file, root, NULL))
    {
        LL_WARNS() << "Unable to load toolbars from file: " << toolbar_file << LL_ENDL;
        err = true;
    }

    if (!err && !root->hasName("toolbars"))
    {
        LL_WARNS() << toolbar_file << " is not a valid toolbars definition file" << LL_ENDL;
        err = true;
    }

    // Parse the toolbar settings
    LLXUIParser parser;
    if (!err)
    {
        parser.readXUI(root, toolbar_set, toolbar_file);
    }

    if (!err && !toolbar_set.validateBlock())
    {
        LL_WARNS() << "Unable to validate toolbars from file: " << toolbar_file << LL_ENDL;
        err = true;
    }

    if (err)
    {
        if (force_default)
        {
            LL_ERRS() << "Unable to load toolbars from default file : " << toolbar_file << LL_ENDL;
            return false;
        }

        // Try to load the default toolbars
        toolbar_set = ToolbarSet{};
        return readToolbars(toolbar_set, true);
    }
    return true;
}

bool LLToolBarView::loadToolbars(bool force_default)
{
    if (mOrbitLayout) return loadOrbitCommands();

    ToolbarSet toolbar_set;
    if (!readToolbars(toolbar_set, force_default)) return false;
    const std::string layout_file = AurexaLayout::toolbarFile(AurexaGlass::decorativeStyle());
    loadRadialTools();

    // Clear the toolbars now before adding the loaded commands and settings
    for (S32 i = LLToolBarEnums::TOOLBAR_FIRST; i <= LLToolBarEnums::TOOLBAR_BOTTOM; i++)
    {
        if (mToolbars[i])
        {
            mToolbars[i]->clearCommandsList();
        }
    }

    // Add commands to each toolbar
    if (toolbar_set.left_toolbar.isProvided() && mToolbars[LLToolBarEnums::TOOLBAR_LEFT])
    {
        if (toolbar_set.left_toolbar.button_display_mode.isProvided())
        {
            LLToolBarEnums::ButtonType button_type = toolbar_set.left_toolbar.button_display_mode;
            mToolbars[LLToolBarEnums::TOOLBAR_LEFT]->setButtonType(button_type);
        }
        for (const LLCommandId::Params& command_params : toolbar_set.left_toolbar.commands)
        {
            if (!addCommandInternal(LLCommandId(command_params), mToolbars[LLToolBarEnums::TOOLBAR_LEFT]))
            {
                LL_WARNS() << "Error adding command '" << command_params.name() << "' to left toolbar." << LL_ENDL;
            }
        }
    }
    if (toolbar_set.right_toolbar.isProvided() && mToolbars[LLToolBarEnums::TOOLBAR_RIGHT])
    {
        if (toolbar_set.right_toolbar.button_display_mode.isProvided())
        {
            LLToolBarEnums::ButtonType button_type = toolbar_set.right_toolbar.button_display_mode;
            mToolbars[LLToolBarEnums::TOOLBAR_RIGHT]->setButtonType(button_type);
        }
        for (const LLCommandId::Params& command_params : toolbar_set.right_toolbar.commands)
        {
            if (!addCommandInternal(LLCommandId(command_params), mToolbars[LLToolBarEnums::TOOLBAR_RIGHT]))
            {
                LL_WARNS() << "Error adding command '" << command_params.name() << "' to right toolbar." << LL_ENDL;
            }
        }
    }
    if (toolbar_set.bottom_toolbar.isProvided() && mToolbars[LLToolBarEnums::TOOLBAR_BOTTOM])
    {
        if (toolbar_set.bottom_toolbar.button_display_mode.isProvided())
        {
            LLToolBarEnums::ButtonType button_type = toolbar_set.bottom_toolbar.button_display_mode;
            mToolbars[LLToolBarEnums::TOOLBAR_BOTTOM]->setButtonType(button_type);
        }
        for (const LLCommandId::Params& command_params : toolbar_set.bottom_toolbar.commands)
        {
            if (!addCommandInternal(LLCommandId(command_params), mToolbars[LLToolBarEnums::TOOLBAR_BOTTOM]))
            {
                LL_WARNS() << "Error adding command '" << command_params.name() << "' to bottom toolbar." << LL_ENDL;
            }
        }
    }

    // SL-18581: Don't show the starter avatar toolbar button for NUX users
    if (gAgent.isFirstLogin())
    {
        LLViewerInventoryCategory* my_outfits_cat = gInventory.getCategory(gInventory.findCategoryUUIDForType(LLFolderType::FT_MY_OUTFITS));
        LL_WARNS() << "First login: checking for NUX user." << LL_ENDL;
        if (my_outfits_cat != NULL && my_outfits_cat->getDescendentCount() > 0)
        {
            LL_WARNS() << "First login: My Outfits folder is not empty, removing the avatar picker button." << LL_ENDL;
            for (S32 i = LLToolBarEnums::TOOLBAR_FIRST; i <= LLToolBarEnums::TOOLBAR_BOTTOM; i++)
            {
                if (mToolbars[i])
                {
                    mToolbars[i]->removeCommand(LLCommandId("avatar"));
                }
            }
        }
    }

    // Theme-specific defaults are complete and must not receive legacy layout migrations.
    if (AurexaLayout::independent(AurexaGlass::decorativeStyle()))
    {
        LLAurexaAO::instance();
        mAurexaLayoutFile = layout_file;
        mToolbarsLoaded = true;
        return true;
    }

    // Adopt the requested icon dock once, preserving command order and placement.
    if (!gSavedPerAccountSettings.getBOOL("AurexaDockDefaultsApplied"))
    {
        for (S32 i = LLToolBarEnums::TOOLBAR_FIRST; i <= LLToolBarEnums::TOOLBAR_BOTTOM; ++i)
            if (mToolbars[i]) mToolbars[i]->setButtonType(LLToolBarEnums::BTNTYPE_ICONS_ONLY);
        gSavedPerAccountSettings.setBOOL("AurexaDockDefaultsApplied", true);
    }

    if (!gSavedPerAccountSettings.getBOOL("AurexaWorkspaceLayoutApplied"))
    {
        auto matches = [this](LLToolBarEnums::EToolBarLocation side, std::initializer_list<const char*> names) {
            const auto& commands = mToolbars[side]->getCommandsList();
            if (commands.size() != names.size()) return false;
            auto it = commands.begin();
            for (const char* name : names) if (!(*it++ == LLCommandId(name))) return false;
            return true;
        };
        const bool old_default = matches(LLToolBarEnums::TOOLBAR_BOTTOM,
            {"chat", "speak", "destinations", "people", "profile", "map", "aurexa_ao", "move", "view"}) &&
            matches(LLToolBarEnums::TOOLBAR_LEFT,
            {"avatar", "appearance", "inventory", "search", "places", "voice", "minimap", "snapshot", "performance"}) &&
            matches(LLToolBarEnums::TOOLBAR_RIGHT, {});
        gSavedPerAccountSettings.setBOOL("AurexaWorkspaceLayoutApplied", true);
        if (!force_default && old_default) return loadToolbars(true);
        // Customized arrangements remain intact; add a discoverable Studio entry.
        const LLCommandId studio("aurexa_theme");
        bool present = false;
        for (S32 i = LLToolBarEnums::TOOLBAR_FIRST; i <= LLToolBarEnums::TOOLBAR_BOTTOM; ++i)
            present |= mToolbars[i] && mToolbars[i]->hasCommand(studio);
        if (!present) addCommandInternal(studio, mToolbars[LLToolBarEnums::TOOLBAR_LEFT]);
    }

    // Add once for existing accounts, then respect subsequent toolbar customization.
    const LLCommandId ao_command("aurexa_ao");
    if (!gSavedPerAccountSettings.getBOOL("AurexaAOButtonAdded"))
    {
        if (hasCommand(ao_command) == LLToolBarEnums::TOOLBAR_NONE && mToolbars[LLToolBarEnums::TOOLBAR_BOTTOM])
            addCommandInternal(ao_command, mToolbars[LLToolBarEnums::TOOLBAR_BOTTOM]);
        gSavedPerAccountSettings.setBOOL("AurexaAOButtonAdded", true);
    }
    if (!gSavedPerAccountSettings.getBOOL("AurexaEverydayButtonsAdded"))
    {
        for (const auto& entry : {std::make_pair("aurexa_nearby", LLToolBarEnums::TOOLBAR_BOTTOM),
                                 std::make_pair("aurexa_environment", LLToolBarEnums::TOOLBAR_RIGHT)})
        {
            const LLCommandId command(entry.first);
            if (hasCommand(command) == LLToolBarEnums::TOOLBAR_NONE && mToolbars[entry.second])
                addCommandInternal(command, mToolbars[entry.second]);
        }
        gSavedPerAccountSettings.setBOOL("AurexaEverydayButtonsAdded", true);
    }
    if (!gSavedPerAccountSettings.getBOOL("AurexaDashboardLayoutApplied"))
    {
        auto matches = [this](LLToolBarEnums::EToolBarLocation side, std::initializer_list<const char*> names) {
            if (!mToolbars[side]) return false;
            const auto& commands = mToolbars[side]->getCommandsList();
            if (commands.size() != names.size()) return false;
            auto it = commands.begin();
            for (const char* name : names) if (!(*it++ == LLCommandId(name))) return false;
            return true;
        };
        const bool prior_default = matches(LLToolBarEnums::TOOLBAR_BOTTOM,
            {"chat", "aurexa_nearby", "speak", "people", "destinations", "map", "search", "places"}) &&
            matches(LLToolBarEnums::TOOLBAR_LEFT,
            {"inventory", "appearance", "avatar", "profile", "aurexa_ao", "aurexa_theme"}) &&
            matches(LLToolBarEnums::TOOLBAR_RIGHT,
            {"move", "view", "aurexa_environment", "minimap", "snapshot", "performance", "voice"});
        gSavedPerAccountSettings.setBOOL("AurexaDashboardLayoutApplied", true);
        if (!force_default && prior_default) return loadToolbars(true);
        if (hasCommand(LLCommandId("aurexa_home")) == LLToolBarEnums::TOOLBAR_NONE)
            addCommandInternal(LLCommandId("aurexa_home"), mToolbars[LLToolBarEnums::TOOLBAR_LEFT]);
        if (mToolbars[LLToolBarEnums::TOOLBAR_LEFT])
            mToolbars[LLToolBarEnums::TOOLBAR_LEFT]->setButtonType(LLToolBarEnums::BTNTYPE_ICONS_WITH_TEXT);
    }
    LLAurexaAO::instance(); // Runs independently of panel visibility.
    mAurexaLayoutFile = layout_file;
    mToolbarsLoaded = true;
    return true;
}

bool LLToolBarView::clearToolbars()
{
    if (mOrbitLayout) return false;
    for (S32 i = LLToolBarEnums::TOOLBAR_FIRST; i <= LLToolBarEnums::TOOLBAR_LAST; i++)
    {
        if (mToolbars[i])
        {
            mToolbars[i]->clearCommandsList();
        }
    }

    return true;
}

bool LLToolBarView::loadOrbitCommands()
{
    mOrbitCommands.clear();
    mOrbitToolLocations = LLSD::emptyMap();
    const auto layout = AurexaLayout::toolbarFile(AurexaGlass::decorativeStyle());
    const bool custom = gDirUtilp->fileExists(gDirUtilp->getExpandedFilename(LL_PATH_PER_SL_ACCOUNT, layout));
    const auto add = [this](std::string name, const char* dock, bool migrate)
    {
        if (name == "voice") name = "voice_controls";
        if (!name.empty() && std::find(mOrbitCommands.begin(), mOrbitCommands.end(), name) == mOrbitCommands.end())
        {
            if (migrate) mOrbitToolLocations[dock].append(name);
            mOrbitCommands.push_back(std::move(name));
        }
    };
    ToolbarSet settings;
    const bool loaded = readToolbars(settings, false);
    if (layout == mClassicLayoutFile)
    {
        constexpr const char* docks[]{"left", "right", "action", "overflow"};
        for (S32 side = LLToolBarEnums::TOOLBAR_FIRST; side <= LLToolBarEnums::TOOLBAR_LAST; ++side)
            for (const auto& id : mClassicCommands[side])
                if (const auto* command = LLCommandManager::instance().getCommand(id))
                    add(command->name(), docks[side - LLToolBarEnums::TOOLBAR_FIRST], custom);
    }
    else if (loaded)
    {
        const auto read = [&](const auto& toolbar, const char* dock)
        {
            if (toolbar.isProvided())
                for (const LLCommandId::Params& command : toolbar.commands) add(command.name(), dock, custom);
        };
        read(settings.left_toolbar, "left");
        read(settings.bottom_toolbar, "action");
        read(settings.right_toolbar, "right");
    }
    const LLSD radial = gSavedPerAccountSettings.getLLSD("AurexaRadialCommands");
    if (radial.isArray())
        for (auto it = radial.beginArray(); it != radial.endArray(); ++it) add(it->asString(), "overflow", true);
    mAurexaLayoutFile = layout;
    LLAurexaAO::instance();
    RPTopBar::loadTools();
    return loaded;
}

void LLToolBarView::clearClassicPresentation()
{
    resetDragTool(nullptr);
    for (S32 i = LLToolBarEnums::TOOLBAR_FIRST; i <= LLToolBarEnums::TOOLBAR_LAST; ++i)
    {
        auto* toolbar = mToolbars[i];
        toolbar->clearCommandsList();
        if (i != LLToolBarEnums::TOOLBAR_RADIAL)
        {
            toolbar->getParent()->setVisible(false);
            if (gFloaterView) gFloaterView->setToolbarRect(LLToolBarEnums::EToolBarLocation(i), LLRect());
        }
    }
    getChild<LLView>("wheel_panel")->setVisible(false);
    getChild<LLView>("wheel_toggle")->setVisible(false);
    getChild<LLView>("wheel_customize")->setVisible(false);
}

void LLToolBarView::setOrbitLayout(bool enabled)
{
    if (enabled == mOrbitLayout) return;
    mOrbitLayout = enabled;
    if (enabled)
    {
        const bool wasLoaded = mToolbarsLoaded;
        if (wasLoaded)
        {
            mClassicLayoutFile = mAurexaLayoutFile;
            for (S32 i = LLToolBarEnums::TOOLBAR_FIRST; i <= LLToolBarEnums::TOOLBAR_LAST; ++i)
            {
                mClassicCommands[i] = mToolbars[i]->getCommandsList();
                mClassicButtonTypes[i] = mToolbars[i]->getButtonType();
            }
        }
        mToolbarsLoaded = false;
        mRadialLoaded = false;
        clearClassicPresentation();
        if (wasLoaded) loadOrbitCommands();
        return;
    }

    const auto layout = AurexaLayout::toolbarFile(AurexaGlass::decorativeStyle());
    if (mClassicLayoutFile == layout)
    {
        for (S32 i = LLToolBarEnums::TOOLBAR_FIRST; i <= LLToolBarEnums::TOOLBAR_LAST; ++i)
        {
            mToolbars[i]->setButtonType(mClassicButtonTypes[i]);
            for (const auto& command : mClassicCommands[i]) addCommandInternal(command, mToolbars[i]);
        }
        mAurexaLayoutFile = layout;
        mToolbarsLoaded = true;
        mRadialLoaded = true;
        mClassicLayoutFile.clear();
    }
    else loadToolbars();
}

//static
bool LLToolBarView::loadDefaultToolbars()
{
    bool retval = false;

    if (gToolBarView)
    {
        if (gToolBarView->useRadial())
        { gToolBarView->resetRadialTools(); return true; }
        retval = gToolBarView->loadToolbars(true);
        if (retval)
        {
            gToolBarView->saveToolbars();
        }
    }

    return retval;
}

//static
bool LLToolBarView::clearAllToolbars()
{
    bool retval = false;

    if (gToolBarView)
    {
        retval = gToolBarView->clearToolbars();
        if (retval)
        {
            gToolBarView->saveToolbars();
        }
    }

    return retval;
}

bool LLToolBarView::switchThemeLayout()
{
    if (mOrbitLayout) return loadOrbitCommands();
    if (!mToolbarsLoaded) return true; // Login will load the chosen workspace.
    const std::string previous = mAurexaLayoutFile;
    const std::string next = AurexaLayout::toolbarFile(AurexaGlass::decorativeStyle());
    if (previous == next) return true;
    if (!saveToolbarsTo(previous)) return false;
    return loadToolbars(false);
}

void LLToolBarView::saveToolbars() const
{
    if (mOrbitLayout) return;
    if (mToolbarsLoaded && mRadialLoaded)
    {
        LLSD commands = LLSD::emptyArray();
        for (const auto& id : mToolbars[LLToolBarEnums::TOOLBAR_RADIAL]->getCommandsList())
            if (auto* command = LLCommandManager::instance().getCommand(id)) commands.append(command->name());
        gSavedPerAccountSettings.setLLSD("AurexaRadialCommands", commands);
    }
    saveToolbarsTo(mAurexaLayoutFile);
}

bool LLToolBarView::saveToolbarsTo(const std::string& layout_file) const
{
    if (!mToolbarsLoaded) return false;

    // Build the parameter tree from the toolbar data
    LLToolBarView::ToolbarSet toolbar_set;
    if (mToolbars[LLToolBarEnums::TOOLBAR_LEFT])
    {
        toolbar_set.left_toolbar.button_display_mode = mToolbars[LLToolBarEnums::TOOLBAR_LEFT]->getButtonType();
        addToToolset(mToolbars[LLToolBarEnums::TOOLBAR_LEFT]->getCommandsList(), toolbar_set.left_toolbar);
    }
    if (mToolbars[LLToolBarEnums::TOOLBAR_RIGHT])
    {
        toolbar_set.right_toolbar.button_display_mode = mToolbars[LLToolBarEnums::TOOLBAR_RIGHT]->getButtonType();
        addToToolset(mToolbars[LLToolBarEnums::TOOLBAR_RIGHT]->getCommandsList(), toolbar_set.right_toolbar);
    }
    if (mToolbars[LLToolBarEnums::TOOLBAR_BOTTOM])
    {
        toolbar_set.bottom_toolbar.button_display_mode = mToolbars[LLToolBarEnums::TOOLBAR_BOTTOM]->getButtonType();
        addToToolset(mToolbars[LLToolBarEnums::TOOLBAR_BOTTOM]->getCommandsList(), toolbar_set.bottom_toolbar);
    }

    // Serialize the parameter tree
    LLXMLNodePtr output_node = new LLXMLNode("toolbars", false);
    LLXUIParser parser;
    parser.writeXUI(output_node, toolbar_set);

    // Write the resulting XML to file
    if(!output_node->isNull())
    {
        const std::string& filename = gDirUtilp->getExpandedFilename(LL_PATH_PER_SL_ACCOUNT, layout_file);
        LLFILE *fp = LLFile::fopen(filename, LLFILE_MODE("w"));
        if (fp != NULL)
        {
            LLXMLNode::writeHeaderToFile(fp);
            output_node->writeToFile(fp);
            const bool written = !ferror(fp);
            const bool closed = fclose(fp) == 0;
            return written && closed;
        }
    }
    return false;
}

// Enumerate the commands in command_list and add them as Params to the toolbar
void LLToolBarView::addToToolset(command_id_list_t& command_list, Toolbar& toolbar) const
{
    LLCommandManager& mgr = LLCommandManager::instance();

    for (command_id_list_t::const_iterator it = command_list.begin();
         it != command_list.end();
         ++it)
    {
        LLCommand* command = mgr.getCommand(*it);
        if (command)
        {
            LLCommandId::Params command_name_param;
            command_name_param.name = command->name();
            toolbar.commands.add(command_name_param);
        }
    }
}

void LLToolBarView::onToolBarButtonAdded(LLView* button)
{
    llassert(button);

    if (button->getName() == "speak")
    {
        // Add the "Speak" button as a control view in LLTransientFloaterMgr
        // to prevent hiding the transient IM floater upon pressing "Speak".
        LLTransientFloaterMgr::getInstance()->addControlView(button);

        // Redock incoming and/or outgoing call windows, if applicable

        LLFloater* incoming_floater = LLFloaterReg::getLastFloaterInGroup("incoming_call");
        LLFloater* outgoing_floater = LLFloaterReg::getLastFloaterInGroup("outgoing_call");

        if (incoming_floater && incoming_floater->isShown())
        {
            LLCallDialog* incoming = dynamic_cast<LLCallDialog *>(incoming_floater);
            llassert(incoming);

            LLDockControl* dock_control = incoming->getDockControl();
            if (dock_control->getDock() == NULL)
            {
                incoming->dockToToolbarButton("speak");
            }
        }

        if (outgoing_floater && outgoing_floater->isShown())
        {
            LLCallDialog* outgoing = dynamic_cast<LLCallDialog *>(outgoing_floater);
            llassert(outgoing);

            LLDockControl* dock_control = outgoing->getDockControl();
            if (dock_control->getDock() == NULL)
            {
                outgoing->dockToToolbarButton("speak");
            }
        }
    }
    else if (button->getName() == "voice")
    {
        // Add the "Voice controls" button as a control view in LLTransientFloaterMgr
        // to prevent hiding the transient IM floater upon pressing "Voice controls".
        LLTransientFloaterMgr::getInstance()->addControlView(button);
    }
}

void LLToolBarView::onToolBarButtonRemoved(LLView* button)
{
    llassert(button);

    if (button->getName() == "speak")
    {
        LLTransientFloaterMgr::getInstance()->removeControlView(button);

        // Undock incoming and/or outgoing call windows

        LLFloater* incoming_floater = LLFloaterReg::getLastFloaterInGroup("incoming_call");
        LLFloater* outgoing_floater = LLFloaterReg::getLastFloaterInGroup("outgoing_call");

        if (incoming_floater && incoming_floater->isShown())
        {
            LLDockableFloater* incoming = dynamic_cast<LLDockableFloater *>(incoming_floater);
            llassert(incoming);

            LLDockControl* dock_control = incoming->getDockControl();
            dock_control->setDock(NULL);
        }

        if (outgoing_floater && outgoing_floater->isShown())
        {
            LLDockableFloater* outgoing = dynamic_cast<LLDockableFloater *>(outgoing_floater);
            llassert(outgoing);

            LLDockControl* dock_control = outgoing->getDockControl();
            dock_control->setDock(NULL);
        }
    }
    else if (button->getName() == "voice")
    {
        LLTransientFloaterMgr::getInstance()->removeControlView(button);
    }
}

bool LLToolBarView::useRadial() const
{
    return AurexaRadial::enabled(gSavedSettings.getString("AurexaToolbarLayout"), AurexaGlass::decorativeStyle());
}

void LLToolBarView::loadRadialTools()
{
    if (mRadialLoaded) return;
    auto* wheel = mToolbars[LLToolBarEnums::TOOLBAR_RADIAL];
    wheel->clearCommandsList();
    const LLSD tools = gSavedPerAccountSettings.getLLSD("AurexaRadialCommands");
    if (tools.isArray())
        for (auto it = tools.beginArray(); it != tools.endArray(); ++it)
        {
            const LLCommandId id(it->asString());
            if (!wheel->hasCommand(id)) addCommandInternal(id, wheel);
        }
    mRadialLoaded = true;
}

void LLToolBarView::resetRadialTools()
{
    if (mOrbitLayout) return;
    gSavedPerAccountSettings.getControl("AurexaRadialCommands")->resetToDefault();
    mRadialLoaded = false;
    loadRadialTools();
    saveToolbars();
}

void LLToolBarView::draw()
{
    if (mOrbitLayout)
    {
        LLUICtrl::draw();
        return;
    }
    LLRect toolbar_rects[LLToolBarEnums::TOOLBAR_COUNT];
    const bool radial = useRadial();
    bool dock_interaction = isToolDragged();
    // Opening the tool picker pins docks so editing never chases moving icons.
    if (auto* picker = LLFloaterReg::findInstance("aurexa_toolbar_tools")) dock_interaction |= picker->getVisible();
    if (auto* picker = LLFloaterReg::findInstance("toybox")) dock_interaction |= picker->getVisible();
    for (const char* group : {"incoming_call", "outgoing_call"})
    {
        auto* floater = dynamic_cast<LLDockableFloater*>(LLFloaterReg::getLastFloaterInGroup(group));
        dock_interaction |= floater && floater->isShown() && floater->isDocked();
    }
    for (S32 i = LLToolBarEnums::TOOLBAR_FIRST; i <= LLToolBarEnums::TOOLBAR_BOTTOM; ++i)
    {
        auto* bar = mToolbars[i];
        bar->setDockInteractionActive(dock_interaction);
        if (LLToolBarEnums::getOrientation(bar->getSideType()) == LLLayoutStack::HORIZONTAL)
            bar->getParent()->reshape(bar->getParent()->getRect().getWidth(), bar->getRect().getHeight());
        else
            bar->getParent()->reshape(bar->getRect().getWidth(), bar->getParent()->getRect().getHeight());
        bar->getParent()->setVisible(mShowToolbars && !radial && (bar->hasButtons() || dock_interaction));
        bar->localRectToOtherView(bar->getLocalRect(), &toolbar_rects[i], this);
        if (!radial && isToolDragged())
            gl_rect_2d(toolbar_rects[i], LLUIColorTable::instance().getColor("ToolbarDropZoneColor"), true);
    }
    auto* wheel = mToolbars[LLToolBarEnums::TOOLBAR_RADIAL];
    auto* panel = getChild<LLPanel>("wheel_panel");
    auto* toggle = getChild<LLButton>("wheel_toggle");
    auto* customize = getChild<LLButton>("wheel_customize");
    toggle->setVisible(mShowToolbars && radial);
    customize->setVisible(mShowToolbars && radial);
    toggle->setLabel(mWheelOpen ? "Close wheel" : "Tools wheel");
    panel->setVisible(mShowToolbars && radial && (mWheelOpen || dock_interaction));
    const S32 available = llmax(240, llmin(getRect().getWidth() - 24, getRect().getHeight() - 68));
    const S32 size = llmin(available, llclamp(gSavedSettings.getS32("AurexaDockSize") * 4 + 120, 288, 408));
    const LLRect panel_rect(12, size + 56, 12 + size, 56);
    if (panel->getRect() != panel_rect) panel->setShape(panel_rect);
    auto position = [panel, size](const char* name, S32 dx, S32 dy, S32 width, S32 height) {
        auto* child = panel->getChild<LLView>(name);
        const F32 scale = llmin(1.f, size / 312.f);
        dx = ll_round(dx * scale); dy = ll_round(dy * scale);
        width = ll_round(width * scale); height = ll_round(height * scale);
        const LLRect rect(size / 2 + dx, size / 2 + dy, size / 2 + dx + width, size / 2 + dy - height);
        if (rect != child->getRect()) child->setShape(rect);
    };
    position("wheel_label", -62, 54, 124, 32);
    position("wheel_edit", -58, 15, 116, 28);
    position("wheel_previous", -60, -23, 28, 24);
    position("wheel_page", -30, -24, 60, 22);
    position("wheel_next", 32, -23, 28, 24);
    const S32 page = wheel->getRadialPage(), pages = wheel->getRadialPages();
    getChild<LLTextBox>("wheel_page")->setText(llformat("%d / %d", page + 1, pages));
    getChild<LLButton>("wheel_previous")->setEnabled(page > 0);
    getChild<LLButton>("wheel_next")->setEnabled(page + 1 < pages);
    const bool flashing = wheel->hasFlashingButtons();
    if (toggle->getFlashing() != flashing) toggle->setFlashing(flashing);
    LLUICtrl::draw();
}

// ----------------------------------------
// Drag and Drop Handling
// ----------------------------------------


void LLToolBarView::startDragTool(S32 x, S32 y, LLToolBarButton* toolbarButton)
{
    resetDragTool(toolbarButton);

    // Flag the tool dragging but don't start it yet
    LLToolDragAndDrop::getInstance()->setDragStart( x, y );
}

bool LLToolBarView::handleDragTool( S32 x, S32 y, const LLUUID& uuid, LLAssetType::EType type)
{
    if (LLToolDragAndDrop::getInstance()->isOverThreshold( x, y ))
    {
        if (!gToolBarView->mDragStarted)
        {
            // Start the tool dragging:

            // First, create the global drag and drop object
            std::vector<EDragAndDropType> types;
            uuid_vec_t cargo_ids;
            types.push_back(DAD_WIDGET);
            cargo_ids.push_back(uuid);
            LLToolDragAndDrop::ESource src = LLToolDragAndDrop::SOURCE_VIEWER;
            LLUUID srcID;
            LLToolDragAndDrop::getInstance()->beginMultiDrag(types, cargo_ids, src, srcID);

            // Second, stop the command if it is in progress and requires stopping!
            LLCommandId command_id = LLCommandId(uuid);
            gToolBarView->stopCommandInProgress(command_id);

            gToolBarView->mDragStarted = true;
            return true;
        }
        else
        {
            MASK mask = 0;
            return LLToolDragAndDrop::getInstance()->handleHover( x, y, mask );
        }
    }
    return false;
}

bool LLToolBarView::handleDropTool(void* cargo_data, EDragAndDropType cargo_type, S32 x, S32 y, LLToolBar* toolbar)
{
    if (!gToolBarView || cargo_type != DAD_WIDGET || !cargo_data || !toolbar)
    { if (gToolBarView) resetDragTool(NULL); return false; }
    auto* item = static_cast<LLInventoryObject*>(cargo_data);
    const LLCommandId id(item->getUUID());
    if (item->getType() != LLAssetType::AT_WIDGET || !LLCommandManager::instance().getCommand(id))
    { resetDragTool(NULL); return false; }
    auto* origin = gToolBarView->mDragToolbarButton ?
        gToolBarView->mDragToolbarButton->getParentByType<LLToolBar>() : nullptr;
    if (toolbar->isReadOnly())
    {
        if (origin && !origin->isReadOnly()) origin->removeCommand(id);
    }
    else
    {
        const int old_rank = toolbar->getRankFromPosition(id);
        int rank = toolbar->getRankFromPosition(x, y);
        if (old_rank != LLToolBar::RANK_NONE && rank > old_rank) --rank;
        // Wheel tools and edge docks are independent; moving within either
        // arrangement never removes a saved tool from the other arrangement.
        if (toolbar->isRadial()) toolbar->removeCommand(id);
        else
            for (S32 i = LLToolBarEnums::TOOLBAR_FIRST; i <= LLToolBarEnums::TOOLBAR_BOTTOM; ++i)
                gToolBarView->mToolbars[i]->removeCommand(id);
        toolbar->addCommand(id, rank);
    }
    gToolBarView->saveToolbars();
    resetDragTool(NULL);
    return true;
}

void LLToolBarView::resetDragTool(LLToolBarButton* toolbarButton)
{
    // Clear the saved command, toolbar and rank
    gToolBarView->mDragStarted = false;
    gToolBarView->mDragToolbarButton = toolbarButton;
}

// Provide a handle on a free standing inventory item containing references to the tool.
// This might be used by Drag and Drop to move around references to tool items.
LLInventoryObject* LLToolBarView::getDragItem()
{
    if (mDragToolbarButton)
    {
        LLUUID item_uuid = mDragToolbarButton->getCommandId().uuid();
        mDragItem = new LLInventoryObject (item_uuid, LLUUID::null, LLAssetType::AT_WIDGET, "");
    }
    return mDragItem;
}

void LLToolBarView::setToolBarsVisible(bool visible)
{
    mShowToolbars = visible;
}

bool LLToolBarView::isModified() const
{
    bool modified = false;

    for (S32 i = LLToolBarEnums::TOOLBAR_FIRST; i <= LLToolBarEnums::TOOLBAR_LAST; i++)
    {
        modified |= mToolbars[i]->isModified();
    }

    return modified;
}


