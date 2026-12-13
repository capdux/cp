[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# wast

> Version: `264.0.0` | License: `Apache-2.0 WITH LLVM-exception OR Apache-2.0 OR MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

WebAssembly text format (WAT/WAST) lexer, parser, name resolver, and binary encoder for Core Modules and Component Model (1:1 port of crates.io/wast)

## Install & Import

```bash
cap add wast
```

```cp
import { watToWasm } from "wast";
```

## Core Exported API

- `export fn watToWasm(alloc: std.mem.Allocator, wat_src: &[]u8): ![]u8;`
- `export fn watToWasmWithOptions(alloc: std.mem.Allocator, wat_src: &[]u8, opts: EncodeOptions): ![]u8;`
- `export fn parseModuleFromBuffer(buf: &mut ParseBuffer): !Module;`
- `export fn parseComponentFromBuffer(buf: &mut ParseBuffer): !Component;`
- `export fn parseWastFromBuffer(buf: &mut ParseBuffer): !Wast;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`wast@264.0.0`) (https://github.com/bytecodealliance/wasm-tools/tree/main/crates/wast), License: Apache-2.0 WITH LLVM-exception OR Apache-2.0 OR MIT
