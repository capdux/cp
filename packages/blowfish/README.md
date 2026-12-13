[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# blowfish

> Version: `0.10.0` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Blowfish block cipher (big-endian, little-endian, and bcrypt salted key expansion)

## Install & Import

```bash
cap add blowfish
```

```cp
import { nextU32Wrap } from "blowfish";
```

## Core Exported API

- `export enum ByteOrder`
- `export class Blowfish`
- `export class BlowfishLE`
- `export fn nextU32Wrap(buf: &[]u8, offset: &mut usize): u32;`
- `export fn readU32Pair(block: [8]u8, order: ByteOrder): [2]u32;`
- `export fn writeU32Pair(words: [2]u32, order: ByteOrder): [8]u8;`
