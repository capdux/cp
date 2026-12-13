[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# is-typedarray

> Version: `1.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Detect whether or not an object is a Typed Array (npm is-typedarray@1.0.0 1:1 port in pure CP)

## Install & Import

```bash
cap add is-typedarray
```

```cp
import { isTypedArrayTag } from "is-typedarray";
```

## Core Exported API

- `export enum TypedArrayKind`
- `export class JsValue`
- `export fn isTypedArrayTag(tag: &[]u8): bool;`
- `export fn isStrictTypedArray(arr: JsValue): bool;`
- `export fn isLooseTypedArray(arr: JsValue): bool;`
- `export fn isTypedArray(arr: JsValue): bool;`
- `export fn strict(arr: JsValue): bool;`
- `export fn loose(arr: JsValue): bool;`
