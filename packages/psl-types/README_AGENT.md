# psl-types@2.0.11 (Agent Quickref)

> Common types for the public suffix implementation crates (List, Suffix, Domain, Type, Info) — 1:1 port of crates.io/psl-types | License: MIT OR Apache-2.0
> Import: `import { ... } from "psl-types";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum Ordering`
- `export enum Type`

## Functions
- `export fn typeOptEq(a: Type?, b: Type?): bool;`
- `export fn stripDot(bytes: &[]u8): &[]u8;`
- `export fn endsWithDot(bytes: &[]u8): bool;`
- `export fn bytesEq(a: &[]u8, b: &[]u8): bool;`
- `export fn bytesCmp(a: &[]u8, b: &[]u8): Ordering;`
- `export fn fnv1aHash(bytes: &[]u8): u64;`
