// SPDX-License-Identifier: LGPL-2.1-only
uniform vec3 materialize_accent;
uniform vec3 materialize_highlight;
uniform vec4 materialize_tint; // linear RGB, w = 1 for a custom block color
uniform vec4 materialize_motion; // time, motion enabled, sheen strength, finish

in vec2 materialize_uv;
flat in vec4 materialize_controls;
flat in vec4 materialize_light; // built, pulse, remaining coverage, seed
flat in vec2 materialize_tear;   // sideways tear of this slice, flicker
flat in int materialize_part;   // 0 for pad, 1..6 for the six voxel faces
out vec4 frag_color;

const float TAU = 6.2831853;

float line(float value, float at, float width, float aa)
{
    return 1.0 - smoothstep(width, width + aa, abs(value - at));
}

// A 4 by 4 pattern of lit squares, like a tile of code. Changes now and then.
float code(vec2 uv, float seed, float beat)
{
    vec2 p = floor(uv * 6.0) - 1.0;
    if (min(p.x, p.y) < 0.0 || max(p.x, p.y) > 3.0) return 0.0;
    vec2 f = abs(fract(uv * 6.0) - 0.5);
    float bit = fract(sin(dot(vec3(p, floor(seed * 64.0) + beat), vec3(12.99, 78.23, 37.72))) * 43758.55);
    return step(0.55, bit) * step(max(f.x, f.y), 0.36);
}

void main()
{
    float progress = materialize_controls.x;
    float opacity = materialize_controls.y;
    float reveal = max(0.0, materialize_controls.w);
    vec3 color;
    float alpha;

    if (materialize_part == 0)
    {
        bool animated = materialize_motion.y > 0.5;
        float t = animated ? materialize_motion.x : 0.0;
        float wave = animated ? 0.5 + 0.5 * sin(t * 3.14159265) : 0.5;
        vec2 p = materialize_uv * 2.0 - 1.0;
        float r = length(p);
        float aa = clamp(fwidth(r), 0.004, 0.08);
        // 0 at the front of the pad, going round.
        float turn = fract(atan(p.x, -p.y) / TAU + 1.0);
        float ring = line(r, 0.78, 0.03, aa) * 0.75;
        float loaded = step(turn, max(progress, 0.001));
        float arc = line(r, 0.9, 0.022, aa) * mix(0.16, 1.0, loaded);
        float dash = step(0.5, fract(turn * 36.0 + t / 12.0)) * line(r, 0.62, 0.012, aa) * 0.42;
        float pool = exp(-r * r * 3.2) * 0.22 * (0.8 + 0.2 * wave);
        float burst = animated && reveal > 0.0 ? line(r, 0.78 + reveal * 0.2, 0.05, aa) * (1.0 - reveal) * 1.2 : 0.0;
        alpha = max(max(ring, arc), max(dash, pool)) * (1.0 - reveal) + burst;
        color = mix(materialize_accent, materialize_highlight, clamp(arc * loaded * 0.5 + ring * 0.2 + burst, 0.0, 0.9));
    }
    else
    {
        float built = materialize_light.x;
        float pulse = materialize_light.y;
        float remain = materialize_light.z;
        float seed = materialize_light.w;

        // Distance to the closest edge in surface units and in pixels. A
        // grazing face or subpixel block merges into a shaded surface.
        vec2 rim = min(materialize_uv, 1.0 - materialize_uv);
        vec2 footprint = max(fwidth(materialize_uv), vec2(0.0001));
        vec2 pixels = rim / footprint;
        float distancePx = min(pixels.x, pixels.y);
        float detail = 1.0 - smoothstep(0.18, 0.72, max(footprint.x, footprint.y));
        float wire = (1.0 - smoothstep(0.14, 0.95, distancePx)) * detail;
        float glow = exp(-9.0 * min(rim.x, rim.y)) * detail;
        float spark = (1.0 - smoothstep(0.0, 1.45, max(pixels.x, pixels.y))) * detail;

        // Contrasting sides and a lit cap make the volume readable through
        // the full turn. Keep the fill dark enough to separate adjacent rims.
        vec3 face = materialize_part <= 2 ? vec3(0.003, 0.054, 0.012) :
                    materialize_part <= 4 ? vec3(0.016, 0.150, 0.028) :
                    materialize_part == 5 ? vec3(0.070, 0.310, 0.034) : vec3(0.002, 0.028, 0.008);
        vec3 accent = vec3(0.23, 0.98, 0.016);
        vec3 light = vec3(0.72, 1.0, 0.34);
        if (materialize_tint.w > 0.5)
        {
            // The original green channel carries the shading of each side.
            // A little white keeps the glints visible even on dark swatches.
            accent = materialize_tint.rgb;
            face = accent * face.g;
            light = mix(accent, vec3(1.0), 0.34);
        }
        face *= (0.84 + 0.32 * seed) * (0.64 + 0.36 * built);
        bool animated = materialize_motion.y > 0.5;
        float flicker = materialize_tear.y;
        float lit = max(flicker, 0.0);
        float dark = max(-flicker, 0.0);
        float energy = 0.60 + 0.22 * built + 0.18 * pulse;
        float shine = wire * energy + glow * (0.16 + materialize_motion.z) + 0.13 * (1.0 - detail);
        color = mix(face, accent, clamp(shine, 0.0, 1.0));
        color = mix(color, light, min(0.88, spark * 0.25 + wire * pulse * 0.68));
        alpha = (0.31 + 0.41 * built + 0.10 * pulse + 0.18 * wire) * remain;

        // Up close the faces carry code. From further away they stay plain.
        float close = 1.0 - smoothstep(0.035, 0.075, max(footprint.x, footprint.y));
        if (animated && close > 0.0)
        {
            float beat = floor(materialize_motion.x * 2.5 + seed * 9.0);
            float bits = code(materialize_uv, seed, beat) * step(0.34, fract(seed * 17.0 + beat * 0.37));
            color += accent * bits * close * (0.10 + 0.30 * built + 0.45 * pulse);
            alpha += bits * close * 0.10 * remain;
        }
        if (animated)
        {
            color = mix(color, light, lit * (0.35 + 0.5 * wire));
            // The edge that clears the shape burns bright before it goes.
            if (materialize_controls.w >= 0.0)
            {
                float hot = pulse * pulse;
                color = mix(color, light, hot * (0.45 + 0.45 * wire));
                alpha = max(alpha, (0.40 * hot + 0.55 * lit) * min(1.0, remain * 1.6));
            }
            alpha *= 1.0 - 0.72 * dark;
            // A torn slice splits into its colours, one on each side.
            float torn = min(1.0, abs(materialize_tear.x) * 3.2);
            if (torn > 0.0)
            {
                vec3 split = materialize_uv.x < 0.5 == materialize_tear.x > 0.0 ? vec3(0.02, 0.85, 1.0) : vec3(1.0, 0.05, 0.42);
                float strength = torn * (0.35 + 0.55 * wire + 0.25 * glow);
                color = mix(color, split * (0.45 + 0.75 * wire), strength * 0.85);
                alpha = max(alpha, (0.35 + 0.5 * wire) * torn * remain);
            }
        }
    }

    alpha *= opacity;
    if (alpha < 0.004) discard;
    frag_color = vec4(color, min(alpha, 1.0));
}
