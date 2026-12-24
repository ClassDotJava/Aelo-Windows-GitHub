/**
 * @file class1/deferred/aeloPhotoBlurF.glsl
 * Aelo photo mode: the small helper pictures its effects read from.
 * One job at a time, chosen by aeloPhotoJob.
 *
 * SPDX-License-Identifier: LGPL-2.1-only
 */

/*[EXTRA_CODE_HERE]*/

out vec4 frag_color;

in vec2 vary_fragcoord;

uniform sampler2D diffuseRect;      // the picture, or what is being blurred
uniform sampler2D lightMap;         // red: the people in it
uniform sampler2D bloomMap;         // a second or earlier picture
uniform sampler2D emissiveRect;     // a third picture, or the picture softly blurred

uniform int aeloPhotoJob;
uniform vec4 aeloPhotoStep;         // xy: one step, z: amount, w: width over height

float light(vec3 c) { return dot(c, vec3(0.2627, 0.678, 0.0593)); }

// Soft round circles behind the people. They are left out of the blur, so
// they leave no glow of themselves around their own edge.
vec4 circles(vec2 tc)
{
    vec3 sum = vec3(0.0);
    float all = 0.0;
    for (int i = 0; i < 72; ++i)
    {
        float r = sqrt((float(i) + 0.5) / 72.0), a = float(i) * 2.399963;
        vec2 at = tc + vec2(cos(a) / aeloPhotoStep.w, sin(a)) * r * aeloPhotoStep.z;
        vec3 c = texture(diffuseRect, at).rgb;
        c *= c;
        float l = light(c);
        // Bright lamps stay bright as they spread, and each circle has a rim.
        float w = (1.0 - texture(lightMap, at).r * 0.995) * (1.0 + 7.0 * smoothstep(0.12, 0.80, l) * (0.7 + 0.6 * r));
        sum += c * w;
        all += w;
    }
    return vec4(sqrt(sum / max(all, 0.0001)), 1.0);
}

void main()
{
    vec2 tc = vary_fragcoord.xy;
    if (aeloPhotoJob == 0)
    {
        frag_color = circles(tc);
    }
    else if (aeloPhotoJob == 1)
    {
        // Only small bright spots: lighter than all that is around them. A white wall
        // or the sky hardly counts, and neither do skin and clothes.
        vec3 c = vec3(0.0);
        for (int i = 0; i < 4; ++i)
            c += texture(diffuseRect, tc + (vec2(i & 1, i >> 1) - 0.5) * aeloPhotoStep.xy).rgb * 0.25;
        float l = light(c), round0 = 0.0;
        for (int i = 0; i < 6; ++i)
        {
            float a = float(i) * 1.0472;
            round0 = max(round0, light(texture(emissiveRect, tc + vec2(cos(a) / aeloPhotoStep.w, sin(a)) * 0.034).rgb));
        }
        float over = l - round0;
        float k = smoothstep(0.05, 0.22, over) * smoothstep(0.32, 0.60, l) + 0.06 * smoothstep(0.70, 0.95, l);
        frag_color = vec4(min(c * k * (1.0 + l) * (1.0 - 0.82 * texture(lightMap, tc).r), vec3(1.0)), 1.0);
    }
    else if (aeloPhotoJob == 2)
    {
        vec4 sum = vec4(0.0);
        float all = 0.0;
        for (int i = -7; i <= 7; ++i)
        {
            float w = exp(-float(i * i) / 22.0);
            sum += texture(diffuseRect, tc + aeloPhotoStep.xy * float(i)) * w;
            all += w;
        }
        frag_color = sum / all;
    }
    else if (aeloPhotoJob == 3)
    {
        // Smooth the staircase that a picture's depth always has.
        float m = texture(diffuseRect, tc).r * 0.28;
        for (int y = -1; y <= 1; ++y)
            for (int x = -1; x <= 1; ++x)
                if (x != 0 || y != 0) m += texture(diffuseRect, tc + vec2(x, y) * aeloPhotoStep.xy).r * 0.09;
        frag_color = vec4(m, m, m, 1.0);
    }
    else if (aeloPhotoJob == 4)
    {
        // Trails: red is how light the person was here, alpha how lately.
        vec4 before = texture(bloomMap, tc);
        float m = texture(lightMap, tc).r, l = light(texture(diffuseRect, tc).rgb);
        before.a = max(0.0, before.a - aeloPhotoStep.z);
        frag_color = mix(before, vec4(l, l, l, 1.0), step(0.5, m));
    }
    else
    {
        vec3 c = texture(diffuseRect, tc).rgb + texture(bloomMap, tc).rgb + texture(emissiveRect, tc).rgb * 0.8;
        frag_color = vec4(min(c, vec3(1.0)), 1.0);
    }
}
