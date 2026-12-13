[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# yoctocolors-cjs

> Version: `2.1.3` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

The smallest and fastest command-line coloring package on the internet (CJS port)

## Install & Import

```bash
cap add yoctocolors-cjs
```

```cp
import { hasColors } from "yoctocolors-cjs";
```

## Core Exported API

- `export fn hasColors(): bool;`
- `export fn setHasColors(enabled: bool?);`
- `export fn formatWith(alloc: std.mem.Allocator, open: u8, close: u8, input: &[]u8, enabled: bool): ![]u8;`
- `export fn format(alloc: std.mem.Allocator, open: u8, close: u8, input: &[]u8): ![]u8;`
- `export fn reset(a: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn bold(a: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn dim(a: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn italic(a: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn underline(a: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn overline(a: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn inverse(a: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn hidden(a: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn strikethrough(a: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn black(a: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn red(a: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn green(a: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn yellow(a: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn blue(a: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn magenta(a: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn cyan(a: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn white(a: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn gray(a: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn bgBlack(a: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn bgRed(a: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn bgGreen(a: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn bgYellow(a: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn bgBlue(a: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn bgMagenta(a: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn bgCyan(a: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn bgWhite(a: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn bgGray(a: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn redBright(a: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn greenBright(a: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn yellowBright(a: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn blueBright(a: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn magentaBright(a: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn cyanBright(a: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn whiteBright(a: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn bgRedBright(a: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn bgGreenBright(a: std.mem.Allocator, s: &[]u8): ![]u8;`
- See [src/index.d.cp](./src/index.d.cp) for full signatures.
