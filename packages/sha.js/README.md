[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# sha.js

> Version: `2.4.12` | License: `(MIT AND BSD-3-Clause)` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Streaming SHA-0, SHA-1, SHA-224, SHA-256, SHA-384, and SHA-512 hash algorithms

## Install & Import

```bash
cap add sha.js
```

```cp
import { sha } from "sha.js";
```

## Core Exported API

- `export enum ShaAlgorithm`
- `export fn sha(algorithm: &[]u8): !ShaHash;`
- `export fn digestHex(alloc: std.mem.Allocator, algorithm: &[]u8, data: &[]u8): ![]u8;`
- `export fn isSupported(algorithm: &[]u8): bool;`
