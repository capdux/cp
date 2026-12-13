[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# color-spantrace

> Version: `0.3.0` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

A library for colorizing SpanTrace objects in the style of color-backtrace — pure CP port of crates.io/color-spantrace

## Install & Import

```bash
cap add color-spantrace
```

```cp
import { installThemeErrorMessage } from "color-spantrace";
```

## Core Exported API

- `export class Style`
- `export class Theme`
- `export class SpanMetadata`
- `export class SpanEntry`
- `export class SpanTrace`
- `export enum Verbosity`
- `export class Frame`
- `export class ColorSpanTrace`
- `export fn installThemeErrorMessage(): &[]u8;`
- `export fn fgCodeOf(color: ThemeColor): u8;`
- `export fn style(): Style;`
- `export fn setTheme(theme: Theme): void ! InstallThemeError;`
- `export fn getOrInitTheme(): Theme;`
- `export fn isThemeSet(): bool;`
- `export fn resetTheme();`
- `export fn colorize(span_trace: SpanTrace): ColorSpanTrace;`
- `export fn colorizeWithTheme(span_trace: SpanTrace, theme: Theme): ColorSpanTrace;`
- `export fn stripColor(alloc: std.mem.Allocator, text: &[]u8): ![]u8;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`color-spantrace@0.3.0`) (https://github.com/eyre-rs/eyre), License: MIT OR Apache-2.0
