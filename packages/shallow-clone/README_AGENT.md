# shallow-clone@3.0.1 (Agent Quickref)

> Creates a shallow clone of any JSON or structured value | License: MIT
> Import: `import { ... } from "shallow-clone";` | Full types: `src/index.d.cp`

## Functions
- `export fn kindOf(val: JsonValue): &[]u8;`
- `export fn shallowClone(alloc: std.mem.Allocator, val: JsonValue): !JsonValue;`
- `export fn freeShallowClone(alloc: std.mem.Allocator, val: JsonValue);`
- `export fn cloneDate(val: DateValue): DateValue;`
- `export fn cloneRegExp(val: RegExpValue): RegExpValue;`
- `export fn cloneBuffer(alloc: std.mem.Allocator, buf: &[]u8): ![]u8;`
- `export fn cloneArrayBuffer(alloc: std.mem.Allocator, buf: &[]u8): ![]u8;`
- `export fn cloneTypedArray(val: TypedArraySlice): TypedArraySlice;`
