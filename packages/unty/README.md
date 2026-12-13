[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# unty

> Version: `0.0.5` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Explicitly type and downcast generic values at compile time in CP (1:1 port of crates.io/unty)

## Install & Import

```bash
cap add unty
```

```cp
import { UntyResult } from "unty";
```

## Core Exported API

- `export fn UntyResult(comptime Src: type, comptime Target: type): type;`
- `export fn typeEqual(comptime Src: type, comptime Target: type): bool;`
- `export fn typeName(comptime T: type): &[]u8;`
- `export fn typeId(comptime T: type): u64;`
- `export fn unty(comptime Src: type, comptime Target: type, x: Src): UntyResult(Src, Target);`
- `export fn untyOpt(comptime Target: type, x: auto): Target?;`
- `export fn isType(comptime Target: type, x: auto): bool;`
- `export fn untyRef(comptime Target: type, ptr: auto): (&Target)?;`
- `export fn untyMut(comptime Target: type, ptr: auto): (&mut Target)?;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`unty@0.0.5`) (https://github.com/bincode-org/unty), License: MIT OR Apache-2.0
