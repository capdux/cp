[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# jsonpath-plus

> Version: `11.3.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Analyse, transform, and selectively extract data from JSON documents using JSONPath with extended operators, safe script evaluation, and JSON Pointer conversion

## Install & Import

```bash
cap add jsonpath-plus
```

```cp
import { cloneAppendSeg } from "jsonpath-plus";
```

## Core Exported API

- `export class MatchEntry`
- `export class JSONPathOptions`
- `export class JSONPathResult`
- `export class JSONPath`
- `export fn cloneAppendSeg(arena: std.mem.Allocator, base: &[]&[]u8, seg: &[]u8): !&[]&[]u8;`
- `export fn cloneAppendParent(arena: std.mem.Allocator, base: &[]&std.json.Value, p: &std.json.Value): !&[]&std.json.Value;`
- `export fn cloneJsonIntoArena(arena: std.mem.Allocator, jv: std.json.Value): !std.json.Value;`
