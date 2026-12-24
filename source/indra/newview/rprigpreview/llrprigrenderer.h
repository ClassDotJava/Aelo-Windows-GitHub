// SPDX-License-Identifier: LGPL-2.1-only
#pragma once

#include "llrprigmodel.h"
#include "llrendertarget.h"
#include "llvertexbuffer.h"
#include "llgltexture.h"
#include "llviewertexture.h"
#include "v3math.h"
#include <memory>

namespace RPRigPreview
{
class FrozenRig;
void drawFrozenRig(const FrozenRig& frozen, const LLVector3& origin, F32 opacity);
enum class Background { Grid, Solid, Gradient, Transparent };
enum class Lighting { Studio, Daylight, Flat, HighContrast };
enum class View { Front, Back, Left, Right, Top, Bottom, Hands, LeftHand, RightHand, Feet };

class Renderer
{
public:
    bool setModel(const ImportedModel& model);
    bool setBody(const ImportedModel& body);
    bool setWorn(const ImportedModel& worn);
    void clearWorn();
    // A figure whose system body is hidden altogether (a mesh head and body
    // that show its baked skin) has no body of its own to draw.
    void clearBody() { mBody.clear(); invalidate(); }
    void clearModel();
    void release();
    void invalidate() { mDirty = true; }
    void setView(View view);
    void matchView(const Renderer& reference);
    void fitModel();
    // Head to knees, turned a little toward the light: an account picture.
    void framePortrait();
    void orbit(float x, float y);
    void pan(float x, float y);
    void zoom(int clicks);
    bool draw(int width, int height, const Rig& rig, Motion motion, Hand hand, float phase, bool composite = true, bool physicalPixels = false);
    void turn(float fraction);
    // A camera placed exactly: yaw and pitch in radians (yaw 0 faces the
    // avatar's front), its distance and the point it looks at, in rig space.
    void setCamera(float yaw, float pitch, float distance, const glm::vec3& center);
    // The last drawn picture, read back straight away (waits for the GPU).
    LLPointer<LLImageRaw> pixelsNow();
    bool queuePixels();
    void cancelPixels();
    LLPointer<LLImageRaw> collectPixels(bool& failed);
    bool pixelsPending() const { return mFence != nullptr; }
    // Surfaces whose texture has not arrived yet (checks again and asks for them).
    int texturesPending();
    // True while a picture some face shows is still on its way. Asks for nothing.
    bool picturesArriving() const;

    // Keep immutable buffers and palette values only. The regular Studio
    // can immediately replace its own outfit and release its render target.
    std::shared_ptr<const FrozenRig> freezeSelf(const Rig& rig, const LLVector3& origin, std::string& why);

    Background background = Background::Grid;
    Lighting lighting = Lighting::Studio;
    bool skeleton = true;
    bool showModel = true;
    bool showBody = true;
    bool overlayWorn = false;
    bool useBakedSkin = false;
    bool wireframe = false;
    // The weights view: colour the item by how strongly this joint (a rig
    // index) moves it. -1 shows the item normally.
    int weightJoint = -1;
    // The body joint nearest a point in the viewport (its own coordinates), or -1.
    int pickJoint(int x, int y) const;

private:
    struct DrawSurface
    {
        LLPointer<LLVertexBuffer> buffer;
        std::vector<SkinJoint> skin;
        LLPointer<LLGLTexture> skinImage;
        // Where the picture comes from, so it can be fetched again until it loads.
        LLUUID textureObject;
        S32 textureFace = -1, skinLayer = -1, bakedTexture = -1;
        LLColor4 tint = LLColor4::white;
        // How the face lets what is behind it show, as in-world: not at all,
        // cut away below `cutoff`, or blended by its picture's and its own alpha.
        enum class See : std::uint8_t { Solid, Mask, Blend };
        See see = See::Solid;
        float cutoff = 0.f;
        bool ready = false;
        // Full bright; its picture's alpha is not transparency (a glow mask);
        // its picture never arrives; its picture is moved, turned or repeated.
        bool unlit = false, plainAlpha = false, missing = false, turned = false;
        glm::mat4 textureMatrix{1.f};
        // When its picture was first asked for: one that never comes is not waited on forever.
        F64 askedAt = 0.;
        // Its middle and the palette entry that carries most of it, to draw
        // see-through faces from the farthest to the nearest.
        glm::vec3 center{0.f};
        int centerSlot = -1;
        // Kept for the weights view, which rebuilds its colours per joint.
        std::vector<Vertex> vertices;
        std::vector<std::uint16_t> indices;
        std::vector<std::uint8_t> unweighted;
        LLPointer<LLVertexBuffer> heat;
        int heatJoint = -2;
    };
    bool buildHeat(DrawSurface& surface, int joint);
    LLPointer<LLViewerTexture> mHeatRamp;
    glm::mat4 mViewProjection{1.f};
    int mLogicalWidth = 0, mLogicalHeight = 0;
    std::vector<int> mPickable;
    // Finds the surface's picture and colour; true once it can be drawn.
    bool resolveTexture(DrawSurface& surface);
    F64 mNextTextureCheck = 0.;
    bool prepare(const ImportedModel& model, std::vector<DrawSurface>& destination);
    void render(const Rig& rig, Motion motion, Hand hand, float phase,
                const LLColor4& surface, const LLColor4& ink, const LLColor4& accent);

    // Drawn into mScene at mSample times the size, then averaged down into
    // mTarget: smooth edges on every graphics card, with no jagged outline.
    LLRenderTarget mTarget, mScene;
    int mSample = 1;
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
    GLuint mReadback = 0;
    GLsync mFence = nullptr;
};
}
