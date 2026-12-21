// @cap/lightningcss — Safe RAII CP wrapper over Rust-compiled LightningCSS + cap:task Plugin
// License: MPL-2.0

const std = @import("std");
import {
    cp_lcss_version,
    cp_lcss_transform,
    cp_lcss_bundle,
    cp_lcss_free,
} from "./_lightningcss.cp";
import { VinylFile, TaskPlugin } from "cap:task";

pub err LightningCssError {
    TransformFailed,
    BundleFailed,
    OutOfMemory,
}

pub struct CssOutput {
    pub code: []u8,
    pub map: ([]u8)? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.code.len > 0) unsafe { alloc.free(_.code); }
        if (m := _.map) {
            if (m.len > 0) unsafe { alloc.free(m); }
        }
        _.code = &.{};
        _.map = null;
    }
}

pub const DEFAULT_MINIFY_OPTS: []const u8 =
    "{\"minify\":true,\"source_map\":true,\"targets\":\">= 0.25%\"}";

pub const DEFAULT_TRANSFORM_OPTS: []const u8 =
    "{\"minify\":false,\"source_map\":true,\"targets\":\">= 0.25%\"}";

pub fn version(): []const u8 {
    let ptr: ([*]const u8)? = null;
    let len: usize = 0;
    unsafe { cp_lcss_version(&ptr, &len); }
    if (p := ptr) {
        return p[0..len];
    }
    return "lightningcss";
}

/// Transform and optionally minify CSS using native Rust LightningCSS.
/// Thread-safe for multi-threaded `cap:task` pipelines.
pub fn transform(
    alloc: std.mem.Allocator,
    code: []const u8,
    filename: []const u8,
    opts_json: []const u8,
): CssOutput! {
    let out_code_ptr: ([*]u8)? = null;
    let out_code_len: usize = 0;
    let out_map_ptr: ([*]u8)? = null;
    let out_map_len: usize = 0;
    let out_err_ptr: ([*]u8)? = null;
    let out_err_len: usize = 0;

    let rc: i32 = 0;
    unsafe {
        rc = cp_lcss_transform(
            code.ptr,
            code.len,
            filename.ptr,
            filename.len,
            opts_json.ptr,
            opts_json.len,
            &out_code_ptr,
            &out_code_len,
            &out_map_ptr,
            &out_map_len,
            &out_err_ptr,
            &out_err_len,
        );
    }
    defer {
        unsafe {
            cp_lcss_free(out_code_ptr, out_code_len);
            cp_lcss_free(out_map_ptr, out_map_len);
            cp_lcss_free(out_err_ptr, out_err_len);
        }
    }

    if (rc != 0) {
        if (ep := out_err_ptr) {
            std.debug.print("[lightningcss transform error] {s}\n", .{ep[0..out_err_len]});
        }
        return LightningCssError.TransformFailed;
    }

    let code_copy: []u8 = if (cp := out_code_ptr)
        (unsafe { alloc.dupe(u8, cp[0..out_code_len]) } catch return LightningCssError.OutOfMemory)
    else
        (unsafe { alloc.dupe(u8, "") } catch return LightningCssError.OutOfMemory);
    errdefer { unsafe { alloc.free(code_copy); } }

    let map_copy: ([]u8)? = null;
    if (mp := out_map_ptr) {
        if (out_map_len > 0) {
            map_copy = unsafe { alloc.dupe(u8, mp[0..out_map_len]) } catch return LightningCssError.OutOfMemory;
        }
    }

    return CssOutput{
        .code = code_copy,
        .map = map_copy,
    };
}

/// Bundle a CSS entry file (resolving `@import` chains) using native Rust LightningCSS.
pub fn bundle(
    alloc: std.mem.Allocator,
    entry_path: []const u8,
    opts_json: []const u8,
): CssOutput! {
    let out_code_ptr: ([*]u8)? = null;
    let out_code_len: usize = 0;
    let out_map_ptr: ([*]u8)? = null;
    let out_map_len: usize = 0;
    let out_err_ptr: ([*]u8)? = null;
    let out_err_len: usize = 0;

    let rc: i32 = 0;
    unsafe {
        rc = cp_lcss_bundle(
            entry_path.ptr,
            entry_path.len,
            opts_json.ptr,
            opts_json.len,
            &out_code_ptr,
            &out_code_len,
            &out_map_ptr,
            &out_map_len,
            &out_err_ptr,
            &out_err_len,
        );
    }
    defer {
        unsafe {
            cp_lcss_free(out_code_ptr, out_code_len);
            cp_lcss_free(out_map_ptr, out_map_len);
            cp_lcss_free(out_err_ptr, out_err_len);
        }
    }

    if (rc != 0) {
        if (ep := out_err_ptr) {
            std.debug.print("[lightningcss bundle error] {s}\n", .{ep[0..out_err_len]});
        }
        return LightningCssError.BundleFailed;
    }

    let code_copy: []u8 = if (cp := out_code_ptr)
        (unsafe { alloc.dupe(u8, cp[0..out_code_len]) } catch return LightningCssError.OutOfMemory)
    else
        (unsafe { alloc.dupe(u8, "") } catch return LightningCssError.OutOfMemory);
    errdefer { unsafe { alloc.free(code_copy); } }

    let map_copy: ([]u8)? = null;
    if (mp := out_map_ptr) {
        if (out_map_len > 0) {
            map_copy = unsafe { alloc.dupe(u8, mp[0..out_map_len]) } catch return LightningCssError.OutOfMemory;
        }
    }

    return CssOutput{
        .code = code_copy,
        .map = map_copy,
    };
}

// ============================================================================
// cap:task TaskPlugin Adapter
// ============================================================================

fn lightningCssVinyl(alloc: std.mem.Allocator, file: *VinylFile): anyerror!void {
    if (!std.mem.eql(u8, file.extname(), ".css")) return;

    let out = transform(alloc, file.contents, file.path, DEFAULT_MINIFY_OPTS)?;
    defer out.deinit(alloc);

    file.setContents(alloc, out.code)?;
    if (m := out.map) {
        file.setSourceMap(alloc, m)?;
    }
}

/// Returns a `cap:task` `TaskPlugin` that lowers modern CSS (nesting, vendor prefixes),
/// minifies `.css` files, and emits SourceMaps in parallel across OS threads.
pub fn lightningCssPlugin(): TaskPlugin {
    return TaskPlugin{
        .name = "lightningcss",
        .transform = &lightningCssVinyl,
    };
}
