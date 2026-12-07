// Type definitions for CP

import { NonEmpty } from "./core.cp";
export fn nonempty1(comptime T: type, alloc: std.mem.Allocator, a: T): NonEmpty<T>;
export fn nonempty2(comptime T: type, alloc: std.mem.Allocator, a: T, b: T): NonEmpty<T>;
export fn nonempty3(comptime T: type, alloc: std.mem.Allocator, a: T, b: T, c: T): NonEmpty<T>;
export fn nonempty4(comptime T: type, alloc: std.mem.Allocator, a: T, b: T, c: T, d: T): NonEmpty<T>;
export fn nonempty5(comptime T: type, alloc: std.mem.Allocator, a: T, b: T, c: T, d: T, e: T): NonEmpty<T>;
export fn nonemptyFrom(comptime T: type, alloc: std.mem.Allocator, head: T, tail: &[]T): NonEmpty<T>;
