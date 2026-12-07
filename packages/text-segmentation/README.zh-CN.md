[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# text-segmentation

> 版本：`1.0.3` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Unicode Text Segmentation (UAX #29) grapheme, word, and sentence breaker built on unicode-segmentation

## 安装与导入

```bash
cap add text-segmentation
```

```cp
import { toCodePoints } from "text-segmentation";
```

## 核心导出 API

- `export enum GraphemeClass`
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
## 上游来源与许可证说明

- **上游生态**：`npm` (`text-segmentation@1.0.3`)，许可证：MIT
