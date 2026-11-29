// SPDX-License-Identifier: LGPL-2.1-only
#pragma once

#include "llrprigmodel.h"

#include <atomic>
#include <functional>
#include <string>

namespace RPRigPreview
{
using LoadDone = std::function<void(ImportedModel)>;

// Reads a .dae, .gltf or .glb with the same loaders Upload Model uses, so the
// preview shows exactly what an upload would. Runs on its own thread and calls
// `done` on the main thread. False when it can't start (then `done` is never
// called), for example before your avatar exists.
bool loadWithUploader(const std::string& path, const Rig& standard, LoadDone done);

// A Wavefront .obj: geometry only. OBJ holds no bones or weights, so the
// result is static and is pinned to a bone with pinToBone(). Worker-thread safe.
ImportedModel importObj(const std::string& path, const std::atomic_bool& cancelled);

// The file's kind from its name: "DAE", "GLB", "glTF", "OBJ", or empty.
std::string formatOf(const std::string& path);
}
