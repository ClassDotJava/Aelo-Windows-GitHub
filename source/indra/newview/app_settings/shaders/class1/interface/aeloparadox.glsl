/**
 * @file class1/interface/aeloparadox.glsl
 * Paradox: time tears open across the viewer's picture. Every part of that but
 * the living tools (aeloparadoxthing.glsl).
 *
 * Lengths are units of a plan 1598 wide, counted from the top left. What is part
 * of the screen is measured in units that grow with the window, what is part of
 * the interface in units that grow with its size: uView and uSize say which.
 * Meshes, tables and swarms come in as textures, so no part needs a vertex buffer.
 *
 * SPDX-License-Identifier: LGPL-2.1-only
 */

/*[EXTRA_CODE_HERE]*/

#define KIND_COPY 1    // the picture onto another, held still or not
#define KIND_DEPTH 2   // how far away everything is, who is you, what is floor
#define KIND_KEEP 3    // a moment to keep: the picture, with its distances
#define KIND_FLY 4     // through every moment you have been in
#define KIND_HOLE 5    // what is behind the pieces
#define KIND_SHADE 6   // their shadows
#define KIND_SHARD 7   // the pieces
#define KIND_CRACK 8   // the light in the cracks
#define KIND_POP 9     // a hole that opens by itself
#define KIND_RIP 10    // a cut you made
#define KIND_SLIT 11   // an opening with straight sides: windows and the plaque
#define KIND_GEM 12    // a splinter with a place in it
#define KIND_TEAR 13   // the one tear, and the clock it winds itself up into
#define KIND_RIBBON 14 // torn film that waves
#define KIND_SPRITE 15 // many small things at once

uniform vec4 uView;  // the part of the interface that shows the world: left, top, width, height
uniform vec4 uSize;  // the interface: width, height, units in one pixel, seconds
uniform vec4 uMouse; // the pointer, and how far what is close moves against what is not
uniform vec4 uMore;  // how far you are between two moments, colour shift, sharpness of the picture, 0

#define T uSize.w
#define px uSize.z
#define m uMouse.xy
#define shift_ uMore.y

vec4 place(vec2 s) { return vec4((s.x - uView.x) / uView.z * 2. - 1., 1. - (s.y - uView.y) / uView.w * 2., 0, 1); }
// A place of the interface on a picture of the world, and on the plan.
vec2 uv(vec2 s) { return vec2((s.x - uView.x) / uView.z, 1. - (s.y - uView.y) / uView.w); }
vec2 plan(vec2 s) { return s / uSize.xy * vec2(1598., 838.); }

float h1(vec2 p)
{
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}
float vn(vec2 p)
{
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3. - 2. * f);
    return mix(mix(h1(i), h1(i + vec2(1, 0)), f.x), mix(h1(i + vec2(0, 1)), h1(i + vec2(1, 1)), f.x), f.y);
}
float fbm(vec2 p)
{
    float a = .5, s = 0.;
    for (int i = 0; i < 4; i++)
    {
        s += a * vn(p);
        p = p * 2.03 + 17.1;
        a *= .5;
    }
    return s;
}
mat2 R(float a)
{
    float c = cos(a), s = sin(a);
    return mat2(c, s, -s, c);
}

// ================================================================ corners
#ifdef VERTEX_SHADER
#if PARADOX_KIND == KIND_COPY || PARADOX_KIND == KIND_DEPTH || PARADOX_KIND == KIND_KEEP
out vec2 u;
out vec2 t;
void main()
{
    t = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
    u = uView.xy + vec2(t.x, 1. - t.y) * uView.zw;
    gl_Position = vec4(t * 2. - 1., 0, 1);
}

#elif PARADOX_KIND == KIND_HOLE || PARADOX_KIND == KIND_SHADE || PARADOX_KIND == KIND_SHARD || PARADOX_KIND == KIND_CRACK
uniform sampler2D noiseMap; // the corners of all pieces, two texels each
uniform sampler2D lightMap; // four texels for each piece
out vec2 l, w;
out float ed;
flat out vec2 nr;
flat out float hh;
flat out vec4 d0, d1, d2, d3;
void main()
{
    int id = gl_VertexID * 2;
    vec4 a = texelFetch(noiseMap, ivec2(id & 1023, id >> 10), 0);
    vec4 b = texelFetch(noiseMap, ivec2((id + 1) & 1023, (id + 1) >> 10), 0);
    int i = int(a.w + .5);
    d0 = texelFetch(lightMap, ivec2(i, 0), 0); // shift x y, lift, turn
    d1 = texelFetch(lightMap, ivec2(i, 1), 0); // tilt x y, broken, size
    d2 = texelFetch(lightMap, ivec2(i, 2), 0); // which time, 0, flash, colour
    d3 = texelFetch(lightMap, ivec2(i, 3), 0); // middle x y, seen, cracked
    l = a.xy;
    ed = a.z;
    nr = b.xy;
    hh = b.z;
#if PARADOX_KIND == KIND_HOLE || PARADOX_KIND == KIND_CRACK
    w = a.xy;
#else
    vec2 v = a.xy - d3.xy, c = uSize.xy * .5;
    float z = dot(v, d1.xy) + d0.z;
    v *= d1.w;
#if PARADOX_KIND == KIND_SHADE
    v *= 1.04;
#endif
    v = R(d0.w) * v;
    w = d3.xy + d0.xy + v;
    float k = 1. / (1. - clamp(z, -400., 560.) / 1000.);
    w = mix(w, c + (w - c) * k, .55) + (w - d3.xy - d0.xy) * (k - 1.) * .45;
#if PARADOX_KIND == KIND_SHADE
    w += vec2(.10, .18) * d0.z;
#endif
#endif
    gl_Position = place(w);
#if PARADOX_KIND == KIND_HOLE
    float there = d1.z;
#elif PARADOX_KIND == KIND_CRACK
    float there = d3.w;
#else
    float there = d3.z;
#endif
    if (there < .002) gl_Position = vec4(3., 3., 3., 1.);
}

#elif PARADOX_KIND == KIND_RIBBON
uniform vec4 uAt, uHow; // x y, length, height; turn, side, 0, 0
out vec2 v;
void main()
{
    vec2 p = vec2(gl_VertexID & 1, gl_VertexID >> 1);
    v = vec2(p.x, p.y * 1.36 - .18);
    vec2 q = R(uHow.x) * vec2(p.x * uAt.z, (v.y - .5) * uAt.w);
    q.x *= uHow.y;
    gl_Position = place(q + uAt.xy);
}

#elif PARADOX_KIND == KIND_SPRITE
uniform sampler2D noiseMap; // four texels for each of them
uniform int uFirst;
out vec2 t, v;
out vec4 tint;
flat out vec2 how;
void main()
{
    vec2 p = vec2(gl_VertexID & 1, gl_VertexID >> 1);
    int i = (uFirst + gl_InstanceID) * 4;
    ivec2 at = ivec2(i & 1023, i >> 10);
    vec4 a = texelFetch(noiseMap, at, 0);                  // x y w h
    vec4 b = texelFetch(noiseMap, at + ivec2(1, 0), 0);    // turn, side, left, top on the sheet
    tint = texelFetch(noiseMap, at + ivec2(2, 0), 0);
    vec4 d = texelFetch(noiseMap, at + ivec2(3, 0), 0);    // width, height on the sheet, what it is, how
    vec2 q = (p - .5) * a.zw;
    q.x *= b.y;
    t = b.zw + p * d.xy;
    v = p * 2. - 1.;
    how = d.zw;
    gl_Position = place(R(b.x) * q + a.xy);
}

#else
uniform vec4 uAt; // x y w h
out vec2 u;
void main()
{
    u = uAt.xy + vec2(gl_VertexID & 1, gl_VertexID >> 1) * uAt.zw;
    gl_Position = place(u);
}
#endif

// ================================================================ light
#else
out vec4 frag_color;

vec3 tf(float t) { return vec3(.865, .845, .955) + vec3(.135, .125, .085) * cos(6.2832 * (t + vec3(0., .36, .66))); }
vec3 tfs(float t) { return vec3(.74, .70, .92) + vec3(.26, .24, .16) * cos(6.2832 * (t + vec3(0., .36, .66))); }
float smin(float a, float b, float k)
{
    float h = max(k - abs(a - b), 0.) / k;
    return min(a, b) - h * h * k * .25;
}

// ---------------------------------------------------------------- what the parts share
#if PARADOX_KIND == KIND_FLY || PARADOX_KIND == KIND_POP || PARADOX_KIND == KIND_RIP || PARADOX_KIND == KIND_SLIT || PARADOX_KIND == KIND_TEAR
uniform sampler2D emissiveRect; // the opal film; how its cells open is in the clear channel. It repeats
// th 0: whole. th .5: as it was painted. th 1: gone. Gives the light on it, and how much of it there is.
// wide: how many units one repeat of it takes.
vec4 skin(vec2 q, float th, float sc, float t, float wide, out float cov)
{
    vec4 s = textureLod(emissiveRect, q, max(0., log2(1024. / wide * px)));
    float c = s.a;
    cov = c - th;
    float a = clamp(cov / max(fwidth(cov), 1e-4) + .5, 0., 1.);
    vec2 g = vec2(dFdx(c), -dFdy(c));
    g /= length(g) + 1e-4;
    float rim = exp(-max(cov, 0.) * sc * 30.), bev = exp(-max(cov, 0.) * sc * 11.);
    vec3 r = s.rgb * mix(vec3(1.), tfs(c * 1.5 + t + shift_) * 1.18, .42) * 1.04;
    r = mix(r, vec3(.985, .975, 1.), .24);
    r *= mix(vec3(1.), vec3(.80, .74, .97), bev * (1. - rim) * .75);
    float up = dot(g, vec2(.45, -.89));
    r += vec3(1., .98, 1.) * bev * max(up, 0.) * .34;
    r = mix(r, vec3(1.), rim * (.55 + .45 * max(up, 0.)));
    return vec4(r, a);
}
#endif

#if PARADOX_KIND == KIND_FLY || PARADOX_KIND == KIND_HOLE || PARADOX_KIND == KIND_TEAR || PARADOX_KIND == KIND_SHARD || PARADOX_KIND == KIND_POP || PARADOX_KIND == KIND_RIP || PARADOX_KIND == KIND_GEM || PARADOX_KIND == KIND_SLIT
uniform sampler2D bloomMap; // the sheet with what lies between, the crystal and the clock's ring
uniform vec4 uBetween, uMosaic, uRing; // where: left, bottom, width, height
vec2 mirrored(vec2 p) { return clamp(1. - abs(fract(p * .5) * 2. - 1.), .003, .997); }
// What lies between two moments. You fall through it all the time.
vec3 deep(vec2 s)
{
    vec2 c = uSize.xy * vec2(.5, .43);
    vec3 r = vec3(0);
    float sw = 0.;
    for (int i = 0; i < 2; i++)
    {
        float f = fract(uMore.x + .5 * float(i)), k = exp2(.62 - 1.24 * f), g = .5 - .5 * cos(6.2832 * f);
        vec2 q = c + (s - c) * k + (m - c) * .035 * (1. - f);
        q = mirrored((q - c) / vec2(1598., 838.) + vec2(.5, .43));
        r += g * textureLod(bloomMap, uBetween.xy + vec2(q.x, 1. - q.y) * uBetween.zw, .2).rgb;
        sw += g;
    }
    r /= sw;
    return mix(r * r, r, .72) * vec3(1.03, 1.02, 1.03);
}
#endif

#if PARADOX_KIND == KIND_FLY || PARADOX_KIND == KIND_SHARD || PARADOX_KIND == KIND_POP || PARADOX_KIND == KIND_RIP || PARADOX_KIND == KIND_GEM
#define AGES 1
#endif

#ifdef AGES
uniform sampler2D diffuseRect;   // the picture as it is now, with smaller ones of itself
uniform sampler2D specularRect;  // how far away, you, floor
uniform sampler2D projectionMap; // the kept moments, three beside each other in two rows
uniform vec4 uCell[6];           // how much of each is seen, across and down
uniform vec2 uHub;               // where you stand

// A kept moment. What was close to you moves a little against what was not.
vec4 kept(int k, vec2 q, float lod)
{
    vec2 z = clamp((uv(q) - .5) * uCell[k].xy + .5, vec2(.004), vec2(.996));
    return textureLod(projectionMap, (vec2(k % 3, k / 3) + z) / vec2(3., 2.), max(0., lod));
}
vec3 then_(int k, vec2 p, float lod)
{
    vec2 q = p;
    for (int i = 0; i < 3; i++) q = p + uMouse.zw * 1.35 * (kept(k, q, 1.).a - .60);
    return kept(k, q, lod).rgb;
}
vec3 tx(vec2 p, float k) { return textureLod(diffuseRect, uv(p), max(0., k + uMore.z)).rgb; }
float lum(vec3 c) { return dot(c, vec3(.30, .59, .11)); }
float dp(vec2 p, float k) { return textureLod(specularRect, uv(p), k).r; }
float edge(vec2 p, float s, float k)
{
    float a = lum(tx(p + vec2(-s, -s), k)), b = lum(tx(p + vec2(0, -s), k)), c = lum(tx(p + vec2(s, -s), k)),
          d = lum(tx(p + vec2(-s, 0), k)), e = lum(tx(p + vec2(s, 0), k)), f = lum(tx(p + vec2(-s, s), k)),
          g = lum(tx(p + vec2(0, s), k)), h = lum(tx(p + vec2(s, s), k));
    vec2 v = vec2(c + 2. * e + h - a - 2. * d - f, f + 2. * g + h - a - 2. * b - c);
    return length(v) * .25;
}
// Somebody standing there is as solid as the houses are.
float man(vec2 p) { return textureLod(specularRect, uv(p), 0.).g; }

// Old ways of seeing: a photograph, an engraving, a drawing.
vec3 silver(vec2 p)
{
    vec2 z = plan(p);
    float v = length((z - vec2(799., 400.)) / vec2(960., 560.));
    float fr = floor(T * 8.);
    vec3 s = tx(p, clamp(v * 2.6 - 1.2, 0., 2.2));
    float L = dot(s, vec3(.30, .44, .26)) * (.97 + .05 * vn(vec2(T * 7., 1.)));
    L = L + .55 * (L - lum(tx(p, 4.5)));
    L = clamp(L, 0., 1.);
    L = mix(pow(L, 1.22), smoothstep(0., 1., L), .42);
    vec3 c = mix(mix(vec3(.050, .036, .032), vec3(.475, .375, .285), smoothstep(0., .52, L)), vec3(.985, .935, .820),
                 smoothstep(.40, 1., L));
    for (int i = 0; i < 3; i++)
    {
        float a = h1(vec2(float(i), fr)), x = a * 1598. + 3. * vn(vec2(z.y * .012, fr + a));
        c += .30 * step(.45, h1(vec2(fr, float(i) + 4.))) * smoothstep(1.1, .2, abs(z.x - x)) *
             vn(vec2(z.y * .02, a * 90.));
    }
    vec2 q = p / 74., i = floor(q);
    float r = h1(i + fr * .37), w = length(fract(q) - .5 - .35 * (vec2(h1(i + fr), h1(i + fr + 3.)) - .5)) * 74.;
    c += (r > .965 ? -.45 : r < .03 ? .40 : 0.) * smoothstep(3.2 * r + 1., .6, w + 1.6 * vn(p * .7));
    float e = fbm(p * .009 + 3.);
    c = mix(c, vec3(.93, .82, .62), .42 * smoothstep(.95, 1.28, v + .35 * e));
    return c * (1. - .80 * smoothstep(.70, 1.34, v - .12 * e));
}
vec3 paper(vec2 p, vec3 a)
{
    float f = vn(p * vec2(.9, .12)) * .5 + vn(p * vec2(.10, .8)) * .5;
    return a * (.93 + .07 * f + .06 * fbm(p * .011) - .035 * vn(p * 1.6));
}
vec3 engrave(vec2 p)
{
    vec3 pc = vec3(.955, .905, .780), ink = vec3(.050, .075, .185);
    float L = lum(tx(p, 1.2)), d = dp(p, 1.), sky = 1. - smoothstep(.012, .045, d);
    vec3 s = tx(p, 1.6);
    float k = 1. - smoothstep(.05, .86, pow(L, .80));
    k *= mix(1., .62, sky);
    float ph = (p.y + (1. - sky) * (d * 150. + L * 16.) + sky * 7. * vn(p * .007 + T * .03)) / 3.55,
          ln = abs(fract(ph) - .5) * 2., w = min(fwidth(ph) * 1.7, .9);
    float a = smoothstep(-w, w, min(k * 1.02, .66) - ln);
    float p2 = (p.x * .84 + p.y * .54 + L * 10.) / 3.9, l2 = abs(fract(p2) - .5) * 2., w2 = min(fwidth(p2) * 1.7, .9);
    a = max(a, smoothstep(-w2, w2, (k - .47) * 1.45 - l2) * step(.47, k));
    float p3 = (p.x * .80 - p.y * .60) / 4.3, l3 = abs(fract(p3) - .5) * 2.;
    a = max(a, smoothstep(-w2, w2, (k - .66) * 2.2 - l3) * step(.66, k));
    float e = smoothstep(.055, .17, edge(p, 1.15, .6));
    a = max(a * .92, e);
    vec3 hue = clamp(s / (L + .10), .45, 1.6);
    vec3 b = paper(p, pc) * mix(vec3(1), hue, .40);
    return mix(b * 1.02, ink, a * .94);
}
vec3 sketch(vec2 p)
{
    vec3 pc = vec3(.850, .735, .545);
    float fr = floor(T * 6.);
    vec2 j = (vec2(vn(p * .028 + fr * 7.), vn(p * .028 + fr * 3. + 40.)) - .5) * 3.6, z = plan(p);
    float L = lum(tx(p + j, 2.)),
          away = length((z - vec2(799., 440.)) * vec2(.80, 1.22)) + 190. * (fbm(p * .0062) - .45);
    float done = smoothstep(690., 400., away);
    float a = .90 * smoothstep(.045, .17, edge(p + j, 1.7, 1.3)) +
              .42 * smoothstep(.05, .2, edge(p - j * .9 + 1.3, 1.7, 1.3));
    float st = (p.x * .72 + p.y * .69 + 7. * vn(p * .022 + fr)) / 5.2, ln = abs(fract(st) - .5) * 2.;
    a += .50 * smoothstep(.55, .15, ln) * smoothstep(.42, .12, L) * step(.35, vn(p * .05));
    a *= (.50 + .65 * vn(p * 1.25 + fr)) * done;
    vec2 q = z - vec2(799., 742.);
    float r = length(q), th = atan(q.x, -q.y);
    float cs = smoothstep(1., .2, abs(mod(r + 70., 140.) - 70.)),
          rd = smoothstep(1., .2, abs(fract(th / .2618 + .5) - .5) * .2618 * r) * step(90., r);
    vec2 v = z - vec2(742., 398.);
    float vt = atan(v.y, v.x), vl = smoothstep(.9, .2, abs(fract(vt / .1745 + .5) - .5) * .1745 * length(v)) *
                                    step(40., length(v)) * step(0., v.y);
    vec3 b = paper(p, pc);
    b = mix(b, b * vec3(.80, .68, .52),
            .55 * smoothstep(560., 980., length(z - vec2(799., 419.)) + 120. * vn(p * .01)));
    b = mix(b, vec3(.62, .30, .06), (cs * .55 + rd * .34 + vl * .40) * (.55 + .45 * vn(p * .4)));
    return mix(b, vec3(.135, .080, .055), clamp(a, 0., .95));
}
// Only the shape is remembered, drawn in light on nothing.
vec3 lines(vec2 p)
{
    vec3 s = tx(p, 0.);
    float d = dp(p, 2.4), sky = 1. - smoothstep(.012, .05, d);
    float v = d * 46. - T * .5, q = fwidth(v);
    float iso = (1. - smoothstep(.4 * q, 1.7 * q, abs(fract(v) - .5))) * smoothstep(.55, .2, q) * (1. - sky);
    float e = smoothstep(.07, .40, edge(p, .95, .4) / (lum(tx(p, 3.5)) + .10));
    float cv = lum(tx(p, 3.6)) * 16. + T * .25, cw = fwidth(cv);
    float ci = (1. - smoothstep(.5 * cw, 2. * cw, abs(fract(cv) - .5))) * smoothstep(.8, .3, cw) * sky;
    vec3 b = vec3(.968, .958, .992) * mix(vec3(1.), tf(d * 2. + p.x * .0004 + T * .03), .42);
    b *= mix(1., .90 + .12 * lum(tx(p, 2.)), .8);
    vec3 ink = .42 * tfs(d * 3. + p.x * .0011 - p.y * .0007 + T * .06) - vec3(.10, .16, .0);
    vec3 c = mix(b, mix(b * .80, ink + .35, .45), iso * .55 + ci * .50);
    c = mix(c, ink, e * .92);
    float z = fract(T * .17) * 1.3 - .1;
    return c + exp(-abs(d - z) * 30.) * (1. - sky) * (e * vec3(.9, .5, .8) + .05);
}
// The same place in the age that is coming through: everything is clear crystal.
vec3 mosaic(vec2 q) { return texture(bloomMap, uMosaic.xy + mirrored(q) * uMosaic.zw).rgb; }
vec3 crystal(vec2 p)
{
    vec4 near_ = textureLod(specularRect, uv(p), 1.);
    float me = near_.g, d = mix(near_.r, .70, me), sky = 1. - smoothstep(.012, .05, d), fl = near_.b * (1. - me);
    float L = lum(tx(p, .6)), La = lum(tx(p, 4.));
    vec2 o = p - uSize.xy * .5;
    vec2 q = mix((o - vec2(0., 51.)) / (d * .9 + .16) * .55, vec2(o.x / (d + .22) * .55, 170. / (d + .12)), fl) / 330.;
    vec3 k = mix(mosaic(q + (L - .5) * .05), mosaic(q * 2.3 + .37), .35);
    float li = clamp(L * .95 + .85 * (L - La) + .10, 0., 1.15);
    vec3 lo = mix(vec3(.085, .255, .440), vec3(.250, .190, .520), .5 + .5 * sin(d * 9. + p.x * .004)),
         c = mix(lo, vec3(.985, 1., 1.), smoothstep(.02, .92, li));
    vec3 z = tfs(k.r * 1.9 + d * 2.4 + T * .06 + shift_);
    z = mix(z, vec3(.52, .95, .96), .42);
    c = mix(c, c * z * 1.28 + z * .05, .86 * (1. - .6 * smoothstep(.75, 1.1, li)));
    float e = smoothstep(.05, .30, edge(p, 1.1, .6) / (La + .16));
    c += vec3(.95, 1., 1.) * e * .40 * (.6 + .4 * sin(T * 1.3 + d * 30.));
    float rim = me * (1. - man(p + vec2(2.6, 2.))) + me * (1. - man(p + vec2(-2.2, 1.)));
    c += vec3(1., .95, 1.) * rim * .6;
    vec3 h = mix(vec3(.60, .83, .97), vec3(.97, .97, 1.), smoothstep(20., 470., plan(p).y));
    h = mix(h * .86, vec3(1.), smoothstep(.35, .95, L));
    h *= mix(vec3(1.), tf(L * 2.2 + p.x * .0009 + T * .05 + shift_) * 1.05, .62);
    return mix(c, h, sky);
}
// 0 now, 10 and up a kept moment, the others this place in another age.
vec3 at_age(int n, vec2 p, float lod)
{
    if (n >= 10) return then_(n - 10, p, lod);
    if (n == 0) return tx(p, lod - uMore.z);
    if (n == -1) return .09 + .96 * pow(silver(p), vec3(.72));
    if (n == -2)
    {
        vec3 c = engrave(p);
        return mix(c, mix(vec3(.17, .12, .30), vec3(.97, .935, .905), smoothstep(.08, .86, lum(c))), .80);
    }
    if (n <= -3)
    {
        vec2 j = (vec2(vn(p * .03 + floor(T * 6.) * 7.), vn(p * .03 + floor(T * 6.) * 3. + 40.)) - .5) * 2.6;
        return mix(sketch(p) * vec3(1.08, 1.15, 1.36), vec3(.20, .11, .13),
                   .78 * smoothstep(.10, .40, edge(p + j, 1.4, .9) / (lum(tx(p, 3.5)) + .10)) *
                       (.6 + .5 * vn(p * 1.1)));
    }
    if (n == 1) return lines(p);
    return crystal(p);
}
#endif

#if PARADOX_KIND == KIND_SHARD || PARADOX_KIND == KIND_GEM
vec3 shine(vec3 n)
{
    vec3 r = reflect(vec3(0, 0, -1.), n);
    float y = -r.y;
    vec3 c =
        vec3(.95, .97, 1.05) * smoothstep(.20, .52, y) * smoothstep(1., .70, y) * smoothstep(.85, .2, abs(r.x + .25));
    c += vec3(1.05, .50, .78) * .60 * smoothstep(.34, .60, r.x) * smoothstep(.98, .72, r.x);
    c += vec3(.42, .52, 1.10) * .55 * smoothstep(-.36, -.62, r.x);
    return c;
}
#endif

// ---------------------------------------------------------------- one picture onto another
#if PARADOX_KIND == KIND_COPY
in vec2 u, t;
uniform sampler2D diffuseRect, specularRect;
uniform vec4 uHow; // time stands still, how far it can be looked round, white, 0
void main()
{
    vec2 q = u;
    if (uHow.y > .01)
        for (int i = 0; i < 3; i++) q = u + uMouse.zw * uHow.y * (textureLod(specularRect, uv(q), 1.).r - .60);
    vec3 c = textureLod(diffuseRect, uHow.y > .01 ? clamp(uv(q), .001, .999) : t, 0.).rgb;
    c = mix(c, mix(vec3(dot(c, vec3(.3, .59, .11))), c, .52) * vec3(.95, .96, 1.07) + .018, uHow.x);
    frag_color = vec4(mix(c, vec3(1.), uHow.z), 1);
}

// ---------------------------------------------------------------- distances
#elif PARADOX_KIND == KIND_DEPTH
in vec2 u, t;
uniform sampler2D depthMap;
uniform mat4 uBack;  // the picture's space to the region's
uniform vec4 uEye;   // where it was taken from, and how far you were from there
uniform vec4 uFeet;  // where you stand, and your size; 0: you are not in it
void main()
{
    float depth = texture(depthMap, t).r;
    vec4 p = uBack * vec4(vec3(t, depth) * 2. - 1., 1.);
    vec3 pos = p.xyz / p.w, up = cross(dFdx(pos), dFdy(pos));
    float z = length(pos - uEye.xyz), d = depth >= 1. ? 0. : uEye.w / (uEye.w + .61 * z), you = 0.;
    if (uFeet.w > 0. && depth < 1.)
    {
        vec3 q = (pos - uFeet.xyz) / uFeet.w;
        you = smoothstep(.80, .66, length(q.xy)) * smoothstep(.015, .05, q.z) * smoothstep(2.6, 2.4, q.z);
    }
    float floor_ = depth >= 1. ? 0. : smoothstep(.80, .95, abs(up.z) / max(length(up), 1e-9));
    frag_color = vec4(d, you, floor_, 1);
}

// ---------------------------------------------------------------- a moment to keep
#elif PARADOX_KIND == KIND_KEEP
in vec2 u, t;
uniform sampler2D diffuseRect, specularRect;
void main()
{
    vec4 d = textureLod(specularRect, t, 0.);
    frag_color = vec4(textureLod(diffuseRect, t, 0.).rgb, mix(d.r, .70, d.g));
}

// ---------------------------------------------------------------- the flight
#elif PARADOX_KIND == KIND_FLY
in vec2 u;
uniform vec4 uHow;     // where between the moments, how far you see ahead, how fast, white
uniform int uBase;     // the first of them
uniform int uLast;     // the one it ends at, which is now
uniform vec4 uAges[5]; // which times they are
float hole(float e) { return -210. + 1750. * pow(max(e, 0.), 1.35); }
void main()
{
    float Z = uHow.x, ahead = uHow.y, rush = uHow.z;
    vec2 c = uHub, v = u - c;
    float n0 = floor(Z), r = length(v * vec2(1., 1.22)), an = atan(v.y, v.x);
    vec3 col = vec3(0);
    float got = 0., shade_ = 0.;
    vec2 pq = u;
    int pa = -9;
    vec4 fk = vec4(0);
    for (int i = 0; i < 4; i++)
    {
        float n = n0 + float(i);
        if (n > float(uLast) + .5) break;
        float e = Z - n, s = exp2(e < 0. ? e * .42 : e * 1.5) * (1. + .42 * rush);
        vec2 q = c + v / s;
        float f = n > float(uLast) - .5 ? 1e4
                          : r - hole(e + ahead * (.35 + .65 * step(.5, float(i)))) -
                                (vn(vec2(an * 3. + n * 7., T * .4)) - .5) * 150. * clamp(e + ahead, 0., 1.);
        if (f < -120.) continue;
        float cov;
        if (f < 190.)
        {
            float th = mix(1.04, -.02, smoothstep(-110., 170., f));
            vec4 k = skin(q / 620. + n * .37, th, 1., n * .31 + T * .05, 620. * s, cov);
            if (k.a < .5 && f < 150.)
            {
                shade_ = max(shade_, exp(cov * 16.) * .55);
                continue;
            }
            fk = vec4(k.rgb, smoothstep(190., 46., f));
            fk.a = max(fk.a, exp(-cov * 28.) * smoothstep(190., 120., f));
        }
        pq = q;
        int at = clamp(int(n) - uBase, 0, 19);
        pa = int(floor(uAges[at / 4][at % 4] + .5));
        got = 1.;
        break;
    }
    if (got > .5)
    {
        vec2 d = normalize(v + .01) * rush * min(r * .012, 9.);
        col = at_age(pa, pq, 0.);
        if (rush > .02 && pa == 0)
        {
            col.r = textureLod(diffuseRect, uv(pq + d), 0.).r;
            col.b = textureLod(diffuseRect, uv(pq - d), 0.).b;
        }
        col = mix(col, fk.rgb, fk.a);
    }
    else col = deep(u);
    col *= mix(vec3(1.), vec3(.60, .52, .86), shade_);
    if (rush > .01)
    {
        // The light we overtake.
        float k = vn(vec2(an * 46., floor(an * 7.) + Z * 2.2)), z = smoothstep(.70, .98, k) * smoothstep(110., 620., r);
        col = mix(col, tf(an * 1.3 + Z * .4) * 1.10, z * rush * .62);
        col += vec3(1., .97, 1.) * rush * (.80 * exp(-r * r / 16000.) + .22 * exp(-r / 260.)) * (1. - .9 * man(pq));
    }
    frag_color = vec4(mix(col, vec3(1.), uHow.w), 1.);
}

// ---------------------------------------------------------------- the pieces
#elif PARADOX_KIND == KIND_HOLE || PARADOX_KIND == KIND_SHADE || PARADOX_KIND == KIND_SHARD || PARADOX_KIND == KIND_CRACK
in vec2 l, w;
in float ed;
flat in vec2 nr;
flat in float hh;
flat in vec4 d0, d1, d2, d3;
#if PARADOX_KIND == KIND_HOLE
void main()
{
    float br = smoothstep(.02, .24, d1.z);
    vec3 c = deep(w) * mix(vec3(.72, .66, .92), vec3(1.), smoothstep(0., 22., ed + (1. - d3.z) * 22.));
    frag_color = vec4(c * br, br);
}
#elif PARADOX_KIND == KIND_SHADE
void main()
{
    float a = smoothstep(0., 18., ed) * d1.z * d3.z * .34 * smoothstep(2., 60., d0.z);
    frag_color = vec4(vec3(.17, .12, .36) * a, a);
}
#elif PARADOX_KIND == KIND_CRACK
void main()
{
    float k = d3.w;
    k *= smoothstep(.34, .58, vn(l * .011 + 7.) + .45 * k - .10);
    float core = smoothstep(1.9, .3, ed), a = k * (core + .30 * exp(-ed / 7.));
    vec3 c = mix(tfs(l.x * .002 + l.y * .003 + T * .3) * 1.1, vec3(1.12), core);
    float dk = k * .40 * smoothstep(4.6, 1.8, ed) * step(1.2, ed);
    frag_color = vec4(c * a + vec3(.12, .08, .26) * dk, min(1., a * .9 + dk));
}
#else
void main()
{
    float br = d1.z, bev = smoothstep(9.5, 1., ed) * br, f = clamp(1. - ed / max(hh, 1.), 0., 1.);
    vec3 N = normalize(vec3(nr * (.10 + .95 * bev) * br + d1.xy * 2.0, 1.));
    vec2 p = l - nr * bev * 13. - d1.xy * 30. * br * (.4 + .6 * f);
    int n = int(floor(d2.x + .5));
    vec3 c = at_age(n, p, 0.);
    if (br > .03 && n == 0)
    {
        vec2 q = nr * bev * 4.4 + d1.xy * 8.;
        c.r = textureLod(diffuseRect, uv(p + q), 0.).r;
        c.b = textureLod(diffuseRect, uv(p - q), 0.).b;
    }
    vec3 pr = tfs(d2.w * .7 + T * .045 + dot(l, vec2(.0016, .0023)) + shift_ + N.x * .6 + N.y * .4);
    c = mix(c, c * pr * 1.16 + pr * .10, br * (.22 + .55 * f) * (n < 0 ? .42 : 1.));
    if (n < 0) c = mix(c, vec3(.95, .92, 1.), .12 * br);
    float fr = .06 + .94 * pow(1. - N.z, 1.3);
    c += shine(N) * br * (fr * .80 + bev * .40);
    c = mix(c, pr * 1.04, bev * .34);
    c += pr * smoothstep(3.4, 1.6, abs(ed - 10.5)) * br * .26;
    float hair = smoothstep(2.6, .8, ed) * br;
    c = mix(c, vec3(1.) * (.80 + .30 * max(0., dot(nr, vec2(-.55, -.83)))), hair * .92);
    c += d2.z * (pr * .45 + hair * .5);
    float al = mix(1., smoothstep(0., px * 1.3, ed), step(.001, br)) * d3.z;
    frag_color = vec4(c * al, al);
}
#endif

// ---------------------------------------------------------------- a hole that opens by itself
#elif PARADOX_KIND == KIND_POP
in vec2 u;
uniform vec4 uHow; // x y, how wide, how far open
uniform int uAge;
void main()
{
    vec2 v = u - uHow.xy;
    float an = atan(v.y, v.x), R_ = uHow.z * uHow.w * (1. + .30 * (vn(vec2(an * 1.6 + uHow.x, T * .5)) - .5)),
          f = length(v * vec2(1., 1.12)) - R_;
    const float W = 30.;
    float cov, th = mix(1.03, -.03, smoothstep(-W * .7, W, f));
    vec4 k = skin(u / 430. + uHow.xy * .003, th, 1., f * .01 + T * .06, 430., cov);
    k.a = max(k.a, smoothstep(W * .8, W * .95, f));
    float op = max(smoothstep(W, W * .2, f) * .95, exp(-max(cov, 0.) * 28.)) * smoothstep(W, W * .7, f);
    vec3 b = at_age(uAge, uHow.xy + v * .93, 0.);
    b *= 1. - vec3(.55, .60, .30) * exp(min(cov, 0.) * 13.) * .9;
    frag_color = f > W ? vec4(0) : vec4(b, 1.) * (1. - k.a) + vec4(k.rgb * op, op) * k.a;
}

// ---------------------------------------------------------------- a cut you made
#elif PARADOX_KIND == KIND_RIP
in vec2 u;
uniform vec4 uPath[16]; // x y, how far along
uniform vec4 uHow;      // how far open, reached for, half as wide as, its own number
uniform vec4 uRip;      // points in the path, which time, which it was before, how far that has turned
void main()
{
    float op_ = uHow.x, hot_ = uHow.y, seed = uHow.w, sw_ = uRip.w;
    int age = int(floor(uRip.y + .5)), age0 = int(floor(uRip.z + .5));
    float e = 1e4, bt = 0.;
    for (int i = 0; i < 15; i++)
    {
        if (i >= int(uRip.x + .5) - 1) break;
        vec2 a = uPath[i].xy, ab = uPath[i + 1].xy - a;
        float h = clamp(dot(u - a, ab) / max(dot(ab, ab), .01), 0., 1.), t = mix(uPath[i].z, uPath[i + 1].z, h),
              w = uHow.z * op_ * pow(max(sin(3.14159 * t), 0.), .95) * (1. + .16 * sin(t * 9. + seed * 5.));
        float d = length(u - a - ab * h) - w;
        if (d < e)
        {
            e = d;
            bt = t;
        }
    }
    float n = vn(u * .024 + vec2(seed, T * .35)) * .65 + vn(u * .07 + vec2(T * .3, seed)) * .35 - .5,
          W = mix(5., 56., clamp(op_, 0., 1.)) * mix(.35, 1., smoothstep(.0, .22, min(bt, 1. - bt))),
          f = e + n * W * .55;
    // Light gets out.
    float leak = exp(-max(e, 0.) / mix(6., 30., op_)) * (.42 + .35 * hot_) * smoothstep(0., .06, op_);
    float cov, th = mix(1.03, -.03, smoothstep(-W * .32, W * 1.05, f));
    vec4 k = skin(u / 255. + seed * .37, th, 1., f * .008 + T * .07 + bt, 255., cov);
    if (f > W * 1.1)
    {
        frag_color = vec4(tfs(bt * 1.4 + T * .2) * leak * .8, 0.) * smoothstep(150., 60., e);
        return;
    }
    k.a = max(k.a, smoothstep(W * .9, W * 1.05, f));
    vec2 q = uHub + (u - uHub) * mix(1., .972, hot_);
    vec3 b;
    if (sw_ < .999)
    {
        float z = vn(u * .02 + seed * 3.), g = smoothstep(sw_ * 1.5 - .5, sw_ * 1.5 - .42, z);
        b = mix(at_age(age, q, 0.), at_age(age0, q, 0.), g);
        b += .8 * exp(-abs(z - (sw_ * 1.5 - .46)) * 40.);
    }
    else b = at_age(age, q, 0.);
    b = mix(b, b * 1.10 + .03, hot_);
    b = mix(b, b * vec3(.46, .38, .82) + vec3(.05, .02, .12), exp(min(cov, 0.) * 13.) * .80);
    float op =
        max(smoothstep(W * 1.05, W * .15, f) * .97, exp(-max(cov, 0.) * 28.) * smoothstep(W * 1.05, W * .75, f));
    vec4 r = vec4(b, 1.) * (1. - k.a) + vec4(k.rgb * op, op) * k.a;
    r = mix(r, vec4(1.2, 1.12, 1.25, 1.), exp(-abs(e) / 1.6) * smoothstep(.30, .02, op_));
    frag_color = r + vec4(tfs(bt + T * .2) * leak * .6 * (1. - r.a), 0.);
}

// ---------------------------------------------------------------- windows, and the plaque
#elif PARADOX_KIND == KIND_SLIT
in vec2 u;
uniform sampler2D diffuseRect; // the picture
uniform vec4 uBox;  // x y w h
uniform vec4 uHow;  // how far open, how wide the torn edge is, pushed, its own number
uniform vec4 uLag;  // how far it has been dragged from where it was; how far this half has slid
uniform vec4 uCut;  // where it was cut in two: the line, and which half this is
uniform vec4 uTint; // how clear it is over all, how much of the world shows through it, 0, 0
float rounded(vec2 p, vec2 b, float r)
{
    vec2 q = abs(p) - b + r;
    return length(max(q, 0.)) + min(max(q.x, q.y), 0.) - r;
}
void main()
{
    vec2 z = u - uLag.zw;
    float hot = 0., gone = 0., open_ = uHow.x, fr = uHow.y, kick = uHow.z, seed = uHow.w;
    if (uCut.w != 0.)
    {
        float s = (dot(z, uCut.xy) - uCut.z + (vn(z * .05 + 3.) - .5) * 13. + (vn(z * .17) - .5) * 4.) * uCut.w;
        gone = step(s, 0.);
        hot = exp(-max(s, 0.) / 3.2) + .30 * exp(-max(s, 0.) / 16.);
    }
    vec2 h = uBox.zw * .5, p = z - uBox.xy - h,
         e = h * vec2(mix(.03, 1., smoothstep(.20, 1., open_)), smoothstep(0., .52, open_)) + kick * 5.;
    float rr = min(min(26., h.y), min(e.x, e.y)), f0 = rounded(p, e, rr), f = f0, l = length(uLag.xy);
    if (l > 1.)
    {
        f = smin(f, rounded(p - uLag.xy, max(e - 14. - min(l * .14, 26.), vec2(2.)), rr) + 4., 40.);
        f = smin(f, rounded(p - uLag.xy * .5, max(e - 7., vec2(2.)), rr) + 2., 34.);
    }
    float w = (vn(z * .020 + vec2(T * .30, seed)) * .7 + vn(z * .055 + vec2(seed, -T * .4)) * .3 - .5) * fr * 1.15,
          ff = f + w * smoothstep(-6., 4., f);
    float cov, th = mix(-.03, 1.04, smoothstep(-7., fr, ff)), wide = 150. + fr * 8.;
    vec4 k = skin(z / wide + seed * .37, th, .8, ff * .012 + T * .06 + seed, wide, cov);
    k.a *= smoothstep(fr, fr * .90, ff);
    float in_ = smoothstep(-5.5, -9.5, f0);
    vec2 g = mirrored(u / 430. + .012 * (m - uSize.xy * .5) / 799. + seed * .1);
    vec3 b = mix(vec3(.972, .965, .995), textureLod(bloomMap, uMosaic.xy + g * uMosaic.zw, 1.).rgb, .34);
    b = mix(b, textureLod(diffuseRect, uv(u), max(0., 5.5 + uMore.z)).rgb, uTint.y);
    b = mix(b, b * tf(f0 * .010 + u.x * .0012 - T * .05 + shift_) * 1.06, .75 * exp(min(f0, 0.) / 20.));
    b *= 1. - .20 * vec3(.8, .9, .4) * exp((min(f0, 0.) + 9.) / 7. - 1.2857);
    vec2 q = u - m;
    b += tf(T * .2) * .05 * exp(-dot(q, q) / 16000.);
    vec3 r = mix(k.rgb, b, in_) + kick * .10;
    r = mix(r, vec3(1.15, 1.05, 1.2), clamp(hot, 0., 1.));
    float a = max(k.a, in_) * uTint.x * (1. - gone) * step(ff, fr);
    frag_color = vec4(r * a, a);
}

// ---------------------------------------------------------------- a splinter with a place in it
#elif PARADOX_KIND == KIND_GEM
in vec2 u;
uniform vec4 uBox; // middle x y, w h
uniform vec4 uHow; // turn, its own number, reached for, how clear
uniform vec4 uGem; // flash, how much of the place it shows, which time, 0
void main()
{
    float seed = uHow.y, lit = uHow.z, al = uHow.w, zoom = uGem.y;
    int age = int(floor(uGem.z + .5));
    vec2 v = R(-uHow.x) * (u - uBox.xy), h = uBox.zw * .5, nr = vec2(0, -1);
    float ed = 1e4;
    for (int i = 0; i < 7; i++)
    {
        float a = (float(i) + .62 * (h1(vec2(seed, float(i) * 1.7)) - .5)) / 7. * 6.2831853 + .3;
        vec2 d = vec2(cos(a), sin(a));
        float e = length(d * h) * (.84 + .24 * h1(vec2(seed + 3.1, float(i) * 2.3))) - dot(v, d);
        if (e < ed)
        {
            ed = e;
            nr = d;
        }
    }
    float A = clamp(ed / px + .5, 0., 1.), sha = exp(min(ed, 0.) / 9.) * .34 * al * step(-26., ed);
    if (A <= 0.)
    {
        frag_color = vec4(vec3(.14, .09, .32) * sha * .5, sha);
        return;
    }
    float bev = smoothstep(8.5, 1., ed);
    vec3 N = normalize(vec3(nr * .95 * bev + (m - uBox.xy) * vec2(.0005, .0007), 1.));
    vec2 p = uSize.xy * .5 + vec2(0., 33.) + (v - nr * bev * 5.) * zoom;
    float lod = max(0., log2(zoom) - .25);
    vec3 c = at_age(age, p, lod);
    vec2 q = nr * bev * 3. * zoom;
    if (age >= 10)
    {
        c.r = then_(age - 10, p + q, lod).r;
        c.b = then_(age - 10, p - q, lod).b;
    }
    vec3 pr = tfs(seed * .7 + T * .045 + dot(v, vec2(.006, .009)) + shift_);
    c = mix(c, c * pr * 1.16 + pr * .08, .24);
    c += shine(N) * (.03 + .42 * bev);
    c = mix(c, pr * 1.04, bev * .36);
    c += pr * smoothstep(1.6, .6, abs(ed - 9.)) * .24;
    c = mix(c, vec3(1.) * (.84 + .26 * max(0., dot(nr, vec2(-.55, -.83)))), smoothstep(2.4, .7, ed) * .94);
    float z = fract(T * .09 + seed * .37) * 5. - 1., y = (v.x / h.x + v.y / h.y * .5 - z) * 4.;
    c += .34 * exp(-y * y);
    c += uGem.x * (pr * .5 + .3) + lit * bev * .25;
    frag_color = vec4(c, 1.) * A * al + vec4(vec3(.14, .09, .32) * sha * .5, sha) * (1. - A * al);
}

// ---------------------------------------------------------------- the tear, and the clock without a last turn
#elif PARADOX_KIND == KIND_TEAR
in vec2 u;
uniform sampler2D diffuseRect; // the picture
uniform sampler2D noiseMap;    // how far from the tear, and how far along it
uniform vec4 uHow;   // how much of the tear there is, of the clock, how torn, how far it is wound
uniform vec4 uTear;  // how it draws the world in, time stands still, where its tools begin, 0
uniform vec4 uClock; // x y, how wide
uniform vec4 uHot;   // the tool that is reached for: x y, how wide, how much
const float K = -.5978; // every turn is .55 of the one outside it
vec4 ring(vec2 q, float lod)
{
    q = clamp(q, .001, .999);
    return textureLod(bloomMap, uRing.xy + vec2(q.x, 1. - q.y) * uRing.zw, lod);
}
void main()
{
    float grow = uHow.x, coil_ = uHow.y, amt = uHow.z, wind = uHow.w, pull = uTear.x, hush = uTear.y, first = uTear.z;
    vec4 CO = uClock, B = uHot;
    vec2 v = u - CO.xy;
    float r = length(v) + 1e-3, a = atan(v.y, v.x), Ro = CO.z / .707;
    vec3 bg = vec3(0);
    float ba = 0.;
    // Close to it the world is drawn in.
    if (pull > .01 && r < CO.z * 2.15)
    {
        float k = smoothstep(CO.z * 2.12, CO.z * 1.05, r);
        if (k > 0.)
        {
            float s = k * k * pull;
            vec2 q = CO.xy + R(-.42 * s) * v * (1. + .16 * s);
            bg = textureLod(diffuseRect, clamp(uv(q), .001, .999), 0.).rgb;
            bg = mix(bg, bg * tf(log(r) * 2. - T * .05 + a * .159 + shift_) * 1.05, .35 * s);
            ba = 1.;
        }
    }
    vec4 w_ = textureLod(noiseMap, u / uSize.xy, 0.);
    float ta = w_.x, go = w_.y;
    ta += 60. * smoothstep(grow - .015, grow + .05, go) - (1. - abs(2. * clamp(grow, 0., 1.) - 1.)) * 3.;
    float wob = vn(u * .0125 + vec2(T * .05, 0.)) * .7 + vn(u * .034 + vec2(0., T * .12)) * .3 - .5;
    ta += wob * 22. * amt;
    {
        vec2 q = u - m;
        ta -= 11. * exp(-dot(q, q) / 3600.) * smoothstep(50., 0., ta);
    }
    float tn = fract((1.5707963 - a) / 6.2831853), ph = log(r / Ro) / K - tn, arm = max(floor(ph), 0.) + tn,
          on = smoothstep(coil_ * 4.2, coil_ * 4.2 - .22, arm) * step(.002, coil_);
    float in_ = ph < 0. ? 0. : on;
    // The arm frays where the tear goes on.
    float fray = ph < 0. && ph > -1. ? smoothstep(.80, .985, tn) * on : 0.;
    float f = ta;
    if (B.z > 1.)
    {
        vec2 q = u - B.xy;
        float d = length(q) - B.z;
        d -= 5. * (vn(vec2(atan(q.y, q.x) * 2.2, T * .5)) - .5);
        f = smin(f, d + (in_ > 0. ? 30. : 0.), 18.);
    }
    vec4 col = vec4(bg, 1.) * ba;
    const float W = 60.;
    // The open tear itself.
    if (f < W * 1.35 && in_ < .999)
    {
        float cov;
        vec2 q =
            u / 380. + .014 * vec2(vn(u * .011 + T * .21), vn(u * .011 + 9. - T * .18)) + T * vec2(.0035, -.0025);
        float th = mix(1.03, -.03, smoothstep(-W * .46, W * 1.08, f)) + .02 * sin(T * .9 + u.x * .013);
        vec4 k = skin(q, th, 1., f * .004 + T * .05, 380., cov);
        k.a = max(k.a, smoothstep(W * .98, W * 1.10, f));
        float op = smoothstep(W * 1.26, W * .20, f) * mix(.62, .97, exp(-max(cov, 0.) * 8.));
        op = mix(op, max(op, .9), smoothstep(10., -24., f));
        op = max(op, exp(-max(cov, 0.) * 28.) * smoothstep(W * 1.2, W * .70, f));
        vec3 b = deep(u);
        b = mix(b, b * b * mix(vec3(.80, .72, 1.04), vec3(1.02, .78, .95), .5 + .5 * sin(u.x * .004 + T * .3)), .18);
        b = mix(b, vec3(1., .985, 1.), .30 * smoothstep(4., -34., f));
        b *= 1. - vec3(.46, .52, .20) * exp(min(cov, 0.) * 13.) * .62;
        float open = 1. - k.a;
        vec4 c = vec4(b, 1.) * open + vec4(k.rgb * op, op) * k.a;
        c *= smoothstep(W * 1.35, W * 1.1, f);
        col = c + col * (1. - c.a);
    }
    // The painted ring, inside itself, inside itself.
    if (in_ + fray > .003 && r > 2.)
    {
        float x = fract(ph), rho = exp(K * x), an = a - wind * .5235988;
        vec2 q = .5 + .5 * rho * vec2(cos(an), sin(an));
        float lod = max(0., log2(600. * rho / r * px) - .35), rr2 = rho * .985;
        vec4 k = ring(q, lod);
        float sh = ring(.5 + .5 * rr2 * vec2(cos(an + .012), sin(an + .012)), lod + 1.5).a;
        vec3 b = deep(CO.xy + v * 1.4);
        b = mix(b, b * b * vec3(.90, .82, 1.02), .30);
        b = mix(b, vec3(1., .985, 1.), .22);
        // Under the film, more of the same, further down.
        {
            float x2 = fract(ph + .5 + T * .02), r2 = exp(K * x2) * .97, a2 = an + .6 + ph * 2.;
            vec4 z = ring(.5 + .5 * r2 * vec2(cos(a2), sin(a2)), lod + 1.8);
            b = mix(b, z.rgb * vec3(.80, .76, .98), z.a * .26);
        }
        b *= 1. - vec3(.42, .48, .20) * sh * .75;
        // The turn outside throws its shadow on this one.
        b *= mix(vec3(.60, .54, .82), vec3(1.), smoothstep(.0, .10, x));
        vec3 g = k.rgb * mix(vec3(1.), tf(ph * .7 + a * .159 - T * .05 + shift_) * 1.08, .5);
        g = mix(g, vec3(.965, .955, .995), .20 * smoothstep(.09, .13, x));
        float gl = (arm - fract(T * .045) * 6. + 1.) * 5.;
        g += .14 * exp(-gl * gl);
        vec4 c = vec4(mix(b, g, k.a), 1.);
        c.rgb = mix(c.rgb, vec3(1., .985, 1.), smoothstep(CO.z * .22, CO.z * .05, r));
        c.rgb = mix(c.rgb, c.rgb * vec3(.86, .88, 1.02) + .03, hush * .6);
        float cut = 1.;
        if (fray > 0. && in_ <= 0.)
        {
            float cc = textureLod(emissiveRect, vec2(a, log(r)) * .6, 0.).a;
            float th = 1.05 - fray * 1.1;
            cut = smoothstep(-.01, .012, cc - th);
            c.rgb = mix(c.rgb, vec3(1.), smoothstep(.10, .0, cc - th) * .8);
            cut *= k.a;
        }
        float edge_ = ph < 0. ? 1. : smoothstep(0., px * 1.6 / r / .6, ph);
        c *= mix(cut, in_ * edge_, step(0., ph));
        col = c + col * (1. - c.a);
    }
    else if (coil_ > .3 && ph > -.40 && ph < 0.)
    {
        // A soft shadow of the whole.
        float s = exp(ph * 9.) * .34 * on;
        col = vec4(col.rgb * (1. - s) + vec3(.13, .08, .30) * s * .6, min(1., col.a + s * (1. - col.a)));
    }
    // Round every tool it has let go: a clear opening with a thick bright rim.
    if (coil_ > .01)
    {
        float fw = fract(wind), ar = ph < 0. ? tn - 1. : arm, si = floor(ar * 8. + fw + .5) - fw;
        if (si > -1.1 && si < 15.6)
        {
            float ts = si / 8., kk = exp(K * ts), as = 1.5707963 - ts * 6.2831853;
            vec2 cp = CO.xy + CO.z * kk * vec2(cos(as), sin(as));
            if (si < 0.) cp = CO.xy + vec2(si * 150. * CO.z / 172., CO.z * (1. - .01 * si));
            float hot = B.w * smoothstep(30., 8., length(cp - B.xy)), sz = CO.z / 172. * kk,
                  d = length(u - cp) - (43. + 5. * hot) * sz;
            d += (vn(vec2(atan(u.y - cp.y, u.x - cp.x) * 2., T * .4 + si)) - .5) * 4. * sz;
            float al = smoothstep(-.9, -.1, si) * smoothstep(15.6, 12., si) * smoothstep(first - .6, first + .1, si) *
                       smoothstep(coil_ * 4.2, coil_ * 4.2 - .22, max(ts, 0.)),
                  aa = max(px, .6);
            vec3 q = deep(cp + (u - cp) * 2.6);
            q = mix(q, q * q * vec3(.60, .54, .92), .86);
            q *= mix(vec3(1.), vec3(.52, .44, .80), .9 * exp(min(d, 0.) / (8. * sz)));
            q = mix(q, q * 1.12 + vec3(.10, .07, .14), hot);
            float sh = al * .42 * exp(-max(d - 3. * sz, 0.) / (4.5 * sz)) * step(0., d) * col.a;
            col.rgb = mix(col.rgb, vec3(.36, .27, .62) * col.a, sh);
            col = mix(col, vec4(q, 1.), smoothstep(aa, -aa, d) * al);
            float rim = (d - 1.3 * sz) / (1.5 * sz + .4);
            col = mix(col, vec4(mix(vec3(1., .985, 1.), vec3(1.15, 1.0, 1.2), hot), 1.), exp(-rim * rim) * al * .96);
        }
    }
    frag_color = col;
}

// ---------------------------------------------------------------- torn film that waves
#elif PARADOX_KIND == KIND_RIBBON
in vec2 v;
uniform sampler2D diffuseRect; // the sheet
uniform vec4 uCut;  // where it lies on it: left, bottom, width, height
uniform vec4 uWave; // how much, how short, how quick, its own number
uniform vec4 uTint; // 0, 0, lod, how clear
void main()
{
    float x = v.x, sd = uWave.w, y = v.y + (sin(x * uWave.y - T * uWave.z + sd * 6.) * .10 +
                                            sin(x * uWave.y * 1.9 - T * uWave.z * 1.4 + sd * 9.) * .05) *
                                               uWave.x * smoothstep(.0, .55, x);
    vec4 c = textureLod(diffuseRect, uCut.xy + vec2(clamp(x, 0., 1.), 1. - clamp(y, -.09, 1.09)) * uCut.zw, uTint.z);
    if (y < -.09 || y > 1.09) c.a = 0.;
    vec3 k = mix(c.rgb, c.rgb * tfs(x * 1.2 + c.r * .5 - T * .12 + sd + shift_) * 1.22, .40);
    float z = (x - fract(T * .13 + sd) * 1.8 + .4) / .09;
    k += .22 * exp(-z * z);
    frag_color = vec4(k, 1.) * c.a * uTint.w;
}

// ---------------------------------------------------------------- many small things
#elif PARADOX_KIND == KIND_SPRITE
in vec2 t, v;
in vec4 tint;
flat in vec2 how;
uniform sampler2D diffuseRect;
void main()
{
    vec4 c;
    float r = length(v);
    if (how.x < .5) // a painting. how.y: which of its smaller ones
    {
        c = textureLod(diffuseRect, t, how.y);
        c = vec4(c.rgb * c.a * tint.rgb, c.a) * tint.a;
    }
    else if (how.x < 1.5) // a clear bubble
    {
        float a = smoothstep(1., .72, r), hi = smoothstep(.42, .05, length(v - vec2(-.32, -.38))),
              lo = smoothstep(.55, 1., r) * .5 + .5 * smoothstep(.1, .9, v.y);
        c = vec4((tint.rgb * (.30 + .65 * lo) + hi * 1.35 * how.y) * a, a * (.30 + .5 * lo + .6 * hi)) * tint.a;
    }
    else if (how.x < 2.5) // light
    {
        c = vec4(tint.rgb * pow(max(1. - r, 0.), 2.2) * tint.a, 0.);
    }
    else if (how.x < 3.5) // shade
    {
        float g = pow(max(1. - r, 0.), how.y > 0. ? how.y : 1.6);
        c = vec4(tint.rgb * g, g) * tint.a;
    }
    else if (how.x < 4.5) // a crisp little star of light
    {
        float g = exp(-abs(v.x) * 13.) * exp(-abs(v.y) * 2.6) + exp(-abs(v.y) * 13.) * exp(-abs(v.x) * 2.6) +
                  exp(-dot(v, v) * 26.);
        c = vec4(tint.rgb * g * tint.a * smoothstep(1., .6, r), 0.);
    }
    else // a living tool: its light is worked out already. how.y: only its colour
    {
        c = textureLod(diffuseRect, t, 0.);
        c = vec4(mix(c.rgb, vec3(dot(c.rgb, vec3(.45, .45, .30))) * 1.8, how.y) * tint.rgb, c.a) * tint.a;
    }
    frag_color = c;
}
#endif
#endif
