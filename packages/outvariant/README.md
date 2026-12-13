[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# outvariant

> Version: `1.4.3` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Type-safe implementation of invariant with positionals (npm outvariant 1:1 port in pure CP)

## Install & Import

```bash
cap add outvariant
```

```cp
import { isObjectTagString } from "outvariant";
```

## Core Exported API

- `export class InvariantError`
- `export class CustomInvariantError`
- `export fn isObjectTagString(s: &[]u8): bool;`
- `export fn formatJsonString(allocator: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn positionalAsString(allocator: std.mem.Allocator, positional: Positional): ![]u8;`
- `export fn positionalAsNumber(allocator: std.mem.Allocator, positional: Positional): ![]u8;`
- `export fn positionalAsJson(allocator: std.mem.Allocator, positional: Positional): ![]u8;`
- `export fn serializePositional(allocator: std.mem.Allocator, positional: Positional, flag: u8): ![]u8;`
- `export fn isPositionalFlag(ch: u8): bool;`
- `export fn format(allocator: std.mem.Allocator, message: &[]u8, positionals: &[]Positional): ![]u8;`
- `export fn cleanErrorStack(allocator: std.mem.Allocator, stack: &[]u8): ![]u8;`
- `export fn invariantCheck(allocator: std.mem.Allocator, predicate: bool, message: &[]u8, positionals: &[]Positional): !InvariantError?;`
- `export fn invariant(allocator: std.mem.Allocator, predicate: bool, message: &[]u8, positionals: &[]Positional, out_err: (&mut InvariantError)??): void ! OutvariantError;`
- `export fn invariantAs(allocator: std.mem.Allocator, factory: CustomErrorFactory, predicate: bool, message: &[]u8, positionals: &[]Positional, out_err: (&mut CustomInvariantError)??): void ! AnyErr;`
