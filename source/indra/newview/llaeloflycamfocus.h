// SPDX-License-Identifier: LGPL-2.1-only
#pragma once
#include "stdtypes.h"

// The fly cam's lens. Someone in the middle of the view is kept sharp and the
// lens opens, so that what is behind them blurs (llaeloflycam.cpp).
namespace AeloFlycamFocus
{
// The opening the depth of field uses, given the one you set yourself.
F32 aperture(F32 yours);
}
