[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# globrex

> Version: `0.1.2` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Glob to regular expression with support for extended globs, globstar and path segments

## Install & Import

```bash
cap add globrex
```

```cp
import { defaultOptions } from "globrex";
```

## Core Exported API

- `export class GlobrexOptions`
- `export class GlobrexPathResult`
- `export class GlobrexResult`
- `export enum AddOnly`
- `export class AddOpts`
- `export class GlobrexBuilder`
- `export fn defaultOptions(): GlobrexOptions;`
- `export fn hasFlag(flags: &[]u8, flag: u8): bool;`
- `export fn globrex(allocator: std.mem.Allocator, glob: &[]u8, opts: GlobrexOptions): !GlobrexResult;`
