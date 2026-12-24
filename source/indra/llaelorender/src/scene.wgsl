// SPDX-License-Identifier: LGPL-2.1-only
struct Camera {
    view_projection: mat4x4<f32>, inverse_view_projection: mat4x4<f32>,
    light: vec4<f32>, sun:vec4<f32>, ambient:vec4<f32>, eye:vec4<f32>,
    sky:vec4<f32>, horizon:vec4<f32>, fog:vec4<f32>, options:vec4<f32>, water:vec4<f32>,
    // x: surface exposure, y: sky exposure, z: local light count, w: bake mode.
    grade:vec4<f32>,
    // Per light: position and radius, then colour and falloff.
    lights:array<vec4<f32>,16>,
    // Sun or moon view of the near shadow layer.
    shadow:mat4x4<f32>,
    // x: shadows on, y: near layer texel in scene units, z: its depth bias,
    // w: softness.
    shadow_info:vec4<f32>,
    // x: corner shading strength, y: its reach in scene units, z: glow strength.
    post:vec4<f32>,
    // x: reflection view ready, y: room size for placing reflections,
    // z: blurriest level, w: 1 while drawing the reflection view itself.
    probe:vec4<f32>,
    // Where the reflection view was taken from.
    probe_at:vec4<f32>,
    // The main view's look. curve: tone curve (0 PBR Neutral, 1 ACES Hill),
    // curve mix, colour of the code on waiting skin (0xRRGGBB), vibrance. look: grade strength, contrast,
    // saturation, warmth. levels: black, white, gamma, fade.
    curve:vec4<f32>, look:vec4<f32>, levels:vec4<f32>,
    // x: sharpen, y: vignette, z: bloom, w: contact shadows.
    effects:vec4<f32>,
    // xy: this frame's sub-pixel shift (clip units), z: earlier frames
    // usable, w: share of this frame in the smoothed picture.
    jitter:vec4<f32>,
    // The last frame's unshifted view.
    previous:mat4x4<f32>,
    // The far shadow layer's sun view; `shadow` is the near layer.
    shadow_far:mat4x4<f32>,
    // x: far layer texel in scene units, y: its depth bias, z: texture level
    // bias (sharper while smoothing), w: 1 while edge smoothing is on.
    cascade:vec4<f32>,
    // x: sun rays strength, y: depth of field strength, zw: the sun on screen.
    rays:vec4<f32>,
    // Projector lights: the way each points, then the cosine of half its cone
    // (0 for a lamp that shines all around).
    spots:array<vec4<f32>,8>,
    // x: 1 while last frame's depth is usable, y and z: the near and far
    // clip it was drawn with (see `uncovered`).
    before:vec4<f32>,
    // Projector pictures: each light's up direction (the picture's top), then
    // the picture's width over its height, 0 for a plain cone.
    projectors:array<vec4<f32>,8>,
    // Projector ambiance, four lights per row.
    ambiance:array<vec4<f32>,2>,
    // Water: two wind directions (xy each) the ripples travel; x of ripples
    // is their strength.
    waves:vec4<f32>,
    ripples:vec4<f32>,
}
@group(0) @binding(0) var<uniform> camera: Camera;
@group(0) @binding(1) var shadow_map: texture_depth_2d_array;
@group(0) @binding(2) var shadow_sampler: sampler_comparison;
@group(0) @binding(3) var probe_map: texture_cube<f32>;
@group(0) @binding(4) var probe_sampler: sampler;
// The picture each projector light throws, one layer per light (see
// `refresh_projectors`).
@group(0) @binding(5) var projector_maps: texture_2d_array<f32>;

// What a surface sees in a mirror direction: the room around the camera,
// sharp for smooth surfaces and blurred for rough ones. The direction is
// corrected for a room-sized sphere so near walls land in the right place.
fn mirrored(world: vec3<f32>, direction: vec3<f32>, rough: f32, sky: vec3<f32>) -> vec3<f32> {
    if camera.probe.x < 0.5 { return sky; }
    let from_probe = world - camera.probe_at.xyz;
    let radius = camera.probe.y;
    let b = dot(from_probe, direction);
    let reach = b * b - (dot(from_probe, from_probe) - radius * radius);
    var look = direction;
    if reach > 0.0 {
        let travel = -b + sqrt(reach);
        if travel > 0.0 { look = from_probe + direction * travel; }
    }
    return textureSampleLevel(probe_map, probe_sampler, look, clamp(rough, 0.0, 1.0) * camera.probe.z).rgb;
}

// Exposure and the filmic curve, except while drawing the reflection view,
// which keeps plain light values for the surfaces that reflect it.
fn finish(c: vec3<f32>, exposure: f32) -> vec3<f32> {
    if camera.probe.w > 0.5 { return c; }
    return grade(c, exposure);
}
// flags.x: draw flags; y/z/w: normal, specular and emissive maps present.
struct Material {
    flags: vec4<u32>, specular: vec4<f32>, surface: vec4<f32>, emissive: vec4<f32>,
    // Normal and specular/ORM map placement relative to the base UV: 2x2 linear
    // parts (columns), then offsets [normal u, normal v, specular u, specular v].
    normal_uv: vec4<f32>, specular_uv: vec4<f32>, uv_offset: vec4<f32>,
    // Emissive map placement: 2x2 linear part, then offset in xy.
    emissive_uv: vec4<f32>, emissive_offset: vec4<f32>,
    // Texture animation (see aelo_renderer.h): mode, frames across and down,
    // start; length, rate, rotation, repeats s; repeats t, offsets s and t.
    animation: vec4<f32>, motion: vec4<f32>, placing: vec4<f32>,
}
// One face's material and maps at a time. With the shared table (see
// table.wgsl) this block is swapped for one list the whole scene reads from.
// <surface>
@group(1) @binding(0) var albedo: texture_2d<f32>;
@group(1) @binding(1) var surface_sampler: sampler;
@group(1) @binding(2) var<uniform> material: Material;
@group(1) @binding(3) var normal_map: texture_2d<f32>;
@group(1) @binding(4) var specular_map: texture_2d<f32>;
@group(1) @binding(5) var emissive_map: texture_2d<f32>;
fn use_slot(slot: u32) {}
fn base_map(uv: vec2<f32>, bias: f32) -> vec4<f32> { return textureSampleBias(albedo, surface_sampler, uv, bias); }
fn bump_map(uv: vec2<f32>) -> vec4<f32> { return textureSample(normal_map, surface_sampler, uv); }
fn shine_map(uv: vec2<f32>) -> vec4<f32> { return textureSample(specular_map, surface_sampler, uv); }
fn glow_map(uv: vec2<f32>, bias: f32) -> vec4<f32> { return textureSampleBias(emissive_map, surface_sampler, uv, bias); }
// A particle's picture: bound alone in group 1 (see `particle_layout`).
fn particle_map(uv: vec2<f32>) -> vec4<f32> { return textureSample(albedo, surface_sampler, uv); }
// </surface>

// C-style remainder: keeps the sign of what is divided.
fn remainder(x: f32, y: f32) -> f32 { return x - trunc(x / y) * y; }

// Second Life texture animation, played here: the base texture slides,
// turns, grows or steps through a grid of frames over time.
fn animated_uv(uv: vec2<f32>) -> vec2<f32> {
    let mode = u32(material.animation.x);
    if ((mode & 1u) == 0u) { return uv; }
    let size = material.animation.yz;
    let looped = (mode & 2u) != 0u;
    let gliding = (mode & 16u) != 0u;
    let bounce = (mode & 8u) != 0u;
    var frames = max(1.0, size.x * size.y);
    if (material.motion.x != 0.0) { frames = material.motion.x; }
    var whole = frames;
    if (bounce) {
        if (gliding) { whole = 2.0 * frames; }
        else if (looped) { whole = max(1.0, 2.0 * frames - 2.0); }
        else { whole = max(1.0, 2.0 * frames - 1.0); }
    }
    var count = camera.post.w * material.motion.y;
    if (looped) { count = remainder(count, whole); } else { count = min(whole - 1.0, count); }
    if (!gliding) { count = min(whole - 1.0, floor(count + 0.01)); }
    if (bounce && count >= frames) {
        if (gliding) { count = frames - (count - frames); } else { count = (frames - 1.99) - (count - frames); }
    }
    if ((mode & 4u) != 0u) {
        if (gliding) { count = frames - count; } else { count = (frames - 0.99) - count; }
    }
    count += material.animation.w;
    if (!gliding) { count = round(count); }
    var turn = material.motion.z;
    var repeats = vec2<f32>(material.motion.w, material.placing.x);
    var offset = material.placing.yz;
    if ((mode & 32u) != 0u) {
        turn = count;
    } else if ((mode & 64u) != 0u) {
        repeats = vec2<f32>(count);
    } else if (size.x > 0.0 && size.y > 0.0) {
        repeats = 1.0 / size;
        let column = remainder(count, size.x) * repeats.x;
        let row = trunc(count / size.x) * repeats.y;
        offset = vec2<f32>(-0.5 + 0.5 * repeats.x + column, 0.5 - 0.5 * repeats.y - row);
    } else {
        repeats = vec2<f32>(1.0);
        offset = vec2<f32>(count, 0.0);
    }
    // The face's own placement: turned about the middle, repeated, offset.
    let centred = uv - vec2<f32>(0.5);
    let c = cos(turn);
    let s = sin(turn);
    return vec2<f32>((c * centred.x + s * centred.y) * repeats.x + offset.x + 0.5,
                     (c * centred.y - s * centred.x) * repeats.y + offset.y + 0.5);
}
struct Bone { transform:mat4x4<f32>, normal:mat4x4<f32> }
struct Influence { joints:vec4<u32>, weights:vec4<f32> }
@group(2) @binding(0) var<storage,read> bones:array<Bone>;
@group(2) @binding(1) var<storage,read> influences:array<Influence>;
// The bones as the last frame showed them, so moving things report how far
// each of their pixels travelled.
@group(2) @binding(2) var<storage,read> bones_before:array<Bone>;
struct VertexOutput {
    // The same depth in every pass that draws a surface, so see-through
    // avatar layers drawn after their own depth meet it exactly.
    @builtin(position) @invariant position: vec4<f32>,
    @location(0) normal: vec3<f32>,
    @location(1) color: vec4<f32>,
    @location(2) uv: vec2<f32>,
    @location(3) world: vec3<f32>,
    // Last frame's view of where this point was, and of where it is now.
    @location(4) before: vec4<f32>,
    @location(5) still: vec4<f32>,
    // Which material in the shared table (0 when drawn one face at a time).
    @location(6) @interpolate(flat) slot: u32,
}
@vertex fn vertex_main(
    @location(0) position: vec3<f32>,
    @location(1) normal: vec3<f32>,
    @location(2) color: vec4<f32>,
    @location(3) uv: vec2<f32>,
    @builtin(vertex_index) index:u32,
    @builtin(instance_index) instance: u32
) -> VertexOutput {
    var output: VertexOutput;
    output.slot = instance >> 1u;
    let placed = place(position, normal, index);
    output.position = camera.view_projection * placed.world;
    output.normal = placed.normal;
    output.color = color;
    output.uv = uv;
    output.world = placed.world.xyz;
    output.still = camera.previous * placed.world;
    output.before = camera.previous * placed_before(position, index);
    return output;
}

// Where the last frame's bones held this vertex.
fn placed_before(position: vec3<f32>, index: u32) -> vec4<f32> {
    let skin = influences[index];
    let total = dot(skin.weights, vec4<f32>(1.0));
    if total <= 0.0 { return vec4<f32>(position, 1.0); }
    var world = vec4<f32>(0.0);
    for (var slot = 0u; slot < 4u; slot++) {
        let weight = skin.weights[slot] / total;
        if weight > 0.0 {
            world += bones_before[skin.joints[slot]].transform * vec4<f32>(position, 1.0) * weight;
        }
    }
    return world;
}

// How far a moving thing carried this pixel since the last frame, on screen,
// beyond what the camera's own motion explains, and (z) how much nearer or
// farther it was then, as a share of its distance now as the last frame saw
// it. Zero for anything standing still.
fn carried(before: vec4<f32>, still: vec4<f32>) -> vec4<f32> {
    if before.w <= 0.0 || still.w <= 0.0 { return vec4<f32>(0.0); }
    let shift = before.xy / before.w - still.xy / still.w;
    return vec4<f32>(shift.x * 0.5, -shift.y * 0.5, before.w / still.w - 1.0, 0.0);
}

// Where a vertex ends up once its bones have moved it.
struct Placed { world: vec4<f32>, normal: vec3<f32> }
fn place(position: vec3<f32>, normal: vec3<f32>, index: u32) -> Placed {
    var placed: Placed;
    placed.world = vec4<f32>(position, 1.0);
    placed.normal = normal;
    let skin = influences[index];
    let total = dot(skin.weights, vec4<f32>(1.0));
    if total > 0.0 {
        placed.world = vec4<f32>(0.0); placed.normal = vec3<f32>(0.0);
        for (var slot = 0u; slot < 4u; slot++) {
            let weight = skin.weights[slot] / total;
            if weight > 0.0 {
                let bone = bones[skin.joints[slot]];
                placed.world += bone.transform * vec4<f32>(position, 1.0) * weight;
                placed.normal += (bone.normal * vec4<f32>(normal, 0.0)).xyz * weight;
            }
        }
    }
    return placed;
}

// Shadow pass: depth as seen from the sun or moon. Cutout leaves cast
// shadows with their holes; see-through surfaces are not drawn here.
struct ShadowOutput { @builtin(position) position: vec4<f32>, @location(0) uv: vec2<f32>, @location(1) alpha: f32, @location(2) @interpolate(flat) slot: u32 }
@vertex fn shadow_vertex(
    @location(0) position: vec3<f32>,
    @location(1) normal: vec3<f32>,
    @location(2) color: vec4<f32>,
    @location(3) uv: vec2<f32>,
    @builtin(vertex_index) index: u32,
    @builtin(instance_index) instance: u32
) -> ShadowOutput {
    var output: ShadowOutput;
    // Even instances draw the near shadow layer, odd ones the far one; the
    // rest of the number picks the material in the shared table.
    let layer = instance & 1u;
    output.slot = instance >> 1u;
    var sun = camera.shadow;
    if layer == 1u { sun = camera.shadow_far; }
    output.position = sun * place(position, normal, index).world;
    output.uv = uv;
    output.alpha = color.a;
    return output;
}
@fragment fn shadow_fragment(input: ShadowOutput) {
    use_slot(input.slot);
    let texel = base_map(animated_uv(input.uv), 0.0);
    let flags = material.flags.x;
    // Terrain keeps its layer weights in the vertex colour, not see-through.
    let alpha = select(texel.a, 1.0, (flags & 32u) != 0u) * select(input.alpha, 1.0, (flags & 128u) != 0u);
    let cutoff = select(0.5, material.surface.w, material.surface.w > 0.0);
    if alpha < 0.001 || ((flags & 4u) != 0u && alpha < cutoff) { discard; }
}

// How much sun or moon reaches this point: 1 lit, 0 in shadow. Nine
// filtered taps give soft edges.
fn sunlit(world: vec3<f32>, n: vec3<f32>) -> f32 {
    if camera.shadow_info.x < 0.5 { return 1.0; }
    // The sharp near layer where it reaches, the wide far layer beyond, and
    // a soft hand-over between them.
    let near = shadow_layer(camera.shadow, world, n, camera.shadow_info.y, camera.shadow_info.z, 0.0);
    if near.y >= 1.0 { return near.x; }
    let far = shadow_layer(camera.shadow_far, world, n, camera.cascade.x, camera.cascade.y, 1.0);
    // The far layer fades out at its own edge rather than stopping on a line.
    return mix(mix(1.0, far.x, far.y), near.x, near.y);
}
// One shadow layer: how lit (x), and how fully this layer covers the point (y).
fn shadow_layer(sun: mat4x4<f32>, world: vec3<f32>, n: vec3<f32>, texel: f32, bias: f32, side: f32) -> vec2<f32> {
    let lifted = world + n * texel * 1.5;
    let clip = sun * vec4<f32>(lifted, 1.0);
    let ndc = clip.xyz / clip.w;
    let uv = vec2<f32>(ndc.x * 0.5 + 0.5, 0.5 - ndc.y * 0.5);
    if any(uv < vec2<f32>(0.0)) || any(uv > vec2<f32>(1.0)) || ndc.z > 1.0 || ndc.z < 0.0 { return vec2<f32>(1.0, 0.0); }
    // Softer shadows spread the nine samples wider.
    let step = mix(1.0, 3.0, camera.shadow_info.w) / f32(textureDimensions(shadow_map).x);
    let layer = i32(side);
    var sum = 0.0;
    for (var y = -1; y <= 1; y++) {
        for (var x = -1; x <= 1; x++) {
            sum += textureSampleCompareLevel(shadow_map, shadow_sampler, uv + vec2<f32>(f32(x), f32(y)) * step, layer, ndc.z - bias);
        }
    }
    let edge = max(abs(ndc.x), abs(ndc.y));
    return vec2<f32>(sum / 9.0, 1.0 - smoothstep(0.8, 0.95, edge));
}

// Colour plus the glow layer: Second Life's Glow lets a surface bleed light.
// Location 2 is how far a moving thing carried the pixel (see `carried`); the
// passes without a motion layer ignore it.
struct Shaded { @location(0) color: vec4<f32>, @location(1) glow: vec4<f32>, @location(2) motion: vec4<f32> }
fn shaded(color: vec3<f32>, alpha: f32) -> Shaded {
    var output: Shaded;
    output.color = vec4<f32>(color, alpha);
    output.glow = vec4<f32>(color * material.emissive.w + bloom(color), alpha);
    output.motion = vec4<f32>(0.0);
    return output;
}

// Bloom: the brightest parts of the picture bleed soft light around them.
fn bloom(color: vec3<f32>) -> vec3<f32> {
    let brightness = dot(color, vec3<f32>(0.2126, 0.7152, 0.0722));
    return color * smoothstep(0.55, 1.0, brightness) * camera.effects.z * 1.5;
}
const PI: f32 = 3.14159265;
// Maps are stored linear; colour maps are decoded here.
fn decode(c: vec3<f32>) -> vec3<f32> { return pow(max(c, vec3<f32>(0.0)), vec3<f32>(2.2)); }
// Exposure, then a filmic curve so bright light rolls off instead of clipping.
// Khronos PBR Neutral: colours stay true until near white, then roll off.
fn neutral_curve(input: vec3<f32>) -> vec3<f32> {
    let start = 0.76;
    let lowest = min(input.r, min(input.g, input.b));
    let offset = select(0.04, lowest - 6.25 * lowest * lowest, lowest < 0.08);
    var c = input - offset;
    let peak = max(c.r, max(c.g, c.b));
    if peak < start { return c; }
    let room = 1.0 - start;
    let top = 1.0 - room * room / (peak + room - start);
    c = c * (top / peak);
    let wash = 1.0 - 1.0 / (0.15 * (peak - top) + 1.0);
    return mix(c, vec3<f32>(top), wash);
}

// ACES fit by Stephen Hill: filmic, stronger contrast in the highlights.
fn aces_curve(input: vec3<f32>) -> vec3<f32> {
    let into = mat3x3<f32>(vec3<f32>(0.59719, 0.07600, 0.02840), vec3<f32>(0.35458, 0.90834, 0.13383), vec3<f32>(0.04823, 0.01566, 0.83777));
    let out_of = mat3x3<f32>(vec3<f32>(1.60475, -0.10208, -0.00327), vec3<f32>(-0.53108, 1.10813, -0.07276), vec3<f32>(-0.07367, -0.00605, 1.07602));
    let v = into * input;
    let fitted = (v * (v + 0.0245786) - 0.000090537) / (v * (0.983729 * v + 0.4329510) + 0.238081);
    return clamp(out_of * fitted, vec3<f32>(0.0), vec3<f32>(1.0));
}

fn to_srgb(c: vec3<f32>) -> vec3<f32> {
    return select(1.055 * pow(c, vec3<f32>(1.0 / 2.4)) - 0.055, c * 12.92, c < vec3<f32>(0.0031308));
}
fn to_linear(c: vec3<f32>) -> vec3<f32> {
    return select(pow((c + 0.055) / 1.055, vec3<f32>(2.4)), c / 12.92, c < vec3<f32>(0.04045));
}

// Aelo's colour grade, done in display space like the main view: gentle
// S-curve contrast, saturation, warmth, levels, vibrance and fade.
fn aelo_look(color: vec3<f32>) -> vec3<f32> {
    let strength = camera.look.x;
    if strength <= 0.0 { return color; }
    var c = to_srgb(clamp(color, vec3<f32>(0.0), vec3<f32>(1.0)));
    c = c + (camera.look.y - 1.0) * 2.0 * (c - 0.5) * c * (1.0 - c);
    let weights = vec3<f32>(0.2126, 0.7152, 0.0722);
    c = mix(vec3<f32>(dot(c, weights)), c, camera.look.z);
    let warmth = camera.look.w;
    c = c * vec3<f32>(1.0 + 0.10 * warmth, 1.0 + 0.02 * warmth, 1.0 - 0.10 * warmth);
    c = clamp((c - camera.levels.x) / max(0.05, camera.levels.y - camera.levels.x), vec3<f32>(0.0), vec3<f32>(1.0));
    c = pow(c, vec3<f32>(1.0 / max(0.2, camera.levels.z)));
    let spread = max(c.r, max(c.g, c.b)) - min(c.r, min(c.g, c.b));
    c = mix(vec3<f32>(dot(c, weights)), c, 1.0 + camera.curve.w * (1.0 - spread));
    c = clamp(mix(c, vec3<f32>(0.16), camera.levels.w), vec3<f32>(0.0), vec3<f32>(1.0));
    return mix(color, to_linear(c), strength);
}

// Exposure, tone curve and grade, in the main view's order.
fn grade(c: vec3<f32>, exposure: f32) -> vec3<f32> {
    let exposed = max(c * exposure, vec3<f32>(0.0));
    let curved = select(neutral_curve(exposed), aces_curve(exposed), camera.curve.x > 0.5);
    let toned = mix(clamp(exposed, vec3<f32>(0.0), vec3<f32>(1.0)), curved, camera.curve.y);
    return aelo_look(clamp(toned, vec3<f32>(0.0), vec3<f32>(1.0)));
}

fn fogged(c: vec3<f32>, world: vec3<f32>) -> vec3<f32> {
    if camera.options.x <= 0.5 { return c; }
    let fog = 1.0 - exp(-distance(camera.eye.xyz, world) * camera.fog.a);
    return mix(c, camera.fog.rgb, clamp(fog, 0.0, 1.0));
}

// Moving water: eight trains of deep-water waves, long swells to short
// ripples, travelling with the region's two winds. Each runs at the speed
// deep water gives its length, and fades once a pixel covers too much of it
// to show (a far sea stays calm instead of glittering). `metres` is the
// point on the water; `footprint` how much of it one pixel covers.
fn water_normal(metres: vec2<f32>, footprint: f32) -> vec3<f32> {
    var first = camera.waves.xy;
    var second = camera.waves.zw;
    if dot(first, first) < 1e-6 { first = vec2<f32>(0.8, 0.6); }
    if dot(second, second) < 1e-6 { second = vec2<f32>(-0.5, 0.85); }
    first = normalize(first); second = normalize(second);
    let time = camera.post.w;
    var slope = vec2<f32>(0.0);
    var wavelength = 9.0;
    for (var k = 0u; k < 8u; k++) {
        let wind = select(second, first, (k & 1u) == 0u);
        // Each train a little off its wind, so the crests cross.
        let turn = (f32(k) - 3.5) * 0.22;
        let way = vec2<f32>(wind.x * cos(turn) - wind.y * sin(turn), wind.x * sin(turn) + wind.y * cos(turn));
        let number = 2.0 * PI / wavelength;
        let speed = sqrt(9.81 * number);
        let shown = 1.0 - smoothstep(wavelength * 0.2, wavelength * 0.45, footprint);
        let phase = dot(way, metres) * number - speed * time + f32(k) * 1.7;
        slope += way * cos(phase) * 0.055 * shown;
        wavelength *= 0.62;
    }
    slope *= camera.ripples.x;
    return normalize(vec3<f32>(-slope, 1.0));
}

// A projector light's picture where it lands: `out` runs from the light to
// the point, `footprint` is how much of the surface one pixel covers. The
// picture fills the light's view: its height spans the cone, its width that
// times the picture's own width over height, with its top towards the
// light's up. Returns the light's colour there, zero outside the picture.
fn projected(i: u32, out: vec3<f32>, spot: vec4<f32>, footprint: f32) -> vec3<f32> {
    let picture = camera.projectors[i];
    let depth = dot(out, spot.xyz);
    if depth <= 0.0001 { return vec3<f32>(0.0); }
    let right = normalize(cross(spot.xyz, picture.xyz));
    let top = cross(right, spot.xyz);
    let reach = sqrt(max(1.0 - spot.w * spot.w, 0.0)) / max(spot.w, 0.0001);
    let st = vec2<f32>(dot(out, right) / picture.w, dot(out, top)) / (depth * reach);
    let inside = (1.0 - smoothstep(0.92, 1.0, abs(st.x))) * (1.0 - smoothstep(0.92, 1.0, abs(st.y)));
    if inside <= 0.0 { return vec3<f32>(0.0); }
    // The smaller copy whose texels match the pixel, so far pictures stay calm.
    let texel = 2.0 * depth * reach / 256.0;
    let level = clamp(log2(max(footprint / texel, 1.0)), 0.0, 4.0);
    let colour = textureSampleLevel(projector_maps, probe_sampler, st * 0.5 + 0.5, i, level);
    return decode(colour.rgb) * inside;
}

// Falling code on skin that still waits for its picture: columns of glyphs
// run down it, each with a bright head, and now and then a strip slips
// sideways or a block turns to static, as if the body were dropping out of
// the simulation. The same picture the OpenGL view paints as tiles
// (llaeloglitchskin.h), in the colour chosen in Preferences.
fn code_scatter(a: f32, b: f32) -> f32 { return fract(sin(a * 127.1 + b * 311.7) * 43758.5453); }

// One run of code down a column. x: how lit this cell is, y: 1 on its head.
fn code_trail(column: f32, row: f32, p: f32, salt: f32) -> vec2<f32> {
    let wraps = select(1.0, 2.0, code_scatter(column, salt) > 0.7);
    let top = 32.0 * (1.0 - fract(code_scatter(column, salt + 3.0) + wraps * p));
    let behind = (row - top) - 32.0 * floor((row - top) / 32.0);
    let reach = 6.0 + 14.0 * code_scatter(column, salt + 7.0);
    return vec2<f32>(pow(max(1.0 - behind / reach, 0.0), 1.6), select(0.0, 1.0, behind < 1.0));
}

// x: the light of the glyph, or of its haze, here; y: 1 on the glyph at the head of a run.
fn code_light(uv: vec2<f32>, p: f32, frame: f32, fine: f32) -> vec2<f32> {
    let grid = uv * 32.0;
    let cell = floor(grid) - 32.0 * floor(floor(grid) / 32.0);
    let inside = fract(grid) * 16.0;
    var trail = code_trail(cell.x, cell.y, p, 1.0);
    if code_scatter(cell.x, 41.0) > 0.45 {
        let second = code_trail(cell.x, cell.y, p, 23.0);
        trail = vec2<f32>(max(trail.x, second.x * 0.85), max(trail.y, second.y));
    }
    // Most glyphs keep still; some change a few times a loop, heads every step.
    var tick = 0.0;
    if code_scatter(cell.x, cell.y + 100.0) > 0.72 {
        tick = floor(fract(p + code_scatter(cell.x + 50.0, cell.y)) * 6.0);
    }
    if trail.y > 0.5 { tick = frame + 1.0; }
    let pick = u32(clamp(code_scatter(cell.x + 13.0 * tick, cell.y + 7.0 * tick + 200.0) * 40.0, 0.0, 39.0));
    let col = floor((inside.x - 3.0) * 0.5);
    let row = 6.0 - floor((inside.y - 1.0) * 0.5);
    var ink = 0.0;
    if col >= 0.0 && col <= 4.0 && row >= 0.0 && row <= 6.0 {
        // Five dots wide and seven tall: rows 0 to 3 in one number, 4 to 6 in the next.
        var glyphs = array<u32, 80>(
            708142u, 14905u, 135556u, 14468u, 67118u, 32004u, 69727u, 14881u,
            600258u, 2143u, 64031u, 14881u, 999686u, 14897u, 133183u, 8456u,
            476718u, 14897u, 509486u, 12353u, 201791u, 16644u, 397377u, 4244u,
            51172u, 8322u, 136160u, 996u, 199650u, 6730u, 305128u, 18985u,
            1020900u, 4228u, 50479u, 8322u, 84456u, 8322u, 33855u, 31777u,
            338922u, 8322u, 50480u, 24706u, 133183u, 17962u, 337896u, 7432u,
            42545u, 8322u, 120111u, 8322u, 1020806u, 8324u, 54965u, 8322u,
            162830u, 8324u, 401672u, 8458u, 162948u, 16644u, 448u, 992u,
            556560u, 15888u, 33855u, 8322u, 136164u, 4789u, 328767u, 68u,
            14350u, 46u, 270468u, 32306u, 162958u, 3204u, 337896u, 8456u
        );
        let glyph_row = u32(row);
        let word = glyphs[pick * 2u + glyph_row / 4u];
        ink = f32((word >> ((glyph_row % 4u) * 5u + 4u - u32(col))) & 1u);
    }
    // Far off the dots are finer than a pixel: they settle to their average.
    ink = mix(0.3, ink, fine);
    let lit = ink * max(trail.x, 0.07) + 0.12 * trail.x * trail.x;
    // The head of a run: a white glyph in a soft glow of the colour.
    let middle = inside - vec2<f32>(8.0);
    let halo = 0.34 * max(1.0 - dot(middle, middle) / 64.0, 0.0);
    return vec2<f32>(mix(lit, mix(halo, 1.0, ink), trail.y), trail.y * ink);
}

// xyz: its own light; w: how lit this spot is, for the colour under the light.
fn bake_spell(uv: vec2<f32>, dx: vec2<f32>, dy: vec2<f32>) -> vec4<f32> {
    let fine = 1.0 - smoothstep(0.002, 0.006, max(length(dx), length(dy)));
    var p = 0.0;
    var frame = 0.0;
    if camera.grade.w > 1.5 {
        p = fract(camera.post.w / 2.0);
        frame = floor(p * 24.0);
    }
    // What goes wrong changes twelve times a loop; the first beat is clean.
    let beat = floor(frame / 2.0);
    // The colour comes as one number, 0xRRGGBB. None: the green of old screens.
    var hue = vec3<f32>(0.0, 1.0, 0.255);
    let chosen = camera.curve.z;
    if chosen >= 1.0 {
        let red = floor(chosen / 65536.0);
        let green = floor((chosen - red * 65536.0) / 256.0);
        hue = vec3<f32>(red, green, chosen - red * 65536.0 - green * 256.0) / 255.0;
    }
    let height = fract(uv.y);
    var spot = uv;
    var torn = false;
    var slab = 0.0;
    if beat > 0.5 {
        // A strip or two slips sideways.
        for (var k = 0u; k < 2u; k++) {
            let s = f32(k);
            let low = code_scatter(beat, 20.0 + s);
            let tall = 0.015 + 0.09 * code_scatter(beat, 30.0 + s);
            if code_scatter(beat, 10.0 + s) > 0.4 && height >= low && height < low + tall {
                spot.x = uv.x + (code_scatter(beat, 40.0 + s) - 0.5) * 0.3;
                torn = true;
            }
        }
        // A block or two turns to static (1) or to its own negative (2).
        let here = fract(uv) * 32.0;
        for (var k = 0u; k < 3u; k++) {
            let s = f32(k);
            let corner = vec2<f32>(floor(code_scatter(beat, 60.0 + s) * 28.0), floor(code_scatter(beat, 70.0 + s) * 30.0));
            let extent = vec2<f32>(2.0 + floor(code_scatter(beat, 80.0 + s) * 7.0), 1.0 + floor(code_scatter(beat, 90.0 + s) * 2.0));
            let inset = here - corner;
            if code_scatter(beat, 50.0 + s) > 0.45 && inset.x >= 0.0 && inset.y >= 0.0 && inset.x < extent.x && inset.y < extent.y {
                slab = select(1.0, 2.0, code_scatter(beat, 95.0 + s) > 0.5);
            }
        }
    }
    let found = code_light(spot, p, frame, fine);
    var lum = found.x;
    var head = found.y;
    if slab > 1.5 {
        lum = 1.0 - 0.85 * lum;
        head = 0.0;
    } else if slab > 0.5 {
        let grain = floor(fract(uv) * 256.0);
        lum = mix(0.62, 0.25 + 0.75 * code_scatter(grain.x + beat * 17.0, grain.y), fine);
        head = 0.0;
    }
    // Heads are nearly white; the rest keeps the colour, whiter as it brightens.
    var light = mix(hue, vec3<f32>(1.0), mix(0.18 * lum * lum, 0.8, head)) * lum;
    if torn {
        // A strip that slipped: brighter, with red and blue ghosts to its sides.
        let left = code_light(spot - vec2<f32>(0.008, 0.0), p, frame, fine).x;
        let right = code_light(spot + vec2<f32>(0.008, 0.0), p, frame, fine).x;
        light = light * 1.3 + vec3<f32>(left, 0.0, right) * 0.4;
    }
    // A slow bar of brighter picture, as on an old screen, and scan lines
    // until they are finer than a pixel.
    let bar = 1.0 - smoothstep(0.0, 0.03, abs(fract(uv.y + p + 0.5) - 0.5));
    light += hue * (0.1 * bar);
    let scan_row = floor(height * 512.0);
    light *= 1.0 - 0.2 * fine * step(2.5, scan_row - 4.0 * floor(scan_row / 4.0));
    // Now and then the whole picture loses a little power for a moment.
    light *= select(1.0, 0.8, beat > 0.5 && code_scatter(beat, 99.0) > 0.8);
    return vec4<f32>(decode(min(light, vec3<f32>(1.5))) * 0.8, clamp(lum, 0.0, 1.0));
}

@fragment fn fragment_main(input: VertexOutput, @builtin(front_facing) front: bool) -> Shaded {
    use_slot(input.slot);
    // Slopes and samples first, while every pixel of the quad is still running.
    let dp_x = dpdx(input.world); let dp_y = dpdy(input.world);
    let duv_x = dpdx(input.uv); let duv_y = dpdy(input.uv);
    // How fast the surface turns from pixel to pixel: tiny facets (jewellery,
    // fine mesh) turn faster than a pixel can show, so their shine widens.
    let dn_x = dpdx(input.normal); let dn_y = dpdy(input.normal);
    // While smoothing, colour textures read a little sharper; earlier frames
    // even out the shimmer. Bump and shine maps never do: sharper bumps only
    // sparkle.
    let texel = base_map(animated_uv(input.uv), camera.cascade.z);
    let bump_turn = mat2x2<f32>(material.normal_uv.xy, material.normal_uv.zw);
    let bump_uv = bump_turn * input.uv + material.uv_offset.xy;
    let shine_uv = mat2x2<f32>(material.specular_uv.xy, material.specular_uv.zw) * input.uv + material.uv_offset.zw;
    let bump = bump_map(bump_uv);
    let shine = shine_map(shine_uv);
    let glow_uv = mat2x2<f32>(material.emissive_uv.xy, material.emissive_uv.zw) * input.uv + material.emissive_offset.xy;
    let glow = glow_map(glow_uv, camera.cascade.z);
    let flags = material.flags.x;
    let water = (flags & 8u) != 0u;
    let pbr = (flags & 16u) != 0u;

    // Terrain: four ground textures (base, normal, specular and emissive
    // slots) blended by the weights in the vertex colour.
    let terrain = (flags & 128u) != 0u;
    var alpha = select(texel.a, 1.0, (flags & 32u) != 0u) * select(input.color.a, 1.0, terrain);
    let cutoff = select(0.5, material.surface.w, material.surface.w > 0.0);
    if alpha < 0.001 || ((flags & 4u) != 0u && alpha < cutoff) { discard; }
    var base = decode(input.color.rgb) * decode(texel.rgb);
    // Replace only the unavailable colour. Keep normal lighting, shading,
    // fog, motion vectors and the original cutout for the face or garment.
    var spell = vec4<f32>(0.0);
    if (flags & 256u) != 0u && camera.grade.w > 0.5 && camera.probe.w < 0.5 {
        spell = bake_spell(input.uv, duv_x, duv_y);
        base = vec3<f32>(0.004) + spell.rgb * 0.25;
    }
    if terrain {
        let w = input.color / max(dot(input.color, vec4<f32>(1.0)), 0.0001);
        base = w.x * decode(texel.rgb) + w.y * decode(bump.rgb) + w.z * decode(shine.rgb) + w.w * decode(glow.rgb);
    }
    // Fullbright shows its colours exactly, with no light or exposure; only
    // distance fog still reaches it.
    if (flags & 1u) != 0u && !water {
        var bright = shaded(fogged(base + spell.rgb, input.world), alpha);
        bright.motion = carried(input.before, input.still);
        return bright;
    }

    let length_squared = dot(input.normal, input.normal);
    var n = input.normal * inverseSqrt(max(length_squared, 0.000001));
    // Specular anti-aliasing: the spread of directions inside this pixel,
    // added to the surface's own roughness (as squared GGX roughness).
    var widen = min(0.3 * (dot(dn_x, dn_x) + dot(dn_y, dn_y)) / max(length_squared, 0.000001), 0.2);
    n = select(-n, n, front);
    let lit = sunlit(input.world, n);
    if material.flags.y != 0u && !terrain {
        // Tangent frame from the surface's own slopes: no tangents needed.
        let across = cross(dp_y, n); let along = cross(n, dp_x);
        // Slopes of the normal map's own UV, which may be tiled or turned.
        let bx = bump_turn * duv_x; let by = bump_turn * duv_y;
        let t = across * bx.x + along * by.x;
        let b = across * bx.y + along * by.y;
        // Each direction at unit length, so a stretched or tiled map keeps
        // the full depth of its bumps.
        let t_unit = t * inverseSqrt(max(dot(t, t), 1e-12));
        let b_unit = b * inverseSqrt(max(dot(b, b), 1e-12));
        let m = bump.xyz * 2.0 - 1.0;
        // A bump map read from a smaller level averages bumps that point
        // different ways, so its normal comes out short: the shorter, the
        // wider the shine (Toksvig).
        let reach = clamp(length(m), 0.05, 1.0);
        widen = min(widen + 2.0 * (1.0 - reach) / reach, 0.5);
        let mapped = t_unit * m.x + b_unit * m.y + n * m.z;
        if dot(mapped, mapped) > 1e-8 { n = normalize(mapped); }
    }
    if water {
        n = water_normal(input.uv, max(length(duv_x), length(duv_y)));
        if !front { n = -n; }
    }

    let l = normalize(camera.light.xyz);
    let v = normalize(camera.eye.xyz - input.world);
    let h = normalize(l + v);
    let ndl = max(dot(n, l), 0.0);
    let ndv = max(dot(n, v), 0.001);
    let ndh = max(dot(n, h), 0.0);
    // Light from all around: sky from above, a darker bounce from below.
    let ambient = mix(camera.ambient.rgb * 0.55, camera.ambient.rgb * 1.1 + camera.sky.rgb * 0.12, n.z * 0.5 + 0.5);
    let sun = camera.sun.rgb * lit;
    let seen = mix(camera.horizon.rgb, camera.sky.rgb, clamp(reflect(-v, n).z, 0.0, 1.0));
    // Nearby local lights (lamps, fixtures): soft diffuse light with falloff.
    var local = vec3<f32>(0.0);
    for (var i = 0u; i < u32(camera.grade.z); i++) {
        let place = camera.lights[i * 2u];
        let tone = camera.lights[i * 2u + 1u];
        let towards = place.xyz - input.world;
        let gap = length(towards);
        if gap < place.w && gap > 0.0001 {
            var fade = pow(clamp(1.0 - gap / place.w, 0.0, 1.0), 1.0 + tone.w);
            // A projector lights only its cone, with a soft edge; one with a
            // picture throws that picture instead, and its ambiance lights
            // even surfaces turned away from it.
            let spot = camera.spots[i];
            var colour = tone.rgb;
            var facing = max(dot(n, towards / gap), 0.0);
            if spot.w > 0.0 {
                if camera.projectors[i].w > 0.0 {
                    colour *= projected(i, -towards, spot, max(length(dp_x), length(dp_y)));
                    facing = max(facing, camera.ambiance[i / 4u][i % 4u] * 0.5);
                } else {
                    let along = dot(-towards / gap, spot.xyz);
                    fade *= smoothstep(spot.w, mix(spot.w, 1.0, 0.25), along);
                }
            }
            local += colour * fade * facing;
        }
    }

    var result: vec3<f32>;
    if pbr {
        // glTF metallic-roughness: occlusion R, roughness G, metal B.
        let occlusion = shine.r;
        let rough = sqrt(sqrt(clamp(pow(clamp(material.surface.y * shine.g, 0.045, 1.0), 4.0) + widen, 0.0, 1.0)));
        let metal = clamp(material.surface.x * shine.b, 0.0, 1.0);
        let f0 = mix(vec3<f32>(0.04), base, metal);
        let a2 = pow(rough, 4.0);
        let spread = ndh * ndh * (a2 - 1.0) + 1.0;
        let d = a2 / (PI * spread * spread);
        let k = (rough + 1.0) * (rough + 1.0) / 8.0;
        let g = ndv / (ndv * (1.0 - k) + k) * ndl / (ndl * (1.0 - k) + k);
        let f = f0 + (1.0 - f0) * pow(1.0 - max(dot(v, h), 0.0), 5.0);
        let specular = d * g * f / max(4.0 * ndv * ndl, 0.001);
        let diffuse = (1.0 - f) * (1.0 - metal) * base;
        let fresnel = f0 + (max(vec3<f32>(1.0 - rough), f0) - f0) * pow(1.0 - ndv, 5.0);
        let reflection = mirrored(input.world, reflect(-v, n), rough, mix(seen, ambient, rough)) * fresnel * occlusion;
        result = diffuse * (ambient * occlusion + sun * ndl + local) + specular * sun * ndl + reflection;
        result += material.emissive.rgb * decode(glow.rgb);
    } else {
        // Legacy Second Life material: colour shine with a glossiness map.
        let tint = decode(material.specular.rgb) * decode(shine.rgb);
        // The same widening for the classic shine: its power as GGX roughness.
        let sharpest = exp2(material.specular.w * shine.a * 10.0) + 1.0;
        let power = max(2.0 / (2.0 / (sharpest + 2.0) + widen) - 2.0, 1.0);
        let gloss = log2(max(power - 1.0, 1.0)) / 10.0;
        let highlight = tint * sun * pow(ndh, power) * (power + 8.0) / (8.0 * PI) * ndl;
        let reflection = tint * mirrored(input.world, reflect(-v, n), 1.0 - gloss, seen) * material.surface.z;
        result = base * (ambient + sun * ndl + local) + highlight + reflection;
        result += material.emissive.rgb * decode(glow.rgb);
    }
    // The code on waiting skin shines by itself, in the dark too.
    result += spell.rgb;
    if water {
        let fresnel = 0.04 + 0.96 * pow(1.0 - abs(dot(v, n)), 5.0);
        let glint = pow(max(dot(reflect(-l, n), v), 0.0), 96.0);
        result = mix(camera.water.rgb * (ambient + sun * ndl), mirrored(input.world, reflect(-v, n), 0.05, seen), fresnel) + sun * glint * 0.4;
        alpha = clamp(camera.water.a + fresnel * 0.2, 0.0, 1.0);
    }
    var shown = finish(fogged(result, input.world), camera.grade.x);
    // Emissive mask: where the texture's alpha says so, the surface shows its
    // own colours at full brightness, as fullbright does.
    if (flags & 64u) != 0u { shown = mix(shown, fogged(base, input.world), texel.a); }
    var output = shaded(shown, alpha);
    output.motion = carried(input.before, input.still);
    return output;
}

// See-through surfaces once more, after they are blended in. Second Life
// often makes a whole hoodie, hair or jewellery see-through even where it
// looks solid; without depth of its own, smoothing would follow whatever is
// behind it (far snow, sky) and leave a copy of it behind whenever the
// camera moves. Where at least COVER solid, it writes its depth and motion
// here; glass and light tints stay out. Avatar layers (what bends with a
// skeleton) do this first, before their colour, as Second Life draws them:
// the front of a hoodie then hides its own back and the body under it.
const COVER: f32 = 0.5;
@fragment fn fragment_cover(input: VertexOutput) -> @location(2) vec4<f32> {
    use_slot(input.slot);
    let texel = base_map(animated_uv(input.uv), camera.cascade.z);
    let flags = material.flags.x;
    let alpha = select(texel.a, 1.0, (flags & 32u) != 0u) * input.color.a;
    // Water keeps the ground below it.
    if (flags & 8u) != 0u || alpha < COVER { discard; }
    return carried(input.before, input.still);
}

// Particles: squares facing the camera (built each frame, see
// `prepare_particles`), drawn after every see-through surface. They change
// too fast for earlier frames to help, so each marks its pixels as fresh in
// the motion layer's spare channel and the steady picture shows them as
// drawn, with no trail.
struct ParticleOutput {
    @builtin(position) position: vec4<f32>,
    @location(0) color: vec4<f32>,
    @location(1) uv: vec2<f32>,
    @location(2) world: vec3<f32>,
    @location(3) glow: f32,
    @location(4) emissive: f32,
}
@vertex fn particle_vertex(
    @location(0) position: vec3<f32>,
    @location(1) glow: f32,
    @location(2) color: vec4<f32>,
    @location(3) uv: vec2<f32>,
    @location(4) emissive: f32,
    @location(5) adding: f32,
) -> ParticleOutput {
    var output: ParticleOutput;
    output.position = camera.view_projection * vec4<f32>(position, 1.0);
    output.color = color;
    output.uv = uv;
    output.world = position;
    output.glow = glow;
    output.emissive = emissive;
    return output;
}
@fragment fn particle_fragment(input: ParticleOutput) -> Shaded {
    let texel = particle_map(input.uv);
    let alpha = input.color.a * texel.a;
    if alpha < 0.002 { discard; }
    var colour = decode(input.color.rgb) * decode(texel.rgb);
    var shown: vec3<f32>;
    if input.emissive > 0.5 {
        // Emissive particles show their own colours, as fullbright does.
        shown = fogged(colour, input.world);
    } else {
        colour *= camera.ambient.rgb * 0.85 + camera.sun.rgb * 0.5;
        shown = finish(fogged(colour, input.world), camera.grade.x);
    }
    var output: Shaded;
    output.color = vec4<f32>(shown, alpha);
    output.glow = vec4<f32>(shown * input.glow + bloom(shown), alpha);
    output.motion = vec4<f32>(0.0, 0.0, 0.0, clamp(alpha * 1.2, 0.0, 1.0));
    return output;
}

// Copies a texture into a projector's picture layer, or a layer's sharper
// copy into its next smaller one.
@fragment fn copy_picture(input: SkyOutput) -> @location(0) vec4<f32> {
    return textureSample(post_source, post_sampler, screen_uv(input));
}

struct SkyOutput { @builtin(position) position:vec4<f32>, @location(0) clip:vec2<f32> }
@vertex fn sky_vertex(@builtin(vertex_index) index:u32) -> SkyOutput {
    let point=vec2<f32>(f32((index<<1u)&2u),f32(index&2u))*2.0-1.0;
    var output:SkyOutput; output.position=vec4<f32>(point,1.0,1.0); output.clip=point; return output;
}
fn cloud_noise(point:vec2<f32>) -> f32 {
    let cell=floor(point); let t=fract(point); let blend=t*t*(3.0-2.0*t);
    let a=fract(sin(dot(cell,vec2<f32>(127.1,311.7)))*43758.5453);
    let b=fract(sin(dot(cell+vec2<f32>(1.0,0.0),vec2<f32>(127.1,311.7)))*43758.5453);
    let c=fract(sin(dot(cell+vec2<f32>(0.0,1.0),vec2<f32>(127.1,311.7)))*43758.5453);
    let d=fract(sin(dot(cell+vec2<f32>(1.0,1.0),vec2<f32>(127.1,311.7)))*43758.5453);
    return mix(mix(a,b,blend.x),mix(c,d,blend.x),blend.y);
}
@fragment fn sky_fragment(input:SkyOutput) -> Shaded {
    let far=camera.inverse_view_projection*vec4<f32>(input.clip,1.0,1.0);
    let ray=normalize(far.xyz/far.w-camera.eye.xyz);
    var result=mix(camera.horizon.rgb,camera.sky.rgb,pow(clamp(ray.z,0.0,1.0),0.45));
    let sun=pow(max(dot(ray,normalize(camera.light.xyz)),0.0),1200.0);
    result+=camera.sun.rgb*sun;
    if ray.z>0.02 && camera.options.z>0.0 {
        let uv=ray.xy/max(ray.z,0.05)*2.0+camera.options.y*vec2<f32>(0.013,0.007);
        let noise=cloud_noise(uv)*0.65+cloud_noise(uv*2.1)*0.35;
        let cloud=smoothstep(1.0-camera.options.z,1.2-camera.options.z,noise)*smoothstep(0.02,0.2,ray.z);
        result=mix(result,camera.ambient.rgb+camera.sun.rgb*0.8,cloud*0.8);
    }
    var output: Shaded;
    output.color = vec4<f32>(finish(result, camera.grade.y), 1.0);
    output.glow = vec4<f32>(bloom(output.color.rgb), 1.0);
    output.motion = vec4<f32>(0.0);
    return output;
}

// Screen passes. Group 3 holds the scene depth (corner shading) or the glow
// layer being spread (glow).
@group(3) @binding(0) var scene_depth: texture_depth_2d;
@group(3) @binding(1) var post_source: texture_2d<f32>;
@group(3) @binding(2) var post_sampler: sampler;

fn depth_at(p: vec2<i32>) -> f32 {
    let size = vec2<i32>(textureDimensions(scene_depth));
    return textureLoad(scene_depth, clamp(p, vec2<i32>(0), size - vec2<i32>(1)), 0);
}
fn point_at(p: vec2<i32>, depth: f32) -> vec3<f32> {
    let size = vec2<f32>(textureDimensions(scene_depth));
    let uv = (vec2<f32>(p) + 0.5) / size;
    let placed = camera.inverse_view_projection * vec4<f32>(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0, depth, 1.0);
    return placed.xyz / placed.w;
}

// Corner shading: points with nearby surfaces around them get less light
// from the sky, so corners, gaps and contact points darken softly.
@fragment fn shade_corners(input: SkyOutput) -> @location(0) vec4<f32> {
    let p = vec2<i32>(input.position.xy);
    let depth = depth_at(p);
    if depth >= 1.0 || (camera.post.x <= 0.0 && camera.effects.w <= 0.0) { return vec4<f32>(1.0); }
    let here = point_at(p, depth);
    // Neighbours on the same surface give its facing; pick the closer side.
    let right_depth = depth_at(p + vec2<i32>(1, 0)); let left_depth = depth_at(p - vec2<i32>(1, 0));
    let down_depth = depth_at(p + vec2<i32>(0, 1)); let up_depth = depth_at(p - vec2<i32>(0, 1));
    var across = point_at(p + vec2<i32>(1, 0), right_depth) - here;
    if abs(left_depth - depth) < abs(right_depth - depth) { across = here - point_at(p - vec2<i32>(1, 0), left_depth); }
    var down = point_at(p + vec2<i32>(0, 1), down_depth) - here;
    if abs(up_depth - depth) < abs(down_depth - depth) { down = here - point_at(p - vec2<i32>(0, 1), up_depth); }
    var n = cross(across, down);
    if dot(n, n) < 1e-20 { return vec4<f32>(1.0); }
    n = normalize(n);
    if dot(n, camera.eye.xyz - here) < 0.0 { n = -n; }
    var around = array<vec3<f32>, 12>(
        vec3<f32>(0.53, 0.31, 0.79), vec3<f32>(-0.42, 0.67, 0.61), vec3<f32>(-0.71, -0.28, 0.64),
        vec3<f32>(0.24, -0.73, 0.64), vec3<f32>(0.88, -0.17, 0.44), vec3<f32>(0.05, 0.92, 0.39),
        vec3<f32>(-0.91, 0.21, 0.36), vec3<f32>(-0.33, -0.87, 0.37), vec3<f32>(0.66, 0.66, 0.36),
        vec3<f32>(0.19, 0.12, 0.97), vec3<f32>(-0.15, -0.21, 0.97), vec3<f32>(0.72, -0.61, 0.33));
    let reach = camera.post.y;
    let noise = fract(52.9829189 * fract(dot(input.position.xy, vec2<f32>(0.06711056, 0.00583715))));
    let size = vec2<f32>(textureDimensions(scene_depth));
    let eye = camera.eye.xyz;
    var hidden = 0.0;
    for (var i = 0u; i < 12u; i++) {
        var d = around[i];
        if dot(d, n) < 0.0 { d = -d; }
        let scale = mix(0.2, 1.0, fract(f32(i) * 0.618034 + noise));
        let probe = here + normalize(d + n * 0.2) * reach * scale;
        let clip = camera.view_projection * vec4<f32>(probe, 1.0);
        if clip.w <= 0.0 { continue; }
        let ndc = clip.xy / clip.w;
        let q = vec2<i32>(vec2<f32>(ndc.x * 0.5 + 0.5, 0.5 - ndc.y * 0.5) * size);
        let seen = depth_at(q);
        if seen >= 1.0 { continue; }
        let blocker = point_at(q, seen);
        if distance(eye, blocker) < distance(eye, probe) - reach * 0.04 {
            let gap = distance(blocker, here);
            hidden += clamp(2.0 - gap / reach, 0.0, 1.0);
        }
    }
    var light = 1.0 - camera.post.x * hidden / 12.0;
    // Contact shadows: a short walk toward the sun through the depth of the
    // picture finds the small shadows the shadow map is too coarse for, so
    // feet, legs and small objects sit firmly on what they touch.
    let sun = normalize(camera.light.xyz);
    if camera.effects.w > 0.0 && camera.shadow_info.x > 0.5 && dot(n, sun) > 0.05 {
        let length = reach * 0.8;
        var blocked = 0.0;
        for (var i = 1u; i <= 10u; i++) {
            let t = (f32(i) - noise) / 10.0;
            let probe = here + sun * length * t + n * length * 0.02;
            let clip = camera.view_projection * vec4<f32>(probe, 1.0);
            if clip.w <= 0.0 { break; }
            let ndc = clip.xy / clip.w;
            let uv = vec2<f32>(ndc.x * 0.5 + 0.5, 0.5 - ndc.y * 0.5);
            if any(uv < vec2<f32>(0.0)) || any(uv > vec2<f32>(1.0)) { break; }
            let seen = depth_at(vec2<i32>(uv * size));
            if seen >= 1.0 { continue; }
            let gap = distance(eye, probe) - distance(eye, point_at(vec2<i32>(uv * size), seen));
            if gap > length * 0.02 && gap < length * 0.6 {
                blocked = 1.0 - t * 0.5;
                break;
            }
        }
        light *= 1.0 - camera.effects.w * 0.6 * blocked;
    }
    return vec4<f32>(light, light, light, 1.0);
}

// Glow: spread the glow layer across, then down, then add it on top.
fn spread(uv: vec2<f32>, axis: vec2<f32>) -> vec3<f32> {
    let step = axis * 2.0 / vec2<f32>(textureDimensions(post_source));
    var weights = array<f32, 5>(0.227, 0.194, 0.121, 0.054, 0.016);
    var total = textureSample(post_source, post_sampler, uv).rgb * weights[0];
    for (var i = 1; i < 5; i++) {
        let offset = step * f32(i);
        total += (textureSample(post_source, post_sampler, uv + offset).rgb
            + textureSample(post_source, post_sampler, uv - offset).rgb) * weights[i];
    }
    return total;
}
fn screen_uv(input: SkyOutput) -> vec2<f32> { return vec2<f32>(input.clip.x * 0.5 + 0.5, 0.5 - input.clip.y * 0.5); }
@fragment fn glow_across(input: SkyOutput) -> @location(0) vec4<f32> { return vec4<f32>(spread(screen_uv(input), vec2<f32>(1.0, 0.0)), 1.0); }
@fragment fn glow_down(input: SkyOutput) -> @location(0) vec4<f32> { return vec4<f32>(spread(screen_uv(input), vec2<f32>(0.0, 1.0)), 1.0); }
// Each smaller level of the reflection view averages four texels of the last.
@fragment fn probe_shrink(input: SkyOutput) -> @location(0) vec4<f32> {
    return vec4<f32>(textureSampleLevel(post_source, post_sampler, screen_uv(input), 0.0).rgb, 1.0);
}
@fragment fn glow_add(input: SkyOutput) -> @location(0) vec4<f32> {
    return vec4<f32>(textureSample(post_source, post_sampler, screen_uv(input)).rgb * camera.post.z, 1.0);
}

// The finished picture. Group 3 here also holds last frame's picture.
@group(3) @binding(3) var history_map: texture_2d<f32>;
// How far moving things carried each drawn pixel (see `carried`).
@group(3) @binding(4) var motion_map: texture_2d<f32>;
// Last frame's depth, at the drawn size.
@group(3) @binding(5) var depth_before: texture_depth_2d;

// How surely the earlier picture at `then` shows some other surface than
// this pixel's: 0 the same, 1 another. Turning the camera uncovers what stood
// behind an avatar, a post or a wall; the earlier picture there still shows
// the thing in front, which would leave a see-through copy of it trailing
// behind (ghosting) until it fades. The other way round, where it shows
// something farther (the room behind an avatar, when the avatar's motion was
// off), blending would show the room through the avatar. `distance` is how
// far in front of the camera this surface was last frame.
fn uncovered(then: vec2<f32>, distance: f32) -> f32 {
    if camera.before.x < 0.5 { return 0.0; }
    let size = vec2<i32>(textureDimensions(depth_before));
    let centre = vec2<i32>(floor(then * vec2<f32>(size)));
    // The farthest and nearest of the nine around it: last frame was shifted
    // by up to half a pixel, and an edge or a slope must never count.
    var farthest = 0.0;
    var nearest = 1.0;
    for (var y = -1; y <= 1; y++) {
        for (var x = -1; x <= 1; x++) {
            let p = clamp(centre + vec2<i32>(x, y), vec2<i32>(0), size - vec2<i32>(1));
            let d = textureLoad(depth_before, p, 0);
            farthest = max(farthest, d);
            nearest = min(nearest, d);
        }
    }
    let near = camera.before.y;
    let far = camera.before.z;
    // Nearer by 2% of the distance or less is the same surface (an avatar
    // breathing, depth rounding); by 5% or more, something else. Open sky
    // then: nothing stood in front.
    var other = 0.0;
    if farthest < 1.0 {
        let seen = near * far / max(far - farthest * (far - near), 1e-6);
        other = smoothstep(0.02, 0.05, (distance - seen) / max(distance, 1e-6));
    }
    // Farther: even the nearest of the nine at least 10% behind (wider than
    // a slope across one pixel, or an avatar's layers), surely by 25%. Only
    // open sky all around is surely behind.
    let behind = select(
        near * far / max(far - nearest * (far - near), 1e-6),
        far * 4.0,
        nearest >= 1.0,
    );
    other = max(other, smoothstep(0.1, 0.25, (behind - distance) / max(distance, 1e-6)));
    return other;
}

// The earlier picture read with a sharp cubic filter (Catmull-Rom, folded into
// five bilinear reads), so following the camera doesn't soften it a little
// more every frame the way a plain bilinear read does.
fn sharp_history(at: vec2<f32>) -> vec3<f32> {
    let size = vec2<f32>(textureDimensions(history_map));
    let p = at * size - 0.5;
    let f = p - floor(p);
    let middle = floor(p) + 0.5;
    let w0 = f * (-0.5 + f * (1.0 - 0.5 * f));
    let w1 = 1.0 + f * f * (-2.5 + 1.5 * f);
    let w2 = f * (0.5 + f * (2.0 - 1.5 * f));
    let w3 = f * f * (-0.5 + 0.5 * f);
    let inner = w1 + w2;
    let first = (middle - 1.0) / size;
    let last = (middle + 2.0) / size;
    let centre = (middle + w2 / inner) / size;
    var sum = textureSampleLevel(history_map, post_sampler, vec2<f32>(centre.x, first.y), 0.0).rgb * (inner.x * w0.y);
    sum += textureSampleLevel(history_map, post_sampler, vec2<f32>(first.x, centre.y), 0.0).rgb * (w0.x * inner.y);
    sum += textureSampleLevel(history_map, post_sampler, centre, 0.0).rgb * (inner.x * inner.y);
    sum += textureSampleLevel(history_map, post_sampler, vec2<f32>(last.x, centre.y), 0.0).rgb * (w3.x * inner.y);
    sum += textureSampleLevel(history_map, post_sampler, vec2<f32>(centre.x, last.y), 0.0).rgb * (inner.x * w3.y);
    let weight = inner.x * w0.y + w0.x * inner.y + inner.x * inner.y + w3.x * inner.y + inner.x * w3.y;
    return max(sum / weight, vec3<f32>(0.0));
}

fn luma(c: vec3<f32>) -> f32 { return dot(c, vec3<f32>(0.2126, 0.7152, 0.0722)); }

// How much fine detail one read of the earlier picture keeps, `f` of the way
// between pixels: the cubic read above, measured on detail three pixels to
// every two cycles (the finest a picture shows well). 1 on a pixel, about
// half midway between two. A view drifting slowly reads between pixels
// every frame, so the picture slowly goes soft; this is how it is noticed.
const FINE_DETAIL: f32 = 2.356;
fn cubic_keeps(f: f32) -> f32 {
    let w0 = f * (-0.5 + f * (1.0 - 0.5 * f));
    let w1 = 1.0 + f * f * (-2.5 + 1.5 * f);
    let w2 = f * (0.5 + f * (2.0 - 1.5 * f));
    let w3 = f * f * (-0.5 + 0.5 * f);
    let at = vec4<f32>(-1.0 - f, -f, 1.0 - f, 2.0 - f) * FINE_DETAIL;
    let weights = vec4<f32>(w0, w1, w2, w3);
    return min(length(vec2<f32>(dot(weights, cos(at)), dot(weights, sin(at)))), 1.0);
}

// Edge smoothing works in a colour space that separates brightness from hue,
// so an earlier colour pulled back into range keeps its own tint.
fn to_ycocg(c: vec3<f32>) -> vec3<f32> {
    return vec3<f32>(dot(c, vec3<f32>(0.25, 0.5, 0.25)), dot(c, vec3<f32>(0.5, 0.0, -0.5)),
                     dot(c, vec3<f32>(-0.25, 0.5, -0.25)));
}
fn from_ycocg(c: vec3<f32>) -> vec3<f32> {
    return vec3<f32>(c.x + c.y - c.z, c.x + c.z, c.x - c.y - c.z);
}
// Pull an earlier colour into the box of colours this frame shows around the
// pixel, along the line to the box centre: it stays the same hue, and moving
// things never leave a trail.
fn clip_to_box(colour: vec3<f32>, low: vec3<f32>, high: vec3<f32>) -> vec3<f32> {
    let centre = 0.5 * (low + high);
    let extent = max(0.5 * (high - low), vec3<f32>(1e-6));
    let offset = colour - centre;
    let reach = abs(offset / extent);
    let most = max(reach.x, max(reach.y, reach.z));
    // Never past the box itself, even where it is flat.
    return clamp(select(colour, centre + offset / most, most > 1.0), low, high);
}

// The steady picture at full size. With smoothing on, each frame is drawn
// shifted by a fraction of a pixel; this frame's samples are placed where they
// really were (no blurry re-sampling) and added to the earlier picture, which
// follows the camera. Sharpening, focus, rays and the vignette are added after
// this in finish_frame, so they are applied once and never fed back.
@fragment fn resolve_frame(input: SkyOutput) -> @location(0) vec4<f32> {
    let uv = screen_uv(input);
    let inner = vec2<f32>(textureDimensions(post_source));
    let picture = vec2<f32>(textureDimensions(history_map));
    let limit = vec2<i32>(inner) - vec2<i32>(1);
    if camera.cascade.w < 0.5 {
        // Smoothing off: the exact pixel at the same size, else filtered.
        if all(abs(inner - picture) < vec2<f32>(0.5)) {
            return vec4<f32>(textureLoad(post_source, clamp(vec2<i32>(input.position.xy), vec2<i32>(0), limit), 0).rgb, 1.0);
        }
        if inner.x > picture.x * 1.01 {
            let quarter = 0.25 / picture;
            let average = (textureSampleLevel(post_source, post_sampler, uv + vec2<f32>(-quarter.x, -quarter.y), 0.0).rgb
                + textureSampleLevel(post_source, post_sampler, uv + vec2<f32>(quarter.x, -quarter.y), 0.0).rgb
                + textureSampleLevel(post_source, post_sampler, uv + vec2<f32>(-quarter.x, quarter.y), 0.0).rgb
                + textureSampleLevel(post_source, post_sampler, uv + vec2<f32>(quarter.x, quarter.y), 0.0).rgb) * 0.25;
            return vec4<f32>(average, 1.0);
        }
        return vec4<f32>(textureSampleLevel(post_source, post_sampler, uv, 0.0).rgb, 1.0);
    }
    // Everything below is in the drawn frame's pixels. This frame was drawn
    // shifted by `shift`; the scene point under this output pixel is at
    // `spot`, and the drawn pixel nearest it starts the 3x3 neighbourhood.
    let shift = vec2<f32>(camera.jitter.x, -camera.jitter.y) * 0.5 * inner;
    let spot = uv * inner;
    let base = vec2<i32>(floor(spot + shift));
    // Reconstruction filter (a close fit of Blackman-Harris), one output
    // pixel wide: drawn larger, it averages the samples inside the pixel;
    // drawn smaller, each sample counts only near the pixel it landed in, so
    // the shifted frames build up detail at the picture's own size.
    let to_output = picture / inner;
    var sum = vec3<f32>(0.0);
    var total = 0.0;
    var first = vec3<f32>(0.0);
    var second = vec3<f32>(0.0);
    var low = vec3<f32>(1e9);
    var high = vec3<f32>(-1e9);
    var nearest = 0.0;
    var closest = 1.0;
    var closest_at = vec2<f32>(base) + 0.5;
    var own = 1.0;
    for (var y = -1; y <= 1; y++) {
        for (var x = -1; x <= 1; x++) {
            let p = clamp(base + vec2<i32>(x, y), vec2<i32>(0), limit);
            let colour = textureLoad(post_source, p, 0).rgb;
            let centre = vec2<f32>(p) + 0.5;
            let away = centre - shift - spot;
            let o = away * to_output;
            let w = exp(-2.29 * dot(o, o));
            // A lone bright glint counts a little less, so it never flares.
            let calm = w / (1.0 + luma(colour));
            sum += colour * calm;
            total += calm;
            let c = to_ycocg(colour);
            first += c;
            second += c * c;
            low = min(low, c);
            high = max(high, c);
            nearest = max(nearest, w);
            // The nearest surface around the pixel decides how it moved, so
            // edges of things in front carry their own motion.
            let depth = textureLoad(scene_depth, p, 0);
            if x == 0 && y == 0 { own = depth; }
            if depth < closest {
                closest = depth;
                closest_at = centre;
            }
        }
    }
    // Only the edge of something clearly in front lends its motion: on one
    // surface (a floor seen low down, whose distance changes fast from row
    // to row) the next row's distance would move the earlier picture a
    // little wrong every frame, and the floor would smear while the camera
    // moves and sharpen slowly after it stops.
    if closest < own {
        let own_at = vec2<f32>(clamp(base, vec2<i32>(0), limit)) + 0.5;
        let near = distance(scene_point(closest_at, closest, inner), camera.eye.xyz);
        let here = distance(scene_point(own_at, own, inner), camera.eye.xyz);
        if near > here * EDGE_NEARER {
            closest = own;
            closest_at = own_at;
        }
    }
    let current = sum / max(total, 1e-5);
    var result = current;
    // Alpha carries how much fine detail the steady picture holds (1 sharp).
    var kept = 1.0;
    if camera.jitter.z > 0.5 {
        let ndc = vec2<f32>(closest_at.x / inner.x * 2.0 - 1.0, 1.0 - closest_at.y / inner.y * 2.0);
        let placed = camera.inverse_view_projection * vec4<f32>(ndc, closest, 1.0);
        let before = camera.previous * vec4<f32>(placed.xyz / placed.w, 1.0);
        let was = vec2<f32>(before.x / before.w * 0.5 + 0.5, 0.5 - before.y / before.w * 0.5);
        // Avatars, vehicles and turning objects add how far they moved, so
        // they stay as sharp as the scenery and leave no trail.
        let carried_here = textureLoad(motion_map, clamp(vec2<i32>(closest_at), vec2<i32>(0), limit), 0);
        let moving = carried_here.xy;
        let then = uv + was - (closest_at - shift) / inner + moving;
        // How far away this surface was last frame: the camera's view of
        // where it is now, and how much nearer or farther its own motion
        // carried it (a walking avatar the camera follows).
        let distance_then = before.w * (1.0 + carried_here.z);
        if before.w > 0.0 && all(then >= vec2<f32>(0.0)) && all(then <= vec2<f32>(1.0)) {
            // The range this frame shows around the pixel: its average give
            // or take its spread, inside the actual darkest and brightest.
            let mean = first / 9.0;
            let deviation = sqrt(max(second / 9.0 - mean * mean, vec3<f32>(0.0)));
            let box_low = max(mean - deviation * 1.25, low);
            let box_high = min(mean + deviation * 1.25, high);
            let past = from_ycocg(clip_to_box(to_ycocg(sharp_history(then)), box_low, box_high));
            // Standing still settles to the smoothest picture. Fast turns let
            // this frame count a little more; the earlier picture still does
            // most of the work, so turning stays sharp and steady.
            let moved = length((then - uv) * picture);
            var share = max(camera.jitter.w, 0.08 + 0.12 * clamp(moved / 24.0, 0.0, 1.0));
            // Reading the earlier picture between its pixels softens it a
            // little; frame after frame of a slow drift that adds up, then it
            // sharpens again once the view stops. Where too little detail is
            // left, this frame counts more, so the picture stays about as
            // sharp moving as still (the finish makes up the rest).
            let between = fract(then * picture - 0.5);
            // Coming closer stretches the earlier picture over more pixels
            // (a floor while walking or zooming in): its finest detail is
            // not there at the new size, so it counts as lost, steeply.
            let now_w = (camera.view_projection * vec4<f32>(placed.xyz / placed.w, 1.0)).w;
            let stretch = max(distance_then / max(now_w, 1e-6), 1.0);
            let kept_read = textureSampleLevel(history_map, post_sampler, then, 0.0).a
                * cubic_keeps(between.x) * cubic_keeps(between.y) / pow(stretch, 6.0);
            let wanted = (KEEP_AT_LEAST - kept_read) / max(1.0 - kept_read, 1e-4);
            let most = mix(MOST_SHARE, MOST_SHARE_STRETCHED, smoothstep(1.0, 1.05, stretch));
            share = max(share, clamp(wanted, 0.0, most));
            // Drawn smaller than the picture: a sample that landed right on
            // this pixel counts in full, one between pixels hardly at all
            // while still (so detail builds up at full size), a little more
            // while moving (so the picture keeps up).
            let least = 0.4 * clamp(moved / 2.0, 0.0, 1.0);
            if inner.x < picture.x * 0.99 { share *= mix(least, 1.0, nearest); }
            // Just uncovered, or the earlier picture there shows something
            // else: this frame alone shows it. Sky has nothing to compare.
            if closest < 1.0 {
                share = mix(share, 1.0, uncovered(then, distance_then));
            }
            // Particles: this frame alone (see `particle_fragment`).
            share = max(share, textureLoad(motion_map, clamp(base, vec2<i32>(0), limit), 0).w);
            // Blended with the same calming of bright glints, so sparkles on
            // jewellery and water settle instead of flickering.
            let keep = (1.0 - clamp(share, 0.0, 1.0)) / (1.0 + luma(past));
            let take = clamp(share, 0.0, 1.0) / (1.0 + luma(current));
            result = (past * keep + current * take) / max(keep + take, 1e-5);
            let fresh = clamp(share, 0.0, 1.0);
            kept = clamp(fresh + (1.0 - fresh) * kept_read, 0.02, 1.0);
        }
    }
    return vec4<f32>(max(result, vec3<f32>(0.0)), kept);
}

// A neighbour lends its motion only when at least this much nearer (90%
// of the distance or less): the edge of something in front.
const EDGE_NEARER: f32 = 0.9;

// The scene point at a drawn pixel's centre `at` with depth `depth`.
fn scene_point(at: vec2<f32>, depth: f32, inner: vec2<f32>) -> vec3<f32> {
    let ndc = vec2<f32>(at.x / inner.x * 2.0 - 1.0, 1.0 - at.y / inner.y * 2.0);
    let placed = camera.inverse_view_projection * vec4<f32>(ndc, depth, 1.0);
    return placed.xyz / placed.w;
}

// The least fine detail a moving picture keeps before this frame counts
// more, and the most this frame may count for it (more shows its jagged,
// shifted edges).
const KEEP_AT_LEAST: f32 = 0.75;
const MOST_SHARE: f32 = 0.3;
// Where the earlier picture is stretched 5% or more (coming closer), its
// finest detail is simply not there: this frame may count this much.
const MOST_SHARE_STRETCHED: f32 = 0.6;
// How much of the lost fine detail the finish sharpens back, and at most.
const GIVE_BACK: f32 = 0.2;
const MOST_GIVEN: f32 = 0.5;

// Depth of field: how many samples, and the widest blur as a share of the
// picture's height.
const FOCUS_TAPS: i32 = 24;
const FOCUS_WIDEST: f32 = 0.012;

// How soft depth of field makes the point at `at` (0 sharp, 1 softest): by
// how far it is from the focus, as a share of the larger of the two, so the
// far distance softens evenly instead of all at once.
fn defocus(at: vec2<f32>, deep: vec2<f32>, focus: f32) -> f32 {
    let p = vec2<i32>(clamp(at, vec2<f32>(0.0), vec2<f32>(1.0)) * deep);
    let away = length(point_at(p, depth_at(p)) - camera.eye.xyz);
    return clamp(abs(away - focus) / max(max(away, focus), 0.01) * camera.rays.y * 2.0, 0.0, 1.0);
}

// The finished picture: the steady picture, sharpened, then focus, sun rays
// and the vignette. Nothing here goes back into the next frame.
@fragment fn finish_frame(input: SkyOutput) -> @location(0) vec4<f32> {
    let uv = screen_uv(input);
    let picture = vec2<i32>(textureDimensions(history_map));
    let at = clamp(vec2<i32>(input.position.xy), vec2<i32>(0), picture - vec2<i32>(1));
    let steady_kept = textureLoad(history_map, at, 0);
    let steady = steady_kept.rgb;
    var cross = vec3<f32>(0.0);
    for (var i = 0; i < 4; i++) {
        let neighbour = select(vec2<i32>(0, select(-1, 1, i == 3)), vec2<i32>(select(-1, 1, i == 1), 0), i < 2);
        cross += textureLoad(history_map, clamp(at + neighbour, vec2<i32>(0), picture - vec2<i32>(1)), 0).rgb;
    }
    // Sharpen: lift each pixel away from the average of its neighbours. With
    // smoothing on, a light touch more restores what blending softened.
    var amount = camera.effects.x * 1.2 + select(0.0, 0.25, camera.cascade.w > 0.5);
    // While the view moves the steady picture holds a little less fine
    // detail (see `cubic_keeps`): sharpen that much more, so moving looks as
    // crisp as standing still and nothing sharpens up after a stop. Only
    // here, never fed back into the next frame.
    if camera.cascade.w > 0.5 {
        // The sharpening already asked for acts on the softer detail too,
        // so the extra grows with it.
        let lost = 1.0 / max(steady_kept.a, 0.05) - 1.0;
        amount += min(lost * GIVE_BACK / 0.854, MOST_GIVEN) * (1.0 + amount * 0.854);
    }
    var result = max(steady + (steady - cross * 0.25) * amount, vec3<f32>(0.0));
    let deep = vec2<f32>(textureDimensions(scene_depth));
    // Depth of field: sharp at the distance in the middle of the screen,
    // softer further in front of or behind it, like a camera lens.
    if camera.rays.y > 0.0 {
        let size = vec2<f32>(picture);
        // Focus on the nearest of five points around the middle, so it stays
        // on an avatar there instead of jumping to what shows past its arm.
        var focus = 1e9;
        for (var i = 0; i < 5; i++) {
            let turn = f32(i) * 1.5707963;
            let offset = select(vec2<f32>(0.0), vec2<f32>(cos(turn), sin(turn)) * 0.03, i > 0);
            let at = vec2<i32>((vec2<f32>(0.5) + offset) * deep);
            focus = min(focus, length(point_at(at, depth_at(at)) - camera.eye.xyz));
        }
        // The widest blur, in pixels: about 1.2% of the picture's height.
        let widest = size.y * FOCUS_WIDEST;
        let blur = defocus(uv, deep, focus);
        let reach = blur * widest;
        if reach > 0.5 {
            // A spiral of samples out to `reach`. Each counts only where its
            // own blur is wide enough to reach this pixel, so something
            // sharp (the avatar in focus) never bleeds into the soft
            // background around it.
            var soft = result;
            var weight = 1.0;
            for (var i = 0; i < FOCUS_TAPS; i++) {
                let turn = f32(i) * 2.399963; // golden angle
                let ring = sqrt((f32(i) + 0.5) / f32(FOCUS_TAPS)) * reach;
                let at = uv + vec2<f32>(cos(turn), sin(turn)) * ring / size;
                let own = defocus(at, deep, focus) * widest;
                let w = clamp(own - ring + 1.0, 0.0, 1.0);
                soft += textureSampleLevel(history_map, post_sampler, at, 0.0).rgb * w;
                weight += w;
            }
            result = soft / weight;
        }
    }
    // Sun rays: light from the open sky streams toward the camera through
    // gaps in trees and buildings.
    if camera.rays.x > 0.0 {
        let toward = camera.rays.zw - uv;
        var shine = vec3<f32>(0.0);
        var weight = 1.0;
        for (var i = 0; i < 24; i++) {
            let at = uv + toward * (f32(i) + 0.5) / 24.0;
            if all(at >= vec2<f32>(0.0)) && all(at <= vec2<f32>(1.0)) && depth_at(vec2<i32>(at * deep)) >= 1.0 {
                shine += textureSampleLevel(history_map, post_sampler, at, 0.0).rgb * weight;
            }
            weight *= 0.93;
        }
        let fade = 1.0 - smoothstep(0.0, 0.9, length(toward));
        result += shine / 24.0 * camera.rays.x * 1.6 * fade;
    }
    // Vignette: corners fall off gently.
    let centred = (uv - 0.5) * 2.0;
    result *= 1.0 - camera.effects.y * 0.55 * smoothstep(0.45, 1.45, dot(centred, centred));
    return vec4<f32>(clamp(result, vec3<f32>(0.0), vec3<f32>(1.0)), 1.0);
}

// The scene depth packed into 24 bits (red highest), for OpenGL overlays that
// must hide behind walls. Sky and empty space stay 1 (white).
@fragment fn pack_depth(input: SkyOutput) -> @location(0) vec4<f32> {
    let uv = screen_uv(input);
    let size = vec2<f32>(textureDimensions(scene_depth));
    let here = uv + vec2<f32>(camera.jitter.x * 0.5, -camera.jitter.y * 0.5);
    let depth = clamp(depth_at(vec2<i32>(here * size)), 0.0, 1.0);
    let whole = u32(round(depth * 16777215.0));
    return vec4<f32>(f32(whole >> 16u), f32((whole >> 8u) & 255u), f32(whole & 255u), 255.0) / 255.0;
}

// The farthest solid depth in each 8x8 block of the scene, read back now and
// then so objects wholly behind walls can be skipped.
@fragment fn farthest_depth(input: SkyOutput) -> @location(0) vec4<f32> {
    let size = vec2<i32>(textureDimensions(scene_depth));
    let blocks = (size + vec2<i32>(7)) / 8;
    let block = min(vec2<i32>(screen_uv(input) * vec2<f32>(blocks)), blocks - vec2<i32>(1));
    var far = 0.0;
    for (var y = 0; y < 8; y++) {
        for (var x = 0; x < 8; x++) {
            far = max(far, depth_at(block * 8 + vec2<i32>(x, y)));
        }
    }
    return vec4<f32>(far, 0.0, 0.0, 1.0);
}
