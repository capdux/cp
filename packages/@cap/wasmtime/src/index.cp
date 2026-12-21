// Source: crates.io/wasmtime@51.0.1 (https://github.com/bytecodealliance/wasmtime, Apache-2.0 WITH LLVM-exception) | Class B Native Rust cdylib
const std = @import("std");
import {
    cp_wasmtime_version,
    cp_wasmtime_engine_new,
    cp_wasmtime_engine_free,
    cp_wasmtime_module_compile,
    cp_wasmtime_module_free,
    cp_wasmtime_module_exports,
    cp_wasmtime_call_i32_0,
    cp_wasmtime_call_i32_2,
    cp_wasmtime_call_i64_1,
    cp_wasmtime_free,
} from "./_wasmtime.cp";

pub err WasmtimeError {
    EngineFailed,
    CompileFailed,
    CallFailed,
    OutOfMemory,
}

pub fn version(): []const u8 {
    let ptr: ([*]const u8)? = null;
    let len: usize = 0;
    unsafe { cp_wasmtime_version(&ptr, &len); }
    if (p := ptr) return p[0..len];
    return "wasmtime";
}

pub struct WasmModule {
    handle: (*anyopaque)?,

    pub fn deinit(*_) {
        if (_.handle != null) {
            unsafe { cp_wasmtime_module_free(_.handle); }
            _.handle = null;
        }
    }

    pub fn exports(alloc: std.mem.Allocator): ![]u8 {
        let out_ptr: ([*]u8)? = null;
        let out_len: usize = 0;
        let rc = unsafe { cp_wasmtime_module_exports(_.handle, &out_ptr, &out_len) };
        if (rc != 0) return WasmtimeError.CallFailed;
        if (p := out_ptr) {
            defer unsafe { cp_wasmtime_free(p, out_len); }
            return try unsafe { alloc.dupe(u8, p[0..out_len]) };
        }
        return try unsafe { alloc.dupe(u8, "") };
    }
}

pub struct WasmEngine {
    handle: (*anyopaque)?,

    pub static fn init(): !WasmEngine {
        let h = unsafe { cp_wasmtime_engine_new() };
        if (h == null) return WasmtimeError.EngineFailed;
        return WasmEngine { handle: h };
    }

    pub fn deinit(*_) {
        if (_.handle != null) {
            unsafe { cp_wasmtime_engine_free(_.handle); }
            _.handle = null;
        }
    }

    pub fn compile(watOrWasm: []const u8): !WasmModule {
        let m = unsafe { cp_wasmtime_module_compile(_.handle, watOrWasm.ptr, watOrWasm.len) };
        if (m == null) return WasmtimeError.CompileFailed;
        return WasmModule { handle: m };
    }

    pub fn callI32(module: WasmModule, name: []const u8): !i32 {
        let res: i32 = 0;
        let rc = unsafe { cp_wasmtime_call_i32_0(_.handle, module.handle, name.ptr, name.len, &res) };
        if (rc != 0) return WasmtimeError.CallFailed;
        return res;
    }

    pub fn callI32_2(module: WasmModule, name: []const u8, a: i32, b: i32): !i32 {
        let res: i32 = 0;
        let rc = unsafe { cp_wasmtime_call_i32_2(_.handle, module.handle, name.ptr, name.len, a, b, &res) };
        if (rc != 0) return WasmtimeError.CallFailed;
        return res;
    }

    pub fn callI64_1(module: WasmModule, name: []const u8, a: i64): !i64 {
        let res: i64 = 0;
        let rc = unsafe { cp_wasmtime_call_i64_1(_.handle, module.handle, name.ptr, name.len, a, &res) };
        if (rc != 0) return WasmtimeError.CallFailed;
        return res;
    }
}
