/**
 * @file class1/interface/aeloghostlight.glsl
 * Ghostlight: one lantern in a dark world, with the shadows of what is really
 * there; the same place as the spirits see it; and your world as a stage set,
 * cut along its own distances and hung on ropes.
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

uniform vec4 uV[128]; // what the theme says: see its HUD
#define wave uV[2].w   // how far the stage set has spread
#define ground uV[29].z // how high the floor lies
float viewed(vec2 uv, float depth) { return 1. / max((uBack * vec4(vec3(uv, depth) * 2. - 1., 1.)).w, 1e-5); }

#if TRIO_KIND == KIND_SOFT
// In the dark: how close (1 at your eye), you, the floor. On the stage: what the
// first, second and third row of boards are cut from, and you.
void main()
{
    float depth = texture(depthMap, vary_uv).r;
    vec3 pos, a = there(vary_uv, depth, pos);
    float K = uEye.w, z = depth >= 1. ? 9999. : viewed(vary_uv, depth), flat_ = walkable(pos, depth);
    if (wave > 3.)
    {
        float lies = depth >= 1. ? 1. : flat_ * smoothstep(.10 + .03 * z, .05 + .02 * z, abs(pos.z - ground)), up = (1. - lies) * (1. - a.y);
        float one = smoothstep(.80 * K, .74 * K, z), two = smoothstep(2.4 * K, 2.2 * K, z), three = smoothstep(7.6 * K, 7. * K, z);
        frag_color = vec4(one * up, two * (1. - one) * up, three * (1. - two) * up, a.y);
    }
    else frag_color = vec4(depth >= 1. ? 0. : K / (K + z), a.y, flat_, 1);
}

#else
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
float fb(vec2 p) { return n1(p) * .5 + n1(p * 2.03 + 7.1) * .27 + n1(p * 4.1 + 3.7) * .15 + n1(p * 8.3) * .08; }
vec3 lum3(vec3 c) { return vec3(dot(c, vec3(.299, .587, .114))); }

uniform sampler2D emissiveRect; // the picture, half as large and out of focus
uniform sampler2D specularRect; // the distances: see KIND_SOFT
uniform sampler2D bloomMap;     // the six who perform
#define dark uV[0].x
#define R uV[0].y
#define lamp uV[0].zw
#define hold uV[1].x     // how much closer the lantern is held than what is behind it
#define amount uV[1].y
#define many uV[1].z     // a moment ago you stood there
#define flash uV[1].w
#define burst uV[2].xy
#define sight uV[2].z
#define middle uV[3].xy  // where the stage set spreads from
#define spread uV[3].z
#define foot uV[3].w
#define off uV[4]        // boards that are pulled away: front, wings, middle, sky
#define shake uV[5]
#define look uV[6].xy    // where the pointer looks from
#define ghostlamp uV[6].z
#define hub uV[6].w      // the lantern on its stand
#define expo uV[7].x
#define tod uV[7].y
#define haze uV[7].z
#define SPOT(i) uV[8 + i]
#define ONE(i) uV[11 + i]  // how tall, how much of them is there, how they lean, which way they face
#define TWO(i) uV[17 + i]  // their warmth, their eyes, their shadow
#define STANDS(i) uV[23 + i] // feet on the plan, units in a metre there, how far away
#define turned uV[29].xy  // which way the boards of the floor run
#define K uEye.w

float lm(vec3 c) { return dot(c, vec3(.299, .587, .114)); }
vec3 blurred(vec2 q, float l) { return textureLod(emissiveRect, uvOf(q), l).rgb; }
vec4 soft(vec2 q, float l) { return textureLod(specularRect, uvOf(q), l); }
float viewz(float n) { return K * (1. / max(n, .0004) - 1.); }
// A place in the region, from a place on the plan and one over its distance.
vec3 place(vec2 q, float iz)
{
    vec2 uv = vec2((q.x - uView.x) / uView.z, 1. - (q.y - uView.y) / uView.w) * 2. - 1.;
    vec4 p = uBack * vec4(uv, (iz - uBack[3][3]) / uBack[2][3], 1.);
    return p.xyz / p.w;
}
// How many units of the plan a metre has, one metre away.
float lens()
{
    vec4 a = uBack * vec4(0, 1, 0, 1), b = uBack * vec4(0, -1, 0, 1);
    return uView.w / max(length(a.xyz / a.w - b.xyz / b.w) * a.w, 1e-4);
}

// ---- the six
vec2 cell(int i, vec2 p)
{
    float h = ONE(i).x * STANDS(i).z, cs = cos(ONE(i).z), sn = sin(ONE(i).z);
    p = vec2(cs * p.x + sn * p.y, cs * p.y - sn * p.x);
    vec2 u = vec2(p.x / h * ONE(i).w + .5, p.y / h + 1.);
    u.x += sin(u.y * 8. + T * 1.9 + float(i)) * .007 * u.y;
    return u;
}
// The level is worked out by hand: a jump at the edge of the picture would draw a thin line around it.
vec3 sprite(int i, vec2 u)
{
    if (u.x < .008 || u.x > .992 || u.y < .008 || u.y > .992) return vec3(0);
    vec2 at = vec2(10., 210.) + (vec2(float(i % 3), float(i / 3)) + u) * 384.;
    return textureLod(bloomMap, vec2(at.x, 2048. - at.y) / 2048., clamp(log2(384. * uSize.z / max(ONE(i).x * STANDS(i).z, 1.)), 0., 2.5)).rgb;
}
void spirits(vec2 q, float z, inout vec3 c, vec3 lit)
{
    for (int i = 0; i < 6; i++)
    {
        float h = ONE(i).x * STANDS(i).z;
        if (ONE(i).y < .01 || h < 8. || STANDS(i).w > z) continue;
        vec2 p = q - STANDS(i).xy;
        if (abs(p.x) > h * .62 || p.y > h * .06 || p.y < -h * 1.08) continue;
        vec3 s = sprite(i, cell(i, p));
        float l = lm(s), here = smoothstep(0., .25, ONE(i).y * 1.25 - n1(p * .09 + float(i) * 9.) * .25);
        vec3 g = pow(s, vec3(1.35)) * lit * 1.12 + vec3(.95, .62, .25) * l * l * TWO(i).x * .35;
        c = mix(c, c * .25, smoothstep(.03, .34, l) * here) + g * here;
    }
}

// ---- the light you pulled out of the sky
vec3 day(vec3 c, vec2 q, float z, float you)
{
    c *= mix(.55, 1.45, expo);
    c = mix(c, c * vec3(1.22, .96, .84), max(0., tod - .35) * 1.3);
    c = mix(c, c * vec3(.52, .72, 1.10), max(0., .35 - tod) * 2.4);
    float fog = (1. - exp(-z / (5. * K))) * (.45 + .8 * n1(q * vec2(.004, .011) + vec2(T * .05, 0.))) * (1. - .8 * you);
    c = mix(c, vec3(.40, .55, .70) * mix(.6, 1.3, expo) * mix(vec3(.6, .8, 1.15), vec3(1.15, .97, .85), tod), clamp(fog * haze * 1.5, 0., .85));
    float d = length(q - lamp);
    return c + vec3(.36, .95, .84) * hub * .20 * exp(-d * d / 14000.) * (.35 + c);
}
// Everywhere you stood a moment ago, still standing there.
void echoes(vec2 q, float you, inout vec3 c)
{
    for (int j = 0; j < 6; j++)
    {
        float k = float(j / 2 + 1), s = j % 2 == 0 ? -1. : 1., z = 1. - .045 * k, w = uYou.z / 330.;
        vec2 e = vec2(uYou.x + s * (26. + 58. * k) * many * w, uYou.y - 7. * k * w), a = (q - e) / z + uYou.xy;
        if (a.x < uView.x + 2. || a.x > uView.x + uView.z - 2. || abs(a.x - uYou.x) > uYou.z * .55 || a.y > uYou.y + uYou.z * .2) continue;
        float m = smoothstep(.25, .75, soft(a, 0.).g);
        if (m < .01) continue;
        vec3 man = now(a), tone = mix(vec3(.55, 1., .92), vec3(1., .62, .58), k * .5 - .5);
        float b = (.80 - .19 * k) * min(1., many) * (.88 + .12 * sin(T * 1.7 + k * 2.)) * (1. - you);
        c = c * (1. - m * b * .75) + (man * .45 + lm(man) * tone * .62 + tone * .10) * m * b;
    }
}

// ---- one lamp in the dark
vec3 night(vec2 q, vec3 base, vec3 pos, float z, float you)
{
    // A picture that is dark already still has its colours by lamplight.
    float about = lm(blurred(q, 6.));
    vec3 skin = base * clamp(mix(1., .40 / max(about, .06), .55), .8, 3.2);
    vec3 o = base * vec3(.075, .115, .175) + vec3(.0, .007, .02), up = cross(dFdx(pos), dFdy(pos));
    float d = length(q - lamp), away = d / max(R, 1.);
    if (R > 4. && away < 2.6)
    {
        float behind = soft(lamp, 5.).r, zl = max(viewz(clamp(max(behind, soft(lamp, 3.).r) , .06, .92)) * (.80 - hold), .55), f = lens();
        float iq = 1. / min(z, 9000.), il = 1. / zl, r0 = R / f * zl * 1.05;
        vec3 L = place(lamp, il), V = L - pos, N = up / max(length(up), 1e-9);
        if (dot(N, uEye.xyz - pos) < 0.) N = -N;
        float r = length(V), lit = max(dot(N, V / max(r, .01)), 0.) * .80 + .20;
        float at = 1. / (1. + 1.5 * (r / r0) * (r / r0)) * (1. - smoothstep(1.5, 2.55, away)), sh = 1., bl = 0., j = h1(q + fract(T) * 7.) - .5;
        // On its way to the lamp the light may meet something that stands there.
        for (int i = 0; i < 12; i++)
        {
            float u = (float(i) + .9 + j) / 12.6, zr = 1. / mix(iq, il, u), dz = zr - viewz(soft(mix(q, lamp, u), 0.).r);
            sh *= 1. - .55 * smoothstep(.05 + .012 * zr, .12 + .03 * zr, dz) * (1. - smoothstep(.30 * K, .55 * K, dz)) * (1. - step(.93, u));
        }
        for (int i = 0; i < 7; i++) bl += step(viewz(soft(mix(q, lamp, (float(i) + .6 + j) / 7.6), 1.).r), zl * .94);
        bl = 1. - bl / 7.;
        // And some shadows belong to nobody.
        for (int i = 0; i < 6; i++)
        {
            float zg = STANDS(i).w, h = ONE(i).x * STANDS(i).z;
            if (zg < .2 || h < 8. || TWO(i).z < .01) continue;
            float u = (1. / zg - iq) / (il - iq + 1e-6);
            if (u < .03 || u > .96) continue;
            vec2 a = mix(q, lamp, u) - STANDS(i).xy;
            if (abs(a.x) > h * .6 || a.y > 0. || a.y < -h) continue;
            float s = lm(sprite(i, cell(i, a))) * .4 + .3 * lm(sprite(i, cell(i, a + vec2(3., 2.)))) + .3 * lm(sprite(i, cell(i, a - vec2(3., -2.))));
            sh *= 1. - .80 * smoothstep(.05, .40, s) * TWO(i).z;
        }
        vec3 li = mix(vec3(.62, 1.02, .90), vec3(1.05, 1.02, .88), smoothstep(.9, .1, away)) * at * lit * sh * 3.6 * amount, lb = (skin + .012) * li * 1.35;
        if (z > 9000.) lb *= .15;
        o += lb / (1. + lb * .78);
        vec2 e = vec2(lm(now(q + vec2(1.8, 0.)) - base), lm(now(q + vec2(0., 1.8)) - base));
        o += vec3(.35, 1., .86) * length(e) * at * 1.2 * (1. - you) * amount;
        float fog = .16 + .10 * n1(q * .012 + vec2(T * .12, -T * .07)) + .22 * haze;
        o += vec3(.34, .86, .76) * fog * exp(-away * away * 2.2) * bl * bl * 1.05 * amount;
        o += vec3(.55, 1., .88) * exp(-d * d / 3600.) * .55 * amount;
    }
    spirits(q, z, o, vec3(1.));
    // Two small eyes, before anybody has found them.
    for (int i = 0; i < 6; i++)
    {
        float h = ONE(i).x * STANDS(i).z;
        vec2 p = q - vec2(STANDS(i).x, STANDS(i).y - h * .74);
        float l = dot(p, p), w = clamp(h / 34., 3., 7.);
        if (l > 4000. || TWO(i).y < .01 || STANDS(i).w > z) continue;
        o += vec3(.6, 1., .9) * TWO(i).y * (1. - ONE(i).y) * (exp(-dot(p - vec2(w, 0.), p - vec2(w, 0.)) / 5.) + exp(-dot(p + vec2(w, 0.), p + vec2(w, 0.)) / 5.) + .10 * exp(-l / 500.));
    }
    return o;
}
// The same place, as they see it.
vec3 other(vec2 q, float z, float you)
{
    vec2 w = q + vec2(sin(q.y * .03 + T * 1.3), cos(q.x * .027 + T * 1.1)) * 2.;
    vec3 a = now(w), b = blurred(w, 6.);
    float bright = .30 / max(lm(b), .10), L = lm(a) * mix(1., bright, .6), e = length(vec2(lm(now(w + vec2(1.7, 0.))) - lm(a), lm(now(w + vec2(0., 1.7))) - lm(a))) * mix(1., bright, .7);
    float mist = (1. - exp(-z / (4. * K))) * (.35 + .9 * n1(q * vec2(.004, .011) + vec2(T * .05, 0.)));
    vec3 s = mix(vec3(.006, .035, .075), vec3(.30, .86, .84), pow(max(L, 0.), 1.05) * .82) + vec3(.72, 1., .94) * min(e * 2.6, .8) + vec3(1., .42, .40) * smoothstep(.10, .34, a.r - a.g) * (.25 + L) + vec3(.20, .62, .66) * mist * .5;
    s += you * vec3(.10, .22, .20);
    s = s * 1.05 / (1. + s * .42);
    spirits(q, 9999., s, vec3(1.05));
    return s;
}

// ---- the world as a stage set: the same picture, cut along its own distances
float cut(int k, vec2 a, float s)
{
    vec2 o = vec2(3.1, 1.3);
    float c = .25 * (soft(a + o, 2.1)[k] + soft(a - o, 2.1)[k] + soft(a + vec2(-o.y, o.x), 2.1)[k] + soft(a + vec2(o.y, -o.x), 2.1)[k]);
    // Leaves and twigs are no boards: what is alone goes, and small holes close.
    vec2 w = vec2(12., 7.);
    float about = .25 * (soft(a + w, 3.8)[k] + soft(a - w, 3.8)[k] + soft(a + vec2(-w.y, w.x), 3.8)[k] + soft(a + vec2(w.y, -w.x), 3.8)[k]);
    float d = (mix(c, about, .74) - .5) * 46., e = min(min(a.x, uSize.x - a.x), min(a.y, uSize.y - a.y));
    if (k < 2) e = min(e, (a.x - uSize.x * .5) * s);
    return min(d, e);
}
// Where on the picture a spot of a hanging board comes from.
vec2 board(int k, vec2 q, float s)
{
    float d = k == 0 ? .9 : k == 1 ? .5 : .22, z = 1. + (k == 0 ? .075 : k == 1 ? .035 : 0.) * spread;
    q -= look * d * 26. * spread;
    q.x += (k == 0 ? shake.x : k == 1 ? shake.y : shake.z) * (uSize.y - q.y) * .035 * s;
    if (k == 0) q.x -= s * off.x * uSize.x * .58;
    else if (k == 1) q.x -= s * off.y * uSize.x * .56;
    else q.y += off.z * (uSize.y + 62.);
    vec2 m = uSize.xy * vec2(.5, .67);
    return (q - m) / z + m;
}
vec3 lights(vec2 q, float n)
{
    float f = exp(-max(0., uSize.y - q.y) / 300.) * foot, d = dot(q - lamp, q - lamp);
    vec3 l = vec3(.13, .17, .29) * (1. + .8 * foot) + vec3(.62, 1.10, .98) * ghostlamp * (1.25 * exp(-d / 90000.) + .35 * exp(-d / 400000.)) + vec3(1.30, .98, .66) * f * .95 + vec3(.25, .75, .68) * foot * .16;
    const vec3 SC[3] = vec3[3](vec3(1.15, 1.02, .82), vec3(.70, 1.05, .98), vec3(1.1, .70, .66));
    for (int i = 0; i < 3; i++)
    {
        vec2 e = (q - SPOT(i).xy) / vec2(150., mix(230., 64., step(.5, n)));
        e.y *= e.y < 0. ? .55 : 1.;
        l += SC[i] * SPOT(i).w * exp(-dot(e, e) * 1.15) * .92;
    }
    return l * (tod < .35 ? mix(vec3(.46, .62, 1.0), vec3(.98, .98, 1.02), tod / .35) : mix(vec3(.98, .98, 1.02), vec3(1.38, .92, .66), (tod - .35) / .65)) * mix(.7, 1.3, expo);
}
vec3 finish(vec3 c, vec2 q, float n, vec3 li)
{
    c *= li;
    float fog = clamp(haze * .85 * (1. - n * .8) * (.35 + .9 * n1(q * vec2(.005, .012) + vec2(T * .06, 0.))) * smoothstep(150., 640., q.y + 60. * n), 0., .8);
    return mix(c, vec3(.52, .64, .80) * (.35 + .65 * foot) * mix(vec3(.6, .8, 1.2), vec3(1.2, .95, .8), tod), fog);
}
vec3 stage(vec2 q, vec3 pic, float you)
{
    vec3 c = vec3(0), li = vec3(1);
    float rem = 1., shd = 1., s = q.x < uSize.x * .5 ? -1. : 1.;
    bool open = true;
    for (int k = 0; k < 3; k++)
    {
        float n = k == 0 ? .72 : k == 1 ? .47 : .22;
        vec2 a = board(k, q, s);
        float d = cut(k, a, s), al = smoothstep(-6.4, -5.2, d);
        if (al > .002 && rem > .004)
        {
            vec3 w = vec3(1., .93, .77);
            if (d > -1.)
            {
                w = now(a);
                // What was hidden behind a nearer board is painted in roughly.
                vec4 m = soft(a, 1.);
                float hid = m.a + (k > 0 ? m[k - 1] : 0.) + (k > 1 ? m.r : 0.);
                w = mix(w, blurred(a, 5.) * .8, smoothstep(.12, .4, hid));
                w = mix(w, floor(w * 9. + .5) / 9., .34) * 1.12;
                w *= .93 + .12 * n1(a * vec2(.9, .05));
                w *= .72 + .28 * smoothstep(0., 8., d);
            }
            float bev = clamp((cut(k, a - vec2(1.7), s) - d) * .5, -1., 1.);
            vec3 rim = mix(vec3(1., .93, .77), vec3(.62, .42, .22), smoothstep(-.1, .75, bev)) * (.94 + .06 * n1(a * 1.3));
            w = mix(rim, w, smoothstep(-.7, .5, d));
            vec3 l = lights(q, n);
            c += rem * al * finish(w * mix(1., shd, .9), q, n, l);
            li = l;
            if (al > .5) open = false;
            rem *= 1. - al;
        }
        if (rem > .004) shd *= 1. - .62 * smoothstep(-15., 7., cut(k, board(k, q + vec2(s * -.85, -.55) * (k == 0 ? 19. : k == 1 ? 13. : 8.) * (.4 + .7 * spread), s), s));
    }
    if (rem > .004)
    {
        vec3 w, ray = place(q, uBack[3][3]) - uEye.xyz; // through this spot
        float n = .03, t = (ground - uEye.z) / (abs(ray.z) < 1e-6 ? -1e-6 : ray.z), wide = 0.;
        vec3 P = uEye.xyz + ray * t;
        vec2 out_ = P.xy - uEye.xy;
        bool floor_ = t > 0. && length(out_) < 7.5 * K;
        if (floor_)
        {
            vec2 g = vec2(dot(P.xy, turned), dot(P.xy, vec2(-turned.y, turned.x)));
            float pl = g.x / .24, i = floor(pl), f = fract(pl), b = floor(g.y / 2.6 + h1(vec2(i, 3.)) * 7.), rough = fwidth(pl);
            n = clamp(K / (K + length(out_)), 0., .99);
            w = mix(vec3(.36, .20, .115), vec3(.54, .33, .19), h1(vec2(i, b)));
            w *= .80 + .35 * n1(vec2(g.x * 38., g.y * 2.1 + i * 5.));
            w *= 1. - .75 * smoothstep(.03 + rough, 0., min(f, 1. - f)) * smoothstep(.9, .25, rough);
            w = mix(w, now(q) * vec3(1.2, .95, .75), .16 * soft(q, 1.).a) * 1.25 * (.55 + .45 * smoothstep(7.5 * K, 5. * K, length(out_)));
            if (uFeet.w > 0.) { vec2 e = (P.xy - uFeet.xy) / (.36 * uFeet.w); w *= 1. - .55 * exp(-dot(e, e) * 1.2); }
        }
        else
        {
            vec2 a = q - look * 4. * spread;
            a.y += off.w * (uSize.y + 62.);
            a.x += shake.w * q.y * .012;
            if (a.y < uSize.y - 2.)
            {
                // The sky is a painted cloth.
                vec4 m = soft(a, 1.);
                float hid = clamp(m.r + m.g + m.b + m.a, 0., 1.);
                w = mix(now(a), blurred(a + vec2(0., -120. * hid), 5.), smoothstep(.05, .3, hid));
                w = mix(w, floor(w * 8. + .5) / 8., .35) * 1.25 * (.93 + .07 * sin(a.x * .021 + sin(a.y * .004) * 1.5));
            }
            else
            {
                vec2 b = vec2(q.x / 44. + .5 * mod(floor(q.y / 17.), 2.), q.y / 17.), f = fract(b);
                w = vec3(.20, .135, .125) * (.70 + .6 * h1(floor(b))) * (.55 + .45 * smoothstep(0., 420., q.y)) * (.45 + .55 * smoothstep(0., .10, min(f.x * 2., f.y)));
                n = .02;
            }
        }
        li = lights(q, n);
        c += rem * finish(w * shd, q, n, li);
    }
    for (int i = 0; i < 6; i++)
    {
        float h = ONE(i).x * STANDS(i).z;
        if (ONE(i).y < .02 || q.y < STANDS(i).y - 12. || h < 8.) continue;
        vec2 e = (q - STANDS(i).xy - vec2(0., 3.)) / vec2(h * .34, h * .05);
        c *= 1. - .45 * exp(-dot(e, e) * 1.4) * ONE(i).y;
    }
    vec3 gl = min(li * .30 + .62, vec3(1.08));
    spirits(q, open ? 9999. : 3.4 * K, c, gl);
    if (you > .004)
    {
        float edge = 1. - soft(q + vec2(q.x < uYou.x ? -3. : 3., -4.), 0.).a;
        vec3 me = pic * (lights(q, .9) * .9 + .10) + pic * vec3(1., .82, .55) * edge * .9 * foot;
        me = finish(me, q, .47, vec3(1.));
        spirits(q, uYou.w > .5 ? K : 9999., me, gl);
        c = mix(c, me, you);
    }
    // Three beams, with dust in them.
    const vec3 BC[3] = vec3[3](vec3(1.15, 1.02, .82), vec3(.70, 1.05, .98), vec3(1.1, .70, .66));
    for (int i = 0; i < 3; i++)
    {
        if (SPOT(i).w < .01) continue;
        vec2 A = vec2(uSize.x * .5 + (float(i) - 1.) * 440., 22.), D = SPOT(i).xy - A;
        float L = length(D);
        D /= max(L, 1.);
        vec2 r = q - A;
        float al = dot(r, D);
        if (al < 2. || al > L) continue;
        float e = (r.x * D.y - r.y * D.x) / mix(12., 122., al / L);
        c += BC[i] * vec3(.86, 1., 1.) * SPOT(i).w * .42 * exp(-e * e * 2.6) * (1. - smoothstep(.12, .92, al / L)) * (.72 + .56 * n1(q * .014 + vec2(T * .16, -T * .10)));
    }
    c += vec3(1., .80, .50) * .045 * foot * exp(-max(0., uSize.y - q.y) / 160.);
    return c * 1.22 / (1. + c * .30);
}

void main()
{
    vec2 q = vary_plan, v = (q - uView.xy) / S, uv = uvOf(q);
    float depth = texture(depthMap, uv).r;
    vec3 pos, base = now(q), what = there(uv, depth, pos), c;
    float you = what.y, z = depth >= 1. ? 9999. : viewed(uv, depth);
    if (wave > 3.)
    {
        float ed = length(q - middle) + (n1(q * .012 + vec2(T * .3, 0.)) - .5) * 34., st = 1. - smoothstep(wave - 9., wave + 9., ed);
        vec3 real = st < .996 ? day(base, q, z, you) : vec3(0), set = st > .004 ? stage(q, base, you) : vec3(0);
        c = mix(real, set, st);
        float e = (ed - wave) / 8.;
        if (wave < 2150.) c += vec3(1., .80, .42) * exp(-e * e) * .95 + vec3(.45, 1., .88) * exp(-abs(e) * .16) * .20;
    }
    else
    {
        c = base;
        if (many > .01) echoes(q, you, c);
        vec3 was = c;
        c = day(c, q, z, you);
        if (dark > .003)
        {
            vec3 o = night(q, was, pos, z, you);
            if (sight > .003)
            {
                float in_ = 1. - smoothstep(sight * 2100. - 160., sight * 2100., length(q - lamp) + (n1(q * .02 + T * .3) - .5) * 60.);
                if (in_ > .003) o = mix(o, other(q, z, you), in_);
            }
            c = mix(c, o, dark);
        }
    }
    float corner = length((v - .5) * vec2(1.05, 1.)), deep = max(dark, smoothstep(3., 700., wave));
    c *= 1. - corner * corner * .44 * deep;
    c = mix(c, vec3(1., .99, .95), clamp(flash * (.35 + 1.2 * exp(-length(q - burst) / 420.)), 0., 1.));
    c += (h1(q + fract(T)) - .5) * .014 * deep;
    frag_color = vec4(c, 1.);
}
#endif
#endif
#endif
