// SPDX-License-Identifier: LGPL-2.1-only
#pragma once

#include "llrprigmodel.h"

#include <atomic>

namespace RPRigPreview
{
ImportedModel importGlb(const std::string& path, const Rig& standard, const std::atomic_bool& cancelled,
                        std::string* sourceBytes = nullptr);
}
