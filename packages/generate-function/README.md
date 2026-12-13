[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# generate-function

> Version: `2.3.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Module that helps you write generated JavaScript functions with indentation, unique symbols, and property accessors

## Install & Import

```bash
cap add generate-function
```

```cp
import { isReserved } from "generate-function";
```

## Core Exported API

- `export class VarCounter`
- `export class ScopeEntry`
- `export class GenFun`
- `export fn isReserved(name: string): bool;`
- `export fn isProperty(name: string): bool;`
- `export fn isVariable(name: string): bool;`
- `export fn isIdentStart(c: u8): bool;`
- `export fn isIdentPart(c: u8): bool;`
- `export fn isIndentStart(c: u8): bool;`
- `export fn isIndentEnd(c: u8): bool;`
- `export fn formatS(alloc: std.mem.Allocator, s: string): ![]u8;`
- `export fn formatD(alloc: std.mem.Allocator, d: i64): ![]u8;`
- `export fn formatJsonString(alloc: std.mem.Allocator, s: string): ![]u8;`
- `export fn utilFormat(alloc: std.mem.Allocator, fmt: string, args: &[]FormatArg): ![]u8;`
- `export fn appendFormatArg(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), arg: FormatArg, spec: u8): !void;`
- `export fn genfun(alloc: std.mem.Allocator): GenFun;`
- `export fn genfunWithLine(alloc: std.mem.Allocator, first_line: string): !GenFun;`
