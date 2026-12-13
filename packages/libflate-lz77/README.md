[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# libflate-lz77

> Version: `2.3.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

LZ77 encoder and decoder for libflate — 1:1 port of crates.io/libflate_lz77

## Install & Import

```bash
cap add libflate-lz77
```

```cp
import { rleDecode } from "libflate-lz77";
```

## Core Exported API

- `export class PointerCode`
- `export enum CompressionLevel`
- `export class CodeVecSink`
- `export class NoCompressionLz77Encoder`
- `export class Lz77Decoder`
- `export fn rleDecode(allocator: std.mem.Allocator, buffer: &mut std.ArrayList(u8), distance: usize, length: usize): !void;`
