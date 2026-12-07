# sanitize-filename@1.6.5 (Agent Quickref)

> Sanitize a string to be safe for use as a filename by removing directory paths and invalid characters | License: WTFPL OR ISC
> Import: `import { ... } from "sanitize-filename";` | Full types: `src/index.d.cp`

## Functions
- `export fn isIllegalChar(ch: u8): bool;`
- `export fn isOnlyDots(s: &[]u8): bool;`
- `export fn isWindowsReserved(s: &[]u8): bool;`
- `export fn replaceTrailingDotsAndSpaces(allocator: std.mem.Allocator, str: &[]u8, replacement: &[]u8): ![]u8;`
- `export fn sanitizeOnce(allocator: std.mem.Allocator, input: &[]u8, replacement: &[]u8): ![]u8;`
- `export fn sanitize(allocator: std.mem.Allocator, input: &[]u8, options: Options): ![]u8;`
