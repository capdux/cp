// @cap/tailwind — Safe RAII CP wrapper over native Rust Tailwind CSS v4 + cap:task plugin
// License: Apache-2.0

const std = @import("std");
import {
    cp_tw_version,
    cp_tw_compile,
    cp_tw_scan_and_compile,
    cp_tw_free,
} from "./_tailwind.cp";
import { VinylFile, TaskPlugin } from "cap:task";

pub err TailwindError {
    CompileFailed,
    OutOfMemory,
}

pub const DEFAULT_MINIFY_OPTS: []const u8 = "{\"minify\":true}";
pub const DEFAULT_DEV_OPTS: []const u8 = "{\"minify\":false}";

pub fn version(): []const u8 {
    let ptr: ([*]const u8)? = null;
    let len: usize = 0;
    unsafe { cp_tw_version(&ptr, &len); }
    if (p := ptr) {
        return p[0..len];
    }
    return "tailwindcss-4";
}

/// Compile Tailwind CSS v4 from input CSS (e.g. `@import "tailwindcss";`) and candidate class list.
/// Caller owns returned CSS slice (`alloc.free(css)`). Thread-safe for multi-threaded pipelines.
pub fn compile(
    alloc: std.mem.Allocator,
    css: []const u8,
    candidates: []const u8,
    opts_json: []const u8,
): ([]u8)! {
    let out_css_ptr: ([*]u8)? = null;
    let out_css_len: usize = 0;
    let out_err_ptr: ([*]u8)? = null;
    let out_err_len: usize = 0;

    let rc: i32 = 0;
    unsafe {
        rc = cp_tw_compile(
            css.ptr,
            css.len,
            candidates.ptr,
            candidates.len,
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
            cp_tw_free(out_css_ptr, out_css_len);
            cp_tw_free(out_err_ptr, out_err_len);
        }
    }

    if (rc != 0) {
        if (ep := out_err_ptr) {
            std.debug.print("[tailwind compile error] {s}\n", .{ep[0..out_err_len]});
        }
        return TailwindError.CompileFailed;
    }

    if (cp := out_css_ptr) {
        return unsafe { alloc.dupe(u8, cp[0..out_css_len]) } catch return TailwindError.OutOfMemory;
    }
    return unsafe { alloc.dupe(u8, "") } catch return TailwindError.OutOfMemory;
}

/// Scan `scan_dir` using native Rust `tailwindcss-oxide` Scanner, extract utility classes,
/// and compile Tailwind CSS v4.
pub fn scanAndCompile(
    alloc: std.mem.Allocator,
    css: []const u8,
    scan_dir: []const u8,
    opts_json: []const u8,
): ([]u8)! {
    let out_css_ptr: ([*]u8)? = null;
    let out_css_len: usize = 0;
    let out_err_ptr: ([*]u8)? = null;
    let out_err_len: usize = 0;

    let rc: i32 = 0;
    unsafe {
        rc = cp_tw_scan_and_compile(
            css.ptr,
            css.len,
            scan_dir.ptr,
            scan_dir.len,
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
            cp_tw_free(out_css_ptr, out_css_len);
            cp_tw_free(out_err_ptr, out_err_len);
        }
    }

    if (rc != 0) {
        if (ep := out_err_ptr) {
            std.debug.print("[tailwind scanAndCompile error] {s}\n", .{ep[0..out_err_len]});
        }
        return TailwindError.CompileFailed;
    }

    if (cp := out_css_ptr) {
        return unsafe { alloc.dupe(u8, cp[0..out_css_len]) } catch return TailwindError.OutOfMemory;
    }
    return unsafe { alloc.dupe(u8, "") } catch return TailwindError.OutOfMemory;
}

// ============================================================================
// cap:task TaskPlugin Adapter
// ============================================================================

fn tailwindVinyl(alloc: std.mem.Allocator, file: *VinylFile): anyerror!void {
    if (!std.mem.eql(u8, file.extname(), ".css")) return;
    if (std.mem.indexOf(u8, file.contents, "tailwindcss") == null and
        std.mem.indexOf(u8, file.contents, "@tailwind") == null and
        std.mem.indexOf(u8, file.contents, "@theme") == null)
    {
        return;
    }

    const scan_dir = if (file.base.len > 0) file.base else file.dirname();
    const out_css = scanAndCompile(alloc, file.contents, scan_dir, DEFAULT_MINIFY_OPTS)?;
    defer { unsafe { alloc.free(out_css); } }

    file.setContents(alloc, out_css)?;
}

/// Returns a `cap:task` `TaskPlugin` that compiles Tailwind CSS v4 entry stylesheets
/// by scanning sibling source files via `tailwindcss-oxide` and minifying via LightningCSS.
pub fn tailwindPlugin(): TaskPlugin {
    return TaskPlugin{
        .name = "tailwind-v4",
        .transform = &tailwindVinyl,
    };
}
