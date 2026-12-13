[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# @cap/wasmtime

> Version: `51.0.1` | License: `Apache-2.0 WITH LLVM-exception` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Wasmtime native Rust WebAssembly JIT runtime C-ABI bindings (Engine, Module, WAT/WASM compilation, exported function execution) for CP

## Install & Import

```bash
cap add @cap/wasmtime
```

```cp
import { version } from "@cap/wasmtime";
```

## Core Exported API

- `export error WasmtimeError { EngineFailed, CompileFailed, CallFailed, OutOfMemory }`
- `export class WasmModule`
- `export class WasmEngine`
- `export fn version(): &[]u8;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`wasmtime@51.0.1`) (https://github.com/bytecodealliance/wasmtime), License: Apache-2.0 WITH LLVM-exception
