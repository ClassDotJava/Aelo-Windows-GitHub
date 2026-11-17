/** Floating chat contrast. SPDX-License-Identifier: LGPL-2.1-only */
#ifndef LL_AUREXA_CHAT_STYLE_H
#define LL_AUREXA_CHAT_STYLE_H
#include "v4color.h"
namespace AurexaChat
{
// Lighten only floating presentation. Preserve hue and exact alpha; leave the
// original chat-history colors and object-authored HUD text untouched.
inline LLColor4 floatingInk(LLColor4 color)
{
    const F32 luminance = .2126f * color.mV[0] + .7152f * color.mV[1] + .0722f * color.mV[2];
    if (luminance < .82f)
    {
        const F32 lift = (.82f - luminance) / (1.f - luminance);
        for (S32 i = 0; i < 3; ++i) color.mV[i] += (1.f - color.mV[i]) * lift;
    }
    return color;
}
}
#endif
