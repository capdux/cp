[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# endi

> Version: `1.1.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

A simple endian-handling library (Endian, LE, BE, NATIVE_ENDIAN, NETWORK_ENDIAN, ReadBytes, WriteBytes) — 1:1 port of crates.io/endi

## Install & Import

```bash
cap add endi
```

```cp
import { example } from "endi";
```

## Core Exported API

- `export error EndiError { UnexpectedEof, BufferTooSmall }`
- `export enum Endian`
- `export trait ReadBytes`
- `export trait WriteBytes`
- `export class ByteReader`
- `export class ByteWriter`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`endi@1.1.1`) (https://github.com/zeenix/endi), License: MIT
