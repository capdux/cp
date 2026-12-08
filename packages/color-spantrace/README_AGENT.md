# color-spantrace@0.3.0 (Agent Quickref)

> A library for colorizing SpanTrace objects in the style of color-backtrace — pure CP port of crates.io/color-spantrace | License: MIT OR Apache-2.0
> Import: `import { ... } from "color-spantrace";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum Verbosity`

## Functions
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
