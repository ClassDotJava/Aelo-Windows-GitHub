/** Preferences > Poses: switch off poses the viewer forces. LGPL-2.1-only. */
#include "llviewerprecompiledheaders.h"
#include "llfloaterpreference.h"
#include "llfloateraurexarp.h" // AeloRPDraw: shared redesign drawing
#include "llaurexaprofiledraw.h"
#include "llcheckboxctrl.h"
#include "llrender2dutils.h"
#include "lltextbox.h"
#include <array>

namespace
{
// A card with an icon for each pose; the check box and its hint sit on it.
class LLPanelAeloPosePreferences final : public LLPanelPreference
{
public:
    void draw() override
    {
        const auto c = AeloRPDraw::colors();
        constexpr std::array<std::pair<const char*, const char*>, 4> cards{{
            {"pose_edit", "path:5,19 11,13|11,13 9,8 13,6 18,11 16,15 11,13|14,4 20,10"},
            {"pose_appearance", "path:c12,5,2.2|12,7.5 12,14|4,10 12,9 20,10|12,14 8.5,21|12,14 15.5,21"},
            {"pose_away", "path:20,14.5 18,17 14.5,19.5 10,19.5 6,17 4,13 4.5,8.5 7,5.5 10.5,4 9,8 9.5,12 12,15 16,16 20,14.5"},
            {"pose_typing", "path:3,7 21,7 21,17 3,17 3,7|6,10 7,10|10,10 11,10|14,10 15,10|18,10 18,10|7,14 17,14"}}};
        for (const auto& [name, icon] : cards)
        {
            auto* box = findChild<LLCheckBoxCtrl>(name);
            if (!box) continue;
            const auto& b = box->getRect();
            const LLRect card(24, b.mTop + 14, getRect().getWidth() - 24, b.mTop - 62);
            const bool on = box->get();
            AeloRPDraw::card(card, on, 12.f);
            const LLRect badge(card.mLeft + 14, card.getCenterY() + 18, card.mLeft + 50, card.getCenterY() - 18);
            const LLColor4 tone = on ? c.accent : c.muted;
            AurexaProfileDraw::rounded(badge, 10.f, tone % .16f, tone % .16f);
            AeloRPDraw::icon(icon, LLRect(badge.mLeft + 7, badge.mTop - 7, badge.mRight - 7, badge.mBottom + 7), tone, 1.7f);
            const std::string state = on ? "Plays" : "Off \xC2\xB7 your own pose";
            AeloRPDraw::text(state, card.mRight - 14, b.getCenterY(), on ? c.muted : c.accent, !on, 160, 2);
        }
        LLPanelPreference::draw();
    }
};
static LLPanelInjector<LLPanelAeloPosePreferences> t_aelo_pose_preferences("panel_aelo_pose_preferences");
}
