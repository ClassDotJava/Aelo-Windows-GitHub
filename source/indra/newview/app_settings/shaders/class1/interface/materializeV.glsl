// SPDX-License-Identifier: LGPL-2.1-only
uniform mat4 modelview_projection_matrix;
uniform vec4 materialize_origin[48];
uniform vec4 materialize_state[48];
uniform vec3 materialize_right;

out vec2 materialize_uv;
flat out vec4 materialize_controls;
flat out int materialize_part;

const vec2 quad[6] = vec2[6](vec2(0, 0), vec2(1, 0), vec2(1, 1),
                             vec2(0, 0), vec2(1, 1), vec2(0, 1));

void main()
{
    vec4 subject = materialize_origin[gl_InstanceID];
    materialize_controls = materialize_state[gl_InstanceID];
    materialize_part = gl_VertexID / 6;
    vec2 uv = quad[gl_VertexID % 6];
    materialize_uv = uv;

    vec3 point = subject.xyz;
    if (materialize_part == 0)
    {
        point.xy += (uv * 2.0 - 1.0) * clamp(subject.w * 0.26, 0.24, 0.78);
    }
    else
    {
        if (materialize_controls.z < 0.5)
        {
            gl_Position = vec4(2, 2, 2, 1);
            return;
        }
        // Wider and taller than the figure itself (0.64 x 1.0 of the height),
        // leaving room for its glow, scan ring and rising motes.
        point += materialize_right * ((uv.x - 0.5) * subject.w * 0.9);
        point.z += uv.y * subject.w * 1.1;
    }
    gl_Position = modelview_projection_matrix * vec4(point, 1.0);
}
