[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# stack-trace

> Version: `1.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Get v8 stack traces as an array of CallSite objects (npm stack-trace 1:1 port in pure CP)

## Install & Import

```bash
cap add stack-trace
```

```cp
import { createParsedCallSite } from "stack-trace";
```

## Core Exported API

- `export class ErrorLike`
- `export class CallSiteProperties`
- `export class CallSite`
- `export fn createParsedCallSite(properties: CallSiteProperties): CallSite;`
- `export fn isAsciiDigit(ch: u8): bool;`
- `export fn isAsciiSpace(ch: u8): bool;`
- `export fn hasColonWhitespace(s: &[]u8): bool;`
- `export fn isExcludedScheme(s: &[]u8): bool;`
- `export fn isDashedSeparator(line: &[]u8): bool;`
- `export fn parseSourceLocation(input: &[]u8): SourceLoc?;`
- `export fn parseAtLine(line: &[]u8): CallSite?;`
- `export fn parseStack(allocator: std.mem.Allocator, stack: &[]u8): ![]CallSite;`
- `export fn parse(allocator: std.mem.Allocator, err: ErrorLike): ![]CallSite;`
- `export fn getFromStack(allocator: std.mem.Allocator, stack: &[]u8, below_fn: (&[]u8)?): ![]CallSite;`
- `export fn get(allocator: std.mem.Allocator, below_fn: (&[]u8)?): ![]CallSite;`
