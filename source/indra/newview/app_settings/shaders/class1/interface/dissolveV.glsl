// SPDX-License-Identifier: LGPL-2.1-only
// One clipped screen rectangle for each arriving object.
uniform vec4 dissolve_rect[24];
uniform vec4 dissolve_centre[24];
uniform vec4 dissolve_extent[24];
uniform vec4 dissolve_rotation[24];

out vec2 arrival_uv;
flat out vec4 arrival_centre;
flat out vec4 arrival_extent;
flat out vec4 arrival_rotation;
flat out vec4 arrival_rect;

void main()
{
    vec4 bounds = dissolve_rect[gl_InstanceID];
    vec2 corner = vec2(float(gl_VertexID & 1), float(gl_VertexID >> 1));
    vec2 xy = mix(bounds.xy, bounds.zw, corner);
    gl_Position = vec4(xy, 0.0, 1.0);
    arrival_uv = xy * 0.5 + 0.5;
    arrival_rect = bounds;
    arrival_centre = dissolve_centre[gl_InstanceID];
    arrival_extent = dissolve_extent[gl_InstanceID];
    arrival_rotation = dissolve_rotation[gl_InstanceID];
}
