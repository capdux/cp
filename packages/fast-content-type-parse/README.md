[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# fast-content-type-parse

> Version: `4.0.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Parse HTTP Content-Type header according to RFC 9110

## Install & Import

```bash
cap add fast-content-type-parse
```

```cp
import { buildCharClass } from "fast-content-type-parse";
```

## Core Exported API

- `export class ContentType`
- `export class InternalResult`
- `export fn buildCharClass(): [256]u8;`
- `export fn defaultContentType(): ContentType;`
- `export fn unescapeQuotedPairs(alloc: std.mem.Allocator, header: string, start_in: usize, end: usize): ![]u8;`
- `export fn toLowerAlloc(alloc: std.mem.Allocator, s: string): ![]u8;`
- `export fn parseHeader(alloc: std.mem.Allocator, header: string): !InternalResult;`
- `export fn parse(alloc: std.mem.Allocator, header: string): ContentType ! ParseError;`
- `export fn safeParse(alloc: std.mem.Allocator, header: string): ContentType ! std.mem.Allocator.Error;`
