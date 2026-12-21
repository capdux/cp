// Source: crates.io/usvg@0.51.0 (https://github.com/linebender/resvg, Apache-2.0 OR MIT) | Class B Native Rust cdylib
// @cap/usvg — Safe RAII CP wrapper over native Rust usvg SVG parser & simplifier

const std = @import("std");
import {
    cp_usvg_version,
    cp_usvg_simplify,
    cp_usvg_size,
    cp_usvg_free,
} from "./_usvg.cp";

pub err UsvgError {
    ParseFailed,
    OutOfMemory,
}

pub struct SvgSize {
    width: f32,
    height: f32,
}

pub fn version(): []const u8 {
    let ptr: ([*]const u8)? = null;
    let len: usize = 0;
    unsafe { cp_usvg_version(&ptr, &len); }
    if (p := ptr) {
        return p[0..len];
    }
    return "usvg";
}

/// Parse and simplify an SVG document using native Rust usvg.
/// Caller owns the returned slice (`alloc.free(out)`).
pub fn simplify(alloc: std.mem.Allocator, svg: []const u8): ([]u8)! {
    let out_svg_ptr: ([*]u8)? = null;
    let out_svg_len: usize = 0;
    let out_err_ptr: ([*]u8)? = null;
    let out_err_len: usize = 0;

    let rc: i32 = 0;
    unsafe {
        rc = cp_usvg_simplify(
            svg.ptr,
            svg.len,
            &out_svg_ptr,
            &out_svg_len,
            &out_err_ptr,
            &out_err_len,
        );
    }
    defer {
        unsafe {
            cp_usvg_free(out_svg_ptr, out_svg_len);
            cp_usvg_free(out_err_ptr, out_err_len);
        }
    }

    if (rc != 0) {
        if (ep := out_err_ptr) {
            std.debug.print("[usvg simplify error] {s}\n", .{ep[0..out_err_len]});
        }
        return UsvgError.ParseFailed;
    }

    if (sp := out_svg_ptr) {
        return unsafe { alloc.dupe(u8, sp[0..out_svg_len]) } catch return UsvgError.OutOfMemory;
    }
    return unsafe { alloc.dupe(u8, "") } catch return UsvgError.OutOfMemory;
}

/// Parse an SVG document and return its resolved viewport width & height.
pub fn getSize(svg: []const u8): SvgSize! {
    let w: f32 = 0.0;
    let h: f32 = 0.0;
    let out_err_ptr: ([*]u8)? = null;
    let out_err_len: usize = 0;

    let rc: i32 = 0;
    unsafe {
        rc = cp_usvg_size(
            svg.ptr,
            svg.len,
            &w,
            &h,
            &out_err_ptr,
            &out_err_len,
        );
    }
    defer {
        unsafe {
            cp_usvg_free(out_err_ptr, out_err_len);
        }
    }

    if (rc != 0) {
        if (ep := out_err_ptr) {
            std.debug.print("[usvg getSize error] {s}\n", .{ep[0..out_err_len]});
        }
        return UsvgError.ParseFailed;
    }

    return SvgSize{ .width = w, .height = h };
}
