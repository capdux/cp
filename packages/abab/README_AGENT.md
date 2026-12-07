# abab@2.0.6 (Agent Quickref)

> WHATWG spec-compliant implementations of window.atob and window.btoa. | License: BSD-3-Clause
> Import: `import { ... } from "abab";` | Full types: `src/index.d.cp`

## Functions
- `export fn atobLookup(chr: u8): u8?;`
- `export fn btoaLookup(index: usize): u8?;`
- `export fn isAsciiWhitespace(c: u8): bool;`
- `export fn isBase64Char(c: u8): bool;`
- `export fn atob(allocator: std.mem.Allocator, data: &[]u8): !([]u8)?;`
- `export fn btoaBytes(allocator: std.mem.Allocator, data: &[]u8): ![]u8;`
- `export fn btoaCodePoints(allocator: std.mem.Allocator, codepoints: &[]u21): !([]u8)?;`
- `export fn btoa(allocator: std.mem.Allocator, s: &[]u8): !([]u8)?;`
