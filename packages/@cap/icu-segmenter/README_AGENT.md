# @cap/icu-segmenter@2.4.0 (Agent Quickref)

> ICU4X icu_segmenter native Rust C-ABI bindings (UAX #29 grapheme/word/sentence & UAX #14 line breaking) for CP | License: Unicode-3.0
> Import: `import { ... } from "@cap/icu-segmenter";` | Full types: `src/index.d.cp`

## Types & Constants
- `export error IcuSegmenterError { InvalidUtf8, OutOfMemory }`

## Functions
- `export fn version(): &[]u8;`
- `export fn graphemeBreaks(alloc: std.mem.Allocator, text: &[]u8): ![]usize;`
- `export fn wordBreaks(alloc: std.mem.Allocator, text: &[]u8): ![]usize;`
- `export fn sentenceBreaks(alloc: std.mem.Allocator, text: &[]u8): ![]usize;`
- `export fn lineBreaks(alloc: std.mem.Allocator, text: &[]u8): ![]usize;`
