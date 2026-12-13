/**
 * @file class1/deferred/aoUtil.glsl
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

uniform sampler2D   noiseMap;
uniform sampler2D   depthMap;

uniform float ssao_radius;
uniform float ssao_max_radius;
uniform float ssao_factor;
uniform float ssao_factor_inv;

uniform mat4 inv_proj;
uniform vec2 screen_res;
uniform int aelo_stable_shadow_filter;
uniform vec4 aelo_light_projection; // UV scale and center of the deferred projection
uniform float aelo_contact_strength;
uniform int aelo_ao_slices;
uniform float aelo_ao_strength; // strength + 1 (0 when unset: full strength)
uniform vec2 aelo_photo_view; // photo pixels per screen pixel, on-screen height (0 on screen)

float aeloAoStrength()
{
    return aelo_ao_strength > 0.0 ? aelo_ao_strength - 1.0 : 1.0;
}

vec2 getScreenCoordinateAo(vec2 screenpos)
{
    vec2 sc = screenpos.xy * 2.0;
    return sc - vec2(1.0, 1.0);
}

float getDepthAo(vec2 pos_screen)
{
    float depth = texture(depthMap, pos_screen).r;
    return depth;
}

vec4 getPositionAo(vec2 pos_screen)
{
    float depth = getDepthAo(pos_screen);
    vec2 sc = getScreenCoordinateAo(pos_screen);
    vec4 ndc = vec4(sc.x, sc.y, 2.0*depth-1.0, 1.0);
    vec4 pos = inv_proj * ndc;
    pos /= pos.w;
    pos.w = 1.0;
    return pos;
}

vec2 getKern(int i)
{
    vec2 kern[8];
    // exponentially (^2) distant occlusion samples spread around origin
    kern[0] = vec2(-1.0, 0.0) * 0.125*0.125;
    kern[1] = vec2(1.0, 0.0) * 0.250*0.250;
    kern[2] = vec2(0.0, 1.0) * 0.375*0.375;
    kern[3] = vec2(0.0, -1.0) * 0.500*0.500;
    kern[4] = vec2(0.7071, 0.7071) * 0.625*0.625;
    kern[5] = vec2(-0.7071, -0.7071) * 0.750*0.750;
    kern[6] = vec2(-0.7071, 0.7071) * 0.875*0.875;
    kern[7] = vec2(0.7071, -0.7071) * 1.000*1.000;

    return kern[i] / screen_res;
}

float contactOcclusionSample(vec3 position, vec3 normal, vec2 uv, vec2 halfTexel, float inverseRadiusSquared)
{
    if (any(lessThan(uv, halfTexel)) || any(greaterThan(uv, 1.0 - halfTexel))) return 0.0;
    vec3 delta = getPositionAo(uv).xyz - position;
    float distanceSquared = dot(delta, delta);
    float attenuation = 1.0 - clamp(distanceSquared * inverseRadiusSquared, 0.0, 1.0);
    float elevation = (dot(normal, delta) - 0.008) * inversesqrt(max(distanceSquared, 0.0001));
    return smoothstep(0.04, 0.56, elevation) * attenuation;
}

float stableAmbientOcclusion(vec3 position, vec3 normal, vec2 uv)
{
    if (ssao_radius <= 0.0 || ssao_max_radius <= 0.0 || ssao_factor <= 0.0 || aelo_contact_strength <= 0.0)
        return 1.0;

    float radius = clamp(ssao_radius * 0.00115, 0.18, 0.95);
    float inverseRadiusSquared = 1.0 / (radius * radius);
    vec2 texel = 1.0 / max(screen_res, vec2(1.0));
    // A large photo darkens the same share of the picture as the screen does.
    float viewHeight = aelo_photo_view.y > 0.0 ? aelo_photo_view.y : screen_res.y;
    float reach = min(ssao_max_radius, 28.0 * clamp(viewHeight / 1080.0, 0.75, 2.0)) * max(aelo_photo_view.x, 1.0);
    vec2 extent = min(radius * aelo_light_projection.xy / max(-position.z, 0.1), texel * reach);
    vec2 pixel = floor(uv * screen_res);
    float phase = fract(52.9829189 * fract(dot(pixel, vec2(0.06711056, 0.00583715))));
    int slices = aelo_ao_slices == 2 || aelo_ao_slices == 4 ? aelo_ao_slices : 3;
    float angle = 3.14159265 * phase / float(slices);
    vec2 direction = vec2(cos(angle), sin(angle));
    mat2 rotateSlice = slices == 3 ? mat2(0.5, 0.8660254, -0.8660254, 0.5) :
        slices == 4 ? mat2(0.7071068, 0.7071068, -0.7071068, 0.7071068) : mat2(0.0, 1.0, -1.0, 0.0);
    float obscurance = 0.0;
    vec2 halfTexel = 0.5 * texel;
    for (int i = 0; i < slices; ++i)
    {
        // Keep the strongest occluder on each side of a slice. A single edge
        // cannot accumulate multiple shadows from several taps along that ray.
        vec2 axis = direction * extent;
        vec2 nearTap = axis * mix(0.16, 0.35, phase);
        vec2 farTap = axis * mix(0.55, 0.93, phase);
        obscurance += max(contactOcclusionSample(position, normal, uv + nearTap, halfTexel, inverseRadiusSquared),
                          contactOcclusionSample(position, normal, uv + farTap, halfTexel, inverseRadiusSquared));
        obscurance += max(contactOcclusionSample(position, normal, uv - nearTap, halfTexel, inverseRadiusSquared),
                          contactOcclusionSample(position, normal, uv - farTap, halfTexel, inverseRadiusSquared));
        direction = rotateSlice * direction;
    }
    // A wider, softer pass: room corners and the space under furniture darken
    // gently, not only tight creases.
    float wide = 0.0;
    vec2 wideExtent = min(extent * 2.6, texel * reach * 2.0);
    vec2 wideDirection = vec2(cos(angle + 0.52), sin(angle + 0.52));
    for (int i = 0; i < slices; ++i)
    {
        vec2 tap = wideDirection * wideExtent * mix(0.45, 0.9, phase);
        wide += contactOcclusionSample(position, normal, uv + tap, halfTexel, inverseRadiusSquared * 0.16);
        wide += contactOcclusionSample(position, normal, uv - tap, halfTexel, inverseRadiusSquared * 0.16);
        wideDirection = rotateSlice * wideDirection;
    }
    obscurance += wide * 0.45;
    float aoStrength = aeloAoStrength();
    float strength = clamp(ssao_factor * 4.5, 0.0, 1.7) * aelo_contact_strength * aoStrength;
    return 1.0 - clamp(obscurance * strength / (2.0 * float(slices)), 0.0, clamp(0.68 * sqrt(max(aoStrength, 0.0)), 0.0, 0.86));
}

//calculate decreases in ambient lighting when crowded out (SSAO)
float calcAmbientOcclusion(vec4 pos, vec3 norm, vec2 pos_screen)
{
    if (aelo_stable_shadow_filter != 0)
    {
        return stableAmbientOcclusion(pos.xyz, norm, pos_screen);
    }
    float ret = 1.0;
    vec3 pos_world = pos.xyz;
    vec2 noise_reflect = texture(noiseMap, pos_screen.xy * (screen_res / 128.0)).xy;

    float angle_hidden = 0.0;
    float points = 0.0;

    float scale = min(ssao_radius / -pos_world.z, ssao_max_radius) * max(aelo_photo_view.x, 1.0);

    int stride = aelo_ao_slices == 2 ? 2 : 1;
    for (int i = 0; i < 8; i += stride)
    {
        vec2 samppos_screen = pos_screen + scale * reflect(getKern(i), noise_reflect);
        vec3 samppos_world = getPositionAo(samppos_screen).xyz;

        vec3 diff = pos_world - samppos_world;
        float dist2 = dot(diff, diff);

        // assume each sample corresponds to an occluding sphere with constant radius, constant x-sectional area
        // --> solid angle shrinking by the square of distance
        //radius is somewhat arbitrary, can approx with just some constant k * 1 / dist^2
        //(k should vary inversely with # of samples, but this is taken care of later)

        float funky_val = (dot((samppos_world - 0.05*norm - pos_world), norm) > 0.0) ? 1.0 : 0.0;
        angle_hidden = angle_hidden + funky_val * min(1.0/dist2, ssao_factor_inv);

        // 'blocked' samples (significantly closer to camera relative to pos_world) are "no data", not "no occlusion"
        float diffz_val = (diff.z > -1.0) ? 1.0 : 0.0;
        points = points + diffz_val;
    }

    angle_hidden = min(ssao_factor*angle_hidden/points*aeloAoStrength(), 1.0);

    float points_val = (points > 0.0) ? 1.0 : 0.0;
    ret = (1.0 - (points_val * angle_hidden));

    ret = max(ret, 0.0);
    return min(ret, 1.0);
}

