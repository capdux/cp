[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# camelize

> Version: `1.0.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Recursively transform key strings to camel-case (pure CP 1:1 port of npm camelize).

## Install & Import

```bash
cap add camelize
```

```cp
import { isWordChar } from "camelize";
```

## Core Exported API

- `export fn isWordChar(c: u8): bool;`
- `export fn camelCase(alloc: std.mem.Allocator, str: &[]u8): ![]u8;`
- `export fn walk(alloc: std.mem.Allocator, val: std.json.Value): !std.json.Value;`
- `export fn camelize(alloc: std.mem.Allocator, val: std.json.Value): !std.json.Value;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`camelize@1.0.1`) (https://github.com/ljharb/camelize), License: MIT
