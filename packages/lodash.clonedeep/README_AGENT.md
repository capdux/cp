# lodash.clonedeep@4.5.0 (Agent Quickref)

> The lodash method _.cloneDeep exported as a module (deep structural cloning across primitives, arrays, objects, Maps, Sets, Dates, RegExps, Buffers, ArrayBuffers, DataViews, TypedArrays, Symbols, and cyclic references). | License: MIT
> Import: `import { ... } from "lodash.clonedeep";` | Full types: `src/index.d.cp`

## Functions
- `export fn cloneDeep(arena: &mut CloneArena, value: &JsValue): !&mut JsValue;`
- `export fn cloneDeepWith(arena: &mut CloneArena, value: &JsValue, customizer: CloneCustomizer): !&mut JsValue;`
- `export fn clone(arena: &mut CloneArena, value: &JsValue): !&mut JsValue;`
- `export fn cloneWithFlags(arena: &mut CloneArena, value: &JsValue, bitmask: u8, customizer: CloneCustomizer?): !&mut JsValue;`
- `export fn mapToArray(arena: &mut CloneArena, entries: &[]JsMapEntry): ![]&JsValue;`
- `export fn setToArray(arena: &mut CloneArena, items: &[]&JsValue): ![]&JsValue;`
- `export fn arrayPush(allocator: std.mem.Allocator, target: &mut std.ArrayListUnmanaged(*const JsValue), values: &[]&JsValue): !void;`
- `export fn getValue(value: &JsValue, key: &[]u8): (&JsValue)?;`
- `export fn isDeepEqualSimple(a: &JsValue, b: &JsValue): bool;`
