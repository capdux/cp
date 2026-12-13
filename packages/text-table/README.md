[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# text-table

> Version: `0.2.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Generate borderless aligned ASCII text tables with left, right, center, and decimal-point alignment and custom stringLength support (npm text-table 1:1 port in pure CP)

## Install & Import

```bash
cap add text-table
```

```cp
import { defaultStringLength } from "text-table";
```

## Core Exported API

- `export class Options`
- `export fn defaultStringLength(s: string): usize;`
- `export fn dotindex(c: string): usize;`
- `export fn containsDot(c: string): bool;`
- `export fn measureLen(s: string, custom_fn: StringLengthFn?): usize;`
- `export fn getAlign(align_spec: &[]u8, ix: usize): u8;`
- `export fn isAsciiSpace(ch: u8): bool;`
- `export fn appendSpaces(buf: &mut std.ArrayList(u8), allocator: std.mem.Allocator, count: usize): !void;`
- `export fn table(allocator: std.mem.Allocator, rows: &[]&[]string, opts: Options): ![]u8;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`text-table@0.2.0`) (https://github.com/substack/text-table), License: MIT
