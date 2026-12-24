// Aurexa original highlight extraction. SPDX-License-Identifier: LGPL-2.1-only
/*[EXTRA_CODE_HERE]*/
out vec4 frag_color;
in vec2 tc;
uniform sampler2D diffuseRect;
uniform sampler2D specularRect;
uniform sampler2D normalMap;
uniform sampler2D depthMap;
uniform float aurexaThreshold;
uniform int aurexaMaterialsOnly;
uniform int aurexaSparkleDebug;
uniform float aeloPhotoScale;     // how much larger than the screen a photo is

// Diamond sparkle: polished jewellery is set with tiny cut stones, fixed to the piece.
// A stone flashes when its facet turns between a light and your eye, in a spectral
// colour, and the brightest throw a star, the way a camera sees real diamonds.
uniform int aurexaFireEnabled;
uniform mat4 aurexaInvProj;      // screen to view space
uniform mat4 aurexaInvView;      // view space to world, measured from aurexaFireOrigin
uniform vec3 aurexaFireOrigin;   // whole metres near the camera, so stones are exact anywhere in a region
uniform vec3 aurexaLightDir;     // sun or moon, view space
uniform vec4 aurexaFireShape;    // pixels between stones, share of stones that can flash, metres a pixel covers at one metre, flash sharpness
uniform vec3 aurexaFireLook;     // colour (0 white .. 1 rainbow), dance, time
// Stars: pass 1 finds the brightest stone of every screen cell (one texel each), pass 2 draws each one's star.
uniform int aurexaStarMode;      // 0 off, 1 the stones, 2 their stars
uniform vec4 aurexaStarShape;    // cell size and star length in pixels, points, turn
uniform float aurexaDanceSpeed;
uniform sampler2D bloomMap;      // the stones from pass 1: colour times flash, and where in its cell each one is

float brightness(vec3 color) { return max(color.r, max(color.g, color.b)); }

vec3 unpackNormal(vec4 norm)
{
    vec2 fenc = norm.xy * 4.0 - 2.0;
    float f = dot(fenc, fenc);
    float g = sqrt(max(0.0, 1.0 - f / 4.0));
    return normalize(vec3(fenc * g, 1.0 - f / 2.0));
}

vec3 hash3(vec3 p)
{
    p = fract(p * vec3(443.897, 441.423, 437.195));
    p += dot(p, p.yzx + 19.19);
    return fract((p.xxy + p.yzz) * p.zyx);
}

vec3 spectrum(float h)
{
    return clamp(abs(fract(h + vec3(0.0, 2.0/3.0, 1.0/3.0)) * 6.0 - 3.0) - 1.0, 0.0, 1.0);
}

float reflectiveness(vec2 uv)
{
    vec4 normal = texture(normalMap, uv);
    vec4 spec = texture(specularRect, uv);
    return GET_GBUFFER_FLAG(normal.w, GBUFFER_FLAG_HAS_PBR) ?
        1.0 - smoothstep(0.2, 0.5, spec.g) : smoothstep(0.015, 0.12, brightness(spec.rgb));
}

vec3 viewAt(vec2 uv, float depth)
{
    vec4 view = aurexaInvProj * vec4(uv * 2.0 - 1.0, depth * 2.0 - 1.0, 1.0);
    return view.xyz / view.w;
}

// Polished metal and cut stones: glossy, and either mirror-like or as glossy as glass.
// Skin, hair, cloth and a glossy lip are not.
float polish(vec4 stored, vec4 spec)
{
    if (GET_GBUFFER_FLAG(stored.w, GBUFFER_FLAG_HAS_PBR))
    {
        float gloss = 1.0 - spec.g;
        return smoothstep(0.55, 0.8, gloss) * max(smoothstep(0.3, 0.7, spec.b), smoothstep(0.82, 0.95, gloss));
    }
    // Older materials: the shine colour, the gloss beside it, and how much of the sky they mirror.
    float mirror = max(smoothstep(0.04, 0.2, stored.z), smoothstep(0.6, 0.9, brightness(spec.rgb)) * smoothstep(0.8, 0.95, spec.a));
    return smoothstep(0.35, 0.65, max(spec.a, stored.z)) * mirror;
}

// Jewellery is small: it ends, or its surface turns, within a few millimetres. Floors,
// cars, eyes and limbs do not, however polished. Measured on the piece, so it holds at any zoom.
float fine(vec2 uv, vec2 pixel, vec3 n, vec3 view, float metres)
{
    float reach = clamp(0.0035 / metres, 1.0, 6.0), turn = 0.0;
    vec4 on = vec4(0);
    for (int i = 0; i < 4; ++i)
    {
        vec2 at = uv + (i == 0 ? vec2(1, 0) : i == 1 ? vec2(-1, 0) : i == 2 ? vec2(0, 1) : vec2(0, -1)) * pixel * reach;
        float depth = texture(depthMap, at).r;
        if (depth >= 0.999999 || abs(viewAt(at, depth).z - view.z) > 4.0 * reach * metres + 0.002) continue;
        vec4 stored = texture(normalMap, at);
        // Only the piece itself counts. The skin beside a bead says nothing about the bead.
        if (polish(stored, texture(specularRect, at)) < 0.05) continue;
        on[i] = 1.0;
        turn = max(turn, length(n - unpackNormal(stored)));
    }
    // It ends within reach on both sides: a chain, a wire, a prong, a thin band.
    if (on[0] + on[1] < 0.5 || on[2] + on[3] < 0.5) return 1.0;
    // A surface that turns away from you is longer than it looks.
    float facing = max(dot(n, normalize(-view)), 0.15);
    return smoothstep(120.0, 230.0, turn * facing / (reach * metres));
}

// One size of stones, 2^level to the metre, fixed to the world. xyz: a stone's colour
// times how strongly it flashes now. w: how near the middle of the stone this spot is.
vec4 stoneLayer(vec3 local, float level, vec3 n, vec3 eye)
{
    float density = exp2(level);
    // Counted from the origin in whole stones, so the same stone has the same number
    // at a region's corner and four kilometres up.
    vec3 whole = floor(aurexaFireOrigin * density);
    vec3 scaled = (aurexaFireOrigin * density - whole) + local * density;
    vec3 key = (mod(floor(scaled) + mod(whole, 4096.0), 4096.0) + level * 97.0) / 4096.0;
    vec3 seed = hash3(key);
    if (seed.x > aurexaFireShape.y) return vec4(0);
    // Every stone is cut and set a little differently, and rocks on its own beat, so its
    // facet sweeps through the light and flashes even when you and the light stand still.
    float t = aurexaFireLook.z * aurexaDanceSpeed, rate = 1.2 + 3.0 * seed.y, phase = seed.z * 6.2832;
    vec3 lean = (hash3(key + 0.17) * 2.0 - 1.0) * 0.7;
    lean += vec3(sin(t * rate + phase), cos(t * rate * 1.31 + phase * 1.7), sin(t * rate * 0.77 + phase * 2.9)) * (0.3 * aurexaFireLook.y);
    vec3 facet = normalize(n + lean * mat3(aurexaInvView));
    float sharp = aurexaFireShape.w;
    // The sun or moon, and two lamps that travel with the camera, so rooms and nights sparkle too.
    float flash = pow(max(dot(facet, normalize(normalize(aurexaLightDir) + eye)), 0.0), sharp);
    flash = max(flash, 0.75 * pow(max(dot(facet, normalize(vec3(0.39, 0.65, 0.65) + eye)), 0.0), sharp));
    flash = max(flash, 0.55 * pow(max(dot(facet, normalize(vec3(-0.62, 0.26, 0.74) + eye)), 0.0), sharp));
    if (flash < 0.004) return vec4(0);
    flash = min(flash * 4.0, 1.0);
    // Fire: most stones split the light into a colour that shifts as they turn. Some stay white.
    vec3 fire = spectrum(fract(seed.z * 3.0 + dot(facet, eye) * 4.0));
    float coloured = aurexaFireLook.x * 0.85 * step(0.25, fract(seed.y * 7.0));
    vec3 across = fract(scaled) - (0.3 + 0.4 * hash3(key + 0.31));
    return vec4(mix(vec3(1.0), fire, coloured) * flash, 1.0 - smoothstep(0.12, 0.42, length(across)));
}

// The stones at one spot of the picture: their colour times how strongly they flash
// right now. As dots, each stone is a small round light. Otherwise the whole stone counts.
vec3 stone(vec2 uv, vec2 pixel, bool dots)
{
    float depth = texture(depthMap, uv).r;
    if (depth >= 0.999999) return vec3(0);
    vec4 stored = texture(normalMap, uv);
    float jewel = polish(stored, texture(specularRect, uv));
    if (jewel <= 0.0) return vec3(0);
    vec3 n = unpackNormal(stored), view = viewAt(uv, depth);
    float metres = max(-view.z, 0.02) * aurexaFireShape.z;
    // Too far to make out a stone: no sparkle, and no glitter on distant things.
    jewel *= (1.0 - smoothstep(0.006, 0.016, metres)) * fine(uv, pixel, n, view, metres);
    if (jewel <= 0.0) return vec3(0);
    // Stones in shadow keep a little life. In the light they blaze.
    jewel *= mix(0.3, 1.0, smoothstep(0.03, 0.45, brightness(texture(diffuseRect, uv).rgb)));
    // Stones keep about the same size on screen at any zoom: closer in, finer ones fade
    // in between the bigger ones, so they never pop or vanish.
    float level = clamp(log2(1.0 / (metres * aurexaFireShape.x)), 0.0, 14.0);
    float coarse = floor(level), blend = level - coarse;
    vec3 local = (aurexaInvView * vec4(view, 1.0)).xyz, eye = normalize(-view);
    vec4 a = stoneLayer(local, coarse, n, eye), b = stoneLayer(local, coarse + 1.0, n, eye);
    return (a.rgb * (dots ? a.a : 1.0) * (1.0 - blend) + b.rgb * (dots ? b.a : 1.0) * blend) * jewel;
}

// Every lit stone nearby, drawn as a star: a hot pale core, a soft glow and thin arms
// that fade out and split into colour towards their tips.
vec3 stars(vec2 pixel)
{
    float size = aurexaStarShape.x, reachPixels = aurexaStarShape.y, points = aurexaStarShape.z;
    vec2 p = tc / pixel, home = floor(p / size);
    float reach = clamp(ceil(reachPixels / size), 1.0, 2.0), wedge = 3.14159265 / points;
    vec2 cells = vec2(textureSize(bloomMap, 0));
    vec3 sum = vec3(0);
    for (int y = -2; y <= 2; ++y)
        for (int x = -2; x <= 2; ++x)
        {
            vec2 cell = home + vec2(float(x), float(y));
            if (abs(float(x)) > reach || abs(float(y)) > reach || any(lessThan(cell, vec2(0))) || any(greaterThanEqual(cell, cells))) continue;
            vec4 s = texelFetch(bloomMap, ivec2(cell), 0);
            float lit = brightness(s.rgb);
            if (lit < 0.01) continue;
            // Where in its cell the stone is: one of sixteen places.
            float place = floor(s.a * 16.0);
            vec2 d = p - (cell + (vec2(mod(place, 4.0), floor(place / 4.0)) + 0.5) * 0.25) * size;
            float r = length(d), angle = atan(d.y, d.x) - aurexaStarShape.w + wedge;
            // With more than four points every second arm is shorter, like a cut-glass filter.
            float arms = reachPixels * (0.4 + 0.6 * lit) * (points > 4.5 && mod(floor(angle / (2.0 * wedge)), 2.0) > 0.5 ? 0.55 : 1.0);
            if (r > reachPixels) continue;
            float off = abs(mod(angle, 2.0 * wedge) - wedge), across = r * sin(off);
            float arm = exp(-across * across / 0.45) * pow(max(1.0 - r / arms, 0.0), 2.2);
            float core = exp(-r * r / (0.8 + 1.6 * lit)), halo = 0.16 * exp(-r * r / (reachPixels * reachPixels * 0.05));
            vec3 hue = s.rgb / lit;
            vec3 fire = mix(vec3(1.0), spectrum(fract(r / arms * 0.8 + dot(s.rgb, vec3(0.3)))), aurexaFireLook.x * 0.5);
            sum += lit * (core * mix(hue, vec3(1.0), 0.6) + arm * 0.9 * hue * fire + halo * hue);
        }
    return sum;
}

void main()
{
    frag_color = vec4(0);
    vec2 pixel = max(aeloPhotoScale, 1.0) / vec2(textureSize(diffuseRect, 0));
    if (aurexaStarMode == 1)
    {
        // One texel for each screen cell: the stone in it that flashes most now, and where
        // it is. Sixteen looks to a cell, so a chain two pixels wide is found too.
        vec2 corner = floor(gl_FragCoord.xy) * aurexaStarShape.x;
        vec4 best = vec4(0);
        for (int i = 0; i < 16; ++i)
        {
            vec2 uv = (corner + (vec2(float(i % 4), float(i / 4)) + 0.5) * aurexaStarShape.x * 0.25) * pixel;
            if (any(lessThan(uv, pixel * 2.0)) || any(greaterThan(uv, vec2(1) - pixel * 2.0))) continue;
            vec3 lit = clamp(stone(uv, pixel, false), vec3(0), vec3(1));
            if (brightness(lit) > brightness(best.rgb)) best = vec4(lit, (float(i) + 0.5) / 16.0);
        }
        frag_color = best;
        return;
    }
    if (any(lessThan(tc, pixel*2.0)) || any(greaterThan(tc, vec2(1)-pixel*2.0))) return;
    if (aurexaSparkleDebug == 3) { frag_color = vec4(texture(diffuseRect, tc).rgb, 1); return; }
    if (aurexaSparkleDebug == 4) { frag_color = vec4(vec3(texture(depthMap, tc).r), 1); return; }
    // Exclude sky. UI/HUD is drawn later and never feeds this effect.
    float depth = texture(depthMap, tc).r;
    if (depth >= 0.999999) return;

    // The stars of the brightest stones, and every other lit stone as a small dot of light.
    vec3 fire = aurexaFireEnabled != 0 && aurexaStarMode == 2 ? stars(pixel) + stone(tc, pixel, true) : vec3(0);

    if (aurexaMaterialsOnly != 0 && reflectiveness(tc) < 0.1)
    {
        frag_color = vec4(clamp(fire, vec3(0), vec3(1)), 0);
        return;
    }
    vec3 color = texture(diffuseRect, tc).rgb;
    float peak = brightness(color);
    vec3 highlight = vec3(0);
    if (peak > aurexaThreshold)
    {
        float average = 0.0;
        float neighborMax = 0.0;
        for (int axis = 0; axis < 4; ++axis)
        {
            vec2 direction = axis == 0 ? vec2(1,0) : axis == 1 ? vec2(-1,0) : axis == 2 ? vec2(0,1) : vec2(0,-1);
            neighborMax = max(neighborMax, brightness(texture(diffuseRect, tc+direction*pixel).rgb));
            average += brightness(texture(diffuseRect, tc+direction*pixel*2.0).rgb) * 0.25;
        }
        // Broad white areas and ordinary edges do not generate a sheet of glitter.
        float isolated = smoothstep(0.015, 0.12, peak-average);
        float localPeak = smoothstep(-0.005, 0.015, peak-neighborMax);
        float strength = smoothstep(aurexaThreshold, 1.0, peak) * isolated * localPeak;
        highlight = clamp(color, vec3(0), vec3(1))*strength;
    }
    frag_color = vec4(clamp(max(highlight, fire), vec3(0), vec3(1)), 0);
}
