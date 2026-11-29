/** Native mesh review and sequential, explicitly confirmed bulk uploads. LGPL-2.1-only. */
#pragma once
#include "llfloater.h"
#include "llmodel.h"
#include "lluploadfloaterobservers.h"
#include "llaelobulkmeshpolicy.h"
#include <functional>
#include <memory>
#include <map>
#include <vector>
#include <set>
class LLAeloMeshCards;
namespace AeloBulkMesh {
void open();void mount(LLPanel*);void tick();bool drop(S32 rawX,S32 rawY,const std::string& payload,bool commit);
struct Prepared {
 std::vector<LLModelInstance> models;
 std::map<std::string,std::string> sources;
 LLVector3 scale;
 bool textures=false,skin=false,joints=false,lockScale=false;
 LLUUID agent,region,session,destination;
 std::string url;
 S32 price=0;F64 quoted=0.;
};
using Ready=std::function<void(std::shared_ptr<Prepared>,const std::string&)>;
}
class LLPanelAeloBulkMesh final:public LLPanel,public LLWholeModelUploadObserver {
public:
 explicit LLPanelAeloBulkMesh(const LLPanel::Params& p):LLPanel(p){}
 ~LLPanelAeloBulkMesh() override;
 bool postBuild() override;void onOpen(const LLSD&) override;void suspend();void draw() override;void tick();
 void addPaths(const std::vector<std::string>&);bool canDrop() const;void reshape(S32,S32,bool called_from_parent=true) override;
 void onModelUploadSuccess() override;void onModelUploadFailure() override;
private:
 struct Row {
  LLUUID id;std::string file,message,checksum;LLSD options,preview;
  AeloBulkMeshPolicy::State state=AeloBulkMeshPolicy::State::Pending;
  std::shared_ptr<AeloBulkMesh::Prepared> prepared;
  S64 bytes=0,modified=0;S32 paid=-1;bool checked=true,fileValid=true;
 };
 std::vector<Row> mRows;LLUUID mAccount,mRegion,mSession,mDestination;S32 mWorking=-1,mSending=-1;
 std::set<LLUUID> mSendIDs;std::shared_ptr<LLWholeModelUploadObserver> mUploadObserver;
 bool mPreparing=false,mPaused=true,mAuthorized=false,mConfirming=false,mReading=false,mChecking=false;
 // Upload pressed while some quotes were missing or stale: refresh them, then
 // show the confirmation by itself. 0 off, 1 selected files, 2 all files.
 S32 mConfirmAfterPrepare=0;bool mQuoteRefreshUsed=false,mAutoConfirming=false,mConfirmAll=false;
 LLAeloMeshCards* mCards=nullptr;
 S64 mApproved=0,mSpent=0;U64 mGeneration=0,mFileTicket=0;F64 mStarted=0.,mNextRefresh=0.;
 void addFiles();void refresh() override;void refreshActions();void syncRegion();void prepare(S32 index,bool automatic);void nextPrepare();void confirm(bool all);void nextUpload();void status(const std::string&);
 void clearReview();bool sameSession() const;bool unchanged(const Row&) const;LLSD commonOptions() const;S32 selected() const;
 void exportReport();void confirmChecked();void nextUploadChecked();void prepareChecked(S32,bool,const LLSD&);
 void checkFiles(const std::vector<std::string>&,std::function<void(const LLSD&)>,const std::vector<std::string>& textures={});
};
// Compatibility shortcut: the old window immediately opens the Creator tab.
class LLFloaterAeloBulkMesh final:public LLFloater {
public:explicit LLFloaterAeloBulkMesh(const LLSD& key):LLFloater(key){}void onOpen(const LLSD&) override{AeloBulkMesh::open();setVisible(false);}
};
