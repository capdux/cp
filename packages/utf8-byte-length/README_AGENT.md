# utf8-byte-length@1.0.5 (Agent Quickref)

> Get utf8 byte length of string | License: (WTFPL OR MIT)
> Import: `import { ... } from "utf8-byte-length";` | Full types: `src/index.d.cp`

## Functions
- `export fn isHighSurrogate(codeUnit: u16): bool;`
- `export fn isLowSurrogate(codeUnit: u16): bool;`
- `export fn utf8ByteLength(input: &[]u8): usize;`
- `export fn utf8ByteLengthOpt(input: (&[]u8)?): !usize;`
- `export fn validatedByteLength(input: &[]u8): !usize;`
- `export fn codepointByteLength(cp: u32): usize;`
- `export fn codepointsByteLength(cps: &[]u32): usize;`
- `export fn utf16ByteLength(units: &[]u16): usize;`
