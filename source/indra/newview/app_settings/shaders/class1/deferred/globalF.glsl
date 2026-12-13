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

void mirrorClip(vec3 pos)
{
    if (aeloCutAt.w > 0.0) aeloCut(pos);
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
