[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# elliptic

> Version: `6.6.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Fast elliptic-curve cryptography in pure CP (ECDSA, ECDH, EdDSA, secp256k1, NIST P-192/P-224/P-256/P-384/P-521, Curve25519, Ed25519)

## Install & Import

```bash
cap add elliptic
```

```cp
import { ec } from "elliptic";
```

## Core Exported API

- `export fn ec(curve_name: string): !EC;`
- `export fn eddsa(curve_name: string): !EdDSA;`
- `export fn rand(alloc: std.mem.Allocator, len: usize): ![]u8;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`elliptic@6.6.1`) (https://github.com/indutny/elliptic), License: MIT
