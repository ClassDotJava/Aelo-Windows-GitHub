// SPDX-License-Identifier: LGPL-2.1-only
// MONO lens. The input is the tone-mapped world, before the viewer UI.

/*[EXTRA_CODE_HERE]*/

out vec4 frag_color;
in vec2 vary_fragcoord;
uniform sampler2D diffuseRect;
uniform sampler2D depthMap;
uniform vec4 monoGrade;  // EV multiplier in display space, saturation, warmth, vignette
uniform vec4 monoLens;   // blur, focus in metres, projection zz, projection wz
uniform vec3 monoTile;   // tile column, row, inverse zoom

// Signed circle of confusion. Compare in reciprocal metres so a distant
// background softens naturally and the sky stays finite at depth one.
float confusion(vec2 uv)
{
    float ndc = textureLod(depthMap, uv, 0.0).r * 2.0 - 1.0;
    return 1.0 - monoLens.y * abs((ndc + monoLens.z) / monoLens.w);
}

vec3 aperture(vec2 uv, vec3 colour)
{
    float difference = confusion(uv);
    float blur = smoothstep(0.07, 0.94, abs(difference)) * monoLens.x;
    if (blur < 0.012) return colour;

    vec2 resolution = vec2(textureSize(diffuseRect, 0));
    vec2 radius = min(8.0, resolution.y * 0.006) * blur / resolution;
    vec2 border = 0.5 / resolution;
    // A fixed sunflower disc keeps the blur still on an idle camera.
    vec2 axis = vec2(1.0, 0.0);
    const mat2 turn = mat2(-0.737369, 0.675490, -0.675490, -0.737369);
    vec3 sum = colour;
    float weight = 1.0;
    for (int i = 0; i < 16; ++i)
    {
        axis = turn * axis;
        vec2 coord = uv + radius * axis * sqrt((float(i) + 0.5) / 16.0);
        coord = clamp(coord, border, 1.0 - border);
        // Keep in-focus hair, glass and silhouettes out of the background.
        float w = smoothstep(0.0, 0.22, sign(difference) * confusion(coord));
        sum += w * textureLod(diffuseRect, coord, 0.0).rgb;
        weight += w;
    }
    return sum / weight;
}

void main()
{
    vec2 uv = vary_fragcoord;
    vec4 src = texture(diffuseRect, uv);
    vec3 c = src.rgb;
    if (monoLens.x > 0.0) c = aperture(uv, c);
    c *= monoGrade.x;
    c *= vec3(1.0 + 0.19 * monoGrade.z, 1.0 + 0.025 * monoGrade.z, 1.0 - 0.18 * monoGrade.z);
    float luma = dot(c, vec3(0.2126, 0.7152, 0.0722));
    c = mix(vec3(luma), c, monoGrade.y);
    vec2 p = 2.0 * (uv + monoTile.xy) * monoTile.z - 1.0;
    c *= 1.0 - 0.82 * monoGrade.w * smoothstep(0.20, 1.90, dot(p, p));
    frag_color = vec4(clamp(c, 0.0, 1.0), src.a);
}
