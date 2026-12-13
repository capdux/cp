[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# @cap/icu-segmenter

> 版本：`2.4.0` | 许可证：`Unicode-3.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

ICU4X icu_segmenter native Rust C-ABI bindings (UAX #29 grapheme/word/sentence & UAX #14 line breaking) for CP

## 安装与导入

```bash
cap add @cap/icu-segmenter
```

```cp
import { version } from "@cap/icu-segmenter";
```

## 核心导出 API

- `export error IcuSegmenterError { InvalidUtf8, OutOfMemory }`
- `export fn version(): &[]u8;`
- `export fn graphemeBreaks(alloc: std.mem.Allocator, text: &[]u8): ![]usize;`
- `export fn wordBreaks(alloc: std.mem.Allocator, text: &[]u8): ![]usize;`
- `export fn sentenceBreaks(alloc: std.mem.Allocator, text: &[]u8): ![]usize;`
- `export fn lineBreaks(alloc: std.mem.Allocator, text: &[]u8): ![]usize;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`icu_segmenter@2.4.0`)（https://github.com/unicode-org/icu4x），许可证：Unicode-3.0
