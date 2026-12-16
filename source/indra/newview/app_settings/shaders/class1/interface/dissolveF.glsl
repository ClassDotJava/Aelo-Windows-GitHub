// SPDX-License-Identifier: LGPL-2.1-only
uniform sampler2D diffuseMap;
uniform sampler2D depthMap;
uniform mat4 dissolve_inverse;
uniform mat4 dissolve_previous;
uniform vec4 dissolve_frame;      // history size, world and outfit time steps
uniform vec4 dissolve_rust;       // near, far, units per metre, depth format
uniform vec4 dissolve_projection; // GL projection zz, wz, Rust frame size
in vec2 arrival_uv;
flat in vec4 arrival_centre;
flat in vec4 arrival_extent;
flat in vec4 arrival_rotation;
flat in vec4 arrival_rect;
out vec4 frag_color;

float worldDepth(vec2 uv)
{
    if (dissolve_rust.w < 0.5) return texture(depthMap, uv).r;
    // Same packed depth and orientation as the shared Rust world picture.
    ivec2 size = ivec2(dissolve_projection.zw);
    ivec2 p = clamp(ivec2(vec2(uv.x, 1.0 - uv.y) * vec2(size)), ivec2(0), size - 1);
    vec3 bytes = floor(texelFetch(depthMap, p + ivec2(0, size.y), 0).rgb * 255.0 + 0.5);
    float raw = dot(bytes, vec3(65536.0, 256.0, 1.0)) / 16777215.0;
    if (raw >= 1.0) return 1.0;
    float n = dissolve_rust.x, f = dissolve_rust.y;
    float metres = n * f / (f - raw * (f - n)) / dissolve_rust.z;
    return 0.5 * (dissolve_projection.y / metres - dissolve_projection.x) + 0.5;
}

float columnSeed(vec2 cell)
{
    vec3 s = fract(cell.xyx * vec3(0.1031, 0.1030, 0.0973));
    s += dot(s, s.yzx + 33.33);
    return fract((s.x + s.y) * s.z);
}

// Project one layer of square columns in isometric space. A ray descends
// through one unit of height, so it can only cross one X and one Y boundary.
// The first column tall enough to catch it gives either a cap or a side.
vec4 blocks(vec2 p, float radius, float age)
{
    vec2 base = vec2(0.5 * p.x, -0.5 * p.x) - p.y;
    vec2 cell = floor(base) + 1.0;
    vec2 f = fract(base);
    float enter = 1.0;
    float leave = 1.0 - min(f.x, f.y);
    vec2 axis = f.x < f.y ? vec2(1, 0) : vec2(0, 1);
    float seed = columnSeed(cell);
    // A short stepped lift, then a fixed silhouette as the colour resolves.
    float lift = 0.2 + 0.5 * smoothstep(0.0, 0.06, age)
                     + 0.3 * smoothstep(0.075, 0.11, age);
    float h = (0.08 + 0.92 * seed) * lift;
    if (h < leave)
    {
        enter = leave;
        leave = 1.0 - max(f.x, f.y);
        cell -= axis;
        seed = columnSeed(cell);
        h = (0.08 + 0.92 * seed) * lift;
        if (h < leave)
        {
            enter = leave;
            cell = floor(base);
            seed = columnSeed(cell);
            h = (0.08 + 0.92 * seed) * lift;
        }
    }

    float z = min(enter, h);
    vec2 uv = base + z - cell;
    vec2 rim = min(uv, 1.0 - uv);
    // The projected cap edges have slopes +/- 1/2. Keep the hot wire about
    // one pixel wide, including when a subject is close to the camera.
    float edge = min(rim.x, rim.y) * 0.8944;
    float shade = 0.22;
    float tail = 0.0;
    if (h > enter)
    {
        float vertical = max(rim.x, rim.y);
        edge = min(vertical, (h - z) * 0.8944);
        shade = uv.x > uv.y ? 0.045 : 0.105;
        tail = (1.0 - smoothstep(0.0, 2.0, radius * vertical)) * (1.0 - h + z);
    }
    float d = radius * max(edge, 0.0);
    // A handful of corners leave thin vertical traces during the lift.
    float key = floor(p.x + 0.5);
    float trace = (1.0 - smoothstep(0.1, 1.2, radius * abs(p.x - key)))
                * step(0.58, fract(0.618 * key + 0.3));
    float wire = 1.0 - smoothstep(0.20, 1.4, d);
    float glow = max(1.0 / (1.0 + 0.50 * d * d), 0.67 * trace);
    vec3 face = vec3(0.035, 1.0, 0.14) * (shade + 0.065 * seed);
    vec3 light = vec3(0.20, 0.65, 0.045) * glow + vec3(0.11, 0.28, 0.02) * tail;
    vec3 color = mix(face + light, vec3(0.38, 1.0, 0.10), wire);
    return vec4(color, glow);
}

void main()
{
    vec2 ndc = arrival_uv * 2.0 - 1.0;
    bool outfit = arrival_extent.w < 0.0;
    float mask = 1.0;
    vec3 delta = vec3(0.0);
    if (dissolve_rust.w >= 0.0)
    {
        float depth = worldDepth(arrival_uv);
        if (depth >= 1.0) discard;
        vec4 position = dissolve_inverse * vec4(ndc, depth * 2.0 - 1.0, 1.0);
        if (position.w <= 0.0) discard;
        delta = position.xyz / position.w - arrival_centre.xyz;
        vec3 q = -arrival_rotation.xyz;
        vec3 local = delta + 2.0 * cross(q, cross(q, delta) + arrival_rotation.w * delta);
        vec3 box = abs(local) / max(arrival_extent.xyz, vec3(0.0001));
        if (max(box.x, max(box.y, box.z)) > 1.0) discard;
        if (outfit) mask = 1.0 - smoothstep(0.72, 1.04, length(box));

        // Keep the effect local. Drop the previous image on a camera pan.
        vec4 prev = dissolve_previous * position;
        if (prev.w <= 0.0) discard;
        vec2 travel = (prev.xy / prev.w - ndc) * 0.5 * dissolve_frame.xy;
        mask *= 1.0 - smoothstep(0.45, 4.0, length(travel));
    }
    else
    {
        // Copied Rust frames lack depth. Keep a short, feathered blend confined
        // to the centre of the projected footprint.
        vec2 span = arrival_rect.zw - arrival_rect.xy;
        vec2 r = 2.0 * (ndc - arrival_rect.xy) / max(span, vec2(0.0001)) - 1.0;
        mask = 0.86 * (1.0 - smoothstep(0.6, 1.0, length(r)));
    }
    if (mask <= 0.001) discard;

    // Keep the low-detail blend on distant objects where the lattice would
    // sparkle and on copied Rust frames that cannot mask out occluders.
    vec2 span = max(arrival_rect.zw - arrival_rect.xy, vec2(0.0001));
    vec2 uv = clamp((ndc - arrival_rect.xy) / span, 0.0, 1.0);
    vec2 pixel = floor(arrival_uv * dissolve_frame.xy);
    float grain = fract(52.982 * fract(dot(pixel, vec2(0.06711056, 0.00583715))));
    vec2 cell = floor(pixel / (outfit ? 5.0 : 3.0));
    float flake = fract(52.982 * fract(dot(cell, vec2(0.03269, 0.10673))));
    float sweep = outfit ? uv.y : dot(uv, vec2(0.64, 0.36));
    float start = outfit ? 0.34 * sweep + 0.16 * flake
                         : 0.36 * sweep + 0.09 * flake + 0.05 * grain;
    vec2 size = 0.5 * span * dissolve_frame.xy;
    float footprint = max(size.x, size.y);
    float detail = dissolve_rust.w < 0.0 ? 0.0 : smoothstep(3.0, 6.0, footprint / 22.0);
    float radius = clamp(footprint / 22.0, 4.0, 18.0);
    vec2 p = vec2(0.0);
    if (detail > 0.0)
    {
        // Reconstruct measured offsets from the arriving object's centre.
        // No screen-anchored texture sliding across the surface on zoom.
        float extent = max(arrival_extent.x, max(arrival_extent.y, arrival_extent.z));
        p = vec2(dot(delta, normalize(dissolve_inverse[0].xyz)),
                 dot(delta, normalize(dissolve_inverse[1].xyz)));
        p *= footprint / (2.0 * max(extent, 0.0001) * radius);
        float stagger = columnSeed(floor(vec2(0.5 * p.x, -0.5 * p.x) - p.y));
        start = mix(start, 0.04 + 0.34 * sweep + 0.12 * stagger, detail);
    }
    float t = arrival_centre.w;
    float previous = t - (outfit ? dissolve_frame.w : dissolve_frame.z);
    // Ratio of successive weights keeps timing independent of frame rate.
    float remaining = 1.0 - smoothstep(start, start + 0.5, t);
    float prior = 1.0 - smoothstep(start, start + 0.5, previous);
    float alpha = remaining / max(prior, 0.0001);
    // When a placeholder resolves, show most of the real image immediately.
    // Apply the reduction once; later frames already contain this contribution.
    if (abs(arrival_extent.w) > 1.5 && previous < 0.0) alpha *= 0.38;
    if (alpha < 0.001) discard;
    float age = t - start;
    // Thin rows of the old picture jump sideways and split into their colours
    // just before the blocks take them.
    vec3 color;
    float row = floor(pixel.y / max(3.0, 0.5 * radius));
    float beat = floor(t * 9.0);
    float slip = columnSeed(vec2(row, beat + 3.0)) - 0.5;
    float tear = detail * step(0.36, abs(slip)) * smoothstep(-0.14, -0.06, age) * (1.0 - smoothstep(0.10, 0.22, age));
    if (tear > 0.0)
    {
        vec2 shift = vec2(sign(slip) * tear * radius * (0.6 + 1.2 * columnSeed(vec2(beat, row))) / dissolve_frame.x, 0.0);
        color = vec3(texture(diffuseMap, clamp(arrival_uv + shift * 1.5, 0.0, 1.0)).r,
                     texture(diffuseMap, clamp(arrival_uv + shift, 0.0, 1.0)).g,
                     texture(diffuseMap, clamp(arrival_uv + shift * 0.5, 0.0, 1.0)).b);
    }
    else color = texture(diffuseMap, arrival_uv).rgb;
    if (detail > 0.0 && age > -0.05 && previous < start + 0.18)
    {
        vec4 block = blocks(p, radius, age + 0.05);
        // The previous image already contains part of the effect. Mix in
        // only the new fraction, then let it decay with the history weight.
        float strength = detail * mix(abs(arrival_extent.w) > 1.5 ? 0.34 : 0.66, 0.97, block.a);
        float now = strength * smoothstep(-0.05, 0.18, age);
        float before = strength * smoothstep(-0.05, 0.18, previous - start);
        float add = (now - before) / (1.0 - before);
        float historyWeight = alpha * (1.0 - add);
        float blockWeight = remaining * add;
        alpha = historyWeight + blockWeight;
        color = mix(color, block.rgb, blockWeight / max(alpha, 0.0001));
    }
    frag_color = vec4(color, alpha * mask);
}
