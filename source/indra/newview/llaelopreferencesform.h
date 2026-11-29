#ifndef LL_AELO_PREFERENCES_FORM_H
#define LL_AELO_PREFERENCES_FORM_H

#include "llaeloformlayout.h"
#include "llaurexarlv.h"
#include "llcheckboxctrl.h"
#include "llfloaterpreference.h"
#include "llfloaterreg.h"
#include "lltabcontainer.h"
#include "lltextbox.h"
#include "llviewercontrol.h"
#include "llaelospacing.h"
#include <array>
#include <set>

class LLAeloPreferences final : public LLFloaterPreference
{
public:
    explicit LLAeloPreferences(const LLSD& key) : LLFloaterPreference(key) {}

    bool postBuild() override
    {
        if (!LLFloaterPreference::postBuild()) return false;
        auto* tabs = findChild<LLTabContainer>("pref core");
        auto* reset = findChild<LLUICtrl>("reset_current_defaults");
        if (!tabs || !reset) return true;
        for (S32 index = 0; index < tabs->getTabCount(); ++index)
        {
            auto* panel = tabs->getPanelByIndex(index);
            if (panel && panel->getName() != "aurexa_inventory")
                AeloFormLayout::makeScrollable(*panel, "preference_panel", 12);
        }
        reset->setCommitCallback([tabs](LLUICtrl*, const LLSD&)
        {
            if (auto* panel = dynamic_cast<LLPanelPreference*>(tabs->getCurrentPanel()))
            {
                std::set<LLControlVariable*> controls;
                collectControls(*panel, controls);
                for (auto* setting : controls) setting->set(setting->getDefault());
            }
        });
        return true;
    }

private:
    static void collectControls(LLView& view, std::set<LLControlVariable*>& settings)
    {
        if (auto* ctrl = dynamic_cast<LLUICtrl*>(&view))
        {
            if (auto* var = ctrl->getControlVariable(); var && var->isPersisted() &&
                !var->isHiddenFromSettingsEditor() && !var->isType(TYPE_LLSD))
            {
                const std::string& name = var->getName();
                if (name != "InstantMessageLogPath" && name != "CacheLocation" &&
                    name != "NewCacheLocation" && name != "RememberPassword" &&
                    name != "RememberUser" && name != "AurexaRLVEnabled")
                    settings.insert(var);
            }
        }
        for (auto* child : *view.getChildList()) collectControls(*child, settings);
    }
};

class LLAeloInventoryPreferences final : public LLPanelPreference
{
public:
    bool postBuild() override
    {
        if (!LLPanelPreference::postBuild())
        {
            return false;
        }
        mScroll = findChild<LLScrollContainer>("inventory_settings_scroll");
        mForm = findChild<LLPanel>("inventory_settings_form");
        if (!mScroll || !mForm)
        {
            return false;
        }
        layoutForm();
        return true;
    }

    void reshape(S32 width, S32 height, bool called_from_parent = true) override
    {
        LLPanelPreference::reshape(width, height, called_from_parent);
        if (mForm)
        {
            layoutForm();
        }
    }

private:
    static constexpr S32 inset = AeloSpacing::lg;
    static constexpr S32 gap = AeloSpacing::sm;
    static constexpr S32 control_height = AeloSpacing::controlHeight;
    static constexpr std::array<const char*, 12> types{
        "clothing", "bodypart", "object", "outfit", "animation", "gesture",
        "landmark", "notecard", "texture", "sound", "script", "other"};

    void layoutForm()
    {
        const S32 width = llmax(1, mScroll->getRect().getWidth() - AeloFormLayout::scrollbar_width - 2);
        const S32 inner_width = llmax(1, width - 2 * inset);
        const S32 label_width = inner_width * 44 / 100;
        const bool columns = inner_width >= 400;
        S32 top = inset;
        struct Row
        {
            LLView* view;
            S32 left, top, width, height;
        };
        std::array<Row, 32> rows{};
        size_t count = 0;
        auto place = [&](const std::string& name, S32 left, S32 y, S32 w, S32 h)
        {
            LLView* view = mForm->findChild<LLView>(name, false);
            if (!view)
            {
                return h;
            }
            if (auto* text = dynamic_cast<LLTextBox*>(view))
            {
                text->reshape(w, h);
                h = llmax(h, text->getTextPixelHeight() + 4);
            }
            rows[count++] = {view, left, y, w, h};
            return h;
        };
        auto full = [&](const char* name, S32 height)
        {
            top += place(name, inset, top, inner_width, height) + gap;
        };
        auto field = [&](const std::string& label, const std::string& control, S32 control_width)
        {
            if (columns)
            {
                const S32 height = place(label, inset, top, label_width, control_height);
                place(control, inset + label_width + gap, top,
                      llmin(control_width, inner_width - label_width - gap), control_height);
                top += height + gap;
            }
            else
            {
                top += place(label, inset, top, inner_width, 16) + 4;
                top += place(control, inset, top, llmin(control_width, inner_width), control_height) + gap;
            }
        };
        full("inventory_click_enabled", 32);
        full("inventory_click_add", 40);
        full("inventory_click_modifiers", 24);
        top += gap;
        full("inventory_click_per_type", control_height);
        for (const char* type : types)
        {
            field(std::string("label_") + type, std::string("action_") + type, inner_width);
        }
        top += gap;
        full("inventory_click_warn_nocopy", 32);
        field("label_confirm_count", "inventory_click_confirm_count", 96);
        const S32 height = top + inset;
        mForm->reshape(width, height);
        for (size_t index = 0; index < count; ++index)
        {
            const Row& row = rows[index];
            row.view->setShape(LLRect(row.left, height - row.top, row.left + row.width,
                                      height - row.top - row.height));
        }
    }

    LLScrollContainer* mScroll = nullptr;
    LLPanel* mForm = nullptr;
};

class LLAeloRLVPreferences final : public LLPanelPreference
{
public:
    bool postBuild() override
    {
        if (!LLPanelPreference::postBuild()) return false;
        mEnabled = getChild<LLCheckBoxCtrl>("rlv_enabled");
        mEnabled->setCommitCallback([](LLUICtrl* control, const LLSD&)
        {
            AurexaRLV::requestEnabled(control->getValue().asBoolean());
        });
        getChild<LLUICtrl>("rlv_open_controls")->setCommitCallback([](LLUICtrl*, const LLSD&)
        {
            LLFloaterReg::showInstance("aurexa_rlv");
        });
        return true;
    }

    void draw() override
    {
        mEnabled->setValue(AurexaRLV::enabled());
        LLPanelPreference::draw();
    }

private:
    LLCheckBoxCtrl* mEnabled = nullptr;
};

#endif
