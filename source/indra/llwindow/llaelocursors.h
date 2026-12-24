/** Original Aelo cursor selection. LGPL-2.1-only. */
#pragma once

#include "llwindow.h"
#include <array>
#include <string>
#include <string_view>
#include <vector>
#include <cstdint>
#include <utility>
#include <algorithm>
#include <cmath>

namespace AeloCursors
{
enum class Style { Viewer, Aelo, Frosted, Rose, PixelBlush=4096, InkMischief, KoiGarden, Meridian, Sidekick, Trace, Rift, WildCard,
                   Graffiti, Switchboard, Papercraft, Ghostlight, Typeset, Drift, Chroma, Frequency, Mono,
                   NoirStudio, Aura, Oxblood, Archive, Afterimage, MilkAndHoney, Titanium, BlushIndex };
struct Design
{
    ECursorType type;
    const char* name;
    const wchar_t* resource;
    int x, y;
};

inline constexpr std::array designs{
    Design{UI_CURSOR_ARROW, "pointer", L"AELO_POINTER", 5, 3},
    Design{UI_CURSOR_HAND, "hand", L"AELO_HAND", 14, 4},
    Design{UI_CURSOR_TOOLPAN, "grab", L"AELO_GRAB", 16, 15},
    Design{UI_CURSOR_TOOLGRAB, "grabbing", L"AELO_GRABBING", 16, 15},
    Design{UI_CURSOR_IBEAM, "text", L"AELO_TEXT", 16, 16},
    Design{UI_CURSOR_SIZEWE, "sizewe", L"AELO_SIZEWE", 16, 16},
    Design{UI_CURSOR_SIZENS, "sizens", L"AELO_SIZENS", 16, 16},
    Design{UI_CURSOR_SIZENWSE, "sizenwse", L"AELO_SIZENWSE", 16, 16},
    Design{UI_CURSOR_SIZENESW, "sizenesw", L"AELO_SIZENESW", 16, 16},
    Design{UI_CURSOR_ARROW, "frost_pointer", L"AELO_FROST_POINTER", 5, 3},
    Design{UI_CURSOR_HAND, "frost_hand", L"AELO_FROST_HAND", 14, 4},
    Design{UI_CURSOR_ARROW, "rose_pointer", L"AELO_ROSE_POINTER", 5, 3},
    Design{UI_CURSOR_HAND, "rose_hand", L"AELO_ROSE_HAND", 14, 4},
};

inline Style style = Style::Viewer;
// Pointer size people choose: 1 is normal. Newview sets it from AeloCursorScale.
inline float scale = 1.f;
inline float clampScale(float value) { return std::clamp(value, .75f, 3.f); }
inline bool scaled() { return std::abs(clampScale(scale) - 1.f) > .01f; }
// Pixel side for a pointer at this screen dpi and the chosen size.
inline int sideFor(unsigned dpi)
{
    // Whole steps of 4 pixels keep the number of cached pointers small.
    const int side = int(std::lround(32.f * float(dpi) / 96.f * clampScale(scale) / 4.f)) * 4;
    return std::clamp(side, 16, 128);
}
inline constexpr std::array<int, 3> sizes{32, 64, 128};
inline constexpr std::size_t themedDesigns = 9;
inline constexpr std::array<std::string_view, 36> themePacks{
    "dashboard", "white_matte", "modern", "glass", "y2k",
    "sims", "macos", "lofi", "windows11", "pupcore", "cutecore",
    "night_drive", "porcelain", "crimson_court", "gothic_eclipse", "lofi_afterhours",
    "sakura_daydream", "velvet_senpai", "static_hearts", "seaside_reverie", "mecha_pulse",
    "cozy_breeze", "dreem", "moonveil", "contact_sheet", "glasshouse", "deep_current", "velvet_hour", "arcade_cabinet",
    "paper_district", "sample_room", "night_service", "kitty_hotline",
    "chromaforge", "lumen_grove", "sunstone_relay",
};
inline constexpr std::size_t designCount = designs.size() + themePacks.size() * themedDesigns;
inline constexpr std::size_t firstThemeStyle = std::size_t(Style::Rose) + 1;
// Generated-only native themes reserve a cache slot without claiming bundled files.
inline constexpr std::array<std::string_view,25> generatedThemes{
    "pixel_blush", "ink_mischief", "koi_garden", "meridian", "sidekick", "trace", "rift", "wildcard",
    "graffiti", "switchboard", "papercraft", "ghostlight", "typeset", "drift", "chroma", "frequency", "mono",
    "noir_studio", "aura", "oxblood", "archive", "afterimage", "milk_and_honey", "titanium", "blush_index"};
inline constexpr std::size_t firstGeneratedStyle = std::size_t(Style::PixelBlush);
// The OS cursor caches have a separate slot for each wing position, including
// resized pointers on Windows. Animation never replaces handles in use.
inline constexpr std::size_t dragonflyPoses = 3;
inline constexpr std::size_t firstPose = themePacks.size()+generatedThemes.size();
inline constexpr std::size_t generatedStyleCount = firstPose+dragonflyPoses;
inline std::size_t wingFrame=0;
static_assert(std::size_t(Style::BlushIndex) == firstGeneratedStyle + generatedThemes.size() - 1);
inline std::size_t generatedIndex(Style selected)
{
    if(selected==Style::KoiGarden && wingFrame) return firstPose+wingFrame-1;
    const auto chosen = std::size_t(selected);
    return chosen >= firstGeneratedStyle ? themePacks.size() + chosen - firstGeneratedStyle : chosen - firstThemeStyle;
}

inline Style select(int preference, std::string_view theme)
{
    if (preference >= 1 && preference <= 4) return Style(preference - 1);
    if (theme == "isoline") theme = "white_matte";
    if (theme == "isoline_dark") theme = "dashboard";
    for (std::size_t i = 0; i < generatedThemes.size(); ++i)
        if (generatedThemes[i] == theme) return Style(firstGeneratedStyle + i);
    for (std::size_t i = 0; i < themePacks.size(); ++i)
        if (themePacks[i] == theme) return Style(firstThemeStyle + i);
    return Style::Aelo;
}

struct PixelCursor
{
    int side=0,hotX=0,hotY=0;
    // Premultiplied RGBA, top row first, suitable for native alpha cursors.
    std::vector<unsigned char> rgba;
    std::uint64_t fingerprint=0;
};
using CursorSizes = std::array<PixelCursor,sizes.size()>;
struct CursorPose
{
    CursorSizes pointer,link;
};
struct GeneratedArtwork
{
    std::string theme;
    CursorSizes pointer,link;
    std::vector<CursorPose> poses;
};
inline GeneratedArtwork generatedArtwork;
inline std::string pendingGeneratedTheme;
inline std::uint64_t generatedRevision=0;
inline void clearGenerated()
{
    if(generatedArtwork.theme.empty()&&pendingGeneratedTheme.empty())return;
    generatedArtwork={};pendingGeneratedTheme.clear();wingFrame=0;++generatedRevision;
}
inline void beginGenerated(const std::string& theme)
{
    generatedArtwork={};pendingGeneratedTheme=theme;wingFrame=0;++generatedRevision;
}
inline bool waitingForGenerated(Style selected)
{
    return !pendingGeneratedTheme.empty()&&selected==select(0,pendingGeneratedTheme);
}
inline void publishGenerated(GeneratedArtwork value)
{
    generatedArtwork=std::move(value);pendingGeneratedTheme.clear();wingFrame=0;++generatedRevision;
}
inline void updateDragonfly(double seconds,bool motion)
{
    if(style!=Style::KoiGarden || generatedArtwork.poses.size()!=dragonflyPoses) return;
    // Two short wingbeats, then a rest. Reduced motion uses the spread wings.
    constexpr std::array<std::size_t,18> poses{0,1,2,3,2,1,0,1,2,3,2,1,0,0,0,0,0,0};
    const auto index=std::size_t(std::max(0.,seconds)*12.)%poses.size();
    const auto next=motion?poses[index]:0;
    if(next!=wingFrame){wingFrame=next;++generatedRevision;}
}
inline const PixelCursor* generatedFor(ECursorType cursor,Style selected,size_t size)
{
    if(generatedArtwork.theme.empty()||selected!=select(0,generatedArtwork.theme)||size>=sizes.size())return nullptr;
    const auto* pose=wingFrame && wingFrame<=generatedArtwork.poses.size()?&generatedArtwork.poses[wingFrame-1]:nullptr;
    const auto* frame=cursor==UI_CURSOR_HAND?&(pose?pose->link:generatedArtwork.link)[size]:
        cursor==UI_CURSOR_ARROW||cursor==UI_CURSOR_WORKING?&(pose?pose->pointer:generatedArtwork.pointer)[size]:nullptr;
    return frame&&!frame->rgba.empty()?frame:nullptr;
}

// Shrinks premultiplied pixel art to a smaller side by averaging the source
// pixels each output pixel covers. The hotspot moves with the art.
inline PixelCursor resized(const PixelCursor& source, int side)
{
    PixelCursor out;
    const int from = source.side;
    if (from <= 0 || side <= 0 || source.rgba.size() != size_t(from) * size_t(from) * 4) return out;
    if (side == from) return source;
    out.side = side;
    out.hotX = std::clamp(int(std::lround(float(source.hotX) * side / from)), 0, side - 1);
    out.hotY = std::clamp(int(std::lround(float(source.hotY) * side / from)), 0, side - 1);
    out.fingerprint = source.fingerprint ^ (std::uint64_t(side) << 56);
    out.rgba.assign(size_t(side) * size_t(side) * 4, 0);
    const float step = float(from) / float(side);
    for (int y = 0; y < side; ++y)
        for (int x = 0; x < side; ++x)
        {
            // Area covered in the source, at least one pixel wide when growing.
            const float x0 = x * step, x1 = std::max(x0 + 1.f, (x + 1) * step);
            const float y0 = y * step, y1 = std::max(y0 + 1.f, (y + 1) * step);
            float sum[4] = {0, 0, 0, 0}, weight = 0;
            for (int sy = int(y0); sy < int(std::ceil(y1)) && sy < from; ++sy)
            {
                const float wy = std::min(y1, sy + 1.f) - std::max(y0, float(sy));
                for (int sx = int(x0); sx < int(std::ceil(x1)) && sx < from; ++sx)
                {
                    const float w = wy * (std::min(x1, sx + 1.f) - std::max(x0, float(sx)));
                    if (w <= 0.f) continue;
                    const auto* p = &source.rgba[(size_t(sy) * from + sx) * 4];
                    for (int c = 0; c < 4; ++c) sum[c] += p[c] * w;
                    weight += w;
                }
            }
            auto* o = &out.rgba[(size_t(y) * side + x) * 4];
            for (int c = 0; c < 4; ++c)
                o[c] = (unsigned char)std::clamp(int(std::lround(weight > 0.f ? sum[c] / weight : 0.f)), 0, 255);
        }
    return out;
}

// An enamel compass needle with a jewel at the pivot. Its tip stays fixed
// when a link opens the brass sight. Rasterize once per style, never per tick.
inline GeneratedArtwork meridianNeedle()
{
    GeneratedArtwork art;
    art.theme="meridian";
    for (bool link : {false,true})
    {
        PixelCursor src;
        src.side=128;
        src.hotX=12;
        src.hotY=8;
        src.fingerprint=link?0x4d4552494449414eULL:0x4d4552494449414fULL;
        src.rgba.resize(128*128*4);
        constexpr unsigned ink=0x0c1b35u, sea=0x14575du, gilt=0xe3aa58u, ivory=0xfff9deu;
        for (int j=0;j<128;++j)
        for (int i=0;i<128;++i)
        {
            const float x=(i+.5f)/4.f-3.f, y=(j+.5f)/4.f-2.f;
            const float along=x*.55f+y*.835f, across=std::abs(x*.835f-y*.55f);
            const float r=std::hypot(x-10.f,y-15.f);
            unsigned paint=0;
            if (link && r<10.7f && r>7.4f) paint=r<9.9f && r>8.2f?gilt:ink;
            const float edge=std::min(along*.36f,(27.f-along)*.62f)-across;
            if (edge>-.75f && x>-.8f && y>-.8f)
                paint=edge<.35f?ink:edge<1.2f?ivory:x*.835f>y*.55f?sea:ink;
            if (r<5.f) paint=r>4.f?ink:r>3.f?gilt:sea;
            if (std::abs(x-10.f)*1.3f+std::abs(y-15.f)<3.2f) paint=ivory;
            if (!paint) continue;
            auto* pixel=&src.rgba[(j*128+i)*4];
            pixel[0]=(paint>>16)&255u;
            pixel[1]=(paint>>8)&255u;
            pixel[2]=paint&255u;
            pixel[3]=255;
        }
        auto& frames=link?art.link:art.pointer;
        for(size_t i=0;i<sizes.size();++i) frames[i]=resized(src,sizes[i]);
    }
    return art;
}

// A pearl pointer with the companion's cobalt casing and projector lens.
// The hotspot stays on the nose when the link indicator lights up.
inline GeneratedArtwork sidekickPointer()
{
    GeneratedArtwork art;
    art.theme = "sidekick";
    constexpr unsigned shell = 0xfffaf5u, edge = 0x11263du, cobalt = 0x184ca9u;
    for (bool link : {false, true})
    {
        PixelCursor src;
        src.side = 128;
        src.hotX = 12;
        src.hotY = 8;
        src.fingerprint = link ? 0x534944454B49434BULL : 0x534944454B49434CULL;
        src.rgba.resize(128 * 128 * 4);
        for (int j = 0; j < 128; ++j)
        for (int i = 0; i < 128; ++i)
        {
            const float x = (i + .5f) / 4.f - 3.f, y = (j + .5f) / 4.f - 2.f;
            const float along = x * .6f + y * .8f, across = x * .8f - y * .6f;
            const float bevel = std::min(.39f * along - std::abs(across), 16.f + .68f * std::abs(across) - along);
            const float lens = std::hypot(x - 11.f, y - 15.f);
            unsigned color = 0;
            if (bevel > -.8f && along > -.65f)
                color = bevel < .35f ? edge : bevel < 1.45f && across < 0.f ? cobalt : shell;
            if (lens < 5.2f)
                color = lens > 4.3f ? edge : lens > 3.3f ? shell : lens > 2.2f ? cobalt : link ? 0xff8525u : 0x50f6ffu;
            if (link && lens > 6.6f && lens < 8.2f && along > 18.f)
                color = lens > 7.8f ? edge : 0xff8525u;
            if (!color) continue;
            auto* pixel = &src.rgba[(j * 128 + i) * 4];
            pixel[0] = (color >> 16) & 255u;
            pixel[1] = (color >> 8) & 255u;
            pixel[2] = color & 255u;
            pixel[3] = 255;
        }
        auto& frames = link ? art.link : art.pointer;
        for (size_t i = 0; i < sizes.size(); ++i) frames[i] = resized(src, sizes[i]);
    }
    return art;
}

// TRACE keeps the tip intact while a few scan lines split off the tail.
inline GeneratedArtwork tracePointer()
{
    GeneratedArtwork art;
    art.theme = "trace";
    constexpr unsigned dark = 0x020905u, jade = 0x69ffaeu, pearl = 0xeafff5u, cyan = 0x89e7ffu;
    for (bool link : {false, true})
    {
        PixelCursor src;
        src.side = 128;
        src.hotX = 12;
        src.hotY = 8;
        src.fingerprint = link ? 0x54524143454C4E4BULL : 0x5452414345415257ULL;
        src.rgba.resize(128 * 128 * 4);
        for (int j = 0; j < 128; ++j)
        for (int i = 0; i < 128; ++i)
        {
            const float y = (j + .5f) / 4.f - 2.f;
            const float x = (i + .5f) / 4.f - 3.f;
            const float shift = y > 14.f && y < 15.5f ? 2.4f : y > 18.f && y < 19.f ? -1.4f : 0.f;
            const float along = (x - shift) * .6f + y * .8f;
            const float across = (x - shift) * .8f - y * .6f;
            const float edge = std::min(.41f * along - std::abs(across), 15.f + .77f * std::abs(across) - along);
            unsigned color = 0;
            if (along > -.55f && edge > -.95f)
                color = edge < .15f ? dark : edge < 1.65f ? pearl : across < -.5f ? jade : dark;
            if (x > 14.f && x < 23.f && y > 17.f && y < 18.5f) color = cyan;
            if (x > 16.f && x < 19.f && y > 21.f && y < 23.f) color = jade;
            if (link)
            {
                const float r = std::abs(x - 19.f) + std::abs(y - 20.f);
                if (r < 7.f) color = r > 5.5f ? dark : r > 3.f ? jade : pearl;
            }
            if (!color) continue;
            auto* pixel = &src.rgba[(j * 128 + i) * 4];
            pixel[0] = (color >> 16) & 255u;
            pixel[1] = (color >> 8) & 255u;
            pixel[2] = color & 255u;
            pixel[3] = 255;
        }
        auto& frames = link ? art.link : art.pointer;
        for (size_t i = 0; i < sizes.size(); ++i) frames[i] = resized(src, sizes[i]);
    }
    return art;
}

// Paint in 32-point coordinates relative to the same fixed nib for links and
// arrows. Generate all three density variants only when a theme is selected.
template<class Paint>
inline GeneratedArtwork signaturePointer(const char* theme, std::uint64_t key, Paint paint)
{
    GeneratedArtwork art;
    art.theme = theme;
    for (bool link : {false,true})
    {
        PixelCursor src;
        src.side = 128;
        src.hotX = 12;
        src.hotY = 8;
        src.fingerprint = key + (link ? 1u : 0u);
        src.rgba.resize(128 * 128 * 4);
        for (int j = 0; j < 128; ++j)
        for (int i = 0; i < 128; ++i)
        {
            const unsigned color = paint((i + .5f) * .25f - 3.f, (j + .5f) * .25f - 2.f, link);
            if (!color) continue;
            auto* pixel = &src.rgba[(j * 128 + i) * 4];
            pixel[0] = (color >> 16) & 255u;
            pixel[1] = (color >> 8) & 255u;
            pixel[2] = color & 255u;
            pixel[3] = 255;
        }
        auto& frames = link ? art.link : art.pointer;
        for (size_t i = 0; i < sizes.size(); ++i) frames[i] = resized(src, sizes[i]);
    }
    return art;
}

inline GeneratedArtwork riftPointer()
{
    return signaturePointer("rift", 0x5249465447454d00ULL, [](float x, float y, bool link)
    {
        constexpr unsigned edge=0x120f2au, light=0xf6f4ffu, amethyst=0x8561e8u, blue=0x89e8ffu;
        const float t=x*.6f+y*.8f, s=x*.8f-y*.6f;
        const float cut=std::min(.39f*t, (22.f-t)*.92f)-std::abs(s);
        unsigned color=0;
        if (t>-.6f && cut>-.95f)
        {
            if (cut<.18f) color=edge;
            else if (cut<1.22f || std::abs(s)<.43f) color=light;
            else if (t<14.8f+.22f*s) color=s<0.f?0xcfb9ffu:amethyst;
            else color=s<0.f?0x563cafu:blue;
        }
        // Two splinters separate above a link. The diamond's facets brighten
        // without moving the active tip or changing the pointer's silhouette.
        const float dx=x-15.f, dy=y-20.f;
        const float gem=std::abs(dx)*1.32f+std::abs(dy);
        if (gem<6.7f)
            color=gem>5.25f?edge:gem>4.1f?light:dy<0.f?(dx<0.f?light:amethyst):
                dx<0.f?0x5345b1u:link?blue:0xbda7ffu;
        if (link)
        {
            const float wing=std::abs(std::abs(dx)-7.7f)*1.65f+std::abs(dy+2.f);
            if (wing<4.f) color=wing>2.45f?edge:blue;
        }
        return color;
    });
}

inline GeneratedArtwork wildCardPointer()
{
    return signaturePointer("wildcard", 0x57494c4441434500ULL, [](float x, float y, bool link)
    {
        constexpr unsigned ink=0x231519u, ivory=0xfff4d6u, gold=0xe8b161u, red=0xb5192au;
        const float t=x*.6f+y*.8f, s=x*.8f-y*.6f;
        const float trim=std::min(.41f*t-std::abs(s),15.f+.72f*std::abs(s)-t);
        unsigned color=0;
        if (t>-.6f && trim>-.95f)
            color=trim<.16f?ink:trim<1.12f?gold:s>1.2f && trim<2.4f?red:ivory;

        // A garnet heart becomes the central pip of a tilted card over links.
        const float u=x-14.6f, v=y-19.3f;
        const float a=u*.96f-v*.28f, b=u*.28f+v*.96f;
        if (link)
        {
            const float paper=std::max(std::abs(a)-6.7f,std::abs(b)-8.3f);
            if (paper<0.f) color=paper>-1.f?ink:paper>-1.9f?gold:ivory;
        }
        const float dx=std::abs(a), dy=b+.1f;
        const float pip=dy<0.f?std::hypot(dx-2.f,dy+1.1f)-2.44f:dx+.92f*dy-4.2f;
        if (!link && pip<1.72f) color=pip>.76f?ink:ivory;
        if (pip<0.f) color=dy>1.2f?0x8b1727u:red;
        return color;
    });
}

inline GeneratedArtwork graffitiPointer()
{
    return signaturePointer("graffiti",0x4752414646495400ULL,[](float x,float y,bool link)
    {
        constexpr unsigned ink=0x160e1du, paper=0xfff9e6u, pink=0xff2c81u, lime=0xe3ff18u;
        const float t=.6f*x+.8f*y,s=.8f*x-.6f*y;
        // Die-cut lightning sticker with an offset second ink pass and paint drops.
        const float bolt=std::max(std::min(.55f*t-std::abs(s),14.f-.34f*s-t),
                                   std::min(t-10.f-.35f*s,3.4f-std::abs(s+.24f*(t-12.f))-.19f*(t-12.f)));
        unsigned color=0;
        if(t>-.6f && bolt>-2.f)
            color=bolt<-1.f?paper:bolt<.55f?ink:s>2.f || t>15.f?(link?lime:pink):(link?pink:lime);
        const float fleck=std::min(std::hypot(x-19.f,y-7.f)-2.3f,std::hypot(x-22.f,y-13.f)-1.25f);
        if(fleck<1.05f)color=fleck>0.f?ink:link?lime:pink;
        if(link)
        {
            const float star=std::sqrt(std::abs(x-6.f)) + std::sqrt(std::abs(y-21.f));
            if(star<2.4f)color=star>1.82f?ink:paper;
        }
        return color;
    });
}

inline GeneratedArtwork switchboardPointer()
{
    return signaturePointer("switchboard",0x5357495443484200ULL,[](float x,float y,bool link)
    {
        constexpr unsigned ink=0x1b120cu, cream=0xfff0d6u, brass=0xd09a52u;
        const float t=.6f*x+.8f*y,s=.8f*x-.6f*y;
        const float trim=std::min(.44f*t-std::abs(s),14.f+.6f*std::abs(s)-t);
        unsigned color=0;
        if(t>-.6f && trim>-.98f)color=trim<.14f?ink:trim<1.4f?brass:cream;
        const float u=x-14.f,v=y-18.f,r=std::hypot(u,v);
        if(r<8.6f)
        {
            // A lamp from the board in its steel ring. It lights over a link.
            const float shine=std::hypot(u+2.f,v+2.4f);
            color=r>7.4f?ink:r>5.7f?(v+u<0.f?0xf4ead8u:0x9c8a72u):r>5.f?ink:
                  link?(shine<2.6f?0xfff6c8u:shine<5.2f?0xffd04au:0xffa41eu):
                       (shine<1.5f?0xffc878u:shine<4.4f?0xb9641cu:0x7a3a10u);
        }
        return color;
    });
}

inline GeneratedArtwork papercraftPointer()
{
    return signaturePointer("papercraft",0x5041504552494e00ULL,[](float x,float y,bool link)
    {
        constexpr unsigned edge=0x302722u, paper=0xfff1d2u, fold=0xbb3e2bu, vermilion=0xf77945u;
        const float t=.72f*x+.694f*y,s=.694f*x-.72f*y;
        const float wing=std::min(t*(link?.52f:.43f)-std::abs(s),16.f+.82f*std::abs(s)-t);
        unsigned color=0;
        if(t>-.6f && t<25.f && wing>-.85f)
            color=wing<.18f || t>24.1f?edge:wing<1.08f?paper:
                  s<-.08f*t?(link?paper:vermilion):s<.05f*t?fold:(link?vermilion:paper);
        if(link)
        {
            const float trail=std::min(std::hypot(x-17.f,y-17.f),std::hypot(x-21.f,y-20.f));
            if(trail<1.65f)color=trail>.98f?edge:paper;
        }
        return color;
    });
}

inline GeneratedArtwork ghostlightPointer()
{
    return signaturePointer("ghostlight",0x47484f53544c5400ULL,[](float x,float y,bool link)
    {
        constexpr unsigned ink=0x0b2427u, brass=0xebc384u, pearl=0xfff5dcu, glow=0x7affedu;
        const float t=.6f*x+.8f*y,s=.8f*x-.6f*y;
        const float nib=std::min(.37f*t-std::abs(s),18.f-t);
        unsigned color=0;
        if(t>-.6f && nib>-.9f)color=nib<.12f?ink:nib<1.35f?brass:s<0.f?pearl:glow;
        const float u=x-14.f,v=y-18.f,r=std::hypot(u,v);
        if(r<9.f)
        {
            const float iris=std::sqrt(std::abs(u))+std::sqrt(std::abs(v));
            color=r>8.f?ink:r>6.8f?brass:iris<(link?2.6f:2.15f)?pearl:
                  iris<2.9f || (link && r<5.f)?glow:ink;
        }
        if(link && std::abs(x-21.f)+std::abs(y-9.f)<2.5f)color=brass;
        return color;
    });
}

inline GeneratedArtwork driftPointer()
{
    return signaturePointer("drift",0x44524946544B5900ULL,[](float x,float y,bool link)
    {
        constexpr unsigned ink=0x101012u, blue=0x235FF4u, white=0xFFFFFFu;
        const float t=.53f*x+.848f*y, s=std::abs(.848f*x-.53f*y);
        const float head=std::min(.46f*t-s,13.f+.44f*s-t);
        const float stem=std::min(std::min(t-10.f,21.f-t),1.6f-s);
        const float edge=std::max(head,stem);
        unsigned color=edge<-1.f?0u:edge<0.f?white:link?blue:ink;
        if(link)
        {
            // The studio badge opens beside the arrow. Keep the tip anchored.
            const float u=x-20.f,v=y-8.f;
            const float radius=5.8f+.36f*std::cos(8.f*std::atan2(v,u));
            const float d=std::hypot(u,v);
            const bool chevron=std::abs(v)<2.5f && std::abs(u+std::abs(v)+.5f)<.95f;
            const bool cursor=std::abs(v-2.f)<.65f && u>.25f && u<3.5f;
            if(d<radius+.9f)color=d>radius || chevron || cursor?white:blue;
        }
        return color;
    });
}

// The dark four. Each is a small thing from its HUD, lit from the left, with
// its hot spot at the very tip. Over a link the red wakes up.
inline unsigned toned(unsigned a, unsigned b, float k)
{
    k = std::clamp(k, 0.f, 1.f);
    unsigned out = 0;
    for (int shift = 0; shift <= 16; shift += 8)
    {
        const float x = float((a >> shift) & 255u), y = float((b >> shift) & 255u);
        out |= unsigned(std::lround(x + (y - x) * k)) << shift;
    }
    return out;
}
// How far inside a straight thorn that runs from a to its tip at b. Below zero is outside.
inline float insideThorn(float x, float y, float ax, float ay, float bx, float by, float half)
{
    const float dx = bx - ax, dy = by - ay, length = std::max(.01f, std::hypot(dx, dy));
    const float along = ((x - ax) * dx + (y - ay) * dy) / length, side = std::abs((x - ax) * dy - (y - ay) * dx) / length;
    return std::min(half * (1.f - along / length) - side, along + .6f);
}

// A raven's feather: black vane, pale edge, and a quill of bone.
inline GeneratedArtwork murmurPointer()
{
    return signaturePointer("murmur",0x4D55524D55520200ULL,[](float x,float y,bool link)
    {
        constexpr unsigned edge=0xC9C1B2u, dark=0x0F0F12u, sheen=0x555966u, bone=0xEFE5D0u, ember=0xFF5A34u;
        const float d=.6f*x+.8f*y, bow=.8f*x-.6f*y+.0085f*d*d, side=std::abs(bow);
        if(d<-.6f || d>27.5f)return 0u;
        // The quill is the point, and runs on through the vane.
        const float quill=d<7.f?.19f*d+.10f:std::max(.36f,1.43f-.052f*(d-7.f));
        float vane=d<4.6f?0.f:std::min(1.15f*(d-4.6f),std::min(5.3f,std::sqrt(std::max(0.f,27.2f-d))*1.75f))*(bow<0.f?1.f:.80f);
        // The wind has parted it in three places.
        const float barb=d-side*.80f;
        for(const float at:{bow<0.f?8.6f:12.4f,bow<0.f?16.2f:99.f})
            if(std::abs(barb-at)<.30f*(side-1.5f))vane=std::min(vane,1.5f);
        const float in=std::max(quill-side,vane-side);
        if(in<-.95f)return 0u;
        if(side<quill+.05f)return bow<-.2f*quill?toned(bone,0xFFFFFFu,.25f):link && d>6.f?ember:toned(bone,0x6E6350u,.50f);
        if(in<0.f)return d<5.2f?dark:edge;
        const float ridge=std::fmod(barb+40.f,1.8f)<.60f?.36f:0.f;
        return toned(dark,sheen,(bow<0.f?.60f:.20f)-.08f*side+ridge);
    });
}

// A thorn cut from old bone, with iron barbs at its root and a drop that gathers there.
inline GeneratedArtwork thornPointer()
{
    return signaturePointer("thorn",0x54484F524E000200ULL,[](float x,float y,bool link)
    {
        constexpr unsigned edge=0x0A0809u, bone=0xF3E9D4u, shade=0x8C7A60u, iron=0x6B635Bu, blood=0xC4151Cu;
        const float d=.6f*x+.8f*y, bow=.8f*x-.6f*y+.010f*d*d, side=std::abs(bow);
        const float spike=std::min(.255f*d+.05f-side,17.6f-d+.35f*std::sin(bow*2.6f));
        const float barbs=std::max(insideThorn(x,y,8.2f,13.2f,2.1f,17.4f,1.5f),insideThorn(x,y,11.2f,11.6f,18.4f,10.4f,1.5f));
        // The drop hangs from the root and swells over a link.
        const float u=x-(link?11.9f:11.6f),v=y-(link?20.6f:19.6f),r=link?2.75f:1.85f;
        const float drop=v<-.35f*r?std::min((v+2.5f*r)*.45f,r)-std::abs(u):r-std::hypot(u,v);
        if(drop>-.9f && drop>std::max(spike,-.9f))
            return drop<0.f?edge:std::hypot(u+.36f*r,v+.12f*r)<.27f*r?0xFF9A86u:toned(blood,0x5A070Cu,(u+v)/(2.2f*r)+.25f);
        if(spike>-.95f && spike>=barbs)
        {
            if(spike<0.f)return edge;
            const float grain=std::fmod(d*.9f+side*1.7f,3.4f)<.5f?.18f:0.f;
            return bow<-.10f*d?toned(bone,0xFFFFFFu,.35f):toned(bone,shade,.52f+bow/(.42f*d+.6f)+grain+(d>13.5f?.22f:0.f));
        }
        if(barbs<-.9f)return 0u;
        return barbs<0.f?edge:toned(0xCFC3B0u,iron,.55f+.35f*(x-y*.5f>4.f));
    });
}

// A death's-head moth at rest is already an arrow. Over a link it opens its wings.
inline GeneratedArtwork vesperPointer()
{
    return signaturePointer("vesper",0x5645535045520200ULL,[](float x,float y,bool link)
    {
        constexpr unsigned edge=0x0B0A0Eu, pale=0xE9E4EFu, ash=0x7E7689u, dusk=0x2B2733u, bone=0xF6EFDFu;
        const float d=.6f*x+.8f*y, s=.8f*x-.6f*y, side=std::abs(s);
        // The skull on its back, and garnets for eyes when it is awake.
        const float sx=side/1.75f,sy=(d-6.7f)/2.15f,skull=1.f-std::hypot(sx*(d>7.4f?1.25f:1.f),sy);
        if(skull>0.f)
        {
            if(std::hypot(side-.72f,d-6.7f)<.56f)return link?0xE0243Fu:edge;
            return d>8.0f && std::fmod(side+.2f,.8f)<.3f?ash:s<0.f?bone:toned(bone,ash,.35f);
        }
        // The body, ringed, runs out past the wings.
        const float body=d<3.f?.40f*d+.12f:std::min(1.75f,(23.6f-d)*.42f)-side;
        const float trunk=d<3.f?.40f*d+.12f-side:body;
        if(trunk>0.f && d>9.6f)return std::fmod(d,2.2f)<.95f?edge:toned(0xCDBFA3u,0x5F5566u,.35f+.28f*s);
        // Wings swept back from the head, scalloped at the hem.
        const float slope=link?.70f:.50f,hem=(link?15.6f:17.4f)+(link?.10f:.42f)*side+.42f*std::cos(side*2.3f);
        const float wing=std::min(slope*d+.10f-side,hem-d);
        const float in=std::max(wing,trunk);
        if(in<-.95f)return 0u;
        if(in<0.f)return edge;
        if(wing<1.05f && slope*d-side<1.05f)return s<0.f?pale:toned(pale,ash,.45f);
        // Two pale bands and an eye spot on dusty ground.
        const float across=d-.36f*side+.35f*std::sin(side*2.1f);
        if(std::abs(across-11.2f)<.55f || std::abs(across-14.4f)<.45f)return s<0.f?toned(pale,ash,.22f):toned(pale,ash,.62f);
        return toned(ash,dusk,(s<0.f?.38f:.72f)+(std::fmod(side*1.9f+d*.3f,1.5f)<.45f?.24f:0.f));
    });
}

// Worn steel folded like a zipper's stop, and the pull that hangs from it.
// Over a link the red stitch on the leather shows.
inline GeneratedArtwork seamPointer()
{
    return signaturePointer("seam",0x5345414D5A495200ULL,[](float x,float y,bool link)
    {
        constexpr unsigned edge=0x09080Au, bright=0xF3EFE8u, steel=0x9B958Du, deep=0x4B4642u, hide=0x2A2628u, red=0xDE3136u;
        const float d=.6f*x+.8f*y, s=.8f*x-.6f*y, side=std::abs(s);
        const float head=std::min(.37f*d+.05f-side,12.9f+.55f*side-d);
        if(head>-.95f)
        {
            if(head<0.f)return edge;
            // Teeth bitten into the right edge.
            if(s>0.f && d>4.5f && head<1.15f && std::fmod(d,2.5f)<1.05f)return edge;
            return s<0.f?toned(bright,steel,side/(.37f*d+.5f)*.8f):side<.45f?bright:toned(steel,deep,side/(.37f*d+.5f));
        }
        // The ring, then a tab of leather.
        const float ring=std::abs(std::hypot(s,d-14.6f)-1.95f);
        if(ring<.62f)return toned(bright,deep,.5f+.24f*s);
        const float wide=2.75f+.05f*(d-17.f),tab=std::min(std::min(wide-side,d-16.2f),26.2f-d-.12f*side*side);
        if(tab<-.9f)return ring<1.35f?edge:0u;
        if(tab<0.f)return edge;
        const float u=s,v=d-21.f;
        if(std::min(std::abs(u-v*.72f),std::abs(u+v*.72f))<.52f && std::abs(v)<2.2f)return link?red:0x8E8378u;
        if(tab>.55f && tab<1.05f && std::fmod(d,1.9f)<1.f)return 0xC9BFB1u;
        return toned(0x4A4447u,hide,.5f+.22f*s);
    });
}

// A splinter of the view, black behind the glass, that broke where it was held.
// Over a link the pieces drift apart and light comes through from the other side.
inline GeneratedArtwork voidPointer()
{
    return signaturePointer("void",0x564F494400000200ULL,[](float x,float y,bool link)
    {
        constexpr unsigned edge=0x04020Au, rim=0xF9F6FFu, violet=0xA78BFFu, deep=0x4B3A8Cu, black=0x0B0718u;
        // How far inside a piece a point is, and how much light its nearest side gets.
        // Corners run clockwise on screen.
        float in=-9.f,light=0.f;
        const auto piece=[&](float px,float py,std::initializer_list<std::pair<float,float>> corners)
        {
            float least=99.f,lit=0.f;
            auto a=corners.end()-1;
            for(auto b=corners.begin();b!=corners.end();a=b++)
            {
                const float dx=b->first-a->first,dy=b->second-a->second,length=std::hypot(dx,dy);
                const float side=(dx*(py-a->second)-dy*(px-a->first))/length;
                if(side<least){least=side;lit=(.35f*dy+.94f*dx)/length;}
            }
            if(least>in){in=least;light=lit;}
        };
        const float gone=link?1.8f:0.f;
        piece(x,y,{{0.f,0.f},{16.2f,12.f},{7.9f,14.f},{2.6f,20.8f}});
        piece(x-.35f*gone,y-.65f*gone,{{8.9f,15.3f},{12.6f,14.3f},{14.9f,24.6f}});
        piece(x+.25f*gone,y-.9f*gone,{{5.4f,20.f},{7.7f,16.9f},{9.1f,22.4f}});
        piece(x-1.1f*gone,y-.2f*gone,{{15.3f,14.9f},{18.6f,14.2f},{17.f,18.4f}});
        if(in<-1.f)return 0u;
        if(in<0.f)return edge;
        if(in<(light>.4f?1.f:.7f))return light>.4f?rim:light>-.6f?violet:deep;
        // Stars a long way behind it, and one crack through the glass.
        for(const auto& star:{std::pair{4.2f,9.2f},std::pair{8.f,10.6f},std::pair{4.6f,14.4f},std::pair{12.4f,17.6f}})
            if(std::hypot(x-star.first,y-star.second)<(link?.75f:.45f))return rim;
        if(std::abs(x*.86f-y*.50f+.9f+.35f*std::sin(y*1.3f))<.24f)return link?rim:deep;
        const float cloud=.5f+.5f*std::sin(x*.55f+y*.32f);
        return link?toned(violet,deep,.25f+.75f*cloud):toned(0x2A1D58u,black,.35f+.65f*cloud);
    });
}

// The hand of a clock, clear as glass, in all the colours of a soap bubble. Over a
// link the ring it turns on fills with rose.
inline GeneratedArtwork paradoxPointer()
{
    return signaturePointer("paradox",0x5041524144580100ULL,[](float x,float y,bool link)
    {
        constexpr unsigned edge=0x1F1450u, white=0xFFFFFFu, rose=0xE0348Cu;
        constexpr std::array<unsigned,5> film{0xCDBEFFu,0xFFC2E2u,0xFFEBC8u,0xBDF2E8u,0xBCD3FFu};
        const float t=.55f*x+.835f*y, s=.835f*x-.55f*y;
        const float wide=t<11.f?.36f*t:t<16.f?3.96f-.52f*(t-11.f):1.35f;
        const float blade=std::min({wide-std::abs(s),26.6f-t,t<17.6f || t>24.4f?9.f:-9.f});
        const float middle=std::hypot(t-21.f,s), ring=1.75f-std::abs(middle-(link?4.6f:4.2f));
        const float in=std::max(blade,ring);
        if(link && middle<2.9f)return middle<1.9f?rose:middle<2.3f?white:edge;
        if(in<-1.f)return 0u;
        if(in<.25f)return edge;
        const float u=std::clamp(t/26.f,0.f,.999f)*4.f;
        const unsigned tone=toned(film[size_t(u)],film[size_t(u)+1],u-float(int(u)));
        // Light on its upper side, and a fold down the middle.
        if(s>0.f && blade>=ring)return toned(white,tone,in>.9f?.55f:.15f);
        return in>1.f?toned(edge,tone,.82f):tone;
    });
}

inline GeneratedArtwork monoPointer()
{
    return signaturePointer("mono",0x4D4F4E4F4449414CULL,[](float x,float y,bool link)
    {
        constexpr unsigned black=0x09090Bu, pearl=0xF9F9FAu, silver=0xBCBCC7u;
        // A white stylus with a polished inner fold. Over a link, its ring
        // closes on the mark without moving the tip.
        const float t=.55f*x+.835f*y,s=.835f*x-.55f*y;
        const float edge=std::min(.39f*t-std::abs(s),13.f+.49f*std::abs(s)-t);
        if(edge>-.96f)return edge<0.f?black:s<-.6f?pearl:s<.2f?silver:0xE2E2ECu;
        const float d=std::hypot(x-17.f,y-6.f);
        if(link && d<5.4f)return d>4.35f?black:d>3.1f?pearl:d>1.25f?black:silver;
        return 0u;
    });
}

inline GeneratedArtwork frequencyPointer()
{
    return signaturePointer("frequency",0x4652455155454E43ULL,[](float x,float y,bool link)
    {
        constexpr unsigned ink=0x10141Cu, steel=0xE8F0FCu, cyan=0x61E6FFu;
        const float t=.6f*x+.8f*y, s=std::abs(.8f*x-.6f*y);
        // The stylus has a fixed tip. Only the level meters rise over a link.
        const float edge=std::min(std::min(.37f*t-s,4.5f-s),20.f-t);
        if(edge>=-1.f)return edge<0.f?ink:edge<1.f?steel:t>15.f?cyan:ink;
        for(int i=0;i<3;++i)
        {
            const float h=i==1?6.f:i==0?3.f:4.f;
            const float d=std::min(.74f-std::abs(x-15.f-3.f*i),std::min(9.f-y,y-9.f+h*(link?1.48f:.68f)));
            if(d>-.66f)return d<0.f?ink:i==2?0xB69BFFu:cyan;
        }
        return 0u;
    });
}

inline GeneratedArtwork chromaPointer()
{
    return signaturePointer("chroma",0x4348524F4D410000ULL,[](float x,float y,bool link)
    {
        constexpr unsigned ink=0x24101Au, silver=0xF2F4FFu, cherry=0x981D34u;
        // A tapered drop with the very tip on the hot spot. The bead only
        // appears when the pointer is over a link.
        const float t=.60f*x+.80f*y, s=.80f*x-.60f*y;
        float edge=t<11.2f?.46f*t-.888f*std::abs(s):6.5f-std::hypot(t-14.2f,s);
        if(link)edge=std::max(edge,3.42f-std::hypot(x-17.5f,y-6.5f));
        if(edge<-.72f)return 0u;
        if(edge<.18f)return ink;
        if(edge<1.26f || std::hypot(t-13.f,s-2.7f)<1.45f)return silver;
        return s<-.6f?cherry:link?0xD83150u:0x571125u;
    });
}

inline GeneratedArtwork typesetPointer()
{
    return signaturePointer("typeset",0x5459504553455400ULL,[](float x,float y,bool link)
    {
        constexpr unsigned ink=0x151514u, paper=0xf2f0e7u, vermilion=0xfc5528u;
        // A printer's arrow. Its nib is stationary when a link turns the
        // registration dot into a crosshair.
        const float t=.6f*x+.8f*y, s=std::abs(.8f*x-.6f*y);
        const float tip=std::min(.44f*t-s,14.f+.48f*s-t);
        const float stem=std::min(std::min(t-11.f,23.f-t),1.94f-s);
        const float edge=std::max(tip,stem);
        unsigned color=edge<-.95f?0u:edge<0.f?ink:edge<1.04f?paper:ink;
        const float u=std::abs(x-21.f), v=std::abs(y-8.f), d=std::hypot(u,v);
        if(link && std::max(u,v)<6.f && std::min(u,v)<1.45f)
            color=std::min(u,v)<.8f?ink:paper;
        if(d<(link?4.5f:3.4f))
            color=d>(link?3.6f:2.5f)?paper:link && d<1.25f?ink:vermilion;
        return color;
    });
}

// The drawn size closest above the wanted side, so art is only shrunk.
inline size_t sizeAtLeast(int side)
{
    for (size_t i = 0; i < sizes.size(); ++i)
        if (sizes[i] >= side) return i;
    return sizes.size() - 1;
}

inline size_t designFor(ECursorType cursor, Style selected)
{
    if (selected == Style::Viewer) return designCount;
    // Inventory/media work often keeps the arrow in its working state. That
    // state must retain the chosen theme instead of reverting to the OS arrow.
    if(cursor==UI_CURSOR_WORKING)cursor=UI_CURSOR_ARROW;
    if (selected == Style::Frosted || selected == Style::Rose)
    {
        const size_t offset = selected == Style::Frosted ? 9 : 11;
        if (cursor == UI_CURSOR_ARROW) return offset;
        if (cursor == UI_CURSOR_HAND) return offset + 1;
    }
    const auto styleIndex = std::size_t(selected) >= firstGeneratedStyle ? std::size_t(Style::Aelo) : std::size_t(selected);
    for (size_t i = 0; i < themedDesigns; ++i)
        if (designs[i].type == cursor)
            return styleIndex < firstThemeStyle ? i :
                designs.size() + (styleIndex - firstThemeStyle) * themedDesigns + i;
    return designCount;
}

inline const Design& baseDesign(std::size_t index)
{
    return designs[index < designs.size() ? index : (index - designs.size()) % themedDesigns];
}

inline std::string assetName(std::size_t index)
{
    if (index < designs.size()) return designs[index].name;
    return std::string(themePacks[(index - designs.size()) / themedDesigns]) + "_" + baseDesign(index).name;
}
}
