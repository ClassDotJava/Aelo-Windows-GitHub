/** Aurexa selected legacy gem lighting. SPDX-License-Identifier: LGPL-2.1-only */
/*[EXTRA_CODE_HERE]*/
// x: glint strength, y: colored environment contribution, z: artistic fire, w: angular width.
uniform vec4 aurexaGemParameters;
uniform int aurexaGemDebug;

vec3 aurexaGemUnit(vec3 v)
{
    return v * inversesqrt(max(dot(v, v), 1e-8));
}
float aurexaGemPeak(vec3 n, vec3 h, float width, float footprint)
{
    // Chord distance is stable near alignment, unlike acos(dot(n,h)).
    float distanceToPeak = length(n - h);
    float filteredWidth = width + footprint;
    float peak = 1.0 - smoothstep(filteredWidth * 0.3, filteredWidth, distanceToPeak);
    // Fade unresolved facets instead of forcing mip zero or making large noisy flashes.
    float coverage = width / filteredWidth;
    return peak * coverage * coverage;
}
vec3 aurexaGemLighting(vec3 n, vec3 pos, vec3 lightDir, vec3 incident,
                       vec3 reflected, vec4 spec, float env, float visibility,
                       float emissive, float footprint)
{
    vec3 v = aurexaGemUnit(-pos);
    vec3 l = aurexaGemUnit(lightDir);
    vec3 h = aurexaGemUnit(v + l);
    // This axis follows the light/view plane, not screen coordinates or a clock.
    vec3 axis = aurexaGemUnit(l - h * dot(l, h));
    float width = aurexaGemParameters.w;
    float split = width * 1.5 * aurexaGemParameters.z;
    vec3 peaks = vec3(
        aurexaGemPeak(n, aurexaGemUnit(h + axis * split), width, footprint),
        aurexaGemPeak(n, h, width, footprint),
        aurexaGemPeak(n, aurexaGemUnit(h - axis * split), width, footprint));
    float glossMask = smoothstep(0.1, 0.6, spec.a);
    vec3 tint = max(spec.rgb, vec3(0.0));
    // Selected legacy environment sampling already uses the perturbed facet normal.
    // Preserve specular color here; the upstream legacy environment mix ignores it.
    vec3 coloredReflection = max(reflected, vec3(0.0)) * tint * clamp(env, 0.0, 1.0)
                             * aurexaGemParameters.y * 0.5;
    vec3 glint = peaks * max(incident, vec3(0.0)) * tint
                 * max(dot(n, l), 0.0) * clamp(visibility, 0.0, 1.0)
                 * aurexaGemParameters.x * 4.0;
    vec3 contribution = (coloredReflection + glint) * glossMask * (1.0 - clamp(emissive, 0.0, 1.0));
    // Bound the added linear HDR energy with a hue-preserving scale.
    float peak = max(contribution.r, max(contribution.g, contribution.b));
    contribution *= min(1.0, 2.0 / max(peak, 1e-6));
    return contribution;
}
vec3 aurexaGemDebugColor(vec3 normalColor, vec3 contribution, vec3 specular)
{
    if (aurexaGemDebug == 1) return vec3(0.0, 1.0, 0.6);
    if (aurexaGemDebug == 2) return max(specular, vec3(0.0));
    if (aurexaGemDebug == 3) return contribution;
    return normalColor + contribution;
}

// Experimental legacy environment response. This is not a replacement renderer.
// Pre-PBR material rendering mixed the environment directly, without the extra
// envIntensity * Fresnel * 0.5 attenuation in the current legacy probe path.
// Keep current probe sampling, perturbed normals, HDR and tone mapping intact.
uniform float aurexaLegacyReflectionStrength;
uniform int aurexaLegacyReflectionDebug;
uniform float aurexaLegacySpecularRecovery;
float aurexaLegacyWeight(vec4 spec, float env, float emissive)
{
    float gloss = smoothstep(0.15, 0.60, spec.a);
    float specular = smoothstep(0.01, 0.10, max(spec.r, max(spec.g, spec.b)));
    return clamp(aurexaLegacyReflectionStrength, 0.0, 1.0)
                 * gloss * specular * (1.0 - clamp(emissive, 0.0, 1.0));
}
void aurexaLegacyHighlights(inout vec3 color, vec3 directSpecular, vec4 spec, float env, float emissive)
{
    if (aurexaLegacyReflectionStrength <= 0.0) return;
    float weight = aurexaLegacyWeight(spec, env, emissive);
    // Specular eligibility is independent of environment intensity. A normal
    // texture is optional: the material shader already uses mesh normals.
    float environmentWeight = weight * smoothstep(0.02, 0.20, env);
    float highlightWeight = weight * smoothstep(0.55, 0.95, spec.a);
    float gain = clamp(env, 0.0, 1.0) * environmentWeight
               + clamp(aurexaLegacySpecularRecovery, 0.0, 3.0) * highlightWeight;
    vec3 restored = max(directSpecular, vec3(0.0)) * gain;
    weight = max(environmentWeight, highlightWeight);
    color += restored;
    if (aurexaLegacyReflectionDebug == 1) color = mix(color, vec3(0.0, 1.0, 0.25), weight);
    if (aurexaLegacyReflectionDebug == 2) color = mix(color, max(spec.rgb, vec3(0.0)), weight);
    if (aurexaLegacyReflectionDebug == 3) color = restored;
}
void aurexaLegacyReflection(inout vec3 color, vec3 beforeEnv, vec3 reflection,
                            vec4 spec, float env, float emissive)
{
    if (aurexaLegacyReflectionStrength <= 0.0) return;
    float weight = aurexaLegacyWeight(spec, env, emissive);
    weight *= smoothstep(0.02, 0.20, env);
    // A convex mix, not additive glitter or an exposure boost. Reflection color
    // comes from the scene; existing direct specular still uses the specular map.
    vec3 legacy = mix(beforeEnv, max(reflection, vec3(0.0)), clamp(env, 0.0, 1.0));
    color = mix(color, legacy, weight);
}

// Optional automatic facet glints. Reflection-vector alignment follows the old
// legacy direct-specular geometry, but this bounded analytic lobe is an artistic
// compatibility effect, not a reconstruction of the old lightFunc lookup.
// x: strength (zero disables), y: angular chord width. No clock or random seed.
uniform vec2 aurexaLegacyFacetParameters;
void aurexaLegacyFacetGlints(inout vec3 color, vec3 normal, vec3 pos,
                             vec3 lightDir, vec3 incident, vec4 spec,
                             float visibility, float emissive, float footprint)
{
    if (aurexaLegacyReflectionStrength <= 0.0) return;
    // Leave existing diagnostic views untouched.
    if (aurexaLegacyReflectionDebug > 0 && aurexaLegacyReflectionDebug < 4) return;
    vec3 contribution = vec3(0.0);
    if (aurexaLegacyFacetParameters.x > 0.0)
    {
        vec3 tint = max(spec.rgb, vec3(0.0));
        float brightest = max(tint.r, max(tint.g, tint.b));
        float darkest = min(tint.r, min(tint.g, tint.b));
        // Restrict this effect to colored, very glossy legacy specular. White
        // silver chains are deliberately excluded; this is not semantic tagging.
        float chroma = (brightest - darkest) / max(brightest, 1e-5);
        float mask = smoothstep(0.15, 0.65, chroma)
                   * smoothstep(0.65, 0.95, spec.a)
                   * smoothstep(0.01, 0.10, brightest)
                   * (1.0 - clamp(emissive, 0.0, 1.0));
        vec3 n = aurexaGemUnit(normal);
        vec3 v = aurexaGemUnit(-pos);
        vec3 l = aurexaGemUnit(lightDir);
        vec3 reflection = reflect(-v, n);
        float width = clamp(aurexaLegacyFacetParameters.y, 0.01, 0.12);
        // Derivative filtering fades unresolved facets instead of forcing mip 0.
        float filterWidth = min(max(footprint, 0.0) * 2.0, 1.0);
        float peak = aurexaGemPeak(reflection, l, width, filterWidth);
        float facing = smoothstep(0.0, 0.15, dot(n, l))
                     * smoothstep(0.0, 0.15, dot(n, v));
        contribution = tint * max(incident, vec3(0.0)) * peak * facing
                     * clamp(visibility, 0.0, 1.0) * mask
                     * clamp(aurexaLegacyReflectionStrength, 0.0, 1.0)
                     * clamp(aurexaLegacyFacetParameters.x, 0.0, 4.0) * 4.0;
        float maximum = max(contribution.r, max(contribution.g, contribution.b));
        contribution *= min(1.0, 4.0 / max(maximum, 1e-6));
    }
    if (aurexaLegacyReflectionDebug == 4) color = contribution;
    else color += contribution;
}
