// Type definitions for CP

import { strEq } from "cap:ascii";
export fn contains(comptime T: type, items: &[]T, needle: T): bool;
export fn containsString(items: &[]&[]u8, needle: &[]u8): bool;
export fn arrUnionInto(comptime T: type, alloc: std.mem.Allocator, init: &mut std.ArrayListUnmanaged(T), arrays: &[]&[]T): !void;
export fn arrUnion(comptime T: type, alloc: std.mem.Allocator, arrays: &[]&[]T): ![]T;
export fn arrUnionStrings(alloc: std.mem.Allocator, arrays: &[]&[]&[]u8): ![]&[]u8;
