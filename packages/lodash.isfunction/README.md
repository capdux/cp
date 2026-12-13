[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# lodash.isfunction

> Version: `3.0.9` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

The lodash method _.isFunction exported as a module

## Install & Import

```bash
cap add lodash.isfunction
```

```cp
import { intrinsicToStringTag } from "lodash.isfunction";
```

## Core Exported API

- `export enum JsValueKind`
- `export class JsValue`
- `export fn intrinsicToStringTag(kind: JsValueKind): &[]u8;`
- `export fn objectToString(value: JsValue): &[]u8;`
- `export fn getRawTag(value: &mut JsValue): &[]u8;`
- `export fn baseGetTag(value: JsValue): &[]u8;`
- `export fn isObject(value: JsValue): bool;`
- `export fn isFunctionTag(tag: &[]u8): bool;`
- `export fn isFunction(value: JsValue): bool;`
- `export fn isFnType(comptime T: type): bool;`
