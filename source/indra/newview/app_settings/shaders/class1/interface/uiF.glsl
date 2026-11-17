/**
 * @file uiF.glsl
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

out vec4 frag_color;

uniform sampler2D diffuseMap;
uniform vec3 aeloMaterial;

in vec2 vary_texcoord0;
in vec4 vertex_color;

void main()
{
    if (aeloMaterial.x > 0.0)
    {
        vec4 scene = textureLod(diffuseMap, vary_texcoord0.xy, aeloMaterial.y);
        float luminance = dot(scene.rgb, vec3(0.2126, 0.7152, 0.0722));
        float grain = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)))) - 0.5;
        vec3 color = clamp(mix(vec3(luminance), scene.rgb, aeloMaterial.x) + grain * aeloMaterial.z, 0.0, 1.0);
        frag_color = vertex_color * vec4(color, 1.0);
    }
    else
    {
        frag_color = vertex_color * texture(diffuseMap, vary_texcoord0.xy);
    }
}
