[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# get-value

> Version: `4.1.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Safely retrieve nested properties from JSON object/array trees using dot-notation paths in pure CP (1:1 port of jonschlinkert/get-value)

## Install & Import

```bash
cap add get-value
```

```cp
import { isValidObject } from "get-value";
```

## Core Exported API

- `export class GetOptions`
- `export fn isValidObject(v: std.json.Value): bool;`
- `export fn isValidKey(key: &[]u8, target: std.json.Value, options: GetOptions): bool;`
- `export fn lookupProp(target: std.json.Value, key: &[]u8): std.json.Value?;`
- `export fn joinTwo(alloc: std.mem.Allocator, a: &[]u8, join_char: &[]u8, b: &[]u8): ![]u8;`
- `export fn getValueSegments(alloc: std.mem.Allocator, target_in: std.json.Value, segs: &[]&[]u8, options: GetOptions): !std.json.Value?;`
- `export fn getValue(alloc: std.mem.Allocator, target: std.json.Value, path: &[]u8, options: GetOptions): !std.json.Value?;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`get-value@4.1.0`) (https://github.com/jonschlinkert/get-value), License: MIT
