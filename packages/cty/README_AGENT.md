# cty@0.2.2 (Agent Quickref)

> Portable type aliases to C ABI primitive types (c_char, c_int, c_long, size_t, c_void, etc.) for FFI/bindgen (migrated from crates.io/cty@0.2.2) | License: MIT OR Apache-2.0
> Import: `import { ... } from "cty";` | Full types: `src/index.d.cp`

## Functions
- `export fn isCharUnsigned(): bool;`
- `export fn pointerWidthBits(): u16;`
- `export fn cIntBits(): u16;`
- `export fn cLongBits(): u16;`
- `export fn cCharBits(): u16;`
- `export fn isCharSigned(): bool;`
- `export fn byteToCChar(b: u8): CChar;`
- `export fn cCharToByte(c: CChar): u8;`
