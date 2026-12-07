// SPDX-License-Identifier: LGPL-2.1-only
//! Handing the finished picture to OpenGL without a trip through the CPU
//! (Windows, Vulkan only). The picture is copied into an image whose memory
//! OpenGL can import, and a semaphore tells OpenGL when that copy is done.
//! Elsewhere, or when the driver cannot share, callers keep the readback path.

use crate::Failure;

/// Status for "this computer cannot share the picture"; callers fall back.
pub const UNSUPPORTED: i32 = 5;

fn unsupported(message: &str) -> Failure {
    (UNSUPPORTED, message.into())
}

/// What OpenGL needs to import the shared picture. The handles are new
/// Windows handles owned by the caller, who closes them after importing.
#[derive(Clone, Copy, Debug, Default)]
pub struct Handles {
    pub memory: usize,
    pub memory_size: u64,
    pub ready: usize,
    /// OpenGL signals this once it has finished reading a frame.
    pub read: usize,
    pub device_uuid: [u8; 16],
}

#[cfg(windows)]
mod imp {
    use super::{unsupported, Handles};
    use crate::Result;
    use ash::{khr, vk};
    use wgpu::hal::api::Vulkan;

    /// The device extension sharing needs beyond what wgpu turns on itself.
    pub fn extra_extension() -> &'static std::ffi::CStr {
        khr::external_semaphore_win32::NAME
    }

    pub struct Share {
        pub texture: wgpu::Texture,
        pub width: u32,
        pub height: u32,
        pub semaphore: vk::Semaphore,
        /// Signalled by OpenGL when it has read a frame; waited on before
        /// the next frame overwrites the picture.
        pub read: vk::Semaphore,
        device: ash::Device,
    }

    impl Drop for Share {
        fn drop(&mut self) {
            // SAFETY: the renderer waits for the queue before dropping a share,
            // so no submission still signals or waits on these semaphores.
            unsafe {
                self.device.destroy_semaphore(self.semaphore, None);
                self.device.destroy_semaphore(self.read, None);
            }
        }
    }

    fn failed(error: vk::Result) -> crate::Failure {
        crate::gpu_error(format!("Could not share the picture: {error}"))
    }

    pub fn create(device: &wgpu::Device, width: u32, height: u32) -> Result<(Share, Handles)> {
        // SAFETY: the hal device is only used while this guard is held.
        let hal = unsafe { device.as_hal::<Vulkan>() }
            .ok_or_else(|| unsupported("Sharing the picture needs the Vulkan backend"))?;
        let enabled = hal.enabled_device_extensions();
        if !enabled.contains(&khr::external_memory_win32::NAME)
            || !enabled.contains(&khr::external_semaphore_win32::NAME)
        {
            return Err(unsupported(
                "This graphics driver cannot share pictures with OpenGL",
            ));
        }
        let raw = hal.raw_device().clone();
        let instance = hal.shared_instance().raw_instance().clone();
        let physical = hal.raw_physical_device();

        let mut external = vk::ExternalMemoryImageCreateInfo::default()
            .handle_types(vk::ExternalMemoryHandleTypeFlags::OPAQUE_WIN32);
        let image_info = vk::ImageCreateInfo::default()
            .image_type(vk::ImageType::TYPE_2D)
            .format(vk::Format::R8G8B8A8_UNORM)
            .extent(vk::Extent3D {
                width,
                height,
                depth: 1,
            })
            .mip_levels(1)
            .array_layers(1)
            .samples(vk::SampleCountFlags::TYPE_1)
            .tiling(vk::ImageTiling::OPTIMAL)
            .usage(
                vk::ImageUsageFlags::TRANSFER_DST
                    | vk::ImageUsageFlags::TRANSFER_SRC
                    | vk::ImageUsageFlags::SAMPLED
                    | vk::ImageUsageFlags::COLOR_ATTACHMENT,
            )
            .sharing_mode(vk::SharingMode::EXCLUSIVE)
            .initial_layout(vk::ImageLayout::UNDEFINED)
            .push_next(&mut external);
        // SAFETY: valid create info on a live device.
        let image = unsafe { raw.create_image(&image_info, None) }.map_err(failed)?;
        // From here on, anything that fails releases what was made so far.
        let mut memory = vk::DeviceMemory::null();
        let mut semaphore = vk::Semaphore::null();
        let mut read_semaphore = vk::Semaphore::null();
        let cleanup = |memory: vk::DeviceMemory, semaphores: [vk::Semaphore; 2]| {
            // SAFETY: none of these were handed out or used by a submission.
            unsafe {
                for semaphore in semaphores {
                    if semaphore != vk::Semaphore::null() {
                        raw.destroy_semaphore(semaphore, None);
                    }
                }
                raw.destroy_image(image, None);
                if memory != vk::DeviceMemory::null() {
                    raw.free_memory(memory, None);
                }
            }
        };
        let result = (|| -> std::result::Result<Handles, crate::Failure> {
            // SAFETY: the image was created on this device.
            let needs = unsafe { raw.get_image_memory_requirements(image) };
            // SAFETY: the physical device belongs to this instance.
            let kinds = unsafe { instance.get_physical_device_memory_properties(physical) };
            let kind = (0..kinds.memory_type_count)
                .find(|&index| {
                    needs.memory_type_bits & (1 << index) != 0
                        && kinds.memory_types[index as usize]
                            .property_flags
                            .contains(vk::MemoryPropertyFlags::DEVICE_LOCAL)
                })
                .ok_or_else(|| unsupported("No graphics memory can hold a shared picture"))?;
            let mut export = vk::ExportMemoryAllocateInfo::default()
                .handle_types(vk::ExternalMemoryHandleTypeFlags::OPAQUE_WIN32);
            let mut dedicated = vk::MemoryDedicatedAllocateInfo::default().image(image);
            let allocate = vk::MemoryAllocateInfo::default()
                .allocation_size(needs.size)
                .memory_type_index(kind)
                .push_next(&mut export)
                .push_next(&mut dedicated);
            // SAFETY: valid allocation info for this device.
            memory = unsafe { raw.allocate_memory(&allocate, None) }.map_err(failed)?;
            // SAFETY: the memory was sized and typed for this image.
            unsafe { raw.bind_image_memory(image, memory, 0) }.map_err(failed)?;
            let memory_win32 = khr::external_memory_win32::Device::new(&instance, &raw);
            // SAFETY: the memory was allocated as exportable to Windows handles.
            let memory_handle = unsafe {
                memory_win32.get_memory_win32_handle(
                    &vk::MemoryGetWin32HandleInfoKHR::default()
                        .memory(memory)
                        .handle_type(vk::ExternalMemoryHandleTypeFlags::OPAQUE_WIN32),
                )
            }
            .map_err(failed)?;

            let exportable = || {
                let mut export_semaphore = vk::ExportSemaphoreCreateInfo::default()
                    .handle_types(vk::ExternalSemaphoreHandleTypeFlags::OPAQUE_WIN32);
                // SAFETY: valid create info on a live device.
                unsafe {
                    raw.create_semaphore(
                        &vk::SemaphoreCreateInfo::default().push_next(&mut export_semaphore),
                        None,
                    )
                }
                .map_err(failed)
            };
            semaphore = exportable()?;
            read_semaphore = exportable()?;
            let semaphore_win32 = khr::external_semaphore_win32::Device::new(&instance, &raw);
            let export = |semaphore: vk::Semaphore| {
                // SAFETY: the semaphore was created as exportable to Windows handles.
                unsafe {
                    semaphore_win32.get_semaphore_win32_handle(
                        &vk::SemaphoreGetWin32HandleInfoKHR::default()
                            .semaphore(semaphore)
                            .handle_type(vk::ExternalSemaphoreHandleTypeFlags::OPAQUE_WIN32),
                    )
                }
                .map_err(failed)
            };
            let ready = export(semaphore)?;
            let read = export(read_semaphore)?;

            // OpenGL must be on the same graphics card; it compares this id.
            let mut ids = vk::PhysicalDeviceIDProperties::default();
            let mut properties = vk::PhysicalDeviceProperties2::default().push_next(&mut ids);
            // SAFETY: the physical device belongs to this instance.
            unsafe { instance.get_physical_device_properties2(physical, &mut properties) };
            Ok(Handles {
                memory: memory_handle as usize,
                memory_size: needs.size,
                ready: ready as usize,
                read: read as usize,
                device_uuid: ids.device_uuid,
            })
        })();
        let handles = match result {
            Ok(handles) => handles,
            Err(error) => {
                cleanup(memory, [semaphore, read_semaphore]);
                return Err(error);
            }
        };
        let hal_descriptor = wgpu::hal::TextureDescriptor {
            label: Some("Aelo shared picture"),
            size: wgpu::Extent3d {
                width,
                height,
                depth_or_array_layers: 1,
            },
            mip_level_count: 1,
            sample_count: 1,
            dimension: wgpu::TextureDimension::D2,
            format: wgpu::TextureFormat::Rgba8Unorm,
            usage: wgpu::TextureUses::COPY_DST
                | wgpu::TextureUses::COPY_SRC
                | wgpu::TextureUses::RESOURCE
                | wgpu::TextureUses::COLOR_TARGET,
            memory_flags: wgpu::hal::MemoryFlags::empty(),
            view_formats: Vec::new(),
        };
        // SAFETY: the image and its dedicated memory are handed to wgpu-hal,
        // which frees both when the texture goes.
        let hal_texture = unsafe {
            hal.texture_from_raw(
                image,
                &hal_descriptor,
                None,
                wgpu::hal::vulkan::TextureMemory::Dedicated(memory),
            )
        };
        drop(hal);
        // SAFETY: the texture is initialized as described and unused so far.
        let texture = unsafe {
            device.create_texture_from_hal::<Vulkan>(
                hal_texture,
                &wgpu::TextureDescriptor {
                    label: Some("Aelo shared picture"),
                    size: wgpu::Extent3d {
                        width,
                        height,
                        depth_or_array_layers: 1,
                    },
                    mip_level_count: 1,
                    sample_count: 1,
                    dimension: wgpu::TextureDimension::D2,
                    format: wgpu::TextureFormat::Rgba8Unorm,
                    usage: wgpu::TextureUsages::COPY_DST
                        | wgpu::TextureUsages::COPY_SRC
                        | wgpu::TextureUsages::TEXTURE_BINDING
                        | wgpu::TextureUsages::RENDER_ATTACHMENT,
                    view_formats: &[],
                },
                wgpu::TextureUses::UNINITIALIZED,
            )
        };
        Ok((
            Share {
                texture,
                width,
                height,
                semaphore,
                read: read_semaphore,
                device: raw,
            },
            handles,
        ))
    }

    /// The next submission signals the share's semaphore once it is done.
    pub fn signal_on_next_submit(queue: &wgpu::Queue, share: &Share) {
        // SAFETY: the semaphore belongs to this queue's device.
        if let Some(hal) = unsafe { queue.as_hal::<Vulkan>() } {
            hal.add_signal_semaphore(share.semaphore, None);
        }
    }

    /// The next submission waits, before its copies, until OpenGL has
    /// signalled that it finished reading the last frame.
    pub fn wait_on_next_submit(queue: &wgpu::Queue, share: &Share) {
        // SAFETY: the semaphore belongs to this queue's device.
        if let Some(hal) = unsafe { queue.as_hal::<Vulkan>() } {
            hal.add_wait_semaphore(share.read, None, vk::PipelineStageFlags::TRANSFER);
        }
    }
}

#[cfg(not(windows))]
mod imp {
    use super::{unsupported, Handles};
    use crate::Result;

    pub struct Share {
        pub texture: wgpu::Texture,
        pub width: u32,
        pub height: u32,
    }

    pub fn create(_: &wgpu::Device, _: u32, _: u32) -> Result<(Share, Handles)> {
        Err(unsupported(
            "Sharing the picture with OpenGL is Windows-only for now",
        ))
    }

    pub fn signal_on_next_submit(_: &wgpu::Queue, _: &Share) {}

    pub fn wait_on_next_submit(_: &wgpu::Queue, _: &Share) {}
}

pub use imp::*;
