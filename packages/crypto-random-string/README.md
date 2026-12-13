[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# crypto-random-string

> Version: `6.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Generate a cryptographically strong random string (npm crypto-random-string 1:1 port in pure CP)

## Install & Import

```bash
cap add crypto-random-string
```

```cp
import { fillWithRandomBytes } from "crypto-random-string";
```

## Core Exported API

- `export enum RandomStringType`
- `export class Options`
- `export fn fillWithRandomBytes(buf: []u8);`
- `export fn parseTypeName(name: &[]u8): RandomStringType?;`
- `export fn generateForCustomCharacters(alloc: std.mem.Allocator, length: usize, raw_chars: &[]u8): ![]u8;`
- `export fn cryptoRandomString(alloc: std.mem.Allocator, opts: Options): ![]u8;`
