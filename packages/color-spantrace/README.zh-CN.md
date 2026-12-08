[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# color-spantrace

> 版本：`0.3.0` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

A library for colorizing SpanTrace objects in the style of color-backtrace — pure CP port of crates.io/color-spantrace

## 安装与导入

```bash
cap add color-spantrace
```

```cp
import { installThemeErrorMessage } from "color-spantrace";
```

## 核心导出 API

- `export enum Verbosity`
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
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`color-spantrace@0.3.0`)，许可证：MIT OR Apache-2.0
