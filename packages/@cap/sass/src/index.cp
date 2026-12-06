// @cap/sass — Safe RAII CP wrapper over Rust-compiled Grass (Sass/SCSS) + cap:task Plugin
// License: MIT

const std = @import("std");
import {
    cp_sass_version,
    cp_sass_compile,
    cp_sass_compile_file,
    cp_sass_free,
} from "./_sass.cp";
import { VinylFile, TaskPlugin } from "cap:task";

pub err SassError {
    CompileFailed,
    OutOfMemory,
}

pub struct SassOutput {
    pub css: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.css.len > 0) alloc.free(_.css);
        _.css = &.{};
    }
}

pub const DEFAULT_OPTS: []const u8 = "{\"compressed\":false}";
pub const COMPRESSED_OPTS: []const u8 = "{\"compressed\":true}";
pub const INDENTED_OPTS: []const u8 = "{\"compressed\":false,\"indented\":true}";

pub fn version(): []const u8 {
    let ptr: ([*]const u8)? = null;
    let len: usize = 0;
    unsafe { cp_sass_version(&ptr, &len); }
    if (p := ptr) {
        return p[0..len];
    }
    return "grass";
}

/// Compile SCSS/Sass source string to CSS using native Rust Grass.
/// Thread-safe for multi-threaded `cap:task` pipelines.
pub fn compile(
    alloc: std.mem.Allocator,
    code: []const u8,
    opts_json: []const u8,
): SassOutput! {
    let out_css_ptr: ([*]u8)? = null;
    let out_css_len: usize = 0;
    let out_err_ptr: ([*]u8)? = null;
    let out_err_len: usize = 0;

    let rc: i32 = 0;
    unsafe {
        rc = cp_sass_compile(
            code.ptr,
            code.len,
            opts_json.ptr,
            opts_json.len,
            &out_css_ptr,
            &out_css_len,
            &out_err_ptr,
            &out_err_len,
        );
    }
    defer {
        unsafe {
            cp_sass_free(out_css_ptr, out_css_len);
            cp_sass_free(out_err_ptr, out_err_len);
        }
    }

    if (rc != 0) {
        if (ep := out_err_ptr) {
            std.debug.print("[sass compile error] {s}\n", .{ep[0..out_err_len]});
        }
        return SassError.CompileFailed;
    }

    let css_copy: []u8 = if (cp := out_css_ptr)
        (alloc.dupe(u8, cp[0..out_css_len]) catch return SassError.OutOfMemory)
    else
        (alloc.dupe(u8, "") catch return SassError.OutOfMemory);

    return SassOutput{
        .css = css_copy,
    };
}

/// Compile an SCSS/Sass file from disk to CSS using native Rust Grass.
pub fn compileFile(
    alloc: std.mem.Allocator,
    path: []const u8,
    opts_json: []const u8,
): SassOutput! {
    let out_css_ptr: ([*]u8)? = null;
    let out_css_len: usize = 0;
    let out_err_ptr: ([*]u8)? = null;
    let out_err_len: usize = 0;

    let rc: i32 = 0;
    unsafe {
        rc = cp_sass_compile_file(
            path.ptr,
            path.len,
            opts_json.ptr,
            opts_json.len,
            &out_css_ptr,
            &out_css_len,
            &out_err_ptr,
            &out_err_len,
        );
    }
    defer {
        unsafe {
            cp_sass_free(out_css_ptr, out_css_len);
            cp_sass_free(out_err_ptr, out_err_len);
        }
    }

    if (rc != 0) {
        if (ep := out_err_ptr) {
            std.debug.print("[sass compileFile error] {s}\n", .{ep[0..out_err_len]});
        }
        return SassError.CompileFailed;
    }

    let css_copy: []u8 = if (cp := out_css_ptr)
        (alloc.dupe(u8, cp[0..out_css_len]) catch return SassError.OutOfMemory)
    else
        (alloc.dupe(u8, "") catch return SassError.OutOfMemory);

    return SassOutput{
        .css = css_copy,
    };
}

// ============================================================================
// cap:task TaskPlugin Adapter
// ============================================================================

fn sassVinyl(alloc: std.mem.Allocator, file: *VinylFile): anyerror!void {
    const ext = file.extname();
    const is_scss = std.mem.eql(u8, ext, ".scss");
    const is_sass = std.mem.eql(u8, ext, ".sass");
    if (!is_scss && !is_sass) return;

    const opts = if (is_sass) INDENTED_OPTS else DEFAULT_OPTS;
    let out = compile(alloc, file.contents, opts)?;
    defer out.deinit(alloc);

    file.setContents(alloc, out.css)?;
    file.setExtname(alloc, ".css")?;
}

/// Returns a `cap:task` `TaskPlugin` that compiles `.scss`/`.sass` files to CSS
/// and renames their extension to `.css` in parallel across OS threads.
pub fn sassPlugin(): TaskPlugin {
    return TaskPlugin{
        .name = "sass",
        .transform = &sassVinyl,
    };
}
