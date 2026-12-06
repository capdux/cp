# pascal-case@4.0.0 (Agent Quickref)

> Transform into a string of capitalized words without separators | License: MIT
> Import: `import { ... } from "pascal-case";` | Full types: `src/index.d.cp`

## Functions
- `export fn isLowerCodepoint(cp: u21): bool;`
- `export fn isUpperCodepoint(cp: u21): bool;`
- `export fn isDigitCodepoint(cp: u21): bool;`
- `export fn isLetterCodepoint(cp: u21): bool;`
- `export fn isWordCodepoint(cp: u21): bool;`
- `export fn isTurkicLocale(locale: &[]u8): bool;`
- `export fn toLowerCodepoint(cp: u21, locale: &[]u8): u21;`
- `export fn toUpperCodepoint(cp: u21, locale: &[]u8): u21;`
- `export fn decodeCodepoints(allocator: std.mem.Allocator, input: &[]u8): ![]u21;`
- `export fn encodeCodepoint(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), cp: u21): !void;`
- `export fn toLower(allocator: std.mem.Allocator, input: &[]u8, locale: &[]u8): ![]u8;`
- `export fn toUpper(allocator: std.mem.Allocator, input: &[]u8, locale: &[]u8): ![]u8;`
- `export fn split(allocator: std.mem.Allocator, input: &[]u8, options: Options): ![][]u8;`
- `export fn freeWords(allocator: std.mem.Allocator, words: [][]u8);`
- `export fn pascalCaseTransform(allocator: std.mem.Allocator, word: &[]u8, index: usize, locale: &[]u8): ![]u8;`
- `export fn pascalCaseTransformMerge(allocator: std.mem.Allocator, word: &[]u8, locale: &[]u8): ![]u8;`
- `export fn containsByte(haystack: &[]u8, needle: u8): bool;`
- `export fn pascalCaseWithOptions(allocator: std.mem.Allocator, input: &[]u8, options: Options): ![]u8;`
- `export fn pascalCase(allocator: std.mem.Allocator, input: &[]u8): ![]u8;`
