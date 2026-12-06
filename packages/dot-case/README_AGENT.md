# dot-case@4.0.0 (Agent Quickref)

> Transform into a lower case string with a period between words (npm dot-case 1:1 port in pure CP) | License: MIT
> Import: `import { ... } from "dot-case";` | Full types: `src/index.d.cp`

## Functions
- `export fn isLowerCodepoint(cp: u21): bool;`
- `export fn isUpperCodepoint(cp: u21): bool;`
- `export fn isDigitCodepoint(cp: u21): bool;`
- `export fn isLetterCodepoint(cp: u21): bool;`
- `export fn isWordCodepoint(cp: u21): bool;`
- `export fn toLowerCodepoint(cp: u21, locale: &[]u8): u21;`
- `export fn decodeCodepoints(allocator: std.mem.Allocator, input: &[]u8): ![]u21;`
- `export fn encodeCodepoint(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), cp: u21): !void;`
- `export fn toLower(allocator: std.mem.Allocator, input: &[]u8, locale: &[]u8): ![]u8;`
- `export fn split(allocator: std.mem.Allocator, input: &[]u8, options: Options): ![][]u8;`
- `export fn freeWords(allocator: std.mem.Allocator, words: [][]u8);`
- `export fn containsByte(haystack: &[]u8, needle: u8): bool;`
- `export fn dotCaseWithOptions(allocator: std.mem.Allocator, input: &[]u8, options: Options): ![]u8;`
- `export fn dotCase(allocator: std.mem.Allocator, input: &[]u8): ![]u8;`
