# filter-obj@6.1.0 (Agent Quickref)

> Filter object keys and values into a new object | License: MIT
> Import: `import { ... } from "filter-obj";` | Full types: `src/index.d.cp`

## Functions
- `export fn Entry(comptime V: type): type;`
- `export fn findEnumerableEntry(comptime V: type, entries: &[]Entry(V), key: &[]u8): Entry(V)?;`
- `export fn includeKeys(comptime V: type, allocator: std.mem.Allocator, object: &[]Entry(V), keys: &[]&[]u8): ![]Entry(V);`
- `export fn includeKeysSet(comptime V: type, allocator: std.mem.Allocator, object: &[]Entry(V), key_set: &std.StringHashMapUnmanaged(void)): ![]Entry(V);`
- `export fn includeKeysByPredicate(comptime V: type, allocator: std.mem.Allocator, object: &[]Entry(V), predicate: &(&[]u8, V) => bool): ![]Entry(V);`
- `export fn excludeKeys(comptime V: type, allocator: std.mem.Allocator, object: &[]Entry(V), keys: &[]&[]u8): ![]Entry(V);`
- `export fn excludeKeysSet(comptime V: type, allocator: std.mem.Allocator, object: &[]Entry(V), key_set: &std.StringHashMapUnmanaged(void)): ![]Entry(V);`
- `export fn excludeKeysByPredicate(comptime V: type, allocator: std.mem.Allocator, object: &[]Entry(V), predicate: &(&[]u8, V) => bool): ![]Entry(V);`
