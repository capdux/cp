// Real Vulkan 1.3 + SPIR-V Offscreen Hardware GPU Renderer for @cap/ui-host (Linux).
// Dynamically loads `libvulkan.so.1` via dlopen with graceful CPU fallback if no ICD is available.
#ifndef CAP_UI_VULKAN_LINUX_H
#define CAP_UI_VULKAN_LINUX_H

#include "cap_ui_host.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct CapVkRenderer CapVkRenderer;

typedef struct CapVkTextureRef {
    const uint8_t *pixels;
    uint32_t       w;
    uint32_t       h;
    uint32_t       stride;
    uint32_t       order;
    uint64_t       gen;
    bool           used;
} CapVkTextureRef;

// Probes once whether a working Vulkan ICD + physical device exists on this host.
bool cap_vk_probe_available(void);

// Creates a Vulkan 1.3 offscreen renderer for initial (fb_w, fb_h).
// Returns NULL gracefully if libvulkan.so.1 or any Vulkan device is unavailable.
CapVkRenderer *cap_vk_create(uint32_t fb_w, uint32_t fb_h);

// Destroys all Vulkan objects associated with this renderer.
void cap_vk_destroy(CapVkRenderer *vk);

// Returns true if Vulkan GPU rendering is active on this renderer.
bool cap_vk_is_active(const CapVkRenderer *vk);

// Copies the active VkPhysicalDevice deviceName into dst (up to cap bytes).
// If dst == NULL or cap == 0, returns full strlen(deviceName).
uint32_t cap_vk_device_name(const CapVkRenderer *vk, char *dst, uint32_t cap);

// Releases a cached GPU texture slot when cleared/released on the host side.
void cap_vk_release_texture(CapVkRenderer *vk, bool is_external, uint32_t slot_index_0based);

// Renders clear color + all QuadInst and ImageInst in 2-layer x N-band order on GPU,
// then copies the resulting RGBA8888 framebuffer into dst_rgba (fb_w * fb_h * 4 bytes).
// Returns true on success; false triggers seamless CPU fallback.
bool cap_vk_render_frame(
    CapVkRenderer *vk,
    uint32_t fb_w,
    uint32_t fb_h,
    float scale,
    const uint8_t clear_rgba[4],
    const CapQuadInst *quads,
    uint64_t quads_len,
    const CapImageInst *images,
    uint64_t images_len,
    const CapClipRect *clips,
    uint64_t clips_len,
    const CapVkTextureRef *ext_slots,
    uint32_t ext_count,
    const CapVkTextureRef *img_slots,
    uint32_t img_count,
    uint8_t *dst_rgba
);

#ifdef __cplusplus
}
#endif

#endif /* CAP_UI_VULKAN_LINUX_H */
