[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# is-what

> Version: `5.5.7` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

JS type check functions for runtime and JSON values (isString, isNumber, isPlainObject, isEmptyObject, etc.)

## Install & Import

```bash
cap add is-what
```

```cp
import { getType } from "is-what";
```

## Core Exported API

- `export enum JsTag`
- `export class JsProp`
- `export class JsValue`
- `export fn getType(payload: JsValue): &[]u8;`
- `export fn isUndefined(payload: JsValue): bool;`
- `export fn isNull(payload: JsValue): bool;`
- `export fn isNullOrUndefined(payload: JsValue): bool;`
- `export fn isBoolean(payload: JsValue): bool;`
- `export fn isNumber(payload: JsValue): bool;`
- `export fn isNaNValue(payload: JsValue): bool;`
- `export fn isInteger(payload: JsValue): bool;`
- `export fn isPositiveNumber(payload: JsValue): bool;`
- `export fn isNegativeNumber(payload: JsValue): bool;`
- `export fn isPositiveInteger(payload: JsValue): bool;`
- `export fn isNegativeInteger(payload: JsValue): bool;`
- `export fn isBigInt(payload: JsValue): bool;`
- `export fn isString(payload: JsValue): bool;`
- `export fn isEmptyString(payload: JsValue): bool;`
- `export fn isFullString(payload: JsValue): bool;`
- `export fn isHexDecimal(payload: JsValue): bool;`
- `export fn isSymbol(payload: JsValue): bool;`
- `export fn isPrimitive(payload: JsValue): bool;`
- `export fn isArray(payload: JsValue): bool;`
- `export fn isEmptyArray(payload: JsValue): bool;`
- `export fn isFullArray(payload: JsValue): bool;`
- `export fn isPlainObject(payload: JsValue): bool;`
- `export fn isObject(payload: JsValue): bool;`
- `export fn isAnyObject(payload: JsValue): bool;`
- `export fn isObjectLike(payload: JsValue): bool;`
- `export fn isEmptyObject(payload: JsValue): bool;`
- `export fn isFullObject(payload: JsValue): bool;`
- `export fn isFunction(payload: JsValue): bool;`
- `export fn isDate(payload: JsValue): bool;`
- `export fn isRegExp(payload: JsValue): bool;`
- `export fn isMap(payload: JsValue): bool;`
- `export fn isSet(payload: JsValue): bool;`
- `export fn isWeakMap(payload: JsValue): bool;`
- `export fn isWeakSet(payload: JsValue): bool;`
- `export fn isPromise(payload: JsValue): bool;`
- `export fn isError(payload: JsValue): bool;`
- `export fn isBlob(payload: JsValue): bool;`
- `export fn isFile(payload: JsValue): bool;`
- `export fn isIterable(payload: JsValue): bool;`
- See [src/index.d.cp](./src/index.d.cp) for full signatures.

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`is-what@5.5.7`) (https://github.com/mesqueeb/is-what), License: MIT
