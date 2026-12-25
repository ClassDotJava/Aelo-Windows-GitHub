/**
 * @file class1/interface/aelopapercraft.glsl
 * Papercraft: the picture is a sheet of paper. Its corner can be lifted, and a
 * night cut out of paper lies behind it. When you travel, the whole sheet folds
 * itself into a plane, flies over that night and opens on the new place.
 *
 * Lengths are units of a plan, counted from the top left.
 * SPDX-License-Identifier: LGPL-2.1-only
 */

/*[EXTRA_CODE_HERE]*/

#define KIND_COPY 0  // a picture onto another
#define KIND_SOFT 1  // the distances half as large: how close, who is you, what is floor
#define KIND_SCENE 2 // everything

uniform vec4 uView; // the part of the plan that shows the world: left, top, width, height
uniform vec4 uSize; // the plan: width, height, units in one pixel, seconds

#ifdef VERTEX_SHADER
out vec2 vary_plan, vary_uv;
void main()
{
    vary_uv = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
    vary_plan = uView.xy + vec2(vary_uv.x, 1. - vary_uv.y) * uView.zw;
    gl_Position = vec4(vary_uv * 2. - 1., 0, 1);
}

#else
out vec4 frag_color;
in vec2 vary_plan, vary_uv;
uniform sampler2D diffuseRect;

#if TRIO_KIND == KIND_COPY
void main() { frag_color = vec4(texture(diffuseRect, vary_uv).rgb, 1); }

#else
uniform sampler2D depthMap;
uniform mat4 uBack; // the picture's space to the region's
uniform vec4 uEye;  // where it was taken from, and how far you were from there
uniform vec4 uFeet; // where you stand, and your size; 0: you are not in it
// How far something is, whether it is you, and whether one can walk on it.
vec3 there(vec2 uv, float depth, out vec3 pos)
{
    vec4 p = uBack * vec4(vec3(uv, depth) * 2. - 1., 1.);
    pos = p.xyz / p.w;
    float z = depth >= 1. ? 9999. : length(pos - uEye.xyz), you = 0.;
    if (uFeet.w > 0. && depth < 1.)
    {
        vec3 q = (pos - uFeet.xyz) / uFeet.w;
        you = smoothstep(.80, .66, length(q.xy)) * smoothstep(.015, .05, q.z) * smoothstep(2.6, 2.4, q.z);
    }
    return vec3(z, you, 0);
}
float walkable(vec3 pos, float depth)
{
    vec3 up = cross(dFdx(pos), dFdy(pos));
    return depth >= 1. ? 0. : smoothstep(.80, .95, abs(up.z) / max(length(up), 1e-9));
}

#if TRIO_KIND == KIND_SOFT
void main()
{
    float depth = texture(depthMap, vary_uv).r;
    vec3 pos, a = there(vary_uv, depth, pos);
    frag_color = vec4(depth >= 1. ? 0. : uEye.w / (uEye.w + .61 * a.x), a.y, walkable(pos, depth), 1);
}

#else
uniform vec4 uV[128]; // what the theme says: see its HUD
uniform vec4 uYou;    // where your feet are on the plan, how tall you are there, and whether you are
uniform vec4 uMore;   // the horizon on the plan, whether an older picture is kept, where the sun is
#define T uSize.w
#define S uView.zw

vec2 uvOf(vec2 q) { return clamp(vec2((q.x - uView.x) / uView.z, 1. - (q.y - uView.y) / uView.w), .0008, .9992); }
vec3 now(vec2 q) { return texture(diffuseRect, uvOf(q)).rgb; }
float h1(vec2 p) { p = fract(p * vec2(123.34, 345.45)); p += dot(p, p + 34.345); return fract(p.x * p.y); }
float n1(vec2 p)
{
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3. - 2. * f);
    return mix(mix(h1(i), h1(i + vec2(1, 0)), f.x), mix(h1(i + vec2(0, 1)), h1(i + vec2(1, 1)), f.x), f.y);
}

uniform sampler2D projectionMap; // the picture from before you left
uniform sampler2D emissiveRect;  // the picture of now, half as large and smaller
uniform sampler2D bloomMap;      // the paintings
// [art] Written by design/signature-duo-2026/native/pack.py: where the paintings lie, and the edges of the folded pieces.
const vec4 LAND = vec4(8., 8., 1600., 839.), DEPTH = vec4(8., 1115., 1000., 524.), RUST = vec4(1016., 1115., 508., 508.);
#define PIECES 16
const vec3 EDGE[64] = vec3[](
    vec3(-0.382683, -0.92388, 305.764), vec3(0., -1., 419.), vec3(1., 0., 799.), vec3(0., 1., -104.),
    vec3(-0.382683, -0.92388, 305.764), vec3(0., -1., 104.), vec3(1., 0., 799.), vec3(0., 1., -0.),
    vec3(-0.382683, 0.92388, 305.764), vec3(0., -1., -0.), vec3(1., 0., 799.), vec3(0., 1., 104.),
    vec3(0., 1., 419.), vec3(-0.382683, 0.92388, 305.764), vec3(0., -1., -104.), vec3(1., 0., 799.),
    vec3(0., 1., 419.), vec3(-0.707107, 0.707107, 564.978), vec3(0.382683, -0.92388, -305.764), vec3(0.707107, -0.707107, -460.978),
    vec3(0., 1., 419.), vec3(-0.707107, 0.707107, 460.978), vec3(0.382683, -0.92388, -305.764), vec3(0., 0., 1e4),
    vec3(0., -1., 419.), vec3(0.382683, 0.92388, -305.764), vec3(-0.707107, -0.707107, 460.978), vec3(0., 0., 1e4),
    vec3(-0.707107, -0.707107, 564.978), vec3(0., -1., 419.), vec3(0.707107, 0.707107, -460.978), vec3(0.382683, 0.92388, -305.764),
    vec3(0., 1., 419.), vec3(-1., 0., 799.), vec3(0.92388, -0.382683, -738.18), vec3(1., 6.77023e-16, -695.),
    vec3(0., 1., 419.), vec3(-1., -6.77023e-16, 695.), vec3(0.92388, -0.382683, -738.18), vec3(0., 0., 1e4),
    vec3(0., 1., 419.), vec3(-0.707107, 0.707107, 668.978), vec3(-0.92388, 0.382683, 738.18), vec3(0.707107, -0.707107, -564.978),
    vec3(0., 1., 419.), vec3(-0.92388, 0.382683, 738.18), vec3(0.707107, -0.707107, -668.978), vec3(0., 0., 1e4),
    vec3(0., -1., 419.), vec3(0.92388, 0.382683, -738.18), vec3(-1., 6.77023e-16, 695.), vec3(0., 0., 1e4),
    vec3(-1., 0., 799.), vec3(0., -1., 419.), vec3(1., -6.77023e-16, -695.), vec3(0.92388, 0.382683, -738.18),
    vec3(-0.92388, -0.382683, 738.18), vec3(0., -1., 419.), vec3(0.707107, 0.707107, -668.978), vec3(0., 0., 1e4),
    vec3(-0.92388, -0.382683, 738.18), vec3(-0.707107, -0.707107, 668.978), vec3(0., -1., 419.), vec3(0.707107, 0.707107, -564.978));
// [/art]
#define hand uV[0].xy    // where the lifted corner is
#define lifted uV[0].z   // how far: from the small ear to the whole page
#define air uV[1]        // how far the land has gone by, where you look from, and a flash
#define flying uV[2].x   // the sheet is folded, or about to be
#define arrived uV[2].y  // how much of the picture on it is the new place
#define flat_ uV[2].z    // 0 while it still lies flat on the screen
#define shade uV[3]      // of the plane on the land: where, and how dark
#define sheet uV[4]      // units of the plan in one of the sheet across and down, and its middle
#define PIECE 8          // three rows for each piece: see trip() in llaelopapercraftcontrols.inc

vec3 painting(vec4 r, vec2 at, float lod)
{
    vec2 p = r.xy + .5 + at * (r.zw - 1.);
    return textureLod(bloomMap, vec2(p.x, 2048. - p.y) / 2048., lod).rgb;
}
// The land is 1598 wide and 838 high, and goes on as in a mirror.
vec2 mirrored(vec2 a)
{
    float x = mod(a.x, 3196.);
    return vec2(clamp(x > 1598. ? 3196. - x : x, 2., 1596.) / 1598., clamp(a.y, 2., 836.) / 838.);
}
// Seven sheets of paper one behind the other. The ones in front go by faster.
vec3 paperland(vec2 q)
{
    const float cut[6] = float[](.90, .70, .56, .40, .20, .07);
    q = (q - .5 * uSize.xy) / max(uSize.x / 1598., uSize.y / 838.) + vec2(799., 419.);
    vec3 c = vec3(0);
    float left = 1.;
    for (int i = 0; i < 6; i++)
    {
        float d = float(6 - i) / 6., pace = i < 4 ? d * d * 1.5 : i == 4 ? .10 : 0.;
        vec2 a = q + vec2(air.x * pace, 0.) - air.yz * d * 26.;
        a = mirrored((a - vec2(799., 520.)) / (1. + .05 * d) + vec2(799., 520.));
        float here = smoothstep(cut[i] - .035, cut[i] + .035, painting(DEPTH, a, 0.).r);
        if (here < .01) continue;
        c += painting(LAND, a, 0.) * here * left;
        left *= 1. - here;
        if (left < .01) return c;
    }
    return c + left * painting(LAND, mirrored(q - air.yz * 3.), 0.);
}
float inPage(vec2 r) { return step(0., r.x) * step(0., r.y) * step(r.x, uSize.x) * step(r.y, uSize.y); }

// The corner has gone to the hand: the paper is folded along the line in between.
vec3 page(vec2 q)
{
    vec2 to = vec2(uSize.x, 0.) - hand, n = to / max(length(to), .001), m = .5 * (vec2(uSize.x, 0.) + hand);
    if (length(to) < 3.) return now(q);
    float d = dot(q - m, n);
    vec2 r = q - 2. * d * n;
    if (d > 0.) return paperland(q) * mix(.55, 1., lifted) * (1. - .72 * exp(-d / mix(14., 60., lifted)));
    if (inPage(r) > .5)
    {
        // The back of your screen, with a curl along the fold.
        float e = -d, curl = mix(9., 46., lifted);
        vec3 c = painting(RUST, clamp(fract(r / 760.), .004, .996), .5) * (.90 + .10 * n1(r * .02));
        float x = (e - curl * .62) / (curl * .34);
        c *= 1. + .42 * exp(-x * x) - .46 * exp(-e / (curl * .22));
        c += now(r) * .10 * (1. - exp(-e / 60.));
        float b = min(min(r.x, uSize.x - r.x), min(r.y, uSize.y - r.y));
        c = mix(vec3(1., .82, .48) * (.75 + .5 * n1(r * .05 + T * .3)), c, smoothstep(1.6, 3.2, b));
        return c * mix(1., .80, smoothstep(0., 700., e) * .6);
    }
    vec3 c = now(q);
    float wide = mix(12., 34., lifted);
    if (d > -2. * length(to)) // nothing of it is darker further away
    {
        float s = 0.;
        for (int i = 0; i < 12; i++)
        {
            float a = float(i) * .5236, k = i % 3 == 0 ? 1. : i % 3 == 1 ? .6 : .3;
            vec2 p = q + vec2(cos(a), sin(a)) * k * wide + vec2(-4., -9.) * lifted;
            float e = dot(p - m, n);
            s += e > 0. ? 0. : inPage(p - 2. * e * n);
        }
        c *= 1. - .52 * s / 12.;
    }
    return c;
}

// The picture on the sheet: at is a spot of it, seen from w times as far as usual.
vec3 printed(vec2 at, float w)
{
    vec2 uv = uvOf((at + vec2(799., 419.)) / vec2(1598., 838.) * uSize.xy);
    float lod = log2(max(w, 1.));
    vec3 old = uMore.y > .5 && arrived < .999 ? textureLod(projectionMap, uv, lod).rgb : vec3(0);
    float mixed = uMore.y > .5 ? arrived : 1.;
    vec3 c = mixed > .001 ? (lod < .35 ? textureLod(diffuseRect, uv, 0.).rgb : textureLod(emissiveRect, uv, max(lod - 1., 0.)).rgb) : vec3(0);
    return mix(old, c, mixed);
}
struct Hit { float close, cover, line, w; int piece; vec2 at; };
vec3 paper(Hit h)
{
    vec4 a = uV[PIECE + 3 * h.piece], b = uV[PIECE + 3 * h.piece + 1];
    vec3 c = b.w > .5 ? mix(printed(h.at, h.w), vec3(1., .96, .88), .06 * flat_) : painting(RUST, fract(h.at / vec2(760., 760.) + .5) * .99 + .005, 1.);
    c = mix(c, vec3(.98, .83, .54), h.line);
    return c * a.w;
}
vec3 folded(vec2 q)
{
    vec3 c = paperland(q);
    vec2 e = (q - shade.xy) / vec2(170., 46.);
    c *= 1. - shade.z * .42 * exp(-dot(e, e));
    vec2 v = q / uSize.xy - .5;
    c *= 1. - dot(v, v) * .5;
    vec3 s = vec3((q - sheet.zw) / sheet.xy, 1.);
    Hit one = Hit(0., 0., 0., 1., -1, vec2(0)), two = one;
    for (int i = 0; i < PIECES; i++)
    {
        vec4 a = uV[PIECE + 3 * i], b = uV[PIECE + 3 * i + 1], f = uV[PIECE + 3 * i + 2];
        float close = dot(f.xyz, s);
        if (f.w < .5 || close < .02 || close <= two.close) continue;
        vec2 at = vec2(dot(a.xyz, s), dot(b.xyz, s)) / close;
        // How far inside of it, in units of the plan.
        float inside = 1e4;
        for (int k = 0; k < 4; k++)
        {
            vec3 g = EDGE[4 * i + k];
            if (g.z > 9e3) continue;
            float d = dot(g.xy, at) + g.z;
            vec2 way = vec2(dot(g.xy, vec2(a.x, b.x)) - dot(g.xy, at) * f.x, dot(g.xy, vec2(a.y, b.y)) - dot(g.xy, at) * f.y) / close / sheet.xy;
            inside = min(inside, d / max(length(way), 1e-5));
        }
        float cover = clamp(inside / uSize.z + 1., 0., 1.);
        if (cover < .004) continue;
        Hit h = Hit(close, cover, flat_ * (1. - smoothstep(.75, .75 + uSize.z, inside)), 1. / close, i, at);
        if (close > one.close) { two = one; one = h; } else two = h;
    }
    if (two.piece >= 0 && one.cover < .999) c = mix(c, paper(two), two.cover);
    if (one.piece >= 0) c = mix(c, paper(one), one.cover);
    return c;
}

void main()
{
    vec3 c = flying > .5 ? folded(vary_plan) : page(vary_plan);
    c = mix(c, vec3(1., .98, .92), clamp(air.w, 0., 1.));
    frag_color = vec4(c, 1.);
}
#endif
#endif
#endif
