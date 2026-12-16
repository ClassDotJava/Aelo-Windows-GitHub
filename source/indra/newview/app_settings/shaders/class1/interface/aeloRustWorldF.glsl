// SPDX-License-Identifier: LGPL-2.1-only
// Aelo Rust main view: shows Rust's world picture and writes its depth, so
// OpenGL overlays drawn afterwards (name tags, outlines, beacons) hide behind
// walls. The depth sits in the same shared picture, packed into 24 bits of
// colour (red highest) just below the frame.

out vec4 frag_color;

uniform sampler2D diffuseMap;
uniform vec4 aeloRustDepth;      // Rust near, Rust far (Rust units), Rust units per metre, frame height in rows
uniform vec4 aeloRustProjection; // OpenGL projection [2][2] and [3][2], 1 when depth is present

in vec2 vary_texcoord0;

void main()
{
    ivec2 size = textureSize(diffuseMap, 0);
    ivec2 texel = clamp(ivec2(vary_texcoord0 * vec2(size)), ivec2(0), size - ivec2(1));
    vec3 world = texelFetch(diffuseMap, texel, 0).rgb;
    // Only the live display carries Spirit Sight. Photo files keep their color.
    frag_color = vec4(mix(world, vec3(dot(world, vec3(.2126, .7152, .0722))), aeloRustProjection.w), 1.0);
    float depth = 1.0;
    if (aeloRustProjection.z > 0.5)
    {
        vec3 bytes = floor(texelFetch(diffuseMap, texel + ivec2(0, int(aeloRustDepth.w)), 0).rgb * 255.0 + 0.5);
        float raw = (bytes.r * 65536.0 + bytes.g * 256.0 + bytes.b) / 16777215.0;
        if (raw < 1.0)
        {
            // Rust's depth back to metres along the view, then into OpenGL's.
            float near_clip = aeloRustDepth.x, far_clip = aeloRustDepth.y;
            float metres = near_clip * far_clip / (far_clip - raw * (far_clip - near_clip)) / aeloRustDepth.z;
            float ndc = (aeloRustProjection.y - aeloRustProjection.x * metres) / metres;
            depth = clamp(ndc * 0.5 + 0.5, 0.0, 1.0);
        }
    }
    gl_FragDepth = depth;
}
