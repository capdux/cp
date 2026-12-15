// Type definitions for CP

import { cp_wamr_version, cp_wamr_module_load, cp_wamr_module_free, cp_wamr_instantiate, cp_wamr_instance_free, cp_wamr_call_i32, cp_wamr_memory_read, cp_wamr_memory_write, cp_wamr_run_wasi_main } from "./_wamr.cp";
export error WamrError { LoadFailed, InstantiateFailed, CallFailed, MemoryOutOfBounds, InvalidHandle, WasiFailed, OutOfMemory }

export fn cstrLen(buf: &[]u8): usize;
export fn toCString(alloc: std.mem.Allocator, s: &[]u8): ![:0]u8;
export fn version(): &[]u8;
export class WasmModule {
    handle: usize,
    fn load(wasm_bytes: &[]u8): !WasmModule;
    fn instantiate(stack_size: u32, heap_size: u32): !WasmInstance;
    fn deinit(_: auto);
}

export class WasmInstance {
    handle: usize,
    fn callI32(alloc: std.mem.Allocator, func_name: &[]u8, args: &[]i32): !i32;
    fn callI32_0(alloc: std.mem.Allocator, func_name: &[]u8): !i32;
    fn callI32_2(alloc: std.mem.Allocator, func_name: &[]u8, a: i32, b: i32): !i32;
    fn readMemory(offset: u32, dst: []u8): !void;
    fn writeMemory(offset: u32, src: &[]u8): !void;
    fn deinit(_: auto);
}

export fn runWasiMain(wasm_bytes: &[]u8, stack_size: u32, heap_size: u32): !i32;
