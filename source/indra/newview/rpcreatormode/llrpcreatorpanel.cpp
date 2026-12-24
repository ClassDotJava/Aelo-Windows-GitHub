/** Creator Mode's one panel: textures, names, arranging, packing and every other tool. LGPL-2.1-only. */
#include "llviewerprecompiledheaders.h"
#include "llrpcreatorpanel.h"
#include "llrpcreatorborrow.h"
#include "llrpcreatorlibrary.h"
#include "llrpcreatormode.h"
#include "llrpcreatorphotos.h"
#include "llaurexacomponents.h"
#include "llaurexarlv.h"
#include "llcolorswatch.h"
#include "lldbstrings.h"
#include "llenvironment.h"
#include "llfloaterbuycurrency.h"
#include "llfocusmgr.h"
#include "llframetimer.h"
#include "llinventorymodel.h"
#include "llkeyboard.h"
#include "lllineeditor.h"
#include "lllocalcliprect.h"
#include "llparcel.h"
#include "llselectmgr.h"
#include "lltooldraganddrop.h"
#include "llviewerassettype.h"
#include "llviewercontrol.h"
#include "llaelolodpolicy.h"
#include "llviewerinventory.h"
#include "llviewerparcelmgr.h"
#include "llviewertexture.h"
#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdlib>

using namespace RPCreator;
using Rack = LLRPCreatorRack;
using Upload = LLRPCreatorUpload;
using Photos = LLRPCreatorPhotos;
namespace UploadPolicy = RPCreatorUploadPolicy;

namespace
{
constexpr S32 kPad = 18, kHead = 108, kFoot = 44;
const char* const kUndo = "path:9,5 4,10 9,15|4,10 14,10 17.5,11 19.5,13.6 19.5,16 18,18.6 15,20";
const char* const kDown = "path:6,9 12,15 18,9";
const char* const kTick = "path:5,12.5 9.5,17 19,7";
const char* const kPlus = "path:12,5 12,19|5,12 19,12";
const char* const kDash = "path:7,12 17,12";
const char* const kGroup = "path:4,8 4,4 8,4|16,4 20,4 20,8|20,16 20,20 16,20|8,20 4,20 4,16|9,9 15,9 15,15 9,15 9,9";
// Left, centre, right, tops, middles, bottoms.
const std::array<const char*, 6> kLines{
    "path:4,4 4,20|8,7 20,7 20,11 8,11 8,7|8,14 15,14 15,18 8,18 8,14",
    "path:12,3 12,21|5,7 19,7 19,11 5,11 5,7|8,14 16,14 16,18 8,18 8,14",
    "path:20,4 20,20|4,7 16,7 16,11 4,11 4,7|9,14 16,14 16,18 9,18 9,14",
    "path:4,4 20,4|7,8 11,8 11,20 7,20 7,8|14,8 18,8 18,15 14,15 14,8",
    "path:3,12 21,12|7,5 11,5 11,19 7,19 7,5|14,8 18,8 18,16 14,16 14,8",
    "path:4,20 20,20|7,4 11,4 11,16 7,16 7,4|14,9 18,9 18,16 14,16 14,9"};

const std::array<LLColor4, 7>& tints()
{
    static const std::array<LLColor4, 7> list{{LLColor4(1.f, 1.f, 1.f, 1.f), LLColor4(.95f, .77f, .79f, 1.f), LLColor4(.96f, .85f, .66f, 1.f),
        LLColor4(.74f, .84f, .71f, 1.f), LLColor4(.71f, .77f, .95f, 1.f), LLColor4(.83f, .74f, .94f, 1.f), LLColor4(.55f, .55f, .58f, 1.f)}};
    return list;
}

struct Entry { const char* id; const char* label; const char* words; AeloIcons::Icon icon; };
constexpr std::array entries{
    Entry{"create", "Make a new shape", "prim box create rez", AeloIcons::Icon::Build},
    Entry{"select", "All settings", "inspector edit studio object", AeloIcons::Icon::Sliders},
    Entry{"move", "Move, turn or size by hand", "position arrows rotate rings scale stretch", AeloIcons::Icon::Move},
    Entry{"link", "Link together", "linkset join", AeloIcons::Icon::Groups},
    Entry{"unlink", "Unlink", "linkset separate", AeloIcons::Icon::People},
    Entry{"material", "Materials", "pbr gltf normal specular", AeloIcons::Icon::Material},
    Entry{"texture", "Texture settings", "repeats offset uv", AeloIcons::Icon::Image},
    Entry{"face", "Pick faces one by one", "select face", AeloIcons::Icon::Mesh},
    Entry{"position", "Exact position and size", "numbers coordinates", AeloIcons::Icon::Labels},
    Entry{"surface", "Place on a surface", "snap wall floor align", AeloIcons::Icon::Placement},
    Entry{"content", "Contents and scripts", "script notecard inside", AeloIcons::Icon::Script},
    Entry{"permissions", "Permissions and sale", "copy modify transfer price group", AeloIcons::Icon::Shield},
    Entry{"features", "Lights, flexi and physics", "features light flexible", AeloIcons::Icon::Sparkles},
    Entry{"away", "Take into inventory", "put away remove", AeloIcons::Icon::Folder},
    Entry{"upload", "Upload meshes and pictures", "texture image import dae glb gltf png bulk", AeloIcons::Icon::Upload},
    Entry{"mesh", "Full mesh uploader", "detail levels lod physics weights dae import", AeloIcons::Icon::BulkUpload},
    Entry{"rig", "Rig preview", "clothing avatar weights", AeloIcons::Icon::Skeleton},
    Entry{"packaging", "Packaging helper", "product store", AeloIcons::Icon::Package},
    Entry{"photo", "Photo Studio", "product picture camera", AeloIcons::Icon::Photo},
    Entry{"notes", "Project notes", "write remember", AeloIcons::Icon::Document},
    Entry{"wells", "Notifications", "messages alerts", AeloIcons::Icon::Bell},
    Entry{"setup", "Creator setup", "what do you make", AeloIcons::Icon::Settings},
    Entry{"classic", "Classic Edit", "old build floater", AeloIcons::Icon::Layout}};

bool matches(const Entry& entry, std::string query)
{
    std::string all = std::string(entry.label) + " " + entry.words;
    LLStringUtil::toLower(all);
    LLStringUtil::toLower(query);
    return query.empty() || all.find(query) != std::string::npos;
}

bool begins(const std::string& text, const char* start) { return text.rfind(start, 0) == 0; }
S32 number(const std::string& text, size_t from)
{
    return from < text.size() ? S32(std::strtol(text.c_str() + from, nullptr, 10)) : -1;
}
std::string lowered(std::string text) { LLStringUtil::toLower(text); return text; }
LLColor4 faded(const LLColor4& colour, F32 alpha) { return LLColor4(colour.mV[VRED], colour.mV[VGREEN], colour.mV[VBLUE], alpha); }
void fill(const LLRect& box, F32 radius, const LLColor4& colour) { AeloRPDraw::rounded(box, radius, colour, colour); }

// Names that only differ by their number keep it when there is little room.
std::string columnName(const std::string& name, S32 room, bool bold)
{
    return !name.empty() && std::isdigit(static_cast<unsigned char>(name.back())) ? RPCreatorDraw::fitted(name, room, bold) : name;
}
// The first column is as wide as its names need, as long as the squares keep enough room.
S32 firstColumn(const std::vector<std::string>& names, S32 least, S32 across)
{
    S32 wide = least;
    for (const auto& name : names) wide = llmax(wide, AeloRPDraw::textWidth(name, false) + 10);
    return llmin(wide, across > 5 ? least : across > 3 ? least + 20 : least + 44);
}

void dashed(const LLRect& box, const LLColor4& colour)
{
    for (S32 x = box.mLeft + 6; x < box.mRight - 6; x += 8)
        for (const S32 y : {box.mTop, box.mBottom})
            RPCreatorDraw::line(F32(x), F32(y), F32(llmin(x + 4, box.mRight - 6)), F32(y), 1.2f, colour);
    for (S32 y = box.mBottom + 6; y < box.mTop - 6; y += 8)
        for (const S32 x : {box.mLeft, box.mRight})
            RPCreatorDraw::line(F32(x), F32(y), F32(x), F32(llmin(y + 4, box.mTop - 6)), 1.2f, colour);
}

// A ring round what is chosen, with a thin gap so it reads on any texture.
void ring(const LLRect& box, F32 radius, const LLColor4& colour)
{
    LLRect outer(box), gap(box);
    outer.stretch(4);
    gap.stretch(2);
    fill(outer, radius + 4.f, colour);
    fill(gap, radius + 2.f, faded(AeloRPDraw::colors().surface, 1.f));
}

// ---- the borrowed sky
struct SavedSky
{
    bool kept = false;
    LLEnvironment::EnvSelection_t chosen = LLEnvironment::ENV_NONE;
    LLSettingsSky::ptr_t sky;
    LLSettingsWater::ptr_t water;
    LLSettingsDay::ptr_t day;
    LLSettingsDay::Seconds length, offset;
};
SavedSky savedSky;
RPCreatorSky::Look skyLook = RPCreatorSky::Look::AsItIs;
}

RPCreatorSky::Look RPCreatorSky::now() { return skyLook; }

void RPCreatorSky::show(Look look)
{
    Photos::instance().stop(); // it has a light of its own, and that goes first
    if (look == skyLook) return;
    if (look == Look::AsItIs) { restore(); return; }
    if (AurexaRLV::blocked("setenv")) { RPCreatorMode::notify("Changing the light is restricted by RLV."); return; }
    auto& env = LLEnvironment::instance();
    if (!savedSky.kept)
    {
        savedSky.kept = true;
        savedSky.chosen = env.getSelectedEnvironment();
        savedSky.sky = env.getEnvironmentFixedSky(LLEnvironment::ENV_LOCAL);
        savedSky.water = env.getEnvironmentFixedWater(LLEnvironment::ENV_LOCAL);
        savedSky.day = env.getEnvironmentDay(LLEnvironment::ENV_LOCAL);
        savedSky.length = env.getEnvironmentDayLength(LLEnvironment::ENV_LOCAL);
        savedSky.offset = env.getEnvironmentDayOffset(LLEnvironment::ENV_LOCAL);
    }
    env.setEnvironment(LLEnvironment::ENV_LOCAL,
        look == Look::Daylight ? LLEnvironment::KNOWN_SKY_MIDDAY : LLEnvironment::KNOWN_SKY_MIDNIGHT, LLEnvironment::TRANSITION_INSTANT);
    env.setSelectedEnvironment(LLEnvironment::ENV_LOCAL, LLEnvironment::TRANSITION_INSTANT);
    skyLook = look;
}

void RPCreatorSky::restore()
{
    skyLook = Look::AsItIs;
    if (!savedSky.kept) return;
    const SavedSky saved = savedSky;
    savedSky = SavedSky();
    if (!LLEnvironment::instanceExists()) return;
    auto& env = LLEnvironment::instance();
    env.clearEnvironment(LLEnvironment::ENV_LOCAL);
    if (saved.day) env.setEnvironment(LLEnvironment::ENV_LOCAL, saved.day, saved.length, saved.offset);
    else if (saved.sky || saved.water) env.setEnvironment(LLEnvironment::ENV_LOCAL, saved.sky, saved.water);
    env.setSelectedEnvironment(saved.chosen, LLEnvironment::TRANSITION_INSTANT);
}

namespace
{
struct FlatKept
{
    const char* key;
    F64 flat;
    LLSD before;
};
std::vector<FlatKept> flatKept;
bool flatShown = false;

// Not saved: it sits above your own value and never replaces it, so a
// viewer that stops for any reason starts again with your graphics.
void flatten(const char* key, F64 flat)
{
    auto control = gSavedSettings.getControl(key);
    if (control.isNull() || control->getValue().asReal() == flat) return;
    flatKept.push_back({key, flat, control->getValue()});
    if (control->isType(TYPE_BOOLEAN)) control->setValue(LLSD(flat != 0.), false);
    else if (control->isType(TYPE_F32)) control->setValue(LLSD(flat), false);
    else control->setValue(LLSD(S32(flat)), false);
}
}

bool RPCreatorFlat::on() { return gSavedSettings.getBOOL("AeloCreatorFlatWorld"); }

void RPCreatorFlat::keep()
{
    static LLCachedControl<bool> wanted(gSavedSettings, "AeloCreatorFlatWorld", false);
    if (bool(wanted) == flatShown) return;
    if (!wanted) { restore(); return; }
    flatShown = true;
    // What the viewer lays over the plain picture of the world.
    for (const char* key : {"RenderShadowDetail", "RenderDeferredSSAO", "RenderDepthOfField", "RenderGlow", "RenderScreenSpaceReflections"})
        flatten(key, 0.);
    // And what Aelo adds: bloom, grading, sparkles, glints and the photo effects.
    for (const char* key : {"AeloBloom", "AurexaGraphicsEnabled", "AurexaSparkleEnabled", "AurexaDiamondGlints", "AeloDiamondSparkle",
                            "AeloMaterialGlints", "AeloRayTracing", "AeloLightingPreview", "AurexaEffectsVignette", "AurexaEffectsGrain",
                            "AurexaEffectsChromatic", "AurexaEffectsVibrance", "AurexaEffectsFade", "AurexaEffectsLUTStrength",
                            "AurexaEffectsBlackPoint"})
        flatten(key, 0.);
    flatten("AurexaEffectsWhitePoint", 1.);
    flatten("AurexaEffectsGamma", 1.);
}

void RPCreatorFlat::restore()
{
    flatShown = false;
    for (auto it = flatKept.rbegin(); it != flatKept.rend(); ++it)
    {
        auto control = gSavedSettings.getControl(it->key);
        // What you changed yourself in the meantime stays as you set it.
        if (control.notNull() && control->getValue().asReal() == it->flat) control->setValue(it->before, false);
    }
    flatKept.clear();
}

// ---------------------------------------------------------------- setting up

void LLRPCreatorPanel::build()
{
    // One text field, put wherever you are typing.
    LLLineEditor::Params params;
    params.name("creator_type");
    params.commit_on_focus_lost(false);
    params.revert_on_esc(true);
    params.max_length.bytes(DB_INV_ITEM_NAME_STR_LEN);
    mType = LLUICtrlFactory::create<LLLineEditor>(params);
    mType->setVisible(false);
    mType->setCommitCallback([this](LLUICtrl*, const LLSD&)
    {
        if (mTyping == "tool")
        {
            // Enter runs the first match.
            for (const auto& entry : entries)
                if (!mTool.empty() && matches(entry, mTool)) { press(std::string("tool:") + entry.id); return; }
            return;
        }
        finishTyping(true);
    });
    mType->setKeystrokeCallback([this](LLLineEditor* editor, void*) { if (!mTyping.empty()) live(mTyping, editor->getText()); }, nullptr);
    mType->setFocusLostCallback([this](LLFocusableElement*) { finishTyping(true); });
    addChild(mType);
    // Only opens the viewer's own colour picker; the panel draws the dot.
    LLColorSwatchCtrl::Params swatch;
    swatch.name("creator_tint");
    swatch.rect(LLRect(0, 24, 24, 0));
    swatch.can_apply_immediately(true);
    mPicker = LLUICtrlFactory::create<LLColorSwatchCtrl>(swatch);
    mPicker->setVisible(false);
    const auto tint = [this](LLUICtrl*, const LLSD&) { Rack::instance().setTint(mCells, mRigs, mPicker->get()); };
    mPicker->setCommitCallback(tint);
    mPicker->setOnCancelCallback(tint);
    addChild(mPicker);
}

S32 LLRPCreatorPanel::left() const { return kPad; }
S32 LLRPCreatorPanel::right() const { return width() - kPad; }

void LLRPCreatorPanel::show(Tab tab)
{
    if (tab == mTab && mOpen == Open::None) return;
    finishTyping(true);
    // The next page comes from the side it is on.
    const S32 step = mOpen == Open::None ? S32(tab) - S32(mTab) : 0;
    turn(step > 0 ? 44 : step < 0 ? -44 : 0, step ? 0 : 18);
    mTab = tab;
    mOpen = Open::None;
    mRowsAt = 0.;
    resetScroll();
}

void LLRPCreatorPanel::show(Open open)
{
    if (open == mOpen) return;
    finishTyping(true);
    turn(0, open == Open::None || open == Open::Outfits ? 18 : -18);
    mOpen = open;
    mTool.clear();
    resetScroll();
}

void LLRPCreatorPanel::tidy()
{
    auto& rack = Rack::instance();
    const std::string id = rack.any() ? rack.now().id : std::string();
    if (id != mOutfit)
    {
        mOutfit = id;
        mRigs.clear();
        mAll = false;
        mFind.clear();
        mColumn = 0;
        mWorn.clear();
        mCells.clear();
        if (!id.empty()) mCells.insert({0, 0});
        mRowsAt = 0.;
    }
    if (id.empty()) return;
    const S32 parts = S32(rack.now().parts.size()), colours = S32(rack.now().colours.size());
    const S32 rigs = S32(rack.now().rigs.size());
    if (!mRigs.empty() && (*mRigs.rbegin() >= rigs || S32(mRigs.size()) >= rigs)) mRigs.clear();
    mColumn = llclamp(mColumn, 0, colours - 1);
    for (auto it = mCells.begin(); it != mCells.end();) it = it->first >= parts || it->second >= colours ? mCells.erase(it) : std::next(it);
}

void LLRPCreatorPanel::choose(S32 part, S32 colour, bool add)
{
    const Cell cell(part, colour);
    if (!add) mCells = {cell};
    else if (!mCells.insert(cell).second) mCells.erase(cell);
    mColumn = colour;
    if (mOpen != Open::None || mTab != Tab::Textures) show(Tab::Textures);
}

void LLRPCreatorPanel::chooseColour(S32 colour)
{
    auto& rack = Rack::instance();
    if (!rack.any() || colour >= S32(rack.now().colours.size())) return;
    mColumn = colour;
    mCells.clear();
    for (S32 p = 0; p < S32(rack.now().parts.size()); ++p) mCells.insert({p, colour});
    if (mOpen != Open::None || mTab != Tab::Textures) show(Tab::Textures);
}

// The first one you click is the only one, the next ones join it. With none or all of them it is every rig again.
void LLRPCreatorPanel::chooseRig(S32 rig)
{
    auto& rack = Rack::instance();
    if (!rack.any() || rig < 0 || rig >= S32(rack.now().rigs.size())) return;
    if (!mRigs.insert(rig).second) mRigs.erase(rig);
    if (mRigs.size() >= rack.now().rigs.size()) mRigs.clear();
    if (mOpen != Open::None || mTab != Tab::Textures) show(Tab::Textures);
}

std::string LLRPCreatorPanel::describe(const Cells& cells) const
{
    auto& rack = Rack::instance();
    if (!rack.any() || cells.empty()) return "Pick a square";
    const auto& outfit = rack.now();
    std::set<S32> parts, colours;
    for (const auto& [part, colour] : cells) { parts.insert(part); colours.insert(colour); }
    const auto name = [](const std::set<S32>& list, const std::vector<std::string>& names, const std::string& all, const std::string& many)
    {
        if (list.size() == names.size() && names.size() > 1) return all;
        if (list.size() > 2) return std::to_string(list.size()) + " " + many;
        std::string out;
        for (const S32 index : list) if (index < S32(names.size())) out += (out.empty() ? "" : " and ") + names[index];
        return out;
    };
    const std::string what = name(parts, outfit.parts, "Everything", "parts");
    return outfit.colours.size() == 1 ? what : what + " in " + name(colours, outfit.colours, "every colour", "colours");
}

void LLRPCreatorPanel::tryOn(const LLUUID& item, const Cells& cells, const Rigs& rigs)
{
    mTry = item;
    mTryCells = cells;
    mTryRigs = rigs;
    mTryFrame = LLFrameTimer::getFrameCount();
}

// ---------------------------------------------------------------- the pieces everything is made of

S32 LLRPCreatorPanel::heading(S32 y, const std::string& label, const std::string& link, const std::string& id, const std::string& hint)
{
    const auto c = AeloRPDraw::colors();
    const S32 wide = link.empty() ? 0 : llmin(210, AeloRPDraw::textWidth(link, !id.empty()));
    AeloRPDraw::text(label, left(), y - 14, c.text, true, right() - left() - (id.empty() ? 0 : wide + 12));
    // A hint is only shown when the heading itself still fits whole.
    if (!link.empty() && id.empty())
    {
        if (AeloRPDraw::textWidth(label, true) + wide + 16 <= right() - left()) AeloRPDraw::text(link, right(), y - 14, c.muted, false, wide + 4, 2);
    }
    else if (!link.empty())
    {
        const LLRect box(right() - wide - 8, y - 3, right() + 8, y - 26);
        const F32 light = hover(id);
        if (light > .01f) fill(box, 8.f, c.text % (.10f * light));
        AeloRPDraw::text(link, right(), y - 14, AurexaProfileDraw::mix(c.accent, c.text, .45f), true, wide + 4, 2);
        spot(box, id, hint);
    }
    return y - 30;
}

S32 LLRPCreatorPanel::words(S32 y, const std::string& text)
{
    const auto c = AeloRPDraw::colors();
    const S32 room = right() - left();
    std::string row, word;
    const auto flush = [&] { if (!row.empty()) { AeloRPDraw::text(row, left(), y - 9, c.muted, false, room + 4); y -= 17; row.clear(); } };
    for (size_t i = 0; i <= text.size(); ++i)
    {
        if (i < text.size() && text[i] != ' ') { word += text[i]; continue; }
        if (!row.empty() && AeloRPDraw::textWidth(row + " " + word, false) > room) flush();
        row += (row.empty() ? "" : " ") + word;
        word.clear();
    }
    flush();
    return y - 6;
}

S32 LLRPCreatorPanel::segments(S32 y, const std::string& id, const std::vector<std::string>& labels, S32 chosen, const std::vector<std::string>& hints)
{
    between(LLRect(left(), y, right(), y - 34), id, labels, chosen, hints);
    return y - 34;
}

void LLRPCreatorPanel::between(const LLRect& box, const std::string& id, const std::vector<std::string>& labels, S32 chosen, const std::vector<std::string>& hints)
{
    const auto c = AeloRPDraw::colors();
    fill(box, 11.f, RPCreatorDraw::lift());
    const S32 count = S32(labels.size());
    const F32 each = F32(box.getWidth() - 6) / F32(count);
    auto& last = mSegment[id];
    if (chosen >= 0) last = chosen;
    const F32 shown = ease("seen" + id, chosen >= 0 ? 1.f : 0.f), stop = count > 1 ? ease("seg" + id, F32(last) / F32(count - 1)) * F32(count - 1) : 0.f;
    if (shown > .01f)
    {
        const S32 from = box.mLeft + 3 + ll_round(stop * each);
        fill(LLRect(from, box.mTop - 3, from + ll_round(each), box.mBottom + 3), 9.f, RPCreatorDraw::chosen() % shown);
    }
    for (S32 i = 0; i < count; ++i)
    {
        const LLRect slot(box.mLeft + 3 + ll_round(each * F32(i)), box.mTop - 3, box.mLeft + 3 + ll_round(each * F32(i + 1)), box.mBottom + 3);
        const std::string own = id + ":" + std::to_string(i);
        const bool on = i == chosen;
        // The letters change colour as the light passes under them.
        const F32 under = shown * AeloMotion::clamp01(1.f - std::abs(stop - F32(i)) * 1.6f);
        AeloRPDraw::text(labels[i], slot.getCenterX(), slot.getCenterY(),
            AurexaProfileDraw::mix(AurexaProfileDraw::mix(c.muted, c.text, hover(own)), RPCreatorDraw::chosenInk(), under), on, slot.getWidth() - 4, 1);
        spot(slot, own, i < S32(hints.size()) ? hints[i] : std::string());
    }
}

void LLRPCreatorPanel::dot(S32 x, S32 y, S32 size, const LLUUID& asset) const
{
    const auto c = AeloRPDraw::colors();
    const LLRect box(x - size / 2, y + size / 2, x - size / 2 + size, y + size / 2 - size);
    fill(box, F32(size) * .5f, c.text % .35f);
    LLRect inner(box);
    inner.stretch(-1);
    if (auto* picture = RPCreatorDraw::picture(asset, 32)) AeloRPDraw::rounded(inner, F32(size) * .5f - 1.f, LLColor4::white, LLColor4::white, picture);
    else fill(inner, F32(size) * .5f - 1.f, faded(c.surface, 1.f));
}

S32 LLRPCreatorPanel::chips(S32 y, const std::vector<Choice>& list)
{
    const auto c = AeloRPDraw::colors();
    S32 x = left();
    for (const auto& choice : list)
    {
        const S32 extra = choice.dotted ? 16 : 0;
        const S32 wide = llmin(right() - left(), AeloRPDraw::textWidth(choice.label, choice.on) + 24 + extra);
        if (x > left() && x + wide > right()) { x = left(); y -= 36; }
        const LLRect box(x, y, x + wide, y - 30);
        const F32 light = hover(choice.id), on = ease("on" + choice.id, choice.on ? 1.f : 0.f);
        fill(give(box, choice.id), 9.f, AurexaProfileDraw::mix(RPCreatorDraw::lift(light), RPCreatorDraw::chosen(), on));
        if (choice.dotted) dot(box.mLeft + 16, box.getCenterY(), 11, choice.dot);
        AeloRPDraw::text(choice.label, box.mLeft + 12 + extra, box.getCenterY(),
            AurexaProfileDraw::mix(AurexaProfileDraw::mix(c.muted, c.text, .4f + .6f * light), RPCreatorDraw::chosenInk(), on), choice.on, wide - 18 - extra);
        if (!choice.id.empty()) spot(box, choice.id, choice.hint);
        x += wide + 6;
    }
    return list.empty() ? y : y - 30;
}

S32 LLRPCreatorPanel::big(S32 y, const std::string& id, const std::string& label, bool main, bool enabled, const std::string& hint)
{
    const LLRect box(left(), y, right(), y - 40);
    RPCreatorDraw::button(give(box, id), label, main, hover(id), able(id, enabled));
    spot(box, id, hint, enabled);
    return y - 40;
}

// One thing you turn on or off.
S32 LLRPCreatorPanel::option(S32 y, const std::string& id, const std::string& label, bool on, const std::string& hint)
{
    const auto c = AeloRPDraw::colors();
    const LLRect box(left() - 10, y, right() + 10, y - 38);
    if (const F32 light = hover(id); light > .01f) fill(box, 11.f, c.text % (.08f * light));
    AeloRPDraw::text(label, left(), box.getCenterY(), c.text, false, right() - left() - 48);
    RPCreatorDraw::toggle(LLRect(right() - 38, box.getCenterY() + 11, right(), box.getCenterY() - 11), ease("on" + id, on ? 1.f : 0.f));
    spot(box, id, hint);
    return y - 40;
}

S32 LLRPCreatorPanel::note(S32 y, const std::string& text, const std::string& id, const std::string& label, const std::string& hint,
                           const std::string& other, const std::string& otherLabel, const std::string& otherHint)
{
    const auto c = AeloRPDraw::colors();
    LLRect box(left(), y, right(), y - 46);
    if (const F32 here = arrive("note" + id); here < 1.f)
    {
        // It opens out of the line above it.
        box.mLeft += ll_round((1.f - here) * 14.f);
        box.mRight -= ll_round((1.f - here) * 14.f);
        box.translate(0, ll_round((1.f - here) * 6.f));
    }
    fill(box, 12.f, c.warn % .14f);
    const S32 wide = AeloRPDraw::textWidth(label, true) + 26;
    const LLRect key(box.mRight - 8 - wide, box.mTop - 8, box.mRight - 8, box.mBottom + 8);
    const S32 beside = other.empty() ? 0 : AeloRPDraw::textWidth(otherLabel, true) + 20;
    const S32 room = key.mLeft - beside - box.mLeft - 22, from = box.mLeft + 12, middle = box.getCenterY();
    size_t cut = std::string::npos;
    if (S32 least = AeloRPDraw::textWidth(text, false); least > room)
        // Too long for one line, so it goes on two that are as even as they can be.
        for (size_t at = text.find(' '); at != std::string::npos; at = text.find(' ', at + 1))
            if (const S32 longer = llmax(AeloRPDraw::textWidth(text.substr(0, at), false), AeloRPDraw::textWidth(text.substr(at + 1), false)); longer < least)
            {
                least = longer;
                cut = at;
            }
    if (cut == std::string::npos) AeloRPDraw::text(text, from, middle, c.text, false, room);
    else
    {
        AeloRPDraw::text(text.substr(0, cut), from, middle + 8, c.text, false, room);
        AeloRPDraw::text(text.substr(cut + 1), from, middle - 8, c.text, false, room);
    }
    fill(key, 9.f, AurexaProfileDraw::mix(c.warn, c.text, .18f * hover(id)));
    const bool pale = c.warn.mV[VRED] * .3f + c.warn.mV[VGREEN] * .59f + c.warn.mV[VBLUE] * .11f > .5f;
    AeloRPDraw::text(label, key.getCenterX(), key.getCenterY(), pale ? LLColor4(.1f, .06f, .03f, 1.f) : LLColor4::white, true, wide - 10, 1);
    spot(key, id, hint);
    if (!other.empty())
    {
        const LLRect quiet(key.mLeft - beside, key.mTop, key.mLeft - 2, key.mBottom);
        if (const F32 light = hover(other); light > .01f) fill(quiet, 9.f, c.text % (.10f * light));
        AeloRPDraw::text(otherLabel, quiet.getCenterX(), quiet.getCenterY(), c.text, true, beside, 1);
        spot(quiet, other, otherHint);
    }
    return y - 46;
}

S32 LLRPCreatorPanel::measure(S32 y, const std::string& label, const std::string& id, F32 value, const std::string& hint)
{
    const S32 name = 104;
    const LLRect box(left() + name, y - 5, right(), y - 29);
    AeloRPDraw::text(label, left(), box.getCenterY(), AeloRPDraw::colors().muted, false, name - 8);
    RPCreatorDraw::slider(box, value, hover(id));
    track(box, id, hint);
    return y - 34;
}

S32 LLRPCreatorPanel::tick(S32 y, const std::string& id, const std::string& label, bool on, const std::string& side, const std::string& hint)
{
    const auto c = AeloRPDraw::colors();
    const LLRect box(left() - 6, y, right() + 6, y - 32);
    const F32 light = hover(id), done = ease("tick" + id, on ? 1.f : 0.f);
    if (light > .01f) fill(box, 9.f, c.text % (.08f * light));
    LLRect round(left(), box.getCenterY() + 10, left() + 20, box.getCenterY() - 10);
    AurexaProfileDraw::ellipse(round, AurexaProfileDraw::mix(c.text % .35f, c.good, done));
    round.stretch(-2);
    if (done < .99f) AurexaProfileDraw::ellipse(round, faded(c.surface, 1.f - done));
    if (done > .01f) AeloRPDraw::icon(std::string(kTick), round, faded(c.surface, done), 2.6f);
    const S32 wide = side.empty() ? 0 : AeloRPDraw::textWidth(side, true) + 4;
    AeloRPDraw::text(label, left() + 30, box.getCenterY(), AurexaProfileDraw::mix(c.text, c.muted, done), false, right() - left() - 34 - wide);
    if (!side.empty()) AeloRPDraw::text(side, right(), box.getCenterY(), c.warn, true, wide, 2);
    spot(box, id, hint);
    return y - 32;
}

void LLRPCreatorPanel::field(const LLRect& box, const std::string& key, const std::string& value, const std::string& empty, const std::string& hint, bool plain)
{
    const auto c = AeloRPDraw::colors();
    if (mTyping == key)
    {
        mTypeBox = box;
        const bool whole = key == "budget" || (box.mTop <= mBody.mTop + 2 && box.mBottom >= mBody.mBottom - 2);
        if (whole) mTypeNew = false;
        else
        {
            // Half of it was out of view when you clicked it, so the page brings it in.
            if (mTypeNew) showAt(mBody.mTop + scroll() - box.mTop - 12, mBody.mTop + scroll() - box.mBottom + 12);
            mTypeBox.intersectWith(mBody);
        }
        mTypeSeen = whole || (mTypeNew && LLTimer::getElapsedSeconds() - mTypeSince < 1.);
        return;
    }
    const std::string id = "type:" + key;
    const F32 light = hover(id);
    if (!plain) fill(box, 10.f, RPCreatorDraw::lift(light));
    else if (light > .01f) fill(box, 7.f, c.text % (.09f * light));
    const S32 room = box.getWidth() - (plain ? 6 : key == "find" || key == "tool" ? 44 : 20);
    AeloRPDraw::text(value.empty() ? empty : RPCreatorDraw::fitted(value, room, plain), box.mLeft + (plain ? 4 : 12), box.getCenterY(), value.empty() ? c.muted : c.text,
        plain && !value.empty(), room);
    spot(box, id, hint);
}

// A field you search with. Its cross empties it again.
void LLRPCreatorPanel::search(const LLRect& box, const std::string& key, const std::string& value, const std::string& empty)
{
    const F32 here = ease("cross" + key, value.empty() ? 0.f : 1.f);
    field(box, key, value, empty);
    if (mTyping != key && !value.empty()) cross(box, key, here);
}

void LLRPCreatorPanel::cross(const LLRect& box, const std::string& key, F32 here)
{
    const auto c = AeloRPDraw::colors();
    const std::string id = "clear:" + key;
    const LLRect area(box.mRight - 30, box.mTop, box.mRight, box.mBottom);
    const F32 light = hover(id);
    const LLRect mark = give(LLRect(area.getCenterX() - 7, area.getCenterY() + 7, area.getCenterX() + 7, area.getCenterY() - 7), id);
    AeloRPDraw::icon(AeloIcons::Icon::Close, mark, AurexaProfileDraw::mix(c.muted, c.text, light) % here);
    spot(area, id, "Show everything again");
}

// ---------------------------------------------------------------- typing

void LLRPCreatorPanel::type(const std::string& key, const std::string& text)
{
    finishTyping(true);
    mTyping = key;
    mTypingWas = text;
    mTypeNew = true;
    mTypeSince = LLTimer::getElapsedSeconds();
    mType->setText(text);
    mType->setVisible(true);
    mType->setFocus(true);
    mType->selectAll();
}

void LLRPCreatorPanel::finishTyping(bool keep)
{
    if (mTyping.empty()) return;
    const std::string key = mTyping;
    mTyping.clear();
    std::string text = mType->getText();
    LLStringUtil::trim(text);
    mType->setVisible(false);
    if (mType->hasFocus()) mType->setFocus(false);
    if (keep && text != mTypingWas) typed(key, text);
    else live(key, mTypingWas); // Esc puts a search back too
}

// These answer while you type.
void LLRPCreatorPanel::live(const std::string& key, const std::string& text)
{
    auto& naming = Rack::instance().naming();
    if (key == "find") { mFind = text; mTileStamp.clear(); }
    else if (key == "tool") mTool = text;
    else if (key == "shop") { naming.shop = text; Rack::instance().touch(); }
    else if (key == "replace") naming.from = text;
    else if (key == "with") naming.to = text;
    else return;
    mRowsAt = 0.;
}

void LLRPCreatorPanel::typed(const std::string& key, const std::string& text)
{
    auto& rack = Rack::instance();
    auto& naming = rack.naming();
    if (key == "find") { mFind = text; mTileStamp.clear(); }
    else if (key == "tool") mTool = text;
    else if (key == "shop") { naming.shop = text; rack.saveNaming(); }
    else if (key == "replace") naming.from = text;
    else if (key == "with") naming.to = text;
    else if (key == "outfit") rack.renameOutfit(text);
    else if (key == "budget") rack.setBudget(number(text, 0) > 0 ? number(text, 0) : rack.any() ? rack.now().budget : 80);
    else if (key == "foundcolour")
    {
        rack.addFound(text);
    }
    else if (key == "step") rack.addStep(text);
    else if (key == "group") mGroup = text;
    else if (begins(key, "file:")) Upload::instance().rename(LLUUID(key.substr(5)), text);
    else if (begins(key, "by:")) mBy[llclamp(number(key, 3), 0, 2)] = text.empty() ? "0" : text;
    else if (begins(key, "rig:")) rack.renameRig(number(key, 4), text);
    else if (begins(key, "colour:")) rack.renameColour(number(key, 7), text);
    else if (begins(key, "part:")) rack.renamePart(number(key, 5), text);
    else if (begins(key, "name:")) rack.typeName(key.substr(5), text);
    mRowsAt = 0.;
}

// ---------------------------------------------------------------- drawing it all

void LLRPCreatorPanel::paint()
{
    auto& rack = Rack::instance();
    tidy();
    // Your uploads stand there as an outfit now, so this is where you go on.
    if (rack.takeStarted()) show(Tab::Textures);
    mTypeSeen = false;
    mSquares.clear();

    // Pointing at a texture tries it on. Nothing is sent until you click.
    if (mOpen == Open::None && mTab == Tab::Textures && begins(over(), "tile:")) rack.peek(LLUUID(over().substr(5)), mCells, mRigs);
    else if (mTry.notNull() && LLFrameTimer::getFrameCount() <= mTryFrame + 3) rack.peek(mTry, mTryCells, mTryRigs);
    else { mTry.setNull(); rack.unpeek(); }

    const S32 H = getRect().getHeight();
    const bool outfit = rack.any();
    if (mPainted) AeloMotion::step(mStick, F32(foot()), AeloMotion::gentle); else mStick.snap(F32(foot()));
    mPainted = true;
    const S32 stick = llmax(0, ll_round(mStick.value));
    mBody = LLRect(3, H - kHead, width() - 3, kFoot + stick);
    beginView(mBody);
    {
        LLLocalClipRect clip(mBody);
        beginPage();
        const S32 start = mBody.mTop - 4 + scroll();
        S32 y = start;
        if (mOpen == Open::Tools) y = tools(y);
        else if (mOpen == Open::Upload) y = uploads(y);
        else if (mOpen == Open::Outfits) y = outfits(y);
        else if (mTab == Tab::Arrange) y = arrange(y);
        else if (!outfit) y = welcome(y);
        else if (mTab == Tab::Textures) y = textures(y);
        else if (mTab == Tab::Names) y = names(y);
        else y = pack(y);
        contentHeight(start - y + 18);
        endPage();
    }
    endView();
    if (stick > 2) bottom(LLRect(3, kFoot + stick, width() - 3, kFoot));
    header();
    footer();
    held();
    if (!mTyping.empty())
    {
        // Scrolled away or on another page: keep what was typed.
        if (!mTypeSeen || !mType->hasFocus()) finishTyping(true);
        else
        {
            // It lies on top of its neighbours, so nothing of them shines through what you type.
            fill(mTypeBox, 8.f, faded(AeloRPDraw::colors().surface, 1.f));
            fill(mTypeBox, 8.f, RPCreatorDraw::lift(1.f));
            LLRect words(mTypeBox);
            if ((mTyping == "find" || mTyping == "tool") && !mType->getText().empty())
            {
                cross(mTypeBox, mTyping, 1.f);
                words.mRight -= 30;
            }
            mType->setShape(words);
        }
    }
}

void LLRPCreatorPanel::header()
{
    const auto c = AeloRPDraw::colors();
    auto& rack = Rack::instance();
    const S32 H = getRect().getHeight(), y = H - 32;
    const bool aside = mOpen == Open::Tools || mOpen == Open::Upload;
    const std::string name = mOpen == Open::Tools ? "All tools" : mOpen == Open::Upload ? "Upload" : wall() ? "Shop wall" : rack.any() ? rack.now().name : "Creator Mode";
    const S32 edge = width() - 12 - 4 * 36, in = ll_round(18.f * ease("aside", aside ? 1.f : 0.f));
    const S32 wide = llmin(edge - left() - 34, LLFontGL::getFontSansSerifBig()->getWidth(name) + 4);
    const LLRect which(left() - 8, y + 18, left() + wide + 28, y - 18);
    if (const F32 light = hover("which"); light > .01f) fill(which, 10.f, c.text % (.09f * light));
    const F32 here = arrive("title" + name);
    RPCreatorDraw::title(name, left() + in, y - ll_round((1.f - here) * 5.f), wide, here);
    if (aside) AeloRPDraw::icon(std::string("path:15,6 9,12 15,18"), LLRect(left() - 5, y + 9, left() + 13, y - 9), AurexaProfileDraw::mix(c.muted, c.text, hover("which")), 2.f);
    else AeloRPDraw::icon(std::string(mOpen == Open::Outfits ? "path:6,15 12,9 18,15" : kDown), LLRect(left() + wide + 6, y + 8, left() + wide + 22, y - 8), c.muted, 2.f);
    spot(which, "which", aside ? "Go back" : "Your outfits and groups");

    const auto key = [&](S32 index, const std::string& id, const std::string& hint, bool enabled, bool on, const auto& icon)
    {
        const LLRect box(edge + index * 36, y + 17, edge + index * 36 + 34, y - 17);
        const F32 light = hover(id);
        if (on) fill(box, 11.f, c.text % .16f);
        else if (light > .01f) fill(box, 11.f, c.text % (.11f * light));
        const LLRect mark = give(LLRect(box.getCenterX() - 9, box.getCenterY() + 9, box.getCenterX() + 9, box.getCenterY() - 9), id);
        AeloRPDraw::icon(icon, mark, AurexaProfileDraw::mix(c.muted, c.text, on ? 1.f : light) % (enabled ? 1.f : .4f));
        spot(box, id, hint, enabled);
    };
    key(0, "undo", "Undo", rack.canUndo() || LLSelectMgr::instance().canUndo(), false, std::string(kUndo));
    key(1, "uploads", "Upload meshes and pictures", true, mOpen == Open::Upload, AeloIcons::Icon::Upload);
    key(2, "tools", "All tools (Ctrl+Alt+K)", true, mOpen == Open::Tools, AeloIcons::Icon::Apps);
    key(3, "leave", "Leave Creator Mode", true, false, AeloIcons::Icon::Close);
    // The upload key shows how far it is, wherever you are working meanwhile.
    auto& uploading = Upload::instance();
    const auto tally = uploading.tally();
    const F32 x = F32(edge + 36 + 17), going = ease("ring", tally.going ? 1.f : 0.f);
    if (going > .01f)
    {
        const F32 whole = F32(llmax(1, uploading.running()));
        RPCreatorDraw::arc(x, F32(y), 14.5f, 1.f, 2.f, c.text % (.12f * going));
        RPCreatorDraw::arc(x, F32(y), 14.5f, ease("ringshare", (whole - F32(tally.going)) / whole), 2.f, c.accent % going);
    }
    const bool news = mOpen != Open::Upload && !tally.going && (tally.ready || tally.trouble || !uploading.standing().empty());
    if (const F32 dotted = ease("news", news ? 1.f : 0.f); dotted > .01f)
    {
        const S32 r = ll_round(4.f * dotted), cx = ll_round(x) + 10, cy = y + 10;
        AurexaProfileDraw::ellipse(LLRect(cx - r, cy + r, cx + r, cy - r), tally.trouble ? c.warn : c.accent);
    }

    static const std::vector<std::string> labels{"Textures", "Names", "Arrange", "Pack"};
    segments(H - 60, "tab", labels, mOpen == Open::None ? S32(mTab) : -1);
}

void LLRPCreatorPanel::footer()
{
    const auto c = AeloRPDraw::colors();
    auto& rack = Rack::instance();
    fill(LLRect(3, kFoot, width() - 3, kFoot - 1), 0.f, c.text % .10f);
    const S32 y = kFoot / 2;
    AeloRPDraw::text("Land", left(), y, c.muted, false, 40);
    S32 used = 0, most = 0;
    std::string hint;
    if (rack.any()) { used = rack.land(); most = rack.now().budget; hint = "Your budget for this project. Click to change it."; }
    else if (auto* parcel = LLViewerParcelMgr::getInstance()->getAgentParcel())
    {
        used = parcel->getSimWidePrimCount();
        most = parcel->getSimWideMaxPrimCapacity();
    }
    const bool over = most > 0 && used > most;
    const std::string limit = std::to_string(most), front = std::to_string(used) + " of";
    const S32 last = llmax(34, AeloRPDraw::textWidth(limit, true) + 10), first = AeloRPDraw::textWidth(front, true);
    const LLRect box(right() - last, y + 11, right() + 4, y - 11);
    AeloRPDraw::text(front, box.mLeft - 2, y, over ? c.warn : c.text, true, first + 4, 2);
    if (rack.any())
    {
        field(box, "budget", limit, "", hint, true);
        if (mTyping != "budget") for (S32 x = box.mLeft + 4; x < box.mRight - 4; x += 6) fill(LLRect(x, box.mBottom + 1, x + 3, box.mBottom), 0.f, c.text % .4f);
    }
    else AeloRPDraw::text(limit, box.mLeft + 4, y, c.text, true, last);
    const LLRect bar(left() + 44, y + 3, box.mLeft - first - 16, y - 2);
    if (bar.getWidth() < 20) return;
    fill(bar, 3.f, c.text % .14f);
    const F32 share = ease("land", most > 0 ? llclamp(F32(used) / F32(most), 0.f, 1.f) : 0.f);
    if (share > .01f) fill(LLRect(bar.mLeft, bar.mTop, bar.mLeft + llmax(5, ll_round(share * bar.getWidth())), bar.mBottom), 3.f, over ? c.warn : c.accent);
}

void LLRPCreatorPanel::bottom(const LLRect& area)
{
    const auto c = AeloRPDraw::colors();
    auto& rack = Rack::instance();
    S32 y = area.mTop - 10;
    LLLocalClipRect clip(area);
    if (mOpen == Open::Upload) { uploadBottom(y); return; }
    if (mOpen != Open::None || !rack.any()) return;
    if (mTab == Tab::Names)
    {
        const char* const kinds[][2] = {{" mesh", " meshes"}, {" texture", " textures"}, {" folder", " folders"}};
        const S32 what = S32(rack.naming().what);
        const S32 changed = S32(std::count_if(mRows.begin(), mRows.end(), [](const Rack::Row& row) { return row.was != row.now; }));
        big(y, "rename", rack.posing ? "Taking pictures\xE2\x80\xA6" : rack.busy() ? "Renaming\xE2\x80\xA6" : changed ? "Rename " + std::to_string(changed) + kinds[what][changed == 1 ? 0 : 1] : "All named",
            true, changed > 0 && !rack.busy());
        return;
    }
    if (mTab != Tab::Pack) return;
    // Any of the first three together, or folders instead.
    const std::array<std::array<const char*, 2>, Rack::kBoxes> kinds{{{"Singles", "A box for each colour, with every rig inside"}, {"Fatpack", "One box with everything"},
        {"By rig", "A box for each rig, with every colour inside"}, {"Folders", "No boxes. A folder for each colour in your inventory"}}};
    const S32 each = (right() - left() - 6 * (Rack::kBoxes - 1)) / Rack::kBoxes;
    for (S32 i = 0; i < Rack::kBoxes; ++i)
    {
        const LLRect box(left() + i * (each + 6), y, left() + i * (each + 6) + each, y - 34);
        const std::string id = "box:" + std::to_string(i);
        const F32 light = hover(id), on = ease("on" + id, rack.want[i] ? 1.f : 0.f);
        fill(give(box, id), 10.f, AurexaProfileDraw::mix(RPCreatorDraw::lift(light), RPCreatorDraw::chosen(), on));
        AeloRPDraw::text(kinds[i][0], box.getCenterX(), box.getCenterY(), AurexaProfileDraw::mix(AurexaProfileDraw::mix(c.muted, c.text, .4f + .6f * light),
            RPCreatorDraw::chosenInk(), on), rack.want[i], each - 6, 1);
        spot(box, id, kinds[i][1]);
    }
    const S32 boxes = rack.boxes();
    const bool both = rack.want[Rack::Singles] && rack.want[Rack::Fatpack] && !rack.want[Rack::ByRig] && boxes > 2;
    big(y - 42, "pack", rack.posing ? "Taking pictures\xE2\x80\xA6" : rack.busy() ? "Packing\xE2\x80\xA6" : rack.want[Rack::Folders] ? "Take into " + count(boxes, "folder", "folders")
        : both ? "Pack " + std::to_string(boxes - 1) + " singles and the fatpack" : "Pack " + count(boxes, "box", "boxes"), true, boxes && !rack.busy());
}

// ---------------------------------------------------------------- textures

S32 LLRPCreatorPanel::welcome(S32 y)
{
    const S32 picked = Rack::selected();
    if (picked)
    {
        y = heading(y, std::to_string(picked) + " picked", "Pick none", "none");
        y = words(y, "Each different mesh becomes a rig. Copies of the same mesh become its colours.");
        y = big(y - 6, "start", "Start with " + count(picked, "mesh", "meshes"), true);
        y = big(y - 8, "uploads", "Upload meshes and pictures", false);
    }
    else
    {
        y = heading(y, "Start an outfit");
        y = words(y, "Upload one mesh for each rig together with your pictures. They stand up side by side, ready for the rack.");
        y = big(y - 6, "uploads", "Upload meshes and pictures", true);
        y = words(y - 16, "Already in the world? Click each one, or pick them all at once.");
        y = big(y - 4, "mine", "Pick my meshes close by", false, true, "Every mesh of yours within 12 metres");
    }
    return words(y - 14, "A single mesh works too, if you only want to texture one thing. Shelves, walls and ads are in Arrange.");
}

S32 LLRPCreatorPanel::textures(S32 y)
{
    auto& rack = Rack::instance();
    if (!rack.now().built) return rigs(y);
    y = sheet(y);
    const S32 others = rack.outside();
    if (others) y = note(y - 10, count(others, "picked thing isn't", "picked things aren't") + " in this outfit.", "fresh", "New outfit",
        "Start another outfit from what you picked");
    y -= 10 + ll_round((1.f - arrive(mAdjust ? "page:adjust" : "page:tiles")) * 14.f);
    return mAdjust ? adjust(y) : tiles(y);
}

// Before the rack is built: what was found, and one button.
S32 LLRPCreatorPanel::rigs(S32 y)
{
    auto& rack = Rack::instance();
    const auto& outfit = rack.now();
    y = heading(y, count(S32(outfit.rigs.size()), "rig found", "rigs found"));
    std::vector<Choice> list;
    for (size_t i = 0; i < outfit.rigs.size(); ++i) list.push_back({"type:rig:" + std::to_string(i), outfit.rigs[i], "Click to rename it"});
    list.push_back({"addrig", "+ Rig", "Click a new mesh in the world first, then this"});
    if (begins(mTyping, "rig:")) { field(LLRect(left(), y, right(), y - 32), mTyping, "", ""); y -= 38; }
    y = chips(y, list);

    S32 chosen = 0;
    list.clear();
    for (size_t i = 0; i < rack.found().size(); ++i)
    {
        const auto& found = rack.found()[i];
        chosen += found.on;
        list.push_back({"found:" + std::to_string(i), found.name, found.on ? "Click to leave it out" : "Click to use it", found.on, rack.sample(found.name), true});
    }
    const S32 total = S32(list.size());
    y = heading(y - 12, total ? count(total, "colour found in your textures", "colours found in your textures") : "No colours found in your textures yet");
    list.push_back({"type:foundcolour", "+ Colour", "Type the name of a colour"});
    if (mTyping == "foundcolour") { field(LLRect(left(), y, right(), y - 32), "foundcolour", "", ""); y -= 38; }
    y = chips(y, list);
    if (!total)
        y = words(y - 12, outfit.key.empty() ? "Name your textures like outfit_top_black so colours can be found, or add them here."
            : "Name your textures like " + outfit.key + "_top_black so colours can be found, or add them here.");
    const S32 meshes = S32(outfit.rigs.size()) * llmax(1, chosen);
    y = words(y - 12, chosen > 1 ? "This makes every copy, with a row for each rig and a column for each colour, then textures and names them."
        : "With one colour nothing is copied. You get one column to texture.");
    const std::string label = rack.busy() ? "Building\xE2\x80\xA6" : chosen > 1 ? "Build the rack, " + std::to_string(meshes) + " meshes"
        : outfit.rigs.size() == 1 ? "Just texture this one" : "Texture these " + std::to_string(outfit.rigs.size());
    return big(y - 6, "build", label, true, !rack.busy());
}

// What you put on goes on these rigs. The dot is what each of them wears in the square you picked.
S32 LLRPCreatorPanel::chosenRigs(S32 y)
{
    auto& rack = Rack::instance();
    const auto& outfit = rack.now();
    if (outfit.rigs.size() < 2) return heading(y, outfit.rigs.front());
    y = heading(y, "Goes on " + rack.who(mRigs), mRigs.empty() ? "Pick the ones you want" : "");
    const Cell cell = mCells.empty() ? Cell(0, mColumn) : *mCells.begin();
    std::vector<Choice> list{{"allrigs", "All", "Every rig", mRigs.empty()}};
    for (S32 i = 0; i < S32(outfit.rigs.size()); ++i)
    {
        const auto look = rack.look(i, cell.first, cell.second);
        list.push_back({"only:" + std::to_string(i), outfit.rigs[i], "Click more than one to texture them together", mRigs.count(i) > 0,
            look.there && !look.empty && !look.material ? look.asset : LLUUID::null, true});
    }
    return chips(y, list) - 14;
}

S32 LLRPCreatorPanel::sheet(S32 y)
{
    const auto c = AeloRPDraw::colors();
    auto& rack = Rack::instance();
    const auto& outfit = rack.now();
    const S32 across = S32(outfit.colours.size()), down = S32(outfit.parts.size());
    y = chosenRigs(y);

    const S32 name = firstColumn(outfit.parts, 68, across), gap = across > 7 ? 3 : 5;
    const F32 each = F32(right() - left() - name - gap * (across - 1)) / F32(across);
    const auto cellLeft = [&](S32 j) { return left() + name + ll_round(F32(j) * (each + F32(gap))); };
    // The colours, each with a dot of its own texture.
    {
        const LLRect box(left() - 6, y, left() + name - 4, y - 26);
        if (const F32 light = hover("addcolour"); light > .01f) fill(box, 8.f, c.text % (.10f * light));
        AeloRPDraw::text("+ Colour", left(), y - 13, AurexaProfileDraw::mix(c.accent, c.text, .45f), true, name - 4);
        spot(box, "addcolour", "Add a column with the next colour in your files.\nDouble-click to type its name.");
    }
    const auto& list = rack.sheet(mRigs);
    const auto lookAt = [&](S32 p, S32 j) -> const Rack::Look& { return list[size_t(p) * across + j]; };
    const bool known = list.size() == size_t(across) * down;
    // Names come first. The dots stand beside them while every name still fits, and alone where no name does.
    const bool text = each > 46.f;
    bool dots = true;
    if (text) for (const auto& colour : outfit.colours) dots = dots && AeloRPDraw::textWidth(colour, true) <= S32(each) - 22;
    for (S32 j = 0; j < across; ++j)
    {
        const std::string id = "col:" + std::to_string(j);
        const LLRect box(cellLeft(j), y, cellLeft(j) + S32(each), y - 26);
        if (mTyping == "colour:" + std::to_string(j)) { field(LLRect(llmin(box.mLeft, right() - 90), y, llmin(box.mLeft, right() - 90) + 90, y - 26), mTyping, "", ""); continue; }
        const bool on = j == mColumn;
        const F32 light = hover(id);
        if (on || light > .01f) fill(box, 8.f, c.text % (on ? .11f : .08f * light));
        LLUUID picture;
        for (S32 p = 0; known && p < down && picture.isNull(); ++p) if (const auto& look = lookAt(p, j); !look.empty && !look.material) picture = look.asset;
        const S32 room = box.getWidth() - (dots ? 22 : 6), lead = dots ? 15 : 0;
        const std::string shown = text ? columnName(outfit.colours[j], room, on) : std::string();
        const S32 span = text ? lead + llmin(room, AeloRPDraw::textWidth(shown, on)) : 10, from = box.getCenterX() - span / 2;
        if (dots || !text) dot(from + 5, box.getCenterY(), 10, picture);
        if (text) AeloRPDraw::text(shown, from + lead, box.getCenterY(), on ? c.text : AurexaProfileDraw::mix(c.muted, c.text, light), on, room);
        spot(box, id, outfit.colours[j] + "\nPicks the whole colour. Double-click to rename it.");
    }
    y -= 31;
    const S32 tall = down > 12 ? 34 : 40;
    if (mWornRigs != mRigs) { mWorn.clear(); mWornRigs = mRigs; }
    // One picked square: its ring travels to the next one you pick.
    const bool single = mCells.size() == 1;
    if (single)
    {
        const auto [p, j] = *mCells.begin();
        ring(glide("ring", LLRect(cellLeft(j), y - p * (tall + 5), cellLeft(j) + S32(each), y - p * (tall + 5) - tall)), 10.f, c.accent);
    }
    for (S32 p = 0; p < down; ++p, y -= tall + 5)
    {
        if (y - tall > mBody.mTop || y < mBody.mBottom) continue;
        const std::string id = "row:" + std::to_string(p);
        const LLRect label(left() - 6, y, left() + name - 4, y - tall);
        if (mTyping == "part:" + std::to_string(p)) field(LLRect(left() - 4, label.getCenterY() + 13, left() + name + 40, label.getCenterY() - 13), mTyping, "", "");
        else
        {
            AeloRPDraw::text(outfit.parts[p], left(), label.getCenterY(), AurexaProfileDraw::mix(c.muted, c.text, hover(id)), false, name - 6);
            spot(label, id, outfit.parts[p] + "\nPicks it in every colour. Double-click to rename it.");
        }
        for (S32 j = 0; known && j < across; ++j)
        {
            const Cell cell(p, j);
            const auto& look = lookAt(p, j);
            const LLRect box(cellLeft(j), y, cellLeft(j) + S32(each), y - tall);
            const std::string own = "cell:" + std::to_string(p) + "," + std::to_string(j);
            const F32 light = hover(own);
            const bool held = mTry.notNull() && mTryCells.count(cell);
            if ((mCells.count(cell) && !single) || held) ring(box, 10.f, c.accent);
            const auto* picture = LLRPCreatorLibrary::instance().byAsset(look.asset);
            square(box, cell, look);
            if (look.empty || !look.there) { if (light > .01f) fill(box, 10.f, c.text % (.06f * light)); }
            else if (light > .01f) fill(box, 10.f, LLColor4::white % (.12f * light));
            if (look.mixed && look.other.notNull())
            {
                // Another version of it, on some of the rigs.
                const S32 small_ = llmin(17, S32(each) / 2);
                const LLRect inset(box.mRight - small_ - 3, box.mBottom + small_ + 3, box.mRight - 3, box.mBottom + 3);
                LLRect edge(inset);
                edge.stretch(2);
                fill(edge, 7.f, faded(c.surface, 1.f));
                fill(inset, 5.f, c.text % .25f);
                if (auto* second = LLRPCreatorLibrary::face(look.other, look.otherMaterial, 64)) RPCreatorDraw::swatch(inset, 5.f, second, LLColor4::white);
            }
            else if (look.mixed)
            {
                AurexaProfileDraw::ellipse(LLRect(box.mRight - 14, box.mTop - 3, box.mRight - 3, box.mTop - 14), faded(c.surface, 1.f));
                AurexaProfileDraw::ellipse(LLRect(box.mRight - 12, box.mTop - 5, box.mRight - 5, box.mTop - 12), c.warn);
            }
            const std::string what = !look.there ? "No mesh here" : look.empty ? "Empty" : picture ? picture->name : "A texture that isn't in your inventory";
            spot(box, own, what + (!look.mixed ? "" : look.other.notNull() ? "\nSome rigs have their own version" : "\nSome rigs have nothing here") + "\nCtrl or Shift picks several");
            mSquares.emplace_back(box, cell);
        }
    }
    y += 5;
    if (rack.busy()) return y;
    if (const S32 gone = S32(rack.missing().size())) y = note(y - 10, count(gone, "mesh is", "meshes are") + " missing.", "make", gone == 1 ? "Make it" : "Make them");
    if (const S32 bare = S32(rack.empty().size()))
    {
        const S32 filed = rack.fillable();
        if (filed) return note(y - 10, filed == bare ? std::to_string(bare) + " empty, all with a file." : std::to_string(bare) + " empty, " + std::to_string(filed) + " with a file.", "fill", "Fill them in",
            "Matches the names of your textures to the parts, colours and rigs");
    }
    if (const auto& better = rack.better(); !better.empty())
        y = note(y - 10, rack.who(better) + (better.size() == 1 ? " has textures of its own." : " have textures of their own."), "fill", better.size() == 1 ? "Put it on" : "Put them on",
            "Files with the rig in their name, like nova_top_black_legacy");
    return y;
}

void LLRPCreatorPanel::square(const LLRect& box, const Cell& cell, const Rack::Look& look)
{
    const auto c = AeloRPDraw::colors();
    const LLUUID asset = look.there && !look.empty ? look.asset : LLUUID::null;
    const auto [at, fresh] = mWorn.try_emplace(cell);
    auto& worn = at->second;
    if (fresh) { worn.now = asset; worn.material = look.material; worn.turn.snap(1.f); }
    else if (worn.now != asset)
    {
        worn.was = worn.now;
        worn.wasMaterial = worn.material;
        worn.wasTint = worn.tint;
        worn.now = asset;
        worn.material = look.material;
        worn.turn.snap(0.f);
    }
    worn.tint = look.tint;
    AeloMotion::step(worn.turn, 1.f, AeloMotion::gentle);
    const F32 turned = AeloMotion::clamp01(worn.turn.value);
    auto* own = asset.notNull() ? LLRPCreatorLibrary::face(asset, look.material, 128) : nullptr;
    if (turned < .99f && worn.was.notNull())
        if (auto* old = LLRPCreatorLibrary::face(worn.was, worn.wasMaterial, 128)) RPCreatorDraw::swatch(box, 10.f, old, worn.wasTint, asset.isNull() ? 1.f - turned : 1.f);
    if (asset.isNull()) { dashed(box, c.text % ((.25f + .5f * hover("cell:" + std::to_string(cell.first) + "," + std::to_string(cell.second))) * turned)); return; }
    // The new one grows out of the middle.
    LLRect grown(box);
    if (turned < .99f) grown.stretch(-ll_round((1.f - turned) * F32(box.getHeight()) * .30f));
    art(grown, 10.f, own, look.tint, "cell" + std::to_string(cell.first) + "," + std::to_string(cell.second) + asset.asString());
}

void LLRPCreatorPanel::sortTiles()
{
    auto& rack = Rack::instance();
    const auto& library = LLRPCreatorLibrary::instance();
    namespace Policy = RPCreatorRackPolicy;
    std::set<std::string> parts;
    for (const auto& [part, colour] : mCells) if (rack.now().named[part]) parts.insert(Policy::phrase(Policy::split(rack.now().parts[part])));
    std::string stamp = std::to_string(rack.pictureStamp()) + (mAll ? "|all|" : "|") + mFind;
    for (const auto& part : parts) stamp += "|" + part;
    for (const S32 rig : mRigs) stamp += "," + std::to_string(rig);
    if (stamp == mTileStamp) return;
    mTileStamp = stamp;
    mTiles.clear();
    const std::string query = lowered(mFind);
    const auto& pictures = library.pictures();
    const auto fits = [&](const LLRPCreatorLibrary::Picture& picture) { return query.empty() || picture.lower.find(query) != std::string::npos; };
    if (!mAll)
    {
        // This part first, and before that what is made for the rigs you picked. Bumps and shine go along by themselves, so they come last.
        std::vector<Tile> order[6];
        for (const auto& one : rack.pictures())
        {
            const auto& picture = pictures[one.index];
            const auto& file = one.file;
            if (!fits(picture)) continue;
            const bool bumps = file.role == Policy::Role::Bumps, shine = file.role == Policy::Role::Shine;
            const bool mine = file.rig >= 0 && mRigs.count(file.rig), others = !file.body.empty() || (file.rig >= 0 && !mRigs.empty() && !mine);
            const S32 place = bumps || shine ? 5 : others ? 4 : (parts.count(file.part) ? 0 : 2) + (mine ? 0 : 1);
            order[place].push_back({one.index, bumps ? "Bumps" : shine ? "Shine" : file.rig >= 0 ? rack.now().rigs[file.rig] : file.body});
        }
        for (auto& list : order) for (auto& tile : list) if (mTiles.size() < 600) mTiles.push_back(std::move(tile));
    }
    mOwnTiles = mTiles.size();
    // Everything else only when you look for it.
    if (mAll || !query.empty())
        for (size_t i = 0; i < pictures.size() && mTiles.size() < mOwnTiles + 600; ++i)
            if (fits(pictures[i]) && !rack.owns(pictures[i].item)) mTiles.push_back({i, std::string()});
}

S32 LLRPCreatorPanel::tiles(S32 y)
{
    const auto c = AeloRPDraw::colors();
    auto& rack = Rack::instance();
    const auto& library = LLRPCreatorLibrary::instance();
    y = heading(y, selected(), "Adjust", "adjust", "Tint, size and gloss");
    search(LLRect(left(), y, right(), y - 32), "find", mFind, mAll ? "Find in your inventory" : "Find a texture");
    y -= 41;
    sortTiles();
    std::set<LLUUID> worn;
    const auto& list = rack.sheet(mRigs);
    const size_t across = rack.now().colours.size();
    for (const auto& [part, colour] : mCells)
        if (const size_t k = part * across + colour; k < list.size()) { worn.insert(list[k].asset); if (list[k].other.notNull()) worn.insert(list[k].other); }
    if (mAll) y = heading(y - 4, "From your inventory", "Back to " + RPCreatorDraw::fitted(rack.now().name, 110, true), "everything");
    // The name of what you point at keeps its own line, so nothing jumps.
    const auto* pointed = begins(over(), "tile:") ? library.byItem(LLUUID(over().substr(5))) : begins(over(), "dropown:") ? library.byItem(LLUUID(over().substr(8))) : nullptr;
    const std::string& name = rack.now().name;
    AeloRPDraw::text(pointed ? pointed->name : !library.edition() ? "Loading your textures\xE2\x80\xA6" : mTiles.empty() && !mFind.empty() ? "Nothing by that name."
        : mAll ? "What you click joins " + name + "." : mTiles.empty() ? "No textures yet. Upload them, or take some you have."
        : "Point at one to try it on. Click to use it.", left(), y - 7, c.muted, false, right() - left());
    y -= 22;
    constexpr S32 columns = 5, gap = 7;
    const S32 size = (right() - left() - gap * (columns - 1)) / columns;
    const auto& pictures = library.pictures();
    const auto place = [&](S32 k) { const S32 x = left() + (k % columns) * (size + gap), top = y - (k / columns) * (size + gap); return LLRect(x, top, x + size, top - size); };
    const auto door = [&](S32 k, const std::string& id, const std::string& label, const std::string& path, const std::string& hint)
    {
        const LLRect box = place(k), shape = give(box, id);
        const F32 light = hover(id);
        fill(shape, 11.f, c.text % (.04f + .08f * light));
        dashed(shape, c.text % (.28f + .4f * light));
        AeloRPDraw::icon(path, LLRect(box.getCenterX() - 9, box.getCenterY() + 15, box.getCenterX() + 9, box.getCenterY() - 3), AurexaProfileDraw::mix(c.muted, c.text, light), 2.f);
        AeloRPDraw::text(label, box.getCenterX(), box.getCenterY() - 14, AurexaProfileDraw::mix(c.muted, c.text, light), false, size - 4, 1);
        spot(box, id, hint);
    };
    S32 shown = 0;
    const auto lay = [&](size_t from, size_t to, S32 lead)
    {
        for (size_t i = from; i < to; ++i)
        {
            const S32 k = S32(i - from) + lead;
            const LLRect box = place(k);
            if (box.mBottom > mBody.mTop) continue;
            if (box.mTop < mBody.mBottom || mTiles[i].index >= pictures.size()) break;
            const auto& picture = pictures[mTiles[i].index];
            const std::string key = picture.item.asString(), id = "tile:" + key, gonner = "dropown:" + key;
            LLRect shape = give(box, id);
            const F32 light = hover(id);
            const F32 here = arrive(id, k % columns + shown / columns);
            if (here < 1.f) shape.stretch(-ll_round((1.f - here) * 9.f));
            if (const F32 on = ease("worn" + id, worn.count(picture.asset) ? 1.f : 0.f); on > .01f) ring(shape, 11.f, RPCreatorDraw::chosen() % on);
            else if (light > .01f) shape.stretch(ll_round(2.f * light));
            art(shape, 11.f, LLRPCreatorLibrary::face(picture, 128), LLColor4::white, id);
            if (!mTiles[i].tag.empty())
            {
                // Made for one rig, or a layer that goes along with another one.
                const S32 wide = llmin(size - 8, AeloRPDraw::textWidth(mTiles[i].tag, false) + 10);
                const LLRect tag(box.mLeft + 4, box.mBottom + 19, box.mLeft + 4 + wide, box.mBottom + 4);
                fill(tag, 6.f, LLColor4::black % (.62f * here));
                AeloRPDraw::text(mTiles[i].tag, tag.getCenterX(), tag.getCenterY(), LLColor4::white % here, false, wide - 4, 1);
            }
            spot(box, id);
            ++shown;
            if (i >= mOwnTiles) continue;
            const LLRect cross(box.mRight - 22, box.mTop, box.mRight, box.mTop - 22);
            if (const F32 seen = llmax(light * .8f, hover(gonner)); seen > .01f)
            {
                LLRect round(cross);
                round.stretch(-3);
                AurexaProfileDraw::ellipse(round, LLColor4::black % (.62f * seen));
                round.stretch(-4);
                AeloRPDraw::icon(AeloIcons::Icon::Close, round, LLColor4::white % seen);
            }
            spot(cross, gonner, "Take it out of " + name + ". It stays in your inventory.");
        }
        return y - ((S32(to - from) + lead + columns - 1) / columns) * (size + gap);
    };
    if (mAll || !mFind.empty())
    {
        if (mOwnTiles) y = lay(0, mOwnTiles, 0);
        if (mAll || mTiles.size() == mOwnTiles) return lay(mOwnTiles, mTiles.size(), 0);
        y = heading(y - (mOwnTiles ? 8 : 0), "From your inventory", "What you click joins " + name);
        return lay(mOwnTiles, mTiles.size(), 0);
    }
    // The first one brings more, the last one looks through everything you have.
    door(0, "uploads", "Upload", kPlus, "Upload pictures and meshes");
    door(S32(mTiles.size()) + 1, "everything", AeloRPDraw::textWidth("Inventory", false) > size - 4 ? "More" : "Inventory", "path:4,18 4,6 10,6 12,8.5 20,8.5 20,18 4,18", "Use a texture you already have");
    lay(0, mTiles.size(), 1);
    return y - ((S32(mTiles.size()) + 2 + columns - 1) / columns) * (size + gap);
}

S32 LLRPCreatorPanel::adjust(S32 y)
{
    const auto c = AeloRPDraw::colors();
    auto& rack = Rack::instance();
    y = heading(y, selected(), "Textures", "adjust");
    AeloRPDraw::text("Tint", left(), y - 17, c.muted, false, 90);
    const LLColor4 now = rack.tint(mCells, mRigs);
    const S32 count = S32(tints().size()) + 1;
    for (S32 i = 0; i < count; ++i)
    {
        const S32 x = right() - (count - i) * 30 + 6;
        const LLRect box(x, y - 5, x + 24, y - 29);
        const bool own = i == count - 1;
        const LLColor4 colour = own ? now : tints()[i];
        const bool on = !own && std::abs(now.mV[VRED] - colour.mV[VRED]) + std::abs(now.mV[VGREEN] - colour.mV[VGREEN]) + std::abs(now.mV[VBLUE] - colour.mV[VBLUE]) < .03f;
        if (on) ring(box, 12.f, RPCreatorDraw::chosen());
        AurexaProfileDraw::ellipse(box, c.text % .35f);
        LLRect inner(box);
        inner.stretch(-1);
        AurexaProfileDraw::ellipse(inner, faded(colour, 1.f));
        if (own) AeloRPDraw::icon(std::string(kPlus), LLRect(box.mLeft + 6, box.mTop - 6, box.mRight - 6, box.mBottom + 6), LLColor4::black % .75f, 2.6f);
        spot(box, "tint:" + std::to_string(i), own ? "Choose any colour" : "");
    }
    y -= 36;
    y = measure(y, "Size", "size", rack.scale(mCells, mRigs), "How large the pattern is");
    y = measure(y, "Gloss", "gloss", rack.gloss(mCells, mRigs), "How shiny it is");
    return words(y - 8, "Bumps and shine come along on their own when their files share the texture's name, like nova_top_black_normal.");
}

// ---------------------------------------------------------------- names

S32 LLRPCreatorPanel::names(S32 y)
{
    const auto c = AeloRPDraw::colors();
    auto& rack = Rack::instance();
    auto& naming = rack.naming();
    const F64 now = LLTimer::getElapsedSeconds();
    // Read again when something changed, and now and then in case a mesh came or went.
    const U64 stamp = (U64(LLRPCreatorLibrary::instance().edition()) << 32) | rack.changes();
    if (stamp != mRowsStamp || now - mRowsAt > 3.)
    {
        mRowsStamp = stamp;
        mRowsAt = now;
        mRows = rack.rows(naming.what);
        for (S32 i = 0; i < 3; ++i) mCounts[i] = i == S32(naming.what) ? S32(mRows.size()) : S32(rack.rows(Rack::What(i)).size());
    }
    y = segments(y, "what", {"Meshes " + std::to_string(mCounts[0]), "Textures " + std::to_string(mCounts[1]), "Folders " + std::to_string(mCounts[2])}, S32(naming.what));
    y = heading(y - 12, "Name them like this", "Click a word to add or remove it");
    std::vector<Choice> list;
    const auto able = Rack::words(naming.what);
    // Only a mesh can stand in one colour and wear another texture.
    Rack::Naming told = naming;
    if (naming.what != Rack::What::Meshes) std::replace(told.use.begin(), told.use.end(), std::string("Texture"), std::string("Colour"));
    for (const auto& word : told.use) if (std::find(able.begin(), able.end(), word) != able.end()) list.push_back({"word:" + word, word, "Click to leave it out", true});
    for (const auto& word : able) if (std::find(told.use.begin(), told.use.end(), word) == told.use.end())
        list.push_back({"word:" + word, word, word == "Texture" ? "The name of the texture each one wears" : "Click to add it to the end"});
    y = chips(y, list) - 9;
    const S32 half = (right() - left() - 8) / 2;
    field(LLRect(left(), y, left() + half, y - 34), "shop", naming.shop, "Your shop's name");
    {
        between(LLRect(right() - half, y, right(), y - 34), "between", {"A B", "A - B", "A_B"}, naming.between == " - " ? 1 : naming.between == "_" ? 2 : 0,
            {"Spaces between words", "Dashes between words", "Underscores between words"});
    }
    y -= 42;
    field(LLRect(left(), y, left() + half, y - 34), "replace", naming.from, "Replace");
    field(LLRect(right() - half, y, right(), y - 34), "with", naming.to, "With");
    y -= 46;
    if (mRows.empty())
        return words(y, naming.what == Rack::What::Meshes ? "None of these meshes are here right now."
            : naming.what == Rack::What::Textures ? inQuotes(rack.now().name) + " has no textures yet."
            : "No folder of yours has " + inQuotes(rack.now().key) + " in its name.");
    for (const auto& row : mRows)
    {
        const S32 top = y;
        y -= 46;
        if (y > mBody.mTop || top < mBody.mBottom) continue;
        const F32 here = arrive("name" + row.key, (mBody.mTop - top) / 46);
        fill(LLRect(left(), top, left() + ll_round(F32(right() - left()) * here), top - 1), 0.f, c.text % .09f);
        // Once the name is right the old one leaves, and the new one takes the middle and its tick.
        const F32 settled = ease("same" + row.key, row.was == row.now ? 1.f : 0.f);
        const S32 up = ll_round(9.f * settled), room = right() - left() - ll_round(26.f * settled);
        if (const F32 old = AeloMotion::clamp01(1.f - 1.6f * settled) * here; old > .01f)
            AeloRPDraw::text(row.was.empty() ? "New" : RPCreatorDraw::fitted(row.was, room, false), left(), top - 14, c.muted % old, false, room);
        field(LLRect(left() - 4, top - 22 + up, left() + room, top - 43 + up), "name:" + row.key, row.now, "", "Click to type your own", true);
        if (settled > .01f) AeloRPDraw::icon(std::string(kTick), LLRect(right() - 17, top - 15, right() - 1, top - 31), c.good % (settled * here), 2.2f);
    }
    return y;
}

// ---------------------------------------------------------------- arranging

S32 LLRPCreatorPanel::arrange(S32 y)
{
    auto& rack = Rack::instance();
    y = segments(y, "shop", {"Outfit rack", "Shop wall"}, mShop ? 1 : 0) - 14;
    if (mShop) return wallTools(y);
    if (!rack.any()) return welcome(y);
    const auto& outfit = rack.now();
    y = heading(y, "Stand them");
    y = segments(y, "air", {"On the ground", "In the air"}, outfit.air ? 1 : 0, {"Rows behind each other", "Rows above each other"}) - 10;
    const auto share = [](F32 gap) { return llclamp((gap - .04f) / .76f, 0.f, 1.f); };
    y = measure(y, "Between colours", "gapx", share(outfit.gapX));
    y = measure(y, "Between rigs", "gapy", share(outfit.gapY));
    y = words(y - 8, outfit.built ? "Rows and columns stay straight on their own." : "Used when you build the rack.");
    if (outfit.built) y = big(y - 6, "tidy", "Put everything back in its place", false, !rack.busy(), "For when a mesh was moved by hand");
    return y;
}

S32 LLRPCreatorPanel::wallTools(S32 y)
{
    const auto c = AeloRPDraw::colors();
    auto& rack = Rack::instance();
    const S32 picked = rack.picked();
    y = heading(y, picked ? std::to_string(picked) + " picked" : "Click the things in the world", picked ? "Pick none" : "", "none");
    y = big(y, "straight", "Straighten them all", true, picked > 0);
    y = words(y - 8, "Puts them flat on the wall, level and evenly spaced.");
    if (picked) y = big(y - 2, "more", "Pick more like these", false, true, "Your things close by that are the same size") - 12;
    else y -= 8;
    y = heading(y, "Line up");
    const std::array<const char*, 6> hints{"Left edges", "Centres", "Right edges", "Tops", "Middles", "Bottoms"};
    const S32 each = (right() - left() - 30) / 6;
    for (S32 i = 0; i < 6; ++i)
    {
        const LLRect box(left() + i * (each + 6), y, left() + i * (each + 6) + each, y - 40);
        const std::string id = "line:" + std::to_string(i);
        const F32 ready = able("line", picked > 1);
        fill(give(box, id), 10.f, RPCreatorDraw::lift(hover(id)) % (.5f + .5f * ready));
        AeloRPDraw::icon(std::string(kLines[i]), LLRect(box.getCenterX() - 10, box.getCenterY() + 10, box.getCenterX() + 10, box.getCenterY() - 10), c.text % (.4f + .6f * ready));
        spot(box, id, hints[i], picked > 1);
    }
    y -= 48;
    const S32 half = (right() - left() - 8) / 2;
    const LLRect space(left(), y, left() + half, y - 40), flat(right() - half, y, right(), y - 40);
    RPCreatorDraw::button(give(space, "space"), "Space evenly", false, hover("space"), able("space", picked > 1));
    spot(space, "space", "Uses the gap below", picked > 1);
    RPCreatorDraw::button(give(flat, "flat"), "Against the wall", false, hover("flat"), able("flat", picked > 0));
    spot(flat, "flat", "Finds the wall behind them", picked > 0);
    y = measure(y - 46, "Gap, " + std::to_string(ll_round(mGap * 100.f)) + " cm", "gap", (mGap - .02f) / .78f);
    y = heading(y - 10, "Move from");
    y = segments(y, "from", {"Where it is", "Wall centre", "Floor"}, mFrom) - 10;
    const std::array<const char*, 3> axes{"Across, metres", "Up, metres", "Out, metres"};
    const S32 third = (right() - left() - 16) / 3;
    for (S32 i = 0; i < 3; ++i)
    {
        const S32 x = left() + i * (third + 8);
        AeloRPDraw::text(axes[i], x, y - 8, c.muted, false, third);
        field(LLRect(x, y - 20, x + third, y - 54), "by:" + std::to_string(i), mBy[i], "0");
    }
    y = big(y - 62, "move", "Move", false, picked > 0);
    y = heading(y - 12, "Keep this group");
    field(LLRect(left(), y, right() - 78, y - 36), "group", mGroup, "Name it");
    const LLRect save(right() - 70, y, right(), y - 36);
    RPCreatorDraw::button(give(save, "keep"), "Save", false, hover("keep"), able("keep", picked > 0));
    spot(save, "keep", "Pick them all again later from the title", picked > 0);
    return y - 40;
}

// ---------------------------------------------------------------- packing

S32 LLRPCreatorPanel::pack(S32 y)
{
    const auto c = AeloRPDraw::colors();
    auto& rack = Rack::instance();
    const auto& outfit = rack.now();
    if (!outfit.built)
    {
        y = heading(y, "Build the rack first");
        return words(y, "Once every rig has its colours you can check and pack them here.");
    }
    const S32 across = S32(outfit.colours.size()), name = firstColumn(outfit.rigs, 72, across), gap = across > 7 ? 3 : 5;
    const F32 each = F32(right() - left() - name - gap * (across - 1)) / F32(across);
    const auto cellLeft = [&](S32 j) { return left() + name + ll_round(F32(j) * (each + F32(gap))); };
    {
        const LLRect box(left() - 6, y, left() + name - 4, y - 26);
        if (const F32 light = hover("addrig"); light > .01f) fill(box, 8.f, c.text % (.10f * light));
        AeloRPDraw::text("+ Rig", left(), y - 13, AurexaProfileDraw::mix(c.accent, c.text, .45f), true, name - 4);
        spot(box, "addrig", "Rez the new rig, click it in the world, then press this. It gets every colour.");
    }
    for (S32 j = 0; j < across; ++j)
    {
        // Too narrow for a name: its own colour says it better than two letters.
        const S32 middle = cellLeft(j) + S32(each) / 2;
        if (each < 40.f) dot(middle, y - 13, 10, rack.swatch(j));
        else AeloRPDraw::text(columnName(outfit.colours[j], S32(each) + 2, false), middle, y - 13, c.muted, false, S32(each) + 2, 1);
    }
    y -= 30;
    for (S32 i = 0; i < S32(outfit.rigs.size()); ++i, y -= 34)
    {
        if (y - 30 > mBody.mTop || y < mBody.mBottom) continue;
        const std::string own = std::to_string(i);
        if (mTyping == "rig:" + own) field(LLRect(left() - 4, y - 2, left() + name + 40, y - 28), mTyping, "", "");
        else
        {
            const std::string id = "rig:" + own;
            AeloRPDraw::text(outfit.rigs[i], left(), y - 15, AurexaProfileDraw::mix(c.muted, c.text, hover(id)), false, name - 4);
            spot(LLRect(left() - 6, y, left() + name - 4, y - 30), id, outfit.rigs[i] + "\nClick to rename it");
        }
        for (S32 j = 0; j < across; ++j)
        {
            // It goes in, stays out, has nothing on yet, or isn't there.
            const bool gone = rack.missing(i, j), out = rack.left(i, j), plain = rack.bare().count({i, j}) > 0;
            const LLRect box(cellLeft(j), y, cellLeft(j) + S32(each), y - 30);
            const std::string id = "mark:" + own + "," + std::to_string(j);
            const F32 light = hover(id), in = ease("in" + id, out ? 0.f : 1.f);
            const F32 made = ease("made" + id, gone && !out ? 0.f : 1.f), here = arrive(id, i + j);
            if (made < .99f) dashed(box, c.warn % ((1.f - made) * here));
            if (made > .01f) fill(give(box, id), 9.f, RPCreatorDraw::lift(light) % (made * here * (.45f + .55f * in)));
            const S32 r = ll_round((gone && !out ? 8.f : 3.f + 5.f * made) * here);
            const LLRect sign(box.getCenterX() - r, box.getCenterY() + r, box.getCenterX() + r, box.getCenterY() - r);
            if (plain && !out && !gone) RPCreatorDraw::arc(F32(box.getCenterX()), F32(box.getCenterY()), 5.5f, 1.f, 2.f, c.warn % here);
            else AeloRPDraw::icon(std::string(out ? kDash : gone ? kPlus : kTick), sign, out ? c.muted % .7f : gone ? c.warn : c.good, 2.2f);
            spot(box, id, outfit.rigs[i] + " in " + outfit.colours[j] + (out ? "\nStays out of the boxes. Click to put it back." : gone ? "\nMissing. Click to make it."
                : plain ? "\nHas nothing on yet. Click to leave it out." : "\nClick to leave it out of the boxes"));
        }
    }
    const S32 gone = S32(rack.missing().size()), bare = S32(rack.empty().size()), plain = S32(rack.bare().size());
    if (gone && !rack.busy()) y = note(y - 6, std::to_string(gone) + " missing", "make", gone == 1 ? "Make it" : "Make them", "", "leavegone", "Leave out", "They stay out of the boxes");
    if (plain && !rack.busy()) y = note(y - 6, count(plain, "has", "have") + " nothing on", "check:1", "Texture", "Shows which squares are empty", "leaveplain", "Leave out",
        plain == 1 ? "It stays on the rack, but not in the boxes" : "They stay on the rack, but not in the boxes");
    y = photos(y - 10);
    y = heading(y - 10, "Before you pack");
    y = tick(y, "check:0", "Every rig has every colour", !gone, gone ? std::to_string(gone) + " to make" : "", "");
    y = tick(y, "check:1", "Every square has a texture", !bare, bare ? std::to_string(bare) + " empty" : "", "");
    y = tick(y, "check:2", "Names are clean", outfit.clean, outfit.clean ? "" : "Fix", "");
    const bool over = rack.land() > outfit.budget;
    y = tick(y, "check:3", "Inside your land budget", !over, over ? "Over" : "", "");
    for (size_t i = 0; i < outfit.steps.size(); ++i)
    {
        const std::string index = std::to_string(i), gonner = "dropstep:" + index;
        const S32 top = y;
        y = tick(y, "step:" + index, outfit.steps[i].first, outfit.steps[i].second, "", "");
        const LLRect cross(right() - 14, top - 8, right() + 2, top - 24);
        if (const F32 light = llmax(hover("step:" + index) * .6f, hover(gonner)); light > .01f) AeloRPDraw::icon(AeloIcons::Icon::Close, cross, c.muted % light);
        spot(cross, gonner, "Remove this step");
    }
    field(LLRect(left(), y - 6, right(), y - 38), "step", "", "Add your own step");
    y -= 50;
    y = heading(y, "Buyers can");
    y = chips(y, {{"can:0", "Make copies", "", rack.can[0]}, {"can:1", "Change it", "", rack.can[1]}, {"can:2", "Give or resell", "", rack.can[2]}});
    if (rack.want[Rack::Folders]) return y;
    y = heading(y - 12, "In every box");
    std::vector<Choice> list;
    for (size_t i = 0; i < rack.extras().size(); ++i) list.push_back({"extra:" + std::to_string(i), rack.extras()[i].name, "Click to take it out"});
    y = chips(y, list);
    y = words(y - (list.empty() ? 0 : 8), "Drag a landmark, a note or your unpacker script onto this panel.");
    const S32 others = rack.outside();
    y = heading(y - 4, "Your box");
    return words(y, others == 1 ? "Picked. It is copied for each one, with your own art on it." : "Click the box you sell in, out in the world. It is copied for each one.");
}

// One button, and it takes every colour by itself. What you need to know afterwards is where they are.
S32 LLRPCreatorPanel::photos(S32 y)
{
    const auto c = AeloRPDraw::colors();
    auto& rack = Rack::instance();
    auto& shots = Photos::instance();
    const bool going = shots.busy(), saving = !going && shots.saving();
    heading(y, "Pictures");
    // What is behind them, at the end of the same line.
    static const std::array<std::pair<const char*, F32>, 4> behind{{{"Nothing behind them, ready for your own ad", 0.f}, {"On white", .98f}, {"On grey", .72f}, {"On dark", .13f}}};
    for (S32 i = 0; i < S32(behind.size()); ++i)
    {
        const std::string id = "behind:" + std::to_string(i);
        const S32 x = right() - 10 - (S32(behind.size()) - 1 - i) * 28, middle = y - 14;
        const F32 light = hover(id), on = ease("on" + id, rack.backdrop == i ? 1.f : 0.f);
        LLRect round = give(LLRect(x - 8, middle + 8, x + 8, middle - 8), id);
        LLRect outer(round), gap(round);
        outer.stretch(4);
        gap.stretch(2);
        if (on > .01f) { AurexaProfileDraw::ellipse(outer, c.text % on); AurexaProfileDraw::ellipse(gap, faded(c.surface, on)); }
        AurexaProfileDraw::ellipse(round, c.text % (.40f + .3f * light));
        round.stretch(-1);
        const F32 tone = behind[i].second;
        AurexaProfileDraw::ellipse(round, i ? LLColor4(tone, tone, tone, 1.f) : faded(c.surface, 1.f));
        if (!i) AeloRPDraw::icon(std::string("path:6,18 18,6"), round, c.muted, 2.2f);
        spot(LLRect(x - 14, middle + 14, x + 14, middle - 14), id, behind[i].first);
    }
    y -= 32;
    const S32 number = going ? 0 : shots.count();
    const std::string side = "Back too";
    const S32 wide = AeloRPDraw::textWidth(side, true) + 28;
    const LLRect whole(left(), y, right(), y - 38), back(right() - wide, y, right(), y - 38);
    const LLRect box = glide("shoot", going || saving ? whole : LLRect(left(), y, back.mLeft - 8, y - 38));
    if (going || saving)
    {
        // It fills while it works, and a click stops it.
        const F32 light = going ? hover("shoot") : 0.f, share = ease("shots", going ? shots.share() : 1.f);
        fill(box, 14.f, RPCreatorDraw::lift(light));
        if (share > .01f) fill(LLRect(box.mLeft, box.mTop, box.mLeft + llmax(28, ll_round(share * F32(box.getWidth()))), box.mBottom), 14.f, c.accent % .45f);
        AeloRPDraw::text(light > .5f ? "Stop here" : shots.progress(), box.getCenterX(), box.getCenterY(), c.text, true, box.getWidth() - 16, 1);
        spot(whole, "shoot", going ? "What it took so far is kept" : "", going);
    }
    else
    {
        ease("shots", 0.f);
        const bool can = number > 0 && !rack.busy();
        RPCreatorDraw::button(give(box, "shoot"), number ? "Take " + count(number, "picture", "pictures") : "Nothing to take yet", false, hover("shoot"), able("shoot", can));
        spot(box, "shoot", number > 1 && !rack.backs ? "Each colour by itself and one with all of them, from the side you stand on" : "From the side you stand on, with everything else hidden", can);
        const F32 light = hover("backtoo"), on = ease("onbacktoo", rack.backs ? 1.f : 0.f);
        fill(give(back, "backtoo"), 12.f, AurexaProfileDraw::mix(RPCreatorDraw::lift(light), RPCreatorDraw::chosen(), on));
        AeloRPDraw::text(side, back.getCenterX(), back.getCenterY(),
            AurexaProfileDraw::mix(AurexaProfileDraw::mix(c.muted, c.text, .4f + .6f * light), RPCreatorDraw::chosenInk(), on), rack.backs, wide - 12, 1);
        spot(back, "backtoo", "Takes each colour from behind as well");
    }
    y -= 38;
    const auto& list = shots.pictures();
    if (list.empty()) return y - 6;
    y -= 10;
    const S32 across = list.size() <= 4 ? 4 : list.size() <= 10 ? 5 : 6, gap = 6;
    const F32 each = F32(right() - left() - gap * (across - 1)) / F32(across);
    const S32 tall = S32(each);
    for (size_t i = 0; i < list.size(); ++i)
    {
        const S32 column = S32(i) % across, x = left() + ll_round(F32(column) * (each + F32(gap)));
        if (column == 0 && i) y -= tall + gap;
        if (y - tall > mBody.mTop || y < mBody.mBottom) continue;
        const auto& picture = list[i];
        const std::string id = "shot:" + std::to_string(i);
        const LLRect tile(x, y, x + tall, y - tall);
        const F32 here = arrive(id + picture.path, S32(i)), light = picture.saved ? hover(id) : 0.f;
        fill(give(tile, id), 10.f, RPCreatorDraw::lift(light) % here);
        if (picture.face.notNull() || (!picture.lost && going)) art(give(tile, id), 10.f, picture.face.get(), LLColor4::white, id + picture.path);
        spot(tile, id, picture.name + (picture.saved ? "\nClick to see the file" : ""), picture.saved);
    }
    y -= tall;
    if (going || saving || !shots.ready()) return y - 6;
    y -= 8;
    const S32 half = (right() - left() - 8) / 2;
    const LLRect open(left(), y, left() + half, y - 34), send(right() - half, y, right(), y - 34);
    RPCreatorDraw::button(give(open, "shotfolder"), "Open the folder", false, hover("shotfolder"));
    spot(open, "shotfolder", "They are saved on your computer as PNG files");
    RPCreatorDraw::button(give(send, "shotsend"), "Upload", false, hover("shotsend"));
    spot(send, "shotsend", "Puts them on your upload list. You see the price there first.");
    return y - 40;
}

// ---------------------------------------------------------------- outfits, groups and tools

S32 LLRPCreatorPanel::outfits(S32 y)
{
    const auto c = AeloRPDraw::colors();
    auto& rack = Rack::instance();
    S32 order = 0;
    const auto row = [&](const std::string& id, const std::string& name, const std::string& under, bool on, bool enabled, const auto& face, S32 icons = 0)
    {
        LLRect box(left() - 10, y, right() + 10, y - 58);
        const F32 light = hover(id), here = arrive("in" + id, order++), lit = ease("on" + id, on ? 1.f : 0.f);
        if (lit > .01f || light > .01f) fill(box, 12.f, c.text % llmax(.13f * lit, .09f * light));
        const S32 low = ll_round((1.f - here) * 10.f);
        face(give(LLRect(left(), y - 9 - low, left() + 40, y - 49 - low), id));
        const S32 room = right() - left() - 56 - icons;
        AeloRPDraw::text(RPCreatorDraw::fitted(name, room, true), left() + 52, y - 21 - low, c.text % ((enabled ? 1.f : .5f) * here), true, room);
        AeloRPDraw::text(under, left() + 52, y - 39 - low, c.muted % ((enabled ? 1.f : .7f) * here), false, room);
        spot(box, id, "", enabled);
        y -= 62;
        return box;
    };
    const auto icon = [&](const std::string& path) { return [&c, path](const LLRect& box)
    {
        fill(box, 10.f, RPCreatorDraw::lift());
        AeloRPDraw::icon(path, LLRect(box.mLeft + 11, box.mTop - 11, box.mRight - 11, box.mBottom + 11), c.muted);
    }; };
    y = heading(y, "Outfits");
    for (S32 i = 0; i < S32(rack.outfits().size()); ++i)
    {
        const auto& outfit = rack.outfits()[i];
        const bool on = i == rack.current();
        if (on && mTyping == "outfit") { field(LLRect(left(), y - 12, right(), y - 46), "outfit", "", ""); y -= 62; continue; }
        const auto box = row("outfit:" + std::to_string(i), outfit.name, count(S32(outfit.rigs.size()), "rig, ", "rigs, ")
            + (outfit.built ? count(S32(outfit.colours.size()), "colour", "colours") : "not built yet"), on, true, [&](const LLRect& face)
        {
            const LLUUID picture = on ? rack.swatch(0) : LLUUID::null;
            fill(face, 10.f, RPCreatorDraw::lift());
            if (auto* image = RPCreatorDraw::picture(picture, 64)) AeloRPDraw::rounded(face, 10.f, LLColor4::white, LLColor4::white, image);
            else AeloRPDraw::icon(AeloIcons::Icon::Outfit, LLRect(face.mLeft + 10, face.mTop - 10, face.mRight - 10, face.mBottom + 10), c.muted);
        }, on ? 68 : 0);
        if (!on) continue;
        const LLRect name(box.mRight - 76, box.getCenterY() + 14, box.mRight - 42, box.getCenterY() - 14), gone(box.mRight - 40, name.mTop, box.mRight - 8, name.mBottom);
        AeloRPDraw::icon(std::string("path:5,19 5,15 15,5 19,9 9,19 5,19"), LLRect(name.getCenterX() - 8, name.getCenterY() + 8, name.getCenterX() + 8, name.getCenterY() - 8),
            AurexaProfileDraw::mix(c.muted, c.text, hover("type:outfit")));
        spot(name, "type:outfit", "Rename it");
        AeloRPDraw::icon(AeloIcons::Icon::Close, LLRect(gone.getCenterX() - 7, gone.getCenterY() + 7, gone.getCenterX() + 7, gone.getCenterY() - 7),
            AurexaProfileDraw::mix(c.muted, c.text, hover("forget")));
        spot(gone, "forget", "Take it off this list. The meshes stay where they are.");
    }
    const S32 picked = Rack::selected();
    row("new", "New from what I selected", picked ? count(picked, "thing", "things") + " picked. Parts are found for you." : "Click the meshes in the world first", false, picked > 0, icon(kPlus));
    if (rack.groups().empty()) return y;
    y = heading(y - 12, "Groups");
    for (S32 i = 0; i < S32(rack.groups().size()); ++i)
    {
        const auto& group = rack.groups()[i];
        const std::string id = "group:" + std::to_string(i), drop = "dropgroup:" + std::to_string(i);
        const auto box = row(id, group.name, count(S32(group.ids.size()), "thing", "things"), false, true, icon(kGroup), 32);
        const LLRect gone(box.mRight - 40, box.getCenterY() + 14, box.mRight - 8, box.getCenterY() - 14);
        if (const F32 light = llmax(hover(id) * .6f, hover(drop)); light > .01f)
            AeloRPDraw::icon(AeloIcons::Icon::Close, LLRect(gone.getCenterX() - 7, gone.getCenterY() + 7, gone.getCenterX() + 7, gone.getCenterY() - 7), c.text % light);
        spot(gone, drop, "Remove this group. The things in it stay.");
    }
    return y;
}

S32 LLRPCreatorPanel::tools(S32 y)
{
    const auto c = AeloRPDraw::colors();
    search(LLRect(left(), y, right(), y - 34), "tool", mTool, "Find a tool");
    y -= 42;
    bool any = false;
    S32 order = 0;
    for (const auto& entry : entries)
    {
        if (!matches(entry, mTool)) continue;
        any = true;
        const std::string id = std::string("tool:") + entry.id;
        const LLRect whole(left() - 10, y, right() + 10, y - 38), box = glide(id, whole);
        const F32 light = hover(id), here = arrive(id, order++);
        if (light > .01f) fill(box, 11.f, c.text % (.10f * light));
        AeloRPDraw::icon(entry.icon, give(LLRect(left(), box.getCenterY() + 9, left() + 18, box.getCenterY() - 9), id), AurexaProfileDraw::mix(c.muted, c.text, light) % here);
        AeloRPDraw::text(entry.label, left() + 30, box.getCenterY(), c.text % here, false, right() - left() - 30);
        spot(whole, id);
        y -= 38;
    }
    if (!any) return words(y - 4, "No tool by that name.");
    if (!mTool.empty()) return y;
    y = heading(y - 12, "Light, for your eyes only");
    y = segments(y, "sky", {"As it is", "Daylight", "Night"}, S32(RPCreatorSky::now())) - 8;
    y = option(y, "flat", "Flat world", RPCreatorFlat::on(), "The plain render: no shadows, glow or effects. Only you see it, and it ends when you leave Creator Mode.");
    return option(y, "snap", "Snap to the grid", gSavedSettings.getBOOL("SnapEnabled"));
}

// ---------------------------------------------------------------- uploading

S32 LLRPCreatorPanel::foot() const
{
    const auto& rack = Rack::instance();
    if (mOpen == Open::Upload)
    {
        const auto tally = Upload::instance().tally();
        if (tally.ready || tally.reading || tally.going) return 84;
        if (!Upload::instance().standing().empty()) return rack.any() ? 110 : 62;
        return tally.done && rack.any() && !rack.busy() && rack.fillable() ? 62 : 0;
    }
    if (mOpen != Open::None || !rack.any()) return 0;
    return mTab == Tab::Names ? 62 : mTab == Tab::Pack && rack.now().built ? 104 : 0;
}

// Where files go in. Large while there is nothing yet, and out of the way after that.
S32 LLRPCreatorPanel::zone(S32 y, bool roomy)
{
    const auto c = AeloRPDraw::colors();
    const F32 open = ease("zone", roomy ? 1.f : 0.f);
    const S32 tall = 56 + ll_round(108.f * open);
    const LLRect box(left(), y, right(), y - tall);
    if (open > .01f)
    {
        fill(box, 14.f, c.text % (.045f * open));
        dashed(box, c.text % (.30f * open));
        // The arrow keeps rising a little, so you can see this is where things go in.
        const S32 x = box.getCenterX(), up = box.mTop - 34 + ll_round((breath() - .5f) * 5.f);
        AeloRPDraw::icon(AeloIcons::Icon::Upload, LLRect(x - 14, up + 14, x + 14, up - 14), AurexaProfileDraw::mix(c.muted, c.text, .5f) % open, 1.8f);
        // The words are gone before the buttons pass over them.
        const F32 said = AeloMotion::clamp01((open - .82f) / .18f);
        AeloRPDraw::text("Drop meshes and pictures here", x, box.mTop - 68, c.text % said, true, box.getWidth() - 20, 1);
        AeloRPDraw::text("or choose them", x, box.mTop - 87, c.muted % said, false, box.getWidth() - 20, 1);
    }
    const S32 in = ll_round(10.f * open), middle = box.getCenterX();
    const LLRect meshes(box.mLeft + in, box.mBottom + 46, middle - 4, box.mBottom + 10), pictures(middle + 4, meshes.mTop, box.mRight - in, meshes.mBottom);
    RPCreatorDraw::button(give(meshes, "choose:0"), "+ Meshes", false, hover("choose:0"));
    spot(meshes, "choose:0", "Second Life takes .dae, .glb and .gltf");
    RPCreatorDraw::button(give(pictures, "choose:1"), "+ Pictures", false, hover("choose:1"));
    spot(pictures, "choose:1", "PNG, JPG, TGA or BMP");
    return y - tall;
}

namespace
{
// Detail levels are kept in three settings, so they are the same next time.
AeloLodPolicy::Shares pageLods()
{
    return {gSavedSettings.getF32("AeloCreatorLodMedium"), gSavedSettings.getF32("AeloCreatorLodLow"), gSavedSettings.getF32("AeloCreatorLodLowest")};
}
void keepLods(const AeloLodPolicy::Shares& shares)
{
    // Whole per cent, so a preset is recognised again and the numbers stay still.
    const auto whole = [](F32 share) { return share > 0.f ? F32(ll_round(AeloLodPolicy::clean(share) * 100.f)) / 100.f : 0.f; };
    gSavedSettings.setF32("AeloCreatorLodMedium", whole(shares.medium));
    gSavedSettings.setF32("AeloCreatorLodLow", whole(shares.low));
    gSavedSettings.setF32("AeloCreatorLodLowest", whole(shares.lowest));
}
}

S32 LLRPCreatorPanel::uploads(S32 y)
{
    auto& up = Upload::instance();
    const auto tally = up.tally();
    // What just came in is on top, so the page goes there.
    if (mNews != up.news()) { mNews = up.news(); showAt(0, 1); }
    y = zone(y, !tally.files);
    if (!tally.files)
    {
        y = words(y - 14, "You see the price of every file before anything is sent. Name them like outfit_top_black and they find their own place on the rack.");
        return heading(y - 6, "Detail levels and physics", "Full uploader", "tool:mesh", "The viewer's own mesh window, with every setting");
    }
    const auto& rack = Rack::instance();
    const bool own = rack.any() && std::none_of(up.files().begin(), up.files().end(), [](const Upload::File& file) { return file.kind == Upload::Kind::Mesh && file.state != Upload::State::Done; });
    y = heading(y - 8, count(tally.files, "file", "files") + (own ? " for " + rack.now().name : ""), tally.done && !tally.going ? "Clear finished" : "", "cleardone", "They stay in your inventory");
    bool meshes = false;
    // A row may go while we draw, never while we count.
    for (const auto& file : up.files())
    {
        y = fileRow(y, file);
        meshes |= file.kind == Upload::Kind::Mesh && file.state != Upload::State::Done;
    }
    if (!meshes) return y;
    y = heading(y - 10, "For the meshes", "Full uploader", "tool:mesh", "The viewer's own mesh window, with detail levels and physics");
    y = option(y, "joints", "Keep joint positions", up.joints(), "For bodies and heads that were made with their own bone positions");
    y = option(y, "inside", "Bring the pictures inside them", up.textures(), "Uploads the textures a mesh file carries as well. The price includes them.");
    // Detail levels: how much of a mesh stays when it is seen from further away.
    const auto lods = pageLods();
    const std::string chosen = AeloLodPolicy::preset(lods);
    y = heading(y - 10, "Detail levels (LODs)", chosen == "custom" ? "Your own" : "", "", "");
    std::vector<Choice> ways;
    for (const auto& one : AeloLodPolicy::presets) ways.push_back({std::string("lod:") + one.id, one.name, one.hint, chosen == one.id});
    y = chips(y, ways) - 8;
    const auto seen = AeloLodPolicy::shown(lods);
    const auto level = [&](const char* name, const char* id, F32 share, const char* hint)
    {
        y = measure(y, llformat("%s  %d%%", name, ll_round(share * 100.f)), id, AeloLodPolicy::dial(share), hint);
    };
    level("Medium", "lodset:2", seen.medium, "How much of the mesh stays a few steps away");
    level("Low", "lodset:1", seen.low, "How much stays from across a room or a street");
    level("Lowest", "lodset:0", seen.lowest, "How much stays from far off");
    return words(y - 4, "More holds a mesh's shape from further away and costs more land impact. The prices above follow by themselves. "
        "Your own name_LOD2, _LOD1 and _LOD0 files beside a mesh are used as they are.");
}

S32 LLRPCreatorPanel::fileRow(S32 y, const Upload::File& file)
{
    using State = Upload::State;
    const auto c = AeloRPDraw::colors();
    const bool mesh = file.kind == Upload::Kind::Mesh, trouble = file.state == State::Failed || file.state == State::Unsure;
    const bool open = trouble || file.state == State::Ready || file.state == State::Waiting || file.state == State::Checking;
    const S32 room = right() - left() - 54 - 26;
    // What you should know about it, in one line, or more when something is wrong.
    std::string text, more;
    const std::string cost = file.price > 0 ? "L$" + UploadPolicy::grouped(file.price) : file.price == 0 ? "no charge" : "";
    switch (file.state)
    {
    case State::Waiting: text = file.told.empty() ? "In line" : file.told; break;
    case State::Checking: text = mesh ? "Checking its shape and price\xE2\x80\xA6" : "Getting it ready\xE2\x80\xA6"; break;
    case State::Agreed: text = "Next in line"; break;
    case State::Sending: text = "Uploading\xE2\x80\xA6"; break;
    case State::Done: text = file.placed ? (mesh ? "In the world" : "On the rack") : "In your inventory"; break;
    case State::Failed:
    case State::Unsure: more = file.told; break;
    case State::Ready:
        if (mesh)
        {
            text = UploadPolicy::grouped(file.triangles) + (file.triangles == 1 ? " triangle" : " triangles") + (file.rigged ? ", rigged" : "");
            if (!file.bones) more = "Its bones have names Second Life doesn't know, so it would go up without its rigging.";
        }
        else
        {
            text = std::to_string(file.width) + " \xC3\x97 " + std::to_string(file.height);
            if (file.wasWide) text += ", was " + std::to_string(file.wasWide) + " \xC3\x97 " + std::to_string(file.wasHigh);
        }
        text += " \xC2\xB7 " + cost;
        if (!file.told.empty()) more = file.told;
        break;
    }
    std::vector<std::string> lines;
    for (size_t at = 0; at < more.size();)
    {
        size_t end = at, best = std::string::npos;
        while (end != std::string::npos)
        {
            end = more.find(' ', end + 1);
            if (AeloRPDraw::textWidth(more.substr(at, end == std::string::npos ? end : end - at), false) > room) break;
            best = end;
            if (end == std::string::npos) { best = more.size(); break; }
        }
        if (best == std::string::npos) best = end == std::string::npos ? more.size() : end;
        lines.push_back(more.substr(at, best - at));
        at = best + 1;
        if (lines.size() == 4) break;
    }
    const S32 under = S32(lines.size()) * 16 + (trouble ? 32 : 0);
    const S32 tall = llmax(58, (text.empty() ? 30 : 46) + under + 8);
    if (y - tall > mBody.mTop || y < mBody.mBottom) return y - tall;

    const std::string key = file.id.asString(), id = "file:" + key;
    // When one goes, the others close the gap.
    LLRect box = glide("row" + key, LLRect(left() - 8, y, right() + 8, y - tall + 4));
    const F32 here = arrive(id, (mBody.mTop - y) / 58);
    box.translate(0, -ll_round((1.f - here) * 12.f));
    const std::string drop = "dropfile:" + key;
    const F32 light = open ? llmax(hover(id), hover("type:" + id), hover(drop)) : 0.f;
    if (light > .01f) fill(box, 12.f, c.text % (.06f * light));
    const LLRect face(left(), box.mTop - 7, left() + 42, box.mTop - 49);
    if (file.face.notNull() && mesh) fill(face, 10.f, RPCreatorDraw::lift());
    art(face, 10.f, file.face.get(), mesh ? (c.light ? LLColor4(.62f, .63f, .70f, 1.f) : LLColor4::white) : LLColor4::white, key + std::to_string(file.edition),
        file.state == State::Waiting || file.state == State::Checking);
    if (file.face.isNull())
        AeloRPDraw::icon(mesh ? AeloIcons::Icon::Mesh : AeloIcons::Icon::Image, LLRect(face.mLeft + 11, face.mTop - 11, face.mRight - 11, face.mBottom + 11), c.muted % (.8f * here));
    const S32 x = left() + 54, first = box.mTop - 19;
    spot(LLRect(left() - 8, y, right() + 8, y - tall + 4), id);
    if (open) field(LLRect(x - 4, first + 11, x + room, first - 11), id, file.name, "", "Click to rename it", true);
    else AeloRPDraw::text(RPCreatorDraw::fitted(file.name, room, true), x, first, c.text % here, true, room);
    S32 line = first - 19;
    if (!text.empty())
    {
        // The price is what you look for, so it stands out.
        const size_t dot = file.state == State::Ready ? text.rfind("\xC2\xB7") : std::string::npos;
        if (dot != std::string::npos)
        {
            const std::string front = text.substr(0, dot + 2) + " ";
            AeloRPDraw::text(front, x, line, c.muted % here, false, room);
            AeloRPDraw::text(cost, x + AeloRPDraw::textWidth(front, false), line, c.text % here, true, 90);
        }
        else AeloRPDraw::text(text, x, line, c.muted % here, false, room);
        line -= 17;
    }
    for (const auto& part : lines) { AeloRPDraw::text(part, x, line, c.warn % here, false, room + 10); line -= 16; }
    if (trouble)
    {
        const LLRect again(x - 2, line + 6, x + 78, line - 20);
        const std::string own = "again:" + key;
        RPCreatorDraw::button(give(again, own), "Try again", false, hover(own));
        spot(again, own, file.state == State::Unsure ? "Only when it isn't in your inventory, or you would pay twice" : "Read and price this file again");
    }
    if (file.state == State::Checking || file.state == State::Sending)
        RPCreatorDraw::bar(LLRect(x, box.mTop - 47, x + room, box.mTop - 50), -1.f, file.state == State::Sending ? c.accent : c.text % .35f);
    const LLRect side(right() - 18, face.getCenterY() + 9, right(), face.getCenterY() - 9);
    if (file.state == State::Done)
    {
        LLRect tick_(side);
        tick_.stretch(ll_round((1.f - arrive("done" + key)) * 6.f) - 1);
        AeloRPDraw::icon(std::string(kTick), tick_, c.good, 2.4f);
    }
    else if (open)
    {
        if (light > .01f) AeloRPDraw::icon(AeloIcons::Icon::Close, LLRect(side.mLeft + 2, side.mTop - 2, side.mRight - 2, side.mBottom + 2), AurexaProfileDraw::mix(c.muted, c.text, hover(drop)) % light);
        spot(LLRect(side.mLeft - 4, side.mTop + 6, side.mRight + 6, side.mBottom - 6), drop, "Take it off the list");
    }
    return y - tall;
}

void LLRPCreatorPanel::uploadBottom(S32 y)
{
    const auto c = AeloRPDraw::colors();
    auto& up = Upload::instance();
    auto& rack = Rack::instance();
    const auto tally = up.tally();
    if (tally.ready || tally.reading || tally.going)
    {
        const S32 have = up.purse(), middle = y - 7;
        const bool poor = !tally.going && tally.price > S64(have);
        AeloRPDraw::text("You have L$" + UploadPolicy::grouped(have), left(), middle, poor ? c.warn : c.muted, poor, 170);
        if (poor)
        {
            const LLRect box(right() - 60, middle + 11, right() + 6, middle - 11);
            if (const F32 light = hover("buy"); light > .01f) fill(box, 8.f, c.text % (.10f * light));
            AeloRPDraw::text("Buy L$", right(), middle, AurexaProfileDraw::mix(c.accent, c.text, .45f), true, 60, 2);
            spot(box, "buy", "You need L$" + UploadPolicy::grouped(tally.price - have) + " more. Opens the viewer's own window.");
        }
        else if (tally.ready && !tally.reading && !tally.going) AeloRPDraw::text("L$" + UploadPolicy::grouped(have - tally.price) + " after this", right(), middle, c.muted, false, 150, 2);
        y -= 22;
        if (tally.going)
        {
            const S32 whole = llmax(1, up.running()), gone = llclamp(whole - tally.going, 0, whole - 1);
            const LLRect box(left(), y, right() - 72, y - 40), stop(right() - 64, y, right(), y - 40);
            fill(box, 14.f, RPCreatorDraw::lift());
            const F32 share = ease("run", F32(gone) / F32(whole));
            if (share > .01f) fill(LLRect(box.mLeft, box.mTop, box.mLeft + llmax(28, ll_round(share * F32(box.getWidth()))), box.mBottom), 14.f, c.accent % .45f);
            AeloRPDraw::text("Uploading " + std::to_string(gone + 1) + " of " + std::to_string(whole), box.getCenterX(), box.getCenterY(), c.text, true, box.getWidth() - 16, 1);
            RPCreatorDraw::button(give(stop, "halt"), "Stop", false, hover("halt"));
            spot(stop, "halt", "What is already on its way still arrives");
            mAskFiles = 0;
            return;
        }
        // A click counts for the files and the price you could read, and for nothing else.
        if (tally.ready != mAskFiles || tally.price != mAskPrice)
        {
            mAskFiles = tally.ready;
            mAskPrice = tally.price;
            mAskSince = LLTimer::getElapsedSeconds();
        }
        big(y, "send", UploadPolicy::button(tally), true, tally.ready && !tally.reading && !poor, poor ? "You don't have enough L$" : "Sends each file once, for exactly this price");
        return;
    }
    mAskFiles = 0;
    if (const S32 waiting = S32(up.standing().size()))
    {
        const bool busy = rack.busy();
        // A rack holds 20 rigs, so the buttons say how many go now. The rest keep waiting here.
        const S32 most = Rack::kMostRigs, room = rack.room();
        const std::string label = busy ? rack.progress() : waiting == 1 ? "Stand it up"
            : waiting > most ? "Stand the first " + std::to_string(most) + " up" : "Stand all " + std::to_string(waiting) + " up";
        y = big(y, "stand", label, true, !busy, waiting > most ? "One rack holds 20 rigs. The others wait here for the next one."
            : "They line up in front of you and become an outfit");
        if (rack.any())
            big(y - 8, "join", (room && room < waiting ? "Add " + std::to_string(room) + " to " : "Add to ") + inQuotes(rack.now().name), false, !busy && room,
                !room ? "That rack is full. It holds 20 rigs." : room < waiting ? "That rack has room for " + std::to_string(room) + " more"
                : "Each one becomes a new rig on the rack you have open");
        return;
    }
    if (tally.done && rack.any() && !rack.busy() && rack.fillable()) big(y, "fill", "Fill the squares", true, true, "Matches the names of your textures to the parts and colours");
}

// Files are held over the viewer: the whole panel opens up for them.
void LLRPCreatorPanel::held()
{
    const S32 files = Upload::instance().hovering();
    const F32 here = ease("held", files ? 1.f : 0.f);
    if (here < .01f) return;
    static S32 last = 1;
    if (files) last = files;
    const auto c = AeloRPDraw::colors();
    LLRect box(getLocalRect());
    box.stretch(-3);
    fill(box, RPCreatorDraw::kPaneRadius - 3.f, faded(c.surface, .985f * here));
    box.stretch(-11 + ll_round((1.f - here) * 8.f));
    fill(box, 16.f, c.accent % (.12f * here));
    dashed(box, c.accent % here);
    const S32 x = box.getCenterX(), y = box.getCenterY() + 18 + ll_round((breath() - .5f) * 8.f);
    AeloRPDraw::icon(AeloIcons::Icon::Upload, LLRect(x - 22, y + 22, x + 22, y - 22), c.accent % here, 1.8f);
    // Its words are gone before the page shows through again.
    const F32 said = AeloMotion::clamp01(here * 2.f - 1.f);
    AeloRPDraw::text(last == 1 ? "Let go to add it" : "Let go to add " + std::to_string(last) + " files", x, box.getCenterY() - 28, c.text % said, true, box.getWidth() - 20, 1);
    AeloRPDraw::text("Nothing is sent yet", x, box.getCenterY() - 47, c.muted % said, false, box.getWidth() - 20, 1);
}

void LLRPCreatorPanel::stand(bool join)
{
    auto& up = Upload::instance();
    const S32 most = join ? Rack::instance().room() : Rack::kMostRigs;
    std::vector<Rack::Guest> list;
    std::vector<LLUUID> items;
    for (const auto* file : up.standing())
    {
        if (S32(list.size()) == most) break;
        list.push_back({file->item, file->name, file->size, llmax(1, file->pieces)});
        items.push_back(file->item);
    }
    if (Rack::instance().bring(list, join, up.with(items), [](const std::vector<LLUUID>& late) { Upload::instance().placed(late, false); })) up.placed(items);
}

// ---------------------------------------------------------------- what the clicks do

void LLRPCreatorPanel::press(const std::string& id)
{
    auto& rack = Rack::instance();
    auto& naming = rack.naming();
    const bool many = gKeyboard && (gKeyboard->currentMask(true) & (MASK_CONTROL | MASK_SHIFT));
    if (id == "which") show(mOpen == Open::None ? Open::Outfits : Open::None);
    else if (id == "undo") { if (rack.canUndo()) rack.undo(); else RPCreatorMode::action("undo"); }
    else if (id == "tools") RPCreatorMode::action("find");
    else if (id == "leave") RPCreatorMode::leave();
    // Uploading
    else if (id == "uploads") show(mOpen == Open::Upload ? Open::None : Open::Upload);
    else if (begins(id, "choose:")) Upload::instance().choose(number(id, 7) == 1 ? Upload::Kind::Picture : Upload::Kind::Mesh);
    else if (begins(id, "file:")) return;
    else if (begins(id, "dropfile:")) Upload::instance().remove(LLUUID(id.substr(9)));
    else if (begins(id, "again:")) Upload::instance().retry(LLUUID(id.substr(6)));
    else if (id == "cleardone") Upload::instance().removeDone();
    else if (id == "joints") Upload::instance().setJoints(!Upload::instance().joints());
    else if (id == "inside") Upload::instance().setTextures(!Upload::instance().textures());
    else if (begins(id, "lod:"))
    {
        AeloLodPolicy::Shares shares;
        if (AeloLodPolicy::find(id.substr(4).c_str(), shares)) keepLods(shares);
    }
    else if (id == "send")
    {
        // The price has to be the one that was on the button, and you need a moment to read it.
        if (mAskFiles > 0 && LLTimer::getElapsedSeconds() - mAskSince > .35) Upload::instance().upload(mAskFiles, mAskPrice);
    }
    else if (id == "halt") Upload::instance().stop();
    else if (id == "buy") LLFloaterBuyCurrency::buyCurrency();
    else if (id == "stand" || id == "join") stand(id == "join");
    else if (begins(id, "tab:")) show(Tab(llclamp(number(id, 4), 0, 3)));
    else if (begins(id, "type:"))
    {
        const std::string key = id.substr(5);
        std::string value;
        if (key == "find") value = mFind;
        else if (key == "tool") value = mTool;
        else if (key == "shop") value = naming.shop;
        else if (key == "replace") value = naming.from;
        else if (key == "with") value = naming.to;
        else if (key == "group") value = mGroup;
        else if (begins(key, "by:")) value = mBy[llclamp(number(key, 3), 0, 2)];
        else if (begins(key, "name:")) { for (const auto& row : mRows) if (row.key == key.substr(5)) value = row.now; }
        else if (begins(key, "file:")) { if (const auto* file = Upload::instance().file(LLUUID(key.substr(5)))) value = file->name; }
        else if (rack.any())
        {
            if (key == "outfit") value = rack.now().name;
            else if (key == "budget") value = std::to_string(rack.now().budget);
            else if (begins(key, "rig:") && number(key, 4) < S32(rack.now().rigs.size())) value = rack.now().rigs[llmax(0, number(key, 4))];
        }
        type(key, value);
    }
    else if (begins(id, "clear:")) live(id.substr(6), "");
    // Outfits and groups
    else if (id == "start" || id == "new" || id == "fresh") { if (rack.start(Upload::instance().with())) show(Tab::Textures); }
    else if (id == "mine") rack.selectMine();
    else if (id == "none") LLSelectMgr::instance().deselectAll();
    else if (begins(id, "outfit:"))
    {
        rack.use(number(id, 7));
        if (mTab == Tab::Arrange && mShop) mShop = false;
        show(Open::None);
    }
    else if (id == "forget") rack.forget(rack.current());
    else if (begins(id, "group:")) { rack.useGroup(number(id, 6)); showWall(); }
    else if (begins(id, "dropgroup:")) rack.dropGroup(number(id, 10));
    // Textures
    else if (id == "addrig") rack.addRig();
    else if (begins(id, "found:")) { if (const size_t index = size_t(number(id, 6)); index < rack.found().size()) { rack.found()[index].on = !rack.found()[index].on; rack.touch(); } }
    else if (id == "build") rack.build();
    else if (id == "allrigs") mRigs.clear();
    else if (begins(id, "only:")) chooseRig(number(id, 5));
    else if (id == "everything") mAll = !mAll;
    else if (begins(id, "dropown:")) rack.drop(LLUUID(id.substr(8)));
    else if (id == "addcolour")
    {
        const S32 was = S32(rack.now().colours.size());
        rack.addColour("");
        mAdded = S32(rack.now().colours.size()) > was ? was : -1;
    }
    else if (begins(id, "col:")) chooseColour(number(id, 4));
    else if (begins(id, "row:"))
    {
        mCells.clear();
        for (S32 j = 0; rack.any() && j < S32(rack.now().colours.size()); ++j) mCells.insert({number(id, 4), j});
    }
    else if (begins(id, "cell:"))
    {
        if (const size_t comma = id.find(','); comma != std::string::npos) choose(number(id, 5), number(id, comma + 1), many);
    }
    else if (id == "fill") { show(Tab::Textures); rack.fill(); }
    else if (id == "make") rack.make(rack.missing());
    else if (id == "adjust") mAdjust = !mAdjust;
    else if (begins(id, "tile:")) rack.put(LLUUID(id.substr(5)), mCells, mRigs);
    else if (begins(id, "tint:"))
    {
        if (mCells.empty()) { RPCreatorMode::notify("Pick a square first."); return; }
        if (const size_t index = size_t(number(id, 5)); index < tints().size()) rack.setTint(mCells, mRigs, tints()[index]);
        else
        {
            const LLColor4 now = rack.tint(mCells, mRigs);
            mPicker->set(now);
            mPicker->setOriginal(now);
            mPicker->showPicker(true);
        }
    }
    // Names
    else if (begins(id, "what:")) { naming.what = Rack::What(llclamp(number(id, 5), 0, 2)); mRowsAt = 0.; }
    else if (begins(id, "word:"))
    {
        const std::string word = id.substr(5);
        // A colour or a texture says the same thing, so one takes the other's place.
        const std::string twin = word == "Texture" ? "Colour" : word == "Colour" ? "Texture" : "";
        const auto at = std::find(naming.use.begin(), naming.use.end(), word), other = std::find(naming.use.begin(), naming.use.end(), twin);
        if (at != naming.use.end()) naming.use.erase(at);
        else if (other == naming.use.end()) naming.use.push_back(word);
        else if (naming.what == Rack::What::Meshes) *other = word;
        else naming.use.erase(other);
        rack.saveNaming();
        mRowsAt = 0.;
    }
    else if (begins(id, "between:")) { naming.between = number(id, 8) == 1 ? " - " : number(id, 8) == 2 ? "_" : " "; rack.saveNaming(); mRowsAt = 0.; }
    else if (id == "rename") { rack.rename(naming.what); mRowsAt = 0.; }
    // Arranging
    else if (begins(id, "shop:")) { mShop = number(id, 5) == 1; resetScroll(); }
    else if (begins(id, "air:")) rack.setAir(number(id, 4) == 1);
    else if (id == "tidy") rack.setGap(false, rack.now().gapX, true);
    else if (id == "straight") rack.straighten();
    else if (id == "more") rack.pickMore();
    else if (begins(id, "line:")) rack.lineUp(Rack::Line(llclamp(number(id, 5), 0, 5)));
    else if (id == "space") rack.spaceOut(mGap, true, true);
    else if (id == "flat") rack.againstWall();
    else if (begins(id, "from:")) mFrom = llclamp(number(id, 5), 0, 2);
    else if (id == "move")
    {
        LLVector3 by;
        for (S32 i = 0; i < 3; ++i)
        {
            std::string text = mBy[i];
            std::replace(text.begin(), text.end(), ',', '.');
            char* end = nullptr;
            by.mV[i] = std::strtof(text.c_str(), &end);
            if (end == text.c_str() || *end || !std::isfinite(by.mV[i]) || std::abs(by.mV[i]) > 100.f)
            { RPCreatorMode::notify("Use numbers, like 0.25."); return; }
        }
        rack.move(Rack::From(mFrom), by);
    }
    else if (id == "keep")
    {
        if (mGroup.empty()) type("group", ""); else { rack.keepGroup(mGroup); mGroup.clear(); }
    }
    // Packing
    else if (begins(id, "rig:"))
    {
        if (const S32 index = number(id, 4); rack.any() && index >= 0 && index < S32(rack.now().rigs.size())) type(id, rack.now().rigs[index]);
    }
    else if (begins(id, "mark:"))
    {
        const size_t comma = id.find(',');
        if (comma == std::string::npos) return;
        const S32 rig = number(id, 5), colour = number(id, comma + 1);
        if (rack.left(rig, colour)) rack.leave({{rig, colour}}, false);
        else if (rack.missing(rig, colour)) rack.make({{rig, colour}});
        else rack.leave({{rig, colour}}, true);
    }
    else if (id == "leavegone") rack.leave(rack.missing(), true);
    else if (id == "leaveplain") { const std::vector<Cell> list(rack.bare().begin(), rack.bare().end()); rack.leave(list, true); }
    else if (begins(id, "check:"))
        switch (number(id, 6))
        {
        case 0: if (const auto list = rack.missing(); !list.empty()) rack.make(list); break;
        case 1:
            // The squares, and only the rigs they are empty on.
            if (const auto list = rack.empty(); !list.empty())
            {
                mCells = list;
                mColumn = list.begin()->second;
                mRigs.clear();
                for (const auto& [rig, colour] : rack.bare()) mRigs.insert(rig);
            }
            show(Tab::Textures);
            break;
        case 2: naming.what = Rack::What::Meshes; show(Tab::Names); break;
        default: type("budget", std::to_string(rack.now().budget)); break;
        }
    else if (begins(id, "step:")) rack.step(number(id, 5));
    else if (begins(id, "dropstep:")) rack.dropStep(number(id, 9));
    else if (begins(id, "can:")) { if (const auto why = rack.buyers(llclamp(number(id, 4), 0, 2)); !why.empty()) RPCreatorMode::notify(why); }
    else if (begins(id, "extra:")) rack.dropExtra(number(id, 6));
    else if (begins(id, "box:")) rack.wants(number(id, 4));
    else if (id == "pack") rack.pack();
    // Its pictures
    else if (id == "shoot") { if (Photos::instance().busy()) Photos::instance().stop(); else Photos::instance().start(); }
    else if (begins(id, "behind:")) { rack.backdrop = llclamp(number(id, 7), 0, 3); rack.touch(); }
    else if (id == "backtoo") { rack.backs = !rack.backs; rack.touch(); }
    else if (id == "shotfolder" || begins(id, "shot:")) Photos::instance().reveal();
    else if (id == "shotsend") { Photos::instance().upload(); show(Open::Upload); }
    // All tools
    else if (begins(id, "sky:")) RPCreatorSky::show(RPCreatorSky::Look(llclamp(number(id, 4), 0, 2)));
    else if (id == "flat")
    {
        const bool flat = !RPCreatorFlat::on();
        gSavedSettings.setBOOL("AeloCreatorFlatWorld", flat);
        RPCreatorMode::notify(flat ? "Flat world: no shadows, glow or effects. Only you see it." : "The world is drawn in full again.");
    }
    else if (id == "snap") gSavedSettings.setBOOL("SnapEnabled", !gSavedSettings.getBOOL("SnapEnabled"));
    else if (begins(id, "tool:"))
    {
        const std::string tool = id.substr(5);
        if (mOpen == Open::Tools) show(Open::None);
        RPCreatorMode::action(tool);
    }
}

void LLRPCreatorPanel::twice(const std::string& id)
{
    // A quick second click on a button is not a second order.
    static const std::set<std::string> once{"build", "pack", "make", "rename", "fill", "leave", "forget", "addrig", "start", "new", "fresh", "undo",
        "send", "halt", "stand", "join", "buy", "uploads", "tools", "cleardone", "mine", "none", "which", "adjust", "everything", "leavegone", "leaveplain",
        "shoot", "shotfolder", "shotsend"};
    if (once.count(id)) return;
    for (const char* kind : {"tile:", "dropown:", "dropgroup:", "dropstep:", "dropfile:", "again:", "choose:", "tool:", "outfit:", "shot:"}) if (begins(id, kind)) return;
    auto& rack = Rack::instance();
    if (!rack.any()) { press(id); return; }
    const auto name = [this](const std::string& kind, S32 index, const std::vector<std::string>& list)
    { if (index >= 0 && index < S32(list.size())) type(kind + std::to_string(index), list[index]); };
    if (begins(id, "col:")) name("colour:", number(id, 4), rack.now().colours);
    else if (begins(id, "row:")) name("part:", number(id, 4), rack.now().parts);
    else if (id == "addcolour") name("colour:", mAdded, rack.now().colours); // the first click added it, the second names it
    else press(id);
}

void LLRPCreatorPanel::slide(const std::string& id, F32 value, bool first, bool done)
{
    auto& rack = Rack::instance();
    if (id == "size") rack.setScale(mCells, mRigs, value, first, done);
    else if (id == "gloss") rack.setGloss(mCells, mRigs, value, first, done);
    else if (id == "gapx" || id == "gapy") rack.setGap(id == "gapy", .04f + .76f * value, done);
    else if (id == "gap") { mGap = .02f + .78f * value; if (rack.picked() > 1) rack.spaceOut(mGap, first, done); }
    else if (begins(id, "lodset:")) keepLods(AeloLodPolicy::moved(pageLods(), number(id, 7), AeloLodPolicy::fromDial(value)));
}

bool LLRPCreatorPanel::carry(const std::string& id)
{
    if (!begins(id, "tile:")) return false;
    auto* item = gInventory.getItem(LLUUID(id.substr(5)));
    if (!item) return false;
    // Onto a square, onto the clothes, or anywhere the viewer takes a texture.
    gFocusMgr.setMouseCapture(nullptr);
    LLToolDragAndDrop::getInstance()->beginDrag(LLViewerAssetType::lookupDragAndDropType(item->getType()), item->getUUID(), LLToolDragAndDrop::SOURCE_AGENT);
    return true;
}

bool LLRPCreatorPanel::handleDragAndDrop(S32 x, S32 y, MASK mask, bool drop, EDragAndDropType type, void* data,
                                         EAcceptance* accept, std::string& tooltip)
{
    *accept = ACCEPT_NO;
    const auto* item = type == DAD_CATEGORY || type == DAD_NONE ? nullptr : static_cast<LLInventoryItem*>(data);
    if (!item || !gInventory.getItem(item->getUUID()) || mOpen != Open::None) return true;
    auto& rack = Rack::instance();
    if (mTab == Tab::Textures && (type == DAD_TEXTURE || type == DAD_MATERIAL) && rack.any())
    {
        for (const auto& [box, cell] : mSquares)
        {
            if (!box.pointInRect(x, y) || !mBody.pointInRect(x, y)) continue;
            // Dropping on one of several picked squares fills them all.
            const Cells cells = mCells.count(cell) ? mCells : Cells{cell};
            *accept = ACCEPT_YES_COPY_SINGLE;
            tooltip = describe(cells);
            if (!drop) { tryOn(item->getUUID(), cells, mRigs); return true; }
            mCells = cells;
            mColumn = cell.second;
            rack.put(item->getUUID(), cells, mRigs);
            return true;
        }
    }
    else if (mTab == Tab::Pack && rack.any() && !rack.want[Rack::Folders])
    {
        *accept = ACCEPT_YES_COPY_SINGLE;
        tooltip = "Goes in every box";
        if (drop) rack.addExtra(item->getUUID());
    }
    return true;
}
