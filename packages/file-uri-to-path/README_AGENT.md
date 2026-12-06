# file-uri-to-path@2.0.0 (Agent Quickref)

> Convert a file: URI to a file path (npm file-uri-to-path 1:1 port in pure CP) | License: MIT
> Import: `import { ... } from "file-uri-to-path";` | Full types: `src/index.d.cp`

## Functions
- `export fn hexVal(ch: u8): u8?;`
- `export fn isUriReserved(b: u8): bool;`
- `export fn decodeUri(allocator: std.mem.Allocator, input: &[]u8): []u8 ! FileUriError;`
- `export fn findLastOnFirstLine(s: &[]u8, needle: u8): usize?;`
- `export fn hasWindowsDriveColon(s: &[]u8): bool;`
- `export fn fileUriToPathWithSep(allocator: std.mem.Allocator, uri: &[]u8, sep: u8): []u8 ! FileUriError;`
- `export fn fileUriToPath(allocator: std.mem.Allocator, uri: &[]u8): []u8 ! FileUriError;`
