// Type definitions for CP

import { JSON, JsonValue, JsonField } from "cap:json";
export fn fieldKeyDesc(_: void, a: JsonField, b: JsonField): bool;
export fn writeHash(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), val: JsonValue): !void;
export fn stableHash(alloc: std.mem.Allocator, val: JsonValue): ![]u8;
export fn hash(alloc: std.mem.Allocator, val: JsonValue): ![]u8;
export fn stableHashJson(alloc: std.mem.Allocator, src: &[]u8): ![]u8;
