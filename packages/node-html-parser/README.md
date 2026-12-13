[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# node-html-parser

> Version: `9.0.15` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

A very fast HTML parser, generating a simplified DOM, with basic element query support

## Install & Import

```bash
cap add node-html-parser
```

```cp
import { findTagEnd } from "node-html-parser";
```

## Core Exported API

- `export class BlockTextElements`
- `export class ParseOptions`
- `export class ParsedDocument`
- `export fn findTagEnd(data: &[]u8, start: usize): usize?;`
- `export fn findClosingTag(data: &[]u8, tag: &[]u8, start_pos: usize): usize?;`
- `export fn reparentChildren(arena: std.mem.Allocator, source: &mut Node, parent: &mut Node): !void;`
- `export fn baseParse(arena: std.mem.Allocator, data: &[]u8, options: ParseOptions, out_stack: &mut std.ArrayListUnmanaged(*Node)): !&mut Node;`
- `export fn parse(allocator: std.mem.Allocator, data: &[]u8, options: ParseOptions): !ParsedDocument;`
- `export fn valid(allocator: std.mem.Allocator, data: &[]u8, options: ParseOptions): !bool;`
