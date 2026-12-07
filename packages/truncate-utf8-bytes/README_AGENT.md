# truncate-utf8-bytes@1.0.2 (Agent Quickref)

> Truncate string to given length in bytes without splitting multi-byte UTF-8 sequences (npm truncate-utf8-bytes 1:1 port in pure CP) | License: WTFPL
> Import: `import { ... } from "truncate-utf8-bytes";` | Full types: `src/index.d.cp`

## Functions
- `export fn truncate(input: &[]u8, byteLength: usize): &[]u8;`
- `export fn truncateFast(input: &[]u8, byteLength: usize): &[]u8;`
- `export fn truncateAlloc(alloc: std.mem.Allocator, input: &[]u8, byteLength: usize): ![]u8;`
- `export fn truncatedByteLen(input: &[]u8, byteLength: usize): usize;`
- `export fn isTruncated(input: &[]u8, byteLength: usize): bool;`
