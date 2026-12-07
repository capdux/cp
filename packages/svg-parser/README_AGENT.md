# svg-parser@2.1.0 (Agent Quickref)

> Create a JSON-friendly object from an SVG string. | License: MIT
> Import: `import { ... } from "svg-parser";` | Full types: `src/index.d.cp`

## Functions
- `export fn isValidNameChar(c: u8): bool;`
- `export fn isWhitespace(c: u8): bool;`
- `export fn isQuoteMark(c: u8): bool;`
- `export fn hasNonWhitespace(s: &[]u8): bool;`
- `export fn isDoctype(s: &[]u8): bool;`
- `export fn locate(source: &[]u8, index: usize, options: LocateOptions): Location?;`
- `export fn cropLine(alloc: std.mem.Allocator, line: &[]u8, column: usize): !CroppedLine;`
- `export fn getSnippet(alloc: std.mem.Allocator, source: &[]u8, line: usize, column: usize): ![]u8;`
- `export fn parse(alloc: std.mem.Allocator, source: &[]u8): &mut Node ! SvgParseError;`
