// SPDX-License-Identifier: LGPL-2.1-only
#pragma once
#include "llrprigbodycomposition.h"
#include "llrprigavatarsnapshot.h"
#include "llagent.h"
#include "llappearancemgr.h"
#include "llframetimer.h"
#include "llpolymesh.h"
#include "llviewercontrol.h"
#include "llvoavatarself.h"
#include "workqueue.h"
#include <map>
#include <set>

// Self-only index substitution. Does not edit a mesh, bake, wearable or appearance message.
namespace RPRigPreview::LocalBodyMask
{
struct Entry { GLuint buffer=0; U32 offset=0,count=0; U64 revision=0; };
struct State
{
    LLUUID session;
    U64 revision=0,ticket=0;
    bool active=false,dirty=true,busy=false,enabled=false;
    Rig standard;
    F64 next=0.,applied=0.;
    BodyPolicy::Mask hidden{};
    std::array<std::vector<U8>,3> regions;
    std::map<const LLPolyMesh*,Entry> indices;
};
inline State state;
inline void invalidate() { state.dirty=true; state.hidden={}; }
inline void releaseIndices()
{
    for(auto& [mesh,entry]:state.indices)if(entry.buffer)glDeleteBuffers(1,&entry.buffer);
    state.indices.clear();
}
inline void update()
{
    const auto now=LLFrameTimer::getElapsedSeconds();
    if(state.session!=gAgent.getSessionID())
    {
        releaseIndices(); ++state.ticket; state.session=gAgent.getSessionID();
        state.hidden={}; state.regions={}; state.dirty=true; state.busy=false; state.next=0.;
    }
    const bool enabled=gSavedSettings.getBOOL("AeloLocalBodyMask");
    if(enabled!=state.enabled) { state.dirty=true; state.enabled=enabled; }
    if(!enabled) { state.hidden={}; return; }
    if(!state.dirty||state.busy||now<state.next||!isAgentAvatarValid()||!gAgentAvatarp->isFullyLoaded())return;
    state.next=now+3.;
    auto outfit=LLAppearanceMgr::instance().getBaseOutfitUUID();
    if(outfit.isNull())outfit=LLAppearanceMgr::instance().getCOF();
    const auto choices=gSavedPerAccountSettings.getLLSD("AeloRigPreviewBodyParts")[outfit.asString()];
    if(!choices.isMap()) { state.hidden={}; return; }
    if(state.standard.joints().empty())
    {
        const auto main=LL::WorkQueue::getInstance("mainloop"), worker=LL::WorkQueue::getInstance("General");
        if(!main||!worker)return;
        const auto session=state.session; state.busy=true;
        if(!main->postTo(worker,[] { Rig rig; rig.loadStandard(); return rig; },[session](Rig rig)
        {
            if(session!=gAgent.getSessionID())return;
            state.standard=std::move(rig); state.busy=false; state.dirty=true; state.next=0.;
        }))state.busy=false;
        return;
    }
    const auto standard=state.standard;
    Rig rig;
    if(!rig.captureSelf(standard,true))return;
    auto body=standardBody(standard,true);
    ImportedModel custom;
    std::set<LLUUID> captured;
    for(const auto* field:{"part_head","part_body","part_hands","part_feet"})
    {
        const auto item=choices[field].asUUID();
        if(item.isNull()||captured.contains(item))continue;
        auto model=captureSelfMesh(rig,item);
        if(!model.error.empty()) { state.hidden={}; return; }
        if(custom.surfaces.size()+model.surfaces.size()>96) { state.hidden={}; return; }
        custom.surfaces.insert(custom.surfaces.end(),std::make_move_iterator(model.surfaces.begin()),std::make_move_iterator(model.surfaces.end()));
        custom.hidden.insert(custom.hidden.end(),std::make_move_iterator(model.hidden.begin()),std::make_move_iterator(model.hidden.end()));
        captured.insert(item);
    }
    const auto main=LL::WorkQueue::getInstance("mainloop"), worker=LL::WorkQueue::getInstance("General");
    if(!main||!worker)return;
    const auto ticket=++state.ticket; const auto session=state.session;
    struct Result { BodyPolicy::Mask hidden{}; std::array<std::vector<U8>,3> regions; };
    state.busy=true; state.dirty=false;
    if(!main->postTo(worker,[body=std::move(body),custom=std::move(custom),standard,rig,choices]
    {
        Result result; BodyPolicy::Mask forced{};
        constexpr std::array<const char*,6> fields{"standard_head","standard_torso","standard_left_hand","standard_right_hand","standard_left_foot","standard_right_foot"};
        for(std::size_t i=0;i<fields.size();++i)forced[i]=choices[fields[i]].asBoolean();
        if(choices["standard_feet"].asBoolean())forced[4]=forced[5]=true;
        if(choices["standard_extremities"].asBoolean())forced[2]=forced[3]=forced[4]=forced[5]=true;
        result.hidden=BodyPolicy::declaredReplacements(coverage(body,standard),coverage(custom,rig),forced);
        for(std::size_t i=0;i<body.surfaces.size()&&i<3;++i)
        {
            const auto& surface=body.surfaces[i]; auto& regions=result.regions[i];
            regions.reserve(surface.vertices.size());
            for(const auto& vertex:surface.vertices)regions.push_back(static_cast<U8>(bodySlot(surface,vertex,standard,i==0?0:1)));
        }
        return result;
    },[ticket,session](Result result)
    {
        if(ticket!=state.ticket||session!=gAgent.getSessionID())return;
        state.busy=false;
        if(state.dirty)return;
        if(!gSavedSettings.getBOOL("AeloLocalBodyMask"))return;
        state.hidden=result.hidden; state.regions=std::move(result.regions);
        ++state.revision; state.applied=LLFrameTimer::getElapsedSeconds();
    })) { state.busy=false; state.dirty=true; }
}
struct Scope
{
    bool old;
    explicit Scope(bool self):old(state.active) { state.active=self; if(self)update(); }
    ~Scope(){state.active=old;}
};
inline bool draw(S32 meshID,LLPolyMesh* mesh,U32 start,U32 end,U32& count)
{
    if(!state.active||!gSavedSettings.getBOOL("AeloLocalBodyMask")||
       std::none_of(state.hidden.begin(),state.hidden.end(),[](bool v){return v;}))return false;
    // Keep the fallback visible briefly while a new coverage result settles.
    if(LLFrameTimer::getElapsedSeconds()-state.applied<.18)return false;
    using namespace LLAvatarAppearanceDefines;
    const int part=meshID==MESH_ID_HEAD?0:meshID==MESH_ID_UPPER_BODY?1:meshID==MESH_ID_LOWER_BODY?2:-1;
    if(part<0||!mesh||!mesh->getReferenceMesh()||mesh->getReferenceMesh()->getNumVertices()!=state.regions[part].size())return false;
    const auto& regions=state.regions[part];
    auto found=state.indices.find(mesh);
    if(found==state.indices.end())
    {
        if(state.indices.size()>=32)releaseIndices();
        found=state.indices.emplace(mesh,Entry{}).first;
    }
    auto& entry=found->second;
    if(entry.revision!=state.revision||entry.offset!=start)
    {
        std::vector<U16> kept; kept.reserve(mesh->getNumFaces()*3);
        for(S32 face=0;face<mesh->getNumFaces();++face)
        {
            unsigned hidden=0;
            for(const auto index:mesh->getFaces()[face])
            {
                if(index<0||static_cast<std::size_t>(index)>=regions.size()||start+index>65535)return false;
                hidden+=state.hidden[regions[index]]?1:0;
            }
            if(hidden<2)for(const auto index:mesh->getFaces()[face])kept.push_back(static_cast<U16>(start+index));
        }
        if(!entry.buffer)glGenBuffers(1,&entry.buffer);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,entry.buffer);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER,kept.size()*sizeof(U16),kept.data(),GL_STATIC_DRAW);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,LLVertexBuffer::sGLRenderIndices);
        entry.count=static_cast<U32>(kept.size());entry.revision=state.revision;entry.offset=start;
    }
    count=entry.count;
    if(count)
    {
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,entry.buffer);
        glDrawRangeElements(GL_TRIANGLES,start,end,count,GL_UNSIGNED_SHORT,nullptr);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,LLVertexBuffer::sGLRenderIndices);
    }
    return true;
}
}
