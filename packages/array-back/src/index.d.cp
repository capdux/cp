// Type definitions for CP

export fn ArrayInput(comptime T: type): type;
export fn empty(comptime T: type, alloc: std.mem.Allocator): ![]T;
export fn fromScalar(comptime T: type, alloc: std.mem.Allocator, value: T): ![]T;
export fn fromOptional(comptime T: type, alloc: std.mem.Allocator, input: T?): ![]T;
export fn fromSlice(comptime T: type, alloc: std.mem.Allocator, items: &[]T): ![]T;
export fn fromOptionalSlice(comptime T: type, alloc: std.mem.Allocator, input: (&[]T)?): ![]T;
export fn arrayify(comptime T: type, alloc: std.mem.Allocator, input: ArrayInput(T)): ![]T;
