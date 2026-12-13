[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# gix-pathspec

> Version: `0.23.0` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Parse git path specifications and match paths — 1:1 port of crates.io/gix-pathspec

## Install & Import

```bash
cap add gix-pathspec
```

```cp
import { parse } from "gix-pathspec";
```

## Core Exported API

- `export enum Case`
- `export class MagicSignature`
- `export enum SearchMode`
- `export class Defaults`
- `export class AttrAssignment`
- `export class AttrOutcome`
- `export fn parse(allocator: std.mem.Allocator, input: &[]u8, default: Defaults): Pattern ! PathspecError;`
