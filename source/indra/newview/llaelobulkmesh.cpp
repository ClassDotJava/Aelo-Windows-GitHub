/** Bulk mesh queue: native previews and quotes, one confirmed upload at a time. LGPL-2.1-only. */
#include "llviewerprecompiledheaders.h"
#include "llaurexashopupload.h"
#include "llstatusbar.h"
#include "llaelobulkmesh.h"
#include "llaelobulkmeshqueue.h"
#include "llaelobulkmeshcards.h"
#include "llfilepicker.h"
#include "lllineeditor.h"
#include "llviewermenufile.h"
#include "lltexteditor.h"
#include "llprogressbar.h"
#include "lltabcontainer.h"
#include "llfloaterbuycurrency.h"
#include "workqueue.h"
#include "llui.h"
#include <limits>
#include "llfloatermodelpreview.h"
#include "llagent.h"
#include "llviewerregion.h"
#include "llviewerwindow.h"
#include "llviewercontrol.h"
#include "llfloaterreg.h"
#include "llbutton.h"
#include "llcheckboxctrl.h"
#include "llspinctrl.h"
#include "lltextbox.h"
#include "llscrolllistctrl.h"
#include "llscrolllistitem.h"
#include "llfilepicker.h"
#include "llfile.h"
#include "lldir.h"
#include "llinventorymodel.h"
#include "llinventorypanel.h"
#include "llfolderviewmodelinventory.h"
#include "llfolderviewitem.h"
#include "llnotificationsutil.h"
#include "llframetimer.h"
#include "llstatusbar.h"
#include "llmeshrepository.h"
#include <algorithm>
#include <cstdint>
using State=AeloBulkMeshPolicy::State;
namespace {
bool needsQuote(State state){return state==State::Pending||state==State::Cancelled;}
bool uploadChoice(State state){return state!=State::Done&&state!=State::Cancelled;}
LLHandle<LLView> queueView;
std::string label(State state){
 switch(state){case State::Pending:return "Needs quote";case State::Preparing:return "Preparing";case State::Ready:return "Ready";case State::Uploading:return "Uploading";case State::Done:return "Uploaded";case State::Failed:return "Preflight failed";case State::Uncertain:return "Check inventory / payment";case State::Cancelled:return "Cancelled";}return "";
}
class UploadResult final:public LLWholeModelUploadObserver {
public:std::function<void(bool)> done;
 void onModelUploadSuccess() override{done(true);}void onModelUploadFailure() override{done(false);}
};
}
void LLPanelAeloBulkMesh::status(const std::string& message){getChild<LLTextBox>("status")->setText(message);}
bool LLPanelAeloBulkMesh::sameSession() const{return gAgent.getRegion()&&gAgent.getID()==mAccount&&gAgent.getSessionID()==mSession&&gAgent.getRegion()->getRegionID()==mRegion;}
bool LLPanelAeloBulkMesh::unchanged(const Row& row) const{return row.fileValid;}
LLSD LLPanelAeloBulkMesh::commonOptions() const {
 LLSD value;value["textures"]=getChild<LLCheckBoxCtrl>("textures")->getValue();value["skin"]=getChild<LLCheckBoxCtrl>("skin")->getValue();value["joints"]=getChild<LLCheckBoxCtrl>("joints")->getValue();value["lock_scale"]=getChild<LLCheckBoxCtrl>("lock_scale")->getValue();value["scale"]=getChild<LLSpinCtrl>("scale")->getValue();value["destination"]=mDestination;value["name_pattern"]=getChild<LLLineEditor>("name_pattern")->getText();return value;
}
S32 LLPanelAeloBulkMesh::selected() const {
 auto* item=getChild<LLScrollListCtrl>("files")->getFirstSelected();if(!item)return -1;
 const auto id=item->getUUID();for(S32 i=0;i<S32(mRows.size());++i)if(mRows[i].id==id)return i;return -1;
}
bool LLPanelAeloBulkMesh::canDrop() const{return sameSession()&&!mPreparing&&!mReading&&!mChecking&&!mAuthorized&&!mConfirming&&mSending<0&&mWorking<0;}
void LLPanelAeloBulkMesh::addFiles(){
 if(!canDrop()){status("Finish the current operation before adding files.");return;}const auto handle=getHandle();
 LLFilePickerReplyThread::startPicker([handle](const std::vector<std::string>& files,LLFilePicker::ELoadFilter,LLFilePicker::ESaveFilter){if(auto* self=dynamic_cast<LLPanelAeloBulkMesh*>(handle.get()))self->addPaths(files);},LLFilePicker::FFLOAD_MODEL,true);
}
void LLPanelAeloBulkMesh::checkFiles(const std::vector<std::string>& paths,std::function<void(const LLSD&)> done,const std::vector<std::string>& textures){
 auto main=LL::WorkQueue::getInstance("mainloop"),worker=LL::WorkQueue::getInstance("General");if(!main||!worker){status("File workers are not ready. Try again.");mChecking=mReading=false;done(LLSD::emptyArray());return;}
 const auto handle=getHandle();const auto generation=mGeneration;const U64 ticket=++mFileTicket;
 if(!main->postTo(worker,[paths,textures](){LLSD rows=LLSD::emptyArray();for(const auto& path:paths){try{auto info=AeloBulkMeshQueue::fileInfo(path);if(!textures.empty())info["texture_warnings"]=AeloBulkMeshQueue::textureWarnings(path,textures);rows.append(info);}catch(const std::exception&){LLSD failed;failed["file"]=path;failed["error"]="This path could not be read. Use a readable local file.";rows.append(failed);}}return rows;},[handle,generation,ticket,done](const LLSD& rows){if(auto* self=dynamic_cast<LLPanelAeloBulkMesh*>(handle.get()))if(self->mFileTicket==ticket){self->mChecking=false;if(self->mGeneration==generation&&self->sameSession())done(rows);}})){mChecking=mReading=false;status("File checking is busy. Try again.");done(LLSD::emptyArray());}
}
void LLPanelAeloBulkMesh::addPaths(const std::vector<std::string>& paths){
 if(!canDrop()||paths.empty())return;auto main=LL::WorkQueue::getInstance("mainloop"),worker=LL::WorkQueue::getInstance("General");if(!main||!worker)return;
 const auto handle=getHandle();const U64 serial=mGeneration;mReading=true;status("Scanning local files and folders on a worker thread…");
 if(!main->postTo(worker,[paths](){try{return AeloBulkMeshQueue::scan(paths);}catch(const std::exception&){return LLSD::emptyArray();}},[handle,serial](const LLSD& entries){
  auto* self=dynamic_cast<LLPanelAeloBulkMesh*>(handle.get());if(!self||self->mGeneration!=serial)return;self->mReading=false;if(!self->sameSession())return;S64 total=0;for(const auto& row:self->mRows)total+=row.bytes;S32 added=0;
  for(const auto& info:llsd::inArray(entries)){
   const auto file=info["file"].asString();if(self->mRows.size()>=50||std::any_of(self->mRows.begin(),self->mRows.end(),[&](const Row& r){return r.file==file;}))continue;
   Row row;row.id.generate();row.file=file;row.bytes=S64(info["bytes"].asReal());row.modified=S64(info["modified"].asReal());row.checksum=info["hash"].asString();row.options=self->commonOptions();total+=row.bytes;
   if(info.has("error")||total>256LL*1024*1024){row.state=State::Failed;row.checked=false;row.message=info.has("error")?info["error"].asString():"Use a batch below 256 MB.";}else row.message="Queued. Prepare validates geometry, LOD, textures and physics before quoting.";
   self->mRows.push_back(std::move(row));++added;
  }++self->mGeneration;self->mAuthorized=false;
  self->status(added ? std::to_string(added)+" files added. Checking them and getting quotes now; nothing uploads until you confirm."
    : "No new files added. Choose Collada (.dae) files or a folder, or remove duplicates and check the 50-file limit.");
  // Seamless: new files go straight into preparation, one after another.
  if(added){self->mPaused=false;self->mPreparing=true;self->nextPrepare();}
  self->refresh();
 })){mReading=false;status("File scanning is busy. Try again.");}refresh();
}
void LLPanelAeloBulkMesh::clearReview(){
 mPreparing=false;auto* preview=LLFloaterReg::findTypedInstance<LLFloaterModelPreview>("upload_model");
 if(preview&&preview->batchReviewActive()){preview->cancelBatchReview("Preparation paused. The file can be prepared again.");preview->closeFloater();}mWorking=-1;
}
void LLPanelAeloBulkMesh::prepare(S32 index,bool automatic){
 if(index<0||index>=S32(mRows.size())||mRows[index].state==State::Done||mRows[index].state==State::Uncertain||!sameSession()||mReading||mChecking||mAuthorized||mConfirming||mSending>=0||mWorking>=0)return;mWorking=index;mStarted=LLFrameTimer::getElapsedSeconds();mChecking=true;mRows[index].state=State::Preparing;mRows[index].message="Checking the local file…";
 const auto handle=getHandle();checkFiles({mRows[index].file},[handle,index,automatic](const LLSD& rows){if(auto* self=dynamic_cast<LLPanelAeloBulkMesh*>(handle.get())){self->mWorking=-1;if(index>=S32(self->mRows.size()))return;if(rows.size()!=1||rows[0].has("error")){self->mRows[index].state=State::Failed;self->mRows[index].prepared.reset();self->mRows[index].message=rows.size()==1?rows[0]["error"].asString():"The file could not be checked.";self->refresh();return;}self->prepareChecked(index,automatic,rows[0]);}});refresh();
}
void LLPanelAeloBulkMesh::prepareChecked(S32 index,bool automatic,const LLSD& info){
 if(index<0||index>=S32(mRows.size())||!sameSession()||mSending>=0||mWorking>=0)return;
 auto& row=mRows[index];if(row.state==State::Done||row.state==State::Uncertain)return;
 S64 bytes=S64(info["bytes"].asReal());for(const auto& other:mRows)if(other.id!=row.id)bytes+=other.bytes;
 if(bytes>256LL*1024*1024){row.state=State::Failed;row.prepared.reset();row.message="Use a batch below 256 MB.";refresh();return;}
 row.bytes=S64(info["bytes"].asReal());row.modified=S64(info["modified"].asReal());row.checksum=info["hash"].asString();row.fileValid=true;row.state=State::Preparing;row.prepared.reset();row.message=automatic?"Validating geometry, LOD, materials, physics and fee":"Review LODs and physics, calculate the fee, then Add to batch.";
 row.options["name"]=AeloBulkMeshQueue::name(row.options["name_pattern"].asString(),gDirUtilp->getBaseFileName(row.file,true),index+1);
 mWorking=index;mStarted=LLFrameTimer::getElapsedSeconds();const auto id=row.id;const U64 generation=mGeneration;const auto handle=getHandle();
 auto* preview=LLFloaterReg::getTypedInstance<LLFloaterModelPreview>("upload_model");
 if(!preview){row.state=State::Failed;row.message="Native mesh preview is unavailable.";mWorking=-1;refresh();return;}
 preview->beginBatchReview(row.file,row.options,id,automatic,[handle,id,generation](std::shared_ptr<AeloBulkMesh::Prepared> result,const std::string& error){
  auto* self=dynamic_cast<LLPanelAeloBulkMesh*>(handle.get());if(!self||self->mGeneration!=generation)return;
  auto it=std::find_if(self->mRows.begin(),self->mRows.end(),[&](const Row& row){return row.id==id;});if(it==self->mRows.end())return;
  std::vector<std::string> textures;if(result&&result->textures)for(const auto& instance:result->models){for(const auto& material:instance.mMaterial){if(textures.size()>=256)break;if(!material.second.mDiffuseMapFilename.empty())textures.push_back(material.second.mDiffuseMapFilename);}if(textures.size()>=256)break;}
  self->mChecking=true;self->checkFiles({it->file},[handle,id,result,error](const LLSD& infos){
   auto* current=dynamic_cast<LLPanelAeloBulkMesh*>(handle.get());if(!current)return;current->mWorking=-1;
   auto found=std::find_if(current->mRows.begin(),current->mRows.end(),[&](const Row& row){return row.id==id;});if(found==current->mRows.end())return;
   found->fileValid=infos.size()==1&&!infos[0].has("error")&&S64(infos[0]["bytes"].asReal())==found->bytes&&S64(infos[0]["modified"].asReal())==found->modified&&infos[0]["hash"].asString()==found->checksum;
   if(result&&current->sameSession()&&current->unchanged(*found)){
    found->prepared=result;found->state=State::Ready;found->preview=LLSD::emptyArray();
    S64 triangles=0;bool missingLOD=false,missingPhysics=false;std::set<LLModel*> counted;
    for(const auto& instance:result->models){if(instance.mModel&&counted.insert(instance.mModel.get()).second){for(S32 f=0;f<instance.mModel->getNumVolumeFaces();++f)triangles+=instance.mModel->getVolumeFace(f).mNumIndices/3;for(int lod=LLModel::LOD_IMPOSTOR;lod<LLModel::LOD_HIGH;++lod)if(!instance.mLOD[lod]||instance.mLOD[lod]->getNumVolumeFaces()==0)missingLOD=true;if(!instance.mLOD[LLModel::LOD_PHYSICS])missingPhysics=true;}}
    found->message=std::to_string(result->models.size())+" instances · "+std::to_string(triangles)+" high-LOD triangles.";
    if(triangles>100000)found->message+=" Dense geometry: reduce detail in Review > Level of Detail if possible.";
    if(missingLOD)found->message+=" Some LODs are empty: generate or choose them in Review to prevent distant disappearance.";
    if(missingPhysics)found->message+=" No separate physics mesh: review the native physics shape and cost.";
    found->message+=infos[0]["texture_warnings"].asString();
    if(!missingLOD&&!missingPhysics&&infos[0]["texture_warnings"].asString().empty())found->message+=" Geometry, LOD and physics preflight ready; use Review for per-file settings.";
    // A bounded wireframe snapshot of the actual model. No texture reads or
    // model reloads occur while drawing the virtualized preview cards.
    if(!result->models.empty()&&result->models[0].mModel){
     const auto model=result->models[0].mModel;std::vector<std::array<F32,4>> edges;F32 loX=F32_MAX,loY=F32_MAX,hiX=-F32_MAX,hiY=-F32_MAX;
     for(S32 face=0;face<model->getNumVolumeFaces()&&face<64&&edges.size()<512;++face){const auto& f=model->getVolumeFace(face);const S32 stride=llmax(3,(f.mNumIndices/384/3)*3);
      for(S32 k=0;k+2<f.mNumIndices&&edges.size()<512;k+=stride)for(int e=0;e<3&&edges.size()<512;++e){const auto a=f.mIndices[k+e],b=f.mIndices[k+(e+1)%3];if(a>=f.mNumVertices||b>=f.mNumVertices)continue;const auto* va=f.mPositions[a].getF32ptr();const auto* vb=f.mPositions[b].getF32ptr();std::array<F32,4> line{{va[0]+.35f*va[1],va[2]+.2f*va[1],vb[0]+.35f*vb[1],vb[2]+.2f*vb[1]}};if(!std::all_of(line.begin(),line.end(),[](F32 value){return std::isfinite(value);}))continue;loX=llmin(loX,llmin(line[0],line[2]));hiX=llmax(hiX,llmax(line[0],line[2]));loY=llmin(loY,llmin(line[1],line[3]));hiY=llmax(hiY,llmax(line[1],line[3]));edges.push_back(line);}
     }
     for(const auto& edge:edges){LLSD line=LLSD::emptyArray();line.append((edge[0]-loX)/llmax(.001f,hiX-loX));line.append((edge[1]-loY)/llmax(.001f,hiY-loY));line.append((edge[2]-loX)/llmax(.001f,hiX-loX));line.append((edge[3]-loY)/llmax(.001f,hiY-loY));found->preview.append(line);}
    }
    current->status("Prepared "+gDirUtilp->getBaseFileName(found->file)+" · L$"+std::to_string(result->price)+". No upload has been sent.");
   }else{found->state=State::Failed;found->message=error.empty()?"File or session changed. Prepare again.":error;if(error.find("existing mesh preview")!=std::string::npos||error.find("interrupted")!=std::string::npos)current->mPreparing=false;}
   current->refresh();
  },textures);
 });refresh();
}
void LLPanelAeloBulkMesh::nextPrepare(){
 if(!mPreparing||mWorking>=0||!sameSession())return;
 for(S32 i=0;i<S32(mRows.size());++i)if(mRows[i].checked&&(mRows[i].state==State::Pending||mRows[i].state==State::Cancelled)){prepare(i,true);return;}
 mPreparing=false;
 S32 ready=0,failed=0;std::int64_t total=0;const F64 now=LLFrameTimer::getElapsedSeconds();
 for(const auto& row:mRows){if(row.state==State::Ready&&row.prepared&&AeloBulkMeshPolicy::fresh(row.prepared->quoted,now)){++ready;AeloBulkMeshPolicy::addPrice(total,row.prepared->price);}if(row.state==State::Failed)++failed;}
 if(mConfirmAfterPrepare){const bool all=mConfirmAfterPrepare==2;mConfirmAfterPrepare=0;refresh();mAutoConfirming=true;confirm(all);mAutoConfirming=false;return;}
 status(std::to_string(ready)+(ready==1?" file":" files")+" ready · L$"+std::to_string(total)+" in total"+
  (failed?" · "+std::to_string(failed)+" need a look (see each card)":"")+". Press Upload all to see the total and confirm.");refresh();
}
void LLPanelAeloBulkMesh::confirm(bool all){
 if(!canDrop())return;
 // A fresh press may refresh quotes once; the automatic return after that may not.
 if(mConfirmAfterPrepare==0&&!mPreparing)mQuoteRefreshUsed=mAutoConfirming;
 mConfirmAll=all;
 const bool skip=getChild<LLCheckBoxCtrl>("skip_errors")->getValue().asBoolean();
 for(auto& row:mRows){
  if(all)row.checked=uploadChoice(row.state);
  if(skip&&(row.state==State::Failed||row.state==State::Uncertain))row.checked=false;
 }
 std::vector<std::string> paths;for(const auto& row:mRows)if(row.checked&&uploadChoice(row.state))paths.push_back(row.file);
 if(paths.empty()){status("There are no prepared files in this selection.");refresh();return;}
 for(auto& row:mRows)if(row.checked&&uploadChoice(row.state))row.fileValid=false;
 mChecking=true;const auto handle=getHandle();checkFiles(paths,[handle](const LLSD& infos){if(auto* self=dynamic_cast<LLPanelAeloBulkMesh*>(handle.get())){for(auto& row:self->mRows)for(const auto& info:llsd::inArray(infos))if(info["file"].asString()==row.file)row.fileValid=!info.has("error")&&S64(info["bytes"].asReal())==row.bytes&&S64(info["modified"].asReal())==row.modified&&info["hash"].asString()==row.checksum;self->confirmChecked();}});refresh();
}
void LLPanelAeloBulkMesh::confirmChecked(){
 if(mSending>=0||mWorking>=0||mConfirming||!sameSession())return;
 const F64 now=LLFrameTimer::getElapsedSeconds();std::int64_t total=0;std::set<LLUUID> approved;
 const bool skip=getChild<LLCheckBoxCtrl>("skip_errors")->getValue().asBoolean();
 // Missing, changed or expired quotes: get fresh ones once, then come back here.
 std::vector<Row*> stale;
 for(auto& row:mRows)if(row.checked&&uploadChoice(row.state)&&
  (row.state!=State::Ready||!row.prepared||!unchanged(row)||!AeloBulkMeshPolicy::fresh(row.prepared->quoted,now))){
  if(row.state==State::Failed&&(skip||mQuoteRefreshUsed)){row.checked=false;continue;}
  stale.push_back(&row);
 }
 if(!stale.empty()&&!mQuoteRefreshUsed){
  mQuoteRefreshUsed=true;
  for(auto* row:stale){row->state=State::Pending;row->prepared.reset();row->message="Getting a fresh quote before upload.";}
  mConfirmAfterPrepare=mConfirmAll?2:1;mPaused=false;mPreparing=true;++mGeneration;
  status("Getting fresh quotes for "+std::to_string(stale.size())+(stale.size()==1?" file":" files")+". The total appears for you to confirm when they are ready.");
  nextPrepare();refresh();return;
 }
 for(const auto& row:mRows)if(row.checked&&uploadChoice(row.state)){
  if(row.state!=State::Ready||!row.prepared||!unchanged(row)||!AeloBulkMeshPolicy::fresh(row.prepared->quoted,now)){status("Some files could not be quoted. Uncheck them or open their card to review, then press Upload again.");return;}
  if(!AeloBulkMeshPolicy::addPrice(total,row.prepared->price)){status("The batch exceeds the L$1,000,000 confirmation limit. Choose fewer files.");return;}approved.insert(row.id);
 }
 if(approved.empty()){status("Select prepared files first.");return;}
 if(!can_afford_transaction(S32(total))){status("Your L$ balance is below the selected total. No upload was sent.");return;}
 mConfirming=true;const U64 generation=mGeneration;const auto handle=getHandle();const auto agent=mAccount,session=mSession,region=mRegion;
 if(gSavedSettings.getBOOL("AurexaShopWebEnabled")){
  AurexaShopUpload::confirmCosts(S32(total),0,std::to_string(approved.size())+" reviewed mesh uploads",[handle,generation,agent,session,region,approved,total](){auto* self=dynamic_cast<LLPanelAeloBulkMesh*>(handle.get());if(!self||generation!=self->mGeneration)return;self->mConfirming=false;if(!self->sameSession()||self->mAccount!=agent||self->mSession!=session||self->mRegion!=region){self->status("The queue or session changed. Confirm the current batch again.");return;}self->mApproved=total;self->mSpent=0;self->mSendIDs=approved;self->mAuthorized=true;self->mPaused=false;self->nextUpload();self->refresh();},[handle,generation](){auto* self=dynamic_cast<LLPanelAeloBulkMesh*>(handle.get());if(self&&self->mGeneration==generation){self->mConfirming=false;self->refresh();}});refresh();return;
 }
 LLSD args;args["COUNT"]=S32(approved.size());args["TOTAL"]=S32(total);args["CURRENT"]=gStatusBar?gStatusBar->getBalance():0;args["AFTER"]=(gStatusBar?gStatusBar->getBalance():0)-S32(total);
 LLNotificationsUtil::add("AeloBulkMeshConfirm",args,LLSD(),[handle,generation,agent,session,region,approved,total](const LLSD& notice,const LLSD& response){
  auto* self=dynamic_cast<LLPanelAeloBulkMesh*>(handle.get());if(!self||generation!=self->mGeneration)return false;self->mConfirming=false;
  if(LLNotificationsUtil::getSelectedOption(notice,response)!=0){self->refreshActions();return false;}
  if(generation!=self->mGeneration||!self->sameSession()||self->mAccount!=agent||self->mSession!=session||self->mRegion!=region){self->status("The queue or session changed. Confirm the current batch again.");return false;}
  self->mApproved=total;self->mSpent=0;self->mSendIDs=approved;self->mAuthorized=true;self->mPaused=false;self->nextUpload();self->refresh();return false;
 });refresh();
}
void LLPanelAeloBulkMesh::nextUpload(){
 if(mChecking||mReading||!mAuthorized||mPaused||mSending>=0||!sameSession())return;
 for(const auto& row:mRows)if(mSendIDs.count(row.id)&&row.state!=State::Done){
  mChecking=true;const auto handle=getHandle();const auto id=row.id;checkFiles({row.file},[handle,id](const LLSD& infos){if(auto* self=dynamic_cast<LLPanelAeloBulkMesh*>(handle.get())){for(auto& value:self->mRows)if(value.id==id)value.fileValid=infos.size()==1&&!infos[0].has("error")&&S64(infos[0]["bytes"].asReal())==value.bytes&&S64(infos[0]["modified"].asReal())==value.modified&&infos[0]["hash"].asString()==value.checksum;self->nextUploadChecked();}});return;
 }
 nextUploadChecked();
}
void LLPanelAeloBulkMesh::nextUploadChecked(){
 if(!mAuthorized||mPaused||mSending>=0||!sameSession())return;
 for(S32 i=0;i<S32(mRows.size());++i){auto& row=mRows[i];if(!mSendIDs.count(row.id)||row.state==State::Done)continue;
  const auto prepared=row.prepared;const bool valid=prepared&&prepared->agent==mAccount&&prepared->session==mSession&&prepared->region==mRegion&&prepared->destination==mDestination;
  if(!AeloBulkMeshPolicy::canSend(row.state,valid,unchanged(row),prepared&&AeloBulkMeshPolicy::fresh(prepared->quoted,LLFrameTimer::getElapsedSeconds()),mAuthorized,mSending>=0)||mSpent+prepared->price>mApproved){mAuthorized=false;mPaused=true;status("The next file changed or its quote expired. Previous uploads stay complete; prepare and confirm the remaining files again.");refresh();return;}
  if(!can_afford_transaction(prepared->price)){mAuthorized=false;mPaused=true;status("The next upload cannot be afforded. The remaining queue is paused.");return;}
  mSending=i;row.state=State::Uploading;row.message="Submitted once. Waiting for the server result.";const auto id=row.id;const U64 generation=mGeneration;const auto handle=getHandle();
  auto observer=std::make_shared<UploadResult>();observer->done=[handle,id,generation](bool success){
   auto* self=dynamic_cast<LLPanelAeloBulkMesh*>(handle.get());if(!self||self->mGeneration!=generation||self->mSending<0||self->mRows[self->mSending].id!=id)return;
   if(success)self->onModelUploadSuccess();else self->onModelUploadFailure();
  };mUploadObserver=observer;
  LLFloaterModelPreview::setUploadAmount(prepared->price);
  gMeshRepo.uploadModel(prepared->models,prepared->sources,prepared->scale,prepared->textures,prepared->skin,prepared->joints,prepared->lockScale,prepared->url,prepared->destination,true,LLHandle<LLWholeModelFeeObserver>(),observer->getWholeModelUploadObserverHandle());
  status("Uploading "+gDirUtilp->getBaseFileName(row.file)+" · L$"+std::to_string(prepared->price)+". Pause takes effect after this response.");refresh();return;
 }
 mAuthorized=false;mPaused=true;status("The confirmed batch has finished. See Results for receipts, failed items and report export.");getChild<LLTabContainer>("queue_pages")->selectTab(1);refresh();
}
void LLPanelAeloBulkMesh::onModelUploadSuccess(){
 if(mSending<0)return;auto& row=mRows[mSending];row.state=State::Done;row.message="Server confirmed upload.";row.paid=row.prepared->price;mSpent+=row.prepared->price;row.prepared.reset();mSending=-1;
 status("Upload confirmed. Completed files will not be submitted again.");refresh();
}
void LLPanelAeloBulkMesh::onModelUploadFailure(){
 if(mSending<0)return;auto& row=mRows[mSending];row.state=State::Uncertain;row.message="Check inventory and SL transaction history before retrying.";row.prepared.reset();mSending=-1;mPaused=true;mAuthorized=false;
 status("Upload did not return success. Its payment outcome may be uncertain. Check inventory and transaction history; this file will not retry automatically.");refresh();
}
void LLPanelAeloBulkMesh::refresh(){
 auto* list=getChild<LLScrollListCtrl>("files");const LLUUID chosen=list->getFirstSelected()?list->getFirstSelected()->getUUID():LLUUID::null;
 const S32 scroll=list->getScrollPos();list->deleteAllItems();
 for(const auto& item:mRows){LLSD row;row["value"]=item.id;
  row["columns"][0]["column"]="include";row["columns"][0]["type"]="checkbox";row["columns"][0]["value"]=item.checked;
  const std::string values[]={gDirUtilp->getBaseFileName(item.file),label(item.state),item.prepared?"L$"+std::to_string(item.prepared->price):item.paid>=0?"L$"+std::to_string(item.paid):"—",item.message};
  for(S32 col=0;col<4;++col){row["columns"][col+1]["column"]=col==0?"file":col==1?"state":col==2?"price":"detail";row["columns"][col+1]["value"]=values[col];}
  list->addElement(row);
 }
 if(chosen.notNull())list->selectByID(chosen);
 list->setScrollPos(scroll);
 LLSD cards=LLSD::emptyArray();F32 stages=0;std::string results;
 S32 uploaded=0, needsReview=0;
 S64 confirmedSpent=0;
 for(const auto& item:mRows){LLSD card;card["id"]=item.id;card["selected"]=item.id==chosen;card["checked"]=item.checked;card["name"]=gDirUtilp->getBaseFileName(item.file);card["state"]=label(item.state);card["fee"]=item.prepared?"L$"+std::to_string(item.prepared->price):item.paid>=0?"Paid L$"+std::to_string(item.paid):"No quote";card["preview"]=item.preview;card["progress"]=AeloBulkMeshQueue::stage(item.state);card["detail"]=item.message;stages+=AeloBulkMeshQueue::stage(item.state);cards.append(card);results+=card["name"].asString()+" — "+card["state"].asString()+" — "+card["fee"].asString()+"\n"+item.message+"\n\n";}
 for(const auto& item:mRows)
 {
  if(item.state==State::Done){++uploaded;confirmedSpent+=llmax(0,item.paid);}
  if(item.state==State::Failed||item.state==State::Uncertain)++needsReview;
 }
 getChild<LLTextBox>("results_summary")->setText(std::to_string(uploaded)+" uploaded · "+
     std::to_string(needsReview)+" need review · L$"+std::to_string(confirmedSpent)+" confirmed spent");
 getChild<LLTextBox>("empty_grid")->setVisible(mRows.empty());
 if(mCards)mCards->rows(cards);getChild<LLProgressBar>("batch_progress")->setValue(mRows.empty()?0.f:stages/F32(mRows.size())*100.f);getChild<LLTextEditor>("results")->setText(results.empty()?"Uploaded items, failures and charges will appear here.":results);
 refreshActions();
}
void LLPanelAeloBulkMesh::refreshActions(){
 const F64 now=LLFrameTimer::getElapsedSeconds();
 S64 total=0; S32 ready=0, waiting=0, done=0;
 S32 allReady=0,allWaiting=0;
 bool prepareAny=false, retryAny=false, failedAny=false, totalValid=true, optionsAny=false, selectReady=false;
 const bool skip=getChild<LLCheckBoxCtrl>("skip_errors")->getValue().asBoolean();
 for(const auto& row:mRows){
  const bool quoted=row.state==State::Ready&&row.prepared&&unchanged(row)&&AeloBulkMeshPolicy::fresh(row.prepared->quoted,now);
  selectReady|=quoted;
  failedAny|=row.state==State::Failed;
  if(row.state==State::Done)++done;
  const bool candidate=uploadChoice(row.state)&&(!skip||(row.state!=State::Failed&&row.state!=State::Uncertain));
  if(candidate){if(quoted)++allReady;else ++allWaiting;}
  if(!row.checked)continue;
  retryAny|=AeloBulkMeshPolicy::retryable(row.state);
  prepareAny|=needsQuote(row.state)||(row.state==State::Ready&&!quoted);
  optionsAny|=row.state!=State::Done&&row.state!=State::Uncertain;
  if(!candidate)continue;
  if(quoted){
   std::int64_t next=total;
   totalValid&=AeloBulkMeshPolicy::addPrice(next,row.prepared->price);
   total=next; ++ready;
  }else ++waiting;
 }
 const S32 balance=gStatusBar?gStatusBar->getBalance():0;
 const std::string fee=!totalValid ? "Above batch fee limit" : "Quote L$"+std::to_string(total)+" · after L$"+std::to_string(S64(balance)-total);
 getChild<LLTextBox>("summary")->setText(std::to_string(ready)+" ready · "+std::to_string(waiting)+" need review · "+
     std::to_string(done)+" uploaded\n"+fee+" · balance L$"+std::to_string(balance));
 const bool editing=canDrop();
 const S32 index=selected();
 const State chosen=index>=0?mRows[index].state:State::Done;
 const auto enable=[this](const char* name,bool value){getChild<LLButton>(name)->setEnabled(value);};
 enable("add",editing);enable("remove",editing&&index>=0);enable("apply_common",editing&&optionsAny);
 enable("review",editing&&index>=0&&chosen!=State::Done&&chosen!=State::Uncertain);
 enable("use_folder",editing);enable("prepare",editing&&prepareAny);enable("retry",editing&&retryAny);
 enable("checked_retry",editing&&chosen==State::Uncertain);enable("select_ready",editing&&selectReady);
 enable("upload",editing&&(ready+waiting)>0&&totalValid);
 enable("upload_all",editing&&(allReady+allWaiting)>0);
 getChild<LLCheckBoxCtrl>("skip_errors")->setEnabled(editing);
 enable("retry_failed",editing&&failedAny);
 enable("new_batch",editing&&!mRows.empty());
 enable("pause",mPreparing||mWorking>=0||mAuthorized||mSending>=0);
 enable("resume",!mReading&&!mChecking&&mPaused&&mSending<0&&sameSession()&&
     (mAuthorized||std::any_of(mRows.begin(),mRows.end(),[](const Row& row){return row.checked&&needsQuote(row.state);})));
 enable("cancel",mReading||mChecking||mSending>=0||mWorking>=0||mPreparing||mAuthorized);
 getChild<LLScrollListCtrl>("files")->setEnabled(editing);
 for(const char* id:{"textures","skin","joints","lock_scale","scale","name_pattern"})getChild<LLUICtrl>(id)->setEnabled(editing);
}
bool LLPanelAeloBulkMesh::postBuild(){
 auto* host=getChild<LLPanel>("cards_host");mCards=new LLAeloMeshCards();mCards->setRect(host->getLocalRect());host->addChild(mCards);
 auto* packaging=getChild<LLButton>("packaging");packaging->setVisible(gSavedSettings.getBOOL("AeloPackagingAssistant"));
 packaging->setClickedCallback([](LLUICtrl*,const LLSD&){LLFloaterReg::showInstance("aurexa_creator", LLSD("packaging"));});
 getChild<LLButton>("buy_linden")->setClickedCallback([](LLUICtrl*,const LLSD&){LLFloaterBuyCurrency::buyCurrency();});
 getChild<LLButton>("export_report")->setClickedCallback([this](LLUICtrl*,const LLSD&){exportReport();});
 getChild<LLButton>("new_batch")->setClickedCallback([this](LLUICtrl*,const LLSD&)
 {
  if(!canDrop())return;
  const auto handle=getHandle();
  const auto ticket=mGeneration;
  LLSD args;args["MESSAGE"]="Clear this local queue and start a new batch? Uploaded items and charges stay in your account.";
  LLNotificationsUtil::add("GenericAlertYesCancel",args,LLSD(),[handle,ticket](const LLSD& notice,const LLSD& response)
  {
   auto* self=dynamic_cast<LLPanelAeloBulkMesh*>(handle.get());
   if(!self||ticket!=self->mGeneration||!self->canDrop()||LLNotificationsUtil::getSelectedOption(notice,response)!=0)return false;
   ++self->mGeneration;
   self->mRows.clear();
   self->mSendIDs.clear();
   self->mApproved=self->mSpent=0;
   self->getChild<LLTabContainer>("queue_pages")->selectTab(0);
   self->status("Add files to begin the new batch.");
   self->refresh();
   return false;
  });
 });
 getChild<LLButton>("retry_failed")->setClickedCallback([this](LLUICtrl*,const LLSD&){if(!canDrop())return;for(auto& row:mRows){row.checked=row.state==State::Failed;if(row.checked){row.state=State::Pending;row.prepared.reset();}}++mGeneration;mPreparing=true;getChild<LLTabContainer>("queue_pages")->selectTab(0);nextPrepare();refresh();});
 getChild<LLScrollListCtrl>("files")->setCommitOnSelectionChange(true);
 getChild<LLButton>("add")->setClickedCallback([this](LLUICtrl*,const LLSD&){addFiles();});
 const auto changeView=[this](bool grid)
 {
  getChild<LLPanel>("cards_host")->setVisible(grid);
  getChild<LLScrollListCtrl>("files")->setVisible(!grid);
  getChild<LLButton>("grid_view")->setToggleState(grid);
  getChild<LLButton>("list_view")->setToggleState(!grid);
 };
 getChild<LLButton>("grid_view")->setClickedCallback([changeView](LLUICtrl*,const LLSD&){changeView(true);});
 getChild<LLButton>("list_view")->setClickedCallback([changeView](LLUICtrl*,const LLSD&){changeView(false);});
 changeView(true);
 mCards->setPick([this](const LLUUID& id,bool check,bool open)
 {
  if(!canDrop())return;
  const auto found=std::find_if(mRows.begin(),mRows.end(),[&](const Row& row){return row.id==id;});
  if(found==mRows.end())return;
  auto* list=getChild<LLScrollListCtrl>("files");
  list->selectByID(id);
  if(check)
  {
   found->checked=!found->checked;
   ++mGeneration;
  }
  refresh();
  if(open)prepare(selected(),false);
 });
 getChild<LLScrollListCtrl>("files")->setCommitCallback([this](LLUICtrl*,const LLSD&){
  if(mAuthorized||mConfirming)return;bool changed=false;for(auto* item:getChild<LLScrollListCtrl>("files")->getAllData())for(auto& row:mRows)if(row.id==item->getUUID()){const bool checked=item->getColumn(0)->getValue().asBoolean();changed|=checked!=row.checked;row.checked=checked;}if(changed)++mGeneration;refreshActions();
 });
 getChild<LLButton>("select_ready")->setClickedCallback([this](LLUICtrl*,const LLSD&){
  if(!canDrop())return;
  const F64 now=LLFrameTimer::getElapsedSeconds();
  for(auto& row:mRows)row.checked=row.state==State::Ready&&row.prepared&&unchanged(row)&&
      AeloBulkMeshPolicy::fresh(row.prepared->quoted,now);
  ++mGeneration;status("Current quotes selected. Use Upload selected to review the total.");refresh();
 });
 getChild<LLButton>("remove")->setClickedCallback([this](LLUICtrl*,const LLSD&){const S32 index=selected();if(index<0)return;mRows.erase(mRows.begin()+index);++mGeneration;refresh();});
 getChild<LLButton>("apply_common")->setClickedCallback([this](LLUICtrl*,const LLSD&){for(auto& row:mRows)if(row.checked&&row.state!=State::Done&&row.state!=State::Uncertain){row.options=commonOptions();row.prepared.reset();row.state=State::Pending;row.message="Common settings changed; prepare again.";}++mGeneration;refresh();});
 getChild<LLButton>("use_folder")->setClickedCallback([this](LLUICtrl*,const LLSD&){
  auto* panel=LLInventoryPanel::getActiveInventoryPanel(false);if(!panel){status("Select a destination folder in Inventory, then press Use selected inventory folder.");return;}
  const auto selected=panel->getSelectedItems();if(selected.size()!=1){status("Select exactly one inventory folder.");return;}
  auto* model=dynamic_cast<LLFolderViewModelItemInventory*>((*selected.begin())->getViewModelItem());auto* category=model?gInventory.getCategory(model->getUUID()):nullptr;
  const LLUUID trash=gInventory.findCategoryUUIDForType(LLFolderType::FT_TRASH);
  if(!category||category->getOwnerID()!=gAgent.getID()||category->getUUID()==trash||gInventory.isObjectDescendentOf(category->getUUID(),trash)){status("Choose an owned folder outside Trash.");return;}
  mDestination=category->getUUID();getChild<LLTextBox>("destination")->setText("Destination: "+category->getName());for(auto& row:mRows)if(row.state!=State::Done&&row.state!=State::Uncertain){row.options["destination"]=mDestination;row.prepared.reset();row.state=State::Pending;}++mGeneration;refresh();
 });
 getChild<LLButton>("review")->setClickedCallback([this](LLUICtrl*,const LLSD&){prepare(selected(),false);});
 getChild<LLButton>("prepare")->setClickedCallback([this](LLUICtrl*,const LLSD&){mPreparing=true;for(auto& row:mRows)if(row.checked&&row.state==State::Ready&&row.prepared&&(!unchanged(row)||!AeloBulkMeshPolicy::fresh(row.prepared->quoted,LLFrameTimer::getElapsedSeconds()))){row.state=State::Pending;row.prepared.reset();}nextPrepare();refresh();});
 getChild<LLButton>("retry")->setClickedCallback([this](LLUICtrl*,const LLSD&){for(auto& row:mRows)if(row.checked&&AeloBulkMeshPolicy::retryable(row.state)){row.state=State::Pending;row.prepared.reset();}mPreparing=true;nextPrepare();refresh();});
 getChild<LLButton>("checked_retry")->setClickedCallback([this](LLUICtrl*,const LLSD&){
  const S32 index=selected();if(index<0||mRows[index].state!=State::Uncertain){status("Select an uncertain upload first. Check inventory and transaction history before preparing a new attempt.");return;}
  const auto id=mRows[index].id;const auto handle=getHandle();const U64 generation=mGeneration;LLSD args;args["MESSAGE"]="Only retry if you verified this file was NOT delivered and NOT charged. Otherwise close this notice and resolve the original upload. Prepare a new attempt?";
  LLNotificationsUtil::add("GenericAlertYesCancel",args,LLSD(),[handle,id,generation](const LLSD& notice,const LLSD& response){auto* self=dynamic_cast<LLPanelAeloBulkMesh*>(handle.get());if(!self||self->mGeneration!=generation||LLNotificationsUtil::getSelectedOption(notice,response)!=0)return false;for(auto& row:self->mRows)if(row.id==id&&row.state==State::Uncertain){row.state=State::Pending;row.message="User checked the previous outcome; new fee review required.";}self->refresh();return false;});
 });
 getChild<LLCheckBoxCtrl>("skip_errors")->setCommitCallback([this](LLUICtrl*,const LLSD&){refreshActions();});
 getChild<LLButton>("upload")->setClickedCallback([this](LLUICtrl*,const LLSD&){confirm(false);});
 getChild<LLButton>("upload_all")->setClickedCallback([this](LLUICtrl*,const LLSD&){confirm(true);});
 getChild<LLButton>("open_inventory")->setClickedCallback([](LLUICtrl*,const LLSD&){LLFloaterReg::showInstance("aurexa_inventory");});
 getChild<LLButton>("pause")->setClickedCallback([this](LLUICtrl*,const LLSD&){mPaused=true;mConfirmAfterPrepare=0;clearReview();++mFileTicket;mChecking=false;for(auto& row:mRows)if(row.state==State::Preparing){row.state=State::Pending;row.message="Preparation paused. Resume continues validation.";}status(mSending>=0?"Pausing after the current server response.":"Queue paused. Completed uploads are retained.");refresh();});
 getChild<LLButton>("resume")->setClickedCallback([this](LLUICtrl*,const LLSD&){mPaused=false;if(mAuthorized)nextUpload();else{mPreparing=true;nextPrepare();}refresh();});
 getChild<LLButton>("cancel")->setClickedCallback([this](LLUICtrl*,const LLSD&){mAuthorized=false;mPaused=true;mConfirmAfterPrepare=0;clearReview();++mFileTicket;mChecking=mReading=false;if(mSending<0)++mGeneration;for(auto& row:mRows)if(row.state==State::Pending||row.state==State::Ready||row.state==State::Preparing){row.state=State::Cancelled;row.prepared.reset();}status(mSending>=0?"Remaining files cancelled. The submitted upload still needs its server response.":"Remaining queue cancelled. Uploaded inventory is unchanged.");refresh();});
 reshape(getRect().getWidth(),getRect().getHeight());return true;
}
void LLPanelAeloBulkMesh::onOpen(const LLSD& key){
 LLPanel::onOpen(key);
 if(gAgent.getID()!=mAccount||gAgent.getSessionID()!=mSession){
  ++mGeneration;clearReview();mUploadObserver.reset();mRows.clear();mSending=mWorking=-1;mAuthorized=mPreparing=mConfirming=false;mPaused=true;
  mReading=mChecking=false;++mFileTicket;mAccount=gAgent.getID();mSession=gAgent.getSessionID();mRegion=gAgent.getRegion()?gAgent.getRegion()->getRegionID():LLUUID::null;mDestination=gInventory.findCategoryUUIDForType(LLFolderType::FT_OBJECT);
  getChild<LLTextBox>("destination")->setText(std::string("Destination: Objects"));status("Add or drop mesh files. Each one is checked and quoted straight away; Upload shows the total before sending anything.");
 }else syncRegion();
 refresh();
}
void LLPanelAeloBulkMesh::suspend(){
 mPaused=true;
 if(mWorking>=0){
  auto& row=mRows[mWorking];
  ++mFileTicket;mChecking=false;
  clearReview();
  ++mFileTicket;mChecking=false;
  row.state=State::Pending;row.prepared.reset();row.message="Preparation paused. Reopen the queue and choose Prepare / quote.";
 }else mPreparing=false;
}
LLPanelAeloBulkMesh::~LLPanelAeloBulkMesh(){clearReview();mUploadObserver.reset();}
void LLPanelAeloBulkMesh::tick(){
 syncRegion();
 if(mWorking>=0){if(auto* preview=LLFloaterReg::findTypedInstance<LLFloaterModelPreview>("upload_model"))preview->tickBatchReview();
  if(mWorking>=0&&mPreparing&&LLFrameTimer::getElapsedSeconds()-mStarted>90.){const S32 stopped=mWorking;clearReview();++mFileTicket;mChecking=false;if(stopped<S32(mRows.size())){mRows[stopped].state=State::Failed;mRows[stopped].message="Preparation timed out. Review the model and retry.";}status("Native preparation timed out. Review the file's LODs, physics, upload permissions and errors, then retry preflight.");refresh();}
 }
 if(mPreparing&&mWorking<0)nextPrepare();if(mAuthorized&&!mPaused&&mSending<0)nextUpload();
 if(LLFrameTimer::getElapsedSeconds()>=mNextRefresh){mNextRefresh=LLFrameTimer::getElapsedSeconds()+1.;if(isInVisibleChain())refreshActions();}
}
void LLPanelAeloBulkMesh::syncRegion(){
 if(sameSession()||mAccount.isNull())return;
 const bool sameAccount=gAgent.getID()==mAccount&&gAgent.getSessionID()==mSession;
 const LLUUID region=sameAccount&&gAgent.getRegion()?gAgent.getRegion()->getRegionID():LLUUID::null;
 if(mRegion==region)return;
 ++mGeneration;++mFileTicket;
 mPaused=true;mAuthorized=mConfirming=false;mSendIDs.clear();
 clearReview();mReading=mChecking=false;
 if(mSending>=0){
  auto& row=mRows[mSending];row.state=State::Uncertain;row.prepared.reset();
  row.message="Region or session changed while submitting. Check inventory and transaction history before retrying.";
 }
 mSending=-1;mUploadObserver.reset();mRegion=region;
 for(auto& row:mRows)if(row.state==State::Ready||row.state==State::Preparing){
  row.state=State::Pending;row.prepared.reset();row.message="Previous quote expired when the region changed.";
 }
 if(!sameAccount){
  mRows.clear();
  getChild<LLTextBox>("destination")->setText(std::string("Destination: Objects"));
 }
 status(sameAccount ? "Region changed. Files are still in the queue. Prepare again for new quotes."
                    : "Session ended. The previous account’s queue was cleared.");
 refresh();
}
void LLPanelAeloBulkMesh::draw(){LLPanel::draw();}

void AeloBulkMesh::open(){LLFloaterReg::showInstance("aurexa_creator",LLSD("mesh"));}
void AeloBulkMesh::mount(LLPanel* host){
 if(!host)return;auto* panel=dynamic_cast<LLPanelAeloBulkMesh*>(queueView.get());
 if(!panel){panel=new LLPanelAeloBulkMesh(LLPanel::Params());if(!panel->buildFromFile("panel_aelo_creator_mesh.xml")){delete panel;return;}host->addChild(panel);queueView=panel->getHandle();}
 panel->setShape(host->getLocalRect());panel->setFollowsAll();panel->setVisible(true);panel->onOpen(LLSD());
}
void AeloBulkMesh::tick(){if(auto* panel=dynamic_cast<LLPanelAeloBulkMesh*>(queueView.get()))panel->tick();}
bool AeloBulkMesh::drop(S32 rawX,S32 rawY,const std::string& payload,bool commit){
 auto* panel=dynamic_cast<LLPanelAeloBulkMesh*>(queueView.get());if(!panel||!panel->isInVisibleChain()||!panel->canDrop()||payload.size()>65536)return false;
 S32 x=0,y=0;panel->screenPointToLocal(ll_round(rawX/LLUI::getScaleFactor().mV[0]),ll_round(rawY/LLUI::getScaleFactor().mV[1]),&x,&y);if(!panel->getLocalRect().pointInRect(x,y))return false;
 if(commit){std::vector<std::string> files;std::istringstream stream(payload.substr(std::string("aelo-files-v1\n").size()));std::string file;while(std::getline(stream,file)&&files.size()<200)if(!file.empty()&&file.find('\0')==std::string::npos)files.push_back(file);panel->addPaths(files);}return true;
}

void LLPanelAeloBulkMesh::reshape(S32 width,S32 height,bool fromParent){
 LLPanel::reshape(width,height,fromParent);if(!findChild<LLView>("queue_pages"))return;
 const auto place=[&](const char* name,S32 x,S32 top,S32 w,S32 h){getChild<LLView>(name)->setShape(LLRect(x,height-top,x+w,height-top-h));};
 place("heading",16,8,width-183,30);place("packaging",width-154,8,138,30);
 place("intro",16,41,width-32,24);place("batch_progress",16,72,width-32,8);
 place("queue_pages",8,89,width-16,llmax(125,height-222));
 place("summary",16,height-124,width-150,39);place("buy_linden",width-128,height-123,112,28);
 const char* buttons[]={"prepare","pause","resume","cancel","upload","upload_all"};
 const S32 buttonWidth=llmax(60,(width-72)/6);
 for(int i=0;i<6;++i)place(buttons[i],16+i*(buttonWidth+8),height-80,buttonWidth,30);
 place("status",16,height-40,width-32,34);
}
void LLPanelAeloBulkMesh::exportReport(){
 LLSD report;report["version"]=1;report["currency"]="L$";report["avatar"]=mAccount;report["rows"]=LLSD::emptyArray();
 for(const auto& row:mRows){LLSD entry;entry["file"]=gDirUtilp->getBaseFileName(row.file);entry["state"]=label(row.state);entry["message"]=row.message;entry["paid"]=row.paid;entry["quoted"]=row.prepared?row.prepared->price:-1;report["rows"].append(entry);}
 const auto handle=getHandle();LLFilePickerReplyThread::startPicker([handle,report](const std::vector<std::string>& files,LLFilePicker::ELoadFilter,LLFilePicker::ESaveFilter){
  if(files.empty())return;auto main=LL::WorkQueue::getInstance("mainloop"),worker=LL::WorkQueue::getInstance("General");if(!main||!worker)return;
  const auto file=files.front();main->postTo(worker,[file,report](){return AeloBulkMeshQueue::report(file,report);},[handle](bool ok){if(auto* self=dynamic_cast<LLPanelAeloBulkMesh*>(handle.get()))self->status(ok?"Report exported. It contains no local folder paths or credentials.":"The report could not be written. Choose a writable location.");});
 },LLFilePicker::FFSAVE_ALL,"aelo-mesh-results.json");
}
