// SPDX-License-Identifier: LGPL-2.1-only
#pragma once

#include "llrprigmodel.h"
#include "llrendertarget.h"
#include "llvertexbuffer.h"

namespace RPRigPreview
{
enum class Background { Grid, Solid, Gradient, Transparent };
enum class Lighting { Studio, Daylight, Flat, HighContrast };
enum class View { Front, Back, Left, Right, Top, Bottom, Hands, LeftHand, RightHand };

class Renderer
{
public:
    bool setModel(const ImportedModel& model);
    bool setBody(const ImportedModel& body);
    bool setWorn(const ImportedModel& worn);
    void clearWorn();
    void clearModel();
    void release();
    void invalidate() { mDirty = true; }
    void setView(View view);
    void fitModel();
    void orbit(float x, float y);
    void pan(float x, float y);
    void zoom(int clicks);
    bool draw(int width, int height, const Rig& rig, Motion motion, Hand hand, float phase);

    Background background = Background::Grid;
    Lighting lighting = Lighting::Studio;
    bool skeleton = true;
    bool showModel = true;
    bool showBody = true;

private:
    struct DrawSurface
    {
        LLPointer<LLVertexBuffer> buffer;
        std::vector<SkinJoint> skin;
    };
    bool prepare(const ImportedModel& model, std::vector<DrawSurface>& destination);
    void render(const Rig& rig, Motion motion, Hand hand, float phase,
                const LLColor4& surface, const LLColor4& ink, const LLColor4& accent);

    LLRenderTarget mTarget;
    std::vector<DrawSurface> mSurfaces;
    std::vector<DrawSurface> mBody;
    std::vector<DrawSurface> mWorn;
    std::vector<JointPose> mPose;
    glm::vec3 mPan{0.f}, mModelCenter{0.f};
    float mModelRadius = 0.f;
    bool mFitModel = false;
    float mYaw = 0.f, mPitch = 0.07f, mDistance = 3.4f;
    View mView = View::Front;
    bool mDirty = true;
    int mWidth = 0, mHeight = 0;
    LLColor4 mSurface, mInk, mAccent;
};
}
