// @cap/oxc-resolver — Safe RAII CP wrapper over Rust-compiled oxc_resolver
// License: MIT

const std = @import("std");
import {
    cp_resolver_version,
    cp_resolver_resolve,
    cp_resolver_free,
} from "./_resolver.cp";

pub err ResolverError {
    ResolveFailed,
    OutOfMemory,
}

pub fn version(): []const u8 {
    let ptr: ([*]const u8)? = null;
    let len: usize = 0;
    unsafe { cp_resolver_version(&ptr, &len); }
    if (p := ptr) {
        return p[0..len];
    }
    return "oxc_resolver";
}

/// Resolve a module specifier from `dir` using native Rust `oxc_resolver`.
/// Supports ESM, CJS, `package.json` `exports`, and `.ts`/`.tsx`/`.js`/`.jsx`/`.json` extensions.
/// Caller owns the returned slice and must free it with `alloc.free(...)`.
pub fn resolve(
    alloc: std.mem.Allocator,
    dir: []const u8,
    specifier: []const u8,
): []u8! {
    let out_path_ptr: ([*]u8)? = null;
    let out_path_len: usize = 0;
    let out_err_ptr: ([*]u8)? = null;
    let out_err_len: usize = 0;

    let rc: i32 = 0;
    unsafe {
        rc = cp_resolver_resolve(
            dir.ptr,
            dir.len,
            specifier.ptr,
            specifier.len,
            &out_path_ptr,
            &out_path_len,
            &out_err_ptr,
            &out_err_len,
        );
    }
    defer {
        unsafe {
            cp_resolver_free(out_path_ptr, out_path_len);
            cp_resolver_free(out_err_ptr, out_err_len);
        }
    }

    if (rc != 0) {
        if (ep := out_err_ptr) {
            std.debug.print("[oxc-resolver error] {s}\n", .{ep[0..out_err_len]});
        }
        return ResolverError.ResolveFailed;
    }

    if (pp := out_path_ptr) {
        return unsafe { alloc.dupe(u8, pp[0..out_path_len]) } catch return ResolverError.OutOfMemory;
    }
    return ResolverError.ResolveFailed;
}
