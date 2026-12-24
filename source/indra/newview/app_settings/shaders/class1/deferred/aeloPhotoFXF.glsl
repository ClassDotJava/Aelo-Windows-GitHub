/**
 * @file class1/deferred/aeloPhotoFXF.glsl
 * Aelo photo mode: every look and effect, over the finished picture.
 *
 * SPDX-License-Identifier: LGPL-2.1-only
 */

/*[EXTRA_CODE_HERE]*/

out vec4 frag_color;

in vec2 vary_fragcoord;

uniform sampler2D diffuseRect;      // the picture
uniform sampler2D specularRect;     // melted into circles, people left out
uniform sampler2D emissiveRect;     // softly blurred
uniform sampler2D bloomMap;         // only its bright spots, glowing
uniform sampler2D lightMap;         // red: the people
uniform sampler2D projectionMap;    // red: the same, spread wide
uniform sampler2D diffuseMap;       // words behind the people
uniform sampler2D bumpMap;          // where the people were a moment ago
uniform sampler2D depthMap;
uniform sampler2D noiseMap;         // the bright spots alone, still sharp

// 0 blur 1 miniature 2 fringe 3 streaks 4 prism 5 stars 6 film glow 7 mist
// 8 grain 9 leak 10 dust 11 corners 12 only you 13 neon 14 echo 15 new sky
// 16 wet glass 17 petals 18 low fog 19 home video 20 glitch 21 comic
// 22 pocket 23 two-colour print 24 fisheye 25 kaleidoscope 26 zoom rush
// 27 aura 28 hologram 29 sticker 30 spotlight 31 snowfall 32 fireflies
// 33 underwater 34 pencil sketch 35 stained glass 36 flames 37 crackle
// 38 ghost 39 gold 40 glitter 41 double exposure 42 blown away 43 rain
// 44 lightning 45 sun rays 46 fireworks 47 confetti 48 hearts 49 leaves
// 50 bubbles 51 northern lights 52 galaxy 53 mirror 54 dream glow 55 heat haze
// 56 heart lights 57 three panels 58 oil 59 watercolour 60 anime 61 heat camera
// 62 night vision 63 retro wave 64 blueprint 65 newspaper 66 toy bricks 67 typed
// 68 sharpen 69 clarity 70 vibrance 71 save highlights 72 lift shadows 73 less green
// 74 dehaze 75 smooth skies 76 deep shading 77 hexagon lights 78 star lights
// 79 colour file 80 picture behind you 81 picture on top
uniform float aeloPhotoFx[82];
uniform vec4 aeloPhotoTune[82];     // each effect's own sliders: size, speed, how many, turn; 0.5 is as it comes
uniform vec4 aeloPhotoTone[82];     // each effect's own colour; a: 1 when one was picked
uniform vec3 aeloPhotoInk;          // the colour of the words behind the people
uniform vec4 aeloPhotoFiles;        // colour file size (0: none), picture behind's shape, picture on top's shape
uniform sampler2D altDiffuseMap;    // the colour file: its slices side by side
uniform sampler2D specularMap;      // your picture behind you
uniform sampler2D emissiveMap;      // your picture on top
uniform vec4 aeloPhotoTime;         // seconds, width over height, trails, cut-out
uniform vec4 aeloPhotoSize;         // width, height, and where this picture starts
uniform vec4 aeloPhotoFrame;        // the part that is kept: left, bottom, width, height
uniform vec4 aeloPhotoGrade;        // light, contrast, colour, warmth
uniform vec4 aeloPhotoLo;           // tint of the dark parts; w: faded blacks
uniform vec4 aeloPhotoHi;           // tint of the light parts; w: film curve
uniform vec4 aeloPhotoPattern;      // shadow pattern, strength, split line, words
uniform vec4 aeloPhotoWords;        // where the words are in the kept part: left, bottom, width, height
uniform vec4 aeloPhotoCentre;       // the person in region space; w: floor height
uniform vec3 aeloPhotoAcross;       // the pattern's own two directions
uniform vec3 aeloPhotoUp;
uniform mat4 aeloPhotoUnproject;
uniform vec4 aeloPhotoAt;           // the person in the picture, 0 to 1

#define E(i) aeloPhotoFx[i]
// An effect's own sliders. Size: about 0.4 to 2.5 times. Speed: still, up to twice as fast.
// Many and turn: -1 to 1, with 0 as the effect comes.
#define SZ(i) exp2((aeloPhotoTune[i].x - 0.5) * 2.6)
#define SP(i) (aeloPhotoTune[i].y * 2.0)
#define MANY(i) (aeloPhotoTune[i].z * 2.0 - 1.0)
#define TURN(i) (aeloPhotoTune[i].w * 2.0 - 1.0)
// An effect's colours, or the one picked for it, as bright as its own.
// own: before the look is put on. shown: after it, as the eye sees it.
vec3 own(int i, vec3 c) { vec4 k = aeloPhotoTone[i]; return mix(c, k.rgb * max(c.r, max(c.g, c.b)), k.a); }
vec3 shown(int i, vec3 c) { vec4 k = aeloPhotoTone[i]; return mix(c, sqrt(k.rgb) * max(c.r, max(c.g, c.b)), k.a); }

float h(vec2 p) { p = fract(p * vec2(123.34, 456.21)); p += dot(p, p + 45.32); return fract(p.x * p.y); }
float n(vec2 p)
{
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(h(i), h(i + vec2(1.0, 0.0)), f.x), mix(h(i + vec2(0.0, 1.0)), h(i + vec2(1.0)), f.x), f.y);
}
float fbm(vec2 p)
{
    float s = 0.0, a = 0.5;
    for (int i = 0; i < 4; ++i) { s += a * n(p); p = p * 2.03 + 7.1; a *= 0.5; }
    return s;
}
float you(vec2 u) { return texture(lightMap, u).r; }
float L(vec3 c) { return dot(c, vec3(0.2627, 0.678, 0.0593)); }
vec3 lin(vec3 c) { return c * c; }
// The kept part of the picture, 0 to 1.
vec2 kept(vec2 u) { return (u - aeloPhotoFrame.xy) / aeloPhotoFrame.zw; }

// The picture itself. As oil paint: of four patches round the spot, the calmest one.
vec3 pic(vec2 u)
{
    if (E(58) <= 0.0) return texture(diffuseRect, u).rgb;
    vec2 px = (1.2 + 2.2 * E(58)) / vec2(720.0 * aeloPhotoTime.y, 720.0);
    vec3 best = vec3(0.0);
    float least = 1000.0;
    for (int k = 0; k < 4; ++k)
    {
        vec2 dir = vec2(k % 2 == 0 ? -1.0 : 1.0, k < 2 ? -1.0 : 1.0);
        vec3 sum = vec3(0.0), sq = vec3(0.0);
        for (int y = 0; y < 3; ++y)
            for (int x = 0; x < 3; ++x)
            {
                vec3 s = texture(diffuseRect, u + dir * vec2(float(x), float(y)) * px).rgb;
                sum += s;
                sq += s * s;
            }
        sum /= 9.0;
        float spread = dot(sq / 9.0 - sum * sum, vec3(1.0));
        if (spread < least) { least = spread; best = sum; }
    }
    return best;
}
// A lens's six-sided opening, and a five-pointed star, about two units across.
float hexagon(vec2 p) { p = abs(p); return 1.0 - smoothstep(0.86, 0.96, max(p.x * 0.866 + p.y * 0.5, p.y)); }
float star(vec2 p)
{
    float r = length(p), a = atan(p.x, p.y);
    return 1.0 - smoothstep(-0.06, 0.02, r - (0.42 + 0.50 * pow(0.5 + 0.5 * cos(5.0 * a), 2.2)));
}
// Your colour file. Each slice is one blue; across is red, down is green.
vec3 colourFile(vec3 c)
{
    float s = aeloPhotoFiles.x;
    c = clamp(c, 0.0, 1.0) * (s - 1.0);
    float b = floor(c.b), f = c.b - b;
    vec2 q = vec2((c.r + 0.5) / (s * s), 1.0 - (c.g + 0.5) / s);
    vec3 a = texture(altDiffuseMap, q + vec2(b / s, 0.0)).rgb;
    vec3 d = texture(altDiffuseMap, q + vec2(min(b + 1.0, s - 1.0) / s, 0.0)).rgb;
    return mix(a, d, f);
}
// Your own picture, filling the kept part without being stretched.
vec2 cover(vec2 k, float shape)
{
    float frame = aeloPhotoTime.y * aeloPhotoFrame.z / aeloPhotoFrame.w;
    vec2 q = k - 0.5;
    if (shape > frame) q.x *= frame / shape; else q.y *= shape / frame;
    return q + 0.5;
}
// A point of the scene in region space.
vec3 placeAt(vec2 q) { vec4 p = aeloPhotoUnproject * vec4(vec3(q, texture(depthMap, q).r) * 2.0 - 1.0, 1.0); return p.xyz / p.w; }
// 1 inside a heart about two units across, point down.
float heart(vec2 p)
{
    float a = dot(p, p) - 1.0;
    return 1.0 - smoothstep(-0.04, 0.04, a * a * a - p.x * p.x * p.y * p.y * p.y);
}
// One letter from a five by five grid of dots; p runs -1 to 1.
float glyph(int bits, vec2 p)
{
    p = floor(p * vec2(4.0, -4.0) + 2.5);
    if (clamp(p.x, 0.0, 4.0) != p.x || clamp(p.y, 0.0, 4.0) != p.y) return 0.0;
    return float((bits >> int(p.x + 5.0 * p.y)) & 1);
}
vec3 heatmap(float x)
{
    vec3 c = mix(vec3(0.0, 0.0, 0.06), vec3(0.34, 0.0, 0.60), smoothstep(0.0, 0.25, x));
    c = mix(c, vec3(0.95, 0.10, 0.22), smoothstep(0.22, 0.48, x));
    c = mix(c, vec3(1.0, 0.60, 0.0), smoothstep(0.45, 0.70, x));
    c = mix(c, vec3(1.0, 1.0, 0.40), smoothstep(0.68, 0.88, x));
    return mix(c, vec3(1.0), smoothstep(0.88, 1.0, x));
}
// Small things drifting through the picture: 0 confetti, 1 hearts, 2 leaves, 3 bubbles.
// The farthest layer passes behind the person.
vec3 drifting(vec3 c, vec2 uv, int kind, int fx, float amount)
{
    float t = aeloPhotoTime.x * SP(fx), person = texture(lightMap, uv).r, big = SZ(fx), wind = TURN(fx), many = MANY(fx);
    for (int i = 0; i < 3; ++i)
    {
        float fi = float(i), z = (3.6 + fi * 3.0) / big, rise = kind == 1 || kind == 3 ? -1.0 : 1.0;
        vec2 q = uv * vec2(aeloPhotoTime.y, 1.0) * z;
        q += vec2(sin(q.y * 1.3 + t * 0.7 + fi) * 0.25 + t * (0.06 * (fi - 1.0) + 0.5 * wind), rise * t * (kind == 0 ? 0.42 : 0.22) * (1.0 + 0.2 * fi));
        vec2 k = floor(q), f = fract(q) - 0.5;
        float r = h(k + fi * 13.0 + float(kind) * 57.0), r2 = h(k + 9.4);
        f -= (vec2(h(k + 2.0), h(k + 5.0)) - 0.5) * 0.5;
        float s = 0.10 + 0.07 * r, soft = i == 0 ? 0.05 : 0.012, w = 0.0;
        vec3 tint = vec3(1.0);
        if (kind == 0)
        {
            float a = r * 6.28 + t * (1.5 + 2.0 * r);
            f = mat2(cos(a), -sin(a), sin(a), cos(a)) * f;
            f.y *= 1.6 + 1.2 * sin(t * 4.0 * (0.5 + r2) + r * 9.0);
            w = 1.0 - smoothstep(s * 0.5 - soft, s * 0.5 + soft, max(abs(f.x), abs(f.y)));
            tint = r2 < 0.2 ? vec3(1.0, 0.20, 0.30) : r2 < 0.4 ? vec3(1.0, 0.78, 0.12) : r2 < 0.6 ? vec3(0.15, 0.70, 1.0) : r2 < 0.8 ? vec3(0.30, 0.92, 0.40) : vec3(0.80, 0.35, 1.0);
        }
        else if (kind == 1)
        {
            float a = (r2 - 0.5) * 0.7 + 0.15 * sin(t + r * 20.0);
            f = mat2(cos(a), -sin(a), sin(a), cos(a)) * f;
            w = heart(f / (s * 0.62) + vec2(0.0, 0.1)) * (1.0 - smoothstep(s * 1.2, s * 1.4, length(f)));
            tint = mix(vec3(1.0, 0.10, 0.24), vec3(1.0, 0.50, 0.66), r2) * (1.0 + 0.9 * f.y / s);
        }
        else if (kind == 2)
        {
            float a = r * 6.28 + t * (0.5 + r);
            f = mat2(cos(a), -sin(a), sin(a), cos(a)) * f;
            f.x *= 1.0 + 0.8 * abs(sin(t * 1.4 * (0.5 + r2) + r * 9.0));
            float leaf = abs(f.x) / (0.42 * s) + f.y * f.y / (s * s);
            w = 1.0 - smoothstep(1.0 - soft / s, 1.0 + soft / s, leaf);
            tint = (r2 < 0.34 ? vec3(1.0, 0.36, 0.04) : r2 < 0.67 ? vec3(1.0, 0.66, 0.08) : vec3(0.55, 0.14, 0.04)) * (0.72 + 0.28 * smoothstep(0.0, 0.03, abs(f.x)));
        }
        else
        {
            float d = length(f);
            w = smoothstep(s * 0.70, s * 0.96, d) * (1.0 - smoothstep(s * 0.96, s * 1.04, d)) * 0.85 + (1.0 - smoothstep(s * 0.96, s * 1.04, d)) * 0.07
                + (1.0 - smoothstep(0.0, s * 0.24, length(f - vec2(-0.36, 0.40) * s))) * 0.9;
            tint = 0.62 + 0.38 * cos(6.28 * (d / s * 1.3 + r + vec3(0.0, 0.33, 0.67)));
        }
        tint = own(fx, tint);
        float show = step(0.58 - 0.4 * many, r) * (i == 2 ? 1.0 - person : 1.0) * (i == 0 ? 0.7 : 0.95) * amount;
        if (kind == 3) c += tint * w * show * 0.6;
        else c = mix(c, tint, w * show);
    }
    return c;
}

float pattern(vec3 pos)
{
    vec3 d = pos - aeloPhotoCentre.xyz;
    vec2 q = vec2(dot(d, aeloPhotoAcross), dot(d, aeloPhotoUp));
    float kind = aeloPhotoPattern.x, s = 1.0, t = aeloPhotoTime.x;
    if (kind < 1.5) s = smoothstep(0.28, 0.42, abs(fract((q.y + q.x * 0.18) * 4.6) - 0.5) * 1.02);
    else if (kind < 2.5) s = smoothstep(0.40, 0.58, fbm(q * 2.7 + vec2(sin(t * 0.4) * 0.08, t * 0.02) + 40.0));
    else if (kind < 3.5) { vec2 c = abs(fract(q * vec2(1.25, 1.05) + 0.5) - 0.5); s = smoothstep(0.47, 0.43, max(c.x, c.y)); }
    else
    {
        vec2 p = q * 3.4 + vec2(t * 0.12, t * 0.05), c = fract(p) - 0.5, i = floor(p);
        s = smoothstep(0.26, 0.08, length(c - (vec2(h(i), h(i + 3.0)) - 0.5) * 0.45));
    }
    // It belongs to the person's light, and is gone a few metres away.
    return mix(1.0, s, aeloPhotoPattern.y * (1.0 - smoothstep(3.0, 9.0, length(d))));
}

vec3 scene(vec2 u)
{
    float m = you(u);
    vec3 a = lin(pic(u)), b = a;
    if (E(0) + E(1) > 0.0) b = lin(texture(specularRect, u).rgb);
    vec3 back = mix(a, b, E(0));
    vec2 f = kept(u);
    if (E(1) > 0.0)
    {
        float k = smoothstep(0.10 * SZ(1), 0.34 * SZ(1), abs(f.y - 0.55 - 0.4 * TURN(1))) * E(1);
        back = mix(back, b, k);
        a = mix(a, lin(texture(emissiveRect, u).rgb), k * 0.75);
    }
    if (E(26) > 0.0)
    {
        // The background streaks toward the person, who is left out of it.
        vec2 d = u - aeloPhotoAt.xy;
        vec3 s = vec3(0.0);
        float all = 0.0, j = h(u * 517.0 + 3.0);
        for (int i = 0; i < 14; ++i)
        {
            vec2 q = u - d * (float(i) + j) / 14.0 * 0.32 * E(26);
            float w = 1.0 - you(q) * 0.97;
            s += lin(texture(diffuseRect, q).rgb) * w;
            all += w;
        }
        back = mix(back, s / max(all, 0.001), smoothstep(0.02, 0.20, length(d * vec2(aeloPhotoTime.y, 1.0))));
    }
    vec3 pos = vec3(0.0);
    float depth = 1.0;
    if (E(18) > 0.0 || aeloPhotoPattern.x > 0.0)
    {
        depth = texture(depthMap, u).r;
        vec4 p = aeloPhotoUnproject * vec4(vec3(u, depth) * 2.0 - 1.0, 1.0);
        pos = p.xyz / p.w;
    }
    if (E(15) > 0.0)
    {
        vec3 s = mix(vec3(1.15, 0.42, 0.16), vec3(0.16, 0.10, 0.42), smoothstep(0.30, 0.98, f.y));
        s = mix(s, vec3(0.95, 0.30, 0.38), 0.6 * exp(-pow((f.y - 0.52) * 4.2, 2.0)));
        float c = smoothstep(0.45, 0.78, fbm(vec2(f.x * 3.4 + aeloPhotoTime.x * 0.012, f.y * 9.0)));
        s = mix(s, vec3(1.35, 0.62, 0.42) * (1.2 - f.y * 0.7), c * 0.6);
        vec2 q = (f - vec2(0.79, 0.40)) * vec2(aeloPhotoTime.y * aeloPhotoFrame.z / aeloPhotoFrame.w, 1.0);
        s += vec3(1.5, 0.8, 0.4) * (smoothstep(0.062, 0.056, length(q)) + 0.35 * exp(-length(q) * 6.0));
        float d = 0.30 + 0.04 * sin(f.x * 5.0 + 1.0) + 0.03 * sin(f.x * 13.0);
        s = mix(s, vec3(0.07, 0.03, 0.12), smoothstep(d + 0.006, d, f.y));
        back = mix(back, s, E(15));
    }
    if (E(52) > 0.0)
    {
        vec2 q = f * vec2(aeloPhotoTime.y * aeloPhotoFrame.z / aeloPhotoFrame.w, 1.0);
        vec3 s = mix(vec3(0.020, 0.035, 0.11), vec3(0.004, 0.006, 0.03), smoothstep(0.2, 1.0, f.y));
        // The band of the galaxy, then small stars and a few big ones.
        float band = exp(-pow((q.y - 0.55 - (q.x - 0.9) * 0.45) * 3.2, 2.0));
        s += (vec3(0.30, 0.22, 0.45) * fbm(q * 3.0 + 9.0) + vec3(0.10, 0.20, 0.38) * fbm(q * 6.0)) * band * 0.9;
        for (int i = 0; i < 2; ++i)
        {
            vec2 g = q * (i == 0 ? 60.0 : 22.0), k = floor(g), o = fract(g) - 0.5 - (vec2(h(k), h(k + 3.7)) - 0.5) * 0.7;
            float r = h(k + 11.0), tw = 0.75 + 0.25 * sin(aeloPhotoTime.x * (1.0 + 3.0 * r) + r * 40.0);
            s += vec3(0.9, 0.95, 1.1) * (1.0 - smoothstep(0.0, i == 0 ? 0.10 : 0.07, length(o))) * step(i == 0 ? 0.72 - 0.25 * band : 0.90, r) * tw * (i == 0 ? 0.7 : 1.6);
        }
        vec2 o = q - vec2(0.36, 0.78);
        s = mix(s, vec3(1.25, 1.2, 1.05) * (0.78 + 0.22 * fbm(o * 26.0 + 4.0)), 1.0 - smoothstep(0.070, 0.074, length(o)));
        s += vec3(0.35, 0.42, 0.6) * exp(-length(o) * 5.5) * 0.5;
        float d = 0.26 + 0.04 * sin(f.x * 5.0 + 1.0) + 0.03 * sin(f.x * 13.0);
        s = mix(s, vec3(0.006, 0.008, 0.02), smoothstep(d + 0.006, d, f.y));
        back = mix(back, s, E(52));
    }
    if (E(18) > 0.0 && depth < 1.0)
    {
        // Fog on the real ground: thick at the floor, gone above the knees.
        float t = aeloPhotoTime.x * SP(18), up = (pos.z - aeloPhotoCentre.w) / SZ(18);
        vec3 haze = own(18, vec3(0.50, 0.54, 0.62));
        float f1 = fbm(pos.xy * 0.45 + vec2(t * 0.05, -t * 0.03)) * 0.75 + fbm(pos.xy * 1.6 - t * 0.04) * 0.45;
        f1 *= smoothstep(1.5, 0.05, up - 0.5 * n(pos.xy * 0.9 + t * 0.06)) * smoothstep(-4.0, 0.0, up);
        back = mix(back, haze, clamp(f1 * 1.15, 0.0, 0.94) * E(18));
        a = mix(a, haze, clamp(f1 * 0.5, 0.0, 0.6) * smoothstep(0.55, 0.0, up) * E(18));
    }
    if (aeloPhotoPattern.x > 0.0 && depth < 1.0)
    {
        float s = pattern(pos);
        a *= mix(0.36, 1.14, s);
        back *= mix(0.52, 1.06, s);
    }
    if (E(30) > 0.0)
    {
        // A beam from above; everything outside it falls dark.
        vec2 wide = vec2(aeloPhotoTime.y * aeloPhotoFrame.z / aeloPhotoFrame.w, 1.0);
        vec2 here = kept(aeloPhotoAt.xy) * wide, top = here + vec2(-0.20 + 0.8 * TURN(30), 1.0), p = f * wide - top;
        vec2 axis = normalize(here - top);
        float along = dot(p, axis), side = abs(p.x * axis.y - p.y * axis.x), width = (0.05 + 0.27 * max(along, 0.0)) * SZ(30);
        float beam = smoothstep(width, width * 0.40, side) * smoothstep(0.0, 0.12, along);
        float motes = 0.6 + 0.8 * fbm(f * wide * 5.0 + vec2(aeloPhotoTime.x * 0.03, -aeloPhotoTime.x * 0.02));
        vec3 lamp = own(30, vec3(1.0, 0.90, 0.72));
        vec3 lampTint = mix(vec3(1.0), lamp / max(max(lamp.r, lamp.g), max(lamp.b, 0.001)), aeloPhotoTone[30].a);
        back = back * mix(vec3(1.0), (0.012 + 1.06 * beam) * lampTint, E(30)) + lamp * beam * 0.05 * motes * E(30);
        a *= 1.0 + 0.22 * E(30);
    }
    if (E(14) > 0.0)
    {
        // Up to five copies, any way round the person.
        float ang = TURN(14) * 3.14159265;
        vec2 way = vec2(cos(ang), sin(ang) * aeloPhotoTime.y) * 0.052 * E(14) * SZ(14);
        for (int i = 5; i > 0; --i)
        {
            float k = float(i);
            if (k > 3.0 + 2.0 * MANY(14)) continue;
            vec2 s = way * k;
            vec3 c = i == 1 ? vec3(0.2, 0.75, 1.0) : i == 2 ? vec3(0.55, 0.35, 1.0) : i == 3 ? vec3(1.0, 0.28, 0.62) : i == 4 ? vec3(1.0, 0.55, 0.2) : vec3(1.0, 0.85, 0.25);
            back = mix(back, own(14, c) * (0.10 + 1.8 * L(lin(texture(diffuseRect, u + s).rgb))) * 1.4, you(u + s) * max(0.82 - 0.18 * k, 0.12));
        }
    }
    if (aeloPhotoTime.z > 0.0)
    {
        vec4 was = texture(bumpMap, u);
        vec3 c = mix(mix(vec3(1.0, 0.28, 0.62), vec3(0.55, 0.35, 1.0), smoothstep(0.05, 0.45, was.a)), vec3(0.2, 0.75, 1.0), smoothstep(0.45, 0.95, was.a));
        back = mix(back, c * (0.08 + 1.9 * was.r * was.r) * 1.35, smoothstep(0.0, 0.30, was.a) * 0.86 * aeloPhotoTime.z);
    }
    if (E(12) > 0.0) back = mix(back, vec3(L(back)) * 0.92, E(12));
    if (E(13) > 0.0)
    {
        float w = texture(projectionMap, u).r;
        vec3 c = own(13, mix(vec3(0.15, 0.85, 1.5), vec3(1.5, 0.2, 1.1), smoothstep(0.2, 0.9, f.y + 0.06 * sin(aeloPhotoTime.x))));
        back += c * pow(w, 2.2 / SZ(13)) * 1.5 * E(13) * (0.9 + 0.1 * sin(aeloPhotoTime.x * 3.0 * SP(13)));
    }
    if (E(27) > 0.0)
    {
        // Cold fire: the person's outline, pulled upward and torn by moving noise.
        float t = aeloPhotoTime.x * SP(27), w = 0.0;
        for (int i = 0; i < 5; ++i)
        {
            float k = float(i) / 4.0;
            vec2 q = u - vec2((n(vec2(u.y * 9.0 - t * 1.1, k * 5.0)) - 0.5) * 0.040 * k, 0.15 * k * E(27) * SZ(27));
            w = max(w, texture(projectionMap, q).r * (1.0 - 0.55 * k));
        }
        float lick = fbm(vec2(u.x * aeloPhotoTime.y * 16.0, u.y * 9.0 - t * 1.6));
        float fire = smoothstep(0.10, 0.85, w * (0.55 + 1.35 * lick));
        back += own(27, mix(vec3(0.30, 0.12, 1.45), vec3(0.35, 1.25, 1.6), fire)) * fire * 1.5 * E(27);
        back += vec3(0.9, 1.0, 1.1) * pow(fire, 4.0) * 0.6 * E(27);
    }
    if (aeloPhotoPattern.w > 0.0)
    {
        vec2 q = (f - aeloPhotoWords.xy) / aeloPhotoWords.zw;
        vec4 w = texture(diffuseMap, clamp(q, 0.0, 1.0));
        if (q == clamp(q, 0.0, 1.0)) back = mix(back, aeloPhotoInk, w.a * 0.96);
    }
    if (E(29) > 0.0)
    {
        // A sticker: a thick white edge and the shadow it would throw.
        float edge = 0.14 / SZ(29);
        back *= 1.0 - 0.45 * (1.0 + TURN(29)) * E(29) * smoothstep(edge - 0.04, edge + 0.08, texture(projectionMap, u + vec2(-0.008, 0.014)).r);
        back = mix(back, own(29, vec3(1.0)), smoothstep(edge - 0.025, edge + 0.025, texture(projectionMap, u).r) * E(29));
    }
    if (E(39) > 0.0)
    {
        float l = pow(clamp(L(a) * 2.4, 0.0, 1.0), 0.8);
        l *= 0.86 + 0.14 * sin(l * 19.0);                       // the banded shine of polished metal
        vec3 gold = mix(vec3(0.05, 0.02, 0.0), vec3(0.75, 0.42, 0.06), smoothstep(0.0, 0.45, l));
        gold = mix(gold, vec3(1.35, 1.05, 0.45), smoothstep(0.40, 0.95, l)) + vec3(1.0, 0.9, 0.6) * pow(l, 6.0) * 0.8;
        if (aeloPhotoTone[39].a > 0.0)
        {
            // Any metal: the colour picked, from deep shade to a bright shine.
            vec3 k = aeloPhotoTone[39].rgb;
            gold = mix(k * 0.04, k * 0.6, smoothstep(0.0, 0.45, l));
            gold = mix(gold, k * 1.2 + 0.12, smoothstep(0.40, 0.95, l)) + (k * 0.5 + 0.5) * pow(l, 6.0) * 0.8;
        }
        a = mix(a, gold, E(39));
    }
    if (E(41) > 0.0)
    {
        // A double exposure: you as a soft black and white print, with a scene filling your
        // shadows, and the rest of the picture faded to paper. The scene is your own picture
        // behind you when one is chosen, otherwise the place beside you, enlarged.
        vec3 scene;
        if (aeloPhotoFiles.y > 0.0) scene = lin(texture(specularMap, cover(kept(u), aeloPhotoFiles.y)).rgb);
        else
        {
            float side = aeloPhotoAt.x < 0.5 ? 0.78 : 0.22;
            vec2 q = clamp(vec2(side + (u.x - aeloPhotoAt.x) * 0.45, 0.25 + u.y * 0.65), 0.0, 1.0);
            scene = mix(lin(texture(diffuseRect, q).rgb), lin(texture(emissiveRect, q).rgb), you(q));
        }
        scene = sqrt(scene);                                                // as it looks on screen
        scene = mix(vec3(L(scene)), scene, 0.8);
        scene = clamp(0.5 + (scene - 0.5) * 1.15, 0.0, 1.0);                // a little more depth
        // Your features against their own surroundings, so any skin tone prints clearly.
        float near = sqrt(L(lin(texture(emissiveRect, u).rgb))), here = sqrt(L(a));
        float print = clamp(mix(near, 0.5, 0.7) + (here - near) * 3.0, 0.0, 1.0);
        // The scene fills you; your features lie over it as light and shade.
        vec3 over = mix(2.0 * scene * print, 1.0 - 2.0 * (1.0 - scene) * (1.0 - print), step(0.5, scene));
        vec3 dbl = mix(over, vec3(print), 0.3);
        a = mix(a, lin(dbl), E(41));
        m *= 1.0 - E(41) * 0.9 * smoothstep(aeloPhotoAt.y - 0.10, aeloPhotoAt.y - 0.45, u.y);
        back = mix(back, vec3(0.88, 0.87, 0.84), E(41));
    }
    if (E(40) > 0.0)
    {
        // Cute glitter: fine holographic dust that shimmers, and a few tiny four-point stars.
        // Measured against a 1080-line picture, so a bigger photo gets finer, sharper
        // glitter rather than bigger glitter. Every shape has soft, smooth edges.
        vec2 p = u * vec2(aeloPhotoTime.y, 1.0) * 1080.0;
        float t = aeloPhotoTime.x * SP(40), lit = 0.55 + 1.3 * sqrt(L(a)), gs = SZ(40);
        vec3 glit = vec3(0.0);
        for (int i = 0; i < 2; ++i)
        {
            // Two layers of dust, offset, so it never looks like a grid.
            float cellSize = i == 0 ? 3.0 : 4.3;
            vec2 g = p / (cellSize * gs) + float(i) * 17.3, k = floor(g);
            vec2 o = (fract(g) - 0.5 - (vec2(h(k), h(k + 5.1)) - 0.5) * 0.6) * cellSize;
            float r = h(k + 2.3 + float(i));
            float tw = pow(0.5 + 0.5 * sin(t * (2.5 + 5.0 * r) + r * 40.0), 5.0);
            vec3 holo = 0.62 + 0.38 * cos(6.2832 * (r * 3.0 + t * 0.12 + vec3(0.0, 0.33, 0.67)));
            glit += holo * exp(-dot(o, o) / 0.35) * tw * step(0.7 - 0.35 * MANY(40), r) * 1.3;
        }
        {
            vec2 g = p / (22.0 * gs), k = floor(g);
            vec2 o = (fract(g) - 0.5 - (vec2(h(k + 1.7), h(k + 9.3)) - 0.5) * 0.5) * 22.0;
            // Each star breathes in and out rather than blinking: its rays reach as it
            // brightens. Four long rays, four short ones between them, and a faint
            // rainbow ring as cut glass throws.
            float r = h(k + 4.1), tw = pow(max(0.0, sin(t * (1.4 + 2.6 * r) + r * 60.0)), 4.0);
            float reach = (2.0 + 3.5 * h(k + 6.6)) * (0.55 + 0.45 * tw);
            float core = exp(-dot(o, o) / 0.8);
            float rays = exp(-abs(o.y) / 0.4 - abs(o.x) / reach) + exp(-abs(o.x) / 0.4 - abs(o.y) / reach);
            vec2 od = vec2(o.x + o.y, o.x - o.y) * 0.7071;
            rays += 0.45 * (exp(-abs(od.y) / 0.32 - abs(od.x) / (reach * 0.45)) + exp(-abs(od.x) / 0.32 - abs(od.y) / (reach * 0.45)));
            float ringAt = length(o) / (reach * 0.8);
            vec3 ring = (0.5 + 0.5 * cos(6.2832 * (ringAt * 1.5 + vec3(0.0, 0.33, 0.67)))) * exp(-(ringAt - 1.0) * (ringAt - 1.0) * 14.0) * 0.16;
            vec3 c = mix(vec3(1.0, 0.72, 0.9), vec3(0.75, 0.88, 1.0), h(k + 3.3));
            glit += (mix(c, vec3(1.0), core) * (core + 0.7 * rays) + ring) * tw * step(0.5 - 0.4 * MANY(40), r) * 1.4;
        }
        a += own(40, glit) * lit * 1.3 * E(40);
    }
    if (E(38) > 0.0)
    {
        a = mix(a, vec3(L(a)) * own(38, vec3(0.75, 0.92, 1.1)) * 1.5 + 0.03, 0.8 * E(38));
        back += own(38, vec3(0.5, 0.7, 1.0)) * pow(texture(projectionMap, u).r, 2.0) * 0.25 * E(38);
        // More gone toward the feet.
        m *= 1.0 - E(38) * (0.42 + 0.45 * smoothstep(aeloPhotoAt.y + 0.02, aeloPhotoAt.y - 0.38, u.y));
    }
    if (E(42) > 0.0)
    {
        // Squares of you come loose on one side and are carried off.
        vec2 grid = vec2(aeloPhotoTime.y, 1.0) * 70.0 / SZ(42), k = floor(u * grid), in0 = fract(u * grid);
        float push = E(42) * 1.2 - 0.8;
        for (int j = 3; j > 0; --j)
        {
            float fj = float(j);
            vec2 from = k - vec2(fj * 3.0 + floor(h(k + fj) * 3.0), 1.0 - fj - floor(h(k + fj + 3.0) * 3.0));
            vec2 q = (from + in0) / grid;
            float lost = step(h(from), clamp((q.x - aeloPhotoAt.x) * aeloPhotoTime.y * 3.6 + push, 0.0, 1.0));
            back = mix(back, lin(texture(diffuseRect, q).rgb), texture(lightMap, q).r * lost * step(h(k + fj * 7.0), 0.42 - 0.09 * fj));
        }
        m *= 1.0 - step(h(k), clamp((u.x - aeloPhotoAt.x) * aeloPhotoTime.y * 3.6 + push, 0.0, 1.0));
    }
    if (E(28) > 0.0)
    {
        float t = aeloPhotoTime.x * SP(28);
        float scan = 0.72 + 0.28 * sin(u.y * 520.0 / SZ(28) - t * 5.0), flick = 0.86 + 0.14 * step(0.35, h(vec2(floor(t * 14.0), 2.0)));
        float bar = smoothstep(0.035, 0.0, abs(fract(u.y * 1.3 - t * 0.21) - 0.5));
        vec3 holo = own(28, vec3(0.10, 0.62, 1.25)) * (0.14 + 1.55 * sqrt(L(a))) * scan * flick + own(28, vec3(0.3, 0.9, 1.3)) * bar * 0.5;
        a = mix(a, holo, E(28));
        back += own(28, vec3(0.12, 0.6, 1.2)) * pow(texture(projectionMap, u).r, 2.0) * 0.55 * E(28);
        // Light, not a body: a little of the room shows through.
        m *= 1.0 - 0.28 * E(28) * (0.6 + 0.4 * scan);
    }
    return mix(back, a, m);
}
vec3 glowAt(vec2 u) { return lin(texture(bloomMap, u).rgb); }

void main()
{
    vec2 uv = vary_fragcoord.xy, u = uv, keep = kept(uv), size = aeloPhotoSize.xy;
    vec2 pixel = gl_FragCoord.xy - aeloPhotoSize.zw;
    float t = aeloPhotoTime.x, ratio = aeloPhotoTime.y, unit = 720.0 / size.y;
    vec4 plain = texture(diffuseRect, uv);
    // Before and after.
    if (aeloPhotoPattern.z > 0.0 && keep.x < aeloPhotoPattern.z) { frag_color = plain; return; }

    vec2 shape = vec2(ratio * aeloPhotoFrame.z / aeloPhotoFrame.w, 1.0);
    float rim = length((keep - 0.5) * shape) / (0.5 * length(shape));
    float seam = 0.0;
    if (E(53) > 0.0 && keep.x > 0.5) u.x = (1.0 - keep.x) * aeloPhotoFrame.z + aeloPhotoFrame.x;
    if (E(57) > 0.0)
    {
        // Three strips: your face, all of you, your face again the other way round.
        float part = floor(clamp(keep.x, 0.0, 0.9999) * 3.0), x = fract(clamp(keep.x, 0.0, 0.9999) * 3.0) - 0.5;
        float zoom = part == 1.0 ? 1.0 : mix(1.0, 0.5, E(57));
        vec2 mid = kept(aeloPhotoAt.xy);
        vec2 q = vec2(mid.x + (part == 0.0 ? -x : x) / 3.0 * zoom, part == 1.0 ? keep.y : mid.y + 0.10 + (keep.y - 0.5) * zoom);
        u = clamp(q, 0.0, 1.0) * aeloPhotoFrame.zw + aeloPhotoFrame.xy;
        seam = 1.0 - smoothstep(0.006, 0.012, 0.5 - abs(x));
        if (part == 0.0 && x < 0.0 || part == 2.0 && x > 0.0) seam *= step(abs(x), 0.47);
    }
    if (E(24) > 0.0)
    {
        // The middle swells; the corners stay where they are.
        vec2 p = (kept(u) - 0.5) * shape;
        p *= mix(1.0, 0.42 + 0.58 * dot(p, p) / (0.25 * dot(shape, shape)), E(24));
        u = (p / shape + 0.5) * aeloPhotoFrame.zw + aeloPhotoFrame.xy;
    }
    if (E(25) > 0.0)
    {
        // Slices mirrored round the middle. More of it is more slices.
        vec2 p = (kept(u) - 0.5) * shape;
        float wedge = 3.14159265 / floor(3.5 + 5.0 * E(25));
        float a = abs(mod(atan(p.x, p.y) + TURN(25) * 3.14159265 + wedge, 2.0 * wedge) - wedge);
        vec2 q = vec2(sin(a), cos(a)) * length(p) * 0.8 / shape + 0.5;
        u = (1.0 - abs(mod(q, 2.0) - 1.0)) * aeloPhotoFrame.zw + aeloPhotoFrame.xy;
    }
    if (E(33) > 0.0) u += vec2(sin(u.y * 17.0 + t * 1.3) + 0.4 * sin(u.y * 41.0 - t * 0.9), cos(u.x * 13.0 + t * 1.1)) * 0.0035 * E(33);
    if (E(55) > 0.0)
    {
        float z = 1.0 / SZ(55), s = t * SP(55);
        u += (vec2(n(vec2(u.x * 30.0 * z, u.y * 14.0 * z - s * 1.5)), n(vec2(u.x * 26.0 * z + 7.0, u.y * 16.0 * z - s * 1.8))) - 0.5) * 0.012 * E(55) * (1.0 - 0.6 * keep.y);
    }
    float lead = 1.0, pane = 0.5;
    if (E(35) > 0.0)
    {
        // Each pane shows the one colour found at its middle.
        float count = mix(120.0, 44.0, E(35)), d1 = 9.0, d2 = 9.0;
        vec2 q = u * vec2(ratio, 1.0) * count, cell = floor(q), at = q, best = cell;
        for (int y = -1; y <= 1; ++y)
            for (int x = -1; x <= 1; ++x)
            {
                vec2 k = cell + vec2(float(x), float(y)), seed = k + 0.5 + (vec2(h(k), h(k + 7.3)) - 0.5) * 0.8;
                float d = length(q - seed);
                if (d < d1) { d2 = d1; d1 = d; at = seed; best = k; }
                else if (d < d2) d2 = d;
            }
        lead = smoothstep(0.04, 0.13, d2 - d1);
        pane = h(best + 3.1);
        u = at / count / vec2(ratio, 1.0);
    }
    if (E(19) > 0.0)
    {
        float y = floor(u.y * 240.0) / 240.0;
        u.x += (0.0016 * sin(y * 90.0 + t * 7.0) + 0.004 * (h(vec2(y, floor(t * 18.0))) - 0.5) * step(0.93, n(vec2(y * 9.0, t * 3.0)))) * E(19) * 1.6;
        u.x += smoothstep(0.05, 0.0, abs(y - fract(t * 0.13))) * 0.014 * E(19);
    }
    if (E(20) > 0.0)
    {
        float f = floor(t * 7.0 * SP(20)), rows = 26.0 / SZ(20), y = floor(u.y * rows + 3.0 * h(vec2(f, 1.0))) / rows, r = h(vec2(y, f));
        u.x += step(1.0 - 0.34 * E(20), r) * (h(vec2(f, y + 2.0)) - 0.5) * 0.20 * E(20);
    }
    vec2 cells = vec2(ratio, 1.0) * 134.0 / SZ(22);
    if (E(22) > 0.0) u = (floor(u * cells) + 0.5) / cells;
    vec2 studs = vec2(ratio, 1.0) * mix(74.0, 34.0, E(66)), typed = vec2(720.0 * ratio / 8.0, 720.0 / 13.0);
    if (E(66) > 0.0) u = (floor(u * studs) + 0.5) / studs;
    if (E(67) > 0.0) u = (floor(u * typed) + 0.5) / typed;
    vec2 wet = vec2(0.0);
    float drops = 0.0;
    if (E(16) > 0.0)
    {
        for (int i = 0; i < 3; ++i)
        {
            float z = (7.0 + float(i) * 6.0) / SZ(16);
            vec2 q = u * vec2(ratio, 1.0) * z;
            q.y += float(i) * 0.7 + (i == 0 ? t * 0.10 * SP(16) : 0.0);
            vec2 c = floor(q), f = fract(q) - 0.5;
            float r = h(c + float(i) * 9.0);
            vec2 j = (vec2(h(c + 1.3), h(c + 4.1)) - 0.5) * 0.55, d = f - j;
            float s = (0.07 + 0.20 * r * r) * step(0.46 - 0.4 * MANY(16), r);
            d.y *= 0.82;
            float k = s > 0.0 ? 1.0 - smoothstep(s * 0.45, s, length(d)) : 0.0;
            wet -= d * k * 1.8 / z;
            drops = max(drops, k);
        }
        u += wet * E(16) * 0.45;
    }
    vec3 c;
    float fr = E(2) * 0.010 * (0.3 + 3.2 * dot(keep - 0.5, keep - 0.5)) + E(20) * 0.005 + E(19) * 0.0022;
    vec2 dir = E(20) + E(19) > 0.0 ? vec2(1.0, 0.0) : normalize(keep - 0.5 + 0.0001);
    if (fr > 0.0) c = vec3(scene(u + dir * fr).r, scene(u).g, scene(u - dir * fr).b);
    else c = scene(u);
    // Fixing the picture itself, before anything is added to it.
    if (E(75) > 0.0)
    {
        // Smooth skies: where the pixels round about are nearly the same, blend them, so steps in a sky melt away.
        vec3 here = sqrt(c), sum = here;
        float all = 1.0, j = h(uv * 911.0) * 6.2832;
        for (int i = 0; i < 6; ++i)
        {
            float a = j + float(i) * 1.0472;
            vec3 s = texture(diffuseRect, u + vec2(cos(a), sin(a)) * (5.0 + 12.0 * E(75)) / size).rgb;
            float w = 1.0 - smoothstep(0.010, 0.022 + 0.010 * E(75), length(s - here));
            sum += s * w;
            all += w;
        }
        c = lin(mix(here, sum / all, E(75)));
    }
    if (E(68) > 0.0)
    {
        // Sharpen by how much room there is, so edges that are already strong do not ring.
        vec2 px = 1.0 / size;
        vec3 a = texture(diffuseRect, u + vec2(px.x, 0.0)).rgb, b = texture(diffuseRect, u - vec2(px.x, 0.0)).rgb;
        vec3 d = texture(diffuseRect, u + vec2(0.0, px.y)).rgb, e = texture(diffuseRect, u - vec2(0.0, px.y)).rgb;
        vec3 here = sqrt(c), least = min(here, min(min(a, b), min(d, e))), most = max(here, max(max(a, b), max(d, e)));
        vec3 room = clamp(min(least, 1.0 - most) / max(most, vec3(0.001)), 0.0, 1.0);
        vec3 w = -sqrt(room) * mix(0.06, 0.19, E(68));
        c = lin(clamp((here + (a + b + d + e) * w) / (1.0 + 4.0 * w), 0.0, 1.0));
    }
    if (E(69) > 0.0)
    {
        // Clarity: the middle tones pull away from their surroundings.
        vec3 here = sqrt(c);
        float y0 = L(here), around = L(texture(emissiveRect, u).rgb), mid = 1.0 - pow(abs(y0 * 2.0 - 1.0), 2.0);
        float y1 = clamp(y0 + (y0 - around) * 1.1 * E(69) * mid, 0.0, 1.0);
        c = lin(here * y1 / max(y0, 0.002));
    }
    if (E(74) > 0.0)
    {
        // Dehaze: the grey veil over a place is about as bright as its darkest colour.
        vec3 w = texture(emissiveRect, u).rgb;
        float veil = min(min(w.r, w.g), w.b) * 0.8 * E(74);
        vec3 here = (sqrt(c) - veil) / max(1.0 - veil, 0.25);
        c = lin(clamp(mix(vec3(L(here)), here, 1.0 + 0.2 * E(74)), 0.0, 1.0));
    }
    if (E(76) > 0.0 && aeloPhotoTime.w <= 0.0)
    {
        // Deep shading: what is nearer than a spot, close beside it, keeps some light off it.
        vec4 e4 = aeloPhotoUnproject * vec4(0.0, 0.0, -1.0, 1.0);
        vec3 eye = e4.xyz / e4.w;
        float away = length(placeAt(u) - eye), shade = 0.0, j = h(uv * 733.0) * 6.2832;
        if (away < 256.0)
        {
            float r = clamp(0.8 / away, 0.004, 0.07);
            for (int i = 0; i < 12; ++i)
            {
                float a = j + float(i) * 2.39996, k = sqrt((float(i) + 0.5) / 12.0);
                float d = away - length(placeAt(u + vec2(cos(a) / ratio, sin(a)) * r * k) - eye);
                shade += smoothstep(0.03, 0.18, d) * (1.0 - smoothstep(0.7, 2.2, d));
            }
            c *= 1.0 - 0.75 * E(76) * shade / 12.0;
        }
    }
    if (E(80) > 0.0 && aeloPhotoFiles.y > 0.0)
    {
        // Your own picture, everywhere but on the people.
        vec4 p = texture(specularMap, cover(kept(u), aeloPhotoFiles.y));
        c = mix(c, lin(p.rgb), E(80) * p.a * (1.0 - you(u)));
    }
    if (E(16) > 0.0)
    {
        vec3 fogged = mix(c, lin(texture(emissiveRect, u).rgb) * 1.15 + 0.006, 0.42 * E(16) * (1.0 - you(uv) * 0.75));
        c = mix(fogged, c * 1.25 + 0.01, drops * E(16));
    }
    if (E(4) > 0.0)
    {
        vec3 q = vec3(0.0);
        for (int i = 0; i < 3; ++i)
        {
            float a = float(i) * 2.094 + 0.6;
            vec2 s = vec2(cos(a) * 0.6, sin(a)) * 0.105 * E(4);
            q += scene(u + s) * (i == 0 ? vec3(1.5, 0.5, 0.5) : i == 1 ? vec3(0.5, 1.5, 0.6) : vec3(0.5, 0.7, 1.6));
        }
        float k = smoothstep(0.10, 0.44, length((keep - vec2(0.5, 0.58)) * vec2(ratio * aeloPhotoFrame.z / aeloPhotoFrame.w, 1.0))) * E(4);
        c = mix(c, c * 0.35 + q * 0.42, k);
    }
    if (E(6) > 0.0) c += own(6, vec3(1.5, 0.30, 0.08)) * L(glowAt(u)) * 1.7 * E(6);
    if (E(7) > 0.0)
    {
        vec3 w = lin(texture(emissiveRect, u).rgb);
        c = mix(c, max(c, w * 1.1 + 0.035), 0.62 * E(7)) + w * 0.22 * E(7);
    }
    if (E(3) > 0.0)
    {
        vec3 s = vec3(0.0);
        float lean = TURN(3) * 1.5708;
        vec2 along = vec2(cos(lean), sin(lean) * ratio) * 0.0105 * SZ(3);
        for (int i = -22; i <= 22; ++i) s += glowAt(u + along * float(i)) * exp(-abs(float(i)) * 0.10);
        c += s * own(3, vec3(0.16, 0.34, 1.0)) * 0.17 * E(3);
    }
    if (E(5) > 0.0)
    {
        vec3 s = vec3(0.0);
        for (int i = -9; i <= 9; ++i)
        {
            float w = exp(-abs(float(i)) * 0.36), d = float(i) * 0.0030 * SZ(5);
            s += w * (max(glowAt(u + vec2(d, 0.0)) - 0.10, 0.0) + max(glowAt(u + vec2(0.0, d * ratio)) - 0.10, 0.0)
                + 0.7 * max(glowAt(u + vec2(d, d * ratio) * 0.6) - 0.10, 0.0) + 0.7 * max(glowAt(u + vec2(d, -d * ratio) * 0.6) - 0.10, 0.0));
        }
        c += own(5, s) * 0.34 * E(5) * (0.85 + 0.15 * sin(t * 2.0 * SP(5) + u.x * 30.0));
    }
    if (E(9) > 0.0)
    {
        float t = aeloPhotoTime.x * SP(9), kx = keep.x - TURN(9) * 1.1;
        float y = keep.y + 0.12 * sin(t * 0.25);
        float a = exp(-pow((kx + 0.05 + 0.05 * sin(keep.y * 3.0 + t * 0.3)) * 2.5 / SZ(9), 2.0)) * (0.5 + 0.5 * sin(y * 2.8 + 0.6));
        float b = exp(-pow((1.03 - keep.x) * 6.0, 2.0)) * smoothstep(0.1, 0.8, keep.y);
        c += (own(9, vec3(1.25, 0.36, 0.07)) * a + own(9, vec3(1.0, 0.16, 0.22)) * b * 0.6) * 0.42 * E(9);
    }
    if (E(17) > 0.0)
    {
        float t = aeloPhotoTime.x * SP(17);
        for (int i = 0; i < 3; ++i)
        {
            float z = (3.4 + float(i) * 3.2) / SZ(17);
            vec2 q = uv * vec2(ratio, 1.0) * z;
            q += vec2(t * (0.14 + 0.5 * TURN(17)) * (1.0 + float(i) * 0.3) + sin(q.y * 1.4 + t * 0.6) * 0.22, t * 0.26);
            vec2 k = floor(q), f = fract(q) - 0.5;
            float r = h(k + float(i) * 31.0);
            f -= (vec2(h(k + 2.0), h(k + 5.0)) - 0.5) * 0.5;
            float a = r * 6.28 + t * (0.6 + r);
            f = mat2(cos(a), -sin(a), sin(a), cos(a)) * f;
            f.y *= 1.9 + sin(t * 1.3 + r * 9.0);
            float s = 0.10 + 0.06 * r, b = i == 0 ? 0.09 : 0.02;
            float w = (1.0 - smoothstep(s - b * 0.4, s + b, length(f) + f.x * 0.22)) * step(0.60 - 0.4 * MANY(17), r);
            c = mix(c, own(17, mix(vec3(0.95, 0.40, 0.52), vec3(1.1, 0.72, 0.78), clamp(f.x * 3.0 + 0.5, 0.0, 1.0))),
                w * (i == 2 ? 1.0 - you(uv) : 1.0) * (i == 0 ? 0.62 : 0.88) * E(17));
        }
    }

    if (E(56) > 0.0)
    {
        // Every bright light behind you, redrawn as a heart.
        vec3 s = vec3(0.0);
        float big = 0.018 + 0.030 * E(56);
        for (int y = -5; y <= 5; ++y)
            for (int x = -5; x <= 5; ++x)
            {
                vec2 o = vec2(float(x), float(y)) / 5.0;
                s += lin(texture(noiseMap, u - o * vec2(big / ratio, big)).rgb) * heart(o * 1.25 + vec2(0.0, 0.1));
            }
        c += s * own(56, vec3(1.0, 0.42, 0.58)) * 0.20 * (1.0 - you(u) * 0.8);
    }
    if (E(77) + E(78) > 0.0)
    {
        // Every bright light behind you, through a six-sided opening or as a star.
        vec3 sh = vec3(0.0), ss = vec3(0.0);
        float big = 0.016 + 0.028 * max(E(77), E(78));
        for (int y = -5; y <= 5; ++y)
            for (int x = -5; x <= 5; ++x)
            {
                vec2 o = vec2(float(x), float(y)) / 5.0;
                vec3 b = lin(texture(noiseMap, u - o * vec2(big / ratio, big)).rgb);
                sh += b * hexagon(o * 1.15);
                ss += b * star(o * 1.15);
            }
        c += (sh * own(77, vec3(1.0)) * E(77) + ss * own(78, vec3(1.0, 0.92, 0.78)) * E(78)) * 0.18 * (1.0 - you(u) * 0.8);
    }
    if (E(45) > 0.0)
    {
        // A low sun out of the corner. You, and anything dark, throw long shadows through its light.
        // Many shafts of different widths that breathe slowly, dust that drifts in
        // them, and the light is laid over the picture as light is: what is bright
        // stays bright and the dark between the shafts keeps its depth.
        float sunAt = TURN(45) < 0.0 ? mix(0.82, -0.04, -TURN(45)) : mix(0.82, 1.04, TURN(45)), shafts = exp2(MANY(45) * 1.2);
        vec2 d = vec2(sunAt, 1.04) - keep;
        float s = 0.0, j = h(uv * 311.0 + 1.0);
        for (int i = 0; i < 20; ++i)
        {
            vec2 q = (keep + d * (float(i) + j) / 20.0 * 0.9) * aeloPhotoFrame.zw + aeloPhotoFrame.xy;
            s += (1.0 - you(q)) * (0.30 + 0.70 * smoothstep(0.02, 0.35, L(lin(texture(diffuseRect, q).rgb))));
        }
        float away = length(d * shape), ang = atan(d.x * shape.x, d.y), slow = aeloPhotoTime.x * 0.05 * SP(45);
        float shaft = n(vec2(ang * 19.0 * shafts, slow)) * 0.50 + n(vec2(ang * 53.0 * shafts, 7.0 - slow * 1.7)) * 0.32
                    + n(vec2(ang * 131.0 * shafts, 3.0 + slow * 2.3)) * 0.18;
        shaft = smoothstep(0.34, 0.74, shaft);
        float shaftLight = pow(s / 20.0, 1.5) * (0.02 + 0.98 * shaft) * exp(-away * 0.9 / SZ(45));
        // Dust that hangs in the light and turns as it drifts.
        vec2 mq = uv * vec2(ratio, 1.0) * 46.0 + vec2(slow * 9.0, slow * 4.0), mk = floor(mq);
        vec2 mf = fract(mq) - 0.5 - (vec2(h(mk + 1.3), h(mk + 7.9)) - 0.5) * 0.7;
        float motes = exp(-dot(mf, mf) / 0.004) * step(0.72, h(mk + 4.4)) * (0.5 + 0.5 * sin(aeloPhotoTime.x * (0.6 + 2.0 * h(mk)) + h(mk + 2.0) * 40.0));
        vec3 sunAdd = own(45, vec3(1.35, 0.95, 0.50)) * (shaftLight * (0.8 + 1.6 * motes) + 0.5 * exp(-away * 5.0)) * 0.9 * E(45);
        c += sunAdd * (1.0 - 0.6 * min(c, vec3(1.0)));
    }
    if (E(51) > 0.0)
    {
        vec3 sum = vec3(0.0);
        float t = aeloPhotoTime.x * SP(51);
        for (int i = 0; i < 3; ++i)
        {
            float fi = float(i), x = keep.x * shape.x * (1.2 + 0.4 * fi) + fi * 3.0;
            float base = 0.50 + 0.10 * fi + 0.10 * sin(x * 1.7 + t * 0.10 + fi) + 0.08 * fbm(vec2(x * 1.3, t * 0.05 + fi));
            float up = keep.y - base;
            sum += own(51, mix(vec3(0.10, 1.0, 0.45), vec3(0.55, 0.25, 1.0), clamp(up * 3.2, 0.0, 1.0)))
                * smoothstep(0.0, 0.02, up) * exp(-max(up, 0.0) * (5.0 - fi) / SZ(51)) * (0.45 + 0.55 * n(vec2(x * 22.0 + t * 0.3, fi)));
        }
        c += sum * 0.55 * (1.0 - you(u)) * (0.30 + 0.70 * (1.0 - clamp(L(c) * 3.0, 0.0, 1.0))) * E(51);
    }
    if (E(44) > 0.0)
    {
        // A bolt wanders down from the top; one fork leaves it part of the way.
        float t = aeloPhotoTime.x * SP(44), thick = SZ(44);
        float seed = floor(t / 1.7), flick = 0.6 + 0.4 * step(0.4, h(vec2(floor(t * 22.0), seed)));
        float y = keep.y, path = 0.18 + 0.64 * h(vec2(seed, 4.0)) + (fbm(vec2(y * 5.0, seed * 3.1)) - 0.5) * 0.34 + (n(vec2(y * 42.0, seed)) - 0.5) * 0.022;
        float d = abs(keep.x - path) * shape.x;
        float bolt = smoothstep(0.30, 0.40, y) * (1.0 - smoothstep(0.0, 0.004 * thick, d) + 0.010 * thick / (d + 0.010 * thick) * 0.55);
        float fork = 0.60 + 0.22 * h(vec2(seed, 7.0)), side = h(vec2(seed, 8.0)) < 0.5 ? -1.0 : 1.0;
        float d2 = abs(keep.x - path - side * (fork - y) * 0.55 - (fbm(vec2(y * 9.0, seed + 5.0)) - fbm(vec2(fork * 9.0, seed + 5.0))) * 0.08) * shape.x;
        bolt += (1.0 - smoothstep(fork - 0.02, fork, y)) * smoothstep(fork - 0.30, fork - 0.22, y) * (1.0 - smoothstep(0.0, 0.003 * thick, d2) + 0.006 * thick / (d2 + 0.006 * thick) * 0.4);
        c += own(44, vec3(0.75, 0.85, 1.35)) * bolt * flick * 2.2 * (1.0 - you(u)) * E(44);
        c = mix(c, c * vec3(0.80, 0.90, 1.25) * 1.3 + vec3(0.0, 0.004, 0.012), 0.45 * flick * E(44));
    }
    if (E(46) > 0.0)
    {
        vec3 sum = vec3(0.0);
        vec2 p = keep * shape;
        float t = aeloPhotoTime.x * SP(46);
        for (int b = 0; b < 5; ++b)
        {
            if (float(b) >= 3.0 + 2.0 * MANY(46)) break;
            float fb = float(b), turn = t / (2.6 + fb * 0.5) + fb * 0.37, age = fract(turn), seed = floor(turn) + fb * 17.0;
            vec2 centre = vec2(0.16 + 0.68 * h(vec2(seed, 1.0)), 0.62 + 0.28 * h(vec2(seed, 2.0))) * shape;
            vec3 tint = own(46, 0.6 + 0.6 * cos(6.28 * (h(vec2(seed, 3.0)) + vec3(0.0, 0.33, 0.67))));
            float grow = 1.0 - exp(-age * 4.0), fade = (1.0 - age) * (1.0 - age);
            for (int i = 0; i < 28; ++i)
            {
                float a = float(i) * 0.2244 + h(vec2(seed, float(i))) * 0.2, span = (0.10 + 0.14 * h(vec2(float(i), seed))) * grow * SZ(46);
                vec2 dir0 = vec2(cos(a), sin(a)), tail = centre + dir0 * span * 0.55, tip = centre + dir0 * span - vec2(0.0, 0.05 * age * age);
                vec2 pa = p - tail, ba = tip - tail;
                float along = clamp(dot(pa, ba) / max(dot(ba, ba), 0.000001), 0.0, 1.0), d = length(pa - ba * along);
                sum += tint * (0.000016 / (d * d + 0.000010)) * fade * (0.15 + 0.85 * along * along);
            }
            sum += tint * 0.0006 / (dot(p - centre, p - centre) + 0.002) * fade * (1.0 - grow);
        }
        c += min(sum, vec3(3.0)) * (1.0 - you(u)) * E(46);
    }
    if (E(36) > 0.0)
    {
        float t = aeloPhotoTime.x * SP(36);
        float w = 0.0;
        for (int i = 0; i < 6; ++i)
        {
            float k = float(i) / 5.0;
            vec2 q = u - vec2((n(vec2(u.y * 8.0 - t * 1.6, k * 5.0)) - 0.5) * 0.05 * k, 0.20 * k * E(36) * SZ(36));
            w = max(w, texture(projectionMap, q).r * (1.0 - 0.6 * k));
        }
        float fire = smoothstep(0.10, 0.85, w * (0.5 + 1.5 * fbm(vec2(u.x * ratio * 14.0, u.y * 8.0 - t * 2.2))));
        c += (own(36, mix(vec3(1.4, 0.12, 0.0), vec3(1.6, 0.75, 0.10), fire)) * fire * 1.5 + vec3(1.2, 1.1, 0.7) * pow(fire, 5.0)) * (1.0 - you(u)) * E(36);
        c += vec3(0.07, 0.02, 0.0) * you(u) * texture(projectionMap, u).r * E(36);
    }
    if (E(37) > 0.0)
    {
        float w = texture(projectionMap, u).r, f = floor(t * 14.0 * SP(37)), arcs = 0.0;
        for (int i = 0; i < 2; ++i)
        {
            float v = fbm(u * vec2(ratio, 1.0) * (7.0 + 5.0 * float(i)) / SZ(37) + vec2(f * 3.7, f * 1.3 + float(i) * 9.0));
            arcs += pow(clamp(1.0 - abs(v - 0.5) * 14.0, 0.0, 1.0), 2.0);
        }
        float ring = smoothstep(0.04, 0.22, w) * (1.0 - smoothstep(0.55, 0.95, w));
        c += (own(37, vec3(0.6, 0.8, 1.6)) * arcs * (0.6 + 0.4 * h(vec2(f, 2.0))) * 2.2 + own(37, vec3(0.25, 0.4, 1.0)) * 0.12) * ring * E(37);
    }
    if (E(43) > 0.0)
    {
        // Four depths of rain. Each drop is a streak with a bright head and a tail
        // that thins out: long and soft up close, a fine hatch behind the person far
        // off. It is lit by what is behind it, so it shows against a lamp and is
        // lost against a dark wall, as rain is.
        float t = aeloPhotoTime.x * SP(43), slant = 0.12 + 0.6 * TURN(43);
        float behind = 0.35 + 1.3 * sqrt(max(L(c), 0.0));
        for (int i = 0; i < 4; ++i)
        {
            float fi = float(i), z = 14.0 + fi * fi * 9.0;
            vec2 q = uv * vec2(ratio, 1.0);
            float across = (q.x + q.y * slant) * z, col = floor(across);
            float fall = q.y * (2.2 + fi * 1.4) / SZ(43) + t * (2.6 + fi * 0.5 + 1.4 * h(vec2(col, fi + 4.0))) + h(vec2(col, fi)) * 7.0;
            float r = h(vec2(col, floor(fall) + fi * 3.0)), y = fract(fall);
            float x = fract(across) - 0.5 - (r - 0.5) * 0.6;
            float wide = (0.03 + 0.02 * r) * (1.0 + fi * fi * 0.25);
            // The head leads at the bottom of its cell; the tail trails up from it.
            float len = 0.2 + 0.3 * h(vec2(col + 3.0, floor(fall)));
            float body = smoothstep(0.0, 0.06, y) * (1.0 - smoothstep(0.06, 0.06 + len, y));
            float w = exp(-x * x / (wide * wide)) * body * step(0.5 - 0.4 * MANY(43), r);
            c += own(43, vec3(0.72, 0.84, 1.0)) * w * behind * (0.34 - 0.07 * fi) * (i >= 2 ? 1.0 - you(uv) : 1.0) * E(43);
        }
        // Farther still it hangs as a veil that drifts along with it.
        float veil = fbm(vec2((uv.x * ratio + uv.y * slant) * 5.0, uv.y * 1.2 + t * 0.9)) * (1.0 - you(uv));
        c = mix(c, c * vec3(0.80, 0.87, 0.98) + own(43, vec3(0.045, 0.052, 0.06)) * veil, 0.6 * E(43));
    }
    if (E(47) > 0.0) c = drifting(c, uv, 0, 47, E(47));
    if (E(48) > 0.0) c = drifting(c, uv, 1, 48, E(48));
    if (E(49) > 0.0) c = drifting(c, uv, 2, 49, E(49));
    if (E(50) > 0.0) c = drifting(c, uv, 3, 50, E(50));
    if (E(54) > 0.0)
    {
        vec3 w = lin(texture(emissiveRect, u).rgb);
        c = mix(c, 1.0 - (1.0 - min(c, vec3(1.0))) * (1.0 - min(w * 1.2, vec3(1.0))), 0.9 * E(54));
        c = mix(vec3(L(c)), c, 1.0 + 0.25 * E(54));
    }
    if (E(31) > 0.0)
    {
        // Five depths of snow. The nearest flakes are large and out of focus, the
        // farthest are dust; each one rocks from side to side as it falls and
        // catches the light on its own beat.
        float t = aeloPhotoTime.x * SP(31);
        for (int i = 0; i < 5; ++i)
        {
            float fi = float(i), z = (3.2 + fi * fi * 1.9) / SZ(31);
            vec2 q = uv * vec2(ratio, 1.0) * z;
            q += vec2(t * (0.04 * (fi - 2.0) + 0.6 * TURN(31)), t * (0.75 - 0.07 * fi));
            vec2 k = floor(q), f = fract(q) - 0.5;
            float r = h(k + fi * 17.0), r2 = h(k + 9.4 + fi);
            f -= (vec2(h(k + 2.7), h(k + 6.1)) - 0.5) * 0.5;
            f.x -= sin(t * (0.9 + 1.6 * r2) + r * 31.0) * 0.13;
            float s = (0.035 + 0.055 * r) * (i == 0 ? 1.5 : 1.0);
            float d = length(f * vec2(1.0, 0.88));
            // Out of focus up close: a soft disc. Farther off: a bright heart and a faint halo.
            float w = i == 0 ? (1.0 - smoothstep(s * 0.35, s * 1.25, d)) * 0.34
                             : exp(-d * d / (s * s * 0.42)) + 0.22 * exp(-d * d / (s * s * 2.6));
            w *= step(0.6 - 0.4 * MANY(31), r) * (0.62 + 0.38 * sin(t * (1.3 + 2.0 * r) + r2 * 50.0));
            // The far layers fall behind the person.
            c = mix(c, own(31, vec3(1.0, 1.02, 1.08)), clamp(w, 0.0, 1.0) * (i >= 3 ? 1.0 - you(uv) : 1.0) * (1.0 - 0.09 * fi) * E(31));
        }
        c = mix(c, c * vec3(0.92, 0.97, 1.06) + 0.012, 0.5 * E(31));
    }
    if (E(32) > 0.0)
    {
        float t = aeloPhotoTime.x * SP(32);
        for (int i = 0; i < 3; ++i)
        {
            float fi = float(i), z = 4.0 + fi * 3.5;
            vec2 q = uv * vec2(ratio, 1.0) * z + vec2(fi * 3.7, -t * 0.03);
            vec2 k = floor(q), f = fract(q) - 0.5;
            float r = h(k + fi * 23.0), turn = t * (0.4 + r) + r * 40.0;
            f -= vec2(sin(turn), cos(turn * 0.8)) * 0.28;
            float lit = step(0.5 - 0.45 * MANY(32), r) * max(0.0, 0.45 + 0.55 * sin(t * (1.2 + 2.0 * r) + r * 20.0));
            float d = length(f), big = (i == 0 ? 2.2 : 1.0) * SZ(32);
            float g = (exp(-d * d * 900.0 / (big * big)) + 0.22 * exp(-d * 14.0 / big)) * lit;
            c += own(32, vec3(1.25, 1.15, 0.35)) * g * (i == 2 ? 1.0 - you(uv) : 1.0) * 1.3 * E(32);
        }
    }
    if (E(33) > 0.0)
    {
        float t = aeloPhotoTime.x * SP(33);
        vec3 sea = own(33, vec3(0.30, 0.78, 1.0)), deep = mix(vec3(0.0, 0.035, 0.07), sea * 0.06, aeloPhotoTone[33].a);
        c = mix(c, lin(texture(emissiveRect, u).rgb), 0.30 * E(33));
        c = mix(c, c * sea + deep, 0.85 * E(33));
        float rays = pow(fbm(vec2(keep.x * 5.0 - keep.y * 1.6 + t * 0.06, t * 0.18)), 2.0) * smoothstep(0.1, 1.0, keep.y);
        c += own(33, vec3(0.45, 0.95, 1.0)) * rays * 0.55 * E(33);
        for (int i = 0; i < 2; ++i)
        {
            float fi = float(i), z = (6.0 + fi * 7.0) / SZ(33);
            vec2 q = uv * vec2(ratio, 1.0) * z;
            q.y -= t * (0.5 + 0.3 * fi);
            q.x += sin(q.y * 2.0 + t) * 0.12;
            vec2 k = floor(q), f = fract(q) - 0.5;
            float r = h(k + fi * 11.0), on = step(0.62 - 0.4 * MANY(33), r);
            f -= (vec2(h(k + 1.9), h(k + 8.4)) - 0.5) * 0.6;
            float s = 0.05 + 0.10 * r, d = length(f);
            // A bubble: a bright ring and one small glint.
            float ring = (1.0 - smoothstep(s * 0.86, s, d)) * (0.18 + 0.82 * smoothstep(s * 0.55, s * 0.86, d));
            ring += (1.0 - smoothstep(0.0, s * 0.30, length(f - vec2(-0.35, 0.35) * s))) * 0.9;
            c += own(33, vec3(0.7, 0.95, 1.0)) * ring * on * 0.35 * E(33);
        }
    }

    // The look: light, film curve, contrast, colour, warmth and tints.
    c *= exp2(aeloPhotoGrade.x);
    c = mix(c, (c * (2.51 * c + 0.03)) / (c * (2.43 * c + 0.59) + 0.14), 0.35 * aeloPhotoHi.w);
    c = sqrt(max(c, 0.0));
    c = (c - 0.42) * aeloPhotoGrade.y + 0.42;
    float y = L(c);
    c = mix(vec3(y), c, aeloPhotoGrade.z);
    c += vec3(0.10, 0.018, -0.10) * aeloPhotoGrade.w * (0.4 + y);
    c += aeloPhotoLo.rgb * (1.0 - smoothstep(0.0, 0.55, y)) + aeloPhotoHi.rgb * smoothstep(0.3, 1.0, y);
    c = mix(c, c * 0.88 + 0.10, clamp(aeloPhotoLo.w * 5.0, 0.0, 1.0));
    if (E(71) + E(72) > 0.0)
    {
        // Dark places open up and bright ones come back, without touching pure black or the middle.
        float y0 = L(c), y1 = y0;
        y1 += E(72) * 0.20 * smoothstep(0.0, 0.12, y0) * (1.0 - smoothstep(0.12, 0.55, y0));
        y1 -= E(71) * 0.32 * smoothstep(0.5, 1.0, y0) * (y0 - 0.45);
        c *= y1 / max(y0, 0.002);
    }
    if (E(70) > 0.0)
    {
        // Vibrance: more colour where there is little, and less on skin.
        float most = max(c.r, max(c.g, c.b)), sat = most - min(c.r, min(c.g, c.b));
        float skin = step(c.b, c.g) * step(c.g, c.r) * (1.0 - smoothstep(0.25, 0.5, sat)) * smoothstep(0.15, 0.35, c.r);
        c = mix(vec3(L(c)), c, 1.0 + E(70) * 0.9 * (1.0 - sat) * (1.0 - 0.7 * skin));
    }
    if (E(73) > 0.0) c *= vec3(1.0 + 0.05 * E(73), 1.0 - 0.06 * E(73), 1.0 + 0.04 * E(73));
    if (E(79) > 0.0 && aeloPhotoFiles.x > 1.0) c = mix(c, colourFile(c), E(79));

    if (E(19) > 0.0)
    {
        c = mix(c, c * vec3(1.05, 1.0, 0.96) + 0.03, E(19));
        c *= 1.0 - 0.16 * E(19) * step(0.5, fract(pixel.y * unit / 2.2));
        c += (h(vec2(floor(uv.y * 240.0), floor(t * 30.0))) - 0.5) * 0.07 * E(19);
        c = mix(c, vec3(0.85), step(0.994, h(floor(uv * vec2(70.0, 240.0)) + floor(t * 24.0))) * (1.0 - smoothstep(0.0, 0.10, keep.y)) * E(19));
    }
    if (E(20) > 0.0)
    {
        float f = floor(t * 7.0 * SP(20));
        vec2 b = floor(uv * vec2(18.0, 11.0));
        c = mix(c, vec3(step(0.5, h(b + f + 1.0)), step(0.5, h(b + f + 2.0)), 1.0) * 0.9, step(1.0 - 0.020 * E(20), h(b + f)) * 0.8);
    }
    if (E(21) > 0.0)
    {
        vec2 d = 1.6 / (size * unit);
        float gx = L(texture(diffuseRect, u + vec2(d.x, 0.0)).rgb) - L(texture(diffuseRect, u - vec2(d.x, 0.0)).rgb);
        float gy = L(texture(diffuseRect, u + vec2(0.0, d.y)).rgb) - L(texture(diffuseRect, u - vec2(0.0, d.y)).rgb);
        float l = L(c), s = floor(pow(clamp(l * 1.25, 0.0, 1.0), 0.75) * 4.0 + 0.5) / 4.0;
        vec3 b = clamp(mix(vec3(1.0), c / max(l, 0.03), 1.35) * s, 0.0, 1.0);
        vec2 q = mat2(0.707, 0.707, -0.707, 0.707) * pixel * unit / (6.5 * SZ(21));
        float ink = smoothstep(0.02, 0.10, length(fract(q) - 0.5) - 0.62 * sqrt(clamp(1.0 - l * 1.5, 0.0, 1.0)));
        b = mix(b * 0.55 + vec3(0.02, 0.01, 0.07), b, ink);
        b = mix(mix(b, b * vec3(1.1, 0.92, 0.55) + vec3(0.12, 0.06, 0.0), 0.6), b, you(uv));
        b *= 1.0 - smoothstep(0.10, 0.26, length(vec2(gx, gy)));
        float m = abs(you(uv + vec2(0.0022, 0.0)) - you(uv - vec2(0.0022, 0.0))) + abs(you(uv + vec2(0.0, 0.004)) - you(uv - vec2(0.0, 0.004)));
        b *= 1.0 - smoothstep(0.15, 0.5, m);
        c = mix(c, b, E(21));
    }
    if (E(22) > 0.0)
    {
        ivec2 k = ivec2(mod(floor(uv * cells), 4.0));
        float order[16] = float[16](0.0, 8.0, 2.0, 10.0, 12.0, 4.0, 14.0, 6.0, 3.0, 11.0, 1.0, 9.0, 15.0, 7.0, 13.0, 5.0);
        float l = clamp(L(c) * 1.12, 0.0, 1.0);
        l = floor(l * 3.0 + (order[k.x + k.y * 4] + 0.5) / 16.0) / 3.0;
        vec3 pale = shown(22, vec3(0.78, 0.86, 0.55));
        c = mix(c, mix(mix(vec3(0.06, 0.11, 0.09), pale * 0.10, aeloPhotoTone[22].a), pale, l), E(22));
    }
    if (E(23) > 0.0)
    {
        float l = clamp(L(c) * 1.1, 0.0, 1.0);
        vec2 q = mat2(0.866, 0.5, -0.5, 0.866) * pixel * unit / (4.2 * SZ(23));
        float d = smoothstep(-0.10, 0.10, l * 1.15 - length(fract(q) - 0.5) * 1.05);
        vec3 a = mix(vec3(0.10, 0.12, 0.42), shown(23, vec3(1.0, 0.36, 0.36)), smoothstep(0.12, 0.55, l) * 0.75 + 0.25 * d);
        a = mix(a, vec3(0.99, 0.94, 0.86), smoothstep(0.45, 0.80, l + 0.16 * (d - 0.5)));
        c = mix(c, a, E(23));
    }
    if (E(58) > 0.0)
    {
        // Canvas under the paint, and colour a little richer.
        vec2 p = pixel * unit;
        c = mix(vec3(L(c)), c, 1.0 + 0.25 * E(58)) * (0.95 + 0.10 * E(58) * n(vec2(p.x * 0.9, p.y * 0.16)) * n(vec2(p.x * 0.16, p.y * 0.9)));
    }
    if (E(59) > 0.0)
    {
        vec2 p = pixel * unit, d = 3.0 / (size * unit);
        vec3 b = mix(c, texture(emissiveRect, u).rgb, 0.35);
        b = mix(b, floor(b * 5.0 + 0.5) / 5.0, 0.5);
        b = pow(clamp(mix(vec3(L(b)), b, 1.35), 0.0, 1.0), vec3(0.62)) * 0.80 + 0.20;
        // Pigment gathers unevenly, settles in the paper, and pools where two washes meet.
        b *= 0.90 + 0.20 * fbm(p * 0.012 + 3.0);
        b -= 0.05 * n(p * 0.8) * (1.0 - L(b));
        float gx = L(texture(emissiveRect, u + vec2(d.x, 0.0)).rgb) - L(texture(emissiveRect, u - vec2(d.x, 0.0)).rgb);
        float gy = L(texture(emissiveRect, u + vec2(0.0, d.y)).rgb) - L(texture(emissiveRect, u - vec2(0.0, d.y)).rgb);
        b *= 1.0 - 0.25 * smoothstep(0.01, 0.07, length(vec2(gx, gy)));
        float edge = max(abs(keep.x - 0.5), abs(keep.y - 0.5)) * 2.0 + (fbm(keep * 6.0 + 2.0) - 0.5) * 0.30;
        b = mix(b, vec3(0.965, 0.955, 0.93) * (0.97 + 0.03 * n(p * 0.5)), smoothstep(0.78, 0.94, edge));
        c = mix(c, b, E(59));
    }
    if (E(60) > 0.0)
    {
        vec2 d = 1.4 / (size * unit);
        float gx = L(texture(diffuseRect, u + vec2(d.x, 0.0)).rgb) - L(texture(diffuseRect, u - vec2(d.x, 0.0)).rgb);
        float gy = L(texture(diffuseRect, u + vec2(0.0, d.y)).rgb) - L(texture(diffuseRect, u - vec2(0.0, d.y)).rgb);
        // Shade from a calmed copy, so busy walls come out as flat colour and not as speckle.
        float calm = L((texture(diffuseRect, u + d * vec2(2.0, 1.0)).rgb + texture(diffuseRect, u - d * vec2(2.0, 1.0)).rgb
            + texture(diffuseRect, u + d * vec2(-1.0, 2.0)).rgb + texture(diffuseRect, u - d * vec2(-1.0, 2.0)).rgb) * 0.25);
        float l = L(c), even = mix(l, calm, 0.7);
        float band = 0.24 + 0.24 * smoothstep(0.16, 0.22, even) + 0.28 * smoothstep(0.42, 0.48, even) + 0.22 * smoothstep(0.74, 0.80, even);
        vec3 b = clamp(mix(vec3(1.0), c / max(l, 0.03), 1.25) * band, 0.0, 1.0);
        b = mix(b, b * vec3(0.80, 0.86, 1.08), (1.0 - smoothstep(0.2, 0.5, l)) * 0.5);
        b *= 1.0 - smoothstep(0.10, 0.24, length(vec2(gx, gy)));
        float m = abs(you(uv + vec2(0.0022, 0.0)) - you(uv - vec2(0.0022, 0.0))) + abs(you(uv + vec2(0.0, 0.004)) - you(uv - vec2(0.0, 0.004)));
        c = mix(c, b * (1.0 - smoothstep(0.15, 0.5, m)), E(60));
    }
    if (E(61) > 0.0) c = mix(c, heatmap(clamp(L(c) * 0.62 + you(uv) * 0.36 + 0.02, 0.0, 1.0)), E(61));
    if (E(62) > 0.0)
    {
        float l = pow(clamp(L(c), 0.0, 1.0), 0.6) * 1.5 + (h(pixel * 0.7 + fract(t) * 61.0) - 0.5) * 0.16;
        l *= 0.86 + 0.14 * sin(pixel.y * unit * 1.6);
        l *= 1.0 - smoothstep(0.46, 0.56, length((keep - 0.5) * vec2(min(shape.x, 1.2), 1.0)));
        c = mix(c, shown(62, vec3(0.10, 1.0, 0.20)) * l + vec3(0.25, 0.25, 0.25) * pow(max(l - 0.8, 0.0), 2.0), E(62));
    }
    if (E(63) > 0.0)
    {
        float l = clamp(L(c), 0.0, 1.0);
        vec3 g = mix(vec3(0.06, 0.0, 0.22), vec3(0.85, 0.05, 0.55), smoothstep(0.0, 0.45, l));
        g = mix(g, vec3(1.0, 0.55, 0.15), smoothstep(0.40, 0.75, l));
        g = mix(g, vec3(1.0, 0.95, 0.60), smoothstep(0.75, 1.0, l));
        c = mix(c, g * (0.90 + 0.10 * sin(pixel.y * unit * 1.5)), E(63));
    }
    if (E(64) > 0.0)
    {
        vec2 d = 1.3 / (size * unit), p = pixel * unit;
        float gx = L(texture(diffuseRect, u + vec2(d.x, 0.0)).rgb) - L(texture(diffuseRect, u - vec2(d.x, 0.0)).rgb);
        float gy = L(texture(diffuseRect, u + vec2(0.0, d.y)).rgb) - L(texture(diffuseRect, u - vec2(0.0, d.y)).rgb);
        float m = abs(you(uv + vec2(0.0022, 0.0)) - you(uv - vec2(0.0022, 0.0))) + abs(you(uv + vec2(0.0, 0.004)) - you(uv - vec2(0.0, 0.004)));
        float ink = max(smoothstep(0.03, 0.14, length(vec2(gx, gy))), smoothstep(0.15, 0.5, m));
        vec2 fine = abs(fract(p / (24.0 * SZ(64))) - 0.5), bold = abs(fract(p / (120.0 * SZ(64))) - 0.5);
        ink = max(ink, max(step(0.47, max(fine.x, fine.y)) * 0.16, step(0.494, max(bold.x, bold.y)) * 0.34));
        vec3 paper = mix(vec3(0.04, 0.17, 0.46), sqrt(aeloPhotoTone[64].rgb), aeloPhotoTone[64].a) * (0.92 + 0.10 * n(p * 0.4)) + vec3(0.05, 0.12, 0.22) * L(c);
        c = mix(c, mix(paper, vec3(0.86, 0.94, 1.0), ink), E(64));
    }
    if (E(65) > 0.0)
    {
        vec2 p = pixel * unit, q = mat2(0.707, 0.707, -0.707, 0.707) * p / (5.0 * SZ(65));
        float l = clamp((L(c) - 0.42) * 1.25 + 0.46, 0.0, 1.0);
        float d = smoothstep(-0.10, 0.10, l * 1.2 - length(fract(q) - 0.5) * 1.1);
        c = mix(c, mix(mix(vec3(0.07, 0.065, 0.06), sqrt(aeloPhotoTone[65].rgb), aeloPhotoTone[65].a), vec3(0.92, 0.89, 0.79) * (0.95 + 0.05 * n(p * 0.3)), d), E(65));
    }
    if (E(66) > 0.0)
    {
        vec2 g = fract(uv * studs) - 0.5;
        float d = length(g), light = dot(g / max(d, 0.001), vec2(-0.707, 0.707));
        c = mix(c, floor(c * 7.0 + 0.5) / 7.0, 0.6);
        c += smoothstep(0.24, 0.30, d) * (1.0 - smoothstep(0.30, 0.36, d)) * light * 0.20;     // the stud's lit and shaded edge
        c *= 1.0 - 0.14 * smoothstep(0.30, 0.36, d) * (1.0 - smoothstep(0.36, 0.44, d)) * max(-light, 0.0);
        c *= 1.0 - 0.40 * smoothstep(0.43, 0.50, max(abs(g.x), abs(g.y)));
    }
    if (E(67) > 0.0)
    {
        float l = pow(clamp(L(c) * 1.15, 0.0, 1.0), 0.6);
        int bits = l > 0.8 ? 11512810 : l > 0.7 ? 13199452 : l > 0.6 ? 15252014 : l > 0.5 ? 23385164 : l > 0.4 ? 15255086 : l > 0.3 ? 332772 : l > 0.2 ? 65600 : 4096;
        c = mix(c, (c * 2.0 + 0.14) * glyph(bits, fract(uv * typed) * 2.0 - 1.0), E(67));
    }
    if (E(34) > 0.0)
    {
        vec2 d = 1.3 / (size * unit), p = pixel * unit;
        float gx = L(texture(diffuseRect, u + vec2(d.x, 0.0)).rgb) - L(texture(diffuseRect, u - vec2(d.x, 0.0)).rgb);
        float gy = L(texture(diffuseRect, u + vec2(0.0, d.y)).rgb) - L(texture(diffuseRect, u - vec2(0.0, d.y)).rgb);
        // Shade by how a place compares with what is around it, so a night scene is not one grey sheet.
        float around = L(texture(emissiveRect, u).rgb), here = L(c);
        float l = clamp(0.56 + (here - around) * 2.4 + (around - 0.4) * 0.45, 0.0, 1.0), edge = smoothstep(0.035, 0.20, length(vec2(gx, gy)));
        float m = abs(you(uv + vec2(0.0022, 0.0)) - you(uv - vec2(0.0022, 0.0))) + abs(you(uv + vec2(0.0, 0.004)) - you(uv - vec2(0.0, 0.004)));
        edge = max(edge, smoothstep(0.15, 0.5, m));
        // Three directions of hatching; the darker the place, the more of them cross.
        float sway = n(p * 0.03) * 1.2, tooth = n(p * 0.9);
        float s1 = (1.0 - smoothstep(0.12, 0.30, abs(fract((p.x + p.y) / (6.5 * SZ(34)) + sway) - 0.5))) * smoothstep(0.72, 0.45, l);
        float s2 = (1.0 - smoothstep(0.12, 0.30, abs(fract((p.x - p.y) / (6.5 * SZ(34)) + sway * 0.7) - 0.5))) * smoothstep(0.48, 0.25, l);
        float s3 = (1.0 - smoothstep(0.12, 0.30, abs(fract(p.y / (4.5 * SZ(34)) + sway) - 0.5))) * smoothstep(0.28, 0.08, l);
        float lead0 = clamp(max(max(s1, s2), s3) * (0.5 + 0.5 * tooth) + edge * 0.9, 0.0, 1.0);
        vec3 paper = vec3(0.955, 0.94, 0.905) * (0.95 + 0.05 * n(p * 0.35));
        c = mix(c, mix(paper, mix(vec3(0.16, 0.16, 0.20), sqrt(aeloPhotoTone[34].rgb), aeloPhotoTone[34].a), lead0 * 0.88), E(34));
    }
    if (E(35) > 0.0)
    {
        // Richer colour, each pane catching its own light, and the lead between them.
        vec3 g = mix(vec3(L(c)), c, 1.6) * (0.98 + 0.30 * pane) + 0.06 * pow(pane, 6.0);
        c = mix(vec3(0.035, 0.03, 0.04), clamp(g, 0.0, 1.0), lead);
    }
    if (E(10) > 0.0)
    {
        float f = floor(t * 9.0 * SP(10)), s = 0.0;
        vec2 wide = vec2(ratio * aeloPhotoFrame.z / aeloPhotoFrame.w, 1.0);
        for (int i = 0; i < 5; ++i)
        {
            vec2 q = vec2(h(vec2(f, float(i))), h(vec2(f + 9.0, float(i))));
            s += 1.0 - smoothstep(0.0008, 0.0026, length((keep - q) * wide) * (0.5 + h(q)) / SZ(10));
        }
        float x = h(vec2(f, 3.3)), w = abs(keep.x - x - 0.004 * sin(keep.y * 14.0 + f));
        s += (1.0 - smoothstep(0.0002, 0.0011, w)) * 0.5 * step(0.35, h(vec2(f, 8.0)));
        vec2 q = keep - vec2(h(vec2(f, 5.0)), h(vec2(f, 6.0)));
        s += (1.0 - smoothstep(0.0004, 0.0016, abs(length(q * wide - 0.03) - 0.045))) * step(0.0, q.x) * 0.6;
        c += s * 0.6 * E(10);
        c -= 0.12 * E(10) * smoothstep(0.60, 0.86, fbm(keep * 9.0 + f));
    }
    if (E(8) > 0.0)
    {
        // Grain the size of film's, whatever the size of the photo.
        float coarse = unit * 1.5 / SZ(8);
        vec2 g = coarse < 1.0 ? floor(pixel * coarse) : pixel;
        float a = h(g * 0.71 + fract(t) * 91.0) + h(g * 0.37 + fract(t) * 47.0) - 1.0;
        c += a * 0.16 * E(8) * (1.0 - 0.55 * abs(L(c) * 2.0 - 1.0));
    }
    if (E(11) > 0.0)
    {
        // Dark corners, or corners of the colour picked.
        float v = smoothstep(0.30, 0.82, length((keep - 0.5) * vec2(1.08, 1.0)) * sqrt(SZ(11))) * 1.05 * E(11);
        c = mix(c * (1.0 - v), mix(c, sqrt(aeloPhotoTone[11].rgb), clamp(v, 0.0, 1.0)), aeloPhotoTone[11].a);
    }
    if (E(24) > 0.0) c *= 1.0 - smoothstep(0.74, 1.0, rim) * 0.9 * E(24);
    c *= 1.0 - seam;
    if (E(81) > 0.0 && aeloPhotoFiles.z > 0.0)
    {
        vec4 p = texture(emissiveMap, cover(keep, aeloPhotoFiles.z));
        c = mix(c, p.rgb, E(81) * p.a);
    }
    // A cut-out keeps its own clear background.
    frag_color = vec4(clamp(c, 0.0, 1.0), aeloPhotoTime.w > 0.0 ? plain.a : 1.0);
}
