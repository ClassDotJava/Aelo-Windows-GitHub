/** Automatic mesh sole contact. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include <string>
class LLVOAvatar;

namespace AurexaShoes
{
void update();
void snapOnce();
const std::string& status();
const std::string& footwearSummary();
const std::string& footwearDetails();
std::string hoveredFootwear(LLVOAvatar& avatar);
}
