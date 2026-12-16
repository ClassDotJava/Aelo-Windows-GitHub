// SPDX-License-Identifier: LGPL-2.1-only
uniform mat4 modelview_projection_matrix;
uniform vec4 materialize_origin[48]; // feet or object centre in agent space, sweep length
uniform vec4 materialize_state[48];  // progress, opacity, full effect, reveal
uniform vec4 materialize_cells[112]; // centre in local metres, stable seed
uniform vec4 materialize_grid;       // pitch (zero for pads), cos yaw, sin yaw, world object flag
uniform vec4 materialize_rotation;   // world object's local-to-agent quaternion, xyzw
uniform vec4 materialize_motion;

out vec2 materialize_uv;
flat out vec4 materialize_controls;
flat out vec4 materialize_light;
flat out vec2 materialize_tear;      // sideways tear of this slice, flicker
flat out int materialize_part;

const vec2 quad[6] = vec2[6](vec2(0, 0), vec2(1, 0), vec2(1, 1),
                             vec2(0, 0), vec2(1, 1), vec2(0, 1));

float noise(float a, float b)
{
    vec3 p = fract(vec3(a, b, a) * vec3(0.1031, 0.1030, 0.0973));
    p += dot(p, p.yzx + 33.33);
    return fract((p.x + p.y) * p.z);
}

void main()
{
    materialize_uv = quad[gl_VertexID % 6];
    vec2 corner = materialize_uv * 2.0 - 1.0;
    if (materialize_grid.x == 0.0)
    {
        // Minimal mode only, one ground pad per avatar.
        vec4 subject = materialize_origin[gl_InstanceID];
        materialize_controls = materialize_state[gl_InstanceID];
        materialize_part = 0;
        materialize_light = vec4(0.0);
        materialize_tear = vec2(0.0);
        vec3 point = subject.xyz;
        point.xy += corner * clamp(subject.w * 0.26, 0.24, 0.78);
        gl_Position = modelview_projection_matrix * vec4(point, 1.0);
        return;
    }

    // The six CCW faces are +X, -X, +Y, -Y, +Z, -Z in local space.
    // Both side pairs run from bottom to top along the second UV axis.
    int face = gl_VertexID / 6;
    float side = (face & 1) == 0 ? 1.0 : -1.0;
    vec3 vertex = face < 2 ? vec3(side, side * corner.x, corner.y) :
                  face < 4 ? vec3(-side * corner.x, side, corner.y) :
                             vec3(side * corner.x, corner.y, side);
    materialize_part = face + 1;
    vec4 subject = materialize_origin[0];
    materialize_controls = materialize_state[0];
    vec4 cell = materialize_cells[gl_InstanceID];
    float seed = cell.w;
    // Give thin shelves and flat panels a moving seam too. Project onto a
    // local diagonal, normalized by the object's span along that direction.
    bool objectSpace = materialize_grid.w > 0.5;
    float along = objectSpace ? 0.5 + dot(cell.xyz, vec3(0.5, 0.24, 1.0)) / max(subject.w, 0.001)
                              : cell.z / max(subject.w, 0.001);
    float level = clamp(along + (seed - 0.5) * 0.052, 0.0, 1.0);
    float progress = materialize_controls.x;
    float built = 1.0 - smoothstep(progress - 0.017, progress + 0.017, level);
    float band = 1.0 - smoothstep(0.0, 0.082, abs(level - progress));

    // The moving pulse never advances the actual loading milestone. Its period
    // divides the viewer's 60-second clock so wrapping cannot move a cell.
    float phase = fract(materialize_motion.x / 2.5 - level * 0.8 + (seed - 0.5) * 0.16);
    float kick = materialize_motion.y > 0.5 ?
        smoothstep(0.0, 0.09, phase) * (1.0 - smoothstep(0.09, 0.26, phase)) : 0.0;
    float pulse = max(band * 0.74, kick);
    float remain = 1.0;

    // Glitch: thin slices of the shape jump sideways for a few frames, then
    // snap back. More of them fire close to the edge that is moving.
    float edge = materialize_controls.w >= 0.0 ? 1.18 * materialize_controls.w - 0.09 : progress;
    float beat = floor(materialize_motion.x * 12.0);
    float slice = floor(along * 34.0);
    float burst = noise(floor(beat / 4.0), 17.0);
    float wild = 0.006 + 0.07 * step(0.68, burst) + 0.34 * exp(-abs(along - edge) * 17.0);
    float pick = noise(slice + 3.0, beat);
    float tear = 0.0, flicker = 0.0;
    if (materialize_motion.y > 0.5)
    {
        tear = step(pick, wild) * (noise(slice, beat + 41.0) - 0.5);
        tear += sign(tear) * 0.22 * step(0.001, abs(tear));
        // Single blocks drop out or light up for one beat.
        flicker = step(0.955, noise(seed * 911.0, beat)) - step(noise(seed * 577.0, beat + 7.0), 0.035);
    }
    if (materialize_controls.w >= 0.0)
    {
        // A bright seam passes upward once, leaving the loaded mesh behind it.
        float ahead = level - (1.18 * materialize_controls.w - 0.09);
        remain = smoothstep(-0.02, 0.055, ahead);
        kick = 1.0 - smoothstep(0.0, 0.095, abs(ahead));
        // Every few blocks break off and fly, so the edge comes apart in bits.
        if (materialize_motion.y > 0.5 && fract(seed * 7.13) > 0.66)
            remain = max(remain, smoothstep(-0.34, -0.10, ahead) * (1.0 - materialize_controls.w * materialize_controls.w));
        pulse = max(kick, pulse * 0.28);
        built = 1.0;
    }
    materialize_light = vec4(built, pulse, remain, seed);
    if (remain <= 0.001 || materialize_controls.z < 0.5)
    {
        materialize_tear = vec2(0.0);
        gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
        return;
    }

    // Stagger a short lift and occasional lateral slip. Centre and corners
    // share the same rotation, including when the camera moves behind them.
    float slip = sign(seed - 0.5) * smoothstep(0.26, 0.48, abs(seed - 0.5));
    float radius = (0.491 - 0.115 * kick) * (0.36 + 0.64 * remain);
    vec3 drift = vec3(0.18 * slip, -0.09 * slip, 0.32) * kick;
    vec3 block = vertex * radius;
    float loose = 0.0;
    if (materialize_motion.y > 0.5)
    {
        if (materialize_controls.w >= 0.0)
        {
            // Loose blocks rise as short streaks and drift outwards.
            loose = clamp((edge - level) * 4.0, 0.0, 1.0) * step(0.66, fract(seed * 7.13));
            vec2 away = cell.xy / max(length(cell.xy), 0.001);
            drift += vec3(away * (1.2 + 2.6 * seed), 5.5 + 5.0 * fract(seed * 3.7)) * loose * loose;
            block *= mix(vec3(1.0), vec3(0.30, 0.30, 1.9), loose);
        }
        else
        {
            // Blocks waiting above the line hang back and drop into place.
            float wait = (1.0 - built) * smoothstep(0.0, 0.05, level - progress) * exp(-max(level - progress, 0.0) * 7.0);
            drift.z += wait * (0.5 + 2.0 * fract(seed * 5.3)) * (0.55 + 0.45 * sin(materialize_motion.x * 4.18879 + seed * 40.0));
            block *= 1.0 - 0.30 * wait;
        }
        drift.xy += vec2(0.55, 1.0) * tear * 3.4 * (1.0 - loose);
    }
    materialize_tear = vec2(tear * (1.0 - loose), max(flicker, loose));
    vec3 local = cell.xyz + materialize_grid.x * (block + drift);
    if (objectSpace)
    {
        vec4 q = materialize_rotation;
        local += 2.0 * cross(q.xyz, cross(q.xyz, local) + q.w * local);
    }
    else
    {
        mat2 yaw = mat2(materialize_grid.y, materialize_grid.z, -materialize_grid.z, materialize_grid.y);
        local.xy = yaw * local.xy;
    }
    vec3 point = subject.xyz + local;
    gl_Position = modelview_projection_matrix * vec4(point, 1.0);
}
