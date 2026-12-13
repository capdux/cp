[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# unicode-bom

> Version: `2.0.3` | License: `Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Unicode byte-order mark detection for files and byte arrays

## Install & Import

```bash
cap add unicode-bom
```

```cp
import { compareTailWithLen } from "unicode-bom";
```

## Core Exported API

- `export enum Bom`
- `export fn compareTailWithLen(slice: &[]u8, min_len: usize, expected: &[]u8, from_idx: usize): bool;`
- `export fn compareTailFrom(slice: &[]u8, expected: &[]u8, from_idx: usize): bool;`
- `export fn compareTail(slice: &[]u8, expected: &[]u8): bool;`
- `export fn detectBom(slice: &[]u8): Bom;`
- `export fn detectBomFromPath(path: &[]u8): !Bom;`
- `export fn stripBom(slice: &[]u8): &[]u8;`
