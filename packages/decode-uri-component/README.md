[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# decode-uri-component

> Version: `0.5.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

A better decodeURIComponent

## Install & Import

```bash
cap add decode-uri-component
```

```cp
import { hexDigit } from "decode-uri-component";
```

## Core Exported API

- `export class PercentByte`
- `export fn hexDigit(ch: u8): u8?;`
- `export fn parsePercentByte(input: &[]u8, position: usize): PercentByte?;`
- `export fn utf8SequenceLength(byte: u8): usize;`
- `export fn isContinuationByte(byte: u8): bool;`
- `export fn isValidUtf8Sequence(bytes: &[]u8): bool;`
- `export fn tryDecodeURIComponent(alloc: std.mem.Allocator, input: &[]u8): !([]u8)?;`
- `export fn decode(alloc: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn customDecodeURIComponent(alloc: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn decodeUriComponent(alloc: std.mem.Allocator, encoded_uri: &[]u8): ![]u8;`
