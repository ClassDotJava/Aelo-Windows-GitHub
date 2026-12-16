// SPDX-License-Identifier: LGPL-2.1-only
#pragma once
#include "stdtypes.h"
#include <algorithm>

namespace AeloFlux
{
// Wide poster artwork puts its title on the right. Keep the saved-account
// and manual sign-in surfaces on a common axis away from that lettering.
inline S32 cardCenter(S32 w)
{
    return w < 920 ? w / 2 : w * 3 / 10;
}

struct Layout { S32 split, cx, form, bar, bottom; };
inline Layout layout(S32 w, S32 h)
{
    // Keep the authentication controls at their natural size at high UI scales.
    const S32 split = w >= 920 ? std::min(w - 446, (w * 58) / 100) : 0;
    const S32 form = std::max(1, std::min(392, w - split - (split ? 80 : 48)));
    return {split, split + (w - split) / 2, form, h < 620 ? 54 : 76, h < 620 ? 42 : 60};
}
}
