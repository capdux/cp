# msgpackr-extract@3.0.7 (Agent Quickref)

> Fast native MessagePack string block extractor and UTF-8/ASCII scanner (ported from npm/msgpackr-extract@3.0.7) | License: MIT
> Import: `import { ... } from "msgpackr-extract";` | Full types: `src/index.d.cp`

## Types & Constants
- `export class ExtractedStrings`
- `export class Extractor`

## Functions
- `export fn isAllAscii(bytes: &[]u8): bool;`
- `export fn isValidUtf8(bytes: &[]u8): bool;`
- `export fn extractStrings(allocator: std.mem.Allocator, position: usize, size: usize, source: &[]u8): !ExtractedStrings;`
- `export fn packStrings(allocator: std.mem.Allocator, strings: &[]&[]u8): ![]u8;`
- `export fn isNativeAvailable(): bool;`
- `export fn extractStringViews(allocator: std.mem.Allocator, position: usize, size: usize, source: &[]u8): ![]&[]u8;`
- `export fn countPackedStrings(position: usize, size: usize, source: &[]u8): !usize;`
- `export fn utf16LengthOfUtf8(bytes: &[]u8): usize;`
