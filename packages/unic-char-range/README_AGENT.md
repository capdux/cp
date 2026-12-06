# unic-char-range@0.9.0 (Agent Quickref)

> UNIC — Unicode Character Tools — Character Range (CharRange, CharIter, surrogate-skipping step) — 1:1 port of crates.io/unic-char-range | License: MIT/Apache-2.0
> Import: `import { ... } from "unic-char-range";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum Ordering`
- `export enum BoundKind`

## Functions
- `export fn isValidScalar(cp: u32): bool;`
- `export fn stepForward(ch: u32): u32;`
- `export fn stepBackward(ch: u32): u32;`
- `export fn charsClosed(start: u32, stop: u32): CharRange;`
- `export fn charsOpenRight(start: u32, stop: u32): CharRange;`
- `export fn charsAll(): CharRange;`
