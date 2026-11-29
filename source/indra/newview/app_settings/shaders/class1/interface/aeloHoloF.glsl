// SPDX-License-Identifier: LGPL-2.1-only
// Aelo holographic interface. The finished UI layer (premultiplied) is shown
// as a pane tilted a few degrees. The pane turns around the mouse pointer, so
// whatever is under the pointer stays exactly where it is drawn and clicks
// need no remapping. Optional light effects: a soft rim of light around
// windows, faint scanlines with a slow sweep, and a touch of colour fringing
// that grows away from the pointer.

out vec4 frag_color;

uniform sampler2D diffuseMap;
uniform vec4 aeloHoloView;  // layer width, height (pixels), focal length (pixels), effects 0-1
uniform vec4 aeloHoloPlane; // pivot x, y (pixels), slope x, slope y
uniform vec4 aeloHoloTint;  // rim colour rgb, seconds

in vec2 vary_texcoord0;

// The UI pixel a screen pixel sees: the ray from the eye through the screen
// pixel, met with the tilted pane.
vec2 holoPlace(vec2 screen)
{
    vec2 size = aeloHoloView.xy;
    vec2 center = size * 0.5;
    float focal = aeloHoloView.z;
    vec2 slope = aeloHoloPlane.zw;
    vec3 eye = vec3(center, focal);
    vec3 ray = vec3(screen - center, -focal);
    vec3 pivot = vec3(aeloHoloPlane.xy, 0.0);
    vec3 normal = normalize(vec3(-slope, 1.0));
    float t = dot(normal, pivot - eye) / dot(normal, ray);
    vec3 offset = eye + ray * t - pivot;
    vec3 across = normalize(vec3(1.0, 0.0, slope.x));
    vec3 up = vec3(0.0, 1.0, slope.y);
    up = normalize(up - across * dot(up, across));
    return pivot.xy + vec2(dot(offset, across), dot(offset, up));
}

vec4 holoSample(vec2 place)
{
    vec2 uv = place / aeloHoloView.xy;
    if (any(lessThan(uv, vec2(0.0))) || any(greaterThan(uv, vec2(1.0)))) return vec4(0.0);
    return texture(diffuseMap, uv);
}

void main()
{
    vec2 place = holoPlace(gl_FragCoord.xy);
    vec4 color = holoSample(place);
    float effects = aeloHoloView.w;
    if (effects > 0.0)
    {
        // Colour fringing: red and blue part a little, more far from the pointer.
        vec2 apart = (place - aeloHoloPlane.xy) * (0.0008 * effects);
        vec4 red = holoSample(place + apart);
        vec4 blue = holoSample(place - apart);
        color = vec4(red.r, color.g, blue.b, max(color.a, max(red.a, blue.a)));

        // A soft rim of light just outside solid panels. Thin text has too
        // little coverage around it to light up.
        float ring = 0.0, ringLow = 1.0;
        for (int i = 0; i < 8; ++i)
        {
            float a = float(i) * 0.7853982;
            float sampled = holoSample(place + vec2(cos(a), sin(a)) * 6.0).a;
            ring += sampled;
            ringLow = min(ringLow, sampled);
        }
        ring *= 0.125;
        float rim = smoothstep(0.2, 0.65, ring) * (1.0 - color.a) * 0.4 * effects;
        color += vec4(aeloHoloTint.rgb * rim, rim);
        // A fine lit edge just inside each panel.
        float edge = color.a * smoothstep(0.35, 0.9, color.a - ringLow) * 0.3 * effects;
        color.rgb += aeloHoloTint.rgb * edge;

        // Faint scanlines and a slow light sweep, on the interface only.
        float line = 0.5 + 0.5 * cos(place.y * 2.0943951);
        color.rgb *= 1.0 - 0.055 * effects * line;
        float travel = aeloHoloView.y + 400.0;
        float sweep = aeloHoloView.y + 200.0 - mod(aeloHoloTint.w * 110.0, travel);
        float band = exp(-pow((place.y - sweep) / 38.0, 2.0));
        color.rgb += aeloHoloTint.rgb * (band * 0.07 * effects * color.a);
    }
    frag_color = color;
}
