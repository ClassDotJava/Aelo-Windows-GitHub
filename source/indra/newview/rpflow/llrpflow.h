/** Opt-in measured scheduling, never a second graphics governor. LGPL-2.1-only */
#pragma once
#include "llrpflowpolicy.h"
#include "lluuid.h"
#include "llkeyboard.h"
#include <string>
class LLViewerFetchedTexture;
class LLVOAvatar;
namespace RPFlow
{
using Task = RPFlowPolicy::Task;
using Priority = RPFlowPolicy::Priority;
bool enabled();
bool observing();
unsigned targetFPS();
bool effectsAllowed();
void update();
void shutdown();
void fail(const std::string &reason);
void registerUI();
void setPreset(unsigned preset);
void updateUI();
bool keyDown(KEY key, MASK mask, bool repeated = false);
std::string status();
std::string details();
bool capturing();
bool admit(Task task, Priority priority = Priority::Ordinary, double estimateMs = .1, U64 bytes = 0);
double allowance(Task task, double nativeSeconds);
void queueDepth(Task task, S32 count);
float texturePriority(LLViewerFetchedTexture &image, float native);
int uploadRank(LLViewerFetchedTexture &image);
Priority demand(LLViewerFetchedTexture &image);
void uploaded(LLViewerFetchedTexture &image);
float impostorFactor(LLVOAvatar &avatar, float native, bool userAllows);
void foregroundComplete();
void recordOwnCost(double seconds);
class OwnedScope
{
  public:
    OwnedScope();
    ~OwnedScope();

  private:
    F64 mStarted = 0.;
};
class Frame
{
  public:
    Frame();
    ~Frame();
    Frame(const Frame &) = delete;
    Frame &operator=(const Frame &) = delete;

  private:
    bool mActive = false;
    F64 mStarted = 0.;
};
class Scope
{
  public:
    explicit Scope(Task task, bool background = true, U64 bytes = 0);
    ~Scope();
    Scope(const Scope &) = delete;
    Scope &operator=(const Scope &) = delete;

  private:
    Task mTask;
    bool mOwner = false, mBackground;
    U64 mBytes;
    F64 mStarted = 0.;
    unsigned mEpoch = 0;
};
const RPFlowPolicy::Ring<1024> *measurements();
void startTrace();
void stopTrace();
bool tracing();
void calibrate();
void resetCalibration();
} // namespace RPFlow
