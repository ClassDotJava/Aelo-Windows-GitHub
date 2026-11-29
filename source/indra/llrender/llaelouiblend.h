/** UI snapshot blending. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

namespace AeloUIBlend
{
inline thread_local bool capturing = false;
// The whole interface is being drawn to the holographic layer: alpha blending
// keeps the layer's alpha premultiplied, nothing else changes.
inline thread_local bool layer = false;
}
