/** Creator Mode over the world: names on the rack, clicks on the clothes and short messages. LGPL-2.1-only. */
#include "llviewerprecompiledheaders.h"
#include "llrpcreatorstage.h"
#include "llrpcreatorphotos.h"
#include "llrpcreatormode.h"
#include "llrpcreatorrack.h"
#include "llrpcreatorrackpolicy.h"
#include "llaurexacomponents.h"
#include "llaurexarlv.h"
#include "llfocusmgr.h"
#include "llinventorymodel.h"
#include "lllocalcliprect.h"
#include "llselectmgr.h"
#include "llviewercamera.h"
#include "llviewerinventory.h"
#include "llviewermenu.h"
#include "llviewerobject.h"
#include "llviewerwindow.h"
#include <algorithm>
#include <array>

using Rack = LLRPCreatorRack;
using Tab = LLRPCreatorPanel::Tab;

namespace
{
void fill(const LLRect& box, F32 radius, const LLColor4& colour) { AeloRPDraw::rounded(box, radius, colour, colour); }
}

void LLRPCreatorStage::say(const std::string& text)
{
    mText = text;
    mSaid = LLTimer::getElapsedSeconds();
}

bool LLRPCreatorStage::project(const LLVector3& agent, LLCoordGL& out) const
{
    LLCoordGL screen;
    if (!LLViewerCamera::getInstance()->projectPosAgentToScreen(agent, screen, false)) return false;
    screenPointToLocal(screen.mX, screen.mY, &out.mX, &out.mY);
    return true;
}

void LLRPCreatorStage::paint()
{
    if (mScreen.full())
    {
        const auto c = AeloRPDraw::colors();
        const auto& side = mScreen.areas().panel;
        const LLRect back(side.right - 168, side.top + 42, side.right, side.top + 10);
        RPCreatorDraw::glass(back, 99.f);
        AeloRPDraw::icon(AeloIcons::Icon::Back, LLRect(back.mLeft + 12, back.getCenterY() + 7, back.mLeft + 26, back.getCenterY() - 7), c.text);
        AeloRPDraw::text("Back to the rack", back.mLeft + 34, back.getCenterY(), c.text, true, 126);
        spot(back, "back", "Close all settings");
    }
    else if (Rack::instance().posing) {} // only the clothes
    else if (!mScreen.hand().empty()) hands();
    else if (!mScreen.panel().wall()) labels();
    message();
}

// Where everything stands, looked up ten times a second rather than every frame, and at once when the outfit itself changed.
void LLRPCreatorStage::read()
{
    const F64 now = LLTimer::getElapsedSeconds();
    auto& rack = Rack::instance();
    std::array<S32, 4> shape{-1, 0, 0, 0};
    if (rack.any()) shape = {rack.current(), S32(rack.now().rigs.size()), S32(rack.now().colours.size()), rack.now().built};
    if (shape == mShape && now - mRead < .1) return;
    mRead = now;
    mShape = shape;
    mLabels.clear();
    LLVector3 middle, half, at, body;
    if (!rack.any()) return;
    const auto& outfit = rack.now();
    const S32 rigs = S32(outfit.rigs.size()), colours = S32(outfit.colours.size());
    const LLVector3 across = rack.across();
    bool here = false;
    for (S32 i = 0; i < rigs && !here; ++i) for (S32 j = 0; j < colours && !here; ++j) here = rack.mesh(i, j) != nullptr;
    if (!here) return;
    if (!outfit.built)
    {
        for (S32 i = 0; i < rigs; ++i)
        {
            if (!rack.mesh(i, 0)) continue;
            rack.standing(i, 0, middle, half);
            if (rack.seenAt(middle + LLVector3(0.f, 0.f, half.mV[VZ] + .04f), at) && rack.seenAt(middle, body))
                mLabels.push_back({Label::Kind::Above, i, 0, at, body, outfit.rigs[i]});
        }
        return;
    }
    for (S32 j = 0; j < colours && colours > 1; ++j)
    {
        // The first rig is at the back, or on top, so its head is where a column's name goes.
        rack.standing(0, j, middle, half);
        if (rack.seenAt(middle + LLVector3(0.f, 0.f, half.mV[VZ] + .04f), at) && rack.seenAt(middle, body))
            mLabels.push_back({Label::Kind::Colour, 0, j, at, body, outfit.colours[j], rack.sample(outfit.colours[j])});
    }
    for (S32 i = 0; i < rigs && rigs > 1; ++i)
    {
        LLVector3 last, wide;
        rack.standing(i, 0, middle, half);
        rack.standing(i, colours - 1, last, wide);
        if (rack.seenAt(middle - across * (std::abs(across * half) + .08f), at) && rack.seenAt(last + across * (std::abs(across * wide) + .08f), body))
            mLabels.push_back({Label::Kind::Rig, i, 0, at, body, outfit.rigs[i], LLUUID(), "", half.mV[VZ]});
    }
    if (rack.busy()) return;
    const auto gone = rack.missing();
    const auto sizes = gone.empty() ? Rack::Sizes() : rack.sizes();
    for (const auto& [rig, colour] : gone)
        if (rack.seenAt(rack.place(rig, colour, sizes), at)) mLabels.push_back({Label::Kind::Make, rig, colour, at, at, outfit.rigs[rig] + " in " + outfit.colours[colour], LLUUID(), outfit.colours[colour]});
}

// Names that would lie on each other move apart, and each stays as close as it can to where it belongs.
// With too many colours for that they become dots, and a dot says its name when you point at it.
void LLRPCreatorStage::labels()
{
    read();
    mMake.clear();
    using Kind = Label::Kind;
    const auto c = AeloRPDraw::colors();
    const auto& panel = mScreen.panel();
    const auto& stage = mScreen.areas().stage;
    const auto* camera = LLViewerCamera::getInstance();
    const LLVector3 eye = camera->getOrigin();
    constexpr S32 high = 28, gap = 4, disc = 36;
    struct End { S32 x = 0, y = 0; bool cut = false; }; // one end of a row, or where the side of the view cuts it off
    struct Tag
    {
        const Label* label = nullptr;
        std::string id;
        S32 atX = 0, atY = 0, x = 0, y = 0, full = 0, wide = 0, tall = 0; // what it belongs to, its own middle, and how large it is
        F32 away = 0.f;
        bool on = false, left = true, pinned = false;
        std::array<End, 2> ends; // of a rig: where its row starts, and the other one
        LLRect box() const { return LLRect(x - wide / 2, y + tall / 2, x - wide / 2 + wide, y + tall / 2 - tall); }
    };
    const auto inside = [&](const LLVector3& place, LLCoordGL& at)
        { return project(place, at) && at.mX >= stage.left && at.mX <= stage.right && at.mY >= stage.bottom + high / 2 && at.mY <= stage.top - high / 2; };
    // One end of a row, or the place where it comes into view.
    const auto enters = [&](const LLVector3& from, const LLVector3& to, End& end)
    {
        constexpr S32 steps = 8;
        LLCoordGL at;
        S32 k = 0;
        while (k <= steps && !inside(from + (to - from) * (F32(k) / steps), at)) ++k;
        if (k > steps) return false;
        end = {at.mX, at.mY, k > 0};
        F32 out = F32(k - 1) / steps, in = F32(k) / steps;
        for (S32 i = 0; i < 6 && end.cut; ++i)
        {
            const F32 middle = (out + in) * .5f;
            if (!inside(from + (to - from) * middle, at)) { out = middle; continue; }
            in = middle;
            end.x = at.mX;
            end.y = at.mY;
        }
        return true;
    };
    // Seen from behind the rows run the other way. Along them it stays as it was.
    if (const F32 turned = Rack::instance().across() * camera->getLeftAxis(); std::abs(turned) > .12f) mFromLeft = turned < 0.f;
    std::vector<Tag> rigs, colours, above, plus;
    for (const auto& label : mLabels)
    {
        LLCoordGL at, other;
        Tag tag;
        tag.label = &label;
        tag.away = (label.at - eye).length();
        if (tag.away > 40.f) continue;
        tag.tall = high;
        tag.full = AeloRPDraw::textWidth(label.text, true) + (label.kind == Kind::Colour ? 40 : 24);
        const std::string key = std::to_string(label.rig) + "," + std::to_string(label.colour);
        if (label.kind == Kind::Rig)
        {
            // Along the middle of the row, or as close to it as you can see while you look closely at the top or the hem.
            const auto along = [&](F32 up)
            {
                const LLVector3 lift(0.f, 0.f, label.tall * up);
                return enters(label.at + lift, label.toward + lift, tag.ends[0]) && enters(label.toward + lift, label.at + lift, tag.ends[1]);
            };
            bool found = along(0.f);
            for (const F32 up : {.3f, -.3f, .6f, -.6f, .9f, -.9f})
            {
                if (found) break;
                if (!along(up)) continue;
                found = true;
                F32 in = up, out = up > 0.f ? up - .3f : up + .3f;
                for (S32 i = 0; i < 5; ++i) { const F32 middle = (in + out) * .5f; (along(middle) ? in : out) = middle; }
                along(in);
            }
            if (!found) continue;
            tag.id = "rig:" + key;
            tag.on = panel.only().count(label.rig) > 0;
            tag.wide = tag.full;
            rigs.push_back(std::move(tag));
            continue;
        }
        const bool seen = project(label.at, at), body = project(label.toward, other);
        if (!seen && !body) continue;
        if (label.kind == Kind::Make)
        {
            if (!seen) continue;
            tag.id = "make:" + key;
            tag.atX = at.mX;
            tag.atY = at.mY;
            tag.full = tag.tall = disc;
        }
        else
        {
            const bool colour = label.kind == Kind::Colour;
            tag.id = (colour ? "colour:" : "above:") + key;
            tag.on = colour && panel.tab() == Tab::Textures && panel.column() == label.colour;
            // While you look closely at the clothes their heads are out of view, so the names wait at the top edge.
            tag.pinned = !seen || at.mY + 20 + high / 2 > stage.top;
            tag.atX = seen ? at.mX : other.mX;
            tag.atY = tag.pinned ? stage.top - high / 2 - 20 : at.mY;
        }
        tag.wide = tag.full;
        tag.x = tag.atX;
        tag.y = label.kind == Kind::Make ? tag.atY : tag.atY + 20;
        if (tag.atX < stage.left || tag.atX > stage.right || tag.y - tag.tall / 2 < stage.bottom || tag.y + tag.tall / 2 > stage.top) continue;
        (label.kind == Kind::Colour ? colours : label.kind == Kind::Above ? above : plus).push_back(std::move(tag));
    }

    // Colours stand side by side.
    std::sort(colours.begin(), colours.end(), [](const Tag& a, const Tag& b) { return a.atX != b.atX ? a.atX < b.atX : a.label->colour < b.label->colour; });
    const auto sideBySide = [&](bool dots)
    {
        std::vector<F32> at, wide;
        for (auto& tag : colours)
        {
            tag.wide = dots && !tag.on ? high : tag.full;
            at.push_back(F32(llclamp(tag.atX, stage.left + tag.wide / 2, llmax(stage.left + tag.wide / 2, stage.right - tag.wide / 2))));
            wide.push_back(F32(tag.wide));
        }
        F32 most = 0.f, step = 1e6f;
        const auto places = RPCreatorRackPolicy::apart(at, wide, F32(gap));
        for (size_t i = 0; i < colours.size(); ++i)
        {
            colours[i].x = ll_round(places[i]);
            most = llmax(most, std::abs(places[i] - at[i]));
            if (i) step = llmin(step, at[i] - at[i - 1]);
        }
        // A name may stray almost halfway to the next column. Further than that it would seem to belong there.
        return most > llmax(12.f, step * .45f) * (mDots ? .8f : 1.f);
    };
    mDots = sideBySide(false);
    if (mDots) sideBySide(true);

    // Missing ones behind each other share one plus.
    for (auto it = plus.begin(); it != plus.end();)
    {
        const LLRPCreatorRack::Cell cell{it->label->rig, it->label->colour};
        const auto same = std::find_if(plus.begin(), it, [&](const Tag& tag) { return tag.box().overlaps(it->box()); });
        mMake[same->id].push_back(cell);
        it = same == it ? std::next(it) : plus.erase(it);
    }

    // Rigs stand in a list at one end of their rows, the back row on top. Gives how much room is missing there, below nothing when some is left.
    std::vector<LLRect> taken;
    for (const auto* list : {&colours, &plus}) for (const auto& tag : *list) taken.push_back(tag.box());
    const auto stand = [&](size_t end)
    {
        const bool left = mFromLeft == (end == 0);
        for (auto& tag : rigs) { tag.atX = tag.ends[end].x; tag.atY = tag.ends[end].y; tag.pinned = tag.ends[end].cut; tag.left = left; }
        std::sort(rigs.begin(), rigs.end(), [](const Tag& a, const Tag& b)
            { const S32 one = a.atY - a.label->rig * 4, two = b.atY - b.label->rig * 4; return one != two ? one > two : a.label->rig < b.label->rig; });
        const S32 pitch = llclamp((stage.top - stage.bottom) / S32(rigs.size()), 20, high + gap);
        std::vector<F32> at;
        for (auto& tag : rigs) { tag.tall = pitch - gap; at.push_back(F32(-tag.atY)); }
        const auto places = RPCreatorRackPolicy::apart(at, std::vector<F32>(rigs.size(), F32(pitch - gap)), F32(gap));
        const F32 half = F32(pitch - gap) * .5f, over = llmax(0.f, half - places.front() - F32(stage.top)), under = llmax(0.f, places.back() + half + F32(stage.bottom));
        S32 lack = stage.left - stage.right, lower = 0;
        for (size_t i = 0, first = 0; i < rigs.size(); ++i)
        {
            rigs[i].y = ll_round(-places[i] - over + under) - lower;
            if (i + 1 < rigs.size() && places[i + 1] - places[i] < F32(pitch) + .5f) continue;
            // Those that touch share one straight edge, clear of everything else that stands here.
            S32 edge = rigs[first].atX;
            for (size_t k = first; k <= i; ++k) edge = left ? llmin(edge, rigs[k].atX) : llmax(edge, rigs[k].atX);
            for (bool moved = true; moved;)
            {
                moved = false;
                for (size_t k = first; k <= i; ++k)
                {
                    auto& tag = rigs[k];
                    tag.x = left ? edge - gap - tag.wide / 2 : edge + gap + tag.wide / 2;
                    for (const auto& other : taken)
                        if (other.overlaps(tag.box())) { edge = left ? llmin(edge, other.mLeft) : llmax(edge, other.mRight); moved = true; }
                }
            }
            // At the side of the view they may have to stand on the clothes, but below the names of the colours.
            S32 sunk = 0;
            for (size_t k = first; k <= i; ++k)
            {
                auto& tag = rigs[k];
                lack = llmax(lack, left ? stage.left - tag.box().mLeft : tag.box().mRight - stage.right);
                tag.x = llclamp(tag.x, stage.left + tag.wide / 2, llmax(stage.left + tag.wide / 2, stage.right - tag.wide / 2));
                for (const auto& colour : colours) if (colour.box().overlaps(tag.box())) sunk = llmax(sunk, tag.box().mTop - colour.box().mBottom + gap);
            }
            for (size_t k = first; k <= i; ++k) rigs[k].y = llmax(rigs[k].y - sunk, stage.bottom + pitch / 2);
            lower += sunk;
            first = i + 1;
        }
        return lack;
    };
    if (!rigs.empty())
    {
        // Without room where the rows start they are named at the other end, and go back once there is plenty of it.
        mFar = stand(0) > (mFar ? -24 : 0) && stand(1) <= (mFar ? 0 : -24);
        if (!mFar) stand(0);
    }
    // A plus never lies under a name.
    plus.erase(std::remove_if(plus.begin(), plus.end(), [&](const Tag& tag)
    {
        LLRect middle(tag.box());
        middle.stretch(-8);
        for (const auto* list : {&colours, &rigs}) for (const auto& name : *list) if (name.box().overlaps(middle)) return true;
        return false;
    }), plus.end());

    // Before the rack is built each mesh carries its own name. One further back steps over the one in front of it.
    std::sort(above.begin(), above.end(), [](const Tag& a, const Tag& b) { return a.away < b.away; });
    taken.clear();
    for (auto it = above.begin(); it != above.end();)
    {
        const S32 first = it->y, step = (high + gap) * (it->pinned ? -1 : 1);
        bool fits = false;
        for (S32 level = 0; level < 8 && !fits; ++level)
        {
            it->y = first + level * step;
            const LLRect box = it->box();
            if (box.mTop > stage.top || box.mBottom < stage.bottom) break;
            fits = std::none_of(taken.begin(), taken.end(), [&](const LLRect& other) { return other.overlaps(box); });
            if (fits) taken.push_back(box);
        }
        it = fits ? std::next(it) : above.erase(it);
    }

    S32 order = 0;
    const auto show = [&](const Tag& tag)
    {
        const auto& label = *tag.label;
        const bool make = label.kind == Kind::Make, colour = label.kind == Kind::Colour;
        // Only the way it had to step aside is eased, so a name stays with its mesh while the camera moves.
        // One that changes ends appears there instead of flying across the clothes.
        const std::string key = tag.id + (label.kind == Kind::Rig && mFar ? ">" : "");
        const LLRect way = glide("tag" + key, LLRect(tag.x - tag.atX, tag.y - tag.atY, tag.wide, 0));
        const S32 wide = way.mRight, x = tag.atX + way.mLeft, y = tag.atY + way.mTop;
        const LLRect whole(x - wide / 2, y + tag.tall / 2, x - wide / 2 + wide, y + tag.tall / 2 - tag.tall);
        const F32 light = hover(tag.id), here = arrive(key, order++), chosen = ease("on" + tag.id, tag.on ? 1.f : 0.f);
        // A dot opens from its middle, and its neighbours stay where they are.
        const S32 shown = wide + ll_round(F32(llmax(0, tag.full - wide)) * light);
        LLRect box(x - shown / 2, whole.mTop, x - shown / 2 + shown, whole.mBottom);
        if (box.mLeft < stage.left) box.translate(llmin(stage.left - box.mLeft, whole.mLeft - box.mLeft), 0);
        if (box.mRight > stage.right) box.translate(llmax(stage.right - box.mRight, whole.mRight - box.mRight), 0);
        const LLRect full(box);
        // A fine line to what it names, once it had to step aside.
        if (label.kind == Kind::Rig && !tag.pinned && (std::abs(tag.y - tag.atY) > 8 || std::abs((tag.left ? tag.x + tag.wide / 2 : tag.x - tag.wide / 2) - tag.atX) > 12))
            RPCreatorDraw::line(F32(tag.left ? whole.mRight + 2 : whole.mLeft - 2), F32(y), F32(tag.atX), F32(tag.atY), 1.f, c.text % (.28f * here));
        else if (label.kind == Kind::Above && std::abs(tag.y - tag.atY) > 24 && !tag.pinned)
            RPCreatorDraw::line(F32(x), F32(whole.mBottom - 1), F32(tag.atX), F32(tag.atY + 2), 1.f, c.text % (.28f * here));
        // It gives a little when you press it.
        box = give(box, tag.id);
        if (here < 1.f) box.stretch(-ll_round((1.f - here) * F32(box.getWidth()) * .18f), -ll_round((1.f - here) * 5.f));
        if (chosen < .99f)
        {
            RPCreatorDraw::glass(box, 99.f);
            if (light > .01f) fill(box, 99.f, c.text % (.12f * light));
        }
        if (chosen > .01f) fill(box, 99.f, RPCreatorDraw::chosen() % chosen);
        const LLColor4 ink = AurexaProfileDraw::mix(c.text, RPCreatorDraw::chosenInk(), chosen) % here;
        if (make)
        {
            AeloRPDraw::icon(std::string("path:12,5 12,19|5,12 19,12"), LLRect(box.getCenterX() - 9, box.getCenterY() + 9, box.getCenterX() + 9, box.getCenterY() - 9), ink, 2.f);
            const auto& cells = mMake[tag.id];
            const bool alike = std::all_of(cells.begin(), cells.end(), [&](const LLRPCreatorRack::Cell& cell) { return cell.second == label.colour; });
            spot(whole, tag.id, "Make " + (cells.size() < 2 ? label.text : alike ? label.shade + " for " + std::to_string(cells.size()) + " rigs"
                : std::to_string(cells.size()) + " copies"));
            return;
        }
        const F32 named = !colour ? 1.f : AeloMotion::clamp01(F32(shown - high) / F32(llmax(1, tag.full - high)));
        if (colour)
        {
            const S32 start = full.mLeft + ll_round(AeloMotion::mix(8.f, 11.f, named));
            const LLRect dot(start, full.getCenterY() + 6, start + 12, full.getCenterY() - 6);
            AurexaProfileDraw::ellipse(dot, ink % .4f);
            LLRect inner(dot);
            inner.stretch(-1);
            if (auto* picture = RPCreatorDraw::picture(label.picture, 32)) AeloRPDraw::rounded(inner, 5.f, LLColor4::white % here, LLColor4::white % here, picture);
        }
        if (named > .35f)
        {
            LLLocalClipRect clip(full);
            AeloRPDraw::text(label.text, full.mLeft + (colour ? 29 : 12), full.getCenterY(), ink % ((named - .35f) / .65f), true, tag.full - (colour ? 34 : 14));
        }
        if (label.kind == Kind::Above) cover(whole);
        else spot(whole, tag.id, colour ? mDots && !tag.on ? "Pick the whole colour, " + label.text : "Pick the whole colour" : tag.on ? "Back to all rigs" : "Change only " + label.text);
    };
    for (auto it = above.rbegin(); it != above.rend(); ++it) show(*it);
    for (const auto& tag : plus) show(tag);
    for (const auto& tag : rigs) show(tag);
    // The one you point at lies on top.
    for (const auto& tag : colours) if (over() != tag.id) show(tag);
    for (const auto& tag : colours) if (over() == tag.id) show(tag);
}

// Moving things yourself: the viewer's own arrows, rings and handles.
void LLRPCreatorStage::hands()
{
    const auto c = AeloRPDraw::colors();
    const auto& stage = mScreen.areas().stage;
    const std::array<const char*, 4> ids{"move", "rotate", "scale", "done"}, names{"Move", "Turn", "Size", "Done"};
    const S32 each = 74, middle = (stage.left + stage.right) / 2;
    const LLRect box(middle - 2 * each - 4, stage.bottom + 46, middle + 2 * each + 4, stage.bottom + 4);
    RPCreatorDraw::glass(box, 99.f);
    cover(box);
    // The light slides to the one you pick.
    for (S32 i = 0; i < 3; ++i)
        if (mScreen.hand() == ids[i])
            fill(glide("hand", LLRect(box.mLeft + 4 + i * each, box.mTop - 4, box.mLeft + 4 + (i + 1) * each, box.mBottom + 4)), 99.f, RPCreatorDraw::chosen());
    for (S32 i = 0; i < 4; ++i)
    {
        const LLRect key(box.mLeft + 4 + i * each, box.mTop - 4, box.mLeft + 4 + (i + 1) * each, box.mBottom + 4);
        const std::string id = std::string("hand:") + ids[i];
        const bool on = mScreen.hand() == ids[i];
        const F32 light = hover(id), chosen = ease("on" + id, on ? 1.f : 0.f);
        if (!on && light > .01f) fill(give(key, id), 99.f, c.text % (.12f * light));
        AeloRPDraw::text(names[i], key.getCenterX(), key.getCenterY(),
            AurexaProfileDraw::mix(AurexaProfileDraw::mix(c.muted, c.text, i == 3 ? 1.f : light), RPCreatorDraw::chosenInk(), chosen), on || i == 3, each - 8, 1);
        spot(key, id, i == 3 ? "Go back to picking by click" : "");
    }
}

void LLRPCreatorStage::message()
{
    const F64 age = LLTimer::getElapsedSeconds() - mSaid;
    const bool fresh = !mText.empty() && age < 2.5 + .045 * F64(mText.size());
    const auto& photos = LLRPCreatorPhotos::instance();
    const std::string working = photos.busy() ? photos.progress() + " \xC2\xB7 Esc stops" : photos.saving() ? photos.progress() : Rack::instance().progress();
    const F32 shown = ease("say", fresh || !working.empty() ? 1.f : 0.f);
    if (shown < .01f) return;
    // While something runs, its progress takes over once you have read the news.
    static std::string text, kind;
    const bool news = fresh && (working.empty() || age < 2.2);
    if (news) text = mText; else if (!working.empty()) text = working;
    // Counting up is the same message; anything else is a new one.
    kind.clear();
    for (const char letter : text) if (letter < '0' || letter > '9') kind += letter;
    const auto c = AeloRPDraw::colors();
    const auto& stage = mScreen.areas().stage;
    const S32 room = stage.right - stage.left - 20;
    const S32 wide = llmin(room, AeloRPDraw::textWidth(text, true) + 44), middle = (stage.left + stage.right) / 2;
    const S32 y = stage.bottom + (mScreen.hand().empty() ? 26 : 76) - ll_round((1.f - shown) * 8.f);
    // It makes itself as wide as it needs to be, and the words follow.
    const S32 half = ll_round(F32(glide("say", LLRect(0, 1, wide, 0)).getWidth()) * .5f);
    const LLRect box(middle - half, y + 20, middle + half, y - 20);
    LLColor4 body = c.surface;
    body.mV[VALPHA] = .95f * shown;
    fill(box, 20.f, c.text % (.18f * shown));
    LLRect face(box);
    face.stretch(-1);
    fill(face, 19.f, body);
    const bool going = !news && !working.empty();
    const F32 here = arrive("say" + kind), busy = ease("saybusy", going ? 1.f : 0.f);
    LLLocalClipRect clip(box);
    AeloRPDraw::text(text, middle, y + ll_round((1.f - here) * -6.f) + ll_round(busy * 3.f), c.text % (shown * here), true, wide - 24, 1);
    if (busy > .01f) RPCreatorDraw::bar(LLRect(box.mLeft + 22, box.mBottom + 9, box.mRight - 22, box.mBottom + 6), photos.busy() ? ease("shots", photos.share()) : -1.f, c.accent % (shown * busy));
}

void LLRPCreatorStage::press(const std::string& id)
{
    auto& panel = mScreen.panel();
    const auto after = [&](const char* start) { return id.rfind(start, 0) == 0; };
    const size_t colon = id.find(':'), comma = id.find(',');
    const S32 rig = colon == std::string::npos ? 0 : S32(std::strtol(id.c_str() + colon + 1, nullptr, 10));
    const S32 colour = comma == std::string::npos ? 0 : S32(std::strtol(id.c_str() + comma + 1, nullptr, 10));
    if (id == "back") mScreen.setFull(false);
    else if (id == "hand:done") mScreen.setHand("");
    else if (after("hand:")) mScreen.setHand(id.substr(5));
    else if (after("colour:")) panel.chooseColour(colour);
    else if (after("rig:")) panel.chooseRig(rig);
    else if (after("make:"))
    {
        const auto found = mMake.find(id);
        Rack::instance().make(found != mMake.end() ? found->second : std::vector<Rack::Cell>{{rig, colour}});
    }
}

// A plain click on your own things picks them. The ground, people, other
// people's things and every Alt click stay with the viewer.
bool LLRPCreatorStage::pick(S32 x, S32 y, MASK mask, bool closer)
{
    if (mScreen.full() || (mask & MASK_ALT)) return false;
    if (Rack::instance().posing) { gFocusMgr.setMouseCapture(this); return true; } // nothing else is there to click now
    if (!mScreen.hand().empty()) return false;
    S32 sx = 0, sy = 0;
    localPointToScreen(x, y, &sx, &sy);
    const LLPickInfo info = gViewerWindow->pickImmediate(sx, sy, false);
    LLPointer<LLViewerObject> part = info.getObject();
    if (part.isNull() || part->isDead() || part->isAvatar() || part->isAttachment() || !part->getVolume() || !part->permModify()) return false;
    // Keep the release too, so the viewer never sees half a click.
    gFocusMgr.setMouseCapture(this);
    if (AurexaRLV::blocked("edit")) { RPCreatorMode::notify("Editing is restricted by RLV."); return true; }
    auto& rack = Rack::instance();
    auto& panel = mScreen.panel();
    auto& select = LLSelectMgr::instance();
    auto* root = part->getRootEdit();
    S32 rig = 0, colour = 0, surface = 0;
    const bool own = !panel.wall() && rack.locate(part.get(), info.mObjectFace, rig, colour, surface);
    const bool picked = select.getSelection()->findNode(root) != nullptr;
    if (own || (rack.any() && panel.tab() == Tab::Pack))
    {
        if (!picked || select.getSelection()->getRootObjectCount() != 1)
        {
            select.deselectAll();
            select.selectObjectAndFamily(root, true);
        }
        if (own) panel.choose(surface, colour, (mask & (MASK_CONTROL | MASK_SHIFT)) != 0);
    }
    // A double click never throws away the rest of what you picked.
    else if (!picked) select.selectObjectAndFamily(root, true);
    else if (!closer) select.deselectObjectAndFamily(root, true);
    if (closer && own) handle_look_at_selection(LLSD("zoom"));
    return true;
}

bool LLRPCreatorStage::handleMouseDown(S32 x, S32 y, MASK mask)
{
    return LLRPCreatorPane::handleMouseDown(x, y, mask) || pick(x, y, mask, false);
}

bool LLRPCreatorStage::handleDoubleClick(S32 x, S32 y, MASK mask)
{
    return LLRPCreatorPane::handleDoubleClick(x, y, mask) || pick(x, y, mask, true);
}

bool LLRPCreatorStage::handleDragAndDrop(S32 x, S32 y, MASK mask, bool drop, EDragAndDropType type, void* data,
                                         EAcceptance* accept, std::string& tooltip)
{
    auto& rack = Rack::instance();
    auto& panel = mScreen.panel();
    const auto* item = type == DAD_TEXTURE || type == DAD_MATERIAL ? static_cast<LLInventoryItem*>(data) : nullptr;
    if (!item || mScreen.full() || !rack.any() || panel.wall() || !gInventory.getItem(item->getUUID())) return false;
    const F64 now = LLTimer::getElapsedSeconds();
    if (drop || now - mHeldAt > .06)
    {
        mHeldAt = now;
        S32 sx = 0, sy = 0;
        localPointToScreen(x, y, &sx, &sy);
        const LLPickInfo info = gViewerWindow->pickImmediate(sx, sy, false);
        LLPointer<LLViewerObject> part = info.getObject();
        mHeld = part.notNull() && !part->isDead() && !part->isAvatar() && rack.locate(part.get(), info.mObjectFace, mHeldRig, mHeldColour, mHeldPart);
    }
    // Anything that isn't on the rack takes a texture the usual way.
    if (!mHeld) return false;
    const LLRPCreatorPanel::Cells cells{{mHeldPart, mHeldColour}};
    const Rack::Rigs rigs = mask & MASK_SHIFT ? Rack::Rigs{mHeldRig} : panel.only();
    *accept = ACCEPT_YES_COPY_SINGLE;
    tooltip = panel.describe(cells) + (rack.now().rigs.size() == 1 ? "" : ", " + rack.who(rigs));
    if (!drop) { panel.tryOn(item->getUUID(), cells, rigs); return true; }
    panel.choose(mHeldPart, mHeldColour, false);
    rack.put(item->getUUID(), cells, rigs);
    return true;
}
