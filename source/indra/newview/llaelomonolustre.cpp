/** MONO · a deforming metal dial and its tactile notes.
 * SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaelomonolustre.h"
#include "llaudioengine.h"
#include "llaurexaglass.h"
#include "llaurexasound.h"
#include "llfocusmgr.h"
#include "llframetimer.h"
#include "llimage.h"
#include "llrender2dutils.h"
#include "llviewercontrol.h"
#include "llviewertexture.h"
#include "llviewerwindow.h"
#include "workqueue.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <vector>

namespace AeloMono
{
namespace
{
// A small independent depth buffer keeps the UI's normal blend and depth
// state intact. The four profiles share one closed surface, so even during
// a mode transition the highlights belong to the current three-dimensional form.
constexpr int slices = 180, sides = 40, matSize = 384;
constexpr F32 tau = 6.283185307179586f;

struct Vertex
{
    F32 x, y, z, u, v, shade;
};

struct Section
{
    F32 x, y, corner;
};

F32 soft(F32 t)
{
    t = std::clamp(t, 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}

// Camera-space reflection of the long rectangular lights above and beside
// the dial. Built once and shared by every pose.
struct Studio
{
    std::array<U8, matSize * matSize> lookup;
    std::array<Section, sides> profile;

    Studio()
    {
        for (int i = 0; i < sides; ++i)
        {
            const F32 a = tau * i / sides;
            const F32 x = std::cos(a), y = std::sin(a);
            profile[i] = {x, y, std::pow(x*x*x*x + y*y*y*y, -.25f)};
        }
        for (int j = 0; j < matSize; ++j)
        {
            const F32 b = (j - matSize * .5f) / (matSize * .5f - 2.f);
            for (int i = 0; i < matSize; ++i)
            {
                const F32 a = (i - matSize * .5f) / (matSize * .5f - 2.f);
                const F32 c = std::max(0.f, 1.f - a*a - b*b);
                const F32 h = 2.f * c * std::sqrt(1.f + c);
                const F32 x = a*h, y = b*h, z = 2.f*c*c - 1.f;
                const F32 top = y + x*.22f - z*.25f;
                const F32 left = x + y*.24f + z*.15f;
                const F32 under = y + z*.38f - x*.12f;
                F32 q = 14.f + soft((.4f-y)*.9f)*55.f + soft((-.1f-x)*1.4f)*36.f;
                q += 175.f * soft((-.24f-top)*16.f) * soft((top+1.1f)*1.7f);
                q += 142.f * soft((-.81f-top)*7.f);
                q += 145.f * soft((-.58f-left)*24.f) * soft((left+.86f)*5.f);
                q += 225.f * soft((x+.31f*y-.78f)*21.f);
                q += 120.f * soft((under-.53f)*4.f) * soft((.93f-under)*12.f);
                q += 120.f * soft((under-.68f)*23.f) * soft((.78f-under)*10.f);
                q += 70.f * soft((z-.92f)*12.f) + 124.f * soft((.43f-c)*2.9f);
                lookup[j * matSize + i] = U8(std::min(255.f, q));
            }
        }
    }
};

struct Surface
{
    const int edge;
    std::array<Vertex, slices * sides> mesh;
    std::vector<F32> depth;
    std::vector<U8> solid, across;
    LLPointer<LLImageRaw> pixels;

    explicit Surface(int side) : edge(side), depth(size_t(side) * side), solid(size_t(side) * side), across(size_t(side) * side), pixels(new LLImageRaw(side, side, 4)) {}

    Vertex& at(int i, int j) { return mesh[i * sides + j]; }

    void face(const Studio& studio, const Vertex& a, const Vertex& b, const Vertex& c, U8* out)
    {
        const F32 u = b.x-a.x, v = b.y-a.y, w = c.x-a.x, r = c.y-a.y;
        const F32 det = u*r - v*w;
        if (det <= 1.e-6f) return;
        const int x0 = std::max(0, int(std::ceil(std::min({a.x,b.x,c.x}))));
        const int y0 = std::max(0, int(std::ceil(std::min({a.y,b.y,c.y}))));
        const int x1 = std::min(edge-1, int(std::max({a.x,b.x,c.x})));
        const int y1 = std::min(edge-1, int(std::max({a.y,b.y,c.y})));
        const F32 inv = 1.f / det, du = r * inv, dv = -v * inv;
        for (int y = y0; y <= y1; ++y)
        {
            F32 p = ((x0-a.x)*r - (y-a.y)*w)*inv;
            F32 q = ((y-a.y)*u - (x0-a.x)*v)*inv;
            int offset = (edge-1-y) * edge + x0; // GL rows start at the bottom.
            for (int x = x0; x <= x1; ++x, ++offset, p += du, q += dv)
            {
                const F32 h = 1.f-p-q;
                if (p < -.00001f || q < -.00001f || h < -.00001f) continue;
                const F32 z = h*a.z + p*b.z + q*c.z;
                if (z <= depth[offset]) continue;
                depth[offset] = z;
                const int s = std::clamp(int(h*a.u + p*b.u + q*c.u), 0, matSize-1);
                const int t = std::clamp(int(h*a.v + p*b.v + q*c.v), 0, matSize-1);
                const F32 shade = h*a.shade + p*b.shade + q*c.shade;
                const int l = std::min(255, int(studio.lookup[t * matSize + s] * shade));
                U8* pixel = out + offset*4;
                pixel[0] = U8(l);
                pixel[1] = U8(l + 1 - (l >> 7));
                pixel[2] = U8(std::min(255, l + 5));
                pixel[3] = 255;
            }
        }
    }

    // The rasteriser decides pixel by pixel. Average its outline and let the
    // metal reach one pixel further, so the rim is smooth without a dark line.
    void smoothEdge(U8* out)
    {
        // Counted in two directions, one after the other. Almost every pixel
        // is far from the outline and done after this.
        for (int i = 0; i < edge*edge; ++i) solid[i] = U8(out[i*4+3] & 1);
        for (int i = 1; i < edge*edge-1; ++i) across[i] = U8(solid[i-1] + solid[i] + solid[i+1]);
        for (int y = 1; y < edge-1; ++y)
        {
            for (int x = 1; x < edge-1; ++x)
            {
                const int i = y*edge + x;
                const int count = across[i-edge] + across[i] + across[i+edge];
                if (!count || count == 9) continue;
                U8* pixel = out + i*4;
                if (!solid[i])
                {
                    int r = 0, g = 0, b = 0;
                    for (const int k : {i-edge-1, i-edge, i-edge+1, i-1, i+1, i+edge-1, i+edge, i+edge+1})
                    {
                        if (!solid[k]) continue;
                        r += out[k*4]; g += out[k*4+1]; b += out[k*4+2];
                    }
                    pixel[0] = U8(r / count); pixel[1] = U8(g / count); pixel[2] = U8(b / count);
                }
                pixel[3] = U8(count * 255 / 9);
            }
        }
    }

    bool sculpt(F64 seconds, F32 amount, F32 mode, F32 turn)
    {
        if (pixels->isBufferInvalid()) return false;
        static const Studio studio;
        const F32 t = F32(std::fmod(seconds, 1000. * 3.141592653589793 / .48) * .48);
        const F32 s = amount - .5f;
        const F32 k = std::max(0.f, 1.f-mode);
        const F32 sun = std::max(0.f, 1.f-std::abs(mode-1.f));
        const F32 audio = std::max(0.f, 1.f-std::abs(mode-2.f));
        const F32 sq = std::max(0.f, mode-2.f);
        const F32 tilt = k*(.36f+.14f*std::sin(t*1.07f)+s*.21f) + sun*(.13f+.08f*std::sin(t))
                       + audio*(.52f+.2f*std::sin(t*1.4f)) + sq*(.28f+.14f*std::sin(t*.78f));
        const F32 pan = k*(.21f*std::cos(t*.81f)+s*.16f) + sun*.12f*std::cos(t*.9f)
                      + audio*.19f*std::cos(t) + sq*(.32f*std::cos(t*.83f)+s*.24f);
        const F32 spin = k*(-.7f+.65f*std::sin(t*.69f)+s*.86f) + sun*(.14f*std::sin(t*.65f)+s*.5f)
                       + audio*(-.38f+s*.38f) + sq*(-.13f+.18f*std::sin(t*.8f)+s*.37f);
        const F32 ax = std::cos(tilt), ay = std::sin(tilt), bx = std::cos(pan), by = std::sin(pan);
        const F32 cx = std::cos(spin), cy = std::sin(spin);
        F32 xl = 10.f, xh = -10.f, yl = 10.f, yh = -10.f;
        for (int i = 0; i < slices; ++i)
        {
            const F32 u = tau*i/slices, f = std::cos(u), g = std::sin(u);
            const F32 crest = std::cos(12.f*u-2.1f*t);
            const F32 ray = sun > 0.f ? std::pow(.5f+.5f*crest,1.85f) : 0.f;
            const F32 wave1 = std::sin(3.f*u-2.6f*t), wave2 = std::sin(5.f*u+1.7f*t);
            const F32 rib = .5f+.5f*std::cos(18.f*u-4.f*t+2.f*s);
            const F32 radius = .683f+.056f*std::cos(3.f*u+.4f)+.058f*std::cos(2.f*u+t);
            const F32 r = k*radius+sun*.586f+audio*(.71f+.048f*wave1+.034f*wave2);
            const F32 wave = k*(.288f*std::sin(2.f*u+.35f*t)+.085f*std::sin(3.f*u-t))
                           + sun*.021f*crest+audio*((.16f+.11f*s)*wave1+.065f*wave2)
                           + sq*.093f*std::cos(2.f*u+.73f*t);
            const F32 base = k*(.319f+.05f*std::sin(u+.41f*t)+.05f*std::cos(3.f*u-.73f*t)+.022f*s);
            const F32 speaker = audio*(.216f+.026f*wave1+.022f*wave2+(.065f+.025f*s)*rib);
            const F32 box = sq > 0.f ? sq*std::pow(f*f*f*f*f*f+g*g*g*g*g*g,-1.f/6.f) : 0.f;
            const F32 phase = -3.f*u+1.6f*t+2.f*s, phase2 = 2.f*u+t;
            const F32 c1 = base*.194f*std::cos(phase), s1 = -base*.194f*std::sin(phase);
            const F32 c2 = base*.039f*std::sin(phase2), s2 = base*.039f*std::cos(phase2);
            for (int j = 0; j < sides; ++j)
            {
                const auto [a, b, corner] = studio.profile[j];
                const F32 tube = base + c1*(a*a-b*b) + s1*2.f*a*b + c2*a*(4.f*a*a-3.f)
                               + s2*b*(3.f-4.f*b*b) + speaker + sun*.265f;
                const F32 flare = sun*ray*(.5f+.5f*a)*(.285f+.11f*s);
                const F32 d = r+tube*a+flare+box*(.748f+.244f*corner*a);
                const F32 x = f*d, y = g*d, w = wave + tube*b + .21f*flare*b + sq*.24f*corner*b;
                const F32 yy = y*ax-w*ay, zz = y*ay+w*ax, xx = x*bx-zz*by;
                auto& p = at(i,j);
                p.x = xx*cx-yy*cy;
                p.y = xx*cy+yy*cx;
                p.z = xx*by+zz*bx;
                p.shade = .7f+.3f*std::clamp((d-.27f)*1.54f,0.f,1.f);
                xl = std::min(xl,p.x); xh = std::max(xh,p.x);
                yl = std::min(yl,p.y); yh = std::max(yh,p.y);
            }
        }

        // Central differences wrap around both seams, including the inner lip.
        const F32 toward = std::cos(turn), aside = std::sin(turn);
        for (int i = 0; i < slices; ++i)
        {
            for (int j = 0; j < sides; ++j)
            {
                const auto& a = at((i+1)%slices,j);
                const auto& b = at((i+slices-1)%slices,j);
                const auto& c = at(i,(j+1)%sides);
                const auto& d = at(i,(j+sides-1)%sides);
                const F32 x = a.x-b.x, y = a.y-b.y, z = a.z-b.z;
                const F32 v = c.x-d.x, w = c.y-d.y, q = c.z-d.z;
                // The lights stand still while the metal and its viewer turn.
                const F32 fx = y*q-z*w, ny = z*v-x*q, fz = x*w-y*v;
                const F32 nx = fx*toward-fz*aside, nz = fz*toward+fx*aside;
                const F32 len = std::max(1.e-10f,std::sqrt(nx*nx+ny*ny+nz*nz));
                const F32 m = (.5f*matSize-2.f) / std::sqrt(len*std::max(.2f*len,len+nz));
                at(i,j).u = .5f*matSize + nx*m;
                at(i,j).v = .5f*matSize + ny*m;
            }
        }
        const F32 scale = .91f*edge/std::max(xh-xl,yh-yl);
        for (auto& p : mesh)
        {
            p.x = .5f*edge + scale*(p.x-.5f*(xh+xl));
            p.y = .5f*edge + scale*(p.y-.5f*(yh+yl));
        }
        std::fill(depth.begin(), depth.end(), -9999.f);
        auto* out = pixels->getData();
        std::fill_n(out, edge*edge*4, U8(0));
        for (int i = 0; i < slices; ++i)
        {
            const int next = (i+1)%slices;
            for (int j = 0; j < sides; ++j)
            {
                const int right = (j+1)%sides;
                face(studio, at(i,j), at(next,j), at(next,right), out);
                face(studio, at(i,j), at(next,right), at(i,right), out);
            }
        }
        smoothEdge(out);
        return true;
    }
};

// The main loop owns these flags. A worker touches only its private Surface.
// Retiring a HUD drops the instance immediately even with a render in flight.
struct Dial
{
    std::shared_ptr<Surface> surface;
    LLPointer<LLViewerTexture> texture;
    F64 seconds = -1., renderAt = 0.;
    F32 value = -1.f, mode = -1.f, turn = 0.f;
    bool queued = false, ready = false;

    void upload()
    {
        ready = false;
        const LLImageRaw* raw = surface->pixels.get();
        const S32 edge = surface->edge;
        if (texture.notNull() && texture->hasGLTexture() && texture->getWidth() == edge &&
            texture->setSubImage(raw, 0, 0, edge, edge)) return;
        texture = LLViewerTextureManager::getLocalTexture(raw, false);
        if (texture.notNull() && texture->hasGLTexture())
        {
            texture->setAddressMode(LLTexUnit::TAM_CLAMP);
            texture->setFilteringOption(LLTexUnit::TFO_BILINEAR);
        }
        else texture = nullptr;
    }
};
Dial dial;

constexpr S32 rate = 44100;
constexpr S32 cueSamples = rate / 2; // The most the sound engine takes at once.
using PCM = std::array<F32, cueSamples>;

// A cue is one or more strikes on the same small piece of metal. Length is a
// share of the release the owner chose. Blades add the breath of a shutter.
struct Strike
{
    S32 cue;
    F32 at, hz, level, length, blades;
};
constexpr Strike strikes[] = {
    {Tap, 0.f, 505.f, .08f, 1.f, 0.f},
    {Adjust, 0.f, 870.f, .035f, .48f, 0.f},
    {Shutter, 0.f, 310.f, .08f, 1.f, .030f}, {Shutter, .054f, 1140.f, .07f, 1.f, .021f},
    {Send, 0.f, 1140.f, .08f, 1.f, 0.f},
    {Preview, 0.f, 420.f, .08f, 1.f, 0.f},
    {Hover, 0.f, 1320.f, .010f, .34f, 0.f},
    {Open, 0.f, 392.f, .042f, .55f, 0.f}, {Open, .046f, 588.f, .050f, 1.f, 0.f},
    {Close, 0.f, 588.f, .038f, .50f, 0.f}, {Close, .042f, 392.f, .048f, .9f, 0.f},
    // The focus ring winds past its stops and the name stands sharp.
    {Arrive, 0.f, 1180.f, .013f, .34f, 0.f}, {Arrive, .026f, 1180.f, .015f, .34f, 0.f},
    {Arrive, .053f, 1180.f, .017f, .34f, 0.f}, {Arrive, .083f, 1180.f, .018f, .34f, 0.f},
    {Arrive, .118f, 1180.f, .019f, .34f, 0.f}, {Arrive, .161f, 1180.f, .020f, .34f, 0.f},
    {Arrive, .214f, 660.f, .046f, 3.2f, 0.f}, {Arrive, .232f, 990.f, .026f, 3.f, 0.f},
    {On, 0.f, 660.f, .042f, .50f, 0.f}, {On, .040f, 990.f, .046f, .9f, 0.f},
    {Off, 0.f, 990.f, .036f, .50f, 0.f}, {Off, .040f, 660.f, .046f, .9f, 0.f}};

// Two exponentially falling partials with independently integrated phases.
// A 3 ms attack, then a variable release. The last few samples reach zero.
S32 strike(PCM& mix, const Strike& note, F32 transpose, F32 release)
{
    const S32 from = S32(note.at * rate);
    const F32 hz = note.hz * transpose, level = note.level;
    const S32 frames = std::min(cueSamples - from, S32(std::lround(rate * std::max(.0065f, release * note.length))));
    const S32 attack = S32(rate * .003f);
    const F32 floorGain = .0001f;
    const F32 rise = std::pow(level / floorGain, 1.f / attack);
    const F32 fall = std::pow(floorGain / level, 1.f / (frames - attack));
    const F32 lowDrop = std::pow(.60f, 1.f / frames);
    const F32 highDrop = std::pow(1.30f / 2.19f, 1.f / frames);
    F32 a = 0.f, b = 0.f, da = tau * hz / rate, db = da*2.19f, gain = floorGain;
    for (S32 i = 0; i < frames; ++i)
    {
        const F32 tail = std::min(1.f, (frames-1-i) / 48.f);
        mix[from+i] += gain * tail * (.79f * std::sin(a) + .21f * std::sin(b));
        a += da; b += db;
        if (a >= tau) a -= tau;
        if (b >= tau) b -= tau;
        da *= lowDrop; db *= highDrop;
        gain *= i < attack ? rise : fall;
    }
    if (note.blades > 0.f)
    {
        // Filtered noise for a few milliseconds. Always the same few, so a
        // shot never sounds different from the one before.
        U32 seed = 0x2545f491u + U32(note.hz);
        F32 low = 0.f, loud = note.blades;
        const S32 length = std::min(cueSamples - from, S32(rate * .016f));
        for (S32 i = 0; i < length; ++i)
        {
            seed = seed * 1664525u + 1013904223u;
            const F32 white = F32(seed >> 16) / 32768.f - 1.f;
            low += (white - low) * .34f;
            mix[from+i] += loud * (white - low) * std::min(1.f, (length-1-i) / 64.f);
            loud *= .9945f;
        }
    }
    return from + frames;
}
} // anonymous namespace

void drawLustre(const LLRect& square, F64 seconds, F32 value01, F32 mode, F32 turn)
{
    if (square.getWidth() < 1 || square.getHeight() < 1 ||
        !std::isfinite(seconds) || !std::isfinite(value01) || !std::isfinite(mode) || !std::isfinite(turn)) return;
    value01 = std::clamp(value01, 0.f, 1.f);
    mode = std::clamp(mode, 0.f, 3.f);
    turn = std::clamp(turn, -.7f, .7f);
    // The metal is always drawn finer than it is shown: a large dial, or a
    // screen with small pixels, gets the larger picture.
    const S32 side = std::min(square.getWidth(), square.getHeight());
    const int wanted = side * LLUI::getScaleFactor().mV[VX] > 164.f ? 512 : 256;
    if (!dial.surface || dial.surface->edge != wanted)
    {
        // A picture still on its way belongs to the old size and is dropped.
        dial.surface = std::make_shared<Surface>(wanted);
        dial.queued = dial.ready = false;
        dial.seconds = -1.;
    }
    if (dial.ready) dial.upload();
    // Reuse a still frame when animation is disabled. At most one job is
    // outstanding, so dragging under load cannot queue a backlog of frames.
    const F64 now = LLFrameTimer::getElapsedSeconds();
    const bool missing = dial.texture.isNull() || !dial.texture->hasGLTexture();
    if (!dial.queued && now >= dial.renderAt &&
        (missing || seconds != dial.seconds || value01 != dial.value || mode != dial.mode || turn != dial.turn))
    {
        dial.renderAt = now + 1. / 30.;
        dial.seconds = seconds;
        dial.value = value01;
        dial.mode = mode;
        dial.turn = turn;
        auto surface = dial.surface;
        const auto main = LL::WorkQueue::getInstance("mainloop");
        const auto worker = LL::WorkQueue::getInstance("General");
        if (!missing && main && worker)
        {
            dial.queued = main->postTo(worker,
                [surface, seconds, value01, mode, turn] { return surface->sculpt(seconds, value01, mode, turn); },
                [surface](bool ok)
                {
                    if (surface != dial.surface) return;
                    dial.queued = false;
                    dial.ready = ok;
                });
        }
        // Only the initial pose (or lack of a worker pool) runs inline.
        if (!dial.queued && surface->sculpt(seconds, value01, mode, turn)) dial.upload();
    }
    if (dial.texture.notNull() && dial.texture->hasGLTexture())
    {
        gl_draw_scaled_image(square.getCenterX()-side/2, square.getCenterY()-side/2,
                             side, side, dial.texture.get(), LLColor4::white);
    }
}

void releaseLustre()
{
    dial = {};
}

void cue(S32 index)
{
    if (index < 0 || index >= Cues || !gAudiop || AurexaGlass::premiumStyle() != "mono") return;
    // An explicit sound selection always wins over inherited theme feedback.
    if (!gSavedSettings.getBOOL("AurexaThemeClicks") ||
        !gSavedSettings.getString("AurexaSoundButtons").empty()) return;
    // These two come by themselves and leave somebody else's click alone.
    if (index != Hover && index != Arrive) AurexaSound::claimClick();
    if (!gSavedSettings.getBOOL("AeloMonoSounds") || !gFocusMgr.getAppHasFocus() ||
        !gViewerWindow || !gViewerWindow->getActive() || gSavedSettings.getBOOL("MuteAudio") ||
        gSavedSettings.getBOOL("MuteUI") || gSavedSettings.getF32("AudioLevelMaster") <= 0.f ||
        gSavedSettings.getF32("AudioLevelUI") <= 0.f) return;
    if (index == Send && !gSavedSettings.getString("AurexaSoundChat").empty()) return;
    const S32 volume = std::clamp(gSavedSettings.getS32("AeloMonoLevel"), 0, 100);
    if (!volume) return;
    static std::array<F64, Cues> next{};
    const F64 now = LLFrameTimer::getElapsedSeconds();
    if (now < next[index]) return;
    next[index] = now + (index == Adjust ? .046 : index == Arrive ? .6 : .055);
    const F32 pitch = std::exp2(std::clamp(gSavedSettings.getS32("AeloMonoPitch"), -12, 12) / 12.f);
    const F32 duration = std::clamp(gSavedSettings.getS32("AeloMonoDecay"), 25, 190) * .001f;
    // Everything a cue plays is mixed into one sample buffer. No delayed
    // callback can outlive MONO or accidentally play in another theme.
    static PCM mix;
    static std::array<S16, cueSamples> samples;
    mix.fill(0.f);
    S32 end = 0;
    for (const auto& note : strikes)
        if (note.cue == index) end = std::max(end, strike(mix, note, pitch, duration));
    for (S32 i = 0; i < end; ++i) samples[i] = S16(std::lround(std::clamp(mix[i], -1.f, 1.f) * 32767.f));
    gAudiop->playLocalUICue(samples.data(), end, rate, volume * .01f);
}
} // namespace AeloMono
