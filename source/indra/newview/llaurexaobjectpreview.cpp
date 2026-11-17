/** Actual loaded-object geometry preview. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaurexaobjectpreview.h"
#include "lldynamictexture.h"
#include "llviewercontrol.h"
#include "llviewercamera.h"
#include "llviewershadermgr.h"
#include "llviewertexturelist.h"
#include "llvoavatarself.h"
#include "llvovolume.h"
#include "llvolume.h"
#include "llgltfmaterial.h"
#include "llvertexbuffer.h"
#include "llfocusmgr.h"
#include "llrender.h"
#include "llrender2dutils.h"
#include "llui.h"
#include "pipeline.h"
#include <cmath>
#include <vector>
#include <limits>

static LLDefaultChildRegistry::Register<LLAurexaObjectPreview> preview_registry("aurexa_object_preview");
namespace {
constexpr size_t MAX_VERTICES=500000, MAX_FACES=512, MAX_PARTS=256;
struct Face {
    LLPointer<LLVertexBuffer> buffer;
    LLPointer<LLViewerTexture> texture;
    LLColor4 color;
    bool blend=false, double_sided=false;
};
}
class LLAurexaPreviewTexture final : public LLViewerDynamicTexture
{
public:
    explicit LLAurexaPreviewTexture(LLView* owner):LLViewerDynamicTexture(512,512,4,ORDER_MIDDLE,true),mOwner(owner->getHandle()) {}
    bool needsRender() override {
        auto* owner=mOwner.get();
        return owner && owner->isInVisibleChain() && !faces.empty() &&
            (dirty || (mWarmup.getElapsedTimeF32()<8.f && mFrame.getElapsedTimeF32()>.1f));
    }
    void reset() { yaw=.65f;pitch=.12f;zoom=1.f;dirty=true;mWarmup.reset(); }
    void rotate(F32 x,F32 y) {yaw+=x;pitch=llclamp(pitch+y,-1.35f,1.35f);dirty=true;}
    void magnify(S32 clicks) {zoom=llclamp(zoom*std::pow(1.12f,F32(clicks)),.35f,3.f);dirty=true;}
    bool render() override {
        dirty=false;mFrame.reset();
        LLGLSUIDefault state;
        LLGLDepthTest depth(GL_TRUE);
        LLGLDisable initial_blend(GL_BLEND);
        gGL.matrixMode(LLRender::MM_PROJECTION);gGL.pushMatrix();gGL.loadIdentity();
        gGL.ortho(0,512,0,512,-1,1);
        gGL.matrixMode(LLRender::MM_MODELVIEW);gGL.pushMatrix();gGL.loadIdentity();
        gUIProgram.bind();gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        gGL.color4f(.055f,.065f,.085f,1.f);gl_rect_2d_simple(512,512);
        gGL.popMatrix();gGL.matrixMode(LLRender::MM_PROJECTION);gGL.popMatrix();gGL.matrixMode(LLRender::MM_MODELVIEW);
        glClear(GL_DEPTH_BUFFER_BIT);
        auto* camera=LLViewerCamera::getInstance();
        const LLQuaternion rot=LLQuaternion(pitch,LLVector3::y_axis)*LLQuaternion(yaw,LLVector3::z_axis);
        camera->setOriginAndLookAt(LLVector3(2.7f*zoom,0,0)*rot,LLVector3::z_axis,LLVector3::zero);
        camera->setAspect(1.f);camera->setView(camera->getDefaultFOV());camera->setNear(.01f);
        camera->setPerspective(false,mOrigin.mX,mOrigin.mY,512,512,false);
        gObjectPreviewProgram.bind();gPipeline.enableLightsPreview();
        gGL.pushMatrix();
        gGL.scalef(1.f/radius,1.f/radius,1.f/radius);gGL.translatef(-center.mV[0],-center.mV[1],-center.mV[2]);
        gGL.matrixMode(LLRender::MM_TEXTURE);gGL.pushMatrix();gGL.loadIdentity();gGL.matrixMode(LLRender::MM_MODELVIEW);
        // Opaque faces first; translucent faces retain their native alpha.
        for (bool transparent:{false,true}) for (auto& face:faces) {
            if((face.blend || (face.texture.notNull() && face.texture->getComponents()==4))!=transparent)continue;
            LLGLState blend(GL_BLEND,transparent);
            LLGLState cull(GL_CULL_FACE,!face.double_sided);
            LLGLDepthTest face_depth(GL_TRUE,transparent?GL_FALSE:GL_TRUE);
            gGL.blendFunc(LLRender::BF_SOURCE_ALPHA,LLRender::BF_ONE_MINUS_SOURCE_ALPHA);
            gGL.getTexUnit(0)->bind(face.texture.notNull()?face.texture.get():LLViewerFetchedTexture::sWhiteImagep.get());
            if(face.texture.notNull())face.texture->addTextureStats(512.f*512.f);
            gGL.diffuseColor4fv(face.color.mV);
            face.buffer->setBuffer();face.buffer->drawRange(LLRender::TRIANGLES,0,face.buffer->getNumVerts()-1,face.buffer->getNumIndices(),0);
        }
        gGL.matrixMode(LLRender::MM_TEXTURE);gGL.popMatrix();gGL.matrixMode(LLRender::MM_MODELVIEW);gGL.popMatrix();
        LLVertexBuffer::unbind();gObjectPreviewProgram.unbind();
        return true;
    }
    std::vector<Face> faces;
    LLVector3 center;
    F32 radius=1.f,yaw=.65f,pitch=.12f,zoom=1.f;
    bool dirty=true;
private:
    LLHandle<LLView> mOwner;
    LLFrameTimer mWarmup,mFrame;
};
LLAurexaObjectPreview::LLAurexaObjectPreview(const Params& p):LLPanel(p) {}
LLAurexaObjectPreview::~LLAurexaObjectPreview() {if(hasMouseCapture())gFocusMgr.setMouseCapture(nullptr);}
void LLAurexaObjectPreview::setItem(const LLUUID& id) {
    if(mItem==id)return;
    mItem=id;mPreview=nullptr;mStatus.clear();mRetry.reset();
    if(id.notNull())loadObject();
}
void LLAurexaObjectPreview::resetView() {mPreview=nullptr;if(mItem.notNull())loadObject();}
std::string LLAurexaObjectPreview::status() const {return mStatus;}
void LLAurexaObjectPreview::loadObject() {
    mRetry.reset();
    auto* root=isAgentAvatarValid()?gAgentAvatarp->getWornAttachment(mItem):nullptr;
    if(!root || root->isDead()) {mStatus="3D unavailable until this object is worn. Nothing is worn automatically.";return;}
    std::vector<LLVOVolume*> parts;
    std::vector<LLViewerObject*> pending{root};size_t vertices=0,faces=0;
    while(!pending.empty()) {
        auto* obj=pending.back();pending.pop_back();
        if(obj->isDead())continue;
        auto* volume=dynamic_cast<LLVOVolume*>(obj);
        if(volume && volume->getVolume()) {
            if(volume->isMesh() && !volume->getVolume()->isMeshAssetLoaded()) {mStatus="Waiting for mesh download…";return;}
            if(!volume->mDrawable) {mStatus="Waiting for object rendering…";return;}
            parts.push_back(volume);
            for(S32 i=0;i<volume->getVolume()->getNumVolumeFaces();++i)vertices+=volume->getVolume()->getVolumeFace(i).mNumVertices;
            faces+=volume->getVolume()->getNumVolumeFaces();
        }
        if(parts.size()>MAX_PARTS || vertices>MAX_VERTICES || faces>MAX_FACES) {mStatus="Object exceeds the preview budget. Use the world view for this item.";return;}
        for(const auto& child:obj->getChildren())pending.push_back(child.get());
    }
    if(parts.empty() || !vertices) {mStatus="Waiting for object geometry…";return;}
    LLPointer<LLAurexaPreviewTexture> preview=new LLAurexaPreviewTexture(this);
    const LLVector3 origin=root->getPositionAgent();const LLQuaternion inverse=~root->getRenderRotation();
    LLVector3 low(F32_MAX,F32_MAX,F32_MAX),high(-F32_MAX,-F32_MAX,-F32_MAX);
    for(auto* part:parts) {
        LLVolume* vol=part->getVolume();bool rigged=part->isRiggedMesh();
        if(rigged) {
            part->updateRiggedVolume(true,LLRiggedVolume::UPDATE_ALL_FACES,false);
            if(!part->getRiggedVolume()){mStatus="Waiting for rigged geometry…";return;}
            vol=part->getRiggedVolume();
        }
        const LLVector3 scale=part->getScale(),position=part->getPositionAgent();const LLQuaternion rotation=part->getRenderRotation();
        for(S32 f=0;f<vol->getNumVolumeFaces();++f) {
            if(f>=part->getNumTEs())continue;
            const auto& vf=vol->getVolumeFace(f);const auto* te=part->getTE(f);
            if(!te || !vf.mNumVertices || !vf.mNumIndices || !vf.mPositions || !vf.mIndices)continue;
            Face face;face.color=te->getColor();face.texture=part->getTEImage(f);face.blend=face.color.mV[3]<.999f || (face.texture.notNull() && face.texture->getComponents()==4);
            const auto* material=te->getGLTFRenderMaterial();
            if(material) {
                face.color=material->mBaseColor;face.blend=material->mAlphaMode!=LLGLTFMaterial::ALPHA_MODE_OPAQUE;face.double_sided=material->mDoubleSided;
                const LLUUID id=material->mTextureId[LLGLTFMaterial::GLTF_TEXTURE_INFO_BASE_COLOR];
                face.texture=id.notNull()?LLViewerTextureManager::getFetchedTexture(id):LLViewerFetchedTexture::sWhiteImagep.get();
            }
            face.buffer=new LLVertexBuffer(LLVertexBuffer::MAP_VERTEX|LLVertexBuffer::MAP_NORMAL|LLVertexBuffer::MAP_TEXCOORD0);
            if(!face.buffer->allocateBuffer(vf.mNumVertices,vf.mNumIndices)){mStatus="Not enough graphics memory for this preview.";return;}
            LLStrider<LLVector3> pos,norm;LLStrider<LLVector2> uv;LLStrider<U16> idx;
            face.buffer->getVertexStrider(pos);face.buffer->getNormalStrider(norm);face.buffer->getTexCoord0Strider(uv);face.buffer->getIndexStrider(idx);
            for(S32 v=0;v<vf.mNumVertices;++v) {
                LLVector3 point(vf.mPositions[v].getF32ptr());LLVector3 normal=vf.mNormals?LLVector3(vf.mNormals[v].getF32ptr()):LLVector3::z_axis;
                if(!rigged) {
                    // Flexible volumes have scale baked in, but remain object-local.
                    if(!part->isVolumeGlobal()) {
                        point.scaleVec(scale);
                        for(S32 a=0;a<3;++a)normal.mV[a]/=llmax(.00001f,std::abs(scale.mV[a]));
                    }
                    point=point*rotation+position;normal=normal*rotation;
                }
                point=(point-origin)*inverse;normal=normal*inverse;normal.normalize();
                for(S32 a=0;a<3;++a) {if(!std::isfinite(point.mV[a])) {mStatus="Invalid object geometry.";return;}low.mV[a]=llmin(low.mV[a],point.mV[a]);high.mV[a]=llmax(high.mV[a],point.mV[a]);}
                pos[v]=point;norm[v]=normal;
                LLVector2 tc=vf.mTexCoords?vf.mTexCoords[v]:LLVector2::zero;
                F32 angle=te->getRotation(),sx=te->getScaleS(),sy=te->getScaleT(),ox=te->getOffsetS(),oy=te->getOffsetT();
                if(material) {
                    const auto& t=material->mTextureTransform[LLGLTFMaterial::GLTF_TEXTURE_INFO_BASE_COLOR];
                    const F32 u=tc.mV[0]*t.mScale.mV[0],v=tc.mV[1]*t.mScale.mV[1];
                    tc.setVec(std::cos(t.mRotation)*u-std::sin(t.mRotation)*v+t.mOffset.mV[0],std::sin(t.mRotation)*u+std::cos(t.mRotation)*v+t.mOffset.mV[1]);
                } else {
                    const F32 u=tc.mV[0]-.5f,v=tc.mV[1]-.5f;
                    tc.setVec((std::cos(angle)*u+std::sin(angle)*v)*sx+ox+.5f,(-std::sin(angle)*u+std::cos(angle)*v)*sy+oy+.5f);
                }
                uv[v]=tc;
            }
            for(S32 i=0;i<vf.mNumIndices;++i) {if(vf.mIndices[i]>=vf.mNumVertices){mStatus="Invalid object indices.";return;}idx[i]=vf.mIndices[i];}
            face.buffer->unmapBuffer();preview->faces.push_back(face);
        }
    }
    if(preview->faces.empty()){mStatus="Waiting for object geometry…";return;}
    preview->center=(low+high)*.5f;preview->radius=llmax(.001f,(high-low).length()*.5f);
    preview->reset();mPreview=preview;
    mStatus="Actual mesh • Drag to rotate • Scroll to zoom. Studio lighting; reflections may differ.";
}
void LLAurexaObjectPreview::draw() {
    if(mItem.isNull())return;
    if(mPreview.isNull() && mRetry.getElapsedTimeF32()>2.f)loadObject();
    if(mPreview.notNull()) {
        const S32 side=llmin(getRect().getWidth(),getRect().getHeight());
        gl_draw_scaled_image((getRect().getWidth()-side)/2,(getRect().getHeight()-side)/2,side,side,mPreview,LLColor4::white);
    } else {
        gl_rect_2d(getLocalRect(),LLColor4(.06f,.07f,.09f,.96f));
        LLFontGL::getFontSansSerifSmall()->renderUTF8("3D preview",0,getRect().getWidth()/2,getRect().getHeight()/2,LLColor4(.8f,.84f,.9f,1.f),LLFontGL::HCENTER,LLFontGL::VCENTER,LLFontGL::NORMAL,LLFontGL::NO_SHADOW);
    }
}
bool LLAurexaObjectPreview::handleMouseDown(S32 x,S32 y,MASK) {if(mPreview.isNull())return true;mX=x;mY=y;gFocusMgr.setMouseCapture(this);return true;}
bool LLAurexaObjectPreview::handleMouseUp(S32,S32,MASK) {if(hasMouseCapture())gFocusMgr.setMouseCapture(nullptr);return true;}
bool LLAurexaObjectPreview::handleHover(S32 x,S32 y,MASK) {if(hasMouseCapture() && mPreview.notNull()) {mPreview->rotate((x-mX)*.012f,(y-mY)*.012f);mX=x;mY=y;}return true;}
bool LLAurexaObjectPreview::handleScrollWheel(S32,S32,S32 clicks) {if(mPreview.notNull())mPreview->magnify(clicks);return true;}
bool LLAurexaObjectPreview::handleDoubleClick(S32,S32,MASK) {resetView();return true;}
