[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# to-buffer

> Version: `1.2.2` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Convert a string, byte slice, numeric array, or view into an owned byte buffer with encoding support

## Install & Import

```bash
cap add to-buffer
```

```cp
import { hexVal } from "to-buffer";
```

## Core Exported API

- `export enum Encoding`
- `export class BufferView`
- `export fn hexVal(c: u8): u8?;`
- `export fn fromString(allocator: std.mem.Allocator, data: &[]u8, encoding: Encoding): []u8 ! ToBufferError;`
- `export fn fromNumberArray(allocator: std.mem.Allocator, items: &[]f64): []u8 ! ToBufferError;`
- `export fn toBuffer(allocator: std.mem.Allocator, input: BufferInput, encoding: Encoding): []u8 ! ToBufferError;`
