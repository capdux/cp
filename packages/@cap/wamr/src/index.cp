// Source: bytecodealliance/wasm-micro-runtime (Apache-2.0 WITH LLVM-exception)
// @cap/wamr — Safe RAII CP wrapper over slimmed WebAssembly Micro Runtime (Fast Interpreter + Fast JIT + AOT + WASI)

const std = @import("std");
import {
    cp_wamr_version,
    cp_wamr_module_load,
    cp_wamr_module_free,
    cp_wamr_instantiate,
    cp_wamr_instance_free,
    cp_wamr_call_i32,
    cp_wamr_memory_read,
    cp_wamr_memory_write,
    cp_wamr_run_wasi_main,
} from "./_wamr.cp";

pub err WamrError {
    LoadFailed,
    InstantiateFailed,
    CallFailed,
    MemoryOutOfBounds,
    InvalidHandle,
    WasiFailed,
    OutOfMemory,
}

fn cstrLen(buf: []const u8): usize {
    let i: usize = 0;
    while (i < buf.len && buf[i] != 0) {
        i += 1;
    }
    return i;
}

fn toCString(alloc: std.mem.Allocator, s: []const u8): ([:0]u8)! {
    let buf = alloc.allocSentinel(u8, s.len, 0) catch return WamrError.OutOfMemory;
    @memcpy(buf[0..s.len], s);
    return buf;
}

/// Returns WAMR runtime version string (e.g. "wamr-2.2.0").
pub fn version(): []const u8 {
    let ptr: ([*]const u8)? = null;
    let len: usize = 0;
    unsafe { cp_wamr_version(&ptr, &len); }
    if (p := ptr) {
        return p[0..len];
    }
    return "wamr";
}

/// Loaded WebAssembly module (compiled/validated by WAMR). Call `deinit()` when done.
pub struct WasmModule {
    handle: usize,

    pub static fn load(wasm_bytes: []const u8): WasmModule! {
        let err_buf: [256]u8 = std.mem.zeroes([256]u8);
        let h: usize = 0;
        unsafe {
            h = cp_wamr_module_load(wasm_bytes.ptr, wasm_bytes.len, &err_buf, err_buf.len);
        }
        if (h == 0) {
            let elen = cstrLen(&err_buf);
            std.debug.print("[wamr load error] {s}\n", .{err_buf[0..elen]});
            return WamrError.LoadFailed;
        }
        return WasmModule { handle: h };
    }

    pub fn instantiate(stack_size: u32, heap_size: u32): WasmInstance! {
        if (_.handle == 0) {
            return WamrError.InvalidHandle;
        }
        let err_buf: [256]u8 = std.mem.zeroes([256]u8);
        let ih: usize = 0;
        unsafe {
            ih = cp_wamr_instantiate(_.handle, stack_size, heap_size, &err_buf, err_buf.len);
        }
        if (ih == 0) {
            let elen = cstrLen(&err_buf);
            std.debug.print("[wamr instantiate error] {s}\n", .{err_buf[0..elen]});
            return WamrError.InstantiateFailed;
        }
        return WasmInstance { handle: ih };
    }

    pub fn deinit(*_) {
        if (_.handle != 0) {
            unsafe { cp_wamr_module_free(_.handle); }
            _.handle = 0;
        }
    }
}

/// Instantiated WebAssembly module with execution environment & linear memory access.
pub struct WasmInstance {
    handle: usize,

    /// Call an exported WebAssembly function taking `args` (i32 slice) and returning an `i32`.
    pub fn callI32(alloc: std.mem.Allocator, func_name: []const u8, args: []const i32): i32! {
        if (_.handle == 0) {
            return WamrError.InvalidHandle;
        }
        let cname = toCString(alloc, func_name)?;
        defer { unsafe { alloc.free(cname); } }

        let res: i32 = 0;
        let err_buf: [256]u8 = std.mem.zeroes([256]u8);
        let rc: i32 = 0;
        let args_ptr: ([*]const i32)? = if (args.len > 0) args.ptr else null;
        unsafe {
            rc = cp_wamr_call_i32(
                _.handle,
                cname.ptr,
                args_ptr,
                @intCast(args.len),
                &res,
                &err_buf,
                err_buf.len,
            );
        }
        if (rc != 0) {
            let elen = cstrLen(&err_buf);
            std.debug.print("[wamr callI32 error] {s}\n", .{err_buf[0..elen]});
            return WamrError.CallFailed;
        }
        return res;
    }

    /// Convenience helper for calling a 0-arg exported function returning i32.
    pub fn callI32_0(alloc: std.mem.Allocator, func_name: []const u8): i32! {
        let dummy: [1]i32 = [0];
        return _.callI32(alloc, func_name, dummy[0..0]);
    }

    /// Convenience helper for calling a 2-arg exported function `(i32, i32) -> i32`.
    pub fn callI32_2(alloc: std.mem.Allocator, func_name: []const u8, a: i32, b: i32): i32! {
        let argv: [2]i32 = [a, b];
        return _.callI32(alloc, func_name, &argv);
    }

    /// Read `dst.len` bytes from the instance's linear memory starting at `offset`.
    pub fn readMemory(offset: u32, dst: []u8): void! {
        if (_.handle == 0) {
            return WamrError.InvalidHandle;
        }
        let err_buf: [256]u8 = std.mem.zeroes([256]u8);
        let rc: i32 = 0;
        unsafe {
            rc = cp_wamr_memory_read(_.handle, offset, dst.ptr, @intCast(dst.len), &err_buf, err_buf.len);
        }
        if (rc != 0) {
            return WamrError.MemoryOutOfBounds;
        }
    }

    /// Write `src` bytes into the instance's linear memory starting at `offset`.
    pub fn writeMemory(offset: u32, src: []const u8): void! {
        if (_.handle == 0) {
            return WamrError.InvalidHandle;
        }
        let err_buf: [256]u8 = std.mem.zeroes([256]u8);
        let rc: i32 = 0;
        unsafe {
            rc = cp_wamr_memory_write(_.handle, offset, src.ptr, @intCast(src.len), &err_buf, err_buf.len);
        }
        if (rc != 0) {
            return WamrError.MemoryOutOfBounds;
        }
    }

    pub fn deinit(*_) {
        if (_.handle != 0) {
            unsafe { cp_wamr_instance_free(_.handle); }
            _.handle = 0;
        }
    }
}

/// Load, instantiate, and run a WASI `_start` WebAssembly binary, returning its WASI exit code.
pub fn runWasiMain(wasm_bytes: []const u8, stack_size: u32, heap_size: u32): i32! {
    let exit_code: i32 = 0;
    let err_buf: [256]u8 = std.mem.zeroes([256]u8);
    let rc: i32 = 0;
    unsafe {
        rc = cp_wamr_run_wasi_main(
            wasm_bytes.ptr,
            wasm_bytes.len,
            stack_size,
            heap_size,
            &exit_code,
            &err_buf,
            err_buf.len,
        );
    }
    if (rc != 0) {
        let elen = cstrLen(&err_buf);
        std.debug.print("[wamr runWasiMain error] {s}\n", .{err_buf[0..elen]});
        return WamrError.WasiFailed;
    }
    return exit_code;
}
