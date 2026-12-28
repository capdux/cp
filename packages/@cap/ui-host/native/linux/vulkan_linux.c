// Real Vulkan 1.3 + SPIR-V Hardware GPU Rendering Pipeline for @cap/ui-host (Linux).
// Dynamically loads `libvulkan.so.1`, compiles embedded SPIR-V modules (`shaders_spv.h`),
// renders QuadInst (instanced SSBO SDF) and ImageInst (sampled external/uploaded textures)
// into an offscreen VK_FORMAT_R8G8B8A8_UNORM VkImage, and reads back genuine GPU RGBA8888 pixels.
#define _POSIX_C_SOURCE 200809L
#define VK_NO_PROTOTYPES

#include "vulkan_linux.h"
#include "shaders_spv.h"

#include <vulkan/vulkan.h>
#include <dlfcn.h>
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CAP_VK_MAX_BANDS 32u

typedef struct CapGpuQuad {
    float    rect[4];
    float    clip_rect[4];
    float    clip_radii[4];
    float    radii[4];
    float    fill[4];
    float    second_ink[4];
    float    extra[4];
    uint32_t meta[4];
} CapGpuQuad;
_Static_assert(sizeof(CapGpuQuad) == 128, "CapGpuQuad std430 layout");

typedef struct CapQuadPush {
    float viewport[4];
} CapQuadPush;
_Static_assert(sizeof(CapQuadPush) == 16, "CapQuadPush size");

typedef struct CapImagePush {
    float rect[4];
    float clip_rect[4];
    float clip_radii[4];
    float uv[4];
    float tint[4];
    float viewport_ex[4];
} CapImagePush;
_Static_assert(sizeof(CapImagePush) == 96, "CapImagePush size");

typedef struct CapVkTexture {
    VkImage         image;
    VkDeviceMemory  memory;
    VkImageView     view;
    VkDescriptorSet desc_set;
    uint32_t        w;
    uint32_t        h;
    uint32_t        order;
    uint64_t        uploaded_gen;
    bool            allocated;
} CapVkTexture;

typedef struct CapVkFns {
    PFN_vkDestroyInstance                      DestroyInstance;
    PFN_vkEnumeratePhysicalDevices             EnumeratePhysicalDevices;
    PFN_vkGetPhysicalDeviceProperties          GetPhysicalDeviceProperties;
    PFN_vkGetPhysicalDeviceQueueFamilyProperties GetPhysicalDeviceQueueFamilyProperties;
    PFN_vkGetPhysicalDeviceMemoryProperties    GetPhysicalDeviceMemoryProperties;
    PFN_vkCreateDevice                         CreateDevice;
    PFN_vkGetDeviceProcAddr                    GetDeviceProcAddr;

    PFN_vkDestroyDevice                        DestroyDevice;
    PFN_vkGetDeviceQueue                       GetDeviceQueue;
    PFN_vkDeviceWaitIdle                       DeviceWaitIdle;
    PFN_vkCreateCommandPool                    CreateCommandPool;
    PFN_vkDestroyCommandPool                   DestroyCommandPool;
    PFN_vkAllocateCommandBuffers               AllocateCommandBuffers;
    PFN_vkBeginCommandBuffer                   BeginCommandBuffer;
    PFN_vkEndCommandBuffer                     EndCommandBuffer;
    PFN_vkResetCommandBuffer                   ResetCommandBuffer;
    PFN_vkCreateImage                          CreateImage;
    PFN_vkDestroyImage                         DestroyImage;
    PFN_vkGetImageMemoryRequirements           GetImageMemoryRequirements;
    PFN_vkBindImageMemory                      BindImageMemory;
    PFN_vkCreateImageView                      CreateImageView;
    PFN_vkDestroyImageView                     DestroyImageView;
    PFN_vkCreateBuffer                         CreateBuffer;
    PFN_vkDestroyBuffer                        DestroyBuffer;
    PFN_vkGetBufferMemoryRequirements          GetBufferMemoryRequirements;
    PFN_vkBindBufferMemory                     BindBufferMemory;
    PFN_vkAllocateMemory                       AllocateMemory;
    PFN_vkFreeMemory                           FreeMemory;
    PFN_vkMapMemory                            MapMemory;
    PFN_vkUnmapMemory                          UnmapMemory;
    PFN_vkCreateRenderPass                     CreateRenderPass;
    PFN_vkDestroyRenderPass                    DestroyRenderPass;
    PFN_vkCreateFramebuffer                    CreateFramebuffer;
    PFN_vkDestroyFramebuffer                   DestroyFramebuffer;
    PFN_vkCreateShaderModule                   CreateShaderModule;
    PFN_vkDestroyShaderModule                  DestroyShaderModule;
    PFN_vkCreateDescriptorSetLayout            CreateDescriptorSetLayout;
    PFN_vkDestroyDescriptorSetLayout           DestroyDescriptorSetLayout;
    PFN_vkCreateDescriptorPool                 CreateDescriptorPool;
    PFN_vkDestroyDescriptorPool                DestroyDescriptorPool;
    PFN_vkAllocateDescriptorSets               AllocateDescriptorSets;
    PFN_vkUpdateDescriptorSets                 UpdateDescriptorSets;
    PFN_vkCreateSampler                        CreateSampler;
    PFN_vkDestroySampler                       DestroySampler;
    PFN_vkCreatePipelineLayout                 CreatePipelineLayout;
    PFN_vkDestroyPipelineLayout                DestroyPipelineLayout;
    PFN_vkCreateGraphicsPipelines              CreateGraphicsPipelines;
    PFN_vkDestroyPipeline                      DestroyPipeline;
    PFN_vkCmdPipelineBarrier                   CmdPipelineBarrier;
    PFN_vkCmdBeginRenderPass                   CmdBeginRenderPass;
    PFN_vkCmdEndRenderPass                     CmdEndRenderPass;
    PFN_vkCmdBindPipeline                      CmdBindPipeline;
    PFN_vkCmdBindDescriptorSets                CmdBindDescriptorSets;
    PFN_vkCmdPushConstants                     CmdPushConstants;
    PFN_vkCmdSetViewport                       CmdSetViewport;
    PFN_vkCmdSetScissor                        CmdSetScissor;
    PFN_vkCmdDraw                              CmdDraw;
    PFN_vkCmdCopyBufferToImage                 CmdCopyBufferToImage;
    PFN_vkCmdCopyImageToBuffer                 CmdCopyImageToBuffer;
    PFN_vkQueueSubmit                          QueueSubmit;
    PFN_vkQueueWaitIdle                        QueueWaitIdle;
} CapVkFns;

struct CapVkRenderer {
    CapVkFns                         fn;
    VkInstance                       instance;
    VkPhysicalDevice                 phys_dev;
    VkPhysicalDeviceMemoryProperties mem_props;
    uint32_t                         queue_family;
    VkDevice                         device;
    VkQueue                          queue;
    VkCommandPool                    cmd_pool;
    VkCommandBuffer                  cmd_draw;
    VkCommandBuffer                  cmd_upload;

    VkRenderPass                     render_pass;
    VkShaderModule                   mod_quad_vert;
    VkShaderModule                   mod_quad_frag;
    VkShaderModule                   mod_image_vert;
    VkShaderModule                   mod_image_frag;

    VkDescriptorSetLayout            quad_desc_layout;
    VkDescriptorPool                 quad_desc_pool;
    VkDescriptorSet                  quad_desc_set;
    VkPipelineLayout                 quad_pipe_layout;
    VkPipeline                       quad_pipeline;

    VkDescriptorSetLayout            image_desc_layout;
    VkDescriptorPool                 image_desc_pool;
    VkSampler                        sampler;
    VkPipelineLayout                 image_pipe_layout;
    VkPipeline                       image_pipeline;

    // Offscreen render target + host-visible readback staging buffer
    uint32_t                         rt_w;
    uint32_t                         rt_h;
    VkImage                          rt_image;
    VkDeviceMemory                   rt_memory;
    VkImageView                      rt_view;
    VkFramebuffer                    rt_fb;
    VkBuffer                         readback_buf;
    VkDeviceMemory                   readback_mem;
    void                            *readback_mapped;
    VkDeviceSize                     readback_size;

    // Persistent host-visible SSBO for instanced quads
    VkBuffer                         quad_ssbo;
    VkDeviceMemory                   quad_ssbo_mem;
    void                            *quad_ssbo_mapped;
    uint32_t                         quad_ssbo_cap;
    CapGpuQuad                      *quad_cpu_scratch;
    uint32_t                         quad_cpu_cap;

    // Persistent host-visible staging buffer for texture uploads
    VkBuffer                         upload_buf;
    VkDeviceMemory                   upload_mem;
    void                            *upload_mapped;
    VkDeviceSize                     upload_size;

    // GPU texture caches for ExternalSurfaceBridge (1..64) and uploaded images (1..128)
    CapVkTexture                     ext_tex[UI_MAX_EXTERNAL];
    CapVkTexture                     img_tex[UI_MAX_IMAGES];

    char                             device_name[VK_MAX_PHYSICAL_DEVICE_NAME_SIZE];
    uint32_t                         api_version;
    bool                             active;
};

// ============================================================================
// Process-wide libvulkan.so.1 dynamic loader cache
// ============================================================================

static pthread_mutex_t           g_vk_loader_mu = PTHREAD_MUTEX_INITIALIZER;
static void                     *g_vk_lib = NULL;
static PFN_vkGetInstanceProcAddr g_vk_gipa = NULL;
static bool                      g_vk_loader_tried = false;
static bool                      g_vk_probe_done = false;
static bool                      g_vk_probe_ok = false;

static bool cap_vk_load_library_locked(void) {
    if (g_vk_loader_tried) return g_vk_gipa != NULL;
    g_vk_loader_tried = true;
    g_vk_lib = dlopen("libvulkan.so.1", RTLD_NOW | RTLD_LOCAL);
    if (!g_vk_lib) {
        g_vk_lib = dlopen("libvulkan.so", RTLD_NOW | RTLD_LOCAL);
    }
    if (!g_vk_lib) return false;
    void *sym = dlsym(g_vk_lib, "vkGetInstanceProcAddr");
    if (!sym) return false;
    memcpy(&g_vk_gipa, &sym, sizeof(g_vk_gipa));
    return g_vk_gipa != NULL;
}

static bool cap_vk_ensure_loader(PFN_vkGetInstanceProcAddr *out_gipa) {
    pthread_mutex_lock(&g_vk_loader_mu);
    bool ok = cap_vk_load_library_locked();
    if (ok && out_gipa) *out_gipa = g_vk_gipa;
    pthread_mutex_unlock(&g_vk_loader_mu);
    return ok;
}

static inline float cap_vk_f16_to_f32(uint16_t h) {
    uint32_t sign = ((uint32_t)(h & 0x8000u)) << 16;
    uint32_t exp  = (h >> 10) & 0x1Fu;
    uint32_t mant = h & 0x03FFu;
    uint32_t bits = 0u;
    if (exp == 0u) {
        if (mant == 0u) {
            bits = sign;
        } else {
            exp = 127u - 14u;
            while ((mant & 0x0400u) == 0u) {
                mant <<= 1;
                exp--;
            }
            mant &= 0x03FFu;
            bits = sign | (exp << 23) | (mant << 13);
        }
    } else if (exp == 31u) {
        bits = sign | 0x7F800000u | (mant << 13);
    } else {
        bits = sign | ((exp + (127u - 15u)) << 23) | (mant << 13);
    }
    float out = 0.0f;
    memcpy(&out, &bits, sizeof(out));
    return out;
}

static uint32_t cap_vk_find_memory_type(
    const CapVkRenderer *vk,
    uint32_t type_filter,
    VkMemoryPropertyFlags props
) {
    for (uint32_t i = 0u; i < vk->mem_props.memoryTypeCount; i++) {
        if ((type_filter & (1u << i)) != 0u &&
            (vk->mem_props.memoryTypes[i].propertyFlags & props) == props) {
            return i;
        }
    }
    return UINT32_MAX;
}

static bool cap_vk_create_buffer(
    CapVkRenderer *vk,
    VkDeviceSize size,
    VkBufferUsageFlags usage,
    VkMemoryPropertyFlags mem_props,
    VkBuffer *out_buf,
    VkDeviceMemory *out_mem,
    void **out_mapped
) {
    VkBufferCreateInfo bi;
    memset(&bi, 0, sizeof(bi));
    bi.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bi.size = size;
    bi.usage = usage;
    bi.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

    if (vk->fn.CreateBuffer(vk->device, &bi, NULL, out_buf) != VK_SUCCESS) {
        return false;
    }

    VkMemoryRequirements req;
    vk->fn.GetBufferMemoryRequirements(vk->device, *out_buf, &req);
    uint32_t mem_ix = cap_vk_find_memory_type(vk, req.memoryTypeBits, mem_props);
    if (mem_ix == UINT32_MAX) {
        vk->fn.DestroyBuffer(vk->device, *out_buf, NULL);
        *out_buf = VK_NULL_HANDLE;
        return false;
    }

    VkMemoryAllocateInfo ai;
    memset(&ai, 0, sizeof(ai));
    ai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    ai.allocationSize = req.size;
    ai.memoryTypeIndex = mem_ix;

    if (vk->fn.AllocateMemory(vk->device, &ai, NULL, out_mem) != VK_SUCCESS) {
        vk->fn.DestroyBuffer(vk->device, *out_buf, NULL);
        *out_buf = VK_NULL_HANDLE;
        return false;
    }
    if (vk->fn.BindBufferMemory(vk->device, *out_buf, *out_mem, 0u) != VK_SUCCESS) {
        vk->fn.FreeMemory(vk->device, *out_mem, NULL);
        vk->fn.DestroyBuffer(vk->device, *out_buf, NULL);
        *out_mem = VK_NULL_HANDLE;
        *out_buf = VK_NULL_HANDLE;
        return false;
    }
    if (out_mapped) {
        if (vk->fn.MapMemory(vk->device, *out_mem, 0u, size, 0u, out_mapped) != VK_SUCCESS) {
            vk->fn.FreeMemory(vk->device, *out_mem, NULL);
            vk->fn.DestroyBuffer(vk->device, *out_buf, NULL);
            *out_mem = VK_NULL_HANDLE;
            *out_buf = VK_NULL_HANDLE;
            *out_mapped = NULL;
            return false;
        }
    }
    return true;
}

static bool cap_vk_create_image_2d(
    CapVkRenderer *vk,
    uint32_t w,
    uint32_t h,
    VkFormat fmt,
    VkImageUsageFlags usage,
    VkImage *out_img,
    VkDeviceMemory *out_mem,
    VkImageView *out_view
) {
    VkImageCreateInfo ii;
    memset(&ii, 0, sizeof(ii));
    ii.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    ii.imageType = VK_IMAGE_TYPE_2D;
    ii.format = fmt;
    ii.extent.width = w;
    ii.extent.height = h;
    ii.extent.depth = 1u;
    ii.mipLevels = 1u;
    ii.arrayLayers = 1u;
    ii.samples = VK_SAMPLE_COUNT_1_BIT;
    ii.tiling = VK_IMAGE_TILING_OPTIMAL;
    ii.usage = usage;
    ii.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    ii.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;

    if (vk->fn.CreateImage(vk->device, &ii, NULL, out_img) != VK_SUCCESS) {
        return false;
    }

    VkMemoryRequirements req;
    vk->fn.GetImageMemoryRequirements(vk->device, *out_img, &req);
    uint32_t mem_ix = cap_vk_find_memory_type(vk, req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    if (mem_ix == UINT32_MAX) {
        mem_ix = cap_vk_find_memory_type(vk, req.memoryTypeBits, 0u);
    }
    if (mem_ix == UINT32_MAX) {
        vk->fn.DestroyImage(vk->device, *out_img, NULL);
        *out_img = VK_NULL_HANDLE;
        return false;
    }

    VkMemoryAllocateInfo ai;
    memset(&ai, 0, sizeof(ai));
    ai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    ai.allocationSize = req.size;
    ai.memoryTypeIndex = mem_ix;

    if (vk->fn.AllocateMemory(vk->device, &ai, NULL, out_mem) != VK_SUCCESS) {
        vk->fn.DestroyImage(vk->device, *out_img, NULL);
        *out_img = VK_NULL_HANDLE;
        return false;
    }
    if (vk->fn.BindImageMemory(vk->device, *out_img, *out_mem, 0u) != VK_SUCCESS) {
        vk->fn.FreeMemory(vk->device, *out_mem, NULL);
        vk->fn.DestroyImage(vk->device, *out_img, NULL);
        *out_mem = VK_NULL_HANDLE;
        *out_img = VK_NULL_HANDLE;
        return false;
    }

    VkImageViewCreateInfo vi;
    memset(&vi, 0, sizeof(vi));
    vi.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    vi.image = *out_img;
    vi.viewType = VK_IMAGE_VIEW_TYPE_2D;
    vi.format = fmt;
    vi.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    vi.subresourceRange.baseMipLevel = 0u;
    vi.subresourceRange.levelCount = 1u;
    vi.subresourceRange.baseArrayLayer = 0u;
    vi.subresourceRange.layerCount = 1u;

    if (vk->fn.CreateImageView(vk->device, &vi, NULL, out_view) != VK_SUCCESS) {
        vk->fn.FreeMemory(vk->device, *out_mem, NULL);
        vk->fn.DestroyImage(vk->device, *out_img, NULL);
        *out_mem = VK_NULL_HANDLE;
        *out_img = VK_NULL_HANDLE;
        *out_view = VK_NULL_HANDLE;
        return false;
    }
    return true;
}

static bool cap_vk_create_shader_module(
    CapVkRenderer *vk,
    const uint32_t *code,
    size_t code_bytes,
    VkShaderModule *out_mod
) {
    VkShaderModuleCreateInfo ci;
    memset(&ci, 0, sizeof(ci));
    ci.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    ci.codeSize = code_bytes;
    ci.pCode = code;
    return vk->fn.CreateShaderModule(vk->device, &ci, NULL, out_mod) == VK_SUCCESS;
}

static void cap_vk_destroy_target(CapVkRenderer *vk) {
    if (!vk || !vk->device) return;
    if (vk->rt_fb) { vk->fn.DestroyFramebuffer(vk->device, vk->rt_fb, NULL); vk->rt_fb = VK_NULL_HANDLE; }
    if (vk->rt_view) { vk->fn.DestroyImageView(vk->device, vk->rt_view, NULL); vk->rt_view = VK_NULL_HANDLE; }
    if (vk->rt_image) { vk->fn.DestroyImage(vk->device, vk->rt_image, NULL); vk->rt_image = VK_NULL_HANDLE; }
    if (vk->rt_memory) { vk->fn.FreeMemory(vk->device, vk->rt_memory, NULL); vk->rt_memory = VK_NULL_HANDLE; }
    if (vk->readback_mapped && vk->readback_mem) {
        vk->fn.UnmapMemory(vk->device, vk->readback_mem);
        vk->readback_mapped = NULL;
    }
    if (vk->readback_buf) { vk->fn.DestroyBuffer(vk->device, vk->readback_buf, NULL); vk->readback_buf = VK_NULL_HANDLE; }
    if (vk->readback_mem) { vk->fn.FreeMemory(vk->device, vk->readback_mem, NULL); vk->readback_mem = VK_NULL_HANDLE; }
    vk->readback_size = 0u;
    vk->rt_w = 0u;
    vk->rt_h = 0u;
}

static bool cap_vk_ensure_target(CapVkRenderer *vk, uint32_t w, uint32_t h) {
    if (w < 1u) w = 1u;
    if (h < 1u) h = 1u;
    if (vk->rt_image && vk->rt_w == w && vk->rt_h == h) return true;

    vk->fn.DeviceWaitIdle(vk->device);
    cap_vk_destroy_target(vk);

    if (!cap_vk_create_image_2d(
            vk, w, h, VK_FORMAT_R8G8B8A8_UNORM,
            VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
            &vk->rt_image, &vk->rt_memory, &vk->rt_view)) {
        return false;
    }

    VkFramebufferCreateInfo fbi;
    memset(&fbi, 0, sizeof(fbi));
    fbi.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
    fbi.renderPass = vk->render_pass;
    fbi.attachmentCount = 1u;
    fbi.pAttachments = &vk->rt_view;
    fbi.width = w;
    fbi.height = h;
    fbi.layers = 1u;

    if (vk->fn.CreateFramebuffer(vk->device, &fbi, NULL, &vk->rt_fb) != VK_SUCCESS) {
        cap_vk_destroy_target(vk);
        return false;
    }

    VkDeviceSize rb_bytes = (VkDeviceSize)w * (VkDeviceSize)h * 4uLL;
    if (!cap_vk_create_buffer(
            vk, rb_bytes,
            VK_BUFFER_USAGE_TRANSFER_DST_BIT,
            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
            &vk->readback_buf, &vk->readback_mem, &vk->readback_mapped)) {
        cap_vk_destroy_target(vk);
        return false;
    }
    vk->readback_size = rb_bytes;
    vk->rt_w = w;
    vk->rt_h = h;
    return true;
}

static bool cap_vk_ensure_quad_ssbo(CapVkRenderer *vk, uint32_t min_quads) {
    if (min_quads < 256u) min_quads = 256u;
    if (vk->quad_ssbo && vk->quad_ssbo_cap >= min_quads) return true;

    uint32_t new_cap = vk->quad_ssbo_cap ? vk->quad_ssbo_cap : 256u;
    while (new_cap < min_quads) new_cap *= 2u;

    vk->fn.DeviceWaitIdle(vk->device);
    if (vk->quad_ssbo_mapped && vk->quad_ssbo_mem) {
        vk->fn.UnmapMemory(vk->device, vk->quad_ssbo_mem);
        vk->quad_ssbo_mapped = NULL;
    }
    if (vk->quad_ssbo) { vk->fn.DestroyBuffer(vk->device, vk->quad_ssbo, NULL); vk->quad_ssbo = VK_NULL_HANDLE; }
    if (vk->quad_ssbo_mem) { vk->fn.FreeMemory(vk->device, vk->quad_ssbo_mem, NULL); vk->quad_ssbo_mem = VK_NULL_HANDLE; }
    vk->quad_ssbo_cap = 0u;

    VkDeviceSize bytes = (VkDeviceSize)new_cap * (VkDeviceSize)sizeof(CapGpuQuad);
    if (!cap_vk_create_buffer(
            vk, bytes,
            VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
            &vk->quad_ssbo, &vk->quad_ssbo_mem, &vk->quad_ssbo_mapped)) {
        return false;
    }
    vk->quad_ssbo_cap = new_cap;

    VkDescriptorBufferInfo dbi;
    memset(&dbi, 0, sizeof(dbi));
    dbi.buffer = vk->quad_ssbo;
    dbi.offset = 0u;
    dbi.range = bytes;

    VkWriteDescriptorSet wds;
    memset(&wds, 0, sizeof(wds));
    wds.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    wds.dstSet = vk->quad_desc_set;
    wds.dstBinding = 0u;
    wds.descriptorCount = 1u;
    wds.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    wds.pBufferInfo = &dbi;
    vk->fn.UpdateDescriptorSets(vk->device, 1u, &wds, 0u, NULL);
    return true;
}

static bool cap_vk_ensure_upload_buf(CapVkRenderer *vk, VkDeviceSize min_bytes) {
    if (min_bytes < 65536uLL) min_bytes = 65536uLL;
    if (vk->upload_buf && vk->upload_size >= min_bytes) return true;

    VkDeviceSize new_size = vk->upload_size ? vk->upload_size : 65536uLL;
    while (new_size < min_bytes) new_size *= 2uLL;

    vk->fn.DeviceWaitIdle(vk->device);
    if (vk->upload_mapped && vk->upload_mem) {
        vk->fn.UnmapMemory(vk->device, vk->upload_mem);
        vk->upload_mapped = NULL;
    }
    if (vk->upload_buf) { vk->fn.DestroyBuffer(vk->device, vk->upload_buf, NULL); vk->upload_buf = VK_NULL_HANDLE; }
    if (vk->upload_mem) { vk->fn.FreeMemory(vk->device, vk->upload_mem, NULL); vk->upload_mem = VK_NULL_HANDLE; }
    vk->upload_size = 0u;

    if (!cap_vk_create_buffer(
            vk, new_size,
            VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
            &vk->upload_buf, &vk->upload_mem, &vk->upload_mapped)) {
        return false;
    }
    vk->upload_size = new_size;
    return true;
}

static void cap_vk_destroy_texture_slot(CapVkRenderer *vk, CapVkTexture *tex) {
    if (!vk || !vk->device || !tex) return;
    if (tex->view) { vk->fn.DestroyImageView(vk->device, tex->view, NULL); tex->view = VK_NULL_HANDLE; }
    if (tex->image) { vk->fn.DestroyImage(vk->device, tex->image, NULL); tex->image = VK_NULL_HANDLE; }
    if (tex->memory) { vk->fn.FreeMemory(vk->device, tex->memory, NULL); tex->memory = VK_NULL_HANDLE; }
    tex->w = 0u;
    tex->h = 0u;
    tex->order = 0u;
    tex->uploaded_gen = 0uLL;
    tex->allocated = false;
}

static bool cap_vk_sync_texture(CapVkRenderer *vk, CapVkTexture *tex, const CapVkTextureRef *ref) {
    if (!ref || !ref->used || !ref->pixels || ref->w == 0u || ref->h == 0u) return false;
    if (tex->allocated && tex->uploaded_gen == ref->gen && tex->w == ref->w && tex->h == ref->h) {
        return true;
    }

    VkDeviceSize bytes = (VkDeviceSize)ref->w * (VkDeviceSize)ref->h * 4uLL;
    if (!cap_vk_ensure_upload_buf(vk, bytes)) return false;

    uint32_t row_bytes = ref->w * 4u;
    uint32_t stride = ref->stride >= row_bytes ? ref->stride : row_bytes;
    uint8_t *dst = (uint8_t *)vk->upload_mapped;
    if (stride == row_bytes) {
        memcpy(dst, ref->pixels, (size_t)bytes);
    } else {
        for (uint32_t y = 0u; y < ref->h; y++) {
            memcpy(dst + (size_t)y * (size_t)row_bytes,
                   ref->pixels + (size_t)y * (size_t)stride,
                   (size_t)row_bytes);
        }
    }

    if (!tex->allocated || tex->w != ref->w || tex->h != ref->h) {
        vk->fn.DeviceWaitIdle(vk->device);
        cap_vk_destroy_texture_slot(vk, tex);
        if (!cap_vk_create_image_2d(
                vk, ref->w, ref->h, VK_FORMAT_R8G8B8A8_UNORM,
                VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                &tex->image, &tex->memory, &tex->view)) {
            return false;
        }
        if (!tex->desc_set) {
            VkDescriptorSetAllocateInfo dsai;
            memset(&dsai, 0, sizeof(dsai));
            dsai.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
            dsai.descriptorPool = vk->image_desc_pool;
            dsai.descriptorSetCount = 1u;
            dsai.pSetLayouts = &vk->image_desc_layout;
            if (vk->fn.AllocateDescriptorSets(vk->device, &dsai, &tex->desc_set) != VK_SUCCESS) {
                cap_vk_destroy_texture_slot(vk, tex);
                return false;
            }
        }
        VkDescriptorImageInfo dii;
        memset(&dii, 0, sizeof(dii));
        dii.sampler = vk->sampler;
        dii.imageView = tex->view;
        dii.imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

        VkWriteDescriptorSet wds;
        memset(&wds, 0, sizeof(wds));
        wds.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        wds.dstSet = tex->desc_set;
        wds.dstBinding = 0u;
        wds.descriptorCount = 1u;
        wds.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        wds.pImageInfo = &dii;
        vk->fn.UpdateDescriptorSets(vk->device, 1u, &wds, 0u, NULL);

        tex->w = ref->w;
        tex->h = ref->h;
        tex->allocated = true;
    }

    vk->fn.ResetCommandBuffer(vk->cmd_upload, 0u);
    VkCommandBufferBeginInfo bi;
    memset(&bi, 0, sizeof(bi));
    bi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    if (vk->fn.BeginCommandBuffer(vk->cmd_upload, &bi) != VK_SUCCESS) return false;

    VkImageMemoryBarrier b1;
    memset(&b1, 0, sizeof(b1));
    b1.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    b1.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    b1.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    b1.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    b1.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    b1.image = tex->image;
    b1.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    b1.subresourceRange.levelCount = 1u;
    b1.subresourceRange.layerCount = 1u;
    b1.srcAccessMask = 0u;
    b1.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;

    vk->fn.CmdPipelineBarrier(
        vk->cmd_upload,
        VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
        VK_PIPELINE_STAGE_TRANSFER_BIT,
        0u, 0u, NULL, 0u, NULL, 1u, &b1
    );

    VkBufferImageCopy region;
    memset(&region, 0, sizeof(region));
    region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    region.imageSubresource.layerCount = 1u;
    region.imageExtent.width = ref->w;
    region.imageExtent.height = ref->h;
    region.imageExtent.depth = 1u;

    vk->fn.CmdCopyBufferToImage(
        vk->cmd_upload, vk->upload_buf, tex->image,
        VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1u, &region
    );

    VkImageMemoryBarrier b2;
    memset(&b2, 0, sizeof(b2));
    b2.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    b2.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    b2.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    b2.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    b2.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    b2.image = tex->image;
    b2.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    b2.subresourceRange.levelCount = 1u;
    b2.subresourceRange.layerCount = 1u;
    b2.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    b2.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

    vk->fn.CmdPipelineBarrier(
        vk->cmd_upload,
        VK_PIPELINE_STAGE_TRANSFER_BIT,
        VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
        0u, 0u, NULL, 0u, NULL, 1u, &b2
    );

    if (vk->fn.EndCommandBuffer(vk->cmd_upload) != VK_SUCCESS) return false;

    VkSubmitInfo si;
    memset(&si, 0, sizeof(si));
    si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    si.commandBufferCount = 1u;
    si.pCommandBuffers = &vk->cmd_upload;
    if (vk->fn.QueueSubmit(vk->queue, 1u, &si, VK_NULL_HANDLE) != VK_SUCCESS) return false;
    if (vk->fn.QueueWaitIdle(vk->queue) != VK_SUCCESS) return false;

    tex->uploaded_gen = ref->gen;
    tex->order = ref->order;
    return true;
}

static bool cap_vk_create_pipelines(CapVkRenderer *vk) {
    // 1. RenderPass (R8G8B8A8_UNORM, CLEAR on load, STORE + transition to TRANSFER_SRC on end)
    VkAttachmentDescription att;
    memset(&att, 0, sizeof(att));
    att.format = VK_FORMAT_R8G8B8A8_UNORM;
    att.samples = VK_SAMPLE_COUNT_1_BIT;
    att.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    att.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    att.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    att.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    att.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    att.finalLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;

    VkAttachmentReference color_ref;
    color_ref.attachment = 0u;
    color_ref.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

    VkSubpassDescription subpass;
    memset(&subpass, 0, sizeof(subpass));
    subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    subpass.colorAttachmentCount = 1u;
    subpass.pColorAttachments = &color_ref;

    VkSubpassDependency deps[2];
    memset(deps, 0, sizeof(deps));
    deps[0].srcSubpass = VK_SUBPASS_EXTERNAL;
    deps[0].dstSubpass = 0u;
    deps[0].srcStageMask = VK_PIPELINE_STAGE_TRANSFER_BIT;
    deps[0].dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    deps[0].srcAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
    deps[0].dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

    deps[1].srcSubpass = 0u;
    deps[1].dstSubpass = VK_SUBPASS_EXTERNAL;
    deps[1].srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    deps[1].dstStageMask = VK_PIPELINE_STAGE_TRANSFER_BIT;
    deps[1].srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    deps[1].dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;

    VkRenderPassCreateInfo rpi;
    memset(&rpi, 0, sizeof(rpi));
    rpi.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    rpi.attachmentCount = 1u;
    rpi.pAttachments = &att;
    rpi.subpassCount = 1u;
    rpi.pSubpasses = &subpass;
    rpi.dependencyCount = 2u;
    rpi.pDependencies = deps;

    if (vk->fn.CreateRenderPass(vk->device, &rpi, NULL, &vk->render_pass) != VK_SUCCESS) {
        return false;
    }

    // 2. Compile embedded SPIR-V modules into VkShaderModules
    if (!cap_vk_create_shader_module(vk, cap_spv_quad_vert, sizeof(cap_spv_quad_vert), &vk->mod_quad_vert)) return false;
    if (!cap_vk_create_shader_module(vk, cap_spv_quad_frag, sizeof(cap_spv_quad_frag), &vk->mod_quad_frag)) return false;
    if (!cap_vk_create_shader_module(vk, cap_spv_image_vert, sizeof(cap_spv_image_vert), &vk->mod_image_vert)) return false;
    if (!cap_vk_create_shader_module(vk, cap_spv_image_frag, sizeof(cap_spv_image_frag), &vk->mod_image_frag)) return false;

    // 3. Quad descriptor layout (binding 0 = readonly SSBO) + pool + set + pipeline layout
    VkDescriptorSetLayoutBinding q_bind;
    memset(&q_bind, 0, sizeof(q_bind));
    q_bind.binding = 0u;
    q_bind.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    q_bind.descriptorCount = 1u;
    q_bind.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;

    VkDescriptorSetLayoutCreateInfo q_dsli;
    memset(&q_dsli, 0, sizeof(q_dsli));
    q_dsli.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    q_dsli.bindingCount = 1u;
    q_dsli.pBindings = &q_bind;
    if (vk->fn.CreateDescriptorSetLayout(vk->device, &q_dsli, NULL, &vk->quad_desc_layout) != VK_SUCCESS) return false;

    VkDescriptorPoolSize q_ps = { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1u };
    VkDescriptorPoolCreateInfo q_dpi;
    memset(&q_dpi, 0, sizeof(q_dpi));
    q_dpi.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    q_dpi.maxSets = 1u;
    q_dpi.poolSizeCount = 1u;
    q_dpi.pPoolSizes = &q_ps;
    if (vk->fn.CreateDescriptorPool(vk->device, &q_dpi, NULL, &vk->quad_desc_pool) != VK_SUCCESS) return false;

    VkDescriptorSetAllocateInfo q_dsai;
    memset(&q_dsai, 0, sizeof(q_dsai));
    q_dsai.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    q_dsai.descriptorPool = vk->quad_desc_pool;
    q_dsai.descriptorSetCount = 1u;
    q_dsai.pSetLayouts = &vk->quad_desc_layout;
    if (vk->fn.AllocateDescriptorSets(vk->device, &q_dsai, &vk->quad_desc_set) != VK_SUCCESS) return false;

    VkPushConstantRange q_pcr = { VK_SHADER_STAGE_VERTEX_BIT, 0u, sizeof(CapQuadPush) };
    VkPipelineLayoutCreateInfo q_pli;
    memset(&q_pli, 0, sizeof(q_pli));
    q_pli.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    q_pli.setLayoutCount = 1u;
    q_pli.pSetLayouts = &vk->quad_desc_layout;
    q_pli.pushConstantRangeCount = 1u;
    q_pli.pPushConstantRanges = &q_pcr;
    if (vk->fn.CreatePipelineLayout(vk->device, &q_pli, NULL, &vk->quad_pipe_layout) != VK_SUCCESS) return false;

    // 4. Image descriptor layout (binding 0 = sampler2D) + pool + sampler + pipeline layout
    VkDescriptorSetLayoutBinding i_bind;
    memset(&i_bind, 0, sizeof(i_bind));
    i_bind.binding = 0u;
    i_bind.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    i_bind.descriptorCount = 1u;
    i_bind.stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;

    VkDescriptorSetLayoutCreateInfo i_dsli;
    memset(&i_dsli, 0, sizeof(i_dsli));
    i_dsli.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
    i_dsli.bindingCount = 1u;
    i_dsli.pBindings = &i_bind;
    if (vk->fn.CreateDescriptorSetLayout(vk->device, &i_dsli, NULL, &vk->image_desc_layout) != VK_SUCCESS) return false;

    uint32_t max_tex_sets = UI_MAX_EXTERNAL + UI_MAX_IMAGES;
    VkDescriptorPoolSize i_ps = { VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, max_tex_sets };
    VkDescriptorPoolCreateInfo i_dpi;
    memset(&i_dpi, 0, sizeof(i_dpi));
    i_dpi.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    i_dpi.maxSets = max_tex_sets;
    i_dpi.poolSizeCount = 1u;
    i_dpi.pPoolSizes = &i_ps;
    if (vk->fn.CreateDescriptorPool(vk->device, &i_dpi, NULL, &vk->image_desc_pool) != VK_SUCCESS) return false;

    VkSamplerCreateInfo smpi;
    memset(&smpi, 0, sizeof(smpi));
    smpi.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    smpi.magFilter = VK_FILTER_NEAREST;
    smpi.minFilter = VK_FILTER_NEAREST;
    smpi.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    smpi.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    smpi.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    smpi.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    smpi.maxLod = 1.0f;
    if (vk->fn.CreateSampler(vk->device, &smpi, NULL, &vk->sampler) != VK_SUCCESS) return false;

    VkPushConstantRange i_pcr = { VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0u, sizeof(CapImagePush) };
    VkPipelineLayoutCreateInfo i_pli;
    memset(&i_pli, 0, sizeof(i_pli));
    i_pli.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    i_pli.setLayoutCount = 1u;
    i_pli.pSetLayouts = &vk->image_desc_layout;
    i_pli.pushConstantRangeCount = 1u;
    i_pli.pPushConstantRanges = &i_pcr;
    if (vk->fn.CreatePipelineLayout(vk->device, &i_pli, NULL, &vk->image_pipe_layout) != VK_SUCCESS) return false;

    // 5. Shared fixed-function pipeline state (vertex-less gl_VertexIndex quad + alpha blending)
    VkPipelineVertexInputStateCreateInfo vi;
    memset(&vi, 0, sizeof(vi));
    vi.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;

    VkPipelineInputAssemblyStateCreateInfo ia;
    memset(&ia, 0, sizeof(ia));
    ia.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

    VkPipelineViewportStateCreateInfo vp;
    memset(&vp, 0, sizeof(vp));
    vp.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    vp.viewportCount = 1u;
    vp.scissorCount = 1u;

    VkPipelineRasterizationStateCreateInfo rs;
    memset(&rs, 0, sizeof(rs));
    rs.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    rs.polygonMode = VK_POLYGON_MODE_FILL;
    rs.cullMode = VK_CULL_MODE_NONE;
    rs.frontFace = VK_FRONT_FACE_CLOCKWISE;
    rs.lineWidth = 1.0f;

    VkPipelineMultisampleStateCreateInfo ms;
    memset(&ms, 0, sizeof(ms));
    ms.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

    VkPipelineColorBlendAttachmentState cba;
    memset(&cba, 0, sizeof(cba));
    cba.blendEnable = VK_TRUE;
    cba.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
    cba.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    cba.colorBlendOp = VK_BLEND_OP_ADD;
    cba.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
    cba.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    cba.alphaBlendOp = VK_BLEND_OP_ADD;
    cba.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                         VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;

    VkPipelineColorBlendStateCreateInfo cb;
    memset(&cb, 0, sizeof(cb));
    cb.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    cb.attachmentCount = 1u;
    cb.pAttachments = &cba;

    VkDynamicState dyn_states[2] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
    VkPipelineDynamicStateCreateInfo ds;
    memset(&ds, 0, sizeof(ds));
    ds.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    ds.dynamicStateCount = 2u;
    ds.pDynamicStates = dyn_states;

    // Create quad_pipeline
    VkPipelineShaderStageCreateInfo q_stages[2];
    memset(q_stages, 0, sizeof(q_stages));
    q_stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    q_stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    q_stages[0].module = vk->mod_quad_vert;
    q_stages[0].pName = "main";
    q_stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    q_stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    q_stages[1].module = vk->mod_quad_frag;
    q_stages[1].pName = "main";

    VkGraphicsPipelineCreateInfo gpi;
    memset(&gpi, 0, sizeof(gpi));
    gpi.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    gpi.stageCount = 2u;
    gpi.pStages = q_stages;
    gpi.pVertexInputState = &vi;
    gpi.pInputAssemblyState = &ia;
    gpi.pViewportState = &vp;
    gpi.pRasterizationState = &rs;
    gpi.pMultisampleState = &ms;
    gpi.pColorBlendState = &cb;
    gpi.pDynamicState = &ds;
    gpi.layout = vk->quad_pipe_layout;
    gpi.renderPass = vk->render_pass;
    gpi.subpass = 0u;

    if (vk->fn.CreateGraphicsPipelines(vk->device, VK_NULL_HANDLE, 1u, &gpi, NULL, &vk->quad_pipeline) != VK_SUCCESS) {
        return false;
    }

    // Create image_pipeline
    VkPipelineShaderStageCreateInfo i_stages[2];
    memset(i_stages, 0, sizeof(i_stages));
    i_stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    i_stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    i_stages[0].module = vk->mod_image_vert;
    i_stages[0].pName = "main";
    i_stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    i_stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    i_stages[1].module = vk->mod_image_frag;
    i_stages[1].pName = "main";

    gpi.pStages = i_stages;
    gpi.layout = vk->image_pipe_layout;

    if (vk->fn.CreateGraphicsPipelines(vk->device, VK_NULL_HANDLE, 1u, &gpi, NULL, &vk->image_pipeline) != VK_SUCCESS) {
        return false;
    }
    return true;
}

static bool cap_vk_load_instance_fns(CapVkRenderer *vk, PFN_vkGetInstanceProcAddr gipa) {
#define LOAD_INST(name) do { \
    vk->fn.name = (PFN_vk##name)gipa(vk->instance, "vk" #name); \
    if (!vk->fn.name) return false; \
} while (0)
    LOAD_INST(DestroyInstance);
    LOAD_INST(EnumeratePhysicalDevices);
    LOAD_INST(GetPhysicalDeviceProperties);
    LOAD_INST(GetPhysicalDeviceQueueFamilyProperties);
    LOAD_INST(GetPhysicalDeviceMemoryProperties);
    LOAD_INST(CreateDevice);
    LOAD_INST(GetDeviceProcAddr);
#undef LOAD_INST
    return true;
}

static bool cap_vk_load_device_fns(CapVkRenderer *vk) {
#define LOAD_DEV(name) do { \
    vk->fn.name = (PFN_vk##name)vk->fn.GetDeviceProcAddr(vk->device, "vk" #name); \
    if (!vk->fn.name) return false; \
} while (0)
    LOAD_DEV(DestroyDevice);
    LOAD_DEV(GetDeviceQueue);
    LOAD_DEV(DeviceWaitIdle);
    LOAD_DEV(CreateCommandPool);
    LOAD_DEV(DestroyCommandPool);
    LOAD_DEV(AllocateCommandBuffers);
    LOAD_DEV(BeginCommandBuffer);
    LOAD_DEV(EndCommandBuffer);
    LOAD_DEV(ResetCommandBuffer);
    LOAD_DEV(CreateImage);
    LOAD_DEV(DestroyImage);
    LOAD_DEV(GetImageMemoryRequirements);
    LOAD_DEV(BindImageMemory);
    LOAD_DEV(CreateImageView);
    LOAD_DEV(DestroyImageView);
    LOAD_DEV(CreateBuffer);
    LOAD_DEV(DestroyBuffer);
    LOAD_DEV(GetBufferMemoryRequirements);
    LOAD_DEV(BindBufferMemory);
    LOAD_DEV(AllocateMemory);
    LOAD_DEV(FreeMemory);
    LOAD_DEV(MapMemory);
    LOAD_DEV(UnmapMemory);
    LOAD_DEV(CreateRenderPass);
    LOAD_DEV(DestroyRenderPass);
    LOAD_DEV(CreateFramebuffer);
    LOAD_DEV(DestroyFramebuffer);
    LOAD_DEV(CreateShaderModule);
    LOAD_DEV(DestroyShaderModule);
    LOAD_DEV(CreateDescriptorSetLayout);
    LOAD_DEV(DestroyDescriptorSetLayout);
    LOAD_DEV(CreateDescriptorPool);
    LOAD_DEV(DestroyDescriptorPool);
    LOAD_DEV(AllocateDescriptorSets);
    LOAD_DEV(UpdateDescriptorSets);
    LOAD_DEV(CreateSampler);
    LOAD_DEV(DestroySampler);
    LOAD_DEV(CreatePipelineLayout);
    LOAD_DEV(DestroyPipelineLayout);
    LOAD_DEV(CreateGraphicsPipelines);
    LOAD_DEV(DestroyPipeline);
    LOAD_DEV(CmdPipelineBarrier);
    LOAD_DEV(CmdBeginRenderPass);
    LOAD_DEV(CmdEndRenderPass);
    LOAD_DEV(CmdBindPipeline);
    LOAD_DEV(CmdBindDescriptorSets);
    LOAD_DEV(CmdPushConstants);
    LOAD_DEV(CmdSetViewport);
    LOAD_DEV(CmdSetScissor);
    LOAD_DEV(CmdDraw);
    LOAD_DEV(CmdCopyBufferToImage);
    LOAD_DEV(CmdCopyImageToBuffer);
    LOAD_DEV(QueueSubmit);
    LOAD_DEV(QueueWaitIdle);
#undef LOAD_DEV
    return true;
}

static int cap_vk_score_device_type(VkPhysicalDeviceType t) {
    switch (t) {
        case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU:   return 400;
        case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU: return 300;
        case VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU:    return 200;
        case VK_PHYSICAL_DEVICE_TYPE_CPU:            return 100;
        default:                                     return 50;
    }
}

static bool cap_vk_create_instance(PFN_vkGetInstanceProcAddr gipa, VkInstance *out_inst, uint32_t *out_api_ver) {
    PFN_vkCreateInstance pfn_create = (PFN_vkCreateInstance)gipa(VK_NULL_HANDLE, "vkCreateInstance");
    if (!pfn_create) return false;

    uint32_t inst_ver = VK_API_VERSION_1_0;
    PFN_vkEnumerateInstanceVersion pfn_enum_ver =
        (PFN_vkEnumerateInstanceVersion)gipa(VK_NULL_HANDLE, "vkEnumerateInstanceVersion");
    if (pfn_enum_ver) {
        (void)pfn_enum_ver(&inst_ver);
    }

    uint32_t req_ver = VK_API_VERSION_1_0;
#ifdef VK_API_VERSION_1_3
    if (inst_ver >= VK_API_VERSION_1_3) req_ver = VK_API_VERSION_1_3;
    else
#endif
    if (inst_ver >= VK_API_VERSION_1_1) req_ver = VK_API_VERSION_1_1;

    VkApplicationInfo app;
    memset(&app, 0, sizeof(app));
    app.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    app.pApplicationName = "CapUI Host";
    app.applicationVersion = VK_MAKE_VERSION(1, 0, 0);
    app.pEngineName = "@cap/ui-host";
    app.engineVersion = VK_MAKE_VERSION(1, 3, 0);
    app.apiVersion = req_ver;

    VkInstanceCreateInfo ici;
    memset(&ici, 0, sizeof(ici));
    ici.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    ici.pApplicationInfo = &app;

    if (pfn_create(&ici, NULL, out_inst) != VK_SUCCESS) {
        return false;
    }
    if (out_api_ver) *out_api_ver = req_ver;
    return true;
}

bool cap_vk_probe_available(void) {
    pthread_mutex_lock(&g_vk_loader_mu);
    if (g_vk_probe_done) {
        bool ok = g_vk_probe_ok;
        pthread_mutex_unlock(&g_vk_loader_mu);
        return ok;
    }
    bool has_lib = cap_vk_load_library_locked();
    PFN_vkGetInstanceProcAddr gipa = g_vk_gipa;
    pthread_mutex_unlock(&g_vk_loader_mu);

    bool ok = false;
    if (has_lib && gipa) {
        VkInstance inst = VK_NULL_HANDLE;
        uint32_t api_ver = 0u;
        if (cap_vk_create_instance(gipa, &inst, &api_ver)) {
            PFN_vkEnumeratePhysicalDevices pfn_enum =
                (PFN_vkEnumeratePhysicalDevices)gipa(inst, "vkEnumeratePhysicalDevices");
            PFN_vkDestroyInstance pfn_destroy =
                (PFN_vkDestroyInstance)gipa(inst, "vkDestroyInstance");
            if (pfn_enum) {
                uint32_t count = 0u;
                if (pfn_enum(inst, &count, NULL) == VK_SUCCESS && count > 0u) {
                    ok = true;
                }
            }
            if (pfn_destroy) pfn_destroy(inst, NULL);
        }
    }

    pthread_mutex_lock(&g_vk_loader_mu);
    g_vk_probe_done = true;
    g_vk_probe_ok = ok;
    pthread_mutex_unlock(&g_vk_loader_mu);
    return ok;
}

CapVkRenderer *cap_vk_create(uint32_t fb_w, uint32_t fb_h) {
    PFN_vkGetInstanceProcAddr gipa = NULL;
    if (!cap_vk_ensure_loader(&gipa)) return NULL;

    CapVkRenderer *vk = (CapVkRenderer *)calloc(1u, sizeof(CapVkRenderer));
    if (!vk) return NULL;
    vk->queue_family = UINT32_MAX;

    if (!cap_vk_create_instance(gipa, &vk->instance, &vk->api_version)) {
        free(vk);
        return NULL;
    }
    if (!cap_vk_load_instance_fns(vk, gipa)) {
        cap_vk_destroy(vk);
        return NULL;
    }

    // Enumerate physical devices and pick best graphics-capable GPU (Discrete > Integrated > Virtual > CPU/Lavapipe)
    uint32_t dev_count = 0u;
    if (vk->fn.EnumeratePhysicalDevices(vk->instance, &dev_count, NULL) != VK_SUCCESS || dev_count == 0u) {
        cap_vk_destroy(vk);
        return NULL;
    }
    if (dev_count > 32u) dev_count = 32u;
    VkPhysicalDevice devs[32];
    if (vk->fn.EnumeratePhysicalDevices(vk->instance, &dev_count, devs) != VK_SUCCESS || dev_count == 0u) {
        cap_vk_destroy(vk);
        return NULL;
    }

    int best_score = -1;
    VkPhysicalDevice best_dev = VK_NULL_HANDLE;
    uint32_t best_qf = UINT32_MAX;
    VkPhysicalDeviceProperties best_props;
    memset(&best_props, 0, sizeof(best_props));

    for (uint32_t i = 0u; i < dev_count; i++) {
        VkPhysicalDeviceProperties props;
        vk->fn.GetPhysicalDeviceProperties(devs[i], &props);

        uint32_t qf_count = 0u;
        vk->fn.GetPhysicalDeviceQueueFamilyProperties(devs[i], &qf_count, NULL);
        if (qf_count == 0u) continue;
        if (qf_count > 32u) qf_count = 32u;
        VkQueueFamilyProperties qfs[32];
        vk->fn.GetPhysicalDeviceQueueFamilyProperties(devs[i], &qf_count, qfs);

        uint32_t gfx_qf = UINT32_MAX;
        for (uint32_t q = 0u; q < qf_count; q++) {
            if ((qfs[q].queueFlags & VK_QUEUE_GRAPHICS_BIT) != 0u) {
                gfx_qf = q;
                break;
            }
        }
        if (gfx_qf == UINT32_MAX) continue;

        int score = cap_vk_score_device_type(props.deviceType);
        if (score > best_score) {
            best_score = score;
            best_dev = devs[i];
            best_qf = gfx_qf;
            best_props = props;
        }
    }

    if (best_dev == VK_NULL_HANDLE || best_qf == UINT32_MAX) {
        cap_vk_destroy(vk);
        return NULL;
    }

    vk->phys_dev = best_dev;
    vk->queue_family = best_qf;
    snprintf(vk->device_name, sizeof(vk->device_name), "%s", best_props.deviceName);
    vk->fn.GetPhysicalDeviceMemoryProperties(vk->phys_dev, &vk->mem_props);

    // Create logical device & graphics queue
    float prio = 1.0f;
    VkDeviceQueueCreateInfo qci;
    memset(&qci, 0, sizeof(qci));
    qci.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
    qci.queueFamilyIndex = vk->queue_family;
    qci.queueCount = 1u;
    qci.pQueuePriorities = &prio;

    VkDeviceCreateInfo dci;
    memset(&dci, 0, sizeof(dci));
    dci.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    dci.queueCreateInfoCount = 1u;
    dci.pQueueCreateInfos = &qci;

    if (vk->fn.CreateDevice(vk->phys_dev, &dci, NULL, &vk->device) != VK_SUCCESS) {
        cap_vk_destroy(vk);
        return NULL;
    }
    if (!cap_vk_load_device_fns(vk)) {
        cap_vk_destroy(vk);
        return NULL;
    }
    vk->fn.GetDeviceQueue(vk->device, vk->queue_family, 0u, &vk->queue);

    // Command pool & reusable draw/upload command buffers
    VkCommandPoolCreateInfo cpi;
    memset(&cpi, 0, sizeof(cpi));
    cpi.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    cpi.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    cpi.queueFamilyIndex = vk->queue_family;
    if (vk->fn.CreateCommandPool(vk->device, &cpi, NULL, &vk->cmd_pool) != VK_SUCCESS) {
        cap_vk_destroy(vk);
        return NULL;
    }

    VkCommandBuffer cmds[2] = { VK_NULL_HANDLE, VK_NULL_HANDLE };
    VkCommandBufferAllocateInfo cbai;
    memset(&cbai, 0, sizeof(cbai));
    cbai.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    cbai.commandPool = vk->cmd_pool;
    cbai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    cbai.commandBufferCount = 2u;
    if (vk->fn.AllocateCommandBuffers(vk->device, &cbai, cmds) != VK_SUCCESS) {
        cap_vk_destroy(vk);
        return NULL;
    }
    vk->cmd_draw = cmds[0];
    vk->cmd_upload = cmds[1];

    // Pipelines, render target, and persistent quad SSBO
    if (!cap_vk_create_pipelines(vk) ||
        !cap_vk_ensure_target(vk, fb_w, fb_h) ||
        !cap_vk_ensure_quad_ssbo(vk, 256u)) {
        cap_vk_destroy(vk);
        return NULL;
    }

    vk->active = true;
    pthread_mutex_lock(&g_vk_loader_mu);
    g_vk_probe_done = true;
    g_vk_probe_ok = true;
    pthread_mutex_unlock(&g_vk_loader_mu);
    return vk;
}

void cap_vk_destroy(CapVkRenderer *vk) {
    if (!vk) return;
    if (vk->device && vk->fn.DeviceWaitIdle) {
        vk->fn.DeviceWaitIdle(vk->device);
    }
    if (vk->device) {
        for (uint32_t i = 0u; i < UI_MAX_EXTERNAL; i++) {
            cap_vk_destroy_texture_slot(vk, &vk->ext_tex[i]);
        }
        for (uint32_t i = 0u; i < UI_MAX_IMAGES; i++) {
            cap_vk_destroy_texture_slot(vk, &vk->img_tex[i]);
        }
        cap_vk_destroy_target(vk);

        if (vk->quad_ssbo_mapped && vk->quad_ssbo_mem && vk->fn.UnmapMemory) {
            vk->fn.UnmapMemory(vk->device, vk->quad_ssbo_mem);
        }
        if (vk->quad_ssbo && vk->fn.DestroyBuffer) vk->fn.DestroyBuffer(vk->device, vk->quad_ssbo, NULL);
        if (vk->quad_ssbo_mem && vk->fn.FreeMemory) vk->fn.FreeMemory(vk->device, vk->quad_ssbo_mem, NULL);

        if (vk->upload_mapped && vk->upload_mem && vk->fn.UnmapMemory) {
            vk->fn.UnmapMemory(vk->device, vk->upload_mem);
        }
        if (vk->upload_buf && vk->fn.DestroyBuffer) vk->fn.DestroyBuffer(vk->device, vk->upload_buf, NULL);
        if (vk->upload_mem && vk->fn.FreeMemory) vk->fn.FreeMemory(vk->device, vk->upload_mem, NULL);

        if (vk->quad_pipeline && vk->fn.DestroyPipeline) vk->fn.DestroyPipeline(vk->device, vk->quad_pipeline, NULL);
        if (vk->image_pipeline && vk->fn.DestroyPipeline) vk->fn.DestroyPipeline(vk->device, vk->image_pipeline, NULL);
        if (vk->quad_pipe_layout && vk->fn.DestroyPipelineLayout) vk->fn.DestroyPipelineLayout(vk->device, vk->quad_pipe_layout, NULL);
        if (vk->image_pipe_layout && vk->fn.DestroyPipelineLayout) vk->fn.DestroyPipelineLayout(vk->device, vk->image_pipe_layout, NULL);
        if (vk->sampler && vk->fn.DestroySampler) vk->fn.DestroySampler(vk->device, vk->sampler, NULL);
        if (vk->quad_desc_pool && vk->fn.DestroyDescriptorPool) vk->fn.DestroyDescriptorPool(vk->device, vk->quad_desc_pool, NULL);
        if (vk->image_desc_pool && vk->fn.DestroyDescriptorPool) vk->fn.DestroyDescriptorPool(vk->device, vk->image_desc_pool, NULL);
        if (vk->quad_desc_layout && vk->fn.DestroyDescriptorSetLayout) vk->fn.DestroyDescriptorSetLayout(vk->device, vk->quad_desc_layout, NULL);
        if (vk->image_desc_layout && vk->fn.DestroyDescriptorSetLayout) vk->fn.DestroyDescriptorSetLayout(vk->device, vk->image_desc_layout, NULL);
        if (vk->mod_quad_vert && vk->fn.DestroyShaderModule) vk->fn.DestroyShaderModule(vk->device, vk->mod_quad_vert, NULL);
        if (vk->mod_quad_frag && vk->fn.DestroyShaderModule) vk->fn.DestroyShaderModule(vk->device, vk->mod_quad_frag, NULL);
        if (vk->mod_image_vert && vk->fn.DestroyShaderModule) vk->fn.DestroyShaderModule(vk->device, vk->mod_image_vert, NULL);
        if (vk->mod_image_frag && vk->fn.DestroyShaderModule) vk->fn.DestroyShaderModule(vk->device, vk->mod_image_frag, NULL);
        if (vk->render_pass && vk->fn.DestroyRenderPass) vk->fn.DestroyRenderPass(vk->device, vk->render_pass, NULL);
        if (vk->cmd_pool && vk->fn.DestroyCommandPool) vk->fn.DestroyCommandPool(vk->device, vk->cmd_pool, NULL);
        if (vk->fn.DestroyDevice) vk->fn.DestroyDevice(vk->device, NULL);
    }
    if (vk->instance && vk->fn.DestroyInstance) {
        vk->fn.DestroyInstance(vk->instance, NULL);
    }
    free(vk->quad_cpu_scratch);
    free(vk);
}

bool cap_vk_is_active(const CapVkRenderer *vk) {
    return vk != NULL && vk->active;
}

uint32_t cap_vk_device_name(const CapVkRenderer *vk, char *dst, uint32_t cap) {
    const char *name = (vk && vk->active && vk->device_name[0]) ? vk->device_name : "CPU Software Fallback";
    size_t len = strlen(name);
    if (!dst || cap == 0u) return (uint32_t)len;
    size_t n = len < (size_t)cap ? len : (size_t)cap;
    memcpy(dst, name, n);
    if (n < (size_t)cap) dst[n] = '\0';
    return (uint32_t)n;
}

void cap_vk_release_texture(CapVkRenderer *vk, bool is_external, uint32_t slot_index_0based) {
    if (!vk || !vk->active) return;
    if (is_external) {
        if (slot_index_0based >= UI_MAX_EXTERNAL) return;
        vk->fn.DeviceWaitIdle(vk->device);
        cap_vk_destroy_texture_slot(vk, &vk->ext_tex[slot_index_0based]);
    } else {
        if (slot_index_0based >= UI_MAX_IMAGES) return;
        vk->fn.DeviceWaitIdle(vk->device);
        cap_vk_destroy_texture_slot(vk, &vk->img_tex[slot_index_0based]);
    }
}

static inline void cap_vk_resolve_clip(
    const float inline_clip[4],
    bool use_index,
    uint32_t clip_ix,
    const CapClipRect *clips,
    uint64_t clip_count,
    float scale,
    float out_rect[4],
    float out_radii[4]
) {
    if (use_index && clip_ix < clip_count && clips) {
        for (int i = 0; i < 4; i++) {
            out_rect[i] = clips[clip_ix].rect[i] * scale;
            out_radii[i] = clips[clip_ix].radii[i] * scale;
        }
    } else {
        for (int i = 0; i < 4; i++) {
            out_rect[i] = inline_clip[i] * scale;
            out_radii[i] = 0.0f;
        }
    }
}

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
) {
    if (!vk || !vk->active || !dst_rgba || fb_w == 0u || fb_h == 0u) return false;
    if (!cap_vk_ensure_target(vk, fb_w, fb_h)) return false;

    // Determine active max band (at least 5, capped at CAP_VK_MAX_BANDS - 1)
    uint32_t max_band = 5u;
    for (uint64_t i = 0uLL; i < quads_len && quads; i++) {
        uint32_t b = (quads[i].flags & UI_DRAW_BAND_MASK) >> UI_DRAW_BAND_SHIFT;
        if (b > max_band && b < CAP_VK_MAX_BANDS) max_band = b;
    }
    for (uint64_t i = 0uLL; i < images_len && images; i++) {
        uint32_t b = (images[i].flags & UI_DRAW_BAND_MASK) >> UI_DRAW_BAND_SHIFT;
        if (b > max_band && b < CAP_VK_MAX_BANDS) max_band = b;
    }

    // 1. Pre-upload any dirty GPU textures referenced by images_len
    for (uint64_t i = 0uLL; i < images_len && images; i++) {
        uint32_t id = images[i].image;
        if ((id & UI_IMAGE_EXTERNAL) != 0u) {
            uint32_t slot = id & ~UI_IMAGE_EXTERNAL;
            if (slot >= 1u && slot <= ext_count && slot <= UI_MAX_EXTERNAL && ext_slots) {
                if (ext_slots[slot - 1u].used) {
                    (void)cap_vk_sync_texture(vk, &vk->ext_tex[slot - 1u], &ext_slots[slot - 1u]);
                }
            }
        } else if (id >= 1u && id <= img_count && id <= UI_MAX_IMAGES && img_slots) {
            if (img_slots[id - 1u].used) {
                (void)cap_vk_sync_texture(vk, &vk->img_tex[id - 1u], &img_slots[id - 1u]);
            }
        }
    }

    // 2. Pack quads grouped by (layer, band) into host-visible SSBO for instanced vkCmdDraw
    uint32_t quad_start[2][CAP_VK_MAX_BANDS];
    uint32_t quad_cnt[2][CAP_VK_MAX_BANDS];
    memset(quad_start, 0, sizeof(quad_start));
    memset(quad_cnt, 0, sizeof(quad_cnt));

    uint32_t total_quads = 0u;
    if (quads_len > 0uLL && quads) {
        if (quads_len > (uint64_t)vk->quad_cpu_cap) {
            uint32_t nc = (uint32_t)quads_len;
            CapGpuQuad *buf = (CapGpuQuad *)realloc(vk->quad_cpu_scratch, (size_t)nc * sizeof(CapGpuQuad));
            if (!buf) return false;
            vk->quad_cpu_scratch = buf;
            vk->quad_cpu_cap = nc;
        }
        for (uint32_t layer = 0u; layer < 2u; layer++) {
            bool want_ov = (layer == 1u);
            for (uint32_t band = 0u; band <= max_band; band++) {
                quad_start[layer][band] = total_quads;
                for (uint64_t i = 0uLL; i < quads_len; i++) {
                    const CapQuadInst *q = &quads[i];
                    bool ov = (q->flags & UI_QUAD_OVERLAY) != 0u;
                    uint32_t b = (q->flags & UI_DRAW_BAND_MASK) >> UI_DRAW_BAND_SHIFT;
                    if (ov != want_ov || b != band) continue;
                    float rw = q->rect[2] * scale;
                    float rh = q->rect[3] * scale;
                    if (!(rw > 0.0f && rh > 0.0f)) continue;

                    CapGpuQuad gq;
                    memset(&gq, 0, sizeof(gq));
                    gq.rect[0] = q->rect[0] * scale;
                    gq.rect[1] = q->rect[1] * scale;
                    gq.rect[2] = rw;
                    gq.rect[3] = rh;

                    bool use_ix = (q->flags & UI_QUAD_CLIP_INDEX) != 0u;
                    uint32_t cix = q->flags >> 16;
                    cap_vk_resolve_clip(q->clip, use_ix, cix, clips, clips_len, scale, gq.clip_rect, gq.clip_radii);

                    for (int k = 0; k < 4; k++) {
                        gq.radii[k] = cap_vk_f16_to_f32(q->radii[k]) * scale;
                        gq.fill[k] = cap_vk_f16_to_f32(q->fill[k]);
                        gq.second_ink[k] = cap_vk_f16_to_f32(q->second_ink[k]);
                    }
                    gq.extra[0] = cap_vk_f16_to_f32(q->border[0]) * scale;
                    gq.extra[1] = cap_vk_f16_to_f32(q->shadow[0]);
                    gq.meta[0] = q->kind;
                    gq.meta[1] = q->flags;

                    vk->quad_cpu_scratch[total_quads++] = gq;
                    quad_cnt[layer][band]++;
                }
            }
        }
        if (total_quads > 0u) {
            if (!cap_vk_ensure_quad_ssbo(vk, total_quads)) return false;
            memcpy(vk->quad_ssbo_mapped, vk->quad_cpu_scratch, (size_t)total_quads * sizeof(CapGpuQuad));
        }
    }

    // 3. Record Vulkan render pass + draw calls + image-to-buffer readback copy
    vk->fn.ResetCommandBuffer(vk->cmd_draw, 0u);
    VkCommandBufferBeginInfo bi;
    memset(&bi, 0, sizeof(bi));
    bi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    if (vk->fn.BeginCommandBuffer(vk->cmd_draw, &bi) != VK_SUCCESS) return false;

    VkClearValue clear_val;
    memset(&clear_val, 0, sizeof(clear_val));
    clear_val.color.float32[0] = (float)clear_rgba[0] / 255.0f;
    clear_val.color.float32[1] = (float)clear_rgba[1] / 255.0f;
    clear_val.color.float32[2] = (float)clear_rgba[2] / 255.0f;
    clear_val.color.float32[3] = (float)clear_rgba[3] / 255.0f;

    VkRenderPassBeginInfo rpbi;
    memset(&rpbi, 0, sizeof(rpbi));
    rpbi.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    rpbi.renderPass = vk->render_pass;
    rpbi.framebuffer = vk->rt_fb;
    rpbi.renderArea.extent.width = fb_w;
    rpbi.renderArea.extent.height = fb_h;
    rpbi.clearValueCount = 1u;
    rpbi.pClearValues = &clear_val;

    vk->fn.CmdBeginRenderPass(vk->cmd_draw, &rpbi, VK_SUBPASS_CONTENTS_INLINE);

    VkViewport viewport;
    viewport.x = 0.0f;
    viewport.y = 0.0f;
    viewport.width = (float)fb_w;
    viewport.height = (float)fb_h;
    viewport.minDepth = 0.0f;
    viewport.maxDepth = 1.0f;
    vk->fn.CmdSetViewport(vk->cmd_draw, 0u, 1u, &viewport);

    VkRect2D scissor;
    scissor.offset.x = 0;
    scissor.offset.y = 0;
    scissor.extent.width = fb_w;
    scissor.extent.height = fb_h;
    vk->fn.CmdSetScissor(vk->cmd_draw, 0u, 1u, &scissor);

    CapQuadPush q_pc = { { (float)fb_w, (float)fb_h, 0.0f, 0.0f } };

    for (uint32_t layer = 0u; layer < 2u; layer++) {
        bool want_ov = (layer == 1u);
        for (uint32_t band = 0u; band <= max_band; band++) {
            if (quad_cnt[layer][band] > 0u) {
                vk->fn.CmdBindPipeline(vk->cmd_draw, VK_PIPELINE_BIND_POINT_GRAPHICS, vk->quad_pipeline);
                vk->fn.CmdBindDescriptorSets(
                    vk->cmd_draw, VK_PIPELINE_BIND_POINT_GRAPHICS,
                    vk->quad_pipe_layout, 0u, 1u, &vk->quad_desc_set, 0u, NULL
                );
                vk->fn.CmdPushConstants(
                    vk->cmd_draw, vk->quad_pipe_layout,
                    VK_SHADER_STAGE_VERTEX_BIT, 0u, sizeof(q_pc), &q_pc
                );
                vk->fn.CmdDraw(vk->cmd_draw, 6u, quad_cnt[layer][band], 0u, quad_start[layer][band]);
            }

            for (uint64_t i = 0uLL; i < images_len && images; i++) {
                const CapImageInst *im = &images[i];
                bool ov = (im->flags & UI_QUAD_OVERLAY) != 0u;
                uint32_t b = (im->flags & UI_DRAW_BAND_MASK) >> UI_DRAW_BAND_SHIFT;
                if (ov != want_ov || b != band) continue;

                float rw = im->rect[2] * scale;
                float rh = im->rect[3] * scale;
                if (!(rw > 0.0f && rh > 0.0f)) continue;

                const CapVkTexture *tex = NULL;
                if ((im->image & UI_IMAGE_EXTERNAL) != 0u) {
                    uint32_t slot = im->image & ~UI_IMAGE_EXTERNAL;
                    if (slot >= 1u && slot <= UI_MAX_EXTERNAL && vk->ext_tex[slot - 1u].allocated) {
                        tex = &vk->ext_tex[slot - 1u];
                    }
                } else if (im->image >= 1u && im->image <= UI_MAX_IMAGES && vk->img_tex[im->image - 1u].allocated) {
                    tex = &vk->img_tex[im->image - 1u];
                }
                if (!tex || !tex->desc_set) continue;

                CapImagePush ipc;
                memset(&ipc, 0, sizeof(ipc));
                ipc.rect[0] = im->rect[0] * scale;
                ipc.rect[1] = im->rect[1] * scale;
                ipc.rect[2] = rw;
                ipc.rect[3] = rh;

                bool use_ix = (im->flags & UI_IMAGE_CLIP_INDEX) != 0u;
                uint32_t cix = im->flags >> 16;
                cap_vk_resolve_clip(im->clip, use_ix, cix, clips, clips_len, scale, ipc.clip_rect, ipc.clip_radii);

                for (int k = 0; k < 4; k++) {
                    ipc.uv[k] = im->uv[k];
                    ipc.tint[k] = cap_vk_f16_to_f32(im->tint[k]);
                }
                ipc.viewport_ex[0] = (float)fb_w;
                ipc.viewport_ex[1] = (float)fb_h;
                ipc.viewport_ex[2] = (tex->order == UI_PIXEL_BGRA8) ? 1.0f : 0.0f;
                ipc.viewport_ex[3] = 0.0f;

                vk->fn.CmdBindPipeline(vk->cmd_draw, VK_PIPELINE_BIND_POINT_GRAPHICS, vk->image_pipeline);
                vk->fn.CmdBindDescriptorSets(
                    vk->cmd_draw, VK_PIPELINE_BIND_POINT_GRAPHICS,
                    vk->image_pipe_layout, 0u, 1u, &tex->desc_set, 0u, NULL
                );
                vk->fn.CmdPushConstants(
                    vk->cmd_draw, vk->image_pipe_layout,
                    VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
                    0u, sizeof(ipc), &ipc
                );
                vk->fn.CmdDraw(vk->cmd_draw, 6u, 1u, 0u, 0u);
            }
        }
    }

    vk->fn.CmdEndRenderPass(vk->cmd_draw);

    // Copy offscreen VkImage (already in TRANSFER_SRC_OPTIMAL) into host-visible readback buffer
    VkBufferImageCopy copy_reg;
    memset(&copy_reg, 0, sizeof(copy_reg));
    copy_reg.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    copy_reg.imageSubresource.layerCount = 1u;
    copy_reg.imageExtent.width = fb_w;
    copy_reg.imageExtent.height = fb_h;
    copy_reg.imageExtent.depth = 1u;

    vk->fn.CmdCopyImageToBuffer(
        vk->cmd_draw, vk->rt_image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
        vk->readback_buf, 1u, &copy_reg
    );

    VkMemoryBarrier host_bar;
    memset(&host_bar, 0, sizeof(host_bar));
    host_bar.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
    host_bar.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    host_bar.dstAccessMask = VK_ACCESS_HOST_READ_BIT;

    vk->fn.CmdPipelineBarrier(
        vk->cmd_draw,
        VK_PIPELINE_STAGE_TRANSFER_BIT,
        VK_PIPELINE_STAGE_HOST_BIT,
        0u, 1u, &host_bar, 0u, NULL, 0u, NULL
    );

    if (vk->fn.EndCommandBuffer(vk->cmd_draw) != VK_SUCCESS) return false;

    VkSubmitInfo si;
    memset(&si, 0, sizeof(si));
    si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    si.commandBufferCount = 1u;
    si.pCommandBuffers = &vk->cmd_draw;
    if (vk->fn.QueueSubmit(vk->queue, 1u, &si, VK_NULL_HANDLE) != VK_SUCCESS) return false;
    if (vk->fn.QueueWaitIdle(vk->queue) != VK_SUCCESS) return false;

    memcpy(dst_rgba, vk->readback_mapped, (size_t)fb_w * (size_t)fb_h * 4u);
    return true;
}
