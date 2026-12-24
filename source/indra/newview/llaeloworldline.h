/** A line through the world that also finds what is not on the screen.
 * SPDX-License-Identifier: LGPL-2.1-only
 *
 * gPipeline.lineSegmentIntersectInWorld is made for clicks: it passes through
 * whatever is not on the screen, so through the wall behind the camera and the
 * ceiling above it. While an Only stands, a line stops at whatever its test
 * says yes to, on the screen or not. Main thread only; a name tag still stops
 * a line, as its avatar. llspatialpartition.cpp asks. */
#pragma once

class LLViewerObject;

namespace AeloWorldLine
{
using Test = bool (*)(LLViewerObject*);
inline Test finds = nullptr;

class Only
{
public:
    explicit Only(Test test) : mBefore(finds) { finds = test; }
    ~Only() { finds = mBefore; }
    Only(const Only&) = delete;
    Only& operator=(const Only&) = delete;

private:
    Test mBefore;
};
}
