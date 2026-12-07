# clone-deep@4.0.1 (Agent Quickref)

> Recursively (deep) clone JSON and structured values | License: MIT
> Import: `import { ... } from "clone-deep";` | Full types: `src/index.d.cp`

## Functions
- `export fn cloneDeep(alloc: std.mem.Allocator, val: JsonValue): !JsonValue;`
- `export fn cloneDeepWith(alloc: std.mem.Allocator, val: JsonValue, instance_clone: InstanceCloneFn?): !JsonValue;`
- `export fn cloneObjectDeep(alloc: std.mem.Allocator, val: JsonValue, instance_clone: InstanceCloneFn?): !JsonValue;`
- `export fn cloneArrayDeep(alloc: std.mem.Allocator, val: JsonValue, instance_clone: InstanceCloneFn?): !JsonValue;`
- `export fn freeDeepClone(alloc: std.mem.Allocator, val: JsonValue);`
