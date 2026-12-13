[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# flow-parser

> Version: `0.346.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

JavaScript and Flow parser with ESTree AST, visitor keys, traverser, transforms, binary AST deserializer, and Babel plugin

## Install & Import

```bash
cap add flow-parser
```

```cp
import { parse } from "flow-parser";
```

## Core Exported API

- `export class Transforms`
- `export fn parse(alloc: std.mem.Allocator, code: &[]u8, opts: ParserOptions?): !ParseResult;`
