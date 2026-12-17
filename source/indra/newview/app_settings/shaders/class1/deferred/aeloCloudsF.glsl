/**
 * @file class1/deferred/aeloCloudsF.glsl
 * Aelo weather clouds. Two programs share this file: the first walks through a
 * layer of cloud into a small picture, the second (AELO_CLOUDS_LAY) lays that
 * picture over the open sky, with the lightning in front of it.
 *
 * SPDX-License-Identifier: LGPL-2.1-only
 */

/*[EXTRA_CODE_HERE]*/

out vec4 frag_color;

in vec2 vary_fragcoord;

uniform sampler2D diffuseMap;        // tiling noise (green is red moved by 37,17), or the small picture
uniform mat4 aeloCloudInvProjection;
uniform mat4 aeloCloudInvView;
uniform vec4 aeloCloudSky;           // cover, storm, most steps, haze
uniform vec4 aeloCloudDrift;         // travel x and y in km, slow churn, seconds
uniform vec4 aeloCloudSun;           // direction to the light, its strength
uniform vec3 aeloCloudSunTint;
uniform vec3 aeloCloudAir;           // light from the sky itself
uniform vec4 aeloCloudStrike;        // where the lightning is (unit x,y), flash, shape seed

vec3 aeloCloudRay()
{
    vec4 eye = aeloCloudInvProjection * vec4(vary_fragcoord * 2.0 - 1.0, 1.0, 1.0);
    return normalize(mat3(aeloCloudInvView) * (eye.xyz / eye.w));
}

#ifdef AELO_CLOUDS_LAY

float aeloBoltHash(float n)
{
    return fract(sin(n * 91.17 + aeloCloudStrike.w * 7.31) * 43758.5453);
}

// A wandering line: how far it is off centre at this height.
float aeloBoltPath(float height, float seed)
{
    float off = 0.0;
    float size = 0.055;
    float rate = 9.0;
    for (int i = 0; i < 5; ++i)
    {
        float at = height * rate;
        float cell = floor(at);
        off += size * (mix(aeloBoltHash(cell + seed), aeloBoltHash(cell + 1.0 + seed), at - cell) - 0.5);
        size *= 0.52;
        rate *= 2.3;
    }
    return off;
}

vec3 aeloBolt(vec3 ray, float pixel)
{
    float flash = aeloCloudStrike.z;
    if (flash <= 0.004 || ray.z < -0.02 || ray.z > 0.45) return vec3(0.0);
    vec2 flat2 = normalize(ray.xy + vec2(0.00001));
    float ahead = dot(flat2, aeloCloudStrike.xy);
    if (ahead < 0.6) return vec3(0.0);
    float side = flat2.x * aeloCloudStrike.y - flat2.y * aeloCloudStrike.x;
    float top = 0.30;
    float height = ray.z / top;
    float fade = 1.0 - smoothstep(0.72, 1.0, height);
    float width = max(pixel * 0.8, 0.0011);
    float miss = abs(side - aeloBoltPath(height, 0.0));
    float light = width / (miss + width * 0.35) * 0.55 + 0.018 / (miss + 0.03) * 0.35;
    // Two thinner branches leave the main line part of the way down.
    for (int i = 0; i < 2; ++i)
    {
        float from = 0.72 - 0.26 * float(i) - 0.10 * aeloBoltHash(float(i) + 3.0);
        float length2 = 0.30 + 0.16 * aeloBoltHash(float(i) + 5.0);
        float down = (from - height) / length2;
        if (down < 0.0 || down > 1.0) continue;
        float lean = (float(i) * 2.0 - 1.0) * (0.06 + 0.06 * aeloBoltHash(float(i) + 8.0));
        float at = aeloBoltPath(from, 0.0) + lean * down + aeloBoltPath(height, 40.0 + 17.0 * float(i)) * down * 0.7;
        light += width * 0.6 / (abs(side - at) + width * 0.5) * 0.35 * (1.0 - down);
    }
    light = max(light - 0.16, 0.0);
    return vec3(0.80, 0.86, 1.0) * light * fade * flash * 2.6;
}

void main()
{
    vec3 ray = aeloCloudRay();
    // A small spread hides the grain the walk leaves in the small picture.
    vec2 texel = 0.75 / vec2(textureSize(diffuseMap, 0));
    vec4 cloud = texture(diffuseMap, vary_fragcoord) * 0.28;
    cloud += (texture(diffuseMap, vary_fragcoord + vec2(texel.x, texel.y)) +
              texture(diffuseMap, vary_fragcoord + vec2(-texel.x, texel.y)) +
              texture(diffuseMap, vary_fragcoord + vec2(texel.x, -texel.y)) +
              texture(diffuseMap, vary_fragcoord - texel)) * 0.18;
    float pixel = length(fwidth(ray));
    cloud.rgb += aeloBolt(ray, pixel);
    // Last step: one shade of dither, so wide soft greys do not band.
    float grain = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)))) - 0.5;
    frag_color = vec4(max(cloud.rgb * (1.0 + grain * 0.012), vec3(0.0)), clamp(cloud.a, 0.0, 1.0));
}

#else

const float aeloPlanet = 220.0;   // km: smaller than ours, so the layer meets the horizon sooner
const float aeloBase = 0.85;
const float aeloTop = 2.75;

// Smooth 3D noise from one read: two layers of the same grid, side by side.
float aeloCloudNoise(vec3 p)
{
    vec3 cell = floor(p);
    vec3 f = p - cell;
    f = f * f * (3.0 - 2.0 * f);
    vec2 uv = cell.xy + vec2(37.0, 17.0) * cell.z + f.xy;
    vec2 pair = textureLod(diffuseMap, (uv + 0.5) / 256.0, 0.0).rg;
    return mix(pair.x, pair.y, f.z);
}

// How tall the layer stands and how much of the sky it takes here.
vec2 aeloCloudMap(vec2 at)
{
    float wide = aeloCloudNoise(vec3(at * 0.23, 3.5));
    float middling = aeloCloudNoise(vec3(at * 0.71 + 7.0, 9.5));
    float cover = aeloCloudSky.x;
    float patchy = wide * 0.6 + middling * 0.4;
    return vec2(clamp(cover * 1.18 + (patchy - 0.5) * mix(0.9, 0.34, cover), 0.0, 1.15), wide);
}

float aeloCloudBody(vec3 p, float height, vec2 map, bool fine)
{
    float storm = aeloCloudSky.y;
    float tall = mix(0.42, 0.95, clamp(map.y * 0.7 + storm * 0.6, 0.0, 1.0));
    float profile = smoothstep(0.0, 0.10, height) * (1.0 - smoothstep(tall * 0.45, tall, height));
    if (profile <= 0.0 || map.x <= 0.0) return 0.0;
    vec3 q = vec3(p.xy, p.z * 1.15) * mix(1.9, 1.35, aeloCloudSky.y);
    q.z += aeloCloudDrift.z;
    float shape = aeloCloudNoise(q) * 0.56 + aeloCloudNoise(q * 2.07 + 11.3) * 0.28;
    if (fine)
    {
        shape += aeloCloudNoise(q * 4.3 + 4.7) * 0.16;
        // Rounded tops and ragged undersides.
        float curl = aeloCloudNoise(q * 9.1 - aeloCloudDrift.z * 1.7) * 0.65 + aeloCloudNoise(q * 19.7) * 0.35;
        shape -= mix(1.0 - curl, curl, clamp(height * 4.0, 0.0, 1.0)) * 0.17;
    }
    else shape += 0.03;
    float need = 0.80 - map.x * 0.66;
    return clamp((shape - need) * 3.2, 0.0, 1.0) * profile;
}

float aeloCloudPhase(float mu, float g)
{
    return (1.0 - g * g) / pow(1.0 + g * g - 2.0 * g * mu, 1.5) * 0.25;
}

void main()
{
    frag_color = vec4(0.0);
    vec3 ray = aeloCloudRay();
    float cover = aeloCloudSky.x;
    float storm = aeloCloudSky.y;
    if (cover <= 0.002 || ray.z < -0.015) return;

    // Where the ray enters and leaves the layer, on a curved sky.
    float up = max(ray.z, 0.0);
    float low = sqrt(up * up * aeloPlanet * aeloPlanet + 2.0 * aeloPlanet * aeloBase + aeloBase * aeloBase) - up * aeloPlanet;
    float high = sqrt(up * up * aeloPlanet * aeloPlanet + 2.0 * aeloPlanet * aeloTop + aeloTop * aeloTop) - up * aeloPlanet;
    float far0 = min(high, low + 9.0);
    int steps = int(aeloCloudSky.z);
    float stride = (far0 - low) / float(steps);
    float grain = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
    float along = low + stride * grain;

    vec3 sun = normalize(aeloCloudSun.xyz + vec3(0.0, 0.0, 0.0001));
    float mu = dot(ray, sun);
    float phase = min(mix(aeloCloudPhase(mu, 0.55), aeloCloudPhase(mu, -0.22), 0.5), 0.75) + 0.26;
    vec3 sunLight = aeloCloudSunTint * aeloCloudSun.w * phase * mix(mix(2.3, 1.5, cover), 0.45, storm);
    vec3 skyLight = aeloCloudAir;

    vec3 light = vec3(0.0);
    float clear = 1.0;
    float reached = 0.0;
    float weighed = 0.0;
    for (int i = 0; i < 56; ++i)
    {
        if (i >= steps || clear < 0.015) break;
        vec3 p = ray * along;
        float height = (p.z + dot(p.xy, p.xy) / (2.0 * aeloPlanet) - aeloBase) / (aeloTop - aeloBase);
        vec3 at = vec3(p.xy - aeloCloudDrift.xy, height * (aeloTop - aeloBase));
        vec2 map = aeloCloudMap(at.xy);
        float body = aeloCloudBody(at, height, map, true);
        if (body > 0.004)
        {
            // How much cloud stands between here and the light.
            float shade = 0.0;
            float reach = 0.10;
            for (int k = 0; k < 4; ++k)
            {
                vec3 towards = at + sun * reach;
                float above = height + sun.z * reach / (aeloTop - aeloBase);
                if (above > 1.0) break;
                shade += aeloCloudBody(towards, above, map, false) * reach;
                reach *= 1.9;
            }
            float thick = body * mix(7.0, 11.0, max(cover * 0.6, storm));
            float beer = exp(-shade * 5.5);
            float soft = exp(-shade * 1.4) * 0.32;            // light that has bounced about inside
            float powder = 1.0 - exp(-body * 7.0) * 0.55;
            float lifted = clamp(height * 1.35, 0.0, 1.0);
            // Undersides lose the sky above them as the layer fills in.
            float under = mix(mix(0.66, 0.36, cover), mix(0.34, 0.17, storm), clamp(cover * 1.1 - 0.1 + storm * 0.4, 0.0, 1.0));
            // Hollows and swells along the base, so a closed sky is never flat.
            float belly = aeloCloudNoise(vec3(at.xy * mix(1.5, 1.05, storm), 2.5)) * 0.6 + aeloCloudNoise(vec3(at.xy * 3.9 + 5.0, 6.5 + aeloCloudDrift.z)) * 0.4;
            under *= mix(1.0, 0.22 + 1.56 * belly, clamp(cover * 1.3 - 0.35, 0.0, 1.0));
            vec3 glow = sunLight * (beer + soft) * powder + skyLight * mix(under, 1.15, lifted * lifted);
            // Lightning inside the cloud, brightest around the strike.
            if (aeloCloudStrike.z > 0.0)
            {
                vec2 off = p.xy - aeloCloudStrike.xy * 4.2;
                glow += vec3(0.62, 0.70, 1.0) * aeloCloudStrike.z * (1.3 * exp(-dot(off, off) * 0.22) + 0.05) * (0.45 + 0.55 * body);
            }
            float passed = exp(-thick * stride * 2.6);
            light += glow * clear * (1.0 - passed);
            weighed += along * clear * (1.0 - passed);
            reached += clear * (1.0 - passed);
            clear *= passed;
        }
        along += stride;
    }
    float solid = 1.0 - clear;
    if (solid <= 0.001) return;

    // Far cloud takes the colour of the air in between, and the layer closes
    // softly on the horizon instead of ending in a line.
    float distance2 = weighed / max(reached, 0.0001);
    vec3 airColor = aeloCloudAir * mix(1.02, 0.46, storm) * mix(1.0, 0.74, cover);
    float air = 1.0 - exp(-pow(max(distance2 - 1.0, 0.0) * mix(0.060, 0.10, cover), 1.4));
    light = mix(light, airColor * solid, air);
    float horizon = smoothstep(-0.015, 0.03, ray.z);
    float closed = (1.0 - smoothstep(0.0, 0.10, ray.z)) * smoothstep(0.45, 0.85, cover);
    light = mix(light, airColor, closed * (1.0 - solid));
    solid = mix(solid, 1.0, closed);
    frag_color = vec4(light, solid) * horizon;
}

#endif
