# @cap/wasmtime@51.0.1 (Agent Quickref)

> Wasmtime native Rust WebAssembly JIT runtime C-ABI bindings (Engine, Module, WAT/WASM compilation, exported function execution) for CP | License: Apache-2.0 WITH LLVM-exception
> Import: `import { ... } from "@cap/wasmtime";` | Full types: `src/index.d.cp`

## Types & Constants
- `export error WasmtimeError { EngineFailed, CompileFailed, CallFailed, OutOfMemory }`
- `export class WasmModule`
- `export class WasmEngine`

## Functions
- `export fn version(): &[]u8;`
