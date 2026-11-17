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
float brightness(vec3 color) { return max(color.r, max(color.g, color.b)); }
void main()
{
    frag_color = vec4(0);
    vec2 pixel = 1.0 / vec2(textureSize(diffuseRect, 0));
    if (any(lessThan(tc, pixel*2.0)) || any(greaterThan(tc, vec2(1)-pixel*2.0))) return;
    if (aurexaSparkleDebug == 3) { frag_color = vec4(texture(diffuseRect, tc).rgb, 1); return; }
    if (aurexaSparkleDebug == 4) { frag_color = vec4(vec3(texture(depthMap, tc).r), 1); return; }
    // Exclude sky. UI/HUD is drawn later and never feeds this effect.
    if (texture(depthMap, tc).r >= 0.999999) return;
    if (aurexaMaterialsOnly != 0)
    {
        vec4 normal = texture(normalMap, tc);
        vec4 spec = texture(specularRect, tc);
        float reflective = GET_GBUFFER_FLAG(normal.w, GBUFFER_FLAG_HAS_PBR) ?
            1.0-smoothstep(0.2,0.5,spec.g) : smoothstep(0.015,0.12,brightness(spec.rgb));
        if (reflective < 0.1) return;
    }
    vec3 color = texture(diffuseRect, tc).rgb;
    float peak = brightness(color);
    if (peak <= aurexaThreshold) return;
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
    frag_color = vec4(clamp(color, vec3(0), vec3(1))*strength, 0);
}
