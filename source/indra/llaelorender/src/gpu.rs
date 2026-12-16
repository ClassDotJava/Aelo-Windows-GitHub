// SPDX-License-Identifier: LGPL-2.1-only
use crate::share;
use crate::world::{pose_palette, validate_skin, GpuBone};
use crate::{
    gpu_error, invalid, Draw, Frame, Result, TexturePixels, Vertex, ALPHA_BLEND, ALPHA_MASK,
    NO_TEXTURE, WATER,
};
use crate::{Bone, Environment, Influence, Particle, MAX_LIGHTS, PARTICLE_ADDITIVE, PARTICLE_EMISSIVE};
use bytemuck::Zeroable;
use glam::{Mat4, Vec3, Vec4};
use std::{collections::HashMap, sync::mpsc, time::Duration};
use wgpu::util::DeviceExt;

struct Mesh {
    vertices: wgpu::Buffer,
    indices: wgpu::Buffer,
    draws: Vec<MaterialDraw>,
    bindings: Vec<wgpu::BindGroup>,
    _textures: Vec<wgpu::Texture>,
    _materials: wgpu::Buffer,
    /// Each texture slot's view, and the four slots each material binds:
    /// a sharper texture swaps into its slot without building the scene again.
    views: Vec<wgpu::TextureView>,
    slot_maps: Vec<[usize; 4]>,
    /// Pending shared materials only. The first real base map retires the
    /// hint at its byte offset in both the uniform and the binding table.
    pending_bakes: HashMap<usize, (u64, u32)>,
    /// Each slot's pixel fingerprint (see `surfaces`).
    keys: Vec<u64>,
    skin_binding: wgpu::BindGroup,
    /// Bones, influences, and the bones as the last frame showed them.
    _skin_buffers: [wgpu::Buffer; 3],
    /// New bones arrived since the last frame was drawn.
    posed: bool,
    positions: Vec<Vec3>,
    influences: Vec<Influence>,
    bone_count: usize,
    /// Draws that bend with a skeleton and how far each can reach; the rest
    /// never move. Worked out once per set of influences.
    reaches: Option<Vec<Reach>>,
    /// Per draw: it bends with a skeleton and moved lately. A draw whose
    /// bones hold still for `QUIET_POSES` poses (a closed door, furniture,
    /// a still attachment) joins the still shadows and stops being drawn
    /// again with every pose, until it moves.
    bends: Vec<bool>,
    /// Per draw: poses since its bones last moved.
    quiet: Vec<u32>,
    /// The bones of the last pose, to tell which moved.
    pose: Vec<GpuBone>,
    /// The same scene as one shared table, when the graphics card can draw
    /// from one.
    table: Option<MeshTable>,
}

/// Poses a bending draw holds still before it counts as still.
pub(crate) const QUIET_POSES: u32 = 90;

/// A draw that bends with a skeleton: the box of its points each bone moves
/// (in the scene's resting place), and of the points no bone moves. A bent
/// point is a weighted blend of where its bones carry it, so it always lies
/// within these boxes once each is carried by its bone.
struct Reach {
    draw: usize,
    still: Option<(Vec3, Vec3)>,
    bones: Vec<(u32, Vec3, Vec3)>,
}

fn reaches(
    draws: &[MaterialDraw],
    positions: &[Vec3],
    influences: &[Influence],
    bones: usize,
) -> Vec<Reach> {
    let mut boxes = vec![(Vec3::splat(f32::MAX), Vec3::splat(-f32::MAX)); bones];
    let mut touched: Vec<u32> = Vec::new();
    let mut found = Vec::new();
    for (index, draw) in draws.iter().enumerate() {
        let (first, last) = draw.span;
        if first > last {
            continue;
        }
        let mut still: Option<(Vec3, Vec3)> = None;
        for vertex in first..=last {
            let point = positions[vertex as usize];
            let skin = &influences[vertex as usize];
            if skin.weights.iter().sum::<f32>() <= 0.0 {
                let (low, high) = still.get_or_insert((point, point));
                *low = low.min(point);
                *high = high.max(point);
                continue;
            }
            for (&joint, &weight) in skin.joints.iter().zip(&skin.weights) {
                if weight > 0.0 {
                    let held = &mut boxes[joint as usize];
                    if held.0.x > held.1.x {
                        touched.push(joint);
                    }
                    held.0 = held.0.min(point);
                    held.1 = held.1.max(point);
                }
            }
        }
        if touched.is_empty() {
            continue;
        }
        found.push(Reach {
            draw: index,
            still,
            bones: touched
                .drain(..)
                .map(|joint| {
                    let held = std::mem::replace(
                        &mut boxes[joint as usize],
                        (Vec3::splat(f32::MAX), Vec3::splat(-f32::MAX)),
                    );
                    (joint, held.0, held.1)
                })
                .collect(),
        });
    }
    found
}
#[repr(C)]
#[derive(bytemuck::Pod, bytemuck::Zeroable, Clone, Copy)]
struct CameraUniform {
    view_projection: [f32; 16],
    inverse_view_projection: [f32; 16],
    light: [f32; 4],
    sun: [f32; 4],
    ambient: [f32; 4],
    eye: [f32; 4],
    sky: [f32; 4],
    horizon: [f32; 4],
    fog: [f32; 4],
    options: [f32; 4],
    water: [f32; 4],
    /// Exposure for surfaces, sky exposure, local light count, pending bake mode.
    grade: [f32; 4],
    /// Two rows per local light: position and radius, colour and falloff.
    lights: [[f32; 4]; 16],
    /// Sun or moon view used for shadows.
    shadow: [f32; 16],
    /// Shadows on, shadow texel in scene units, depth bias, reserved.
    shadow_info: [f32; 4],
    /// Corner shading strength and reach, glow strength, reserved.
    post: [f32; 4],
    /// Reflection view ready, room size, blurriest level, drawing-the-view flag.
    probe: [f32; 4],
    /// Where the reflection view was taken from.
    probe_at: [f32; 4],
    /// The main view's tone curve, its mix, reserved, vibrance.
    curve: [f32; 4],
    /// Grade strength, contrast, saturation, warmth.
    look: [f32; 4],
    /// Black point, white point, gamma, fade.
    levels: [f32; 4],
    /// Sharpen, vignette, bloom, contact shadows.
    effects: [f32; 4],
    /// Sub-pixel shift of this frame (clip units), earlier frames usable,
    /// share of this frame in the smoothed picture.
    jitter: [f32; 4],
    /// The last frame's unshifted view, to find where each pixel was then.
    previous: [f32; 16],
    /// The far shadow layer's sun view; `shadow` is the near layer.
    shadow_far: [f32; 16],
    /// Far layer texel in scene units, its depth bias, reserved, reserved.
    cascade: [f32; 4],
    /// Sun rays strength, depth of field strength, the sun's place on screen.
    rays: [f32; 4],
    /// Projector lights: the way each points, then the cosine of half its cone.
    spots: [[f32; 4]; 8],
    /// Last frame's depth usable (1 or 0), then the near and far clip it was
    /// drawn with, to tell places that were hidden behind something then.
    before: [f32; 4],
    /// Projector pictures: each light's up direction (the picture's top),
    /// then the picture's width over its height, 0 for none.
    projectors: [[f32; 4]; 8],
    /// Projector ambiance per light (light thrown evenly, without facing it).
    ambiance: [[f32; 4]; 2],
    /// Water: two wind directions (xy each) its ripples travel.
    waves: [f32; 4],
    /// Ripple strength, reserved.
    ripples: [f32; 4],
}

/// Edge of each projector picture, in texels, and how many smaller copies.
const PROJECTOR_SIZE: u32 = 256;
const PROJECTOR_LEVELS: u32 = 5;
/// One corner of a particle's square, as drawn; matches `particle_vertex`.
#[repr(C)]
#[derive(bytemuck::Pod, bytemuck::Zeroable, Clone, Copy)]
struct ParticleCorner {
    position: [f32; 3],
    glow: f32,
    color: [f32; 4],
    uv: [f32; 2],
    /// 1 for its own colours, unlit.
    emissive: f32,
    /// 1 where it adds light.
    adding: f32,
}
/// A run of particles drawn together: their picture, whether they add
/// light, the first square and how many.
struct ParticleRun {
    texture: u32,
    adding: bool,
    first: u32,
    count: u32,
}
/// Edge of each face of the reflection view, in texels.
const PROBE_SIZE: u32 = 128;
/// Sharp to blurred copies of the reflection view (128 down to 4 texels).
const PROBE_LEVELS: u32 = 6;
const PROBE_FORMAT: wgpu::TextureFormat = wgpu::TextureFormat::Rgba16Float;

/// A colour attachment that keeps what it renders.
fn color_target(
    view: &wgpu::TextureView,
    load: wgpu::LoadOp<wgpu::Color>,
) -> Option<wgpu::RenderPassColorAttachment<'_>> {
    Some(wgpu::RenderPassColorAttachment {
        view,
        depth_slice: None,
        resolve_target: None,
        ops: wgpu::Operations {
            load,
            store: wgpu::StoreOp::Store,
        },
    })
}

/// View for one face of the reflection cube, laid out the way cube maps are
/// read: each face's right and up directions follow the cube-map rules.
fn face_view(eye: Vec3, face: u32) -> Mat4 {
    let (forward, right, up) = match face {
        0 => (Vec3::X, Vec3::NEG_Z, Vec3::Y),
        1 => (Vec3::NEG_X, Vec3::Z, Vec3::Y),
        2 => (Vec3::Y, Vec3::X, Vec3::NEG_Z),
        3 => (Vec3::NEG_Y, Vec3::X, Vec3::Z),
        4 => (Vec3::Z, Vec3::X, Vec3::Y),
        _ => (Vec3::NEG_Z, Vec3::NEG_X, Vec3::Y),
    };
    let back = -forward;
    Mat4::from_cols(
        Vec4::new(right.x, up.x, back.x, 0.0),
        Vec4::new(right.y, up.y, back.y, 0.0),
        Vec4::new(right.z, up.z, back.z, 0.0),
        Vec4::new(-right.dot(eye), -up.dot(eye), -back.dot(eye), 1.0),
    )
}

/// Sun shadows come in two layers side by side in one map: a sharp near
/// layer around the camera and a wide far one. Each is a square of this
/// half-width, in scene units (a world capture is 32 metres a unit): about
/// 13 metres near and 96 metres far.
const SHADOW_REACH: [f32; 2] = [0.4, 3.0];
/// Grid each layer's middle snaps to, in scene units (about 3.2 and 6.4
/// metres), so turning the camera redraws the map less often.
const SHADOW_STEP: [f32; 2] = [0.1, 0.2];
/// How far toward the sun each layer's view starts, in scene units, so tall
/// casters well outside the square still throw their shadows into it.
const SHADOW_LIFT: [f32; 2] = [2.0, 6.0];
/// Edge of each layer's square, in texels; the map holds one per array layer.
const SHADOW_SIZE: u32 = 2048;
/// Colour format of the glow layer and its blurred copies.
const GLOW_FORMAT: wgpu::TextureFormat = wgpu::TextureFormat::Rgba8Unorm;
/// How far moving things carried each drawn pixel since the last frame.
/// z: how much nearer or farther it was then (see `carried`).
const MOTION_FORMAT: wgpu::TextureFormat = wgpu::TextureFormat::Rgba16Float;
const COLOR_FORMAT: wgpu::TextureFormat = wgpu::TextureFormat::Rgba8UnormSrgb;
/// The steady (smoothed) picture and its copy for the next frame: 16-bit, so
/// blending many frames settles fully instead of stopping on 8-bit steps.
const RESOLVE_FORMAT: wgpu::TextureFormat = wgpu::TextureFormat::Rgba16Float;
/// Scene depth packed into 24 bits of colour, for OpenGL overlays.
const DEPTH_PICTURE_FORMAT: wgpu::TextureFormat = wgpu::TextureFormat::Rgba8Unorm;
/// Per-draw material block; matches `Material` in scene.wgsl.
#[repr(C)]
#[derive(bytemuck::Pod, bytemuck::Zeroable, Clone, Copy)]
struct MaterialUniform {
    flags: [u32; 4],
    specular: [f32; 4],
    surface: [f32; 4],
    emissive: [f32; 4],
    /// Normal then specular/ORM map placement: linear parts, then offsets.
    normal_uv: [f32; 4],
    specular_uv: [f32; 4],
    uv_offset: [f32; 4],
    /// Emissive map placement: linear part, then offset (xy).
    emissive_uv: [f32; 4],
    emissive_offset: [f32; 4],
    /// Texture animation: mode, frames across, frames down, start; length,
    /// rate, rotation, repeats s; repeats t, offsets s and t, spare.
    animation: [f32; 12],
}
const MATERIAL_BYTES: u64 = std::mem::size_of::<MaterialUniform>() as u64;

/// A material in the shared table: its values, then its base, normal,
/// specular and emissive map; matches `Listed` in table.wgsl.
#[repr(C)]
#[derive(bytemuck::Pod, bytemuck::Zeroable, Clone, Copy)]
struct Listed {
    values: MaterialUniform,
    maps: [u32; 4],
}

/// A face as the graphics card picks it: centre and reach, its indices, its
/// material, and whether it is water or bends; matches `Piece` in cull.wgsl.
#[repr(C)]
#[derive(bytemuck::Pod, bytemuck::Zeroable, Clone, Copy)]
struct Piece {
    sphere: [f32; 4],
    first: u32,
    count: u32,
    slot: u32,
    kind: u32,
}
const PIECE_WATER: u32 = 1;
const PIECE_BENDS: u32 = 2;

/// One view the graphics card picks faces for; matches `View` in cull.wgsl.
#[repr(C)]
#[derive(bytemuck::Pod, bytemuck::Zeroable, Clone, Copy)]
struct PickView {
    planes: [[f32; 4]; 6],
    /// The camera, then one pixel's size at one unit away.
    eye: [f32; 4],
    /// What the view draws, shadow layer, then for the main view: skip what
    /// the depth blocks hide; for the far layer's bending casters: skip what
    /// the near layer alone shades.
    mode: [u32; 4],
}
const PICK_MAIN: u32 = 0;
const PICK_CASTS: u32 = 1;
const PICK_STILL_CASTS: u32 = 2;
const PICK_MOVING_CASTS: u32 = 3;
const PICK_REFLECTION: u32 = 4;
const PICK_IDLE: u32 = 5;
/// The views picked for each frame: the main view, two per shadow layer (what
/// stands still or everything, then what bends), and the six reflection faces.
const PICK_VIEWS: usize = 11;
const FIRST_FACE_VIEW: usize = 5;
/// Every view at once; matches `Views` in cull.wgsl.
#[repr(C)]
#[derive(bytemuck::Pod, bytemuck::Zeroable, Clone, Copy)]
struct PickViews {
    list: [PickView; PICK_VIEWS],
    blocks: [f32; 16],
    size: [f32; 4],
    count: [u32; 4],
    /// The near layer's core: see `near_core`.
    core: [[f32; 4]; 6],
}
fn pick_view(
    planes: &[Vec4; 6],
    eye: Vec3,
    pixel: f32,
    kind: u32,
    layer: u32,
    hide: bool,
) -> PickView {
    PickView {
        planes: planes.map(|plane| plane.to_array()),
        eye: [eye.x, eye.y, eye.z, pixel],
        mode: [kind, layer, u32::from(hide), 0],
    }
}
/// One indexed draw in a draw list.
const ARGS_BYTES: u64 = 20;

/// A scene as one shared table: every material and map in one binding, the
/// faces the graphics card picks from, and the draw list it writes per view.
struct MeshTable {
    binding: wgpu::BindGroup,
    listed: wgpu::Buffer,
    pieces: Vec<Piece>,
    piece_buffer: wgpu::Buffer,
    /// The draw each piece stands for.
    order: Vec<usize>,
    args: wgpu::Buffer,
    /// Solid faces come first, then cut-out ones. See-through faces are
    /// sorted back to front each frame instead, so they are not listed.
    solid: u32,
    opaque: u32,
    /// Where the camera stood when the pieces were last put nearest first.
    sorted_at: Option<Vec3>,
}
/// How far the camera moves (scene units, about half a metre in a world)
/// before the pieces are put nearest first again.
const NEAR_ORDER_STEP: f32 = 0.015;
impl MeshTable {
    /// Puts solid and cut-out pieces each nearest first, so the depth test
    /// skips hidden pixels before they are shaded, as the face-by-face path
    /// does. Only after the camera has moved a little.
    fn sort_near(&mut self, eye: Vec3, queue: &wgpu::Queue) {
        if self
            .sorted_at
            .is_some_and(|at| at.distance(eye) < NEAR_ORDER_STEP)
        {
            return;
        }
        self.sorted_at = Some(eye);
        let near =
            |piece: &Piece| (Vec3::from_slice(&piece.sphere[..3]) - eye).length() - piece.sphere[3];
        let mut both: Vec<(Piece, usize)> = self
            .pieces
            .iter()
            .copied()
            .zip(self.order.iter().copied())
            .collect();
        let (solid, cut) = both.split_at_mut(self.solid as usize);
        solid.sort_by(|left, right| near(&left.0).total_cmp(&near(&right.0)));
        cut.sort_by(|left, right| near(&left.0).total_cmp(&near(&right.0)));
        (self.pieces, self.order) = both.into_iter().unzip();
        if !self.pieces.is_empty() {
            queue.write_buffer(&self.piece_buffer, 0, bytemuck::cast_slice(&self.pieces));
        }
    }

    /// Where a view's draw list starts, from a given piece on.
    fn at(&self, view: usize, piece: u32) -> u64 {
        (view as u64 * u64::from(self.opaque) + u64::from(piece)) * ARGS_BYTES
    }

    /// Moved bounds and which faces bend, after a new pose.
    fn refresh(&mut self, draws: &[MaterialDraw], bends: &[bool], queue: &wgpu::Queue) {
        for (piece, &draw) in self.pieces.iter_mut().zip(&self.order) {
            let face = &draws[draw];
            piece.sphere = [face.center.x, face.center.y, face.center.z, face.radius];
            let bending = bends.get(draw).copied().unwrap_or(false);
            piece.kind = (piece.kind & PIECE_WATER) | if bending { PIECE_BENDS } else { 0 };
        }
        if !self.pieces.is_empty() {
            queue.write_buffer(&self.piece_buffer, 0, bytemuck::cast_slice(&self.pieces));
        }
    }
}

/// Drawing from a shared table, when the graphics card can: its binding
/// layout, pipelines, and the pass that picks what each view draws.
struct Table {
    layout: wgpu::BindGroupLayout,
    /// Most maps one scene's table holds; a scene with more is drawn one
    /// face at a time.
    room: u32,
    pipeline: wgpu::RenderPipeline,
    transparent_pipeline: wgpu::RenderPipeline,
    /// See-through avatar layers, after their own depth (see `layered_pipeline`).
    layered_pipeline: wgpu::RenderPipeline,
    /// See-through surfaces again, depth and motion only (see `cover_pipeline`).
    cover_pipeline: wgpu::RenderPipeline,
    probe_pipeline: wgpu::RenderPipeline,
    probe_transparent_pipeline: wgpu::RenderPipeline,
    shadow_pipeline: wgpu::RenderPipeline,
    shadow_solid_pipeline: wgpu::RenderPipeline,
    pick_pipeline: wgpu::ComputePipeline,
    pick_layout: wgpu::BindGroupLayout,
    views: wgpu::Buffer,
    /// The latest depth blocks, for the hidden-object check.
    blocks: wgpu::Buffer,
}
/// What a shared table needs from the graphics card: arrays of maps read at
/// any index, and draw lists that name their material by instance number.
const TABLE_FEATURES: wgpu::Features = wgpu::Features::TEXTURE_BINDING_ARRAY
    .union(wgpu::Features::SAMPLED_TEXTURE_AND_STORAGE_BUFFER_ARRAY_NON_UNIFORM_INDEXING)
    .union(wgpu::Features::PARTIALLY_BOUND_BINDING_ARRAY)
    .union(wgpu::Features::INDIRECT_FIRST_INSTANCE);
const TABLE_ROOM: u32 = 16384;

/// What timing each stage of a frame on the graphics card needs.
const TIMER_FEATURES: wgpu::Features =
    wgpu::Features::TIMESTAMP_QUERY.union(wgpu::Features::TIMESTAMP_QUERY_INSIDE_ENCODERS);
/// Stages timed in a frame: shadows, reflections, scene, corner shading,
/// see-through surfaces, finishing.
pub const TIMED_STAGES: usize = 6;
const STAMPS: u32 = TIMED_STAGES as u32 + 1;

/// How long the graphics card spends on each stage of a frame, read back in
/// the background a frame or two later. Never waits.
struct GpuTimer {
    set: wgpu::QuerySet,
    resolved: wgpu::Buffer,
    readback: wgpu::Buffer,
    /// A reading on its way back: 0 waiting, 1 ready, 2 failed.
    waiting: Option<std::sync::Arc<std::sync::atomic::AtomicU8>>,
    /// Nanoseconds per timestamp tick.
    tick: f32,
    /// Smoothed milliseconds: the whole frame, then each stage.
    times: [f32; TIMED_STAGES + 1],
}
impl GpuTimer {
    fn new(device: &wgpu::Device, queue: &wgpu::Queue) -> Self {
        let bytes = u64::from(STAMPS) * 8;
        Self {
            set: device.create_query_set(&wgpu::QuerySetDescriptor {
                label: Some("Aelo frame timer"),
                ty: wgpu::QueryType::Timestamp,
                count: STAMPS,
            }),
            resolved: device.create_buffer(&wgpu::BufferDescriptor {
                label: Some("Aelo frame times"),
                size: bytes,
                usage: wgpu::BufferUsages::QUERY_RESOLVE | wgpu::BufferUsages::COPY_SRC,
                mapped_at_creation: false,
            }),
            readback: device.create_buffer(&wgpu::BufferDescriptor {
                label: Some("Aelo frame times readback"),
                size: bytes,
                usage: wgpu::BufferUsages::MAP_READ | wgpu::BufferUsages::COPY_DST,
                mapped_at_creation: false,
            }),
            waiting: None,
            tick: queue.get_timestamp_period(),
            times: [0.0; TIMED_STAGES + 1],
        }
    }

    /// Takes in a reading that has come back.
    fn collect(&mut self) {
        let Some(state) = self.waiting.as_ref() else {
            return;
        };
        match state.load(std::sync::atomic::Ordering::Acquire) {
            0 => return,
            1 => {
                let ticks: Vec<u64> = self
                    .readback
                    .slice(..)
                    .get_mapped_range()
                    .ok()
                    .map(|mapped| bytemuck::cast_slice::<u8, u64>(&mapped).to_vec())
                    .unwrap_or_default();
                self.readback.unmap();
                if ticks.len() == STAMPS as usize {
                    let ms = |from: usize, to: usize| {
                        ticks[to].saturating_sub(ticks[from]) as f32 * self.tick / 1_000_000.0
                    };
                    let mut fresh = [0.0; TIMED_STAGES + 1];
                    fresh[0] = ms(0, TIMED_STAGES);
                    for stage in 0..TIMED_STAGES {
                        fresh[stage + 1] = ms(stage, stage + 1);
                    }
                    // A reading far off (a stall, a reset clock) is left out.
                    if fresh[0] < 1000.0 {
                        let first = self.times[0] == 0.0;
                        for (kept, new) in self.times.iter_mut().zip(fresh) {
                            *kept = if first { new } else { *kept * 0.8 + new * 0.2 };
                        }
                    }
                }
            }
            _ => self.readback.unmap(),
        }
        self.waiting = None;
    }
}

/// Anything under about two pixels of a reflection face cannot show in it.
const PROBE_PIXEL: f32 = 4.0 / PROBE_SIZE as f32;
fn probe_lens(world: bool) -> Mat4 {
    let (near, far) = if world { (0.004, 4.0) } else { (0.01, 20.0) };
    Mat4::perspective_rh(std::f32::consts::FRAC_PI_2, 1.0, near, far)
}

/// First guess before anything is measured: night and shade are lifted,
/// bright noon is left alone, kept inside the viewer's exposure range.
fn exposure(env: &Environment) -> f32 {
    let luminance = |c: [f32; 4]| 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2];
    let key = luminance(env.ambient) + 0.6 * luminance(env.sun_color);
    let [user, low, high, _] = env.tone;
    user * (0.45 / key.max(0.01)).clamp(low, high)
}

/// Share of the frame allowed to sit at pure white before exposure backs off.
const CLIPPED_LIMIT: f32 = 0.02;

/// What one frame measured: the mean displayed brightness of the middle of
/// the picture (where the main view meters), and the share of it that came
/// out (almost) pure white.
#[derive(Clone, Copy)]
struct Metering {
    level: f32,
    clipped: f32,
}

/// Undoes the tone curve's highlight roll-off, so bright areas count for
/// what they were before the curve squeezed them.
fn uncurve(shown: f32) -> f32 {
    const START: f32 = 0.76;
    const ROOM: f32 = 1.0 - START;
    if shown < START {
        shown
    } else {
        ROOM * ROOM / (1.0 - shown.min(0.995)) - ROOM + START
    }
}

/// The main view's dynamic exposure: a dim scene gets the top of the range,
/// a scene at or above the metering coefficient gets the bottom, eased in
/// between. Then the user's own exposure. Frames that blow out their whites
/// are pulled down further, never below the range.
fn adapt(exposure: f32, metering: Metering, tone: [f32; 4]) -> f32 {
    let [user, low, high, coefficient] = tone;
    let scene = uncurve(metering.level) / exposure.max(1e-4);
    let share = (scene.clamp(0.0, coefficient) / coefficient).powi(2);
    let mut level = high + (low - high) * share;
    if metering.clipped > CLIPPED_LIMIT {
        level = (level * (1.0 - (metering.clipped - CLIPPED_LIMIT).min(0.5))).max(low);
    }
    user * level
}

/// Meters the middle 60% across and the lower-middle 60% down, as the main
/// view does, from every fourth pixel.
fn frame_key(pixels: &[u8], width: u32, height: u32, pitch: u32) -> Option<Metering> {
    let linear = |v: u8| (f32::from(v) / 255.0).powf(2.2);
    let (columns, rows) = (width as usize, height as usize);
    let (left, right) = (columns / 5, columns - columns / 5);
    let (top, bottom) = (rows * 3 / 10, rows * 9 / 10);
    let (mut total, mut sampled, mut white) = (0.0f64, 0u32, 0u32);
    for y in (top..bottom.max(top + 1)).step_by(4) {
        for x in (left..right.max(left + 1)).step_by(4) {
            let at = y * pitch as usize + x * 4;
            let Some(p) = pixels.get(at..at + 3) else {
                continue;
            };
            total +=
                f64::from(0.2126 * linear(p[0]) + 0.7152 * linear(p[1]) + 0.0722 * linear(p[2]));
            sampled += 1;
            if p.iter().all(|&v| v >= 248) {
                white += 1;
            }
        }
    }
    let level = (total / f64::from(sampled.max(1))) as f32;
    (sampled > 0 && level > 1e-4).then(|| Metering {
        level,
        clipped: white as f32 / sampled as f32,
    })
}
const CAMERA_BYTES: u64 = std::mem::size_of::<CameraUniform>() as u64;
struct MaterialDraw {
    first: u32,
    count: u32,
    binding: usize,
    offset: u32,
    flags: u32,
    glows: bool,
    center: Vec3,
    /// Reach of the draw around its centre, for skipping what is out of view.
    radius: f32,
    /// Lowest and highest vertex the draw uses.
    span: (u32, u32),
}

/// The six planes around a view (left, right, bottom, top, near, far), each
/// facing inwards, for depth from 0 to 1.
fn view_planes(matrix: Mat4) -> [glam::Vec4; 6] {
    let [x, y, z, w] = [0, 1, 2, 3].map(|row| matrix.row(row));
    [w + x, w - x, w + y, w - y, z, w - z].map(|plane| {
        let length = plane.truncate().length();
        if length > 0.0 {
            plane / length
        } else {
            plane
        }
    })
}

/// The part of the near shadow layer that alone shades what it covers: well
/// inside its square (the hand-over to the far layer starts 80% of the way
/// out) and well above its floor. The view's planes, moved inwards.
fn near_core(near: Mat4) -> [Vec4; 6] {
    let reach = SHADOW_REACH[0];
    let side = reach * 0.25;
    let margins = [side, side, side, side, 0.0, reach * 0.75];
    let mut planes = view_planes(near);
    for (plane, margin) in planes.iter_mut().zip(margins) {
        plane.w -= margin;
    }
    planes
}

/// Whether all of a draw sits inside the planes.
fn wholly_inside(planes: &[Vec4; 6], draw: &MaterialDraw) -> bool {
    planes
        .iter()
        .all(|plane| plane.truncate().dot(draw.center) + plane.w >= draw.radius)
}

/// Whether any part of a draw can show in a view.
/// Smaller than about one pixel from here: not worth drawing. `pixel` is one
/// pixel's size at one unit away.
fn too_small(draw: &MaterialDraw, eye: Vec3, pixel: f32) -> bool {
    let away = (draw.center - eye).length();
    away > draw.radius && draw.radius < away * pixel * 0.75
}

/// Visible faces that share a material and sit next to each other in the
/// index buffer, joined into one draw call each; nearest runs first.
struct DrawRun {
    binding: usize,
    offset: u32,
    first: u32,
    end: u32,
    near: f32,
}
fn draw_runs(
    draws: &[MaterialDraw],
    visible: &[usize],
    eye: Vec3,
    direction: Vec3,
) -> Vec<DrawRun> {
    let mut order = visible.to_vec();
    order.sort_unstable_by_key(|&index| draws[index].first);
    let mut runs: Vec<DrawRun> = Vec::new();
    for index in order {
        let draw = &draws[index];
        let near = (draw.center - eye).dot(direction) - draw.radius;
        match runs.last_mut() {
            Some(run) if run.binding == draw.binding && run.end == draw.first => {
                run.end += draw.count;
                run.near = run.near.min(near);
            }
            _ => runs.push(DrawRun {
                binding: draw.binding,
                offset: draw.offset,
                first: draw.first,
                end: draw.first + draw.count,
                near,
            }),
        }
    }
    runs.sort_by(|left, right| left.near.total_cmp(&right.near));
    runs
}

/// Side of the blocks the hidden-object check reads depth in, in pixels.
const OCCLUSION_TILE: u32 = 8;
/// Frames between depth readings for the hidden-object check.
const OCCLUSION_EVERY: u32 = 4;
/// How far the camera may move from where a reading was taken (scene units,
/// about 1.5 cm in a world) and still trust it.
const OCCLUSION_STILL: f32 = 0.0005;

/// The farthest depth in each block of an earlier frame, and the view it was
/// drawn from. Seen from the same place, anything nearer than its blocks'
/// farthest depth can't be reached, whichever way the camera turns.
struct Occlusion {
    depths: Vec<f32>,
    tiles: (u32, u32),
    inner: (u32, u32),
    matrix: Mat4,
    eye: Vec3,
    scene: u32,
    /// The frame the depth was drawn in. Older readings are not trusted:
    /// avatars and moving objects may have stepped out of the way since.
    frame: u32,
}
/// Frames a depth reading stays usable.
const OCCLUSION_FRESH: u32 = 12;
impl Occlusion {
    /// Whether the draw sits wholly behind what that frame showed.
    fn hides(&self, draw: &MaterialDraw) -> bool {
        let (width, height) = (self.inner.0 as f32, self.inner.1 as f32);
        let (mut left, mut top, mut right, mut bottom) = (f32::MAX, f32::MAX, f32::MIN, f32::MIN);
        let mut near = f32::MAX;
        for corner in 0..8 {
            let sign = |bit: u32| if corner & bit == 0 { -1.0 } else { 1.0 };
            let point = draw.center + Vec3::new(sign(1), sign(2), sign(4)) * draw.radius;
            let clip = self.matrix * point.extend(1.0);
            if clip.w <= 1e-6 {
                return false;
            }
            let x = (clip.x / clip.w * 0.5 + 0.5) * width;
            let y = (0.5 - clip.y / clip.w * 0.5) * height;
            left = left.min(x);
            right = right.max(x);
            top = top.min(y);
            bottom = bottom.max(y);
            near = near.min(clip.z / clip.w);
        }
        // A pixel of room for the sub-pixel shift. Anything reaching past the
        // edge of that frame may show beyond it, so it stays.
        if left < 1.0 || top < 1.0 || right > width - 1.0 || bottom > height - 1.0 || near <= 0.0 {
            return false;
        }
        let tile = OCCLUSION_TILE as f32;
        let span = |low: f32, high: f32, count: u32| {
            (
                ((low - 1.0) / tile) as u32,
                (((high + 1.0) / tile) as u32).min(count - 1),
            )
        };
        let (x0, x1) = span(left, right, self.tiles.0);
        let (y0, y1) = span(top, bottom, self.tiles.1);
        // Past the map's edge (a frame of another size), or too big to check.
        if x0 > x1 || y0 > y1 || (x1 + 1 - x0) * (y1 + 1 - y0) > 256 {
            return false;
        }
        (y0..=y1).all(|y| {
            (x0..=x1).all(|x| {
                self.depths
                    .get((y * self.tiles.0 + x) as usize)
                    .is_some_and(|&far| far < near)
            })
        })
    }
}

fn in_view(planes: &[glam::Vec4; 6], draw: &MaterialDraw) -> bool {
    planes
        .iter()
        .all(|plane| plane.truncate().dot(draw.center) + plane.w >= -draw.radius)
}

/// Spread-out sub-pixel positions (Halton sequence): eight frames cover a
/// pixel evenly, which is what smooths the edges.
fn halton(mut index: u32, base: u32) -> f32 {
    let (mut result, mut part) = (0.0, 1.0);
    while index > 0 {
        part /= base as f32;
        result += part * (index % base) as f32;
        index /= base;
    }
    result
}

/// Frames blended into a still capture when edges are smoothed.
const STILL_FRAMES: u32 = 8;

/// A fingerprint of a texture's size and pixels, so a texture sent in an
/// earlier capture is found again instead of being sent to the GPU twice.
pub(crate) fn pixel_key(width: u32, height: u32, rgba: &[u8]) -> u64 {
    let mix = |hash: u64, value: u64| {
        (hash ^ value)
            .wrapping_mul(0x9E37_79B9_7F4A_7C15)
            .rotate_left(29)
    };
    let mut hash = mix(
        mix(0x51_7CC1_B727_220A, u64::from(width)),
        u64::from(height),
    );
    // Four lanes side by side, so the processor works on them in parallel.
    let (blocks, rest) = rgba.as_chunks::<32>();
    let mut lanes = [hash, hash ^ 1, hash ^ 2, hash ^ 3];
    for block in blocks {
        let (words, _) = block.as_chunks::<8>();
        for (lane, word) in lanes.iter_mut().zip(words) {
            *lane = mix(*lane, u64::from_le_bytes(*word));
        }
    }
    hash = lanes.into_iter().fold(hash, mix);
    for &byte in rest {
        hash = mix(hash, u64::from(byte));
    }
    mix(hash, rgba.len() as u64)
}

/// Smaller copies of a texture down to one texel, each a 2x2 average of the
/// one before. Distant surfaces sample these: sharper, steadier and faster.
fn mip_chain(width: u32, height: u32, rgba: &[u8]) -> Vec<(u32, u32, Vec<u8>)> {
    let mut levels = Vec::new();
    let (mut w, mut h) = (width, height);
    let mut source = rgba.to_vec();
    while w > 1 || h > 1 {
        let (nw, nh) = ((w / 2).max(1), (h / 2).max(1));
        let mut next = vec![0_u8; (nw * nh * 4) as usize];
        for y in 0..nh {
            for x in 0..nw {
                let at = |sx: u32, sy: u32| ((sy.min(h - 1) * w + sx.min(w - 1)) * 4) as usize;
                let corners = [
                    at(x * 2, y * 2),
                    at(x * 2 + 1, y * 2),
                    at(x * 2, y * 2 + 1),
                    at(x * 2 + 1, y * 2 + 1),
                ];
                for channel in 0..4 {
                    let total: u32 = corners
                        .iter()
                        .map(|&c| u32::from(source[c + channel]))
                        .sum();
                    next[((y * nw + x) * 4) as usize + channel] = ((total + 2) / 4) as u8;
                }
            }
        }
        levels.push((nw, nh, next.clone()));
        source = next;
        (w, h) = (nw, nh);
    }
    levels
}

/// Reflection faces still to redraw: up to two per frame once the camera has
/// moved, so walking around never redraws all six at once.
const PROBE_FACES_PER_FRAME: u32 = 2;
struct Output {
    color: wgpu::Texture,
    depth: wgpu::Texture,
    /// Last frame's depth, copied after smoothing: a place that something
    /// covered then shows nothing of the earlier picture (see `uncovered`).
    depth_before: wgpu::Texture,
    glow: wgpu::Texture,
    /// How far moving things carried each drawn pixel (MOTION_FORMAT).
    motion: wgpu::Texture,
    /// Half-size layers the glow is spread through.
    blur: [wgpu::Texture; 2],
    corner_binding: wgpu::BindGroup,
    /// Glow spread across, spread down, and added on top.
    glow_bindings: [wgpu::BindGroup; 3],
    readback: wgpu::Buffer,
    /// The finished picture at the requested size.
    display: wgpu::Texture,
    /// The steady picture (this frame added to the earlier ones), and its
    /// copy that the next frame starts from. Sharpening, focus, rays and the
    /// vignette go on top of it into `display`, so they are never fed back.
    resolved: wgpu::Texture,
    history: wgpu::Texture,
    /// The scene depth at picture size, packed for the shared picture.
    depth_picture: wgpu::Texture,
    /// The farthest depth per block, and where it is read back to.
    tiles: wgpu::Texture,
    tile_readback: wgpu::Buffer,
    tile_count: (u32, u32),
    tile_pitch: u32,
    present_binding: wgpu::BindGroup,
    /// Reads the steady picture for the finishing touches.
    finish_binding: wgpu::BindGroup,
    width: u32,
    height: u32,
    /// Size the scene is drawn at before scaling to the picture.
    inner: (u32, u32),
    pitch: u32,
}
/// What building a scene needs, copied out so it runs while frames keep
/// drawing the scene on show.
pub(crate) struct Builder {
    device: wgpu::Device,
    queue: wgpu::Queue,
    material_layout: wgpu::BindGroupLayout,
    skin_layout: wgpu::BindGroupLayout,
    sampler: wgpu::Sampler,
    surfaces: HashMap<u64, wgpu::Texture>,
    /// The shared table's layout and room, when the graphics card has one.
    table: Option<(wgpu::BindGroupLayout, u32)>,
    /// Surface textures go to the card block-compressed (see compress.rs).
    compress: bool,
}
/// A scene built and waiting to go on show.
pub(crate) struct Staged {
    mesh: Mesh,
    surfaces: HashMap<u64, wgpu::Texture>,
    reused: usize,
}
impl Builder {
    /// Turns a scene into GPU resources, ready to go on show.
    pub fn build(
        &self,
        vertices: &[Vertex],
        indices: &[u32],
        textures: &[TexturePixels<'_>],
        draws: &[Draw],
    ) -> Result<Staged> {
        let errors = scopes(&self.device);
        let effective_draws = if draws.is_empty() {
            vec![Draw {
                first_index: 0,
                index_count: indices.len() as u32,
                ..Draw::BASE
            }]
        } else {
            draws.to_vec()
        };
        let stride = self
            .device
            .limits()
            .min_uniform_buffer_offset_alignment
            .max(MATERIAL_BYTES as u32) as usize;
        // Faces with the same material and maps share one slot, so the frame
        // can draw neighbouring ones together.
        let mut material_bytes = Vec::new();
        let mut material_draws = Vec::with_capacity(effective_draws.len());
        let mut known: HashMap<(Vec<u8>, [u32; 4]), usize> = HashMap::new();
        let mut pending_bakes = HashMap::new();
        let mut materials_used: Vec<usize> = Vec::new(); // a face that shows each slot
        for (face, draw) in effective_draws.iter().enumerate() {
            let present = |index: u32| u32::from(index != NO_TEXTURE);
            // An all-zero placement (older callers) means "same as the base UV".
            let placement = |m: &[f32]| -> [f32; 6] {
                if m.iter().all(|v| *v == 0.0) {
                    [1.0, 0.0, 0.0, 1.0, 0.0, 0.0]
                } else {
                    [m[0], m[1], m[2], m[3], m[4], m[5]]
                }
            };
            let (n, o, g) = (
                placement(&draw.detail_uv[..6]),
                placement(&draw.detail_uv[6..12]),
                placement(&draw.detail_uv[12..]),
            );
            let block = MaterialUniform {
                flags: [
                    draw.flags,
                    present(draw.normal_texture),
                    present(draw.specular_texture),
                    present(draw.emissive_texture),
                ],
                specular: draw.specular,
                surface: draw.surface,
                emissive: draw.emissive,
                normal_uv: [n[0], n[1], n[2], n[3]],
                specular_uv: [o[0], o[1], o[2], o[3]],
                uv_offset: [n[4], n[5], o[4], o[5]],
                emissive_uv: [g[0], g[1], g[2], g[3]],
                emissive_offset: [g[4], g[5], 0.0, 0.0],
                animation: draw.animation,
            };
            let key = (
                bytemuck::bytes_of(&block).to_vec(),
                [
                    draw.texture_index,
                    draw.normal_texture,
                    draw.specular_texture,
                    draw.emissive_texture,
                ],
            );
            let slot = *known.entry(key).or_insert_with(|| {
                let slot = materials_used.len();
                materials_used.push(face);
                if draw.flags & crate::BAKE_PENDING != 0 {
                    pending_bakes.insert(
                        slot,
                        ((slot * stride) as u64, draw.flags & !crate::BAKE_PENDING),
                    );
                }
                material_bytes.resize((slot + 1) * stride, 0);
                material_bytes[slot * stride..slot * stride + MATERIAL_BYTES as usize]
                    .copy_from_slice(bytemuck::bytes_of(&block));
                slot
            });
            let mut low = Vec3::splat(f32::MAX);
            let mut high = Vec3::splat(-f32::MAX);
            let mut span = (u32::MAX, 0);
            for &index in
                &indices[draw.first_index as usize..(draw.first_index + draw.index_count) as usize]
            {
                let position = Vec3::from_array(vertices[index as usize].position);
                low = low.min(position);
                high = high.max(position);
                span = (span.0.min(index), span.1.max(index));
            }
            material_draws.push(MaterialDraw {
                first: draw.first_index,
                count: draw.index_count,
                binding: slot,
                offset: (slot * stride) as u32,
                flags: draw.flags,
                glows: draw.emissive[3] > 0.0,
                center: (low + high) * 0.5,
                radius: (high - low).length() * 0.5,
                span,
            });
        }
        let materials = self
            .device
            .create_buffer_init(&wgpu::util::BufferInitDescriptor {
                label: Some("Aelo material parameters"),
                contents: &material_bytes,
                usage: wgpu::BufferUsages::UNIFORM | wgpu::BufferUsages::COPY_DST,
            });
        // Stand-ins for missing maps: white (the material's own values apply
        // evenly) and a flat normal.
        let white = [255_u8; 4];
        let flat = [128_u8, 128, 255, 255];
        let fallback = |rgba| TexturePixels {
            width: 1,
            height: 1,
            rgba,
        };
        let stand_ins = [fallback(&white), fallback(&flat)];
        let all: Vec<&TexturePixels<'_>> = textures.iter().chain(stand_ins.iter()).collect();
        let keys: Vec<u64> = all
            .iter()
            .map(|texture| pixel_key(texture.width, texture.height, texture.rgba))
            .collect();
        // Normal maps stay plain pixels: blocks bend their directions.
        let bumps: std::collections::HashSet<u64> = effective_draws
            .iter()
            .filter(|draw| draw.normal_texture != NO_TEXTURE)
            .filter_map(|draw| keys.get(draw.normal_texture as usize).copied())
            .collect();
        // Textures not on the card yet, each once, made on every core.
        let mut seen = std::collections::HashSet::new();
        let wanted: Vec<usize> = (0..all.len())
            .filter(|&i| !self.surfaces.contains_key(&keys[i]) && seen.insert(keys[i]))
            .collect();
        let jobs: Vec<(&TexturePixels<'_>, bool)> = wanted
            .iter()
            .map(|&i| (all[i], bumps.contains(&keys[i])))
            .collect();
        let mut fresh: HashMap<u64, wgpu::Texture> = wanted
            .iter()
            .map(|&i| keys[i])
            .zip(self.make_textures(&jobs))
            .collect();
        let mut gpu_textures = Vec::with_capacity(all.len());
        let mut views = Vec::with_capacity(all.len());
        let mut surfaces = HashMap::with_capacity(all.len());
        let mut reused = 0;
        for &key in &keys {
            let resource =
                if let Some(known) = self.surfaces.get(&key).or_else(|| surfaces.get(&key)) {
                    reused += 1;
                    wgpu::Texture::clone(known)
                } else {
                    fresh
                        .remove(&key)
                        .ok_or_else(|| invalid("A surface texture was not made"))?
                };
            views.push(resource.create_view(&Default::default()));
            surfaces.insert(key, resource.clone());
            gpu_textures.push(resource);
        }
        let (white_view, flat_view) = (textures.len(), textures.len() + 1);
        let pick = |index: u32, missing: usize| {
            if index == NO_TEXTURE {
                missing
            } else {
                index as usize
            }
        };
        let slot_maps: Vec<[usize; 4]> = materials_used
            .iter()
            .map(|&face| {
                let draw = &effective_draws[face];
                [
                    pick(draw.texture_index, white_view),
                    pick(draw.normal_texture, flat_view),
                    pick(draw.specular_texture, white_view),
                    pick(draw.emissive_texture, white_view),
                ]
            })
            .collect();
        let mut bindings = Vec::with_capacity(slot_maps.len());
        for maps in &slot_maps {
            bindings.push(material_binding(
                &self.device,
                &self.material_layout,
                &self.sampler,
                &materials,
                &views,
                maps,
            ));
        }
        // Faces sharing a slot sit next to each other in the index buffer.
        let mut by_slot: Vec<usize> = (0..material_draws.len()).collect();
        by_slot.sort_by_key(|&face| material_draws[face].binding);
        let mut grouped = Vec::with_capacity(indices.len());
        for face in by_slot {
            let draw: &mut MaterialDraw = &mut material_draws[face];
            let start = grouped.len() as u32;
            grouped.extend_from_slice(
                &indices[draw.first as usize..(draw.first + draw.count) as usize],
            );
            draw.first = start;
        }
        // The shared table: the same materials and maps in one binding, and
        // every face that is not see-through as a piece the graphics card
        // picks from, solid ones first, then cut-out ones.
        let table = match &self.table {
            Some((layout, room)) if views.len() <= *room as usize => {
                let listed: Vec<Listed> = slot_maps
                    .iter()
                    .enumerate()
                    .map(|(slot, maps)| Listed {
                        values: bytemuck::pod_read_unaligned(
                            &material_bytes[slot * stride..][..MATERIAL_BYTES as usize],
                        ),
                        maps: maps.map(|map| map as u32),
                    })
                    .collect();
                let listed_buffer =
                    self.device
                        .create_buffer_init(&wgpu::util::BufferInitDescriptor {
                            label: Some("Aelo material table"),
                            contents: bytemuck::cast_slice(&listed),
                            usage: wgpu::BufferUsages::STORAGE | wgpu::BufferUsages::COPY_DST,
                        });
                let binding =
                    table_binding(&self.device, layout, &self.sampler, &listed_buffer, &views);
                let mut order: Vec<usize> = (0..material_draws.len())
                    .filter(|&face| material_draws[face].flags & ALPHA_BLEND == 0)
                    .collect();
                order.sort_by_key(|&face| {
                    let draw = &material_draws[face];
                    (draw.flags & ALPHA_MASK != 0, draw.first)
                });
                let solid = order
                    .iter()
                    .filter(|&&face| material_draws[face].flags & ALPHA_MASK == 0)
                    .count() as u32;
                let pieces: Vec<Piece> = order
                    .iter()
                    .map(|&face| {
                        let draw = &material_draws[face];
                        Piece {
                            sphere: [draw.center.x, draw.center.y, draw.center.z, draw.radius],
                            first: draw.first,
                            count: draw.count,
                            slot: draw.binding as u32,
                            kind: if draw.flags & WATER != 0 {
                                PIECE_WATER
                            } else {
                                0
                            },
                        }
                    })
                    .collect();
                let padded = if pieces.is_empty() {
                    vec![Piece::zeroed()]
                } else {
                    pieces.clone()
                };
                let piece_buffer =
                    self.device
                        .create_buffer_init(&wgpu::util::BufferInitDescriptor {
                            label: Some("Aelo faces to pick from"),
                            contents: bytemuck::cast_slice(&padded),
                            usage: wgpu::BufferUsages::STORAGE | wgpu::BufferUsages::COPY_DST,
                        });
                let args = self.device.create_buffer(&wgpu::BufferDescriptor {
                    label: Some("Aelo draw lists"),
                    size: PICK_VIEWS as u64 * pieces.len().max(1) as u64 * ARGS_BYTES,
                    usage: wgpu::BufferUsages::STORAGE | wgpu::BufferUsages::INDIRECT,
                    mapped_at_creation: false,
                });
                Some(MeshTable {
                    binding,
                    listed: listed_buffer,
                    opaque: pieces.len() as u32,
                    pieces,
                    piece_buffer,
                    order,
                    args,
                    solid,
                    sorted_at: None,
                })
            }
            _ => None,
        };
        let influences = vec![Influence::zeroed(); vertices.len()];
        let identity = Mat4::IDENTITY.to_cols_array();
        let (skin_binding, skin_buffers) = self.skin_binding(
            &influences,
            &[GpuBone {
                transform: identity,
                normal: identity,
            }],
        );
        let candidate = Mesh {
            vertices: self
                .device
                .create_buffer_init(&wgpu::util::BufferInitDescriptor {
                    label: Some("Aelo scene vertices"),
                    contents: bytemuck::cast_slice(vertices),
                    usage: wgpu::BufferUsages::VERTEX,
                }),
            indices: self
                .device
                .create_buffer_init(&wgpu::util::BufferInitDescriptor {
                    label: Some("Aelo scene indices"),
                    contents: bytemuck::cast_slice(&grouped),
                    usage: wgpu::BufferUsages::INDEX,
                }),
            draws: material_draws,
            bindings,
            _textures: gpu_textures,
            _materials: materials,
            views,
            slot_maps,
            pending_bakes,
            keys,
            skin_binding,
            _skin_buffers: skin_buffers,
            posed: false,
            positions: vertices
                .iter()
                .map(|v| Vec3::from_array(v.position))
                .collect(),
            influences,
            bone_count: 1,
            reaches: None,
            bends: Vec::new(),
            quiet: Vec::new(),
            pose: Vec::new(),
            table,
        };
        finish_scopes(errors)?;
        Ok(Staged {
            mesh: candidate,
            surfaces,
            reused,
        })
    }

    /// Makes the listed textures (pixels, and whether to keep them plain) on
    /// every core at once, in order. Errors go to each thread's own scopes.
    pub(crate) fn make_textures(&self, jobs: &[(&TexturePixels<'_>, bool)]) -> Vec<wgpu::Texture> {
        let threads = std::thread::available_parallelism()
            .map_or(4, |count| count.get())
            .clamp(1, 8)
            .min(jobs.len());
        if threads <= 1 {
            return jobs
                .iter()
                .map(|(texture, plain)| self.surface_texture(texture, *plain))
                .collect();
        }
        let next = std::sync::atomic::AtomicUsize::new(0);
        let mut made: Vec<(usize, wgpu::Texture)> = std::thread::scope(|scope| {
            let workers: Vec<_> = (0..threads)
                .map(|_| {
                    scope.spawn(|| {
                        let mut mine = Vec::new();
                        loop {
                            let at = next.fetch_add(1, std::sync::atomic::Ordering::Relaxed);
                            let Some((texture, plain)) = jobs.get(at) else { break };
                            mine.push((at, self.surface_texture(texture, *plain)));
                        }
                        mine
                    })
                })
                .collect();
            workers
                .into_iter()
                .flat_map(|worker| worker.join().unwrap_or_else(|panic| std::panic::resume_unwind(panic)))
                .collect()
        });
        made.sort_by_key(|(at, _)| *at);
        made.into_iter().map(|(_, texture)| texture).collect()
    }

    /// Sends one surface texture to the GPU with its chain of smaller copies:
    /// block-compressed where the card can and the size allows (sides in
    /// whole blocks), plain otherwise or when `plain` (normal maps).
    fn surface_texture(&self, texture: &TexturePixels<'_>, plain: bool) -> wgpu::Texture {
        let blocks = |w: u32, h: u32| w >= 4 && h >= 4 && w % 4 == 0 && h % 4 == 0;
        if self.compress && !plain && blocks(texture.width, texture.height) {
            return self.compressed_texture(texture, blocks);
        }
        let levels = mip_chain(texture.width, texture.height, texture.rgba);
        let resource = self.device.create_texture(&wgpu::TextureDescriptor {
            label: Some("Aelo surface albedo"),
            size: wgpu::Extent3d {
                width: texture.width,
                height: texture.height,
                depth_or_array_layers: 1,
            },
            mip_level_count: levels.len() as u32 + 1,
            sample_count: 1,
            dimension: wgpu::TextureDimension::D2,
            // Linear storage; the shader decodes colour maps itself, so
            // one upload serves as base, normal or specular map.
            format: wgpu::TextureFormat::Rgba8Unorm,
            usage: wgpu::TextureUsages::TEXTURE_BINDING | wgpu::TextureUsages::COPY_DST,
            view_formats: &[],
        });
        let full = (texture.width, texture.height, texture.rgba);
        for (level, (width, height, pixels)) in std::iter::once(full)
            .chain(levels.iter().map(|(w, h, p)| (*w, *h, p.as_slice())))
            .enumerate()
        {
            self.queue.write_texture(
                wgpu::TexelCopyTextureInfo {
                    texture: &resource,
                    mip_level: level as u32,
                    origin: wgpu::Origin3d::ZERO,
                    aspect: wgpu::TextureAspect::All,
                },
                pixels,
                wgpu::TexelCopyBufferLayout {
                    offset: 0,
                    bytes_per_row: Some(width * 4),
                    rows_per_image: Some(height),
                },
                wgpu::Extent3d {
                    width,
                    height,
                    depth_or_array_layers: 1,
                },
            );
        }
        resource
    }

    /// BC1 for solid textures, BC3 with alpha. Smaller copies stop once a
    /// side is no longer whole blocks; distant surfaces use the last one.
    fn compressed_texture(
        &self,
        texture: &TexturePixels<'_>,
        blocks: impl Fn(u32, u32) -> bool,
    ) -> wgpu::Texture {
        let alpha = crate::compress::has_alpha(texture.rgba);
        let full = (texture.width, texture.height, texture.rgba.to_vec());
        let levels: Vec<(u32, u32, Vec<u8>)> = std::iter::once(full)
            .chain(mip_chain(texture.width, texture.height, texture.rgba))
            .take_while(|(w, h, _)| blocks(*w, *h))
            .collect();
        let resource = self.device.create_texture(&wgpu::TextureDescriptor {
            label: Some("Aelo surface albedo (compressed)"),
            size: wgpu::Extent3d {
                width: texture.width,
                height: texture.height,
                depth_or_array_layers: 1,
            },
            mip_level_count: levels.len() as u32,
            sample_count: 1,
            dimension: wgpu::TextureDimension::D2,
            format: if alpha {
                wgpu::TextureFormat::Bc3RgbaUnorm
            } else {
                wgpu::TextureFormat::Bc1RgbaUnorm
            },
            usage: wgpu::TextureUsages::TEXTURE_BINDING | wgpu::TextureUsages::COPY_DST,
            view_formats: &[],
        });
        let block_bytes = if alpha { 16 } else { 8 };
        for (level, (width, height, pixels)) in levels.iter().enumerate() {
            let packed = crate::compress::encode(*width, *height, pixels, alpha);
            self.queue.write_texture(
                wgpu::TexelCopyTextureInfo {
                    texture: &resource,
                    mip_level: level as u32,
                    origin: wgpu::Origin3d::ZERO,
                    aspect: wgpu::TextureAspect::All,
                },
                &packed,
                wgpu::TexelCopyBufferLayout {
                    offset: 0,
                    bytes_per_row: Some(width / 4 * block_bytes),
                    rows_per_image: Some(height / 4),
                },
                wgpu::Extent3d {
                    width: *width,
                    height: *height,
                    depth_or_array_layers: 1,
                },
            );
        }
        resource
    }

    fn skin_binding(
        &self,
        influences: &[Influence],
        bones: &[GpuBone],
    ) -> (wgpu::BindGroup, [wgpu::Buffer; 3]) {
        make_skin_binding(&self.device, &self.skin_layout, influences, bones)
    }
}

/// One material's maps and values, as faces bind them one at a time.
fn material_binding(
    device: &wgpu::Device,
    layout: &wgpu::BindGroupLayout,
    sampler: &wgpu::Sampler,
    materials: &wgpu::Buffer,
    views: &[wgpu::TextureView],
    maps: &[usize; 4],
) -> wgpu::BindGroup {
    device.create_bind_group(&wgpu::BindGroupDescriptor {
        label: Some("Aelo surface binding"),
        layout,
        entries: &[
            wgpu::BindGroupEntry {
                binding: 0,
                resource: wgpu::BindingResource::TextureView(&views[maps[0]]),
            },
            wgpu::BindGroupEntry {
                binding: 1,
                resource: wgpu::BindingResource::Sampler(sampler),
            },
            wgpu::BindGroupEntry {
                binding: 2,
                resource: wgpu::BindingResource::Buffer(wgpu::BufferBinding {
                    buffer: materials,
                    offset: 0,
                    size: wgpu::BufferSize::new(MATERIAL_BYTES),
                }),
            },
            wgpu::BindGroupEntry {
                binding: 3,
                resource: wgpu::BindingResource::TextureView(&views[maps[1]]),
            },
            wgpu::BindGroupEntry {
                binding: 4,
                resource: wgpu::BindingResource::TextureView(&views[maps[2]]),
            },
            wgpu::BindGroupEntry {
                binding: 5,
                resource: wgpu::BindingResource::TextureView(&views[maps[3]]),
            },
        ],
    })
}

/// Every texture of the scene in one binding, with the material list.
fn table_binding(
    device: &wgpu::Device,
    layout: &wgpu::BindGroupLayout,
    sampler: &wgpu::Sampler,
    listed: &wgpu::Buffer,
    views: &[wgpu::TextureView],
) -> wgpu::BindGroup {
    let view_list: Vec<&wgpu::TextureView> = views.iter().collect();
    device.create_bind_group(&wgpu::BindGroupDescriptor {
        label: Some("Aelo shared table"),
        layout,
        entries: &[
            wgpu::BindGroupEntry {
                binding: 0,
                resource: wgpu::BindingResource::TextureViewArray(&view_list),
            },
            wgpu::BindGroupEntry {
                binding: 1,
                resource: wgpu::BindingResource::Sampler(sampler),
            },
            wgpu::BindGroupEntry {
                binding: 2,
                resource: listed.as_entire_binding(),
            },
        ],
    })
}
fn make_skin_binding(
    device: &wgpu::Device,
    layout: &wgpu::BindGroupLayout,
    influences: &[Influence],
    bones: &[GpuBone],
) -> (wgpu::BindGroup, [wgpu::Buffer; 3]) {
    let make = |label, bytes| {
        device.create_buffer_init(&wgpu::util::BufferInitDescriptor {
            label: Some(label),
            contents: bytes,
            usage: wgpu::BufferUsages::STORAGE
                | wgpu::BufferUsages::COPY_DST
                | wgpu::BufferUsages::COPY_SRC,
        })
    };
    let buffers = [
        make("Aelo bone transforms", bytemuck::cast_slice(bones)),
        make("Aelo vertex influences", bytemuck::cast_slice(influences)),
        make("Aelo earlier bone transforms", bytemuck::cast_slice(bones)),
    ];
    let binding = device.create_bind_group(&wgpu::BindGroupDescriptor {
        label: Some("Aelo current pose"),
        layout,
        entries: &[
            wgpu::BindGroupEntry {
                binding: 0,
                resource: buffers[0].as_entire_binding(),
            },
            wgpu::BindGroupEntry {
                binding: 1,
                resource: buffers[1].as_entire_binding(),
            },
            wgpu::BindGroupEntry {
                binding: 2,
                resource: buffers[2].as_entire_binding(),
            },
        ],
    });
    (binding, buffers)
}

pub struct Renderer {
    pub adapter_name: String,
    device: wgpu::Device,
    queue: wgpu::Queue,
    pipeline: wgpu::RenderPipeline,
    transparent_pipeline: wgpu::RenderPipeline,
    /// See-through avatar layers (what bends with a skeleton): drawn after
    /// their own depth (`cover_pipeline`), where it or nothing nearer is, so
    /// the front of a hoodie hides its back and the body under it, as in
    /// Second Life.
    layered_pipeline: wgpu::RenderPipeline,
    /// See-through surfaces drawn once more after blending, writing depth and
    /// motion where they are mostly solid (`fragment_cover`), so smoothing
    /// follows a see-through hoodie or hair, not what is behind it.
    cover_pipeline: wgpu::RenderPipeline,
    sky_pipeline: wgpu::RenderPipeline,
    skin_layout: wgpu::BindGroupLayout,
    pub environment: Environment,
    material_layout: wgpu::BindGroupLayout,
    sampler: wgpu::Sampler,
    camera: wgpu::Buffer,
    camera_binding: wgpu::BindGroup,
    shadow_pipeline: wgpu::RenderPipeline,
    /// Depth only, for solid casters: no material, so neighbouring ones
    /// draw together in one call.
    shadow_solid_pipeline: wgpu::RenderPipeline,
    shadow_camera_binding: wgpu::BindGroup,
    /// The near and far shadow layers, drawn one at a time.
    shadow_layers: [wgpu::TextureView; 2],
    _shadow_map: wgpu::Texture,
    /// The shadows of everything that never moves, per layer: kept while the
    /// sun view holds, and copied under the shadows of what bends each pose.
    shadow_still: wgpu::Texture,
    shadow_still_layers: [wgpu::TextureView; 2],
    /// A new pose arrived since the shadows were last drawn.
    shadow_moved: bool,
    corner_pipeline: wgpu::RenderPipeline,
    corner_layout: wgpu::BindGroupLayout,
    glow_layout: wgpu::BindGroupLayout,
    glow_across: wgpu::RenderPipeline,
    glow_down: wgpu::RenderPipeline,
    glow_add: wgpu::RenderPipeline,
    post_sampler: wgpu::Sampler,
    present_layout: wgpu::BindGroupLayout,
    /// Adds this frame to the earlier ones (edge smoothing).
    resolve_pipeline: wgpu::RenderPipeline,
    present_pipeline: wgpu::RenderPipeline,
    pack_depth_pipeline: wgpu::RenderPipeline,
    farthest_pipeline: wgpu::RenderPipeline,
    /// The latest depth blocks for skipping hidden objects, one on its way
    /// back (state, view, eye, scene), and a count of scenes put on show.
    occlusion: Option<Occlusion>,
    occlusion_reading: Option<(
        std::sync::Arc<std::sync::atomic::AtomicU8>,
        Mat4,
        Vec3,
        u32,
        u32,
    )>,
    scene_number: u32,
    /// When the renderer started, the clock for texture animation.
    started: std::time::Instant,
    /// Frames drawn, for the sub-pixel pattern.
    frame_index: u32,
    /// Frames blended since the picture last started fresh; 0 means no history.
    blended: u32,
    /// The last frame's unshifted view.
    previous_view: Option<Mat4>,
    /// Near and far clip of the depth in `Output::depth_before`, while it
    /// holds last frame's depth at this drawing size.
    depth_before: Option<(f32, f32)>,
    probe_map: wgpu::Texture,
    probe_depth: wgpu::Texture,
    probe_glow: wgpu::Texture,
    probe_cameras: Vec<wgpu::Buffer>,
    /// One camera binding per cube face, each reading an empty cube so the
    /// view being drawn is never read at the same time.
    probe_bindings: Vec<wgpu::BindGroup>,
    probe_pipeline: wgpu::RenderPipeline,
    probe_transparent_pipeline: wgpu::RenderPipeline,
    probe_sky_pipeline: wgpu::RenderPipeline,
    probe_shrink: wgpu::RenderPipeline,
    /// Where the current reflection view was drawn from, if it is current.
    probe_eye: Option<Vec3>,
    /// Surface textures of the scene on show, by pixel fingerprint. A new
    /// capture reuses these instead of sending the same pixels again.
    surfaces: HashMap<u64, wgpu::Texture>,
    /// Surface textures go to the card block-compressed (see compress.rs).
    compress: bool,
    /// Textures the last upload found already on the GPU.
    reused_textures: usize,
    /// A scene built in the background, waiting for `swap`.
    staged: Option<Staged>,
    /// A brightness reading of a shared frame on its way back from the GPU:
    /// 0 waiting, 1 ready, 2 failed. Shared frames never wait for it.
    reading: Option<std::sync::Arc<std::sync::atomic::AtomicU8>>,
    /// Times each stage of a frame on the graphics card, where it can.
    timer: Option<GpuTimer>,
    /// The frame size that reading was taken at.
    reading_size: (u32, u32),
    /// The shared picture has been handed a frame, so OpenGL may have read it
    /// and signalled. A new picture's first frame never waits.
    share_used: bool,
    /// Reflection faces (one bit each) still showing an older camera place.
    probe_pending: u32,
    /// The sun views the near and far shadow layers were last drawn for;
    /// cleared when anything in the scene moves, so a still scene reuses them.
    shadow_key: [Option<[f32; 16]>; 2],
    mesh: Option<Mesh>,
    output: Option<Output>,
    /// Exposure learned from earlier frames of this scene.
    adapted: Option<f32>,
    /// The picture handed to OpenGL, when the caller asked for one.
    share: Option<share::Share>,
    /// Drawing from a shared table, when the graphics card can.
    table: Option<Table>,
    /// Scenes draw from their shared table (tests compare both ways).
    table_on: bool,
    /// The picture each projector light throws, one layer per light.
    projector_maps: wgpu::Texture,
    /// What each layer holds: the scene it came from and its texture.
    projector_held: [Option<(u32, u32)>; MAX_LIGHTS],
    /// Each held picture's width over its height.
    projector_aspect: [f32; MAX_LIGHTS],
    projector_copy: wgpu::RenderPipeline,
    /// Clamped at the edges, for particle and projector pictures.
    picture_sampler: wgpu::Sampler,
    /// Particles for the next frames (see `set_particles`).
    particles: Vec<Particle>,
    ribbons: Vec<crate::Ribbon>,
    /// Covering, then adding particles.
    particle_pipelines: [wgpu::RenderPipeline; 2],
    particle_layout: wgpu::BindGroupLayout,
    particle_dot: wgpu::Texture,
    /// Particle picture bindings by scene texture, for scene `particle_scene`.
    particle_bindings: HashMap<u32, wgpu::BindGroup>,
    particle_scene: u32,
    /// This frame's particle corners, grown as needed.
    particle_corners: Option<wgpu::Buffer>,
    particle_indices: wgpu::Buffer,
    /// This frame's particles, in runs that share a picture.
    particle_runs: Vec<ParticleRun>,
}

fn scopes(device: &wgpu::Device) -> [wgpu::ErrorScopeGuard; 3] {
    [
        device.push_error_scope(wgpu::ErrorFilter::OutOfMemory),
        device.push_error_scope(wgpu::ErrorFilter::Internal),
        device.push_error_scope(wgpu::ErrorFilter::Validation),
    ]
}
fn finish_scopes(guards: [wgpu::ErrorScopeGuard; 3]) -> Result<()> {
    let mut failure = None;
    for guard in guards.into_iter().rev() {
        if let Some(error) = pollster::block_on(guard.pop()) {
            failure = Some(gpu_error(error));
        }
    }
    failure.map_or(Ok(()), Err)
}

/// On Windows with Vulkan, opens the device with the extra extension needed
/// to hand pictures to OpenGL. Anything else (or any failure) returns None,
/// and the normal device is used instead.
#[cfg(windows)]
fn sharing_device(
    adapter: &wgpu::Adapter,
    descriptor: &wgpu::DeviceDescriptor,
) -> Option<(wgpu::Device, wgpu::Queue)> {
    use wgpu::hal::api::Vulkan;
    let extension = share::extra_extension();
    // SAFETY: the hal adapter is only used while this guard is held.
    let hal = unsafe { adapter.as_hal::<Vulkan>() }?;
    if !hal
        .physical_device_capabilities()
        .supports_extension(extension)
    {
        return None;
    }
    // SAFETY: the features and limits match the descriptor handed to wgpu,
    // and the callback only adds an extension the device supports.
    let open = unsafe {
        hal.open_with_callback(
            descriptor.required_features,
            &descriptor.required_limits,
            &descriptor.memory_hints,
            Some(Box::new(
                move |args: wgpu::hal::vulkan::CreateDeviceCallbackArgs| {
                    args.extensions.push(extension);
                },
            )),
        )
    }
    .ok()?;
    drop(hal);
    // SAFETY: the device was just opened from this adapter.
    unsafe { adapter.create_device_from_hal::<Vulkan>(open, descriptor) }.ok()
}

#[cfg(not(windows))]
fn sharing_device(
    _: &wgpu::Adapter,
    _: &wgpu::DeviceDescriptor,
) -> Option<(wgpu::Device, wgpu::Queue)> {
    None
}

impl Renderer {
    pub fn new(backend: u32) -> Result<Self> {
        let backends = match backend {
            0 => wgpu::Backends::VULKAN | wgpu::Backends::DX12 | wgpu::Backends::METAL,
            1 => wgpu::Backends::VULKAN,
            2 => wgpu::Backends::DX12,
            3 => wgpu::Backends::METAL,
            _ => return Err(invalid("Unknown graphics backend")),
        };
        if (backends & wgpu::Instance::enabled_backend_features()).is_empty() {
            return Err(gpu_error(
                "Requested native backend is not available on this platform",
            ));
        }
        let mut instance_options = wgpu::InstanceDescriptor::new_without_display_handle();
        instance_options.backends = backends;
        let instance = wgpu::Instance::new(instance_options);
        let adapter = pollster::block_on(instance.request_adapter(&wgpu::RequestAdapterOptions {
            power_preference: wgpu::PowerPreference::HighPerformance,
            force_fallback_adapter: false,
            compatible_surface: None,
            ..Default::default()
        }))
        .map_err(gpu_error)?;
        let info = adapter.get_info();
        if info.device_type == wgpu::DeviceType::Cpu {
            return Err(gpu_error(
                "Software adapters are excluded from the renderer experiment",
            ));
        }
        // Full-screen main views need big pictures: take what the card offers.
        let mut limits = wgpu::Limits::downlevel_defaults();
        limits.max_texture_dimension_2d = adapter
            .limits()
            .max_texture_dimension_2d
            .clamp(2048, crate::MAX_EXTENT);
        // Whole-region scenes need big vertex and index buffers.
        let offered = adapter.limits();
        limits.max_buffer_size = offered.max_buffer_size.max(limits.max_buffer_size);
        limits.max_storage_buffer_binding_size = offered
            .max_storage_buffer_binding_size
            .max(limits.max_storage_buffer_binding_size);
        // A shared table for the whole scene needs a few extra abilities;
        // without them (or with AELO_RENDER_TABLE=0) faces draw one at a time.
        let room = offered
            .max_binding_array_elements_per_shader_stage
            .min(TABLE_ROOM);
        let table_ready = adapter.features().contains(TABLE_FEATURES)
            && room >= 256
            && adapter.get_downlevel_capabilities().flags.contains(
                wgpu::DownlevelFlags::COMPUTE_SHADERS | wgpu::DownlevelFlags::INDIRECT_EXECUTION,
            )
            && std::env::var("AELO_RENDER_TABLE").as_deref() != Ok("0");
        if table_ready {
            limits.max_binding_array_elements_per_shader_stage = room;
        }
        // Frame timing for the speed readout, where the card offers it.
        let timed = adapter.features().contains(TIMER_FEATURES);
        // Block-compressed textures, where the card reads them (nearly all
        // desktop cards); AELO_RENDER_COMPRESS=0 sends plain pixels.
        let compress = adapter
            .features()
            .contains(wgpu::Features::TEXTURE_COMPRESSION_BC)
            && std::env::var("AELO_RENDER_COMPRESS").as_deref() != Ok("0");
        let descriptor = wgpu::DeviceDescriptor {
            label: Some("Aelo experimental renderer"),
            required_features: if table_ready {
                TABLE_FEATURES
            } else {
                wgpu::Features::empty()
            } | if timed {
                TIMER_FEATURES
            } else {
                wgpu::Features::empty()
            } | if compress {
                wgpu::Features::TEXTURE_COMPRESSION_BC
            } else {
                wgpu::Features::empty()
            },
            required_limits: limits,
            memory_hints: wgpu::MemoryHints::MemoryUsage,
            ..Default::default()
        };
        let (device, queue) = match sharing_device(&adapter, &descriptor) {
            Some(pair) => pair,
            None => pollster::block_on(adapter.request_device(&descriptor)).map_err(gpu_error)?,
        };
        let errors = scopes(&device);
        let camera = device.create_buffer(&wgpu::BufferDescriptor {
            label: Some("Aelo camera"),
            size: CAMERA_BYTES,
            usage: wgpu::BufferUsages::UNIFORM | wgpu::BufferUsages::COPY_DST,
            mapped_at_creation: false,
        });
        let camera_entry = wgpu::BindGroupLayoutEntry {
            binding: 0,
            visibility: wgpu::ShaderStages::VERTEX_FRAGMENT,
            ty: wgpu::BindingType::Buffer {
                ty: wgpu::BufferBindingType::Uniform,
                has_dynamic_offset: false,
                min_binding_size: wgpu::BufferSize::new(CAMERA_BYTES),
            },
            count: None,
        };
        let depth_entry = |binding| wgpu::BindGroupLayoutEntry {
            binding,
            visibility: wgpu::ShaderStages::FRAGMENT,
            ty: wgpu::BindingType::Texture {
                sample_type: wgpu::TextureSampleType::Depth,
                view_dimension: wgpu::TextureViewDimension::D2,
                multisampled: false,
            },
            count: None,
        };
        let binding_layout = device.create_bind_group_layout(&wgpu::BindGroupLayoutDescriptor {
            label: Some("Aelo camera layout"),
            entries: &[
                camera_entry,
                // Both shadow layers, one per array layer.
                wgpu::BindGroupLayoutEntry {
                    binding: 1,
                    visibility: wgpu::ShaderStages::FRAGMENT,
                    ty: wgpu::BindingType::Texture {
                        sample_type: wgpu::TextureSampleType::Depth,
                        view_dimension: wgpu::TextureViewDimension::D2Array,
                        multisampled: false,
                    },
                    count: None,
                },
                wgpu::BindGroupLayoutEntry {
                    binding: 2,
                    visibility: wgpu::ShaderStages::FRAGMENT,
                    ty: wgpu::BindingType::Sampler(wgpu::SamplerBindingType::Comparison),
                    count: None,
                },
                wgpu::BindGroupLayoutEntry {
                    binding: 3,
                    visibility: wgpu::ShaderStages::FRAGMENT,
                    ty: wgpu::BindingType::Texture {
                        sample_type: wgpu::TextureSampleType::Float { filterable: true },
                        view_dimension: wgpu::TextureViewDimension::Cube,
                        multisampled: false,
                    },
                    count: None,
                },
                wgpu::BindGroupLayoutEntry {
                    binding: 4,
                    visibility: wgpu::ShaderStages::FRAGMENT,
                    ty: wgpu::BindingType::Sampler(wgpu::SamplerBindingType::Filtering),
                    count: None,
                },
                // Projector pictures, one layer per light.
                wgpu::BindGroupLayoutEntry {
                    binding: 5,
                    visibility: wgpu::ShaderStages::FRAGMENT,
                    ty: wgpu::BindingType::Texture {
                        sample_type: wgpu::TextureSampleType::Float { filterable: true },
                        view_dimension: wgpu::TextureViewDimension::D2Array,
                        multisampled: false,
                    },
                    count: None,
                },
            ],
        });
        // The shadow pass draws into the shadow map, so its camera binding
        // must not also read it.
        let shadow_camera_layout =
            device.create_bind_group_layout(&wgpu::BindGroupLayoutDescriptor {
                label: Some("Aelo shadow camera layout"),
                entries: &[camera_entry],
            });
        let shadow_map = device.create_texture(&wgpu::TextureDescriptor {
            label: Some("Aelo shadow map"),
            size: wgpu::Extent3d {
                width: SHADOW_SIZE,
                height: SHADOW_SIZE,
                depth_or_array_layers: 2,
            },
            mip_level_count: 1,
            sample_count: 1,
            dimension: wgpu::TextureDimension::D2,
            format: wgpu::TextureFormat::Depth32Float,
            usage: wgpu::TextureUsages::RENDER_ATTACHMENT
                | wgpu::TextureUsages::TEXTURE_BINDING
                | wgpu::TextureUsages::COPY_DST,
            view_formats: &[],
        });
        let shadow_still = device.create_texture(&wgpu::TextureDescriptor {
            label: Some("Aelo still shadows"),
            size: wgpu::Extent3d {
                width: SHADOW_SIZE,
                height: SHADOW_SIZE,
                depth_or_array_layers: 2,
            },
            mip_level_count: 1,
            sample_count: 1,
            dimension: wgpu::TextureDimension::D2,
            format: wgpu::TextureFormat::Depth32Float,
            usage: wgpu::TextureUsages::RENDER_ATTACHMENT | wgpu::TextureUsages::COPY_SRC,
            view_formats: &[],
        });
        let shadow_still_layers = [0, 1].map(|layer| {
            shadow_still.create_view(&wgpu::TextureViewDescriptor {
                dimension: Some(wgpu::TextureViewDimension::D2),
                base_array_layer: layer,
                array_layer_count: Some(1),
                ..Default::default()
            })
        });
        let shadow_view = shadow_map.create_view(&wgpu::TextureViewDescriptor {
            dimension: Some(wgpu::TextureViewDimension::D2Array),
            ..Default::default()
        });
        let shadow_layers = [0, 1].map(|layer| {
            shadow_map.create_view(&wgpu::TextureViewDescriptor {
                dimension: Some(wgpu::TextureViewDimension::D2),
                base_array_layer: layer,
                array_layer_count: Some(1),
                ..Default::default()
            })
        });
        let shadow_sampler = device.create_sampler(&wgpu::SamplerDescriptor {
            label: Some("Aelo shadow sampler"),
            mag_filter: wgpu::FilterMode::Linear,
            min_filter: wgpu::FilterMode::Linear,
            compare: Some(wgpu::CompareFunction::LessEqual),
            ..Default::default()
        });
        let cube = |label: &'static str, size: u32, levels: u32| {
            device.create_texture(&wgpu::TextureDescriptor {
                label: Some(label),
                size: wgpu::Extent3d {
                    width: size,
                    height: size,
                    depth_or_array_layers: 6,
                },
                mip_level_count: levels,
                sample_count: 1,
                dimension: wgpu::TextureDimension::D2,
                format: PROBE_FORMAT,
                usage: wgpu::TextureUsages::RENDER_ATTACHMENT
                    | wgpu::TextureUsages::TEXTURE_BINDING,
                view_formats: &[],
            })
        };
        let probe_map = cube("Aelo reflection view", PROBE_SIZE, PROBE_LEVELS);
        let empty_cube = cube("Aelo empty reflection view", 1, 1);
        let cube_view = |texture: &wgpu::Texture| {
            texture.create_view(&wgpu::TextureViewDescriptor {
                dimension: Some(wgpu::TextureViewDimension::Cube),
                ..Default::default()
            })
        };
        let probe_view = cube_view(&probe_map);
        let empty_view = cube_view(&empty_cube);
        let probe_sampler = device.create_sampler(&wgpu::SamplerDescriptor {
            label: Some("Aelo reflection sampler"),
            mag_filter: wgpu::FilterMode::Linear,
            min_filter: wgpu::FilterMode::Linear,
            mipmap_filter: wgpu::MipmapFilterMode::Linear,
            ..Default::default()
        });
        // Projector pictures: each projector's texture copied into its own
        // layer at one size, with smaller copies for far walls.
        let projector_maps = device.create_texture(&wgpu::TextureDescriptor {
            label: Some("Aelo projector pictures"),
            size: wgpu::Extent3d {
                width: PROJECTOR_SIZE,
                height: PROJECTOR_SIZE,
                depth_or_array_layers: MAX_LIGHTS as u32,
            },
            mip_level_count: PROJECTOR_LEVELS,
            sample_count: 1,
            dimension: wgpu::TextureDimension::D2,
            format: wgpu::TextureFormat::Rgba8Unorm,
            usage: wgpu::TextureUsages::RENDER_ATTACHMENT | wgpu::TextureUsages::TEXTURE_BINDING,
            view_formats: &[],
        });
        let projector_view = projector_maps.create_view(&wgpu::TextureViewDescriptor {
            dimension: Some(wgpu::TextureViewDimension::D2Array),
            ..Default::default()
        });
        let camera_group = |buffer: &wgpu::Buffer, reflections: &wgpu::TextureView| {
            device.create_bind_group(&wgpu::BindGroupDescriptor {
                label: Some("Aelo camera binding"),
                layout: &binding_layout,
                entries: &[
                    wgpu::BindGroupEntry {
                        binding: 0,
                        resource: buffer.as_entire_binding(),
                    },
                    wgpu::BindGroupEntry {
                        binding: 1,
                        resource: wgpu::BindingResource::TextureView(&shadow_view),
                    },
                    wgpu::BindGroupEntry {
                        binding: 2,
                        resource: wgpu::BindingResource::Sampler(&shadow_sampler),
                    },
                    wgpu::BindGroupEntry {
                        binding: 3,
                        resource: wgpu::BindingResource::TextureView(reflections),
                    },
                    wgpu::BindGroupEntry {
                        binding: 4,
                        resource: wgpu::BindingResource::Sampler(&probe_sampler),
                    },
                    wgpu::BindGroupEntry {
                        binding: 5,
                        resource: wgpu::BindingResource::TextureView(&projector_view),
                    },
                ],
            })
        };
        let camera_binding = camera_group(&camera, &probe_view);
        let probe_cameras: Vec<wgpu::Buffer> = (0..6)
            .map(|_| {
                device.create_buffer(&wgpu::BufferDescriptor {
                    label: Some("Aelo reflection face camera"),
                    size: CAMERA_BYTES,
                    usage: wgpu::BufferUsages::UNIFORM | wgpu::BufferUsages::COPY_DST,
                    mapped_at_creation: false,
                })
            })
            .collect();
        let probe_bindings = probe_cameras
            .iter()
            .map(|buffer| camera_group(buffer, &empty_view))
            .collect();
        let face_texture = |label: &'static str, format: wgpu::TextureFormat| {
            device.create_texture(&wgpu::TextureDescriptor {
                label: Some(label),
                size: wgpu::Extent3d {
                    width: PROBE_SIZE,
                    height: PROBE_SIZE,
                    depth_or_array_layers: 1,
                },
                mip_level_count: 1,
                sample_count: 1,
                dimension: wgpu::TextureDimension::D2,
                format,
                usage: wgpu::TextureUsages::RENDER_ATTACHMENT,
                view_formats: &[],
            })
        };
        let probe_depth = face_texture("Aelo reflection depth", wgpu::TextureFormat::Depth32Float);
        let probe_glow = face_texture("Aelo reflection glow", GLOW_FORMAT);
        let shadow_camera_binding = device.create_bind_group(&wgpu::BindGroupDescriptor {
            label: Some("Aelo shadow camera binding"),
            layout: &shadow_camera_layout,
            entries: &[wgpu::BindGroupEntry {
                binding: 0,
                resource: camera.as_entire_binding(),
            }],
        });
        let shader = device.create_shader_module(wgpu::ShaderModuleDescriptor {
            label: Some("Aelo face-color geometry"),
            source: wgpu::ShaderSource::Wgsl(include_str!("scene.wgsl").into()),
        });
        let map_entry = |binding| wgpu::BindGroupLayoutEntry {
            binding,
            visibility: wgpu::ShaderStages::FRAGMENT,
            ty: wgpu::BindingType::Texture {
                sample_type: wgpu::TextureSampleType::Float { filterable: true },
                view_dimension: wgpu::TextureViewDimension::D2,
                multisampled: false,
            },
            count: None,
        };
        let material_layout = device.create_bind_group_layout(&wgpu::BindGroupLayoutDescriptor {
            label: Some("Aelo material layout"),
            entries: &[
                wgpu::BindGroupLayoutEntry {
                    binding: 0,
                    visibility: wgpu::ShaderStages::FRAGMENT,
                    ty: wgpu::BindingType::Texture {
                        sample_type: wgpu::TextureSampleType::Float { filterable: true },
                        view_dimension: wgpu::TextureViewDimension::D2,
                        multisampled: false,
                    },
                    count: None,
                },
                wgpu::BindGroupLayoutEntry {
                    binding: 1,
                    visibility: wgpu::ShaderStages::FRAGMENT,
                    ty: wgpu::BindingType::Sampler(wgpu::SamplerBindingType::Filtering),
                    count: None,
                },
                wgpu::BindGroupLayoutEntry {
                    binding: 2,
                    visibility: wgpu::ShaderStages::FRAGMENT,
                    ty: wgpu::BindingType::Buffer {
                        ty: wgpu::BufferBindingType::Uniform,
                        has_dynamic_offset: true,
                        min_binding_size: wgpu::BufferSize::new(MATERIAL_BYTES),
                    },
                    count: None,
                },
                // Normal, specular (or glTF ORM) and emissive maps.
                map_entry(3),
                map_entry(4),
                map_entry(5),
            ],
        });
        let sampler = device.create_sampler(&wgpu::SamplerDescriptor {
            label: Some("Aelo surface sampler"),
            address_mode_u: wgpu::AddressMode::Repeat,
            address_mode_v: wgpu::AddressMode::Repeat,
            mag_filter: wgpu::FilterMode::Linear,
            min_filter: wgpu::FilterMode::Linear,
            mipmap_filter: wgpu::MipmapFilterMode::Linear,
            // Floors and walls seen at a slant stay sharp.
            anisotropy_clamp: if adapter
                .get_downlevel_capabilities()
                .flags
                .contains(wgpu::DownlevelFlags::ANISOTROPIC_FILTERING)
            {
                8
            } else {
                1
            },
            ..Default::default()
        });
        let skin_layout = device.create_bind_group_layout(&wgpu::BindGroupLayoutDescriptor {
            label: Some("Aelo skin palette"),
            entries: &[0, 1, 2].map(|binding| wgpu::BindGroupLayoutEntry {
                binding,
                visibility: wgpu::ShaderStages::VERTEX,
                ty: wgpu::BindingType::Buffer {
                    ty: wgpu::BufferBindingType::Storage { read_only: true },
                    has_dynamic_offset: false,
                    min_binding_size: None,
                },
                count: None,
            }),
        });
        let layout = device.create_pipeline_layout(&wgpu::PipelineLayoutDescriptor {
            label: Some("Aelo geometry layout"),
            bind_group_layouts: &[
                Some(&binding_layout),
                Some(&material_layout),
                Some(&skin_layout),
            ],
            immediate_size: 0,
        });
        // `layered`: see-through avatar layers, drawn after their own depth
        // (`fragment_cover`), so equal depth passes too.
        let make_drawing = |layout: &wgpu::PipelineLayout,
                            shader: &wgpu::ShaderModule,
                            transparent: bool,
                            color: wgpu::TextureFormat,
                            layered: bool| {
            // Only the main view's solid pass keeps a motion layer.
            let moving = !transparent && color == COLOR_FORMAT;
            let compare = if layered {
                wgpu::CompareFunction::LessEqual
            } else {
                wgpu::CompareFunction::Less
            };
            device.create_render_pipeline(&wgpu::RenderPipelineDescriptor {
            label: Some("Aelo geometry pipeline"), layout: Some(layout),
            vertex: wgpu::VertexState {
                module: shader, entry_point: Some("vertex_main"), compilation_options: Default::default(),
                buffers: &[Some(wgpu::VertexBufferLayout {
                    array_stride: std::mem::size_of::<Vertex>() as u64, step_mode: wgpu::VertexStepMode::Vertex,
                    attributes: &wgpu::vertex_attr_array![0 => Float32x3, 1 => Float32x3, 2 => Float32x4, 3 => Float32x2],
                })],
            },
            primitive: wgpu::PrimitiveState { cull_mode: None, ..Default::default() },
            depth_stencil: Some(wgpu::DepthStencilState {
                format: wgpu::TextureFormat::Depth32Float,
                depth_write_enabled: Some(!transparent), depth_compare: Some(compare),
                stencil: Default::default(), bias: Default::default(),
            }),
            multisample: Default::default(),
            fragment: Some(wgpu::FragmentState {
                module: shader, entry_point: Some("fragment_main"), compilation_options: Default::default(),
                targets: &[
                    Some(wgpu::ColorTargetState {
                        format: color, blend: if transparent { Some(wgpu::BlendState::ALPHA_BLENDING) } else { None }, write_mask: wgpu::ColorWrites::ALL,
                    }),
                    Some(wgpu::ColorTargetState {
                        format: GLOW_FORMAT, blend: if transparent { Some(wgpu::BlendState::ALPHA_BLENDING) } else { None }, write_mask: wgpu::ColorWrites::ALL,
                    }),
                    moving.then_some(wgpu::ColorTargetState {
                        format: MOTION_FORMAT, blend: None, write_mask: wgpu::ColorWrites::ALL,
                    }),
                ][..if moving { 3 } else { 2 }],
            }), multiview_mask: None, cache: None,
        })
        };
        let make_pipeline = |layout: &wgpu::PipelineLayout,
                             shader: &wgpu::ShaderModule,
                             transparent: bool,
                             color: wgpu::TextureFormat| {
            make_drawing(layout, shader, transparent, color, false)
        };
        // See-through surfaces once more, after they are blended in: depth
        // and motion only, where mostly solid (`fragment_cover`).
        let make_cover = |layout: &wgpu::PipelineLayout, shader: &wgpu::ShaderModule| {
            device.create_render_pipeline(&wgpu::RenderPipelineDescriptor {
                label: Some("Aelo see-through cover pipeline"),
                layout: Some(layout),
                vertex: wgpu::VertexState {
                    module: shader,
                    entry_point: Some("vertex_main"),
                    compilation_options: Default::default(),
                    buffers: &[Some(wgpu::VertexBufferLayout {
                        array_stride: std::mem::size_of::<Vertex>() as u64,
                        step_mode: wgpu::VertexStepMode::Vertex,
                        attributes: &wgpu::vertex_attr_array![0 => Float32x3, 1 => Float32x3, 2 => Float32x4, 3 => Float32x2],
                    })],
                },
                primitive: wgpu::PrimitiveState {
                    cull_mode: None,
                    ..Default::default()
                },
                depth_stencil: Some(wgpu::DepthStencilState {
                    format: wgpu::TextureFormat::Depth32Float,
                    depth_write_enabled: Some(true),
                    depth_compare: Some(wgpu::CompareFunction::Less),
                    stencil: Default::default(),
                    bias: Default::default(),
                }),
                multisample: Default::default(),
                fragment: Some(wgpu::FragmentState {
                    module: shader,
                    entry_point: Some("fragment_cover"),
                    compilation_options: Default::default(),
                    targets: &[
                        None,
                        None,
                        Some(wgpu::ColorTargetState {
                            format: MOTION_FORMAT,
                            blend: None,
                            write_mask: wgpu::ColorWrites::ALL,
                        }),
                    ],
                }),
                multiview_mask: None,
                cache: None,
            })
        };
        let pipeline = make_pipeline(&layout, &shader, false, COLOR_FORMAT);
        let transparent_pipeline = make_pipeline(&layout, &shader, true, COLOR_FORMAT);
        let layered_pipeline = make_drawing(&layout, &shader, true, COLOR_FORMAT, true);
        let cover_pipeline = make_cover(&layout, &shader);
        let probe_pipeline = make_pipeline(&layout, &shader, false, PROBE_FORMAT);
        let probe_transparent_pipeline = make_pipeline(&layout, &shader, true, PROBE_FORMAT);
        let sky_layout = device.create_pipeline_layout(&wgpu::PipelineLayoutDescriptor {
            label: Some("Aelo sky layout"),
            bind_group_layouts: &[Some(&binding_layout)],
            immediate_size: 0,
        });
        let sky_pipeline = device.create_render_pipeline(&wgpu::RenderPipelineDescriptor {
            label: Some("Aelo sky"),
            layout: Some(&sky_layout),
            vertex: wgpu::VertexState {
                module: &shader,
                entry_point: Some("sky_vertex"),
                compilation_options: Default::default(),
                buffers: &[],
            },
            primitive: Default::default(),
            depth_stencil: Some(wgpu::DepthStencilState {
                format: wgpu::TextureFormat::Depth32Float,
                depth_write_enabled: Some(false),
                depth_compare: Some(wgpu::CompareFunction::Always),
                stencil: Default::default(),
                bias: Default::default(),
            }),
            multisample: Default::default(),
            fragment: Some(wgpu::FragmentState {
                module: &shader,
                entry_point: Some("sky_fragment"),
                compilation_options: Default::default(),
                targets: &[
                    Some(wgpu::ColorTargetState {
                        format: COLOR_FORMAT,
                        blend: None,
                        write_mask: wgpu::ColorWrites::ALL,
                    }),
                    Some(wgpu::ColorTargetState {
                        format: GLOW_FORMAT,
                        blend: None,
                        write_mask: wgpu::ColorWrites::ALL,
                    }),
                    Some(wgpu::ColorTargetState {
                        format: MOTION_FORMAT,
                        blend: None,
                        write_mask: wgpu::ColorWrites::ALL,
                    }),
                ],
            }),
            multiview_mask: None,
            cache: None,
        });
        let probe_sky_pipeline = device.create_render_pipeline(&wgpu::RenderPipelineDescriptor {
            label: Some("Aelo reflection sky"),
            layout: Some(&sky_layout),
            vertex: wgpu::VertexState {
                module: &shader,
                entry_point: Some("sky_vertex"),
                compilation_options: Default::default(),
                buffers: &[],
            },
            primitive: Default::default(),
            depth_stencil: Some(wgpu::DepthStencilState {
                format: wgpu::TextureFormat::Depth32Float,
                depth_write_enabled: Some(false),
                depth_compare: Some(wgpu::CompareFunction::Always),
                stencil: Default::default(),
                bias: Default::default(),
            }),
            multisample: Default::default(),
            fragment: Some(wgpu::FragmentState {
                module: &shader,
                entry_point: Some("sky_fragment"),
                compilation_options: Default::default(),
                targets: &[
                    Some(wgpu::ColorTargetState {
                        format: PROBE_FORMAT,
                        blend: None,
                        write_mask: wgpu::ColorWrites::ALL,
                    }),
                    Some(wgpu::ColorTargetState {
                        format: GLOW_FORMAT,
                        blend: None,
                        write_mask: wgpu::ColorWrites::ALL,
                    }),
                ],
            }),
            multiview_mask: None,
            cache: None,
        });
        let shadow_layout = device.create_pipeline_layout(&wgpu::PipelineLayoutDescriptor {
            label: Some("Aelo shadow layout"),
            bind_group_layouts: &[
                Some(&shadow_camera_layout),
                Some(&material_layout),
                Some(&skin_layout),
            ],
            immediate_size: 0,
        });
        let shadow_with = |layout: &wgpu::PipelineLayout,
                           shader: &wgpu::ShaderModule,
                           fragment: Option<&str>| {
            device.create_render_pipeline(&wgpu::RenderPipelineDescriptor {
            label: Some("Aelo shadow pipeline"),
            layout: Some(layout),
            vertex: wgpu::VertexState {
                module: shader,
                entry_point: Some("shadow_vertex"),
                compilation_options: Default::default(),
                buffers: &[Some(wgpu::VertexBufferLayout {
                    array_stride: std::mem::size_of::<Vertex>() as u64,
                    step_mode: wgpu::VertexStepMode::Vertex,
                    attributes: &wgpu::vertex_attr_array![0 => Float32x3, 1 => Float32x3, 2 => Float32x4, 3 => Float32x2],
                })],
            },
            primitive: wgpu::PrimitiveState {
                cull_mode: None,
                ..Default::default()
            },
            depth_stencil: Some(wgpu::DepthStencilState {
                format: wgpu::TextureFormat::Depth32Float,
                depth_write_enabled: Some(true),
                depth_compare: Some(wgpu::CompareFunction::Less),
                stencil: Default::default(),
                bias: wgpu::DepthBiasState {
                    constant: 2,
                    slope_scale: 2.0,
                    clamp: 0.0,
                },
            }),
            multisample: Default::default(),
            fragment: fragment.map(|entry| wgpu::FragmentState {
                module: shader,
                entry_point: Some(entry),
                compilation_options: Default::default(),
                targets: &[],
            }),
            multiview_mask: None,
            cache: None,
        })
        };
        let shadow_pipeline = shadow_with(&shadow_layout, &shader, Some("shadow_fragment"));
        let shadow_solid_pipeline = shadow_with(&shadow_layout, &shader, None);
        // The same pipelines reading a shared table, and the pass that picks
        // what each view draws. Anything the card turns down here leaves the
        // renderer drawing one face at a time.
        let table_errors = scopes(&device);
        let table_source = {
            let source = include_str!("scene.wgsl");
            match (source.find("// <surface>"), source.find("// </surface>")) {
                (Some(start), Some(end)) if start < end => Some(format!(
                    "enable wgpu_binding_array;
{}{}{}",
                    &source[..start],
                    include_str!("table.wgsl"),
                    &source[end..]
                )),
                _ => None,
            }
        };
        let table = table_source.filter(|_| table_ready).map(|source| {
            let module = device.create_shader_module(wgpu::ShaderModuleDescriptor {
                label: Some("Aelo shared-table geometry"),
                source: wgpu::ShaderSource::Wgsl(source.into()),
            });
            let table_layout = device.create_bind_group_layout(&wgpu::BindGroupLayoutDescriptor {
                label: Some("Aelo shared table layout"),
                entries: &[
                    wgpu::BindGroupLayoutEntry {
                        count: std::num::NonZeroU32::new(room),
                        ..map_entry(0)
                    },
                    wgpu::BindGroupLayoutEntry {
                        binding: 1,
                        visibility: wgpu::ShaderStages::FRAGMENT,
                        ty: wgpu::BindingType::Sampler(wgpu::SamplerBindingType::Filtering),
                        count: None,
                    },
                    wgpu::BindGroupLayoutEntry {
                        binding: 2,
                        visibility: wgpu::ShaderStages::FRAGMENT,
                        ty: wgpu::BindingType::Buffer {
                            ty: wgpu::BufferBindingType::Storage { read_only: true },
                            has_dynamic_offset: false,
                            min_binding_size: None,
                        },
                        count: None,
                    },
                ],
            });
            let geometry = device.create_pipeline_layout(&wgpu::PipelineLayoutDescriptor {
                label: Some("Aelo shared-table layout"),
                bind_group_layouts: &[
                    Some(&binding_layout),
                    Some(&table_layout),
                    Some(&skin_layout),
                ],
                immediate_size: 0,
            });
            let shadows = device.create_pipeline_layout(&wgpu::PipelineLayoutDescriptor {
                label: Some("Aelo shared-table shadow layout"),
                bind_group_layouts: &[
                    Some(&shadow_camera_layout),
                    Some(&table_layout),
                    Some(&skin_layout),
                ],
                immediate_size: 0,
            });
            let storage = |binding, read_only| wgpu::BindGroupLayoutEntry {
                binding,
                visibility: wgpu::ShaderStages::COMPUTE,
                ty: wgpu::BindingType::Buffer {
                    ty: wgpu::BufferBindingType::Storage { read_only },
                    has_dynamic_offset: false,
                    min_binding_size: None,
                },
                count: None,
            };
            let pick_layout = device.create_bind_group_layout(&wgpu::BindGroupLayoutDescriptor {
                label: Some("Aelo face picking layout"),
                entries: &[
                    wgpu::BindGroupLayoutEntry {
                        binding: 0,
                        visibility: wgpu::ShaderStages::COMPUTE,
                        ty: wgpu::BindingType::Buffer {
                            ty: wgpu::BufferBindingType::Uniform,
                            has_dynamic_offset: false,
                            min_binding_size: None,
                        },
                        count: None,
                    },
                    storage(1, true),
                    storage(2, false),
                    storage(3, true),
                ],
            });
            let pick_module = device.create_shader_module(wgpu::ShaderModuleDescriptor {
                label: Some("Aelo face picking"),
                source: wgpu::ShaderSource::Wgsl(include_str!("cull.wgsl").into()),
            });
            let pick_pipeline = device.create_compute_pipeline(&wgpu::ComputePipelineDescriptor {
                label: Some("Aelo face picking"),
                layout: Some(
                    &device.create_pipeline_layout(&wgpu::PipelineLayoutDescriptor {
                        label: Some("Aelo face picking"),
                        bind_group_layouts: &[Some(&pick_layout)],
                        immediate_size: 0,
                    }),
                ),
                module: &pick_module,
                entry_point: Some("pick"),
                compilation_options: Default::default(),
                cache: None,
            });
            let buffer = |label, size, usage| {
                device.create_buffer(&wgpu::BufferDescriptor {
                    label: Some(label),
                    size,
                    usage,
                    mapped_at_creation: false,
                })
            };
            Table {
                pipeline: make_pipeline(&geometry, &module, false, COLOR_FORMAT),
                transparent_pipeline: make_pipeline(&geometry, &module, true, COLOR_FORMAT),
                layered_pipeline: make_drawing(&geometry, &module, true, COLOR_FORMAT, true),
                cover_pipeline: make_cover(&geometry, &module),
                probe_pipeline: make_pipeline(&geometry, &module, false, PROBE_FORMAT),
                probe_transparent_pipeline: make_pipeline(&geometry, &module, true, PROBE_FORMAT),
                shadow_pipeline: shadow_with(&shadows, &module, Some("shadow_fragment")),
                shadow_solid_pipeline: shadow_with(&shadows, &module, None),
                pick_pipeline,
                pick_layout,
                views: buffer(
                    "Aelo picked views",
                    std::mem::size_of::<PickViews>() as u64,
                    wgpu::BufferUsages::UNIFORM | wgpu::BufferUsages::COPY_DST,
                ),
                blocks: buffer(
                    "Aelo depth blocks",
                    1024,
                    wgpu::BufferUsages::STORAGE | wgpu::BufferUsages::COPY_DST,
                ),
                layout: table_layout,
                room,
            }
        });
        let table_problem = finish_scopes(table_errors).err();
        let table = table.filter(|_| table_problem.is_none());
        let table_on = table.is_some();
        let corner_layout = device.create_bind_group_layout(&wgpu::BindGroupLayoutDescriptor {
            label: Some("Aelo corner shading layout"),
            entries: &[depth_entry(0)],
        });
        let glow_layout = device.create_bind_group_layout(&wgpu::BindGroupLayoutDescriptor {
            label: Some("Aelo glow layout"),
            entries: &[
                map_entry(1),
                wgpu::BindGroupLayoutEntry {
                    binding: 2,
                    visibility: wgpu::ShaderStages::FRAGMENT,
                    ty: wgpu::BindingType::Sampler(wgpu::SamplerBindingType::Filtering),
                    count: None,
                },
            ],
        });
        let screen_pipeline = |group: &wgpu::BindGroupLayout,
                               entry: &str,
                               format: wgpu::TextureFormat,
                               blend: Option<wgpu::BlendState>| {
            let layout = device.create_pipeline_layout(&wgpu::PipelineLayoutDescriptor {
                label: Some("Aelo screen pass layout"),
                bind_group_layouts: &[Some(&binding_layout), None, None, Some(group)],
                immediate_size: 0,
            });
            device.create_render_pipeline(&wgpu::RenderPipelineDescriptor {
                label: Some("Aelo screen pass"),
                layout: Some(&layout),
                vertex: wgpu::VertexState {
                    module: &shader,
                    entry_point: Some("sky_vertex"),
                    compilation_options: Default::default(),
                    buffers: &[],
                },
                primitive: Default::default(),
                depth_stencil: None,
                multisample: Default::default(),
                fragment: Some(wgpu::FragmentState {
                    module: &shader,
                    entry_point: Some(entry),
                    compilation_options: Default::default(),
                    targets: &[Some(wgpu::ColorTargetState {
                        format,
                        blend,
                        write_mask: wgpu::ColorWrites::ALL,
                    })],
                }),
                multiview_mask: None,
                cache: None,
            })
        };
        // Corner shading multiplies what is already drawn; glow adds to it.
        let multiply = wgpu::BlendState {
            color: wgpu::BlendComponent {
                src_factor: wgpu::BlendFactor::Zero,
                dst_factor: wgpu::BlendFactor::Src,
                operation: wgpu::BlendOperation::Add,
            },
            alpha: wgpu::BlendComponent {
                src_factor: wgpu::BlendFactor::Zero,
                dst_factor: wgpu::BlendFactor::One,
                operation: wgpu::BlendOperation::Add,
            },
        };
        let add = wgpu::BlendState {
            color: wgpu::BlendComponent {
                src_factor: wgpu::BlendFactor::One,
                dst_factor: wgpu::BlendFactor::One,
                operation: wgpu::BlendOperation::Add,
            },
            alpha: multiply.alpha,
        };
        let corner_pipeline = screen_pipeline(
            &corner_layout,
            "shade_corners",
            COLOR_FORMAT,
            Some(multiply),
        );
        let glow_across = screen_pipeline(&glow_layout, "glow_across", GLOW_FORMAT, None);
        let glow_down = screen_pipeline(&glow_layout, "glow_down", GLOW_FORMAT, None);
        let glow_add = screen_pipeline(&glow_layout, "glow_add", COLOR_FORMAT, Some(add));
        let probe_shrink = screen_pipeline(&glow_layout, "probe_shrink", PROBE_FORMAT, None);
        // Copies a texture into a projector's layer. No camera: the camera
        // binding reads these layers while one is being written.
        let projector_copy = {
            let layout = device.create_pipeline_layout(&wgpu::PipelineLayoutDescriptor {
                label: Some("Aelo projector copy layout"),
                bind_group_layouts: &[None, None, None, Some(&glow_layout)],
                immediate_size: 0,
            });
            device.create_render_pipeline(&wgpu::RenderPipelineDescriptor {
                label: Some("Aelo projector copy"),
                layout: Some(&layout),
                vertex: wgpu::VertexState {
                    module: &shader,
                    entry_point: Some("sky_vertex"),
                    compilation_options: Default::default(),
                    buffers: &[],
                },
                primitive: Default::default(),
                depth_stencil: None,
                multisample: Default::default(),
                fragment: Some(wgpu::FragmentState {
                    module: &shader,
                    entry_point: Some("copy_picture"),
                    compilation_options: Default::default(),
                    targets: &[Some(wgpu::ColorTargetState {
                        format: wgpu::TextureFormat::Rgba8Unorm,
                        blend: None,
                        write_mask: wgpu::ColorWrites::ALL,
                    })],
                }),
                multiview_mask: None,
                cache: None,
            })
        };
        // Particles: squares facing the camera, each with its picture.
        let particle_layout = device.create_bind_group_layout(&wgpu::BindGroupLayoutDescriptor {
            label: Some("Aelo particle picture layout"),
            entries: &[
                map_entry(0),
                wgpu::BindGroupLayoutEntry {
                    binding: 1,
                    visibility: wgpu::ShaderStages::FRAGMENT,
                    ty: wgpu::BindingType::Sampler(wgpu::SamplerBindingType::Filtering),
                    count: None,
                },
            ],
        });
        let particle_pipelines = {
            let layout = device.create_pipeline_layout(&wgpu::PipelineLayoutDescriptor {
                label: Some("Aelo particle layout"),
                bind_group_layouts: &[Some(&binding_layout), Some(&particle_layout)],
                immediate_size: 0,
            });
            // Covering particles blend over what is behind; adding ones add
            // their light (fire, sparkles). Both mark their pixels as fresh in
            // the motion layer's spare channel, the most of any drawn there.
            let make = |adding: bool| {
                let over = if adding {
                    wgpu::BlendState {
                        color: wgpu::BlendComponent {
                            src_factor: wgpu::BlendFactor::SrcAlpha,
                            dst_factor: wgpu::BlendFactor::One,
                            operation: wgpu::BlendOperation::Add,
                        },
                        alpha: wgpu::BlendComponent {
                            src_factor: wgpu::BlendFactor::Zero,
                            dst_factor: wgpu::BlendFactor::One,
                            operation: wgpu::BlendOperation::Add,
                        },
                    }
                } else {
                    wgpu::BlendState::ALPHA_BLENDING
                };
                let most = wgpu::BlendComponent {
                    src_factor: wgpu::BlendFactor::One,
                    dst_factor: wgpu::BlendFactor::One,
                    operation: wgpu::BlendOperation::Max,
                };
                device.create_render_pipeline(&wgpu::RenderPipelineDescriptor {
                    label: Some("Aelo particles"),
                    layout: Some(&layout),
                    vertex: wgpu::VertexState {
                        module: &shader,
                        entry_point: Some("particle_vertex"),
                        compilation_options: Default::default(),
                        buffers: &[Some(wgpu::VertexBufferLayout {
                            array_stride: std::mem::size_of::<ParticleCorner>() as u64,
                            step_mode: wgpu::VertexStepMode::Vertex,
                            attributes: &wgpu::vertex_attr_array![0 => Float32x3, 1 => Float32, 2 => Float32x4, 3 => Float32x2, 4 => Float32, 5 => Float32],
                        })],
                    },
                    primitive: wgpu::PrimitiveState {
                        cull_mode: None,
                        ..Default::default()
                    },
                    depth_stencil: Some(wgpu::DepthStencilState {
                        format: wgpu::TextureFormat::Depth32Float,
                        depth_write_enabled: Some(false),
                        depth_compare: Some(wgpu::CompareFunction::Less),
                        stencil: Default::default(),
                        bias: Default::default(),
                    }),
                    multisample: Default::default(),
                    fragment: Some(wgpu::FragmentState {
                        module: &shader,
                        entry_point: Some("particle_fragment"),
                        compilation_options: Default::default(),
                        targets: &[
                            Some(wgpu::ColorTargetState {
                                format: COLOR_FORMAT,
                                blend: Some(over),
                                write_mask: wgpu::ColorWrites::ALL,
                            }),
                            Some(wgpu::ColorTargetState {
                                format: GLOW_FORMAT,
                                blend: Some(over),
                                write_mask: wgpu::ColorWrites::ALL,
                            }),
                            Some(wgpu::ColorTargetState {
                                format: MOTION_FORMAT,
                                blend: Some(wgpu::BlendState {
                                    color: most,
                                    alpha: most,
                                }),
                                write_mask: wgpu::ColorWrites::ALPHA,
                            }),
                        ],
                    }),
                    multiview_mask: None,
                    cache: None,
                })
            };
            [make(false), make(true)]
        };
        let present_layout = device.create_bind_group_layout(&wgpu::BindGroupLayoutDescriptor {
            label: Some("Aelo finished picture layout"),
            entries: &[
                depth_entry(0),
                map_entry(1),
                wgpu::BindGroupLayoutEntry {
                    binding: 2,
                    visibility: wgpu::ShaderStages::FRAGMENT,
                    ty: wgpu::BindingType::Sampler(wgpu::SamplerBindingType::Filtering),
                    count: None,
                },
                map_entry(3),
                map_entry(4),
                depth_entry(5),
            ],
        });
        let resolve_pipeline =
            screen_pipeline(&present_layout, "resolve_frame", RESOLVE_FORMAT, None);
        let present_pipeline = screen_pipeline(&present_layout, "finish_frame", COLOR_FORMAT, None);
        let pack_depth_pipeline =
            screen_pipeline(&present_layout, "pack_depth", DEPTH_PICTURE_FORMAT, None);
        let farthest_pipeline = screen_pipeline(
            &corner_layout,
            "farthest_depth",
            wgpu::TextureFormat::R32Float,
            None,
        );
        let post_sampler = device.create_sampler(&wgpu::SamplerDescriptor {
            label: Some("Aelo screen sampler"),
            mag_filter: wgpu::FilterMode::Linear,
            min_filter: wgpu::FilterMode::Linear,
            ..Default::default()
        });
        // Pictures for particles and projectors: clamped at their edges.
        let picture_sampler = device.create_sampler(&wgpu::SamplerDescriptor {
            label: Some("Aelo picture sampler"),
            mag_filter: wgpu::FilterMode::Linear,
            min_filter: wgpu::FilterMode::Linear,
            mipmap_filter: wgpu::MipmapFilterMode::Linear,
            ..Default::default()
        });
        // A particle without a picture is a soft round dot.
        let particle_dot = {
            const EDGE: u32 = 64;
            let mut pixels = Vec::with_capacity((EDGE * EDGE * 4) as usize);
            for y in 0..EDGE {
                for x in 0..EDGE {
                    let at = |v: u32| (v as f32 + 0.5) / EDGE as f32 * 2.0 - 1.0;
                    let reach = (at(x) * at(x) + at(y) * at(y)).sqrt();
                    let soft = (1.0 - reach).clamp(0.0, 1.0);
                    pixels.extend_from_slice(&[255, 255, 255, (soft * soft * 255.0) as u8]);
                }
            }
            device.create_texture_with_data(
                &queue,
                &wgpu::TextureDescriptor {
                    label: Some("Aelo particle dot"),
                    size: wgpu::Extent3d {
                        width: EDGE,
                        height: EDGE,
                        depth_or_array_layers: 1,
                    },
                    mip_level_count: 1,
                    sample_count: 1,
                    dimension: wgpu::TextureDimension::D2,
                    format: wgpu::TextureFormat::Rgba8Unorm,
                    usage: wgpu::TextureUsages::TEXTURE_BINDING,
                    view_formats: &[],
                },
                wgpu::util::TextureDataOrder::LayerMajor,
                &pixels,
            )
        };
        // Every particle square's two triangles, for the most particles.
        let particle_indices = {
            let mut list = Vec::with_capacity(crate::MAX_PARTICLES * 6);
            for quad in 0..crate::MAX_PARTICLES as u32 {
                let first = quad * 4;
                list.extend_from_slice(&[first, first + 1, first + 2, first + 2, first + 1, first + 3]);
            }
            device.create_buffer_init(&wgpu::util::BufferInitDescriptor {
                label: Some("Aelo particle squares"),
                contents: bytemuck::cast_slice(&list),
                usage: wgpu::BufferUsages::INDEX,
            })
        };
        finish_scopes(errors)?;
        let timer = timed.then(|| GpuTimer::new(&device, &queue));
        Ok(Self {
            timer,
            adapter_name: format!("{} ({:?})", info.name, info.backend),
            device,
            queue,
            pipeline,
            transparent_pipeline,
            layered_pipeline,
            cover_pipeline,
            sky_pipeline,
            skin_layout,
            environment: Environment::default(),
            material_layout,
            sampler,
            camera,
            camera_binding,
            shadow_pipeline,
            shadow_solid_pipeline,
            shadow_camera_binding,
            shadow_layers,
            _shadow_map: shadow_map,
            shadow_still,
            shadow_still_layers,
            shadow_moved: false,
            corner_pipeline,
            corner_layout,
            glow_layout,
            glow_across,
            glow_down,
            glow_add,
            post_sampler,
            present_layout,
            resolve_pipeline,
            present_pipeline,
            pack_depth_pipeline,
            farthest_pipeline,
            occlusion: None,
            occlusion_reading: None,
            scene_number: 0,
            started: std::time::Instant::now(),
            frame_index: 0,
            blended: 0,
            previous_view: None,
            depth_before: None,
            probe_map,
            probe_depth,
            probe_glow,
            probe_cameras,
            probe_bindings,
            probe_pipeline,
            probe_transparent_pipeline,
            probe_sky_pipeline,
            probe_shrink,
            probe_eye: None,
            surfaces: HashMap::new(),
            compress,
            reused_textures: 0,
            staged: None,
            reading: None,
            reading_size: (0, 0),
            share_used: false,
            probe_pending: 0,
            shadow_key: [None; 2],
            mesh: None,
            output: None,
            adapted: None,
            share: None,
            table,
            table_on,
            projector_maps,
            projector_held: [None; MAX_LIGHTS],
            projector_aspect: [0.0; MAX_LIGHTS],
            projector_copy,
            picture_sampler,
            particles: Vec::new(),
            ribbons: Vec::new(),
            particle_pipelines,
            particle_layout,
            particle_dot,
            particle_bindings: HashMap::new(),
            particle_scene: u32::MAX,
            particle_corners: None,
            particle_indices,
            particle_runs: Vec::new(),
        })
    }

    /// Copies what a scene build needs, so the build runs outside the lock.
    pub(crate) fn builder(&self) -> Builder {
        Builder {
            device: self.device.clone(),
            queue: self.queue.clone(),
            material_layout: self.material_layout.clone(),
            skin_layout: self.skin_layout.clone(),
            sampler: self.sampler.clone(),
            surfaces: self.surfaces.clone(),
            table: self
                .table
                .as_ref()
                .map(|table| (table.layout.clone(), table.room)),
            compress: self.compress,
        }
    }

    /// Whether textures go to the card block-compressed.
    pub(crate) fn compresses(&self) -> bool {
        self.compress
    }

    /// For each slot of the scene on show: whether a material uses it as a
    /// normal map (kept as plain pixels).
    pub(crate) fn bump_slots(&self, slots: &[u32]) -> Vec<bool> {
        let Some(mesh) = self.mesh.as_ref() else {
            return vec![false; slots.len()];
        };
        slots
            .iter()
            .map(|&slot| mesh.slot_maps.iter().any(|maps| maps[1] == slot as usize))
            .collect()
    }

    /// Puts sharper copies of textures into their slots in the scene on show
    /// and binds the materials and the table that use them again; nothing
    /// else of the scene is built or sent again. `scene_textures` is the
    /// scene's texture count, to catch a caller whose scene has changed.
    pub(crate) fn replace_textures(
        &mut self,
        scene_textures: usize,
        slots: &[u32],
        made: Vec<wgpu::Texture>,
        keys: Vec<u64>,
    ) -> Result<()> {
        let mesh = self
            .mesh
            .as_mut()
            .ok_or_else(|| invalid("Upload a scene before replacing its textures"))?;
        let real = mesh._textures.len().saturating_sub(2);
        if real != scene_textures || slots.len() != made.len() || slots.len() != keys.len() {
            return Err(invalid("The scene on show has changed"));
        }
        if slots.iter().any(|&slot| slot as usize >= real) {
            return Err(invalid("Texture slot out of range"));
        }
        let errors = scopes(&self.device);
        for ((&slot, texture), key) in slots.iter().zip(made).zip(keys) {
            let slot = slot as usize;
            let old = mesh.keys[slot];
            mesh.views[slot] = texture.create_view(&Default::default());
            mesh._textures[slot] = texture.clone();
            mesh.keys[slot] = key;
            // The old copy stays only while another slot still shows it.
            if !mesh.keys.contains(&old) {
                self.surfaces.remove(&old);
            }
            self.surfaces.insert(key, texture);
        }
        for (index, maps) in mesh.slot_maps.iter().enumerate() {
            // Shader flags are the first word in both repr(C) layouts. Do
            // this once per distinct material on its first real base image,
            // never per face or frame. A detail-map swap is not a bake.
            if !mesh.pending_bakes.is_empty() && slots.contains(&(maps[0] as u32)) {
                if let Some((offset, flags)) = mesh.pending_bakes.remove(&index) {
                    let word = bytemuck::bytes_of(&flags);
                    self.queue.write_buffer(&mesh._materials, offset, word);
                    if let Some(table) = &mesh.table {
                        let at = (index * std::mem::size_of::<Listed>()) as u64;
                        self.queue.write_buffer(&table.listed, at, word);
                    }
                }
            }
            if maps.iter().any(|map| slots.contains(&(*map as u32))) {
                mesh.bindings[index] = material_binding(
                    &self.device,
                    &self.material_layout,
                    &self.sampler,
                    &mesh._materials,
                    &mesh.views,
                    maps,
                );
            }
        }
        if let (Some(listed), Some(table)) = (mesh.table.as_mut(), self.table.as_ref()) {
            listed.binding = table_binding(
                &self.device,
                &table.layout,
                &self.sampler,
                &listed.listed,
                &mesh.views,
            );
        }
        self.particle_bindings.clear();
        finish_scopes(errors)
    }

    /// Smoothed GPU milliseconds of recent frames: the whole frame, then
    /// shadows, reflections, scene, corner shading, see-through, finishing.
    /// None where the card cannot time frames or before the first reading.
    pub fn gpu_times(&self) -> Option<[f32; TIMED_STAGES + 1]> {
        self.timer
            .as_ref()
            .map(|timer| timer.times)
            .filter(|times| times[0] > 0.0)
    }

    /// Draws from the shared table when there is one, or one face at a
    /// time; says which.
    #[cfg(test)]
    pub(crate) fn use_table(&mut self, on: bool) -> bool {
        self.table_on = on && self.table.is_some();
        self.table_on
    }

    #[cfg(test)]
    pub fn upload(
        &mut self,
        vertices: &[Vertex],
        indices: &[u32],
        textures: &[TexturePixels<'_>],
        draws: &[Draw],
    ) -> Result<()> {
        let staged = self.builder().build(vertices, indices, textures, draws)?;
        self.commit(staged);
        Ok(())
    }

    /// Keeps a built scene until `swap`; the scene on show keeps drawing.
    pub(crate) fn stage(&mut self, staged: Staged) {
        self.staged = Some(staged);
    }

    /// Puts the staged scene on show. False when nothing was staged.
    pub(crate) fn swap(&mut self) -> bool {
        match self.staged.take() {
            Some(staged) => {
                self.commit(staged);
                true
            }
            None => false,
        }
    }

    pub(crate) fn commit(&mut self, staged: Staged) {
        self.mesh = Some(staged.mesh);
        self.surfaces = staged.surfaces;
        self.reused_textures = staged.reused;
        // carries on, so the picture never re-focuses after a background
        // refresh. Only the very first scene searches for its exposure.
        self.probe_eye = None;
        self.probe_pending = 0;
        self.shadow_key = [None; 2];
        // Depth blocks from the old scene say nothing about the new one.
        self.occlusion = None;
        self.scene_number = self.scene_number.wrapping_add(1);
    }

    /// Textures the last upload found already on the GPU.
    #[cfg(test)]
    pub(crate) fn reused_textures(&self) -> usize {
        self.reused_textures
    }

    fn skin_binding(
        &self,
        influences: &[Influence],
        bones: &[GpuBone],
    ) -> (wgpu::BindGroup, [wgpu::Buffer; 3]) {
        make_skin_binding(&self.device, &self.skin_layout, influences, bones)
    }
    pub fn set_skin(&mut self, influences: &[Influence], bones: &[Bone]) -> Result<()> {
        let mesh = self
            .mesh
            .as_ref()
            .ok_or_else(|| invalid("Upload a scene before its skin"))?;
        // The viewer sends a pose before every frame, usually without the
        // influences: then only the bones are checked and carried.
        let reuse = mesh.bone_count == bones.len()
            && (influences.is_empty() || mesh.influences == influences);
        let influences = if influences.is_empty() {
            &mesh.influences
        } else {
            influences
        };
        let palette = if reuse {
            pose_palette(bones)?
        } else {
            validate_skin(influences, bones, mesh.positions.len())?
        };
        let fresh_reaches = match &mesh.reaches {
            Some(_) if reuse => None,
            _ => Some(reaches(
                &mesh.draws,
                &mesh.positions,
                influences,
                bones.len(),
            )),
        };
        let carry = |reach: &Reach| {
            let mut low = Vec3::splat(f32::MAX);
            let mut high = Vec3::splat(-f32::MAX);
            if let Some((still_low, still_high)) = reach.still {
                low = still_low;
                high = still_high;
            }
            for &(joint, box_low, box_high) in &reach.bones {
                let bone = Mat4::from_cols_array(&palette[joint as usize].transform);
                let centre = bone.transform_point3((box_low + box_high) * 0.5);
                let half = (box_high - box_low) * 0.5;
                let spread = bone.x_axis.truncate().abs() * half.x
                    + bone.y_axis.truncate().abs() * half.y
                    + bone.z_axis.truncate().abs() * half.z;
                low = low.min(centre - spread);
                high = high.max(centre + spread);
            }
            (reach.draw, (low + high) * 0.5, (high - low).length() * 0.5)
        };
        // Which bones moved since the last pose; all of them for a new skin.
        let moved_bones: Option<Vec<bool>> = (reuse && mesh.pose.len() == palette.len()).then(|| {
            palette
                .iter()
                .zip(&mesh.pose)
                .map(|(now, before)| bytemuck::bytes_of(now) != bytemuck::bytes_of(before))
                .collect()
        });
        let any_moved = moved_bones.as_ref().is_none_or(|moved| moved.contains(&true));
        let reach_moved = |reach: &Reach| {
            moved_bones.as_ref().is_none_or(|moved| {
                reach
                    .bones
                    .iter()
                    .any(|&(joint, _, _)| moved.get(joint as usize).copied().unwrap_or(true))
            })
        };
        let moved_draws: Vec<(usize, bool)> = fresh_reaches
            .as_ref()
            .or(mesh.reaches.as_ref())
            .map(|all| all.iter().map(|reach| (reach.draw, reach_moved(reach))).collect())
            .unwrap_or_default();
        // Only what moved gets new bounds.
        let moved_bounds: Vec<(usize, Vec3, f32)> = fresh_reaches
            .as_ref()
            .or(mesh.reaches.as_ref())
            .map(|all| all.iter().filter(|reach| reach_moved(reach)).map(carry).collect())
            .unwrap_or_default();
        let errors = scopes(&self.device);
        let candidate = if reuse {
            if any_moved {
                self.queue
                    .write_buffer(&mesh._skin_buffers[0], 0, bytemuck::cast_slice(&palette));
            }
            None
        } else {
            Some(self.skin_binding(influences, &palette))
        };
        let saved_influences = if reuse {
            None
        } else {
            Some(influences.to_vec())
        };
        finish_scopes(errors)?;
        let mesh = self
            .mesh
            .as_mut()
            .ok_or_else(|| invalid("Scene released"))?;
        // A reused palette moved since the last frame; a fresh one starts still.
        mesh.posed = reuse && any_moved;
        if let Some((binding, buffers)) = candidate {
            mesh.skin_binding = binding;
            mesh._skin_buffers = buffers;
            mesh.influences = saved_influences.ok_or_else(|| invalid("Missing skin influences"))?;
            mesh.bone_count = bones.len();
        }
        let mut changed = !moved_bounds.is_empty() || fresh_reaches.is_some();
        for (index, center, radius) in moved_bounds {
            mesh.draws[index].center = center;
            mesh.draws[index].radius = radius;
        }
        let mut settled = false;
        if let Some(found) = fresh_reaches {
            // A new skin: everything that can bend starts awake.
            mesh.bends = vec![false; mesh.draws.len()];
            mesh.quiet = vec![0; mesh.draws.len()];
            for reach in &found {
                mesh.bends[reach.draw] = true;
            }
            mesh.reaches = Some(found);
        } else {
            for (draw, moved) in moved_draws {
                let quiet = &mut mesh.quiet[draw];
                *quiet = if moved { 0 } else { quiet.saturating_add(1) };
                let awake = *quiet < QUIET_POSES;
                if mesh.bends[draw] != awake {
                    mesh.bends[draw] = awake;
                    settled = true;
                }
            }
        }
        changed |= settled;
        if let (true, Some(table)) = (changed, mesh.table.as_mut()) {
            table.refresh(&mesh.draws, &mesh.bends, &self.queue);
        }
        mesh.pose = palette;
        // Something fell still or woke: the still shadows are drawn again,
        // with it or without it.
        if settled {
            self.shadow_key = [None; 2];
        }
        // Only the shadows of what bends are drawn again, and only when
        // something moved.
        self.shadow_moved |= any_moved;
        Ok(())
    }

    fn resize(&mut self, width: u32, height: u32, scale: f32) -> Result<()> {
        // Drawn at 50% to 200% of the picture: below 100% is faster, above
        // is supersampling for crisper edges and fine detail.
        let most = self.device.limits().max_texture_dimension_2d;
        if width > most || height > most {
            return Err(invalid(
                "The picture is bigger than this graphics card allows",
            ));
        }
        let inner = |side: u32| ((side as f32 * scale).round() as u32).clamp(16, most);
        let inner = (inner(width), inner(height));
        if self.output.as_ref().is_some_and(|output| {
            output.width == width && output.height == height && output.inner == inner
        }) {
            return Ok(());
        }
        let errors = scopes(&self.device);
        let picture = wgpu::Extent3d {
            width,
            height,
            depth_or_array_layers: 1,
        };
        // Only the drawing size changed (the automatic size stepping up or
        // down): the pictures at full size carry on, so the steady picture
        // keeps its earlier frames and nothing goes soft for a moment.
        let kept = self
            .output
            .as_ref()
            .filter(|output| output.width == width && output.height == height)
            .map(|output| {
                [
                    output.display.clone(),
                    output.resolved.clone(),
                    output.history.clone(),
                    output.depth_picture.clone(),
                ]
            });
        let keep = |index: usize| kept.as_ref().map(|pictures| pictures[index].clone());
        let (width, height) = inner;
        let size = wgpu::Extent3d {
            width,
            height,
            depth_or_array_layers: 1,
        };
        let color = self.device.create_texture(&wgpu::TextureDescriptor {
            label: Some("Aelo preview color"),
            size,
            mip_level_count: 1,
            sample_count: 1,
            dimension: wgpu::TextureDimension::D2,
            format: COLOR_FORMAT,
            usage: wgpu::TextureUsages::RENDER_ATTACHMENT | wgpu::TextureUsages::TEXTURE_BINDING,
            view_formats: &[],
        });
        let finished = |label: &'static str, usage: wgpu::TextureUsages| {
            self.device.create_texture(&wgpu::TextureDescriptor {
                label: Some(label),
                size: picture,
                mip_level_count: 1,
                sample_count: 1,
                dimension: wgpu::TextureDimension::D2,
                format: COLOR_FORMAT,
                usage,
                view_formats: &[],
            })
        };
        let display = keep(0).unwrap_or_else(|| {
            finished(
                "Aelo finished picture",
                wgpu::TextureUsages::RENDER_ATTACHMENT | wgpu::TextureUsages::COPY_SRC,
            )
        });
        let steady = |label: &'static str, usage: wgpu::TextureUsages| {
            self.device.create_texture(&wgpu::TextureDescriptor {
                label: Some(label),
                size: picture,
                mip_level_count: 1,
                sample_count: 1,
                dimension: wgpu::TextureDimension::D2,
                format: RESOLVE_FORMAT,
                usage,
                view_formats: &[],
            })
        };
        let resolved = keep(1).unwrap_or_else(|| {
            steady(
                "Aelo steady picture",
                wgpu::TextureUsages::RENDER_ATTACHMENT
                    | wgpu::TextureUsages::TEXTURE_BINDING
                    | wgpu::TextureUsages::COPY_SRC,
            )
        });
        let history = keep(2).unwrap_or_else(|| {
            steady(
                "Aelo earlier picture",
                wgpu::TextureUsages::TEXTURE_BINDING | wgpu::TextureUsages::COPY_DST,
            )
        });
        let depth_picture = keep(3).unwrap_or_else(|| {
            self.device.create_texture(&wgpu::TextureDescriptor {
                label: Some("Aelo packed depth"),
                size: picture,
                mip_level_count: 1,
                sample_count: 1,
                dimension: wgpu::TextureDimension::D2,
                format: DEPTH_PICTURE_FORMAT,
                usage: wgpu::TextureUsages::RENDER_ATTACHMENT | wgpu::TextureUsages::COPY_SRC,
                view_formats: &[],
            })
        });
        let depth = self.device.create_texture(&wgpu::TextureDescriptor {
            label: Some("Aelo preview depth"),
            size,
            mip_level_count: 1,
            sample_count: 1,
            dimension: wgpu::TextureDimension::D2,
            format: wgpu::TextureFormat::Depth32Float,
            usage: wgpu::TextureUsages::RENDER_ATTACHMENT
                | wgpu::TextureUsages::TEXTURE_BINDING
                | wgpu::TextureUsages::COPY_SRC,
            view_formats: &[],
        });
        let depth_before = self.device.create_texture(&wgpu::TextureDescriptor {
            label: Some("Aelo last frame's depth"),
            size,
            mip_level_count: 1,
            sample_count: 1,
            dimension: wgpu::TextureDimension::D2,
            format: wgpu::TextureFormat::Depth32Float,
            usage: wgpu::TextureUsages::TEXTURE_BINDING | wgpu::TextureUsages::COPY_DST,
            view_formats: &[],
        });
        let layer = |label: &'static str, size: wgpu::Extent3d| {
            self.device.create_texture(&wgpu::TextureDescriptor {
                label: Some(label),
                size,
                mip_level_count: 1,
                sample_count: 1,
                dimension: wgpu::TextureDimension::D2,
                format: GLOW_FORMAT,
                usage: wgpu::TextureUsages::RENDER_ATTACHMENT
                    | wgpu::TextureUsages::TEXTURE_BINDING,
                view_formats: &[],
            })
        };
        let half = wgpu::Extent3d {
            width: (width / 2).max(1),
            height: (height / 2).max(1),
            depth_or_array_layers: 1,
        };
        let glow = layer("Aelo glow layer", size);
        let motion = self.device.create_texture(&wgpu::TextureDescriptor {
            label: Some("Aelo motion layer"),
            size,
            mip_level_count: 1,
            sample_count: 1,
            dimension: wgpu::TextureDimension::D2,
            format: MOTION_FORMAT,
            usage: wgpu::TextureUsages::RENDER_ATTACHMENT | wgpu::TextureUsages::TEXTURE_BINDING,
            view_formats: &[],
        });
        let blur = [
            layer("Aelo glow spread", half),
            layer("Aelo glow spread", half),
        ];
        let corner_binding = self.device.create_bind_group(&wgpu::BindGroupDescriptor {
            label: Some("Aelo corner shading binding"),
            layout: &self.corner_layout,
            entries: &[wgpu::BindGroupEntry {
                binding: 0,
                resource: wgpu::BindingResource::TextureView(
                    &depth.create_view(&Default::default()),
                ),
            }],
        });
        let glow_binding = |source: &wgpu::Texture| {
            self.device.create_bind_group(&wgpu::BindGroupDescriptor {
                label: Some("Aelo glow binding"),
                layout: &self.glow_layout,
                entries: &[
                    wgpu::BindGroupEntry {
                        binding: 1,
                        resource: wgpu::BindingResource::TextureView(
                            &source.create_view(&Default::default()),
                        ),
                    },
                    wgpu::BindGroupEntry {
                        binding: 2,
                        resource: wgpu::BindingResource::Sampler(&self.post_sampler),
                    },
                ],
            })
        };
        let glow_bindings = [
            glow_binding(&glow),
            glow_binding(&blur[0]),
            glow_binding(&blur[1]),
        ];
        let view = |texture: &wgpu::Texture| texture.create_view(&Default::default());
        // Binding 3 is the earlier picture while smoothing, then the steady
        // picture while finishing.
        let screen_binding = |label: &'static str, picture: &wgpu::Texture| {
            self.device.create_bind_group(&wgpu::BindGroupDescriptor {
                label: Some(label),
                layout: &self.present_layout,
                entries: &[
                    wgpu::BindGroupEntry {
                        binding: 0,
                        resource: wgpu::BindingResource::TextureView(&view(&depth)),
                    },
                    wgpu::BindGroupEntry {
                        binding: 1,
                        resource: wgpu::BindingResource::TextureView(&view(&color)),
                    },
                    wgpu::BindGroupEntry {
                        binding: 2,
                        resource: wgpu::BindingResource::Sampler(&self.post_sampler),
                    },
                    wgpu::BindGroupEntry {
                        binding: 3,
                        resource: wgpu::BindingResource::TextureView(&view(picture)),
                    },
                    wgpu::BindGroupEntry {
                        binding: 4,
                        resource: wgpu::BindingResource::TextureView(&view(&motion)),
                    },
                    wgpu::BindGroupEntry {
                        binding: 5,
                        resource: wgpu::BindingResource::TextureView(&view(&depth_before)),
                    },
                ],
            })
        };
        let present_binding = screen_binding("Aelo smoothing binding", &history);
        let finish_binding = screen_binding("Aelo finishing binding", &resolved);
        let (width, height) = (picture.width, picture.height);
        let pitch = (width * 4).div_ceil(wgpu::COPY_BYTES_PER_ROW_ALIGNMENT)
            * wgpu::COPY_BYTES_PER_ROW_ALIGNMENT;
        let readback = self.device.create_buffer(&wgpu::BufferDescriptor {
            label: Some("Aelo preview readback"),
            size: pitch as u64 * height as u64,
            usage: wgpu::BufferUsages::COPY_DST | wgpu::BufferUsages::MAP_READ,
            mapped_at_creation: false,
        });
        let tile_count = (
            width.div_ceil(OCCLUSION_TILE),
            height.div_ceil(OCCLUSION_TILE),
        );
        let tiles = self.device.create_texture(&wgpu::TextureDescriptor {
            label: Some("Aelo depth blocks"),
            size: wgpu::Extent3d {
                width: tile_count.0,
                height: tile_count.1,
                depth_or_array_layers: 1,
            },
            mip_level_count: 1,
            sample_count: 1,
            dimension: wgpu::TextureDimension::D2,
            format: wgpu::TextureFormat::R32Float,
            usage: wgpu::TextureUsages::RENDER_ATTACHMENT | wgpu::TextureUsages::COPY_SRC,
            view_formats: &[],
        });
        let tile_pitch = (tile_count.0 * 4).div_ceil(wgpu::COPY_BYTES_PER_ROW_ALIGNMENT)
            * wgpu::COPY_BYTES_PER_ROW_ALIGNMENT;
        let tile_readback = self.device.create_buffer(&wgpu::BufferDescriptor {
            label: Some("Aelo depth blocks readback"),
            size: u64::from(tile_pitch) * u64::from(tile_count.1),
            usage: wgpu::BufferUsages::COPY_DST | wgpu::BufferUsages::MAP_READ,
            mapped_at_creation: false,
        });
        finish_scopes(errors)?;
        // A reading still on its way used the old target; let it go.
        self.reading = None;
        self.occlusion_reading = None;
        self.occlusion = None;
        // The new depth copy holds nothing yet.
        self.depth_before = None;
        self.output = Some(Output {
            color,
            depth,
            depth_before,
            glow,
            motion,
            blur,
            corner_binding,
            glow_bindings,
            readback,
            display,
            resolved,
            history,
            depth_picture,
            tiles,
            tile_readback,
            tile_count,
            tile_pitch,
            present_binding,
            finish_binding,
            width,
            height,
            inner,
            pitch,
        });
        if kept.is_none() {
            self.blended = 0;
        }
        Ok(())
    }

    /// Draws a frame with automatic exposure. A new scene settles within the
    /// first frame (up to two corrective passes); later frames ease halfway
    /// toward the target, so moving the camera never makes it flicker.
    /// Particles drawn from the next frame on, until the next call.
    pub fn set_particles(&mut self, list: &[Particle]) {
        self.particles.clear();
        self.particles.extend_from_slice(list);
    }

    /// Particle ribbons drawn from the next frame on, until the next call.
    pub fn set_ribbons(&mut self, list: &[crate::Ribbon]) {
        self.ribbons.clear();
        self.ribbons.extend_from_slice(list);
    }

    /// Copies each projector light's picture into its layer of
    /// `projector_maps`, with its smaller copies, when the picture changed.
    fn refresh_projectors(&mut self) -> Result<()> {
        let Some(mesh) = self.mesh.as_ref() else {
            return Ok(());
        };
        let env = &self.environment;
        let count = if env.enabled != 0 {
            (env.light_count as usize).min(MAX_LIGHTS)
        } else {
            0
        };
        // The last two textures are the white and flat stand-ins.
        let real = mesh._textures.len().saturating_sub(2);
        let errors = scopes(&self.device);
        let mut encoder: Option<wgpu::CommandEncoder> = None;
        for slot in 0..MAX_LIGHTS {
            let texture = env.projector_textures[slot];
            let wanted = (slot < count
                && texture != crate::NO_TEXTURE
                && (texture as usize) < real
                && env.spots[slot][3] > 0.0)
                .then_some((self.scene_number, texture));
            if wanted.is_none() || self.projector_held[slot] == wanted {
                self.projector_held[slot] = wanted;
                continue;
            }
            let source = &mesh._textures[texture as usize];
            let encoder = encoder.get_or_insert_with(|| {
                self.device
                    .create_command_encoder(&wgpu::CommandEncoderDescriptor {
                        label: Some("Aelo projector pictures"),
                    })
            });
            let layer = |level: u32| {
                self.projector_maps
                    .create_view(&wgpu::TextureViewDescriptor {
                        dimension: Some(wgpu::TextureViewDimension::D2),
                        base_mip_level: level,
                        mip_level_count: Some(1),
                        base_array_layer: slot as u32,
                        array_layer_count: Some(1),
                        ..Default::default()
                    })
            };
            // The picture itself, then each smaller copy from the one before.
            for level in 0..PROJECTOR_LEVELS {
                let read = if level == 0 {
                    source.create_view(&Default::default())
                } else {
                    layer(level - 1)
                };
                let binding = self.device.create_bind_group(&wgpu::BindGroupDescriptor {
                    label: Some("Aelo projector copy binding"),
                    layout: &self.glow_layout,
                    entries: &[
                        wgpu::BindGroupEntry {
                            binding: 1,
                            resource: wgpu::BindingResource::TextureView(&read),
                        },
                        wgpu::BindGroupEntry {
                            binding: 2,
                            resource: wgpu::BindingResource::Sampler(&self.picture_sampler),
                        },
                    ],
                });
                let write = layer(level);
                let mut pass = encoder.begin_render_pass(&wgpu::RenderPassDescriptor {
                    label: Some("Aelo projector copy"),
                    color_attachments: &[Some(wgpu::RenderPassColorAttachment {
                        view: &write,
                        depth_slice: None,
                        resolve_target: None,
                        ops: wgpu::Operations {
                            load: wgpu::LoadOp::Clear(wgpu::Color::BLACK),
                            store: wgpu::StoreOp::Store,
                        },
                    })],
                    depth_stencil_attachment: None,
                    timestamp_writes: None,
                    occlusion_query_set: None,
                    multiview_mask: None,
                });
                pass.set_pipeline(&self.projector_copy);
                pass.set_bind_group(3, &binding, &[]);
                pass.draw(0..3, 0..1);
            }
            let size = source.size();
            self.projector_aspect[slot] = size.width as f32 / size.height.max(1) as f32;
            self.projector_held[slot] = wanted;
        }
        if let Some(encoder) = encoder {
            self.queue.submit([encoder.finish()]);
        }
        finish_scopes(errors)
    }

    /// Builds this frame's particle squares, facing the camera, farthest
    /// first, in runs that share a picture.
    fn prepare_particles(&mut self, frame: &Frame) -> Result<()> {
        self.particle_runs.clear();
        let Some(mesh) = self.mesh.as_ref() else {
            return Ok(());
        };
        if self.particles.is_empty() && self.ribbons.is_empty() {
            return Ok(());
        }
        if self.particle_scene != self.scene_number {
            self.particle_bindings.clear();
            self.particle_scene = self.scene_number;
        }
        let eye = Vec3::from_array(frame.eye);
        let forward = (Vec3::from_array(frame.target) - eye).normalize_or_zero();
        let camera_up = Vec3::from_array(frame.up).normalize_or_zero();
        let real = mesh._textures.len().saturating_sub(2);
        let picture = |texture: u32| {
            if texture == crate::NO_TEXTURE || texture as usize >= real {
                crate::NO_TEXTURE
            } else {
                texture
            }
        };
        // Squares and ribbons share one list, farthest first, so see-through
        // ones blend in the right order. Past the budget the farthest go.
        let mut order: Vec<(f32, usize, bool)> = self
            .particles
            .iter()
            .enumerate()
            .filter(|(_, p)| {
                let ahead = (Vec3::from_array(p.position) - eye).dot(forward);
                p.color[3] > 0.0 && ahead > -p.size[0].max(p.size[1])
            })
            .map(|(index, p)| (Vec3::from_array(p.position).distance_squared(eye), index, false))
            .collect();
        order.extend(self.ribbons.iter().enumerate().filter_map(|(index, r)| {
            let [this, earlier] = r.ends.map(Vec3::from_array);
            let middle = (this + earlier) * 0.5;
            let reach = this.distance(earlier) * 0.5
                + Vec3::from_array(r.across[0]).length().max(Vec3::from_array(r.across[1]).length());
            let ahead = (middle - eye).dot(forward);
            (r.colors[0][3].max(r.colors[1][3]) > 0.0 && ahead > -reach)
                .then(|| (middle.distance_squared(eye), index, true))
        }));
        order.sort_by(|a, b| b.0.total_cmp(&a.0));
        let skip = order.len().saturating_sub(crate::MAX_PARTICLES);
        let mut corners = Vec::with_capacity((order.len() - skip) * 4);
        for (quad, &(_, index, ribbon)) in order[skip..].iter().enumerate() {
            let (texture, flags) = if ribbon {
                let r = &self.ribbons[index];
                let emissive = f32::from(u8::from(r.flags & PARTICLE_EMISSIVE != 0));
                let adding = f32::from(u8::from(r.flags & PARTICLE_ADDITIVE != 0));
                // The earlier end is the picture's left edge, this end its
                // right; corners in the same order as a square's.
                for (end, side, uv) in [
                    (1, -1.0, [0.0, 0.0]),
                    (0, -1.0, [1.0, 0.0]),
                    (1, 1.0, [0.0, 1.0]),
                    (0, 1.0, [1.0, 1.0]),
                ] {
                    let position = Vec3::from_array(r.ends[end])
                        + Vec3::from_array(r.across[end]) * side;
                    corners.push(ParticleCorner {
                        position: position.to_array(),
                        glow: r.glows[end],
                        color: r.colors[end],
                        uv,
                        emissive,
                        adding,
                    });
                }
                (r.texture, r.flags)
            } else {
                let p = &self.particles[index];
                let centre = Vec3::from_array(p.position);
                let to = (centre - eye).normalize_or(forward);
                // Squares face the eye; one that follows its motion keeps its
                // top along the way it travels.
                let way = Vec3::from_array(p.direction);
                let along = way - to * way.dot(to);
                let (right, top) = if along.length_squared() > 1e-12 {
                    let top = along.normalize();
                    (to.cross(top), top)
                } else {
                    let right = to.cross(camera_up).try_normalize().unwrap_or_else(|| {
                        forward.cross(Vec3::Z).try_normalize().unwrap_or(Vec3::X)
                    });
                    (right, right.cross(to))
                };
                let half_right = right * p.size[0] * 0.5;
                let half_top = top * p.size[1] * 0.5;
                let emissive = f32::from(u8::from(p.flags & PARTICLE_EMISSIVE != 0));
                let adding = f32::from(u8::from(p.flags & PARTICLE_ADDITIVE != 0));
                for (x, y) in [(-1.0, -1.0), (1.0, -1.0), (-1.0, 1.0), (1.0, 1.0)] {
                    corners.push(ParticleCorner {
                        position: (centre + half_right * x + half_top * y).to_array(),
                        glow: p.glow,
                        color: p.color,
                        uv: [(x + 1.0) * 0.5, (y + 1.0) * 0.5],
                        emissive,
                        adding,
                    });
                }
                (p.texture, p.flags)
            };
            let texture = picture(texture);
            let adding = flags & PARTICLE_ADDITIVE != 0;
            match self.particle_runs.last_mut() {
                Some(run) if run.texture == texture && run.adding == adding => run.count += 1,
                _ => self.particle_runs.push(ParticleRun {
                    texture,
                    adding,
                    first: quad as u32,
                    count: 1,
                }),
            }
        }
        if corners.is_empty() {
            return Ok(());
        }
        let errors = scopes(&self.device);
        for run in &self.particle_runs {
            if self.particle_bindings.contains_key(&run.texture) {
                continue;
            }
            let view = if run.texture == crate::NO_TEXTURE {
                self.particle_dot.create_view(&Default::default())
            } else {
                mesh._textures[run.texture as usize].create_view(&Default::default())
            };
            let binding = self.device.create_bind_group(&wgpu::BindGroupDescriptor {
                label: Some("Aelo particle picture"),
                layout: &self.particle_layout,
                entries: &[
                    wgpu::BindGroupEntry {
                        binding: 0,
                        resource: wgpu::BindingResource::TextureView(&view),
                    },
                    wgpu::BindGroupEntry {
                        binding: 1,
                        resource: wgpu::BindingResource::Sampler(&self.picture_sampler),
                    },
                ],
            });
            self.particle_bindings.insert(run.texture, binding);
        }
        let bytes: &[u8] = bytemuck::cast_slice(&corners);
        let fits = self
            .particle_corners
            .as_ref()
            .is_some_and(|buffer| buffer.size() >= bytes.len() as u64);
        if !fits {
            self.particle_corners = Some(self.device.create_buffer(&wgpu::BufferDescriptor {
                label: Some("Aelo particle corners"),
                size: (bytes.len() as u64).next_power_of_two(),
                usage: wgpu::BufferUsages::VERTEX | wgpu::BufferUsages::COPY_DST,
                mapped_at_creation: false,
            }));
        }
        if let Some(buffer) = self.particle_corners.as_ref() {
            self.queue.write_buffer(buffer, 0, bytes);
        }
        finish_scopes(errors)
    }

    pub fn render(&mut self, frame: &Frame, matrix: Mat4) -> Result<()> {
        self.refresh_projectors()?;
        self.prepare_particles(frame)?;
        let first = self.adapted.is_none();
        let mut exposure = self.adapted.unwrap_or_else(|| exposure(&self.environment));
        // Frames copied out read their own brightness into the same buffer,
        // so a reading still on its way must land first.
        if self.reading.is_some() && (frame.flags & crate::TO_SHARE == 0 || first) {
            self.device
                .poll(wgpu::PollType::Wait {
                    submission_index: None,
                    timeout: Some(Duration::from_secs(2)),
                })
                .map_err(gpu_error)?;
        }
        let late = self.collect_reading();
        self.collect_occlusion();
        if let Some(timer) = self.timer.as_mut() {
            timer.collect();
        }
        let mut key = self.draw_frame(frame, matrix, exposure)?.or(late);
        if first {
            for _ in 0..2 {
                let Some(measured) = key else { break };
                let next = adapt(exposure, measured, self.environment.tone);
                if (next / exposure - 1.0).abs() < 0.15 {
                    break;
                }
                exposure = next;
                key = self.draw_frame(frame, matrix, exposure)?;
            }
        }
        // A fresh scene with smooth edges blends a few shifted frames at
        // once, so a still capture is smooth from its first picture.
        if first && self.environment.quality[1] > 0.5 {
            // Frames from the exposure search are left out of the blend.
            self.blended = 0;
            for _ in 0..STILL_FRAMES {
                key = self.draw_frame(frame, matrix, exposure)?;
            }
        }
        self.adapted = Some(key.map_or(exposure, |k| {
            exposure + (adapt(exposure, k, self.environment.tone) - exposure) * 0.5
        }));
        if frame.flags & crate::TO_SHARE != 0 {
            self.hand_over(frame)?;
        }
        Ok(())
    }

    /// Makes (or remakes) the picture shared with OpenGL at this size.
    pub fn share(&mut self, width: u32, height: u32) -> Result<share::Handles> {
        if self.share.take().is_some() {
            // The old picture may still be signalled by a submission.
            self.device
                .poll(wgpu::PollType::Wait {
                    submission_index: None,
                    timeout: Some(Duration::from_secs(2)),
                })
                .map_err(gpu_error)?;
        }
        let (made, handles) = share::create(&self.device, width, height)?;
        self.share = Some(made);
        self.share_used = false;
        Ok(handles)
    }

    /// The shared picture's pixels, top row first (tests only).
    #[cfg(test)]
    pub fn read_share(&self) -> Vec<u8> {
        let shared = self.share.as_ref().expect("no shared picture");
        let pitch = (shared.width * 4).div_ceil(256) * 256;
        let buffer = self.device.create_buffer(&wgpu::BufferDescriptor {
            label: Some("Aelo shared picture check"),
            size: u64::from(pitch * shared.height),
            usage: wgpu::BufferUsages::COPY_DST | wgpu::BufferUsages::MAP_READ,
            mapped_at_creation: false,
        });
        let mut encoder = self.device.create_command_encoder(&Default::default());
        encoder.copy_texture_to_buffer(
            shared.texture.as_image_copy(),
            wgpu::TexelCopyBufferInfo {
                buffer: &buffer,
                layout: wgpu::TexelCopyBufferLayout {
                    offset: 0,
                    bytes_per_row: Some(pitch),
                    rows_per_image: None,
                },
            },
            wgpu::Extent3d {
                width: shared.width,
                height: shared.height,
                depth_or_array_layers: 1,
            },
        );
        self.queue.submit([encoder.finish()]);
        buffer.slice(..).map_async(wgpu::MapMode::Read, |_| {});
        self.device
            .poll(wgpu::PollType::wait_indefinitely())
            .unwrap();
        let mapped = buffer.slice(..).get_mapped_range().unwrap();
        let row = shared.width as usize * 4;
        (0..shared.height as usize)
            .flat_map(|y| mapped[y * pitch as usize..][..row].to_vec())
            .collect()
    }

    /// Copies the finished picture into the shared one and signals OpenGL.
    /// Whether this frame's depth rides in the shared picture: shared, and the
    /// picture is at least twice the frame's height.
    fn share_has_depth(&self, frame: &Frame) -> bool {
        frame.flags & crate::TO_SHARE != 0
            && self
                .share
                .as_ref()
                .is_some_and(|shared| shared.height >= frame.height * 2)
    }

    fn hand_over(&mut self, frame: &Frame) -> Result<()> {
        let (Some(output), Some(shared)) = (self.output.as_ref(), self.share.as_ref()) else {
            return Err(invalid(
                "Call aelo_renderer_share before drawing a shared frame",
            ));
        };
        // The frame fills the shared picture's top-left corner, so callers
        // that need power-of-two textures can keep one picture as it resizes.
        if frame.width > shared.width || frame.height > shared.height {
            return Err(invalid("The frame is bigger than the shared picture"));
        }
        let errors = scopes(&self.device);
        let mut encoder = self
            .device
            .create_command_encoder(&wgpu::CommandEncoderDescriptor {
                label: Some("Aelo hand over"),
            });
        let whole = wgpu::Extent3d {
            width: frame.width,
            height: frame.height,
            depth_or_array_layers: 1,
        };
        encoder.copy_texture_to_texture(
            output.display.as_image_copy(),
            shared.texture.as_image_copy(),
            whole,
        );
        // The packed depth goes straight below the frame.
        if self.share_has_depth(frame) {
            encoder.copy_texture_to_texture(
                output.depth_picture.as_image_copy(),
                wgpu::TexelCopyTextureInfo {
                    texture: &shared.texture,
                    mip_level: 0,
                    origin: wgpu::Origin3d {
                        x: 0,
                        y: frame.height,
                        z: 0,
                    },
                    aspect: wgpu::TextureAspect::All,
                },
                whole,
            );
        }
        if frame.flags & crate::AFTER_READ != 0 && self.share_used {
            share::wait_on_next_submit(&self.queue, shared);
        }
        share::signal_on_next_submit(&self.queue, shared);
        let submission = self.queue.submit([encoder.finish()]);
        self.share_used = true;
        // The frame counts as handed over only once the graphics card has
        // finished it. OpenGL then waits on a signal that has already come:
        // if this device were lost first, OpenGL would wait for it forever,
        // and Windows would reset the whole graphics driver (OpenGL's
        // textures and menus come back as garbage). A failure here stays
        // Rust's own: OpenGL keeps the world.
        let finished = self.device.poll(wgpu::PollType::Wait {
            submission_index: Some(submission),
            timeout: Some(Duration::from_secs(2)),
        });
        finish_scopes(errors)?;
        finished.map_err(gpu_error)?;
        Ok(())
    }

    /// The brightness of an earlier shared frame, once the GPU has sent it
    /// back. Never waits.
    fn collect_reading(&mut self) -> Option<Metering> {
        let state = self.reading.as_ref()?;
        let _ = self.device.poll(wgpu::PollType::Poll);
        let output = self.output.as_ref()?;
        match state.load(std::sync::atomic::Ordering::Acquire) {
            0 => None,
            1 => {
                self.reading = None;
                let (width, height) = self.reading_size;
                let key = output
                    .readback
                    .slice(..)
                    .get_mapped_range()
                    .ok()
                    .and_then(|mapped| frame_key(&mapped, width, height, output.pitch));
                output.readback.unmap();
                key
            }
            _ => {
                self.reading = None;
                output.readback.unmap();
                None
            }
        }
    }

    /// Depth blocks of an earlier frame, once the GPU has sent them back.
    /// Never waits.
    fn collect_occlusion(&mut self) {
        let Some((state, matrix, eye, scene, frame)) = self.occlusion_reading.as_ref() else {
            return;
        };
        let (state, matrix, eye, scene, frame) = (
            state.load(std::sync::atomic::Ordering::Acquire),
            *matrix,
            *eye,
            *scene,
            *frame,
        );
        let Some(output) = self.output.as_ref() else {
            return;
        };
        if state == 0 {
            let _ = self.device.poll(wgpu::PollType::Poll);
            return;
        }
        let (columns, rows) = output.tile_count;
        let depths = (state == 1)
            .then(|| output.tile_readback.slice(..).get_mapped_range().ok())
            .flatten()
            .map(|mapped| {
                (0..rows as usize)
                    .flat_map(|row| {
                        mapped[row * output.tile_pitch as usize..][..columns as usize * 4]
                            .as_chunks::<4>()
                            .0
                            .iter()
                            .map(|&bytes| f32::from_le_bytes(bytes))
                            .collect::<Vec<f32>>()
                    })
                    .collect::<Vec<f32>>()
            });
        output.tile_readback.unmap();
        let inner = output.inner;
        self.occlusion_reading = None;
        self.occlusion = depths
            .filter(|_| scene == self.scene_number)
            .map(|depths| Occlusion {
                depths,
                tiles: (columns, rows),
                inner,
                matrix,
                eye,
                scene,
                frame,
            });
        if let (Some(blocks), Some(table)) = (self.occlusion.as_ref(), self.table.as_mut()) {
            let bytes: &[u8] = bytemuck::cast_slice(&blocks.depths);
            if bytes.len() as u64 > table.blocks.size() {
                table.blocks = self.device.create_buffer(&wgpu::BufferDescriptor {
                    label: Some("Aelo depth blocks"),
                    size: (bytes.len() as u64).next_power_of_two(),
                    usage: wgpu::BufferUsages::STORAGE | wgpu::BufferUsages::COPY_DST,
                    mapped_at_creation: false,
                });
            }
            if !bytes.is_empty() {
                self.queue.write_buffer(&table.blocks, 0, bytes);
            }
        }
    }

    fn draw_frame(
        &mut self,
        frame: &Frame,
        matrix: Mat4,
        exposure: f32,
    ) -> Result<Option<Metering>> {
        if self.mesh.is_none() {
            return Err(invalid("Capture a scene before rendering"));
        }
        if let (true, Some(table)) = (
            self.table_on,
            self.mesh.as_mut().and_then(|mesh| mesh.table.as_mut()),
        ) {
            table.sort_near(Vec3::from_array(frame.eye), &self.queue);
        }
        let scale = self.environment.quality[0];
        self.resize(frame.width, frame.height, scale)?;
        let output = self
            .output
            .as_ref()
            .ok_or_else(|| gpu_error("Preview target missing"))?;
        let mesh = self
            .mesh
            .as_ref()
            .ok_or_else(|| gpu_error("Preview mesh missing"))?;
        let errors = scopes(&self.device);
        let table = self
            .table
            .as_ref()
            .filter(|_| self.table_on)
            .zip(mesh.table.as_ref());
        let env = &self.environment;
        // Sun or moon shadows in world scenes, from a square map around the
        // part of the scene in front of the camera.
        let world = env.enabled != 0;
        let towards = Vec3::new(
            env.sun_direction[0],
            env.sun_direction[1],
            env.sun_direction[2],
        )
        .normalize_or_zero();
        // Shadows switched off in the viewer's Graphics settings: none at all.
        let shadows = world && towards.z > 0.08 && env.options & crate::ENVIRONMENT_NO_SHADOWS == 0;
        let eye = Vec3::from_array(frame.eye);
        // The reflection view is redrawn for a new scene or a moved camera.
        // A new scene draws all six faces at once; after a move, the faces
        // catch up a couple at a time over the next frames, all from where
        // that catching up began: a set is finished before the next starts,
        // so while walking its faces never come from different places.
        let probe_busy = self.probe_pending != 0 && self.probe_eye.is_some();
        let probe_moved =
            !probe_busy && self.probe_eye.is_none_or(|at| at.distance(eye) > 0.05);
        let probe_at = match self.probe_eye {
            Some(at) if !probe_moved => at,
            _ => eye,
        };
        let probe_waiting = if probe_moved {
            0b11_1111
        } else {
            self.probe_pending
        };
        let probe_faces = if self.probe_eye.is_none() {
            probe_waiting
        } else {
            (0..PROBE_FACES_PER_FRAME).fold(0, |faces, _| {
                let left = probe_waiting & !faces;
                faces | (left & left.wrapping_neg())
            })
        };
        let probe_due = probe_faces != 0 && self.environment.lighting[3] > 0.5;
        // Room size used to place reflections: about six metres in a world
        // capture, effectively far away for a single object or avatar.
        let room = if world { 6.0 / 32.0 } else { 4.0 };
        let direction = (Vec3::from_array(frame.target) - eye).normalize_or_zero();
        // Each layer sits a little ahead of the camera, kept on a coarse
        // grid, so small camera moves reuse the same shadow map instead of
        // redrawing it (and its edges hold still).
        let up = if towards.z.abs() > 0.95 {
            Vec3::Y
        } else {
            Vec3::Z
        };
        let layer = |index: usize| {
            let (reach, step, lift) = (SHADOW_REACH[index], SHADOW_STEP[index], SHADOW_LIFT[index]);
            let centre = ((eye + direction * reach * 0.5) / step).round() * step;
            Mat4::orthographic_rh(-reach, reach, -reach, reach, 0.0, lift + reach * 2.0)
                * Mat4::look_at_rh(centre + towards * lift, centre, up)
        };
        let (shadow, shadow_far) = (layer(0), layer(1));
        // Texel size in scene units, and a depth bias of most of a texel.
        let texel = |index: usize| 2.0 * SHADOW_REACH[index] / SHADOW_SIZE as f32;
        let bias =
            |index: usize| 0.8 * texel(index) / (SHADOW_LIFT[index] + SHADOW_REACH[index] * 2.0);
        // Smooth edges: each frame is shifted by a fraction of a pixel and
        // blended with the frames before it.
        let smooth = env.quality[1] > 0.5;
        let reflections = env.lighting[3] > 0.5;
        let (jitter_x, jitter_y) = if smooth {
            // Drawn smaller than the picture, more shifted positions so every
            // picture pixel gets a sample near its middle now and then.
            let (inner_width, inner_height) = output.inner;
            let ratio = frame.width as f32 / inner_width.max(1) as f32;
            let positions = ((8.0 * ratio * ratio).ceil() as u32).clamp(8, 32);
            let index = self.frame_index % positions + 1;
            (
                (halton(index, 2) - 0.5) * 2.0 / inner_width as f32,
                (halton(index, 3) - 0.5) * 2.0 / inner_height as f32,
            )
        } else {
            (0.0, 0.0)
        };
        let shifted = Mat4::from_translation(Vec3::new(jitter_x, jitter_y, 0.0)) * matrix;
        let history = smooth && self.blended > 0 && self.previous_view.is_some();
        // The share of this frame in the steady picture: all of the first,
        // half of the second and so on, down to 8%. The shader lets this frame
        // count a little more on fast turns, measured per pixel.
        let share = if history {
            (1.0 / (self.blended + 1) as f32).max(0.08)
        } else {
            1.0
        };
        // Textures read the detail the picture can show: drawn larger than the
        // picture, they read at the picture's own size, since finer detail
        // than its pixels only shimmers. While smoothing, half a level sharper
        // (and sharper still when drawn smaller); the earlier frames even out
        // the extra shimmer.
        let texture_bias = {
            let (inner_width, _) = output.inner;
            let drawn = inner_width as f32 / frame.width.max(1) as f32;
            let size = drawn.log2().max(0.0);
            if smooth {
                (drawn.log2() - 0.5).max(-1.5)
            } else {
                size
            }
        };
        // Where the sun sits on screen, for light rays through gaps.
        let sun_clip = matrix * (eye + towards * 1000.0).extend(1.0);
        let sun_seen = world && towards.z > -0.05 && sun_clip.w > 0.0;
        let sun_screen = if sun_seen {
            glam::Vec2::new(
                sun_clip.x / sun_clip.w * 0.5 + 0.5,
                0.5 - sun_clip.y / sun_clip.w * 0.5,
            )
        } else {
            glam::Vec2::splat(0.5)
        };
        let camera_data = CameraUniform {
            view_projection: shifted.to_cols_array(),
            inverse_view_projection: shifted.inverse().to_cols_array(),
            light: env.sun_direction,
            sun: env.sun_color,
            ambient: env.ambient,
            eye: [frame.eye[0], frame.eye[1], frame.eye[2], 1.0],
            sky: env.sky_color,
            horizon: env.horizon_color,
            fog: env.fog_color_density,
            options: [
                env.enabled as f32,
                env.parameters[0],
                env.parameters[1],
                env.parameters[2],
            ],
            water: env.water_color,
            grade: {
                let surfaces = exposure;
                let count = if env.enabled != 0 { env.light_count } else { 0 };
                [surfaces, surfaces.sqrt(), count as f32, env.parameters[3]]
            },
            lights: {
                let mut rows = [[0.0; 4]; 16];
                for (index, light) in env.lights.iter().enumerate() {
                    rows[index * 2].copy_from_slice(&light[..4]);
                    rows[index * 2 + 1].copy_from_slice(&light[4..]);
                }
                rows
            },
            shadow: shadow.to_cols_array(),
            shadow_info: [
                f32::from(u8::from(shadows)),
                texel(0),
                bias(0),
                env.lighting[0],
            ],
            post: [
                env.lighting[1],
                if world { 0.8 / 32.0 } else { 0.03 },
                env.lighting[2],
                // Seconds for texture animation, starting over each hour.
                self.started.elapsed().as_secs_f32() % 3600.0,
            ],
            probe: [
                f32::from(u8::from(reflections)),
                room,
                (PROBE_LEVELS - 1) as f32,
                0.0,
            ],
            probe_at: [probe_at.x, probe_at.y, probe_at.z, 1.0],
            curve: env.curve,
            look: env.grade,
            levels: env.levels,
            effects: [env.quality[2], env.finish[1], env.finish[0], env.quality[3]],
            jitter: [jitter_x, jitter_y, f32::from(u8::from(history)), share],
            previous: self.previous_view.unwrap_or(matrix).to_cols_array(),
            shadow_far: shadow_far.to_cols_array(),
            cascade: [texel(1), bias(1), texture_bias, f32::from(u8::from(smooth))],
            rays: [
                if sun_seen { env.finish[2] } else { 0.0 },
                env.finish[3],
                sun_screen.x,
                sun_screen.y,
            ],
            spots: env.spots,
            before: match self.depth_before {
                Some((near, far)) if history => [1.0, near, far, 0.0],
                _ => [0.0; 4],
            },
            // A projector's picture only once its layer holds it.
            projectors: std::array::from_fn(|slot| {
                let held = self.projector_held[slot].is_some_and(|(scene, texture)| {
                    scene == self.scene_number && texture == env.projector_textures[slot]
                });
                let way = env.projectors[slot];
                if held {
                    [way[0], way[1], way[2], self.projector_aspect[slot]]
                } else {
                    [0.0; 4]
                }
            }),
            ambiance: {
                let mut rows = [[0.0; 4]; 2];
                for (slot, projector) in env.projectors.iter().enumerate() {
                    rows[slot / 4][slot % 4] = projector[3];
                }
                rows
            },
            waves: env.waves,
            ripples: env.ripples,
        };
        self.queue
            .write_buffer(&self.camera, 0, bytemuck::bytes_of(&camera_data));
        if probe_due {
            // The reflection view: the scene in all six directions from the
            // camera, drawn without exposure and without reflections of its own.
            let lens = probe_lens(world);
            for (face, buffer) in (0u32..).zip(&self.probe_cameras) {
                let view_projection = lens * face_view(probe_at, face);
                let face_data = CameraUniform {
                    view_projection: view_projection.to_cols_array(),
                    inverse_view_projection: view_projection.inverse().to_cols_array(),
                    eye: [probe_at.x, probe_at.y, probe_at.z, 1.0],
                    probe: [0.0, room, 0.0, 1.0],
                    // The reflection view is neither smoothed nor sharpened.
                    cascade: [camera_data.cascade[0], camera_data.cascade[1], 0.0, 0.0],
                    ..camera_data
                };
                self.queue
                    .write_buffer(buffer, 0, bytemuck::bytes_of(&face_data));
            }
        }
        let color_view = output.color.create_view(&Default::default());
        let depth_view = output.depth.create_view(&Default::default());
        let glow_view = output.glow.create_view(&Default::default());
        let motion_view = output.motion.create_view(&Default::default());
        let blur_views = [
            output.blur[0].create_view(&Default::default()),
            output.blur[1].create_view(&Default::default()),
        ];
        let seen = view_planes(matrix);
        let pixel = 2.0 * (frame.fov_y_radians * 0.5).tan() / frame.height.max(1) as f32;
        let mut transparent: Vec<usize> = mesh
            .draws
            .iter()
            .enumerate()
            .filter_map(|(index, draw)| (draw.flags & ALPHA_BLEND != 0).then_some(index))
            .collect();
        // Solid surfaces in runs that share a material, nearest runs first so
        // the depth test skips hidden pixels early; anything under a pixel in
        // size is left out.
        // Objects wholly behind what an earlier frame showed from this same
        // spot are skipped. Only while the camera stands still (turning is
        // fine), so nothing ever pops in late.
        let blocks = self.occlusion.as_ref().filter(|blocks| {
            blocks.scene == self.scene_number
                && blocks.eye.distance(eye) < OCCLUSION_STILL
                && self.frame_index.wrapping_sub(blocks.frame) <= OCCLUSION_FRESH
        });
        let hidden = |draw: &MaterialDraw| blocks.is_some_and(|blocks| blocks.hides(draw));
        // With a shared table the graphics card picks them instead.
        let solid_runs = if table.is_some() {
            Vec::new()
        } else {
            let solid: Vec<usize> = mesh
                .draws
                .iter()
                .enumerate()
                .filter_map(|(index, draw)| {
                    (draw.flags & ALPHA_BLEND == 0
                        && in_view(&seen, draw)
                        && !too_small(draw, eye, pixel)
                        && !hidden(draw))
                    .then_some(index)
                })
                .collect();
            draw_runs(&mesh.draws, &solid, eye, direction)
        };
        transparent.sort_by(|&left, &right| {
            let left_depth = (mesh.draws[left].center - eye).dot(direction);
            let right_depth = (mesh.draws[right].center - eye).dot(direction);
            right_depth.total_cmp(&left_depth)
        });
        let glowing = mesh.draws.iter().any(|draw| draw.glows)
            || env.finish[0] > 0.0
            || (!self.particle_runs.is_empty()
                && (self.particles.iter().any(|p| p.glow > 0.0)
                    || self.ribbons.iter().any(|r| r.glows[0].max(r.glows[1]) > 0.0)));
        let packed_view = output.depth_picture.create_view(&Default::default());
        let display_view = output.display.create_view(&Default::default());
        let resolved_view = output.resolved.create_view(&Default::default());
        let tiles_view = output.tiles.create_view(&Default::default());
        let attach = |view, load| {
            Some(wgpu::RenderPassColorAttachment {
                view,
                depth_slice: None,
                resolve_target: None,
                ops: wgpu::Operations {
                    load,
                    store: wgpu::StoreOp::Store,
                },
            })
        };
        let mut encoder = self
            .device
            .create_command_encoder(&wgpu::CommandEncoderDescriptor {
                label: Some("Aelo preview commands"),
            });
        // Stage times, when the last reading has come back.
        let stamps = self
            .timer
            .as_ref()
            .filter(|timer| timer.waiting.is_none())
            .map(|timer| timer.set.clone());
        let stamp = |encoder: &mut wgpu::CommandEncoder, index: u32| {
            if let Some(set) = stamps.as_ref() {
                encoder.write_timestamp(set, index);
            }
        };
        stamp(&mut encoder, 0);
        // The shadows of what never moves are drawn again only when their sun
        // view moved; those of avatars and other bending things go on top of
        // a copy of them after each new pose.
        let shadow_key = [shadow.to_cols_array(), shadow_far.to_cols_array()];
        let shadow_fresh =
            [0, 1].map(|index| shadows && self.shadow_key[index] != Some(shadow_key[index]));
        let bending = mesh.bends.iter().any(|&bends| bends);
        // Avatars near the camera throw their shadows only where the near
        // layer alone shades, so the far layer skips them: they are drawn
        // there again after every pose, which is most of the shadow cost.
        let core = near_core(shadow);
        // With a shared table, one pass on the graphics card writes every
        // view's draw list: the same view, size and hidden-object tests as
        // the one-at-a-time path, for every face at once.
        if let Some((parts, listed)) = table.filter(|(_, listed)| listed.opaque > 0) {
            let idle = PickView {
                mode: [PICK_IDLE, 0, 0, 0],
                ..PickView::zeroed()
            };
            let mut views = PickViews {
                list: [idle; PICK_VIEWS],
                ..PickViews::zeroed()
            };
            views.list[0] = pick_view(&seen, eye, pixel, PICK_MAIN, 0, blocks.is_some());
            if let Some(blocks) = blocks {
                views.blocks = blocks.matrix.to_cols_array();
                views.size = [
                    blocks.inner.0 as f32,
                    blocks.inner.1 as f32,
                    blocks.tiles.0 as f32,
                    blocks.tiles.1 as f32,
                ];
            }
            for (index, sun) in [shadow, shadow_far].into_iter().enumerate() {
                let posed = shadows && bending && (shadow_fresh[index] || self.shadow_moved);
                if !shadow_fresh[index] && !posed {
                    continue;
                }
                let planes = view_planes(sun);
                let still = if bending {
                    PICK_STILL_CASTS
                } else {
                    PICK_CASTS
                };
                let layer = index as u32;
                views.list[1 + index * 2] =
                    pick_view(&planes, eye, pixel * 0.5, still, layer, false);
                views.list[2 + index * 2] = pick_view(
                    &planes,
                    eye,
                    pixel * 0.5,
                    PICK_MOVING_CASTS,
                    layer,
                    index == 1,
                );
            }
            if probe_due {
                let lens = probe_lens(world);
                for face in (0..6u32).filter(|face| probe_faces & (1 << face) != 0) {
                    views.list[FIRST_FACE_VIEW + face as usize] = pick_view(
                        &view_planes(lens * face_view(probe_at, face)),
                        probe_at,
                        PROBE_PIXEL,
                        PICK_REFLECTION,
                        0,
                        false,
                    );
                }
            }
            views.count = [listed.opaque, 0, 0, 0];
            views.core = core.map(|plane| plane.to_array());
            self.queue
                .write_buffer(&parts.views, 0, bytemuck::bytes_of(&views));
            let group = self.device.create_bind_group(&wgpu::BindGroupDescriptor {
                label: Some("Aelo face picking"),
                layout: &parts.pick_layout,
                entries: &[
                    wgpu::BindGroupEntry {
                        binding: 0,
                        resource: parts.views.as_entire_binding(),
                    },
                    wgpu::BindGroupEntry {
                        binding: 1,
                        resource: listed.piece_buffer.as_entire_binding(),
                    },
                    wgpu::BindGroupEntry {
                        binding: 2,
                        resource: listed.args.as_entire_binding(),
                    },
                    wgpu::BindGroupEntry {
                        binding: 3,
                        resource: parts.blocks.as_entire_binding(),
                    },
                ],
            });
            let mut pass = encoder.begin_compute_pass(&wgpu::ComputePassDescriptor {
                label: Some("Aelo face picking"),
                timestamp_writes: None,
            });
            pass.set_pipeline(&parts.pick_pipeline);
            pass.set_bind_group(0, &group, &[]);
            pass.dispatch_workgroups(listed.opaque.div_ceil(64), PICK_VIEWS as u32, 1);
        }
        {
            let bends = |index: usize| mesh.bends.get(index).copied().unwrap_or(false);
            // The near layer, then the far one; the instance number tells the
            // shader which sun view to use.
            for (index, sun) in [shadow, shadow_far].into_iter().enumerate() {
                let posed = shadows && bending && (shadow_fresh[index] || self.shadow_moved);
                if !shadow_fresh[index] && !posed {
                    continue;
                }
                let sun_view = view_planes(sun);
                let casts = |draw: &MaterialDraw| {
                    draw.flags & (ALPHA_BLEND | WATER) == 0
                        && in_view(&sun_view, draw)
                        && !too_small(draw, eye, pixel * 0.5)
                };
                let instance = index as u32;
                let core = &core;
                // Draws the chosen casters into one layer. Solid casters need
                // no material: runs of them that sit next to each other in the
                // index buffer go out as one draw call. Cut-out leaves and
                // fences keep their holes: one by one.
                let draw_casters = |encoder: &mut wgpu::CommandEncoder,
                                    target: &wgpu::TextureView,
                                    load: wgpu::LoadOp<f32>,
                                    moving: bool| {
                    let mut pass = encoder.begin_render_pass(&wgpu::RenderPassDescriptor {
                        label: Some("Aelo shadow layer"),
                        color_attachments: &[],
                        depth_stencil_attachment: Some(wgpu::RenderPassDepthStencilAttachment {
                            view: target,
                            depth_ops: Some(wgpu::Operations {
                                load,
                                store: wgpu::StoreOp::Store,
                            }),
                            stencil_ops: None,
                        }),
                        timestamp_writes: None,
                        occlusion_query_set: None,
                        multiview_mask: None,
                    });
                    pass.set_bind_group(0, &self.shadow_camera_binding, &[]);
                    pass.set_bind_group(2, &mesh.skin_binding, &[]);
                    pass.set_vertex_buffer(0, mesh.vertices.slice(..));
                    pass.set_index_buffer(mesh.indices.slice(..), wgpu::IndexFormat::Uint32);
                    if let Some((parts, listed)) = table {
                        // Two draw calls from the list the card picked.
                        let view = if moving { 2 + index * 2 } else { 1 + index * 2 };
                        pass.set_bind_group(1, &listed.binding, &[]);
                        if listed.solid > 0 {
                            pass.set_pipeline(&parts.shadow_solid_pipeline);
                            pass.multi_draw_indexed_indirect(
                                &listed.args,
                                listed.at(view, 0),
                                listed.solid,
                            );
                        }
                        if listed.opaque > listed.solid {
                            pass.set_pipeline(&parts.shadow_pipeline);
                            pass.multi_draw_indexed_indirect(
                                &listed.args,
                                listed.at(view, listed.solid),
                                listed.opaque - listed.solid,
                            );
                        }
                        return;
                    }
                    let chosen = || {
                        mesh.draws
                            .iter()
                            .enumerate()
                            .filter(move |&(index, draw)| {
                                bends(index) == moving
                                    && casts(draw)
                                    && !(moving && instance == 1 && wholly_inside(core, draw))
                            })
                            .map(|(_, draw)| draw)
                    };
                    let mut runs: Vec<(u32, u32)> = Vec::new();
                    for draw in chosen().filter(|draw| draw.flags & ALPHA_MASK == 0) {
                        match runs.last_mut() {
                            Some(run) if run.1 == draw.first => run.1 += draw.count,
                            _ => runs.push((draw.first, draw.first + draw.count)),
                        }
                    }
                    if let (false, Some(first)) = (runs.is_empty(), mesh.draws.first()) {
                        pass.set_pipeline(&self.shadow_solid_pipeline);
                        pass.set_bind_group(1, &mesh.bindings[first.binding], &[first.offset]);
                        for (start, end) in runs {
                            pass.draw_indexed(start..end, 0, instance..instance + 1);
                        }
                    }
                    pass.set_pipeline(&self.shadow_pipeline);
                    for draw in chosen().filter(|draw| draw.flags & ALPHA_MASK != 0) {
                        pass.set_bind_group(1, &mesh.bindings[draw.binding], &[draw.offset]);
                        pass.draw_indexed(
                            draw.first..draw.first + draw.count,
                            0,
                            instance..instance + 1,
                        );
                    }
                };
                if !bending {
                    // Nothing bends: the whole scene straight into the layer.
                    draw_casters(
                        &mut encoder,
                        &self.shadow_layers[index],
                        wgpu::LoadOp::Clear(1.0),
                        false,
                    );
                    continue;
                }
                if shadow_fresh[index] {
                    draw_casters(
                        &mut encoder,
                        &self.shadow_still_layers[index],
                        wgpu::LoadOp::Clear(1.0),
                        false,
                    );
                }
                let layer = wgpu::Origin3d {
                    x: 0,
                    y: 0,
                    z: index as u32,
                };
                encoder.copy_texture_to_texture(
                    wgpu::TexelCopyTextureInfo {
                        texture: &self.shadow_still,
                        mip_level: 0,
                        origin: layer,
                        aspect: wgpu::TextureAspect::All,
                    },
                    wgpu::TexelCopyTextureInfo {
                        texture: &self._shadow_map,
                        mip_level: 0,
                        origin: layer,
                        aspect: wgpu::TextureAspect::All,
                    },
                    wgpu::Extent3d {
                        width: SHADOW_SIZE,
                        height: SHADOW_SIZE,
                        depth_or_array_layers: 1,
                    },
                );
                draw_casters(
                    &mut encoder,
                    &self.shadow_layers[index],
                    wgpu::LoadOp::Load,
                    true,
                );
            }
        }
        stamp(&mut encoder, 1);
        if probe_due {
            self.draw_probe(
                &mut encoder,
                mesh,
                table,
                &transparent,
                probe_at,
                probe_faces,
            );
        }
        stamp(&mut encoder, 2);
        {
            let background = frame.background;
            let clear = wgpu::LoadOp::Clear(wgpu::Color {
                r: background[0].powf(2.2) as f64,
                g: background[1].powf(2.2) as f64,
                b: background[2].powf(2.2) as f64,
                a: background[3] as f64,
            });
            let mut pass = encoder.begin_render_pass(&wgpu::RenderPassDescriptor {
                label: Some("Aelo geometry preview"),
                color_attachments: &[
                    attach(&color_view, clear),
                    attach(&glow_view, wgpu::LoadOp::Clear(wgpu::Color::TRANSPARENT)),
                    attach(&motion_view, wgpu::LoadOp::Clear(wgpu::Color::TRANSPARENT)),
                ],
                depth_stencil_attachment: Some(wgpu::RenderPassDepthStencilAttachment {
                    view: &depth_view,
                    depth_ops: Some(wgpu::Operations {
                        load: wgpu::LoadOp::Clear(1.0),
                        store: wgpu::StoreOp::Store,
                    }),
                    stencil_ops: None,
                }),
                timestamp_writes: None,
                occlusion_query_set: None,
                multiview_mask: None,
            });
            pass.set_bind_group(0, &self.camera_binding, &[]);
            if self.environment.enabled != 0 {
                pass.set_pipeline(&self.sky_pipeline);
                pass.draw(0..3, 0..1);
            }
            pass.set_bind_group(2, &mesh.skin_binding, &[]);
            pass.set_vertex_buffer(0, mesh.vertices.slice(..));
            pass.set_index_buffer(mesh.indices.slice(..), wgpu::IndexFormat::Uint32);
            if let Some((parts, listed)) = table {
                // Every solid face in one draw call; the card skips the ones
                // it did not pick.
                pass.set_pipeline(&parts.pipeline);
                pass.set_bind_group(1, &listed.binding, &[]);
                if listed.opaque > 0 {
                    pass.multi_draw_indexed_indirect(&listed.args, listed.at(0, 0), listed.opaque);
                }
            } else {
                pass.set_pipeline(&self.pipeline);
                for run in &solid_runs {
                    pass.set_bind_group(1, &mesh.bindings[run.binding], &[run.offset]);
                    pass.draw_indexed(run.first..run.end, 0, 0..1);
                }
            }
        }
        stamp(&mut encoder, 3);
        // Corner shading goes on solid surfaces only, before glass and water.
        {
            let mut pass = encoder.begin_render_pass(&wgpu::RenderPassDescriptor {
                label: Some("Aelo corner shading"),
                color_attachments: &[attach(&color_view, wgpu::LoadOp::Load)],
                depth_stencil_attachment: None,
                timestamp_writes: None,
                occlusion_query_set: None,
                multiview_mask: None,
            });
            pass.set_pipeline(&self.corner_pipeline);
            pass.set_bind_group(0, &self.camera_binding, &[]);
            pass.set_bind_group(3, &output.corner_binding, &[]);
            pass.draw(0..3, 0..1);
        }
        // Every few frames in a world, the farthest solid depth per block goes
        // back to the CPU in the background for the hidden-object check.
        let read_blocks = world
            && self.occlusion_reading.is_none()
            && self.frame_index.is_multiple_of(OCCLUSION_EVERY);
        if read_blocks {
            {
                let mut pass = encoder.begin_render_pass(&wgpu::RenderPassDescriptor {
                    label: Some("Aelo depth blocks"),
                    color_attachments: &[attach(
                        &tiles_view,
                        wgpu::LoadOp::Clear(wgpu::Color::WHITE),
                    )],
                    depth_stencil_attachment: None,
                    timestamp_writes: None,
                    occlusion_query_set: None,
                    multiview_mask: None,
                });
                pass.set_pipeline(&self.farthest_pipeline);
                pass.set_bind_group(0, &self.camera_binding, &[]);
                pass.set_bind_group(3, &output.corner_binding, &[]);
                pass.draw(0..3, 0..1);
            }
            encoder.copy_texture_to_buffer(
                output.tiles.as_image_copy(),
                wgpu::TexelCopyBufferInfo {
                    buffer: &output.tile_readback,
                    layout: wgpu::TexelCopyBufferLayout {
                        offset: 0,
                        bytes_per_row: Some(output.tile_pitch),
                        rows_per_image: None,
                    },
                },
                wgpu::Extent3d {
                    width: output.tile_count.0,
                    height: output.tile_count.1,
                    depth_or_array_layers: 1,
                },
            );
        }
        stamp(&mut encoder, 4);
        // See-through surfaces in view, farthest first. Avatar layers (what
        // bends with a skeleton: a mesh body, a hoodie, hair) come first, as
        // Second Life draws them: their own depth where at least half solid,
        // then their colour where that depth or nothing nearer is, so the
        // front of a hoodie hides its back and the body under it, and the
        // room never shows through. That depth and motion also lead the
        // smoothing. Then the rest (glass, leaves, water).
        let (layers, others): (Vec<usize>, Vec<usize>) = transparent
            .iter()
            .copied()
            .filter(|&index| {
                let draw = &mesh.draws[index];
                in_view(&seen, draw) && !too_small(draw, eye, pixel) && !hidden(draw)
            })
            .partition(|&index| mesh.bends.get(index).copied().unwrap_or(false));
        let draw_list = |pass: &mut wgpu::RenderPass<'_>, list: &[usize]| {
            for &index in list {
                let draw = &mesh.draws[index];
                // From the shared table the instance number names the material.
                let instance = if table.is_some() {
                    draw.binding as u32 * 2
                } else {
                    pass.set_bind_group(1, &mesh.bindings[draw.binding], &[draw.offset]);
                    0
                };
                pass.draw_indexed(
                    draw.first..draw.first + draw.count,
                    0,
                    instance..instance + 1,
                );
            }
        };
        let kept_depth = Some(wgpu::RenderPassDepthStencilAttachment {
            view: &depth_view,
            depth_ops: Some(wgpu::Operations {
                load: wgpu::LoadOp::Load,
                // Kept: the next layers and smoothing read it.
                store: wgpu::StoreOp::Store,
            }),
            stencil_ops: None,
        });
        // Depth and motion only (`fragment_cover`): the avatar layers first,
        // and after the colour, with smoothing, the rest.
        let cover = |encoder: &mut wgpu::CommandEncoder, label: &'static str, list: &[usize]| {
            let mut pass = encoder.begin_render_pass(&wgpu::RenderPassDescriptor {
                label: Some(label),
                color_attachments: &[None, None, attach(&motion_view, wgpu::LoadOp::Load)],
                depth_stencil_attachment: kept_depth.clone(),
                timestamp_writes: None,
                occlusion_query_set: None,
                multiview_mask: None,
            });
            pass.set_bind_group(0, &self.camera_binding, &[]);
            pass.set_bind_group(2, &mesh.skin_binding, &[]);
            pass.set_vertex_buffer(0, mesh.vertices.slice(..));
            pass.set_index_buffer(mesh.indices.slice(..), wgpu::IndexFormat::Uint32);
            if let Some((parts, listed)) = table {
                pass.set_pipeline(&parts.cover_pipeline);
                pass.set_bind_group(1, &listed.binding, &[]);
            } else {
                pass.set_pipeline(&self.cover_pipeline);
            }
            draw_list(&mut pass, list);
        };
        if !layers.is_empty() {
            cover(&mut encoder, "Aelo avatar layer depth", &layers);
        }
        if !layers.is_empty() || !others.is_empty() {
            let mut pass = encoder.begin_render_pass(&wgpu::RenderPassDescriptor {
                label: Some("Aelo see-through surfaces"),
                color_attachments: &[
                    attach(&color_view, wgpu::LoadOp::Load),
                    attach(&glow_view, wgpu::LoadOp::Load),
                ],
                depth_stencil_attachment: kept_depth.clone(),
                timestamp_writes: None,
                occlusion_query_set: None,
                multiview_mask: None,
            });
            pass.set_bind_group(0, &self.camera_binding, &[]);
            pass.set_bind_group(2, &mesh.skin_binding, &[]);
            pass.set_vertex_buffer(0, mesh.vertices.slice(..));
            pass.set_index_buffer(mesh.indices.slice(..), wgpu::IndexFormat::Uint32);
            if let Some((_, listed)) = table {
                pass.set_bind_group(1, &listed.binding, &[]);
            }
            let (layered, plain) = match table {
                Some((parts, _)) => (&parts.layered_pipeline, &parts.transparent_pipeline),
                None => (&self.layered_pipeline, &self.transparent_pipeline),
            };
            if !layers.is_empty() {
                pass.set_pipeline(layered);
                draw_list(&mut pass, &layers);
            }
            if !others.is_empty() {
                pass.set_pipeline(plain);
                draw_list(&mut pass, &others);
            }
        }
        // A shared picture with room below the frame also carries the depth,
        // so OpenGL's name tags and outlines hide behind walls. Taken before
        // glass and other see-through surfaces add theirs for smoothing: as
        // in Second Life, a name tag behind a window still shows whole.
        if self.share_has_depth(frame) {
            let mut pass = encoder.begin_render_pass(&wgpu::RenderPassDescriptor {
                label: Some("Aelo packed depth"),
                color_attachments: &[attach(
                    &packed_view,
                    wgpu::LoadOp::Clear(wgpu::Color::WHITE),
                )],
                depth_stencil_attachment: None,
                timestamp_writes: None,
                occlusion_query_set: None,
                multiview_mask: None,
            });
            pass.set_pipeline(&self.pack_depth_pipeline);
            pass.set_bind_group(0, &self.camera_binding, &[]);
            pass.set_bind_group(3, &output.present_binding, &[]);
            pass.draw(0..3, 0..1);
        }
        // Where the rest is mostly solid, it now counts as the surface for
        // smoothing (depth and motion), so turning or zooming around
        // see-through things leaves no copy of them behind. Glass and light
        // tints stay out (`fragment_cover`).
        if smooth && !others.is_empty() {
            cover(&mut encoder, "Aelo see-through cover", &others);
        }
        // Particles last, over every surface (see `prepare_particles`).
        if let (false, Some(corners)) = (self.particle_runs.is_empty(), self.particle_corners.as_ref()) {
            let mut pass = encoder.begin_render_pass(&wgpu::RenderPassDescriptor {
                label: Some("Aelo particles"),
                color_attachments: &[
                    attach(&color_view, wgpu::LoadOp::Load),
                    attach(&glow_view, wgpu::LoadOp::Load),
                    attach(&motion_view, wgpu::LoadOp::Load),
                ],
                depth_stencil_attachment: kept_depth.clone(),
                timestamp_writes: None,
                occlusion_query_set: None,
                multiview_mask: None,
            });
            pass.set_bind_group(0, &self.camera_binding, &[]);
            pass.set_vertex_buffer(0, corners.slice(..));
            pass.set_index_buffer(self.particle_indices.slice(..), wgpu::IndexFormat::Uint32);
            for run in &self.particle_runs {
                let Some(binding) = self.particle_bindings.get(&run.texture) else {
                    continue;
                };
                pass.set_pipeline(&self.particle_pipelines[usize::from(run.adding)]);
                pass.set_bind_group(1, binding, &[]);
                pass.draw_indexed(run.first * 6..(run.first + run.count) * 6, 0, 0..1);
            }
        }
        stamp(&mut encoder, 5);
        if glowing {
            let steps = [
                (&self.glow_across, &blur_views[0], 0, true),
                (&self.glow_down, &blur_views[1], 1, true),
                (&self.glow_add, &color_view, 2, false),
            ];
            for (pipeline, target, source, fresh) in steps {
                let load = if fresh {
                    wgpu::LoadOp::Clear(wgpu::Color::BLACK)
                } else {
                    wgpu::LoadOp::Load
                };
                let mut pass = encoder.begin_render_pass(&wgpu::RenderPassDescriptor {
                    label: Some("Aelo glow"),
                    color_attachments: &[attach(target, load)],
                    depth_stencil_attachment: None,
                    timestamp_writes: None,
                    occlusion_query_set: None,
                    multiview_mask: None,
                });
                pass.set_pipeline(pipeline);
                pass.set_bind_group(0, &self.camera_binding, &[]);
                pass.set_bind_group(3, &output.glow_bindings[source], &[]);
                pass.draw(0..3, 0..1);
            }
        }
        // The steady picture: scaled to size and, while smoothing, added to
        // the earlier frames. Then the finishing touches on top of it.
        let whole = wgpu::Extent3d {
            width: frame.width,
            height: frame.height,
            depth_or_array_layers: 1,
        };
        {
            let mut pass = encoder.begin_render_pass(&wgpu::RenderPassDescriptor {
                label: Some("Aelo steady picture"),
                color_attachments: &[attach(
                    &resolved_view,
                    wgpu::LoadOp::Clear(wgpu::Color::BLACK),
                )],
                depth_stencil_attachment: None,
                timestamp_writes: None,
                occlusion_query_set: None,
                multiview_mask: None,
            });
            pass.set_pipeline(&self.resolve_pipeline);
            pass.set_bind_group(0, &self.camera_binding, &[]);
            pass.set_bind_group(3, &output.present_binding, &[]);
            pass.draw(0..3, 0..1);
        }
        if smooth {
            encoder.copy_texture_to_texture(
                output.resolved.as_image_copy(),
                output.history.as_image_copy(),
                whole,
            );
            // This frame's depth for the next one (see `uncovered`).
            encoder.copy_texture_to_texture(
                output.depth.as_image_copy(),
                output.depth_before.as_image_copy(),
                wgpu::Extent3d {
                    width: output.inner.0,
                    height: output.inner.1,
                    depth_or_array_layers: 1,
                },
            );
        }
        {
            let mut pass = encoder.begin_render_pass(&wgpu::RenderPassDescriptor {
                label: Some("Aelo finished picture"),
                color_attachments: &[attach(
                    &display_view,
                    wgpu::LoadOp::Clear(wgpu::Color::BLACK),
                )],
                depth_stencil_attachment: None,
                timestamp_writes: None,
                occlusion_query_set: None,
                multiview_mask: None,
            });
            pass.set_pipeline(&self.present_pipeline);
            pass.set_bind_group(0, &self.camera_binding, &[]);
            pass.set_bind_group(3, &output.finish_binding, &[]);
            pass.draw(0..3, 0..1);
        }
        // The bones this frame showed become the next frame's "before".
        if mesh.posed {
            encoder.copy_buffer_to_buffer(
                &mesh._skin_buffers[0],
                0,
                &mesh._skin_buffers[2],
                0,
                mesh._skin_buffers[0].size(),
            );
        }
        stamp(&mut encoder, STAMPS - 1);
        let timed = match (stamps.as_ref(), self.timer.as_ref()) {
            (Some(set), Some(timer)) => {
                encoder.resolve_query_set(set, 0..STAMPS, &timer.resolved, 0);
                encoder.copy_buffer_to_buffer(
                    &timer.resolved,
                    0,
                    &timer.readback,
                    0,
                    u64::from(STAMPS) * 8,
                );
                true
            }
            _ => false,
        };
        // Shared pictures skip the copy out, except every fourth frame (and
        // the first few) for measuring brightness.
        let shared = frame.flags & crate::TO_SHARE != 0;
        // Shared frames never wait for the GPU: OpenGL waits on the shared
        // semaphore instead, so the next frame starts straight away. Their
        // brightness comes back in the background every eighth frame.
        let read = !shared || self.adapted.is_none();
        let read_later = !read && self.reading.is_none() && self.frame_index.is_multiple_of(8);
        let mut reading = None;
        let key = if read_later {
            encoder.copy_texture_to_buffer(
                wgpu::TexelCopyTextureInfo {
                    texture: &output.display,
                    mip_level: 0,
                    origin: wgpu::Origin3d::ZERO,
                    aspect: wgpu::TextureAspect::All,
                },
                wgpu::TexelCopyBufferInfo {
                    buffer: &output.readback,
                    layout: wgpu::TexelCopyBufferLayout {
                        offset: 0,
                        bytes_per_row: Some(output.pitch),
                        rows_per_image: Some(output.height),
                    },
                },
                wgpu::Extent3d {
                    width: frame.width,
                    height: frame.height,
                    depth_or_array_layers: 1,
                },
            );
            self.queue.submit([encoder.finish()]);
            let state = std::sync::Arc::new(std::sync::atomic::AtomicU8::new(0));
            let done = state.clone();
            output
                .readback
                .slice(..)
                .map_async(wgpu::MapMode::Read, move |result| {
                    done.store(
                        if result.is_ok() { 1 } else { 2 },
                        std::sync::atomic::Ordering::Release,
                    );
                });
            reading = Some((state, frame.width, frame.height));
            let _ = self.device.poll(wgpu::PollType::Poll);
            finish_scopes(errors)?;
            None
        } else if !read {
            self.queue.submit([encoder.finish()]);
            let _ = self.device.poll(wgpu::PollType::Poll);
            finish_scopes(errors)?;
            None
        } else if read {
            encoder.copy_texture_to_buffer(
                wgpu::TexelCopyTextureInfo {
                    texture: &output.display,
                    mip_level: 0,
                    origin: wgpu::Origin3d::ZERO,
                    aspect: wgpu::TextureAspect::All,
                },
                wgpu::TexelCopyBufferInfo {
                    buffer: &output.readback,
                    layout: wgpu::TexelCopyBufferLayout {
                        offset: 0,
                        bytes_per_row: Some(output.pitch),
                        rows_per_image: Some(output.height),
                    },
                },
                wgpu::Extent3d {
                    width: frame.width,
                    height: frame.height,
                    depth_or_array_layers: 1,
                },
            );
            let submission = self.queue.submit([encoder.finish()]);
            let (send, receive) = mpsc::sync_channel(1);
            output
                .readback
                .slice(..)
                .map_async(wgpu::MapMode::Read, move |result| {
                    let _ = send.send(result);
                });
            let wait = self.device.poll(wgpu::PollType::Wait {
                submission_index: Some(submission),
                timeout: Some(Duration::from_secs(5)),
            });
            let scopes_result = finish_scopes(errors);
            if let Err(error) = wait {
                output.readback.unmap();
                return Err(gpu_error(error));
            }
            if let Err(error) = scopes_result {
                output.readback.unmap();
                return Err(error);
            }
            let mapped_result = receive
                .recv_timeout(Duration::from_secs(1))
                .map_err(gpu_error);
            match mapped_result {
                Ok(Ok(())) => {}
                Ok(Err(error)) => {
                    output.readback.unmap();
                    return Err(gpu_error(error));
                }
                Err(error) => {
                    output.readback.unmap();
                    return Err(error);
                }
            }
            let key;
            'copy: {
                let mapped = match output.readback.slice(..).get_mapped_range() {
                    Ok(mapped) => mapped,
                    Err(error) => {
                        output.readback.unmap();
                        return Err(gpu_error(error));
                    }
                };
                key = frame_key(&mapped, frame.width, frame.height, output.pitch);
                let row_bytes = frame.width as usize * 4;
                if shared {
                    // Nothing goes to the caller's memory; OpenGL gets the picture.
                    break 'copy;
                }
                let flip = frame.flags & crate::BOTTOM_FIRST != 0;
                let rows = frame.height as usize;
                for row in 0..rows {
                    let target = if flip { rows - 1 - row } else { row };
                    // SAFETY: Frame validation checked the output capacity, and the C
                    // caller guarantees a live, non-aliasing writable allocation.
                    unsafe {
                        std::ptr::copy_nonoverlapping(
                            mapped.as_ptr().add(row * output.pitch as usize),
                            frame.rgba.add(target * row_bytes),
                            row_bytes,
                        );
                    }
                }
            }
            output.readback.unmap();
            key
        } else {
            None
        };
        let blocks_reading = read_blocks.then(|| {
            let state = std::sync::Arc::new(std::sync::atomic::AtomicU8::new(0));
            let done = state.clone();
            output
                .tile_readback
                .slice(..)
                .map_async(wgpu::MapMode::Read, move |result| {
                    done.store(
                        if result.is_ok() { 1 } else { 2 },
                        std::sync::atomic::Ordering::Release,
                    );
                });
            (state, matrix, eye, self.scene_number, self.frame_index)
        });
        if blocks_reading.is_some() {
            self.occlusion_reading = blocks_reading;
        }
        if let (true, Some(timer)) = (timed, self.timer.as_mut()) {
            let state = std::sync::Arc::new(std::sync::atomic::AtomicU8::new(0));
            let done = state.clone();
            timer
                .readback
                .slice(..)
                .map_async(wgpu::MapMode::Read, move |result| {
                    done.store(
                        if result.is_ok() { 1 } else { 2 },
                        std::sync::atomic::Ordering::Release,
                    );
                });
            timer.waiting = Some(state);
        }
        if let Some((state, width, height)) = reading {
            self.reading = Some(state);
            self.reading_size = (width, height);
        }
        if probe_moved {
            self.probe_eye = Some(probe_at);
        }
        self.probe_pending = probe_waiting & !probe_faces;
        for ((kept, fresh), key) in self.shadow_key.iter_mut().zip(shadow_fresh).zip(shadow_key) {
            if fresh {
                *kept = Some(key);
            }
        }
        self.previous_view = Some(matrix);
        self.depth_before = smooth.then_some((frame.near_clip, frame.far_clip));
        if shadows {
            self.shadow_moved = false;
        } else {
            // Kept shadows go stale while they are off: drawn afresh once back on.
            self.shadow_key = [None; 2];
        }
        if let Some(mesh) = self.mesh.as_mut() {
            mesh.posed = false;
        }
        self.frame_index = self.frame_index.wrapping_add(1);
        self.blended = if smooth { self.blended + 1 } else { 0 };
        Ok(key)
    }

    /// Draws the six faces of the reflection view, then its blurred levels.
    fn draw_probe(
        &self,
        encoder: &mut wgpu::CommandEncoder,
        mesh: &Mesh,
        table: Option<(&Table, &MeshTable)>,
        transparent: &[usize],
        at: Vec3,
        faces: u32,
    ) {
        let lens = probe_lens(self.environment.enabled != 0);
        let depth_view = self.probe_depth.create_view(&Default::default());
        let glow_view = self.probe_glow.create_view(&Default::default());
        let face_level = |face: u32, level: u32| {
            self.probe_map.create_view(&wgpu::TextureViewDescriptor {
                dimension: Some(wgpu::TextureViewDimension::D2),
                base_mip_level: level,
                mip_level_count: Some(1),
                base_array_layer: face,
                array_layer_count: Some(1),
                ..Default::default()
            })
        };
        for (face, binding) in (0u32..).zip(&self.probe_bindings) {
            if faces & (1 << face) == 0 {
                continue;
            }
            let sides = view_planes(lens * face_view(at, face));
            let target = face_level(face, 0);
            let mut pass = encoder.begin_render_pass(&wgpu::RenderPassDescriptor {
                label: Some("Aelo reflection face"),
                color_attachments: &[
                    color_target(&target, wgpu::LoadOp::Clear(wgpu::Color::BLACK)),
                    color_target(&glow_view, wgpu::LoadOp::Clear(wgpu::Color::TRANSPARENT)),
                ],
                depth_stencil_attachment: Some(wgpu::RenderPassDepthStencilAttachment {
                    view: &depth_view,
                    depth_ops: Some(wgpu::Operations {
                        load: wgpu::LoadOp::Clear(1.0),
                        store: wgpu::StoreOp::Discard,
                    }),
                    stencil_ops: None,
                }),
                timestamp_writes: None,
                occlusion_query_set: None,
                multiview_mask: None,
            });
            pass.set_bind_group(0, binding, &[]);
            if self.environment.enabled != 0 {
                pass.set_pipeline(&self.probe_sky_pipeline);
                pass.draw(0..3, 0..1);
            }
            pass.set_bind_group(2, &mesh.skin_binding, &[]);
            pass.set_vertex_buffer(0, mesh.vertices.slice(..));
            pass.set_index_buffer(mesh.indices.slice(..), wgpu::IndexFormat::Uint32);
            if let Some((parts, listed)) = table {
                pass.set_bind_group(1, &listed.binding, &[]);
                pass.set_pipeline(&parts.probe_pipeline);
                if listed.opaque > 0 {
                    pass.multi_draw_indexed_indirect(
                        &listed.args,
                        listed.at(FIRST_FACE_VIEW + face as usize, 0),
                        listed.opaque,
                    );
                }
                pass.set_pipeline(&parts.probe_transparent_pipeline);
            } else {
                pass.set_pipeline(&self.probe_pipeline);
                for draw in mesh.draws.iter().filter(|draw| {
                    draw.flags & ALPHA_BLEND == 0
                        && in_view(&sides, draw)
                        && !too_small(draw, at, PROBE_PIXEL)
                }) {
                    pass.set_bind_group(1, &mesh.bindings[draw.binding], &[draw.offset]);
                    pass.draw_indexed(draw.first..draw.first + draw.count, 0, 0..1);
                }
                pass.set_pipeline(&self.probe_transparent_pipeline);
            }
            for &index in transparent {
                let draw = &mesh.draws[index];
                if !in_view(&sides, draw) || too_small(draw, at, PROBE_PIXEL) {
                    continue;
                }
                let instance = if table.is_some() {
                    draw.binding as u32 * 2
                } else {
                    pass.set_bind_group(1, &mesh.bindings[draw.binding], &[draw.offset]);
                    0
                };
                pass.draw_indexed(
                    draw.first..draw.first + draw.count,
                    0,
                    instance..instance + 1,
                );
            }
        }
        for level in 1..PROBE_LEVELS {
            for face in (0..6).filter(|face| faces & (1 << face) != 0) {
                let source = face_level(face, level - 1);
                let target = face_level(face, level);
                let group = self.device.create_bind_group(&wgpu::BindGroupDescriptor {
                    label: Some("Aelo reflection level"),
                    layout: &self.glow_layout,
                    entries: &[
                        wgpu::BindGroupEntry {
                            binding: 1,
                            resource: wgpu::BindingResource::TextureView(&source),
                        },
                        wgpu::BindGroupEntry {
                            binding: 2,
                            resource: wgpu::BindingResource::Sampler(&self.post_sampler),
                        },
                    ],
                });
                let mut pass = encoder.begin_render_pass(&wgpu::RenderPassDescriptor {
                    label: Some("Aelo reflection level"),
                    color_attachments: &[color_target(
                        &target,
                        wgpu::LoadOp::Clear(wgpu::Color::BLACK),
                    )],
                    depth_stencil_attachment: None,
                    timestamp_writes: None,
                    occlusion_query_set: None,
                    multiview_mask: None,
                });
                pass.set_pipeline(&self.probe_shrink);
                pass.set_bind_group(0, &self.probe_bindings[0], &[]);
                pass.set_bind_group(3, &group, &[]);
                pass.draw(0..3, 0..1);
            }
        }
    }
}

#[cfg(test)]
mod exposure_tests {
    use super::{adapt, frame_key, Metering};

    const TONE: [f32; 4] = [1.0, 0.5, 2.0, 0.175];

    fn flat(value: u8) -> Vec<u8> {
        [value, value, value, 255].repeat(16 * 16)
    }

    #[test]
    fn dark_frames_brighten_and_bright_frames_dim() {
        let dark = frame_key(&flat(40), 16, 16, 64).expect("dark frame is measured");
        let bright = frame_key(&flat(230), 16, 16, 64).expect("bright frame is measured");
        assert!(dark.level < bright.level);
        assert!(adapt(1.0, dark, TONE) > 1.0);
        assert!(adapt(1.0, bright, TONE) < 1.0);
    }

    #[test]
    fn exposure_stays_in_the_viewer_range() {
        let at = |level| Metering {
            level,
            clipped: 0.0,
        };
        let near = |a: f32, b: f32| (a - b).abs() < 1e-3;
        assert!(near(adapt(1.0, at(0.0001), TONE), 2.0));
        assert!(near(adapt(1.0, at(0.99), TONE), 0.5));
        // The user's own exposure scales the result.
        assert!(near(adapt(1.0, at(0.99), [2.0, 0.5, 2.0, 0.175]), 1.0));
        // Equal ends fix exposure, as the main view does without a sky range.
        assert!(near(adapt(1.0, at(0.05), [1.0, 1.0, 1.0, 0.175]), 1.0));
    }

    #[test]
    fn the_same_scene_settles_at_any_exposure() {
        // Doubling exposure doubles what is shown; the target must not move.
        let target = adapt(
            1.0,
            Metering {
                level: 0.06,
                clipped: 0.0,
            },
            TONE,
        );
        let again = adapt(
            2.0,
            Metering {
                level: 0.12,
                clipped: 0.0,
            },
            TONE,
        );
        assert!((target - again).abs() < 1e-4);
    }

    #[test]
    fn blown_out_whites_pull_exposure_down() {
        // A dim average would ask for more light, but a third of the frame
        // is already pure white: exposure must come down instead.
        let washed = frame_key(
            &[[40u8, 40, 40, 255].repeat(160), [255u8; 4].repeat(96)].concat(),
            16,
            16,
            64,
        )
        .expect("frame is measured");
        assert!(washed.clipped > 0.2);
        assert!(adapt(1.0, washed, TONE) < 1.0);
        // A dim frame with a few blown lamps still comes down a little.
        let dim = Metering {
            level: 0.02,
            clipped: 0.0,
        };
        let lamps = Metering {
            clipped: 0.2,
            ..dim
        };
        assert!(adapt(1.0, lamps, TONE) < adapt(1.0, dim, TONE));
    }

    #[test]
    fn black_frames_keep_their_exposure() {
        assert!(frame_key(&flat(0), 16, 16, 64).is_none());
    }
}

#[cfg(test)]
mod view_tests {
    use super::{
        in_view, near_core, view_planes, wholly_inside, MaterialDraw, SHADOW_LIFT, SHADOW_REACH,
    };
    use glam::{Mat4, Vec3};

    fn ball(center: Vec3, radius: f32) -> MaterialDraw {
        MaterialDraw {
            first: 0,
            count: 0,
            binding: 0,
            offset: 0,
            flags: 0,
            glows: false,
            center,
            radius,
            span: (0, 0),
        }
    }

    #[test]
    fn only_what_the_camera_sees_is_drawn() {
        let lens = Mat4::perspective_rh(1.0, 16.0 / 9.0, 0.01, 10.0)
            * Mat4::look_at_rh(Vec3::ZERO, Vec3::Y, Vec3::Z);
        let planes = view_planes(lens);
        assert!(in_view(&planes, &ball(Vec3::new(0.0, 3.0, 0.0), 0.1)));
        assert!(!in_view(&planes, &ball(Vec3::new(0.0, -3.0, 0.0), 0.1)));
        assert!(!in_view(&planes, &ball(Vec3::new(9.0, 1.0, 0.0), 0.1)));
        assert!(!in_view(&planes, &ball(Vec3::new(0.0, 30.0, 0.0), 1.0)));
        // Partly in view still counts.
        assert!(in_view(&planes, &ball(Vec3::new(0.0, -0.5, 0.0), 1.0)));
    }

    #[test]
    fn the_far_shadow_layer_skips_only_what_the_near_one_alone_shades() {
        let reach = SHADOW_REACH[0];
        let towards = Vec3::new(0.3, 0.2, 0.9).normalize();
        let centre = Vec3::new(1.0, 2.0, 0.5);
        let near = Mat4::orthographic_rh(
            -reach,
            reach,
            -reach,
            reach,
            0.0,
            SHADOW_LIFT[0] + reach * 2.0,
        ) * Mat4::look_at_rh(centre + towards * SHADOW_LIFT[0], centre, Vec3::Z);
        let core = near_core(near);
        // An avatar in the middle of the near layer.
        assert!(wholly_inside(&core, &ball(centre, 0.05)));
        // Near the square's edge the far layer shades too.
        let side = towards.cross(Vec3::Z).normalize();
        assert!(!wholly_inside(
            &core,
            &ball(centre + side * reach * 0.7, 0.05)
        ));
        assert!(!wholly_inside(
            &core,
            &ball(centre + side * reach * 2.0, 0.05)
        ));
        // Close to the near layer's floor: its shadow falls beyond it.
        assert!(!wholly_inside(
            &core,
            &ball(centre - towards * reach * 1.5, 0.05)
        ));
        // Too big to fit.
        assert!(!wholly_inside(&core, &ball(centre, reach)));
    }
}

#[cfg(test)]
mod occlusion_tests {
    use super::*;

    fn draw_at(center: Vec3, radius: f32) -> MaterialDraw {
        MaterialDraw {
            first: 0,
            count: 3,
            binding: 0,
            offset: 0,
            flags: 0,
            glows: false,
            center,
            radius,
            span: (0, 0),
        }
    }

    #[test]
    fn only_objects_wholly_behind_the_wall_are_hidden() {
        let matrix = Mat4::perspective_rh(1.0, 1.0, 0.1, 10.0)
            * Mat4::look_at_rh(Vec3::ZERO, Vec3::NEG_Z, Vec3::Y);
        let wall = matrix.project_point3(Vec3::new(0.0, 0.0, -2.0)).z;
        let blocks = Occlusion {
            depths: vec![wall; 64],
            tiles: (8, 8),
            inner: (64, 64),
            matrix,
            eye: Vec3::ZERO,
            scene: 0,
            frame: 0,
        };
        assert!(blocks.hides(&draw_at(Vec3::new(0.0, 0.0, -5.0), 0.3)));
        // In front of the wall, poking through it, or past the frame's edge.
        assert!(!blocks.hides(&draw_at(Vec3::new(0.0, 0.0, -1.0), 0.3)));
        assert!(!blocks.hides(&draw_at(Vec3::new(0.0, 0.0, -2.1), 0.3)));
        assert!(!blocks.hides(&draw_at(Vec3::new(4.0, 0.0, -5.0), 0.3)));
        // Behind the camera.
        assert!(!blocks.hides(&draw_at(Vec3::new(0.0, 0.0, 3.0), 0.3)));
        // A gap in the wall (sky shows through one block) keeps it.
        let mut open = blocks.depths.clone();
        open[4 * 8 + 4] = 1.0;
        let gap = Occlusion {
            depths: open,
            ..blocks
        };
        assert!(!gap.hides(&draw_at(Vec3::new(0.0, 0.0, -5.0), 0.3)));
    }
}
