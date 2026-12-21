// Source: crates.io/maybe-uninit@2.0.0 (https://github.com/est31/maybe-uninit, Apache-2.0 OR MIT) | Upstream LOC: 604 -> CP LOC: 536 (88.7%)
// Explicitly uninitialized memory container `MaybeUninit(T)` plus array/slice initialization helpers.

const std = @import("std");

pub const MaybeUninitError = error{
    LengthMismatch,
    NotInitialized,
    OutOfMemory,
};

/// A wrapper type to construct uninitialized instances of `T`.
/// Mirrors Rust's `core::mem::MaybeUninit<T>` / `maybe_uninit::MaybeUninit<T>`.
pub fn MaybeUninit(comptime T: type): type {
    return struct {
        const Self = @This();

        pub storage: T,

        /// Creates a new `MaybeUninit(T)` initialized with the given value.
        pub static fn init(val: T): Self {
            return Self{ .storage = val };
        }

        /// Creates a new `MaybeUninit(T)` in an uninitialized state.
        pub static fn uninit(): Self {
            return Self{ .storage = undefined };
        }

        /// Creates a new `MaybeUninit(T)` in a zero-initialized state.
        pub static fn zeroed(): Self {
            return Self{ .storage = std.mem.zeroes(T) };
        }

        /// Creates a new fixed array `[N]MaybeUninit(T)` in an uninitialized state.
        pub static fn uninitArray(comptime N: usize): [N]Self {
            let arr: [N]Self = undefined;
            return arr;
        }

        /// Creates a new fixed array `[N]MaybeUninit(T)` in a zeroed state.
        pub static fn zeroedArray(comptime N: usize): [N]Self {
            let arr: [N]Self = undefined;
            let i: usize = 0;
            while (i < N) {
                arr[i] = Self.zeroed();
                i += 1;
            }
            return arr;
        }

        /// Sets the value of the `MaybeUninit(T)` and returns a mutable pointer to it.
        pub fn write(*_, val: T): *T {
            _.storage = val;
            return &_.storage;
        }

        /// Gets a raw pointer to the contained value.
        pub fn asPtr(*_): *const T {
            return &_.storage;
        }

        /// Gets a mutable raw pointer to the contained value.
        pub fn asMutPtr(*_): *T {
            return &_.storage;
        }

        /// Extracts the value from the `MaybeUninit(T)` container.
        /// Caller guarantees the value has been initialized.
        pub fn assumeInit(): T {
            return _.storage;
        }

        /// Extracts the value from the container by reading through its pointer.
        pub fn assumeInitRead(): T {
            return _.storage;
        }

        /// Gets a shared reference to the contained value.
        pub fn assumeInitRef(*_): *const T {
            return &_.storage;
        }

        /// Gets a mutable reference to the contained value.
        pub fn assumeInitMut(*_): *T {
            return &_.storage;
        }

        /// Overwrites the underlying memory with zeros.
        pub fn zeroInPlace(*_) {
            _.storage = std.mem.zeroes(T);
        }

        /// Copies bytes from a raw byte slice of exact length `@sizeOf(T)` into storage.
        pub fn writeBytes(*_, src: []const u8): !void {
            if (src.len != @sizeOf(T)) return MaybeUninitError.LengthMismatch;
            @memcpy(std.mem.asBytes(&_.storage), src);
        }

        /// Copies the underlying bytes of storage into `dst` (must be at least `@sizeOf(T)` bytes).
        pub fn readBytes(dst: []u8): !usize {
            if (dst.len < @sizeOf(T)) return MaybeUninitError.LengthMismatch;
            @memcpy(dst[0..@sizeOf(T)], std.mem.asBytes(&_.storage));
            return @sizeOf(T);
        }

        /// Returns the byte size of `T`.
        pub static fn byteSize(): usize {
            return @sizeOf(T);
        }

        /// Returns the alignment of `T`.
        pub static fn byteAlign(): usize {
            return @alignOf(T);
        }
    };
}

/// Checked runtime-tracked variant of `MaybeUninit(T)` that records initialization state.
pub fn CheckedMaybeUninit(comptime T: type): type {
    return struct {
        const Self = @This();

        pub inner: MaybeUninit(T),
        pub initialized: bool,

        pub static fn uninit(): Self {
            return Self{
                .inner = MaybeUninit(T).uninit(),
                .initialized = false,
            };
        }

        pub static fn init(val: T): Self {
            return Self{
                .inner = MaybeUninit(T).init(val),
                .initialized = true,
            };
        }

        pub static fn zeroed(): Self {
            return Self{
                .inner = MaybeUninit(T).zeroed(),
                .initialized = true,
            };
        }

        pub fn isInitialized(): bool {
            return _.initialized;
        }

        pub fn write(*_, val: T): *T {
            _.initialized = true;
            return _.inner.write(val);
        }

        pub fn tryAssumeInit(): !T {
            if (!_.initialized) return MaybeUninitError.NotInitialized;
            return _.inner.assumeInit();
        }

        pub fn tryAssumeInitRef(*_): !(*const T) {
            if (!_.initialized) return MaybeUninitError.NotInitialized;
            return _.inner.assumeInitRef();
        }

        pub fn tryAssumeInitMut(*_): !(*T) {
            if (!_.initialized) return MaybeUninitError.NotInitialized;
            return _.inner.assumeInitMut();
        }

        pub fn clear(*_) {
            _.initialized = false;
            _.inner = MaybeUninit(T).uninit();
        }

        pub fn take(*_): !T {
            if (!_.initialized) return MaybeUninitError.NotInitialized;
            const val = _.inner.assumeInit();
            _.initialized = false;
            return val;
        }
    };
}

/// Initialize a slice of `MaybeUninit(T)` by copying elements from `src`.
pub fn writeSlice(comptime T: type, dst: []MaybeUninit(T), src: []const T): ![]T {
    if (dst.len != src.len) return MaybeUninitError.LengthMismatch;
    let i: usize = 0;
    while (i < src.len) {
        * = dst[i].write(src[i]);
        i += 1;
    }
    return sliceAssumeInitMut(T, dst);
}

/// Initialize every element of `dst` with `value`.
pub fn fillSlice(comptime T: type, dst: []MaybeUninit(T), value: T): []T {
    let i: usize = 0;
    while (i < dst.len) {
        * = dst[i].write(value);
        i += 1;
    }
    return sliceAssumeInitMut(T, dst);
}

/// Initialize every element of `dst` with zeros.
pub fn zeroSlice(comptime T: type, dst: []MaybeUninit(T)): []T {
    let i: usize = 0;
    while (i < dst.len) {
        dst[i] = MaybeUninit(T).zeroed();
        i += 1;
    }
    return sliceAssumeInitMut(T, dst);
}

/// Convert a `&[MaybeUninit<T>]` into `&[T]` assuming all elements are initialized.
pub fn sliceAssumeInitRef(comptime T: type, slice: []const MaybeUninit(T)): []const T {
    return std.mem.bytesAsSlice(T, std.mem.sliceAsBytes(slice));
}

/// Convert a `&mut [MaybeUninit<T>]` into `&mut [T]` assuming all elements are initialized.
pub fn sliceAssumeInitMut(comptime T: type, slice: []MaybeUninit(T)): []T {
    return std.mem.bytesAsSlice(T, std.mem.sliceAsBytes(slice));
}

/// Convert a `[N]MaybeUninit(T)` into `[N]T` assuming every element is initialized.
pub fn arrayAssumeInit(comptime T: type, comptime N: usize, arr: [N]MaybeUninit(T)): [N]T {
    let out: [N]T = undefined;
    let i: usize = 0;
    while (i < N) {
        out[i] = arr[i].assumeInit();
        i += 1;
    }
    return out;
}

/// Initialize a `[N]MaybeUninit(T)` using a generator function `gen(ctx, index)`.
pub fn initArrayWith(
    comptime T: type,
    comptime N: usize,
    ctx: anytype,
    gen: *const fn (@TypeOf(ctx), usize) T,
): [N]T {
    let arr = MaybeUninit(T).uninitArray(N);
    let i: usize = 0;
    while (i < N) {
        * = arr[i].write(gen(ctx, i));
        i += 1;
    }
    return arrayAssumeInit(T, N, arr);
}

/// Allocate an uninitialized heap slice `[]MaybeUninit(T)` of length `len`.
pub fn allocUninitSlice(comptime T: type, allocator: std.mem.Allocator, len: usize): ![]MaybeUninit(T) {
    return unsafe { allocator.alloc(MaybeUninit(T), len) };
}

/// Allocate a zero-initialized heap slice `[]MaybeUninit(T)` of length `len`.
pub fn allocZeroedSlice(comptime T: type, allocator: std.mem.Allocator, len: usize): ![]MaybeUninit(T) {
    let s = try unsafe { allocator.alloc(MaybeUninit(T), len) };
    let i: usize = 0;
    while (i < len) {
        s[i] = MaybeUninit(T).zeroed();
        i += 1;
    }
    return s;
}

/// Stack-backed fixed-capacity buffer built on `[N]MaybeUninit(T)` (similar to `ArrayVec` scratch).
pub fn UninitBuffer(comptime T: type, comptime CAP: usize): type {
    return struct {
        const Self = @This();

        pub data: [CAP]MaybeUninit(T),
        pub count: usize,

        pub static fn init(): Self {
            return Self{
                .data = MaybeUninit(T).uninitArray(CAP),
                .count = 0,
            };
        }

        pub fn len(): usize {
            return _.count;
        }

        pub fn capacity(): usize {
            return CAP;
        }

        pub fn isEmpty(): bool {
            return _.count == 0;
        }

        pub fn isFull(): bool {
            return _.count == CAP;
        }

        pub fn spareCapacity(*_): []MaybeUninit(T) {
            return _.data[_.count..CAP];
        }

        pub fn push(*_, value: T): !void {
            if (_.count >= CAP) return MaybeUninitError.LengthMismatch;
            * = _.data[_.count].write(value);
            _.count += 1;
        }

        pub fn pop(*_): T? {
            if (_.count == 0) return null;
            _.count -= 1;
            return _.data[_.count].assumeInit();
        }

        pub fn asSlice(): []const T {
            return sliceAssumeInitRef(T, _.data[0.._.count]);
        }

        pub fn asMutSlice(*_): []T {
            return sliceAssumeInitMut(T, _.data[0.._.count]);
        }

        pub fn clear(*_) {
            _.count = 0;
        }

        pub fn extendFromSlice(*_, src: []const T): !void {
            if (_.count + src.len > CAP) return MaybeUninitError.LengthMismatch;
            * = try writeSlice(T, _.data[_.count .. _.count + src.len], src);
            _.count += src.len;
        }

        pub fn get(idx: usize): T? {
            if (idx >= _.count) return null;
            return _.data[idx].assumeInit();
        }

        pub fn set(*_, idx: usize, val: T): !void {
            if (idx >= _.count) return MaybeUninitError.LengthMismatch;
            * = _.data[idx].write(val);
        }

        pub fn truncate(*_, new_len: usize) {
            if (new_len < _.count) {
                _.count = new_len;
            }
        }
    };
}

/// Borrowed cursor into a `[]MaybeUninit(u8)` buffer for incremental safe initialization (mirrors `BorrowedBuf`).
pub struct BorrowedBuf {
    pub buf: []MaybeUninit(u8),
    pub filled: usize,
    pub init_len: usize,

    pub static fn init(buf: []MaybeUninit(u8)): BorrowedBuf {
        return BorrowedBuf{
            .buf = buf,
            .filled = 0,
            .init_len = 0,
        };
    }

    pub fn capacity(): usize {
        return _.buf.len;
    }

    pub fn filledLen(): usize {
        return _.filled;
    }

    pub fn initLen(): usize {
        return _.init_len;
    }

    pub fn remaining(): usize {
        return _.buf.len - _.filled;
    }

    pub fn filledSlice(): []const u8 {
        return std.mem.sliceAsBytes(_.buf[0.._.filled]);
    }

    pub fn append(*_, data: []const u8): !void {
        if (_.filled + data.len > _.buf.len) return MaybeUninitError.LengthMismatch;
        * = try writeSlice(u8, _.buf[_.filled .. _.filled + data.len], data);
        _.filled += data.len;
        if (_.filled > _.init_len) {
            _.init_len = _.filled;
        }
    }

    pub fn clear(*_) {
        _.filled = 0;
    }

    pub fn setFilled(*_, n: usize): !void {
        if (n > _.init_len) return MaybeUninitError.NotInitialized;
        _.filled = n;
    }

    pub fn zeroUninit(*_) {
        if (_.init_len < _.buf.len) {
            * = zeroSlice(u8, _.buf[_.init_len.._.buf.len]);
            _.init_len = _.buf.len;
        }
    }

    pub fn isFull(): bool {
        return _.filled == _.buf.len;
    }

    pub fn isEmpty(): bool {
        return _.filled == 0;
    }

    pub fn rewind(*_) {
        _.filled = 0;
    }
}

/// Convenience helper: copy `src` into a freshly allocated `[]T` via `MaybeUninit(T)`.
pub fn cloneSliceViaUninit(comptime T: type, allocator: std.mem.Allocator, src: []const T): ![]T {
    const raw = try allocUninitSlice(T, allocator, src.len);
    return writeSlice(T, raw, src);
}

/// Convenience helper: initialize a single heap-allocated `T` via `MaybeUninit(T)`.
pub fn boxInit(comptime T: type, allocator: std.mem.Allocator, val: T): !(*T) {
    let slot = try unsafe { allocator.create(T) };
    slot.* = val;
    return slot;
}

/// Convenience helper: zero-initialize a single heap-allocated `T` via `MaybeUninit(T)`.
pub fn boxZeroed(comptime T: type, allocator: std.mem.Allocator): !(*T) {
    let slot = try unsafe { allocator.create(T) };
    slot.* = std.mem.zeroes(T);
    return slot;
}

/// Read an unaligned value of type `T` from a byte slice via `MaybeUninit(T)`.
pub fn readUnaligned(comptime T: type, bytes: []const u8): !T {
    let slot = MaybeUninit(T).uninit();
    try slot.writeBytes(bytes);
    return slot.assumeInit();
}

/// Write a value of type `T` into a byte slice via `MaybeUninit(T)`.
pub fn writeUnaligned(comptime T: type, val: T, dst: []u8): !usize {
    const slot = MaybeUninit(T).init(val);
    return slot.readBytes(dst);
}

/// Swap two `MaybeUninit(T)` containers in place.
pub fn swapUninit(comptime T: type, a: *MaybeUninit(T), b: *MaybeUninit(T)) {
    const tmp = a.*;
    a.* = b.*;
    b.* = tmp;
}

/// Check if a `MaybeUninit(T)` container's underlying bytes are all zero.
pub fn isAllZeroBytes(comptime T: type, slot: *const MaybeUninit(T)): bool {
    const bytes = std.mem.asBytes(&slot.storage);
    let i: usize = 0;
    while (i < bytes.len) {
        if (bytes[i] != 0) return false;
        i += 1;
    }
    return true;
}

/// Compare two initialized `MaybeUninit(T)` containers byte-for-byte.
pub fn eqlBytes(comptime T: type, a: *const MaybeUninit(T), b: *const MaybeUninit(T)): bool {
    return std.mem.eql(u8, std.mem.asBytes(&a.storage), std.mem.asBytes(&b.storage));
}

/// Copy `count` elements from `src` to `dst` `MaybeUninit(T)` slices.
pub fn copyFromSlice(comptime T: type, dst: []MaybeUninit(T), src: []const T): !usize {
    if (src.len > dst.len) return MaybeUninitError.LengthMismatch;
    let i: usize = 0;
    while (i < src.len) {
        * = dst[i].write(src[i]);
        i += 1;
    }
    return src.len;
}

/// Reinterpret a byte buffer as a `[]MaybeUninit(u8)` slice.
pub fn bytesAsUninit(bytes: []u8): []MaybeUninit(u8) {
    const out: []MaybeUninit(u8) = std.mem.bytesAsSlice(MaybeUninit(u8), bytes);
    return out;
}

/// Zero-initialize a raw byte slice through `MaybeUninit(u8)`.
pub fn zeroBytes(bytes: []u8) {
    let uninit_slice = bytesAsUninit(bytes);
    * = zeroSlice(u8, uninit_slice);
}

/// Create a `MaybeUninit(T)` filled with a repeated byte pattern.
pub fn filledWithByte(comptime T: type, byte: u8): MaybeUninit(T) {
    let slot = MaybeUninit(T).uninit();
    @memset(std.mem.asBytes(&slot.storage), byte);
    return slot;
}

/// Copy a `T` value into `MaybeUninit(T)` and return the initialized container.
pub fn fromValue(comptime T: type, val: T): MaybeUninit(T) {
    return MaybeUninit(T).init(val);
}

/// Return whether `MaybeUninit(T)` has the exact same size as `T` (guaranteed transparent layout).
pub fn isTransparent(comptime T: type): bool {
    return @sizeOf(MaybeUninit(T)) == @sizeOf(T) and @alignOf(MaybeUninit(T)) == @alignOf(T);
}

/// Helper to initialize a pair of `MaybeUninit(T)` values simultaneously.
pub fn initPair(comptime T: type, a: T, b: T): [2]T {
    let arr = MaybeUninit(T).uninitArray(2);
    * = arr[0].write(a);
    * = arr[1].write(b);
    return arrayAssumeInit(T, 2, arr);
}

/// Helper to initialize a triple of `MaybeUninit(T)` values simultaneously.
pub fn initTriple(comptime T: type, a: T, b: T, c: T): [3]T {
    let arr = MaybeUninit(T).uninitArray(3);
    * = arr[0].write(a);
    * = arr[1].write(b);
    * = arr[2].write(c);
    return arrayAssumeInit(T, 3, arr);
}
