// SPDX-License-Identifier: LGPL-2.1-only
uniform vec3 materialize_accent;
uniform vec3 materialize_highlight;
uniform vec4 materialize_motion; // time, motion enabled, sheen strength, finish

in vec2 materialize_uv;
flat in vec4 materialize_controls;
flat in int materialize_part;
out vec4 frag_color;

float taper(vec2 p, vec2 a, vec2 b, float bottomRadius, float topRadius)
{
    vec2 axis = b - a;
    float along = clamp(dot(p - a, axis) / dot(axis, axis), 0.0, 1.0);
    return length(p - a - along * axis) - mix(bottomRadius, topRadius, along);
}

float figure(vec2 p)
{
    p.x = abs(p.x - 0.5);
    float head = (length((p - vec2(0.0, 0.883)) * vec2(1.0, 1.48)) - 0.145) * 0.68;
    float neck = taper(p, vec2(0.0, 0.718), vec2(0.0, 0.819), 0.11, 0.064);
    float torso = taper(p, vec2(0.0, 0.51), vec2(0.0, 0.691), 0.176, 0.218);
    float shoulder = taper(p, vec2(0.227, 0.609), vec2(0.166, 0.71), 0.074, 0.094);
    float arm = taper(p, vec2(0.286, 0.458), vec2(0.227, 0.609), 0.044, 0.075);
    float hand = taper(p, vec2(0.292, 0.424), vec2(0.286, 0.46), 0.045, 0.046);
    float leg = taper(p, vec2(0.133, 0.233), vec2(0.099, 0.48), 0.074, 0.105);
    float shin = taper(p, vec2(0.148, 0.073), vec2(0.133, 0.233), 0.054, 0.075);
    float foot = taper(p, vec2(0.15, 0.055), vec2(0.181, 0.047), 0.054, 0.042);
    return min(min(head, neck), min(min(torso, min(shoulder, min(arm, hand))), min(leg, min(shin, foot))));
}

float noise(vec2 point)
{
    return fract(52.9829189 * fract(dot(point, vec2(0.06711056, 0.00583715))));
}

void main()
{
    float progress = materialize_controls.x;
    float opacity = materialize_controls.y;
    float reveal = max(0.0, materialize_controls.w);
    bool animated = materialize_motion.y > 0.5;
    float wave = animated ? 0.5 + 0.5 * sin(materialize_motion.x * 3.14159265) : 0.5;
    float presence = progress < 0.01 ? 0.85 + 0.15 * wave : 1.0;
    vec3 ink = mix(materialize_accent, materialize_highlight, 0.28);
    float alpha;

    if (materialize_part == 0)
    {
        float distanceFromRing = abs(length(materialize_uv * 2.0 - 1.0) - 0.78);
        float aa = clamp(fwidth(distanceFromRing), 0.012, 0.18);
        alpha = (1.0 - smoothstep(0.035, 0.035 + aa, distanceFromRing)) * 0.72;
    }
    else
    {
        float edge = figure(materialize_uv);
        float aa = clamp(fwidth(edge), 0.002, 0.028);
        float inside = 1.0 - smoothstep(-aa, aa, edge);
        float rim = (1.0 - smoothstep(0.008, 0.021 + aa, abs(edge))) * 0.68;
        float fill = 1.0 - smoothstep(progress - 0.025, progress + 0.015, materialize_uv.y);
        float scan = animated && progress > 0.01
            ? 1.0 - smoothstep(0.012, 0.072, abs(materialize_uv.y - progress)) : 0.0;
        float sweep = materialize_uv.y * 0.8 + materialize_uv.x * 0.35;
        if (materialize_motion.w > 1.5)
            sweep = materialize_uv.y + 0.06 * sin(materialize_uv.x * 14.0 + materialize_motion.x * 3.14159265);
        else if (materialize_motion.w > 0.5)
            sweep = materialize_uv.x * 0.8 + materialize_uv.y * 0.1;
        float sheen = animated ? pow(0.5 + 0.5 * cos((sweep - materialize_motion.x * 0.5) * 6.2831853), 10.0) : 0.0;
        ink = mix(materialize_accent, materialize_highlight, min(0.90, rim + scan * 0.5 + sheen * 0.35));
        alpha = max(rim, inside * (0.14 + fill * 0.30 + scan * 0.28 + sheen * materialize_motion.z));
        if (reveal > 0.0 && animated)
            alpha *= smoothstep(reveal - 0.10, reveal + 0.05, noise(floor(materialize_uv * vec2(88.0, 144.0))));
    }

    alpha *= opacity * presence * (1.0 - reveal);
    if (alpha < 0.004) discard;
    frag_color = vec4(ink, alpha);
}
