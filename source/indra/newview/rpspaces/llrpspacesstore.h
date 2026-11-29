/** Bounded asynchronous account-local storage. LGPL-2.1-only */
#pragma once
#include "llrpspacesstate.h"
#include <functional>
namespace RPSpaces::Store
{
using Read = std::function<void(bool, Document, std::string)>;
using Written = std::function<void(bool, std::string)>;
void read(const std::string &path, bool portable, Read callback);
void write(const std::string &path, const LLSD &data, Written callback, bool backup = true);
} // namespace RPSpaces::Store
