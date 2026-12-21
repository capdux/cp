// @cap/rspack — Safe RAII CP wrapper over native Rust Rspack bundler (zero Node.js)
// License: MIT

const std = @import("std");
import {
    cp_rspack_version,
    cp_rspack_build,
    cp_rspack_free,
} from "./_rspack.cp";

pub err RspackError {
    BuildFailed,
    OutOfMemory,
}

pub fn version(): []const u8 {
    let ptr: ([*]const u8)? = null;
    let len: usize = 0;
    unsafe { cp_rspack_version(&ptr, &len); }
    if (p := ptr) {
        return p[0..len];
    }
    return "rspack";
}

/// Run a full native Rust Rspack build from a JSON configuration string.
/// Example config JSON:
/// `{"context":"./app","entry":"./src/index.js","output_path":"./dist","output_filename":"bundle.js","mode":"production","sourcemap":true}`
/// Caller owns the returned build report JSON slice (`alloc.free(report)`).
pub fn build(
    alloc: std.mem.Allocator,
    config_json: []const u8,
): ([]u8)! {
    let out_json_ptr: ([*]u8)? = null;
    let out_json_len: usize = 0;
    let out_err_ptr: ([*]u8)? = null;
    let out_err_len: usize = 0;

    let rc: i32 = 0;
    unsafe {
        rc = cp_rspack_build(
            config_json.ptr,
            config_json.len,
            &out_json_ptr,
            &out_json_len,
            &out_err_ptr,
            &out_err_len,
        );
    }
    defer {
        unsafe {
            cp_rspack_free(out_json_ptr, out_json_len);
            cp_rspack_free(out_err_ptr, out_err_len);
        }
    }

    if (rc != 0) {
        if (ep := out_err_ptr) {
            std.debug.print("[rspack build error] {s}\n", .{ep[0..out_err_len]});
        }
        return RspackError.BuildFailed;
    }

    if (jp := out_json_ptr) {
        return unsafe { alloc.dupe(u8, jp[0..out_json_len]) } catch return RspackError.OutOfMemory;
    }
    return unsafe { alloc.dupe(u8, "{}") } catch return RspackError.OutOfMemory;
}

/// Convenience helper for `cap:task` tasks: bundle `entry` inside `context_dir` into `out_dir/out_filename`.
pub fn bundleEntry(
    alloc: std.mem.Allocator,
    context_dir: []const u8,
    entry: []const u8,
    out_dir: []const u8,
    out_filename: []const u8,
    sourcemap: bool,
): ([]u8)! {
    const sm_str = if (sourcemap) "true" else "false";
    const cfg = std.fmt.allocPrint(
        alloc,
        "{{\"context\":\"{s}\",\"entry\":\"{s}\",\"output_path\":\"{s}\",\"output_filename\":\"{s}\",\"mode\":\"production\",\"sourcemap\":{s}}}",
        .{ context_dir, entry, out_dir, out_filename, sm_str },
    ) catch return RspackError.OutOfMemory;
    defer { unsafe { alloc.free(cfg); } }
    return build(alloc, cfg);
}
