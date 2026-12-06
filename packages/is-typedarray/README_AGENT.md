# is-typedarray@1.0.0 (Agent Quickref)

> Detect whether or not an object is a Typed Array (npm is-typedarray@1.0.0 1:1 port in pure CP) | License: MIT
> Import: `import { ... } from "is-typedarray";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum TypedArrayKind`

## Functions
- `export fn isTypedArrayTag(tag: &[]u8): bool;`
- `export fn isStrictTypedArray(arr: JsValue): bool;`
- `export fn isLooseTypedArray(arr: JsValue): bool;`
- `export fn isTypedArray(arr: JsValue): bool;`
- `export fn strict(arr: JsValue): bool;`
- `export fn loose(arr: JsValue): bool;`
