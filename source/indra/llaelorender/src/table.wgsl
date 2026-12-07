// SPDX-License-Identifier: LGPL-2.1-only
// The shared table: every material and map of the scene, bound once. Each
// draw names its material by its instance number, so thousands of faces go
// out in a handful of draw calls. Swapped into scene.wgsl for its
// one-face-at-a-time block.
struct Listed { values: Material, maps: vec4<u32> }
@group(1) @binding(0) var surface_maps: binding_array<texture_2d<f32>>;
@group(1) @binding(1) var surface_sampler: sampler;
@group(1) @binding(2) var<storage, read> listed: array<Listed>;
var<private> material: Material;
// Base, normal, specular and emissive map of the face being drawn.
var<private> maps: vec4<u32>;
fn use_slot(slot: u32) {
    material = listed[slot].values;
    maps = listed[slot].maps;
}
fn base_map(uv: vec2<f32>, bias: f32) -> vec4<f32> { return textureSampleBias(surface_maps[maps.x], surface_sampler, uv, bias); }
fn bump_map(uv: vec2<f32>) -> vec4<f32> { return textureSample(surface_maps[maps.y], surface_sampler, uv); }
fn shine_map(uv: vec2<f32>) -> vec4<f32> { return textureSample(surface_maps[maps.z], surface_sampler, uv); }
fn glow_map(uv: vec2<f32>, bias: f32) -> vec4<f32> { return textureSampleBias(surface_maps[maps.w], surface_sampler, uv, bias); }
// Particles are drawn only with the one-face-at-a-time pipelines.
fn particle_map(uv: vec2<f32>) -> vec4<f32> { return vec4<f32>(1.0); }
