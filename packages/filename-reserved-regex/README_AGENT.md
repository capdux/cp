# filename-reserved-regex@4.1.0 (Agent Quickref)

> Regular expression and matchers for reserved filename characters and Windows device names (npm filename-reserved-regex 1:1 port in pure CP) | License: MIT
> Import: `import { ... } from "filename-reserved-regex";` | Full types: `src/index.d.cp`

## Functions
- `export fn isReservedChar(c: u8): bool;`
- `export fn hasFilenameReserved(input: &[]u8): bool;`
- `export fn replaceFilenameReserved(alloc: std.mem.Allocator, input: &[]u8, replacement: &[]u8): ![]u8;`
- `export fn isWindowsReservedName(input: &[]u8): bool;`
