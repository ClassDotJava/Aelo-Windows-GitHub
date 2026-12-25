/**
 * @file class1/interface/aelofrequency.glsl
 * Frequency: the song runs through the world as eight strings of light, a hand
 * on the record winds the picture up, and the drop runs out over all of it.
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
float fb(vec2 p) { return n1(p) * .5 + n1(p * 2.03 + 7.1) * .27 + n1(p * 4.1 + 3.7) * .15 + n1(p * 8.3) * .08; }
vec3 lum3(vec3 c) { return vec3(dot(c, vec3(.299, .587, .114))); }

uniform sampler2D projectionMap; // the picture from before the drop
#define rib uV[0].x
#define wind uV[0].y
#define beat uV[0].z
#define light uV[0].w
#define bright uV[1].x
#define ring uV[1].yzw   // how far the drop has come, how strong it is, whether the old picture is still outside of it
#define disc uV[2].xy    // the middle of the record
#define golden uV[2].z   // the sky you are going to: 0 midnight, 1 golden hour
#define force uV[2].w    // how strong all of it is
float level(int i) { return i < 4 ? uV[3][i] : uV[4][i - 4]; }
const vec3 HC[8] = vec3[8](vec3(.38, .90, 1.), vec3(.47, .77, 1.), vec3(.56, .67, 1.), vec3(.68, .57, 1.), vec3(.81, .55, .98), vec3(.94, .57, .84), vec3(1., .63, .70), vec3(1., .75, .51));

// Eight strings across the whole width. They open from the left.
vec3 strings(vec2 p)
{
    vec3 s = vec3(0);
    float x = (p.x - uView.x) / uView.z, high = uView.y + uView.w * .348;
    for (int i = 0; i < 8; i++)
    {
        float f = float(i), a = level(i);
        float w = x * (3.1 + f * .22) + T * (.24 + f * .021) + f * .55;
        float y = high + sin(w) * 74. + sin(w * 1.9 - T * .35 + f) * 26. + (f - 3.5) * 9. * sin(x * 4. + T * .2);
        y += sin(x * (30. + f * 5.) - T * (5. + f * .5)) * (7. + a * 46.) * sin(clamp(x, 0., 1.) * 3.1416) * .55;
        float open = smoothstep(0., 1., clamp((rib * 1.5 - x) * 5., 0., 1.)), d = abs(p.y - y);
        if (d > 90.) continue;
        float fan = 0.;
        for (int k = 1; k < 4; k++)
        {
            float q = float(k);
            fan += exp(-pow(abs(p.y - y - q * (8. + a * 14.) * sin(w * 1.3 + q)), 1.2) * .9) * .16;
        }
        s += HC[i] * open * (exp(-d * d * .32) * (.62 + a * .95) + exp(-d * .11) * (.055 + a * .17) + fan * (.5 + a));
    }
    return s * rib;
}

void main()
{
    vec2 p = vary_plan, middle = uView.xy + S * .5, q = (p - middle) * (1. - .012 * beat - .05 * wind) + middle;
    float r = distance(p, disc);
    vec2 dir = (p - disc) / max(r, 1.);
    // A hand on the record: its grooves run out over the whole world.
    float g = smoothstep(wind * 1900., wind * 1900. - 420., r) * wind, groove = sin(r * .115 - T * 7.);
    q += dir * groove * g * 7. + vec2(-dir.y, dir.x) * g * r * .028 * sin(T * 2.2 + r * .004);
    // The drop runs outwards.
    float front = ring.x, e = (r - front) / (90. + front * .10), shock = exp(-e * e) * ring.y, e2 = (r - front + 190.) / 70.;
    q -= dir * shock * (64. + 20. * sin(r * .06));
    q += dir * exp(-e2 * e2) * ring.y * 20.;

    vec2 at = uvOf(q);
    float depth = texture(depthMap, at).r;
    vec3 pos, what = there(at, depth, pos);
    float ground = walkable(pos, depth) * step(uMore.x + 8., q.y), you = what.y;
    // The floor trembles with the beat.
    float near_ = clamp((q.y - uMore.x) / (uView.w * .5), 0., 1.);
    vec2 u = q + vec2(sin(q.y * .9 + T * 2.) * beat * 1.6 + sin(r * .09 - T * 9.) * beat * 1.5, 0.) * ground * near_ * force;

    vec3 c;
    if (shock > .003) c = vec3(now(u + dir * shock * 7.).r, now(u).g, now(u - dir * shock * 7.).b);
    else c = now(u);
    // Outside of the drop the sky has not changed yet.
    float old = ring.z * uMore.y * smoothstep(front - 60., front + 10., r);
    if (old > .001) c = mix(c, texture(projectionMap, uvOf(u)).rgb, old);

    // What stands closer than you do hides them, and so do you.
    if (rib > .004)
    {
        float open = (1. - you) * smoothstep(uEye.w * .72, uEye.w * .92 + .1, what.x);
        vec3 lines = strings(q) * max(open, 0.) * (1. - ground);
        float edge = mix(uMore.x, uYou.w > .5 ? uYou.y : uView.y + uView.w * .9, .28);
        vec2 m = vec2(q.x, edge - (q.y - edge) * 1.18 + sin(q.y * .55 + q.x * .02 + T * 2.4) * 3.);
        lines += strings(m) * ground * (1. - you) * .42 * clamp(1. - (q.y - edge) / 340., 0., 1.);
        c += lines * mix(.72, .5, golden) * force;
        c += vec3(.42, .36, .86) * rib * .08 * exp(-abs(q.y - uMore.x) / 170.) * (1. - you) * force;
        c += you * rib * .05 * vec3(.5, .6, 1.) * force;
    }

    vec2 v = (p - uView.xy) / S;
    c = mix(c, lum3(c) * mix(vec3(.38, .46, .92), vec3(.55, .42, .95), v.x) * 1.25, wind * .86);
    c *= 1. - wind * .28;
    c += g * vec3(.36, .44, 1.) * .16 * pow(max(groove, 0.), 6.);
    c += shock * mix(vec3(.45, .72, 1.), vec3(1., .78, .52), golden) * .75 + bright * vec3(.85, .88, 1.);
    float corner = length((v - .5) * vec2(1.1, 1.));
    c *= 1. - corner * corner * wind * .9;
    c *= mix(.05, 1., light);
    c += (1. - light) * light * vec3(.03, .03, .09);
    c += (h1(p + fract(T)) - .5) * .010 * max(wind, 1. - light);
    frag_color = vec4(c, 1.);
}
#endif
#endif
#endif
