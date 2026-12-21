// @cap/oxfmt — Safe RAII CP wrapper over official Oxc Formatter (oxfmt) + cap:task multi-threaded plugin
// License: MIT

const std = @import("std");
import {
    cp_oxfmt_version,
    cp_oxfmt_format,
    cp_oxfmt_free,
} from "./_oxfmt.cp";
import { VinylFile, TaskPlugin } from "cap:task";

pub err OxfmtError {
    FormatFailed,
    OutOfMemory,
}

pub const DEFAULT_OPTS: []const u8 =
    "{\"printWidth\":100,\"tabWidth\":2,\"semi\":true,\"singleQuote\":false}";

pub const SINGLE_QUOTE_NO_SEMI_OPTS: []const u8 =
    "{\"printWidth\":100,\"tabWidth\":2,\"semi\":false,\"singleQuote\":true,\"bracketSpacing\":false}";

pub fn version(): []const u8 {
    let ptr: ([*]const u8)? = null;
    let len: usize = 0;
    unsafe { cp_oxfmt_version(&ptr, &len); }
    if (p := ptr) {
        return p[0..len];
    }
    return "oxfmt";
}

/// Format JS/TS/JSX/TSX source code using official Rust `oxc_formatter` (Oxfmt).
/// Caller owns returned formatted slice (`alloc.free(res)`). Thread-safe for multi-threaded pipelines.
pub fn format(
    alloc: std.mem.Allocator,
    code: []const u8,
    filename: []const u8,
    opts_json: []const u8,
): ([]u8)! {
    let out_code_ptr: ([*]u8)? = null;
    let out_code_len: usize = 0;
    let out_err_ptr: ([*]u8)? = null;
    let out_err_len: usize = 0;

    let rc: i32 = 0;
    unsafe {
        rc = cp_oxfmt_format(
            code.ptr,
            code.len,
            filename.ptr,
            filename.len,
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
            cp_oxfmt_free(out_code_ptr, out_code_len);
            cp_oxfmt_free(out_err_ptr, out_err_len);
        }
    }

    if (rc != 0) {
        if (ep := out_err_ptr) {
            std.debug.print("[oxfmt error] {s}: {s}\n", .{ filename, ep[0..out_err_len] });
        }
        return OxfmtError.FormatFailed;
    }

    if (cp := out_code_ptr) {
        return unsafe { alloc.dupe(u8, cp[0..out_code_len]) } catch return OxfmtError.OutOfMemory;
    }
    return unsafe { alloc.dupe(u8, "") } catch return OxfmtError.OutOfMemory;
}

/// Returns `true` if `code` is already formatted according to `opts_json` (`oxfmt --check`).
pub fn check(
    alloc: std.mem.Allocator,
    code: []const u8,
    filename: []const u8,
    opts_json: []const u8,
): bool! {
    const formatted = format(alloc, code, filename, opts_json)?;
    defer { unsafe { alloc.free(formatted); } }
    return std.mem.eql(u8, code, formatted);
}

// ============================================================================
// cap:task TaskPlugin Adapter
// ============================================================================

fn oxfmtVinyl(alloc: std.mem.Allocator, file: *VinylFile): anyerror!void {
    const ext = file.extname();
    const is_js_ts =
        std.mem.eql(u8, ext, ".js") or std.mem.eql(u8, ext, ".ts") or
        std.mem.eql(u8, ext, ".jsx") or std.mem.eql(u8, ext, ".tsx") or
        std.mem.eql(u8, ext, ".mjs") or std.mem.eql(u8, ext, ".cjs") or
        std.mem.eql(u8, ext, ".mts") or std.mem.eql(u8, ext, ".cts");
    if (!is_js_ts) return;

    const formatted = format(alloc, file.contents, file.path, DEFAULT_OPTS)?;
    defer { unsafe { alloc.free(formatted); } }
    file.setContents(alloc, formatted)?;
}

/// Returns a `cap:task` `TaskPlugin` that formats `.js/.ts/.jsx/.tsx` files concurrently
/// across OS threads using official Oxfmt.
pub fn oxfmtPlugin(): TaskPlugin {
    return TaskPlugin{
        .name = "oxfmt",
        .transform = &oxfmtVinyl,
    };
}
