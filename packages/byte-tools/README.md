[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# byte-tools

> Version: `0.3.1` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Bytes related utility functions (1:1 port of crates.io/byte-tools)

## Install & Import

```bash
cap add byte-tools
```

```cp
import { copy } from "byte-tools";
```

## Core Exported API

- `export fn copy(src: &[]u8, dst: []u8);`
- `export fn zero(dst: []u8);`
- `export fn set(dst: []u8, value: u8);`
- `export fn copyChecked(src: &[]u8, dst: []u8): bool;`
