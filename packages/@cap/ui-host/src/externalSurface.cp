// Origin: Derived from _ref/blood/pkg/ui/{ui_host_abi.h,gpu/abi.blood} (MIT, anomalyco/blood, commit 302a713fa5f2)
// @cap/ui-host — 100% Pure Safe Strict-RAII External RGBA8888/BGRA8888 Surface Bridge (`ImageId.external`)
// Designed for CapSurf, CapEDA, and CapBIM to composite rendered viewport surfaces into @cap/ui windows.

import * as sys from "./_sys.cp";
import * as bridge from "./_bridge.cp";
import { HostError, ImageInst, NativeHostWindow } from "./host.cp";

pub err ExternalSurfaceError {
    InvalidSlot,
    InvalidDimensions,
    BufferTooSmall,
    HostNotAlive,
    UploadFailed,
}

/// Validated external texture slot index (`1..UI_MAX_EXTERNAL`, i.e. 1..64).
pub struct ExternalSurfaceSlot {
    pub index: u32 = 1;

    pub static fn init(slot: u32): ExternalSurfaceSlot ! ExternalSurfaceError {
        if (slot < 1 || slot > sys.UI_MAX_EXTERNAL) return ExternalSurfaceError.InvalidSlot;
        return ExternalSurfaceSlot{ index: slot };
    }

    /// Returns the encoded `ImageInst.image` ID (`UI_IMAGE_EXTERNAL | slot`).
    pub fn imageId(): u32 {
        return sys.UI_IMAGE_EXTERNAL | _.index;
    }
}

pub struct ExternalSurfaceInfo {
    pub width: u32 = 0;
    pub height: u32 = 0;
    pub generation: u64 = 0;
    pub bound: bool = false;
}

/// Safe Strict-RAII bridge binding one external texture slot (`1..64`) on a `NativeHostWindow`.
/// Automatically clears the bound slot on scope exit via `~init()`.
pub struct ExternalSurfaceBridge {
    pub host_handle: u64 = 0;
    pub slot: ExternalSurfaceSlot = ExternalSurfaceSlot{ index: 1 };
    pub width: u32 = 0;
    pub height: u32 = 0;
    pub generation: u64 = 0;
    pub bound: bool = false;

    pub static fn attach(window: NativeHostWindow, slot_index: u32): ExternalSurfaceBridge ! ExternalSurfaceError {
        if (!window.isAlive()) return ExternalSurfaceError.HostNotAlive;
        const s = ExternalSurfaceSlot.init(slot_index)?;
        return ExternalSurfaceBridge{
            host_handle: window.rawHandle(),
            slot: s,
            width: 0,
            height: 0,
            generation: 0,
            bound: false,
        };
    }

    /// Uploads tightly-packed or custom-stride RGBA8888 pixels (e.g. CapSurf framebuffer tile).
    pub fn uploadRgba(*_, rgba: []const u8, width: u32, height: u32, stride_bytes: u32): u64 ! ExternalSurfaceError {
        return _.uploadPixels(rgba, width, height, stride_bytes, sys.UI_PIXEL_RGBA8);
    }

    /// Uploads BGRA8888 pixels (e.g. Skia/Metal/D3D12 native surface readback).
    pub fn uploadBgra(*_, bgra: []const u8, width: u32, height: u32, stride_bytes: u32): u64 ! ExternalSurfaceError {
        return _.uploadPixels(bgra, width, height, stride_bytes, sys.UI_PIXEL_BGRA8);
    }

    pub fn uploadPixels(*_, pixels: []const u8, width: u32, height: u32, stride_bytes: u32, order: u32): u64 ! ExternalSurfaceError {
        if (_.host_handle == 0) return ExternalSurfaceError.HostNotAlive;
        if (width == 0 || height == 0) return ExternalSurfaceError.InvalidDimensions;
        const min_stride: u32 = width * 4;
        const eff_stride: u32 = if (stride_bytes == 0) min_stride else stride_bytes;
        if (eff_stride < min_stride) return ExternalSurfaceError.InvalidDimensions;
        const required: usize = (eff_stride as usize) * (height as usize);
        if (pixels.len < required) return ExternalSurfaceError.BufferTooSmall;
        const gen = bridge.setExternalSurface(_.host_handle, _.slot.index as u64, pixels, width, height, eff_stride, order);
        if (gen == 0) return ExternalSurfaceError.UploadFailed;
        _.width = width;
        _.height = height;
        _.generation = gen;
        _.bound = true;
        return gen;
    }

    /// Queries live host-side metadata for this external surface slot.
    pub fn queryInfo(): ExternalSurfaceInfo {
        if (_.host_handle == 0) return ExternalSurfaceInfo{};
        let w: u32 = 0;
        let h: u32 = 0;
        let g: u64 = 0;
        const ok = bridge.externalSurfaceInfo(_.host_handle, _.slot.index as u64, &w, &h, &g);
        return ExternalSurfaceInfo{
            width: w,
            height: h,
            generation: g,
            bound: ok != 0,
        };
    }

    /// Builds a ready-to-submit `ImageInst` targeting this external slot on the requested layer & band.
    pub fn makeImageInst(x: f32, y: f32, w: f32, h: f32, band: u32, overlay: bool, alpha: f32): ImageInst {
        const flags: u32 = (if (overlay) sys.UI_QUAD_OVERLAY else 0) | ((band << sys.UI_DRAW_BAND_SHIFT) & sys.UI_DRAW_BAND_MASK);
        const a16: f16 = @floatCast(alpha);
        return ImageInst{
            rect: .{ x, y, w, h },
            clip: .{ 0.0, 0.0, 0.0, 0.0 },
            uv: .{ 0.0, 0.0, 1.0, 1.0 },
            tint: .{ a16, a16, a16, a16 },
            image: _.slot.imageId(),
            flags: flags,
        };
    }

    /// Explicitly unbinds and frees the host-side backing storage for this slot.
    pub fn clear(*_) {
        if (_.bound && _.host_handle != 0) {
            * = bridge.clearExternalSurface(_.host_handle, _.slot.index as u64);
            _.bound = false;
            _.width = 0;
            _.height = 0;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.clear();
        _.host_handle = 0;
    }
}
