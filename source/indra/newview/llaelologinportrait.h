// SPDX-License-Identifier: LGPL-2.1-only
#pragma once
#include "llsd.h"
#include <string>

// Local account metadata only. Credentials stay with the viewer's login panel.
namespace AeloLoginPortrait
{
void update();
LLSD accounts();
void forget(const std::string& user_key);

// Existing local pictures are still available to Outfits and can be removed.
std::string pictureFile(const std::string& user_key);
void clearPicture(const std::string& user_key);
}
