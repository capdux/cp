[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# lodash.isarguments

> Version: `3.1.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

The lodash method _.isArguments exported as a module

## Install & Import

```bash
cap add lodash.isarguments
```

```cp
import { objectToString } from "lodash.isarguments";
```

## Core Exported API

- `export enum JsValueKind`
- `export class JsValue`
- `export fn objectToString(value: JsValue): &[]u8;`
- `export fn hasOwnCallee(value: JsValue): bool;`
- `export fn propertyIsEnumerableCallee(value: JsValue): bool;`
- `export fn isObject(value: JsValue): bool;`
- `export fn isObjectLike(value: JsValue): bool;`
- `export fn isFunction(value: JsValue): bool;`
- `export fn isLength(value: f64?): bool;`
- `export fn isLengthInt(value: i64): bool;`
- `export fn isArrayLike(value: JsValue): bool;`
- `export fn isArrayLikeObject(value: JsValue): bool;`
- `export fn isArguments(value: JsValue): bool;`
