/**
 * @file class1/interface/aelochroma.glsl
 * Chroma: drops of dark liquid glass that hang together, a pool below them, and
 * the colours that were taken out of the world or poured into it.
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

uniform sampler2D emissiveRect; // the picture out of focus
uniform sampler2D bloomMap;     // the liquid: one square of the sheet of paintings
#define poolY uV[0].x
#define light uV[0].y
#define wash uV[0].z
#define kinds uV[0].w
#define washAt uV[1].xy
#define changes uV[1].z
#define flowing uV[1].w
#define pig uV[2].rgb
#define B(i) uV[5 + (i)]    // drops: where, how large, how full
#define K(i) uV[21 + (i)]   // what is in them, and how it leans
#define N(i) (((i) & 1) == 0 ? uV[37 + ((i) >> 1)].xy : uV[37 + ((i) >> 1)].zw) // necks: how thick, how far they are filled
#define bead(i) uV[41 + (i)]
#define beadc(i) uV[46 + (i)]
#define pane(i) uV[51 + (i)] // windows: the middle, half as wide and tall
#define panek(i) uV[53 + (i)] // corners, how much of it is there, how it trembles
#define pill(i) uV[55 + (i)]
#define pillk(i) uV[60 + (i)]
#define sh(i) uV[65 + (i)]  // a change: which hue, how wide, how far it has run, how far the new colour has
#define so(i) uV[70 + (i)]  // from where, and whether there is a new colour
#define sc(i) uV[75 + (i)]
#define st(i) uV[80 + (i)]  // the ribbon between the world and the glass
#define WAVES 95

float level(int i) { i = clamp(i, 0, 95); return uV[WAVES + (i >> 2)][i & 3]; }
float wave(float x)
{
    float f = clamp(x / uSize.x, 0., 1.) * 95.;
    int i = int(f);
    f -= float(i);
    float a = level(i - 1), b = level(i), c = level(i + 1), d = level(i + 2);
    return b + .5 * f * (c - a + f * (2. * a - 5. * b + 4. * c - d + f * (3. * (b - c) + d - a)));
}
// The liquid repeats, mirrored, and never shows where.
float po(vec2 u, float l)
{
    vec2 m = abs(mod(u, 2.) - 1.);
    return textureLod(bloomMap, vec2(10.5 + 767. * m.x, 2048. - 10.5 - 767. * m.y) / 2048., l).r;
}
float hue(vec3 c)
{
    float a = max(c.r, max(c.g, c.b)), d = a - min(c.r, min(c.g, c.b));
    if (d < 1e-4) return 0.;
    float h = a == c.r ? mod((c.g - c.b) / d + 6., 6.) : a == c.g ? (c.b - c.r) / d + 2. : (c.r - c.g) / d + 4.;
    return h / 6.;
}
// What was taken out is grey, and what was poured in instead keeps the light and the folds of what it lies on.
vec3 dye(vec3 c, vec2 q)
{
    if (changes < .5 && wash > 3000.) return c;
    float a = max(c.r, max(c.g, c.b)), s = (a - min(c.r, min(c.g, c.b))) / max(a, 1e-3), h = hue(c), L = mix(dot(c, vec3(.299, .587, .114)), a, .42 * s);
    float z = (po(q * .0011, 3.) - .5) * 230. + (po(q * .0042, 2.) - .5) * 60., k = smoothstep(.20, .36, s) * smoothstep(.015, .06, a);
    vec3 r = c;
    for (int i = 0; i < int(changes); ++i)
    {
        float dh = abs(fract(h - sh(i).x + .5) - .5), m = (1. - smoothstep(sh(i).y - .012, sh(i).y + .03, dh)) * k * step(.001, sh(i).z);
        if (m < .002) continue;
        float e = length(q - so(i).xy) + z, f = 1. - smoothstep(sh(i).z - 30., sh(i).z, e), g = (e - sh(i).z + 14.) / 11.;
        r = mix(r, vec3(L) * vec3(1., 1.01, 1.04) * 1.12, m * f) + m * exp(-g * g) * (.10 + .5 * L);
        float f2 = (1. - smoothstep(sh(i).w - 30., sh(i).w, e)) * so(i).w, g2 = (e - sh(i).w + 14.) / 11.;
        vec3 d = sc(i).rgb;
        float dl = mix(dot(d, vec3(.299, .587, .114)), max(d.r, max(d.g, d.b)), .38);
        vec3 t2 = mix(d * (L / max(dl, .02)), mix(d, vec3(1), clamp((L - dl) / max(1. - dl, .02), 0., 1.)), step(dl, L));
        r = mix(r, t2, m * f2) + m * so(i).w * exp(-g2 * g2) * (.12 + .5 * L);
    }
    if (wash > 3000.) return r;
    // The first drop: the world has no colour until the ring has gone over it.
    float e = length(q - washAt) + z * 1.2, f = smoothstep(wash - 60., wash, e), g = (e - wash + 30.) / 24.;
    return mix(r, vec3(L) * vec3(.92, .95, 1.02), f) + exp(-g * g) * (.05 + .35 * L);
}
// The room that shines in the glass: a window behind you, a strip of light, the floor.
float bx(float u, float v, float cu, float cv, float w, float h, float s)
{
    float a = abs(mod(u - cu + 3.14159, 6.28318) - 3.14159);
    return (1. - smoothstep(w - s, w + s, a)) * (1. - smoothstep(h - s, h + s, abs(v - cv)));
}
vec3 tone(vec3 c) { c = max(c, 0.); c = c * (1. + c / 7.5) / (1. + c); return pow(clamp(c, 0., 1.), vec3(.4545)); }
float rb(vec2 p, vec2 h, float r, out vec2 g)
{
    vec2 a = abs(p) - h + r, s = vec2(p.x < 0. ? -1. : 1., p.y < 0. ? -1. : 1.);
    float k = max(a.x, a.y);
    if (k < 0.) { g = a.x > a.y ? vec2(s.x, 0) : vec2(0, s.y); return k - r; }
    vec2 m = max(a, 0.);
    float l = length(m);
    g = m / max(l, 1e-4) * s;
    return l - r;
}

// Everything that melts together is weighed here: how deep, the way out, how round, what colour, and whether it stands this high.
#define KK 7.5
float Z = 0., le = 0., ra = 0.;
vec2 G = vec2(0);
vec3 co = vec3(0);
void add(float d, vec2 g, float r, vec3 c, float s)
{
    float w = exp(-d / KK);
    Z += w; G += g * w; ra += r * w; co += c * w; le += s * w;
}
void drop(int i, vec2 q)
{
    float r = B(i).z;
    if (r < .5) return;
    vec2 a = q - B(i).xy;
    float l = length(a);
    if (l > r + 60.) return;
    float y0 = r - 2. * r * B(i).w + K(i).w * a.x / r * 9. + sin(a.x * .16 + T * 3. + float(i)) * 1.1;
    add(l - r, a / max(l, .01), r, K(i).rgb, clamp((a.y - y0) / 5., -1., 1.));
}
bool within(vec2 q, vec4 b) { return all(greaterThan(q, b.xy)) && all(lessThan(q, b.zw)); }

void main()
{
    vec2 q = vary_plan;
    float shade = 1., D = 1e3, R = 20., L = -1., smoke = .5, ringA = 0.;
    vec2 N_ = vec2(0, -1);
    vec3 C = pig;

    // The tools round the middle, and the necks between them.
    if (within(q, uV[3]))
    {
        for (int i = 0; i < 7; ++i) drop(i, q);
        for (int i = 1; i < 7; ++i)
        {
            float r = N(i).x;
            if (r < .4) continue;
            vec2 a = B(0).xy, ab = B(i).xy - a;
            float u = clamp(dot(q - a, ab) / max(dot(ab, ab), 1.), 0., 1.);
            vec2 z = q - a - ab * u;
            float l = length(z);
            if (l > 70.) continue;
            float k = 2. * u - 1., rr = r * (.72 + .75 * k * k);
            add(l - rr, z / max(l, .01), max(rr, 4.), K(0).rgb, clamp((N(i).y * 1.15 - u) * 9., -1., 1.));
        }
    }
    // The drop in your hand, and whatever flies.
    if (within(q, uV[4])) for (int i = 7; i < 16; ++i) drop(i, q);
    if (flowing > .5) for (int i = 0; i < 14; ++i)
    {
        if (st(i).z < .3 && st(i + 1).z < .3) continue;
        vec2 a = st(i).xy, ab = st(i + 1).xy - a;
        float u = clamp(dot(q - a, ab) / max(dot(ab, ab), 1.), 0., 1.);
        vec2 z = q - a - ab * u;
        float l = length(z), rr = mix(st(i).z, st(i + 1).z, u);
        if (rr < .3 || l > rr + 60.) continue;
        add(l - rr, z / max(l, .01), max(rr, 3.), K(14).rgb, 1.);
    }
    // The pool.
    if (q.y > poolY - 110.)
    {
        float wy = wave(q.x), wx = wave(q.x + 9.6), top = poolY + wy + sin(q.x * .011 + T * .8) * 1.8 + sin(q.x * .027 - T * 1.1), pd = top - q.y;
        if (pd < 70.)
        {
            vec2 g = normalize(vec2(-(wx - wy) * .10 - cos(q.x * .011 + T * .8) * .03, -1.));
            vec3 colour = vec3(.3);
            if (kinds > 0.)
            {
                vec2 m = vec2(q.x * .0011, q.y * .004);
                float w = po(m + vec2(T * .004, 0), 2.), w2 = po(m * 2.3 - vec2(T * .006, .3), 1.);
                float k = clamp(q.x / uSize.x * 1.02 - .01 + (w - .5) * .42 + (w2 - .5) * .16, 0., .999) * kinds;
                int a = int(floor(k)), b = min(a + 1, int(kinds) - 1);
                colour = mix(beadc(a).rgb, beadc(b).rgb, smoothstep(.72, 1., fract(k)));
            }
            add(pd, g, 22., colour, kinds > 0. ? 1. : -1.);
        }
    }
    if (Z > 0.)
    {
        float gn = length(G);
        D = -KK * log(Z); N_ = G / max(gn, 1e-4) * min(1., gn / Z); R = ra / Z; C = co / Z; L = le / Z;
        if (D > 0.) shade *= 1. - .34 * exp(-D / 13.);
    }
    if (kinds > 0. && q.y > poolY - 110.) for (int i = 0; i < 5; ++i)
    {
        float r = bead(i).z;
        if (r < .5) continue;
        vec2 a = q - bead(i).xy;
        float l = length(a), d = l - r;
        if (d > 40.) continue;
        ringA = max(ringA, (1. - smoothstep(.6, 1.6, abs(d - 3.4))) * bead(i).w);
        if (d < .9) { D = d; N_ = a / max(l, .01); R = r; L = 1.; C = beadc(i).rgb; smoke = .6; }
    }
    for (int i = 0; i < 5; ++i)
    {
        if (pill(i).z < 1. || abs(q.y - pill(i).y) > pill(i).w + 30.) continue;
        vec2 g, a = q - pill(i).xy;
        float d = rb(a, pill(i).zw, pill(i).w, g);
        if (d > 30.) continue;
        if (d > 0.) shade *= 1. - .28 * exp(-d / 9.);
        if (d >= .9) continue;
        D = d; N_ = g; R = pill(i).w; C = pig; smoke = .40;
        L = clamp((a.y - (R - 2. * R * pillk(i).x) - sin(a.x * .05 + T * 2. + float(i)) * 1.6 - pillk(i).y * a.x * .02) / 4., -1., 1.);
    }
    // A window is a drop that has spread out.
    float wd = 1e3, wk = 0., wrd = 20.;
    vec2 wg = vec2(0), wa = vec2(0), wh = vec2(1);
    for (int i = 0; i < 2; ++i)
    {
        if (panek(i).y < .01) continue;
        vec2 g, a = q - pane(i).xy;
        a += vec2(sin(a.y * .045 + T * 7.), cos(a.x * .04 + T * 6.)) * panek(i).z;
        float d = rb(a, pane(i).zw, panek(i).x, g);
        if (d > 46.) continue;
        if (d > 0.) shade *= 1. - .42 * exp(-d / 15.) * panek(i).y;
        if (d < .9) { wd = d; wg = g; wa = a; wh = pane(i).zw; wk = panek(i).y; wrd = panek(i).x; }
    }

    bool W = wd < .9, H = !W && D < .9;
    float dd = min(D, 0.), e = clamp(1. + dd / R, 0., 1.);
    vec2 qi = q;
    vec3 c;
    if (H && D < -.7) qi = q - N_ * e * e * e * R * .85;
    if (W && wd < -.7)
    {
        c = vec3(0);
        vec2 u = q + wg * 8. * smoothstep(-26., 0., wd);
        for (int k = 0; k < 4; ++k) c += textureLod(emissiveRect, uvOf(u + vec2(k < 2 ? -16. : 16., (k & 1) == 0 ? -15. : 15.)), 3.6).rgb * .25;
    }
    else c = now(qi);
    c = dye(c, q);
    if (!W && !H) c *= shade;
    else
    {
        float dc1 = length(wa + wh - wrd * .5), dc2 = length(wa - wh + wrd * .5), big = min(wh.x, 90.);
        float th = 1.6 + wk * (15. * exp(-dc1 * dc1 / (big * big * .42)) + 15. * exp(-dc2 * dc2 / (big * big * .42))) + 3. * (1. - wk) + sin((wa.x - wa.y) * .03 + T * 1.3) * 1.2 * exp(-min(dc1, dc2) / 90.);
        float rim = (wd + th * .5) / (th * .5);
        vec3 n;
        if (W)
        {
            n = vec3(wg * rim, sqrt(max(0., 1. - rim * rim)));
            n = normalize(n + vec3(.25 * sin(wa.y * .03 + T * .7), .25 * cos(wa.x * .03 - T * .5), 0.) * smoothstep(3., 14., th));
        }
        else n = vec3(N_ * e, sqrt(max(0., 1. - e * e)));
        vec3 d3 = vec3(2. * n.z * n.x, -2. * n.z * n.y, 2. * n.z * n.z - 1.);
        float lv = asin(clamp(d3.y, -1., 1.)), lu = atan(d3.x, d3.z);
        float l1 = bx(lu, lv, -1.02, .62, .46, .40, .05), l2 = bx(lu, lv, 1.62, .10, .10, .95, .05), l3 = bx(lu, lv, .55, -.95, .75, .11, .06);
        if (smoke < .45) { l1 *= .12; l3 *= .5; }
        if (W)
        {
            // Smoked glass with a little of your colour in two of its corners, and a rim of liquid metal.
            vec3 b = c * .24 + vec3(.012, .010, .014);
            float w = po(wa * .0016 + vec2(T * .004, -T * .002), .5), bl = exp(-dc1 / 150.) * .95 + exp(-dc2 / 170.) * .8;
            b = mix(b, pig * (.35 + .55 * w), clamp(bl * (.45 + .9 * w), 0., .86)) + pow(w, 7.) * bl * .12;
            float sky = .50 + .62 * smoothstep(.02, .95, lv) - .30 * smoothstep(1., 1.5, lv), fl = .62 - .46 * (1. - smoothstep(-.55, -.02, lv)) + .30 * (1. - smoothstep(-1.35, -.75, lv)), m = mix(fl, sky, smoothstep(-.02, .02, lv));
            m *= 1. - .86 * smoothstep(-.30, -.02, lv) * (1. - smoothstep(.02, .10, lv));
            m *= 1. + .16 * d3.x;
            vec3 metal = tone((m * vec3(1., .995, 1.035) + l1 * 1.9 + l2 * 1.3 + l3 * .7) * .62);
            c = mix(c, mix(b, metal, smoothstep(-1., -.72, rim)), (1. - smoothstep(-.7, .8, wd)) * smoothstep(.01, .06, wk));
        }
        else
        {
            float fr = smoothstep(.018, .05, abs(lu + 1.02)) * smoothstep(.018, .05, abs(lv - .66));
            vec3 room = vec3(.03) + l1 * (.12 + .88 * fr) * vec3(1, .985, .97) * 3.3 + l2 * vec3(.93, .96, 1.) * 2.4 + l3 * vec3(1., .95, .93) * 1.25, b = c * smoke * vec3(.96, .975, 1.01);
            float w = po(q * .0024 + vec2(T * .006, sin(T * .05) * .2) + N_ * e * .03, 0.), m = smoothstep(-.30, .30, L);
            vec3 p = C * (.42 + .70 * w) + pow(w, 6.) * .10;
            p = mix(p, p * b * 2.4 + p * .35, .30) * (.72 + .5 * n.z * n.z) + C * .5 * pow(max(dot(n, normalize(vec3(.45, .75, .25))), 0.), 5.);
            vec3 O = mix(b, p, m * .95) + exp(-L * L * 22.) * .22 * vec3(1., .95, .95);
            O *= 1. - .50 * smoothstep(.70, .97, e);
            O += pow(max(dot(n, normalize(vec3(.5, .7, .35))), 0.), 9.) * .16 + tone(room * (.13 + .87 * pow(1. - n.z, 3.6)) * .62) * .86 + smoothstep(.955, 1., e) * .22;
            c = mix(c, O, 1. - smoothstep(-.7, .8, D));
        }
        c += (h1(q + fract(T)) - .5) * .008;
    }
    if (!W) c = mix(c, vec3(.97), ringA);
    frag_color = vec4(c * light, 1.);
}
#endif
#endif
#endif
