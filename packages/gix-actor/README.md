[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# gix-actor

> Version: `0.45.0` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

A way to identify git actors (Identity, IdentityRef, Signature, SignatureRef, decode) — 1:1 port of crates.io/gix-actor

## Install & Import

```bash
cap add gix-actor
```

```cp
import { validatedToken } from "gix-actor";
```

## Core Exported API

- `export enum ActorErrorKind`
- `export class ActorError`
- `export class TimeBuf`
- `export class TimeResult`
- `export class Time`
- `export class TokenResult`
- `export class IdentityRefResult`
- `export class SignatureRefResult`
- `export class SignatureResult`
- `export class IdentityRef`
- `export class Identity`
- `export class SignatureRef`
- `export class Signature`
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

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`gix-actor@0.45.0`) (https://github.com/GitoxideLabs/gitoxide), License: MIT OR Apache-2.0
