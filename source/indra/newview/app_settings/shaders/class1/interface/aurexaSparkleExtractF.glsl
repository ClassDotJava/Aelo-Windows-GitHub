// Aurexa original highlight extraction. SPDX-License-Identifier: LGPL-2.1-only
/*[EXTRA_CODE_HERE]*/
out vec4 frag_color;
in vec2 tc;
uniform sampler2D diffuseRect;
uniform sampler2D specularRect;
uniform sampler2D normalMap;
uniform sampler2D depthMap;
uniform float aurexaThreshold;
uniform int aurexaMaterialsOnly;
uniform int aurexaSparkleDebug;
uniform float aeloPhotoScale;     // how much larger than the screen a photo is

// Diamond fire: tiny stones on shiny, finely detailed surfaces (pave, iced
// chains) each get their own facet. A stone flashes when its facet lines up
// with the light and your eye, in a spectral colour, like real diamonds.
uniform int aurexaFireEnabled;
uniform mat4 aurexaInvProj;      // screen to view space
uniform mat4 aurexaInvView;      // view to world space, so stones stay put
uniform vec3 aurexaLightDir;     // sun or moon, view space
uniform vec4 aurexaFireShape;    // stones per metre, share of stones that can flash, facet spread, flash sharpness
uniform vec3 aurexaFireLook;     // colour (0 white .. 1 rainbow), twinkle, time

float brightness(vec3 color) { return max(color.r, max(color.g, color.b)); }

vec3 unpackNormal(vec4 norm)
{
    vec2 fenc = norm.xy * 4.0 - 2.0;
    float f = dot(fenc, fenc);
    float g = sqrt(max(0.0, 1.0 - f / 4.0));
    return normalize(vec3(fenc * g, 1.0 - f / 2.0));
}

vec3 hash3(vec3 p)
{
    p = fract(p * vec3(443.897, 441.423, 437.195));
    p += dot(p, p.yzx + 19.19);
    return fract((p.xxy + p.yzz) * p.zyx);
}

vec3 spectrum(float h)
{
    return clamp(abs(fract(h + vec3(0.0, 2.0/3.0, 1.0/3.0)) * 6.0 - 3.0) - 1.0, 0.0, 1.0);
}

float reflectiveness(vec2 uv)
{
    vec4 normal = texture(normalMap, uv);
    vec4 spec = texture(specularRect, uv);
    return GET_GBUFFER_FLAG(normal.w, GBUFFER_FLAG_HAS_PBR) ?
        1.0 - smoothstep(0.2, 0.5, spec.g) : smoothstep(0.015, 0.12, brightness(spec.rgb));
}

vec3 diamondFire(vec2 pixel, float depth)
{
    float shiny = reflectiveness(tc);
    if (shiny < 0.2) return vec3(0);
    // Pave reads as many tiny facets: the stored normal changes quickly
    // between neighbouring pixels. Smooth metal and glass stay calm.
    vec3 n = unpackNormal(texture(normalMap, tc));
    float detail = 0.0;
    detail = max(detail, length(n - unpackNormal(texture(normalMap, tc + vec2(pixel.x, 0)))));
    detail = max(detail, length(n - unpackNormal(texture(normalMap, tc - vec2(pixel.x, 0)))));
    detail = max(detail, length(n - unpackNormal(texture(normalMap, tc + vec2(0, pixel.y)))));
    detail = max(detail, length(n - unpackNormal(texture(normalMap, tc - vec2(0, pixel.y)))));
    float pave = smoothstep(0.03, 0.18, detail);
    if (pave <= 0.0) return vec3(0);

    vec4 ndc = vec4(tc * 2.0 - 1.0, depth * 2.0 - 1.0, 1.0);
    vec4 view = aurexaInvProj * ndc;
    view /= view.w;
    vec3 world = (aurexaInvView * vec4(view.xyz, 1.0)).xyz;

    // One stone per cell, fixed to the surface in the world.
    vec3 cell = floor(world * aurexaFireShape.x);
    vec3 seed = hash3(cell);
    if (seed.x > aurexaFireShape.y) return vec3(0);
    vec3 inside = fract(world * aurexaFireShape.x) - 0.5;
    float point = 1.0 - smoothstep(0.12, 0.36, length(inside));
    if (point <= 0.0) return vec3(0);

    vec3 facet = normalize(n + (hash3(cell + 17.0) * 2.0 - 1.0) * aurexaFireShape.z);
    vec3 eye = normalize(-view.xyz);
    float sharp = aurexaFireShape.w;
    // The sun or moon, and a soft light from above the camera so rooms and
    // night scenes still sparkle.
    float flash = pow(max(dot(facet, normalize(normalize(aurexaLightDir) + eye)), 0.0), sharp);
    flash = max(flash, 0.6 * pow(max(dot(facet, normalize(normalize(vec3(0.35, 0.8, 0.5)) + eye)), 0.0), sharp));
    // A gentle twinkle so stones breathe even when nothing moves.
    float twinkle = mix(1.0, 0.55 + 0.45 * sin(aurexaFireLook.z * (2.0 + seed.y * 4.0) + seed.z * 6.2832), aurexaFireLook.y);
    // Fire: the colour depends on the stone and the angle you see it from.
    vec3 colour = mix(vec3(1.0), spectrum(fract(seed.z + dot(facet, eye) * 1.7)), aurexaFireLook.x);
    return colour * flash * twinkle * point * pave * shiny;
}

void main()
{
    frag_color = vec4(0);
    vec2 pixel = max(aeloPhotoScale, 1.0) / vec2(textureSize(diffuseRect, 0));
    if (any(lessThan(tc, pixel*2.0)) || any(greaterThan(tc, vec2(1)-pixel*2.0))) return;
    if (aurexaSparkleDebug == 3) { frag_color = vec4(texture(diffuseRect, tc).rgb, 1); return; }
    if (aurexaSparkleDebug == 4) { frag_color = vec4(vec3(texture(depthMap, tc).r), 1); return; }
    // Exclude sky. UI/HUD is drawn later and never feeds this effect.
    float depth = texture(depthMap, tc).r;
    if (depth >= 0.999999) return;

    vec3 fire = aurexaFireEnabled != 0 ? diamondFire(pixel, depth) : vec3(0);

    if (aurexaMaterialsOnly != 0 && reflectiveness(tc) < 0.1)
    {
        frag_color = vec4(clamp(fire, vec3(0), vec3(1)), 0);
        return;
    }
    vec3 color = texture(diffuseRect, tc).rgb;
    float peak = brightness(color);
    vec3 highlight = vec3(0);
    if (peak > aurexaThreshold)
    {
        float average = 0.0;
        float neighborMax = 0.0;
        for (int axis = 0; axis < 4; ++axis)
        {
            vec2 direction = axis == 0 ? vec2(1,0) : axis == 1 ? vec2(-1,0) : axis == 2 ? vec2(0,1) : vec2(0,-1);
            neighborMax = max(neighborMax, brightness(texture(diffuseRect, tc+direction*pixel).rgb));
            average += brightness(texture(diffuseRect, tc+direction*pixel*2.0).rgb) * 0.25;
        }
        // Broad white areas and ordinary edges do not generate a sheet of glitter.
        float isolated = smoothstep(0.015, 0.12, peak-average);
        float localPeak = smoothstep(-0.005, 0.015, peak-neighborMax);
        float strength = smoothstep(aurexaThreshold, 1.0, peak) * isolated * localPeak;
        highlight = clamp(color, vec3(0), vec3(1))*strength;
    }
    frag_color = vec4(clamp(max(highlight, fire), vec3(0), vec3(1)), 0);
}
