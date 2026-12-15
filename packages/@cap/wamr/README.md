# `@cap/wamr`

Lightweight **WebAssembly Micro Runtime (WAMR `2.4.3`)** pure-C shared library (`libiwasm.so` 568 KB + `libcp_wamr.so` 15 KB, **~584 KB total**, stripped, zero C++ deps) with safe RAII CP bindings.

Compiled with **Fast Interpreter** + **SIMD** + **WasmGC (`WAMR_BUILD_GC=1`, `anyref`/`eqref`)** + **AOT** + **WASI** + **Bulk Memory** + **Reference Types** + full **`wasm_c_api`** cross-module `importObject` exports, with **`WAMR_DISABLE_STACK_HW_BOUND_CHECK=1`** (no 8 MB `PROT_NONE` host-stack guard hole) and **`WAMR_BUILD_MULTI_MODULE=0`** (heap-safe) — 100% aligned with CapSurf WPT `/wasm/core/` and Capdux high-density edge sandboxes.

## Quick Start

```ts
const std = @import("std");
import { version, WasmModule, runWasiMain } from "@cap/wamr";

pub fn main(): void! {
    let alloc = std.heap.page_allocator;
    let mod = try WasmModule.load(wasm_bytes);
    defer mod.deinit();

    let inst = try mod.instantiate(65536, 65536);
    defer inst.deinit();

    let res = try inst.callI32_2(alloc, "add", 19, 23); // 42
    try inst.writeMemory(1024, "hello");
    let exit_code = try runWasiMain(wasi_wasm_bytes, 65536, 65536);
}
```

## API

- `version(): []const u8`
- `WasmModule.load(wasm_bytes): WasmModule!` / `instantiate(stack_size, heap_size): WasmInstance!` / `deinit()`
- `WasmInstance.callI32(alloc, func_name, args): i32!` / `callI32_0` / `callI32_2`
- `WasmInstance.readMemory(offset, dst): void!` / `writeMemory(offset, src): void!` / `deinit()`
- `runWasiMain(wasm_bytes, stack_size, heap_size): i32!`

## License

Apache-2.0 WITH LLVM-exception (Upstream: [bytecodealliance/wasm-micro-runtime](https://github.com/bytecodealliance/wasm-micro-runtime))
