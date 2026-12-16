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

in vec4 vertex_color;
in vec2 vary_texcoord0;

void main()
{
    vec4 color = texture(diffuseMap,vary_texcoord0.xy) * vertex_color;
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
