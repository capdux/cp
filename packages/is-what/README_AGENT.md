# is-what@5.5.7 (Agent Quickref)

> JS type check functions for runtime and JSON values (isString, isNumber, isPlainObject, isEmptyObject, etc.) | License: MIT
> Import: `import { ... } from "is-what";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum JsTag`

## Functions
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
- *(+33 more in `src/index.d.cp`)*
