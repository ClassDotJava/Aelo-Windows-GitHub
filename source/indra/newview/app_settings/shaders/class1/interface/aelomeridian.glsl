/**
 * @file class1/interface/aelomeridian.glsl
 * Meridian: the great astrolabe round the sun, the wheel that rises behind the
 * horizon while the watch is turned, constellations and a faint aurora at
 * night, the line at noon, and the ring that opens on another place.
 *
 * Lengths are units of a plan, counted from the top left. Only the sky is
 * drawn on: whatever stands in the world stands before all of it.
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

uniform sampler2D projectionMap; // the picture from before you left
uniform sampler2D bloomMap;      // the astrolabe and the constellations, white on black
#define lit uV[2].x    // how much night there is
#define stars uV[2].y  // how much of the painted sky
#define beam uV[2].z   // noon
#define flash uV[2].w
#define port uV[3]     // the ring that opens: its middle, how wide it is, whether the old picture is kept
#define spin uV[4].x
#define middle uV[4].y
#define awake uV[4].w

float painted(vec2 at) { return textureLod(bloomMap, vec2(at.x, 2048. - at.y) / 2048., 0.).r; }
// The painting is larger than it is seen, so it is looked at in four places.
float ring(vec4 a, vec2 q, float turn)
{
    if (a.w < .004) return 0.;
    vec2 p = (q - a.xy) / a.z;
    if (dot(p, p) > .985) return 0.;
    float c = cos(turn), s = sin(turn), o = uSize.z / a.z * .27;
    vec2 u = vec2(c * p.x + s * p.y, c * p.y - s * p.x), at = vec2(520., 968.);
    return (painted(at + (u + vec2(o, o * .4)) * 511.) + painted(at + (u + vec2(-o * .4, o)) * 511.) +
        painted(at + (u - vec2(o, o * .4)) * 511.) + painted(at + (u - vec2(-o * .4, o)) * 511.)) * .25 * a.w;
}
float starsAt(vec2 q, float z)
{
    vec2 g = q / z, i = floor(g), f = fract(g) - .5;
    float h = h1(i);
    vec2 o = (vec2(h1(i + 3.7), h1(i + 9.1)) - .5) * .6;
    float d = length(f - o) * z;
    return step(.86, h) * exp(-d * d * (.5 + h1(i + 5.) * 1.2)) * (.55 + .45 * sin(T * (1. + h * 3.) + h * 40.)) * (.35 + .9 * h1(i + 1.3));
}

void main()
{
    vec2 q = vary_plan, uv = uvOf(q);
    float depth = texture(depthMap, uv).r;
    vec3 pos, what = there(uv, depth, pos), c = texture(diffuseRect, uv).rgb;
    vec3 gold = mix(vec3(1., .90, .66), vec3(.80, .92, 1.), lit), light = mix(vec3(1., .86, .58), vec3(.62, .82, 1.), lit);
    if (depth >= 1.)
    {
        vec3 dir = normalize(pos - uEye.xyz);
        if (stars > .004 && dir.z > -.04)
        {
            // It hangs in the region, not on the glass.
            float az = atan(dir.y, dir.x), up = asin(clamp(dir.z, -1., 1.)), high = smoothstep(.02, .24, up) * smoothstep(1.5, 1.2, up);
            vec2 g = vec2(az, up) * 1000.;
            c += vec3(.85, .93, 1.) * (starsAt(g, 27.) + .7 * starsAt(g * 1.17 + 91., 19.)) * stars * high;
            float x = az * 3.4;
            for (int i = 0; i < 2; i++)
            {
                float f = float(i), base = .34 - f * .09 + .09 * sin(x * (1.1 + f * .35) + T * .07 + f * 2.1) + .04 * sin(x * 2.7 - T * .11 + f), dy = up - base;
                float veil = smoothstep(-.015, .008, dy) * exp(-max(dy, 0.) / (.11 + f * .03)), fine = .55 + .9 * n1(vec2(x * 13. + f * 31., T * .5)) * n1(vec2(x * 4. - T * .12, f * 7.));
                c += mix(vec3(.16, .78, .70), vec3(.42, .34, .86), clamp(dy * 6. + f * .25, 0., 1.)) * veil * fine * .30 * stars;
            }
            if (up > .03 && up < .92)
            {
                vec2 at = vec2(fract(az / 3.14159265) * 1597., (1. - up / .92) * 439.) + 8.5;
                c += gold * painted(at) * stars * .55;
            }
        }
        float d = distance(q, uV[0].xy);
        c += light * (exp(-d * d / 26000.) * .20 + exp(-d / 60.) * .16) * awake * min(1., uV[0].w * 1.4);
        float g = ring(uV[0], q, spin) + ring(uV[1], q, -spin * .5);
        // Pale gold on a dark sky, bronze on a bright one.
        vec3 line = mix(mix(gold, vec3(1., .98, .90), .4), vec3(.66, .43, .17), smoothstep(.60, .92, lum3(c).r) * (1. - lit));
        c = mix(c, line, clamp(g, 0., 1.) * .92);
    }
    if (port.w > .5 && port.z > 1.)
    {
        // The old place outside of the ring, the new one in it.
        float e = distance(q, port.xy) - port.z, outside = smoothstep(-1.2, 1.2, e);
        vec3 old = texture(projectionMap, uv).rgb * (1. - .45 * exp(-max(e, 0.) / 40.) * (1. - smoothstep(700., 1000., port.z)));
        c = mix(c, old, outside * uMore.y);
        vec3 line = vec3(1., .86, .56);
        c = mix(c, line, clamp(ring(vec4(port.xy, port.z / .793, 1.), q, spin * 1.5 + T * .6) * outside, 0., 1.));
        c += line * exp(-abs(e) / 7.) * .9;
    }
    c += mix(vec3(1., .90, .62), vec3(.75, .90, 1.), lit) * beam * (exp(-abs(q.x - middle) / (1.5 + 50. * (1. - beam))) * .95 + .06);
    c = mix(c, vec3(1., .96, .86), clamp(flash, 0., 1.));
    c += (h1(q + fract(T)) - .5) * .008 * max(stars, awake);
    frag_color = vec4(c, 1.);
}
#endif
#endif
#endif
