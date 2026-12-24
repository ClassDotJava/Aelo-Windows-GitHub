/**
 * @file class1/deferred/globalF.glsl
 *
 * $LicenseInfo:firstyear=2024&license=viewerlgpl$
 * Second Life Viewer Source Code
 * Copyright (C) 2024, Linden Research, Inc.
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


 // Global helper functions included in every fragment shader
 // DO NOT declare sampler uniforms here as OS X doesn't compile
 // them out

uniform float mirror_flag;
uniform vec4 clipPlane;
uniform float clipSign;

// Aelo Dollhouse: the slice that opens a building up. Eye space. Off while
// aeloCutAt.w is 0. The same shape is in llaelodollhousepolicy.h (Cut).
uniform vec4 aeloCutAt;      // the floor in the middle of the view; w: on
uniform vec4 aeloCutUp;      // straight up; w: how far round the middle it reaches
uniform vec4 aeloCutToward;  // level, to the camera
uniform vec4 aeloCutSize;    // height behind, height in front, where the step starts and ends
uniform vec4 aeloCutKeep[8]; // people: where they stand; w: their top above the floor, 0 for none

void aeloCut(vec3 pos)
{
    vec3 from = pos - aeloCutAt.xyz;
    float height = dot(from, aeloCutUp.xyz);
    float front = clamp((dot(from, aeloCutToward.xyz) - aeloCutSize.z) / (aeloCutSize.w - aeloCutSize.z), 0.0, 1.0);
    if (height <= mix(aeloCutSize.x, aeloCutSize.y, front)) return;
    if (dot(from, from) - height * height > aeloCutUp.w * aeloCutUp.w) return;
    for (int i = 0; i < 8; ++i)
    {
        // Hair and hats stay on.
        vec3 apart = pos - aeloCutKeep[i].xyz;
        float above = dot(apart, aeloCutUp.xyz);
        if (height < aeloCutKeep[i].w && dot(apart, apart) - above * above < 0.1) return;
    }
    discard;
}

// Aelo loading ring: an avatar that has just loaded appears from its middle
// outwards while its ring breaks. Eye space. Off while aeloShowOn is 0. The
// same shape is in interface/loadingring.glsl (shown), which draws the glass
// the avatar takes the place of. Set in llaeloloadingring.cpp, per draw.
uniform float aeloShowOn;
uniform vec4 aeloShow;      // height it appears from, how far it has got, which glitch, share of slices that flash early
uniform mat4 aeloShowFrom;  // from the eye to the avatar's own metres: it stands at the origin, 2.07 tall

void aeloShowClip(vec3 pos)
{
    vec3 p = (aeloShowFrom * vec4(pos, 1.0)).xyz;
    // Nothing but the avatar itself is this near its middle.
    if (dot(p.xy, p.xy) > 16.0 || p.z < -1.5 || p.z > 4.5) return;
    vec3 cell = fract(floor(p / 0.0125) * 0.1031);
    cell += dot(cell, cell.zyx + 31.32);
    if (aeloShow.y - abs(p.z - aeloShow.x) - fract((cell.x + cell.y) * cell.z) * 0.055 >= 0.0) return;
    if (aeloShow.w > 0.0)
    {
        vec3 slice = fract(vec3(floor(p.z * 15.0 + aeloShow.z * 0.37), aeloShow.z, 0.0).xyx * 0.1031);
        slice += dot(slice, slice.yzx + 33.33);
        if (fract((slice.x + slice.y) * slice.z) < aeloShow.w) return;
    }
    discard;
}

// Aelo natural glints: polished jewellery carries tiny cut stones that stay on the
// piece, and the viewer's own sun, lamps and reflections are what make them flash.
// Each flash is a real bright point, which the highlight glare (combineGlow) turns
// into a star, the way a camera sees jewellery.
// Off while aelo_facet.x is 0. Set in aeloBindMaterialGlints (pipeline.cpp).
uniform vec4 aelo_facet;        // strength, pixels between stones, share that are stones, stone size
uniform vec4 aelo_facet_motion; // how much they rock, time, rainbow fire

vec3 aeloFacetHash(vec2 p)
{
    vec3 q = fract(vec3(p.xyx) * vec3(443.897, 441.423, 437.195));
    q += dot(q, q.yzx + 19.19);
    return fract((q.xxy + q.yzz) * q.zyx);
}

// One size of stones. xy: the stone's lean, z: how much stone is here, w: its hue.
vec4 aeloFacetLayer(vec2 uv, float density, float level, float px)
{
    vec2 g = uv * density;
    vec2 cell = floor(g);
    vec3 seed = aeloFacetHash(mod(cell + level * 97.0, 4096.0) / 4096.0);
    if (seed.x > aelo_facet.z) return vec4(0.0);
    // A small round stone, a few pixels across, set a little off the grid.
    float size = mix(1.0, 3.5, clamp((aelo_facet.w - 0.1) / 0.4, 0.0, 1.0)) / px * (0.75 + 0.5 * seed.y);
    size = min(size, 0.45);
    vec2 at = fract(g) - 0.5 - (seed.zy - 0.5) * (1.0 - 2.0 * size);
    float edge = 1.0 / px;
    float stone = 1.0 - smoothstep(size - edge, size + edge * 0.5, length(at));
    if (stone <= 0.0) return vec4(0.0);
    // Each stone is set at its own angle and rocks a little with the piece, so the
    // real light catches different ones as you or it move. The face is flat, so a
    // stone flashes whole and sharp.
    float t = aelo_facet_motion.y, rate = 0.6 + 1.6 * seed.z;
    vec2 tilt = vec2(seed.y, fract(seed.z * 7.31 + seed.x * 3.17)) * 2.0 - 1.0;
    vec2 lean = tilt * 0.25
        + vec2(sin(t * rate + seed.y * 6.2832), cos(t * rate * 1.3 + seed.z * 6.2832)) * (0.15 * aelo_facet_motion.x);
    return vec4(lean * stone, stone, fract(seed.z * 13.7 + seed.y * 5.1));
}

// Where a surface is polished metal or stone, set star-cut stones into it by tilting
// its normal toward each stone's face. n and pos in eye space, uv the texture
// coordinate. stone.a (0 to 1) says how much stone is here, so the caller can polish it;
// stone.rgb is the colour to tint its reflection by (rainbow fire).
vec3 aeloFacetNormal(vec3 n, vec3 pos, vec2 uv, float gloss, float reflective, out vec4 stone)
{
    // Derivatives first, while neighbouring pixels are still in step.
    vec3 dpx = dFdx(pos), dpy = dFdy(pos);
    vec2 tx = dFdx(uv), ty = dFdy(uv);
    stone = vec4(1.0, 1.0, 1.0, 0.0);
    if (aelo_facet.x <= 0.0) return n;
    float jewel = smoothstep(0.68, 0.88, gloss) * smoothstep(0.3, 0.6, reflective);
    if (jewel <= 0.0) return n;
    // Stones keep the same size on screen at any zoom, like the Sparkle style: pick
    // the two grid sizes nearest the set spacing and blend between them.
    float uvPerPixel = max(max(length(tx), length(ty)), 1e-7);
    float spacing = max(aelo_facet.y, 4.0);
    float scale = clamp(log2(spacing * uvPerPixel * 2048.0), -6.0, 24.0);
    float level = floor(scale), blend = scale - level;
    float px0 = spacing * exp2(level - scale), px1 = px0 * 2.0;
    vec4 f0 = aeloFacetLayer(uv, 2048.0 * exp2(-level), level, px0);
    vec4 f1 = aeloFacetLayer(uv, 2048.0 * exp2(-level - 1.0), level + 1.0, px1);
    vec4 f = mix(f0, f1, blend);
    float hue = f0.z >= f1.z ? f0.w : f1.w;
    stone.a = f.z * jewel;
    if (stone.a <= 0.0) return n;
    vec3 fire = 0.6 + 0.4 * cos(6.2832 * (hue + vec3(0.0, 0.33, 0.67)));
    stone.rgb = mix(vec3(1.0), fire, 0.45 * aelo_facet_motion.z * stone.a);
    // The texture's directions on this surface, so the stones sit in the piece.
    vec3 sy = cross(dpy, n), sx = cross(n, dpx);
    vec3 T = sy * tx.x + sx * ty.x, B = sy * tx.y + sx * ty.y;
    T *= inversesqrt(max(dot(T, T), 1e-20));
    B *= inversesqrt(max(dot(B, B), 1e-20));
    return normalize(n + (T * f.x + B * f.y) * (jewel * aelo_facet.x));
}

void mirrorClip(vec3 pos)
{
    if (aeloCutAt.w > 0.0) aeloCut(pos);
    if (aeloShowOn > 0.0) aeloShowClip(pos);
    if (mirror_flag > 0)
    {
        if ((dot(pos.xyz, clipPlane.xyz) + clipPlane.w) < 0.0)
        {
                discard;
        }
    }
}

vec4 encodeNormal(vec3 n, float env, float gbuffer_flag)
{
    float f = sqrt(8 * n.z + 8);
    return vec4(n.xy / f + 0.5, env, gbuffer_flag);
}

vec4 decodeNormal(vec4 norm)
{
    vec2 fenc = norm.xy*4-2;
    float f = dot(fenc,fenc);
    float g = sqrt(1-f/4);
    vec4 n;
    n.xy = fenc*g;
    n.z = 1-f/2;
    return n;
}
