/** Typed UI state adapters; never inspect message/editor contents. LGPL-2.1-only */
#pragma once
#include "llrpspacesstate.h"
namespace RPSpaces::Providers
{
bool eligible(LLFloater &window);
bool canOpen(const std::string &registry);
LLSD capture(LLFloater &window);
bool restore(LLFloater &window, const LLSD &state);
bool supports(LLFloater &window);
bool media(LLFloater &window);
std::string hint(LLFloater &window);
} // namespace RPSpaces::Providers
