[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# fault

> Version: `2.0.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Create formatted errors with printf-like placeholders (pure CP 1:1 port of npm fault).

## Install & Import

```bash
cap add fault
```

```cp
import { appendArg } from "fault";
```

## Core Exported API

- `export class FaultError`
- `export class FaultFactory`
- `export fn appendArg(out: &mut std.ArrayList(u8), alloc: std.mem.Allocator, arg: FaultArg): !void;`
- `export fn formatMessage(alloc: std.mem.Allocator, fmt: (&[]u8)?, values: &[]FaultArg): ![]u8;`
- `export fn create(constructor_name: &[]u8): FaultFactory;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`fault@2.0.1`) (https://github.com/wooorm/fault), License: MIT
