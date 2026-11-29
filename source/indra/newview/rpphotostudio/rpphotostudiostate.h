/** Photo Studio transition contract. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include <cstdint>

namespace RPPhotoStudio
{
enum class State { Closed, Entering, Live, Capturing, Reviewing, Editing, Exiting };
enum class Event { Open, Ready, Capture, Complete, Fail, Review, Edit, Apply, Back, Exit, Restored };
class StateMachine
{
public:
    State state() const { return mState; }
    std::uint64_t generation() const { return mGeneration; }
    bool current(std::uint64_t ticket) const { return ticket == mGeneration && mState != State::Closed && mState != State::Exiting; }
    bool send(Event event)
    {
        if (event == Event::Exit && mState != State::Closed && mState != State::Exiting)
        { mState = State::Exiting; ++mGeneration; return true; }
        switch (mState)
        {
        case State::Closed: if (event == Event::Open) { ++mGeneration; mState = State::Entering; return true; } break;
        case State::Entering: if (event == Event::Ready) { mState = State::Live; return true; } break;
        case State::Live:
            if (event == Event::Capture) { ++mGeneration; mState = State::Capturing; return true; }
            if (event == Event::Review) { mState = State::Reviewing; return true; } break;
        case State::Capturing:
            if (event == Event::Complete) { mState = State::Reviewing; return true; }
            if (event == Event::Fail) { ++mGeneration; mState = State::Live; return true; } break;
        case State::Reviewing:
            if (event == Event::Edit) { mState = State::Editing; return true; }
            if (event == Event::Back) { mState = State::Live; return true; } break;
        case State::Editing:
            if (event == Event::Apply) { mState = State::Reviewing; return true; }
            if (event == Event::Back) { mState = State::Live; return true; } break;
        case State::Exiting: if (event == Event::Restored) { mState = State::Closed; return true; } break;
        }
        return false;
    }
private:
    State mState = State::Closed;
    std::uint64_t mGeneration = 0;
};
}
