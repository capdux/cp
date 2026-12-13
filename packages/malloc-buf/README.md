[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# malloc-buf

> Version: `1.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Structs for handling malloc'd memory passed to CP — 1:1 port of crates.io/malloc_buf

## Install & Import

```bash
cap add malloc-buf
```

```cp
import { validateUtf8 } from "malloc-buf";
```

## Core Exported API

- `export error Utf8Error { InvalidUtf8 }`
- `export class Utf8ErrorInfo`
- `export class Malloc`
- `export class MallocSlice`
- `export class MallocStr`
- `export fn validateUtf8(bytes: &[]u8): Utf8ErrorInfo?;`
- `export fn cStrLen(ptr: [*]&u8!): usize;`
