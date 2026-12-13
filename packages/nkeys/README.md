[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# nkeys

> Version: `0.6.0` | License: `Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

NATS NKey Ed25519 signing and X25519 Curve keypair library with Base32 + CRC16-XMODEM encoding

## Install & Import

```bash
cap add nkeys
```

```cp
import { isWeakEd25519PublicKey } from "nkeys";
```

## Core Exported API

- `export class KeyPair`
- `export fn isWeakEd25519PublicKey(pk_bytes: [32]u8): bool;`
