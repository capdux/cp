[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# colors

> Version: `1.4.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

ANSI terminal colors, styles, custom themes, and rainbow/zebra/america/trap/random/zalgo text effects for CP (clean-room parity with npm colors)

## Install & Import

```bash
cap add colors
```

```cp
import { strip } from "colors";
```

## Core Exported API

- `export class Colors`
- `export fn strip(alloc: std.mem.Allocator, text: &[]u8): ![]u8;`
- `export fn stripColors(alloc: std.mem.Allocator, text: &[]u8): ![]u8;`
- `export fn stylize(alloc: std.mem.Allocator, text: &[]u8, style_name: &[]u8): ![]u8;`
- `export fn red(alloc: std.mem.Allocator, text: &[]u8): ![]u8;`
- `export fn green(alloc: std.mem.Allocator, text: &[]u8): ![]u8;`
- `export fn yellow(alloc: std.mem.Allocator, text: &[]u8): ![]u8;`
- `export fn blue(alloc: std.mem.Allocator, text: &[]u8): ![]u8;`
- `export fn magenta(alloc: std.mem.Allocator, text: &[]u8): ![]u8;`
- `export fn cyan(alloc: std.mem.Allocator, text: &[]u8): ![]u8;`
- `export fn white(alloc: std.mem.Allocator, text: &[]u8): ![]u8;`
- `export fn gray(alloc: std.mem.Allocator, text: &[]u8): ![]u8;`
- `export fn bold(alloc: std.mem.Allocator, text: &[]u8): ![]u8;`
- `export fn dim(alloc: std.mem.Allocator, text: &[]u8): ![]u8;`
- `export fn italic(alloc: std.mem.Allocator, text: &[]u8): ![]u8;`
- `export fn underline(alloc: std.mem.Allocator, text: &[]u8): ![]u8;`
- `export fn inverse(alloc: std.mem.Allocator, text: &[]u8): ![]u8;`
- `export fn strikethrough(alloc: std.mem.Allocator, text: &[]u8): ![]u8;`
- `export fn bgRed(alloc: std.mem.Allocator, text: &[]u8): ![]u8;`
- `export fn bgGreen(alloc: std.mem.Allocator, text: &[]u8): ![]u8;`
- `export fn bgBlue(alloc: std.mem.Allocator, text: &[]u8): ![]u8;`
- `export fn hasColors(text: &[]u8): bool;`
- `export fn stripInto(src: &[]u8, dst: []u8): usize;`
- `export fn colorFromAnsi(c: AnsiColor): StyleId;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`colors@1.4.0`) (https://github.com/Marak/colors.js), License: MIT
