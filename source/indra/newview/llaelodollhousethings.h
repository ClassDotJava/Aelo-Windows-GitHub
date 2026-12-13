/** Aelo Dollhouse: furniture markers, the action menu and the queue.
 * SPDX-License-Identifier: LGPL-2.1-only
 *
 * A marker shows only on things you can really use: something to sit on,
 * something that reacts to a touch, an object whose creator listed its actions,
 * or your own Roleplay labels while Roleplay is on. Every action is the normal
 * viewer one, so the region, the object and any restraint still decide.
 * Paying and buying are never an action here: "More" opens the usual menu. */
#pragma once
#include "llaelodollhousethingspolicy.h"
#include "llfloater.h"
#include "lluuid.h"
#include "v3dmath.h"
#include <vector>

class LLViewerObject;

namespace AeloDollhouseThings
{
enum class Do { Walk, Sit, Stand, Use, Creator, Roleplay, More };
enum class Play { Play, Pause, Next };

struct Job
{
    Do what = Do::Walk;
    LLUUID object, assignment;
    S32 index = 0;        // which creator or Roleplay action
    std::string verb, icon;
    LLVector3d target;    // Walk to a spot on the floor
    bool run = false;
    F32 stop = .6f;
};
inline constexpr size_t mostJobs = AeloDollhouseThingsPolicy::Queue<Job>::most;

void begin();
void end();
void update(F32 dt);
void draw(); // the markers, over the world and under the windows

// The mouse in the world. True when a marker or a piece of furniture took it.
bool press(S32 x, S32 y, MASK mask);
void floor(const LLVector3d& at, bool run, F32 stopDistance, bool add);
bool closeMenu();
bool markersShown(); // Dollhouse draws its own markers instead of the Roleplay tags

const std::vector<Job>& jobs();
bool busy();
void order(const Job& job, bool add);
void remove(size_t index);
void stop();
void playPauseNext();
Play playKey();
bool adding();
void setAdding(bool on);
std::string status();

// What the region says about an object, and what a creator's script answers.
void properties(const LLUUID& id, const std::string& name, const std::string& description);
bool heard(const LLUUID& from, const std::string& text);
}

class LLFloaterAeloDollhouseMenu final : public LLFloater
{
public:
    explicit LLFloaterAeloDollhouseMenu(const LLSD& key) : LLFloater(key) {}
    bool postBuild() override;
    void draw() override;
    void showFor(const LLUUID& object, S32 x, S32 y);
private:
    struct Row { AeloDollhouseThings::Job job; std::string gain; };
    void choose(size_t index);
    LLUUID mObject;
    std::string mTitle;
    std::vector<Row> mRows;
};

class LLFloaterAeloDollhouseHelp final : public LLFloater
{
public:
    explicit LLFloaterAeloDollhouseHelp(const LLSD& key) : LLFloater(key) {}
    bool postBuild() override;
    void onOpen(const LLSD& key) override;
    void draw() override;
private:
    bool mCopied = false;
};
