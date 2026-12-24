/** An invitation to sign in to the shop. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaeloshopinvite.h"
#include "llaeloshopinvitepolicy.h"

#include "llaeloavatarportrait.h"
#include "llaelochatheads.h"
#include "llaelodecorationart.h"
#include "llaelomotion.h"
#include "llaelophotostudio.h"
#include "llaelostandardtheme.h"
#include "llaelotour.h"
#include "llagent.h"
#include "llagentcamera.h"
#include "llaurexaglass.h"
#include "llaurexaprofiledraw.h"
#include "llaurexashopaccount.h"
#include "llavatarnamecache.h"
#include "llfloaterreg.h"
#include "llfocusmgr.h"
#include "llfontgl.h"
#include "llframetimer.h"
#include "lllocalcliprect.h"
#include "llmodaldialog.h"
#include "llpanel.h"
#include "llprogressview.h"
#include "llrender.h"
#include "llrender2dutils.h"
#include "llrootview.h"
#include "llstartup.h"
#include "llviewercontrol.h"
#include "llviewerwindow.h"
#include "llwindow.h"
#include "rpcreatormode/llrpcreatormode.h"
#include "llfloateraurexarp.h" // AeloRPDraw
#include <array>
#include <cmath>
#include <ctime>
#include <functional>
#include <vector>

// In llaeloavatarportrait.cpp. Declared here because twenty files include that
// header and only this one needs it.
namespace AeloAvatarPortrait { void plain(const LLUUID& avatar, const std::string& name, const LLRect& circle, F32 alpha); }

namespace AeloShopInvite
{
namespace
{
using namespace AeloShopInvitePolicy;

// Viewer units. y counts down from the top of the card.
constexpr S32 Wide = 296, High = 332, Edge = 16, FromTop = 292;
constexpr const char* Sets[] = {"blush_bonsai", "midnight_hare", "puppy_cloud", "lunar_moth"};
const LLColor4 Pink(1.f, .706f, .824f, 1.f), Mint(.369f, .827f, .706f, 1.f), Peach(1.f, .702f, .42f, 1.f);

Memory recall()
{
    const LLSD saved = gSavedPerAccountSettings.getLLSD("AeloShopInvite");
    return {saved["shown"].asInteger(), saved["next"].asReal(), saved["off"].asBoolean()};
}
void keep(const Memory& m)
{
    gSavedPerAccountSettings.setLLSD("AeloShopInvite", LLSD().with("shown", m.shown).with("next", m.next).with("off", m.off));
}
F64 today() { return F64(std::time(nullptr)); }
bool signedIn() { return !AurexaShopAccount::token().empty(); }

// Nothing comes in, or stays in sight, over these.
bool hushed()
{
    if (gAgentCamera.cameraMouselook() || AeloPhoto::cameraMode() || AeloTour::active() || !gViewerWindow->getUIVisibility()) return true;
    auto* progress = gViewerWindow->getProgressView();
    return progress && progress->getVisible();
}
// And it does not come in while someone is busy.
bool busy()
{
    return hushed() || gAgent.isDoNotDisturb() || gAgent.getAFK() || RPCreatorMode::active() || LLModalDialog::activeCount() > 0;
}

const LLFontGL* heading()
{
    static const LLFontGL* font = LLFontGL::getFont(LLFontDescriptor("SansSerif", "Large", LLFontGL::BOLD));
    return font ? font : LLFontGL::getFontSansSerifBold();
}
void headline(const std::string& words, F32 x, F32 y, const LLColor4& color, S32 room, bool centre = false)
{
    heading()->renderUTF8(words, 0, x, y, color, centre ? LLFontGL::HCENTER : LLFontGL::LEFT, LLFontGL::VCENTER,
        LLFontGL::NORMAL, LLFontGL::NO_SHADOW, S32_MAX, room, nullptr, true);
}
// A four-pointed star.
void star(F32 x, F32 y, F32 r, const LLColor4& color)
{
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.color4fv(color.mV);
    gGL.begin(LLRender::TRIANGLES);
    for (S32 i = 0; i < 8; ++i)
    {
        const F32 a = F_PI * .25f * F32(i), b = a + F_PI * .25f, p = i % 2 ? r * .34f : r, q = i % 2 ? r : r * .34f;
        gGL.vertex2f(x, y);
        gGL.vertex2f(x + std::sin(b) * q, y + std::cos(b) * q);
        gGL.vertex2f(x + std::sin(a) * p, y + std::cos(a) * p);
    }
    gGL.end();
}
void dot(S32 x, S32 y, F32 r, const LLColor4& color)
{
    const S32 n = llmax(1, ll_round(r));
    AurexaProfileDraw::ellipse(LLRect(x - n, y + n, x + n, y - n), color);
}
// The surface colour in the four corners of a picture, so it looks rounded.
void soften(const LLRect& box, F32 r, const LLColor4& color)
{
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.color4fv(color.mV);
    gGL.begin(LLRender::TRIANGLES);
    for (S32 corner = 0; corner < 4; ++corner)
    {
        const F32 sx = corner % 2 ? 1.f : -1.f, sy = corner / 2 ? 1.f : -1.f;
        const F32 px = F32(corner % 2 ? box.mRight : box.mLeft), py = F32(corner / 2 ? box.mTop : box.mBottom);
        const F32 cx = px - sx * r, cy = py - sy * r;
        for (S32 i = 0; i < 8; ++i)
        {
            const F32 a = F_PI_BY_TWO * F32(i) / 8.f, b = F_PI_BY_TWO * F32(i + 1) / 8.f;
            const LLVector2 one(cx + sx * r * std::cos(a), cy + sy * r * std::sin(a)), two(cx + sx * r * std::cos(b), cy + sy * r * std::sin(b));
            gGL.vertex2f(px, py);
            // Counter-clockwise in every corner.
            if (sx * sy > 0.f) { gGL.vertex2fv(two.mV); gGL.vertex2fv(one.mV); }
            else { gGL.vertex2fv(one.mV); gGL.vertex2fv(two.mV); }
        }
    }
    gGL.end();
}

class Card final : public LLPanel
{
public:
    // asked: someone chose it in the Help menu.
    explicit Card(bool asked) : LLPanel(LLPanel::Params()), mAsked(asked), mMember(signedIn())
    {
        setName("aelo_shop_invite");
        setMouseOpaque(false);
        mTicked = recall().off; // opened from the menu, it can be unticked again
        mWords = mMember ?
            std::array<std::string, 3>{"You're signed in to the shop, so they can see", "your decorations, answer your Face Calls and", "like your Moments."} :
            std::array<std::string, 3>{"Sign in to the shop and they can see your", "decorations, answer your Face Calls and", "like your Moments. Signing in is free."};
        LLAvatarName name;
        mName = LLAvatarNameCache::get(gAgentID, &name) ? name.getDisplayName() : std::string("You");
    }

    bool finished() const { return mLeaving > Gone; }
    void leave() { if (mLeaving < 0.f) mLeaving = 0.f; }
    bool asked() const { return mAsked; }

    void draw() override
    {
        mHits.clear();
        mBox = LLRect();
        if (hushed()) return; // its clock waits too
        const F32 dt = llclamp(AeloMotion::frameSeconds(), 0.f, .1f);
        mAge += dt;
        if (mLeaving >= 0.f) mLeaving += dt;
        if (finished()) return;
        paint();
        // The pointer on it is interest: it stays.
        S32 x = 0, y = 0;
        LLUI::getInstance()->getMousePositionLocal(this, &x, &y);
        mIdle = mBox.pointInRect(x, y) ? 0.f : mIdle + dt;
        if (mIdle > Stay || (!mAsked && !mMember && signedIn())) leave();
    }

    bool handleMouseDown(S32 x, S32 y, MASK) override
    {
        if (!mBox.pointInRect(x, y)) return false;
        mPressed = at(x, y);
        gFocusMgr.setMouseCapture(this);
        return true;
    }
    bool handleMouseUp(S32 x, S32 y, MASK) override
    {
        if (!hasMouseCapture()) return false;
        gFocusMgr.setMouseCapture(nullptr);
        const auto key = at(x, y);
        if (key == mPressed && mLeaving < 0.f) press(key);
        mPressed = Key::None;
        return true;
    }
    bool handleHover(S32 x, S32 y, MASK) override
    {
        if (!hasMouseCapture() && !mBox.pointInRect(x, y)) return false;
        getWindow()->setCursor(at(x, y) != Key::None ? UI_CURSOR_HAND : UI_CURSOR_ARROW);
        return true;
    }
    bool handleDoubleClick(S32 x, S32 y, MASK mask) override { return handleMouseDown(x, y, mask); }
    bool handleRightMouseDown(S32 x, S32 y, MASK) override { return mBox.pointInRect(x, y); }
    bool handleScrollWheel(S32 x, S32 y, S32) override { return mBox.pointInRect(x, y); }

private:
    enum class Key { None, In, No, Tick };
    struct Hit { LLRect box; Key key; };

    Key at(S32 x, S32 y) const
    {
        for (const auto& hit : mHits)
            if (hit.box.pointInRect(x, y)) return hit.key;
        return Key::None;
    }
    bool over(const LLRect& box)
    {
        S32 x = 0, y = 0;
        LLUI::getInstance()->getMousePositionLocal(this, &x, &y);
        return mLeaving < 0.f && box.pointInRect(x, y);
    }
    void press(Key key)
    {
        if (key == Key::Tick)
        {
            // Kept at once: it counts however the card is closed after this.
            mTicked = !mTicked;
            auto memory = recall();
            memory.off = mTicked;
            keep(memory);
        }
        else if (key != Key::None)
        {
            leave();
            if (key == Key::In)
            {
                if (mMember) LLFloaterReg::showInstance("aurexa_shop");
                else AurexaShopAccount::connect();
            }
        }
    }

    // One piece of a set, w by h, with its lower left corner at x, y. The art
    // keeps its own size, and the drawing is scaled, so a pop is smooth.
    void art(S32 set, const char* piece, F32 x, F32 y, F32 w, F32 h, S32 ownW, S32 ownH, F32 alpha)
    {
        if (alpha <= 0.f || w < 1.f || h < 1.f) return;
        const std::string id = std::string(Sets[set % LL_ARRAY_SIZE(Sets)]) + piece;
        const F32 kx = w / F32(ownW), ky = h / F32(ownH);
        const LLVector3 from = gGL.getUITranslation();
        gGL.pushUIMatrix();
        gGL.translateUI((x + from.mV[VX]) / kx - from.mV[VX], (y + from.mV[VY]) / ky - from.mV[VY], 0.f);
        gGL.scaleUI(kx, ky, 1.f);
        AeloDecorationArt::profilePreview(id, LLRect(0, ownH, ownW, 0), alpha);
        gGL.popUIMatrix();
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        gGL.color4f(1.f, 1.f, 1.f, 1.f);
    }

    void paint();
    void primary(const LLRect& box, const std::string& label, const AeloRPDraw::Colors& c, F32 alpha, F32 t);
    void plain(const LLRect& box, const std::string& label, const AeloRPDraw::Colors& c, F32 alpha);

    F32 mAge = 0.f, mLeaving = -1.f, mIdle = 0.f;
    bool mAsked = false, mMember = false, mTicked = false;
    std::array<std::string, 3> mWords;
    std::string mName;
    LLRect mBox;
    std::vector<Hit> mHits;
    Key mPressed = Key::None;
};

void Card::primary(const LLRect& box, const std::string& label, const AeloRPDraw::Colors& c, F32 alpha, F32 t)
{
    const bool lit = over(box), down = lit && mPressed == Key::In;
    LLColor4 ink = c.on;
    if (AurexaGlass::nativeSurface(down ? AeloNativePremium::Surface::Pressed : AeloNativePremium::Surface::Selected, box, alpha, lit ? 1.f : 0.f))
        ink = c.text;
    else
    {
        const auto away = AeloAppearance::luminance(c.on) > .5f ? LLColor4::black : LLColor4::white;
        const LLColor4 fill = AurexaProfileDraw::mix(c.accent, away, down ? .2f : lit ? .12f : 0.f) % alpha;
        AeloRPDraw::rounded(box, 9.f, fill, fill);
        // A light crosses it now and then, brightest in the middle.
        const F32 s = std::fmod(llmax(0.f, t - 2.9f), 6.f) / .7f;
        if (t > 2.9f && s < 1.f && !AeloMotion::reduced())
        {
            const F32 x = F32(box.mLeft) + 20.f + s * F32(box.getWidth() - 40);
            const LLColor4 clear = LLColor4::white % 0.f, bright = LLColor4::white % (.36f * std::sin(F_PI * s) * alpha);
            const F32 low = F32(box.mBottom), high = F32(box.mTop);
            gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
            gGL.begin(LLRender::TRIANGLES);
            for (const F32 side : {-18.f, 18.f})
            {
                const F32 l = llmin(x, x + side), r = llmax(x, x + side);
                const LLColor4& a = side < 0.f ? clear : bright;
                const LLColor4& b = side < 0.f ? bright : clear;
                gGL.color4fv(a.mV); gGL.vertex2f(l, low);
                gGL.color4fv(b.mV); gGL.vertex2f(r, low); gGL.vertex2f(r, high);
                gGL.color4fv(a.mV); gGL.vertex2f(l, low);
                gGL.color4fv(b.mV); gGL.vertex2f(r, high);
                gGL.color4fv(a.mV); gGL.vertex2f(l, high);
            }
            gGL.end();
        }
    }
    AeloRPDraw::text(label, box.getCenterX(), box.getCenterY(), ink % alpha, true, box.getWidth() - 8, 1);
    if (alpha > .5f) mHits.push_back({box, Key::In});
}

void Card::plain(const LLRect& box, const std::string& label, const AeloRPDraw::Colors& c, F32 alpha)
{
    const bool lit = over(box);
    if (!AurexaGlass::nativeSurface(lit ? AeloNativePremium::Surface::UtilityHover : AeloNativePremium::Surface::Utility, box, alpha, lit ? 1.f : 0.f))
    {
        const LLColor4 rim = c.text % (.22f * alpha), fill = AurexaProfileDraw::mix(c.surface, c.text, lit ? .1f : .02f) % alpha;
        AeloRPDraw::rounded(box, 9.f, rim, rim);
        LLRect face(box);
        face.stretch(-1);
        AeloRPDraw::rounded(face, 8.f, fill, fill);
    }
    AeloRPDraw::text(label, box.getCenterX(), box.getCenterY(), c.text % alpha, false, box.getWidth() - 8, 1);
    if (alpha > .5f) mHits.push_back({box, Key::No});
}

void Card::paint()
{
    const S32 W = getRect().getWidth(), H = getRect().getHeight();
    if (W < Wide + 40 || H < High + 40) return;
    const auto c = AeloRPDraw::colors();
    const bool calm = AeloMotion::reduced();
    const Frame f = frame(mAge, mLeaving, calm);
    const F32 t = calm ? 100.f : mAge;
    // The chat bubbles keep their place at the edge.
    const S32 X = W - Edge - Wide - AeloChatHeads::width(false), push = ll_round(f.push);
    const S32 Y = H - llclamp(S32(F32(H) * FromTop / 838.f), 20, H - High - 20);
    // Where a piece of the card goes: from its left edge and down from its top.
    const auto put = [&](S32 x, S32 y, S32 w, S32 h) { return LLRect(X + push + x, Y - y, X + push + x + w, Y - y - h); };
    const F32 bx = F32(X + Wide - 34), by = F32(Y - 88) + f.hop;
    const LLRect box(ll_round(mix(bx - 34.f, F32(X), f.open)) + push, ll_round(mix(by + 34.f, F32(Y), f.open)),
        ll_round(mix(bx + 34.f, F32(X + Wide), f.open)) + push, ll_round(mix(by - 34.f, F32(Y - High), f.open)));
    const F32 round = mix(34.f, AeloRPDraw::corners(box, 16.f), clamp01(f.open)), show = f.show, inside = f.inside * show;
    mBox = box;

    // The paper, on its way from a circle to the theme's corners. A Signature
    // theme's own takes over once it has unfolded.
    const F32 dressed = mLeaving < 0.f ? (calm ? 1.f : part(t, 1.85f, .2f)) : 0.f;
    AeloStandard::shadow(box, round, show);
    if (dressed < 1.f)
    {
        const LLColor4 rim = AurexaProfileDraw::mix(c.surface, c.text, .14f) % show, fill = c.surface % show;
        AurexaProfileDraw::rounded(box, round, rim, rim);
        LLRect face(box);
        face.stretch(-1);
        AurexaProfileDraw::rounded(face, round - 1.f, fill, fill);
    }
    if (dressed > 0.f) AeloRPDraw::card(box, false, 16.f, dressed * show);

    const F32 px = mix(bx, F32(X + 56), f.open) + F32(push), py = mix(by, F32(Y - 88), f.open);
    {
        const LLLocalClipRect clip(box); // nothing sticks out while it opens or folds
        Wearing worn = wearing(t);
        if (calm) worn = {0, 9.f, true};
        const S32 before = worn.set + S32(LL_ARRAY_SIZE(Sets)) - 1;
        const F32 swap = worn.first ? 1.f : part(worn.into, 0.f, .45f);

        // The living banner, at the size of the light sheet.
        const LLRect scene = put(8, 8, 280, 70);
        const F32 banner = inside * part(t, 1.45f, .3f);
        const auto draw = [&](S32 set, const char* piece, const LLRect& r, S32 ownW, S32 ownH, F32 alpha)
        {
            art(set, piece, F32(r.mLeft), F32(r.mBottom), F32(r.getWidth()), F32(r.getHeight()), ownW, ownH, alpha);
        };
        if (swap < 1.f) draw(before, "_banner", scene, 256, 64, banner);
        draw(worn.set, "_banner", scene, 256, 64, banner * swap);
        if (banner > 0.f && AurexaGlass::premiumStyle().empty()) soften(scene, 9.f, c.surface % banner); // a Signature theme has its own paper

        // You: the bubble's picture, which becomes the card's.
        const F32 radius = mix(30.f, 33.8f, clamp01(f.open));
        const LLRect face(ll_round(px - radius), ll_round(py + radius), ll_round(px + radius), ll_round(py - radius));
        dot(ll_round(px), ll_round(py), radius + 2.f, c.surface % show);
        AeloAvatarPortrait::plain(gAgentID, mName, face, show);

        // The ring pops on and throws a few sparks.
        const F32 pop = calm ? 9.f : worn.first ? t - FirstRing : worn.into - .12f;
        const F32 ring = 92.f * mix(1.5f, 1.f, back(part(pop, 0.f, .38f), 2.2f));
        if (!worn.first && worn.into < .16f) art(before, "_border", px - 46.f, py - 46.f, 92.f, 92.f, 92, 92, inside * (1.f - worn.into / .16f));
        if (pop > 0.f) art(worn.set, "_border", px - ring * .5f, py - ring * .5f, ring, ring, 92, 92, inside * part(pop, 0.f, .14f));
        if (const F32 spark = part(pop, .16f, .6f); !calm && spark > 0.f && spark < 1.f)
            for (S32 i = 0; i < 10; ++i)
            {
                const F32 angle = F32(i) * .628f + .3f, reach = 40.f + out(spark) * F32(18 + i % 3 * 8);
                star(px + std::cos(angle) * reach, py - std::sin(angle) * reach, (i % 2 ? 3.f : 4.5f) * (1.f - spark * .5f),
                    (i % 3 == 0 ? c.accent : i % 3 == 1 ? Pink : c.text) % (inside * (1.f - spark)));
            }

        // Your name on the set's name tag.
        const F32 tag = out(part(t, 1.75f, .35f));
        LLRect plate = put(112, 84, 164, 41);
        plate.translate(ll_round((1.f - tag) * 18.f), 0);
        if (swap < 1.f) draw(before, "_nametag", plate, 164, 41, inside * tag * (1.f - swap));
        draw(worn.set, "_nametag", plate, 164, 41, inside * tag * swap);
        AeloRPDraw::text(mName, plate.mLeft + 17, plate.getCenterY() - 1, LLColor4::black % (.6f * inside * tag), true, 86);
        AeloRPDraw::text(mName, plate.mLeft + 16, plate.getCenterY(), LLColor4::white % (inside * tag), true, 86);

        // The next set is read from disk while this one is still on show.
        if (!calm && worn.into > Turn - 1.6f)
            for (const char* piece : {"_banner", "_border", "_nametag"})
            {
                const bool wide = piece[1] == 'b' && piece[2] == 'a', name = piece[1] == 'n';
                draw(worn.set + 1, piece, wide ? scene : plate, wide ? 256 : name ? 164 : 92, wide ? 64 : name ? 41 : 92, .002f);
            }

        // Each line comes up into its place.
        const auto rise = [&](F32 from, const std::function<void(S32 drop, F32 alpha)>& write)
        {
            const F32 a = out(part(t, from, .32f));
            if (inside * a > .004f) write(ll_round((1.f - a) * 9.f), inside * a);
        };
        const S32 left = X + push + 16;
        rise(1.62f, [&](S32 drop, F32 a) { headline("Hey! Want to share this", F32(left), F32(Y - 149 - drop), c.text % a, Wide - 24); });
        rise(1.70f, [&](S32 drop, F32 a) { headline("with your friends on Aelo?", F32(left), F32(Y - 167 - drop), c.text % a, Wide - 24); });
        for (S32 i = 0; i < S32(mWords.size()); ++i)
            rise(1.8f + F32(i) * .06f, [&](S32 drop, F32 a) { AeloRPDraw::text(mWords[i], left, Y - 189 - i * 15 - drop, c.muted % a, false, Wide - 24); });

        // What is in there.
        S32 x = left - 2;
        const S32 row = Y - 244;
        for (S32 i = 0; i < 3; ++i)
        {
            const std::string label = i == 0 ? "Decorations" : i == 1 ? "Themes" : "Moments";
            const S32 w = AeloRPDraw::textWidth(label, false) + 29;
            const F32 from = 2.02f + F32(i) * .1f, grow = back(part(t, from, .3f), 2.f), a = inside * part(t, from, .12f);
            if (a > .004f && x + w <= X + push + Wide - 6)
            {
                const S32 half = ll_round(F32(w) * .5f * grow), tall = ll_round(11.f * grow), middle = x + w / 2;
                const LLColor4 chip = c.raised % a;
                AeloRPDraw::rounded(LLRect(middle - half, row + tall, middle + half, row - tall), F32(tall), chip, chip);
                if (i == 0) star(F32(x + 13), F32(row), 6.f, Pink % a);
                else if (i == 1) { dot(x + 10, row + 2, 4.f, Mint % a); dot(x + 16, row + 2, 4.f, c.accent % a); dot(x + 13, row - 3, 4.f, Peach % a); }
                else { dot(x + 13, row, 7.f, Pink % a); dot(x + 13, row, 5.f, chip); dot(x + 13, row, 3.f, c.accent % a); }
                AeloRPDraw::text(label, x + 22, row, c.text % a, false, w - 22);
            }
            x += w + 6;
        }

        rise(2.2f, [&](S32 drop, F32 a)
        {
            primary(put(14, 266 + drop, 166, 30), mMember ? "Open the shop" : "Sign in to the shop", c, a, t);
            plain(put(188, 266 + drop, 94, 30), mMember ? "Close" : "No thanks", c, a);
        });
        // Nothing to silence for someone who is signed in: it does not come to them.
        if (!mMember) rise(2.3f, [&](S32 drop, F32 a)
        {
            const LLRect tick = put(16, 307 + drop, 14, 14), all = put(12, 304 + drop, 170, 20);
            const bool lit = over(all);
            const LLColor4 rim = (mTicked ? c.accent : lit ? c.text : c.muted) % a;
            AeloRPDraw::rounded(tick, 4.f, rim, rim);
            if (mTicked) AeloRPDraw::icon("path:6,12.5 10.5,17 18.5,7.5", tick, c.on % a, 1.8f);
            else
            {
                LLRect face(tick);
                face.stretch(-1);
                AeloRPDraw::rounded(face, 3.f, c.surface % a, c.surface % a);
            }
            AeloRPDraw::text("Don't show this again", tick.mRight + 7, tick.getCenterY(), (lit || mTicked ? c.text : c.muted) % a, false, 150);
            if (a > .5f) mHits.push_back({all, Key::Tick});
        });
    }

    // Hey!
    if (calm || mLeaving >= 0.f) return;
    const F32 hey = back(part(t, .55f, .3f), 2.4f) * (1.f - part(t, 1.3f, .15f));
    if (hey <= .02f || t < .55f) return;
    const F32 wave = std::sin((t - .55f) * 13.f) * 2.5f * (1.f - part(t, .6f, .7f)), a = clamp01(hey);
    const S32 tip = ll_round(bx - 46.f + wave), middle = ll_round(by), w = ll_round(58.f * hey), h = ll_round(16.f * hey);
    const LLRect says(tip - w, middle + h, tip, middle - h);
    AeloStandard::shadow(says, 13.f, .7f * a);
    AeloRPDraw::rounded(says, 13.f, c.accent % a, c.accent % a);
    gl_triangle_2d(tip + ll_round(7.f * hey), middle, tip - 1, middle + 6, tip - 1, middle - 6, c.accent % a, true);
    if (hey > .7f) headline("Hey!", F32(says.getCenterX()), F32(middle), c.on % a, w, true);
}

LLHandle<LLView> sCard;
Card* current() { return dynamic_cast<Card*>(sCard.get()); }

// Whether an open window is where the card would be.
bool covered(const LLRect& root)
{
    if (!gFloaterView) return false;
    const S32 top = root.getHeight() - S32(F32(root.getHeight()) * FromTop / 838.f);
    const LLRect place(root.getWidth() - Edge - Wide, top, root.getWidth() - Edge, top - High);
    for (LLView* view : *gFloaterView->getChildList())
        if (view->isInVisibleChain() && view->calcScreenRect().overlaps(place)) return true;
    return false;
}

void show(bool asked)
{
    auto* root = gViewerWindow->getRootView();
    if (auto* card = current()) card->die();
    auto* card = new Card(asked);
    card->setRect(root->getLocalRect());
    card->setFollowsAll();
    root->addChild(card);
    sCard = card->getHandle();
}
}

void update()
{
    if (LLStartUp::getStartupState() != STATE_STARTED || !gViewerWindow || !gViewerWindow->getRootView() || gAgentID.isNull()) return;
    const auto* root = gViewerWindow->getRootView();
    if (auto* card = current())
    {
        if (card->finished()) card->die();
        else if (card->getRect() != root->getLocalRect()) card->setShape(root->getLocalRect());
    }
    if (gSavedSettings.getBOOL("AeloShopInviteShow"))
    {
        gSavedSettings.setBOOL("AeloShopInviteShow", false);
        show(true);
        return;
    }

    // Once a session at most, and only after a while of quiet.
    static LLUUID session;
    static bool looking = false, fresh = false;
    static F64 since = 0., next = 0.;
    const F64 now = LLFrameTimer::getElapsedSeconds();
    if (session != gAgent.getSessionID())
    {
        session = gAgent.getSessionID();
        looking = due(recall(), today());
        const LLSD tour = gSavedPerAccountSettings.getLLSD("AeloTourProgress");
        fresh = recall().shown == 0 && !tour["seen"].asBoolean();
        since = now;
    }
    if (!looking || now < next) return;
    next = now + 1.;
    if (signedIn() || current()) { looking = false; return; }
    if (busy()) { next = now + 15.; return; } // a short breath after a teleport or a dialog
    if (now - since < (fresh ? SettleNew : Settle)) return;
    static LLCachedControl<bool> invites(gSavedSettings, "AeloShopInvites", true), web(gSavedSettings, "AurexaShopWebEnabled", true);
    if (!invites() || !web() || !AurexaShopAccount::capabilities()["linking_available"].asBoolean()) return;
    if (LLFloaterReg::instanceVisible("aurexa_shop") || LLFloaterReg::instanceVisible("aurexa_shop_connect") || covered(root->getLocalRect())) return;
    looking = false;
    auto memory = recall();
    arrived(memory, today());
    keep(memory);
    show(false);
}
}
