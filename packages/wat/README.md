[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# wat

> Version: `1.264.0` | License: `Apache-2.0 WITH LLVM-exception OR Apache-2.0 OR MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

WebAssembly Text Format (WAT) detector, lexer, parser, and binary encoder in pure CP (1:1 port of crates.io/wat)

## Install & Import

```bash
cap add wat
```

```cp
import { writeUleb128 } from "wat";
```

## Core Exported API

- `export class Token`
- `export class Lexer`
- `export class ErrorDetail`
- `export class Parser`
- `export fn writeUleb128(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), value: u32): !void;`
- `export fn appendSection(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), sec_id: u8, payload: &[]u8): !void;`
- `export fn parseStr(allocator: std.mem.Allocator, wat: &[]u8): ![]u8;`
- `export fn parseBytes(allocator: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn parseFile(allocator: std.mem.Allocator, file_path: &[]u8): ![]u8;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`wat@1.264.0`) (https://github.com/bytecodealliance/wasm-tools/tree/main/crates/wat), License: Apache-2.0 WITH LLVM-exception OR Apache-2.0 OR MIT
