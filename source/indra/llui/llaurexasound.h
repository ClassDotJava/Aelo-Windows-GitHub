/** UI sound routing. No asset downloads or playback in the UI policy.
 * SPDX-License-Identifier: LGPL-2.1-only */
#ifndef LL_AUREXA_SOUND_H
#define LL_AUREXA_SOUND_H
#include <string>
namespace AurexaSound
{
const char* defaultClick(bool toggle = false);
// A custom control that supplies its own feedback can consume the shared
// pointer click. Returns false if this gesture already had a click.
bool claimClick();
// One sound per UI mouse gesture, including controls that have no sound flags.
// A negative button disables gesture tracking (e.g. non-pointer activation).
class ClickScope
{
public:
    ClickScope(int button, bool down);
    ~ClickScope();
    void handledUI() { mHandled = true; }
    bool claim();
    ClickScope(const ClickScope&) = delete;
    ClickScope& operator=(const ClickScope&) = delete;
private:
    int mButton;
    bool mDown;
    bool mHandled = false;
    ClickScope* mPrevious;
};

inline const char* setting(const std::string& control)
{
    if (control == "inventory") return "AurexaSoundInventory";
    if (control == "aurexa_ao" || control == "aurexa_ao_settings") return "AurexaSoundAO";
    if (control == "chat" || control == "people" || control == "speak" || control == "voice") return "AurexaSoundChat";
    if (control == "map" || control == "places" || control == "destinations" || control == "home_btn") return "AurexaSoundTravel";
    if (control == "appearance" || control == "avatar" || control == "profile") return "AurexaSoundAppearance";
    return "AurexaSoundButtons";
}
}
#endif
