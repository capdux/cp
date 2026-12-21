// khronos_egl::config — EGLConfig attribute storage, spec-compliant matching & sorting
const std = @import("std");
import { ManagedVec } from "cap:col";

import {
    ALPHA_MASK_SIZE,
    ALPHA_SIZE,
    BIND_TO_TEXTURE_RGB,
    BIND_TO_TEXTURE_RGBA,
    BLUE_SIZE,
    BUFFER_SIZE,
    COLOR_BUFFER_TYPE,
    CONFIG_CAVEAT,
    CONFIG_ID,
    CONFORMANT,
    DEPTH_SIZE,
    DONT_CARE,
    FALSE,
    GREEN_SIZE,
    LEVEL,
    LUMINANCE_SIZE,
    MAX_PBUFFER_HEIGHT,
    MAX_PBUFFER_PIXELS,
    MAX_PBUFFER_WIDTH,
    MAX_SWAP_INTERVAL,
    MIN_SWAP_INTERVAL,
    NATIVE_RENDERABLE,
    NATIVE_VISUAL_ID,
    NATIVE_VISUAL_TYPE,
    NONE,
    OPENGL_BIT,
    OPENGL_ES2_BIT,
    OPENGL_ES3_BIT,
    OPENGL_ES_BIT,
    PBUFFER_BIT,
    PIXMAP_BIT,
    RED_SIZE,
    RENDERABLE_TYPE,
    RGB_BUFFER,
    SAMPLES,
    SAMPLE_BUFFERS,
    STENCIL_SIZE,
    SURFACE_TYPE,
    TRANSPARENT_TYPE,
    TRUE,
    WINDOW_BIT,
} from "./constants.cp";
import { Config, EglError } from "./types.cp";

/// Complete EGL framebuffer configuration record (`EGLConfig`).
pub struct ConfigRecord {
    pub config_id: i32,
    pub red_size: i32 = 8,
    pub green_size: i32 = 8,
    pub blue_size: i32 = 8,
    pub alpha_size: i32 = 8,
    pub depth_size: i32 = 24,
    pub stencil_size: i32 = 8,
    pub buffer_size: i32 = 32,
    pub luminance_size: i32 = 0,
    pub alpha_mask_size: i32 = 0,
    pub sample_buffers: i32 = 0,
    pub samples: i32 = 0,
    pub surface_type: i32 = WINDOW_BIT | PBUFFER_BIT | PIXMAP_BIT,
    pub renderable_type: i32 = OPENGL_ES_BIT | OPENGL_ES2_BIT | OPENGL_ES3_BIT | OPENGL_BIT,
    pub conformant: i32 = OPENGL_ES_BIT | OPENGL_ES2_BIT | OPENGL_ES3_BIT | OPENGL_BIT,
    pub color_buffer_type: i32 = RGB_BUFFER,
    pub config_caveat: i32 = NONE,
    pub level: i32 = 0,
    pub max_pbuffer_width: i32 = 8192,
    pub max_pbuffer_height: i32 = 8192,
    pub max_pbuffer_pixels: i32 = 8192 * 8192,
    pub min_swap_interval: i32 = 0,
    pub max_swap_interval: i32 = 4,
    pub native_renderable: i32 = TRUE,
    pub native_visual_id: i32 = 0,
    pub native_visual_type: i32 = NONE,
    pub transparent_type: i32 = NONE,
    pub bind_to_texture_rgb: i32 = TRUE,
    pub bind_to_texture_rgba: i32 = TRUE,

    pub static fn rgba8888Depth24Stencil8(id: i32): ConfigRecord {
        return .{ .config_id = id };
    }

    pub static fn rgba8888Msaa4x(id: i32): ConfigRecord {
        return .{
            .config_id = id,
            .sample_buffers = 1,
            .samples = 4,
        };
    }

    pub static fn rgb565NoDepth(id: i32): ConfigRecord {
        return .{
            .config_id = id,
            .red_size = 5,
            .green_size = 6,
            .blue_size = 5,
            .alpha_size = 0,
            .depth_size = 0,
            .stencil_size = 0,
            .buffer_size = 16,
        };
    }

    pub fn handle(): Config {
        return Config.fromRaw(@intCast(_.config_id));
    }

    /// Query a single attribute (`eglGetConfigAttrib`).
    pub fn getAttrib(attrib: i32): !i32 {
        return switch (attrib) {
            BUFFER_SIZE => _.buffer_size,
            ALPHA_SIZE => _.alpha_size,
            BLUE_SIZE => _.blue_size,
            GREEN_SIZE => _.green_size,
            RED_SIZE => _.red_size,
            DEPTH_SIZE => _.depth_size,
            STENCIL_SIZE => _.stencil_size,
            CONFIG_CAVEAT => _.config_caveat,
            CONFIG_ID => _.config_id,
            LEVEL => _.level,
            MAX_PBUFFER_HEIGHT => _.max_pbuffer_height,
            MAX_PBUFFER_PIXELS => _.max_pbuffer_pixels,
            MAX_PBUFFER_WIDTH => _.max_pbuffer_width,
            NATIVE_RENDERABLE => _.native_renderable,
            NATIVE_VISUAL_ID => _.native_visual_id,
            NATIVE_VISUAL_TYPE => _.native_visual_type,
            SAMPLES => _.samples,
            SAMPLE_BUFFERS => _.sample_buffers,
            SURFACE_TYPE => _.surface_type,
            TRANSPARENT_TYPE => _.transparent_type,
            BIND_TO_TEXTURE_RGB => _.bind_to_texture_rgb,
            BIND_TO_TEXTURE_RGBA => _.bind_to_texture_rgba,
            MIN_SWAP_INTERVAL => _.min_swap_interval,
            MAX_SWAP_INTERVAL => _.max_swap_interval,
            LUMINANCE_SIZE => _.luminance_size,
            ALPHA_MASK_SIZE => _.alpha_mask_size,
            COLOR_BUFFER_TYPE => _.color_buffer_type,
            RENDERABLE_TYPE => _.renderable_type,
            CONFORMANT => _.conformant,
            else => EglError.BadAttribute,
        };
    }

    /// Check whether this config satisfies an `EGL_NONE`-terminated `attrib_list`
    /// following EGL 1.5 §3.4.1.2 selection criteria (AtLeast / Exact / Mask).
    pub fn matchesAttribList(attrib_list: []const i32): !bool {
        let i: usize = 0;
        while (i < attrib_list.len) {
            const key = attrib_list[i];
            if (key == NONE) break;
            if (i + 1 >= attrib_list.len) return EglError.BadAttribute;
            const req = attrib_list[i + 1];
            i += 2;
            if (req == DONT_CARE) continue;

            const actual = try _.getAttrib(key);
            switch (key) {
                // Bitmask criteria: all requested bits must be set
                SURFACE_TYPE, RENDERABLE_TYPE, CONFORMANT => {
                    if ((actual & req) != req) return false;
                },
                // Exact match criteria
                CONFIG_ID, CONFIG_CAVEAT, COLOR_BUFFER_TYPE, LEVEL, NATIVE_RENDERABLE, NATIVE_VISUAL_TYPE, TRANSPARENT_TYPE, BIND_TO_TEXTURE_RGB, BIND_TO_TEXTURE_RGBA => {
                    if (actual != req) return false;
                },
                // AtLeast criteria (sizes, samples, swap intervals)
                BUFFER_SIZE, RED_SIZE, GREEN_SIZE, BLUE_SIZE, ALPHA_SIZE, DEPTH_SIZE, STENCIL_SIZE, LUMINANCE_SIZE, ALPHA_MASK_SIZE, SAMPLE_BUFFERS, SAMPLES, MIN_SWAP_INTERVAL, MAX_SWAP_INTERVAL => {
                    if (actual < req) return false;
                },
                else => return EglError.BadAttribute,
            }
        }
        return true;
    }

    /// Total RGB/RGBA color bits used for EGL config sorting.
    pub fn totalColorBits(): i32 {
        return _.red_size + _.green_size + _.blue_size + _.alpha_size;
    }
}

/// Compare two `ConfigRecord`s according to EGL 1.5 §3.4.1.2 sorting precedence.
pub fn compareConfigs(a: ConfigRecord, b: ConfigRecord): i8 {
    if (a.config_caveat != b.config_caveat) {
        return if (a.config_caveat < b.config_caveat) -1 else 1;
    }
    if (a.color_buffer_type != b.color_buffer_type) {
        return if (a.color_buffer_type < b.color_buffer_type) -1 else 1;
    }
    const ca = a.totalColorBits();
    const cb = b.totalColorBits();
    if (ca != cb) return if (ca > cb) -1 else 1;
    if (a.buffer_size != b.buffer_size) return if (a.buffer_size < b.buffer_size) -1 else 1;
    if (a.sample_buffers != b.sample_buffers) return if (a.sample_buffers < b.sample_buffers) -1 else 1;
    if (a.samples != b.samples) return if (a.samples < b.samples) -1 else 1;
    if (a.depth_size != b.depth_size) return if (a.depth_size < b.depth_size) -1 else 1;
    if (a.stencil_size != b.stencil_size) return if (a.stencil_size < b.stencil_size) -1 else 1;
    if (a.config_id != b.config_id) return if (a.config_id < b.config_id) -1 else 1;
    return 0;
}

/// Filter and sort matching `ConfigRecord`s from `pool` given an `EGL_NONE`-terminated `attrib_list`.
pub fn selectAndSortConfigs(
    allocator: std.mem.Allocator,
    pool: []const ConfigRecord,
    attrib_list: []const i32,
): ![]Config {
    let matched = ManagedVec<ConfigRecord>.init(allocator);

    for (rec of pool) {
        if (try rec.matchesAttribList(attrib_list)) {
            try matched.push(rec);
        }
    }

    // Insertion sort preserving EGL spec order
    let i: usize = 1;
    while (i < matched.items.len) : (i += 1) {
        const key_rec = matched.items[i];
        let j: usize = i;
        while (j > 0 and compareConfigs(key_rec, matched.items[j - 1]) < 0) : (j -= 1) {
            matched.items[j] = matched.items[j - 1];
        }
        matched.items[j] = key_rec;
    }

    let out = try unsafe { allocator.alloc(Config, matched.items.len) };
    let k: usize = 0;
    while (k < matched.items.len) : (k += 1) {
        out[k] = matched.items[k].handle();
    }
    return out;
}
