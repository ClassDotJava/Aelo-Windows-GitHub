// SPDX-License-Identifier: LGPL-2.1-only
use crate::{
    boundary, invalid, optional_slice, reference, with_renderer, Result, ABI, MAX_BONES,
    MAX_VERTICES, NO_TEXTURE,
};
use bytemuck::{Pod, Zeroable};
use glam::{Mat4, Vec3};
use std::mem::size_of;

#[repr(C)]
#[derive(Clone, Copy, Debug, PartialEq, Pod, Zeroable)]
pub struct Influence {
    pub joints: [u32; 4],
    pub weights: [f32; 4],
}
#[repr(C)]
#[derive(Clone, Copy, Debug, Pod, Zeroable)]
pub struct Bone {
    pub transform: [f32; 16],
}
#[repr(C)]
pub struct Skin {
    pub struct_size: u32,
    pub abi_version: u32,
    pub influences: *const Influence,
    pub influence_count: usize,
    pub bones: *const Bone,
    pub bone_count: usize,
}
#[repr(C)]
#[derive(Clone, Copy, Debug)]
pub struct Environment {
    pub struct_size: u32,
    pub abi_version: u32,
    pub enabled: u32,
    /// ABI 14: `ENVIRONMENT_NO_SHADOWS`; other bits must be 0.
    pub options: u32,
    pub sun_direction: [f32; 4],
    pub sun_color: [f32; 4],
    pub ambient: [f32; 4],
    pub sky_color: [f32; 4],
    pub horizon_color: [f32; 4],
    pub fog_color_density: [f32; 4],
    pub water_color: [f32; 4],
    /// Time, cloud cover, units per metre, pending bake display (off/still/scan).
    pub parameters: [f32; 4],
    /// Local lights in use, at most [`MAX_LIGHTS`].
    pub light_count: u32,
    pub light_reserved: [u32; 3],
    /// Each light: position xyz and radius (scene units), then linear colour
    /// rgb and falloff.
    pub lights: [[f32; 8]; MAX_LIGHTS],
    /// User exposure, exposure min and max, metering coefficient.
    pub tone: [f32; 4],
    /// Tone curve (0 PBR Neutral, 1 ACES Hill), curve mix, colour of the code
    /// on waiting skin (0xRRGGBB as a whole number, 0 for the usual green),
    /// vibrance.
    pub curve: [f32; 4],
    /// Grade strength, contrast, saturation, warmth.
    pub grade: [f32; 4],
    /// Black point, white point, gamma, fade.
    pub levels: [f32; 4],
    /// Render scale, smooth edges (0 or 1), sharpen, contact shadows.
    pub quality: [f32; 4],
    /// Shadow softness, corner shading, glow, reflections (0 or 1).
    pub lighting: [f32; 4],
    /// Bloom, vignette, reserved, reserved.
    pub finish: [f32; 4],
    /// ABI 11: projector lights: the way each points, then the cosine of
    /// half its cone; all zeros for a lamp that shines all around.
    pub spots: [[f32; 4]; MAX_LIGHTS],
    /// ABI 12: each projector's up direction (the picture's top), then its
    /// ambiance (light thrown evenly, without facing it).
    pub projectors: [[f32; 4]; MAX_LIGHTS],
    /// ABI 12: the picture each projector throws, [`NO_TEXTURE`] for none.
    pub projector_textures: [u32; MAX_LIGHTS],
    /// ABI 12: two wind directions water ripples travel (their length sets
    /// the speed; zeros for the usual wind).
    pub waves: [f32; 4],
    /// ABI 12: ripple strength, then reserved zeros.
    pub ripples: [f32; 4],
}
pub const MAX_LIGHTS: usize = 8;
/// ABI 14 environment option: no sun shadows (the viewer's Shadows set to none).
pub const ENVIRONMENT_NO_SHADOWS: u32 = 1;
impl Default for Environment {
    fn default() -> Self {
        Self {
            struct_size: size_of::<Self>() as u32,
            abi_version: ABI,
            enabled: 0,
            options: 0,
            sun_direction: [0.35, -0.5, 0.8, 0.0],
            sun_color: [0.7, 0.7, 0.7, 1.0],
            ambient: [0.3, 0.3, 0.3, 1.0],
            sky_color: [0.15, 0.35, 0.65, 1.0],
            horizon_color: [0.6, 0.7, 0.8, 1.0],
            fog_color_density: [0.6, 0.7, 0.8, 0.0],
            water_color: [0.04, 0.18, 0.24, 0.8],
            parameters: [0.0, 0.0, 1.0, 0.0],
            light_count: 0,
            light_reserved: [0; 3],
            lights: [[0.0; 8]; MAX_LIGHTS],
            tone: [1.0, 0.5, 2.0, 0.175],
            curve: [0.0, 1.0, 0.0, 0.0],
            grade: [0.0, 1.0, 1.0, 0.0],
            levels: [0.0, 1.0, 1.0, 0.0],
            quality: [1.0, 1.0, 0.3, 0.6],
            lighting: [0.5, 0.8, 1.0, 1.0],
            finish: [0.25, 0.1, 0.0, 0.0],
            spots: [[0.0; 4]; MAX_LIGHTS],
            projectors: [[0.0; 4]; MAX_LIGHTS],
            projector_textures: [NO_TEXTURE; MAX_LIGHTS],
            waves: [0.0; 4],
            ripples: [1.0, 0.0, 0.0, 0.0],
        }
    }
}
/// The viewer's exposure, tone curve and grade must be in their ranges.
fn validate_look(value: &Environment) -> Result<()> {
    let within = |v: f32, low: f32, high: f32| v.is_finite() && (low..=high).contains(&v);
    let [user, low, high, coefficient] = value.tone;
    let [curve, mix, code_colour, vibrance] = value.curve;
    let [strength, contrast, saturation, warmth] = value.grade;
    let [black, white, gamma, fade] = value.levels;
    let ok = within(user, 0.1, 8.0)
        && within(low, 0.05, 16.0)
        && within(high, low, 16.0)
        && within(coefficient, 0.01, 4.0)
        && (curve == 0.0 || curve == 1.0)
        && within(mix, 0.0, 1.0)
        && within(code_colour, 0.0, 16_777_215.0)
        && code_colour.fract() == 0.0
        && within(vibrance, -1.0, 1.0)
        && within(strength, 0.0, 1.0)
        && within(contrast, 0.5, 2.0)
        && within(saturation, 0.0, 2.5)
        && within(warmth, -1.0, 1.0)
        && within(black, 0.0, 0.4)
        && within(white, 0.5, 1.0)
        && within(gamma, 0.5, 2.0)
        && within(fade, 0.0, 1.0)
        && within(value.quality[0], 0.5, 2.0)
        && [value.quality[1], value.lighting[3]]
            .iter()
            .all(|&flag| flag == 0.0 || flag == 1.0)
        && within(value.quality[2], 0.0, 1.0)
        && within(value.quality[3], 0.0, 1.0)
        && within(value.lighting[0], 0.0, 1.0)
        && within(value.lighting[1], 0.0, 1.5)
        && within(value.lighting[2], 0.0, 2.0)
        && within(value.finish[0], 0.0, 1.0)
        && within(value.finish[1], 0.0, 1.0)
        && within(value.finish[2], 0.0, 1.0)
        && within(value.finish[3], 0.0, 1.0);
    if ok {
        Ok(())
    } else {
        Err(invalid(
            "Invalid exposure, tone curve, grade or picture options",
        ))
    }
}
pub fn validate_environment(value: &Environment) -> Result<()> {
    if value.struct_size as usize != size_of::<Environment>()
        || value.abi_version != ABI
        || value.enabled > 1
        || value.options & !ENVIRONMENT_NO_SHADOWS != 0
    {
        return Err(invalid("Environment ABI or flags mismatch"));
    }
    validate_look(value)?;
    if value.enabled == 0 {
        return Ok(());
    }
    for color in [
        &value.sun_color,
        &value.ambient,
        &value.sky_color,
        &value.horizon_color,
        &value.water_color,
    ] {
        if color
            .iter()
            .any(|v| !v.is_finite() || !(0.0..=32.0).contains(v))
        {
            return Err(invalid("Invalid environment color"));
        }
    }
    if value
        .sun_direction
        .iter()
        .any(|v| !v.is_finite() || v.abs() > 1_000_000.0)
        || Vec3::from_slice(&value.sun_direction[..3]).length_squared() < 1e-8
        || value
            .fog_color_density
            .iter()
            .any(|v| !v.is_finite() || !(0.0..=32.0).contains(v))
        || value.parameters.iter().any(|v| !v.is_finite())
        || value.parameters[0].abs() > 1e9
        || !(0.0..=1.0).contains(&value.parameters[1])
        || !(0.00001..=1000.0).contains(&value.parameters[2])
        || ![0.0, 1.0, 2.0].contains(&value.parameters[3])
    {
        return Err(invalid("Invalid environment lighting, fog or time"));
    }
    if value.light_count as usize > MAX_LIGHTS
        || value.light_reserved != [0; 3]
        || value.lights[..value.light_count as usize]
            .iter()
            .any(|light| {
                light.iter().any(|v| !v.is_finite())
                    || light[..3].iter().any(|v| v.abs() > 1_000_000.0)
                    || !(0.0001..=1_000_000.0).contains(&light[3])
                    || light[4..7].iter().any(|v| !(0.0..=32.0).contains(v))
                    || !(0.0..=16.0).contains(&light[7])
            })
        || value.spots[..value.light_count as usize]
            .iter()
            .any(|spot| {
                spot.iter().any(|v| !v.is_finite())
                    || !(0.0..=1.0).contains(&spot[3])
                    || (spot[3] > 0.0 && (Vec3::from_slice(&spot[..3]).length() - 1.0).abs() > 0.01)
            })
    {
        return Err(invalid("Invalid local light"));
    }
    // A projector's up direction is a direction; its picture is checked
    // against the scene when it is drawn, since scenes swap independently.
    if value.projectors[..value.light_count as usize]
        .iter()
        .zip(&value.projector_textures)
        .any(|(up, &texture)| {
            up.iter().any(|v| !v.is_finite())
                || !(0.0..=1.0).contains(&up[3])
                || (texture != NO_TEXTURE
                    && (Vec3::from_slice(&up[..3]).length() - 1.0).abs() > 0.01)
        })
        || value
            .waves
            .iter()
            .any(|v| !v.is_finite() || v.abs() > 100.0)
        || !value.ripples[0].is_finite()
        || !(0.0..=4.0).contains(&value.ripples[0])
        || value.ripples[1..] != [0.0; 3]
    {
        return Err(invalid("Invalid projector or water"));
    }
    Ok(())
}
/// ABI 12: one particle for the frames that follow (see aelo_renderer.h).
#[repr(C)]
#[derive(Clone, Copy, Debug, Pod, Zeroable)]
pub struct Particle {
    pub position: [f32; 3],
    pub glow: f32,
    pub size: [f32; 2],
    pub texture: u32,
    pub flags: u32,
    pub color: [f32; 4],
    pub direction: [f32; 3],
    pub reserved: u32,
}
pub const MAX_PARTICLES: usize = 16384;
/// Adds light (fire, sparkles) instead of covering what is behind.
pub const PARTICLE_ADDITIVE: u32 = 1;
/// Shows its own colours, unlit.
pub const PARTICLE_EMISSIVE: u32 = 2;
pub(crate) fn validate_particles(particles: &[Particle]) -> Result<()> {
    let bad = particles.iter().any(|p| {
        p.position
            .iter()
            .chain(&p.direction)
            .any(|v| !v.is_finite() || v.abs() > 1_000_000.0)
            || p.size.iter().any(|v| !v.is_finite() || !(0.0..=1_000.0).contains(v))
            || p.color.iter().any(|v| !v.is_finite() || !(0.0..=1.0).contains(v))
            || !p.glow.is_finite()
            || !(0.0..=1.0).contains(&p.glow)
            || p.flags & !(PARTICLE_ADDITIVE | PARTICLE_EMISSIVE) != 0
            || p.reserved != 0
    });
    if bad {
        Err(invalid("Invalid particle"))
    } else {
        Ok(())
    }
}
/// ABI 13: one particle ribbon for the frames that follow: a strip from an
/// earlier point to this one (see aelo_renderer.h).
#[repr(C)]
#[derive(Clone, Copy, Debug, Pod, Zeroable)]
pub struct Ribbon {
    /// This end, then the earlier end.
    pub ends: [[f32; 3]; 2],
    /// Half the strip's width across each end.
    pub across: [[f32; 3]; 2],
    pub colors: [[f32; 4]; 2],
    pub glows: [f32; 2],
    pub texture: u32,
    pub flags: u32,
}
pub(crate) fn validate_ribbons(ribbons: &[Ribbon]) -> Result<()> {
    let bad = ribbons.iter().any(|r| {
        r.ends
            .iter()
            .flatten()
            .any(|v| !v.is_finite() || v.abs() > 1_000_000.0)
            || r.across.iter().flatten().any(|v| !v.is_finite() || v.abs() > 1_000.0)
            || r.colors.iter().flatten().any(|v| !v.is_finite() || !(0.0..=1.0).contains(v))
            || r.glows.iter().any(|v| !v.is_finite() || !(0.0..=1.0).contains(v))
            || r.flags & !(PARTICLE_ADDITIVE | PARTICLE_EMISSIVE) != 0
    });
    if bad {
        Err(invalid("Invalid particle ribbon"))
    } else {
        Ok(())
    }
}
/// # Safety
/// The particle array must be live and readable for this call.
#[no_mangle]
pub unsafe extern "C" fn aelo_renderer_set_particles(
    handle: u64,
    particles: *const Particle,
    count: usize,
    error: *mut u8,
    capacity: usize,
) -> i32 {
    boundary(error, capacity, || {
        let list = unsafe { optional_slice(particles, count, MAX_PARTICLES)? };
        validate_particles(list)?;
        with_renderer(handle, |renderer| {
            renderer.set_particles(list);
            Ok(())
        })
    })
}
/// # Safety
/// The ribbon array must be live and readable for this call.
#[no_mangle]
pub unsafe extern "C" fn aelo_renderer_set_ribbons(
    handle: u64,
    ribbons: *const Ribbon,
    count: usize,
    error: *mut u8,
    capacity: usize,
) -> i32 {
    boundary(error, capacity, || {
        let list = unsafe { optional_slice(ribbons, count, MAX_PARTICLES)? };
        validate_ribbons(list)?;
        with_renderer(handle, |renderer| {
            renderer.set_ribbons(list);
            Ok(())
        })
    })
}
#[repr(C)]
#[derive(Clone, Copy, Pod, Zeroable)]
pub struct GpuBone {
    pub transform: [f32; 16],
    pub normal: [f32; 16],
}
pub fn validate_skin(
    influences: &[Influence],
    bones: &[Bone],
    vertices: usize,
) -> Result<Vec<GpuBone>> {
    if influences.len() != vertices {
        return Err(invalid(
            "Skin must match the scene vertex count and bone budget",
        ));
    }
    for influence in influences {
        for (&joint, &weight) in influence.joints.iter().zip(&influence.weights) {
            if !weight.is_finite()
                || !(0.0..=1.0).contains(&weight)
                || (weight > 0.0 && joint as usize >= bones.len())
            {
                return Err(invalid("Invalid skin joint or weight"));
            }
        }
    }
    pose_palette(bones)
}

/// A new pose for influences already checked against this many bones: only
/// the bones are looked at, so a pose every frame stays cheap.
pub fn pose_palette(bones: &[Bone]) -> Result<Vec<GpuBone>> {
    if bones.is_empty() || bones.len() > MAX_BONES {
        return Err(invalid(
            "Skin must match the scene vertex count and bone budget",
        ));
    }
    // Content bones are never a reason to lose the scene. Creators often
    // shrink a joint to nothing to hide part of a rigged mesh, as the viewer
    // allows: those stay as they are, with plain normals. A bone that is not
    // a usable placement at all (not finite, huge, or projective) folds its
    // vertices to a single point, so they draw nothing.
    let folded = {
        let mut point = [0.0; 16];
        point[15] = 1.0;
        point
    };
    Ok(bones
        .iter()
        .map(|bone| {
            let matrix = Mat4::from_cols_array(&bone.transform);
            let usable = matrix.is_finite()
                && matrix.x_axis.w.abs() <= 1e-4
                && matrix.y_axis.w.abs() <= 1e-4
                && matrix.z_axis.w.abs() <= 1e-4
                && (matrix.w_axis.w - 1.0).abs() <= 1e-4
                && bone.transform.iter().all(|v| v.abs() <= 1e6);
            if !usable {
                return GpuBone {
                    transform: folded,
                    normal: Mat4::IDENTITY.to_cols_array(),
                };
            }
            let normal = if matrix.determinant().abs() < 1e-12 {
                Mat4::IDENTITY
            } else {
                matrix.inverse().transpose()
            };
            GpuBone {
                transform: bone.transform,
                normal: if normal.is_finite() {
                    normal.to_cols_array()
                } else {
                    Mat4::IDENTITY.to_cols_array()
                },
            }
        })
        .collect())
}

/// # Safety
/// Descriptors and borrowed arrays follow aelo_renderer.h's lifetime contract.
#[no_mangle]
pub unsafe extern "C" fn aelo_renderer_set_skin(
    handle: u64,
    skin: *const Skin,
    error: *mut u8,
    capacity: usize,
) -> i32 {
    boundary(error, capacity, || {
        let skin = unsafe { reference(skin)? };
        if skin.struct_size as usize != size_of::<Skin>() || skin.abi_version != ABI {
            return Err(invalid("Skin ABI mismatch"));
        }
        let influences =
            unsafe { optional_slice(skin.influences, skin.influence_count, MAX_VERTICES)? };
        let bones = unsafe { optional_slice(skin.bones, skin.bone_count, MAX_BONES)? };
        with_renderer(handle, |renderer| renderer.set_skin(influences, bones))
    })
}
/// # Safety
/// The environment descriptor must be live and readable for this call.
#[no_mangle]
pub unsafe extern "C" fn aelo_renderer_set_environment(
    handle: u64,
    environment: *const Environment,
    error: *mut u8,
    capacity: usize,
) -> i32 {
    boundary(error, capacity, || {
        let value = unsafe { reference(environment)? };
        validate_environment(value)?;
        with_renderer(handle, |renderer| {
            renderer.environment = if value.enabled == 0 {
                Environment::default()
            } else {
                *value
            };
            Ok(())
        })
    })
}
