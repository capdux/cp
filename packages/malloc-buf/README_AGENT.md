# malloc-buf@1.0.0 (Agent Quickref)

> Structs for handling malloc'd memory passed to CP — 1:1 port of crates.io/malloc_buf | License: MIT
> Import: `import { ... } from "malloc-buf";` | Full types: `src/index.d.cp`

## Functions
- `export fn validateUtf8(bytes: &[]u8): Utf8ErrorInfo?;`
- `export fn cStrLen(ptr: [*]&u8!): usize;`
