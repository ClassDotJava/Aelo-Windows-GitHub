/**
 * @file uiF.glsl
 *
 * $LicenseInfo:firstyear=2007&license=viewerlgpl$
 * Second Life Viewer Source Code
 * Copyright (C) 2007, Linden Research, Inc.
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation;
 * version 2.1 of the License only.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301  USA
 *
 * Linden Research, Inc., 945 Battery Street, San Francisco, CA  94111  USA
 * $/LicenseInfo$
 */

out vec4 frag_color;

uniform sampler2D diffuseMap;
uniform vec3 aeloMaterial;
uniform vec4 aeloLensBounds;  // pane center in UV, UI units per UV
uniform vec4 aeloLens;        // half extents, corner radius, rim width
uniform float aeloLift;       // above 0 a pale glass for dark words, below 0 a smoky one for white words

// Aelo premium motion maps (design/native-premium-2026/motion-maps). Only set
// while premium theme artwork draws; everything else takes the plain path.
//   map R: material class (0 still, 40 glow, 80 flame, 110 deep water,
//          150 neon, 190 screen, 220 flowing ribbon, 250 mist)
//   map G: sheen (1..200 gloss, above 200 iridescent)
//   map B: sway, 0 at a root up to 1 at the tip
uniform sampler2D aeloMotionMap;
uniform vec4 aeloMotion;     // x seconds, y 1 while on, zw art UV -> map UV
uniform vec4 aeloMotionArt;  // xy the art's UV extent, z strength

in vec2 vary_texcoord0;
in vec4 vertex_color;

float aeloHash(vec2 p)
{
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

float aeloCaustic(vec2 p, float t)
{
    float c = 0.0;
    for (int i = 0; i < 3; i++)
    {
        float fi = float(i);
        p += vec2(sin(p.y * 1.7 + t * 0.9 + fi), cos(p.x * 1.3 - t * 0.7 + fi * 1.7)) * 0.55;
        c += abs(sin(p.x + p.y * 0.6 + t * (0.6 + fi * 0.2)));
    }
    return pow(1.0 - c / 3.0, 3.0);
}

float aeloClass(vec4 m)
{
    return floor(m.r * 25.5 + 0.5) * 10.0;
}

// The artwork is premultiplied, so light is added in proportion to alpha.
vec4 aeloMoving(vec2 uv)
{
    float t = aeloMotion.x;
    vec2 extent = aeloMotionArt.xy;
    float k = aeloMotionArt.z;
    vec4 m = texture(aeloMotionMap, uv * aeloMotion.zw);
    float cls = aeloClass(m);
    vec2 local = uv / extent;

    // Sway grows from each plant's root; tips move about 1.3% of the picture.
    float sway = m.b * k;
    vec2 disp = vec2(sin(t * 1.25 + local.y * 9.5 + local.x * 2.3), 0.35 * cos(t * 1.05 + local.x * 7.7)) * sway * 0.013;
    if (cls == 220.0) disp += vec2(sin(local.y * 23.0 + t * 1.9), 0.5 * sin(local.x * 16.0 - t * 1.5)) * 0.0035 * k;
    if (cls == 250.0) disp += vec2(sin(t * 0.31 + local.y * 3.0) * 0.006, cos(t * 0.27 + local.x * 3.0) * 0.004) * k;
    if (cls == 80.0) disp += vec2(sin(t * 9.0 + local.y * 60.0) * 0.0025, abs(sin(t * 6.0 + local.x * 40.0)) * 0.002) * k;
    vec2 suv = uv + disp * extent;

    // Never pull pixels across materials: water stays in water, frames never move.
    vec4 moved = texture(aeloMotionMap, suv * aeloMotion.zw);
    if (sway > 0.01)
    {
        if (moved.b < 0.004 && texture(diffuseMap, suv).a > 0.4) suv = uv;
    }
    else if (abs(aeloClass(moved) - cls) > 1.0)
    {
        suv = uv;
    }
    vec4 c = texture(diffuseMap, suv);
    vec2 px = gl_FragCoord.xy;
    vec2 tileCell = floor(local * 6.0);

    if (cls == 110.0)       // deep water: moving caustic light
    {
        c.rgb += aeloCaustic(px / 26.0, t * 0.8) * (c.rgb * 1.6 + vec3(0.06, 0.10, 0.12) * c.a) * 0.55 * k;
    }
    else if (cls == 220.0)  // flowing ribbon: light travelling along it
    {
        float streak = pow(0.5 + 0.5 * sin(px.x / 9.0 + px.y / 21.0 - t * 2.6), 10.0);
        c.rgb += streak * (c.rgb + 0.15 * c.a) * 0.45 * k;
    }
    else if (cls == 40.0)   // soft glow: moons, lanterns, crystals breathe
    {
        c.rgb *= 1.0 + 0.22 * k * (0.5 + 0.5 * sin(t * 1.3 + aeloHash(tileCell) * 6.2832));
    }
    else if (cls == 80.0)   // flame: warm irregular flicker
    {
        float f = 0.5 + 0.5 * sin(t * 11.0 + local.x * 30.0) * sin(t * 7.3 + local.y * 21.0 + aeloHash(tileCell) * 3.0);
        c.rgb *= 1.0 + (0.34 * f - 0.08) * k;
    }
    else if (cls == 150.0)  // neon: steady hum, an occasional stutter
    {
        float stutter = step(0.975, aeloHash(vec2(floor(t * 8.0), floor(local.x * 4.0) + floor(local.y * 3.0) * 7.0)));
        c.rgb *= (0.94 + 0.06 * sin(t * 47.0) - 0.40 * stutter * k) * (1.0 + 0.12 * k);
    }
    else if (cls == 190.0)  // screen: scanlines and a slow rolling band
    {
        float roll = 1.0 - smoothstep(0.0, 0.05, fract(local.y + t * 0.12));
        c.rgb *= 0.93 + 0.07 * (0.5 + 0.5 * sin(px.y * 1.6 - t * 6.0));
        c.rgb += roll * 0.10 * c.a * k;
    }
    else if (cls == 250.0)  // mist: slow breathing
    {
        c.rgb *= 1.0 + 0.08 * k * sin(t * 0.7 + local.x * 3.0);
    }

    // Sheen: a travelling band of light, iridescent where the map says so.
    float sheen = texture(aeloMotionMap, suv * aeloMotion.zw).g;
    if (sheen > 0.0)
    {
        float band = pow(0.5 + 0.5 * sin((px.x * 1.2 + px.y) / 14.0 - t * 1.1), 7.0);
        float luma = dot(c.rgb, vec3(0.299, 0.587, 0.114));
        vec3 light = sheen > 0.8 ? 0.5 + 0.5 * cos(6.2832 * (vec3(0.0, 0.33, 0.67) + local.x * 1.5 + local.y + t * 0.12))
                                 : c.rgb + 0.35 * c.a;
        c.rgb += sheen * k * (band * 0.32 * c.a + 0.10 * light * luma);
        vec2 sparkle = floor(px / 5.0);
        c.rgb += sheen * k * step(0.985, aeloHash(sparkle)) * pow(max(0.0, sin(t * 2.2 + aeloHash(sparkle + 7.0) * 40.0)), 24.0) * 0.8 * c.a;
    }
    c.rgb = min(c.rgb, vec3(c.a));
    return c;
}

void main()
{
    if (aeloMaterial.x != 0.0)
    {
        vec2 uv = vary_texcoord0.xy;
        vec2 direction = vec2(0.0);
        float depth = 1000.0;
        float bevel = 0.0;
        if (aeloLens.w > 0.0)
        {
            // Follow the same fourth-power contour as the native squircle.
            // Refract only the lip of the captured world. The foreground
            // text, icons and hit targets never pass through here.
            vec2 local = (uv - aeloLensBounds.xy) * aeloLensBounds.zw;
            vec2 fromEdge = aeloLens.xy - abs(local);
            if (min(fromEdge.x, fromEdge.y) < aeloLens.z)
            {
                vec2 q = max(vec2(aeloLens.z) - fromEdge, vec2(0.0));
                vec2 square = q * q;
                depth = max(0.0, aeloLens.z - sqrt(sqrt(dot(square, square))));
                bevel = 1.0 - clamp(depth / aeloLens.w, 0.0, 1.0);
                vec2 slope = sign(local) * square * q;
                direction = slope * inversesqrt(max(dot(slope, slope), 0.00001));
            }
        }
        vec3 seen;
        float level = aeloMaterial.y;
        float vivid = abs(aeloMaterial.x);
        if (bevel > 0.0)
        {
            // A rounded lip bends the view inwards, hardest at the very edge
            // and a hair more for red than for blue. It stays clearer there.
            vec2 bend = direction * (1.35 * aeloLens.w * bevel * bevel * sqrt(bevel)) / aeloLensBounds.zw;
            float clear = level * (1.0 - 0.7 * bevel);
            seen = vec3(textureLod(diffuseMap, uv - bend * 1.07, clear).r,
                        textureLod(diffuseMap, uv - bend, clear).g,
                        textureLod(diffuseMap, uv - bend * 0.93, clear).b);
        }
        else if (level > 1.0)
        {
            // Four soft looks instead of one: no squares in a heavy blur.
            vec2 apart = 0.6 * exp2(level) / vec2(textureSize(diffuseMap, 0));
            seen = 0.25 * (textureLod(diffuseMap, uv + apart, level).rgb +
                           textureLod(diffuseMap, uv - apart, level).rgb +
                           textureLod(diffuseMap, uv + vec2(apart.x, -apart.y), level).rgb +
                           textureLod(diffuseMap, uv - vec2(apart.x, -apart.y), level).rgb);
        }
        else seen = textureLod(diffuseMap, uv, level).rgb;
        float luminance = dot(seen, vec3(0.2126, 0.7152, 0.0722));
        float grain = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)))) - 0.5;
        vec3 color = clamp(mix(vec3(luminance), seen, vivid) + grain * aeloMaterial.z, 0.0, 1.0);
        // Dark scenes glow pale instead of turning the glass grey; under white
        // words bright skies calm down and dark rooms stay as they are.
        if (aeloLift > 0.0) color = aeloLift + color * (1.0 - aeloLift);
        else if (aeloLift < 0.0) color /= 1.0 - aeloLift * max(luminance, max(color.r, color.g));
        if (aeloMaterial.x < 0.0)
        {
            // Over the paint: the lip again, clear, with the light it catches.
            // A bright line towards the lamp, a softer one where the light
            // leaves the glass, and a little shade between.
            float facing = dot(direction, vec2(-0.5, 0.866));
            float line = 1.0 - smoothstep(0.5, 1.9, depth);
            float lamp = 0.30 + 0.66 * pow(max(facing, 0.0), 1.6) + 0.46 * pow(max(-facing, 0.0), 2.6);
            float glow = bevel * bevel * bevel * (0.06 + 0.30 * max(facing, 0.0) + 0.18 * max(-facing, 0.0));
            float white = clamp(line * lamp + glow, 0.0, 1.0);
            float clear = 0.78 * bevel * sqrt(bevel);
            color *= 1.0 - 0.34 * bevel * bevel * (0.35 + 0.65 * max(-facing, 0.0));
            float cover = white + clear * (1.0 - white);
            frag_color = vec4(mix(color, vec3(1.0), white / max(cover, 0.0001)), cover * vertex_color.a);
            return;
        }
        frag_color = vertex_color * vec4(color, 1.0);
    }
    else if (aeloMotion.y > 0.5)
    {
        frag_color = vertex_color * aeloMoving(vary_texcoord0.xy);
    }
    else
    {
        frag_color = vertex_color * texture(diffuseMap, vary_texcoord0.xy);
    }
}
