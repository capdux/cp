[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# jsdoc-type-pratt-parser

> Version: `9.5.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Pratt parser for JSDoc, Closure, and TypeScript type expressions with AST traversal and stringification

## Install & Import

```bash
cap add jsdoc-type-pratt-parser
```

```cp
import { parse } from "jsdoc-type-pratt-parser";
```

## Core Exported API

- `export class ParseResult`
- `export fn parse(allocator: std.mem.Allocator, expression: &[]u8, mode: ParseMode): !ParseResult;`
- `export fn tryParse(allocator: std.mem.Allocator, expression: &[]u8, modes: &[]ParseMode): !ParseResult;`
- `export fn tryParseDefault(allocator: std.mem.Allocator, expression: &[]u8): !ParseResult;`
- `export fn parseName(allocator: std.mem.Allocator, expression: &[]u8, mode: ParseMode): !ParseResult;`
- `export fn parseNamePath(allocator: std.mem.Allocator, expression: &[]u8, mode: ParseMode): !ParseResult;`
