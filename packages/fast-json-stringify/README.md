[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# fast-json-stringify

> Version: `7.4.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

JSON Schema Draft-07 compiled fast JSON serializer with coercion, ISO date-time formatting, $ref resolver, combinators, validator, projection planner, and standalone codegen

## Install & Import

```bash
cap add fast-json-stringify
```

```cp
import { fastJsonStringify } from "fast-json-stringify";
```

## Core Exported API

- `export enum ObjectMechanism`
- `export class BuildOptions`
- `export class CompiledStringifier`
- `export fn fastJsonStringify(alloc: std.mem.Allocator, schema_json: &[]u8, value: JsonValue, opts: BuildOptions): ![]u8;`
