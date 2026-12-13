[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# hex-literal

> Version: `1.1.0` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Compile-time and runtime hexadecimal string literal decoder into byte arrays (migrated from crates.io/hex-literal@1.1.0)

## Install & Import

```bash
cap add hex-literal
```

```cp
import { nextHexChar } from "hex-literal";
```

## Core Exported API

- `export enum HexErrorKind`
- `export class StepResult`
- `export fn nextHexChar(input: &[]u8, start_pos: usize): !StepResult?;`
- `export fn nextByte(input: &[]u8, pos: usize): !StepResult?;`
- `export fn hexLen(strings: &[]&[]u8): !usize;`
- `export fn hexLenOne(input: &[]u8): !usize;`
- `export fn decodeInto(strings: &[]&[]u8, out: []u8): !usize;`
- `export fn decodeOneInto(input: &[]u8, out: []u8): !usize;`
