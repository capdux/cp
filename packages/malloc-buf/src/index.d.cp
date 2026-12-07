// Type definitions for CP

export error Utf8Error { InvalidUtf8 }

export class Utf8ErrorInfo {
    valid_up_to: usize,
    error_len: u8?,
    fn validUpTo(): usize;
    fn errorLen(): u8?;
}

export fn validateUtf8(bytes: &[]u8): Utf8ErrorInfo?;
export fn cStrLen(ptr: [*]&u8!): usize;
export class Malloc {
    ptr: *T!,
    free_fn: (&FreeFn)?,
    alloc: std.mem.Allocator?,
    fn fromPtr(ptr: *T!, free_fn: (&FreeFn)?): Malloc<T>;
    fn fromAlloc(allocator: std.mem.Allocator, value: T): !Malloc<T>;
    fn deref(): *&T!;
    fn asRef(): *&T!;
    fn get(): T;
    fn deinit(_: auto);
}

export class MallocSlice {
    ptr: [*]T!,
    length: usize,
    is_dummy: bool,
    free_fn: (&FreeFn)?,
    alloc: std.mem.Allocator?,
    fn fromArray(ptr: [*]T!?, len: usize, free_fn: (&FreeFn)?): MallocSlice<T>;
    fn fromSliceAlloc(allocator: std.mem.Allocator, items: &[]T): !MallocSlice<T>;
    fn deref(): &[]T;
    fn asRef(): &[]T;
    fn len(): usize;
    fn isEmpty(): bool;
    fn deinit(_: auto);
}

export class MallocStr {
    ptr: [*]u8!,
    length: usize,
    alloc_len: usize,
    is_dummy: bool,
    free_fn: (&FreeFn)?,
    alloc: std.mem.Allocator?,
    fn fromCStr(ptr: [*]u8!, free_fn: (&FreeFn)?): !MallocStr;
    fn fromCStrAlloc(allocator: std.mem.Allocator, c_bytes: &[]u8): !MallocStr;
    fn deref(): &[]u8;
    fn asRef(): &[]u8;
    fn len(): usize;
    fn isEmpty(): bool;
    fn deinit(_: auto);
}

