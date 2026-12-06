# uuid-simd@0.8.0 (Agent Quickref)

> SIMD-accelerated UUID parsing and formatting (simple, hyphenated, braced GUID, URN) — 1:1 port of crates.io/uuid-simd | License: MIT
> Import: `import { ... } from "uuid-simd";` | Full types: `src/index.d.cp`

## Functions
- `export fn stripUrnPrefixOk(src: &[]u8): bool;`
- `export fn parse(src: &[]u8): ParseResult;`
- `export fn parseSimple(src: &[]u8): ParseResult;`
- `export fn parse_simple(src: &[]u8): ParseResult;`
- `export fn parseHyphenated(src: &[]u8): ParseResult;`
- `export fn parse_hyphenated(src: &[]u8): ParseResult;`
- `export fn formatSimple(src: [16]u8, case: AsciiCase): [32]u8;`
- `export fn format_simple(src: [16]u8, case: AsciiCase): [32]u8;`
- `export fn formatHyphenated(src: [16]u8, case: AsciiCase): [36]u8;`
- `export fn format_hyphenated(src: [16]u8, case: AsciiCase): [36]u8;`
- `export fn bytesMatchStr(buf: &[]u8, expected: string): bool;`
