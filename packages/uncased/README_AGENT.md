# uncased@0.9.10 (Agent Quickref)

> Case-preserving, ASCII case-insensitive string types (UncasedStr, Uncased, AsUncased) — 1:1 port of crates.io/uncased | License: MIT OR Apache-2.0
> Import: `import { ... } from "uncased";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum Ordering`
- `export enum UncasedStorage`

## Functions
- `export fn toAsciiLowercaseByte(b: u8): u8;`
- `export fn toAsciiUppercaseByte(b: u8): u8;`
- `export fn eqBytesIgnoreAsciiCase(a: &[]u8, b: &[]u8): bool;`
- `export fn cmpBytesIgnoreAsciiCase(a: &[]u8, b: &[]u8): Ordering;`
- `export fn hashBytesIgnoreAsciiCase(bytes: &[]u8): u64;`
- `export fn eq(s1: string, s2: string): bool;`
- `export fn serializeUncasedStr(s: UncasedStr): string;`
- `export fn deserializeUncasedStr(s: string): UncasedStr;`
- `export fn serializeUncased(s: Uncased): string;`
- `export fn deserializeUncased(s: string): Uncased;`
