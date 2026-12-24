/** Creator Mode over the world: names on the rack, clicks on the clothes and short messages. LGPL-2.1-only. */
#pragma once
#include "llrpcreatorpanel.h"
#include "v3math.h"
#include <array>

class LLRPCreatorStage final : public LLRPCreatorPane
{
public:
    explicit LLRPCreatorStage(LLRPCreatorScreen& screen) : mScreen(screen) {}
    void say(const std::string& text);
    bool handleMouseDown(S32 x, S32 y, MASK mask) override;
    bool handleDoubleClick(S32 x, S32 y, MASK mask) override;
    bool handleDragAndDrop(S32 x, S32 y, MASK mask, bool drop, EDragAndDropType type, void* data,
                           EAcceptance* accept, std::string& tooltip) override;
protected:
    bool solid() const override { return false; }
    void paint() override;
    void press(const std::string& id) override;
private:
    struct Label
    {
        enum class Kind { Colour, Rig, Above, Make } kind;
        S32 rig = 0, colour = 0;
        LLVector3 at, toward; // both ends of a rig's row; for the others the place itself and the body it belongs to
        std::string text;
        LLUUID picture;
        std::string shade; // what its colour is called, for a missing one
        F32 tall = 0.f; // half as high as a rig's row
    };
    void read();
    void labels();
    void hands();
    void message();
    bool project(const LLVector3& agent, LLCoordGL& out) const;
    bool pick(S32 x, S32 y, MASK mask, bool closer);
    LLRPCreatorScreen& mScreen;
    std::vector<Label> mLabels;
    std::map<std::string, std::vector<LLRPCreatorRack::Cell>> mMake; // what each plus makes
    bool mDots = false; // too many colours to write them all out
    bool mFromLeft = true; // the first colour stands on your left
    bool mFar = false; // rigs are named at the other end of their rows, where there is room
    F64 mRead = 0.;
    std::array<S32, 4> mShape{}; // which outfit they were read from, and how large it was
    std::string mText;
    F64 mSaid = 0.;
    // What a texture was last held over, looked up a few times a second.
    F64 mHeldAt = 0.;
    bool mHeld = false;
    S32 mHeldRig = 0, mHeldColour = 0, mHeldPart = 0;
};
