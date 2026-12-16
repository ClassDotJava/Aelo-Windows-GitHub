// SPDX-License-Identifier: LGPL-2.1-only
use super::*;

fn triangle() -> (Vec<Vertex>, Vec<u32>) {
    let vertices = [[-0.8, 0.0, -0.8], [0.8, 0.0, -0.8], [0.0, 0.0, 0.8]].map(|position| Vertex {
        position,
        normal: [0.0, -1.0, 0.0],
        color: [1.0, 0.0, 0.0, 1.0],
        uv: [0.0, 0.0],
    });
    (vertices.into(), vec![0, 1, 2])
}
fn frame(pixels: &mut [u8], width: u32, height: u32) -> Frame {
    Frame {
        struct_size: size_of::<Frame>() as u32,
        abi_version: ABI,
        width,
        height,
        eye: [0.0, -3.0, 0.0],
        target: [0.0; 3],
        up: [0.0, 0.0, 1.0],
        fov_y_radians: 60.0_f32.to_radians(),
        near_clip: 0.1,
        far_clip: 10.0,
        background: [0.0, 0.0, 0.0, 1.0],
        flags: 0,
        reserved: 0,
        rgba: pixels.as_mut_ptr(),
        rgba_capacity: pixels.len(),
    }
}

#[test]
fn c_layout_is_fixed() {
    assert_eq!(size_of::<Vertex>(), 48);
    assert_eq!(std::mem::offset_of!(Vertex, color), 24);
    assert_eq!(size_of::<Influence>(), 32);
    assert_eq!(size_of::<Bone>(), 64);
    assert_eq!(size_of::<Environment>(), 848);
    assert_eq!(size_of::<Particle>(), 64);
    assert_eq!(size_of::<Ribbon>(), 96);
    if size_of::<usize>() == 8 {
        assert_eq!(size_of::<Share>(), 64);
    }
    if size_of::<usize>() == 8 {
        assert_eq!(size_of::<Scene>(), 72);
        assert_eq!(size_of::<Texture>(), 24);
        assert_eq!(size_of::<Draw>(), 200);
        assert_eq!(size_of::<Frame>(), 104);
        assert_eq!(std::mem::offset_of!(Frame, rgba), 88);
        assert_eq!(size_of::<Skin>(), 40);
    }
}

#[test]
fn rejects_invalid_skin_and_environment_without_gpu_work() {
    use world::{validate_environment, validate_skin};
    let identity = Bone {
        transform: Mat4::IDENTITY.to_cols_array(),
    };
    let mut influences = vec![
        Influence {
            joints: [0; 4],
            weights: [1.0, 0.0, 0.0, 0.0]
        };
        3
    ];
    assert!(validate_skin(&influences, &[identity], 3).is_ok());
    assert!(validate_skin(&influences, &[identity], 4).is_err());
    influences[0].joints[0] = 1;
    assert!(validate_skin(&influences, &[identity], 3).is_err());
    influences[0].joints[0] = 0;
    influences[0].weights[0] = f32::NAN;
    assert!(validate_skin(&influences, &[identity], 3).is_err());
    influences[0].weights = [0.0; 4];
    influences[0].joints = [u32::MAX; 4];
    assert!(validate_skin(&influences, &[identity], 3).is_ok()); // Static vertices never dereference joint IDs.
                                                                 // A joint shrunk to nothing (creators hide parts this way) keeps the
                                                                 // scene, and a broken bone folds its vertices to a point instead.
    let flat = validate_skin(
        &influences,
        &[Bone {
            transform: Mat4::from_scale(Vec3::ZERO).to_cols_array(),
        }],
        3,
    )
    .unwrap();
    assert_eq!(flat[0].normal, Mat4::IDENTITY.to_cols_array());
    let mut broken = Mat4::IDENTITY.to_cols_array();
    broken[5] = f32::NAN;
    let folded = validate_skin(&influences, &[Bone { transform: broken }], 3).unwrap();
    assert!(folded[0].transform[..15].iter().all(|v| *v == 0.0));
    assert_eq!(folded[0].transform[15], 1.0);
    let scaled = Mat4::from_scale(Vec3::new(2.0, 1.0, 0.5));
    let palette = validate_skin(
        &influences,
        &[Bone {
            transform: scaled.to_cols_array(),
        }],
        3,
    )
    .unwrap();
    assert_eq!(
        palette[0].normal,
        scaled.inverse().transpose().to_cols_array()
    );
    let mut env = Environment {
        enabled: 1,
        ..Environment::default()
    };
    assert!(validate_environment(&env).is_ok());
    for mode in [0.0, 1.0, 2.0, -1.0, 0.5, 3.0] {
        env.parameters[3] = mode;
        assert_eq!(validate_environment(&env).is_ok(), [0.0, 1.0, 2.0].contains(&mode));
    }
    env.parameters[3] = 0.0;
    env.parameters[1] = 1.1;
    assert!(validate_environment(&env).is_err());
    env.parameters[1] = 0.5;
    env.sun_direction = [0.0; 4];
    assert!(validate_environment(&env).is_err());
    env.enabled = 0;
    assert!(validate_environment(&env).is_ok());
    env.abi_version = ABI + 1;
    assert!(validate_environment(&env).is_err());
}

#[test]
#[ignore = "Explicit skeletal/world GPU pixel check; never launches a viewer"]
fn avatar_world_gpu_pixels() {
    let mut renderer = gpu::Renderer::new(0).unwrap();
    println!("Avatar/world adapter: {}", renderer.adapter_name);
    let (vertices, indices) = triangle();
    renderer
        .upload(
            &vertices,
            &indices,
            &[],
            &[Draw {
                first_index: 0,
                index_count: 3,
                texture_index: NO_TEXTURE,
                flags: FULLBRIGHT,
                ..Draw::BASE
            }],
        )
        .unwrap();
    let influences = vec![
        Influence {
            joints: [0; 4],
            weights: [1.0, 0.0, 0.0, 0.0]
        };
        3
    ];
    let identity = Bone {
        transform: Mat4::IDENTITY.to_cols_array(),
    };
    renderer.set_skin(&influences, &[identity]).unwrap();
    let mut pixels = vec![0_u8; 96 * 96 * 4];
    let mut request = frame(&mut pixels, 96, 96);
    renderer
        .render(&request, camera(&request).unwrap())
        .unwrap();
    let original = pixels.clone();
    // Bottom-first rows are the same picture, rows reversed, for OpenGL.
    renderer.environment.quality[1] = 0.0;
    let top_first = {
        renderer
            .render(&request, camera(&request).unwrap())
            .unwrap();
        pixels.clone()
    };
    request.flags = BOTTOM_FIRST;
    renderer
        .render(&request, camera(&request).unwrap())
        .unwrap();
    let row = 96 * 4;
    for y in 0..96 {
        assert_eq!(
            pixels[y * row..(y + 1) * row],
            top_first[(95 - y) * row..(96 - y) * row],
            "Bottom-first row {y} must match the flipped top-first frame"
        );
    }
    request.flags = 0;
    renderer.environment.quality[1] = 1.0;
    let center = |image: &[u8]| {
        let mut x = 0_usize;
        let mut count = 0_usize;
        for (i, p) in image.as_chunks::<4>().0.iter().enumerate() {
            if p[0] > 180 && p[1] < 30 && p[2] < 30 {
                x += i % 96;
                count += 1;
            }
        }
        assert!(count > 100);
        x as f32 / count as f32
    };
    let moved = Bone {
        transform: Mat4::from_translation(Vec3::new(0.65, 0.0, 0.0)).to_cols_array(),
    };
    renderer.set_skin(&[], &[moved]).unwrap();
    renderer
        .render(&request, camera(&request).unwrap())
        .unwrap();
    assert!(
        center(&pixels) > center(&original) + 10.0,
        "A new joint pose must move rendered pixels without a geometry upload"
    );
    // Smooth edges shift every frame a little; this check needs two
    // identical frames.
    renderer.environment.quality[1] = 0.0;
    renderer
        .render(&request, camera(&request).unwrap())
        .unwrap();
    let good = pixels.clone();
    // Influences that don't match the scene are refused (bad bones are not:
    // they fold to a point instead of losing the scene).
    assert!(renderer
        .set_skin(&influences[..influences.len() - 1], &[moved])
        .is_err());
    renderer
        .render(&request, camera(&request).unwrap())
        .unwrap();
    assert_eq!(
        pixels, good,
        "A rejected pose must preserve the last valid GPU palette"
    );
    renderer.environment = Environment {
        enabled: 1,
        sky_color: [0.02, 0.1, 0.8, 1.0],
        horizon_color: [0.2, 0.04, 0.1, 1.0],
        ..Environment::default()
    };
    renderer.set_skin(&influences, &[identity]).unwrap();
    renderer
        .render(&request, camera(&request).unwrap())
        .unwrap();
    assert!(
        pixels[2] > pixels[0] + 30,
        "The sky must paint outside geometry"
    );
    let middle = (48 * 96 + 48) * 4;
    assert!(
        pixels[middle] > 180 && pixels[middle + 1] < 30,
        "Sky must remain behind the avatar geometry"
    );
    renderer.environment.fog_color_density = [0.0, 0.8, 0.0, 8.0];
    renderer
        .render(&request, camera(&request).unwrap())
        .unwrap();
    assert!(
        pixels[middle + 1] > 180 && pixels[middle] < 30,
        "World fog must affect captured geometry"
    );

    let water: Vec<_> = [
        [-2.0, -2.0, 0.0],
        [2.0, -2.0, 0.0],
        [-2.0, 2.0, 0.0],
        [2.0, 2.0, 0.0],
    ]
    .map(|position| Vertex {
        position,
        normal: [0.0, 0.0, 1.0],
        color: [1.0; 4],
        uv: [0.0; 2],
    })
    .into();
    renderer
        .upload(
            &water,
            &[0, 1, 2, 1, 3, 2],
            &[],
            &[Draw {
                first_index: 0,
                index_count: 6,
                texture_index: NO_TEXTURE,
                flags: WATER | ALPHA_BLEND,
                ..Draw::BASE
            }],
        )
        .unwrap();
    renderer.environment = Environment {
        enabled: 1,
        ..Environment::default()
    };
    request.eye = [0.0, -3.0, 1.6];
    renderer
        .render(&request, camera(&request).unwrap())
        .unwrap();
    let still = pixels.clone();
    renderer.environment.parameters[0] = 2.0;
    renderer
        .render(&request, camera(&request).unwrap())
        .unwrap();
    let changed = still
        .as_chunks::<4>()
        .0
        .iter()
        .zip(pixels.as_chunks::<4>().0.iter())
        .filter(|(a, b)| a != b)
        .count();
    assert!(
        changed > 200,
        "Water normals and reflections must animate inside the captured scene"
    );
    println!("GPU skinning, rejected-pose recovery, sky depth, fog and animated water passed");
}
#[test]
fn rejects_bad_indices_and_incomplete_triangles() {
    let (vertices, indices) = triangle();
    assert!(validate_scene(&vertices, &indices).is_ok());
    assert!(validate_scene(&vertices, &[0, 1, 3]).is_err());
    assert!(validate_scene(&vertices, &[0, 1]).is_err());
    assert!(validate_scene(&[], &indices).is_err());
}
#[test]
fn rejects_nonfinite_and_extreme_vertices() {
    let (mut vertices, indices) = triangle();
    vertices[0].position[0] = f32::NAN;
    assert!(validate_scene(&vertices, &indices).is_err());
    vertices[0].position[0] = 1_000_001.0;
    assert!(validate_scene(&vertices, &indices).is_err());
    vertices[0].position[0] = 0.0;
    vertices[0].normal[2] = f32::INFINITY;
    assert!(validate_scene(&vertices, &indices).is_err());
}
#[test]
fn validates_camera_projection_and_output_capacity() {
    let mut pixels = vec![0; 64 * 64 * 4];
    let mut request = frame(&mut pixels, 64, 64);
    assert!(camera(&request).is_ok());
    request.rgba_capacity -= 1;
    assert!(camera(&request).is_err());
    request.rgba_capacity += 1;
    request.up = [0.0, 1.0, 0.0];
    assert!(camera(&request).is_err());
    request.up = [0.0, 0.0, 1.0];
    request.eye = request.target;
    assert!(camera(&request).is_err());
    request.eye = [0.0, -3.0, 0.0];
    request.flags = BOTTOM_FIRST;
    assert!(camera(&request).is_ok());
    request.flags = 8;
    assert!(camera(&request).is_err());
    // A shared frame needs no memory for the picture.
    request.flags = TO_SHARE;
    request.rgba = std::ptr::null_mut();
    request.rgba_capacity = 0;
    assert!(camera(&request).is_ok());
    request.flags = 0;
    request.reserved = 1;
    assert!(camera(&request).is_err());
}
#[test]
fn refuses_abi_mismatch_and_null_input_without_gpu_work() {
    let mut error = [0_u8; 128];
    unsafe {
        assert_eq!(
            aelo_renderer_upload(0, ptr::null(), error.as_mut_ptr(), error.len()),
            1
        );
        let scene = Scene {
            struct_size: size_of::<Scene>() as u32,
            abi_version: ABI + 1,
            vertices: ptr::null(),
            vertex_count: 0,
            indices: ptr::null(),
            index_count: 0,
            textures: ptr::null(),
            texture_count: 0,
            draws: ptr::null(),
            draw_count: 0,
        };
        assert_eq!(
            aelo_renderer_upload(0, &scene, error.as_mut_ptr(), error.len()),
            1
        );
        assert!(input_slice::<u32>(ptr::null(), MAX_INDICES + 1, MAX_INDICES).is_err());
        assert!(reference::<Scene>(ptr::without_provenance(1)).is_err());
    }
}
#[test]
fn error_strings_remain_terminated_utf8() {
    let mut bytes = [0xff; 4];
    unsafe {
        message(bytes.as_mut_ptr(), bytes.len(), "éé");
    }
    assert_eq!(&bytes[..3], &[0xc3, 0xa9, 0]);
}
#[test]
fn panics_do_not_cross_the_c_boundary() {
    let mut error = [0_u8; 96];
    let result = boundary(error.as_mut_ptr(), error.len(), || panic!("fixture"));
    assert_eq!(result, 255);
    assert!(error.contains(&0));
}
#[test]
fn invalid_handles_are_errors_not_pointers() {
    assert_eq!(aelo_renderer_destroy(u64::MAX), 3);
    assert_eq!(with_renderer(u64::MAX, |_| Ok(())).unwrap_err().0, 3);
}
#[test]
fn failed_initialization_releases_its_context_reservation() {
    for _ in 0..4 {
        let mut handle = 42;
        assert_eq!(
            unsafe { aelo_renderer_create(u32::MAX, &mut handle, ptr::null_mut(), 0) },
            1
        );
        assert_eq!(handle, 0);
    }
    assert_eq!(registry().lock().unwrap().pending, 0);
}
#[test]
#[ignore = "Explicit standalone GPU resource check; never launches the viewer"]
fn gpu_pixels() {
    let mut error = [0_u8; 2048];
    let mut handle = 0;
    let status = unsafe { aelo_renderer_create(0, &mut handle, error.as_mut_ptr(), error.len()) };
    assert_eq!(status, 0, "{}", String::from_utf8_lossy(&error));
    struct Cleanup(u64);
    impl Drop for Cleanup {
        fn drop(&mut self) {
            aelo_renderer_destroy(self.0);
        }
    }
    let cleanup = Cleanup(handle);
    let mut adapter = [0_u8; 256];
    assert_eq!(
        unsafe { aelo_renderer_adapter(handle, adapter.as_mut_ptr(), adapter.len()) },
        0
    );
    println!(
        "Adapter: {}",
        String::from_utf8_lossy(&adapter).trim_end_matches('\0')
    );
    let (mut vertices, mut indices) = triangle();
    let back: Vec<Vertex> = vertices
        .iter()
        .map(|v| Vertex {
            position: [v.position[0] * 1.5, 0.5, v.position[2] * 1.5],
            color: [0.0, 1.0, 0.0, 1.0],
            ..*v
        })
        .collect();
    vertices.extend(back);
    indices.extend([3, 4, 5]);
    let mut scene = Scene {
        struct_size: size_of::<Scene>() as u32,
        abi_version: ABI,
        vertices: vertices.as_ptr(),
        vertex_count: vertices.len(),
        indices: indices.as_ptr(),
        index_count: indices.len(),
        textures: ptr::null(),
        texture_count: 0,
        draws: ptr::null(),
        draw_count: 0,
    };
    assert_eq!(
        unsafe { aelo_renderer_upload(handle, &scene, error.as_mut_ptr(), error.len()) },
        0
    );
    let width = 257;
    let height = 193;
    let length = width as usize * height as usize * 4;
    let mut pixels = vec![0xcd; length + 16];
    let request = frame(&mut pixels[..length], width, height);
    assert_eq!(
        unsafe { aelo_renderer_render(handle, &request, error.as_mut_ptr(), error.len()) },
        0,
        "{}",
        String::from_utf8_lossy(&error)
    );
    let center = ((height as usize / 2) * width as usize + width as usize / 2) * 4;
    assert!(
        pixels[center] > 100 && pixels[center + 1] < 25,
        "Depth/color check failed"
    );
    assert_eq!(&pixels[..4], &[0, 0, 0, 255]);
    assert!(
        pixels[length..].iter().all(|&byte| byte == 0xcd),
        "Readback overwrote its output buffer"
    );
    if let Ok(path) = std::env::var("AELO_RENDERER_TEST_OUTPUT") {
        use std::io::Write;
        let mut file = std::fs::File::create(path).unwrap();
        write!(file, "P6\n{width} {height}\n255\n").unwrap();
        for pixel in pixels[..length].as_chunks::<4>().0 {
            file.write_all(&pixel[..3]).unwrap();
        }
    }
    // A staged scene waits: frames keep the scene on show until the swap.
    let back_only = [3_u32, 4, 5];
    scene.indices = back_only.as_ptr();
    scene.index_count = back_only.len();
    assert_eq!(
        unsafe { aelo_renderer_stage(handle, &scene, error.as_mut_ptr(), error.len()) },
        0,
        "{}",
        String::from_utf8_lossy(&error)
    );
    let request = frame(&mut pixels[..length], width, height);
    assert_eq!(
        unsafe { aelo_renderer_render(handle, &request, error.as_mut_ptr(), error.len()) },
        0
    );
    assert!(
        pixels[center] > 100,
        "The staged scene showed before its swap"
    );
    assert_eq!(
        unsafe { aelo_renderer_swap(handle, error.as_mut_ptr(), error.len()) },
        0
    );
    // The picture blends with earlier frames, so let it settle.
    for _ in 0..12 {
        let request = frame(&mut pixels[..length], width, height);
        assert_eq!(
            unsafe { aelo_renderer_render(handle, &request, error.as_mut_ptr(), error.len()) },
            0
        );
    }
    assert!(
        pixels[center] < 25 && pixels[center + 1] > 100,
        "The swapped scene did not show"
    );
    // Frame timing comes back after a few frames on cards that can time
    // them; the stages add up to the whole frame.
    let mut times = [0.0_f32; 7];
    match unsafe { aelo_renderer_gpu_times(handle, times.as_mut_ptr(), times.len()) } {
        0 => {
            let stages: f32 = times[1..].iter().sum();
            assert!(times[0] > 0.0 && (stages - times[0]).abs() <= times[0] * 0.05 + 0.05);
        }
        status => assert_eq!(status, 1),
    }
    // Nowhere to write is refused, never written through.
    assert_ne!(
        unsafe { aelo_renderer_gpu_times(handle, std::ptr::null_mut(), 1) },
        0
    );
    assert_eq!(
        unsafe { aelo_renderer_swap(handle, error.as_mut_ptr(), error.len()) },
        1,
        "A second swap had nothing to show"
    );
    let invalid_indices = [0, 1, u32::MAX];
    scene.indices = invalid_indices.as_ptr();
    scene.index_count = 3;
    assert_eq!(
        unsafe { aelo_renderer_upload(handle, &scene, error.as_mut_ptr(), error.len()) },
        1
    );
    // A rejected replacement must leave the previous GPU scene usable. Also
    // exercise a resized target and another 256-byte row-padding case.
    let resized = frame(&mut pixels[..length], height, width);
    assert_eq!(
        unsafe { aelo_renderer_render(handle, &resized, error.as_mut_ptr(), error.len()) },
        0
    );
    drop(cleanup);
    assert_eq!(aelo_renderer_destroy(handle), 3);
}

#[test]
fn rejects_invalid_texture_sizes_and_draw_budgets() {
    let pixels = [255_u8; 4];
    let invalid_size = Texture {
        width: MAX_TEXTURE_EXTENT + 1,
        height: 1,
        rgba: pixels.as_ptr(),
        rgba_size: 4,
    };
    assert!(unsafe { texture_pixels(&[invalid_size]) }.is_err());
    let truncated = Texture {
        width: 2,
        height: 1,
        rgba: pixels.as_ptr(),
        rgba_size: 4,
    };
    assert!(unsafe { texture_pixels(&[truncated]) }.is_err());
    let draw = Draw {
        first_index: 0,
        index_count: 3,
        texture_index: 1,
        flags: 0,
        ..Draw::BASE
    };
    assert!(validate_draws(&[draw], 3, 1).is_err());
    let draw = Draw {
        texture_index: NO_TEXTURE,
        flags: ALPHA_BLEND | ALPHA_MASK,
        ..draw
    };
    assert!(validate_draws(&[draw], 3, 0).is_err());
    let oversized = Draw {
        first_index: 0,
        index_count: MAX_INDICES as u32,
        texture_index: NO_TEXTURE,
        flags: 0,
        ..Draw::BASE
    };
    assert!(validate_draws(&[oversized, oversized], MAX_INDICES, 0).is_err());
}

#[test]
#[ignore = "Explicit standalone textured GPU resource check"]
fn textured_gpu_pixels() {
    let mut error = [0_u8; 2048];
    let mut handle = 0;
    assert_eq!(
        unsafe { aelo_renderer_create(0, &mut handle, error.as_mut_ptr(), error.len()) },
        0,
        "{}",
        String::from_utf8_lossy(&error)
    );
    struct Cleanup(u64);
    impl Drop for Cleanup {
        fn drop(&mut self) {
            aelo_renderer_destroy(self.0);
        }
    }
    let _cleanup = Cleanup(handle);
    let (mut vertices, indices) = triangle();
    for vertex in &mut vertices {
        vertex.color = [1.0; 4];
        vertex.uv = [0.25, 0.25];
    }
    let colors = [
        255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 255, 255, 255, 255,
    ];
    let mut texture = Texture {
        width: 2,
        height: 2,
        rgba: colors.as_ptr(),
        rgba_size: colors.len(),
    };
    let mut draw = Draw {
        first_index: 0,
        index_count: 3,
        texture_index: 0,
        flags: FULLBRIGHT,
        ..Draw::BASE
    };
    let mut scene = Scene {
        struct_size: size_of::<Scene>() as u32,
        abi_version: ABI,
        vertices: vertices.as_ptr(),
        vertex_count: vertices.len(),
        indices: indices.as_ptr(),
        index_count: indices.len(),
        textures: &texture,
        texture_count: 1,
        draws: &draw,
        draw_count: 1,
    };
    let mut pixels = vec![0; 129 * 97 * 4];
    let request = frame(&mut pixels, 129, 97);
    let center = (48 * 129 + 64) * 4;
    assert_eq!(
        unsafe { aelo_renderer_upload(handle, &scene, error.as_mut_ptr(), error.len()) },
        0,
        "{}",
        String::from_utf8_lossy(&error)
    );
    assert_eq!(
        unsafe { aelo_renderer_render(handle, &request, error.as_mut_ptr(), error.len()) },
        0
    );
    assert!(
        pixels[center] > 245 && pixels[center + 2] < 5,
        "V=0 row was not sampled correctly"
    );
    for vertex in &mut vertices {
        vertex.uv = [0.25, 0.75];
    }
    scene.vertices = vertices.as_ptr();
    assert_eq!(
        unsafe { aelo_renderer_upload(handle, &scene, error.as_mut_ptr(), error.len()) },
        0
    );
    assert_eq!(
        unsafe { aelo_renderer_render(handle, &request, error.as_mut_ptr(), error.len()) },
        0
    );
    assert!(
        pixels[center + 2] > 245 && pixels[center] < 5,
        "UV orientation or texture update failed"
    );

    // Alpha masking must expose the clear color instead of writing an opaque surface.
    let invisible = [255, 0, 0, 0];
    texture = Texture {
        width: 1,
        height: 1,
        rgba: invisible.as_ptr(),
        rgba_size: 4,
    };
    draw.flags = FULLBRIGHT | ALPHA_MASK;
    scene.textures = &texture;
    scene.draws = &draw;
    assert_eq!(
        unsafe { aelo_renderer_upload(handle, &scene, error.as_mut_ptr(), error.len()) },
        0
    );
    assert_eq!(
        unsafe { aelo_renderer_render(handle, &request, error.as_mut_ptr(), error.len()) },
        0
    );
    assert_eq!(&pixels[center..center + 4], &[0, 0, 0, 255]);

    // Submit the near translucent face first. Correct back-to-front sorting
    // must still leave its red channel stronger than the farther green face.
    let back: Vec<Vertex> = vertices
        .iter()
        .map(|vertex| Vertex {
            position: [vertex.position[0], 0.5, vertex.position[2]],
            color: [0.0, 1.0, 0.0, 0.5],
            ..*vertex
        })
        .collect();
    for vertex in &mut vertices {
        vertex.color = [1.0, 0.0, 0.0, 0.5];
    }
    vertices.extend(back);
    let indices = [0, 1, 2, 3, 4, 5];
    let draws = [
        Draw {
            first_index: 0,
            index_count: 3,
            texture_index: NO_TEXTURE,
            flags: FULLBRIGHT | ALPHA_BLEND,
            ..Draw::BASE
        },
        Draw {
            first_index: 3,
            index_count: 3,
            texture_index: NO_TEXTURE,
            flags: FULLBRIGHT | ALPHA_BLEND,
            ..Draw::BASE
        },
    ];
    scene.vertices = vertices.as_ptr();
    scene.vertex_count = vertices.len();
    scene.indices = indices.as_ptr();
    scene.index_count = indices.len();
    scene.textures = ptr::null();
    scene.texture_count = 0;
    scene.draws = draws.as_ptr();
    scene.draw_count = draws.len();
    assert_eq!(
        unsafe { aelo_renderer_upload(handle, &scene, error.as_mut_ptr(), error.len()) },
        0
    );
    assert_eq!(
        unsafe { aelo_renderer_render(handle, &request, error.as_mut_ptr(), error.len()) },
        0
    );
    assert!(
        pixels[center] > pixels[center + 1] && pixels[center + 1] > 80,
        "Transparent material ordering failed"
    );
}

#[test]
fn validates_material_maps_and_values() {
    let draw = Draw {
        index_count: 3,
        texture_index: 0,
        normal_texture: 1,
        specular_texture: 1,
        flags: PBR | OPAQUE,
        surface: [0.5, 0.4, 0.2, 0.0],
        emissive: [2.0, 1.0, 0.0, 0.0],
        ..Draw::BASE
    };
    assert!(validate_draws(&[draw], 3, 2).is_ok());
    assert!(validate_draws(
        &[Draw {
            emissive_texture: 2,
            ..draw
        }],
        3,
        2
    )
    .is_err());
    assert!(validate_draws(
        &[Draw {
            specular: [1.5, 0.0, 0.0, 0.0],
            ..draw
        }],
        3,
        2
    )
    .is_err());
    assert!(validate_draws(
        &[Draw {
            surface: [f32::NAN, 0.0, 0.0, 0.0],
            ..draw
        }],
        3,
        2
    )
    .is_err());
    assert!(validate_draws(
        &[Draw {
            emissive: [0.0, 0.0, 0.0, 1.5],
            ..draw
        }],
        3,
        2
    )
    .is_err());
    assert!(validate_draws(
        &[Draw {
            reserved: 1,
            ..draw
        }],
        3,
        2
    )
    .is_err());
    assert!(validate_draws(&[Draw { flags: 512, ..draw }], 3, 2).is_err());
    assert!(validate_draws(&[Draw { flags: BAKE_PENDING | PBR, ..draw }], 3, 2).is_ok());
    for flags in [BAKE_PENDING | TERRAIN, BAKE_PENDING | WATER] {
        assert!(validate_draws(&[Draw { flags, ..draw }], 3, 2).is_err());
    }
    let absent = Draw { flags: BAKE_PENDING, texture_index: NO_TEXTURE, ..draw };
    assert!(validate_draws(&[absent], 3, 2).is_err());
    assert!(validate_draws(
        &[Draw {
            flags: TERRAIN | OPAQUE,
            ..draw
        }],
        3,
        2
    )
    .is_ok());
    assert!(validate_draws(
        &[Draw {
            flags: TERRAIN | ALPHA_BLEND,
            ..draw
        }],
        3,
        2
    )
    .is_err());
    assert!(validate_draws(
        &[Draw {
            flags: OPAQUE | EMISSIVE_MASK,
            ..draw
        }],
        3,
        2
    )
    .is_ok());
    let mut placed = draw.detail_uv;
    placed[0] = 4.0;
    assert!(validate_draws(
        &[Draw {
            detail_uv: placed,
            ..draw
        }],
        3,
        2
    )
    .is_ok());
    placed[4] = f32::INFINITY;
    assert!(validate_draws(
        &[Draw {
            detail_uv: placed,
            ..draw
        }],
        3,
        2
    )
    .is_err());
}

#[test]
#[ignore = "Explicit lit-material GPU pixel check; never launches a viewer"]
fn lit_material_gpu_pixels() {
    let mut renderer = gpu::Renderer::new(0).unwrap();
    let (mut vertices, indices) = triangle();
    for (vertex, uv) in vertices
        .iter_mut()
        .zip([[0.0, 0.0], [1.0, 0.0], [0.5, 1.0]])
    {
        vertex.uv = uv;
    }
    let tilted = [230_u8, 128, 180, 255];
    let orm = [255_u8, 80, 255, 255];
    // Left half tilted, right half flat: shows which part a placement reads.
    let halves: Vec<u8> = [tilted, tilted, [128, 128, 255, 255], [128, 128, 255, 255]].concat();
    let maps = [
        TexturePixels {
            width: 1,
            height: 1,
            rgba: &tilted,
        },
        TexturePixels {
            width: 1,
            height: 1,
            rgba: &orm,
        },
        TexturePixels {
            width: 4,
            height: 1,
            rgba: &halves,
        },
    ];
    let mut pixels = vec![0_u8; 96 * 96 * 4];
    let request = frame(&mut pixels, 96, 96);
    let middle = (48 * 96 + 48) * 4;
    let plain = Draw {
        index_count: 3,
        ..Draw::BASE
    };
    let mut shade = |draw: Draw| {
        renderer
            .upload(&vertices, &indices, &maps, &[draw])
            .unwrap();
        renderer
            .render(&request, camera(&request).unwrap())
            .unwrap();
        // SAFETY: the frame writes into `pixels`, which outlives this closure.
        let image = unsafe { std::slice::from_raw_parts(request.rgba, 96 * 96 * 4) };
        [image[middle], image[middle + 1], image[middle + 2]]
    };
    let lit = shade(plain);
    assert!(
        lit[0] > 40 && lit[1] < lit[0],
        "Lit surface was not shaded: {lit:?}"
    );
    let bumped = shade(Draw {
        normal_texture: 0,
        ..plain
    });
    assert!(
        (bumped[0] as i32 - lit[0] as i32).abs() > 3,
        "Normal map did not change the lighting: {lit:?} {bumped:?}"
    );
    // The normal map's own placement: half size reads its tilted left half,
    // half size moved over by a half reads its flat right half.
    let mut placed = Draw::BASE.detail_uv;
    placed[0] = 0.5;
    let left = shade(Draw {
        normal_texture: 2,
        detail_uv: placed,
        ..plain
    });
    placed[4] = 0.5;
    let right = shade(Draw {
        normal_texture: 2,
        detail_uv: placed,
        ..plain
    });
    assert!(
        (left[0] as i32 - bumped[0] as i32).abs() <= 3 && (right[0] as i32 - lit[0] as i32).abs() <= 3,
        "Normal map placement was not followed: lit {lit:?} bumped {bumped:?} left {left:?} right {right:?}"
    );
    // Emissive mask: an opaque texture alpha shows the colour at full
    // brightness, with no sun shading.
    let masked = shade(Draw {
        flags: OPAQUE | EMISSIVE_MASK,
        ..plain
    });
    assert!(
        masked[1] + 20 < lit[1] && masked[0] >= lit[0],
        "Emissive mask did not show full-bright colour: {lit:?} {masked:?}"
    );
    let metal = shade(Draw {
        flags: PBR,
        specular_texture: 1,
        surface: [1.0, 0.3, 0.0, 0.0],
        emissive: [0.0, 0.0, 2.0, 0.0],
        ..plain
    });
    assert!(
        metal[2] > lit[2] + 20,
        "PBR emissive was not drawn: {lit:?} {metal:?}"
    );
    // Terrain: all weight on the second slot shows that texture's colour,
    // untouched by the vertex colour or the normal-map path.
    let mut ground = vertices.clone();
    for vertex in &mut ground {
        vertex.color = [0.0, 1.0, 0.0, 0.0];
    }
    renderer
        .upload(
            &ground,
            &indices,
            &maps,
            &[Draw {
                flags: TERRAIN | OPAQUE,
                texture_index: 1,
                normal_texture: 0,
                ..plain
            }],
        )
        .unwrap();
    renderer
        .render(&request, camera(&request).unwrap())
        .unwrap();
    // SAFETY: the frame writes into `pixels`, which outlives this block.
    let image = unsafe { std::slice::from_raw_parts(request.rgba, 96 * 96 * 4) };
    let blended = [image[middle], image[middle + 1], image[middle + 2]];
    assert!(
        blended[2] > blended[1] && blended[0] > blended[1],
        "Terrain did not show its weighted layer (purple-ish expected): {blended:?}"
    );
}

#[test]
fn validates_local_lights() {
    let mut env = Environment {
        enabled: 1,
        light_count: 1,
        ..Environment::default()
    };
    env.lights[0] = [0.0, -1.0, 0.0, 2.0, 1.0, 0.8, 0.6, 1.0];
    assert!(world::validate_environment(&env).is_ok());
    env.light_count = MAX_LIGHTS as u32 + 1;
    assert!(world::validate_environment(&env).is_err());
    env.light_count = 1;
    env.lights[0][3] = 0.0;
    assert!(world::validate_environment(&env).is_err());
    env.lights[0][3] = 2.0;
    env.lights[0][4] = f32::NAN;
    assert!(world::validate_environment(&env).is_err());
    env.lights[0][4] = 1.0;
    // A projector needs a real direction and a cone in (0, 1].
    env.spots[0] = [0.0, 1.0, 0.0, 0.9];
    assert!(world::validate_environment(&env).is_ok());
    env.spots[0] = [0.0, 3.0, 0.0, 0.9];
    assert!(world::validate_environment(&env).is_err());
    env.spots[0] = [0.0, 1.0, 0.0, 1.5];
    assert!(world::validate_environment(&env).is_err());
    env.spots[0] = [0.0; 4];
    env.light_reserved[1] = 1;
    assert!(world::validate_environment(&env).is_err());
}

#[test]
fn validates_projectors_water_and_particles() {
    let mut env = Environment {
        enabled: 1,
        light_count: 1,
        ..Environment::default()
    };
    env.lights[0] = [0.0, -1.0, 0.0, 2.0, 1.0, 0.8, 0.6, 1.0];
    env.spots[0] = [0.0, 1.0, 0.0, 0.9];
    env.projectors[0] = [0.0, 0.0, 1.0, 0.5];
    env.projector_textures[0] = 0;
    assert!(world::validate_environment(&env).is_ok());
    // A picture needs a real up direction; ambiance stays in 0..1.
    env.projectors[0] = [0.0, 0.0, 3.0, 0.5];
    assert!(world::validate_environment(&env).is_err());
    env.projectors[0] = [0.0, 0.0, 1.0, 1.5];
    assert!(world::validate_environment(&env).is_err());
    env.projectors[0] = [0.0, 0.0, 1.0, 0.5];
    env.waves = [1.0, 0.5, -0.2, f32::NAN];
    assert!(world::validate_environment(&env).is_err());
    env.waves = [1.0, 0.5, -0.2, 0.3];
    env.ripples = [5.0, 0.0, 0.0, 0.0];
    assert!(world::validate_environment(&env).is_err());
    env.ripples = [1.0, 0.0, 0.0, 0.0];
    assert!(world::validate_environment(&env).is_ok());
    let good = Particle {
        position: [0.0; 3],
        glow: 0.5,
        size: [0.1, 0.1],
        texture: NO_TEXTURE,
        flags: PARTICLE_ADDITIVE | PARTICLE_EMISSIVE,
        color: [1.0; 4],
        direction: [0.0; 3],
        reserved: 0,
    };
    assert!(world::validate_particles(&[good]).is_ok());
    let broken: [fn(&mut Particle); 5] = [
        |p| p.position[1] = f32::INFINITY,
        |p| p.size[0] = -1.0,
        |p| p.color[3] = 2.0,
        |p| p.flags = 8,
        |p| p.reserved = 1,
    ];
    for spoil in broken {
        let mut p = good;
        spoil(&mut p);
        assert!(world::validate_particles(&[p]).is_err());
    }
    let strip = Ribbon {
        ends: [[0.5, 0.0, 0.0], [-0.5, 0.0, 0.0]],
        across: [[0.0, 0.0, 0.1]; 2],
        colors: [[1.0; 4]; 2],
        glows: [0.0, 0.2],
        texture: NO_TEXTURE,
        flags: PARTICLE_ADDITIVE,
    };
    assert!(world::validate_ribbons(&[strip]).is_ok());
    let broken: [fn(&mut Ribbon); 4] = [
        |r| r.ends[1][2] = f32::NAN,
        |r| r.across[0][0] = 5_000.0,
        |r| r.glows[1] = -0.1,
        |r| r.flags = 4,
    ];
    for spoil in broken {
        let mut r = strip;
        spoil(&mut r);
        assert!(world::validate_ribbons(&[r]).is_err());
    }
}

/// A wall facing the camera (at y = 0.5), lit only by what the test adds.
fn dark_wall(renderer: &mut gpu::Renderer, textures: &[TexturePixels<'_>]) -> Environment {
    let mut vertices = Vec::new();
    let mut indices = Vec::new();
    panel(
        [[-2.0, 0.5, -2.0], [2.0, 0.5, -2.0], [2.0, 0.5, 2.0], [-2.0, 0.5, 2.0]],
        [0.0, -1.0, 0.0],
        [1.0; 4],
        &mut vertices,
        &mut indices,
    );
    renderer
        .upload(
            &vertices,
            &indices,
            textures,
            &[Draw {
                index_count: 6,
                ..Draw::BASE
            }],
        )
        .unwrap();
    Environment {
        enabled: 1,
        sun_direction: [0.0, 0.0, 1.0, 0.0],
        sun_color: [0.0, 0.0, 0.0, 1.0],
        ambient: [0.02, 0.02, 0.02, 1.0],
        fog_color_density: [0.0; 4],
        ..Environment::default()
    }
}

#[test]
#[ignore = "Explicit projector-picture GPU pixel check; never launches a viewer"]
fn projector_picture_gpu_pixels() {
    let mut renderer = gpu::Renderer::new(0).unwrap();
    // Top half green, bottom half red (rows bottom first, as Second Life keeps them).
    let mut rgba = Vec::new();
    for y in 0..8 {
        for _ in 0..8 {
            rgba.extend_from_slice(if y < 4 { &[255, 0, 0, 255] } else { &[0, 255, 0, 255] });
        }
    }
    let picture = TexturePixels {
        width: 8,
        height: 8,
        rgba: &rgba,
    };
    let mut env = dark_wall(&mut renderer, &[picture]);
    env.light_count = 1;
    env.lights[0] = [0.0, -1.5, 0.0, 4.0, 3.0, 3.0, 3.0, 0.0];
    env.spots[0] = [0.0, 1.0, 0.0, 0.7];
    env.projectors[0] = [0.0, 0.0, 1.0, 0.0];
    env.projector_textures[0] = 0;
    renderer.environment = env;
    let size = 96;
    let mut pixels = vec![0_u8; (size * size * 4) as usize];
    let request = frame(&mut pixels, size, size);
    let matrix = camera(&request).unwrap();
    renderer.render(&request, matrix).unwrap();
    // SAFETY: the frame writes into `pixels`, which outlives this read.
    let image = unsafe { std::slice::from_raw_parts(request.rgba, (size * size * 4) as usize) };
    let high = color_at(image, matrix, size, [0.0, 0.5, 0.5]);
    let low = color_at(image, matrix, size, [0.0, 0.5, -0.5]);
    assert!(
        high[1] > high[0] + 30 && low[0] > low[1] + 30,
        "The projector did not throw its picture the right way up: top {high:?}, bottom {low:?}"
    );
}

#[test]
#[ignore = "Explicit particle GPU pixel check; never launches a viewer"]
fn particles_gpu_pixels() {
    let mut renderer = gpu::Renderer::new(0).unwrap();
    let env = dark_wall(&mut renderer, &[]);
    renderer.environment = env;
    let size = 96;
    let mut pixels = vec![0_u8; (size * size * 4) as usize];
    let request = frame(&mut pixels, size, size);
    let before = render_scene(&mut renderer, &request, size, [0.0, 0.0, 0.0]);
    let spark = Particle {
        position: [0.0, 0.0, 0.0],
        glow: 0.0,
        size: [0.6, 0.6],
        texture: NO_TEXTURE,
        flags: PARTICLE_ADDITIVE | PARTICLE_EMISSIVE,
        color: [1.0, 0.9, 0.5, 1.0],
        direction: [0.0; 3],
        reserved: 0,
    };
    renderer.set_particles(&[spark]);
    let lit = render_scene(&mut renderer, &request, size, [0.0, 0.0, 0.0]);
    let beside = render_scene(&mut renderer, &request, size, [0.9, 0.0, 0.0]);
    assert!(
        lit > before + 80 && beside < before + 10,
        "The particle did not show where it is: before {before}, on it {lit}, beside it {beside}"
    );
    // Gone the frame after it is cleared, with no trail.
    renderer.set_particles(&[]);
    let after = render_scene(&mut renderer, &request, size, [0.0, 0.0, 0.0]);
    assert!(after < before + 10, "The particle left a trail: before {before}, after {after}");
}

#[test]
#[ignore = "Explicit particle-ribbon GPU pixel check; never launches a viewer"]
fn particle_ribbons_gpu_pixels() {
    let mut renderer = gpu::Renderer::new(0).unwrap();
    let white = vec![255_u8; 4 * 4 * 4];
    let picture = TexturePixels {
        width: 4,
        height: 4,
        rgba: &white,
    };
    let env = dark_wall(&mut renderer, &[picture]);
    renderer.environment = env;
    let size = 96;
    let mut pixels = vec![0_u8; (size * size * 4) as usize];
    let request = frame(&mut pixels, size, size);
    let matrix = camera(&request).unwrap();
    renderer.render(&request, matrix).unwrap();
    // SAFETY: the frame writes into `pixels`, which outlives these reads.
    let empty = |point| {
        let image = unsafe { std::slice::from_raw_parts(request.rgba, (size * size * 4) as usize) };
        color_at(image, matrix, size, point)
    };
    let bare = [empty([-0.7, 0.0, 0.0]), empty([0.0, 0.0, 0.6])];
    let close = |a: [i32; 3], b: [i32; 3]| a.iter().zip(&b).all(|(x, y)| (x - y).abs() < 12);
    // A flat strip from a red earlier end on the left to a green newer end
    // on the right, its colour blending along the way.
    renderer.set_ribbons(&[Ribbon {
        ends: [[0.9, 0.0, 0.0], [-0.9, 0.0, 0.0]],
        across: [[0.0, 0.0, 0.15]; 2],
        colors: [[0.0, 1.0, 0.0, 1.0], [1.0, 0.0, 0.0, 1.0]],
        glows: [0.0; 2],
        texture: 0,
        flags: PARTICLE_ADDITIVE | PARTICLE_EMISSIVE,
    }]);
    renderer.render(&request, matrix).unwrap();
    // SAFETY: the frame writes into `pixels`, which outlives this read.
    let image = unsafe { std::slice::from_raw_parts(request.rgba, (size * size * 4) as usize) };
    let left = color_at(image, matrix, size, [-0.7, 0.0, 0.0]);
    let right = color_at(image, matrix, size, [0.7, 0.0, 0.0]);
    let off = color_at(image, matrix, size, [0.0, 0.0, 0.6]);
    assert!(
        left[0] > left[1] + 60 && right[1] > right[0] + 60 && close(off, bare[1]),
        "The ribbon did not run from end to end: left {left:?}, right {right:?}, off it {off:?}"
    );
    renderer.set_ribbons(&[]);
    renderer.render(&request, matrix).unwrap();
    let image = unsafe { std::slice::from_raw_parts(request.rgba, (size * size * 4) as usize) };
    let gone = color_at(image, matrix, size, [-0.7, 0.0, 0.0]);
    assert!(close(gone, bare[0]), "The ribbon stayed after it was cleared: {gone:?}, empty {:?}", bare[0]);
}

#[test]
#[ignore = "Explicit moving-water GPU pixel check; never launches a viewer"]
fn moving_water_gpu_pixels() {
    let mut renderer = gpu::Renderer::new(0).unwrap();
    // Water seen from above at a slant, in metres for its ripples.
    let mut vertices = Vec::new();
    let mut indices = Vec::new();
    panel(
        [[-3.0, -2.0, -0.5], [3.0, -2.0, -0.5], [3.0, 4.0, -0.5], [-3.0, 4.0, -0.5]],
        [0.0, 0.0, 1.0],
        [1.0; 4],
        &mut vertices,
        &mut indices,
    );
    for vertex in &mut vertices {
        vertex.uv = [vertex.position[0] * 32.0, vertex.position[1] * 32.0];
    }
    renderer
        .upload(
            &vertices,
            &indices,
            &[],
            &[Draw {
                index_count: 6,
                flags: WATER,
                ..Draw::BASE
            }],
        )
        .unwrap();
    let mut env = Environment {
        enabled: 1,
        sun_direction: [0.3, 0.6, 0.5, 0.0],
        ..Environment::default()
    };
    env.waves = [1.0, 0.4, -0.3, 1.0];
    renderer.environment = env;
    let size = 96;
    let mut pixels = vec![0_u8; (size * size * 4) as usize];
    let mut request = frame(&mut pixels, size, size);
    request.eye = [0.0, -2.5, 1.0];
    request.target = [0.0, 1.0, -0.5];
    let matrix = camera(&request).unwrap();
    let shot = |renderer: &mut gpu::Renderer| {
        renderer.render(&request, matrix).unwrap();
        // SAFETY: the frame writes into `pixels`, which outlives this read.
        unsafe { std::slice::from_raw_parts(request.rgba, (size * size * 4) as usize) }.to_vec()
    };
    let moved = |renderer: &mut gpu::Renderer| {
        let first = shot(renderer);
        std::thread::sleep(std::time::Duration::from_millis(400));
        let later = shot(renderer);
        first
            .chunks(4)
            .zip(later.chunks(4))
            .filter(|(a, b)| a.iter().zip(b.iter()).take(3).any(|(x, y)| x.abs_diff(*y) > 3))
            .count()
    };
    let changed = moved(&mut renderer);
    assert!(changed > (size * size / 20) as usize, "The water stood still: {changed} pixels changed");
    // Calm water (no ripples) holds still once its earlier frames settle;
    // only the sub-pixel shifts of smoothing still stir its edges.
    env.ripples = [0.0; 4];
    renderer.environment = env;
    for _ in 0..12 {
        shot(&mut renderer);
    }
    let calm = moved(&mut renderer);
    assert!(calm * 3 < changed, "Calm water kept moving: {calm} pixels changed, {changed} with ripples");
}

#[test]
fn validates_the_viewer_look() {
    // The look is checked in every mode, even with the world lighting off.
    let good = Environment::default();
    assert!(world::validate_environment(&good).is_ok());
    let broken: [fn(&mut Environment); 12] = [
        |env| env.quality[0] = 3.0,
        |env| env.quality[1] = 0.5,
        |env| env.lighting[1] = 2.0,
        |env| env.lighting[3] = 2.0,
        |env| env.finish[2] = 1.5,
        |env| env.tone[0] = 0.0,
        |env| env.tone[2] = env.tone[1] * 0.5,
        |env| env.tone[3] = f32::NAN,
        |env| env.curve[0] = 0.5,
        |env| env.curve[2] = 1.0,
        |env| env.grade[1] = 3.0,
        |env| env.levels[1] = 0.2,
    ];
    for spoil in broken {
        let mut env = good;
        spoil(&mut env);
        assert!(world::validate_environment(&env).is_err());
    }
}

#[test]
#[ignore = "Explicit local-light GPU pixel check; never launches a viewer"]
fn local_light_gpu_pixels() {
    let mut renderer = gpu::Renderer::new(0).unwrap();
    let (vertices, indices) = triangle();
    renderer
        .upload(
            &vertices,
            &indices,
            &[],
            &[Draw {
                index_count: 3,
                ..Draw::BASE
            }],
        )
        .unwrap();
    let mut pixels = vec![0_u8; 96 * 96 * 4];
    let request = frame(&mut pixels, 96, 96);
    let middle = (48 * 96 + 48) * 4;
    let mut dark = Environment {
        enabled: 1,
        sun_color: [0.0, 0.0, 0.0, 1.0],
        ambient: [0.02, 0.02, 0.02, 1.0],
        fog_color_density: [0.0; 4],
        ..Environment::default()
    };
    let mut shade = |env: Environment| {
        renderer.environment = env;
        renderer
            .render(&request, camera(&request).unwrap())
            .unwrap();
        // SAFETY: the frame writes into `pixels`, which outlives this closure.
        let image = unsafe { std::slice::from_raw_parts(request.rgba, 96 * 96 * 4) };
        image[middle]
    };
    let unlit = shade(dark);
    dark.light_count = 1;
    dark.lights[0] = [0.0, -1.0, 0.0, 3.0, 2.0, 2.0, 2.0, 0.5];
    let lamp = shade(dark);
    assert!(
        lamp > unlit + 40,
        "A local light did not light the surface: {unlit} {lamp}"
    );
    // A projector lights what it points at, and nothing behind it.
    dark.spots[0] = [0.0, 1.0, 0.0, 0.5];
    let facing = shade(dark);
    dark.spots[0] = [0.0, -1.0, 0.0, 0.5];
    let away = shade(dark);
    assert!(
        facing > away + 40 && away < unlit + 10,
        "A projector lit the wrong way: facing {facing}, away {away}, unlit {unlit}"
    );
}

/// Two triangles across four corners, all facing one way.
fn panel(
    corners: [[f32; 3]; 4],
    normal: [f32; 3],
    color: [f32; 4],
    vertices: &mut Vec<Vertex>,
    indices: &mut Vec<u32>,
) {
    let base = vertices.len() as u32;
    vertices.extend(corners.map(|position| Vertex {
        position,
        normal,
        color,
        uv: [0.0, 0.0],
    }));
    indices.extend([0, 1, 2, 0, 2, 3].map(|index| base + index));
}

/// Average brightness at the pixel where a scene point lands.
fn brightness_at(image: &[u8], matrix: Mat4, width: u32, height: u32, point: [f32; 3]) -> u32 {
    let clip = matrix * glam::Vec4::new(point[0], point[1], point[2], 1.0);
    let x = ((clip.x / clip.w * 0.5 + 0.5) * width as f32) as usize;
    let y = ((0.5 - clip.y / clip.w * 0.5) * height as f32) as usize;
    let at = (y.min(height as usize - 1) * width as usize + x.min(width as usize - 1)) * 4;
    image[at..at + 3].iter().map(|&v| u32::from(v)).sum::<u32>() / 3
}

fn render_scene(renderer: &mut gpu::Renderer, request: &Frame, size: u32, point: [f32; 3]) -> u32 {
    let matrix = camera(request).unwrap();
    renderer.render(request, matrix).unwrap();
    // SAFETY: the frame writes into pixels owned by the caller for this call.
    let image = unsafe { std::slice::from_raw_parts(request.rgba, (size * size * 4) as usize) };
    brightness_at(image, matrix, size, size, point)
}

#[test]
#[ignore = "Explicit sun-shadow GPU pixel check; never launches a viewer"]
fn sun_shadow_gpu_pixels() {
    let mut renderer = gpu::Renderer::new(0).unwrap();
    let (mut vertices, mut indices) = (Vec::new(), Vec::new());
    let white = [1.0, 1.0, 1.0, 1.0];
    let up = [0.0, 0.0, 1.0];
    panel(
        [
            [-0.8, -0.8, 0.0],
            [0.8, -0.8, 0.0],
            [0.8, 0.8, 0.0],
            [-0.8, 0.8, 0.0],
        ],
        up,
        white,
        &mut vertices,
        &mut indices,
    );
    // A raised panel over the middle of the floor.
    panel(
        [
            [-0.25, -0.25, 0.3],
            [0.25, -0.25, 0.3],
            [0.25, 0.25, 0.3],
            [-0.25, 0.25, 0.3],
        ],
        up,
        white,
        &mut vertices,
        &mut indices,
    );
    renderer.upload(&vertices, &indices, &[], &[]).unwrap();
    let size = 128;
    let mut pixels = vec![0_u8; (size * size * 4) as usize];
    let mut request = frame(&mut pixels, size, size);
    request.eye = [0.0, -1.2, 1.0];
    request.far_clip = 6.0;
    renderer.environment = Environment {
        enabled: 1,
        sun_direction: [0.0995, 0.0995, 0.99, 0.0],
        sun_color: [2.0, 2.0, 2.0, 1.0],
        ambient: [0.05, 0.05, 0.05, 1.0],
        fog_color_density: [0.0; 4],
        ..Environment::default()
    };
    let shaded = render_scene(&mut renderer, &request, size, [0.02, 0.02, 0.0]);
    let open = render_scene(&mut renderer, &request, size, [0.6, 0.0, 0.0]);
    assert!(
        open > shaded + 40,
        "The floor under the panel was not shadowed: open {open}, shaded {shaded}"
    );
    // Shadows switched off in the viewer: the floor under the panel is lit.
    renderer.environment.options = ENVIRONMENT_NO_SHADOWS;
    let unshaded = render_scene(&mut renderer, &request, size, [0.02, 0.02, 0.0]);
    let open_off = render_scene(&mut renderer, &request, size, [0.6, 0.0, 0.0]);
    assert!(
        unshaded + 15 > open_off,
        "Shadows stayed with shadows off: open {open_off}, under the panel {unshaded}"
    );
    // Back on: drawn afresh.
    renderer.environment.options = 0;
    let again = render_scene(&mut renderer, &request, size, [0.02, 0.02, 0.0]);
    assert!(open > again + 40, "Shadows did not come back: open {open}, under the panel {again}");
    let mut broken = renderer.environment;
    broken.options = 2;
    assert!(world::validate_environment(&broken).is_err());

    // The far shadow layer: a panel about 80 metres away still casts.
    let (mut vertices, mut indices) = (Vec::new(), Vec::new());
    panel(
        [
            [-4.0, -4.0, 0.0],
            [4.0, -4.0, 0.0],
            [4.0, 4.0, 0.0],
            [-4.0, 4.0, 0.0],
        ],
        up,
        white,
        &mut vertices,
        &mut indices,
    );
    panel(
        [
            [-0.3, 2.2, 0.3],
            [0.3, 2.2, 0.3],
            [0.3, 2.6, 0.3],
            [-0.3, 2.6, 0.3],
        ],
        up,
        white,
        &mut vertices,
        &mut indices,
    );
    renderer.upload(&vertices, &indices, &[], &[]).unwrap();
    let shaded = render_scene(&mut renderer, &request, size, [-0.03, 2.37, 0.0]);
    let open = render_scene(&mut renderer, &request, size, [1.2, 2.37, 0.0]);
    assert!(
        open > shaded + 40,
        "The far floor under the panel was not shadowed: open {open}, shaded {shaded}"
    );

    // A panel moved by a bone (as an avatar moves) takes its shadow along,
    // while the floor's own shadows are kept from the frame before.
    let (mut vertices, mut indices) = (Vec::new(), Vec::new());
    panel(
        [
            [-0.8, -0.8, 0.0],
            [0.8, -0.8, 0.0],
            [0.8, 0.8, 0.0],
            [-0.8, 0.8, 0.0],
        ],
        up,
        white,
        &mut vertices,
        &mut indices,
    );
    panel(
        [
            [-0.25, -0.25, 0.3],
            [0.25, -0.25, 0.3],
            [0.25, 0.25, 0.3],
            [-0.25, 0.25, 0.3],
        ],
        up,
        white,
        &mut vertices,
        &mut indices,
    );
    renderer.upload(&vertices, &indices, &[], &[]).unwrap();
    let influences: Vec<Influence> = (0..vertices.len())
        .map(|vertex| Influence {
            joints: [0; 4],
            weights: if vertex >= 4 {
                [1.0, 0.0, 0.0, 0.0]
            } else {
                [0.0; 4]
            },
        })
        .collect();
    let at = |x: f32| Bone {
        transform: Mat4::from_translation(Vec3::new(x, 0.0, 0.0)).to_cols_array(),
    };
    renderer.set_skin(&influences, &[at(0.0)]).unwrap();
    let before = render_scene(&mut renderer, &request, size, [0.02, 0.02, 0.0]);
    renderer.set_skin(&[], &[at(0.45)]).unwrap();
    let mut left = 0;
    let mut moved = 0;
    for _ in 0..3 {
        left = render_scene(&mut renderer, &request, size, [0.02, 0.02, 0.0]);
        moved = render_scene(&mut renderer, &request, size, [0.47, 0.02, 0.0]);
    }
    assert!(
        left > before + 40 && left > moved + 40,
        "The shadow did not follow its panel: was {before}, left behind {left}, new spot {moved}"
    );
    // Held still, it joins the still shadows and its shadow stays put.
    for _ in 0..gpu::QUIET_POSES + 2 {
        renderer.set_skin(&[], &[at(0.45)]).unwrap();
    }
    let settled_left = render_scene(&mut renderer, &request, size, [0.02, 0.02, 0.0]);
    let settled = render_scene(&mut renderer, &request, size, [0.47, 0.02, 0.0]);
    assert!(
        settled_left > settled + 40,
        "A still panel lost its shadow: open {settled_left}, under it {settled}"
    );
    // Moving again wakes it, and its shadow follows.
    renderer.set_skin(&[], &[at(0.0)]).unwrap();
    let back = render_scene(&mut renderer, &request, size, [0.02, 0.02, 0.0]);
    let gone = render_scene(&mut renderer, &request, size, [0.47, 0.02, 0.0]);
    assert!(
        gone > back + 40,
        "The shadow stayed where the panel rested: old spot {gone}, under it {back}"
    );
}

#[test]
#[ignore = "Explicit corner-shading GPU pixel check; never launches a viewer"]
fn corner_shading_gpu_pixels() {
    let mut renderer = gpu::Renderer::new(0).unwrap();
    let (mut vertices, mut indices) = (Vec::new(), Vec::new());
    let white = [1.0, 1.0, 1.0, 1.0];
    // Floor meeting a wall along the x axis.
    panel(
        [
            [-1.0, 0.0, 0.0],
            [1.0, 0.0, 0.0],
            [1.0, 1.0, 0.0],
            [-1.0, 1.0, 0.0],
        ],
        [0.0, 0.0, 1.0],
        white,
        &mut vertices,
        &mut indices,
    );
    panel(
        [
            [-1.0, 0.0, 0.0],
            [1.0, 0.0, 0.0],
            [1.0, 0.0, 1.0],
            [-1.0, 0.0, 1.0],
        ],
        [0.0, 1.0, 0.0],
        white,
        &mut vertices,
        &mut indices,
    );
    renderer.upload(&vertices, &indices, &[], &[]).unwrap();
    let size = 128;
    let mut pixels = vec![0_u8; (size * size * 4) as usize];
    let mut request = frame(&mut pixels, size, size);
    request.eye = [0.0, 0.25, 0.25];
    request.target = [0.0, 0.02, 0.0];
    request.near_clip = 0.02;
    request.far_clip = 4.0;
    renderer.environment = Environment {
        enabled: 1,
        sun_color: [0.0, 0.0, 0.0, 1.0],
        ambient: [0.4, 0.4, 0.4, 1.0],
        fog_color_density: [0.0; 4],
        ..Environment::default()
    };
    let corner = render_scene(&mut renderer, &request, size, [0.0, 0.003, 0.0]);
    let open = render_scene(&mut renderer, &request, size, [0.0, 0.08, 0.0]);
    assert!(
        open > corner + 8,
        "The inside corner was not darkened: open {open}, corner {corner}"
    );
}

#[test]
#[ignore = "Explicit glow GPU pixel check; never launches a viewer"]
fn glow_spread_gpu_pixels() {
    let mut renderer = gpu::Renderer::new(0).unwrap();
    let (mut vertices, mut indices) = (Vec::new(), Vec::new());
    panel(
        [
            [-0.2, 0.0, -0.2],
            [0.2, 0.0, -0.2],
            [0.2, 0.0, 0.2],
            [-0.2, 0.0, 0.2],
        ],
        [0.0, -1.0, 0.0],
        [1.0, 1.0, 1.0, 1.0],
        &mut vertices,
        &mut indices,
    );
    let size = 128;
    let mut pixels = vec![0_u8; (size * size * 4) as usize];
    let request = frame(&mut pixels, size, size);
    let mut beside = |glow: f32| {
        renderer
            .upload(
                &vertices,
                &indices,
                &[],
                &[Draw {
                    index_count: 6,
                    flags: FULLBRIGHT,
                    emissive: [0.0, 0.0, 0.0, glow],
                    ..Draw::BASE
                }],
            )
            .unwrap();
        render_scene(&mut renderer, &request, size, [0.26, 0.0, 0.0])
    };
    let plain = beside(0.0);
    let glowing = beside(1.0);
    assert!(
        glowing > plain + 10,
        "Glow did not spread past the surface: plain {plain}, glowing {glowing}"
    );
}

#[test]
#[ignore = "Explicit reflection GPU pixel check; never launches a viewer"]
fn mirror_floor_gpu_pixels() {
    let mut renderer = gpu::Renderer::new(0).unwrap();
    let size = 128;
    let mut pixels = vec![0_u8; (size * size * 4) as usize];
    let mut request = frame(&mut pixels, size, size);
    request.eye = [0.0, -1.0, 0.4];
    request.target = [0.0, 0.5, 0.0];
    request.far_clip = 8.0;
    renderer.environment = Environment {
        enabled: 1,
        sun_color: [0.0, 0.0, 0.0, 1.0],
        ambient: [0.3, 0.3, 0.3, 1.0],
        fog_color_density: [0.0; 4],
        ..Environment::default()
    };
    let point = [0.0, 0.2, 0.0];
    let mut floor_colour = |wall: [f32; 4]| {
        let (mut vertices, mut indices) = (Vec::new(), Vec::new());
        // A polished metal floor, and a lit coloured wall ahead of it.
        panel(
            [
                [-2.0, -2.0, 0.0],
                [2.0, -2.0, 0.0],
                [2.0, 3.0, 0.0],
                [-2.0, 3.0, 0.0],
            ],
            [0.0, 0.0, 1.0],
            [1.0, 1.0, 1.0, 1.0],
            &mut vertices,
            &mut indices,
        );
        panel(
            [
                [-2.0, 1.2, 0.0],
                [2.0, 1.2, 0.0],
                [2.0, 1.2, 1.5],
                [-2.0, 1.2, 1.5],
            ],
            [0.0, -1.0, 0.0],
            wall,
            &mut vertices,
            &mut indices,
        );
        renderer
            .upload(
                &vertices,
                &indices,
                &[],
                &[
                    Draw {
                        index_count: 6,
                        flags: PBR | OPAQUE,
                        surface: [1.0, 0.05, 0.0, 0.0],
                        ..Draw::BASE
                    },
                    Draw {
                        first_index: 6,
                        index_count: 6,
                        flags: FULLBRIGHT,
                        ..Draw::BASE
                    },
                ],
            )
            .unwrap();
        let matrix = camera(&request).unwrap();
        renderer.render(&request, matrix).unwrap();
        let clip = matrix * glam::Vec4::new(point[0], point[1], point[2], 1.0);
        let x = ((clip.x / clip.w * 0.5 + 0.5) * size as f32) as usize;
        let y = ((0.5 - clip.y / clip.w * 0.5) * size as f32) as usize;
        let at = (y * size as usize + x) * 4;
        // SAFETY: the frame wrote into `pixels`, which outlives this closure.
        let image = unsafe { std::slice::from_raw_parts(request.rgba, (size * size * 4) as usize) };
        i32::from(image[at]) - i32::from(image[at + 2])
    };
    let red = floor_colour([1.0, 0.0, 0.0, 1.0]);
    let blue = floor_colour([0.0, 0.0, 1.0, 1.0]);
    assert!(
        red > 40 && blue < -40,
        "The mirror floor did not reflect the wall: red wall {red}, blue wall {blue}"
    );
}

/// Average colour at the pixel where a scene point lands.
fn color_at(image: &[u8], matrix: Mat4, size: u32, point: [f32; 3]) -> [i32; 3] {
    let clip = matrix * glam::Vec4::new(point[0], point[1], point[2], 1.0);
    let x = ((clip.x / clip.w * 0.5 + 0.5) * size as f32) as usize;
    let y = ((0.5 - clip.y / clip.w * 0.5) * size as f32) as usize;
    let at = (y.min(size as usize - 1) * size as usize + x.min(size as usize - 1)) * 4;
    [0, 1, 2].map(|i| i32::from(image[at + i]))
}

#[test]
#[ignore = "Explicit viewer-look GPU pixel check; never launches a viewer"]
fn viewer_look_gpu_pixels() {
    let mut renderer = gpu::Renderer::new(0).unwrap();
    let (mut vertices, mut indices) = (Vec::new(), Vec::new());
    panel(
        [
            [-0.8, -0.8, 0.0],
            [0.8, -0.8, 0.0],
            [0.8, 0.8, 0.0],
            [-0.8, 0.8, 0.0],
        ],
        [0.0, 0.0, 1.0],
        [0.5, 0.5, 0.5, 1.0],
        &mut vertices,
        &mut indices,
    );
    renderer.upload(&vertices, &indices, &[], &[]).unwrap();
    let size = 128;
    let mut pixels = vec![0_u8; (size * size * 4) as usize];
    let mut request = frame(&mut pixels, size, size);
    request.eye = [0.0, -1.2, 1.0];
    request.far_clip = 6.0;
    let matrix = camera(&request).unwrap();
    let shade = |renderer: &mut gpu::Renderer, grade: [f32; 4]| {
        renderer.environment = Environment {
            enabled: 1,
            sun_direction: [0.0, 0.0, 1.0, 0.0],
            sun_color: [1.0, 1.0, 1.0, 1.0],
            ambient: [0.3, 0.3, 0.3, 1.0],
            fog_color_density: [0.0; 4],
            grade,
            ..Environment::default()
        };
        renderer.render(&request, matrix).unwrap();
        // SAFETY: the frame writes into pixels owned by the caller for this call.
        let image = unsafe { std::slice::from_raw_parts(request.rgba, (size * size * 4) as usize) };
        color_at(image, matrix, size, [0.0, 0.2, 0.0])
    };
    let plain = shade(&mut renderer, [0.0, 1.0, 1.0, 0.0]);
    let warm = shade(&mut renderer, [1.0, 1.0, 1.0, 1.0]);
    let cool = shade(&mut renderer, [1.0, 1.0, 1.0, -1.0]);
    assert!(
        (plain[0] - plain[2]).abs() <= 3,
        "Grey floor should stay grey: {plain:?}"
    );
    assert!(
        warm[0] > warm[2] + 10,
        "Warmth did not warm the floor: {warm:?}"
    );
    assert!(
        cool[2] > cool[0] + 10,
        "Cool grade did not cool the floor: {cool:?}"
    );
    // Grey surfaces never clip: the tone curve rolls highlights off.
    assert!(
        plain.iter().all(|&v| v > 20 && v < 250),
        "Floor out of range: {plain:?}"
    );
}

/// A room-sized scene close to a real world capture: 3,000 draws, about
/// 1.2 million triangles and 400 textures. Prints frame times so speed
/// work can be measured; fails only if a frame is far too slow.
#[test]
#[ignore = "Explicit frame-time GPU check; never launches a viewer"]
fn frame_time_gpu_pixels() {
    let mut renderer = gpu::Renderer::new(0).unwrap();
    let (mut vertices, mut indices, mut draws) = (Vec::new(), Vec::new(), Vec::new());
    let side = 20u32;
    for patch in 0..3000u32 {
        let (px, py) = ((patch % 60) as f32, (patch / 60) as f32);
        let base = vertices.len() as u32;
        let first = indices.len() as u32;
        let lift = (patch % 7) as f32 * 0.01;
        for y in 0..=side {
            for x in 0..=side {
                let (u, v) = (x as f32 / side as f32, y as f32 / side as f32);
                vertices.push(Vertex {
                    position: [
                        -0.9 + (px + u) * 0.03,
                        -0.75 + (py + v) * 0.03,
                        lift + (u * 6.0).sin() * 0.004,
                    ],
                    normal: [0.0, 0.0, 1.0],
                    color: [1.0; 4],
                    uv: [u, v],
                });
            }
        }
        for y in 0..side {
            for x in 0..side {
                let at = base + y * (side + 1) + x;
                indices.extend([at, at + 1, at + side + 2, at, at + side + 2, at + side + 1]);
            }
        }
        draws.push(Draw {
            first_index: first,
            index_count: indices.len() as u32 - first,
            texture_index: patch % 400,
            flags: if patch % 9 == 0 { ALPHA_BLEND } else { 0 },
            emissive: [0.0, 0.0, 0.0, if patch % 30 == 0 { 0.5 } else { 0.0 }],
            ..Draw::BASE
        });
    }
    let pixels: Vec<Vec<u8>> = (0..400u32)
        .map(|n| {
            (0..256 * 256)
                .flat_map(|i: u32| [(i % 256) as u8, (n % 256) as u8, (i / 256) as u8, 200])
                .collect()
        })
        .collect();
    let textures: Vec<_> = pixels
        .iter()
        .map(|rgba| TexturePixels {
            width: 256,
            height: 256,
            rgba,
        })
        .collect();
    let started = std::time::Instant::now();
    renderer
        .upload(&vertices, &indices, &textures, &draws)
        .unwrap();
    let first = started.elapsed().as_secs_f64() * 1000.0;
    // A live refresh of the same room: every texture is already on the GPU.
    let started = std::time::Instant::now();
    renderer
        .upload(&vertices, &indices, &textures, &draws)
        .unwrap();
    let again = started.elapsed().as_secs_f64() * 1000.0;
    println!("upload: first {first:.0} ms, refresh {again:.0} ms");
    assert_eq!(renderer.reused_textures(), textures.len() + 2);
    renderer.environment = Environment {
        enabled: 1,
        sun_direction: [0.3, 0.2, 0.9, 0.0],
        sun_color: [1.5, 1.4, 1.3, 1.0],
        ..Environment::default()
    };
    let (width, height) = (768, 432);
    let mut out = vec![0_u8; (width * height * 4) as usize];
    let mut request = frame(&mut out, width, height);
    request.eye = [0.0, -1.0, 0.25];
    request.target = [0.0, 0.0, 0.0];
    request.near_clip = 0.003;
    request.far_clip = 16.0;
    let time = |renderer: &mut gpu::Renderer, request: &mut Frame, moving: bool| {
        let matrix = camera(request).unwrap();
        renderer.render(request, matrix).unwrap();
        let mut total = 0.0;
        for step in 0..12 {
            if moving {
                request.eye[0] = (step as f32 * 0.3).sin() * 0.5;
            }
            let matrix = camera(request).unwrap();
            let start = std::time::Instant::now();
            renderer.render(request, matrix).unwrap();
            total += start.elapsed().as_secs_f64();
        }
        total / 12.0 * 1000.0
    };
    let still = time(&mut renderer, &mut request, false);
    let moving = time(&mut renderer, &mut request, true);
    println!("frame time: still {still:.1} ms, moving {moving:.1} ms");
    assert!(still < 500.0 && moving < 500.0);

    // A crowd's worth of bending vertices: a new pose every frame must cost
    // the processor little, as the viewer sends one before each frame.
    let influences: Vec<Influence> = (0..vertices.len())
        .map(|vertex| Influence {
            // Each patch follows its own two bones, as a limb does.
            joints: [
                (vertex / 441 % 120) as u32,
                ((vertex / 441 + 1) % 120) as u32,
                0,
                0,
            ],
            // A tenth of the scene bends (the avatars); the rest is the world.
            weights: if vertex / 441 < 300 {
                [0.6, 0.4, 0.0, 0.0]
            } else {
                [0.0; 4]
            },
        })
        .collect();
    let pose = |turn: f32| -> Vec<Bone> {
        (0..120)
            .map(|bone| Bone {
                transform: Mat4::from_rotation_z(turn * 0.001 * bone as f32).to_cols_array(),
            })
            .collect()
    };
    renderer.set_skin(&influences, &pose(0.0)).unwrap();
    let started = std::time::Instant::now();
    for step in 1..=10 {
        renderer.set_skin(&[], &pose(step as f32)).unwrap();
    }
    let posing = started.elapsed().as_secs_f64() * 100.0;
    println!(
        "new pose: {posing:.1} ms for {} bending vertices",
        vertices.len()
    );
    // As the viewer draws: a new pose before every frame, camera still. Only
    // the shadows of what bends are drawn again.
    renderer.environment.lighting[0] = 1.0;
    let matrix = camera(&request).unwrap();
    renderer.render(&request, matrix).unwrap();
    let started = std::time::Instant::now();
    for step in 0..12 {
        renderer.set_skin(&[], &pose(step as f32)).unwrap();
        renderer.render(&request, matrix).unwrap();
    }
    let posed = started.elapsed().as_secs_f64() / 12.0 * 1000.0;
    println!("frame time with a new pose each frame: {posed:.1} ms");
}

/// Each picture option changes what is drawn: smooth edges and a larger
/// render scale soften stair-stepped edges, the vignette darkens corners and
/// bloom spills light around a bright shape.
#[test]
#[ignore = "Explicit picture-options GPU pixel check; never launches a viewer"]
fn picture_options_gpu_pixels() {
    let mut renderer = gpu::Renderer::new(0).unwrap();
    let (mut vertices, mut indices) = (Vec::new(), Vec::new());
    // A tilted bright square: its edges cross pixels at a slant.
    let (s, c) = (0.45_f32.sin() * 0.6, 0.45_f32.cos() * 0.6);
    panel(
        [[-c, 0.0, -s], [s, 0.0, -c], [c, 0.0, s], [-s, 0.0, c]],
        [0.0, -1.0, 0.0],
        [1.0; 4],
        &mut vertices,
        &mut indices,
    );
    let draws = [Draw {
        index_count: indices.len() as u32,
        flags: FULLBRIGHT,
        ..Draw::BASE
    }];
    let size = 96;
    let mut pixels = vec![0_u8; (size * size * 4) as usize];
    let request = frame(&mut pixels, size, size);
    let matrix = camera(&request).unwrap();
    // No smoothing, no finishing touches: the plain picture to compare with.
    let plain = Environment {
        quality: [1.0, 0.0, 0.0, 0.0],
        finish: [0.0, 0.0, 0.0, 0.0],
        ..Environment::default()
    };
    let draw = |renderer: &mut gpu::Renderer, env: Environment| {
        renderer.upload(&vertices, &indices, &[], &draws).unwrap();
        renderer.environment = env;
        renderer.render(&request, matrix).unwrap();
        // SAFETY: the frame writes into pixels owned by the caller for this call.
        unsafe { std::slice::from_raw_parts(request.rgba, (size * size * 4) as usize) }.to_vec()
    };
    let softened = |image: &[u8]| {
        image
            .as_chunks::<4>()
            .0
            .iter()
            .filter(|p| (30..=225).contains(&p[1]))
            .count()
    };
    let at = |image: &[u8], x: u32, y: u32| u32::from(image[((y * size + x) * 4 + 1) as usize]);
    let base = draw(&mut renderer, plain);
    let smooth = draw(
        &mut renderer,
        Environment {
            quality: [1.0, 1.0, 0.0, 0.0],
            ..plain
        },
    );
    let larger = draw(
        &mut renderer,
        Environment {
            quality: [2.0, 0.0, 0.0, 0.0],
            ..plain
        },
    );
    let vignette = draw(
        &mut renderer,
        Environment {
            finish: [0.0, 1.0, 0.0, 0.0],
            ..plain
        },
    );
    let bloom = draw(
        &mut renderer,
        Environment {
            finish: [1.0, 0.0, 1.0, 1.0],
            ..plain
        },
    );
    println!(
        "edge pixels: plain {}, smooth {}, 2x scale {}",
        softened(&base),
        softened(&smooth),
        softened(&larger)
    );
    assert!(
        softened(&smooth) > softened(&base) + 20,
        "Smooth edges did not soften the edge"
    );
    assert!(
        softened(&larger) > softened(&base) + 20,
        "A larger render scale did not soften the edge"
    );
    // Middle of the square, then a point just outside its right corner.
    assert!(at(&vignette, 48, 48) + 4 >= at(&base, 48, 48));
    assert!(at(&vignette, 2, 2) <= at(&base, 2, 2));
    assert!(at(&vignette, 30, 30) < at(&base, 30, 30) || at(&base, 30, 30) == 0);
    let outside = (0..size)
        .map(|x| at(&bloom, x, 48) as i64 - at(&base, x, 48) as i64)
        .max()
        .unwrap();
    assert!(outside > 8, "Bloom did not spill light: {outside}");
}

#[test]
#[ignore = "Explicit shared-picture GPU check; never launches a viewer"]
fn shared_picture_gpu_pixels() {
    let mut renderer = gpu::Renderer::new(1).unwrap();
    let (mut vertices, mut indices) = (Vec::new(), Vec::new());
    panel(
        [
            [-0.5, 0.0, -0.5],
            [0.5, 0.0, -0.5],
            [0.5, 0.0, 0.5],
            [-0.5, 0.0, 0.5],
        ],
        [0.0, -1.0, 0.0],
        [0.9, 0.3, 0.1, 1.0],
        &mut vertices,
        &mut indices,
    );
    renderer
        .upload(
            &vertices,
            &indices,
            &[],
            &[Draw {
                index_count: 6,
                flags: FULLBRIGHT,
                ..Draw::BASE
            }],
        )
        .unwrap();
    let size = 96;
    let mut pixels = vec![0_u8; (size * size * 4) as usize];
    let plain = frame(&mut pixels, size, size);
    let matrix = camera(&plain).unwrap();
    let mut none = [0_u8; 0];
    let mut shared = frame(&mut none, size, size);
    shared.flags = TO_SHARE;
    shared.rgba = std::ptr::null_mut();
    shared.rgba_capacity = 0;
    // Drawing a shared frame before making the shared picture is refused.
    assert!(renderer.render(&shared, matrix).is_err());
    let handles = match renderer.share(size, size) {
        Ok(handles) => handles,
        Err((share::UNSUPPORTED, text)) => {
            eprintln!("Sharing is not supported here: {text}");
            return;
        }
        Err(error) => panic!("{error:?}"),
    };
    assert_ne!(handles.memory, 0);
    assert_ne!(handles.ready, 0);
    assert!(handles.memory_size >= u64::from(size * size * 4));
    assert_ne!(handles.device_uuid, [0; 16]);
    // A frame bigger than the shared picture is refused rather than cut off.
    let mut wrong = frame(&mut none, size * 2, size);
    wrong.flags = TO_SHARE;
    assert!(renderer.render(&wrong, camera(&wrong).unwrap()).is_err());
    for _ in 0..6 {
        renderer.render(&shared, matrix).unwrap();
    }
    let picture = renderer.read_share();
    renderer.render(&plain, matrix).unwrap();
    let middle = ((size / 2 * size + size / 2) * 4) as usize;
    let corner = 4 * 2;
    for (name, at) in [("middle", middle), ("corner", corner)] {
        for channel in 0..4 {
            let (a, b) = (picture[at + channel], pixels[at + channel]);
            assert!(
                a.abs_diff(b) <= 6,
                "Shared picture {name} channel {channel} is {a}, read back {b}"
            );
        }
    }
    assert!(
        picture[middle] > picture[middle + 2] + 40,
        "The panel is missing"
    );
    #[cfg(windows)]
    {
        extern "system" {
            fn CloseHandle(handle: usize) -> i32;
        }
        // SAFETY: both handles were made for this caller to own.
        unsafe {
            CloseHandle(handles.memory);
            CloseHandle(handles.ready);
        }
    }
    // A picture twice the frame's height also carries the depth below it:
    // 24 bits, red highest, white where nothing was drawn.
    let tall = renderer.share(size, size * 2).unwrap();
    for _ in 0..3 {
        renderer.render(&shared, matrix).unwrap();
    }
    let picture = renderer.read_share();
    let below = ((size * size) * 4) as usize;
    let depth = |at: usize| {
        (u32::from(picture[below + at]) << 16)
            | (u32::from(picture[below + at + 1]) << 8)
            | u32::from(picture[below + at + 2])
    };
    assert_eq!(
        depth(corner),
        0xff_ffff,
        "Empty space is not at the far end"
    );
    let panel_depth = depth(middle) as f32 / 16_777_215.0;
    assert!(
        panel_depth > 0.0 && panel_depth < 1.0,
        "The panel's depth is missing: {panel_depth}"
    );
    // A mostly solid pane of glass in front: smoothing takes its depth, but
    // the depth OpenGL gets stays the panel's, so name tags behind a window
    // still show whole.
    let (mut vertices, mut indices) = (Vec::new(), Vec::new());
    panel(
        [
            [-0.5, 0.0, -0.5],
            [0.5, 0.0, -0.5],
            [0.5, 0.0, 0.5],
            [-0.5, 0.0, 0.5],
        ],
        [0.0, -1.0, 0.0],
        [0.9, 0.3, 0.1, 1.0],
        &mut vertices,
        &mut indices,
    );
    panel(
        [
            [-0.3, -0.8, -0.3],
            [0.3, -0.8, -0.3],
            [0.3, -0.8, 0.3],
            [-0.3, -0.8, 0.3],
        ],
        [0.0, -1.0, 0.0],
        [0.6, 0.8, 1.0, 0.8],
        &mut vertices,
        &mut indices,
    );
    renderer
        .upload(
            &vertices,
            &indices,
            &[],
            &[
                Draw {
                    index_count: 6,
                    flags: FULLBRIGHT,
                    ..Draw::BASE
                },
                Draw {
                    first_index: 6,
                    index_count: 6,
                    flags: FULLBRIGHT | ALPHA_BLEND,
                    ..Draw::BASE
                },
            ],
        )
        .unwrap();
    for _ in 0..3 {
        renderer.render(&shared, matrix).unwrap();
    }
    let picture = renderer.read_share();
    let behind_glass = ((u32::from(picture[below + middle]) << 16)
        | (u32::from(picture[below + middle + 1]) << 8)
        | u32::from(picture[below + middle + 2])) as f32
        / 16_777_215.0;
    assert!(
        (behind_glass - panel_depth).abs() < 1e-3,
        "Glass hid what is behind it from name tags: {behind_glass}, panel {panel_depth}"
    );
    #[cfg(windows)]
    {
        extern "system" {
            fn CloseHandle(handle: usize) -> i32;
        }
        // SAFETY: both handles were made for this caller to own.
        unsafe {
            CloseHandle(tall.memory);
            CloseHandle(tall.ready);
        }
    }
    #[cfg(not(windows))]
    let _ = tall;
}

#[test]
#[ignore = "Explicit texture-animation GPU pixel check; never launches a viewer"]
fn texture_animation_gpu_pixels() {
    let mut renderer = gpu::Renderer::new(0).unwrap();
    let (mut vertices, indices) = triangle();
    for (vertex, uv) in vertices
        .iter_mut()
        .zip([[0.0, 0.0], [1.0, 0.0], [0.5, 1.0]])
    {
        vertex.uv = uv;
        vertex.color = [1.0; 4];
    }
    // Two frames side by side: red, then white.
    let (red, white) = ([255_u8, 0, 0, 255], [255_u8; 4]);
    let strip: Vec<u8> = [red, red, white, white].concat();
    let maps = [TexturePixels {
        width: 4,
        height: 1,
        rgba: &strip,
    }];
    let mut pixels = vec![0_u8; 96 * 96 * 4];
    let request = frame(&mut pixels, 96, 96);
    let middle = (48 * 96 + 48) * 4;
    let mut shade = |start: f32| {
        // On, a 2x1 grid of frames, standing still on frame `start`, with the
        // face's own placement left plain.
        let mut animation = [0.0; 12];
        animation[..6].copy_from_slice(&[1.0, 2.0, 1.0, start, 0.0, 0.0]);
        animation[7] = 1.0;
        animation[8] = 1.0;
        let draw = Draw {
            index_count: 3,
            texture_index: 0,
            flags: FULLBRIGHT,
            animation,
            ..Draw::BASE
        };
        renderer
            .upload(&vertices, &indices, &maps, &[draw])
            .unwrap();
        renderer
            .render(&request, camera(&request).unwrap())
            .unwrap();
        // SAFETY: the frame writes into `pixels`, which outlives this closure.
        let image = unsafe { std::slice::from_raw_parts(request.rgba, 96 * 96 * 4) };
        [image[middle], image[middle + 1]]
    };
    let first = shade(0.0);
    let second = shade(1.0);
    assert!(first[0] > first[1] + 60, "frame 0 should be red: {first:?}");
    assert!(second[1] > 150, "frame 1 should be white: {second:?}");
}

#[test]
#[ignore = "Explicit hidden-object GPU pixel check; never launches a viewer"]
fn hidden_objects_never_hide_what_shows_gpu_pixels() {
    let mut renderer = gpu::Renderer::new(0).unwrap();
    let (mut vertices, mut indices) = (Vec::new(), Vec::new());
    // A far wall, and a small red card in front of it, in full view.
    panel(
        [
            [-3.0, 2.0, -3.0],
            [3.0, 2.0, -3.0],
            [3.0, 2.0, 3.0],
            [-3.0, 2.0, 3.0],
        ],
        [0.0, -1.0, 0.0],
        [0.2, 0.2, 0.9, 1.0],
        &mut vertices,
        &mut indices,
    );
    let wall = indices.len() as u32;
    panel(
        [
            [-0.3, 0.0, -0.3],
            [0.3, 0.0, -0.3],
            [0.3, 0.0, 0.3],
            [-0.3, 0.0, 0.3],
        ],
        [0.0, -1.0, 0.0],
        [1.0, 0.1, 0.1, 1.0],
        &mut vertices,
        &mut indices,
    );
    let draws = [
        Draw {
            index_count: wall,
            flags: FULLBRIGHT,
            ..Draw::BASE
        },
        Draw {
            first_index: wall,
            index_count: indices.len() as u32 - wall,
            flags: FULLBRIGHT,
            ..Draw::BASE
        },
    ];
    renderer.upload(&vertices, &indices, &[], &draws).unwrap();
    renderer.environment = Environment {
        enabled: 1,
        ..Environment::default()
    };
    let mut pixels = vec![0_u8; 96 * 96 * 4];
    let request = frame(&mut pixels, 96, 96);
    let middle = (48 * 96 + 48) * 4;
    for round in 0..24 {
        renderer
            .render(&request, camera(&request).unwrap())
            .unwrap();
        // SAFETY: the frame writes into `pixels`, which outlives this loop.
        let image = unsafe { std::slice::from_raw_parts(request.rgba, 96 * 96 * 4) };
        assert!(
            image[middle] > image[middle + 2] + 40,
            "the red card vanished on still frame {round}: {:?}",
            &image[middle..middle + 3]
        );
    }
}

/// Average difference between neighbouring pixels in the middle half of the
/// picture: higher is sharper.
fn sharpness(image: &[u8], size: u32) -> f32 {
    let green = |x: u32, y: u32| f32::from(image[((y * size + x) * 4 + 1) as usize]);
    let (from, to) = (size / 4, size * 3 / 4);
    let mut total = 0.0;
    let mut count = 0.0;
    for y in from..to {
        for x in from..to {
            total += (green(x + 1, y) - green(x, y)).abs() + (green(x, y + 1) - green(x, y)).abs();
            count += 2.0;
        }
    }
    total / count
}

#[test]
#[ignore = "Explicit steady-picture GPU pixel check; never launches a viewer"]
fn steady_picture_gpu_pixels() {
    // A black and white checkerboard facing the camera: every cell edge
    // shows how sharp the picture is.
    let (mut vertices, mut indices) = (Vec::new(), Vec::new());
    panel(
        [
            [-1.2, 0.0, -1.2],
            [1.2, 0.0, -1.2],
            [1.2, 0.0, 1.2],
            [-1.2, 0.0, 1.2],
        ],
        [0.0, -1.0, 0.0],
        [1.0; 4],
        &mut vertices,
        &mut indices,
    );
    for (vertex, uv) in vertices
        .iter_mut()
        .zip([[0.0, 1.0], [1.0, 1.0], [1.0, 0.0], [0.0, 0.0]])
    {
        vertex.uv = uv;
    }
    let side = 64_u32;
    let board: Vec<u8> = (0..side * side)
        .flat_map(|i| {
            let on = ((i % side) / 8 + (i / side) / 8).is_multiple_of(2);
            let v = if on { 255 } else { 0 };
            [v, v, v, 255]
        })
        .collect();
    let maps = [TexturePixels {
        width: side,
        height: side,
        rgba: &board,
    }];
    let draws = [Draw {
        index_count: indices.len() as u32,
        texture_index: 0,
        flags: FULLBRIGHT,
        ..Draw::BASE
    }];
    let size = 96_u32;
    let mut pixels = vec![0_u8; (size * size * 4) as usize];
    let mut request = frame(&mut pixels, size, size);
    let picture = |renderer: &mut gpu::Renderer, request: &Frame| {
        renderer.render(request, camera(request).unwrap()).unwrap();
        // SAFETY: the frame writes into `pixels`, owned by this test.
        unsafe { std::slice::from_raw_parts(request.rgba, (size * size * 4) as usize) }.to_vec()
    };
    let start = |sharpen: f32| {
        let mut renderer = gpu::Renderer::new(0).unwrap();
        renderer.upload(&vertices, &indices, &maps, &draws).unwrap();
        renderer.environment = Environment {
            quality: [1.0, 1.0, sharpen, 0.0],
            finish: [0.0; 4],
            ..Environment::default()
        };
        renderer
    };

    // Standing still settles; turning steadily must stay about as sharp.
    let mut renderer = start(0.0);
    let mut image = Vec::new();
    for _ in 0..24 {
        image = picture(&mut renderer, &request);
    }
    let still = sharpness(&image, size);
    for step in 1..=16 {
        request.target = [0.03 * step as f32, 0.0, 0.0];
        image = picture(&mut renderer, &request);
    }
    let turning = sharpness(&image, size);
    println!("sharpness: still {still:.1}, turning {turning:.1}");
    assert!(still > 10.0, "the checkerboard did not show: {still}");
    assert!(
        turning > still * 0.85,
        "turning blurred the picture: {turning:.1} against {still:.1} standing still"
    );

    // Sharpening is applied once: standing still must not keep adding to it.
    request.target = [0.0; 3];
    let mut renderer = start(1.0);
    let mut early = 0.0;
    for frame_number in 1..=30 {
        image = picture(&mut renderer, &request);
        if frame_number == 3 {
            early = sharpness(&image, size);
        }
    }
    let late = sharpness(&image, size);
    println!("sharpened: frame 3 {early:.1}, frame 30 {late:.1}");
    assert!(
        late < early * 1.1 && late > early * 0.7,
        "sharpening built up while standing still: {early:.1} then {late:.1}"
    );

    // Something moving on its own (bones, as avatars and vehicles move) must
    // stay as sharp as standing still: each pixel says how far it travelled.
    let mut renderer = start(0.0);
    let influences = vec![
        Influence {
            joints: [0; 4],
            weights: [1.0, 0.0, 0.0, 0.0]
        };
        vertices.len()
    ];
    let pose = |x: f32| Bone {
        transform: Mat4::from_translation(Vec3::new(x, 0.0, 0.0)).to_cols_array(),
    };
    renderer.set_skin(&influences, &[pose(0.0)]).unwrap();
    for _ in 0..24 {
        image = picture(&mut renderer, &request);
    }
    let resting = sharpness(&image, size);
    for step in 1..=16 {
        renderer
            .set_skin(&[], &[pose(0.013 * step as f32)])
            .unwrap();
        image = picture(&mut renderer, &request);
    }
    let gliding = sharpness(&image, size);
    // The same spot drawn settled: a trail or a double image shows up as a
    // difference from it.
    let mut settled = start(0.0);
    settled
        .set_skin(&influences, &[pose(0.013 * 16.0)])
        .unwrap();
    let mut reference = Vec::new();
    for _ in 0..24 {
        reference = picture(&mut settled, &request);
    }
    let apart = difference(&image, &reference);
    println!("moving thing: resting {resting:.1}, gliding {gliding:.1}, apart {apart:.2}");
    assert!(
        gliding > resting * 0.85,
        "a moving thing blurred: {gliding:.1} against {resting:.1} at rest"
    );
    // Turning the camera the same way measures about 2.7; without each
    // pixel's own motion this was over 10 (a trail behind the panel).
    assert!(
        apart < 4.0,
        "a moving thing left a trail: {apart:.2} from settled"
    );

    // The automatic picture size stepping down keeps the earlier frames:
    // the next picture is not a fresh, rough one.
    let mut renderer = start(0.0);
    for _ in 0..24 {
        image = picture(&mut renderer, &request);
    }
    let full = image.clone();
    renderer.environment.quality[0] = 0.75;
    image = picture(&mut renderer, &request);
    let stepped = difference(&image, &full);
    let after = sharpness(&image, size);
    println!(
        "size step: sharpness {:.1} then {after:.1}, apart {stepped:.2}",
        sharpness(&full, size)
    );
    assert!(
        stepped < 2.0,
        "a size step started the picture over: {stepped:.2} from before"
    );
    // Drawn at half size and given time, the shifted frames add up to the
    // full-size picture (each sample counts near the pixel it landed in).
    renderer.environment.quality[0] = 0.5;
    for _ in 0..48 {
        image = picture(&mut renderer, &request);
    }
    let half = difference(&image, &full);
    println!("half size settled: apart {half:.2}");
    assert!(
        half < 1.5,
        "half size never caught up: {half:.2} from full size"
    );
}

/// A fine-grained wall facing the camera, the kind of detail that shimmers
/// when the view moves: speckled stone above, a tight grid below, and a
/// slanted floor of the same stone in front.
/// Vertices, indices, draws, then the speckled and grid maps.
type FineScene = (Vec<Vertex>, Vec<u32>, Vec<Draw>, Vec<u8>, Vec<u8>);

fn fine_scene() -> FineScene {
    let (mut vertices, mut indices) = (Vec::new(), Vec::new());
    let faces: [[[f32; 3]; 4]; 3] = [
        [
            [-8.0, 6.0, 1.2],
            [8.0, 6.0, 1.2],
            [8.0, 6.0, 4.0],
            [-8.0, 6.0, 4.0],
        ],
        [
            [-8.0, 6.0, -1.6],
            [8.0, 6.0, -1.6],
            [8.0, 6.0, 1.2],
            [-8.0, 6.0, 1.2],
        ],
        [
            [-8.0, -2.0, -1.6],
            [8.0, -2.0, -1.6],
            [8.0, 6.0, -1.6],
            [-8.0, 6.0, -1.6],
        ],
    ];
    let mut draws = Vec::new();
    for (face, corners) in faces.iter().enumerate() {
        let first = indices.len() as u32;
        panel(
            *corners,
            [0.0, -1.0, 0.0],
            [1.0; 4],
            &mut vertices,
            &mut indices,
        );
        let base = vertices.len() - 4;
        for (vertex, uv) in
            vertices[base..]
                .iter_mut()
                .zip([[0.0, 4.0], [22.0, 4.0], [22.0, 0.0], [0.0, 0.0]])
        {
            vertex.uv = uv;
        }
        draws.push(Draw {
            first_index: first,
            index_count: 6,
            texture_index: u32::from(face == 1),
            flags: FULLBRIGHT,
            ..Draw::BASE
        });
    }
    let side = 64_u32;
    let mut seed = 0x2545_f491_u32;
    let speckle: Vec<u8> = (0..side * side)
        .flat_map(|_| {
            seed ^= seed << 13;
            seed ^= seed >> 17;
            seed ^= seed << 5;
            let v = if seed.is_multiple_of(7) {
                255
            } else {
                60 + (seed % 90) as u8
            };
            [v, v, v, 255]
        })
        .collect();
    let grid: Vec<u8> = (0..side * side)
        .flat_map(|i| {
            let line = (i % side).is_multiple_of(4) || (i / side).is_multiple_of(4);
            let v = if line { 250 } else { 30 };
            [v, v, v, 255]
        })
        .collect();
    (vertices, indices, draws, speckle, grid)
}

/// How much fine detail shimmers while the view slides past a wall: the
/// wall moves across the picture by exactly `step` pixels a frame, so each
/// spot can be compared with the same spot two frames earlier. Both are
/// measured against the settled picture from their own place; the change in
/// that difference is the shimmer. Also how far sliding frames are from
/// settled at all, and how sharp they are.
fn sliding_shimmer(scale: f32, step: f32) -> (f32, f32, f32) {
    let (vertices, indices, draws, speckle, grid) = fine_scene();
    let maps = [
        TexturePixels {
            width: 64,
            height: 64,
            rgba: &speckle,
        },
        TexturePixels {
            width: 64,
            height: 64,
            rgba: &grid,
        },
    ];
    let (width, height) = (192_u32, 128_u32);
    let start = || {
        let mut renderer = gpu::Renderer::new(0).unwrap();
        renderer.upload(&vertices, &indices, &maps, &draws).unwrap();
        renderer.environment = Environment {
            quality: [scale, 1.0, 0.0, 0.0],
            finish: [0.0; 4],
            ..Environment::default()
        };
        renderer
    };
    let mut pixels = vec![0_u8; (width * height * 4) as usize];
    let mut request = frame(&mut pixels, width, height);
    request.far_clip = 30.0;
    // One picture pixel on the wall, nine units away.
    let pixel = 2.0 * 9.0 * (request.fov_y_radians * 0.5).tan() / height as f32;
    let place = |request: &mut Frame, number: u32| {
        let x = step * pixel * number as f32;
        request.eye = [x, -3.0, 1.2];
        request.target = [x, 6.0, 1.2];
    };
    let picture = |renderer: &mut gpu::Renderer, request: &Frame| {
        renderer.render(request, camera(request).unwrap()).unwrap();
        // SAFETY: the frame writes into `pixels`, owned by this test.
        unsafe { std::slice::from_raw_parts(request.rgba, (width * height * 4) as usize) }
            .iter()
            .map(|&value| f32::from(value))
            .collect::<Vec<f32>>()
    };
    let mut sliding = start();
    let mut settled = start();
    place(&mut request, 0);
    for _ in 0..24 {
        picture(&mut sliding, &request);
    }
    let (mut shimmer, mut apart, mut sharp) = (0.0, 0.0, 0.0);
    let mut errors: Vec<Vec<f32>> = Vec::new();
    let frames = 14;
    let shift = (step * 2.0).round() as i64;
    let row = width as i64 * 4;
    for number in 1..=frames {
        place(&mut request, number);
        let moving = picture(&mut sliding, &request);
        let mut still = Vec::new();
        for _ in 0..24 {
            still = picture(&mut settled, &request);
        }
        let error: Vec<f32> = moving.iter().zip(&still).map(|(a, b)| a - b).collect();
        apart += error.iter().map(|e| e.abs()).sum::<f32>() / error.len() as f32;
        if errors.len() >= 2 {
            let earlier = &errors[errors.len() - 2];
            let (mut total, mut count) = (0.0, 0.0);
            for y in height as i64 / 8..height as i64 * 7 / 8 {
                for x in width as i64 / 4..width as i64 * 3 / 4 {
                    for channel in 0..3 {
                        let now = error[(y * row + x * 4 + channel) as usize];
                        let then = earlier[(y * row + (x + shift) * 4 + channel) as usize];
                        total += (now - then).abs();
                        count += 1.0;
                    }
                }
            }
            shimmer += total / count;
        }
        let bytes: Vec<u8> = moving.iter().map(|&v| v as u8).collect();
        sharp += sharpness_wide(&bytes, width, height);
        errors.push(error);
    }
    (
        shimmer / (frames - 2) as f32,
        apart / frames as f32,
        sharp / frames as f32,
    )
}

fn sharpness_wide(image: &[u8], width: u32, height: u32) -> f32 {
    let green = |x: u32, y: u32| f32::from(image[((y * width + x) * 4 + 1) as usize]);
    let mut total = 0.0;
    let mut count = 0.0;
    for y in height / 4..height * 3 / 4 {
        for x in width / 4..width * 3 / 4 {
            total += (green(x + 1, y) - green(x, y)).abs() + (green(x, y + 1) - green(x, y)).abs();
            count += 2.0;
        }
    }
    total / count
}

#[test]
#[ignore = "Explicit moving-view shimmer GPU pixel check; never launches a viewer"]
fn sliding_shimmer_gpu_pixels() {
    for (scale, step) in [
        (1.0, 0.0),
        (1.0, 1.5),
        (1.0, 3.5),
        (1.0, 8.0),
        (1.5, 3.5),
        (0.75, 3.5),
    ] {
        let (shimmer, apart, sharp) = sliding_shimmer(scale, step);
        println!(
            "sliding at {:.0}% size, {step} px a frame: shimmer {shimmer:.2}, apart {apart:.2}, sharpness {sharp:.1}",
            scale * 100.0
        );
    }
}

/// The view easing to a stop, the way the viewer's camera does after a turn:
/// fast at first, then slower than a pixel a frame, then still. Each frame is
/// compared with the settled picture from the same place: how sharp it is
/// (1 is as sharp as settled) and how far apart. Returns per frame, moving
/// frames first, then the frames after the stop.
fn easing_view(scale: f32, sharpen: f32) -> Vec<(f32, f32)> {
    let (vertices, indices, draws, speckle, grid) = fine_scene();
    let maps = [
        TexturePixels {
            width: 64,
            height: 64,
            rgba: &speckle,
        },
        TexturePixels {
            width: 64,
            height: 64,
            rgba: &grid,
        },
    ];
    let (width, height) = (192_u32, 128_u32);
    let start = || {
        let mut renderer = gpu::Renderer::new(0).unwrap();
        renderer.upload(&vertices, &indices, &maps, &draws).unwrap();
        renderer.environment = Environment {
            quality: [scale, 1.0, sharpen, 0.0],
            finish: [0.0; 4],
            ..Environment::default()
        };
        renderer
    };
    let mut pixels = vec![0_u8; (width * height * 4) as usize];
    let mut request = frame(&mut pixels, width, height);
    request.far_clip = 30.0;
    let pixel = 2.0 * 9.0 * (request.fov_y_radians * 0.5).tan() / height as f32;
    // Six pixels a frame at first, easing out over forty frames: the last
    // dozen move less than a pixel each.
    let (moving, still) = (40_u32, 40_u32);
    let travel = 6.0 * moving as f32 / 3.0 * pixel;
    let place = |request: &mut Frame, number: u32| {
        let t = (number.min(moving) as f32 / moving as f32).min(1.0);
        let x = travel * (1.0 - (1.0 - t).powi(3));
        // Sideways and turning a little, so near and far parts move apart.
        request.eye = [x, -3.0, 1.2];
        request.target = [x * 0.6, 6.0, 1.2 + x * 0.05];
    };
    let picture = |renderer: &mut gpu::Renderer, request: &Frame| {
        renderer.render(request, camera(request).unwrap()).unwrap();
        // SAFETY: the frame writes into `pixels`, owned by this test.
        unsafe { std::slice::from_raw_parts(request.rgba, (width * height * 4) as usize) }.to_vec()
    };
    let mut easing = start();
    let mut settled = start();
    place(&mut request, 0);
    for _ in 0..40 {
        picture(&mut easing, &request);
    }
    let mut reference = Vec::new();
    let mut result = Vec::new();
    for number in 1..=moving + still {
        place(&mut request, number);
        let shown = picture(&mut easing, &request);
        if number <= moving + 1 {
            for _ in 0..40 {
                reference = picture(&mut settled, &request);
            }
        }
        let sharp = sharpness_wide(&shown, width, height)
            / sharpness_wide(&reference, width, height).max(1e-3);
        result.push((sharp, difference(&shown, &reference)));
    }
    result
}

#[test]
#[ignore = "Explicit easing-view GPU pixel check; never launches a viewer"]
fn easing_view_gpu_pixels() {
    for (scale, sharpen) in [(1.0, 0.0), (1.0, 0.5), (0.75, 0.0)] {
        let frames = easing_view(scale, sharpen);
        let (moving, after) = frames.split_at(40);
        let softest = frames.iter().map(|f| f.0).fold(f32::MAX, f32::min);
        let mean = moving.iter().map(|f| f.0).sum::<f32>() / moving.len() as f32;
        let slow = moving[28..].iter().map(|f| f.0).sum::<f32>() / 12.0;
        let apart = moving.iter().map(|f| f.1).sum::<f32>() / moving.len() as f32;
        let back = after
            .iter()
            .rposition(|f| (f.0 - 1.0).abs() > 0.05)
            .map_or(0, |at| at + 1);
        let swing = frames.iter().map(|f| f.0).fold(f32::MIN, f32::max) - softest;
        println!(
            "easing at {:.0}% size, sharpen {sharpen}: sharpness moving {mean:.2}, slow end {slow:.2}, softest {softest:.2}, swing {swing:.2}, apart {apart:.2}, back to settled after {back} still frames",
            scale * 100.0
        );
        println!(
            "  per frame: {}",
            frames
                .iter()
                .map(|f| format!("{:.2}", f.0))
                .collect::<Vec<_>>()
                .join(" ")
        );
        // Before the steady picture kept count of its detail, moving was
        // about 0.74 as sharp, down to 0.67, and took 15 still frames to
        // sharpen back: the soft-then-sharp seen after every camera move.
        assert!(
            mean > 0.88 && softest > 0.8,
            "moving went soft: {mean:.2} on average, {softest:.2} at worst"
        );
        assert!(
            back <= 8 && swing < 0.2,
            "the picture sharpened up after the stop: {back} frames, swing {swing:.2}"
        );
        assert!(apart < 0.85, "moving frames far from settled: {apart:.2}");
    }
}

/// Ghosting while the camera circles a figure, the way the viewer's camera
/// circles your avatar: a striped box (bent by a skeleton, given a fresh
/// pose every frame as the viewer does, or plain) before a speckled wall.
/// Each frame is compared with the settled picture from the same place.
/// Returns how far apart moving frames are on average, and at worst.
fn orbit_ghosting(skinned: bool, look: Environment) -> (f32, f32) {
    let (mut vertices, mut indices, mut draws, speckle, grid) = fine_scene();
    let first = indices.len() as u32;
    let figure = vertices.len();
    let (x0, x1, y0, y1, z0, z1) = (-0.3, 0.3, 1.7, 2.3, -1.6, 0.4);
    for (corners, normal) in [
        (
            [[x0, y0, z0], [x1, y0, z0], [x1, y0, z1], [x0, y0, z1]],
            [0.0, -1.0, 0.0],
        ),
        (
            [[x1, y0, z0], [x1, y1, z0], [x1, y1, z1], [x1, y0, z1]],
            [1.0, 0.0, 0.0],
        ),
        (
            [[x1, y1, z0], [x0, y1, z0], [x0, y1, z1], [x1, y1, z1]],
            [0.0, 1.0, 0.0],
        ),
        (
            [[x0, y1, z0], [x0, y0, z0], [x0, y0, z1], [x0, y1, z1]],
            [-1.0, 0.0, 0.0],
        ),
    ] {
        panel(corners, normal, [1.0; 4], &mut vertices, &mut indices);
        let base = vertices.len() - 4;
        for (vertex, uv) in
            vertices[base..]
                .iter_mut()
                .zip([[0.0, 3.0], [1.0, 3.0], [1.0, 0.0], [0.0, 0.0]])
        {
            vertex.uv = uv;
        }
    }
    draws.push(Draw {
        first_index: first,
        index_count: indices.len() as u32 - first,
        texture_index: 1,
        flags: FULLBRIGHT,
        ..Draw::BASE
    });
    let maps = [
        TexturePixels {
            width: 64,
            height: 64,
            rgba: &speckle,
        },
        TexturePixels {
            width: 64,
            height: 64,
            rgba: &grid,
        },
    ];
    let influences: Vec<Influence> = (0..vertices.len())
        .map(|vertex| Influence {
            joints: [0; 4],
            weights: if vertex >= figure {
                [1.0, 0.0, 0.0, 0.0]
            } else {
                [0.0; 4]
            },
        })
        .collect();
    let still_pose = Bone {
        transform: Mat4::IDENTITY.to_cols_array(),
    };
    let (width, height) = (256_u32, 192_u32);
    let start = || {
        let mut renderer = gpu::Renderer::new(0).unwrap();
        renderer.upload(&vertices, &indices, &maps, &draws).unwrap();
        if skinned {
            renderer.set_skin(&influences, &[still_pose]).unwrap();
        }
        renderer.environment = look;
        renderer
    };
    let mut pixels = vec![0_u8; (width * height * 4) as usize];
    let mut request = frame(&mut pixels, width, height);
    request.far_clip = 30.0;
    let centre = Vec3::new(0.0, 2.0, -0.4);
    let moving = 30_u32;
    let place = |request: &mut Frame, number: u32| {
        let t = (number.min(moving) as f32 / moving as f32).min(1.0);
        let turn = 0.6 * (1.0 - (1.0 - t).powi(3));
        let eye = centre + Vec3::new(turn.sin() * 3.0, -turn.cos() * 3.0, 0.4);
        request.eye = eye.to_array();
        request.target = centre.to_array();
    };
    let picture = |renderer: &mut gpu::Renderer, request: &Frame| {
        if skinned {
            renderer.set_skin(&[], &[still_pose]).unwrap();
        }
        renderer.render(request, camera(request).unwrap()).unwrap();
        // SAFETY: the frame writes into `pixels`, owned by this test.
        unsafe { std::slice::from_raw_parts(request.rgba, (width * height * 4) as usize) }.to_vec()
    };
    let mut circling = start();
    let mut settled = start();
    place(&mut request, 0);
    for _ in 0..40 {
        picture(&mut circling, &request);
    }
    let (mut total, mut worst) = (0.0_f32, 0.0_f32);
    for number in 1..=moving {
        place(&mut request, number);
        let shown = picture(&mut circling, &request);
        let mut reference = Vec::new();
        for _ in 0..40 {
            reference = picture(&mut settled, &request);
        }
        let apart = difference(&shown, &reference);
        total += apart;
        worst = worst.max(apart);
    }
    (total / moving as f32, worst)
}

#[test]
#[ignore = "Explicit orbit-ghosting GPU pixel check; never launches a viewer"]
fn orbit_ghosting_gpu_pixels() {
    let plain = Environment {
        quality: [1.0, 1.0, 0.0, 0.0],
        finish: [0.0; 4],
        ..Environment::default()
    };
    for (name, skinned) in [("plain figure", false), ("skinned figure", true)] {
        let (average, worst) = orbit_ghosting(skinned, plain);
        println!("circling a {name}: apart {average:.2} on average, {worst:.2} at worst");
    }
}

/// Something close to the camera in front of a wall, seen while the camera
/// slides sideways at `speed` scene units a frame (the thing in front
/// crosses about 4% of the picture each frame at 0.2), as turning around an
/// avatar does. `close` puts a blue sleeve with a dark crease a little in
/// front of blue fabric, like an arm across a hoodie; otherwise a blue figure
/// stands far in front of a busy green wall, like an avatar on grass.
/// Returns how far the moving picture is from a settled one: on average, at
/// worst, and on average just behind the thing in front, where moving
/// uncovers what it hid.
fn uncovered_ghosting(speed: f32, look: Environment, close: bool) -> (f32, f32, f32) {
    let (vertices, indices, draws, surface) = sliding_scene(close);
    let white = [255_u8; 4];
    let maps = [
        TexturePixels {
            width: 64,
            height: 64,
            rgba: &surface,
        },
        TexturePixels {
            width: 1,
            height: 1,
            rgba: &white,
        },
    ];
    let (width, height) = (256_u32, 192_u32);
    let start = || {
        let mut renderer = gpu::Renderer::new(0).unwrap();
        renderer.upload(&vertices, &indices, &maps, &draws).unwrap();
        renderer.environment = look;
        renderer
    };
    let mut pixels = vec![0_u8; (width * height * 4) as usize];
    let mut request = frame(&mut pixels, width, height);
    request.far_clip = 60.0;
    let moving = 12_u32;
    let place = |request: &mut Frame, number: u32| {
        let x = (number as f32 - moving as f32 * 0.5) * speed;
        request.eye = [x, -1.0, 0.2];
        request.target = [x, 20.0, 0.2];
    };
    let picture = |renderer: &mut gpu::Renderer, request: &Frame| {
        renderer.render(request, camera(request).unwrap()).unwrap();
        // SAFETY: the frame writes into `pixels`, owned by this test.
        unsafe { std::slice::from_raw_parts(request.rgba, (width * height * 4) as usize) }.to_vec()
    };
    // The right edge of the thing in front: the crease, or the blue figure.
    let front = |pixel: &[u8]| {
        if close {
            pixel[2] < 110
        } else {
            pixel[2] > pixel[1] + 20
        }
    };
    let mut sliding = start();
    let mut settled = start();
    place(&mut request, 0);
    for _ in 0..40 {
        picture(&mut sliding, &request);
    }
    let (mut total, mut worst, mut behind, mut behind_frames) =
        (0.0_f32, 0.0_f32, 0.0_f32, 0.0_f32);
    for number in 1..=moving {
        place(&mut request, number);
        let shown = picture(&mut sliding, &request);
        let mut reference = Vec::new();
        for _ in 0..40 {
            reference = picture(&mut settled, &request);
        }
        let apart = difference(&shown, &reference);
        total += apart;
        worst = worst.max(apart);
        // The thing in front slides toward -x in the picture, so what it
        // uncovers is on its right, within 24 pixels.
        let (mut sum, mut count) = (0.0_f32, 0.0_f32);
        let row_bytes = width as usize * 4;
        for y in 0..height as usize {
            let row = &reference[y * row_bytes..(y + 1) * row_bytes];
            let Some(edge) = (0..width as usize)
                .rev()
                .find(|&x| front(&row[x * 4..x * 4 + 4]))
            else {
                continue;
            };
            for x in edge + 3..(edge + 24).min(width as usize) {
                let at = (y * width as usize + x) * 4;
                for channel in 0..3 {
                    sum += f32::from(shown[at + channel].abs_diff(reference[at + channel]));
                    count += 1.0;
                }
            }
        }
        if count > 0.0 {
            behind += sum / count;
            behind_frames += 1.0;
        }
    }
    (
        total / moving as f32,
        worst,
        behind / behind_frames.max(1.0),
    )
}

/// The scenes `uncovered_ghosting` slides past, and the surface texture for
/// the wall (the second texture is plain white).
fn sliding_scene(close: bool) -> (Vec<Vertex>, Vec<u32>, Vec<Draw>, Vec<u8>) {
    let (mut vertices, mut indices, mut draws) = (Vec::new(), Vec::new(), Vec::new());
    let mut flat = |corners: [[f32; 3]; 4], colour: [f32; 4], texture: u32, repeat: [f32; 2]| {
        let first = indices.len() as u32;
        panel(
            corners,
            [0.0, -1.0, 0.0],
            colour,
            &mut vertices,
            &mut indices,
        );
        let base = vertices.len() - 4;
        for (vertex, uv) in vertices[base..].iter_mut().zip([
            [0.0, repeat[1]],
            [repeat[0], repeat[1]],
            [repeat[0], 0.0],
            [0.0, 0.0],
        ]) {
            vertex.uv = uv;
        }
        draws.push(Draw {
            first_index: first,
            index_count: 6,
            texture_index: texture,
            flags: FULLBRIGHT,
            ..Draw::BASE
        });
    };
    let at = |x0: f32, x1: f32, y: f32, z0: f32, z1: f32| {
        [[x0, y, z0], [x1, y, z0], [x1, y, z1], [x0, y, z1]]
    };
    let blue = [0.35, 0.5, 0.8, 1.0];
    if close {
        // Fabric 0.2 behind the sleeve: 3.2 against 3.0 from the camera.
        flat(at(-8.0, 8.0, 2.2, -4.0, 4.0), blue, 0, [40.0, 20.0]);
        flat(
            at(-0.3, 0.3, 2.0, -1.6, 0.6),
            [0.38, 0.53, 0.84, 1.0],
            1,
            [1.0, 1.0],
        );
        flat(
            at(0.2, 0.25, 1.99, -1.6, 0.6),
            [0.12, 0.14, 0.2, 1.0],
            1,
            [1.0, 1.0],
        );
    } else {
        flat(
            at(-30.0, 30.0, 20.0, -12.0, 12.0),
            [0.45, 0.9, 0.4, 1.0],
            0,
            [45.0, 18.0],
        );
        flat(at(-0.3, 0.3, 2.0, -1.6, 0.6), blue, 1, [1.0, 1.0]);
    }
    let side = 64_u32;
    let mut seed = 0x9e37_79b9_u32;
    let surface: Vec<u8> = (0..side * side)
        .flat_map(|_| {
            seed ^= seed << 13;
            seed ^= seed >> 17;
            seed ^= seed << 5;
            // Fabric is nearly even; grass is busy.
            let v = if close {
                215 + (seed % 40) as u8
            } else {
                40 + (seed % 215) as u8
            };
            [v, v, v, 255]
        })
        .collect();
    (vertices, indices, draws, surface)
}

#[test]
#[ignore = "Explicit uncovered-ghosting GPU pixel check; never launches a viewer"]
fn uncovered_ghosting_gpu_pixels() {
    let plain = Environment {
        quality: [1.0, 1.0, 0.0, 0.0],
        finish: [0.0; 4],
        ..Environment::default()
    };
    // The look most people run: larger drawing, sharpening, contact
    // shadows, corner shading, glow, vignette, sun rays and focus.
    let full = Environment {
        enabled: 1,
        sun_direction: [0.3, -0.4, 0.8, 0.0],
        sun_color: [1.5, 1.4, 1.3, 1.0],
        quality: [1.5, 1.0, 0.35, 0.9],
        lighting: [0.7, 1.0, 1.2, 1.0],
        finish: [0.45, 0.2, 0.6, 0.45],
        ..Environment::default()
    };
    for (scene, close) in [("sleeve on fabric", true), ("figure on grass", false)] {
        for (name, look) in [("plain", plain), ("full look", full)] {
            for speed in [0.05, 0.1, 0.2] {
                let (average, worst, behind) = uncovered_ghosting(speed, look, close);
                println!(
                    "{scene}, {name}, sliding at {speed}: apart {average:.2} on average, {worst:.2} at worst, {behind:.2} just behind"
                );
                // Moving stays within a shade or two of the settled picture,
                // also where the figure has just uncovered the wall.
                assert!(worst < 1.5, "{scene}, {name} at {speed}: {worst}");
                assert!(behind < 2.0, "{scene}, {name} at {speed}: {behind}");
            }
        }
    }
}

/// A fresh copy of the scene swapped in halfway through sliding past it (see
/// `sliding_scene`), as the viewer's background refreshes do while you look
/// around. `moved` is how far the copy's coordinates moved against the old
/// one (the viewer's camera moving with them). Returns how far the pictures
/// after the swap are from sliding on without one: on average and at worst.
fn refresh_while_moving(moved: Vec3, close: bool) -> (f32, f32) {
    let (vertices, indices, draws, surface) = sliding_scene(close);
    let white = [255_u8; 4];
    let maps = [
        TexturePixels {
            width: 64,
            height: 64,
            rgba: &surface,
        },
        TexturePixels {
            width: 1,
            height: 1,
            rgba: &white,
        },
    ];
    let shifted: Vec<Vertex> = vertices
        .iter()
        .map(|vertex| {
            let mut vertex = *vertex;
            vertex.position = (Vec3::from_array(vertex.position) - moved).to_array();
            vertex
        })
        .collect();
    let (width, height) = (256_u32, 192_u32);
    let start = || {
        let mut renderer = gpu::Renderer::new(0).unwrap();
        renderer.upload(&vertices, &indices, &maps, &draws).unwrap();
        renderer.environment = Environment {
            quality: [1.0, 1.0, 0.0, 0.0],
            finish: [0.0; 4],
            ..Environment::default()
        };
        renderer
    };
    let mut pixels = vec![0_u8; (width * height * 4) as usize];
    let mut request = frame(&mut pixels, width, height);
    request.far_clip = 60.0;
    let (moving, swap) = (16_u32, 6_u32);
    let place = |request: &mut Frame, number: u32, offset: Vec3| {
        let x = (number as f32 - moving as f32 * 0.5) * 0.1;
        request.eye = (Vec3::new(x, -1.0, 0.2) - offset).to_array();
        request.target = (Vec3::new(x, 20.0, 0.2) - offset).to_array();
    };
    let picture = |renderer: &mut gpu::Renderer, request: &Frame| {
        renderer.render(request, camera(request).unwrap()).unwrap();
        // SAFETY: the frame writes into `pixels`, owned by this test.
        unsafe { std::slice::from_raw_parts(request.rgba, (width * height * 4) as usize) }.to_vec()
    };
    let mut plain = start();
    let mut refreshed = start();
    place(&mut request, 0, Vec3::ZERO);
    for _ in 0..40 {
        picture(&mut plain, &request);
        picture(&mut refreshed, &request);
    }
    let (mut total, mut worst) = (0.0_f32, 0.0_f32);
    for number in 1..=moving {
        place(&mut request, number, Vec3::ZERO);
        let expected = picture(&mut plain, &request);
        if number == swap {
            refreshed.upload(&shifted, &indices, &maps, &draws).unwrap();
        }
        let offset = if number >= swap { moved } else { Vec3::ZERO };
        place(&mut request, number, offset);
        let shown = picture(&mut refreshed, &request);
        if number >= swap {
            let apart = difference(&shown, &expected);
            total += apart;
            worst = worst.max(apart);
        }
    }
    (total / (moving - swap + 1) as f32, worst)
}

#[test]
#[ignore = "Explicit refresh-while-moving GPU pixel check; never launches a viewer"]
fn refresh_while_moving_gpu_pixels() {
    for (scene, close) in [("sleeve on fabric", true), ("figure on grass", false)] {
        // The same coordinates (the viewer's world centre stays put): the
        // swap must not show at all.
        let (same, same_worst) = refresh_while_moving(Vec3::ZERO, close);
        println!("{scene}, refresh in the same place: apart {same:.2} on average, {same_worst:.2} at worst");
        // Each capture centred on the camera, which had moved since the
        // last: how the old viewer did it. The figure stands 3 from the
        // camera, so 2.5 is like circling 2.5 m around an avatar 3 m away.
        let (moved, moved_worst) = refresh_while_moving(Vec3::new(2.5, 0.0, 0.0), close);
        println!("{scene}, refresh centred elsewhere: apart {moved:.2} on average, {moved_worst:.2} at worst");
        assert!(
            same_worst < 0.05,
            "a refresh in the same place showed: {same_worst}"
        );
    }
}

/// The camera moving straight at a sparkly pendant hanging a little in front
/// of fabric with a dark stripe, `step` scene units a frame (0.2 covers
/// about a tenth of the way each frame, as zooming in at 20 frames a second
/// does), with busy scenery far behind. `see_through` draws the fabric,
/// stripe and pendant as see-through surfaces that look solid, as Second
/// Life clothing often is. Returns how far the moving picture is from a
/// settled one: on average and at worst.
fn zooming_ghost(step: f32, look: Environment, see_through: bool) -> (f32, f32) {
    let (mut vertices, mut indices, mut draws) = (Vec::new(), Vec::new(), Vec::new());
    let mut flat =
        |corners: [[f32; 3]; 4], colour: [f32; 4], texture: u32, repeat: f32, flags: u32| {
            let first = indices.len() as u32;
            panel(
                corners,
                [0.0, -1.0, 0.0],
                colour,
                &mut vertices,
                &mut indices,
            );
            let base = vertices.len() - 4;
            for (vertex, uv) in vertices[base..].iter_mut().zip([
                [0.0, repeat],
                [repeat, repeat],
                [repeat, 0.0],
                [0.0, 0.0],
            ]) {
                vertex.uv = uv;
            }
            draws.push(Draw {
                first_index: first,
                index_count: 6,
                texture_index: texture,
                flags,
                ..Draw::BASE
            });
        };
    let at = |x0: f32, x1: f32, y: f32, z0: f32, z1: f32| {
        [[x0, y, z0], [x1, y, z0], [x1, y, z1], [x0, y, z1]]
    };
    let worn = if see_through {
        FULLBRIGHT | ALPHA_BLEND
    } else {
        FULLBRIGHT
    };
    flat(
        at(-30.0, 30.0, 20.0, -12.0, 12.0),
        [0.9, 0.9, 0.85, 1.0],
        1,
        30.0,
        FULLBRIGHT,
    );
    flat(
        at(-1.2, 1.2, 2.2, -3.0, 3.0),
        [0.35, 0.5, 0.8, 1.0],
        0,
        6.0,
        worn,
    );
    flat(
        at(-1.2, 1.2, 2.19, -0.45, -0.38),
        [0.08, 0.09, 0.12, 1.0],
        2,
        1.0,
        worn,
    );
    flat(
        at(-0.18, 0.12, 2.12, -0.3, 0.12),
        [0.85, 0.85, 0.9, 1.0],
        1,
        3.0,
        worn,
    );
    let side = 64_u32;
    let mut seed = 0x2545_f491_u32;
    let mut noise = |low: u32, spread: u32| -> Vec<u8> {
        (0..side * side)
            .flat_map(|_| {
                seed ^= seed << 13;
                seed ^= seed >> 17;
                seed ^= seed << 5;
                let v = (low + seed % spread) as u8;
                [v, v, v, 255]
            })
            .collect()
    };
    let fabric = noise(215, 40);
    let sparkle = noise(30, 225);
    let white = [255_u8; 4];
    let maps = [
        TexturePixels {
            width: side,
            height: side,
            rgba: &fabric,
        },
        TexturePixels {
            width: side,
            height: side,
            rgba: &sparkle,
        },
        TexturePixels {
            width: 1,
            height: 1,
            rgba: &white,
        },
    ];
    let (width, height) = (256_u32, 192_u32);
    let start = || {
        let mut renderer = gpu::Renderer::new(0).unwrap();
        renderer.upload(&vertices, &indices, &maps, &draws).unwrap();
        renderer.environment = look;
        renderer
    };
    let mut pixels = vec![0_u8; (width * height * 4) as usize];
    let mut request = frame(&mut pixels, width, height);
    request.far_clip = 60.0;
    let moving = 9_u32;
    let place = |request: &mut Frame, number: u32| {
        request.eye = [0.0, -1.0 + number as f32 * step, 0.0];
        request.target = [0.0, 20.0, 0.0];
    };
    let picture = |renderer: &mut gpu::Renderer, request: &Frame| {
        renderer.render(request, camera(request).unwrap()).unwrap();
        // SAFETY: the frame writes into `pixels`, owned by this test.
        unsafe { std::slice::from_raw_parts(request.rgba, (width * height * 4) as usize) }.to_vec()
    };
    let mut zooming = start();
    let mut settled = start();
    place(&mut request, 0);
    for _ in 0..40 {
        picture(&mut zooming, &request);
    }
    let (mut total, mut worst) = (0.0_f32, 0.0_f32);
    for number in 1..=moving {
        place(&mut request, number);
        let shown = picture(&mut zooming, &request);
        let mut reference = Vec::new();
        for _ in 0..40 {
            reference = picture(&mut settled, &request);
        }
        let apart = difference(&shown, &reference);
        total += apart;
        worst = worst.max(apart);
    }
    (total / moving as f32, worst)
}

#[test]
#[ignore = "Explicit zooming-ghost GPU pixel check; never launches a viewer"]
fn zooming_ghost_gpu_pixels() {
    let plain = Environment {
        quality: [1.0, 1.0, 0.0, 0.0],
        finish: [0.0; 4],
        ..Environment::default()
    };
    let full = Environment {
        enabled: 1,
        sun_direction: [0.3, -0.4, 0.8, 0.0],
        sun_color: [1.5, 1.4, 1.3, 1.0],
        quality: [1.5, 1.0, 0.35, 0.9],
        lighting: [0.7, 1.0, 1.2, 1.0],
        finish: [0.45, 0.2, 0.6, 0.45],
        ..Environment::default()
    };
    for (kind, see_through) in [("solid", false), ("see-through", true)] {
        for (name, look) in [("plain", plain), ("full look", full)] {
            for step in [0.05, 0.1, 0.2] {
                let (average, worst) = zooming_ghost(step, look, see_through);
                println!("{kind} clothes, {name}, zooming {step} a frame: apart {average:.2} on average, {worst:.2} at worst");
                // See-through clothes that look solid move as cleanly as
                // solid ones (without their own depth they were about twice
                // as far off, a copy of every edge trailing behind).
                assert!(worst < 1.2, "{kind} clothes, {name} at {step}: {worst}");
            }
        }
    }
}

/// An avatar walking away over a busy floor with the camera following, as
/// walking in third person does: legs and arms swing a little sideways each
/// step. Like a Second Life outfit, each piece is one draw with its far side
/// listed after its near side (a hoodie's front behind its back, from here).
/// `see_through` draws it blended, as Second Life often does though it looks
/// solid. `speed` is scene units a frame (0.2 is a walk at 15 frames a
/// second). Returns how far the moving picture is from a settled picture of
/// the solid avatar, on average and at worst, and on average over the
/// torso's middle, where the room or the far side showing through counts.
fn walking_ghost(speed: f32, look: Environment, see_through: bool) -> (f32, f32, f32) {
    let scene = |worn: u32| {
        let (mut vertices, mut indices, mut draws) = (Vec::new(), Vec::new(), Vec::new());
        let mut joints = Vec::new();
        let mut piece = |panels: &[([[f32; 3]; 4], [f32; 4])],
                         texture: u32,
                         repeat: f32,
                         flags: u32,
                         joint: u32| {
            let first = indices.len() as u32;
            for &(corners, colour) in panels {
                panel(
                    corners,
                    [0.0, -1.0, 0.0],
                    colour,
                    &mut vertices,
                    &mut indices,
                );
                let base = vertices.len() - 4;
                for (vertex, uv) in vertices[base..].iter_mut().zip([
                    [0.0, repeat],
                    [repeat, repeat],
                    [repeat, 0.0],
                    [0.0, 0.0],
                ]) {
                    vertex.uv = uv;
                }
                joints.extend([joint; 4]);
            }
            draws.push(Draw {
                first_index: first,
                index_count: indices.len() as u32 - first,
                texture_index: texture,
                flags,
                ..Draw::BASE
            });
        };
        let ground = [
            [-30.0, -10.0, 0.0],
            [30.0, -10.0, 0.0],
            [30.0, 80.0, 0.0],
            [-30.0, 80.0, 0.0],
        ];
        piece(&[(ground, [0.95, 0.95, 0.95, 1.0])], 1, 60.0, FULLBRIGHT, 0);
        let upright = |x0: f32, x1: f32, y: f32, z0: f32, z1: f32| {
            [[x0, y, z0], [x1, y, z0], [x1, y, z1], [x0, y, z1]]
        };
        let blue = [0.35, 0.5, 0.8, 1.0];
        let inside = [0.6, 0.1, 0.1, 1.0];
        let skin = [0.8, 0.55, 0.4, 1.0];
        // The body under the clothes, then the hoodie: near side, far side.
        piece(
            &[(upright(-0.24, 0.24, 0.05, 0.0, 1.8), skin)],
            0,
            2.0,
            worn,
            1,
        );
        piece(
            &[
                (upright(-0.25, 0.25, 0.0, 0.85, 1.55), blue),
                (upright(-0.12, 0.12, 0.0, 1.55, 1.85), blue),
                (upright(-0.25, 0.25, 0.25, 0.85, 1.55), inside),
            ],
            0,
            2.0,
            worn,
            1,
        );
        piece(
            &[
                (upright(-0.22, -0.04, 0.0, 0.0, 0.9), blue),
                (upright(-0.22, -0.04, 0.2, 0.0, 0.9), inside),
            ],
            0,
            2.0,
            worn,
            2,
        );
        piece(
            &[
                (upright(0.04, 0.22, 0.0, 0.0, 0.9), blue),
                (upright(0.04, 0.22, 0.2, 0.0, 0.9), inside),
            ],
            0,
            2.0,
            worn,
            3,
        );
        piece(
            &[(upright(-0.38, -0.26, 0.0, 0.85, 1.5), blue)],
            0,
            2.0,
            worn,
            4,
        );
        piece(
            &[(upright(0.26, 0.38, 0.0, 0.85, 1.5), blue)],
            0,
            2.0,
            worn,
            5,
        );
        (vertices, indices, draws, joints)
    };
    let worn = if see_through {
        FULLBRIGHT | ALPHA_BLEND
    } else {
        FULLBRIGHT
    };
    let (vertices, indices, draws, joints) = scene(worn);
    let (solid_vertices, solid_indices, solid_draws, _) = scene(FULLBRIGHT);
    let side = 64_u32;
    let mut seed = 0x51ed_270b_u32;
    let mut noise = |low: u32, spread: u32| -> Vec<u8> {
        (0..side * side)
            .flat_map(|_| {
                seed ^= seed << 13;
                seed ^= seed >> 17;
                seed ^= seed << 5;
                let v = (low + seed % spread) as u8;
                [v, v, v, 255]
            })
            .collect()
    };
    let fabric = noise(170, 60);
    let floor = noise(150, 105);
    let maps = [
        TexturePixels {
            width: side,
            height: side,
            rgba: &fabric,
        },
        TexturePixels {
            width: side,
            height: side,
            rgba: &floor,
        },
    ];
    // Joint 0 never moves (the floor); 1 carries the body forward; the rest
    // swing about their hip or shoulder, opposite pairs in turn.
    let influences: Vec<Influence> = joints
        .iter()
        .map(|&joint| Influence {
            joints: [joint, 0, 0, 0],
            weights: if joint == 0 {
                [0.0; 4]
            } else {
                [1.0, 0.0, 0.0, 0.0]
            },
        })
        .collect();
    let pose = |number: u32| -> Vec<Bone> {
        let ahead = Mat4::from_translation(Vec3::new(0.0, number as f32 * speed, 0.0));
        let swing = (number as f32 * 0.6).sin() * 0.35;
        let about = |x: f32, z: f32, angle: f32| {
            ahead
                * Mat4::from_translation(Vec3::new(x, 0.0, z))
                * Mat4::from_rotation_y(angle)
                * Mat4::from_translation(Vec3::new(-x, 0.0, -z))
        };
        [
            Mat4::IDENTITY,
            ahead,
            about(-0.13, 0.9, swing),
            about(0.13, 0.9, -swing),
            about(-0.32, 1.5, -swing),
            about(0.32, 1.5, swing),
        ]
        .map(|transform| Bone {
            transform: transform.to_cols_array(),
        })
        .to_vec()
    };
    let (width, height) = (256_u32, 192_u32);
    let start = |solid: bool| {
        let mut renderer = gpu::Renderer::new(0).unwrap();
        if solid {
            renderer
                .upload(&solid_vertices, &solid_indices, &maps, &solid_draws)
                .unwrap();
        } else {
            renderer.upload(&vertices, &indices, &maps, &draws).unwrap();
        }
        renderer.set_skin(&influences, &pose(0)).unwrap();
        renderer.environment = look;
        renderer
    };
    let mut pixels = vec![0_u8; (width * height * 4) as usize];
    let mut request = frame(&mut pixels, width, height);
    request.far_clip = 90.0;
    request.near_clip = 0.05;
    let moving = 16_u32;
    let place = |request: &mut Frame, number: u32| {
        let walked = number as f32 * speed;
        request.eye = [0.3, walked - 2.6, 1.9];
        request.target = [0.0, walked + 2.0, 1.0];
    };
    let picture = |renderer: &mut gpu::Renderer, request: &Frame, number: u32| {
        renderer.set_skin(&[], &pose(number)).unwrap();
        renderer.render(request, camera(request).unwrap()).unwrap();
        // SAFETY: the frame writes into `pixels`, owned by this test.
        unsafe { std::slice::from_raw_parts(request.rgba, (width * height * 4) as usize) }.to_vec()
    };
    let mut walking = start(false);
    place(&mut request, 0);
    for _ in 0..40 {
        picture(&mut walking, &request, 0);
    }
    let (mut total, mut worst, mut middle) = (0.0_f32, 0.0_f32, 0.0_f32);
    for number in 1..=moving {
        place(&mut request, number);
        let shown = picture(&mut walking, &request, number);
        let mut settled = start(true);
        let mut reference = Vec::new();
        for _ in 0..40 {
            reference = picture(&mut settled, &request, number);
        }
        let apart = difference(&shown, &reference);
        total += apart;
        worst = worst.max(apart);
        // The torso's middle: where the body is in every pose.
        let matrix = camera(&request).unwrap();
        let (mut sum, mut count) = (0.0_f32, 0.0_f32);
        for z in [1.0_f32, 1.1, 1.2, 1.3, 1.4] {
            for x in [-0.15_f32, -0.05, 0.05, 0.15] {
                let point = [x, number as f32 * speed, z];
                let clip = matrix * glam::Vec4::new(point[0], point[1], point[2], 1.0);
                let px = ((clip.x / clip.w * 0.5 + 0.5) * width as f32) as usize;
                let py = ((0.5 - clip.y / clip.w * 0.5) * height as f32) as usize;
                let at =
                    (py.min(height as usize - 1) * width as usize + px.min(width as usize - 1)) * 4;
                for channel in 0..3 {
                    sum +=
                        (f32::from(shown[at + channel]) - f32::from(reference[at + channel])).abs();
                }
                count += 3.0;
            }
        }
        middle += sum / count;
    }
    (total / moving as f32, worst, middle / moving as f32)
}

#[test]
#[ignore = "Explicit walking-avatar GPU pixel check; never launches a viewer"]
fn walking_ghost_gpu_pixels() {
    let plain = Environment {
        quality: [1.0, 1.0, 0.0, 0.0],
        finish: [0.0; 4],
        ..Environment::default()
    };
    let full = Environment {
        enabled: 1,
        sun_direction: [0.3, -0.4, 0.8, 0.0],
        sun_color: [1.5, 1.4, 1.3, 1.0],
        quality: [1.5, 1.0, 0.35, 0.9],
        lighting: [0.7, 1.0, 1.2, 1.0],
        finish: [0.45, 0.2, 0.6, 0.45],
        ..Environment::default()
    };
    for (kind, see_through) in [("solid", false), ("see-through", true)] {
        for (name, look) in [("plain", plain), ("full look", full)] {
            for speed in [0.1, 0.2, 0.35] {
                let (average, worst, middle) = walking_ghost(speed, look, see_through);
                println!("{kind} avatar, {name}, walking {speed} a frame: apart {average:.2} on average, {worst:.2} at worst, body {middle:.1}");
                // Drawn see-through with no depth of its own, the far side
                // and the body under the hoodie showed through (body 88,
                // apart about 3).
                assert!(
                    middle < 3.0,
                    "{kind} avatar, {name} at {speed}: the body shows something else ({middle:.1})"
                );
                assert!(worst < 1.6, "{kind} avatar, {name} at {speed}: {worst:.2}");
            }
        }
    }
}

/// Depth of field with an avatar in focus in the middle and a busy wall far
/// behind it. Returns how much of the avatar's blue spreads onto the wall
/// right around it (0 none), how much of the wall's fine detail is left (1
/// all of it) and how much of the avatar's own detail is left.
fn focus_halo(focus: f32) -> (f32, f32, f32) {
    let (mut vertices, mut indices, mut draws) = (Vec::new(), Vec::new(), Vec::new());
    let mut flat = |corners: [[f32; 3]; 4], colour: [f32; 4], texture: u32, repeat: f32| {
        let first = indices.len() as u32;
        panel(
            corners,
            [0.0, -1.0, 0.0],
            colour,
            &mut vertices,
            &mut indices,
        );
        let base = vertices.len() - 4;
        for (vertex, uv) in vertices[base..].iter_mut().zip([
            [0.0, repeat],
            [repeat, repeat],
            [repeat, 0.0],
            [0.0, 0.0],
        ]) {
            vertex.uv = uv;
        }
        draws.push(Draw {
            first_index: first,
            index_count: 6,
            texture_index: texture,
            flags: FULLBRIGHT,
            ..Draw::BASE
        });
    };
    let at = |x0: f32, x1: f32, y: f32, z0: f32, z1: f32| {
        [[x0, y, z0], [x1, y, z0], [x1, y, z1], [x0, y, z1]]
    };
    flat(
        at(-30.0, 30.0, 25.0, -15.0, 15.0),
        [0.8, 0.8, 0.8, 1.0],
        0,
        40.0,
    );
    flat(at(-0.3, 0.3, 2.5, -0.8, 0.8), [0.2, 0.35, 1.0, 1.0], 0, 3.0);
    let side = 64_u32;
    let mut seed = 0x0bad_5eed_u32;
    let speckle: Vec<u8> = (0..side * side)
        .flat_map(|_| {
            seed ^= seed << 13;
            seed ^= seed >> 17;
            seed ^= seed << 5;
            let v = 90 + (seed % 165) as u8;
            [v, v, v, 255]
        })
        .collect();
    let maps = [TexturePixels {
        width: side,
        height: side,
        rgba: &speckle,
    }];
    let (width, height) = (256_u32, 192_u32);
    let render = |strength: f32| {
        let mut renderer = gpu::Renderer::new(0).unwrap();
        renderer.upload(&vertices, &indices, &maps, &draws).unwrap();
        renderer.environment = Environment {
            quality: [1.0, 1.0, 0.0, 0.0],
            finish: [0.0, 0.0, 0.0, strength],
            ..Environment::default()
        };
        let mut pixels = vec![0_u8; (width * height * 4) as usize];
        let mut request = frame(&mut pixels, width, height);
        request.eye = [0.0, 0.0, 0.0];
        request.target = [0.0, 10.0, 0.0];
        request.far_clip = 60.0;
        for _ in 0..30 {
            renderer
                .render(&request, camera(&request).unwrap())
                .unwrap();
        }
        pixels
    };
    let sharp = render(0.0);
    let soft = render(focus);
    let w = width as usize;
    let h = height as usize;
    let blue = |image: &[u8], x: usize, y: usize| {
        let at = (y * w + x) * 4;
        f32::from(image[at + 2]) - f32::from(image[at])
    };
    let avatar = |x: usize, y: usize| blue(&sharp, x, y) > 60.0;
    // The wall within 6 pixels of the avatar, and the avatar's inside.
    let (mut leak, mut band) = (0.0_f32, 0.0_f32);
    for y in 6..h - 6 {
        for x in 6..w - 6 {
            if avatar(x, y) {
                continue;
            }
            let near = (1..=6).any(|d| {
                avatar(x + d, y) || avatar(x - d, y) || avatar(x, y + d) || avatar(x, y - d)
            });
            if near {
                leak += blue(&soft, x, y) - blue(&sharp, x, y);
                band += 1.0;
            }
        }
    }
    let detail = |image: &[u8], inside: bool| {
        let (mut sum, mut count) = (0.0_f32, 0.0_f32);
        for y in 2..h - 2 {
            for x in 2..w - 2 {
                let all = (0..3).all(|d| avatar(x + d, y) == inside && avatar(x - d, y) == inside);
                if !all || (!inside && (x as i32 - w as i32 / 2).abs() < 40) {
                    continue;
                }
                let at = (y * w + x) * 4;
                sum += (f32::from(image[at + 1]) - f32::from(image[at + 5])).abs();
                count += 1.0;
            }
        }
        sum / count.max(1.0)
    };
    (
        leak / band.max(1.0),
        detail(&soft, false) / detail(&sharp, false),
        detail(&soft, true) / detail(&sharp, true),
    )
}

#[test]
#[ignore = "Explicit depth-of-field GPU pixel check; never launches a viewer"]
fn focus_halo_gpu_pixels() {
    for focus in [0.2, 0.45, 1.0] {
        let (leak, wall, figure) = focus_halo(focus);
        println!("focus {focus}: blue on the wall around the avatar {leak:.1}, wall detail left {wall:.2}, avatar detail left {figure:.2}");
        // The old blur spread the avatar onto the wall (29 at every
        // strength) in copies up to 5% of the picture's height away.
        assert!(
            leak < 6.0,
            "the avatar bleeds into the background: {leak:.1}"
        );
        assert!(wall < 0.6, "the background stays sharp: {wall:.2}");
        assert!(figure > 0.95, "the avatar in focus goes soft: {figure:.2}");
    }
}

/// Busy ground seen low down, as a floor around an avatar is, while the
/// camera moves forward and up by `step` scene units a frame (0.2 is about a
/// zoom at 20 frames a second). Returns how much of the settled picture's
/// fine detail the moving picture keeps, on average and at its least, and
/// how far apart they are on average.
fn floor_moving(step: f32) -> (f32, f32, f32) {
    let (mut vertices, mut indices) = (Vec::new(), Vec::new());
    panel(
        [
            [-40.0, -5.0, 0.0],
            [40.0, -5.0, 0.0],
            [40.0, 60.0, 0.0],
            [-40.0, 60.0, 0.0],
        ],
        [0.0, 0.0, 1.0],
        [1.0; 4],
        &mut vertices,
        &mut indices,
    );
    for (vertex, uv) in
        vertices
            .iter_mut()
            .zip([[0.0, 0.0], [80.0, 0.0], [80.0, 65.0], [0.0, 65.0]])
    {
        vertex.uv = uv;
    }
    let draws = [Draw {
        first_index: 0,
        index_count: 6,
        texture_index: 0,
        flags: FULLBRIGHT,
        ..Draw::BASE
    }];
    let side = 64_u32;
    let mut seed = 0x1234_5679_u32;
    let ground: Vec<u8> = (0..side * side)
        .flat_map(|_| {
            seed ^= seed << 13;
            seed ^= seed >> 17;
            seed ^= seed << 5;
            let v = 60 + (seed % 195) as u8;
            [v, v, v, 255]
        })
        .collect();
    let maps = [TexturePixels {
        width: side,
        height: side,
        rgba: &ground,
    }];
    let (width, height) = (256_u32, 192_u32);
    let start = || {
        let mut renderer = gpu::Renderer::new(0).unwrap();
        renderer.upload(&vertices, &indices, &maps, &draws).unwrap();
        renderer.environment = Environment {
            quality: [1.0, 1.0, 0.0, 0.0],
            finish: [0.0; 4],
            ..Environment::default()
        };
        renderer
    };
    let mut pixels = vec![0_u8; (width * height * 4) as usize];
    let mut request = frame(&mut pixels, width, height);
    request.far_clip = 80.0;
    request.near_clip = 0.05;
    let moving = 10_u32;
    let place = |request: &mut Frame, number: u32| {
        let t = number as f32 * step;
        request.eye = [0.0, t, 1.0 + t * 0.3];
        request.target = [0.0, t + 6.0, 0.0];
    };
    let picture = |renderer: &mut gpu::Renderer, request: &Frame| {
        renderer.render(request, camera(request).unwrap()).unwrap();
        // SAFETY: the frame writes into `pixels`, owned by this test.
        unsafe { std::slice::from_raw_parts(request.rgba, (width * height * 4) as usize) }.to_vec()
    };
    // Fine detail of the ground: the average step between neighbouring pixels.
    let detail = |rgba: &[u8]| {
        let (mut sum, mut count) = (0.0_f32, 0.0_f32);
        for y in (height / 2) as usize..height as usize - 1 {
            for x in 0..width as usize - 1 {
                let at = (y * width as usize + x) * 4;
                let here = f32::from(rgba[at + 1]);
                sum += (here - f32::from(rgba[at + 5])).abs()
                    + (here - f32::from(rgba[at + 1 + width as usize * 4])).abs();
                count += 2.0;
            }
        }
        sum / count
    };
    let mut floor = start();
    let mut settled = start();
    place(&mut request, 0);
    for _ in 0..40 {
        picture(&mut floor, &request);
    }
    let (mut kept, mut least, mut apart) = (0.0_f32, f32::MAX, 0.0_f32);
    for number in 1..=moving {
        place(&mut request, number);
        let shown = picture(&mut floor, &request);
        let mut reference = Vec::new();
        for _ in 0..40 {
            reference = picture(&mut settled, &request);
        }
        let share = detail(&shown) / detail(&reference);
        kept += share;
        least = least.min(share);
        apart += difference(&shown, &reference);
    }
    (kept / moving as f32, least, apart / moving as f32)
}

#[test]
#[ignore = "Explicit floor-moving GPU pixel check; never launches a viewer"]
fn floor_moving_gpu_pixels() {
    for step in [0.05, 0.1, 0.2] {
        let (kept, least, apart) = floor_moving(step);
        println!(
            "floor, moving {step} a frame: keeps {kept:.2} of the settled detail (least {least:.2}), apart {apart:.2}"
        );
        // Walking forward kept about 0.7 of the floor's detail before the
        // stretch was counted, with 2.3 apart at the fastest.
        assert!(
            kept > 0.85 && least > 0.75,
            "the floor softens while moving: {kept:.2}"
        );
        assert!(
            apart < 1.9,
            "the moving floor differs from the settled one: {apart:.2}"
        );
    }
}

/// Layers of lit, textured patches one behind another, like rock walls and
/// an avatar in front of them: most pixels are covered several times, the
/// farthest layer first in the scene's own order.
fn layered_scene() -> (Vec<Vertex>, Vec<u32>, Vec<Draw>, Vec<Vec<u8>>) {
    let (mut vertices, mut indices, mut draws) = (Vec::new(), Vec::new(), Vec::new());
    let side = 8u32;
    for layer in 0..4u32 {
        for patch in 0..600u32 {
            let (px, py) = ((patch % 30) as f32, (patch / 30) as f32);
            let base = vertices.len() as u32;
            let first = indices.len() as u32;
            let depth = 3.0 - layer as f32 * 0.6;
            for y in 0..=side {
                for x in 0..=side {
                    let (u, v) = (x as f32 / side as f32, y as f32 / side as f32);
                    vertices.push(Vertex {
                        position: [
                            -3.2 + (px + u) * 0.22,
                            depth + (u * 5.0 + layer as f32).sin() * 0.03,
                            -1.6 + (py + v) * 0.17,
                        ],
                        normal: [0.0, -1.0, 0.0],
                        color: [1.0; 4],
                        uv: [u, v],
                    });
                }
            }
            for y in 0..side {
                for x in 0..side {
                    let at = base + y * (side + 1) + x;
                    indices.extend([at, at + 1, at + side + 2, at, at + side + 2, at + side + 1]);
                }
            }
            draws.push(Draw {
                first_index: first,
                index_count: indices.len() as u32 - first,
                texture_index: (layer * 600 + patch) % 300,
                specular: [0.6, 0.6, 0.6, 0.5],
                ..Draw::BASE
            });
        }
    }
    let pixels: Vec<Vec<u8>> = (0..300u32)
        .map(|n| {
            (0..128 * 128)
                .flat_map(|i: u32| {
                    [
                        (i % 128) as u8 * 2,
                        (n % 256) as u8,
                        (i / 128) as u8 * 2,
                        255,
                    ]
                })
                .collect()
        })
        .collect();
    (vertices, indices, draws, pixels)
}

/// Frame time at a full-screen size, the way the main view draws: with the
/// shared table and face by face, at 100% and 150% picture size.
#[test]
#[ignore = "Explicit full-screen frame-time GPU check; never launches a viewer"]
fn full_screen_frame_time_gpu_pixels() {
    let (vertices, indices, draws, pixels) = layered_scene();
    let textures: Vec<_> = pixels
        .iter()
        .map(|rgba| TexturePixels {
            width: 128,
            height: 128,
            rgba,
        })
        .collect();
    let (width, height) = (1918_u32, 980_u32);
    for scale in [1.0, 1.5] {
        for table in [true, false] {
            let mut renderer = gpu::Renderer::new(0).unwrap();
            renderer.use_table(table);
            renderer
                .upload(&vertices, &indices, &textures, &draws)
                .unwrap();
            renderer.environment = Environment {
                enabled: 1,
                sun_direction: [0.3, -0.4, 0.8, 0.0],
                sun_color: [1.5, 1.4, 1.3, 1.0],
                ..Environment::default()
            };
            renderer.environment.quality[0] = scale;
            let mut out = vec![0_u8; (width * height * 4) as usize];
            let mut request = frame(&mut out, width, height);
            request.eye = [0.0, -2.0, 0.0];
            request.target = [0.0, 3.0, 0.0];
            request.near_clip = 0.01;
            request.far_clip = 20.0;
            let mut total = 0.0;
            for step in 0..16 {
                request.target[0] = (step as f32 * 0.2).sin() * 0.4;
                let matrix = camera(&request).unwrap();
                let start = std::time::Instant::now();
                renderer.render(&request, matrix).unwrap();
                if step >= 4 {
                    total += start.elapsed().as_secs_f64();
                }
            }
            println!(
                "full screen at {:.0}%, {}: {:.1} ms a frame",
                scale * 100.0,
                if table {
                    "shared table"
                } else {
                    "face by face"
                },
                total / 12.0 * 1000.0
            );
        }
    }
}

/// What each finishing effect of the Beautiful look costs at full screen:
/// all on, then each one off in turn.
/// Grain while the view moves: lit, textured layers with corners and contact
/// shadows, in the full look, the camera easing to a stop. Each frame is
/// compared with the settled picture from the same place; the fine,
/// pixel-to-pixel part of that difference is grain (noise that only
/// averaging over still frames hides). Returns the average grain while
/// moving and in the first frames after the stop.
fn moving_grain(change: fn(&mut Environment)) -> (f32, f32) {
    let (vertices, indices, draws, pixels) = layered_scene();
    let textures: Vec<_> = pixels
        .iter()
        .map(|rgba| TexturePixels {
            width: 128,
            height: 128,
            rgba,
        })
        .collect();
    let (width, height) = (384_u32, 256_u32);
    let mut look = Environment {
        enabled: 1,
        sun_direction: [0.3, -0.4, 0.8, 0.0],
        sun_color: [1.5, 1.4, 1.3, 1.0],
        quality: [1.0, 1.0, 0.35, 0.9],
        lighting: [0.7, 1.0, 1.2, 1.0],
        finish: [0.45, 0.2, 0.6, 0.0],
        ..Environment::default()
    };
    change(&mut look);
    let start = || {
        let mut renderer = gpu::Renderer::new(0).unwrap();
        renderer
            .upload(&vertices, &indices, &textures, &draws)
            .unwrap();
        renderer.environment = look;
        renderer
    };
    let mut out = vec![0_u8; (width * height * 4) as usize];
    let mut request = frame(&mut out, width, height);
    request.near_clip = 0.01;
    request.far_clip = 20.0;
    let (moving, still) = (30_u32, 6_u32);
    let place = |request: &mut Frame, number: u32| {
        let t = (number.min(moving) as f32 / moving as f32).min(1.0);
        let x = 0.9 * (1.0 - (1.0 - t).powi(3));
        request.eye = [x, -2.0, 0.1];
        request.target = [x * 0.5, 3.0, 0.0];
    };
    let picture = |renderer: &mut gpu::Renderer, request: &Frame| {
        renderer.render(request, camera(request).unwrap()).unwrap();
        // SAFETY: the frame writes into `out`, owned by this test.
        unsafe { std::slice::from_raw_parts(request.rgba, (width * height * 4) as usize) }
            .iter()
            .map(|&v| f32::from(v))
            .collect::<Vec<f32>>()
    };
    let mut easing = start();
    let mut settled = start();
    place(&mut request, 0);
    for _ in 0..40 {
        picture(&mut easing, &request);
    }
    let row = (width * 4) as usize;
    let (mut during, mut after) = (0.0, 0.0);
    let mut reference = Vec::new();
    for number in 1..=moving + still {
        place(&mut request, number);
        let shown = picture(&mut easing, &request);
        if number <= moving + 1 {
            for _ in 0..40 {
                reference = picture(&mut settled, &request);
            }
        }
        let error: Vec<f32> = shown.iter().zip(&reference).map(|(a, b)| a - b).collect();
        let (mut grain, mut count) = (0.0, 0.0);
        for y in 1..height as usize - 1 {
            for x in 1..width as usize - 1 {
                for channel in 0..3 {
                    let at = y * row + x * 4 + channel;
                    let around =
                        (error[at - 4] + error[at + 4] + error[at - row] + error[at + row]) * 0.25;
                    grain += (error[at] - around).abs();
                    count += 1.0;
                }
            }
        }
        if number <= moving {
            during += grain / count;
        } else {
            after += grain / count;
        }
    }
    (during / moving as f32, after / still as f32)
}

#[test]
#[ignore = "Explicit moving-grain GPU pixel check; never launches a viewer"]
fn moving_grain_gpu_pixels() {
    type Change = fn(&mut Environment);
    let cases: [(&str, Change); 5] = [
        ("full look", |_| {}),
        ("with focus", |e| e.finish[3] = 0.45),
        ("no corner shading", |e| e.lighting[1] = 0.0),
        ("no contact shadows", |e| e.quality[3] = 0.0),
        ("neither", |e| {
            e.lighting[1] = 0.0;
            e.quality[3] = 0.0;
        }),
    ];
    for (name, change) in cases {
        let (during, after) = moving_grain(change);
        println!("grain, {name}: moving {during:.2}, after the stop {after:.2}");
    }
}

#[test]
#[ignore = "Explicit full-screen effect-cost GPU check; never launches a viewer"]
fn effect_cost_frame_time_gpu_pixels() {
    let (vertices, indices, draws, pixels) = layered_scene();
    let textures: Vec<_> = pixels
        .iter()
        .map(|rgba| TexturePixels {
            width: 128,
            height: 128,
            rgba,
        })
        .collect();
    let (width, height) = (1918_u32, 980_u32);
    let beautiful = Environment {
        enabled: 1,
        sun_direction: [0.3, -0.4, 0.8, 0.0],
        sun_color: [1.5, 1.4, 1.3, 1.0],
        quality: [1.0, 1.0, 0.35, 0.9],
        lighting: [0.7, 1.0, 1.2, 1.0],
        finish: [0.45, 0.2, 0.6, 0.0],
        ..Environment::default()
    };
    type Change = fn(&mut Environment);
    let cases: [(&str, Change); 9] = [
        ("everything on", |_| {}),
        ("no smooth edges", |e| e.quality[1] = 0.0),
        ("no sharpen", |e| e.quality[2] = 0.0),
        ("no contact shadows", |e| e.quality[3] = 0.0),
        ("no corner shading", |e| e.lighting[1] = 0.0),
        ("no glow", |e| e.lighting[2] = 0.0),
        ("no reflections", |e| e.lighting[3] = 0.0),
        ("no bloom", |e| e.finish[0] = 0.0),
        ("no sun rays", |e| e.finish[2] = 0.0),
    ];
    let mut renderer = gpu::Renderer::new(0).unwrap();
    renderer
        .upload(&vertices, &indices, &textures, &draws)
        .unwrap();
    let mut out = vec![0_u8; (width * height * 4) as usize];
    let mut request = frame(&mut out, width, height);
    request.eye = [0.0, -2.0, 0.0];
    request.target = [0.0, 3.0, 0.0];
    request.near_clip = 0.01;
    request.far_clip = 20.0;
    for (name, change) in cases {
        renderer.environment = beautiful;
        change(&mut renderer.environment);
        let mut total = 0.0;
        for step in 0..24 {
            request.eye[0] = step as f32 * 0.01;
            request.target[0] = (step as f32 * 0.2).sin() * 0.4;
            let matrix = camera(&request).unwrap();
            let start = std::time::Instant::now();
            renderer.render(&request, matrix).unwrap();
            if step >= 8 {
                total += start.elapsed().as_secs_f64();
            }
        }
        println!(
            "full screen, {name}: {:.1} ms a frame",
            total / 16.0 * 1000.0
        );
        // The graphics card's own time, stage by stage, where it can tell.
        if let Some(times) = renderer.gpu_times() {
            println!(
                "  on the graphics card {:.1} ms: shadows {:.1}, reflections {:.1}, scene {:.1}, corner shading {:.1}, see-through {:.1}, finishing {:.1}",
                times[0], times[1], times[2], times[3], times[4], times[5], times[6]
            );
            let stages: f32 = times[1..].iter().sum();
            assert!((stages - times[0]).abs() <= times[0] * 0.05 + 0.05);
        }
    }
}

/// The average difference per channel between two pictures.
fn difference(left: &[u8], right: &[u8]) -> f32 {
    left.iter()
        .zip(right)
        .map(|(a, b)| f32::from(a.abs_diff(*b)))
        .sum::<f32>()
        / left.len() as f32
}

/// A busy scene: 20,000 small faces, nearly every one with a material of its
/// own, some cut out, some see-through.
fn busy_scene() -> (Vec<Vertex>, Vec<u32>, Vec<Draw>, Vec<Vec<u8>>) {
    let (mut vertices, mut indices, mut draws) = (Vec::new(), Vec::new(), Vec::new());
    let faces = 20000u32;
    for face in 0..faces {
        let (px, py) = ((face % 160) as f32, (face / 160) as f32);
        let base = vertices.len() as u32;
        let first = indices.len() as u32;
        // Rows lean back a little so faces overlap and the depth test works.
        for (x, y) in [(0.0, 0.0), (1.0, 0.0), (1.0, 1.0), (0.0, 1.0)] {
            vertices.push(Vertex {
                position: [
                    -0.8 + (px + x * 1.3) * 0.01,
                    -0.6 + (py + y * 1.3) * 0.01,
                    (py + y) * 0.004 + (face % 3) as f32 * 0.001,
                ],
                normal: [0.0, 0.0, 1.0],
                color: [1.0; 4],
                uv: [x, y],
            });
        }
        indices.extend([base, base + 1, base + 2, base, base + 2, base + 3]);
        draws.push(Draw {
            first_index: first,
            index_count: 6,
            texture_index: face % 2000,
            specular: [face as f32 / faces as f32, 0.2, 0.0, 0.0],
            flags: match face % 13 {
                0 => ALPHA_MASK,
                5 => ALPHA_BLEND,
                _ => 0,
            },
            ..Draw::BASE
        });
    }
    let pixels: Vec<Vec<u8>> = (0..2000u32)
        .map(|n| {
            (0..16u32)
                .flat_map(|texel| {
                    [
                        (n * 37 % 256) as u8,
                        (n * 11 % 256) as u8,
                        (texel * 16) as u8,
                        if texel % 3 == 0 { 40 } else { 230 },
                    ]
                })
                .collect()
        })
        .collect();
    (vertices, indices, draws, pixels)
}

/// The shared table (one binding for every material, draw lists picked on
/// the graphics card) shows the same picture as drawing face by face, with
/// shadows and reflections, and costs far less once faces have materials of
/// their own.
#[test]
#[ignore = "Explicit shared-table GPU check; never launches a viewer"]
fn shared_table_frame_time_gpu_pixels() {
    let (vertices, indices, draws, pixels) = busy_scene();
    let textures: Vec<_> = pixels
        .iter()
        .map(|rgba| TexturePixels {
            width: 4,
            height: 4,
            rgba,
        })
        .collect();
    let (width, height) = (768, 432);
    let mut results = Vec::new();
    for table in [true, false] {
        let mut renderer = gpu::Renderer::new(0).unwrap();
        if renderer.use_table(table) != table {
            println!("shared table: not offered by this graphics card");
            return;
        }
        renderer
            .upload(&vertices, &indices, &textures, &draws)
            .unwrap();
        renderer.environment = Environment {
            enabled: 1,
            sun_direction: [0.3, 0.2, 0.9, 0.0],
            ..Environment::default()
        };
        let mut out = vec![0_u8; (width * height * 4) as usize];
        let mut request = frame(&mut out, width, height);
        request.eye = [0.0, -1.0, 0.8];
        request.target = [0.0, 0.0, 0.0];
        request.near_clip = 0.003;
        request.far_clip = 16.0;
        let matrix = camera(&request).unwrap();
        for _ in 0..4 {
            renderer.render(&request, matrix).unwrap();
        }
        let start = std::time::Instant::now();
        for _ in 0..10 {
            renderer.render(&request, matrix).unwrap();
        }
        let each = start.elapsed().as_secs_f64() * 100.0;
        println!(
            "20,000 materials, {}: {each:.1} ms a frame",
            if table {
                "shared table"
            } else {
                "face by face"
            }
        );
        results.push((out, each));
    }
    let apart = difference(&results[0].0, &results[1].0);
    println!("shared table against face by face: {apart:.3} apart");
    assert!(
        apart < 0.5,
        "The shared table drew a different picture: {apart}"
    );
    assert!(
        results[0].0.iter().any(|&value| value > 40),
        "The busy scene drew nothing"
    );
    assert!(
        results[0].1 * 2.0 < results[1].1,
        "The shared table was not faster: {:.1} ms against {:.1} ms",
        results[0].1,
        results[1].1
    );
}

#[test]
#[ignore = "Explicit standalone GPU texture swap check"]
fn replaced_textures_gpu_pixels() {
    let mut error = [0_u8; 2048];
    let mut handle = 0;
    assert_eq!(
        unsafe { aelo_renderer_create(0, &mut handle, error.as_mut_ptr(), error.len()) },
        0,
        "{}",
        String::from_utf8_lossy(&error)
    );
    struct Cleanup(u64);
    impl Drop for Cleanup {
        fn drop(&mut self) {
            aelo_renderer_destroy(self.0);
        }
    }
    let _cleanup = Cleanup(handle);
    println!("compressed textures: {}", aelo_renderer_compresses_textures(handle));
    let (mut vertices, indices) = triangle();
    for vertex in &mut vertices {
        vertex.color = [1.0; 4];
        vertex.uv = [0.5, 0.5];
    }
    // 8x8: whole blocks, so it goes to the card compressed where it can.
    let solid = |r: u8, g: u8, b: u8| -> Vec<u8> { (0..64).flat_map(|_| [r, g, b, 255]).collect() };
    let red = solid(255, 0, 0);
    let texture = Texture { width: 8, height: 8, rgba: red.as_ptr(), rgba_size: red.len() };
    let draw = Draw { first_index: 0, index_count: 3, texture_index: 0, flags: FULLBRIGHT, ..Draw::BASE };
    let scene = Scene {
        struct_size: size_of::<Scene>() as u32,
        abi_version: ABI,
        vertices: vertices.as_ptr(),
        vertex_count: vertices.len(),
        indices: indices.as_ptr(),
        index_count: indices.len(),
        textures: &texture,
        texture_count: 1,
        draws: &draw,
        draw_count: 1,
    };
    let mut pixels = vec![0; 129 * 97 * 4];
    let request = frame(&mut pixels, 129, 97);
    let center = (48 * 129 + 64) * 4;
    assert_eq!(
        unsafe { aelo_renderer_upload(handle, &scene, error.as_mut_ptr(), error.len()) },
        0,
        "{}",
        String::from_utf8_lossy(&error)
    );
    assert_eq!(unsafe { aelo_renderer_render(handle, &request, error.as_mut_ptr(), error.len()) }, 0);
    assert!(pixels[center] > 240 && pixels[center + 2] < 15, "red first: {:?}", &pixels[center..center + 4]);
    // A sharper copy arrives: only that texture changes.
    let blue = solid(0, 0, 255);
    let sharper = Texture { width: 8, height: 8, rgba: blue.as_ptr(), rgba_size: blue.len() };
    let slot = 0_u32;
    assert_eq!(
        unsafe {
            aelo_renderer_replace_textures(handle, &slot, &sharper, 1, 1, error.as_mut_ptr(), error.len())
        },
        0,
        "{}",
        String::from_utf8_lossy(&error)
    );
    assert_eq!(unsafe { aelo_renderer_render(handle, &request, error.as_mut_ptr(), error.len()) }, 0);
    assert!(pixels[center] < 15 && pixels[center + 2] > 240, "blue after: {:?}", &pixels[center..center + 4]);
    // A caller whose scene changed meanwhile is turned away; the slot must exist.
    assert_ne!(
        unsafe { aelo_renderer_replace_textures(handle, &slot, &sharper, 1, 2, error.as_mut_ptr(), error.len()) },
        0
    );
    let outside = 5_u32;
    assert_ne!(
        unsafe { aelo_renderer_replace_textures(handle, &outside, &sharper, 1, 1, error.as_mut_ptr(), error.len()) },
        0
    );

    // A pending wearable can be switched off without rebuilding the
    // scene. Replacing a detail map must not retire the base colour hint.
    let mut env = Environment { enabled: 1, ..Environment::default() };
    env.quality[1] = 0.0; // No temporal history between test images.
    let pixels_one = [250_u8, 16, 16, 255];
    let one = Texture { width: 1, height: 1, rgba: pixels_one.as_ptr(), rgba_size: pixels_one.len() };
    let maps = [texture, sharper];
    let garment = Draw { flags: FULLBRIGHT | BAKE_PENDING, specular_texture: 1, ..draw };
    let wearing = Scene { textures: maps.as_ptr(), texture_count: 2, draws: &garment, ..scene };
    assert_eq!(unsafe { aelo_renderer_upload(handle, &wearing, error.as_mut_ptr(), error.len()) }, 0);
    for mode in [1.0, 0.0, 2.0] {
        env.parameters[3] = mode;
        assert_eq!(unsafe { world::aelo_renderer_set_environment(handle, &env, error.as_mut_ptr(), error.len()) }, 0);
        assert_eq!(unsafe { aelo_renderer_render(handle, &request, error.as_mut_ptr(), error.len()) }, 0);
        assert_eq!(pixels[center] < pixels[center + 2], mode > 0.0);
    }
    assert_eq!(unsafe { aelo_renderer_replace_textures(handle, &outside, &one, 1, 2, error.as_mut_ptr(), error.len()) }, 0);
    assert_eq!(unsafe { aelo_renderer_render(handle, &request, error.as_mut_ptr(), error.len()) }, 0);
    assert!(pixels[center] < pixels[center + 2]);
    // A genuine 1x1 colour is enough to retire the weave immediately.
    assert_eq!(unsafe { aelo_renderer_replace_textures(handle, &slot, &one, 1, 2, error.as_mut_ptr(), error.len()) }, 0);
    assert_eq!(unsafe { aelo_renderer_render(handle, &request, error.as_mut_ptr(), error.len()) }, 0);
    assert!(pixels[center] > pixels[center + 2]);
}
