/**
 * @file previewF.glsl
 *
 * $LicenseInfo:firstyear=2011&license=viewerlgpl$
 * Second Life Viewer Source Code
 * Copyright (C) 2011, Linden Research, Inc.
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

out vec4 frag_color;

uniform sampler2D diffuseMap;
// Aelo: Rig Preview and the outfit recorder mask skin by its alpha layer, so
// what your alpha hides in-world is hidden in the preview. 0 keeps it off.
uniform float aelo_alpha_cutoff;
// Zero keeps the ordinary Rig Preview output. A local double supplies
// opacity and whether the destination is the linear scene target.
uniform vec2 aelo_echo;
// Aelo: the studio that lights the avatar pictures per pixel. x above zero
// turns it on; y is the key light, z the fill light and w the rim light.
uniform vec4 aelo_studio;
// The sky and ground ambient light, the key light's warmth, and 1 for a
// face that is full bright.
uniform vec4 aelo_ambient;
// x: pixels at or above this alpha are left to the solid pass (0 keeps all).
// y: 1 keeps the pixel's own alpha (see-through faces), 0 writes it solid.
// z: 1 when the picture's own alpha hides nothing (a glow mask, or a face
//    with no alpha mode): only the face's colour can fade it.
uniform vec3 aelo_blend;

in vec4 vertex_color;
in vec2 vary_texcoord0;
in vec3 aelo_normal;
in vec4 aelo_tint;

void main()
{
    vec4 texel = texture(diffuseMap,vary_texcoord0.xy);
    if (aelo_studio.x > 0.0)
    {
        if (aelo_blend.z > 0.5) texel.a = 1.0;
        vec4 base = texel * aelo_tint;
        if (base.a < aelo_alpha_cutoff) discard;
        if (aelo_blend.x > 0.0 && base.a >= aelo_blend.x) discard;
        vec3 light = vec3(1.0);
        if (aelo_ambient.w < 0.5)
        {
            vec3 n = aelo_normal;
            float len = length(n);
            n = len > 0.00001 ? n / len : vec3(0.0, 0.0, 1.0);
            // A face seen from behind is lit as if it faced the camera.
            n.z = abs(n.z);
            float up = n.y * 0.5 + 0.5;
            // Soft lights that wrap a little way round the form.
            float key = clamp((dot(n, vec3(0.350, 0.549, 0.759)) + 0.25) / 1.25, 0.0, 1.0);
            float fill = clamp((dot(n, vec3(-0.781, 0.112, 0.614)) + 0.25) / 1.25, 0.0, 1.0);
            float edge = 1.0 - n.z;
            float rim = edge * edge * edge * up;
            vec3 warm = mix(vec3(1.0), vec3(1.0, 0.93, 0.84), aelo_ambient.z);
            light = vec3(mix(aelo_ambient.y, aelo_ambient.x, up))
                + warm * (aelo_studio.y * key)
                + vec3(aelo_studio.z * fill + aelo_studio.w * rim);
        }
        vec3 lit = min(max(base.rgb, vec3(0.0)) * light, vec3(1.0));
        float alpha = aelo_blend.y > 0.5 ? clamp(base.a, 0.0, 1.0) : 1.0;
        // The colour is already multiplied by its alpha, so soft edges and
        // see-through layers sit cleanly over a clear background.
        frag_color = vec4(lit * alpha, alpha);
    }
    else
    {
        vec4 color = texel * vertex_color;
        if (color.a < aelo_alpha_cutoff) discard;
        vec3 rgb = max(color.rgb, vec3(0));
        if (aelo_echo.x > 0.0)
        {
            float ghost = 1.0 - aelo_echo.x;
            rgb = mix(rgb, vec3(0.48, 0.96, 0.90), 0.55 * ghost);
            if (aelo_echo.y > 0.5) rgb = pow(rgb, vec3(2.2));
            frag_color = vec4(rgb, aelo_echo.x);
        }
        else
        {
            // Solid once it passes the cutoff: pictures read the alpha as coverage.
            frag_color = vec4(rgb, 1.0);
        }
    }
}
