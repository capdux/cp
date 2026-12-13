[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# fn.name

> Version: `1.1.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Extract names from functions

## Install & Import

```bash
cap add fn.name
```

```cp
import { defaultTypeName } from "fn.name";
```

## Core Exported API

- `export enum ValueKind`
- `export class FnMeta`
- `export fn defaultTypeName(kind: ValueKind): &[]u8;`
- `export fn extractTypeTag(raw_tag: &[]u8): &[]u8;`
- `export fn extractNameFromSource(source: &[]u8): &[]u8;`
- `export fn name(fn_meta: FnMeta): &[]u8;`
