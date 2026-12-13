[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# text-segmentation

> Version: `1.0.3` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Unicode Text Segmentation (UAX #29) grapheme, word, and sentence breaker built on unicode-segmentation

## Install & Import

```bash
cap add text-segmentation
```

```cp
import { toCodePoints } from "text-segmentation";
```

## Core Exported API

- `export enum GraphemeClass`
- `export class GraphemeBreaker`
- `export fn toCodePoints(alloc: std.mem.Allocator, str: &[]u8): []u32 ! AnyErr;`
- `export fn fromCodePoint(alloc: std.mem.Allocator, code_points: &[]u32): []u8 ! AnyErr;`
- `export fn codePointToClass(code_point: u32): GraphemeClass;`
- `export fn graphemeBreakAtIndex(code_points: &[]u32, index: usize): &[]u8;`
- `export fn splitGraphemes(alloc: std.mem.Allocator, str: &[]u8): []&[]u8 ! AnyErr;`
- `export fn graphemeCount(str: &[]u8): usize;`
- `export fn splitWords(alloc: std.mem.Allocator, str: &[]u8): []&[]u8 ! AnyErr;`
- `export fn splitWordBounds(alloc: std.mem.Allocator, str: &[]u8): []&[]u8 ! AnyErr;`
- `export fn splitSentences(alloc: std.mem.Allocator, str: &[]u8): []&[]u8 ! AnyErr;`
- `export fn splitSentenceBounds(alloc: std.mem.Allocator, str: &[]u8): []&[]u8 ! AnyErr;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`text-segmentation@1.0.3`) (https://github.com/niklasvh/text-segmentation), License: MIT
