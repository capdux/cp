# no-case@4.0.0 (Agent Quickref)

> Transform a string into a lower cased string with spaces between words (npm no-case 1:1 port in pure CP) | License: MIT
> Import: `import { ... } from "no-case";` | Full types: `src/index.d.cp`

## Functions
- `export fn isLowerCodepoint(cp: u21): bool;`
- `export fn isUpperCodepoint(cp: u21): bool;`
- `export fn isDigitCodepoint(cp: u21): bool;`
- `export fn isLetterCodepoint(cp: u21): bool;`
- `export fn isWordCodepoint(cp: u21): bool;`
- `export fn toLowerCodepoint(cp: u21): u21;`
- `export fn toUpperCodepoint(cp: u21): u21;`
- `export fn decodeCodepoints(allocator: std.mem.Allocator, input: &[]u8): ![]u21;`
- `export fn encodeCodepoint(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), cp: u21): !void;`
- `export fn toLower(allocator: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn toUpper(allocator: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn split(allocator: std.mem.Allocator, input: &[]u8, options: Options): ![][]u8;`
- `export fn freeWords(allocator: std.mem.Allocator, words: [][]u8);`
- `export fn noCase(allocator: std.mem.Allocator, input: &[]u8, options: Options): ![]u8;`
- `export fn noCaseWithDelimiter(allocator: std.mem.Allocator, input: &[]u8, delimiter: &[]u8, options: Options): ![]u8;`
