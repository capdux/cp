// @cap/minify-html — Safe RAII CP wrapper over Rust-compiled minify-html + cap:task Plugin
// License: MIT

const std = @import("std");
import {
    cp_mhtml_version,
    cp_mhtml_minify,
    cp_mhtml_free,
} from "./_minify_html.cp";
import { VinylFile, TaskPlugin } from "cap:task";

pub err MinifyHtmlError {
    MinifyFailed,
    OutOfMemory,
}

pub const DEFAULT_MINIFY_OPTS: []const u8 =
    "{\"minify_js\":true,\"minify_css\":true,\"keep_comments\":false}";

pub fn version(): []const u8 {
    let ptr: ([*]const u8)? = null;
    let len: usize = 0;
    unsafe { cp_mhtml_version(&ptr, &len); }
    if (p := ptr) {
        return p[0..len];
    }
    return "minify-html";
}

/// Minify HTML (including inline `<script>` JS and inline `<style>` CSS) using native Rust minify-html.
/// Thread-safe for multi-threaded `cap:task` pipelines.
pub fn minify(
    alloc: std.mem.Allocator,
    code: []const u8,
    opts_json: []const u8,
): []u8! {
    let out_code_ptr: ([*]u8)? = null;
    let out_code_len: usize = 0;
    let out_err_ptr: ([*]u8)? = null;
    let out_err_len: usize = 0;

    let rc: i32 = 0;
    unsafe {
        rc = cp_mhtml_minify(
            code.ptr,
            code.len,
            opts_json.ptr,
            opts_json.len,
            &out_code_ptr,
            &out_code_len,
            &out_err_ptr,
            &out_err_len,
        );
    }
    defer {
        unsafe {
            cp_mhtml_free(out_code_ptr, out_code_len);
            cp_mhtml_free(out_err_ptr, out_err_len);
        }
    }

    if (rc != 0) {
        if (ep := out_err_ptr) {
            std.debug.print("[minify-html error] {s}\n", .{ep[0..out_err_len]});
        }
        return MinifyHtmlError.MinifyFailed;
    }

    if (cp := out_code_ptr) {
        return unsafe { alloc.dupe(u8, cp[0..out_code_len]) } catch return MinifyHtmlError.OutOfMemory;
    }
    return unsafe { alloc.dupe(u8, "") } catch return MinifyHtmlError.OutOfMemory;
}

// ============================================================================
// cap:task TaskPlugin Adapter
// ============================================================================

fn minifyHtmlVinyl(alloc: std.mem.Allocator, file: *VinylFile): anyerror!void {
    const ext = file.extname();
    if (!std.mem.eql(u8, ext, ".html") && !std.mem.eql(u8, ext, ".htm")) return;

    const out = minify(alloc, file.contents, DEFAULT_MINIFY_OPTS)?;
    defer { unsafe { alloc.free(out); } }

    file.setContents(alloc, out)?;
}

/// Returns a `cap:task` `TaskPlugin` that minifies `.html` and `.htm` files
/// (including inline `<script>` JS and `<style>` CSS) in parallel across OS threads.
pub fn minifyHtmlPlugin(): TaskPlugin {
    return TaskPlugin{
        .name = "minify-html",
        .transform = &minifyHtmlVinyl,
    };
}
