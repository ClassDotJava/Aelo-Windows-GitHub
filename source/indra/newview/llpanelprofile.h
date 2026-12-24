/**
* @file llpanelprofile.h
* @brief Profile panel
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

#ifndef LL_LLPANELPROFILE_H
#define LL_LLPANELPROFILE_H

#include "llavatarpropertiesprocessor.h"
#include "llcallingcard.h"
#include "llfloater.h"
#include "llpanel.h"
#include "llpanelavatar.h"
#include "llmediactrl.h"
#include "llvoiceclient.h"
#include <functional>
#include <string>

class LLButton;
class LLMediaCtrl;
class LLTextEditor;
class LLProfileImageCtrl;

/**
* Panel for displaying Avatar's first life related info.
*/
class LLPanelProfileFirstLife
    : public LLPanelProfilePropertiesProcessorTab
{
public:
    LLPanelProfileFirstLife();
    /*virtual*/ ~LLPanelProfileFirstLife();

    void onOpen(const LLSD& key) override;

    bool postBuild() override;
    void reshape(S32 width, S32 height, bool called_from_parent = true) override;

    void processProperties(void* data, EAvatarProcessorType type) override;
    void processProperties(const LLAvatarData* avatar_data);

    void resetData() override;

    void setProfileImageUploading(bool loading);
    void setProfileImageUploaded(const LLUUID &image_asset_id);
    // The window says how a picture of yours is getting on.
    void setNews(std::function<void(const std::string& note, bool busy)> tell) { mNews = std::move(tell); }
    // What was written here could not be saved, and waits to be saved again.
    void saveFailed() { onSetDescriptionDirty(); }

    bool hasUnsavedChanges() override { return mHasUnsavedChanges; }
    void commitUnsavedChanges() override;

protected:
    void setLoaded() override;

    void arrange(); // the picture gives way so its buttons always fit
    void onUploadPhoto();
    void onChangePhoto();
    void onRemovePhoto();
    void onCommitPhoto(const LLUUID& id);
    void setDescriptionText(const std::string &text);
    void onSetDescriptionDirty();
    void onSaveDescriptionChanges();
    void onDiscardDescriptionChanges();

    LLTextEditor*   mDescriptionEdit;
    LLProfileImageCtrl* mPicture = nullptr;
    LLButton* mUploadPhoto;
    LLButton* mChangePhoto;
    LLButton* mRemovePhoto;
    LLButton* mSaveChanges;
    LLButton* mDiscardChanges;

    LLHandle<LLFloater> mFloaterTexturePickerHandle;

    std::string     mCurrentDescription;
    bool            mHasUnsavedChanges;
    std::function<void(const std::string& note, bool busy)> mNews;
};

// The small "what may this friend do" window, not opened yet.
LLFloater* createProfilePermissions(LLView* owner, const LLUUID& avatar_id);

// Asks for a picture file and makes it your profile picture. The owner hears how
// it goes while it is still open: what to say, and whether there is more to come.
using UploadNews = std::function<void(const std::string& note, bool busy)>;
void uploadProfilePicture(LLPanel* owner, UploadNews tell);

#endif //LL_LLPANELPROFILE_H
