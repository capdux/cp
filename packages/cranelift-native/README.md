[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# cranelift-native

> Version: `0.138.1` | License: `Apache-2.0 WITH LLVM-exception` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Host ISA autodetection and Cranelift target flag builder in pure CP (1:1 port of crates.io/cranelift-native)

## Install & Import

```bash
cap add cranelift-native
```

```cp
import { builder } from "cranelift-native";
```

## Core Exported API

- `export class TargetTriple`
- `export class FlagEntry`
- `export class IsaBuilder`
- `export class TargetIsa`
- `export fn builder(allocator: std.mem.Allocator): !IsaBuilder;`
- `export fn builderWithOptions(allocator: std.mem.Allocator, infer_flags: bool): !IsaBuilder;`
- `export fn inferNativeFlags(isa_builder: &mut IsaBuilder): !void;`
- `export fn parseRiscvIsaString(isa_str: &[]u8, isa_builder: &mut IsaBuilder): !void;`
- `export fn isKnownRiscvExtension(ext: &[]u8): bool;`
- `export fn isKnownX86Flag(flag_name: &[]u8): bool;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`cranelift-native@0.138.1`) (https://github.com/bytecodealliance/wasmtime), License: Apache-2.0 WITH LLVM-exception
