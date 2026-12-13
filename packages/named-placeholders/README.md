[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# named-placeholders

> Version: `1.1.6` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Compile named SQL placeholders (:name) to positional (?) or numbered ($1) parameters

## Install & Import

```bash
cap add named-placeholders
```

```cp
import { isAlpha } from "named-placeholders";
```

## Core Exported API

- `export class Param`
- `export class CompilerConfig`
- `export class ParamMatch`
- `export class CachedTree`
- `export class ParseResult`
- `export class CompileResult`
- `export class Compiler`
- `export fn isAlpha(c: u8): bool;`
- `export fn isDigit(c: u8): bool;`
- `export fn findNextParam(query: &[]u8, start_pos: usize): ParamMatch?;`
- `export fn parse(alloc: std.mem.Allocator, query: &[]u8): !ParseResult;`
- `export fn noTrailingColon(s: &[]u8): &[]u8;`
- `export fn joinTree(alloc: std.mem.Allocator, parsed: ParseResult, placeholder: &[]u8): !&[]u8;`
- `export fn lookupParam(params: &[]Param, key: &[]u8): &[]u8;`
- `export fn toArrayParams(alloc: std.mem.Allocator, sql: &[]u8, tokens: &[]&[]u8, params: (&[]Param)?): !CompileResult;`
- `export fn toNumbered(alloc: std.mem.Allocator, query: &[]u8, params: &[]Param): !CompileResult;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`named-placeholders@1.1.6`) (https://github.com/mysqljs/named-placeholders), License: MIT
