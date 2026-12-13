[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# wide-align

> Version: `1.1.5` | License: `ISC` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Unicode display-width aware left/center/right string alignment in pure CP (port of iarna/wide-align)

## Install & Import

```bash
cap add wide-align
```

```cp
import { isSpace } from "wide-align";
```

## Core Exported API

- `export fn isSpace(ch: u8): bool;`
- `export fn trimLeft(s: &[]u8): &[]u8;`
- `export fn trimRight(s: &[]u8): &[]u8;`
- `export fn trimBoth(s: &[]u8): &[]u8;`
- `export fn createPadding(alloc: std.mem.Allocator, width: usize): ![]u8;`
- `export fn buildAligned(alloc: std.mem.Allocator, pad_left: usize, body: &[]u8, pad_right: usize): ![]u8;`
- `export fn left(alloc: std.mem.Allocator, str: &[]u8, width: usize): ![]u8;`
- `export fn right(alloc: std.mem.Allocator, str: &[]u8, width: usize): ![]u8;`
- `export fn center(alloc: std.mem.Allocator, str: &[]u8, width: usize): ![]u8;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`wide-align@1.1.5`) (https://github.com/iarna/wide-align), License: ISC
