// SPDX-License-Identifier: LGPL-2.1-only
#pragma once

#include "llfloater.h"

#include <chrono>

namespace AeloReplay
{
enum class Stage { World, Attachments, Labels, Viewer };
void beginFrame();
bool recording();
void capture(Stage stage);
void drawIndicator();
bool shortcut(KEY key, MASK mask);

class Floater final : public LLFloater
{
public:
    explicit Floater(const LLSD& key): LLFloater(key) {}
    bool postBuild() override;
    void onClose(bool appQuitting) override;
    void draw() override;

private:
    void arm();
    void review();
    void preview(double seconds);
    void exportClip(bool gif);
    bool mPlaying = false, mPreviewBusy = false;
    unsigned mPreviewTicket = 0;
    double mPlayFrom = 0.0;
    std::chrono::steady_clock::time_point mPlayStarted, mNextPreview;
    std::string mConsentPlace;
};
}
