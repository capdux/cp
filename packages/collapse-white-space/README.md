[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# collapse-white-space

> Version: `2.1.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Replace multiple white-space characters with a single space

## Install & Import

```bash
cap add collapse-white-space
```

```cp
import { isJsUnicodeSpace } from "collapse-white-space";
```

## Core Exported API

- `export enum Style`
- `export class Options`
- `export fn isJsUnicodeSpace(cp: u32): bool;`
- `export fn matchWhitespaceAt(value: string, pos: usize, style: Style): usize;`
- `export fn replaceLineEnding(run: string): string;`
- `export fn replaceRun(run: string, start: usize, end: usize, total_len: usize, options: Options): string;`
- `export fn collapseWhiteSpace(allocator: std.mem.Allocator, value: string, options: Options): ![]u8;`
