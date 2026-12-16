/** The pay note window, shared by Pay and Buy. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaelopaywindow.h"
#include "llaeloappearance.h"
#include "llaeloavatarportrait.h"
#include "llaeloinventoryframe.h"
#include "llaelomotion.h"
#include "llagent.h"
#include "llavatarnamecache.h"
#include "llcachename.h"
#include "llaurexaprofiledraw.h"
#include "llbuycurrencyhtml.h"
#include "llfloateraurexarp.h" // AeloRPDraw: theme colours and drawing
#include "llfocusmgr.h"
#include "llfontgl.h"
#include "llframetimer.h"
#include "lllineeditor.h"
#include "lllocalcliprect.h"
#include "llrender2dutils.h"
#include "llstatusbar.h"
#include "llui.h"
#include "llviewertexture.h"
#include "llviewertexturelist.h"
#include "llviewerwindow.h"
#include "llwindow.h"
#include <algorithm>
#include <array>

using namespace AeloPayNote;

namespace
{
constexpr S32 gap = 12, portrait = 38, chipHeight = 38, buttonHeight = 46;
// Nothing can be paid in the first moments, so the click that opened the
// window cannot also land on its button.
constexpr F64 settleSeconds = .45;
constexpr F64 confirmSeconds = 12.;

struct Paper { U32 tint, paper, ink, print; };
constexpr std::array<Paper, 7> papers{{
    {0xF0B7C4, 0xFBEEF1, 0x4A1F2C, 0xD58EA0}, {0x9DB8D6, 0xEBF1F7, 0x1C3148, 0x86A5C6},
    {0xB9D8B0, 0xEFF7EC, 0x21401A, 0x93BB88}, {0xECD08A, 0xFBF5E4, 0x44350F, 0xCFAE5C},
    {0xC7B6EE, 0xF3EFFB, 0x33255A, 0xA592D8}, {0xA8DCD6, 0xEAF6F4, 0x14403B, 0x7FBCB4},
    {0xE3B18F, 0xFAEFE7, 0x4C2A14, 0xC98F68}}};

// Everything printed on the note fades with it.
F32 noteAlpha = 1.f;

LLColor4 rgb(U32 value, F32 alpha = 1.f)
{
    return LLColor4(F32(value >> 16 & 255) / 255.f, F32(value >> 8 & 255) / 255.f, F32(value & 255) / 255.f, alpha * noteAlpha);
}

const LLFontGL* face(const char* size)
{
    const auto* font = LLFontGL::getFont(LLFontDescriptor("SansSerif", size, LLFontGL::BOLD));
    return font ? font : LLFontGL::getFontSansSerifHuge();
}

void write(const LLFontGL* font, const std::string& text, F32 x, F32 y, const LLColor4& color, S32 width,
    LLFontGL::HAlign align = LLFontGL::LEFT)
{
    if (text.empty() || width <= 0 || color.mV[VALPHA] <= .004f) return;
    font->renderUTF8(text, 0, x, y, color, align, LLFontGL::VCENTER, LLFontGL::NORMAL, LLFontGL::NO_SHADOW,
        S32_MAX, width, nullptr, true);
}

// Moves, turns and scales everything drawn while it exists, about one point.
// Widgets are in interface units and the matrix in pixels, so the point is
// converted first and this works inside any window, at any interface scale.
class Turned
{
public:
    Turned(F32 pivotX, F32 pivotY, const Place& place)
    {
        const auto origin = gGL.getUITranslation();
        const auto scale = gGL.getUIScale();
        const F32 x = (origin.mV[VX] + pivotX) * scale.mV[VX], y = (origin.mV[VY] + pivotY) * scale.mV[VY];
        gGL.matrixMode(LLRender::MM_MODELVIEW);
        gGL.pushMatrix();
        gGL.translatef(x + place.x * scale.mV[VX], y + place.y * scale.mV[VY], 0.f);
        if (place.degrees != 0.f) gGL.rotatef(place.degrees, 0.f, 0.f, 1.f);
        gGL.scalef(place.scaleX, place.scaleY, 1.f);
        gGL.translatef(-x, -y, 0.f);
    }
    ~Turned()
    {
        gGL.matrixMode(LLRender::MM_MODELVIEW);
        gGL.popMatrix();
    }
    Turned(const Turned&) = delete;
    Turned& operator=(const Turned&) = delete;
};

// A thin line with soft edges.
void hairline(const Line& line, F32 left, F32 bottom, const LLColor4& color)
{
    const S32 count = S32(line.size());
    if (count < 2) return;
    const auto clear = color % 0.f;
    for (const F32 side : {-.85f, .85f})
    {
        gGL.begin(LLRender::TRIANGLE_STRIP);
        for (S32 i = 0; i < count; ++i)
        {
            const auto& a = line[size_t(llmax(0, i - 1))];
            const auto& b = line[size_t(llmin(count - 1, i + 1))];
            const F32 dx = b.x - a.x, dy = b.y - a.y;
            const F32 length = llmax(.001f, std::sqrt(dx * dx + dy * dy));
            const F32 x = left + line[size_t(i)].x, y = bottom + line[size_t(i)].y;
            gGL.color4fv(color.mV);
            gGL.vertex2f(x, y);
            gGL.color4fv(clear.mV);
            gGL.vertex2f(x - dy * side / length, y + dx * side / length);
        }
        gGL.end();
    }
    gGL.color4f(1.f, 1.f, 1.f, 1.f);
}

void border(const LLRect& box, S32 inset, F32 radius, const LLColor4& line, const LLColor4& inside)
{
    LLRect outer(box);
    outer.stretch(-inset);
    AurexaProfileDraw::rounded(outer, radius, line, line);
    outer.stretch(-1);
    AurexaProfileDraw::rounded(outer, radius - 1.f, inside, inside);
}

S32 balance() { return gStatusBar ? gStatusBar->getBalance() : 0; }
std::string money(S32 amount) { return "L$" + grouped(amount); }
LLColor4 onAccent(const LLColor4& accent)
{
    const LLColor4 dark(.05f, .06f, .08f, 1.f);
    return AeloAppearance::contrast(LLColor4::white, accent) >= AeloAppearance::contrast(dark, accent) ? LLColor4::white : dark;
}
}

bool LLFloaterAeloPayBase::postBuild()
{
    mAmountField = getChild<LLLineEditor>("amount");
    mMemoField = getChild<LLLineEditor>("payment_message");
    mAmountField->setPrevalidate(LLTextValidate::validateNonNegativeS32);
    mAmountField->setKeystrokeCallback([](LLLineEditor* editor, void* data)
    {
        static_cast<LLFloaterAeloPayBase*>(data)->setAmount(
            S32(llclamp(std::atoll(editor->getText().c_str()), 0ll, 999999999ll)), false);
    }, this);
    return true;
}

void LLFloaterAeloPayBase::begin(const Who& who)
{
    mWho = who;
    const int seed = seedFrom(who.id.mData, UUID_BYTES);
    mPattern = engrave(seed);
    mInk = seed % S32(papers.size());
    mStage = Stage::Write;
    mOpened = LLFrameTimer::getElapsedSeconds();
    mSentAt = mConfirmedAt = mLeaveAt = 0.;
    mHeld = mPlaced = false;
    mFly = 0.f;
    mBurst = 1.f;
    mListScroll = 0;
    for (auto* spring : {&mDragX, &mDragY, &mRing}) spring->snap(0.f);
    mHave.snap(F32(balance()));
    mFlip.snap(0.f);
    mReceipt.snap(0.f);
    mForm.snap(1.f);
    mArrive.snap(0.f);
    mArrive.turn(1.f);
    mRoll = {};
    setAmount(mAmount);
    mRoll.show(grouped(mAmount), true);
    mMemoField->setText(std::string());
    if (balance() == 0) LLStatusBar::sendMoneyBalanceRequest();
    setTitle(mVerb);
    layout();
    if (mFree)
    {
        mAmountField->setFocus(true);
        mAmountField->selectAll();
    }
    else setFocus(true);
}

void LLFloaterAeloPayBase::named(const LLUUID& id, const std::string& name, const std::string& account, bool owner)
{
    if (name.empty() || id != mNaming) return; // an answer for an earlier note
    mWho.payee = name;
    if (owner) return;
    mWho.name = name;
    mWho.under = account;
}

void LLFloaterAeloPayBase::nameFor(const LLUUID& id, bool group, bool owner)
{
    mNaming = id;
    const auto handle = getDerivedHandle<LLFloaterAeloPayBase>();
    if (group)
    {
        for (const auto& mine : gAgent.mGroups) if (mine.mID == id) { named(id, mine.mName, "Group", owner); return; }
        if (gCacheName) gCacheName->getGroup(id, [handle, owner](const LLUUID& found, const std::string& name, bool)
        {
            if (auto* self = handle.get()) self->named(found, name, "Group", owner);
        });
        return;
    }
    LLAvatarName known;
    if (LLAvatarNameCache::get(id, &known)) named(id, known.getDisplayName(), known.getAccountName(), owner);
    else LLAvatarNameCache::get(id, [handle, owner](const LLUUID& found, const LLAvatarName& name)
    {
        if (auto* self = handle.get()) self->named(found, name.getDisplayName(), name.getAccountName(), owner);
    });
}

void LLFloaterAeloPayBase::setAmount(S32 amount, bool writeField)
{
    mAmount = llclamp(amount, 0, 999999999);
    mRoll.show(grouped(mAmount), AeloMotion::reduced());
    if (writeField && mAmountField) mAmountField->setText(mAmount > 0 ? std::to_string(mAmount) : std::string());
}

std::string LLFloaterAeloPayBase::message() const
{
    return mMemo && mMemoField ? mMemoField->getText() : std::string();
}

void LLFloaterAeloPayBase::turnBack()
{
    mStage = Stage::Write;
    mFlip.turn(0.f);
    mForm.turn(1.f);
}

void LLFloaterAeloPayBase::go()
{
    const F64 now = LLFrameTimer::getElapsedSeconds();
    if (mStage == Stage::Sent || !mReady || now - mOpened < settleSeconds || (mFree && mAmount <= 0)) return;
    if (mAmount > balance())
    {
        LLBuyCurrencyHTML::openCurrencyFloater((mVerb == "Buy" ? "Buying " : "Paying ") + mWho.name + " costs", mAmount);
        return;
    }
    switch (AeloPayNote::next(mStage, mAmount, balance(), mReady))
    {
        case Next::Nothing:
            return;
        case Next::Ask:
            mStage = Stage::Check;
            mOpened = now; // a double click cannot answer the question as well
            mFlip.turn(1.f);
            mForm.turn(0.f);
            setFocus(true);
            return;
        case Next::Pay:
            pay();
            return;
    }
}

void LLFloaterAeloPayBase::pay()
{
    if (mStage == Stage::Sent) return;
    mStage = Stage::Sent; // before anything else: money leaves once for each note
    mPaidAmount = mAmount;
    mBalanceBefore = balance();
    mFrom = {};
    mFrom.x = mDragX.value;
    mFrom.y = mDragY.value;
    mFrom.scaleY = flipHeight(mFlip.value);
    mFrom.degrees = -mDragX.value / 40.f;
    const bool sent = send(mPaidAmount);
    mSentAt = mOpened = LLFrameTimer::getElapsedSeconds();
    if (!sent)
    {
        turnBack();
        return;
    }
    mConfirmedAt = mPaidAmount == 0 ? mSentAt : 0.; // something free has nothing to confirm
    mFly = 0.f;
    mForm.turn(0.f);
    setFocus(true);
}

void LLFloaterAeloPayBase::layout()
{
    // Only the two fields are controls; the rest is drawn around them.
    const LLRect body = AeloInventoryFrame::content(getLocalRect(), getHeaderHeight());
    const S32 width = S32(noteWidth), left = body.getCenterX() - width / 2;
    const S32 top = body.mTop - 14 - 2 * portrait - 8 - 22 - 18 - 14;
    mNoteBox.set(left, top, left + width, top - S32(noteHeight));
    S32 y = mNoteBox.mBottom - gap;
    if (!mQuick.empty()) y -= chipHeight + gap;
    const LLRect amount(left + 30, y, left + (mMemo ? 128 : width), y - chipHeight);
    const LLRect memo(left + 138, y, left + width, y - chipHeight);
    if (mAmountField->getRect() != amount) mAmountField->setShape(amount);
    if (mMemoField->getRect() != memo) mMemoField->setShape(memo);
    const bool form = mStage == Stage::Write && mFree;
    if (mAmountField->getVisible() != form) mAmountField->setVisible(form);
    if (mMemoField->getVisible() != (form && mMemo)) mMemoField->setVisible(form && mMemo);
}

void LLFloaterAeloPayBase::button(const LLRect& box, const std::string& label, Look look, bool enabled, F32 alpha,
    std::function<void()> click)
{
    const auto c = AeloRPDraw::colors();
    const auto& paper = papers[size_t(mInk)];
    S32 x = 0, y = 0;
    LLUI::getInstance()->getMousePositionLocal(this, &x, &y);
    const bool over = enabled && box.pointInRect(x, y);
    LLRect shape(box);
    if (over && gViewerWindow && gViewerWindow->getLeftMouseDown()) shape.stretch(-1);
    LLColor4 fill, ink;
    switch (look)
    {
        case Look::Quiet: fill = c.text % (over ? .15f : .08f); ink = c.text; break;
        case Look::Accent: fill = over ? AurexaProfileDraw::mix(c.accent, LLColor4::white, .12f) : c.accent; ink = onAccent(c.accent); break;
        case Look::Ink: fill = rgb(paper.ink, over ? .88f : 1.f); ink = rgb(paper.paper); break;
        case Look::InkQuiet: fill = rgb(paper.ink, over ? .18f : .09f); ink = rgb(paper.ink); break;
    }
    const F32 fade = alpha * (enabled ? 1.f : .5f);
    AurexaProfileDraw::rounded(shape, 10.f, fill % fade, fill % fade);
    AeloRPDraw::text(label, shape.getCenterX(), shape.getCenterY(), ink % fade, look != Look::Quiet, shape.getWidth() - 12, 1, false);
    if (enabled && click) mHits.push_back({box, std::move(click)});
}

void LLFloaterAeloPayBase::drawPicture(const LLRect& box, F32 alpha)
{
    if (mWho.kind == Kind::Person)
    {
        AeloAvatarPortrait::draw(mWho.id, mWho.name, box, alpha * noteAlpha);
        return;
    }
    const F32 radius = F32(box.getWidth()) * .28f;
    if (mWho.kind == Kind::Group)
    {
        LLUUID insignia;
        for (const auto& group : gAgent.mGroups) if (group.mID == mWho.id) insignia = group.mInsigniaID;
        if (insignia.notNull())
        {
            auto* picture = LLViewerTextureManager::getFetchedTexture(insignia, FTT_DEFAULT, true, LLGLTexture::BOOST_UI);
            if (picture && picture->hasGLTexture())
            {
                const auto tint = LLColor4::white % (alpha * noteAlpha);
                AurexaProfileDraw::rounded(box, radius, tint, tint, picture);
                return;
            }
        }
    }
    const auto& paper = papers[size_t(mInk)];
    AurexaProfileDraw::rounded(box, radius, rgb(paper.tint, alpha), rgb(paper.tint, alpha));
    const S32 half = box.getWidth() / 4;
    const LLRect glyph(box.getCenterX() - half, box.getCenterY() + half, box.getCenterX() + half, box.getCenterY() - half);
    AeloRPDraw::icon(mWho.kind == Kind::Group ?
        "path:c9,9,3.2|3,19 4,15.5 7,14 11,14 14,15.5 15,19|c17,10,2.5|17,14.5 20,15.5 21,19" :
        "path:12,3 20,7.5 20,16.5 12,21 4,16.5 4,7.5 12,3|4,7.5 12,12 20,7.5|12,12 12,21", glyph, rgb(paper.ink, alpha), 1.6f);
}

void LLFloaterAeloPayBase::drawFront(const LLRect& note)
{
    const auto& paper = papers[size_t(mInk)];
    const LLColor4 ink = rgb(paper.ink), print = rgb(paper.print), white = rgb(paper.paper);
    AurexaProfileDraw::rounded(note, 10.f, white, white);
    border(note, 7, 6.f, print, white);
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    for (const auto& line : mPattern) hairline(line, F32(note.mLeft), F32(note.mBottom), print % .55f);

    const S32 left = note.mLeft + 24, room = note.getWidth() - 24 - 132;
    write(LLFontGL::getFontSansSerif(), "To " + payee(), F32(left), F32(note.mTop - 30), ink, room);

    // The amount. Columns hang from the right edge, which glides as it grows,
    // and only the digits that change roll.
    const bool small = mRoll.now.size() > 6;
    const auto* font = face(small ? "AeloMoneySmall" : "AeloMoney");
    const F32 digit = font->getWidthF32("0"), comma = font->getWidthF32(","), prefix = font->getWidthF32("L$") + 4.f;
    const F32 y = F32(note.mTop - 76), rise = small ? 20.f : 30.f;
    F32 target = prefix;
    for (const char c : mRoll.now) target += c == ',' ? comma : digit;
    if (!mPlaced || AeloMotion::reduced()) { mAmountRight.snap(target); mPlaced = true; }
    AeloMotion::step(mAmountRight, target, AeloMotion::snappy);
    write(font, "L$", F32(left), y, ink, 200);
    F32 right = F32(left) + mAmountRight.value;
    for (size_t i = 0; i < Roll::columns; ++i)
    {
        const char now = Roll::at(mRoll.now, i), was = Roll::at(mRoll.before, i);
        if (now == ' ' && (was == ' ' || mRoll.turn[i] >= 1.f)) break;
        const F32 width = (now == ' ' ? was : now) == ',' ? comma : digit, middle = right - width * .5f;
        const F32 ease = AeloMotion::easeOut(mRoll.turn[i]);
        // A column still gliding out from behind the L$ stays hidden until clear of it.
        const F32 clear = llclamp((right - width - F32(left) - prefix + 8.f) / 8.f, 0.f, 1.f);
        if (now != ' ') write(font, std::string(1, now), middle, y - rise * (1.f - ease), ink % (ease * clear), 100, LLFontGL::HCENTER);
        if (ease < 1.f && was != ' ') write(font, std::string(1, was), middle, y + rise * ease, ink % ((1.f - ease) * clear), 100, LLFontGL::HCENTER);
        right -= width;
    }

    const std::string said = mMemo ? message() : mWho.name;
    write(LLFontGL::getFontSansSerif(), said.empty() ? "Add a few words below" : said, F32(left), F32(note.mBottom + 26),
        ink % (said.empty() ? .7f : 1.f), room);

    // The portrait, printed inside its rings.
    const S32 cx = note.mRight - 68, cy = note.getCenterY();
    AurexaProfileDraw::ellipse(LLRect(cx - 46, cy + 46, cx + 46, cy - 46), print);
    AurexaProfileDraw::ellipse(LLRect(cx - 45, cy + 45, cx + 45, cy - 45), white);
    drawPicture(LLRect(cx - portrait, cy + portrait, cx + portrait, cy - portrait), 1.f);
}

void LLFloaterAeloPayBase::drawBack(const LLRect& note, bool live)
{
    const auto& paper = papers[size_t(mInk)];
    const LLColor4 ink = rgb(paper.ink), white = rgb(paper.paper);
    AurexaProfileDraw::rounded(note, 10.f, white, white);
    border(note, 7, 6.f, rgb(paper.print), white);
    const bool buying = mVerb == "Buy";
    write(LLFontGL::getFontSansSerifHuge(), (buying ? "Buy it for " : "Send ") + money(mAmount) + "?", F32(note.mLeft + 24),
        F32(note.mTop - 38), ink, note.getWidth() - 48);
    write(LLFontGL::getFontSansSerif(), "It goes to " + payee() + " and can't be taken back.", F32(note.mLeft + 24),
        F32(note.mTop - 68), ink, note.getWidth() - 48);
    const S32 middle = note.getCenterX(), top = note.mBottom + 66;
    // While the note is still turning, its buttons are only printed on it.
    const size_t before = mHits.size();
    button(LLRect(note.mLeft + 24, top, middle - 5, top - 44), buying ? "Yes, buy it" : "Yes, send it", Look::Ink, true, 1.f, [this] { go(); });
    button(LLRect(middle + 5, top, note.mRight - 24, top - 44), "Go back", Look::InkQuiet, true, 1.f, [this] { turnBack(); });
    if (!live) mHits.resize(before);
}

void LLFloaterAeloPayBase::drawNote(const LLRect& note)
{
    if (mStage == Stage::Sent && mFly >= 1.f) return;
    Place place;
    if (mStage == Stage::Sent)
        place = fly(mFrom, F32(getLocalRect().getCenterX() - note.getCenterX()),
            F32(note.mTop + 14 + 18 + 22 + 8 + portrait - note.getCenterY()), mFly);
    else
    {
        // It is dealt onto the window, then follows your hand.
        const F32 rest = 1.f - llclamp(mArrive.value, 0.f, 1.f);
        place.x = mDragX.value;
        place.y = mDragY.value - 46.f * rest;
        place.degrees = 7.f * rest - mDragX.value / 40.f;
        place.scaleX = 1.f - .06f * rest;
        place.scaleY = place.scaleX * flipHeight(mFlip.value);
        place.alpha = AeloWindowMotion::smooth(1.f - rest * 1.2f);
    }
    if (place.alpha <= .01f) return;
    noteAlpha = place.alpha;
    {
        Turned turned(F32(note.getCenterX()), F32(note.getCenterY()), place);
        // A soft shadow that spreads as the note leaves the table.
        const F32 lift = llclamp(mDragY.value / 20.f, 0.f, 1.f);
        const S32 spread = 4 + ll_round(8.f * lift);
        for (S32 i = 1; i <= 3; ++i)
        {
            LLRect shade(note);
            shade.stretch(i * spread / 3);
            shade.translate(0, -spread / 2);
            const LLColor4 dark(0.f, 0.f, 0.f, .08f * place.alpha);
            AurexaProfileDraw::rounded(shade, 10.f + F32(i * spread) / 3.f, dark, dark);
        }
        if (backShown(mFlip.value)) drawBack(note, mStage == Stage::Check && mFlip.value > .97f);
        else drawFront(note);
    }
    noteAlpha = 1.f;
}

void LLFloaterAeloPayBase::drawWho(const LLRect& body)
{
    const auto c = AeloRPDraw::colors();
    const S32 cx = body.getCenterX(), cy = body.mTop - 14 - portrait;
    const F32 ring = llclamp(mRing.value, 0.f, 1.f);
    const S32 radius = portrait + (mBurst < 1.f ? ll_round(std::sin(3.14159265f * mBurst) * (1.f - mBurst) * 8.f) : 0);
    const LLRect circle(cx - radius, cy + radius, cx + radius, cy - radius);
    if (mBurst < 1.f)
    {
        // Received: one ring and a few sparks, then calm again.
        const F32 out = AeloMotion::easeOut(mBurst), left = 1.f - mBurst;
        LLRect wave(circle);
        wave.stretch(6 + ll_round(26.f * out));
        AurexaProfileDraw::ellipse(wave, c.accent % (.28f * left));
        for (S32 i = 0; i < 10; ++i)
        {
            const F32 angle = F32(i) * F_TWO_PI / 10.f + .3f, reach = 44.f + 34.f * out;
            const S32 x = cx + ll_round(std::cos(angle) * reach), y = cy + ll_round(std::sin(angle) * reach);
            const S32 size = llmax(1, ll_round(4.f * left));
            AurexaProfileDraw::ellipse(LLRect(x - size, y + size, x + size, y - size),
                rgb(papers[size_t(mInk + i) % papers.size()].tint, left));
        }
    }
    if (ring > .01f)
    {
        LLRect halo(circle);
        halo.stretch(5);
        const F32 corner = F32(halo.getWidth()) * (mWho.kind == Kind::Person ? .5f : .3f);
        AurexaProfileDraw::rounded(halo, corner, c.accent % ring, c.accent % ring);
        halo.stretch(-2);
        AurexaProfileDraw::rounded(halo, corner - 2.f, c.surface, c.surface);
    }
    drawPicture(circle, 1.f);
    const S32 y = cy - portrait - 8;
    write(LLFontGL::getFontSansSerifBig(), mWho.name, F32(cx), F32(y - 11), c.text, body.getWidth() - 40, LLFontGL::HCENTER);
    AeloRPDraw::text(mWho.under, cx, y - 31, c.muted, false, body.getWidth() - 40, 1, false);
}

void LLFloaterAeloPayBase::drawReceipt(const LLRect& body, const LLRect& note)
{
    const F32 shown = llclamp(mReceipt.value, 0.f, 1.f);
    if (shown <= .01f) return;
    const auto c = AeloRPDraw::colors();
    const S32 cx = note.getCenterX(), y = note.getCenterY() - ll_round((1.f - shown) * 10.f);
    write(face("AeloMoneySmall"), mPaidAmount > 0 ? money(mPaidAmount) : "Free", F32(cx), F32(y + 34), c.text % shown, note.getWidth(), LLFontGL::HCENTER);
    // What is known and no more: Second Life confirms by lowering the balance.
    std::string said, more;
    if (mConfirmedAt > 0.)
    {
        said = mVerb == "Buy" ? "It's yours" : mWho.kind == Kind::Thing ? "Paid to " + payee() : payee() + " has it";
        more = "You have " + money(S32(std::lround(mHave.value))) + " left";
    }
    else if (LLFrameTimer::getElapsedSeconds() - mSentAt < confirmSeconds) said = "Sending\xE2\x80\xA6";
    else
    {
        said = "Sent, but Second Life hasn't confirmed it";
        more = "Check your balance before paying again";
    }
    AeloRPDraw::text(said, cx, y - 2, c.text % shown, true, note.getWidth(), 1, false);
    AeloRPDraw::text(more, cx, y - 26, c.muted % shown, false, note.getWidth(), 1, false);

    if (shown < .3f) return;
    const bool again = mVerb == "Pay" && mConfirmedAt > 0.;
    const S32 bottom = body.mBottom + 16;
    button(LLRect(note.mLeft, bottom + buttonHeight, again ? cx - 5 : note.mRight, bottom), "Done", Look::Accent, true, shown,
        [this] { closeFloater(); });
    if (again)
        button(LLRect(cx + 5, bottom + buttonHeight, note.mRight, bottom), "Pay again", Look::Quiet, true, shown, [this]
        {
            const std::string words = message();
            mAmount = mPaidAmount;
            begin(Who(mWho));
            mMemoField->setText(words);
        });
}

void LLFloaterAeloPayBase::drawList(const LLRect& area, F32 alpha)
{
    const auto c = AeloRPDraw::colors();
    mListBox = area;
    AurexaProfileDraw::rounded(area, 10.f, c.text % (.05f * alpha), c.text % (.05f * alpha));
    constexpr S32 row = 30;
    LLRect inside(area);
    inside.stretch(-4);
    const S32 all = S32(mThings.size()) * row;
    mListScroll = llclamp(mListScroll, 0, llmax(0, all - inside.getHeight()));
    if (mThings.empty())
    {
        AeloRPDraw::text(mListEmpty, area.getCenterX(), area.getCenterY(), c.muted % alpha, false, area.getWidth() - 24, 1);
        return;
    }
    LLLocalClipRect clip(inside);
    S32 y = inside.mTop + mListScroll;
    for (const auto& thing : mThings)
    {
        if (y < inside.mBottom) break;
        if (y - row < inside.mTop)
        {
            const S32 middle = y - row / 2, rights = AeloRPDraw::textWidth(thing.rights, false);
            if (const auto image = LLUI::getUIImage(thing.icon))
                image->draw(LLRect(inside.mLeft + 8, middle + 8, inside.mLeft + 24, middle - 8), LLColor4::white % alpha);
            AeloRPDraw::text(thing.rights, inside.mRight - 10, middle, c.muted % alpha, false, rights + 4, 2);
            AeloRPDraw::text(thing.name, inside.mLeft + 32, middle, c.text % alpha, false, inside.getWidth() - 54 - rights);
        }
        y -= row;
    }
    if (alpha > .01f) scrollBar(inside, inside.mRight - 2, all - inside.getHeight(), mListScroll, c.text % alpha);
}

void LLFloaterAeloPayBase::drawForm(const LLRect& body, const LLRect& note, bool settled)
{
    const F32 form = llclamp(mForm.value, 0.f, 1.f);
    if (form <= .02f) return;
    const auto c = AeloRPDraw::colors();
    const size_t before = mHits.size();
    S32 top = note.mBottom - gap;
    if (!mQuick.empty())
    {
        const S32 count = S32(mQuick.size()), width = (note.getWidth() - 6 * (count - 1)) / count;
        for (S32 i = 0; i < count; ++i)
        {
            const S32 left = note.mLeft + i * (width + 6), amount = mQuick[size_t(i)];
            button(LLRect(left, top, left + width, top - chipHeight), grouped(amount), amount == mAmount ? Look::Accent : Look::Quiet,
                true, form, [this, amount] { setAmount(amount); });
        }
        top -= chipHeight + gap;
    }
    if (mFree)
    {
        AeloRPDraw::text("L$", note.mLeft + 4, top - chipHeight / 2, c.muted % form, true, 26, 0, false);
        top -= chipHeight + gap;
    }
    // From the bottom up: the hint, the button, then what you have.
    const bool known = mReady && !(mFree && mAmount <= 0), poor = known && mAmount > balance();
    const std::string label = !mReady ? mWaiting : !known ? "Pick an amount" : poor ? "Get " + money(mAmount - balance()) + " more" :
        mVerb == "Pay" ? "Pay " + money(mAmount) : mAmount > 0 ? "Buy for " + money(mAmount) : "Get it free";
    S32 bottom = body.mBottom + 14;
    AeloRPDraw::text("or slide the note up to " + payee(), note.getCenterX(), bottom + 8, c.muted % form, false, note.getWidth(), 1);
    bottom += 24;
    button(LLRect(note.mLeft, bottom + buttonHeight, note.mRight, bottom), label, Look::Accent, known && settled, form, [this] { go(); });
    bottom += buttonHeight + 16;
    AeloRPDraw::text("You have " + money(S32(std::lround(mHave.value))), note.mLeft, bottom, c.muted % form, false, 180, 0, false);
    if (known && !poor && mAmount > 0)
        AeloRPDraw::text(money(balance() - mAmount) + " after this", note.mRight, bottom, c.muted % form, false, 190, 2, false);
    bottom += 18;
    if (mListed)
    {
        if (!mTick.empty())
        {
            const LLRect box(note.mLeft, bottom + 22, note.mLeft + 22, bottom);
            const auto fill = (mTicked ? c.accent : c.text % .16f);
            AurexaProfileDraw::rounded(box, 6.f, fill % form, fill % form);
            if (mTicked) AeloRPDraw::icon("path:6,12.5 10.5,17 18.5,8", box, onAccent(c.accent) % form, 2.6f);
            AeloRPDraw::text(mTick, box.mRight + 10, box.getCenterY(), c.text % form, false, 300, 0, false);
            mHits.push_back({LLRect(box.mLeft, box.mTop, note.mRight, box.mBottom), [this] { mTicked = !mTicked; }});
            bottom += 22 + gap;
        }
        if (top - bottom > 40) drawList(LLRect(note.mLeft, top, note.mRight, bottom), form);
    }
    if (mStage != Stage::Write) mHits.resize(before); // fading away: nothing left to press
}

void LLFloaterAeloPayBase::advance(F32 seconds, F64 now, bool pointerInside)
{
    const bool reduced = AeloMotion::reduced();
    for (auto* drive : {&mArrive, &mFlip, &mReceipt, &mForm})
    {
        if (reduced) drive->snap(drive->target);
        else drive->step(seconds, 16.f);
    }
    mRoll.step(reduced ? 1.f : seconds);
    if (!mHeld)
    {
        AeloMotion::step(mDragX, 0.f, AeloMotion::Feel{420.f, 30.f});
        AeloMotion::step(mDragY, 0.f, AeloMotion::Feel{420.f, 30.f});
    }
    const bool reaching = mStage == Stage::Sent || (mHeld && mDragY.value > liftToPay);
    AeloMotion::step(mRing, reaching ? 1.f : 0.f, AeloMotion::snappy);
    if (mStage == Stage::Sent)
    {
        const bool flying = mFly < 1.f;
        mFly = reduced ? 1.f : llmin(1.f, mFly + seconds / .46f);
        if (flying && mFly >= 1.f && !reduced) mBurst = 0.f;
        if (mFly >= .8f) mReceipt.turn(1.f);
        // The money has gone once the balance is lower by that much.
        if (mConfirmedAt <= 0. && balance() <= mBalanceBefore - mPaidAmount) mConfirmedAt = now;
        // Done and not being looked at: the window puts itself away.
        if (mConfirmedAt > 0. && mFly >= 1.f)
        {
            if (mLeaveAt <= 0. || pointerInside) mLeaveAt = now + 2.5;
            else if (now > mLeaveAt) { mLeaveAt = now + 60.; closeFloater(); }
        }
    }
    mBurst = llmin(1.f, mBurst + seconds / .6f);
    if (mStage != Stage::Sent || mConfirmedAt > 0.)
    {
        const F32 target = F32(balance());
        AeloMotion::step(mHave, target, AeloMotion::gentle);
        if (std::abs(mHave.value - target) < .6f) mHave.snap(target);
    }
}

void LLFloaterAeloPayBase::drawFloaterContent()
{
    clearScrollBars();
    const F64 now = LLFrameTimer::getElapsedSeconds();
    S32 x = 0, y = 0;
    LLUI::getInstance()->getMousePositionLocal(this, &x, &y);
    layout();
    advance(AeloMotion::frameSeconds(), now, getLocalRect().pointInRect(x, y));
    mHits.clear();
    mListBox.set(0, 0, 0, 0);
    const LLRect body = AeloInventoryFrame::content(getLocalRect(), getHeaderHeight()), note(mNoteBox);
    drawWho(body);
    if (mStage == Stage::Sent) drawReceipt(body, note);
    drawForm(body, note, now - mOpened >= settleSeconds);
    drawNote(note);
}

bool LLFloaterAeloPayBase::handleMouseDown(S32 x, S32 y, MASK mask)
{
    if (isMinimized()) return LLFloater::handleMouseDown(x, y, mask);
    if (grabScrollBar(x, y)) return true;
    for (auto it = mHits.rbegin(); it != mHits.rend(); ++it)
        if (it->box.pointInRect(x, y))
        {
            const auto click = it->click;
            bringToFront(x, y);
            setFocus(true);
            click();
            return true;
        }
    if (mStage == Stage::Write && mNoteBox.pointInRect(x, y))
    {
        bringToFront(x, y);
        mHeld = true;
        mGrabX = x - ll_round(mDragX.value);
        mGrabY = y - ll_round(mDragY.value);
        gFocusMgr.setMouseCapture(this);
        return true;
    }
    return LLAeloScrollFloater::handleMouseDown(x, y, mask);
}

bool LLFloaterAeloPayBase::handleHover(S32 x, S32 y, MASK mask)
{
    if (isScrolling()) return LLAeloScrollFloater::handleHover(x, y, mask);
    if (mHeld && hasMouseCapture())
    {
        // Sideways and down it resists; up towards them it comes freely.
        const F32 rise = F32(y - mGrabY);
        mDragX.snap(llclamp(F32(x - mGrabX) * .6f, -70.f, 70.f));
        mDragY.snap(rise < 0.f ? llmax(-18.f, rise * .25f) : llmin(rise, 130.f));
        getWindow()->setCursor(UI_CURSOR_TOOLGRAB);
        return true;
    }
    for (const auto& hit : mHits)
        if (hit.box.pointInRect(x, y)) { getWindow()->setCursor(UI_CURSOR_HAND); return true; }
    return LLAeloScrollFloater::handleHover(x, y, mask);
}

bool LLFloaterAeloPayBase::handleMouseUp(S32 x, S32 y, MASK mask)
{
    if (mHeld && hasMouseCapture())
    {
        const bool given = mDragY.value > liftToPay;
        mHeld = false;
        gFocusMgr.setMouseCapture(nullptr);
        if (given) go();
        return true;
    }
    return LLAeloScrollFloater::handleMouseUp(x, y, mask);
}

void LLFloaterAeloPayBase::onMouseCaptureLost()
{
    mHeld = false; // the note springs back
    LLAeloScrollFloater::onMouseCaptureLost();
}

bool LLFloaterAeloPayBase::handleScrollWheel(S32 x, S32 y, S32 clicks)
{
    if (isScrolling()) return true;
    if (mListBox.pointInRect(x, y)) { mListScroll += clicks * 30; return true; }
    return LLFloater::handleScrollWheel(x, y, clicks);
}

bool LLFloaterAeloPayBase::handleKeyHere(KEY key, MASK mask)
{
    if (isScrolling()) return LLAeloScrollFloater::handleKeyHere(key, mask);
    if (mask == MASK_NONE && key == KEY_RETURN)
    {
        if (mStage == Stage::Sent) { if (mReceipt.value > .5f) closeFloater(); }
        else if (mEnterPays) go();
        return true;
    }
    if (mask == MASK_NONE && key == KEY_ESCAPE)
    {
        if (mStage == Stage::Check) turnBack();
        else closeFloater();
        return true;
    }
    return LLFloater::handleKeyHere(key, mask);
}
