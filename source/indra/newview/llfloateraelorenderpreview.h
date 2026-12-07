// SPDX-License-Identifier: LGPL-2.1-only
#pragma once
#include "llfloater.h"
#include <boost/signals2/connection.hpp>
#include <array>
#include <memory>

namespace AeloRenderer
{
bool available();
bool paused(); // in the build, but switched off for now
bool enabled();
void openSettings();

// The main view: Rust draws the 3D world instead of OpenGL (AeloRustMainView).
// Menus, windows, HUDs and name tags stay on OpenGL, drawn on top.
namespace MainView
{
void update();        // once per frame, before the world is drawn
bool replacesWorld(); // a Rust picture is on show, so OpenGL can skip the world
// A colour photo from the Rust picture: width x height RGB, bottom row first
// (as glReadPixels gives it). crop is the photo's share of the view's height.
// False leaves the photo to OpenGL.
bool snapshot(U32 width, U32 height, F32 crop, U8* rgb);
// A photo with the interface or HUDs: beginPhoto draws the Rust picture of
// the whole view at this size; while it is ready, each part of the photo
// draws its piece of it as the world (drawPhoto, with the photo's zoom and
// part), under OpenGL's HUDs and interface. endPhoto lets it go.
bool beginPhoto(U32 width, U32 height);
bool photoReady();
void drawPhoto(F32 zoom, int subfield);
void endPhoto();
bool active();        // the main view is on (cheap: safe to ask for every object)
void draw();          // the picture over the whole world view, before HUDs and UI
void shutdown();
void loadShader(int level); // the picture with its depth; optional
}
}

class LLFloaterAeloRenderPreview final : public LLFloater
{
public:
    explicit LLFloaterAeloRenderPreview(const LLSD& key);
    ~LLFloaterAeloRenderPreview() override;
    bool postBuild() override;
    void onClose(bool app_quitting) override;
    void draw() override;
private:
    struct State;
    std::unique_ptr<State> mState;
    boost::signals2::scoped_connection mPreferenceConnection;
    bool mEnabled = false;
    void updateAvailability();
    void capture(S32 mode = 0);
    void render();
    std::array<U32, 2> previewSize() const;
    void rememberCapture();
    void refreshWorld();
    void release();
    void status(const std::string& text);
};
