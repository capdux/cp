[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# hmac-drbg

> Version: `1.0.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Deterministic random bit generator (HMAC-DRBG, NIST SP 800-90A) in pure CP

## Install & Import

```bash
cap add hmac-drbg
```

```cp
import { hmacStrength } from "hmac-drbg";
```

## Core Exported API

- `export enum Encoding`
- `export class Options`
- `export class HmacDRBG`
- `export fn hmacStrength(alg: HashAlg): usize;`
- `export fn hexNibble(c: u8): !u8;`
- `export fn decodeInput(alloc: std.mem.Allocator, data: &[]u8, enc: Encoding): ![]u8;`
