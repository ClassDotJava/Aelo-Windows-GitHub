/** Nearby-chat presentation policy. SPDX-License-Identifier: LGPL-2.1-only */
#ifndef LL_AUREXA_CHAT_POLICY_H
#define LL_AUREXA_CHAT_POLICY_H
#include <string>
namespace AurexaChat
{
struct Presentation
{
    bool channel_available = true;
    bool channel_enabled = true;
    bool do_not_disturb = false;
    bool expanded = true;
    bool history_in_visible_chain = false;
    bool minimized = false;
    bool host_minimized = false;
    bool selected = true;
    bool obscured = false;
};
inline bool channelAllowsPopups(const Presentation& state)
{
    return state.channel_available && state.channel_enabled && !state.do_not_disturb;
}
inline bool showPopup(const Presentation& state, const std::string& preference)
{
    const bool readable = state.expanded && state.history_in_visible_chain &&
        !state.minimized && !state.host_minimized && state.selected && !state.obscured;
    // Avatar bubbles are independent: enabling them must never hide side chat.
    return channelAllowsPopups(state) && preference == "toast" && !readable;
}
}
#endif
