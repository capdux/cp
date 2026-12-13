[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# ansi-html-community

> Version: `0.0.8` | License: `Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

An elegant lib that converts ANSI escape coded text to HTML

## Install & Import

```bash
cap add ansi-html-community
```

```cp
import { containsSeq } from "ansi-html-community";
```

## Core Exported API

- `export class Colors`
- `export class ColorOverrides`
- `export class AnsiHtml`
- `export fn containsSeq(items: &[]string, seq: string): bool;`
- `export fn isOpenSeq(seq: string): bool;`
- `export fn ansiHtml(alloc: std.mem.Allocator, text: string): ![]u8;`
