# bytestring@1.6.1 (Agent Quickref)

> UTF-8 encoded read-only string using Bytes as storage — 1:1 port of crates.io/bytestring | License: MIT OR Apache-2.0
> Import: `import { ... } from "bytestring";` | Full types: `src/index.d.cp`

## Functions
- `export fn isAsciiSlice(slice: &[]u8): bool;`
- `export fn validateUtf8Strict(bytes: &[]u8): Utf8Error?;`
- `export fn validateUtf8(bytes: &[]u8): Utf8Error?;`
- `export fn isCharBoundary(s: &[]u8, idx: usize): bool;`
- `export fn isUtf8CharBoundary(s: &[]u8, idx: usize): bool;`
