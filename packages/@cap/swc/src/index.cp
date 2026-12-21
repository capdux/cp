// @cap/swc — Safe RAII CP wrapper over Rust-compiled SWC (libcp_swc.so) + cap:task Plugins
// Zero-port architecture: calls native Rust SWC cdylib directly via C-ABI, thread-safe for parallel builds.
// License: Apache-2.0

const std = @import("std");
import {
    cp_swc_version,
    cp_swc_transform,
    cp_swc_minify,
    cp_swc_free,
} from "./_swc.cp";
import { VinylFile, TaskPlugin } from "cap:task";

pub err SwcError {
    TransformFailed,
    MinifyFailed,
    OutOfMemory,
}

/// Owned output from `transform` or `minify` (allocated in CP allocator; call `deinit` or use RAII).
pub struct SwcOutput {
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

/// Returns the linked SWC engine version string (e.g. "swc-61.0.0").
pub fn version(): []const u8 {
    let ptr: ([*]const u8)? = null;
    let len: usize = 0;
    unsafe {
        cp_swc_version(&ptr, &len);
    }
    if (p := ptr) {
        return p[0..len];
    }
    return "swc";
}

/// Default SWC transform options JSON for TypeScript/TSX -> ES2022 JS with SourceMap.
pub const DEFAULT_TS_OPTS: []const u8 =
    "{\"jsc\":{\"parser\":{\"syntax\":\"typescript\",\"tsx\":true},\"target\":\"es2022\"},\"sourceMaps\":true}";

/// Default SWC transform options JSON for JavaScript/JSX -> ES2022 JS with SourceMap.
pub const DEFAULT_JS_OPTS: []const u8 =
    "{\"jsc\":{\"parser\":{\"syntax\":\"ecmascript\",\"jsx\":true},\"target\":\"es2022\"},\"sourceMaps\":true}";

/// Default SWC minify options JSON (compress + mangle + ES module support).
pub const DEFAULT_MINIFY_OPTS: []const u8 =
    "{\"compress\":true,\"mangle\":true,\"module\":true,\"sourceMap\":false}";

/// Transform JS/TS/JSX/TSX source code using native Rust SWC.
/// Thread-safe: safe to invoke concurrently from multiple OS threads (e.g. `cap:task` `pipeParallel`).
pub fn transform(
    alloc: std.mem.Allocator,
    code: []const u8,
    filename: []const u8,
    opts_json: []const u8,
): SwcOutput! {
    let out_code_ptr: ([*]u8)? = null;
    let out_code_len: usize = 0;
    let out_map_ptr: ([*]u8)? = null;
    let out_map_len: usize = 0;
    let out_err_ptr: ([*]u8)? = null;
    let out_err_len: usize = 0;

    let rc: i32 = 0;
    unsafe {
        rc = cp_swc_transform(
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
            cp_swc_free(out_code_ptr, out_code_len);
            cp_swc_free(out_map_ptr, out_map_len);
            cp_swc_free(out_err_ptr, out_err_len);
        }
    }

    if (rc != 0) {
        if (ep := out_err_ptr) {
            std.debug.print("[swc transform error] {s}\n", .{ep[0..out_err_len]});
        }
        return SwcError.TransformFailed;
    }

    let code_copy: []u8 = if (cp := out_code_ptr)
        (unsafe { alloc.dupe(u8, cp[0..out_code_len]) } catch return SwcError.OutOfMemory)
    else
        (unsafe { alloc.dupe(u8, "") } catch return SwcError.OutOfMemory);
    errdefer { unsafe { alloc.free(code_copy); } }

    let map_copy: ([]u8)? = null;
    if (mp := out_map_ptr) {
        if (out_map_len > 0) {
            map_copy = unsafe { alloc.dupe(u8, mp[0..out_map_len]) } catch return SwcError.OutOfMemory;
        }
    }

    return SwcOutput{
        .code = code_copy,
        .map = map_copy,
    };
}

/// Minify JavaScript source code using native Rust SWC.
/// Thread-safe: safe to invoke concurrently from multiple OS threads.
pub fn minify(
    alloc: std.mem.Allocator,
    code: []const u8,
    opts_json: []const u8,
): SwcOutput! {
    let out_code_ptr: ([*]u8)? = null;
    let out_code_len: usize = 0;
    let out_map_ptr: ([*]u8)? = null;
    let out_map_len: usize = 0;
    let out_err_ptr: ([*]u8)? = null;
    let out_err_len: usize = 0;

    let rc: i32 = 0;
    unsafe {
        rc = cp_swc_minify(
            code.ptr,
            code.len,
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
            cp_swc_free(out_code_ptr, out_code_len);
            cp_swc_free(out_map_ptr, out_map_len);
            cp_swc_free(out_err_ptr, out_err_len);
        }
    }

    if (rc != 0) {
        if (ep := out_err_ptr) {
            std.debug.print("[swc minify error] {s}\n", .{ep[0..out_err_len]});
        }
        return SwcError.MinifyFailed;
    }

    let code_copy: []u8 = if (cp := out_code_ptr)
        (unsafe { alloc.dupe(u8, cp[0..out_code_len]) } catch return SwcError.OutOfMemory)
    else
        (unsafe { alloc.dupe(u8, "") } catch return SwcError.OutOfMemory);
    errdefer { unsafe { alloc.free(code_copy); } }

    let map_copy: ([]u8)? = null;
    if (mp := out_map_ptr) {
        if (out_map_len > 0) {
            map_copy = unsafe { alloc.dupe(u8, mp[0..out_map_len]) } catch return SwcError.OutOfMemory;
        }
    }

    return SwcOutput{
        .code = code_copy,
        .map = map_copy,
    };
}

// ============================================================================
// cap:task TaskPlugin Adapters (drop-in for VinylPipeline.usePlugin(..., N))
// ============================================================================

fn swcTransformVinyl(alloc: std.mem.Allocator, file: *VinylFile): anyerror!void {
    const ext = file.extname();
    const is_ts = std.mem.eql(u8, ext, ".ts") or std.mem.eql(u8, ext, ".tsx") or std.mem.eql(u8, ext, ".mts");
    const is_js = std.mem.eql(u8, ext, ".js") or std.mem.eql(u8, ext, ".jsx") or std.mem.eql(u8, ext, ".mjs");
    if (!is_ts and !is_js) return;

    const opts = if (is_ts) DEFAULT_TS_OPTS else DEFAULT_JS_OPTS;
    let out = transform(alloc, file.contents, file.path, opts)?;
    defer out.deinit(alloc);

    file.setContents(alloc, out.code)?;
    if (m := out.map) {
        file.setSourceMap(alloc, m)?;
    }
    if (is_ts) {
        file.setExtname(alloc, ".js")?;
    }
}

fn swcMinifyVinyl(alloc: std.mem.Allocator, file: *VinylFile): anyerror!void {
    const ext = file.extname();
    if (!std.mem.eql(u8, ext, ".js") and !std.mem.eql(u8, ext, ".mjs")) return;

    let out = minify(alloc, file.contents, DEFAULT_MINIFY_OPTS)?;
    defer out.deinit(alloc);

    file.setContents(alloc, out.code)?;
    if (m := out.map) {
        file.setSourceMap(alloc, m)?;
    }
}

/// Returns a `cap:task` `TaskPlugin` that transpiles `.ts`/`.tsx`/`.js`/`.jsx` files
/// to ES2022 JS with SourceMaps using native multi-threaded Rust SWC.
pub fn swcTransformPlugin(): TaskPlugin {
    return TaskPlugin{
        .name = "swc-transform",
        .transform = &swcTransformVinyl,
    };
}

/// Returns a `cap:task` `TaskPlugin` that minifies `.js`/`.mjs` files using native Rust SWC.
pub fn swcMinifyPlugin(): TaskPlugin {
    return TaskPlugin{
        .name = "swc-minify",
        .transform = &swcMinifyVinyl,
    };
}
