// SPDX-License-Identifier: LGPL-2.1-only
// The Aelo loading ring lets an avatar that has just loaded appear from its
// middle outwards. The places that draw an avatar's shapes say whose they are
// here; llaeloloadingring.cpp then hides the part that is not there yet.
// While no avatar is appearing nothing is called and nothing changes.
#pragma once

class LLVOAvatar;
class LLMatrix4;

namespace AeloLoadingReveal
{
extern int sActive; // avatars appearing now
// The next draw: a rigged shape of this avatar, or a shape drawn with this matrix.
void target(const LLVOAvatar* avatar, const LLMatrix4* matrix);
void begin(const LLVOAvatar* avatar);
void end();

inline void draw(const LLVOAvatar* avatar, const LLMatrix4* matrix) { if (sActive) target(avatar, matrix); }

// Every draw until this ends is the avatar's own: its body, or its flat stand-in.
struct Scope
{
    explicit Scope(const LLVOAvatar* avatar) : mOn(sActive != 0) { if (mOn) begin(avatar); }
    ~Scope() { if (mOn) end(); }
    Scope(const Scope&) = delete;
    Scope& operator=(const Scope&) = delete;
    const bool mOn;
};
}
