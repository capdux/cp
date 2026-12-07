// Type definitions for CP

export fn Entry(comptime V: type): type;
export fn findEnumerableEntry(comptime V: type, entries: &[]Entry(V), key: &[]u8): Entry(V)?;
export fn includeKeys(comptime V: type, allocator: std.mem.Allocator, object: &[]Entry(V), keys: &[]&[]u8): ![]Entry(V);
export fn includeKeysSet(comptime V: type, allocator: std.mem.Allocator, object: &[]Entry(V), key_set: &std.StringHashMapUnmanaged(void)): ![]Entry(V);
export fn includeKeysByPredicate(comptime V: type, allocator: std.mem.Allocator, object: &[]Entry(V), predicate: &(&[]u8, V) => bool): ![]Entry(V);
export fn excludeKeys(comptime V: type, allocator: std.mem.Allocator, object: &[]Entry(V), keys: &[]&[]u8): ![]Entry(V);
export fn excludeKeysSet(comptime V: type, allocator: std.mem.Allocator, object: &[]Entry(V), key_set: &std.StringHashMapUnmanaged(void)): ![]Entry(V);
export fn excludeKeysByPredicate(comptime V: type, allocator: std.mem.Allocator, object: &[]Entry(V), predicate: &(&[]u8, V) => bool): ![]Entry(V);
