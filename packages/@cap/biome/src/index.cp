// @cap/biome — Safe RAII CP wrapper over native Rust Biome JS/TS/JSON formatter + cap:task Plugin
// License: MIT

const std = @import("std");
import {
    cp_biome_version,
    cp_biome_format_js,
    cp_biome_format_json,
    cp_biome_free,
} from "./_biome.cp";
import { VinylFile, TaskPlugin } from "cap:task";

pub err BiomeError {
    FormatFailed,
    OutOfMemory,
}

pub fn version(): []const u8 {
    let ptr: ([*]const u8)? = null;
    let len: usize = 0;
    unsafe { cp_biome_version(&ptr, &len); }
    if (p := ptr) {
        return p[0..len];
    }
    return "biome";
}

/// Format JS/TS/JSX/TSX source code using native Rust Biome.
/// Thread-safe for multi-threaded `cap:task` pipelines.
/// Caller owns the returned slice (`alloc.free(out)`).
pub fn formatJs(
    alloc: std.mem.Allocator,
    code: []const u8,
    filename: []const u8,
): ([]u8)! {
    let out_code_ptr: ([*]u8)? = null;
    let out_code_len: usize = 0;
    let out_err_ptr: ([*]u8)? = null;
    let out_err_len: usize = 0;

    let rc: i32 = 0;
    unsafe {
        rc = cp_biome_format_js(
            code.ptr,
            code.len,
            filename.ptr,
            filename.len,
            &out_code_ptr,
            &out_code_len,
            &out_err_ptr,
            &out_err_len,
        );
    }
    defer {
        unsafe {
            cp_biome_free(out_code_ptr, out_code_len);
            cp_biome_free(out_err_ptr, out_err_len);
        }
    }

    if (rc != 0) {
        if (ep := out_err_ptr) {
            std.debug.print("[biome formatJs error] {s}\n", .{ep[0..out_err_len]});
        }
        return BiomeError.FormatFailed;
    }

    if (cp := out_code_ptr) {
        return unsafe { alloc.dupe(u8, cp[0..out_code_len]) } catch return BiomeError.OutOfMemory;
    }
    return unsafe { alloc.dupe(u8, "") } catch return BiomeError.OutOfMemory;
}

/// Format JSON source code using native Rust Biome.
/// Thread-safe for multi-threaded `cap:task` pipelines.
/// Caller owns the returned slice (`alloc.free(out)`).
pub fn formatJson(
    alloc: std.mem.Allocator,
    code: []const u8,
): ([]u8)! {
    let out_code_ptr: ([*]u8)? = null;
    let out_code_len: usize = 0;
    let out_err_ptr: ([*]u8)? = null;
    let out_err_len: usize = 0;

    let rc: i32 = 0;
    unsafe {
        rc = cp_biome_format_json(
            code.ptr,
            code.len,
            &out_code_ptr,
            &out_code_len,
            &out_err_ptr,
            &out_err_len,
        );
    }
    defer {
        unsafe {
            cp_biome_free(out_code_ptr, out_code_len);
            cp_biome_free(out_err_ptr, out_err_len);
        }
    }

    if (rc != 0) {
        if (ep := out_err_ptr) {
            std.debug.print("[biome formatJson error] {s}\n", .{ep[0..out_err_len]});
        }
        return BiomeError.FormatFailed;
    }

    if (cp := out_code_ptr) {
        return unsafe { alloc.dupe(u8, cp[0..out_code_len]) } catch return BiomeError.OutOfMemory;
    }
    return unsafe { alloc.dupe(u8, "") } catch return BiomeError.OutOfMemory;
}

// ============================================================================
// cap:task TaskPlugin Adapter
// ============================================================================

fn isJsLikeExt(ext: []const u8): bool {
    return std.mem.eql(u8, ext, ".js") or
        std.mem.eql(u8, ext, ".ts") or
        std.mem.eql(u8, ext, ".jsx") or
        std.mem.eql(u8, ext, ".tsx") or
        std.mem.eql(u8, ext, ".mjs") or
        std.mem.eql(u8, ext, ".cjs") or
        std.mem.eql(u8, ext, ".mts") or
        std.mem.eql(u8, ext, ".cts");
}

fn biomeFormatVinyl(alloc: std.mem.Allocator, file: *VinylFile): anyerror!void {
    const ext = file.extname();
    if (isJsLikeExt(ext)) {
        const formatted = formatJs(alloc, file.contents, file.path)?;
        defer { unsafe { alloc.free(formatted); } }
        file.setContents(alloc, formatted)?;
    } else if (std.mem.eql(u8, ext, ".json")) {
        const formatted = formatJson(alloc, file.contents)?;
        defer { unsafe { alloc.free(formatted); } }
        file.setContents(alloc, formatted)?;
    }
}

/// Returns a `cap:task` `TaskPlugin` that formats `.js/.ts/.jsx/.tsx/.json` files
/// in parallel across OS threads using native Rust Biome.
pub fn biomeFormatPlugin(): TaskPlugin {
    return TaskPlugin{
        .name = "biome-format",
        .transform = &biomeFormatVinyl,
    };
}
