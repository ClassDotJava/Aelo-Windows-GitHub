/**
 * @file class3/deferred/softenLightF.glsl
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

#define FLT_MAX 3.402823466e+38

out vec4 frag_color;

const float M_PI = 3.14159265;

#if defined(HAS_SUN_SHADOW) || defined(HAS_SSAO)
uniform sampler2D lightMap;
#endif

uniform sampler2D     lightFunc;

uniform float blur_size;
uniform float blur_fidelity;

#if defined(HAS_SSAO)
uniform float ssao_irradiance_scale;
uniform float ssao_irradiance_max;
#endif

// Inputs
uniform vec4 clipPlane;
uniform mat3 env_mat;
uniform mat3  ssao_effect_mat;
uniform vec3 sun_dir;
uniform vec3 moon_dir;
uniform int  sun_up_factor;
uniform int classic_mode;

in vec2 vary_fragcoord;

uniform mat4 inv_proj;
uniform vec2 screen_res;

vec4 getNorm(vec2 pos_screen);
vec4 getPositionWithDepth(vec2 pos_screen, float depth);

void calcAtmosphericVarsLinear(vec3 inPositionEye, vec3 norm, vec3 light_dir, out vec3 sunlit, out vec3 amblit, out vec3 atten, out vec3 additive);
vec3  atmosFragLightingLinear(vec3 l, vec3 additive, vec3 atten);
vec3  scaleSoftClipFragLinear(vec3 l);

// reflection probe interface
void sampleReflectionProbes(inout vec3 ambenv, inout vec3 glossenv,
    vec2 tc, vec3 pos, vec3 norm, float glossiness, bool transparent, vec3 amblit_linear);
void sampleReflectionProbesLegacy(inout vec3 ambenv, inout vec3 glossenv, inout vec3 legacyenv,
        vec2 tc, vec3 pos, vec3 norm, float glossiness, float envIntensity, bool transparent, vec3 amblit_linear);
vec3 aurexaGemLighting(vec3 n, vec3 pos, vec3 lightDir, vec3 incident,
                       vec3 reflected, vec4 spec, float env, float visibility,
                       float emissive, float footprint);
vec3 aurexaGemDebugColor(vec3 normalColor, vec3 contribution, vec3 specular);

void applyGlossEnv(inout vec3 color, vec3 glossenv, vec4 spec, vec3 pos, vec3 norm);
void aurexaLegacyFacetGlints(inout vec3 color, vec3 normal, vec3 pos,
    vec3 lightDir, vec3 incident, vec4 spec, float visibility, float emissive, float footprint);
void aurexaLegacyHighlights(inout vec3 color, vec3 directSpecular, vec4 spec, float env, float emissive);
void aurexaLegacyReflection(inout vec3 color, vec3 beforeEnv, vec3 reflection,
                            vec4 spec, float env, float emissive);
void applyLegacyEnv(inout vec3 color, vec3 legacyenv, vec4 spec, vec3 pos, vec3 norm, float envIntensity);
float getDepth(vec2 pos_screen);

vec3 linear_to_srgb(vec3 c);
vec3 srgb_to_linear(vec3 c);

uniform vec4 waterPlane;

uniform int cube_snapshot;

uniform float sky_hdr_scale;
uniform int aelo_stable_shadow_filter;
uniform float aelo_material_glints;

void calcHalfVectors(vec3 lv, vec3 n, vec3 v, out vec3 h, out vec3 l, out float nh, out float nl, out float nv, out float vh, out float lightDist);
void calcDiffuseSpecular(vec3 baseColor, float metallic, inout vec3 diffuseColor, inout vec3 specularColor);

vec3 pbrBaseLight(vec3 diffuseColor,
                  vec3 specularColor,
                  float metallic,
                  vec3 pos,
                  vec3 norm,
                  float perceptualRoughness,
                  vec3 light_dir,
                  vec3 sunlit,
                  float scol,
                  vec3 radiance,
                  vec3 irradiance,
                  vec3 colorEmissive,
                  float ao,
                  vec3 additive,
                  vec3 atten);

GBufferInfo getGBuffer(vec2 screenpos);
vec3 clampHDRRange(vec3 color);

void adjustIrradiance(inout vec3 irradiance, float ambocc)
{
    // use sky settings ambient or irradiance map sample, whichever is brighter
    //irradiance = max(amblit_linear, irradiance);

#if defined(HAS_SSAO)
    if (aelo_stable_shadow_filter != 0)
    {
        irradiance *= mix(0.20, 1.0, pow(clamp(ambocc, 0.0, 1.0), 1.35));
        return;
    }
    irradiance = mix(ssao_effect_mat * min(irradiance.rgb*ssao_irradiance_scale, vec3(ssao_irradiance_max)), irradiance.rgb, ambocc);
#endif
}

vec3 materialGlint(vec3 pos, vec3 n, vec3 v, vec3 lightDir, vec3 incident,
    vec3 specular, float gloss, float visibility, float footprint);

void main()
{
    vec2  tc           = vary_fragcoord.xy;
    float depth        = getDepth(tc.xy);
    vec4  pos          = getPositionWithDepth(tc, depth);

    GBufferInfo gb = getGBuffer(tc);
    float gemFootprint = max(length(dFdx(gb.normal)), length(dFdy(gb.normal)));

    vec3 colorEmissive = gb.emissive.rgb;
    float envIntensity = gb.envIntensity;
    vec3  light_dir   = (sun_up_factor == 1) ? sun_dir : moon_dir;

    vec4 baseColor     = gb.albedo;
    vec4 spec        = gb.specular; // NOTE: PBR linear Emissive

#if defined(HAS_SUN_SHADOW) || defined(HAS_SSAO)
    vec2 scol_ambocc = texture(lightMap, vary_fragcoord.xy).rg;
#endif

#if defined(HAS_SUN_SHADOW)
    float scol       = max(scol_ambocc.r, baseColor.a);
#else
    float scol = 1.0;
#endif
#if defined(HAS_SSAO)
    float ambocc     = scol_ambocc.g;
#else
    float ambocc = 1.0;
#endif

    float gemVisibility = scol; // keep the original shadow factor; legacy specular mutates scol
    vec3  color = vec3(0);
    float bloom = 0.0;

    vec3 sunlit;
    vec3 amblit;
    vec3 additive;
    vec3 atten;

    calcAtmosphericVarsLinear(pos.xyz, gb.normal, light_dir, sunlit, amblit, additive, atten);

    if (classic_mode > 0)
        sunlit *= 1.35;

    vec3 sunlit_linear = sunlit;
    vec3 amblit_linear = amblit;

    vec3  radiance  = vec3(0);

    if (GET_GBUFFER_FLAG(gb.gbufferFlag, GBUFFER_FLAG_HAS_PBR))
    {
        vec3 orm = spec.rgb;
        float perceptualRoughness = orm.g;
        float metallic = orm.b;
        float ao = orm.r;

        vec3  irradiance = amblit_linear;

        // PBR IBL
        float authoredGloss = 1.0 - perceptualRoughness;
        if (aelo_material_glints > 0.0)
        {
            float squaredRoughness = perceptualRoughness * perceptualRoughness;
            perceptualRoughness = sqrt(sqrt(min(1.0, squaredRoughness * squaredRoughness +
                min(gemFootprint * gemFootprint * 0.65, 0.04))));
        }
        float gloss = 1.0 - perceptualRoughness;

        sampleReflectionProbes(irradiance, radiance, tc, pos.xyz, gb.normal, gloss, false, amblit_linear);

        adjustIrradiance(irradiance, ambocc);

        vec3 diffuseColor = vec3(0.0);
        vec3 specularColor = vec3(0.0);
        calcDiffuseSpecular(baseColor.rgb, metallic, diffuseColor, specularColor);

        vec3 v = -normalize(pos.xyz);
        if (aelo_stable_shadow_filter != 0)
        {
            // Probe specular visibility also depends on the view angle and
            // lobe width. Leave the direct light and authored AO term intact.
            float noV = clamp(dot(gb.normal, v), 0.0, 1.0);
            float roughness = perceptualRoughness * perceptualRoughness;
            float visibility = pow(max(noV + ambocc, 0.001), exp2(-16.0 * roughness - 1.0)) - 1.0 + ambocc;
            radiance *= mix(0.35, 1.0, clamp(visibility, 0.0, 1.0));
        }
        color = pbrBaseLight(diffuseColor, specularColor, metallic, v, gb.normal, perceptualRoughness, light_dir, sunlit_linear, scol, radiance, irradiance, colorEmissive, ao, additive, atten);
        color += materialGlint(pos.xyz, gb.normal, v, light_dir, sunlit_linear, specularColor,
            authoredGloss, gemVisibility, gemFootprint);
        // Facets also spark with what the piece reflects, so it works indoors and at night.
        if (aelo_material_glints > 0.0)
            color += materialGlint(pos.xyz, gb.normal, v, reflect(-v, gb.normal), max(radiance, amblit_linear * 0.5),
                specularColor, authoredGloss, ambocc, gemFootprint);
    }
    else if (GET_GBUFFER_FLAG(gb.gbufferFlag, GBUFFER_FLAG_HAS_HDRI))
    {
        // actual HDRI sky, just copy color value
        color = colorEmissive.rgb;
    }
    else if (GET_GBUFFER_FLAG(gb.gbufferFlag, GBUFFER_FLAG_SKIP_ATMOS))
    {
        //should only be true of WL sky, port over base color value and scale for fake HDR
#if defined(HAS_EMISSIVE)
        color = colorEmissive.rgb;
#else
        color = baseColor.rgb;
#endif
        color = srgb_to_linear(color);
        color *= sky_hdr_scale;
    }
    else
    {
        // legacy shaders are still writng sRGB to gbuffer
        baseColor.rgb = srgb_to_linear(baseColor.rgb);

        spec.rgb = srgb_to_linear(spec.rgb);

        float da          = clamp(dot(gb.normal, light_dir.xyz), 0.0, 1.0);

        vec3 irradiance = amblit;
        vec3 glossenv = vec3(0);
        vec3 legacyenv = vec3(0);

        sampleReflectionProbesLegacy(irradiance, glossenv, legacyenv, tc, pos.xyz, gb.normal, spec.a, envIntensity, false, amblit_linear);

        adjustIrradiance(irradiance, ambocc);
        if (aelo_stable_shadow_filter != 0)
        {
            glossenv *= mix(0.55, 1.0, ambocc);
            legacyenv *= mix(0.60, 1.0, ambocc);
        }

        // apply lambertian IBL only (see pbrIbl)
        color.rgb = irradiance;

        if (classic_mode > 0)
        {
            da = pow(da,1.2);
            vec3 sun_contrib = vec3(min(da, scol));

            color.rgb = srgb_to_linear(color.rgb * 0.9 + (linear_to_srgb(sun_contrib) * sunlit_linear * 0.7));
            sunlit_linear = srgb_to_linear(sunlit_linear);
        }
        else
        {
            vec3 sun_contrib = min(da, scol) * sunlit_linear;
            color.rgb += sun_contrib;
        }

        color.rgb *= baseColor.rgb;

    vec3 legacyDirectSpecular = vec3(0.0);
        vec3 refnormpersp = reflect(pos.xyz, gb.normal);

        if (spec.a > 0.0)
        {
            vec3  lv = light_dir.xyz;
            vec3  h, l, v = -normalize(pos.xyz);
            float nh, nl, nv, vh, lightDist;
            vec3 n = gb.normal;
            calcHalfVectors(lv, n, v, h, l, nh, nl, nv, vh, lightDist);

            if (nl > 0.0 && nh > 0.0)
            {
                float lit = min(nl*6.0, 1.0);

                float sa = nh;
                float fres = pow(1 - vh, 5) * 0.4+0.5;
                float gtdenom = 2 * nh;
                float gt = max(0,(min(gtdenom * nv / vh, gtdenom * nl / vh)));

                scol *= fres*texture(lightFunc, vec2(nh, spec.a)).r*gt/(nh*nl);
                legacyDirectSpecular = lit*scol*sunlit_linear.rgb*spec.rgb;
                color.rgb += legacyDirectSpecular;
            }

            // add radiance map
            applyGlossEnv(color, glossenv, spec, pos.xyz, gb.normal);

        }

        color.rgb = mix(color.rgb, baseColor.rgb, baseColor.a);

        if (envIntensity > 0.0)
        {  // add environment map
            vec3 beforeEnv = color;
            applyLegacyEnv(color, legacyenv, spec, pos.xyz, gb.normal, envIntensity);
            aurexaLegacyReflection(color, beforeEnv, legacyenv, spec, envIntensity, baseColor.a);
        }
        aurexaLegacyHighlights(color, legacyDirectSpecular, spec, envIntensity, baseColor.a);
        aurexaLegacyFacetGlints(color, gb.normal, pos.xyz, light_dir, sunlit_linear, spec, gemVisibility, baseColor.a, gemFootprint);
        if (aelo_material_glints > 0.0 && baseColor.a < 0.95)
        {
            // Older shiny jewellery: the shiny setting counts as polish.
            vec3 glintView = -normalize(pos.xyz);
            vec3 glintSpecular = max(spec.rgb, vec3(envIntensity));
            float glintGloss = max(spec.a, envIntensity);
            color += materialGlint(pos.xyz, gb.normal, glintView, light_dir, sunlit_linear,
                glintSpecular, glintGloss, gemVisibility * (1.0 - baseColor.a), gemFootprint);
            color += materialGlint(pos.xyz, gb.normal, glintView, reflect(-glintView, gb.normal),
                max(max(glossenv, legacyenv), amblit_linear * 0.5), glintSpecular, glintGloss, ambocc * (1.0 - baseColor.a), gemFootprint);
        }
        if (GET_GBUFFER_FLAG(gb.gbufferFlag, GBUFFER_FLAG_AUREXA_GEM))
        {
            vec3 gem = aurexaGemLighting(gb.normal, pos.xyz, light_dir, sunlit_linear,
                legacyenv, spec, envIntensity, gemVisibility, baseColor.a, gemFootprint);
            color = aurexaGemDebugColor(color, gem, spec.rgb);
        }
   }

    //color.r = classic_mode > 0 ? 1.0 : 0.0;
    float final_scale = 1;
    if (classic_mode > 0)
        final_scale = 1.1;

    frag_color.rgb = clampHDRRange(color.rgb * final_scale); //output linear since local lights will be added to this shader's results
    frag_color.a = 0.0;
}
