// SPDX-License-Identifier: LGPL-2.1-only
// Picks, on the graphics card, what each view draws this frame: one thread
// per face and view writes that face's draw (shown once, or not at all) into
// the list the draw calls read. The same tests as the one-at-a-time path:
// inside the view, at least about a pixel big, and for the main view not
// wholly behind what an earlier frame showed from the same spot.
struct View {
    // Left, right, bottom, top, near, far; each facing inwards.
    planes: array<vec4<f32>, 6>,
    // xyz: the camera, w: one pixel's size at one unit away.
    eye: vec4<f32>,
    // x: what the view draws (see below), y: shadow layer, z: 1 to skip what
    // the depth blocks hide (main view) or what the near shadow layer alone
    // shades (the far layer's bending casters).
    mode: vec4<u32>,
}
struct Views {
    list: array<View, 11>,
    // The view the depth blocks were drawn from.
    blocks: mat4x4<f32>,
    // Picture size the blocks were drawn at, then blocks across and down.
    size: vec4<f32>,
    // x: faces in the list.
    count: vec4<u32>,
    // The near shadow layer's core, where it alone shades: its planes moved
    // inwards.
    core: array<vec4<f32>, 6>,
}
// A face: its centre and reach, its indices, its material, and whether it is
// water (1) or bends with a skeleton (2).
struct Piece { sphere: vec4<f32>, first: u32, count: u32, slot: u32, kind: u32 }
@group(0) @binding(0) var<uniform> views: Views;
@group(0) @binding(1) var<storage, read> pieces: array<Piece>;
@group(0) @binding(2) var<storage, read_write> args: array<u32>;
@group(0) @binding(3) var<storage, read> depths: array<f32>;

const MAIN: u32 = 0u;
const CASTS: u32 = 1u;
const STILL_CASTS: u32 = 2u;
const MOVING_CASTS: u32 = 3u;
const REFLECTION: u32 = 4u;
const IDLE: u32 = 5u;
const BLOCK: f32 = 8.0;

fn inside(which: u32, centre: vec3<f32>, reach: f32) -> bool {
    for (var side = 0u; side < 6u; side++) {
        let plane = views.list[which].planes[side];
        if dot(plane.xyz, centre) + plane.w < -reach { return false; }
    }
    return true;
}

// Whether all of a face sits in the near shadow layer's core.
fn near_core(centre: vec3<f32>, reach: f32) -> bool {
    for (var side = 0u; side < 6u; side++) {
        let plane = views.core[side];
        if dot(plane.xyz, centre) + plane.w < reach { return false; }
    }
    return true;
}

fn tiny(which: u32, centre: vec3<f32>, reach: f32) -> bool {
    let eye = views.list[which].eye;
    let away = length(centre - eye.xyz);
    return away > reach && reach < away * eye.w * 0.75;
}

// Whether the face sits wholly behind the farthest depth of every block it
// covers in the earlier frame.
fn hidden(centre: vec3<f32>, reach: f32) -> bool {
    let width = views.size.x;
    let height = views.size.y;
    var left = 3.0e38;
    var top = 3.0e38;
    var right = -3.0e38;
    var bottom = -3.0e38;
    var near = 3.0e38;
    for (var corner = 0u; corner < 8u; corner++) {
        let toward = vec3<f32>(
            select(-1.0, 1.0, (corner & 1u) != 0u),
            select(-1.0, 1.0, (corner & 2u) != 0u),
            select(-1.0, 1.0, (corner & 4u) != 0u),
        );
        let clip = views.blocks * vec4<f32>(centre + toward * reach, 1.0);
        if clip.w <= 1e-6 { return false; }
        let x = (clip.x / clip.w * 0.5 + 0.5) * width;
        let y = (0.5 - clip.y / clip.w * 0.5) * height;
        left = min(left, x);
        right = max(right, x);
        top = min(top, y);
        bottom = max(bottom, y);
        near = min(near, clip.z / clip.w);
    }
    // A pixel of room for the sub-pixel shift; anything reaching past the
    // edge of that frame may show beyond it.
    if left < 1.0 || top < 1.0 || right > width - 1.0 || bottom > height - 1.0 || near <= 0.0 {
        return false;
    }
    let across = u32(views.size.z);
    let down = u32(views.size.w);
    let x0 = u32((left - 1.0) / BLOCK);
    let x1 = min(u32((right + 1.0) / BLOCK), across - 1u);
    let y0 = u32((top - 1.0) / BLOCK);
    let y1 = min(u32((bottom + 1.0) / BLOCK), down - 1u);
    // Past the map's edge (a frame of another size) covers no tile: never hidden.
    if x0 > x1 || y0 > y1 || (x1 + 1u - x0) * (y1 + 1u - y0) > 256u { return false; }
    let known = arrayLength(&depths);
    for (var y = y0; y <= y1; y++) {
        for (var x = x0; x <= x1; x++) {
            let at = y * across + x;
            if at >= known || depths[at] >= near { return false; }
        }
    }
    return true;
}

@compute @workgroup_size(64)
fn pick(@builtin(global_invocation_id) id: vec3<u32>) {
    let total = views.count.x;
    let record = id.x;
    let which = id.y;
    if record >= total { return; }
    let piece = pieces[record];
    let mode = views.list[which].mode;
    let centre = piece.sphere.xyz;
    let reach = piece.sphere.w;
    let water = (piece.kind & 1u) != 0u;
    let bends = (piece.kind & 2u) != 0u;
    var shown = mode.x != IDLE && inside(which, centre, reach) && !tiny(which, centre, reach);
    let casts = mode.x == CASTS || mode.x == STILL_CASTS || mode.x == MOVING_CASTS;
    if casts && water { shown = false; }
    if mode.x == STILL_CASTS && bends { shown = false; }
    if mode.x == MOVING_CASTS && !bends { shown = false; }
    if shown && mode.x == MOVING_CASTS && mode.z != 0u && near_core(centre, reach) { shown = false; }
    if shown && mode.x == MAIN && mode.z != 0u && hidden(centre, reach) { shown = false; }
    let at = (which * total + record) * 5u;
    args[at] = piece.count;
    args[at + 1u] = select(0u, 1u, shown);
    args[at + 2u] = piece.first;
    args[at + 3u] = 0u;
    args[at + 4u] = piece.slot * 2u + mode.y;
}
