// Type definitions for CP

import { cp_wasmtime_version, cp_wasmtime_engine_new, cp_wasmtime_engine_free, cp_wasmtime_module_compile, cp_wasmtime_module_free, cp_wasmtime_module_exports, cp_wasmtime_call_i32_0, cp_wasmtime_call_i32_2, cp_wasmtime_call_i64_1, cp_wasmtime_free } from "./_wasmtime.cp";
export error WasmtimeError { EngineFailed, CompileFailed, CallFailed, OutOfMemory }

export fn version(): &[]u8;
export class WasmModule {
    handle: (&mut anyopaque)?,
    fn deinit(_: auto);
    fn exports(alloc: std.mem.Allocator): ![]u8;
}

export class WasmEngine {
    handle: (&mut anyopaque)?,
    fn init(): !WasmEngine;
    fn deinit(_: auto);
    fn compile(watOrWasm: &[]u8): !WasmModule;
    fn callI32(module: WasmModule, name: &[]u8): !i32;
    fn callI32_2(module: WasmModule, name: &[]u8, a: i32, b: i32): !i32;
    fn callI64_1(module: WasmModule, name: &[]u8, a: i64): !i64;
}

