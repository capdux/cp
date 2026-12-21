// @cap/mdx — Safe RAII CP wrapper over Rust-compiled mdxjs-rs + cap:task Plugin
// License: MIT

const std = @import("std");
import {
    cp_mdx_version,
    cp_mdx_compile,
    cp_mdx_free,
} from "./_mdx.cp";
import { VinylFile, TaskPlugin } from "cap:task";

pub err MdxError {
    CompileFailed,
    OutOfMemory,
}

pub struct MdxOutput {
    pub code: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.code.len > 0) unsafe { alloc.free(_.code); }
        _.code = &.{};
    }
}

pub const DEFAULT_OPTS: []const u8 = "{\"jsx\":false}";
pub const JSX_OPTS: []const u8 = "{\"jsx\":true}";

pub fn version(): []const u8 {
    let ptr: ([*]const u8)? = null;
    let len: usize = 0;
    unsafe { cp_mdx_version(&ptr, &len); }
    if (p := ptr) {
        return p[0..len];
    }
    return "mdxjs";
}

/// Compile MDX source string to JSX/JS using native Rust mdxjs-rs.
/// Thread-safe for multi-threaded `cap:task` pipelines.
pub fn compile(
    alloc: std.mem.Allocator,
    code: []const u8,
    opts_json: []const u8,
): MdxOutput! {
    let out_js_ptr: ([*]u8)? = null;
    let out_js_len: usize = 0;
    let out_err_ptr: ([*]u8)? = null;
    let out_err_len: usize = 0;

    let rc: i32 = 0;
    unsafe {
        rc = cp_mdx_compile(
            code.ptr,
            code.len,
            opts_json.ptr,
            opts_json.len,
            &out_js_ptr,
            &out_js_len,
            &out_err_ptr,
            &out_err_len,
        );
    }
    defer {
        unsafe {
            cp_mdx_free(out_js_ptr, out_js_len);
            cp_mdx_free(out_err_ptr, out_err_len);
        }
    }

    if (rc != 0) {
        if (ep := out_err_ptr) {
            std.debug.print("[mdx compile error] {s}\n", .{ep[0..out_err_len]});
        }
        return MdxError.CompileFailed;
    }

    let code_copy: []u8 = if (cp := out_js_ptr)
        (unsafe { alloc.dupe(u8, cp[0..out_js_len]) } catch return MdxError.OutOfMemory)
    else
        (unsafe { alloc.dupe(u8, "") } catch return MdxError.OutOfMemory);

    return MdxOutput{
        .code = code_copy,
    };
}

// ============================================================================
// cap:task TaskPlugin Adapter
// ============================================================================

fn mdxVinyl(alloc: std.mem.Allocator, file: *VinylFile): anyerror!void {
    if (!std.mem.eql(u8, file.extname(), ".mdx")) return;

    let out = compile(alloc, file.contents, JSX_OPTS)?;
    defer out.deinit(alloc);

    file.setContents(alloc, out.code)?;
    file.setExtname(alloc, ".jsx")?;
}

/// Returns a `cap:task` `TaskPlugin` that compiles `.mdx` files to JSX
/// and renames their extension to `.jsx` in parallel across OS threads.
pub fn mdxPlugin(): TaskPlugin {
    return TaskPlugin{
        .name = "mdx",
        .transform = &mdxVinyl,
    };
}
