/** Photo Studio instant capture and background developing.
 * The shutter reads back the frame the viewer already finished, before the
 * HUD and interface draw, through a pixel buffer and fence, so taking a photo
 * does not re-render the scene or wait on the GPU. Scaling, previews and file
 * encoding then run on a worker thread.
 * SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include "llimage.h"
#include "llpointer.h"
#include "rpphotocapturepolicy.h"
#include "rpphotocard.h"
#include <atomic>
#include <memory>
#include <string>
#include <vector>

namespace RPPhotoCapture
{
enum class Poll { Idle, Waiting, Ready, Failed };

// Main thread. Ask for the next finished world frame, centered to this aspect.
bool arm(U64 ticket, F64 aspect);
bool busy();
// Check ownership before polling or cancelling a shared frame readback.
bool owns(U64 ticket);
// Render hook: after final post-processing, before HUD attachments and UI.
void frame();
// Main thread, non-blocking. Ready hands over a bottom-up RGB image.
Poll poll(U64& ticket, LLPointer<LLImageRaw>& image);
void cancel();
// Releases GPU buffers; safe to call repeatedly and without a GL context.
void release();

struct Job
{
    LLPointer<LLImageRaw> raw;
    S32 width = 0, height = 0;     // final pixel size; smaller sizes are downscaled
    bool save = false;
    bool keepForVault = false;    // finish the still even if the gallery closes
    std::string path;              // full destination when saving
    std::shared_ptr<std::atomic<bool>> cancel;
    RPPhotoCard::Frame frame = RPPhotoCard::None; // around one photo
    RPPhotoCard::Labels labels;
    RPPhotoCard::Style style;                     // the frame's colours
    std::vector<LLPointer<LLImageRaw>> strip;     // four shots for one photo strip
    std::vector<LLPointer<LLImageRaw>> loop;      // or frames of a moving picture
    S32 hundredths = 10;                          // how long each loop frame stays
};

struct Developed
{
    bool ok = false, saved = false;
    LLPointer<LLImageRaw> photo, preview, view, thumb;
    RPPhotoCapturePolicy::Fit previewFit, viewFit, thumbFit;
    std::string path, error;
};

// A smaller copy of a picture, for strips and loops. Quick enough between two frames.
LLPointer<LLImageRaw> shrink(const LLImageRaw* source, S32 widest);

// Worker thread: scale, build bounded preview canvases and optionally save.
Developed develop(const Job& job);

// Main thread helpers for the save location.
std::string defaultFolder();
std::string folder();
std::string reserve(const std::string& folder, const std::string& extension);
void forget(const std::string& path);
bool openFolder(const std::string& path);
// Any thread: this picture as a PNG, whole or not at all. Never replaces a file that is there.
bool write(const LLImageRaw* picture, const std::string& path);
}
