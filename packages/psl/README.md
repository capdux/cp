[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# psl

> Version: `1.15.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Domain name parser based on the Public Suffix List (psl 1:1 port in pure CP)

## Install & Import

```bash
cap add psl
```

```cp
import { errorMessage } from "psl";
```

## Core Exported API

- `export enum PslErrorCode`
- `export class PslRule`
- `export class ParsedDomain`
- `export fn errorMessage(code: PslErrorCode): &[]u8;`
- `export fn toAsciiLower(input: &[]u8, buf: []u8): &[]u8;`
- `export fn validate(input: &[]u8): PslErrorCode?;`
- `export fn findRule(domain: &[]u8, extra_rules: &[]&[]u8): PslRule?;`
- `export fn joinParts(alloc: std.mem.Allocator, parts: &[]&[]u8): !&[]u8;`
- `export fn parseWithRules(allocator: std.mem.Allocator, input: &[]u8, extra_rules: &[]&[]u8): !ParsedDomain;`
- `export fn parse(allocator: std.mem.Allocator, input: &[]u8): !ParsedDomain;`
- `export fn get(allocator: std.mem.Allocator, input: &[]u8): !(&[]u8)?;`
- `export fn isValid(allocator: std.mem.Allocator, input: &[]u8): !bool;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`psl@1.15.0`) (https://github.com/lupomontero/psl), License: MIT
