// Source: crates.io/rolldown (https://github.com/rolldown/rolldown, MIT) | Class B Native Rust cdylib + pure-CP plugin pipeline
// @cap/rolldown — Safe RAII CP wrapper over native Rust Rolldown bundler (zero Node.js)
// License: MIT

const std = @import("std");
import {
    cp_rolldown_version,
    cp_rolldown_bundle,
    cp_rolldown_free,
} from "./_rolldown.cp";

export {
    PluginPipelineError,
    AliasEntry,
    resolveAliasPath,
    AssetQueryKind,
    ParsedAssetQuery,
    parseAssetQuery,
    guessAssetMimeType,
    transformAssetModule,
    ManualChunkRule,
    assignManualChunk,
    CssModuleEntry,
    CssExtractCollector,
    ResolveIdFn,
    LoadFn,
    TransformFn,
    GenerateBundleFn,
    RolldownPlugin,
    RolldownPluginPipeline,
} from "./plugins.cp";

pub err RolldownError {
    BundleFailed,
    OutOfMemory,
}

pub fn version(): []const u8 {
    let ptr: ([*]const u8)? = null;
    let len: usize = 0;
    unsafe { cp_rolldown_version(&ptr, &len); }
    if (p := ptr) {
        return p[0..len];
    }
    return "rolldown";
}

/// Run a full native Rust Rolldown bundle from a JSON configuration string.
/// Example config JSON:
/// `{"cwd":"./app","input":"./src/index.js","dir":"dist","format":"esm","minify":true}`
/// Caller owns the returned bundle report JSON slice (`alloc.free(report)`).
pub fn bundle(
    alloc: std.mem.Allocator,
    config_json: []const u8,
): ([]u8)! {
    let out_json_ptr: ([*]u8)? = null;
    let out_json_len: usize = 0;
    let out_err_ptr: ([*]u8)? = null;
    let out_err_len: usize = 0;

    let rc: i32 = 0;
    unsafe {
        rc = cp_rolldown_bundle(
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
            cp_rolldown_free(out_json_ptr, out_json_len);
            cp_rolldown_free(out_err_ptr, out_err_len);
        }
    }

    if (rc != 0) {
        if (ep := out_err_ptr) {
            std.debug.print("[rolldown bundle error] {s}\n", .{ep[0..out_err_len]});
        }
        return RolldownError.BundleFailed;
    }

    if (jp := out_json_ptr) {
        return unsafe { alloc.dupe(u8, jp[0..out_json_len]) } catch return RolldownError.OutOfMemory;
    }
    return unsafe { alloc.dupe(u8, "{}") } catch return RolldownError.OutOfMemory;
}

/// Convenience helper: bundle `input` inside `cwd` into `out_dir` (ESM format).
pub fn bundleEntry(
    alloc: std.mem.Allocator,
    cwd: []const u8,
    input: []const u8,
    out_dir: []const u8,
    minify: bool,
): ([]u8)! {
    const min_str = if (minify) "true" else "false";
    const cfg = std.fmt.allocPrint(
        alloc,
        "{{\"cwd\":\"{s}\",\"input\":\"{s}\",\"dir\":\"{s}\",\"format\":\"esm\",\"minify\":{s}}}",
        .{ cwd, input, out_dir, min_str },
    ) catch return RolldownError.OutOfMemory;
    defer { unsafe { alloc.free(cfg); } }
    return bundle(alloc, cfg);
}
