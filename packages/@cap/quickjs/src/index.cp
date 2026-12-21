// Source: quickjs-ng/quickjs (MIT)
// @cap/quickjs — Safe RAII CP wrapper over slimmed QuickJS-NG ES2023/ES2024 JavaScript engine
// Supports built-in filesystem ESM loader (./, ../, node_modules), virtual modules, and custom loader/transpiler callbacks.

const std = @import("std");
import {
    ModuleLoaderFn,
    cp_qjs_version,
    cp_qjs_alloc,
    cp_qjs_free_str,
    cp_qjs_new,
    cp_qjs_free,
    cp_qjs_set_timeout_ms,
    cp_qjs_run_gc,
    cp_qjs_add_virtual_module,
    cp_qjs_set_module_loader,
    cp_qjs_set_global_str,
    cp_qjs_eval,
} from "./_quickjs.cp";

pub type ModuleLoaderCallback = ModuleLoaderFn;

pub err QuickJsError {
    InitFailed,
    EvalFailed,
    InvalidHandle,
    SetGlobalFailed,
    VirtualModuleFailed,
    OutOfMemory,
}

fn toCString(alloc: std.mem.Allocator, s: []const u8): ([:0]u8)! {
    let buf = alloc.allocSentinel(u8, s.len, 0) catch return QuickJsError.OutOfMemory;
    @memcpy(buf[0..s.len], s);
    return buf;
}

/// Returns QuickJS-NG engine version string (e.g. "0.18.0").
pub fn version(): []const u8 {
    let ptr: ([*]const u8)? = null;
    let len: usize = 0;
    unsafe { cp_qjs_version(&ptr, &len); }
    if (p := ptr) {
        return p[0..len];
    }
    return "quickjs-ng";
}

/// Allocate a C-heap buffer owned by `@cap/quickjs` for returning transpiled JS source
/// from a custom `ModuleLoaderCallback`. The runtime frees it automatically after compilation.
pub fn allocModuleBuffer(src: []const u8): ([*]u8)? {
    let ptr: ([*]u8)? = null;
    unsafe { ptr = cp_qjs_alloc(src.len); }
    if (p := ptr) {
        if (src.len > 0) {
            @memcpy(p[0..src.len], src);
        }
        return p;
    }
    return null;
}

/// Isolated JavaScript runtime + context (RAII). Call `deinit()` when finished.
/// Automatically enables filesystem ESM resolution (`./`, `../`, `node_modules/package.json`).
pub struct JsEngine {
    handle: usize,

    /// Create a new sandboxed JS engine. Pass `0` for default unlimited memory/stack.
    pub static fn init(memory_limit_bytes: usize, max_stack_bytes: usize): JsEngine! {
        let h: usize = 0;
        unsafe { h = cp_qjs_new(memory_limit_bytes, max_stack_bytes); }
        if (h == 0) {
            return QuickJsError.InitFailed;
        }
        return JsEngine { handle: h };
    }

    /// Set execution timeout in milliseconds (`0` disables timeout). Prevents infinite loops.
    pub fn setTimeoutMs(timeout_ms: u64) {
        if (_.handle != 0) {
            unsafe { cp_qjs_set_timeout_ms(_.handle, timeout_ms); }
        }
    }

    /// Trigger garbage collection.
    pub fn runGc() {
        if (_.handle != 0) {
            unsafe { cp_qjs_run_gc(_.handle); }
        }
    }

    /// Register an in-memory virtual ES module (e.g. `"node:test"`, `"node:assert"`).
    /// Re-registering the same `name` overwrites the previous module source.
    pub fn addVirtualModule(alloc: std.mem.Allocator, name: []const u8, code: []const u8): void! {
        if (_.handle == 0) {
            return QuickJsError.InvalidHandle;
        }
        let cname = toCString(alloc, name)?;
        defer { unsafe { alloc.free(cname); } }
        let rc: i32 = 0;
        unsafe { rc = cp_qjs_add_virtual_module(_.handle, cname.ptr, code.ptr, code.len); }
        if (rc != 0) {
            return QuickJsError.VirtualModuleFailed;
        }
    }

    /// Register an optional custom ESM loader / transpiler callback (e.g. transpiling `.ts`/`.tsx` via `@cap/swc`).
    /// Resolution order: 1) virtual modules -> 2) custom callback (return 0 + `allocModuleBuffer` to override, non-zero to fallback) -> 3) filesystem.
    pub fn setModuleLoader(cb: ModuleLoaderCallback?, userdata: usize) {
        if (_.handle != 0) {
            unsafe { cp_qjs_set_module_loader(_.handle, cb, userdata); }
        }
    }

    /// Set a global string property on `globalThis[key] = val`.
    pub fn setGlobalString(alloc: std.mem.Allocator, key: []const u8, val: []const u8): void! {
        if (_.handle == 0) {
            return QuickJsError.InvalidHandle;
        }
        let ckey = toCString(alloc, key)?;
        defer { unsafe { alloc.free(ckey); } }
        let rc: i32 = 0;
        unsafe { rc = cp_qjs_set_global_str(_.handle, ckey.ptr, val.ptr, val.len); }
        if (rc != 0) {
            return QuickJsError.SetGlobalFailed;
        }
    }

    fn evalInternal(alloc: std.mem.Allocator, code: []const u8, filename: []const u8, is_module: i32, as_json: i32): ([]u8)! {
        if (_.handle == 0) {
            return QuickJsError.InvalidHandle;
        }
        let cfname = toCString(alloc, filename)?;
        defer { unsafe { alloc.free(cfname); } }

        let val_ptr: ([*]u8)? = null;
        let val_len: usize = 0;
        let err_ptr: ([*]u8)? = null;
        let err_len: usize = 0;

        let rc: i32 = 0;
        unsafe {
            rc = cp_qjs_eval(
                _.handle,
                code.ptr,
                code.len,
                cfname.ptr,
                is_module,
                as_json,
                &val_ptr,
                &val_len,
                &err_ptr,
                &err_len,
            );
        }
        defer {
            if (vp := val_ptr) {
                unsafe { cp_qjs_free_str(@intFromPtr(vp)); }
            }
            if (ep := err_ptr) {
                unsafe { cp_qjs_free_str(@intFromPtr(ep)); }
            }
        }

        if (rc != 0) {
            if (ep := err_ptr) {
                std.debug.print("[quickjs eval error] {s}\n", .{ep[0..err_len]});
            }
            return QuickJsError.EvalFailed;
        }
        if (vp := val_ptr) {
            return unsafe { alloc.dupe(u8, vp[0..val_len]) } catch return QuickJsError.OutOfMemory;
        }
        return unsafe { alloc.dupe(u8, "") } catch return QuickJsError.OutOfMemory;
    }

    /// Evaluate a classic JS script and drain pending Promise microtasks; returns result as string.
    /// Caller owns returned slice (`alloc.free(res)`).
    pub fn eval(alloc: std.mem.Allocator, code: []const u8, filename: []const u8): ([]u8)! {
        return _.evalInternal(alloc, code, filename, 0, 0);
    }

    /// Evaluate an ES module (resolving relative `./`, `../`, virtual modules, and custom loader callbacks)
    /// and drain pending microtasks. Rejected module promises return `QuickJsError.EvalFailed`.
    pub fn evalModule(alloc: std.mem.Allocator, code: []const u8, filename: []const u8): ([]u8)! {
        return _.evalInternal(alloc, code, filename, 1, 0);
    }

    /// Evaluate a JS expression/script and return `JSON.stringify(result)`.
    pub fn evalJson(alloc: std.mem.Allocator, code: []const u8, filename: []const u8): ([]u8)! {
        return _.evalInternal(alloc, code, filename, 0, 1);
    }

    pub fn deinit(*_) {
        if (_.handle != 0) {
            unsafe { cp_qjs_free(_.handle); }
            _.handle = 0;
        }
    }
}

/// One-shot convenience helper: spin up a temporary sandboxed JsEngine (16 MB cap), evaluate `code`, and return string result.
pub fn evalOnce(alloc: std.mem.Allocator, code: []const u8): ([]u8)! {
    let eng = try JsEngine.init(16 * 1024 * 1024, 512 * 1024);
    defer eng.deinit();
    return eng.eval(alloc, code, "<eval>");
}
