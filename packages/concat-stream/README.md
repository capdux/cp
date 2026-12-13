[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# concat-stream

> Version: `2.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Writable stream that concatenates strings, byte buffers, uint8arrays, arrays, or objects into a single result

## Install & Import

```bash
cap add concat-stream
```

```cp
import { parseEncoding } from "concat-stream";
```

## Core Exported API

- `export enum Encoding`
- `export enum ChunkKind`
- `export class Chunk`
- `export class ConcatOptions`
- `export class ConcatStream`
- `export fn parseEncoding(raw: (&[]u8)?): Encoding;`
- `export fn stringConcat(alloc: std.mem.Allocator, parts: &[]Chunk): ![]u8;`
- `export fn bufferConcat(alloc: std.mem.Allocator, parts: &[]Chunk): ![]u8;`
- `export fn u8Concat(alloc: std.mem.Allocator, parts: &[]Chunk): ![]u8;`
- `export fn arrayConcat(alloc: std.mem.Allocator, parts: &[]Chunk): ![]&[]u8;`
