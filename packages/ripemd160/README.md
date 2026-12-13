[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# ripemd160

> Version: `2.0.3` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Streaming RIPEMD-160 cryptographic hash API compatible with npm ripemd160 / hash-base.

## Install & Import

```bash
cap add ripemd160
```

```cp
import { parseInputEncoding } from "ripemd160";
```

## Core Exported API

- `export enum InputEncoding`
- `export enum DigestEncoding`
- `export class RIPEMD160`
- `export fn parseInputEncoding(name: string): InputEncoding ! RipemdError;`
- `export fn parseDigestEncoding(name: string): DigestEncoding ! RipemdError;`
- `export fn createHash(): RIPEMD160;`
- `export fn ripemd160(data: &[]u8): [DIGEST_LEN]u8;`
- `export fn ripemd160Hex(data: &[]u8, out: []u8): []u8 ! RipemdError;`
- `export fn ripemd160Base64(data: &[]u8, out: []u8): []u8 ! RipemdError;`
- `export fn verifyHex(data: &[]u8, expected_hex: string): bool;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`ripemd160@2.0.3`) (https://github.com/crypto-browserify/ripemd160), License: MIT
