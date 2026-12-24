/**
 * @file class1/interface/aeloparadoxthing.glsl
 * Paradox: every tool is a small solid thing worked out live. h: how much it is
 * reached for, k: the moment it was pressed, br: how far its slices have come
 * apart in time, m: where it is looked at from.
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
uniform sampler2D diffuseRect; // the sheet with the painted crystal
uniform vec4 uMosaic;          // where that lies on it: left, bottom, width, height
uniform float T0, h, k, sd, px, spin, br;
uniform vec2 m;
uniform int zz;
// It goes on for ever, mirrored at its edges.
vec4 mosaic(vec2 p, float lod)
{
    return textureLod(diffuseRect, uMosaic.xy + (1. - abs(fract(p * .5) * 2. - 1.)) * uMosaic.zw, lod);
}
float T = 0., PD = 9., AGE = 0.;
const float PI = 3.14159265;
vec3 LP = vec3(0), Q = vec3(0);
float LI = 1., GL = 5., ST = .85, Y = 0., P = 0.;
vec3 LC = vec3(1.02, .70, 1.10);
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
float band(vec3 p, float a, float w, float t)
{
    vec2 d = abs(vec2(length(p.xz) - a, p.y)) - vec2(t, w);
    return length(max(d, 0.)) + min(max(d.x, d.y), 0.) - .012;
}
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
float bf(vec3 p, float b, float e)
{
    p = abs(p) - b;
    vec3 q = abs(p + e) - e;
    return min(min(length(max(vec3(p.x, q.y, q.z), 0.)) + min(max(p.x, max(q.y, q.z)), 0.),
                   length(max(vec3(q.x, p.y, q.z), 0.)) + min(max(q.x, max(p.y, q.z)), 0.)),
               length(max(vec3(q.x, q.y, p.z), 0.)) + min(max(q.x, max(q.y, p.z)), 0.));
}
vec2 un(vec2 a, vec2 b) { return a.x < b.x ? a : b; }
float hf(float x) { return fract(sin(x * 127.1 + sd * 3.1) * 43758.5453); }
vec3 view(vec3 p)
{
    PD = 9.;
    AGE = 0.;
    T = T0;
    if (br > .004)
    {
        vec3 sn = normalize(vec3(.42 * sin(sd * 2.1 + .6), 1., .22 * cos(sd * 1.7))),
             sx = normalize(cross(sn, vec3(0, 0, 1.))), sy = cross(sn, sx);
        float f = dot(p, sn) * 1.45 + .5 + .35 * sin(sd * 5.), i = floor(f), z = fract(f);
        PD = min(z, 1. - z) / 1.45;
        float a = hf(i), b = hf(i + 3.7), t = T0 * (.5 + .5 * a) + b * 7., j = floor(t),
              e = 1. - exp(-fract(t) * 8.) * cos(fract(t) * 19.);
        float u1 = mix(hf(i + j * 1.31), hf(i + (j + 1.) * 1.31), e) - .5,
              u2 = mix(hf(i + j * 2.17 + 5.), hf(i + (j + 1.) * 2.17 + 5.), e) - .5;
        p -= (sx * u1 * .42 + sy * u2 * .30) * br;
        float x = dot(p, sx), y = dot(p, sy), r = (u2 * 1.1 + (a - .5) * .5) * br, c = cos(r), s = sin(r);
        p = sn * dot(p, sn) + sx * (c * x - s * y) + sy * (s * x + c * y);
        T = T0 - br * a * 2.4;
        float g = hf(i * 1.7 + floor(T0 * .30 + b) * 2.3);
        AGE = br > .22 ? (g < .17 ? -1. : g > .87 ? 1. : 0.) : 0.;
    }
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
    Y = y + .14 * sin(T * .6 + sd) - m.x * .55;
    P = p + .06 * sin(T * .47 + sd * 2.) + m.y * .35;
}

#if PARADOX_THING == 1    // bag
float A;
void prep()
{
    look(-.30, .24);
    A = .10 + .62 * h + .025 * sin(T * 1.4) - .3 * k;
    LP = back(vec3(0, .02, 0));
    LI = .55 + 1.35 * h + k;
    GL = 4.5;
    ST = .8;
}
vec2 map0(vec3 p)
{
    p = view(p);
    p.xy *= R(.20);
    p *= 1.04;
    vec3 a = p - vec3(0, A * .55, 0), b = p + vec3(0, A * .45, 0);
    a.xz *= R(T * .3 + h * 2.6);
    Q = a;
    vec3 q = a;
    q.y -= clamp(q.y, 0., .34);
    float w = length(q) - .56;
    vec2 d = vec2(max(abs(w + .04) - .04, .03 - a.y), 6);
    q = b;
    q.y -= clamp(q.y, -.38, 0.);
    w = length(q) - .56;
    float lo = max(abs(w + .04) - .04, b.y + .03);
    if (lo < d.x)
    {
        d = vec2(lo, 0);
        Q = b;
    }
    d = un(d, vec2(band(a - vec3(0, .075, 0), .565, .050, .018), 1));
    d = un(d, vec2(band(b + vec3(0, .075, 0), .565, .050, .018), 1));
    d = un(d, vec2(band(b + vec3(0, .38, 0), .570, .022, .012), 1));
    d = un(d, vec2(band(a - vec3(0, .34, 0), .570, .022, .012), 1));
    d = un(d, vec2(ell(a - vec3(0, .92, 0), vec3(.13, .10, .13)), 5));
    d = un(d, vec2(band(a - vec3(0, .875, 0), .13, .02, .02), 1));
    d = un(d, vec2(cyl(b + vec3(0, .98, 0), .30, .05, .02), 1));
    d = un(d, vec2(cyl(p - vec3(0, A * .05, 0), .30, .03 + A * .42, .02), 2));
    if (h > .03)
        for (int i = 0; i < 3; i++)
        {
            float t = T * 1.3 + float(i) * 2.094 + k * 3.;
            vec3 c =
                vec3(cos(t) * (.35 + .62 * h), .05 + .16 * sin(T * 1.7 + float(i) * 2.), sin(t) * (.35 + .62 * h));
            vec3 z = p - c;
            z.xy *= R(t * 1.3);
            z.yz *= R(t);
            float s = h;
            float e = i == 0   ? box(z, vec3(.085) * s, .02 * s)
                      : i == 1 ? tor(z, .095 * s, .032 * s)
                               : ell(z, vec3(.06, .12, .06) * s);
            d = un(d, vec2(e, i == 1 ? 1 : i == 0 ? 5 : 3));
        }
    return d;
}
#elif PARADOX_THING == 2  // coat
float A, B, C;
void prep()
{
    look(.10, .10);
    Y += T * .35 + 6.2832 * spin + h * 1.2;
    float e = mod(T * (.20) + h * 1.1, 3.), f = smoothstep(.62, .98, fract(e));
    int i = int(e);
    float w = 1. - f;
    A = i == 0 ? w : i == 2 ? f : 0.;
    B = i == 1 ? w : i == 0 ? f : 0.;
    C = i == 2 ? w : i == 1 ? f : 0.;
    LP = back(vec3(0, -.10, .75));
    LI = .25 + .35 * h + k;
    GL = 3.4;
    ST = .52;
}
vec2 map0(vec3 p)
{
    p = view(p);
    p.y -= .10;
    Q = p;
    float y = p.y, th = atan(p.x, p.z);
    float r = mix(.085, .335, smoothstep(.70, .50, y));
    r = mix(r, .175, smoothstep(.36, .06, y));
    r = mix(r, .285, smoothstep(.06, -.17, y));
    float t = clamp((-.13 - y) / .80, 0., 1.);
    float bell = .285 + .56 * pow(t, .62), tube = .285 - .02 * t + .10 * smoothstep(.72, 1., t),
          fish = .285 - .075 * sin(t * 2.7) + .60 * pow(t, 4.2);
    if (t > 0.) r = A * bell + B * tube + C * fish;
    r += t * (.030 * A + .012 * B + .045 * C * t) * sin(th * (A > .5 ? 13. : 9.) + T * 1.2);
    vec2 z = p.xz * vec2(1., mix(1.32, 1.05, t));
    float b = max(length(z) - r, max(y - .70, -.95 - y)) * .8;
    vec2 d = vec2(b, y < -.02 ? (B > .5 ? 5. : 6.) : 0.);
    d = un(d, vec2(band(p - vec3(0, .035, 0), .185, .030, .018), 1));
    float hem = A * .845 + B * .365 + C * .81;
    d = un(d, vec2(length(vec2(length(z) - hem * (1.), y + .93)) - .030, 1));
    d = un(d, vec2(ell(p - vec3(0, .72, 0), vec3(.105, .045, .105)), 1));
    d = un(d, vec2(length(p - vec3(0, .82, 0)) - .065, 1));
    float v = abs(abs(th) - .0);
    d = un(d, vec2(max(abs(length(z) - r) - .012, max(abs(p.x) - .016, max(y - .62, .05 - y))) + step(p.z, 0.), 1));
    return d;
}
#elif PARADOX_THING == 3  // mail
float A;
void prep()
{
    look(-.25, .10);
    A = smoothstep(.05, 1., h) * .42;
    LP = back(vec3(0, 0, .1));
    LI = .60 + .9 * h + k;
    GL = 3.2;
}
vec3 lie(vec3 p)
{
    p = view(p);
    p *= .90;
    p.xy *= R(.66 + .10 * sin(T * 1.25) * (1. + h));
    p.y += .06 + .05 * sin(T * 1.7);
    return p;
}
float glassy(vec3 p)
{
    p = lie(p);
    float b = cap(p, vec3(0, -.50, 0), vec3(0, .02, 0), .44);
    b = smin(b, cyl(p - vec3(0, .50, 0), .165, .34, .03), .26);
    b = max(b, -.86 - p.y);
    return min(b, tor(p - vec3(0, .80, 0), .165, .045));
}
vec2 map0(vec3 p)
{
    p = lie(p);
    vec3 z = p - vec3(0, -.34 + .74 * A, 0);
    z.xz *= R(T * .4 + A * 3.);
    float r = mix(.255, .115, A);
    float s = max(length(z.xz) - r - .020 * sin(atan(z.x, z.z) * .5), abs(z.y) - .44);
    Q = vec3(atan(z.x, z.z) * .2, z.y, 0.);
    vec2 d = vec2(s, 4);
    d = un(d, vec2(band(z, r + .018, .045, .014), 1));
    d = un(d, vec2(ell(z - vec3(0, 0, r + .03), vec3(.085, .085, .045)), 5));
    vec3 c = p - vec3(.10 * A, .93 + .34 * A, 0);
    c.xy *= R(-.8 * A);
    float g = cyl(c, .150, .115, .03);
    if (g < d.x)
    {
        d = vec2(g, 1);
        Q = c;
    }
    return d;
}
#elif PARADOX_THING == 4  // folk
void prep()
{
    look(.0, .30);
    Y += T * .42 + h * 1.3 + spin * 6.2832;
    LP = back(vec3(0, .10, 0));
    LI = .55 + .9 * h + k;
    GL = 3.2;
    ST = .72;
}
vec2 map0(vec3 p)
{
    p = view(p);
    p *= 1.05;
    p.y += .02;
    Q = p;
    vec2 d = vec2(cyl(p - vec3(0, -.72, 0), .98, .075, .03), 0);
    d = un(d, vec2(band(p - vec3(0, -.70, 0), .985, .040, .018), 1));
    d = un(d, vec2(cyl(p - vec3(0, -.60, 0), .90, .03, .01), 3));
    d = un(d, vec2(cyl(p, .055, .72, .01), 1));
    d = un(d, vec2(length(p - vec3(0, .10, 0)) - .135, 2));
    float a = atan(p.x, p.z), s = 2. * PI / 5., i = floor(a / s + .5);
    a -= i * s;
    float r = length(p.xz);
    vec3 q = vec3(sin(a) * r, p.y, cos(a) * r - .63);
    float j = mod(i + 5., 5.);
    q.y -= (.030 + .075 * h) * abs(sin(T * 3.1 + j * 1.7));
    q.yz *= R(.32 * h * max(0., sin(T * 1.5 + j)));
    float t = clamp((q.y + .58) / .58, 0., 1.);
    float b = max((length(q.xz) - mix(.200, .075, pow(t, .8))) * .85, max(-.57 - q.y, q.y - .02));
    vec2 f = vec2(b, j < 1. ? 5. : j < 2. ? 6. : j < 3. ? 3. : j < 4. ? 0. : 1.);
    f = un(f, vec2(length(q - vec3(0, .115, 0)) - .125, j == 2. ? 1. : 3.));
    if (f.x < d.x)
    {
        d = f;
        Q = q;
    }
    vec3 c = p - vec3(0, .62, 0);
    float th = atan(c.x, c.z);
    float ro = max(dot(vec2(length(c.xz), c.y), normalize(vec2(.50, .92))) - .40 - .012 * cos(th * 10.), -c.y);
    if (ro < d.x)
    {
        d = vec2(ro * .85, cos(th * 5.) > 0. ? 6. : 3.);
        Q = c;
    }
    d = un(d, vec2(band(c + vec3(0, .0, 0), .83, .045, .020), 1));
    return un(d, vec2(length(p - vec3(0, 1.12, 0)) - .075, 1));
}
#elif PARADOX_THING == 5  // lens
float A;
void prep()
{
    look(.42, .12);
    A = T * (.7) + h * 5. + spin * 6.;
    LP = back(vec3(-1.10, -.24, .0));
    LI = .30 + 1.5 * h + k * 3.;
    GL = 5.;
}
float reel(vec3 p, float r, float a)
{
    vec3 b = p.xzy;
    float d = cyl(b, r, .075, .025);
    float t = atan(p.y, p.x) + a, s = 2. * PI / 5.;
    t = mod(t + s * .5, s) - s * .5;
    float l = length(p.xy);
    d = max(d, -(length(vec2(cos(t) * l - r * .56, sin(t) * l)) - r * .235));
    return d;
}
vec2 map0(vec3 p)
{
    p = view(p);
    p *= 1.03;
    p -= vec3(.10, -.02, 0);
    Q = p;
    vec2 d = vec2(box(p - vec3(.04, -.34, 0), vec3(.62, .40, .27), .07), 0);
    d = un(d, vec2(box(p - vec3(.04, -.76, 0), vec3(.66, .05, .31), .03), 1));
    d = un(d, vec2(box(p - vec3(.04, .06, 0), vec3(.56, .035, .24), .02), 1));
    vec3 a = p - vec3(-.30, .47, 0), b = p - vec3(.46, .55, 0);
    d = un(d, vec2(reel(a, .40, A), 1));
    d = un(d, vec2(reel(b, .46, A * .86), 1));
    d = un(d, vec2(cyl(a.xzy, .33, .045, .01), 0));
    d = un(d, vec2(cyl(b.xzy, .39, .045, .01), 0));
    d = un(d, vec2(length(a - vec3(0, 0, .07)) - .075, 5));
    d = un(d, vec2(length(b - vec3(0, 0, .07)) - .085, 5));
    vec3 l = p - vec3(-.78, -.28, 0);
    l = l.yxz;
    d = un(d, vec2(cyl(l, .235, .18, .03), 0));
    d = un(d, vec2(band(l + vec3(0, .16, 0), .245, .045, .02), 1));
    d = un(d, vec2(band(l - vec3(0, .10, 0), .24, .03, .015), 1));
    d = un(d, vec2(ell(l + vec3(0, .19, 0), vec3(.20, .06, .20)), 2));
    vec3 g = p - vec3(.18, -.36, .30);
    d = un(d, vec2(cyl(g.xzy, .17, .03, .01), 3));
    g.xy *= R(A * 1.3);
    d = un(d, vec2(cap(g, vec3(0, 0, .05), vec3(0, .24, .05), .032), 1));
    d = un(d, vec2(length(g - vec3(0, .24, .12)) - .062, 5));
    return d;
}
#elif PARADOX_THING == 6  // door
float Z;
void prep()
{
    look(.38, .20);
    Z = (1. - h) * (.5 + .5 * sin(T * .55));
    Z = Z * Z * (3. - 2. * Z);
    LP = back(vec3(0, -.25, .20));
    LI = .55 + .8 * h + k;
    GL = 3.4;
    ST = .72;
}
vec2 map0(vec3 p)
{
    p = view(p);
    p *= 1.08;
    p.y -= .02;
    Q = p;
    vec2 d = vec2(ell(p - vec3(0, -1.02, 0), vec3(.86, .17, .86)), 0);
    d = un(d, vec2(band(p - vec3(0, -.98, 0), .78, .03, .02), 1));
    d = un(d, vec2(cyl(p - vec3(0, -.30, 0), .16, .62, .01), 2));
    for (int i = 0; i < 4; i++)
    {
        float f = float(i), w = .40 - .035 * f;
        vec3 c =
            vec3(0, -.73 + .36 * f, 0) + Z * f * vec3(.17 * sin(f * 2.3 + 1.), .075 + .03 * f, .15 * cos(f * 3.1));
        vec3 q = p - c;
        q.xz *= R(Z * f * .42 * (mod(f, 2.) * 2. - 1.));
        q.xy *= R(Z * f * .10 * sin(f * 4.));
        float b = box(q, vec3(w, .172, w), .025);
        vec3 v = abs(q);
        if (v.x > v.z) v.xz = v.zx;
        float o_ = max(length(vec2(v.x, max(q.y - .0, 0.))) - .085, -q.y - .13);
        b = max(b, -max(o_, .14 - v.z));
        if (b < d.x)
        {
            d = vec2(b, 3);
            Q = q + f;
        }
        d = un(d, vec2(box(q - vec3(0, .168, 0), vec3(w + .035, .022, w + .035), .012), 1));
    }
    vec3 r = p - vec3(0, .66, 0) - Z * vec3(-.16, .42, .12);
    r.xy *= R(-.22 * Z);
    r.xz *= R(Z * 1.4);
    float s = max(max(abs(r.x), abs(r.z)) * .88 + r.y * .47 - .36, -r.y) * .86;
    if (s < d.x)
    {
        d = vec2(s, 6);
        Q = r;
    }
    d = un(d, vec2(length(r - vec3(0, .80, 0)) - .055, 1));
    d = un(d, vec2(cap(r, vec3(0, .7, 0), vec3(0, .98, 0), .018), 1));
    return d;
}
#elif PARADOX_THING == 7  // moon
float A;
void prep()
{
    look(.10, .16);
    A = T * .42 + spin * 6.2832 + h * 1.5;
    vec3 s = vec3(0, .62, .35);
    s.xy *= R(-A);
    LP = back(s);
    LI = .75 + .9 * h + k;
    GL = 4.;
}
vec2 map0(vec3 p)
{
    p = view(p);
    p *= 1.06;
    vec3 q = p;
    q.xy *= R(A);
    Q = q;
    float r = length(q), l = length(q.xy);
    vec2 d = vec2(r - .56, q.y > 0. ? 1. : 10.);
    float t = atan(q.x, q.y);
    if (abs(t) < 1.62)
    {
        float s = PI / 11., i = floor(t / s + .5), a = t - i * s, e = mod(abs(i), 2.) < .5 ? 1.03 : .86;
        float w = .105 * clamp((e - l) / (e - .52), 0., 1.);
        float y =
            max(max(abs(sin(a) * l) - w, abs(q.z) - .055 * clamp((e - l) * 3., 0., 1.) - .012), max(.50 - l, l - e));
        d = un(d, vec2(y * .75, 1));
    }
    d = un(d, vec2(max(length(vec2(l - .74, q.z)) - .022, q.y + .10), 0));
    for (int i = 0; i < 3; i++)
    {
        float a = PI + (float(i) - 1.) * .72;
        d = un(d,
               vec2(length(q - vec3(sin(a) * .90, cos(a) * .90, 0)) - .050 - .012 * sin(T * 3. + float(i) * 2.), 2));
    }
    d = un(d, vec2(max(abs(q.y) - .022, length(q.xz) - .60) + max(l - .6, 0.), 0));
    vec3 g = p;
    g.yz *= R(-.05);
    d = un(d, vec2(band(g, 1.14, .040, .020), 0));
    d = un(d, vec2(band(g - vec3(0, .05, 0), 1.14, .008, .028), 1));
    d = un(d, vec2(band(g + vec3(0, .05, 0), 1.14, .008, .028), 1));
    return d;
}
#elif PARADOX_THING == 8  // all
void prep()
{
    look(.60, .48);
    Y += T * .22 + spin * 6.2832;
    LP = vec3(0);
    LI = .8 + 1.1 * h + k * 1.5;
    GL = 3.6;
    ST = .8;
}
vec2 map0(vec3 p)
{
    p = view(p);
    Q = p;
    vec2 d = vec2(length(p) - .115 - .05 * h, 2);
    for (int i = 0; i < 3; i++)
    {
        float s = fract(T * .10 + h * .45 + float(i) / 3.), z = mix(.10, .80, s);
        vec3 q = p;
        q.xz *= R((1. - s) * (1.3 + h));
        q.xy *= R((1. - s) * .6);
        float th = .060 * sin(PI * min(s * 1.05, 1.)) + .004;
        float b = bf(q, z, th) - .006;
        if (b < d.x)
        {
            d = vec2(b, i == 1 ? 0. : 1.);
            Q = q;
        }
        vec3 w = abs(abs(q) - z);
        d = un(d, vec2(length(abs(q) - z) - th * 1.65, i == 1 ? 1. : 5.));
    }
    return d;
}
#elif PARADOX_THING == 9  // bell
float A;
void prep()
{
    A = .10 * sin(T * 1.6) + (.5 * h + k) * sin(T * 11.);
    look(.0, .10);
    LP = vec3(-.4 * A, -.70, .4);
    LI = .35 + .6 * h + k;
    GL = 5.;
    ST = .7;
}
vec2 map0(vec3 p)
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
    d = un(d, vec2(tor(p - vec3(0, -.56, 0), .80, .065), 1));
    d = un(d, vec2(band(p - vec3(0, -.12, 0), .515, .085, .030), 0));
    d = un(d, vec2(length(vec2(length((p - vec3(0, .84, 0)).xy) - .16, p.z)) - .055, 1));
    vec3 q = p - vec3(.55 * A, -.68, 0);
    return un(d, vec2(length(q) - .19, 5));
}
#elif PARADOX_THING == 10 // mic
void prep()
{
    look(.3, .12);
    LP = back(vec3(0, .34, .6));
    LI = .2 + .6 * h * (.6 + .4 * sin(T * 9.)) + k;
    GL = 4.;
    ST = .8;
}
vec2 map0(vec3 p)
{
    p.xy *= R(.30);
    p = view(p);
    p.y += .04;
    Q = p;
    float c = length(p - vec3(0, .50, 0)) - .47;
    float s = smoothstep(.02, .06, abs(fract(p.y * 5.2) - .5) - .16) *
              smoothstep(.02, .06, abs(fract(atan(p.x, p.z) * 2.2) - .5) - .12);
    vec2 d = vec2((c + .035 * s) * .7, 1);
    d = un(d, vec2(band(p - vec3(0, .46, 0), .475, .050, .024), 1));
    d = un(d, vec2(band(p - vec3(0, .08, 0), .27, .06, .03), 1));
    float t = clamp((.05 - p.y) / 1.1, 0., 1.);
    d = un(d, vec2(max(length(p.xz) - mix(.265, .155, t), max(p.y - .05, -1.06 - p.y)) * .9, 0));
    return un(d, vec2(ell(p - vec3(0, -.25, .24), vec3(.06, .09, .05)), 5));
}
#elif PARADOX_THING == 11 // horn
float B;
void prep()
{
    B = (.05 + .13 * h) * sin(T * 9.) + .12 * k;
    look(-.46, .12);
    LP = back(vec3(0, 0, .5));
    LI = .2 + .6 * h + k;
    GL = 4.;
}
vec2 map0(vec3 p)
{
    p = view(p);
    Q = p;
    vec3 b = p.xzy;
    vec2 d = vec2(cyl(b - vec3(0, -.16, 0), .84, .17, .05), 0);
    d = un(d, vec2(tor(b - vec3(0, .05, 0), .84, .115), 1));
    float r = length(p.xy);
    float co = max(p.z - (-.20 + .24 * r * r * 1.4 + B * (1. - r)), r - .76);
    d.x = max(d.x, -max(r - .76, -p.z - .14));
    d = un(d, vec2(max(abs(co) - .02, r - .76) * .8, 3));
    return un(d, vec2(length(p - vec3(0, 0, -.10 + B)) - .27, 5));
}
#elif PARADOX_THING == 12 // glass
void prep()
{
    look(.15, .06);
    LP = vec3(-.24, .26, -.4);
    LI = .3 + .6 * h + k;
    GL = 4.;
}
float glassy(vec3 p)
{
    p -= vec3(.10 * sin(T * 1.3), .10 * cos(T * 1.6), 0) * (.4 + h);
    p = view(p);
    return ell(p - vec3(-.24, .26, 0), vec3(.60, .60, .16));
}
vec2 map0(vec3 p)
{
    p -= vec3(.10 * sin(T * 1.3), .10 * cos(T * 1.6), 0) * (.4 + h);
    p = view(p);
    Q = p;
    vec3 q = p - vec3(-.24, .26, 0);
    float r = length(q.xy);
    vec2 d = vec2(length(vec2(r - .63, q.z)) - .110, 1);
    d = un(d, vec2(cap(p, vec3(.24, -.22, 0), vec3(.42, -.40, 0), .10), 1));
    d = un(d, vec2(cap(p, vec3(.46, -.44, 0), vec3(.94, -.92, 0), .150), 0));
    return un(d, vec2(length(p - vec3(1.0, -.98, 0)) - .115, 1));
}
#elif PARADOX_THING == 13 // cog
float A;
void prep()
{
    float c = fract(T);
    A = (floor(T) + 1. - exp(-c * 9.) * cos(c * 26.)) * PI / 7.5 + spin * 6.2832 + h * sin(T * 2.);
    look(-.25, .10);
    LP = back(vec3(0, 0, .6));
    LI = .25 + .5 * h + k;
    GL = 4.;
}
vec2 map0(vec3 p)
{
    p = view(p);
    Q = p;
    float l = length(p.xy), t = atan(p.y, p.x) + A;
    float s = fract(t * 15. / 6.2832);
    float g = max(l - .72 - .26 * pow(s, 1.7), abs(p.z) - .13) * .55;
    g = max(g, -(l - .60));
    vec2 d = vec2(g - .01, 1);
    float w = PI * .5, a = mod(t, w) - w * .5;
    d = un(d, vec2(max(abs(sin(a) * l) - .075, max(l - .62, abs(p.z) - .09)) - .01, 1));
    d = un(d, vec2(cyl(p.xzy, .21, .17, .03), 0));
    return un(d, vec2(ell(p - vec3(0, 0, .17), vec3(.13, .13, .09)), 5));
}
#elif PARADOX_THING == 14 // coin
void prep()
{
    look(.0, .10);
    Y += T * .9;
    LP = back(vec3(0, 0, 1.2));
    LI = .2;
    GL = 4.;
}
vec2 map0(vec3 p)
{
    p = view(p);
    Q = p;
    vec3 b = p.xzy;
    float r = length(p.xy);
    vec2 d = vec2(cyl(b, .92, .11, .03), 1);
    d.x = max(d.x, -max(r - .74, .07 - abs(p.z)));
    float c = max(length(p.xy) - .52, .44 - length(p.xy - vec2(.22, .10)));
    return un(d, vec2(max(c, abs(p.z) - .12) * .9, 3));
}
#elif PARADOX_THING == 15 // map
void prep()
{
    look(.0, .16);
    LP = back(vec3(-.5, .5, 1.2));
    LI = .15 + .3 * h + k;
    GL = 2.6;
}
vec2 map0(vec3 p)
{
    p = view(p);
    p.y -= .12;
    vec3 q = p;
    q.xy *= R(.36);
    vec3 g = q;
    g.xz *= R(T * .45 + spin * 12.566);
    Q = g;
    float n = fb(g * 2.2 + vec3(4., T * .05, 0.)) - .5, l = smoothstep(.0, .03, n);
    vec2 d = vec2((length(p) - .64 - .045 * l) * .8, l > .5 ? 1. : 6.);
    d = un(d, vec2(max(band(q.xzy, .84, .035, .016), -(q.x + .25)), 0));
    d = un(d, vec2(cap(q, vec3(0, .66, 0), vec3(0, .90, 0), .035), 1));
    d = un(d, vec2(length(q - vec3(0, .90, 0)) - .06, 5));
    d = un(d, vec2(cap(q, vec3(0, -.66, 0), vec3(0, -.84, 0), .035), 1));
    vec3 s = p + vec3(0, 1.04, 0);
    d = un(d, vec2(cap(p, vec3(.28, -.76, 0), vec3(.0, -1.0, 0), .045), 1));
    return un(d, vec2(cyl(s + vec3(0, .05, 0), .42, .06, .03), 0));
}
#elif PARADOX_THING == 16 // face
void prep()
{
    look(-.10, .05);
    Y += .30 * sin(T * .8);
    LP = back(vec3(0, .2, .8));
    LI = .2 + .5 * h + k;
    GL = 4.;
}
vec2 map0(vec3 p)
{
    p = view(p);
    p *= 1.02;
    Q = p;
    vec2 e = p.xy * vec2(1.26, 1.);
    float l = length(e), a = atan(p.y, p.x);
    vec2 d = vec2(max(l - .92, abs(p.z) - .05), 6);
    d = un(d, vec2((length(vec2(l - .94, p.z)) - .085 - .014 * sin(a * 30.)) * .75, 1));
    d = un(d, vec2(max(length(vec2(l - .80, p.z - .06)) - .022, 0.), 1));
    vec3 q = p - vec3(.0, .16, .06);
    float f = ell(q, vec3(.235, .30, .15));
    f = smin(f, ell(q - vec3(-.215, -.06, 0), vec3(.075, .05, .08)), .09);
    f = smin(f, ell(q - vec3(.10, .17, -.01), vec3(.275, .235, .15)), .05);
    f = smin(f, ell(q - vec3(.37, .16, -.01), vec3(.135, .15, .11)), .04);
    f = smin(f, cap(q, vec3(.05, -.24, 0), vec3(.08, -.46, 0), .10), .09);
    f = smin(f, max(ell(q - vec3(.02, -.80, 0), vec3(.50, .32, .13)), l - .80), .08);
    d = un(d, vec2(f * .9, 3));
    d = un(d, vec2(length(p - vec3(0, 1.10, 0)) - .09, 5));
    return d;
}
#elif PARADOX_THING == 17 // mask
float A;
void prep()
{
    look(.10, .10);
    Y += T * .35 + spin * 6.2832;
    A = .44 * smoothstep(.1, 1., h);
    LP = back(vec3(0, .05 + A * .4, 0));
    LI = .25 + 1.2 * h + k;
    GL = 4.;
}
vec2 map0(vec3 p)
{
    p = view(p);
    p.y -= .10 - A * .4;
    p *= 1.02;
    vec3 a = p - vec3(0, A, 0);
    bool up = p.y > A * .5 + .02;
    vec3 q = up ? a : p;
    Q = q;
    float e = ell(q, vec3(.60, q.y > 0. ? .88 : .74, .60));
    float t = atan(q.x, q.z), w = min(abs(sin(t * 4. + q.y * 2.6)), abs(sin(t * 4. - q.y * 2.6)));
    float s = max(abs(e + .03) - .03, up ? .02 - q.y : q.y - .02);
    vec2 d = vec2(s - (w < .085 ? .012 : 0.), w < .085 ? 1. : 9.);
    d = un(d, vec2(band(a - vec3(0, .04, 0), .605, .030, .018), 1));
    d = un(d, vec2(band(p + vec3(0, .02, 0), .605, .030, .018), 1));
    d.x *= .8;
    d = un(d, vec2(length(a - vec3(0, .90, 0)) - .075, 5));
    d = un(d, vec2(length(p - vec3(0, .10 + A * .4, 0)) - .10 - .16 * h, 2));
    d = un(d, vec2(tor(p + vec3(0, .86, 0), .30, .050), 1));
    float g = mod(t + PI / 3., 2. * PI / 3.) - PI / 3.;
    vec3 l = vec3(sin(g), 0, cos(g)) * length(q.xz);
    l.y = p.y;
    return un(d, vec2(cap(l, vec3(0, -.62, .40), vec3(0, -1.0, .52), .040), 1));
}
#elif PARADOX_THING == 18 // song
float A;
void prep()
{
    A = (.34 + .22 * h) * sin(T * (3.4));
    look(-.30, .10);
    LP = back(vec3(0, -.4, .6));
    LI = .25 + .5 * h + k;
    GL = 4.;
}
vec2 map0(vec3 p)
{
    p = view(p);
    p.y += .04;
    Q = p;
    float t = (p.y + .95) / 1.8;
    vec3 v = abs(p);
    float b = max(max(v.x, v.z) - mix(.62, .22, t), max(-.95 - p.y, p.y - .80)) * .88;
    vec2 d = vec2(b - .02, 0);
    float f = max(max(v.x - mix(.44, .13, t), abs(p.z - mix(.62, .22, t)) - .030), max(-.62 - p.y, p.y - .66));
    d = un(d, vec2(f, 3));
    d = un(d, vec2(box(p + vec3(0, .98, 0), vec3(.70, .06, .70), .02), 1));
    d = un(d, vec2(box(p - vec3(0, .83, 0), vec3(.24, .04, .24), .02), 1));
    vec3 q = p - vec3(0, -.62, .60);
    q.yz *= R(-.21);
    q.xy *= R(A);
    d = un(d, vec2(cap(q, vec3(0), vec3(0, 1.62, 0), .026), 1));
    d = un(d, vec2(box(q - vec3(0, 1.02, 0), vec3(.12, .10, .06), .03), 5));
    return un(d, vec2(length(q) - .075, 1));
}
#elif PARADOX_THING == 19 // seek
float A;
void prep()
{
    look(-.55, .10);
    A = .14 + .26 * h + .02 * sin(T * 1.5);
    LP = back(vec3(-.95 - A, .62 + A * .4, 0));
    LI = .4 + 1.6 * h + k;
    GL = 5.;
}
vec2 map0(vec3 p)
{
    p = view(p);
    p *= 1.05;
    Q = p;
    vec3 q = p - vec3(.10, .16, 0);
    q.xy *= R(1.18);
    vec2 d = vec2(cyl(q - vec3(0, A * 1.6 + .12, 0), .30, .34, .03), 0);
    d = un(d, vec2(band(q - vec3(0, A * 1.6 + .44, 0), .305, .05, .022), 1));
    d = un(d, vec2(cyl(q - vec3(0, A * .5 - .22, 0), .235, .36, .02), 1));
    d = un(d, vec2(cyl(q - vec3(0, -.62 - A * .4, 0), .175, .30, .02), 0));
    d = un(d, vec2(band(q - vec3(0, -.92 - A * .4, 0), .19, .045, .025), 1));
    d = un(d, vec2(ell(q - vec3(0, A * 1.6 + .47, 0), vec3(.27, .06, .27)), 2));
    d = un(d, vec2(length(p - vec3(.10, -.10, 0)) - .13, 1));
    for (int i = 0; i < 3; i++)
    {
        float a = float(i) * 2.094 + .5;
        d = un(d, vec2(cap(p, vec3(.10, -.12, 0), vec3(.10 + cos(a) * .52, -1.08, sin(a) * .52), .040), 1));
    }
    return d;
}
#elif PARADOX_THING == 20 // gem
void prep()
{
    look(.0, .30);
    Y += T * .5 + 6.2832 * spin;
    LP = vec3(-.2, .3, .4);
    LI = .15 + .4 * h + k;
    GL = 4.5;
}
vec2 map0(vec3 p)
{
    p = view(p);
    p *= .98;
    p.y += .12;
    Q = p;
    float a = atan(p.x, p.z), s = PI / 4.;
    float b = mod(a + s * .5, s) - s * .5, l = length(p.xz);
    vec3 q = vec3(sin(b) * l, p.y, cos(b) * l);
    float c = mod(a, s) - s * .5;
    vec3 w = vec3(sin(c) * l, p.y, cos(c) * l);
    float d = max(dot(q, normalize(vec3(0, .80, .60))) - .655, q.z - .92);
    d = max(d, dot(w, normalize(vec3(0, .52, .85))) - .80);
    d = max(d, dot(q, normalize(vec3(0, -.70, .71))) - .665);
    d = max(d, dot(w, normalize(vec3(0, -.76, .65))) - .655);
    d = max(d, p.y - .40);
    return vec2(d, 8);
}
#elif PARADOX_THING == 21 // build
float A;
void prep()
{
    float c = fract(T * .36);
    A = mix(.20 + .05 * sin(T * 1.3), .42 * smoothstep(.0, .35, c) * (1. - smoothstep(.55, .66, c)), h);
    look(-.34, .12);
    LP = back(vec3(0, -.2, -.2));
    LI = .8 + .8 * h + k;
    GL = 3.;
}
vec2 map0(vec3 p)
{
    p = view(p);
    p.y += .12;
    Q = p;
    vec2 d = vec2(9, 3);
    vec3 v = vec3(abs(p.x), p.yz);
    for (int i = 0; i < 2; i++)
    {
        vec3 q = v - vec3(.66, -.68 + .40 * float(i), 0);
        d = un(d, vec2(box(q, vec3(.215, .185, .27), .03), 3));
    }
    float r = length(v.xy), t = atan(v.x, v.y);
    for (int i = 0; i < 2; i++)
    {
        float c = 1.22 - .56 * float(i), a = t - c;
        vec2 e = vec2(sin(a) * r, cos(a) * r - .67);
        if (p.y > -.05) d = un(d, vec2(box(vec3(e, p.z), vec3(.165, .215, .27), .03), 3));
    }
    vec3 q = p - vec3(0, .70 + A, 0);
    float kx = box(q, vec3(.165 + .10 * q.y, .275, .31), .03) * .9;
    if (kx < d.x)
    {
        d = vec2(kx, 6);
        Q = q;
    }
    d = un(
        d,
        vec2(max(box(q, vec3(.185 + .10 * q.y, .295, .29), .03), -box(q, vec3(.13 + .10 * q.y, .235, .6), .02)) * .9,
             1));
    d = un(d, vec2(length(q - vec3(0, 0, .31)) - .075, 5));
    return un(d, vec2(box(p + vec3(0, .93, 0), vec3(1.02, .06, .40), .02), 0));
}
#elif PARADOX_THING == 22 // gear
float A;
void prep()
{
    A = 1.5 * sin(T * 4.2);
    look(-.34, .24);
    LP = back(vec3(0, 0, .45));
    LI = .35 + .6 * h + k;
    GL = 4.;
}
vec2 map0(vec3 p)
{
    p = view(p);
    p *= 1.02;
    Q = p;
    vec3 q = p;
    q.xy *= R(A);
    float l = length(q.xy), t = atan(q.y, q.x);
    vec2 d = vec2(max(abs(l - .90) - .060, abs(q.z) - .080) - .015, 1);
    float s = 2. * PI / 3., a = mod(t + s * .5, s) - s * .5;
    d = un(d, vec2(max(abs(sin(a) * l) - .055, max(max(l - .88, abs(q.z) - .045), -cos(a))) - .012, 1));
    float w = PI / 7., b = mod(t, w) - w * .5;
    d = un(d, vec2(length(vec3(cos(b) * l - 1.02, sin(b) * l, q.z)) - .062, 0));
    float tp = atan(p.y, p.x) + A * .35, n = l / .095 - tp / 6.2832;
    float sp = max((abs(fract(n) - .5) * .095 - .012), max(abs(p.z - .13) - .035, max(l - .56, .17 - l)));
    d = un(d, vec2(sp * .6, 0));
    d = un(d, vec2(cyl(p.xzy - vec3(0, .02, 0), .16, .17, .03), 1));
    return un(d, vec2(ell(p - vec3(0, 0, .20), vec3(.105, .105, .07)), 5));
}
#endif
#if PARADOX_THING != 3 && PARADOX_THING != 12
float glassy(vec3 p) { return 9.; }

#endif

vec3 env(vec3 r)
{
    float y = r.y;
    vec3 c = mix(vec3(.17, .12, .36), vec3(.78, .76, .95), smoothstep(-.6, .8, y));
    c += vec3(1.05, .42, .72) * exp(-pow((y + .12) / .18, 2.)) * .26;
    c += vec3(1.05, 1.05, 1.10) * smoothstep(.40, .54, y) * smoothstep(.99, .86, y) *
         smoothstep(.72, .34, abs(r.x + .22));
    c += vec3(.35, .62, 1.10) * smoothstep(.52, .70, r.x) * smoothstep(.97, .82, r.x) * smoothstep(-.7, .1, y) * .55;
    return c;
}
vec3 prism(float t) { return vec3(.80, .74, .94) + vec3(.24, .24, .16) * cos(6.2832 * (t + vec3(0., .36, .66))); }
/* angular plates that fit into each other: x how near the seam, y which plate */
vec2 plates(vec3 p)
{
    vec3 i0 = floor(p - .5);
    float a = 9., b = 9., w = 0.;
    for (int k = 0; k < 8; k++)
    {
        vec3 i = i0 + vec3(k & 1, (k >> 1) & 1, k >> 2);
        vec3 v = i + .5 + .62 * (vec3(h3(i), h3(i + 7.1), h3(i + 3.3)) - .5) - p;
        float d = dot(v, v);
        if (d < a)
        {
            b = a;
            a = d;
            w = h3(i + 1.9);
        }
        else if (d < b) b = d;
    }
    return vec2(sqrt(b) - sqrt(a), w);
}
/* every plate is its own piece of the painted crystal, lit from inside */
vec3 crystal(vec3 q, vec3 n, vec3 rd, float s, float deep)
{
    vec2 w = plates(q * s);
    float g = w.y;
    vec3 r3 = vec3(h3(vec3(g * 91.)), h3(vec3(g * 57.)), h3(vec3(g * 23.))) - .5;
    vec3 N = normalize(n + r3 * .50);
    vec3 e1 = normalize(r3 + vec3(.02, .9, .3)), e2 = normalize(cross(e1, vec3(.4, .1, .9) + r3));
    vec3 k = mosaic(vec2(dot(q, e1), dot(q, e2)) * .21 + r3.xy * 7., 1.2).rgb;
    k = mix(k, mosaic(vec2(dot(q, e2), dot(q, e1)) * .52 + r3.zx * 5., 1.).rgb, .35);
    float nl = max(dot(N, normalize(vec3(-.55, .80, .70))), 0.), f = max(dot(N, -rd), 0.), fr = pow(1. - f, 3.);
    vec3 p = prism(g * .9 + T * .05 + dot(q, vec3(.5, .35, .2)) + fr * .8);
    vec3 c = k * mix(vec3(1.), p * 1.12, .80) * (.54 + .66 * nl) * mix(1., deep, .30);
    c = mix(c, c * vec3(.62, .50, .95), smoothstep(.25, .95, 1. - f) * .62);
    c += p * pow(f, 1.6) * (.05 + .03 * sin(T * 1.3 + g * 30.));
    c += env(reflect(rd, N)) * (.07 + .55 * fr);
    c *= mix(.84, 1., smoothstep(.0, .07, w.x));
    return c + vec3(1., .95, 1.) * smoothstep(.05, .0, w.x) * (.10 + .6 * pow(h3(floor(q * 3.) + floor(T * .7)), 6.));
}
vec3 lit_(vec3 p)
{
    vec3 a = LC;
    return a;
}
vec3 surf(vec3 p, vec3 n, vec3 rd, float id, vec3 q, float ao)
{
    vec3 L = normalize(vec3(-.55, .80, .70)), lc = lit_(p);
    if (id > 1.5 && id < 2.5)
    {
        float f = fb(q * 5. + vec3(0, -T * .9, 0));
        return lc * (1.05 + .75 * f) + vec3(.55, .42, .25) * smoothstep(.45, .8, f) +
               .18 * step(.80, h3(floor(q * 46.) + floor(T * 6.)));
    }
    vec3 li = LP - p;
    float ld = dot(li, li), ll = LI * max(dot(n, normalize(li)) + .25, 0.) / (.10 + ld * 2.6);
    float nl = max(dot(n, L), 0.), fr = pow(clamp(1. - max(dot(n, -rd), 0.), 0., 1.), 4.);
    vec3 r = reflect(rd, n), e = env(r), c;
    if (id < .5) c = crystal(q, n, rd, 3.0, .80);
    else if (id < 1.5)
    { /* brushed bronze */
        float ge = dot(e, vec3(.34, .50, .16)), br_ = n3(q * vec3(60., 9., 60.));
        c = vec3(.80, .57, .47) * (.24 + .76 * nl) + ge * vec3(1., .76, .60) * .62 + ge * ge * vec3(.45, .36, .34) +
            fr * vec3(1., .82, .90) * .50;
        c *= .86 + .22 * br_;
    }
    else if (id < 3.5)
    { /* sea stone */
        c = vec3(.96, .93, 1.) * (.26 + .78 * nl) + e * .10 + fr * vec3(.75, .55, 1.) * .45;
        c *= .84 + .24 * fb(q * 6.);
    }
    else if (id < 4.5)
    { /* a letter */
        float w = smoothstep(.32, .44, abs(fract(q.y * 8.5) - .5)) * step(abs(q.x), .60);
        c = vec3(.90, .93, .82) * (.26 + .80 * nl) - w * vec3(.45, .36, .36) * .5;
        c += lc * .10 * h;
    }
    else if (id < 5.5)
    { /* the last warm light of now */
        float f = n3(q * 4. + n * 1.5);
        c = vec3(.92, .26, .50) * (.38 + .85 * nl) +
            vec3(1.20, .50, .62) * pow(max(dot(n, -rd), 0.), 3.) * (.45 + .5 * f) + e * vec3(1., .7, .5) * (.15 + fr);
    }
    else if (id < 6.5) c = crystal(q, n, rd, 2.4, 1.20);
    else if (id < 8.5)
    { /* brilliant */
        float t = dot(n, vec3(3.1, 4.7, 2.3)) + T * .35 + h;
        vec3 w = .5 + .5 * cos(6.2832 * (t + vec3(0., .33, .67)));
        vec3 r2 = refract(rd, n, .55);
        vec3 f = env(normalize(r2 + n * .6 * sin(q.zxy * 9.)));
        c = f * .95 + w * w * .34 * (.35 + h) + e * (.20 + fr) + vec3(.02, .035, .08);
    }
    else if (id < 9.5)
    { /* the egg changes its coat */
        vec3 w = .5 + .5 * cos(6.2832 * (T * .05 + vec3(.62, .38, .10)));
        float a = atan(q.x, q.z), s = .5 + .5 * cos(a * 36. + 3. * sin(q.y * 18.));
        w = mix(prism(T * .08 + q.y * .5), w * w * vec3(.35, .65, .75), .35);
        c = w * (.14 + .85 * nl) * (.60 + .6 * s) + w * .10 + e * (.12 + .8 * fr);
    }
    else
    { /* moon */
        float f = fb(q * 3.4), cr = smoothstep(.50, .58, n3(q * 4.6 + 3.));
        c = vec3(.84, .85, .92) * (.10 + .95 * nl) * (.62 + .42 * f) * (1. - .34 * cr) + e * .05;
    }
    c += ll * lc * (id < .5 ? .30 : id < 1.5 ? .44 : .36);
    c += k * vec3(.80, .55, 1.) * .40;
    c *= mix(.32, 1., ao);
    /* this slice has not left the old age yet: bronze gone green */ if (AGE < -.5)
    {
        float f = fb(q * 5.), g = smoothstep(.42, .62, f + .18 * (1. - ao));
        vec3 z =
            vec3(1.02, .76, .66) * (.34 + .74 * nl) + e * vec3(1.05, .78, .70) * .55 + fr * vec3(1., .74, .80) * .4;
        c = mix(z, vec3(.84, .79, .98) * (.34 + .72 * nl), g * .62) * mix(.52, 1., ao) + ll * vec3(1., .5, .2) * .20;
    }
    /* and this one is already only a memory of its shape */ if (AGE > .5)
    {
        float s = .5 + .5 * sin(p.y * 58. - T0 * 5.);
        float r = pow(clamp(1. - max(dot(n, -rd), 0.), 0., 1.), 1.6);
        c = vec3(.60, .55, .90) + vec3(.62, .50, .42) * (r * 1.05 + .12 * s) +
            vec3(.45, .70, .45) * pow(s, 8.) * .35 + lc * .05;
    }
    return c;
}
vec2 map(vec3 p)
{
    vec2 d = map0(p);
    if (br > .004) d.x = max(d.x, .012 + .020 * br - PD);
    return d;
}

#if PARADOX_THING == 5 // lens
void extra(inout vec3 c, float a, inout vec3 g)
{
    vec2 v = u * 1.5 - vec2(-.72, -.36);
    float s = smoothstep(.0, -.12, v.x), w = abs(v.y) / (.10 - v.x * .42);
    g += (lit_(vec3(0)) * .75 + .2) * s * exp(-w * w * 2.6) * smoothstep(-.95, -.05, v.x) * (.10 + .75 * h) *
         (.75 + .25 * sin(T * 26.));
}
#else
void extra(inout vec3 c, float a, inout vec3 g) {}
#endif
void main()
{
    T = T0;
    prep();
    vec3 ro = vec3(0, 0, 5.), rd = normalize(vec3(u * .30, -1.));
    float t = 3.2, dm = 9., tm = t, g = 0.;
    vec2 d = vec2(1.);
    bool hit = false;
    for (int i = 0; i < 84; i++)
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
        float s = max(min(d.x * ST, br > .004 ? PD + .035 : 9.), .006);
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
        float ag = AGE, tt = T;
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
        AGE = ag;
        T = tt;
        c = surf(p, n, rd, d.y, q, ao);
        c = c / (1. + .14 * max(c.r, max(c.g, c.b)));
    }
    /* clear glass in front of whatever is inside */
    float tg = 3.2;
    bool gh = false;
    for (int i = zz; i < 34; i++)
    {
        float q = glassy(ro + rd * tg);
        if (q < .003)
        {
            gh = true;
            break;
        }
        tg += max(q * .8, .008);
        if (tg > (hit ? t : 6.6)) break;
    }
    if (gh && (!hit || tg < t))
    {
        vec3 p = ro + rd * tg, n = normalize(vec3(glassy(p + vec3(.004, 0, 0)) - glassy(p - vec3(.004, 0, 0)),
                                                  glassy(p + vec3(0, .004, 0)) - glassy(p - vec3(0, .004, 0)),
                                                  glassy(p + vec3(0, 0, .004)) - glassy(p - vec3(0, 0, .004))));
        float fr = pow(clamp(1. - max(dot(n, -rd), 0.), 0., 1.), 2.2);
        vec3 e = env(reflect(rd, n));
        float w = clamp(.26 + .95 * fr, 0., 1.);
        c = c * (1. - .35 * fr) * (hit ? 1. : a) + e * (.22 + 1.1 * fr) + vec3(.16, .62, .58) * (fr * .95 + .05) +
            lit_(p) * .05 * LI;
        a = max(a, w);
    }
    vec3 gl = g * lit_(vec3(0)) * LI * .42;
    extra(c, a, gl);
    float ed = smoothstep(1., .80, max(abs(u.x), abs(u.y)));
    frag_color = vec4(min(c, vec3(1.7)) * a + gl * ed, a);
}

#endif
