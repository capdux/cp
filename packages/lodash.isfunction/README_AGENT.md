# lodash.isfunction@3.0.9 (Agent Quickref)

> The lodash method _.isFunction exported as a module | License: MIT
> Import: `import { ... } from "lodash.isfunction";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum JsValueKind`

## Functions
- `export fn intrinsicToStringTag(kind: JsValueKind): &[]u8;`
- `export fn objectToString(value: JsValue): &[]u8;`
- `export fn getRawTag(value: &mut JsValue): &[]u8;`
- `export fn baseGetTag(value: JsValue): &[]u8;`
- `export fn isObject(value: JsValue): bool;`
- `export fn isFunctionTag(tag: &[]u8): bool;`
- `export fn isFunction(value: JsValue): bool;`
- `export fn isFnType(comptime T: type): bool;`
