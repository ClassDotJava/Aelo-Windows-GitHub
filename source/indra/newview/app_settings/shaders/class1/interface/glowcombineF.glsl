/**
 * @file glowcombineF.glsl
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

uniform sampler2D diffuseRect;
uniform sampler2D emissiveRect;

uniform sampler2D diffuseMap;
uniform float aurexaSparkleStrength;
uniform float aurexaSparkleRadius;
uniform int aurexaDiamondGlints;
uniform int aurexaSparkleDebug;
uniform int aurexaSparkleReady;
uniform float aurexaDiamondFire;
uniform float aeloPhotoScale; // photo pixels per screen pixel (0 or 1 on screen)
in vec2 tc;
vec3 aurexaSeed(vec2 uv)
{
    if (any(lessThan(uv, vec2(0))) || any(greaterThan(uv, vec2(1)))) return vec3(0);
    return texture(diffuseMap, uv).rgb;
}

void main()
{
    frag_color = texture(diffuseRect, tc) + texture(emissiveRect, tc);
    // Independent of effect strength: confirms the actual runtime shader/pass.
    if (aurexaSparkleDebug == 1)
    {
        frag_color.rgb = mix(vec3(0,1,1), vec3(1,0,1), step(0.5, fract(tc.x*12.0)));
        return;
    }
    if (aurexaSparkleDebug > 1)
    {
        if (aurexaSparkleReady == 0) { frag_color.rgb = vec3(1,0,0); return; }
        vec3 data = aurexaSeed(tc);
        frag_color.rgb = aurexaSparkleDebug == 2 ? vec3(0,1,1)*clamp(max(data.r,max(data.g,data.b))*8.0,0.0,1.0) : data;
        return;
    }
    if (aurexaSparkleStrength > 0.0)
    {
        vec2 pixel = max(aeloPhotoScale, 1.0) / vec2(textureSize(diffuseMap, 0));
        if (aurexaDiamondGlints == 2)
        {
            // Diamond stars are already drawn. Screen them on, so they show on any bloom setting.
            vec3 add = clamp(aurexaSeed(tc) * aurexaSparkleStrength, vec3(0), vec3(1));
            frag_color.rgb = vec3(1) - (vec3(1) - clamp(frag_color.rgb, vec3(0), vec3(1))) * (vec3(1) - add);
        }
        else if (aurexaDiamondGlints != 0)
        {
            // Channel separation of actual highlights approximates gem dispersion.
            // No timer or random flicker: changing scene reflections drive motion.
            float radius = clamp(aurexaSparkleRadius * 0.25, 0.5, 3.0);
            float fireStrength = clamp(aurexaDiamondFire, 0.0, 1.0);
            vec2 shift = pixel * radius * fireStrength;
            vec3 seed = aurexaSeed(tc);
            vec3 fire = vec3(aurexaSeed(tc+shift).r, seed.g, aurexaSeed(tc-shift).b);
            vec3 rays = mix(seed, fire, fireStrength) * 0.55;
            // Max rather than sum avoids overlapping glints washing out dense pave.
            for (int i = 1; i <= 3; ++i)
            {
                float t = float(i) / 3.0;
                vec2 offset = pixel * radius * t;
                vec3 tips = max(max(aurexaSeed(tc+offset), aurexaSeed(tc-offset)),
                                max(aurexaSeed(tc+vec2(offset.x,-offset.y)), aurexaSeed(tc+vec2(-offset.x,offset.y))));
                rays = max(rays, tips * (1.0-t*0.85) * 0.22);
            }
            // Leave exposure alone; already-white pixels receive no extra glow.
            frag_color.rgb += min(rays * aurexaSparkleStrength,
                                  max(vec3(0), vec3(1)-frag_color.rgb) * 0.32);
        }
        else
        {
        vec3 rays = aurexaSeed(tc) * 0.3;
        // Fixed 24 taps; compact four-point stars, driven by actual highlights.
        for (int i = 1; i <= 6; ++i)
        {
            float t = float(i) / 6.0;
            vec2 offset = pixel * (t * aurexaSparkleRadius);
            float weight = (1.0-t*0.85) * (1.0-t*0.85);
            rays += weight * (aurexaSeed(tc+vec2(offset.x,0)) + aurexaSeed(tc-vec2(offset.x,0)) +
                              aurexaSeed(tc+vec2(0,offset.y)) + aurexaSeed(tc-vec2(0,offset.y)));
        }
        // Preserve the existing color/tone mapping; add only bounded star rays.
        frag_color.rgb += clamp(rays * aurexaSparkleStrength, vec3(0), vec3(1));
        }
    }
}
