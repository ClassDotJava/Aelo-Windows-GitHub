/**
 * @file class1/deferred/aeloPhotoMaskF.glsl
 * Aelo photo mode: who is in the picture.
 *
 * Every solid pixel close enough to the body of a chosen person (capsules
 * along their joints, with room for hair and clothes) belongs to them. The
 * floor they stand on does not. Red is the person.
 *
 * SPDX-License-Identifier: LGPL-2.1-only
 */

/*[EXTRA_CODE_HERE]*/

out vec4 frag_color;

in vec2 vary_fragcoord;

uniform sampler2D depthMap;
uniform mat4 aeloPhotoUnproject;    // clip space to region space
uniform int aeloPhotoBones;
uniform vec4 aeloPhotoBoneA[80];    // one end; w is the reach around it
uniform vec4 aeloPhotoBoneB[80];    // the other end and its reach
uniform vec4 aeloPhotoFloor[80];    // x: height of the floor under this bone's owner
uniform vec4 aeloPhotoBounds;       // the part of the picture they can be in

void main()
{
    frag_color = vec4(0.0, 0.0, 0.0, 1.0);
    vec2 tc = vary_fragcoord.xy;
    if (aeloPhotoBones < 1 || any(lessThan(tc, aeloPhotoBounds.xy)) || any(greaterThan(tc, aeloPhotoBounds.zw))) return;
    float depth = texture(depthMap, tc).r;
    if (depth >= 1.0) return;
    vec4 p = aeloPhotoUnproject * vec4(vec3(tc, depth) * 2.0 - 1.0, 1.0);
    vec3 pos = p.xyz / p.w;

    float best = 1.0;
    for (int i = 0; i < 80; ++i)
    {
        if (i >= aeloPhotoBones) break;
        vec3 a = aeloPhotoBoneA[i].xyz, along = aeloPhotoBoneB[i].xyz - a, to = pos - a;
        float t = clamp(dot(to, along) / max(dot(along, along), 0.00001), 0.0, 1.0);
        float reach = mix(aeloPhotoBoneA[i].w, aeloPhotoBoneB[i].w, t);
        float over = (length(to - along * t) - reach) / max(reach, 0.01);
        // The ground a person stands on is close to their feet, but is not them.
        over = max(over, (aeloPhotoFloor[i].x - pos.z) * 60.0);
        best = min(best, over);
    }
    frag_color.r = 1.0 - smoothstep(0.0, 0.12, best);
}
