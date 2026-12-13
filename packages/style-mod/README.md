[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# style-mod

> Version: `4.1.5` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Scoped CSS rule generator with selector prefixing, & nesting expansion, @media/@keyframes handling, and stylesheet mount model

## Install & Import

```bash
cap add style-mod
```

```cp
import { splitSelector } from "style-mod";
```

## Core Exported API

- `export error StyleModError { InvalidNestedProperty, OutOfMemory }`
- `export enum StyleEntryKind`
- `export class StyleEntry`
- `export class StyleOptions`
- `export class StyleModule`
- `export class StyleSet`
- `export fn splitSelector(alloc: std.mem.Allocator, selector: &[]u8): ![][]u8;`
- `export fn freeSlices(alloc: std.mem.Allocator, slices: [][]u8);`
- `export fn formatPropName(alloc: std.mem.Allocator, raw: &[]u8): ![]u8;`
- `export fn expandAmpersand(alloc: std.mem.Allocator, prop: &[]u8, parents: &[]&[]u8): ![][]u8;`
- `export fn renderRule(alloc: std.mem.Allocator, selectors: &[]&[]u8, entries: &[]StyleEntry, is_empty_at: bool, target: &mut std.ArrayList([]u8), is_keyframes: bool, opts: StyleOptions): !void;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`style-mod@4.1.5`) (https://code.haverbeke.berlin/marijn/style-mod), License: MIT
