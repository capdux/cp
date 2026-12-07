# text-segmentation@1.0.3 (Agent Quickref)

> Unicode Text Segmentation (UAX #29) grapheme, word, and sentence breaker built on unicode-segmentation | License: MIT
> Import: `import { ... } from "text-segmentation";` | Full types: `src/index.d.cp`
> Deps: `unicode-segmentation`

## Types & Constants
- `export enum GraphemeClass`

## Functions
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
