/* SPDX-License-Identifier: LGPL-2.1-only */
#ifndef AELO_RENDERER_H
#define AELO_RENDERER_H
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define AELO_RENDERER_ABI 15u
/* ABI 15: aelo_renderer_replace_textures swaps sharper textures into the scene
 * on show; aelo_renderer_compresses_textures. */
/* ABI 12: AeloRenderEnvironment.projectors (the picture a projector throws)
 * and waves (water ripples that follow the wind), and aelo_renderer_set_particles. */
/* ABI 11: AeloRenderDraw.animation, Second Life texture animation played by
 * the renderer, and AeloRenderEnvironment.spots for projector lights. */
/* ABI 10: the shared picture's read semaphore and AELO_RENDERER_AFTER_READ, so
 * neither OpenGL nor Rust waits on the CPU for the other. */
/* ABI 9: aelo_renderer_stage and aelo_renderer_swap load a new scene while
 * frames keep drawing the old one. */
/* ABI 8: sized for a whole region in the main view, not a small preview. */
#define AELO_RENDERER_MAX_VERTICES 16000000u
#define AELO_RENDERER_MAX_INDICES 48000000u
#define AELO_RENDERER_MAX_EXTENT 8192u
#define AELO_RENDERER_MAX_TEXTURES 8192u
#define AELO_RENDERER_MAX_DRAWS 65536u
#define AELO_RENDERER_MAX_TEXTURE_EXTENT 2048u
#define AELO_RENDERER_MAX_TEXTURE_BYTES (3ull * 1024u * 1024u * 1024u)
#define AELO_RENDERER_NO_TEXTURE UINT32_MAX
#define AELO_RENDERER_FULLBRIGHT 1u
#define AELO_RENDERER_ALPHA_BLEND 2u
#define AELO_RENDERER_ALPHA_MASK 4u
#define AELO_RENDERER_WATER 8u
/* ABI 4: PBR (glTF metallic-roughness) shading; ignore texture alpha. */
#define AELO_RENDERER_PBR 16u
#define AELO_RENDERER_OPAQUE 32u
/* ABI 7: legacy emissive-mask alpha mode: texture alpha marks the parts shown
 * at full brightness. Used with AELO_RENDERER_OPAQUE. */
#define AELO_RENDERER_EMISSIVE_MASK 64u
/* ABI 7: terrain. The base, normal, specular and emissive slots hold four ground
 * textures, blended by the vertex colour's four channels as weights. Not with
 * blend, mask, water or PBR. */
#define AELO_RENDERER_TERRAIN 128u
/* Main-view wearable base colour awaiting its first pixels. Any replacement
 * of that slot clears this hint, irrespective of the real image size. */
#define AELO_RENDERER_BAKE_PENDING 256u
#define AELO_RENDERER_MAX_BONES 16384u
#define AELO_RENDERER_MAX_LIGHTS 8
/* ABI 7 frame flag: rows come out bottom row first, ready for an OpenGL texture. */
#define AELO_RENDERER_BOTTOM_FIRST 1u
/* ABI 8 frame flag: draw into the picture made by aelo_renderer_share instead
 * of copying pixels out; rgba may be null. The frame fills the shared picture's
 * top-left corner, top row first (row zero is OpenGL's t = 0). */
#define AELO_RENDERER_TO_SHARE 2u
/* ABI 10 frame flag, with TO_SHARE: OpenGL signalled the share's read semaphore
 * after its last read. The GPU waits on it before overwriting the picture. */
#define AELO_RENDERER_AFTER_READ 4u

typedef struct AeloRenderVertex {
    float position[3];
    float normal[3];
    float color[4];
    float uv[2];
} AeloRenderVertex;

typedef struct AeloRenderTexture {
    uint32_t width, height;
    const uint8_t* rgba;
    size_t rgba_size;
} AeloRenderTexture;

typedef struct AeloRenderDraw {
    uint32_t first_index, index_count, texture_index, flags;
    /* Optional maps, AELO_RENDERER_NO_TEXTURE when absent. Specular holds the
     * legacy specular map, or the glTF occlusion-roughness-metal map with PBR. */
    uint32_t normal_texture, specular_texture, emissive_texture, reserved;
    /* Legacy: specular colour (sRGB) and glossiness, all [0,1]. */
    float specular[4];
    /* Metallic, roughness, environment reflection, alpha cutoff (0 = 0.5), [0,1]. */
    float surface[4];
    /* Emissive colour (linear, [0,16]), then Second Life glow [0,1]. */
    float emissive[4];
    /* ABI 7: where the normal, specular/ORM and emissive maps sit relative to
     * the base UV, as 2x3 affines {a, b, c, d, e, f}: u' = a*u + c*v + e,
     * v' = b*u + d*v + f. All zeros means "same as the base UV". */
    float detail_uv[18];
    /* ABI 11: texture animation of the base texture. All zeros means none.
     * {mode (LLTextureAnim bits: 1 on, 2 loop, 4 reverse, 8 ping-pong,
     * 16 smooth, 32 rotate, 64 scale), frames across, frames down, start,
     * length, rate, then the face's own rotation, repeats s and t, offsets s
     * and t, spare}. The vertex UVs are the face's raw ones. */
    float animation[12];
} AeloRenderDraw;

/* A draw with no maps: plain base texture, no shine or glow. */
static inline AeloRenderDraw aelo_renderer_draw(uint32_t first_index, uint32_t index_count, uint32_t texture_index, uint32_t flags)
{
    AeloRenderDraw draw;
    int i;
    draw.first_index = first_index; draw.index_count = index_count;
    draw.texture_index = texture_index; draw.flags = flags;
    draw.normal_texture = AELO_RENDERER_NO_TEXTURE; draw.specular_texture = AELO_RENDERER_NO_TEXTURE;
    draw.emissive_texture = AELO_RENDERER_NO_TEXTURE; draw.reserved = 0;
    for (i = 0; i < 4; ++i) { draw.specular[i] = 0.f; draw.surface[i] = 0.f; draw.emissive[i] = 0.f; }
    draw.surface[1] = 1.f; /* fully rough unless a material says otherwise */
    for (i = 0; i < 18; ++i) draw.detail_uv[i] = (i % 6 == 0 || i % 6 == 3) ? 1.f : 0.f;
    for (i = 0; i < 12; ++i) draw.animation[i] = 0.f;
    return draw;
}

typedef struct AeloRenderScene {
    uint32_t struct_size;
    uint32_t abi_version;
    const AeloRenderVertex* vertices;
    size_t vertex_count;
    const uint32_t* indices;
    size_t index_count;
    const AeloRenderTexture* textures;
    size_t texture_count;
    const AeloRenderDraw* draws;
    size_t draw_count;
} AeloRenderScene;

typedef struct AeloRenderFrame {
    uint32_t struct_size;
    uint32_t abi_version;
    uint32_t width;
    uint32_t height;
    float eye[3];
    float target[3];
    float up[3];
    float fov_y_radians;
    float near_clip;
    float far_clip;
    float background[4];
    /* AELO_RENDERER_BOTTOM_FIRST and/or AELO_RENDERER_TO_SHARE; reserved must be 0. */
    uint32_t flags, reserved;
    uint8_t* rgba;
    size_t rgba_capacity;
} AeloRenderFrame;

/* ABI 8: a picture shared with OpenGL (Windows, Vulkan). In: width and height,
 * at least the size of later TO_SHARE frames. Out: OPAQUE_WIN32 handles to the image's
 * memory (RGBA8, one level, dedicated) and to a semaphore signalled once per
 * shared frame; the caller imports them (GL_EXT_memory_object_win32,
 * GL_EXT_semaphore_win32), waits on the semaphore once per frame, then closes
 * both handles. device_uuid must match OpenGL's GL_DEVICE_UUID_EXT. */
typedef struct AeloRenderShare {
    uint32_t struct_size;
    uint32_t abi_version;
    uint32_t width;
    uint32_t height;
    void* memory;
    uint64_t memory_size;
    void* ready;
    /* ABI 10: OpenGL signals this after reading a frame (import it too). */
    void* read;
    uint8_t device_uuid[16];
} AeloRenderShare;

/* Column-major affine matrices in the same coordinate frame as the scene.
 * Zero weights leave a vertex static. Other weights are normalized in Rust. */
typedef struct AeloRenderInfluence { uint32_t joints[4]; float weights[4]; } AeloRenderInfluence;
typedef struct AeloRenderBone { float transform[16]; } AeloRenderBone;
typedef struct AeloRenderSkin {
    uint32_t struct_size, abi_version;
    const AeloRenderInfluence* influences;
    size_t influence_count;
    const AeloRenderBone* bones;
    size_t bone_count;
} AeloRenderSkin;
/* ABI 12: a particle for one frame (smoke, sparkles, rain). Scene units, like
 * the vertices. size: width and height. direction: all zeros to face the
 * camera upright, else the particle's top points along it (Second Life's
 * follow velocity). colour is sRGB with alpha, glow [0,1]. texture: a scene
 * texture or AELO_RENDERER_NO_TEXTURE for a soft round dot. */
#define AELO_RENDERER_MAX_PARTICLES 16384u
#define AELO_RENDERER_PARTICLE_ADDITIVE 1u /* adds light (fire, sparkles) */
#define AELO_RENDERER_PARTICLE_EMISSIVE 2u /* its own colours, not lit */
typedef struct AeloRenderParticle {
    float position[3];
    float glow;
    float size[2];
    uint32_t texture, flags;
    float color[4];
    float direction[3];
    uint32_t reserved;
} AeloRenderParticle;
/* ABI 13: a particle ribbon for one frame: a strip from an earlier point (the
 * particle before it, or its source) to this particle. ends: this end, then
 * the earlier end. across: half the strip's width at each end, as a vector.
 * colors and glows: each end's, blended along the strip. The picture runs
 * from the earlier end (left) to this end (right). texture and flags as for
 * particles. */
typedef struct AeloRenderRibbon {
    float ends[2][3];
    float across[2][3];
    float colors[2][4];
    float glows[2];
    uint32_t texture, flags;
} AeloRenderRibbon;

/* ABI 14 environment option: no sun shadows (Shadows set to none). */
#define AELO_RENDERER_ENVIRONMENT_NO_SHADOWS 1u
typedef struct AeloRenderEnvironment {
    /* options (ABI 14): AELO_RENDERER_ENVIRONMENT_NO_SHADOWS; other bits 0. */
    uint32_t struct_size, abi_version, enabled, options;
    float sun_direction[4], sun_color[4], ambient[4];
    float sky_color[4], horizon_color[4], fog_color_density[4], water_color[4];
    /* time in seconds, cloud coverage [0,1], world units per metre, pending bake mode (0 off, 1 still, 2 scan) */
    float parameters[4];
    /* ABI 4: nearby local lights. Each: position xyz and radius in scene units,
     * then linear colour rgb [0,32] and falloff [0,16]. */
    uint32_t light_count, light_reserved[3];
    float lights[AELO_RENDERER_MAX_LIGHTS][8];
    /* ABI 5: the viewer's own look, so the preview matches the main view.
     * Applied in every capture mode, even when `enabled` is 0.
     * tone: user exposure [0.1,8], exposure min and max [0.05,16] (equal
     *       values fix it), metering coefficient [0.01,4].
     * curve: tone curve (0 PBR Neutral, 1 ACES Hill), curve mix [0,1],
     *        colour of the code on waiting skin (0xRRGGBB as a whole number,
     *        0 for the usual green), vibrance [-1,1].
     * grade: strength [0,1], contrast [0.5,2], saturation [0,2.5],
     *        warmth [-1,1]. Strength 0 skips the grade.
     * levels: black [0,0.4], white [0.5,1], gamma [0.5,2], fade [0,1]. */
    float tone[4], curve[4], grade[4], levels[4];
    /* ABI 6: preview picture options, applied in every capture mode.
     * quality: render scale [0.5,2], smooth edges 0/1, sharpen [0,1],
     *          contact shadows [0,1].
     * lighting: shadow softness [0,1], corner shading [0,1.5], glow [0,2],
     *           reflections 0/1.
     * finish: bloom [0,1], vignette [0,1], sun rays [0,1] (ABI 8),
     * depth of field [0,1] (ABI 8). */
    float quality[4], lighting[4], finish[4];
    /* ABI 11: projector lights. For each light: the way it points (unit
     * xyz), then the cosine of half its cone (0,1]; all zeros for a lamp that
     * shines all around. */
    float spots[AELO_RENDERER_MAX_LIGHTS][4];
    /* ABI 12: for each projector light, its up direction (unit xyz, the
     * picture's top), then its ambiance [0,1] (light thrown evenly, without
     * facing it). projector_textures names the picture it throws (a scene
     * texture), AELO_RENDERER_NO_TEXTURE for a plain cone. */
    float projectors[AELO_RENDERER_MAX_LIGHTS][4];
    uint32_t projector_textures[AELO_RENDERER_MAX_LIGHTS];
    /* ABI 12: water. waves: two wind directions the ripples travel (xy each,
     * their length sets the speed; zeros for the usual wind). ripples: ripple
     * strength [0,4], then three reserved zeros. */
    float waves[4], ripples[4];
} AeloRenderEnvironment;

/* Status: 0 success; 1 invalid input; 2 GPU failure; 3 invalid handle;
 * 4 memory/context budget; 5 sharing unsupported here (use readback);
 * 255 contained Rust panic.
 * Backend: 0 native automatic, 1 Vulkan, 2 DirectX 12, 3 Metal.
 * This ABI never receives C++ objects or takes ownership of caller buffers.
 * All pointers must reference aligned, live memory of the declared size until
 * the call returns. Output/error buffers must be writable and must not alias
 * input memory or one another. Calls for a context must be serialized.
 * Texture pixels are RGBA8; base, specular and emissive maps are sRGB, normal
 * and glTF ORM maps are linear. Row zero maps to V=0, matching LLImageRaw.
 * Zero textures/draws selects one white-textured draw of the complete mesh.
 * Rendered RGBA8/sRGB rows are tightly packed, TOP row first unless the frame
 * asks for AELO_RENDERER_BOTTOM_FIRST. No asset export.
 * GPU readback is a migration fixture, not the production presentation path.
 */
uint32_t aelo_renderer_abi_version(void);
int32_t aelo_renderer_create(uint32_t backend, uint64_t* handle, char* error, size_t error_capacity);
int32_t aelo_renderer_upload(uint64_t handle, const AeloRenderScene* scene, char* error, size_t error_capacity);
/* ABI 15: sharper copies of textures already in the scene on show, by slot
 * (an index into the scene's textures). Only their pixels change; materials
 * keep their alpha handling. scene_textures is the scene's texture count, so a
 * scene that changed meanwhile is turned away. */
int32_t aelo_renderer_replace_textures(uint64_t handle, const uint32_t* slots, const AeloRenderTexture* textures,
    size_t count, size_t scene_textures, char* error, size_t error_capacity);
/* ABI 15: 1 when textures go to the graphics card block-compressed (a quarter to
 * an eighth of the memory of plain pixels), 0 when not or unknown. */
int32_t aelo_renderer_compresses_textures(uint64_t handle);
/* ABI 9: builds a scene while other threads keep drawing the one on show.
 * It goes on show at aelo_renderer_swap, which clears its skin like an upload.
 * A later stage replaces one not yet swapped. Swap with nothing staged is 1. */
int32_t aelo_renderer_stage(uint64_t handle, const AeloRenderScene* scene, char* error, size_t error_capacity);
int32_t aelo_renderer_swap(uint64_t handle, char* error, size_t error_capacity);
/* Scene upload clears its old skin. Initial skin upload matches every scene
 * vertex. A zero influence_count reuses those weights for later poses, updating
 * only the bone buffer without re-uploading geometry, textures or influences. */
int32_t aelo_renderer_set_skin(uint64_t handle, const AeloRenderSkin* skin, char* error, size_t error_capacity);
int32_t aelo_renderer_set_environment(uint64_t handle, const AeloRenderEnvironment* environment, char* error, size_t error_capacity);
int32_t aelo_renderer_render(uint64_t handle, const AeloRenderFrame* frame, char* error, size_t error_capacity);
/* ABI 12: the particles later frames draw, until the next call; a zero count
 * clears them. At most AELO_RENDERER_MAX_PARTICLES. */
int32_t aelo_renderer_set_particles(uint64_t handle, const AeloRenderParticle* particles, size_t count, char* error, size_t error_capacity);
/* ABI 13: the ribbons later frames draw, until the next call; a zero count
 * clears them. Ribbons and particles together share the particle budget;
 * past it the farthest are left out. */
int32_t aelo_renderer_set_ribbons(uint64_t handle, const AeloRenderRibbon* ribbons, size_t count, char* error, size_t error_capacity);
/* Makes (or remakes, after the caller is done with the old one) the shared picture. */
int32_t aelo_renderer_share(uint64_t handle, AeloRenderShare* share, char* error, size_t error_capacity);
int32_t aelo_renderer_adapter(uint64_t handle, char* name, size_t capacity);
/* GPU milliseconds of recent frames, smoothed: the whole frame, then shadows,
 * reflections, scene, corner shading, see-through surfaces and finishing (7).
 * 1, writing nothing, where the card cannot time frames or before the first
 * reading comes back a frame or two after drawing. */
int32_t aelo_renderer_gpu_times(uint64_t handle, float* times, size_t count);
int32_t aelo_renderer_destroy(uint64_t handle);

#ifdef __cplusplus
}
static_assert(sizeof(AeloRenderVertex) == 48, "Aelo renderer vertex ABI changed");
static_assert(sizeof(AeloRenderDraw) == 200, "Aelo renderer draw ABI changed");
static_assert(sizeof(AeloRenderParticle) == 64, "Aelo renderer particle ABI changed");
static_assert(sizeof(AeloRenderRibbon) == 96, "Aelo renderer ribbon ABI changed");
static_assert(sizeof(AeloRenderShare) == 64 || sizeof(void*) != 8, "Aelo renderer share ABI changed");
#endif
#endif
