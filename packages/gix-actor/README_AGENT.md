# gix-actor@0.45.0 (Agent Quickref)

> A way to identify git actors (Identity, IdentityRef, Signature, SignatureRef, decode) — 1:1 port of crates.io/gix-actor | License: MIT OR Apache-2.0
> Import: `import { ... } from "gix-actor";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum ActorErrorKind`

## Functions
- `export fn validatedToken(token: &[]u8): TokenResult;`
- `export fn isTimeByte(b: u8): bool;`
- `export fn decodeIdentity(input: &mut &[]u8): IdentityRefResult;`
- `export fn decode(input: &mut &[]u8): SignatureRefResult;`
- `export fn appendBytes(dst: &mut []u8, src: &[]u8);`
- `export fn trimAsciiWhitespace(s: &[]u8): &[]u8;`
- `export fn isAsciiWhitespace(b: u8): bool;`
- `export fn cmpBytes(a: &[]u8, b: &[]u8): i32;`
- `export fn parseSignedI64Strict(s: &[]u8): i64?;`
- `export fn parseRawTime(raw: &[]u8): TimeResult;`
