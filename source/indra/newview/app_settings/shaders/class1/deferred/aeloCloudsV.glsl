/**
 * @file class1/deferred/aeloCloudsV.glsl
 * Aelo weather clouds: a screen triangle at the far plane.
 *
 * SPDX-License-Identifier: LGPL-2.1-only
 */

in vec3 position;

out vec2 vary_fragcoord;

void main()
{
    // Depth 1: the depth test then keeps it to open sky.
    gl_Position = vec4(position.xy, 1.0, 1.0);
    vary_fragcoord = position.xy * 0.5 + 0.5;
}
