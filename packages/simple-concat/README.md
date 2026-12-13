[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# simple-concat

> Version: `1.0.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Super-minimalist version of concat-stream. Less than 15 lines! (npm simple-concat 1:1 port in pure CP)

## Install & Import

```bash
cap add simple-concat
```

```cp
import { concatChunks } from "simple-concat";
```

## Core Exported API

- `export class ConcatOutcome`
- `export class SimpleConcatStream`
- `export fn concatChunks(allocator: std.mem.Allocator, chunks: &[]&[]u8): []u8 ! SimpleConcatError;`
- `export fn concat(allocator: std.mem.Allocator, chunks: &[]&[]u8): []u8 ! SimpleConcatError;`
