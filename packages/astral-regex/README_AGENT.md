# astral-regex@2.0.0 (Agent Quickref)

> Unicode astral plane (U+10000..U+10FFFF) and UTF-16 surrogate pair detector/extractor — 1:1 port of npm/astral-regex | License: MIT
> Import: `import { ... } from "astral-regex";` | Full types: `src/index.d.cp`

## Functions
- `export fn isAstralCodePoint(cp: u32): bool;`
- `export fn isHighSurrogate(unit: u16): bool;`
- `export fn isLowSurrogate(unit: u16): bool;`
- `export fn isSurrogatePair(high: u16, low: u16): bool;`
- `export fn decodeSurrogatePair(high: u16, low: u16): u21?;`
- `export fn encodeSurrogatePair(cp: u21): [2]u16?;`
- `export fn decodeAstralUtf8At(input: &[]u8, pos: usize): u21?;`
- `export fn astralRegex(options: Options): AstralRegex;`
- `export fn hasAstral(input: &[]u8): bool;`
- `export fn isExactAstral(input: &[]u8): bool;`
