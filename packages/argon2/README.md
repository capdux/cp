[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# argon2

> Version: `0.6.0` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Pure-CP RFC 9106 Argon2d, Argon2i, and Argon2id password hashing and key derivation with built-in RFC 7693 BLAKE2b and PHC string format (ported 1:1 from RustCrypto argon2 0.6.0)

## Install & Import

```bash
cap add argon2
```

```cp
import { example } from "argon2";
```

## Core Exported API

- `export class SegmentView`
- `export class Argon2Result`
- `export class Argon2`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`argon2@0.6.0`) (https://github.com/RustCrypto/password-hashes), License: MIT OR Apache-2.0
