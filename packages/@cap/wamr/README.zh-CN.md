# `@cap/wamr`

极轻量 **WebAssembly Micro Runtime (WAMR `2.4.3`)** 纯 C 动态库（`libiwasm.so` 483 KB + `libcp_wamr.so` 15 KB，全量仅 **500 KB**，已 `strip`，零 C++ 依赖）及安全 RAII CP 封装。

内置 **Fast Interpreter** + **AOT** + **SIMD** + **Multi-Module** + **WASI** + **Bulk Memory** + **Reference Types**，专为 CapSurf 浏览器 WebAssembly 引擎与 Capdux 高密度微秒级边缘沙箱打造。

## 快速上手

```ts
const std = @import("std");
import { WasmModule, runWasiMain } from "@cap/wamr";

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

## 核心 API

- `version(): []const u8` — 返回 WAMR 运行时版本（`wamr-2.4.3`）
- `WasmModule.load(wasm_bytes)` / `instantiate(stack_size, heap_size)` / `deinit()`
- `WasmInstance.callI32(alloc, func_name, args)` / `callI32_0` / `callI32_2`
- `WasmInstance.readMemory(offset, dst)` / `writeMemory(offset, src)` / `deinit()`
- `runWasiMain(wasm_bytes, stack_size, heap_size): i32!` — 一键执行 WASI `_start` 模块

## 许可证

Apache-2.0 WITH LLVM-exception（上游项目：[bytecodealliance/wasm-micro-runtime](https://github.com/bytecodealliance/wasm-micro-runtime)）
