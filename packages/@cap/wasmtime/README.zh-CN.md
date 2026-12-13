[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# @cap/wasmtime

> 版本：`51.0.1` | 许可证：`Apache-2.0 WITH LLVM-exception` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Wasmtime native Rust WebAssembly JIT runtime C-ABI bindings (Engine, Module, WAT/WASM compilation, exported function execution) for CP

## 安装与导入

```bash
cap add @cap/wasmtime
```

```cp
import { version } from "@cap/wasmtime";
```

## 核心导出 API

- `export error WasmtimeError { EngineFailed, CompileFailed, CallFailed, OutOfMemory }`
- `export class WasmModule`
- `export class WasmEngine`
- `export fn version(): &[]u8;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`wasmtime@51.0.1`)（https://github.com/bytecodealliance/wasmtime），许可证：Apache-2.0 WITH LLVM-exception
