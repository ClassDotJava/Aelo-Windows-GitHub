/**
 * @file postDeferredTonemap.glsl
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

/*[EXTRA_CODE_HERE]*/

out vec4 frag_color;

uniform sampler2D diffuseRect;

in vec2 vary_fragcoord;

#ifdef GAMMA_CORRECT
uniform float gamma;
#endif

vec3 linear_to_srgb(vec3 cl);
vec3 toneMap(vec3 color);

vec3 clampHDRRange(vec3 color);

// Original Aurexa grade, applied in display space and returned to linear space
// before the existing gamma/CAS path. UI is rendered later and is not graded.
uniform vec4 aurexa_fx; // vignette, grain, chromatic displacement, vibrance
uniform vec4 aurexa_levels; // black, white, gamma, lifted blacks
uniform vec2 aurexa_lut_params; // blend, animation seed
uniform sampler2D aurexa_lut;
uniform float aurexa_rp_desaturation;
uniform vec4 aurexa_grade; // strength, contrast, saturation, warmth
uniform int aurexa_cutout; // diffuseRect alpha is photo coverage only in this pass
uniform int aurexa_black_background; // preserve the live isolation backdrop
vec3 aurexaColorGrade(vec3 color)
{
    if (aurexa_grade.x <= 0.0) return color;
    vec3 c = linear_to_srgb(clamp(color, vec3(0.0), vec3(1.0)));
    // Gentle S-curve preserves pure black and white instead of hard clipping them.
    c += (aurexa_grade.y - 1.0) * 2.0 * (c - 0.5) * c * (1.0 - c);
    float y = dot(c, vec3(0.2126, 0.7152, 0.0722));
    c = mix(vec3(y), c, aurexa_grade.z);
    c *= vec3(1.0 + 0.10 * aurexa_grade.w, 1.0 + 0.02 * aurexa_grade.w, 1.0 - 0.10 * aurexa_grade.w);
    c = clamp((c-aurexa_levels.x)/max(.05,aurexa_levels.y-aurexa_levels.x),0.0,1.0);
    c = pow(c,vec3(1.0/max(.2,aurexa_levels.z)));
    float maximum=max(c.r,max(c.g,c.b)),minimum=min(c.r,min(c.g,c.b));
    c=mix(vec3(dot(c,vec3(.2126,.7152,.0722))),c,1.0+aurexa_fx.w*(1.0-(maximum-minimum)));
    c=mix(c,vec3(.16),aurexa_levels.w);
    c=clamp(c,0.0,1.0);
    if(aurexa_lut_params.x>0.0){
        float blue=c.b*15.0,lo=floor(blue),hi=min(15.0,lo+1.0);
        vec2 uv0=vec2((lo*16.0+c.r*15.0+.5)/256.0,(c.g*15.0+.5)/16.0);
        vec2 uv1=vec2((hi*16.0+c.r*15.0+.5)/256.0,(c.g*15.0+.5)/16.0);
        c=mix(c,mix(texture(aurexa_lut,uv0).rgb,texture(aurexa_lut,uv1).rgb,fract(blue)),aurexa_lut_params.x);
    }
    if (aurexa_fx.x > 0.0)
    {
        vec2 centered = vary_fragcoord * 2.0 - 1.0;
        c *= 1.0 - aurexa_fx.x * smoothstep(.25, 1.5, dot(centered, centered));
    }
    if (aurexa_fx.y > 0.0)
    {
        float noise = fract(sin(dot(gl_FragCoord.xy + vec2(aurexa_lut_params.y), vec2(12.9898, 78.233))) * 43758.5453) - .5;
        c += noise * aurexa_fx.y * .10;
    }
    c = clamp(c, vec3(0.0), vec3(1.0));
    vec3 low = c / 12.92;
    vec3 high = pow((c + 0.055) / 1.055, vec3(2.4));
    vec3 linearColor = mix(low, high, step(vec3(0.04045), c));
    return mix(color, linearColor, aurexa_grade.x);
}

#ifdef GAMMA_CORRECT
vec3 legacyGamma(vec3 color)
{
    vec3 c = 1. - clamp(color, vec3(0.), vec3(1.));
    c = 1. - pow(c, vec3(gamma)); // s/b inverted already CPU-side

    return c;
}
#endif

void main()
{
    //this is the one of the rare spots where diffuseRect contains linear color values (not sRGB)
    vec4 diff = texture(diffuseRect, vary_fragcoord);
    if ((aurexa_cutout != 0 && diff.a <= 0.0) ||
        (aurexa_black_background != 0 && all(lessThanEqual(abs(diff.rgb), vec3(0.000001))))) {
        frag_color = vec4(0.0, 0.0, 0.0, diff.a);
        return;
    }
    if(aurexa_grade.x>0.0 && aurexa_fx.z>0.0){
        vec2 delta=(vary_fragcoord-.5)*aurexa_fx.z*aurexa_grade.x*.006;
        vec4 red=texture(diffuseRect,clamp(vary_fragcoord+delta,0.0,1.0));
        vec4 blue=texture(diffuseRect,clamp(vary_fragcoord-delta,0.0,1.0));
        // Shift color inside opaque subjects, never across the cutout or hair
        // coverage edge. Hidden background RGB must not become a colored rim.
        if(aurexa_cutout == 0 || min(diff.a,min(red.a,blue.a)) >= 0.999){
            diff.r=red.r;
            diff.b=blue.b;
        }
    }

#ifndef NO_POST
    diff.rgb = aurexaColorGrade(toneMap(diff.rgb));
#else
    diff.rgb = aurexaColorGrade(clamp(diff.rgb, vec3(0.0), vec3(1.0)));
#endif

#ifdef GAMMA_CORRECT
    diff.rgb = linear_to_srgb(diff.rgb);

#ifdef LEGACY_GAMMA
    diff.rgb = legacyGamma(diff.rgb);
#endif

#endif

    if (aurexa_rp_desaturation > 0.0)
    {
        float gray = dot(diff.rgb, vec3(0.2126, 0.7152, 0.0722));
        diff.rgb = mix(diff.rgb, vec3(gray), aurexa_rp_desaturation);
    }
    diff.rgb = clamp(diff.rgb, vec3(0.0), vec3(1.0)); // We should always be 0-1 past this point

    //debugExposure(diff.rgb);
    frag_color = diff;
}

