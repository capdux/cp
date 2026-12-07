# obuf@1.1.2 (Agent Quickref)

> Offset buffer for fast multi-chunk binary parsing without eager concatenation. | License: MIT
> Import: `import { ... } from "obuf";` | Full types: `src/index.d.cp`

## Functions
- `export fn readU16LEAt(buf: &[]u8, off: usize): u16;`
- `export fn readU32LEAt(buf: &[]u8, off: usize): u32;`
- `export fn signedInt8(num: u8): i8;`
- `export fn signedInt16(num: u16): i16;`
- `export fn signedInt24(num: u32): i32;`
- `export fn signedInt32(num: u32): i32;`
