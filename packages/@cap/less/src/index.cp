// @cap/less — Safe RAII CP wrapper over native Rust Less compiler (undercoat) + cap:task plugin
// License: MIT

const std = @import("std");
import {
    cp_less_version,
    cp_less_compile,
    cp_less_free,
} from "./_less.cp";
import { VinylFile, TaskPlugin } from "cap:task";

pub err LessError {
    CompileFailed,
    OutOfMemory,
}

pub struct LessOutput {
    pub css: []u8,
    pub map: ([]u8)? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.css.len > 0) unsafe { alloc.free(_.css); }
        if (m := _.map) {
            if (m.len > 0) unsafe { alloc.free(m); }
        }
        _.css = &.{};
        _.map = null;
    }
}

pub const DEFAULT_LESS_OPTS: []const u8 = "{\"source_map\":false,\"paths\":[\"cap_modules\",\"node_modules\"]}";
pub const DEFAULT_LESS_SOURCEMAP_OPTS: []const u8 = "{\"source_map\":true,\"paths\":[\"cap_modules\",\"node_modules\"]}";

pub fn version(): []const u8 {
    let ptr: ([*]const u8)? = null;
    let len: usize = 0;
    unsafe { cp_less_version(&ptr, &len); }
    if (p := ptr) {
        return p[0..len];
    }
    return "less";
}

/// Compile Less source string to CSS (+ optional SourceMap v3) using native Rust `undercoat`.
/// Thread-safe for multi-threaded `cap:task` pipelines.
pub fn compile(
    alloc: std.mem.Allocator,
    code: []const u8,
    filename: []const u8,
    opts_json: []const u8,
): LessOutput! {
    let out_css_ptr: ([*]u8)? = null;
    let out_css_len: usize = 0;
    let out_map_ptr: ([*]u8)? = null;
    let out_map_len: usize = 0;
    let out_err_ptr: ([*]u8)? = null;
    let out_err_len: usize = 0;

    let rc: i32 = 0;
    unsafe {
        rc = cp_less_compile(
            code.ptr,
            code.len,
            filename.ptr,
            filename.len,
            opts_json.ptr,
            opts_json.len,
            &out_css_ptr,
            &out_css_len,
            &out_map_ptr,
            &out_map_len,
            &out_err_ptr,
            &out_err_len,
        );
    }
    defer {
        unsafe {
            cp_less_free(out_css_ptr, out_css_len);
            cp_less_free(out_map_ptr, out_map_len);
            cp_less_free(out_err_ptr, out_err_len);
        }
    }

    if (rc != 0) {
        if (ep := out_err_ptr) {
            std.debug.print("[less compile error] {s}: {s}\n", .{ filename, ep[0..out_err_len] });
        }
        return LessError.CompileFailed;
    }

    let css_copy: []u8 = if (cp := out_css_ptr)
        (unsafe { alloc.dupe(u8, cp[0..out_css_len]) } catch return LessError.OutOfMemory)
    else
        (unsafe { alloc.dupe(u8, "") } catch return LessError.OutOfMemory);
    errdefer { unsafe { alloc.free(css_copy); } }

    let map_copy: ([]u8)? = null;
    if (mp := out_map_ptr) {
        if (out_map_len > 0) {
            map_copy = unsafe { alloc.dupe(u8, mp[0..out_map_len]) } catch return LessError.OutOfMemory;
        }
    }

    return LessOutput{
        .css = css_copy,
        .map = map_copy,
    };
}

// ============================================================================
// cap:task TaskPlugin Adapter (drop-in replacement for gulp-less)
// ============================================================================

fn lessVinyl(alloc: std.mem.Allocator, file: *VinylFile): anyerror!void {
    if (!std.mem.eql(u8, file.extname(), ".less")) return;

    let out = compile(alloc, file.contents, file.path, DEFAULT_LESS_SOURCEMAP_OPTS)?;
    defer out.deinit(alloc);

    file.setContents(alloc, out.css)?;
    if (m := out.map) {
        file.setSourceMap(alloc, m)?;
    }
    file.setExtname(alloc, ".css")?;
}

/// Returns a `cap:task` `TaskPlugin` that compiles `.less` VinylFiles to `.css` + SourceMap
/// concurrently across OS threads.
pub fn lessPlugin(): TaskPlugin {
    return TaskPlugin{
        .name = "less",
        .transform = &lessVinyl,
    };
}
