// SPDX-License-Identifier: LGPL-2.1-only
//! Bounded, on-demand renderer migration fixture. No simulator or OpenGL calls.
mod compress;
mod gpu;
mod share;
mod world;
pub use world::{
    Bone, Environment, Influence, ENVIRONMENT_NO_SHADOWS, Particle, Skin, MAX_LIGHTS, MAX_PARTICLES, PARTICLE_ADDITIVE,
    PARTICLE_EMISSIVE, Ribbon,
};

use bytemuck::{Pod, Zeroable};
use glam::{Mat4, Vec3};
use std::{
    collections::HashMap,
    mem::{align_of, size_of},
    panic::{catch_unwind, AssertUnwindSafe},
    ptr, slice,
    sync::{Arc, Mutex, OnceLock},
};

pub const ABI: u32 = 15;
/// ABI 15: `aelo_renderer_replace_textures` swaps sharper textures into the
/// scene on show; `aelo_renderer_compresses_textures`.
/// ABI 14: environment `options` (no shadows).
/// ABI 13: particle ribbons (`aelo_renderer_set_ribbons`).
/// ABI 10: the shared picture's `read` semaphore and the AFTER_READ frame
/// flag, so neither side waits on the CPU for the other.
/// ABI 9: `aelo_renderer_stage` and `aelo_renderer_swap` load a new scene
/// while frames keep drawing the old one.
/// ABI 8: sized for a whole region in the main view, not a small preview.
pub const MAX_VERTICES: usize = 16_000_000;
pub const MAX_INDICES: usize = 48_000_000;
/// Up to 8K screens, for the main view; also capped by the graphics card.
pub const MAX_EXTENT: u32 = 8192;
pub const MAX_TEXTURES: usize = 8192;
pub const MAX_DRAWS: usize = 65536;
pub const MAX_TEXTURE_EXTENT: u32 = 2048;
pub const MAX_TEXTURE_BYTES: usize = 3 * 1024 * 1024 * 1024;
pub const NO_TEXTURE: u32 = u32::MAX;
pub const FULLBRIGHT: u32 = 1;
pub const ALPHA_BLEND: u32 = 2;
pub const ALPHA_MASK: u32 = 4;
pub const WATER: u32 = 8;
pub const PBR: u32 = 16;
pub const OPAQUE: u32 = 32;
/// ABI 7: legacy "emissive mask" alpha mode: texture alpha marks the parts
/// shown at full brightness. Used with OPAQUE.
pub const EMISSIVE_MASK: u32 = 64;
/// ABI 7: terrain. The base, normal, specular and emissive slots hold four
/// ground textures, blended by the vertex colour's four channels as weights.
pub const TERRAIN: u32 = 128;
/// Wearable colour slot with no real pixels yet. Cleared on its first replacement.
pub const BAKE_PENDING: u32 = 256;
pub const MAX_BONES: usize = 16384;
pub type Failure = (i32, String);
pub type Result<T> = std::result::Result<T, Failure>;

#[repr(C)]
#[derive(Clone, Copy, Debug, Pod, Zeroable)]
pub struct Vertex {
    pub position: [f32; 3],
    pub normal: [f32; 3],
    pub color: [f32; 4],
    pub uv: [f32; 2],
}
#[repr(C)]
pub struct Texture {
    pub width: u32,
    pub height: u32,
    pub rgba: *const u8,
    pub rgba_size: usize,
}
#[repr(C)]
#[derive(Clone, Copy)]
pub struct Draw {
    pub first_index: u32,
    pub index_count: u32,
    pub texture_index: u32,
    pub flags: u32,
    pub normal_texture: u32,
    pub specular_texture: u32,
    pub emissive_texture: u32,
    pub reserved: u32,
    /// Legacy specular colour (sRGB) and glossiness.
    pub specular: [f32; 4],
    /// Metallic, roughness, environment reflection, alpha cutoff (0 means 0.5).
    pub surface: [f32; 4],
    /// Linear emissive colour, then Second Life glow in [0,1].
    pub emissive: [f32; 4],
    /// ABI 7: where the normal, specular/ORM and emissive maps sit relative
    /// to the base UV, as 2x3 affines [a, b, c, d, e, f]:
    /// u' = a*u + c*v + e, v' = b*u + d*v + f. All zeros means "same as base".
    pub detail_uv: [f32; 18],
    /// ABI 11: texture animation of the base texture, all zeros for none:
    /// mode bits, frames across and down, start, length, rate, then the
    /// face's rotation, repeats and offsets (the UVs are the raw ones).
    pub animation: [f32; 12],
}
impl Draw {
    /// A draw with no maps: base texture only, no shine or glow.
    pub const BASE: Draw = Draw {
        first_index: 0,
        index_count: 0,
        texture_index: NO_TEXTURE,
        flags: 0,
        normal_texture: NO_TEXTURE,
        specular_texture: NO_TEXTURE,
        emissive_texture: NO_TEXTURE,
        reserved: 0,
        specular: [0.0; 4],
        surface: [0.0, 1.0, 0.0, 0.0],
        emissive: [0.0; 4],
        detail_uv: [
            1.0, 0.0, 0.0, 1.0, 0.0, 0.0, 1.0, 0.0, 0.0, 1.0, 0.0, 0.0, 1.0, 0.0, 0.0, 1.0, 0.0,
            0.0,
        ],
        animation: [0.0; 12],
    };
}
/// ABI 7 frame flag: rows come out bottom row first, ready for an OpenGL texture.
pub const BOTTOM_FIRST: u32 = 1;
/// ABI 8 frame flag: draw into the shared picture made by
/// `aelo_renderer_share` instead of copying pixels out; `rgba` may be null.
pub const TO_SHARE: u32 = 2;
/// ABI 10 frame flag (with TO_SHARE): OpenGL signalled the share's `read`
/// semaphore since the last shared frame; the GPU waits on it before writing.
pub const AFTER_READ: u32 = 4;
/// ABI 8: the shared picture's handles for OpenGL (Windows, Vulkan).
#[repr(C)]
pub struct Share {
    pub struct_size: u32,
    pub abi_version: u32,
    /// In: the picture's size; later frames fill its top-left corner.
    pub width: u32,
    pub height: u32,
    /// Out: Windows handles the caller closes once OpenGL has imported them.
    pub memory: usize,
    pub memory_size: u64,
    pub ready: usize,
    /// Out (ABI 10): OpenGL signals this after reading each frame.
    pub read: usize,
    /// Out: the graphics card's id, to check OpenGL is on the same one.
    pub device_uuid: [u8; 16],
}
#[repr(C)]
pub struct Scene {
    pub struct_size: u32,
    pub abi_version: u32,
    pub vertices: *const Vertex,
    pub vertex_count: usize,
    pub indices: *const u32,
    pub index_count: usize,
    pub textures: *const Texture,
    pub texture_count: usize,
    pub draws: *const Draw,
    pub draw_count: usize,
}
#[repr(C)]
pub struct Frame {
    pub struct_size: u32,
    pub abi_version: u32,
    pub width: u32,
    pub height: u32,
    pub eye: [f32; 3],
    pub target: [f32; 3],
    pub up: [f32; 3],
    pub fov_y_radians: f32,
    pub near_clip: f32,
    pub far_clip: f32,
    pub background: [f32; 4],
    /// ABI 7: BOTTOM_FIRST or 0.
    pub flags: u32,
    pub reserved: u32,
    pub rgba: *mut u8,
    pub rgba_capacity: usize,
}

fn invalid(message: &str) -> Failure {
    (1, message.into())
}
fn gpu_error(message: impl std::fmt::Display) -> Failure {
    (2, message.to_string())
}

fn validate_scene(vertices: &[Vertex], indices: &[u32]) -> Result<()> {
    if vertices.is_empty()
        || vertices.len() > MAX_VERTICES
        || indices.is_empty()
        || indices.len() > MAX_INDICES
        || !indices.len().is_multiple_of(3)
    {
        return Err(invalid(
            "Scene exceeds its budget or has no complete triangles",
        ));
    }
    for vertex in vertices {
        if vertex
            .position
            .iter()
            .any(|v| !v.is_finite() || v.abs() > 1_000_000.0)
            || vertex
                .normal
                .iter()
                .any(|v| !v.is_finite() || v.abs() > 1_000_000.0)
            || vertex
                .color
                .iter()
                .any(|v| !v.is_finite() || !(0.0..=1.0).contains(v))
            || vertex
                .uv
                .iter()
                .any(|v| !v.is_finite() || v.abs() > 1_000_000.0)
        {
            return Err(invalid("Scene contains invalid vertex data"));
        }
    }
    if indices
        .iter()
        .any(|&index| index as usize >= vertices.len())
    {
        return Err(invalid("Triangle index is outside the vertex buffer"));
    }
    Ok(())
}

pub struct TexturePixels<'a> {
    pub width: u32,
    pub height: u32,
    pub rgba: &'a [u8],
}
fn validate_draws(draws: &[Draw], indices: usize, textures: usize) -> Result<()> {
    if draws.len() > MAX_DRAWS {
        return Err(invalid("Too many material draws"));
    }
    let mut submitted = 0_usize;
    for draw in draws {
        submitted = submitted
            .checked_add(draw.index_count as usize)
            .ok_or_else(|| invalid("Draw count overflow"))?;
        if submitted > MAX_INDICES {
            return Err(invalid("Submitted triangles exceed the preview budget"));
        }
        let end = (draw.first_index as usize).checked_add(draw.index_count as usize);
        if draw.index_count == 0
            || !draw.index_count.is_multiple_of(3)
            || !draw.first_index.is_multiple_of(3)
            || end.is_none_or(|end| end > indices)
            || [
                draw.texture_index,
                draw.normal_texture,
                draw.specular_texture,
                draw.emissive_texture,
            ]
            .iter()
            .any(|&slot| slot != NO_TEXTURE && slot as usize >= textures)
            || draw.reserved != 0
            || draw.flags
                & !(FULLBRIGHT
                    | ALPHA_BLEND
                    | ALPHA_MASK
                    | WATER
                    | PBR
                    | OPAQUE
                    | EMISSIVE_MASK
                    | TERRAIN
                    | BAKE_PENDING)
                != 0
            || (draw.flags & BAKE_PENDING != 0
                && (draw.texture_index == NO_TEXTURE || draw.flags & (WATER | TERRAIN) != 0))
            || (draw.flags & TERRAIN != 0
                && draw.flags & (ALPHA_BLEND | ALPHA_MASK | WATER | PBR) != 0)
            || draw.flags & (ALPHA_BLEND | ALPHA_MASK) == (ALPHA_BLEND | ALPHA_MASK)
            || draw
                .specular
                .iter()
                .chain(&draw.surface)
                .any(|v| !v.is_finite() || !(0.0..=1.0).contains(v))
            || draw.emissive[..3]
                .iter()
                .any(|v| !v.is_finite() || !(0.0..=16.0).contains(v))
            || !draw.emissive[3].is_finite()
            || !(0.0..=1.0).contains(&draw.emissive[3])
            || draw
                .detail_uv
                .iter()
                .chain(&draw.animation)
                .any(|v| !v.is_finite() || v.abs() > 65_536.0)
        {
            return Err(invalid("Invalid material draw range, texture or flags"));
        }
    }
    Ok(())
}

unsafe fn texture_pixels(textures: &[Texture]) -> Result<Vec<TexturePixels<'_>>> {
    let mut total = 0_usize;
    let mut result = Vec::with_capacity(textures.len());
    for texture in textures {
        if texture.width == 0
            || texture.height == 0
            || texture.width > MAX_TEXTURE_EXTENT
            || texture.height > MAX_TEXTURE_EXTENT
        {
            return Err(invalid("Texture dimensions exceed the preview budget"));
        }
        let bytes = texture.width as usize * texture.height as usize * 4;
        total = total
            .checked_add(bytes)
            .ok_or_else(|| invalid("Texture byte count overflow"))?;
        if total > MAX_TEXTURE_BYTES || texture.rgba_size != bytes {
            return Err(invalid(
                "Texture data exceeds its budget or has the wrong size",
            ));
        }
        let rgba = unsafe { input_slice(texture.rgba, bytes, MAX_TEXTURE_BYTES)? };
        result.push(TexturePixels {
            width: texture.width,
            height: texture.height,
            rgba,
        });
    }
    Ok(result)
}

fn camera(frame: &Frame) -> Result<Mat4> {
    if frame.struct_size as usize != size_of::<Frame>() || frame.abi_version != ABI {
        return Err(invalid("Renderer frame ABI mismatch"));
    }
    if frame.width == 0
        || frame.height == 0
        || frame.width > MAX_EXTENT
        || frame.height > MAX_EXTENT
    {
        return Err(invalid("Frame dimensions exceed the preview budget"));
    }
    let needed = frame.width as usize * frame.height as usize * 4;
    let shared = frame.flags & TO_SHARE != 0;
    if !shared && (frame.rgba.is_null() || frame.rgba_capacity < needed) {
        return Err(invalid("RGBA output buffer is missing or too small"));
    }
    let eye = Vec3::from_array(frame.eye);
    let target = Vec3::from_array(frame.target);
    let up = Vec3::from_array(frame.up);
    let direction = target - eye;
    if !eye.is_finite()
        || !target.is_finite()
        || !up.is_finite()
        || eye.abs().max_element() > 1_000_000.0
        || target.abs().max_element() > 1_000_000.0
        || direction.length_squared() < 1e-8
        || up.length_squared() < 1e-8
        || !up.length_squared().is_finite()
        || !direction.length_squared().is_finite()
        || direction.normalize().cross(up.normalize()).length_squared() < 1e-6
        || !frame.fov_y_radians.is_finite()
        || !(0.1..3.0).contains(&frame.fov_y_radians)
        || !frame.near_clip.is_finite()
        || !frame.far_clip.is_finite()
        || frame.near_clip < 0.0001
        || frame.far_clip <= frame.near_clip
        || frame.far_clip > 1_000_000.0
        || frame.flags & !(BOTTOM_FIRST | TO_SHARE | AFTER_READ) != 0
        || frame.reserved != 0
        || frame
            .background
            .iter()
            .any(|v| !v.is_finite() || !(0.0..=1.0).contains(v))
    {
        return Err(invalid("Invalid camera or clear color"));
    }
    let matrix = Mat4::perspective_rh(
        frame.fov_y_radians,
        frame.width as f32 / frame.height as f32,
        frame.near_clip,
        frame.far_clip,
    ) * Mat4::look_at_rh(eye, target, up);
    if !matrix.is_finite() {
        return Err(invalid("Camera matrix is not finite"));
    }
    Ok(matrix)
}

struct Registry {
    next: u64,
    pending: usize,
    renderers: HashMap<u64, Arc<Mutex<gpu::Renderer>>>,
}
static REGISTRY: OnceLock<Mutex<Registry>> = OnceLock::new();
fn registry() -> &'static Mutex<Registry> {
    REGISTRY.get_or_init(|| {
        Mutex::new(Registry {
            next: 1,
            pending: 0,
            renderers: HashMap::new(),
        })
    })
}

struct Reservation {
    id: u64,
    pending: bool,
}
impl Reservation {
    fn new() -> Result<Self> {
        let mut guard = registry()
            .lock()
            .map_err(|_| gpu_error("Renderer registry unavailable"))?;
        if guard.renderers.len() + guard.pending >= 2 {
            return Err((4, "Renderer context budget reached".into()));
        }
        let id = guard.next;
        guard.next = id
            .checked_add(1)
            .ok_or((4, "Renderer handle budget exhausted".into()))?;
        guard.pending += 1;
        Ok(Self { id, pending: true })
    }
}
impl Drop for Reservation {
    fn drop(&mut self) {
        if self.pending {
            if let Ok(mut guard) = registry().lock() {
                guard.pending -= 1;
            }
        }
    }
}

// Every exported operation contains unwinding. The caller still owns the C
// pointer/lifetime contract documented in aelo_renderer.h.
unsafe fn message(output: *mut u8, capacity: usize, value: &str) {
    if output.is_null() || capacity == 0 {
        return;
    }
    let clean = value.replace('\0', " ");
    let mut count = clean.len().min(capacity - 1);
    while !clean.is_char_boundary(count) {
        count -= 1;
    }
    unsafe {
        ptr::copy_nonoverlapping(clean.as_ptr(), output, count);
        *output.add(count) = 0;
    }
}
fn boundary(error: *mut u8, capacity: usize, action: impl FnOnce() -> Result<()>) -> i32 {
    let outcome = catch_unwind(AssertUnwindSafe(action));
    let (status, text) = match outcome {
        Ok(Ok(())) => (0, String::new()),
        Ok(Err(failure)) => failure,
        // The panic's own words go into the viewer's log, so a stop can be
        // traced to its cause.
        Err(payload) => {
            let said = payload
                .downcast_ref::<&str>()
                .map(|text| (*text).to_owned())
                .or_else(|| payload.downcast_ref::<String>().cloned())
                .unwrap_or_default();
            (
                255,
                format!(
                    "Rust renderer stopped after a contained panic ({}); OpenGL remains active",
                    if said.is_empty() {
                        "no message"
                    } else {
                        said.as_str()
                    }
                ),
            )
        }
    };
    // SAFETY: the FFI caller supplies a writable, non-aliasing error buffer.
    unsafe {
        message(error, capacity, &text);
    }
    status
}
unsafe fn reference<'a, T>(pointer: *const T) -> Result<&'a T> {
    if pointer.is_null() || !(pointer as usize).is_multiple_of(align_of::<T>()) {
        return Err(invalid("Missing or unaligned descriptor"));
    }
    // SAFETY: the C ABI requires a live descriptor of this type.
    Ok(unsafe { &*pointer })
}
unsafe fn input_slice<'a, T>(pointer: *const T, count: usize, maximum: usize) -> Result<&'a [T]> {
    if count == 0
        || count > maximum
        || pointer.is_null()
        || !(pointer as usize).is_multiple_of(align_of::<T>())
    {
        return Err(invalid("Missing, unaligned or oversized scene buffer"));
    }
    // SAFETY: bounded lengths are checked above; allocation/lifetime are the C caller's contract.
    Ok(unsafe { slice::from_raw_parts(pointer, count) })
}
unsafe fn optional_slice<'a, T>(
    pointer: *const T,
    count: usize,
    maximum: usize,
) -> Result<&'a [T]> {
    if count == 0 {
        return Ok(&[]);
    }
    unsafe { input_slice(pointer, count, maximum) }
}
fn with_renderer<T>(
    handle: u64,
    action: impl FnOnce(&mut gpu::Renderer) -> Result<T>,
) -> Result<T> {
    let renderer = {
        let guard = registry()
            .lock()
            .map_err(|_| gpu_error("Renderer registry unavailable after a failure"))?;
        guard
            .renderers
            .get(&handle)
            .cloned()
            .ok_or((3, "Unknown renderer handle".into()))?
    };
    let mut guard = renderer
        .lock()
        .map_err(|_| gpu_error("This renderer context stopped after a failure"))?;
    action(&mut guard)
}

#[no_mangle]
pub extern "C" fn aelo_renderer_abi_version() -> u32 {
    ABI
}

/// # Safety
/// All output pointers must satisfy the C header's writable-memory contract.
#[no_mangle]
pub unsafe extern "C" fn aelo_renderer_create(
    backend: u32,
    handle: *mut u64,
    error: *mut u8,
    capacity: usize,
) -> i32 {
    boundary(error, capacity, || {
        if handle.is_null() || !(handle as usize).is_multiple_of(align_of::<u64>()) {
            return Err(invalid("Missing handle output"));
        }
        unsafe {
            *handle = 0;
        }
        let mut reservation = Reservation::new()?;
        // GPU initialization never holds the registry lock. A slow or failed
        // adapter cannot block release of another preview context.
        let renderer = gpu::Renderer::new(backend)?;
        let mut guard = registry()
            .lock()
            .map_err(|_| gpu_error("Renderer registry unavailable"))?;
        guard
            .renderers
            .insert(reservation.id, Arc::new(Mutex::new(renderer)));
        guard.pending -= 1;
        reservation.pending = false;
        unsafe {
            *handle = reservation.id;
        }
        Ok(())
    })
}

/// Checks a scene descriptor and builds it without holding the renderer.
///
/// # Safety
/// The descriptor and its buffers must remain live and immutable for the call.
unsafe fn build_scene(handle: u64, scene: *const Scene) -> Result<gpu::Staged> {
    {
        let scene = unsafe { reference(scene)? };
        if scene.struct_size as usize != size_of::<Scene>() || scene.abi_version != ABI {
            return Err(invalid("Renderer scene ABI mismatch"));
        }
        let vertices = unsafe { input_slice(scene.vertices, scene.vertex_count, MAX_VERTICES)? };
        let indices = unsafe { input_slice(scene.indices, scene.index_count, MAX_INDICES)? };
        validate_scene(vertices, indices)?;
        let textures =
            unsafe { optional_slice(scene.textures, scene.texture_count, MAX_TEXTURES)? };
        let draws = unsafe { optional_slice(scene.draws, scene.draw_count, MAX_DRAWS)? };
        validate_draws(draws, indices.len(), textures.len())?;
        let pixels = unsafe { texture_pixels(textures)? };
        // Built outside the renderer lock: frames drawn on other threads keep
        // using the scene on show until the quick swap at the end.
        let builder = with_renderer(handle, |renderer| Ok(renderer.builder()))?;
        builder.build(vertices, indices, &pixels, draws)
    }
}

/// # Safety
/// The descriptor and its buffers must remain live and immutable for the call.
#[no_mangle]
pub unsafe extern "C" fn aelo_renderer_upload(
    handle: u64,
    scene: *const Scene,
    error: *mut u8,
    capacity: usize,
) -> i32 {
    boundary(error, capacity, || {
        let staged = unsafe { build_scene(handle, scene)? };
        with_renderer(handle, |renderer| {
            renderer.commit(staged);
            Ok(())
        })
    })
}

/// ABI 9: builds a scene while frames keep drawing the one on show. It goes
/// on show at `aelo_renderer_swap`; a later stage replaces an unswapped one.
///
/// # Safety
/// The descriptor and its buffers must remain live and immutable for the call.
#[no_mangle]
pub unsafe extern "C" fn aelo_renderer_stage(
    handle: u64,
    scene: *const Scene,
    error: *mut u8,
    capacity: usize,
) -> i32 {
    boundary(error, capacity, || {
        let staged = unsafe { build_scene(handle, scene)? };
        with_renderer(handle, |renderer| {
            renderer.stage(staged);
            Ok(())
        })
    })
}

/// ABI 15: sharper copies of textures already in the scene on show, by
/// slot. Only their pixels change: materials keep their alpha handling.
/// `scene_textures` is the scene's texture count, to catch a scene that
/// changed. Built outside the renderer lock, so frames keep drawing.
///
/// # Safety
/// `slots` and `textures` must hold `count` entries, live for the call.
#[no_mangle]
pub unsafe extern "C" fn aelo_renderer_replace_textures(
    handle: u64,
    slots: *const u32,
    textures: *const Texture,
    count: usize,
    scene_textures: usize,
    error: *mut u8,
    capacity: usize,
) -> i32 {
    boundary(error, capacity, || {
        if count == 0 {
            return Ok(());
        }
        let slots = unsafe { input_slice(slots, count, MAX_TEXTURES)? };
        let textures = unsafe { input_slice(textures, count, MAX_TEXTURES)? };
        let pixels = unsafe { texture_pixels(textures)? };
        let (builder, plain) =
            with_renderer(handle, |renderer| Ok((renderer.builder(), renderer.bump_slots(slots))))?;
        let jobs: Vec<(&TexturePixels<'_>, bool)> = pixels.iter().zip(plain).collect();
        let made = builder.make_textures(&jobs);
        let keys = pixels
            .iter()
            .map(|texture| gpu::pixel_key(texture.width, texture.height, texture.rgba))
            .collect();
        with_renderer(handle, |renderer| {
            renderer.replace_textures(scene_textures, slots, made, keys)
        })
    })
}

/// ABI 15: 1 when this renderer sends textures to the card block-compressed
/// (a quarter to an eighth of the memory), 0 when not or unknown.
#[no_mangle]
pub extern "C" fn aelo_renderer_compresses_textures(handle: u64) -> i32 {
    let mut ignored = [0_u8; 1];
    let mut answer = 0;
    let status = boundary(ignored.as_mut_ptr(), ignored.len(), || {
        answer = with_renderer(handle, |renderer| Ok(i32::from(renderer.compresses())))?;
        Ok(())
    });
    if status == 0 {
        answer
    } else {
        0
    }
}

/// ABI 9: puts the staged scene on show. Status 0 with nothing staged is
/// reported as an invalid call so callers notice a missing stage.
///
/// # Safety
/// `error` must be writable for `capacity` bytes or null.
#[no_mangle]
pub unsafe extern "C" fn aelo_renderer_swap(handle: u64, error: *mut u8, capacity: usize) -> i32 {
    boundary(error, capacity, || {
        with_renderer(handle, |renderer| {
            if renderer.swap() {
                Ok(())
            } else {
                Err(invalid("No staged scene to show"))
            }
        })
    })
}

/// # Safety
/// The frame must be live and its RGBA output writable and non-aliasing.
#[no_mangle]
pub unsafe extern "C" fn aelo_renderer_render(
    handle: u64,
    frame: *const Frame,
    error: *mut u8,
    capacity: usize,
) -> i32 {
    boundary(error, capacity, || {
        let frame = unsafe { reference(frame)? };
        let matrix = camera(frame)?;
        with_renderer(handle, |renderer| renderer.render(frame, matrix))
    })
}

/// Makes (or remakes, for a new size) the picture shared with OpenGL.
/// Status 5 means this computer cannot share; keep copying pixels instead.
///
/// # Safety
/// The share descriptor must be live and writable.
#[no_mangle]
pub unsafe extern "C" fn aelo_renderer_share(
    handle: u64,
    share: *mut Share,
    error: *mut u8,
    capacity: usize,
) -> i32 {
    boundary(error, capacity, || {
        if share.is_null() {
            return Err(invalid("Share descriptor is missing"));
        }
        // SAFETY: the caller guarantees a live, writable descriptor.
        let share = unsafe { &mut *share };
        if share.struct_size as usize != size_of::<Share>() || share.abi_version != ABI {
            return Err(invalid("Renderer share ABI mismatch"));
        }
        if share.width == 0
            || share.height == 0
            || share.width > MAX_EXTENT
            || share.height > MAX_EXTENT
        {
            return Err(invalid("Shared picture size exceeds the preview budget"));
        }
        let handles = with_renderer(handle, |renderer| renderer.share(share.width, share.height))?;
        share.memory = handles.memory;
        share.memory_size = handles.memory_size;
        share.ready = handles.ready;
        share.read = handles.read;
        share.device_uuid = handles.device_uuid;
        Ok(())
    })
}

/// # Safety
/// The name buffer must be writable for capacity bytes, or null with zero capacity.
#[no_mangle]
pub unsafe extern "C" fn aelo_renderer_adapter(
    handle: u64,
    output: *mut u8,
    capacity: usize,
) -> i32 {
    let mut name = String::new();
    let status = boundary(output, capacity, || {
        name = with_renderer(handle, |renderer| Ok(renderer.adapter_name.clone()))?;
        Ok(())
    });
    if status == 0 {
        unsafe {
            message(output, capacity, &name);
        }
    }
    status
}

/// GPU milliseconds of recent frames, smoothed: the whole frame, then
/// shadows, reflections, scene, corner shading, see-through surfaces and
/// finishing. Returns 1, writing nothing, where the card cannot time frames
/// or no reading has come back yet.
///
/// # Safety
/// `times` must be writable for `count` floats, or null with zero count.
#[no_mangle]
pub unsafe extern "C" fn aelo_renderer_gpu_times(
    handle: u64,
    times: *mut f32,
    count: usize,
) -> i32 {
    boundary(ptr::null_mut(), 0, || {
        let measured = with_renderer(handle, |renderer| Ok(renderer.gpu_times()))?
            .ok_or((1, String::new()))?;
        if count == 0 {
            return Ok(());
        }
        if times.is_null() || !(times as usize).is_multiple_of(align_of::<f32>()) {
            return Err(invalid("Missing or unaligned times"));
        }
        let filled = count.min(measured.len());
        // SAFETY: the caller supplies room for `count` floats.
        unsafe { ptr::copy_nonoverlapping(measured.as_ptr(), times, filled) };
        Ok(())
    })
}

#[no_mangle]
pub extern "C" fn aelo_renderer_destroy(handle: u64) -> i32 {
    boundary(ptr::null_mut(), 0, || {
        let removed = {
            let mut guard = registry()
                .lock()
                .map_err(|_| gpu_error("Renderer registry unavailable"))?;
            guard
                .renderers
                .remove(&handle)
                .ok_or((3, "Unknown renderer handle".into()))?
        };
        drop(removed);
        Ok(())
    })
}

#[cfg(test)]
mod tests;
