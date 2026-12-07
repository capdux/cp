# utf8-ranges@1.0.5 (Agent Quickref)

> Convert ranges of Unicode scalar values to equivalent ranges of UTF-8 bytes (Utf8Range, Utf8Sequence, Utf8Sequences) — 1:1 port of crates.io/utf8-ranges | License: Unlicense/MIT
> Import: `import { ... } from "utf8-ranges";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum Utf8SequenceKind`

## Functions
- `export fn maxScalarValue(nbytes: usize): u32;`
- `export fn matchesAny(seqs: &[]Utf8Sequence, bytes: &[]u8): bool;`
- `export fn matchesAnyExact(seqs: &[]Utf8Sequence, bytes: &[]u8): bool;`
