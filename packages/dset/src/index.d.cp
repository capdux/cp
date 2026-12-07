// Type definitions for CP

export fn isUnsafeKey(k: &[]u8): bool;
export fn isArrayIndexKey(key: &[]u8): bool;
export fn parseArrayIndex(key: &[]u8): usize?;
export fn splitPath(alloc: std.mem.Allocator, path: &[]u8): ![]&[]u8;
export fn merge(alloc: std.mem.Allocator, a_in: Value, b_in: Value): !Value;
export fn dsetInternal(alloc: std.mem.Allocator, obj: &mut Value, keys: &[]&[]u8, val: Value, do_merge: bool): !void;
export fn dset(alloc: std.mem.Allocator, obj: &mut Value, path: &[]u8, val: Value): !void;
export fn dsetKeys(alloc: std.mem.Allocator, obj: &mut Value, keys: &[]&[]u8, val: Value): !void;
export fn dsetMerge(alloc: std.mem.Allocator, obj: &mut Value, path: &[]u8, val: Value): !void;
export fn dsetMergeKeys(alloc: std.mem.Allocator, obj: &mut Value, keys: &[]&[]u8, val: Value): !void;
