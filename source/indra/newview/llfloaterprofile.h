/**
 * @file llfloaterprofile.h
 * @brief What the rest of the viewer may ask of a profile window.
 *
 * $LicenseInfo:firstyear=2022&license=viewerlgpl$
 * Second Life Viewer Source Code
 * Copyright (C) 2022, Linden Research, Inc.
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation;
 * version 2.1 of the License only.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301  USA
 *
 * Linden Research, Inc., 945 Battery Street, San Francisco, CA  94111  USA
 * $/LicenseInfo$
 */

#ifndef LL_LLFLOATERPROFILE_H
#define LL_LLFLOATERPROFILE_H

#include "llavatarnamecache.h"
#include "llavatarpropertiesprocessor.h"
#include "llfloater.h"

// The older tabbed window is gone; LLFloaterAeloProfile is the one profile.
// Landmarks, search, links and the toolbar still reach it through this name.
class LLFloaterProfile : public LLFloater
{
public:
    explicit LLFloaterProfile(const LLSD& key) : LLFloater(key) {}

    virtual void createPick(const LLPickData& data) = 0;
    virtual void showPick(const LLUUID& pick_id = LLUUID::null) = 0;
    virtual bool isPickTabSelected() = 0;
    virtual void refreshName() = 0;
    virtual void showClassified(const LLUUID& classified_id = LLUUID::null, bool edit = false) = 0;
    virtual void createClassified() = 0;
};

#endif // LL_LLFLOATERPROFILE_H
