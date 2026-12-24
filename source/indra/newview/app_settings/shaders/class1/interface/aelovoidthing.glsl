/**
 * @file class1/interface/aelovoidthing.glsl
 * Void: every tool is a small solid thing worked out live, and the black hole
 * between them bends the light behind it. h: how much it is reached for, k: the
 * moment it was pressed, m: where it is looked at from.
 *
 * SPDX-License-Identifier: LGPL-2.1-only
 */

/*[EXTRA_CODE_HERE]*/

#ifdef VERTEX_SHADER
out vec2 u;
void main()
{
    vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2) * 2. - 1.;
    u = p;
    gl_Position = vec4(p, 0, 1);
}
#else
in vec2 u;
out vec4 frag_color;
uniform sampler2D diffuseRect; // the sheet with the picture of space
uniform vec4 uSpace;           // where that picture lies on it: left, bottom, width, height
uniform float T, h, k, sd, px, spin;
uniform vec2 m;
uniform int zz;
// The sheet counts from the bottom, everything here from the top.
vec4 space(vec2 p, float lod)
{
    return textureLod(diffuseRect, uSpace.xy + vec2(clamp(p.x, .01, .99), clamp(1. - p.y, .02, .98)) * uSpace.zw,
                      lod);
}
#if VOID_THING == 0
float h3(vec3 p)
{
    p = fract(p * vec3(.1031, .1030, .0973));
    p += dot(p, p.yxz + 33.33);
    return fract((p.x + p.y) * p.z);
}
float n3(vec3 p)
{
    vec3 i = floor(p), f = fract(p);
    f = f * f * (3. - 2. * f);
    return mix(
        mix(mix(h3(i), h3(i + vec3(1, 0, 0)), f.x), mix(h3(i + vec3(0, 1, 0)), h3(i + vec3(1, 1, 0)), f.x), f.y),
        mix(mix(h3(i + vec3(0, 0, 1)), h3(i + vec3(1, 0, 1)), f.x),
            mix(h3(i + vec3(0, 1, 1)), h3(i + vec3(1, 1, 1)), f.x), f.y),
        f.z);
}
void main()
{
    float ro_ = -.26 + m.x * .10;
    vec2 w = mat2(cos(ro_), -sin(ro_), sin(ro_), cos(ro_)) * u * 6.7;
    float R0 = length(w);
    float tl = .15 + .05 * sin(T * .4) - m.y * .10 + .16 * h, D = 15.;
    vec3 ro = vec3(0, sin(tl), cos(tl)) * D, f = -normalize(ro), r = normalize(cross(f, vec3(0, 1, 0))),
         up = cross(r, f);
    vec3 v = normalize(f * D + r * w.x + up * w.y), p = ro + v * 6.5;
    vec3 hh = cross(p, v);
    float h2 = dot(hh, hh);
    vec3 c = vec3(0);
    float a = 0.;
    bool cap = false;
    for (int i = 0; i < 96; i++)
    {
        float r2 = dot(p, p), R = sqrt(r2);
        if (R < 1.)
        {
            cap = true;
            break;
        }
        if (R > 9. && dot(p, v) > 0.) break;
        float dt = clamp(.15 * (R - .55), .035, .8);
        v -= 1.5 * h2 * p / (r2 * r2 * R) * dt;
        vec3 q = p + v * dt;
        if (q.y * p.y < 0.)
        {
            vec3 x = mix(p, q, p.y / (p.y - q.y));
            float rr = length(x.xz);
            if (rr > 1.9 && rr < 6.)
            {
                float an = atan(x.z, x.x) - T * (.9 + 1.6 * h + 3. * k) * 2.6 / pow(rr, 1.5);
                vec2 z = vec2(cos(an), sin(an));
                float n = .55 * n3(vec3(z * 2.2, rr * 5.5)) + .45 * n3(vec3(z * 5.5, rr * 11. + 3.));
                float dp = 1. + .52 * dot(normalize(vec3(-x.z, 0., x.x)), normalize(v));
                float e = smoothstep(1.9, 2.35, rr) * smoothstep(5.9 + .4 * h, 2.9, rr) * (.10 + 1.9 * n * n) * dp *
                          dp * dp;
                vec3 col = mix(vec3(1.55, 1.12, 1.25), vec3(.42, .20, 1.25), smoothstep(2.1, 4.4, rr));
                c += (1. - a) * col * e * (1.55 + 1.3 * h + 3. * k);
                a += (1. - a) * clamp(e * .9, 0., .8);
            }
        }
        p = q;
    }
    float edge = smoothstep(6.6, 4.6, R0);
    if (!cap)
    {
        vec3 e = space(vec2(.5, .45) + v.xy * vec2(.55, -.75) + m * .02, 1.).rgb;
        float ring = exp(-pow((R0 - 2.62) / .10, 2.));
        c += (1. - a) * (e * e * 1.5 * smoothstep(5.2, 2.8, R0) + ring * vec3(1.2, 1., 1.35) * .55);
        a = max(a, smoothstep(5.4, 2.9, R0) * .92);
    }
    else a = 1.;
    c += vec3(.20, .09, .62) * exp(-max(R0 - 2.4, 0.) * .75) * (.10 + .30 * h + .8 * k) * (cap ? 0. : 1.);
    c = c / (1. + .12 * max(c.r, max(c.g, c.b)));
    frag_color = vec4(c * edge, a * edge);
}
#else
const float PI = 3.14159265;
vec3 LP = vec3(0), Q = vec3(0);
float LI = 1., GL = 5., ST = .85, Y = 0., P = 0.;
vec3 LC = vec3(.80, .52, 1.);
mat2 R(float a)
{
    float c = cos(a), s = sin(a);
    return mat2(c, -s, s, c);
}
float h3(vec3 p)
{
    p = fract(p * vec3(.1031, .1030, .0973));
    p += dot(p, p.yxz + 33.33);
    return fract((p.x + p.y) * p.z);
}
float n3(vec3 p)
{
    vec3 i = floor(p), f = fract(p);
    f = f * f * (3. - 2. * f);
    return mix(
        mix(mix(h3(i), h3(i + vec3(1, 0, 0)), f.x), mix(h3(i + vec3(0, 1, 0)), h3(i + vec3(1, 1, 0)), f.x), f.y),
        mix(mix(h3(i + vec3(0, 0, 1)), h3(i + vec3(1, 0, 1)), f.x),
            mix(h3(i + vec3(0, 1, 1)), h3(i + vec3(1, 1, 1)), f.x), f.y),
        f.z);
}
float fb(vec3 p) { return .5 * n3(p) + .3 * n3(p * 2.1 + 7.) + .2 * n3(p * 4.3 + 3.); }
float box(vec3 p, vec3 b, float r)
{
    vec3 q = abs(p) - b + r;
    return length(max(q, 0.)) + min(max(q.x, max(q.y, q.z)), 0.) - r;
}
float cyl(vec3 p, float r, float l, float e)
{
    vec2 d = vec2(length(p.xz) - r, abs(p.y) - l) + e;
    return min(max(d.x, d.y), 0.) + length(max(d, 0.)) - e;
}
float tor(vec3 p, float a, float r) { return length(vec2(length(p.xz) - a, p.y)) - r; }
float cap(vec3 p, vec3 a, vec3 b, float r)
{
    vec3 q = p - a, e = b - a;
    return length(q - e * clamp(dot(q, e) / dot(e, e), 0., 1.)) - r;
}
float ell(vec3 p, vec3 r)
{
    float a = length(p / r), b = length(p / (r * r));
    return a * (a - 1.) / max(b, 1e-4);
}
float smin(float a, float b, float s)
{
    float q = clamp(.5 + .5 * (b - a) / s, 0., 1.);
    return mix(b, a, q) - s * q * (1. - q);
}
float gear(vec2 p, float r, float n, float a)
{
    float t = atan(p.y, p.x) + a;
    return length(p) - r - .115 * r / .5 * smoothstep(-.35, .35, cos(t * n));
}
vec2 un(vec2 a, vec2 b) { return a.x < b.x ? a : b; }
vec3 view(vec3 p)
{
    p.yz *= R(P);
    p.xz *= R(Y);
    return p;
}
vec3 back(vec3 p)
{
    p.xz *= R(-Y);
    p.yz *= R(-P);
    return p;
}
void look(float y, float p)
{
    Y = y + .16 * sin(T * .6 + sd) - m.x * .55;
    P = p + .07 * sin(T * .47 + sd * 2.) + m.y * .35;
}
#if VOID_THING == 1    // bag
float A;
void prep()
{
    look(-.52, .46);
    A = .30 + 1.12 * h + .05 * sin(T * 1.3) - .75 * k;
    LP = back(vec3(0, .10, .05));
    LI = .75 + 1.15 * h + k * 1.5;
    GL = 4.;
}
vec2 map(vec3 p)
{
    p = view(p);
    p.y += .16;
    Q = p;
    float b = max(box(p - vec3(0, -.34, 0), vec3(.84, .35, .54), .09),
                  -box(p - vec3(0, -.02, 0), vec3(.73, .36, .43), .05));
    vec2 d = vec2(b, 0);
    d = un(d, vec2(box(p - vec3(0, -.14 + .02 * sin(p.x * 8. + T * 2.7) * sin(p.z * 7. - T * 2.), 0),
                       vec3(.74, .10, .44), .02),
                   2));
    float s = abs(abs(p.x) - .46) - .095;
    d = un(d, vec2(max(max(box(p - vec3(0, -.34, 0), vec3(.875, .385, .575), .09), s),
                       -box(p - vec3(0, .02, 0), vec3(.76, .40, .46), .05)),
                   1));
    d = un(d, vec2(box(p - vec3(0, -.10, .57), vec3(.13, .15, .05), .035), 1));
    vec3 q = p - vec3(0, .03, -.54);
    q.yz *= R(A);
    float l = max(box(q - vec3(0, .13, .54), vec3(.84, .17, .54), .10),
                  -box(q - vec3(0, .0, .54), vec3(.73, .20, .43), .05));
    d = un(d, vec2(l, 0));
    d = un(d, vec2(max(max(box(q - vec3(0, .13, .54), vec3(.875, .205, .575), .11), s),
                       -box(q - vec3(0, -.02, .54), vec3(.76, .22, .46), .05)),
                   1));
    if (h > .03)
        for (int i = 0; i < 3; i++)
        {
            float a = T * 1.5 + float(i) * 2.094 + k * 3.;
            vec3 c = vec3(cos(a) * .42, -.10 + (.62 + .13 * sin(T * 2. + float(i) * 2.)) * h, sin(a) * .20);
            vec3 w = p - c;
            w.xy *= R(a * 1.3);
            w.yz *= R(a);
            float z = i == 0 ? box(w, vec3(.085), .02) : i == 1 ? tor(w, .10, .032) : ell(w, vec3(.07, .12, .07));
            d = un(d, vec2(z, i == 1 ? 1 : 9));
        }
    return d;
}
#elif VOID_THING == 2  // coat
void prep()
{
    look(.10, .10);
    Y += 6.2832 * spin;
    LP = back(vec3(0, -.10, .10));
    LI = .9 + 1.1 * h + k;
    GL = 3.4;
    ST = .55;
}
vec2 map(vec3 p)
{
    p = view(p);
    p.y -= .10;
    Q = p;
    float s = clamp((.64 - p.y) / 1.56, 0., 1.), th = atan(p.x, p.z);
    vec2 e = vec2(p.x, p.z * mix(1.75, 1.12, s));
    float r = mix(.36, .56 + .34 * h, pow(s, .85)) +
              .085 * s * (1. + .7 * h) * sin(th * 7. + T * 1.9 + s * 3.4 + spin * 20.);
    float b = length(e) - r, y = max(p.y - .66, -.93 - p.y + .08 * sin(th * 5. + T * 2.2));
    float w = max(abs(p.x) - (.035 + .24 * pow(s, .8) + .16 * h * s + .02 * sin(p.y * 9. + T * 3.)), -p.z);
    float c = max(max(abs(b) - .032, y), -w);
    c = smin(c, max(ell(p - vec3(0, .60, 0), vec3(.47, .13, .25)), -ell(p - vec3(0, .70, 0), vec3(.17, .16, .16))),
             .07);
    vec3 q = vec3(abs(p.x), p.yz);
    float sw = .05 * sin(T * 2.1 + sign(p.x));
    vec3 a1 = vec3(.42, .55, 0), b1 = a1 + vec3(.20 + .26 * h, -.44 + .42 * h + sw, .05),
         c1 = b1 + vec3(.05 + .24 * h, -.34 + .30 * h + sw, .14);
    float sl = smin(cap(q, a1, b1, .115), cap(q, b1, c1, .105 + .05 * clamp(length(q - b1) * 2., 0., 1.)), .05);
    c = smin(c, sl, .05);
    vec2 d = vec2(c, 0);
    d = un(d, vec2(max(b + r * .24, max(p.y - .52, -.86 - p.y)), 2));
    float f = length(vec2(abs(b) - .0, w)) - .026;
    d = un(d, vec2(max(max(f, y), -p.z), 1));
    float g = min(cap(q, vec3(0, .79, 0), vec3(.40, .64, 0), .030), cap(p, vec3(0, .78, 0), vec3(0, .90, 0), .026));
    vec3 t = p - vec3(.0, 1.01, 0);
    float hk = max(length(vec2(length(t.xy) - .105, t.z)) - .026, -max(t.x + .0, .02 + t.y) * -1.);
    hk = max(length(vec2(length(t.xy) - .105, t.z)) - .026, min(-t.x + .0, -t.y) * 1.);
    d = un(d, vec2(min(g, hk), 1));
    return d;
}
#elif VOID_THING == 3  // mail
float A;
void prep()
{
    look(-.34, .12);
    P += .05;
    A = .10 + 2.75 * h;
    LP = back(vec3(0, .10 + .40 * h, .05));
    LI = .45 + 1.1 * h + k * 1.4;
    GL = 4.5;
}
vec2 map(vec3 p)
{
    p = view(p);
    p.y += .13 * h + .02;
    Q = p;
    float th = .022;
    vec2 d = vec2(box(p - vec3(0, 0, -.06), vec3(.92, .60, th), .02), 0);
    float v = (p.y - .62) + .70 * (1. - abs(p.x) / .92);
    d = un(d, vec2(max(box(p - vec3(0, 0, .05), vec3(.92, .60, th), .02), v * .79), 0));
    float s = max(box(p, vec3(.93, .61, .075), .03), -box(p - vec3(0, .12, 0), vec3(.87, .62, .2), .02));
    d = un(d, vec2(s, 1));
    vec3 z = p - vec3(0, -.02 + .74 * h + .02 * sin(T * 2.) * h, -.005);
    z.xy *= R(.05 * sin(T * 1.4) * h);
    Q = z;
    vec2 pa = vec2(box(z, vec3(.80, .50, .012), .01), 4);
    d = un(d, pa);
    if (d.y != 4. || d.x < pa.x) Q = p;
    vec3 q = p - vec3(0, .60, .078);
    q.yz *= R(-A);
    vec2 nn = vec2(1. / .92, 1. / .70);
    float c = 1. / length(nn);
    nn *= c;
    float f = max(abs(q.z) - .018, max(dot(vec2(abs(q.x), -q.y), nn) - c, q.y));
    d = un(d, vec2(f - .006, 0));
    vec3 w = q - vec3(0, -.52, .035);
    float a = atan(w.y, w.x);
    float se = max(length(w.xy) - .175 - .016 * sin(a * 5. + 1.) - .01 * sin(a * 3.), abs(w.z) - .035) - .012;
    if (se < d.x)
    {
        d = vec2(se, 6);
        Q = w;
    }
    return d;
}
#elif VOID_THING == 4  // folk
float E;
float mk(vec3 p, float e, float s)
{
    float d = abs(ell(p, vec3(.47, .62, .36) * s)) - .030;
    d = max(d, -p.z - .02);
    d = smin(d, cap(p, vec3(0, .15, .33) * s, vec3(0, -.05, .42) * s, .050 * s), .10);
    vec3 q = vec3(abs(p.x) - .185 * s, p.y - .125 * s, 0);
    q.xy *= R(.28 * e);
    d = max(d, -max(length(q.xy * vec2(1., 1.75)) - .112 * s, -p.z));
    float x = p.x / s;
    float y = p.y / s + .285 - e * (x * x * 3.0 - .055);
    d = max(d, -max(max(abs(x) - .215, abs(y) - .045 * (1. - x * x * 13.)) * s, -p.z));
    return d;
}
void prep()
{
    look(.0, .04);
    E = cos(PI * smoothstep(.05, .95, h));
    LP = vec3(0, 0, -.10);
    LI = 1.0 + .9 * h + k;
    GL = 2.6;
    ST = .75;
}
vec2 map(vec3 p)
{
    p.x *= 1.;
    vec3 a = view(p) - vec3(-.40, .13, -.20), b = view(p) - vec3(.40, -.13, .18);
    a.xy *= R(-.17 + .05 * sin(T * .9));
    b.xy *= R(.17 + .05 * sin(T * .8 + 2.));
    a.xz *= R(.34 - .95 * h * (1. - h) * 2.4 + .10 * sin(T * .7));
    b.xz *= R(-.30 + .95 * h * (1. - h) * 2.4 + .10 * sin(T * .8 + 1.));
    a.y += .03 * sin(T * 1.3);
    b.y += .03 * sin(T * 1.1 + 2.);
    float da = mk(a, -E, 1.), db = mk(b, E, 1.);
    Q = da < db ? a : b + 3.;
    vec2 d = vec2(min(da, db), 3);
    float ia = ell(a + vec3(0, 0, .03), vec3(.39, .53, .14)), ib = ell(b + vec3(0, 0, .03), vec3(.39, .53, .14));
    return un(d, vec2(min(ia, ib), 2));
}
#elif VOID_THING == 5  // lens
float L;
void prep()
{
    look(-.50, .20);
    L = .26 + .40 * h + .035 * sin(T * 1.7);
    LP = back(vec3(0, -.03, .45 + L));
    LI = .42 + 1.0 * h + k * 5.;
    GL = 4.;
}
vec2 map(vec3 p)
{
    p = view(p);
    p += vec3(0, .10, .22);
    Q = p;
    vec2 d = vec2(box(p, vec3(.92, .56, .32), .11), 0);
    d = un(d, vec2(box(p - vec3(0, .50, 0), vec3(.90, .075, .30), .05), 1));
    d = un(d, vec2(box(p - vec3(0, -.52, 0), vec3(.88, .05, .29), .04), 1));
    d = un(d, vec2(box(p - vec3(-.02, .68, 0), vec3(.30, .17, .24), .07), 0));
    d = un(d, vec2(box(p - vec3(-.02, .70, .235), vec3(.17, .075, .02), .02), 2));
    vec3 q = p - vec3(.62, .63, 0);
    q.xz *= R(T * .6 + h * 5.);
    d = un(d, vec2(cyl(q, .135 + .010 * sin(atan(q.z, q.x) * 16.), .075, .02), 1));
    d = un(d, vec2(cyl(p - vec3(-.62, .62 - .05 * k, 0), .085, .07, .02), 6));
    vec3 b = (p - vec3(0, -.05, 0)).xzy;
    float a = atan(b.z, b.x);
    d = un(d, vec2(cyl(b - vec3(0, .34, 0), .50, .10, .03), 1));
    d = un(d, vec2(cyl(b - vec3(0, .32 + L * .35, 0), .45 + .012 * sin(a * 34.), L * .35 + .06, .03), 0));
    d = un(d, vec2(cyl(b - vec3(0, .32 + L * .75, 0), .41, L * .36 + .03, .03), 1));
    d = un(d, vec2(tor(b - vec3(0, .38 + L * 1.12, 0), .375, .042), 1));
    float g = cyl(b - vec3(0, .35 + L * 1.06, 0), .355, .02, .01);
    if (g < d.x)
    {
        d = vec2(g, 5);
        Q = vec3(b.x, b.z, 0);
    }
    return d;
}
#elif VOID_THING == 6  // door
float A;
float ar(vec2 p, float w, float t, float b)
{
    float c = t - w;
    return p.y > c ? length(p - vec2(0, c)) - w : max(abs(p.x) - w, b - p.y);
}
void prep()
{
    look(.42, .14);
    A = .38 + 1.30 * h + .05 * sin(T * 1.1) - .5 * k;
    LP = back(vec3(.05, -.10, .16));
    LI = .85 + 1.25 * h + k * 1.5;
    GL = 3.;
}
vec2 map(vec3 p)
{
    p = view(p);
    p.y -= .06;
    Q = p;
    float ou = ar(p.xy, .64, 1.10, -1.02), in_ = ar(p.xy, .45, .92, -1.06);
    vec2 d = vec2(max(abs(p.z) - .16, max(ou, -in_)) - .02, 0);
    d = un(d, vec2(length(vec2(in_ - .02, abs(p.z) - .17)) - .030, 1));
    d = un(d, vec2(max(abs(p.z + .10) - .012, in_), 2));
    float bl = box(vec3(abs(p.x) - .60, p.y + .78, p.z), vec3(.10, .24, .21), .03);
    d = un(d, vec2(bl, 1));
    vec3 q = p - vec3(-.44, 0, .10);
    q.xz *= R(A);
    vec2 z = q.xy - vec2(.44, 0);
    float le = ar(z, .435, .905, -.98);
    float pn = ar(vec2(abs(z.x) - .205, z.y), .14, .62, -.74);
    float lf = max(abs(q.z) - .045 + .018 * smoothstep(.02, -.02, pn), le);
    if (lf < d.x) Q = q;
    d = un(d, vec2(lf, 0));
    vec3 r = q - vec3(.74, -.08, .09);
    d = un(d, vec2(min(length(vec2(length(r.xy) - .075, r.z)) - .022,
                       length(vec2(abs(z.y - .02) - .52, q.z)) - .026 + max(abs(z.x) - .30, 0.) * 2.),
                   1));
    d = un(d, vec2(box(p - vec3(0, -1.07, .20), vec3(.84, .065, .40), .02), 0));
    d = un(d, vec2(box(p - vec3(.04, -1.20, .32), vec3(1.02, .065, .52), .02), 0));
    return d;
}
#elif VOID_THING == 7  // moon
vec3 S;
void prep()
{
    look(.2, .10);
    float a = T * .55 + spin * 6.2832;
    S = vec3(cos(a) * 1.20, .30 * sin(a + .6), sin(a) * 1.20);
    LP = S;
    LI = 2.3 + 1.0 * h + k * 2.;
    GL = 9.;
}
vec2 map(vec3 p)
{
    vec3 q = p;
    q.xz *= R(T * .18 + m.x * .4);
    Q = q;
    float r = length(p), c = 0.;
    if (r < 1.05)
    {
        vec3 w = normalize(q) * 2.3;
        for (int i = 0; i < 2; i++)
        {
            vec3 g = floor(w), f = fract(w);
            float b = 9.;
            for (int x = 0; x < 2; x++)
                for (int y = 0; y < 2; y++)
                    for (int z = 0; z < 2; z++)
                    {
                        vec3 e = vec3(x, y, z);
                        b = min(b, length(e + .6 * (vec3(h3(g + e), h3(g + e + 7.), h3(g + e + 13.)) - .5) - f));
                    }
            c += (smoothstep(.40, .30, b) * -.045 + smoothstep(.05, .0, abs(b - .40)) * .018) / float(1 + i);
            w *= 2.1;
        }
    }
    vec2 d = vec2(r - .80 - c * (1.), 3);
    vec3 t = p;
    t.xy *= R(-.34);
    t.yz *= R(.24);
    float rg = max(abs(t.y) - .006, abs(length(t.xz) - 1.09) - .055);
    d = un(d, vec2(rg * .9, 1));
    d = un(d, vec2(length(p - S) - .115, 2));
    return d;
}
#elif VOID_THING == 8  // all
float G, F;
void prep()
{
    look(.62, .52);
    Y += T * .25 + spin * 6.2832;
    G = .50 + .20 * h + .10 * k + .015 * sin(T * 2.);
    float c = T * .42;
    F = floor(mod(c, 3.));
    LP = vec3(0);
    LI = .9 + 1.6 * h + k * 2.;
    GL = 3.2;
    ST = .70;
}
vec2 map(vec3 p)
{
    p = view(p);
    p *= 1.06;
    float f = smoothstep(.15, .85, fract(T * .42)) * PI * .5;
    vec3 w = F < .5 ? p : F < 1.5 ? p.yzx : p.zxy;
    if (w.x > G * .5) w.yz *= R(f);
    else if (w.x < -G * .5) w.yz *= R(-f);
    vec3 c = clamp(floor(w / G + .5), -1., 1.), q = w - c * G;
    Q = q + c * 1.7;
    float b = box(q, vec3(.232), .045);
    if (dot(c, c) < .5) b = 9.;
    vec2 d = vec2(b * .94, h3(c + 2.) > .74 ? 1. : 0.);
    return un(d, vec2(length(p) - .30 - .10 * h, 2));
}
#elif VOID_THING == 9  // bell
float A;
void prep()
{
    A = .12 * sin(T * 1.6) + (.55 * h + k) * sin(T * 11.);
    look(.0, .10);
    LP = vec3(-.6 * A, -.72, .2);
    LI = .8 + .8 * h + k;
    GL = 5.;
    ST = .7;
}
vec2 map(vec3 p)
{
    p.y -= .95;
    p.xy *= R(A);
    p.y += .95;
    p = view(p);
    Q = p;
    float t = clamp((.62 - p.y) / 1.20, 0., 1.);
    float r = .26 + .20 * smoothstep(0., .35, t) + .34 * pow(t, 3.2);
    float b = max(length(p.xz) - r, max(p.y - .66, -.58 - p.y));
    b = max(b, -max(length(p.xz) - r + .08, p.y - .50));
    vec2 d = vec2(b * .8, 1);
    d = un(d, vec2(tor(p - vec3(0, -.56, 0), .80, .06), 1));
    d = un(d, vec2(tor(p - vec3(0, -.20, 0), .55, .03), 6));
    d = un(d, vec2(length(vec2(length((p - vec3(0, .84, 0)).xy) - .16, p.z)) - .055, 1));
    vec3 q = p - vec3(.55 * A, -.66, 0);
    d = un(d, vec2(length(q) - .19, 2));
    return d;
}
#elif VOID_THING == 10 // mic
void prep()
{
    look(.3, .12);
    LP = back(vec3(0, .34, .0));
    LI = .8 + 1.4 * h * (.6 + .4 * sin(T * 9.)) + k;
    GL = 4.;
    ST = .8;
}
vec2 map(vec3 p)
{
    p.xy *= R(.12);
    p = view(p);
    p.y += .04;
    Q = p;
    float c = cap(p, vec3(0, .12, 0), vec3(0, .62, 0), .42);
    float s = smoothstep(.02, .06, abs(fract(p.y * 4.6) - .5) - .18);
    vec2 d = vec2(max(c, -(s * .05 - .0) + c * .0 - .02) + (1. - s) * .055, s > .5 ? 1. : 2.);
    d.x *= .7;
    d = un(d, vec2(max(abs(length(p.xz) - .43) - .035, abs(p.y - .37) - .045), 1));
    vec3 q = p - vec3(0, .12, 0);
    d = un(d, vec2(max(length(vec2(length(q.xy) - .62, q.z)) - .055, q.y + .02), 1));
    d = un(d, vec2(cap(p, vec3(0, -.50, 0), vec3(0, -.88, 0), .075), 1));
    d = un(d, vec2(cyl(p - vec3(0, -.96, 0), .42, .07, .03), 0));
    return d;
}
#elif VOID_THING == 11 // horn
float B;
void prep()
{
    B = (.05 + .13 * h) * sin(T * 9.) * step(.5, 1.) + .12 * k;
    look(-.46, .12);
    LP = back(vec3(0, 0, .12 + B));
    LI = .8 + .9 * h + k;
    GL = 4.;
}
vec2 map(vec3 p)
{
    p = view(p);
    Q = p;
    vec3 b = p.xzy;
    vec2 d = vec2(cyl(b - vec3(0, -.16, 0), .84, .17, .05), 0);
    d = un(d, vec2(tor(b - vec3(0, .05, 0), .82, .10), 1));
    float r = length(p.xy);
    float co = max(p.z - (-.20 + .24 * r * r * 1.4 + B * (1. - r)), r - .74);
    d.x = max(d.x, -max(r - .74, -p.z - .14));
    d = un(d, vec2(max(abs(co) - .02, r - .74) * .8, 0));
    d = un(d, vec2(length(p - vec3(0, 0, -.10 + B)) - .25, 2));
    float a = atan(p.y, p.x);
    vec2 q = vec2(mod(a + PI / 4., PI / 2.) - PI / 4., r - .84);
    d = un(d, vec2(length(vec3(q.x * .84, q.y, p.z - .13)) - .065, 6));
    return d;
}
#elif VOID_THING == 12 // glass
void prep()
{
    look(.15, .06);
    LP = vec3(-.22 + .10 * sin(T * 1.3), .24 + .10 * cos(T * 1.6), .0);
    LI = .7 + 1.0 * h + k;
    GL = 4.;
}
vec2 map(vec3 p)
{
    p -= vec3(.10 * sin(T * 1.3), .10 * cos(T * 1.6), 0) * (.4 + h);
    p = view(p);
    Q = p;
    vec3 q = p - vec3(-.24, .26, 0);
    float r = length(q.xy);
    vec2 d = vec2(length(vec2(r - .62, q.z)) - .105, 1);
    d = un(d, vec2(max(r - .60, abs(q.z) - .03), 2));
    d = un(d, vec2(cap(p, vec3(.28, -.26, 0), vec3(.44, -.42, 0), .09), 6));
    d = un(d, vec2(cap(p, vec3(.46, -.44, 0), vec3(.94, -.92, 0), .145), 0));
    return d;
}
#elif VOID_THING == 13 // cog
void prep()
{
    look(-.25, .10);
    LP = back(vec3(0, 0, .1));
    LI = 1.0 + .8 * h + k;
    GL = 4.;
}
vec2 map(vec3 p)
{
    p = view(p);
    Q = p;
    float g = max(gear(p.xy, .70, 8., T * .5 + spin * 6.2832), abs(p.z) - .20);
    g = max(g, -(length(p.xy) - .36));
    vec2 d = vec2(g * .7 - .03, 0);
    d = un(d, vec2(length(vec2(length(p.xy) - .42, abs(p.z) - .19)) - .055, 1));
    d = un(d, vec2(max(length(p.xy) - .37, abs(p.z) - .05), 2));
    return d;
}
#elif VOID_THING == 14 // coin
void prep()
{
    look(.0, .10);
    Y += T * .9;
    LP = back(vec3(0, 0, .12));
    LI = .8;
    GL = 4.;
}
vec2 map(vec3 p)
{
    p = view(p);
    Q = p;
    vec3 b = p.xzy;
    float r = length(p.xy);
    vec2 d = vec2(cyl(b, .88, .11, .03), 1);
    d.x = max(d.x, -max(r - .70, .07 - abs(p.z)));
    d = un(d, vec2(tor(vec3(b.x, b.y, b.z), .48, .09), 2));
    d = un(d, vec2(length(p * vec3(1, 1, 1.6)) - .34, 0));
    return d;
}
#elif VOID_THING == 15 // map
void prep()
{
    look(.0, .16);
    LP = back(vec3(.0, .12, .0));
    LI = 1.1 + .8 * h + k;
    GL = 2.6;
}
vec2 map(vec3 p)
{
    p = view(p);
    p.y -= .12;
    vec3 q = p;
    q.xy *= R(.36);
    vec3 g = q;
    g.xz *= R(T * .45 + spin * 12.566);
    Q = g;
    float n = fb(g * 2.3 + 4.) - .5, l = smoothstep(.005, .03, n);
    vec2 d = vec2(length(p) - .62 - .045 * l, l > .5 ? 3. : 2.);
    if (l < .5) d.x += .02;
    d.x *= .8;
    float r = length(vec2(length(q.xy) - .80, q.z)) - .036;
    r = max(r, -(q.x + .25));
    d = un(d, vec2(r, 1));
    d = un(d, vec2(cap(q, vec3(0, .66, 0), vec3(0, .88, 0), .035), 1));
    d = un(d, vec2(cap(q, vec3(0, -.66, 0), vec3(0, -.84, 0), .035), 1));
    vec3 s = p + vec3(0, 1.02, 0);
    d = un(d, vec2(cap(p, vec3(.28, -.76, 0), vec3(.0, -.98, 0), .045), 1));
    d = un(d, vec2(cyl(s + vec3(0, .05, 0), .40, .05, .03), 0));
    return d;
}
#elif VOID_THING == 16 // face
void prep()
{
    look(-.20, .06);
    Y += 6.2832 * spin;
    LP = back(vec3(0, .30, .10));
    LI = .5 + .8 * h + k;
    GL = 4.;
}
vec2 map(vec3 p)
{
    p = view(p);
    p.xy *= R(.24);
    p.y -= .30;
    Q = p;
    vec2 e = p.xy * vec2(1.22, 1.);
    float a = atan(p.y, p.x);
    float r = length(vec2(length(e) - .62, p.z)) - .085 - .020 * sin(a * 12.);
    vec2 d = vec2(r * .8, 1);
    d = un(d, vec2(max(length(e) - .60, abs(p.z) - .03), 7.5));
    if (d.y > 7.) Q = p * .72;
    vec3 q = p + vec3(0, .70, 0);
    d = un(d, vec2(smin(cap(p, vec3(0, -.68, 0), vec3(0, -1.22, 0), .075 + .022 * sin(p.y * 16.)),
                        length(p - vec3(0, -1.28, 0)) - .115, .05),
                   1));
    d = un(d, vec2(length(p - vec3(0, .70, .02)) - .10, 6));
    return d;
}
#elif VOID_THING == 17 // mask
void prep()
{
    look(.0, .0);
    LP = vec3(0);
    LI = .35 + .4 * h + k;
    GL = 3.;
    ST = .8;
}
vec2 map(vec3 p)
{
    Q = p;
    float d = length(p) - (.36 + .10 * h);
    for (int i = 0; i < 5; i++)
    {
        float f = float(i), a = T * (.7 + .13 * f) + f * 1.257 + spin * 6.2832;
        vec3 c = vec3(cos(a) * (.44 + .24 * h), sin(a * 1.27 + f) * (.40 + .20 * h), sin(a) * .34);
        d = smin(d, length(p - c) - (.17 + .05 * sin(f * 2. + T)), .30 - .12 * h);
    }
    return vec2(d, 9);
}
#elif VOID_THING == 18 // song
float B;
void prep()
{
    look(-.55, .24);
    B = (.04 + .05 * h) * pow(.5 + .5 * sin(T * 7.), 2.);
    LP = back(vec3(.22, .62, .40));
    LI = .8 + 1.0 * h + k;
    GL = 3.4;
    ST = .6;
}
vec2 map(vec3 p)
{
    p = view(p);
    p.y += .10;
    Q = p;
    vec2 d = vec2(box(p - vec3(0, -.84, 0), vec3(.60, .17, .50), .05), 0);
    d = un(d, vec2(box(p - vec3(0, -1.02, 0), vec3(.66, .035, .56), .02), 1));
    vec3 r = p - vec3(-.02, -.63, .02);
    r.xz *= R(T * (1.5));
    d = un(d, vec2(cyl(r, .44, .022, .01) + .004 * sin(length(r.xz) * 90.), 0));
    d = un(d, vec2(cyl(r, .12, .030, .01), 6));
    d = un(d, vec2(min(cap(p, vec3(-.46, -.66, -.34), vec3(-.46, -.10, -.34), .045),
                       cap(p, vec3(-.46, -.10, -.34), vec3(-.20, .10, -.12), .045)),
                   1));
    vec3 q = p - vec3(-.22, .06, -.14);
    q.xy *= R(.62);
    q.yz *= R(-.72);
    float t = clamp(q.y / 1.02, 0., 1.), a = atan(q.z, q.x), f = .055 + (.60 + B * 2.) * pow(t, 2.1);
    f *= 1. + .05 * t * cos(a * 9.);
    float s = max(abs(length(q.xz) - f) - .020, max(-q.y, q.y - 1.02));
    d = un(d, vec2(s * .8, 1));
    d = un(d, vec2(max(length(q.xz) - f * .55, max(-q.y, q.y - .62)), 2));
    for (int i = 0; i < 2; i++)
    {
        float e = fract(T * .9 + float(i) * .5);
        d = un(d, vec2(tor(q - vec3(0, 1.02 + e * .42, 0), .50 + e * .32, .018 * (1. - e) * h + .0001) +
                           (h < .1 ? 1. : 0.),
                       2));
    }
    return d;
}
#elif VOID_THING == 19 // seek
void prep()
{
    look(.3, .10);
    Y += T * .3;
    LP = back(vec3(0, -.08, 0));
    LI = 1.5 + 1.4 * h + .25 * sin(T * 5.) * sin(T * 3.1) + k * 2.;
    GL = 2.;
}
vec2 map(vec3 p)
{
    p.xy *= R(.10 * sin(T * 1.4) + .12 * h * sin(T * 3.));
    p = view(p);
    p.y += .12;
    Q = p;
    vec2 d = vec2(cyl(p - vec3(0, -.74, 0), .50, .12, .05), 0);
    d = un(d, vec2(cyl(p - vec3(0, -.60, 0), .42, .05, .02), 1));
    d = un(d, vec2(cyl(p - vec3(0, .52, 0), .40, .05, .02), 1));
    float c = max(length(p.xz) - .38 * (1. - (p.y - .55) / .52), max(.55 - p.y, p.y - .92)) * .75;
    d = un(d, vec2(c, 0));
    d = un(d, vec2(length(p - vec3(0, .94, 0)) - .075, 1));
    float a = atan(p.z, p.x), s = PI / 3.;
    a = mod(a + s * .5, s) - s * .5;
    vec3 q = vec3(cos(a) * length(p.xz), p.y, sin(a) * length(p.xz));
    d = un(d, vec2(cap(q, vec3(.44, -.58, 0), vec3(.38, .50, 0), .030), 1));
    vec3 r = p - vec3(0, 1.00, 0);
    d = un(d, vec2(max(length(vec2(length(r.xy) - .27, r.z)) - .026, -r.y - .06), 1));
    vec3 w = p - vec3(0, -.08, 0);
    w.xy *= R(T * .7);
    w.yz *= R(T * .5);
    vec3 v = abs(w);
    float st =
        min(min(length(v.xy) * .0 + dot(v, vec3(1., 6., 6.)), dot(v, vec3(6., 1., 6.))), dot(v, vec3(6., 6., 1.))) /
            8.6 -
        (.040 + .018 * h);
    return un(d, vec2(min(st, length(w) - .10 - .04 * h), 2));
}
#elif VOID_THING == 20 // gem
void prep()
{
    look(.0, .0);
    Y = .35 * sin(T * .7) + 6.2832 * spin;
    P = .10;
    LP = vec3(-.05, -.02, .1);
    LI = .7 + .9 * h + k;
    GL = 4.5;
}
vec2 map(vec3 p)
{
    p = view(p);
    p.y += .10;
    Q = p;
    vec2 e = vec2(abs(p.x), p.y);
    float t = max(dot(e, vec2(.866, .5)) - .46, -e.y - .46);
    float d = max(t, abs(p.z) - .30) - .035;
    vec2 r = vec2(d, 0);
    float i = max(max(dot(e, vec2(.866, .5)) - .30, -e.y - .30), .30 - abs(p.z));
    r = un(r, vec2(max(d - .012, -(max(dot(e, vec2(.866, .5)) - .36, -e.y - .36))), 1));
    return r;
}
#elif VOID_THING == 21 // build
float A, I;
void prep()
{
    float c = fract(T * .95);
    A = mix(.32 + .10 * sin(T * 1.1), mix(1.02, -.42, smoothstep(.30, .46, c)) + smoothstep(.55, 1., c) * 1.44, h);
    I = h * smoothstep(.44, .47, c) * smoothstep(.75, .47, c);
    look(-.32, .10);
    LP = vec3(-.40, -.32, .4) * I + vec3(-.12, .35, .1) * (1. - I);
    LI = .55 + 2.6 * I + k;
    GL = 5.;
}
vec2 map(vec3 p)
{
    p = view(p);
    p -= vec3(.42, -.72, 0);
    p.xy *= R(-A);
    Q = p;
    vec2 d = vec2(cap(p, vec3(0, -.20, 0), vec3(0, 1.10, 0), .085 + .008 * sin(p.y * 34.)), 1);
    vec3 q = p - vec3(0, 1.18, 0);
    float b = box(q, vec3(.52, .25, .25), .05);
    d = un(d, vec2(b, 0));
    d = un(d, vec2(box(vec3(abs(q.x) - .50, q.yz), vec3(.06, .285, .285), .04), 1));
    d = un(d, vec2(length(p - vec3(0, -.24, 0)) - .115, 1));
    return d;
}
#elif VOID_THING == 22 // gear
void prep()
{
    look(-.40, .22);
    LP = back(vec3(.22, .20, .12));
    LI = .9 + 1.0 * h + k;
    GL = 4.;
}
vec2 map(vec3 p)
{
    p = view(p);
    Q = p;
    float s = T * .6 + spin * 6.2832;
    vec2 a = p.xy - vec2(.22, .22), b = p.xy - vec2(-.60, -.38), c = p.xy - vec2(.30, -.78);
    float g1 = max(gear(a, .56, 12., s), abs(p.z) - .13);
    g1 = max(g1, -max(abs(length(a) - .36) - .10, abs(sin(atan(a.y, a.x) * 2.5 + s * 2.5)) * .0 - .0 + .10 -
                                                      abs(sin((atan(a.y, a.x) + s) * 2.5)) * .3));
    float g2 = max(gear(b, .36, 8., -s * 1.5 + .2), abs(p.z + .02) - .11),
          g3 = max(gear(c, .27, 6., -s * 2. + .3), abs(p.z - .03) - .10);
    g2 = max(g2, -(length(b) - .12));
    g3 = max(g3, -(length(c) - .09));
    vec2 d = vec2((g1) * .75 - .012, 1);
    d = un(d, vec2(g2 * .75 - .012, 0));
    d = un(d, vec2(g3 * .75 - .012, 1));
    vec3 q = vec3(a, p.z);
    d = un(d, vec2(length(q) - .17, 2));
    d = un(d, vec2(max(length(b) - .10, abs(p.z) - .10), 2));
    return d;
}
#endif
#if VOID_THING == 5    // lens
void extra(inout vec3 c, float a, inout vec3 g)
{
    float r = length(u);
    g += vec3(1.1, 1., 1.2) * k * k * (exp(-r * 2.4) * 1.6 + exp(-abs(u.y) * 22.) * exp(-abs(u.x) * 1.6));
}
#elif VOID_THING == 19 // seek
void extra(inout vec3 c, float a, inout vec3 g)
{
    vec2 v = u * 1.5 + vec2(0, .20);
    g += vec3(1.1, .75, 1.) *
         (exp(-abs(v.y) * 30.) * exp(-abs(v.x) * 2.4) + exp(-abs(v.x) * 30.) * exp(-abs(v.y) * 2.6)) *
         (.35 + .75 * h);
}
#elif VOID_THING == 20 // gem
void extra(inout vec3 c, float a, inout vec3 g)
{
    vec2 v = u * 1.5;
    float b =
        exp(-abs(v.y - .10 - (v.x + .3) * .12) * 46.) * smoothstep(-.25, -.45, v.x) * smoothstep(-1.45, -1.1, v.x);
    g += vec3(1., .96, 1.05) * b * (.55 + .8 * h);
    float an = atan(v.y + .02, v.x - .1);
    if (v.x > .28)
    {
        float w = .10 + .17 * h;
        for (int i = 0; i < 5; i++)
        {
            float f = float(i) / 4. - .5;
            vec3 q = .55 + .5 * cos(6.2832 * (float(i) * .19 + vec3(.0, .36, .66)));
            g += q * exp(-abs(an + .18 - f * w * 2.2) * 60.) * smoothstep(.28, .5, v.x) * smoothstep(1.46, 1.0, v.x) *
                 (.45 + .8 * h);
        }
    }
}
#elif VOID_THING == 21 // build
void extra(inout vec3 c, float a, inout vec3 g)
{
    vec2 v = u * 1.5 - vec2(-.58, -.42);
    float r = length(v), t = atan(v.y, v.x);
    float s = pow(max(0., sin(t * 7. + floor(T * .95) * 3.)), 14.) * exp(-r * 2.6) * I * 2.2;
    g += vec3(1.2, .75, 1.) * s + vec3(1., .7, 1.) * exp(-r * 7.) * I;
}
#else
void extra(inout vec3 c, float a, inout vec3 g) {}
#endif

/* light that is not from here */
vec3 star(vec3 p, vec3 rd)
{
    vec2 q = p.xy + rd.xy * 2.2;
    vec3 a = space(vec2(.46, .44) + q * vec2(.16, -.21) + m * .03 + vec2(T * .004, sd * .05), 1.5).rgb;
    float f = fb(vec3(q * 2.1, T * .20 + sd)), g = fb(vec3(q * 4.4 + f * 2.6, -T * .28));
    vec3 c = a * a * 1.9 + vec3(.035, .012, .10) + vec3(.24, .08, .62) * smoothstep(.40, .62, f) * .75;
    float th = smoothstep(.055, .0, abs(g * .5 + f * .5 - .50));
    c += vec3(1.25, .80, 1.15) * th * th * (.30 + .45 * min(LI, 2.4));
    for (int k_ = zz; k_ < 2; k_++)
    {
        vec2 v = (q + rd.xy * float(k_) * 1.4) * (9. + 7. * float(k_)), i = floor(v);
        float r = h3(vec3(i, 3. + float(k_)));
        vec2 o_ = vec2(h3(vec3(i, 9.)), h3(vec3(i, 19.))) - .5;
        c += vec3(1.3, 1.25, 1.5) * step(.74, r) * smoothstep(.17, .0, length(fract(v) - .5 - o_ * .5)) *
             (.55 + .45 * sin(T * 2.6 + r * 90.));
    }
    return c;
}
float web(vec3 p)
{
    vec3 i = floor(p), f = fract(p);
    float a = 9., b = 9.;
    // Counted from a number the driver cannot know: written out 27 times it takes long to prepare.
    for (int x = zz - 1; x < 2; x++)
        for (int y = zz - 1; y < 2; y++)
            for (int z = zz - 1; z < 2; z++)
            {
                vec3 g = vec3(x, y, z), c = i + g;
                vec3 r = g + vec3(h3(c), h3(c + 17.), h3(c + 43.)) - f;
                float d = dot(r, r);
                if (d < a)
                {
                    b = a;
                    a = d;
                }
                else b = min(b, d);
            }
    return sqrt(b) - sqrt(a);
}
vec3 surf(vec3 p, vec3 n, vec3 rd, float id, vec3 q, float ao)
{
    vec3 L = normalize(vec3(-.55, .80, .70)), B = normalize(vec3(.80, -.42, -.18));
    // Space, cracks and grain each stand here once, whatever it is made of: every
    // further place they are written in makes the shader much longer to prepare.
    bool glass = id < .5, silver = id > .5 && id < 1.5, open = id > 1.5 && id < 2.5, bone = id > 2.5 && id < 3.5,
         iris = id > 4.5 && id < 5.5, flesh = id > 5.5 && id < 6.5, mirror = id > 6.5 && id < 8.5;
    vec3 far_ = glass || open || iris || mirror ? star(glass ? p * 1.1 : iris ? q * 1.4 : p, rd) : vec3(0);
    if (open) return far_;
    float w = glass || bone || flesh ? web(glass ? q * 1.75 + sd * 3. : bone ? q * 1.7 + sd : q * 5. + 2.) : 1.,
          grain = silver || bone ? fb(q * (silver ? 9. : 5.)) : 0.;
    vec3 li = LP - p;
    float ld = dot(li, li), ll = LI * (.25 + .75 * max(dot(n, normalize(li)), 0.)) *
                                 max(dot(n, normalize(li)) + .25, 0.) / (.10 + ld * 2.6);
    float rough = id < .5 ? .10 : id < 1.5 ? .05 : .03;
    vec3 b = vec3(n3(q * 7.), n3(q * 7. + 9.), n3(q * 7. + 19.)) - .5;
    n = normalize(n + b * rough * 2.2);
    float nl = max(dot(n, L), 0.), bl = max(dot(n, B), 0.), fr = pow(min(1. - max(dot(n, -rd), 0.), .93), 3.);
    vec3 r = reflect(rd, n);
    vec3 e = space(vec2(.60, .42) + r.xy * vec2(.30, -.36), 3.).rgb * 2.1;
    float bx = smoothstep(.50, .58, r.y) * smoothstep(.98, .86, r.y) * smoothstep(.62, .30, abs(r.x + .22));
    bx += .55 * smoothstep(.10, .16, r.y) * smoothstep(.34, .28, r.y) * smoothstep(-.35, -.5, r.x);
    vec3 ir = .5 + .5 * cos(6.2832 * (vec3(.02, .40, .68) + fr * 1.3 + dot(n, vec3(.35, .5, .2)) * .6 + T * .03));
    ir = mix(ir, vec3(.50, .44, 1.), .72);
    vec3 c;
    if (id < .5)
    { /* black glass: you see into it, and its edge burns like an eclipse */
        c = vec3(.004, .003, .009) + nl * vec3(.040, .036, .075) + e * (.10 + .95 * fr) +
            bx * vec3(.80, .82, 1.05) * .62 + bl * vec3(.42, .16, .60) * .45;
        c += far_ * .34 * (1. - fr) * (.55 + .9 * h);
        c += vec3(.62, .56, 1.15) * pow(fr, .85) * 1.15;
        float mk = n3(q * 1.35 + sd * 7.), on = smoothstep(.60 - .42 * h, .70 - .40 * h, mk),
              run = .35 + .65 * pow(.5 + .5 * sin(T * 1.5 - length(q) * 5. + sd), 3.);
        c += on * smoothstep(.030 + .022 * h, .0, w) * (run + 1.1 * h + 2. * k) * vec3(1.15, .86, 1.35);
        c += on * vec3(.26, .10, .72) * smoothstep(.22, .0, w) * .30 * (run + h);
        c *= 1. - .6 * smoothstep(.016, .0, w) * (1. - on);
    }
    else if (id < 1.5)
    { /* old silver */
        c = vec3(.018, .016, .028) + nl * vec3(.20, .19, .27) + e * (.42 + fr * .8) +
            bx * vec3(1.05, 1.05, 1.25) * .80 + bl * vec3(.45, .20, .62) * .7 + vec3(.45, .42, .85) * fr * .7;
        c *= .45 + .95 * grain;
    }
    else if (id < 3.5)
    {
        c = (vec3(.035, .030, .060) + nl * vec3(.86, .84, 1.02) + bl * vec3(.42, .16, .62) * .7) *
            (.55 + .62 * grain);
        c += vec3(.55, .50, 1.05) * fr * .7 + bx * .10;
        float on = smoothstep(.56 - .4 * h, .66 - .4 * h, n3(q * 1.3 + sd * 5.));
        c *= mix(.30, 1., smoothstep(.0, .05, w));
        c += on * smoothstep(.030, .0, w) * vec3(1.1, .82, 1.35) * (.55 + h + k);
    }
    else if (id < 4.5)
    {
        float l = smoothstep(.28, .42, abs(fract(q.y * 7.) - .5)) * step(abs(q.x), .52);
        c = vec3(.74, .70, .86) * (.42 + .62 * nl) - l * vec3(.42, .44, .34) * .8 + .14 * h;
    }
    else if (id < 5.5)
    { /* iris of the camera */
        vec2 v = q.xy;
        float a = .10 + .20 * (.5 + .5 * sin(T * 1.1 + sd)) * (1. - h) + .24 * h * (.75 + .25 * sin(T * 5.));
        float d = 0., ed = 9.;
        for (int i = 0; i < 7; i++)
        {
            float t = float(i) * PI * 2. / 7. + a * 4.;
            vec2 w = vec2(cos(t), sin(t));
            float x = dot(v, w);
            d = max(d, x);
        }
        float in_ = smoothstep(.012, .0, d - a);
        float bl_ = .5 + .5 * sin(atan(v.y, v.x) * 7. + a * 28.);
        c = mix(vec3(.05, .035, .09) + bl_ * vec3(.20, .16, .32), far_ * 1.5, in_);
        c += vec3(1.2, .5, 1.) * smoothstep(.03, .0, abs(d - a)) * .8;
        c += bx * vec3(1., .95, 1.2) * 1.1 +
             pow(max(dot(reflect(-L, normalize(vec3(v * 1.6, 1.))), vec3(0, 0, 1)), 0.), 24.) * 1.2;
    }
    else if (id < 6.5)
    {
        c = vec3(.42, .03, .12) + nl * vec3(.85, .12, .28) + bx * vec3(1., .7, .8) * .8 + fr * vec3(1., .3, .55);
        c += smoothstep(.12, .0, w) * vec3(1.6, .8, .9) * (.5 + h + k);
    }
    else if (id < 8.5)
    { /* the mirror has an eye in it */
        vec2 v = q.xy;
        vec2 g = v - m * vec2(.10, -.08) - .03 * vec2(sin(T * .7), cos(T * .9));
        float d = length(g), op = .05 + .30 * (.55 + .45 * h) * step(.06, fract(T * .23 + .1));
        float lid = smoothstep(.02, -.02, abs(v.y) - op * (1. - v.x * v.x * 4.));
        float th = atan(g.y, g.x);
        vec3 i_ = mix(vec3(.45, .10, .75), vec3(1.7, .85, .95), smoothstep(.22, .09, d + .02 * sin(th * 19.))) *
                  smoothstep(.235, .21, d) * smoothstep(.075, .095, d);
        c = mix(far_ * .55, vec3(.01, 0, .03) + i_ * 1.4, lid) + bx * vec3(.9, .9, 1.1) * .8;
    }
    else
    {
        float t = q.x * 1.3 + q.y * .9 + T * .35 + h * 2.;
        vec3 pc = .55 + .45 * cos(6.2832 * (t * .32 + vec3(0., .36, .64)));
        c = vec3(.006, .004, .012) + pc * pc * (.05 + .30 * nl) + bx * vec3(1.05, 1.05, 1.2) * 1.1 +
            fr * (pc * 1.1 + vec3(.25, .22, .5)) * 1.1 + bl * pc * .35;
    }
    c += ll * LC * (id < .5 ? .34 : .50);
    c += k * vec3(.7, .45, .9) * .5;
    return c * mix(.38, 1., ao);
}
void main()
{
    prep();
    vec3 ro = vec3(0, 0, 5.), rd = normalize(vec3(u * .30, -1.));
    float t = 3.25, dm = 9., tm = t, g = 0.;
    vec2 d = vec2(1.);
    bool hit = false;
    for (int i = 0; i < 64; i++)
    {
        vec3 p = ro + rd * t;
        d = map(p);
        if (d.x < dm)
        {
            dm = d.x;
            tm = t;
        }
        if (d.x < .0022)
        {
            hit = true;
            break;
        }
        float s = max(d.x * ST, .006);
        vec3 w = p - LP;
        g += exp(-dot(w, w) * GL) * s;
        t += s;
        if (t > 6.9) break;
    }
    float a = hit ? 1. : clamp(1. - dm / px, 0., 1.);
    vec3 c = vec3(0);
    if (a > .002)
    {
        vec3 p = ro + rd * (hit ? t : tm);
        d = map(p);
        vec3 q = Q;
        vec3 n = vec3(0);
        for (int i = zz; i < 4; i++)
        {
            vec3 e = 2. * vec3(float(((i + 3) >> 1) & 1), float((i >> 1) & 1), float(i & 1)) - 1.;
            n += e * map(p + e * .0032).x;
        }
        n = normalize(n);
        float ao = 1.;
        for (int i = zz; i < 2; i++)
        {
            float r = i == 0 ? .10 : .24;
            ao *= clamp((i == 0 ? .5 : .45) + (i == 0 ? .5 : .55) * map(p + n * r).x / r, 0., 1.);
        }
        c = surf(p, n, rd, d.y, q, ao);
        c = c / (1. + .16 * max(c.r, max(c.g, c.b)));
    }
    vec3 gl = g * (vec3(.26, .13, .80) + vec3(.80, .62, .75) * smoothstep(.20, 1.1, g)) * LI * .34;
    extra(c, a, gl);
    float ed = smoothstep(1., .80, max(abs(u.x), abs(u.y)));
    frag_color = vec4(min(c, vec3(1.6)) * a + gl * ed, a);
}
#endif
#endif
