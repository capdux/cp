// @cap/oxlint — Safe RAII CP wrapper over Oxc Rust linter + cap:task multi-threaded plugin
// License: MIT

const std = @import("std");
import {
    cp_oxlint_version,
    cp_oxlint_lint,
    cp_oxlint_free,
} from "./_oxlint.cp";
import { VinylFile, TaskPlugin } from "cap:task";

pub err OxlintError {
    InternalError,
    LintViolationsFound,
    OutOfMemory,
}

pub struct LintResult {
    pub count: usize,
    pub report_json: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.report_json.len > 0) unsafe { alloc.free(_.report_json); }
        _.report_json = &.{};
        _.count = 0;
    }
}

pub const DEFAULT_LINT_OPTS: []const u8 = "{\"allow_console\":false}";

pub fn version(): []const u8 {
    let ptr: ([*]const u8)? = null;
    let len: usize = 0;
    unsafe { cp_oxlint_version(&ptr, &len); }
    if (p := ptr) {
        return p[0..len];
    }
    return "oxlint";
}

/// Lint a JS/TS/JSX/TSX source string using native Rust Oxc parser + semantic + AST visitor.
/// Thread-safe for multi-threaded `cap:task` pipelines.
pub fn lint(
    alloc: std.mem.Allocator,
    code: []const u8,
    filename: []const u8,
    opts_json: []const u8,
): LintResult! {
    let out_json_ptr: ([*]u8)? = null;
    let out_json_len: usize = 0;
    let out_err_ptr: ([*]u8)? = null;
    let out_err_len: usize = 0;

    let rc: i32 = 0;
    unsafe {
        rc = cp_oxlint_lint(
            code.ptr,
            code.len,
            filename.ptr,
            filename.len,
            opts_json.ptr,
            opts_json.len,
            &out_json_ptr,
            &out_json_len,
            &out_err_ptr,
            &out_err_len,
        );
    }
    defer {
        unsafe {
            cp_oxlint_free(out_json_ptr, out_json_len);
            cp_oxlint_free(out_err_ptr, out_err_len);
        }
    }

    if (rc < 0) {
        if (ep := out_err_ptr) {
            std.debug.print("[oxlint internal error] {s}\n", .{ep[0..out_err_len]});
        }
        return OxlintError.InternalError;
    }

    let json_copy: []u8 = if (jp := out_json_ptr)
        (unsafe { alloc.dupe(u8, jp[0..out_json_len]) } catch return OxlintError.OutOfMemory)
    else
        (unsafe { alloc.dupe(u8, "{}") } catch return OxlintError.OutOfMemory);

    return LintResult{
        .count = @intCast(rc),
        .report_json = json_copy,
    };
}

// ============================================================================
// cap:task TaskPlugin Adapter
// ============================================================================

fn oxlintVinyl(alloc: std.mem.Allocator, file: *VinylFile): anyerror!void {
    const ext = file.extname();
    const is_js_ts =
        std.mem.eql(u8, ext, ".ts") or std.mem.eql(u8, ext, ".tsx") or
        std.mem.eql(u8, ext, ".js") or std.mem.eql(u8, ext, ".jsx") or
        std.mem.eql(u8, ext, ".mts") or std.mem.eql(u8, ext, ".mjs");
    if (!is_js_ts) return;

    let res = lint(alloc, file.contents, file.path, DEFAULT_LINT_OPTS)?;
    defer res.deinit(alloc);

    if (res.count > 0) {
        std.debug.print("[oxlint] {s}: {d} issue(s) -> {s}\n", .{ file.path, res.count, res.report_json });
        return OxlintError.LintViolationsFound;
    }
}

/// Returns a `cap:task` `TaskPlugin` that lints `.ts/.tsx/.js/.jsx` files concurrently
/// across OS threads and fails the pipeline if any lint violations are detected.
pub fn oxlintPlugin(): TaskPlugin {
    return TaskPlugin{
        .name = "oxlint",
        .transform = &oxlintVinyl,
    };
}
