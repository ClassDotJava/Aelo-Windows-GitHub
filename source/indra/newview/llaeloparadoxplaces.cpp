// SPDX-License-Identifier: LGPL-2.1-only
// See llaeloparadoxplaces.h.
#include "llviewerprecompiledheaders.h"

#include "llaeloparadoxplaces.h"
#include "llaelomoments.h"
#include "llaurexarlv.h"
#include "llagent.h"
#include "llapp.h"
#include "lldir.h"
#include "llfile.h"
#include "llframetimer.h"
#include "llgl.h"
#include "llimagejpeg.h"
#include "llrender.h"
#include "llrendertarget.h"
#include "llsdserialize.h"
#include "llviewercontrol.h"
#include "llviewerregion.h"
#include "workqueue.h"

#include <ctime>

namespace AeloParadox::Places
{
namespace
{
constexpr F64 QUIET = 25., AGAIN = 300.; // seconds after you came, and between two pictures
constexpr F32 SAME = 48.f;               // metres: closer than this is the same place

struct Picture { std::string file; LLPointer<LLImageRaw> raw; };
struct State
{
    LLUUID agent;
    std::string folder;
    std::vector<Moment> list;   // the newest first
    Moment here;                // where you are now. Its picture is what is left if you log out here
    bool away = false;          // between two places
    bool want = false;          // a picture of the newest or of this place is to be drawn
    bool kept = true;
    F64 pictureAt = 0.;
    LLRenderTarget sheet;
    S32 cw = 0, ch = 0;
    std::vector<Picture> loaded;
    // On its way back from the graphics card.
    GLsync fence = nullptr;
    U32 buffer = 0;
    std::string reading;
};
// Never destroyed: a picture may still be on its way when the viewer closes.
State& state() { static State* one = new State; return *one; }

bool allowed() { return gSavedSettings.getBOOL("AeloParadoxKeep") && !AurexaRLV::blocked("showloc"); }
std::string pathOf(const std::string& file, bool distances) { return state().folder + gDirUtilp->getDirDelimiter() + file + (distances ? "-d.jpg" : ".jpg"); }
std::string listPath() { return state().folder + gDirUtilp->getDirDelimiter() + "places.xml"; }
F64 today() { return F64(time_corrected()); }
void drop(const Moment& m)
{
    if (m.file.empty()) return;
    for (const bool d : {false, true}) if (const std::string path = pathOf(m.file, d); LLFile::isfile(path)) LLFile::remove(path);
}

LLSD written(const Moment& m)
{
    LLSD out;
    out["file"] = m.file; out["region"] = m.region; out["when"] = m.when; out["shape"] = m.shape;
    out["at"] = m.within.getValue();
    return out;
}
Moment readFrom(const LLSD& in)
{
    Moment m;
    m.file = in["file"].asString(); m.region = in["region"].asString(); m.when = in["when"].asReal();
    m.shape = llclamp(F32(in["shape"].asReal()), .3f, 6.f);
    m.within.setValue(in["at"]);
    // Only names we gave ourselves.
    if (m.file.empty() || m.file.size() > 40 || m.file.find_first_not_of("0123456789-") != std::string::npos || !m.within.isFinite()) m.region.clear();
    return m;
}
void save()
{
    const State& s = state();
    if (s.folder.empty()) return;
    LLSD all;
    all["places"] = LLSD::emptyArray();
    for (const Moment& m : s.list) if (m.seen) all["places"].append(written(m));
    if (s.here.seen) all["here"] = written(s.here);
    llofstream file(listPath(), std::ios::out | std::ios::trunc);
    if (file.is_open()) LLSDSerialize::toPrettyXML(all, file);
}
S32 freeCell()
{
    const State& s = state();
    for (S32 c = 0; c < CELLS; ++c)
        if (c != s.here.cell && std::none_of(s.list.begin(), s.list.end(), [c](const Moment& m) { return m.cell == c; })) return c;
    return -1;
}
void trim(size_t most)
{
    State& s = state();
    while (s.list.size() > most) { drop(s.list.back()); s.list.pop_back(); }
}

// Both files of one picture as one: light, and distance in the clear channel.
LLPointer<LLImageRaw> opened(const std::string& path)
{
    LLPointer<LLImageJPEG> jpeg = new LLImageJPEG;
    LLPointer<LLImageRaw> raw = new LLImageRaw;
    if (LLApp::isExiting() || !jpeg->load(path) || jpeg->getWidth() < 64 || jpeg->getWidth() > 4096 || jpeg->getHeight() < 64 || jpeg->getHeight() > 4096 ||
        !jpeg->decode(raw, 0.f) || raw->isBufferInvalid()) return nullptr;
    return raw;
}
LLPointer<LLImageRaw> together(const std::string& light, const std::string& distance, S32 w, S32 h)
{
    LLPointer<LLImageRaw> a = opened(light), b = a.notNull() ? opened(distance) : nullptr;
    if (a.isNull() || b.isNull() || a->getComponents() != 3 || (b->getComponents() != 1 && b->getComponents() != 3)) return nullptr;
    if ((a->getWidth() != w || a->getHeight() != h) && !a->scale(w, h)) return nullptr;
    if ((b->getWidth() != w || b->getHeight() != h) && !b->scale(w, h)) return nullptr;
    LLPointer<LLImageRaw> out = new LLImageRaw(U16(w), U16(h), 4);
    if (out->isBufferInvalid()) return nullptr;
    const U8 *p = a->getData(), *q = b->getData();
    U8* to = out->getData();
    const S32 step = b->getComponents();
    for (S32 i = 0; i < w * h; ++i, p += 3, q += step, to += 4) { to[0] = p[0]; to[1] = p[1]; to[2] = p[2]; to[3] = q[0]; }
    return out;
}
void load(const Moment& m)
{
    State& s = state();
    const auto main = LL::WorkQueue::getInstance("mainloop"), worker = LL::WorkQueue::getInstance("General");
    if (!main || !worker || !s.cw) return;
    main->postTo(worker, [light = pathOf(m.file, false), distance = pathOf(m.file, true), w = s.cw, h = s.ch] { return together(light, distance, w, h); },
        [file = m.file, agent = s.agent](LLPointer<LLImageRaw> raw)
        {
            State& s = state();
            if (agent != s.agent) return;
            if (raw.notNull()) { s.loaded.push_back({file, raw}); return; }
            // Without its picture it is no place to go back to.
            s.list.erase(std::remove_if(s.list.begin(), s.list.end(), [&](const Moment& m) { return m.file == file && !m.seen; }), s.list.end());
        });
}
void readList()
{
    State& s = state();
    s.list.clear(); s.loaded.clear(); s.here = Moment();
    s.away = s.want = false;
    s.folder = gDirUtilp->getExpandedFilename(LL_PATH_PER_SL_ACCOUNT, "aelo_paradox");
    if (s.folder.empty()) return;
    LLSD all;
    llifstream file(listPath());
    if (!file.is_open() || LLSDSerialize::fromXML(all, file) == LLSDParser::PARSE_FAILURE) return;
    // The last place of the time before counts as one you left.
    if (all.has("here")) s.list.push_back(readFrom(all["here"]));
    for (auto i = all["places"].beginArray(); i != all["places"].endArray(); ++i) s.list.push_back(readFrom(*i));
    s.list.erase(std::remove_if(s.list.begin(), s.list.end(), [](const Moment& m) { return m.region.empty(); }), s.list.end());
    trim(KEPT);
    for (S32 i = 0; i < S32(s.list.size()); ++i) s.list[size_t(i)].cell = i;
}
bool same(const Moment& a, const Moment& b) { return a.region == b.region && dist_vec(a.within, b.within) < SAME; }
void settle()
{
    // You are somewhere: it needs a cell, and it is no longer behind you.
    State& s = state();
    for (auto i = s.list.begin(); i != s.list.end();) if (same(*i, s.here)) { drop(*i); i = s.list.erase(i); } else ++i;
    trim(KEPT);
    s.here.cell = freeCell();
    s.pictureAt = LLFrameTimer::getElapsedSeconds() + QUIET;
}
std::string newName()
{
    static U32 count = 0;
    return llformat("%lld-%u", (long long)today(), ++count);
}
Moment* pictured()
{
    State& s = state();
    if (s.away) return s.list.empty() ? nullptr : &s.list.front();
    return &s.here;
}
} // namespace

void tick(bool busy)
{
    State& s = state();
    const bool may = allowed();
    if (s.kept && !gSavedSettings.getBOOL("AeloParadoxKeep") && s.agent.notNull()) forget();
    s.kept = gSavedSettings.getBOOL("AeloParadoxKeep");
    if (gAgentID.isNull() || !may) return;
    if (s.agent != gAgentID)
    {
        s.agent = gAgentID;
        readList();
        if (s.cw) for (const Moment& m : s.list) load(m);
    }
    const auto* region = gAgent.getRegion();
    if (s.away || !region || region->getName().empty()) return;
    const bool first = s.here.region.empty();
    if (!first && s.here.region != region->getName())
    {
        // Walked over, or went while another theme was worn: the picture is of somewhere else.
        drop(s.here);
        s.here.file.clear(); s.here.seen = false;
        s.pictureAt = LLFrameTimer::getElapsedSeconds() + QUIET;
    }
    s.here.region = region->getName();
    s.here.within = gAgent.getPositionAgent();
    s.here.when = today();
    if (first) settle();
    if (!busy && s.here.cell >= 0 && LLFrameTimer::getElapsedSeconds() > s.pictureAt)
    {
        s.pictureAt = LLFrameTimer::getElapsedSeconds() + AGAIN;
        s.want = true;
    }
}

const Moment* slot(S32 which)
{
    const State& s = state();
    if (which < 0 || !allowed()) return nullptr;
    for (const Moment& m : s.list) if (m.seen && which-- == 0) return &m;
    return nullptr;
}
std::string when(S32 which)
{
    const Moment* m = slot(which);
    if (!m) return std::string();
    const F64 now = today(), ago = now - m->when;
    if (ago < 180.) return "Just now";
    if (ago < 3600.) return llformat("%d minutes ago", S32(ago / 60.));
    const time_t then = time_t(m->when), t = time_t(now);
    const std::tm a = *std::localtime(&then), b = *std::localtime(&t);
    std::tm midnight = b;
    midnight.tm_hour = midnight.tm_min = midnight.tm_sec = 0;
    const F64 days = (F64(std::mktime(&midnight)) - m->when) / 86400.;
    if (days <= 0.) return a.tm_hour < 12 ? "This morning" : a.tm_hour < 18 ? "This afternoon" : "This evening";
    if (days <= 1.) return a.tm_hour >= 18 ? "Last night" : "Yesterday";
    static const char* const week[] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
    static const char* const year[] = {"January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"};
    if (days <= 6.) return week[llclamp(a.tm_wday, 0, 6)];
    return llformat("%d ", a.tm_mday) + year[llclamp(a.tm_mon, 0, 11)];
}

void leaving()
{
    State& s = state();
    if (s.away || !allowed() || s.here.region.empty() || s.here.cell < 0) return;
    s.here.when = today();
    s.list.insert(s.list.begin(), s.here);
    s.here = Moment();
    s.away = s.want = true;
}
bool arrived()
{
    State& s = state();
    const auto* region = gAgent.getRegion();
    if (!s.away) return true;
    s.away = false;
    s.here = Moment();
    if (!region) return true;
    s.here.region = region->getName();
    s.here.within = gAgent.getPositionAgent();
    s.here.when = today();
    if (!s.list.empty() && s.list.front().region == s.here.region && dist_vec(s.list.front().within, s.here.within) < 12.f)
    {
        // It did not work out: you never left.
        s.here = s.list.front();
        s.list.erase(s.list.begin());
        return false;
    }
    settle();
    save();
    return true;
}
Going go(S32 which)
{
    const Moment* m = slot(which);
    if (!m) return Going::Nowhere;
    if (AurexaRLV::blocked("tploc") || AurexaRLV::blocked("tplm") || (gAgent.isSitting() && AurexaRLV::blocked("unsit"))) return Going::Blocked;
    if (same(*m, state().here) && dist_vec(m->within, gAgent.getPositionAgent()) < 12.f) return Going::Here;
    AeloMoments::Place to;
    to.region = m->region;
    to.x = S32(m->within.mV[VX]); to.y = S32(m->within.mV[VY]); to.z = S32(m->within.mV[VZ]);
    AeloMoments::go(to, nullptr);
    return Going::Yes;
}
void forget()
{
    State& s = state();
    for (const Moment& m : s.list) drop(m);
    drop(s.here);
    if (!s.folder.empty() && LLFile::isfile(listPath())) LLFile::remove(listPath());
    s.list.clear(); s.loaded.clear(); s.reading.clear();
    s.here = Moment();
    s.away = s.want = false;
}

// ---------------------------------------------------------------- pictures
bool prepare(U32 width, U32 height)
{
    State& s = state();
    if (s.cw) return s.sheet.isComplete();
    const S32 w = llclamp(S32(width), 320, 1600) & ~7, h = llclamp(ll_round(F32(w) * height / llmax(1u, width)), 160, 1600) & ~7;
    if (!s.sheet.allocate(U32(w * ACROSS), U32(h * (CELLS / ACROSS)), GL_RGBA8, false, LLTexUnit::TT_TEXTURE, LLTexUnit::TMG_AUTO)) return false;
    s.sheet.bindTarget();
    glClearColor(.86f, .83f, .95f, .6f);
    s.sheet.clear(GL_COLOR_BUFFER_BIT);
    s.sheet.flush();
    glClearColor(0.f, 0.f, 0.f, 0.f);
    s.cw = w; s.ch = h;
    for (Moment& m : s.list) { m.seen = false; load(m); }
    s.here.seen = false;
    return true;
}
LLRenderTarget& sheet() { return state().sheet; }
void shares(F32 view, F32* to)
{
    const State& s = state();
    for (S32 i = 0; i < CELLS * 4; ++i) to[i] = i % 4 < 2 ? 1.f : 0.f;
    const auto put = [&](const Moment& m)
    {
        if (m.cell < 0) return;
        to[m.cell * 4] = llmin(1.f, view / m.shape);
        to[m.cell * 4 + 1] = llmin(1.f, m.shape / view);
    };
    for (const Moment& m : s.list) put(m);
    put(s.here);
}
bool wanted(S32* where)
{
    State& s = state();
    const Moment* m = pictured();
    if (!s.want || !s.cw || !m || m->cell < 0) return false;
    where[0] = m->cell % ACROSS * s.cw; where[1] = m->cell / ACROSS * s.ch; where[2] = s.cw; where[3] = s.ch;
    return true;
}
void drawn()
{
    State& s = state();
    Moment* m = pictured();
    s.want = false;
    if (!m || m->cell < 0) return;
    // A new picture gets new files: the old ones may still be being read.
    const std::string old = m->file;
    m->file = newName(); m->seen = true;
    const S32 x = m->cell % ACROSS * s.cw, y = m->cell / ACROSS * s.ch, bytes = s.cw * s.ch * 4;
    if (!old.empty()) { Moment gone; gone.file = old; drop(gone); }
    if (s.folder.empty()) return;
    // One at a time. The one before it is forgotten if it is not back yet.
    if (s.fence) { glDeleteSync(s.fence); s.fence = nullptr; }
    GLint read = 0, pack = 0, alignment = 4;
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &read);
    glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING, &pack);
    glGetIntegerv(GL_PACK_ALIGNMENT, &alignment);
    U32 from = 0;
    glGenFramebuffers(1, &from);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, from);
    glFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, s.sheet.getTexture(), 0);
    if (!s.buffer)
    {
        glGenBuffers(1, &s.buffer);
        glBindBuffer(GL_PIXEL_PACK_BUFFER, s.buffer);
        glBufferData(GL_PIXEL_PACK_BUFFER, bytes, nullptr, GL_STREAM_READ);
    }
    else glBindBuffer(GL_PIXEL_PACK_BUFFER, s.buffer);
    glPixelStorei(GL_PACK_ALIGNMENT, 4);
    glReadPixels(x, y, s.cw, s.ch, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    s.fence = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
    s.reading = m->file;
    glPixelStorei(GL_PACK_ALIGNMENT, alignment);
    glBindBuffer(GL_PIXEL_PACK_BUFFER, GLuint(pack));
    glBindFramebuffer(GL_READ_FRAMEBUFFER, GLuint(read));
    glDeleteFramebuffers(1, &from);
}
void work()
{
    State& s = state();
    if (s.fence && glClientWaitSync(s.fence, 0, 0) != GL_TIMEOUT_EXPIRED)
    {
        glDeleteSync(s.fence);
        s.fence = nullptr;
        const S32 count = s.cw * s.ch;
        const auto worker = LL::WorkQueue::getInstance("General");
        std::string all(size_t(count) * 4, '\0');
        GLint pack = 0;
        glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING, &pack);
        glBindBuffer(GL_PIXEL_PACK_BUFFER, s.buffer);
        const void* data = glMapBufferRange(GL_PIXEL_PACK_BUFFER, 0, GLsizeiptr(count) * 4, GL_MAP_READ_BIT);
        if (data) std::memcpy(all.data(), data, all.size());
        const bool fine = data && glUnmapBuffer(GL_PIXEL_PACK_BUFFER);
        glBindBuffer(GL_PIXEL_PACK_BUFFER, GLuint(pack));
        if (fine && worker && !s.reading.empty())
        {
            LLFile::mkdir(s.folder);
            worker->post([all = std::move(all), w = s.cw, h = s.ch, light = pathOf(s.reading, false), distance = pathOf(s.reading, true)]
            {
                // Closing the viewer never waits for this.
                if (LLApp::isExiting()) return;
                LLPointer<LLImageRaw> a = new LLImageRaw(U16(w), U16(h), 3), b = new LLImageRaw(U16(w), U16(h), 1);
                if (a->isBufferInvalid() || b->isBufferInvalid()) return;
                const U8* p = reinterpret_cast<const U8*>(all.data());
                U8 *q = a->getData(), *d = b->getData();
                for (S32 i = 0; i < w * h; ++i, p += 4, q += 3) { q[0] = p[0]; q[1] = p[1]; q[2] = p[2]; d[i] = p[3]; }
                for (const bool far_ : {true, false})
                {
                    LLPointer<LLImageJPEG> jpeg = new LLImageJPEG;
                    jpeg->setEncodeQuality(far_ ? 90 : 91);
                    if (LLApp::isExiting() || !jpeg->encode(far_ ? b : a, 0.f)) return;
                    jpeg->save(far_ ? distance : light);
                }
            });
            save();
        }
        s.reading.clear();
    }
    // One in each frame.
    if (s.loaded.empty() || !s.cw) return;
    const Picture one = s.loaded.back();
    s.loaded.pop_back();
    for (Moment& m : s.list)
        if (m.file == one.file && !m.seen && m.cell >= 0 && one.raw->getWidth() == s.cw && one.raw->getHeight() == s.ch)
        {
            gGL.flush();
            gGL.getTexUnit(0)->bindManual(LLTexUnit::TT_TEXTURE, s.sheet.getTexture(), true);
            glTexSubImage2D(GL_TEXTURE_2D, 0, m.cell % ACROSS * s.cw, m.cell / ACROSS * s.ch, s.cw, s.ch, GL_RGBA, GL_UNSIGNED_BYTE, one.raw->getData());
            glGenerateMipmap(GL_TEXTURE_2D);
            gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
            m.seen = true;
        }
}
void release()
{
    State& s = state();
    if (s.fence) glDeleteSync(s.fence);
    if (s.buffer) glDeleteBuffers(1, &s.buffer);
    s.fence = nullptr; s.buffer = 0; s.reading.clear();
    s.sheet.release();
    s.cw = s.ch = 0;
    s.loaded.clear();
    // Their files bring them back.
    for (Moment& m : s.list) m.seen = false;
    s.here.seen = false;
}
} // namespace AeloParadox::Places
