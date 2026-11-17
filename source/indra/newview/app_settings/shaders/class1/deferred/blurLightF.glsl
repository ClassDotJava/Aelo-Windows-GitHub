/**
 * @file blurLightF.glsl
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

/*[EXTRA_CODE_HERE]*/

out vec4 frag_color;

uniform sampler2D lightMap;

uniform float dist_factor;
uniform float blur_size;
uniform vec2 delta;
uniform vec2 screen_res;
uniform vec3 kern[4];
uniform float kern_scale;
uniform int aelo_stable_shadow_filter;

in vec2 vary_fragcoord;

vec4 getPosition(vec2 pos_screen);
vec4 getNorm(vec2 pos_screen);

void main()
{
    vec2 tc = vary_fragcoord.xy;
    vec4 norm = getNorm(tc);
    vec3 pos = getPosition(tc).xyz;
    vec4 ccol = texture(lightMap, tc).rgba;

    if (aelo_stable_shadow_filter != 0)
    {
        // Keep the sample pattern centered as the camera pans. Reject samples
        // across depth breaks so shadows stay close to the casting geometry.
        vec2 halfTexel = 0.5 / screen_res;
        // The shadow map already filters sun and projector edges. Only
        // denoise ambient occlusion here, even at zero shadow softness.
        vec2 stepUV = delta / screen_res;
        float tolerance = max(abs(pos.z) * 0.0028, 0.012);
        float ao = ccol.g;
        float total = 1.0;
        for (int i = 1; i <= 2; ++i)
        {
            vec2 offsetUV = float(i) * stepUV;
            for (int side = -1; side <= 1; side += 2)
            {
                vec2 uv = clamp(tc + float(side) * offsetUV, halfTexel, 1.0 - halfTexel);
                vec3 difference = getPosition(uv).xyz - pos;
                float distanceToPlane = abs(dot(norm.xyz, difference));
                float relativeDepth = abs(difference.z) / max(abs(pos.z), 0.1);
                float edgeWeight = (1.0 - smoothstep(tolerance * 0.5, tolerance, distanceToPlane)) *
                    (1.0 - smoothstep(0.012, 0.028, relativeDepth));
                if (edgeWeight <= 0.001) continue;
                edgeWeight *= smoothstep(0.65, 0.94, dot(norm.xyz, getNorm(uv).xyz));
                float weight = edgeWeight * (i == 1 ? 0.5 : 0.25);
                ao += texture(lightMap, uv).g * weight;
                total += weight;
            }
        }
        frag_color = vec4(ccol.r, ao / total, ccol.ba);
        return;
    }

    vec2 dlt = kern_scale * delta / (1.0+norm.xy*norm.xy);
    dlt /= max(-pos.z*dist_factor, 1.0);
    vec2 defined_weight = kern[0].xy;
    vec4 col = defined_weight.xyxx * ccol;
    float pointplanedist_tolerance_pow2 = pos.z*pos.z*0.00005;

    // perturb sampling origin slightly in screen-space to hide edge-ghosting artifacts where smoothing radius is quite large
    tc *= screen_res;
    float tc_mod = 0.5*(tc.x + tc.y);
    tc_mod -= floor(tc_mod);
    tc_mod *= 2.0;
    tc += ( (tc_mod - 0.5) * kern[1].z * dlt * 0.5 );

    // TODO: move this to kern instead of building kernel per pixel
    vec3 k[7];
    k[0] = kern[0];
    k[2] = kern[1];
    k[4] = kern[2];
    k[6] = kern[3];

    k[1] = (k[0]+k[2])*0.5f;
    k[3] = (k[2]+k[4])*0.5f;
    k[5] = (k[4]+k[6])*0.5f;

    for (int i = 1; i < 7; i++)
    {
        vec2 samptc = tc + k[i].z*dlt*2.0;
        samptc /= screen_res;
        vec3 samppos = getPosition(samptc).xyz;

        float d = dot(norm.xyz, samppos.xyz-pos.xyz);// dist from plane

        if (d*d <= pointplanedist_tolerance_pow2)
        {
            col += texture(lightMap, samptc)*k[i].xyxx;
            defined_weight += k[i].xy;
        }
    }

    for (int i = 1; i < 7; i++)
    {
        vec2 samptc = tc - k[i].z*dlt*2.0;
        samptc /= screen_res;
        vec3 samppos = getPosition(samptc).xyz;

        float d = dot(norm.xyz, samppos.xyz-pos.xyz);// dist from plane

        if (d*d <= pointplanedist_tolerance_pow2)
        {
            col += texture(lightMap, samptc)*k[i].xyxx;
            defined_weight += k[i].xy;
        }
    }

    col /= defined_weight.xyxx;
    //col.y *= col.y;

    frag_color = max(col, vec4(0));

#ifdef IS_AMD_CARD
    // If it's AMD make sure the GLSL compiler sees the arrays referenced once by static index. Otherwise it seems to optimise the storage awawy which leads to unfun crashes and artifacts.
    vec3 dummy1 = kern[0];
    vec3 dummy2 = kern[3];
#endif
}

