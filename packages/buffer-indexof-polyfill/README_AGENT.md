# buffer-indexof-polyfill@1.0.2 (Agent Quickref)

> Buffer.indexOf and Buffer.lastIndexOf byte/subslice search polyfill in pure CP | License: MIT
> Import: `import { ... } from "buffer-indexof-polyfill";` | Full types: `src/index.d.cp`

## Functions
- `export fn normalizeForwardOffset(len: usize, offset: isize): usize;`
- `export fn normalizeBackwardOffset(len: usize, needle_len: usize, offset: isize?): isize;`
- `export fn initBufferByte(value: u8): [1]u8;`
- `export fn initBuffer(value: &[]u8): &[]u8;`
- `export fn indexOf(haystack: &[]u8, value: &[]u8, offset: isize): isize;`
- `export fn indexOfByte(haystack: &[]u8, value: u8, offset: isize): isize;`
- `export fn lastIndexOf(haystack: &[]u8, value: &[]u8, offset: isize?): isize;`
- `export fn lastIndexOfByte(haystack: &[]u8, value: u8, offset: isize?): isize;`
- `export fn includes(haystack: &[]u8, value: &[]u8, offset: isize): bool;`
