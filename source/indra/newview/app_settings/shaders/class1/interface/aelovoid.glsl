/**
 * @file class1/interface/aelovoid.glsl
 * Void: the viewer's picture is a pane of glass and space is behind it. Every
 * part of that picture but the living tools (aelovoidthing.glsl).
 *
 * Lengths are units of the interface, counted from the top left. Meshes, shards
 * and tendrils come in as textures, so no part needs a vertex buffer.
 *
 * SPDX-License-Identifier: LGPL-2.1-only
 */

/*[EXTRA_CODE_HERE]*/

#define KIND_CLOUDS 1 // the slow clouds of space, at half size
#define KIND_STARS 2  // the clouds with sharp stars on them
#define KIND_SPRITE 3 // a painting, whole or in pieces; also soft light and soft shade
#define KIND_EYE 4    // something that has noticed you
#define KIND_PUT 5    // a living tool out of its cell, turned, stretched or faint
#define KIND_GLASS 6  // the shards of the world
#define KIND_LIMB 7   // tendrils
#define KIND_COPY 8   // one picture onto another
#define KIND_MASK 9   // who in the picture is you
#define KIND_PERSON 10 // you, over everything
#define KIND_CLEAN 11 // the world without you, for the pieces that fly
#define KIND_GROUND 12 // the last ground there is

uniform vec4 uView; // the part of the interface that shows the world: left, top, width, height
uniform vec4 uSize; // the interface: width, height, how much larger than the plan, seconds
uniform vec2 uHead; // where you look from, -1 to 1

vec4 place(vec2 s) { return vec4((s.x - uView.x) / uView.z * 2. - 1., 1. - (s.y - uView.y) / uView.w * 2., 0, 1); }
// A place of the interface on a picture of the world.
vec2 seen(vec2 s) { return vec2((s.x - uView.x) / uView.z, 1. - (s.y - uView.y) / uView.w); }
#ifdef VERTEX_SHADER
vec2 whole() { return vec2((gl_VertexID << 1) & 2, gl_VertexID & 2); }
#endif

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

// ---------------------------------------------------------------- space itself
#if VOID_KIND == KIND_CLOUDS || VOID_KIND == KIND_STARS
#ifdef VERTEX_SHADER
out vec2 u;
void main()
{
    vec2 p = whole();
    u = uView.xy + vec2(p.x, 1. - p.y) * uView.zw;
    gl_Position = vec4(p * 2. - 1., 0, 1);
}
#else
in vec2 u;
out vec4 frag_color;
uniform sampler2D diffuseRect; // clouds: the painting. stars: the clouds
uniform vec4 uSpace;           // where the painting lies on its sheet
#if VOID_KIND == KIND_CLOUDS
void main()
{
    float T = uSize.w;
    vec2 q = (u - uSize.xy * .5) / uSize.z, z = q / 1.10 + uHead * vec2(-34, -20);
    // The dead star turns everything around it, slowly and for ever.
    vec2 b = vec2(-346, -37), v = z - b;
    float r = length(v), w = exp(-max(r - 108., 0.) / 120.), a = fract(T * .018), g = fract(T * .018 + .5);
    vec3 c = vec3(0);
    for (int i = 0; i < 2; i++)
    {
        float f = i == 0 ? a : g, k = 1. - abs(2. * f - 1.), t = (f - .5) * .9 * w;
        vec2 s = mat2(cos(t), -sin(t), sin(t), cos(t)) * v + b;
        s += (vec2(fbm(s * .006 + T * .012), fbm(s * .006 + 9. - T * .010)) - .47) * 26. * (1. - w) *
             smoothstep(110., 190., r);
        vec2 at = clamp(s / vec2(1598., 899.) + .5, .004, .996);
        c += k * texture(diffuseRect, uSpace.xy + vec2(at.x, 1. - at.y) * uSpace.zw).rgb;
    }
    c = pow(c, vec3(1.30)) * 1.26;
    float l = dot(c, vec3(.3, .5, .2));
    float bolt = pow(vn(vec2(T * 2.3, 4.)), 9.) * step(.72, vn(vec2(T * .21, 8.)));
    c += c * bolt * 7. * smoothstep(260., 20., length(z - vec2(210, -40)));
    float hole = smoothstep(113., 109., r) * (1. - smoothstep(.1, .35, l));
    c *= 1. - hole;
    frag_color = vec4(c / 1.6, 1. - hole);
}
#else
vec3 stars(vec2 q, float s, float n)
{
    vec2 c = floor(q / s), f = fract(q / s) - .5;
    float r = h1(c + n);
    if (r < .80) return vec3(0);
    vec2 k = vec2(h1(c + n + 3.1), h1(c + n + 7.7)) - .5;
    float d = length(f - k * .8) * s, b = (r - .80) / .20;
    b *= b * b;
    float tw = .75 + .25 * sin(uSize.w * (1. + 3. * h1(c + 9.)) + r * 90.);
    return mix(vec3(.72, .76, 1.), vec3(1., .80, .84), h1(c + n + 5.)) * b * tw *
           (1.3 * exp(-d * d / (.35 + .9 * b)) + .16 * b * exp(-d / (1.6 + 3. * b)));
}
void main()
{
    vec2 q = u - uSize.xy * .5;
    vec4 a = texture(diffuseRect, seen(u));
    float l = dot(a.rgb, vec3(.3, .5, .2));
    vec3 c = a.rgb * 1.6;
    c += (stars(q + uHead * vec2(-52, -30), 46., 1.) * (1. - smoothstep(.02, .26, l * 1.6) * .8) +
          stars(q + uHead * vec2(-84, -48), 94., 2.) * 1.5 + .6 * stars(q + uHead * vec2(-40, -24), 21., 3.)) * a.a;
    frag_color = vec4(c, 1);
}
#endif
#endif

// ---------------------------------------------------------------- paintings
#elif VOID_KIND == KIND_SPRITE || VOID_KIND == KIND_EYE
#ifdef VERTEX_SHADER
uniform sampler2D noiseMap; // the mesh: two texels a corner
uniform vec4 uAt;           // x y w h
uniform vec4 uHow;          // turn, broken, seconds, side
uniform vec2 uBend;
out vec2 u;
out float e, bk;
void main()
{
    int id = gl_VertexID * 2;
    vec4 a = texelFetch(noiseMap, ivec2(id & 1023, id >> 10), 0);
    vec4 b4 = texelFetch(noiseMap, ivec2((id + 1) & 1023, (id + 1) >> 10), 0);
    vec3 p = a.xyz, r = b4.yzw;
    vec2 c = vec2(a.w, b4.x), away = normalize(vec2(uHow.w, -.55));
    float b = uHow.y * smoothstep(-.30, .50, dot(c, away) + .10 * sin(uHow.z * .7 + r.x * 6.));
    float t = (r.z - .5) * 2.6 * b, s = 1. - .32 * b * r.y;
    vec2 q = mat2(cos(t), sin(t), -sin(t), cos(t)) * (p.xy - c) * s;
    q += c + b * (away * (.10 + .42 * r.x) + (r.yz - .5) * .34 +
                  .035 * vec2(sin(uHow.z * .9 + r.x * 9.), cos(uHow.z * .8 + r.y * 9.)));
    u = p.xy + .5;
    e = p.z;
    bk = b;
    vec2 z = q * uAt.zw;
    float w = q.x + .5, n = uHow.x;
    z.y += uBend.x * w * w * sin(uBend.y - w * 3.6) + uBend.x * .10 * sin(uBend.y);
    gl_Position = place(mat2(cos(n), sin(n), -sin(n), cos(n)) * z + uAt.xy);
}
#else
in vec2 u;
in float e, bk;
out vec4 frag_color;
uniform sampler2D diffuseRect; // the sheet
uniform vec4 uCut;             // where the painting lies on it: left, bottom, width, height
vec4 paint(vec4 cut, vec2 p) { return texture(diffuseRect, cut.xy + vec2(p.x, 1. - p.y) * cut.zw); }
#if VOID_KIND == KIND_SPRITE
uniform vec4 uTint;
uniform float uWide, uMode;
void main()
{
    if (uMode > .5)
    {
        float r = length(u - .5) * 2., g = pow(max(1. - r, 0.), 2.2);
        frag_color = vec4(uTint.rgb * g * uTint.a, uMode > 1.5 ? g * uTint.a : 0.);
        return;
    }
    vec4 c = paint(uCut, u);
    c.rgb *= c.a;
    if (bk > .02) c.rgb += c.a * bk * vec3(1.1, .85, 1.35) * exp(-e * uWide / 1.3);
    frag_color = vec4(c.rgb * uTint.rgb, c.a) * uTint.a;
}
#else
uniform vec4 uShut; // the same eye with its lids closed
uniform vec4 uLook; // gaze x y, open, wide
uniform float uPower;
void main()
{
    float T = uSize.w, op = uLook.z;
    vec2 a = vec2(1.778, 1.), c = vec2(.4975, .478), d = (u - c) * a;
    float lid = (u.x - .4965) / .352, k = max(1. - lid * lid, 0.);
    float top = .500 - .288 * pow(k, .80), bot = .500 + .246 * pow(k, .92), mid = .689 - .115 * lid * lid;
    float yt = mix(mid, top, op), yb = mix(mid, bot, op), w = .012;
    float m = smoothstep(yt - w, yt + w, u.y) * smoothstep(yb + w, yb - w, u.y) * step(.0001, k);
    float r = length(d);
    vec2 g = uLook.xy * vec2(.060, .030) * smoothstep(.44, .16, r), q = u - g, dd = (q - c) * a;
    float rr = length(dd), pw = mix(1., uLook.w, smoothstep(.285, .10, rr));
    q = c + dd / a / pw;
    vec3 ball = paint(uCut, clamp(q, .003, .997)).rgb;
    ball *= 1. + .10 * sin(T * 1.7 + rr * 40.) * smoothstep(.29, .12, rr);
    vec3 skin = mix(paint(uShut, clamp(u, .003, .997)).rgb, paint(uCut, clamp(u, .003, .997)).rgb, smoothstep(.86, 1., op));
    vec3 x = mix(skin, ball, m);
    x += vec3(.9, .45, .8) * .35 * exp(-abs(u.y - yt) / .006) * m * (1. - op * .6);
    vec2 f = abs(u - .5) * 2.;
    float fe = smoothstep(1., .55, f.x) * smoothstep(1., .50, f.y), l = max(x.r, max(x.g, x.b));
    float al = fe * smoothstep(.0, .05, l + .35 * smoothstep(1., .3, length(f))) * uPower;
    frag_color = vec4(x * fe * uPower, al);
}
#endif
#endif

// ---------------------------------------------------------------- a living tool out of its cell
#elif VOID_KIND == KIND_PUT
#ifdef VERTEX_SHADER
uniform vec4 uAt, uHow; // x y w h; the stretch's direction, the turn before it, along, across
uniform vec4 uCut;
out vec2 t;
void main()
{
    vec2 p = vec2(gl_VertexID & 1, (gl_VertexID >> 1) & 1), q = (p - .5) * uAt.zw;
    float c = cos(uHow.y), s = sin(uHow.y);
    q = mat2(c, s, -s, c) * q * uHow.zw;
    c = cos(uHow.x);
    s = sin(uHow.x);
    t = uCut.xy + vec2(p.x, 1. - p.y) * uCut.zw;
    gl_Position = place(mat2(c, s, -s, c) * q + uAt.xy);
}
#else
in vec2 t;
out vec4 frag_color;
uniform sampler2D diffuseRect;
uniform vec4 uTint;
void main()
{
    vec4 c = texture(diffuseRect, t);
    frag_color = vec4(c.rgb * uTint.rgb, c.a) * uTint.a;
}
#endif

// ---------------------------------------------------------------- the shards of the world
#elif VOID_KIND == KIND_GLASS
#ifdef VERTEX_SHADER
uniform sampler2D noiseMap; // the mesh: two texels a corner
uniform sampler2D lightMap; // the shards: four rows, one column each
uniform vec4 uEye;          // where the pane is seen from: x y, how far, and how deep it all goes
uniform vec4 uPull;         // the hole: x y, how hard it pulls the picture, how far that reaches
out vec2 u, e;
out vec3 N;
out float side;
flat out vec4 B, C, D;
flat out vec2 n;
flat out float wall;
void main()
{
    int id = gl_VertexID * 2;
    vec4 p = texelFetch(noiseMap, ivec2(id & 1023, id >> 10), 0);
    vec4 q = texelFetch(noiseMap, ivec2((id + 1) & 1023, (id + 1) >> 10), 0);
    int i = int(q.z + .5);
    vec4 A = texelFetch(lightMap, ivec2(i, 0), 0);
    B = texelFetch(lightMap, ivec2(i, 1), 0);
    C = texelFetch(lightMap, ivec2(i, 2), 0);
    D = texelFetch(lightMap, ivec2(i, 3), 0);
    // A piece that lies still overlaps its neighbours a little, so nothing shows between them.
    vec2 flat_ = p.xy;
    if (q.w < .5 && C.z < .02 && dot(p.xy, p.xy) > .01) flat_ += q.xy * .45;
    vec3 l = vec3(flat_, -p.z * C.x) * A.w, k = vec3(0, 0, 1);
    float an = length(B.xyz);
    N = q.w > .5 ? vec3(q.xy, 0) : vec3(0, 0, 1);
    if (an > 1e-4)
    {
        k = B.xyz / an;
        float c = cos(an), s = sin(an);
        l = l * c + cross(k, l) * s + k * dot(k, l) * (1. - c);
        N = N * c + cross(k, N) * s + k * dot(k, N) * (1. - c);
    }
    vec3 w = l + vec3(D.xy, 0) + A.xyz;
    vec2 s = uEye.xy + (w.xy - uEye.xy) * uEye.z / (uEye.z - w.z);
    // The hole drags the whole picture round itself.
    vec2 hd = s - uPull.xy;
    float pk = uPull.z * exp(-length(hd) / uPull.w), pa = pk * 1.1;
    s = uPull.xy + mat2(cos(pa), sin(pa), -sin(pa), cos(pa)) * hd * (1. - .74 * pk);
    u = D.xy + flat_;
    e = vec2(p.w, p.z);
    n = q.xy;
    wall = q.w;
    side = p.z;
    gl_Position = place(s);
    gl_Position.z = -w.z / uEye.w;
}
#else
in vec2 u, e;
in vec3 N;
in float side;
flat in vec4 B, C, D; // B.w crack, C thickness, light, how loose, heat; D.z seed, D.w glow of the void on it
flat in vec2 n;
flat in float wall;
out vec4 frag_color;
uniform sampler2D diffuseRect;  // the world, this moment
uniform sampler2D specularRect; // the world without you, or as it was when it was swallowed
uniform float uFlash, uClean;
vec3 look(vec2 p)
{
    vec2 at = clamp(seen(p), .0005, .9995);
    return C.z * uClean > .03 ? texture(specularRect, at).rgb : texture(diffuseRect, at).rgb;
}
void main()
{
    float loose = C.z, sd = D.z;
    if (wall < .5 && (u.x < uView.x || u.y < uView.y || u.x > uView.x + uView.z || u.y > uView.y + uView.w)) discard;
    if (wall < .5 && loose < .004 && B.w < .004 && D.w < .004 && C.w < .004)
    {
        frag_color = vec4(texture(diffuseRect, seen(u)).rgb * C.y + uFlash * vec3(.8, .7, 1.), 1);
        return;
    }
    vec3 L = normalize(vec3(-.45, -.72, .60)), c;
    if (wall < .5)
    {
        float bev = (1. - smoothstep(0., 7.5, e.x)) * loose;
        vec2 r = N.xy * 17. * loose + n * bev * 15.;
        if (loose > .01)
        {
            float s = .10 + .5 * bev;
            c = vec3(look(u + r * (1. - s)).r, look(u + r).g, look(u + r * (1. + s)).b);
        }
        else c = look(u);
        float lit = dot(normalize(N), L);
        c *= mix(1., .62 + .62 * max(lit + .25, 0.), loose);
        c = mix(c, c * vec3(.62, .60, .86) + vec3(.030, .012, .075), D.w * .85);
        c += vec3(.95, .92, 1.1) * pow(max(dot(reflect(-L, normalize(N)), vec3(0, 0, 1)), 0.), 30.) * .9 * loose;
        float be = dot(n, -L.xy);
        c += bev * (max(be, 0.) * vec3(1.05, 1., 1.25) + max(-be, 0.) * vec3(.50, .10, .26));
        float k = B.w, br = smoothstep(.12, .75, vn(u * .055 + sd * 9.) + k * .35);
        c *= 1. - .34 * k * br * exp(-e.x / 2.2);
        c += min(k, 1.) * br *
             (vec3(1., .97, 1.08) * exp(-e.x * e.x / .20) * 1.05 + vec3(.42, .20, .95) * exp(-e.x / 3.) * (.05 + C.w));
        c += vec3(.75, .35, 1.) * C.w * (.10 + .9 * exp(-e.x / 7.));
    }
    else
    {
        if (!gl_FrontFacing) discard;
        float t = side, al = dot(u, vec2(n.y, -n.x));
        vec3 g = look(u + n * (16. + 30. * t));
        float lit = .5 + .5 * dot(normalize(N).xy, L.xy);
        // Facets like the edge of a thick broken pane.
        float a1 = al / 41. + sd * 31. + t * .5, a2 = al / 23. + sd * 17. - t * .7;
        float f1 = h1(vec2(floor(a1), sd * 90.)), f2 = h1(vec2(floor(a2), sd * 50. + 3.));
        float ed = min(min(fract(a1), 1. - fract(a1)) * 41., min(fract(a2), 1. - fract(a2)) * 23.);
        float f = .40 + .40 * f1 + .30 * f2 * f2;
        vec3 tint = mix(vec3(.62, .55, .95), f2 < .72 ? vec3(1., .42, .55) : vec3(.55, .80, 1.05),
                        smoothstep(.45, .6, f2) * .8);
        c = mix(g * 1.05 + .10, tint * .62, smoothstep(.05, .55, t)) * f * (.55 + .85 * lit);
        c = mix(c, vec3(.05, .015, .12), smoothstep(.45, 1., t) * .80);
        c += vec3(.9, .86, 1.) * exp(-ed * ed / .35) * .22 * (1. - t) +
             vec3(1., .96, 1.08) * (exp(-t * 22.) * 1.05 + .40 * exp(-(1. - t) * 26.));
        c += vec3(.7, .35, 1.) * C.w * .5;
    }
    frag_color = vec4(c * C.y + uFlash * vec3(.8, .7, 1.), 1);
}
#endif

// ---------------------------------------------------------------- tendrils
#elif VOID_KIND == KIND_LIMB
#ifdef VERTEX_SHADER
uniform sampler2D noiseMap; // three rows a limb: its middle and side, its width, length and light; how it is
uniform int uFirst;
out vec4 A, B;
out vec2 s;
void main()
{
    int row = (uFirst + gl_InstanceID) * 3;
    vec4 how = texelFetch(noiseMap, ivec2(0, row + 2), 0);
    int j = min(int(how.x + .5) + (gl_VertexID >> 1), int(how.y + .5));
    vec4 a = texelFetch(noiseMap, ivec2(j, row), 0), b = texelFetch(noiseMap, ivec2(j, row + 1), 0);
    float v = (gl_VertexID & 1) == 1 ? 1. : -1.;
    s = a.xy + a.zw * b.x * v;
    A = vec4(v * 1.7, b.y, a.zw);
    B = vec4(how.zw, b.zw);
    gl_Position = place(s);
}
#else
in vec4 A, B;
in vec2 s;
out vec4 frag_color;
uniform sampler2D diffuseRect;
uniform vec4 uSpace;
uniform vec2 uSun;
void main()
{
    float v = A.x, av = abs(v), T = uSize.w;
    if (av > 1.)
    {
        float q = smoothstep(1.7, 1., av);
        frag_color = vec4(0, 0, 0, q * q * .50 * B.z);
        return;
    }
    vec2 nr = normalize(A.zw), tg = vec2(-nr.y, nr.x), ts = normalize(uSun - s + .01);
    float z = sqrt(max(1. - v * v, 0.)), ri = sin(A.y * .62 + B.x * 9.) * .6 + sin(A.y * .23 + B.x * 4.) * .5;
    vec3 N = normalize(vec3(nr * v + tg * .40 * ri * z, z + .12));
    vec2 at = clamp(s / uSize.xy * .7 + .15 + N.xy * .13 + uHead * .02, .01, .99);
    vec3 e = textureLod(diffuseRect, uSpace.xy + vec2(at.x, 1. - at.y) * uSpace.zw, 2.).rgb;
    vec3 c = vec3(.004, .003, .010) + e * e * 1.5 * z;
    float rim = pow(1. - z, 1.9);
    c += rim * vec3(.46, .38, 1.10) * (.30 + 1.5 * max(dot(N.xy, ts), 0.));
    c += vec3(.85, .82, 1.1) * pow(max(dot(reflect(vec3(.42, .70, -.58), N), vec3(0, 0, 1)), 0.), 22.) * .75;
    float pu = pow(.5 + .5 * sin(A.y * .050 - T * 2.4 + B.x * 6.), 7.);
    c += vec3(1.05, .66, 1.45) * exp(-av * av * 30.) * (.10 + pu * .9) * B.y;
    c *= .55 + .45 * smoothstep(-1., .4, ri);
    float k = smoothstep(1., .86, av);
    frag_color = vec4(c * k, mix(.50, 1., k)) * B.z;
}
#endif

// ---------------------------------------------------------------- whole pictures
#else
#ifdef VERTEX_SHADER
out vec2 t;
void main()
{
    vec2 p = whole();
    t = p;
    gl_Position = vec4(p * 2. - 1., 0, 1);
}
#else
in vec2 t;
out vec4 frag_color;
uniform sampler2D diffuseRect;
#if VOID_KIND == KIND_COPY
void main() { frag_color = vec4(texture(diffuseRect, t).rgb, 1); }

#elif VOID_KIND == KIND_MASK
// Every solid spot close enough to your own body belongs to you, the floor does
// not. When everything else is hidden, everything there is belongs to you.
uniform sampler2D depthMap;
uniform mat4 uBack;       // the picture's space to the region's
uniform int uBones;       // none: everything solid
uniform vec4 uBoneA[32];  // one end; w is the reach around it
uniform vec4 uBoneB[32];
uniform float uFloor;
uniform vec4 uBox;
void main()
{
    frag_color = vec4(0, 0, 0, 1);
    float depth = texture(depthMap, t).r;
    if (depth >= 1.) return;
    if (uBones < 1)
    {
        frag_color.r = 1.;
        return;
    }
    if (any(lessThan(t, uBox.xy)) || any(greaterThan(t, uBox.zw))) return;
    vec4 p = uBack * vec4(vec3(t, depth) * 2. - 1., 1.);
    vec3 pos = p.xyz / p.w;
    float best = 1.;
    for (int i = 0; i < 32; ++i)
    {
        if (i >= uBones) break;
        vec3 a = uBoneA[i].xyz, along = uBoneB[i].xyz - a, to = pos - a;
        float f = clamp(dot(to, along) / max(dot(along, along), .00001), 0., 1.), reach = mix(uBoneA[i].w, uBoneB[i].w, f);
        best = min(best, (length(to - along * f) - reach) / max(reach, .01));
    }
    frag_color.r = 1. - smoothstep(0., .12, max(best, (uFloor - pos.z) * 60.));
}

#elif VOID_KIND == KIND_PERSON
uniform sampler2D specularRect; // the mask
uniform vec2 uPx;
uniform vec4 uTint;
void main()
{
    float m = 0.;
    for (int y = -1; y < 2; y++) for (int x = -1; x < 2; x++)
        m += texture(specularRect, t + vec2(x, y) * uPx).r * (x == 0 ? 2. : 1.) * (y == 0 ? 2. : 1.);
    m = smoothstep(.38, .86, m / 16.) * uTint.a;
    if (m < .004) discard;
    frag_color = vec4(texture(diffuseRect, t).rgb * uTint.rgb * m, m);
}

#elif VOID_KIND == KIND_CLEAN
uniform sampler2D specularRect; // the mask
uniform vec2 uPx;
uniform vec4 uBox;
void main()
{
    vec3 c = texture(diffuseRect, t).rgb;
    float m = 0.;
    if (all(greaterThan(t, uBox.xy - uPx * 8.)) && all(lessThan(t, uBox.zw + uPx * 8.)))
        for (int i = 0; i < 12; i++)
        {
            float a = float(i) * .5236;
            m = max(m, texture(specularRect, t + vec2(cos(a), sin(a)) * uPx * (i % 2 == 0 ? 7. : 3.)).r);
        }
    if (m > .02)
    {
        // What stands on both sides of you, drawn together behind you.
        float k = clamp((t.x - uBox.x) / max(uBox.z - uBox.x, .001), 0., 1.), w = (uBox.z - uBox.x) * .5;
        vec3 l = texture(diffuseRect, vec2(max(uBox.x - (t.x - uBox.x) * .6 - uPx.x * 9., .001), t.y)).rgb;
        vec3 r = texture(diffuseRect, vec2(min(uBox.z + (uBox.z - t.x) * .6 + uPx.x * 9., .999), t.y)).rgb;
        c = mix(c, mix(l, r, smoothstep(0., 1., k)), smoothstep(.02, .5, m));
    }
    frag_color = vec4(c, 1);
}

#elif VOID_KIND == KIND_GROUND
// A slab of black glass under your feet, and smaller ones that broke off it.
uniform mat4 uBack;
uniform vec3 uFeet;
uniform vec4 uSpace;
uniform float uPower, uScale;
float edge(vec2 p, float s)
{
    float a = atan(p.y, p.x) / 6.2831853 * 11. + s * 7., i = floor(a), f = fract(a);
    float l = mix(h1(vec2(mod(i, 11.), s)), h1(vec2(mod(i + 1., 11.), s)), f);
    return .74 + .42 * l;
}
vec3 space(vec2 p, float lod)
{
    p = clamp(p, .02, .98);
    return textureLod(diffuseRect, uSpace.xy + vec2(p.x, 1. - p.y) * uSpace.zw, lod).rgb;
}
void main()
{
    vec4 a = uBack * vec4(t * 2. - 1., -1, 1), b = uBack * vec4(t * 2. - 1., 1, 1);
    vec3 ro = a.xyz / a.w, rd = normalize(b.xyz / b.w - ro);
    float T = uSize.w, best = 1e9;
    vec4 o = vec4(0);
    for (int i = 0; i < 8; i++)
    {
        float s = float(i), an = s * 2.4 + 1.3, far_ = i == 0 ? 0. : 1.35 + .55 * h1(vec2(s, 3.));
        float R = (i == 0 ? 1.15 : .16 + .26 * h1(vec2(s, 9.))) * uScale;
        vec3 c = uFeet + vec3(cos(an), sin(an), 0) * far_ * uScale;
        c.z -= i == 0 ? .012 : (.10 + .55 * h1(vec2(s, 5.)) + .05 * sin(T * .6 + s * 2.)) * uScale;
        float th = (i == 0 ? .16 : .10) * uScale;
        float t0 = (c.z - ro.z) / rd.z, t1 = (c.z - th - ro.z) / rd.z;
        vec2 p0 = (ro + rd * t0 - c).xy / R, p1 = (ro + rd * t1 - c).xy / R;
        float e0 = length(p0) / edge(p0, s), e1 = length(p1) / edge(p1, s) * 1.35;
        float cover = smoothstep(0., 1.5 * fwidth(e0) + .0005, 1. - e0);
        if (t0 > 0. && cover > 0. && t0 < best)
        {
            // Its face: space mirrored in it, light in its cracks, and your own shade.
            vec2 w = p0 * R / uScale;
            vec3 r = vec3(rd.xy, abs(rd.z)), n = vec3((vec2(vn(w * 5. + s), vn(w * 5. + 9. + s)) - .5) * .16, 0);
            float fr = pow(1. - min(abs(rd.z), 1.), 3.), rim = (1. - e0) * R / uScale;
            vec3 c_ = vec3(.010, .008, .018) + space(vec2(.5) + (r.xy + n.xy) * .42, 2.) * (.18 + .9 * fr);
            float v = abs(vn(w * 3.1 + 4. + s) - .5), glow = smoothstep(.035, .0, v) * (.35 + .65 * sin(T * 1.1 + w.x * 4. + s) * .5 + .3);
            c_ += glow * vec3(.62, .40, 1.25) * .55 * smoothstep(0., .5, e0);
            c_ += vec3(.95, .90, 1.2) * exp(-rim * 70.) * .9 + vec3(.42, .20, .95) * exp(-rim * 14.) * .22;
            if (i == 0) c_ *= 1. - .72 * exp(-dot(w, w) * 11.);
            o = mix(o, vec4(c_, 1), cover);
            best = t0;
        }
        else if (t1 > 0. && t1 < best && (e1 < 1. || (e0 < 1.06 && t0 > 0.)))
        {
            // Its broken side, brightest at the top.
            float k = clamp((e0 - 1.) * 3.2, 0., 1.), f = h1(vec2(floor(atan(p1.y, p1.x) * 9.), s));
            o = vec4(mix(vec3(.55, .50, .80), vec3(.05, .02, .12), sqrt(k)) * (.35 + .75 * f), 1);
            best = t1;
        }
    }
    frag_color = o * uPower;
}
#endif
#endif
#endif
