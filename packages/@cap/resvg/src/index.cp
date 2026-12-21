// @cap/resvg — Safe RAII CP wrapper over Rust-compiled resvg + cap:task Plugin
// License: MPL-2.0

const std = @import("std");
import {
    cp_resvg_version,
    cp_resvg_render_png,
    cp_resvg_free,
} from "./_resvg.cp";
import { VinylFile, TaskPlugin } from "cap:task";

pub err ResvgError {
    RenderFailed,
    OutOfMemory,
}

pub fn version(): []const u8 {
    let ptr: ([*]const u8)? = null;
    let len: usize = 0;
    unsafe { cp_resvg_version(&ptr, &len); }
    if (p := ptr) {
        return p[0..len];
    }
    return "resvg";
}

/// Render an SVG string to PNG bytes using native Rust resvg + tiny-skia.
/// Pass `width = 0` and/or `height = 0` to use the SVG's intrinsic dimensions (or scale proportionally).
/// Caller owns the returned slice and must free it with `alloc.free(...)`.
/// Thread-safe for multi-threaded `cap:task` pipelines.
pub fn renderPng(
    alloc: std.mem.Allocator,
    svg: []const u8,
    width: u32,
    height: u32,
): []u8! {
    let out_ptr: ([*]u8)? = null;
    let out_len: usize = 0;
    let out_err_ptr: ([*]u8)? = null;
    let out_err_len: usize = 0;

    let rc: i32 = 0;
    unsafe {
        rc = cp_resvg_render_png(
            svg.ptr,
            svg.len,
            width,
            height,
            &out_ptr,
            &out_len,
            &out_err_ptr,
            &out_err_len,
        );
    }
    defer {
        unsafe {
            cp_resvg_free(out_ptr, out_len);
            cp_resvg_free(out_err_ptr, out_err_len);
        }
    }

    if (rc != 0) {
        if (ep := out_err_ptr) {
            std.debug.print("[resvg render error] {s}\n", .{ep[0..out_err_len]});
        }
        return ResvgError.RenderFailed;
    }

    if (op := out_ptr) {
        return unsafe { alloc.dupe(u8, op[0..out_len]) } catch return ResvgError.OutOfMemory;
    }
    return ResvgError.RenderFailed;
}

// ============================================================================
// cap:task TaskPlugin Adapter
// ============================================================================

fn svgToPngVinyl(alloc: std.mem.Allocator, file: *VinylFile): anyerror!void {
    if (!std.mem.eql(u8, file.extname(), ".svg")) return;

    const png = renderPng(alloc, file.contents, 0, 0)?;
    defer { unsafe { alloc.free(png); } }

    file.setContents(alloc, png)?;
    file.setExtname(alloc, ".png")?;
}

/// Returns a `cap:task` `TaskPlugin` that renders `.svg` files to `.png`
/// in parallel across OS threads using native Rust resvg.
pub fn svgToPngPlugin(): TaskPlugin {
    return TaskPlugin{
        .name = "resvg",
        .transform = &svgToPngVinyl,
    };
}
