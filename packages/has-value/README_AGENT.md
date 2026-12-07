# has-value@2.0.2 (Agent Quickref)

> Returns true if a nested property value exists on an object, false if empty (1:1 port of jonschlinkert/has-value) | License: MIT
> Import: `import { ... } from "has-value";` | Full types: `src/index.d.cp`

## Functions
- `export fn isObject(val: std.json.Value): bool;`
- `export fn hasValue(alloc: std.mem.Allocator, obj: std.json.Value, path: &[]u8, options: HasValueOptions): !bool;`
- `export fn hasValueSegments(alloc: std.mem.Allocator, obj: std.json.Value, segs: &[]&[]u8, options: HasValueOptions): !bool;`
