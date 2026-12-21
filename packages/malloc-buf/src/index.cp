// Source: crates.io/malloc_buf@1.0.0 (https://github.com/SSheldon/malloc_buf, MIT) | Upstream LOC: 107 -> CP LOC: 128 (119.6%)
// Structs for handling malloc'd memory passed to CP — 1:1 port of crates.io/malloc_buf@1.0.0.
const std = @import("std");

/// Sentinel non-null dummy pointer address used for 0-length slices.
pub const DUMMY_PTR_ADDR: usize = 0x1;
/// Free callback signature compatible with libc `free` or custom deallocators.
pub type FreeFn = fn (ptr: *!?) void;
/// Error returned when a C string buffer does not contain valid UTF-8 bytes.
pub err Utf8Error { InvalidUtf8 }

/// Validates that `bytes` is valid UTF-8 (`core::str::from_utf8` check).
pub fn validateUtf8(bytes: []const u8): bool { return std.unicode.utf8ValidateSlice(bytes); }

/// Computes the length of a NUL-terminated byte pointer (`libc::strlen` equivalent).
pub fn cStrLen(ptr: [*]const u8!): usize {
    let n: usize = 0;
    unsafe { while (ptr[n] != 0) { n += 1; } }
    return n;
}

/// A type representing a `malloc`'d single value of type `T`; frees memory on `deinit`.
pub struct Malloc<T> {
    ptr: *T!;
    free_fn: (*const FreeFn)?;
    alloc: std.mem.Allocator?;

    /// Constructs a new `Malloc` for a `malloc`'d value at `ptr`.
    pub static fn fromPtr(ptr: *T!, free_fn: (*const FreeFn)?): Malloc<T> {
        return Malloc<T> { ptr: ptr, free_fn: free_fn, alloc: null };
    }
    /// Constructs a new `Malloc` allocated with `allocator`.
    pub static fn fromAlloc(allocator: std.mem.Allocator, value: T): Malloc<T>! {
        let ptr = try unsafe { allocator.create(T) };
        ptr.* = value;
        return Malloc<T> { ptr: ptr, free_fn: null, alloc: allocator };
    }
    pub fn deref(): *const T! { return _.ptr; }
    pub fn asRef(): *const T! { return _.ptr; }
    pub fn get(): T { unsafe { return _.ptr.*; } }
    pub fn deinit(*_) {
        let addr: usize = 0;
        unsafe { addr = _.ptr as usize; }
        if (addr == DUMMY_PTR_ADDR || addr == @alignOf(T)) { return; }
        if (allocator := _.alloc) { unsafe { allocator.destroy(_.ptr); } _.alloc = null; }
        else if (f := _.free_fn) { unsafe { f.*(_.ptr as *!?); } _.free_fn = null; }
    }
}

/// A type representing a `malloc`'d buffer `[T]` with length; handles null 0-length buffers safely.
pub struct MallocSlice<T> {
    ptr: [*]T!;
    length: usize;
    is_dummy: bool;
    free_fn: (*const FreeFn)?;
    alloc: std.mem.Allocator?;

    pub static fn fromArray(ptr: ([*]T!)?, count: usize, free_fn: (*const FreeFn)?): MallocSlice<T> {
        if (ptr == null && count == 0) {
            let dummy: [*]T! = undefined;
            unsafe { dummy = @ptrFromInt(@alignOf(T)); }
            return MallocSlice<T> { ptr: dummy, length: 0, is_dummy: true, free_fn: null, alloc: null };
        }
        return MallocSlice<T> { ptr: ptr.?, length: count, is_dummy: false, free_fn: free_fn, alloc: null };
    }
    pub static fn fromSliceAlloc(allocator: std.mem.Allocator, items: []const T): MallocSlice<T>! {
        if (items.len == 0) { return MallocSlice<T>.fromArray(null, 0, null); }
        const buf = try unsafe { allocator.alloc(T, items.len) };
        @memcpy(buf, items);
        return MallocSlice<T> { ptr: buf.ptr, length: buf.len, is_dummy: false, free_fn: null, alloc: allocator };
    }
    pub fn deref(): []const T {
        if (_.is_dummy || _.length == 0) { const empty: [0]T = []; return empty[0..0]; }
        unsafe { return _.ptr[0.._.length]; }
    }
    pub fn asRef(): []const T { return _.deref(); }
    pub fn len(): usize { return _.length; }
    pub fn isEmpty(): bool { return _.length == 0; }
    pub fn deinit(*_) {
        if (_.is_dummy) { return; }
        if (allocator := _.alloc) { unsafe { allocator.free(_.ptr[0.._.length]); } _.alloc = null; }
        else if (f := _.free_fn) { unsafe { f.*(_.ptr as *!?); } _.free_fn = null; }
        _.is_dummy = true;
        _.length = 0;
    }
}

/// A type representing a `malloc`'d UTF-8 C string (`Malloc<str>`), without its NUL terminator.
pub struct MallocStr {
    ptr: [*]u8!;
    length: usize;
    alloc_len: usize;
    is_dummy: bool;
    free_fn: (*const FreeFn)?;
    alloc: std.mem.Allocator?;

    pub static fn fromCStr(ptr: [*]u8!, free_fn: (*const FreeFn)?): MallocStr! {
        const n = cStrLen(ptr);
        let slice: []const u8 = "";
        unsafe { slice = ptr[0..n]; }
        if (!std.unicode.utf8ValidateSlice(slice)) { return Utf8Error.InvalidUtf8; }
        return MallocStr { ptr: ptr, length: n, alloc_len: n + 1, is_dummy: false, free_fn: free_fn, alloc: null };
    }
    pub static fn fromCStrAlloc(allocator: std.mem.Allocator, c_bytes: []const u8): MallocStr! {
        let n: usize = 0;
        while (n < c_bytes.len && c_bytes[n] != 0) { n += 1; }
        if (!std.unicode.utf8ValidateSlice(c_bytes[0..n])) { return Utf8Error.InvalidUtf8; }
        let buf = try unsafe { allocator.alloc(u8, n + 1) };
        if (n > 0) { @memcpy(buf[0..n], c_bytes[0..n]); }
        buf[n] = 0;
        return MallocStr { ptr: buf.ptr, length: n, alloc_len: n + 1, is_dummy: false, free_fn: null, alloc: allocator };
    }
    pub fn deref(): []const u8 {
        if (_.is_dummy || _.length == 0) { return ""; }
        unsafe { return _.ptr[0.._.length]; }
    }
    pub fn asRef(): []const u8 { return _.deref(); }
    pub fn len(): usize { return _.length; }
    pub fn isEmpty(): bool { return _.length == 0; }
    pub fn deinit(*_) {
        if (_.is_dummy) { return; }
        if (allocator := _.alloc) { unsafe { allocator.free(_.ptr[0.._.alloc_len]); } _.alloc = null; }
        else if (f := _.free_fn) { unsafe { f.*(_.ptr as *!?); } _.free_fn = null; }
        _.is_dummy = true;
        _.length = 0;
        _.alloc_len = 0;
    }
}
