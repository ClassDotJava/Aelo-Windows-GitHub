/** Creator Mode's product pictures: one button, and the rack takes every colour and all of them together. LGPL-2.1-only. */
#pragma once
#include "llrpcreatorphotopolicy.h"
#include "llpointer.h"
#include "lluuid.h"
#include "v3math.h"
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

class LLImageRaw;
class LLViewerTexture;

// While it works the world is hidden, all but one mesh at a time, and the rack waits. However it ends,
// everything you saw, had picked and were lit by is back at once.
class LLRPCreatorPhotos
{
public:
    struct Picture
    {
        std::string name, path;
        LLPointer<LLViewerTexture> face; // small, for the panel
        bool saved = false, lost = false;
    };

    static LLRPCreatorPhotos& instance();
    void refresh(); // every frame
    void start();
    void stop(const std::string& why = std::string()); // what it took so far stays
    void clear();   // another account, or leaving for good

    bool busy() const { return mOn; }
    bool saving() const { return mSaving > 0; }
    S32 count() const;                            // how many there will be
    std::string progress() const;
    F32 share() const;
    const std::vector<Picture>& pictures() const; // the last ones of the outfit that is open
    S32 ready() const;                            // how many of those are on your disk
    void reveal() const;
    void upload() const;                          // puts them on the upload list, where they get their price

private:
    using Image = RPCreatorPhotoPolicy::Image;
    struct Shot { LLUUID root; S32 rig, colour; bool back; size_t picture; };

    void next();
    void lose();
    void together();
    void send(size_t picture, std::function<Image()> make);
    void arrived(U32 run, size_t picture, bool saved, const LLPointer<LLImageRaw>& face);
    void over();
    void finish();

    bool mOn = false, mStopped = false;
    std::vector<Shot> mShots;
    std::vector<Picture> mPictures;
    std::string mOutfit, mTitle, mFolder;
    RPCreatorPhotoPolicy::Backdrop mBackdrop = RPCreatorPhotoPolicy::Backdrop::Clear;
    std::map<std::pair<S32, bool>, RPCreatorPhotoPolicy::Aim> mAims; // rig and side: where the clothes really are
    RPCreatorPhotoPolicy::Aim mAim;
    std::vector<std::shared_ptr<const Image>> mCuts;                 // every colour from the front, for the one with all of them
    std::vector<LLUUID> mPicked;
    LLVector3 mTowards;
    size_t mAt = 0, mSent = 0;
    S32 mTries = 0, mEdge = 1024, mSaving = 0, mFronts = 0, mTaken = 0;
    bool mAimed = false, mHalved = false;
    F64 mSince = 0., mLast = 0.;
    U32 mRun = 0;
};
