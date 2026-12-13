[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# @cap/icu-segmenter

> Version: `2.4.0` | License: `Unicode-3.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

ICU4X icu_segmenter native Rust C-ABI bindings (UAX #29 grapheme/word/sentence & UAX #14 line breaking) for CP

## Install & Import

```bash
cap add @cap/icu-segmenter
```

```cp
import { version } from "@cap/icu-segmenter";
```

## Core Exported API

- `export error IcuSegmenterError { InvalidUtf8, OutOfMemory }`
- `export fn version(): &[]u8;`
- `export fn graphemeBreaks(alloc: std.mem.Allocator, text: &[]u8): ![]usize;`
- `export fn wordBreaks(alloc: std.mem.Allocator, text: &[]u8): ![]usize;`
- `export fn sentenceBreaks(alloc: std.mem.Allocator, text: &[]u8): ![]usize;`
- `export fn lineBreaks(alloc: std.mem.Allocator, text: &[]u8): ![]usize;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`icu_segmenter@2.4.0`) (https://github.com/unicode-org/icu4x), License: Unicode-3.0
