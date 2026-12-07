# adler-32@1.3.1 (Agent Quickref)

> Pure CP Adler-32 checksum implementation modeled 1:1 after SheetJS adler-32 | License: Apache-2.0
> Import: `import { ... } from "adler-32";` | Full types: `src/index.d.cp`

## Functions
- `export fn toSignedI32(u: u32): i32;`
- `export fn initWithSeed(seed: i32?): Adler32;`
- `export fn bstr(data: &[]u8, seed: i32?): i32;`
- `export fn buf(data: &[]u8, seed: i32?): i32;`
- `export fn str(data: &[]u8, seed: i32?): i32;`
- `export fn strUtf16(units: &[]u16, seed: i32?): i32;`
- `export fn bufUnsigned(data: &[]u8, seed: u32?): u32;`
