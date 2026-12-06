# futf@0.1.5 (Agent Quickref)

> Handling fragments of UTF-8: classify and decode complete, surrogate, prefix, and suffix UTF-8 codepoints at arbitrary byte offsets in pure CP (ported 1:1 from Rust futf 0.1.5) | License: MIT OR Apache-2.0
> Import: `import { ... } from "futf";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum MeaningKind`
- `export enum ByteKind`

## Functions
- `export fn allCont(buf: &[]u8): bool;`
- `export fn isValidUnicodeScalar(n: u32): bool;`
- `export fn decode(buf: &[]u8): Meaning?;`
- `export fn classify(buf: &[]u8, idx: usize): Codepoint?;`
