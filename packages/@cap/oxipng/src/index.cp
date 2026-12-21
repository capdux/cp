// @cap/oxipng — Safe RAII CP wrapper over Rust-compiled oxipng + cap:task Plugin
// License: MIT

const std = @import("std");
import {
    cp_oxipng_version,
    cp_oxipng_optimize,
    cp_oxipng_free,
} from "./_oxipng.cp";
import { VinylFile, TaskPlugin } from "cap:task";

pub err OxipngError {
    OptimizeFailed,
    OutOfMemory,
}

pub const DEFAULT_LEVEL: u8 = 2;

pub fn version(): []const u8 {
    let ptr: ([*]const u8)? = null;
    let len: usize = 0;
    unsafe { cp_oxipng_version(&ptr, &len); }
    if (p := ptr) {
        return p[0..len];
    }
    return "oxipng";
}

/// Losslessly optimize PNG bytes in memory using native Rust oxipng.
/// `level` is the preset optimization level (0..=6, default 2).
/// Caller owns the returned slice and must free it with `alloc.free(...)`.
/// Thread-safe for multi-threaded `cap:task` pipelines.
pub fn optimize(
    alloc: std.mem.Allocator,
    png_bytes: []const u8,
    level: u8,
): []u8! {
    let out_ptr: ([*]u8)? = null;
    let out_len: usize = 0;
    let out_err_ptr: ([*]u8)? = null;
    let out_err_len: usize = 0;

    let rc: i32 = 0;
    unsafe {
        rc = cp_oxipng_optimize(
            png_bytes.ptr,
            png_bytes.len,
            level,
            &out_ptr,
            &out_len,
            &out_err_ptr,
            &out_err_len,
        );
    }
    defer {
        unsafe {
            cp_oxipng_free(out_ptr, out_len);
            cp_oxipng_free(out_err_ptr, out_err_len);
        }
    }

    if (rc != 0) {
        if (ep := out_err_ptr) {
            std.debug.print("[oxipng optimize error] {s}\n", .{ep[0..out_err_len]});
        }
        return OxipngError.OptimizeFailed;
    }

    if (op := out_ptr) {
        return unsafe { alloc.dupe(u8, op[0..out_len]) } catch return OxipngError.OutOfMemory;
    }
    return OxipngError.OptimizeFailed;
}

// ============================================================================
// cap:task TaskPlugin Adapter
// ============================================================================

fn oxipngVinyl(alloc: std.mem.Allocator, file: *VinylFile): anyerror!void {
    if (!std.mem.eql(u8, file.extname(), ".png")) return;

    const optimized = optimize(alloc, file.contents, DEFAULT_LEVEL)?;
    defer { unsafe { alloc.free(optimized); } }

    file.setContents(alloc, optimized)?;
}

/// Returns a `cap:task` `TaskPlugin` that losslessly optimizes `.png` files
/// in parallel across OS threads using native Rust oxipng.
pub fn oxipngPlugin(): TaskPlugin {
    return TaskPlugin{
        .name = "oxipng",
        .transform = &oxipngVinyl,
    };
}
