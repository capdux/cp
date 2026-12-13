[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# has-value

> Version: `2.0.2` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Returns true if a nested property value exists on an object, false if empty (1:1 port of jonschlinkert/has-value)

## Install & Import

```bash
cap add has-value
```

```cp
import { isObject } from "has-value";
```

## Core Exported API

- `export fn isObject(val: std.json.Value): bool;`
- `export fn hasValue(alloc: std.mem.Allocator, obj: std.json.Value, path: &[]u8, options: HasValueOptions): !bool;`
- `export fn hasValueSegments(alloc: std.mem.Allocator, obj: std.json.Value, segs: &[]&[]u8, options: HasValueOptions): !bool;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`has-value@2.0.2`) (https://github.com/jonschlinkert/has-value), License: MIT
