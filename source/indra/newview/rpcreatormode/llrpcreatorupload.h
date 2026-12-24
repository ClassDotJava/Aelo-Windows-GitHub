/** Creator Mode uploads: files from your computer, priced, sent once, then ready for the rack. LGPL-2.1-only. */
#pragma once
#include "llrpcreatoruploadpolicy.h"
#include "llpointer.h"
#include "lluuid.h"
#include "v3math.h"
#include <functional>
#include <memory>
#include <string>
#include <vector>

class LLViewerTexture;
class LLWholeModelUploadObserver;
namespace AeloBulkMesh { struct Prepared; }

// Nothing is ever sent without upload(), and that needs the number of files and the price you saw.
// Meshes go one at a time. A file whose answer got lost is never sent again by itself.
class LLRPCreatorUpload
{
public:
    using Kind = RPCreatorUploadPolicy::Kind;
    using State = RPCreatorUploadPolicy::State;
    struct File : RPCreatorUploadPolicy::Item
    {
        LLUUID id;
        std::string path, name, told;        // told: what you should know about it, in plain words
        LLPointer<LLViewerTexture> face;     // its own small picture
        S32 width = 0, height = 0;           // pictures, the way they go up
        S32 wasWide = 0, wasHigh = 0;        // before that, when they had to change
        S32 triangles = 0, pieces = 0;       // meshes
        bool rigged = false, bones = true;   // bones: Second Life knows all of them
        LLVector3 size;
        LLUUID item, asset;                  // in your inventory
        LLUUID before;                       // the picture an earlier version of this file became
        bool placed = false;                 // put down in the world, or swapped in
        std::string outfit;                  // the outfit that was open when you sent it
        U32 run = 0;                         // sent together with the others of this number
        bool kept = false;                   // its outfit has it
        bool ours = false;                   // a product picture the rack took, for your ad
        F64 since = 0.;
        U32 edition = 0;                     // goes up each time the file is read again
        S64 bytes = 0, saved = 0;            // what the file was when it was read
        std::string data;                    // a picture, ready to go
        std::shared_ptr<AeloBulkMesh::Prepared> mesh;
    };

    static LLRPCreatorUpload& instance();
    ~LLRPCreatorUpload();
    void refresh(); // every frame, with Creator Mode open or not, so what you paid for always arrives
    void clear();   // another account, or leaving

    const std::vector<File>& files() const { return mFiles; }
    const File* file(const LLUUID& id) const;
    RPCreatorUploadPolicy::Tally tally() const { return RPCreatorUploadPolicy::tally(mFiles); }
    bool working() const;  // something is being read or sent
    S32 purse() const;     // your L$, less what is on its way

    void choose(Kind kind);
    void add(const std::vector<std::string>& paths, bool ours = false); // files or folders, or the rack's own product pictures
    void remove(const LLUUID& id);
    void removeDone();
    void rename(const LLUUID& id, const std::string& name);
    void retry(const LLUUID& id);
    void upload(S32 files, S64 price); // everything that is ready, and only for what the button said
    void stop();           // what is on its way still arrives
    S32 running() const { return mRunFiles; } // how many you sent off together

    bool joints() const { return mJoints; }
    bool textures() const { return mTextures; }
    void setJoints(bool on);
    void setTextures(bool on);

    // Meshes that arrived and are not standing in the world yet.
    std::vector<const File*> standing() const;
    void placed(const std::vector<LLUUID>& items, bool on = true);
    // Pictures for a new outfit: the ones sent together with these meshes, and any that no outfit has yet.
    std::vector<LLUUID> with(const std::vector<LLUUID>& meshes = {}) const;

    // Files held over the viewer right now, so the page can open up for them.
    void hover(S32 count);
    S32 hovering() const;
    U32 news() const { return mNews; } // goes up when the top of the list has something new

private:
    File* find(const LLUUID& id);
    void read();           // the next picture, away from the main thread
    void review();         // the next mesh, through the viewer's own checks
    void reviewed(const LLUUID& id, U32 edition, const std::shared_ptr<AeloBulkMesh::Prepared>& mesh, const std::string& why);
    void again(File& file, bool keep); // read it again; keep holds on to your yes
    void watch();          // notices when you save a file again
    void send();
    void sendPicture(File& file);
    void sendMesh(File& file);
    void arrived(File& file, const LLUUID& item, const LLUUID& asset, S32 price);
    void lost(File& file, bool sure, const std::string& why);
    void sink();           // finished ones go below what still needs you
    void swapIn();         // a picture you saved again goes where its older version was
    void handOver();       // finished pictures join their outfit
    void finish();

    std::vector<File> mFiles;
    LLUUID mAgent, mSession, mRegion;
    LLUUID mReviewing, mSending; // one mesh being checked, one mesh on its way
    F64 mReviewSince = 0., mNextWatch = 0., mIdleSince = 0., mHoverUntil = 0.;
    S32 mHover = 0, mPurse = 0;
    U32 mAdding = 0, mReviewEdition = 0, mNews = 0, mRunNumber = 0;
    bool mReading = false; // a picture is being decoded. Only that work itself says when it is over
    bool mJoints = false, mTextures = false, mWatching = false, mLooking = false, mPreview = false, mRun = false;
    S32 mRunDone = 0, mRunPaid = 0, mRunFiles = 0;
    S32 mSwapped = 0, mSwappedFaces = 0; // told together with the rest
    std::string mSwappedName;
    std::vector<std::pair<LLUUID, std::pair<S64, S64>>> mSeen; // the last look at each file
    std::vector<std::shared_ptr<LLWholeModelUploadObserver>> mAnswers; // kept, because an answer may come late
};
