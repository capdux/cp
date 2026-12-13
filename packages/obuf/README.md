[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# obuf

> Version: `1.1.2` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Offset buffer for fast multi-chunk binary parsing without eager concatenation.

## Install & Import

```bash
cap add obuf
```

```cp
import { readU16LEAt } from "obuf";
```

## Core Exported API

- `export class OffsetBuffer`
- `export fn readU16LEAt(buf: &[]u8, off: usize): u16;`
- `export fn readU32LEAt(buf: &[]u8, off: usize): u32;`
- `export fn signedInt8(num: u8): i8;`
- `export fn signedInt16(num: u16): i16;`
- `export fn signedInt24(num: u32): i32;`
- `export fn signedInt32(num: u32): i32;`
