// SPDX-License-Identifier: LGPL-2.1-only
// Materialize: a loading avatar appears as a hologram standing on a light pad.
//  - The pad: a soft pool of light, the main ring, a slowly turning dashed ring,
//    and an outer arc that fills with loading progress.
//  - The figure: fine scanlines and an edge glow; the loaded part is bright,
//    the rest a faint outline. A scan ring wraps the body at the load height,
//    and motes of light drift upward.
//  - Arrival: the hologram dissolves upward behind a bright edge while a ring
//    of light bursts outward from the pad.
uniform vec3 materialize_accent;
uniform vec3 materialize_highlight;
uniform vec4 materialize_motion; // time, motion enabled, sheen strength, finish

in vec2 materialize_uv;
flat in vec4 materialize_controls;
flat in int materialize_part;
out vec4 frag_color;

const float TAU = 6.2831853;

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

float hash(vec2 point)
{
    return fract(52.9829189 * fract(dot(point, vec2(0.06711056, 0.00583715))));
}

float line(float value, float at, float width, float aa)
{
    return 1.0 - smoothstep(width, width + aa, abs(value - at));
}

void main()
{
    float progress = materialize_controls.x;
    float opacity = materialize_controls.y;
    float reveal = max(0.0, materialize_controls.w);
    bool animated = materialize_motion.y > 0.5;
    float t = animated ? materialize_motion.x : 0.0;
    float wave = animated ? 0.5 + 0.5 * sin(t * 3.14159265) : 0.5;
    vec3 accent = materialize_accent;
    vec3 light = materialize_highlight;
    vec3 color;
    float alpha;

    if (materialize_part == 0)
    {
        vec2 p = materialize_uv * 2.0 - 1.0;
        float r = length(p);
        float aa = clamp(fwidth(r), 0.004, 0.08);
        // 0 at the front of the pad, going round.
        float turn = fract(atan(p.x, -p.y) / TAU + 1.0);
        float ring = line(r, 0.78, 0.03, aa) * 0.75;
        float loaded = step(turn, max(progress, 0.001));
        float arc = line(r, 0.9, 0.022, aa) * mix(0.16, 1.0, loaded);
        float dash = step(0.5, fract(turn * 36.0 + t * 0.08)) * line(r, 0.62, 0.012, aa) * 0.42;
        float pool = exp(-r * r * 3.2) * 0.22 * (0.8 + 0.2 * wave);
        float burst = reveal > 0.0 ? line(r, 0.78 + reveal * 0.2, 0.05, aa) * (1.0 - reveal) * 1.2 : 0.0;
        alpha = max(max(ring, arc), max(dash, pool)) * (1.0 - reveal) + burst;
        color = mix(accent, light, clamp(arc * loaded * 0.5 + ring * 0.2 + burst, 0.0, 0.9));
    }
    else
    {
        // The card is wider and taller than the figure: room for glow and motes.
        vec2 f = vec2((materialize_uv.x - 0.5) * (0.9 / 0.64) + 0.5, materialize_uv.y * 1.1);
        float edge = figure(f);
        float aa = clamp(fwidth(edge), 0.002, 0.028);
        float inside = 1.0 - smoothstep(-aa, aa, edge);
        float rim = 1.0 - smoothstep(0.004, 0.014 + aa, abs(edge));
        float built = 1.0 - smoothstep(progress - 0.02, progress + 0.01, f.y);
        float lines = 0.72 + 0.28 * step(0.45, fract(f.y * 110.0 - t * 0.5));
        float fresnel = exp(min(edge, 0.0) * 22.0) * inside;
        float body = inside * lines * (0.10 + built * (0.30 + 0.25 * fresnel));
        float outline = rim * mix(0.40, 0.85, built);
        float halo = exp(-max(edge, 0.0) * 38.0) * (1.0 - inside) * 0.3 * mix(0.5, 1.0, built);

        // The scan ring: an ellipse around the body at the load height; its
        // lower half is the side nearer to you.
        float scan = 0.0;
        if (progress > 0.01 && progress < 0.99)
        {
            vec2 e = (f - vec2(0.5, progress)) / vec2(0.36, 0.04);
            float er = length(e);
            float eaa = clamp(fwidth(er), 0.01, 0.3);
            scan = line(er, 1.0, 0.06, eaa) * (e.y < 0.0 ? 0.9 : 0.4)
                + line(f.y, progress, 0.004, 0.012) * inside * 0.6;
        }

        // Motes of light rising through and around the figure.
        float motes = 0.0;
        if (animated)
        {
            vec2 g = vec2(f.x * 16.0, f.y * 22.0 - t * 1.6);
            vec2 cell = floor(g);
            vec2 offset = fract(g) - vec2(hash(cell + 3.1), hash(cell + 7.7));
            motes = step(0.72, hash(cell)) * (1.0 - smoothstep(0.04, 0.11, length(offset * vec2(1.0, 0.7))))
                * (1.0 - smoothstep(-0.02, 0.06, edge)) * 0.7;
        }

        float pulse = progress < 0.01 ? 0.8 + 0.2 * wave : 1.0;
        alpha = max(max(outline, body), max(halo, max(scan, motes))) * pulse;
        color = mix(accent, light, clamp(f.y * 0.35 + outline * 0.35 + scan * 0.6 + motes * 0.6 + fresnel * built * 0.3, 0.0, 0.92));

        if (reveal > 0.0)
        {
            // Dissolve upward behind a ragged bright edge.
            // Fine grain plus a slow wave keeps the edge organic rather than blocky.
            float n = hash(floor(f * vec2(180.0, 300.0))) * 0.5 + 0.5 * sin(f.x * 23.0 + reveal * 9.0) * 0.5 + 0.25;
            float d = f.y - (reveal * 1.2 - 0.1) + (n - 0.5) * 0.05;
            float flare = (1.0 - smoothstep(0.0, 0.06, d)) * smoothstep(-0.004, 0.004, d) * max(inside, rim);
            color = mix(color, light, flare);
            alpha = max(alpha * smoothstep(0.0, 0.012, d), flare * 0.85) * (1.0 - reveal * 0.6);
        }
    }

    alpha *= opacity;
    if (alpha < 0.004) discard;
    frag_color = vec4(color, min(alpha, 1.0));
}
