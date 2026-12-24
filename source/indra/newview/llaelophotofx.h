/** Photo mode's live looks, effects, lamps and shadow patterns.
 * Everything here works only while photo mode's camera is open, and costs
 * nothing when no effect is on. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include "rpphotostudio/rpphotocard.h"
#include "rpphotostudio/rpphotolooks.h"
#include "llrect.h"
#include "v3math.h"
#include "v4color.h"
#include <array>
#include <optional>
#include <string>
#include <vector>

class LLRenderTarget;
namespace AeloPhotoFX
{
struct State
{
    AeloPhotoLooks::Look now;                    // what is on the picture
    std::array<bool, AeloPhotoLooks::kEffects> hidden{};
    int chosen = 0;                              // the film strip's look
    std::array<AeloPhotoLooks::Lamp, 3> lamps = AeloPhotoLooks::restingLamps();
    int lamp = 0;                                // the one being edited
    int pattern = 0;
    float patternPower = .85f;
    std::string words;
    int ink = 0;                                 // 0 off, 1 solid, 2 outline
    float wordsSize = .6f, wordsHeight = .62f;
    int frame = 0;                               // RPPhotoCard::Frame
    std::string caption;
    int frameInk = 0, framePaper = 0;            // RPPhotoCard::inks and papers; 0 is the frame's own
    int frameInkRGB = -1, framePaperRGB = -1;    // picked on the colour wheel (0xRRGGBB); these win
    int wordsRGB = -1;                           // the big words' colour; -1 as they come
    std::array<AeloPhotoLooks::Tune, AeloPhotoLooks::kEffects> tune{};   // each effect's own sliders and colour
    float room = .5f;                            // how far around a body still counts as the person
    // Not kept between visits.
    bool trails = false;
    float split = 0.f;                           // before and after; 0 is off
    std::optional<AeloPhotoLooks::Look> peek;    // the one being pointed at
    std::optional<int> only;                     // a strip shot's own effect
};
State& state();

// Photo mode's camera opened or closed.
void begin();
void finish();
bool open();
void save();

// The film strip: the built-in looks, then your own.
std::vector<AeloPhotoLooks::Look> looks();
size_t builtIns();
void choose(int look);
bool keep(const std::string& name);              // the picture's look as your own; false when full
void forget(int look);

void loadShaders(int level);
bool ready();
// After the picture is finished and before it is shown. True when target holds the result.
bool render(LLRenderTarget& source, LLRenderTarget& target);
// A transparent photo: only the parts of a look that fit one.
bool renderCutout(LLRenderTarget& source, LLRenderTarget& target);
// Hair and glass with soft edges count as solid for the effects too.
bool wantsDepth();
// The picture that will be kept, as a shape; photos already have it.
void setFrame(double aspect);

// Real lamps. Region position, colour with its power, and how far each one reaches.
struct LampLight { LLVector3 at; LLVector3 colour; float reach = 4.f, falloff = .8f; };
int lampLights(std::array<LampLight, 3>& out);
bool lampPoint(int lamp, LLVector3& at);         // where its handle belongs
void setLampPoint(int lamp, const LLVector3& at);
void lampsHere();                                // measured from where the camera is now

// Your own files, for three effects: a colour file (LUT) and two pictures.
enum class File { Colour = 0, Behind = 1, OnTop = 2 };
int fileFor(int effect);                         // which file an effect uses, or -1
bool hasFile(int effect);                        // true for effects that need no file
bool chooseFile(int effect);                     // asks for one; false when none was chosen or it could not be read
std::string fileName(int effect);

// Small live pictures for the film strip and the effect tiles.
enum Cell { LookCell = 0, EffectCell = 24, PatternCell = EffectCell + AeloPhotoLooks::kEffects, kCells = PatternCell + 8 };
void drawThumb(int cell, const LLRect& box, float radius, float alpha = 1.f);

// Words drawn once with the viewer's fonts, for frames and for behind you.
enum class Face { Heavy, Hand, Serif, Plain, Mono };
// line: a whole line of the font tall, so the letters keep one size whatever is typed.
RPPhotoCard::Art art(const std::string& text, Face face, int pixels, bool line = false);
void prepareWords();                             // interface drawing only
}

// The best-quality shot: for the moment a photo is taken, everyone and
// everything in view is drawn at full detail with finer shadows. The raised
// values are never saved, so the player's own graphics choices stay as they were.
namespace AeloPhotoBoost
{
bool wanted();
double settle();   // seconds the scene needs to catch up before the shot; 0 when off
void begin();
void end();
void tick();       // every frame while photo mode is open: never left on by accident
}
