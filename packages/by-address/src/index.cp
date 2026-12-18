// Source: crates.io/by_address@1.2.1 (https://github.com/mbrubeck/by_address, MIT OR Apache-2.0) | Upstream LOC: 369 -> CP LOC: 394 (106.8%)
//
// Wrapper types for by-address comparison, ordering, and hashing of pointers.
// Ported from Rust `by_address` v1.2.1 (`src/lib.rs`).
//
// Provides:
// - `ByAddress(T)`: compares, orders, and hashes by full pointer identity (data address + length for slices/fat pointers)
// - `ByThinAddress(T)`: compares, orders, and hashes by thin data address only (omitting slice length / fat metadata)
// - `ByAddressContext(T)` / `ByThinAddressContext(T)`: `std.HashMap` contexts
// - `ByAddressHashMap(K, V)` / `ByThinAddressHashMap(K, V)`: convenience hash map aliases
// - `byAddress(val)` / `byThinAddress(val)` ergonomic constructors and raw address helpers

const std = @import("std");
import { Hash } from "cap:hash";

/// Ordering result returned by pointer address comparisons.
pub enum Order {
    Less,
    Equal,
    Greater,
}

/// Returns `true` if `T` is a Zig slice (fat pointer carrying both `.ptr` and `.len`).
pub fn isFatPointerType(comptime T: type): bool {
    const info = @typeInfo(T);
    switch (info) {
        .pointer => |ptr| return ptr.size == .slice,
        else => return false,
    }
}

/// Extracts the raw data memory address (`usize`) of a pointer, slice, optional pointer,
/// or smart-pointer struct providing `.ptr` or `.deref()`.
pub fn rawAddr(val: anytype): usize {
    const T = @TypeOf(val);
    const info = @typeInfo(T);
    switch (info) {
        .pointer => |ptr| {
            if (ptr.size == .slice) {
                return unsafe { @intFromPtr(val.ptr) };
            }
            return unsafe { @intFromPtr(val) };
        },
        .optional => {
            if (v := val) {
                return rawAddr(v);
            }
            return 0;
        },
        .@"struct" => {
            if (@hasDecl(T, "deref")) {
                return rawAddr(val.deref());
            }
            if (@hasField(T, "ptr")) {
                return unsafe { @intFromPtr(val.ptr) };
            }
            if (@hasField(T, "inner")) {
                return rawAddr(val.inner);
            }
            @compileError("by-address: struct type must expose deref(), ptr, or inner");
        },
        else => @compileError("by-address: expected a pointer, slice, optional pointer, or pointer wrapper type"),
    }
}

/// Extracts the fat-pointer metadata length for slices (or `0` for thin pointers).
pub fn rawFatLen(val: anytype): usize {
    const T = @TypeOf(val);
    const info = @typeInfo(T);
    switch (info) {
        .pointer => |ptr| {
            if (ptr.size == .slice) {
                return val.len;
            }
            return 0;
        },
        .optional => {
            if (v := val) {
                return rawFatLen(v);
            }
            return 0;
        },
        .@"struct" => {
            if (@hasDecl(T, "deref")) {
                return rawFatLen(val.deref());
            }
            if (@hasField(T, "len") && @hasField(T, "ptr")) {
                return val.len;
            }
            if (@hasField(T, "inner")) {
                return rawFatLen(val.inner);
            }
            return 0;
        },
        else => return 0,
    }
}

/// Compares two `usize` values and returns `Order`.
fn cmpUsize(a: usize, b: usize): Order {
    if (a < b) return .Less;
    if (a > b) return .Greater;
    return .Equal;
}

/// Hashes a `(addr, len)` pair using `cap:hash` `wyhash`.
fn hashFat(address: usize, length: usize): u64 {
    let buf: [16]u8 = undefined;
    std.mem.writeInt(u64, buf[0..8], @as(u64, @intCast(address)), .little);
    std.mem.writeInt(u64, buf[8..16], @as(u64, @intCast(length)), .little);
    return Hash.wyhash(buf[0..16], 0);
}

/// Hashes a thin `addr` using `cap:hash` `wyhash`.
fn hashThin(address: usize): u64 {
    let buf: [8]u8 = undefined;
    std.mem.writeInt(u64, buf[0..8], @as(u64, @intCast(address)), .little);
    return Hash.wyhash(buf[0..8], 0);
}

/// Compare two pointers by full address (including slice length for fat pointers).
pub fn ptrEq(a: anytype, b: anytype): bool {
    return rawAddr(a) == rawAddr(b) && rawFatLen(a) == rawFatLen(b);
}

/// Compare two pointers by thin data address only (ignoring slice length).
pub fn thinPtrEq(a: anytype, b: anytype): bool {
    return rawAddr(a) == rawAddr(b);
}

/// Order two pointers by full address (data address first, then slice length).
pub fn ptrCmp(a: anytype, b: anytype): Order {
    const primary = cmpUsize(rawAddr(a), rawAddr(b));
    if (primary != .Equal) return primary;
    return cmpUsize(rawFatLen(a), rawFatLen(b));
}

/// Order two pointers by thin data address only.
pub fn thinPtrCmp(a: anytype, b: anytype): Order {
    return cmpUsize(rawAddr(a), rawAddr(b));
}

/// Wrapper for pointer types that implements by-address equality, ordering, and hashing.
///
/// For fat pointers (slices `[]T` / `[]const T`), both the starting data address and
/// the slice length participate in equality, ordering, and hashing — matching Rust's
/// `ByAddress<T>` semantics.
pub fn ByAddress(comptime T: type): type {
    return struct {
        const Self = @This();
        pub const Inner = T;

        /// The wrapped pointer value.
        inner: T,

        /// Wrap a pointer value in `ByAddress(T)`.
        pub static fn init(val: T): Self {
            return Self { inner: val };
        }

        /// Alias for `init`, mirroring Rust `From<T> for ByAddress<T>`.
        pub static fn from(val: T): Self {
            return Self { inner: val };
        }

        /// Convert `*const T` to `*const ByAddress(T)` without copying.
        pub static fn fromRef(r: *const T): *const Self {
            return unsafe { @ptrCast(r) };
        }

        /// Return the underlying data pointer address as `usize`.
        pub fn address(): usize {
            return rawAddr(_.inner);
        }

        /// Return the fat-pointer length (`_.inner.len` for slices, `0` for thin pointers).
        pub fn fatLen(): usize {
            return rawFatLen(_.inner);
        }

        /// Full by-address equality (address + fat-pointer length).
        pub fn eql(other: Self): bool {
            return _.address() == other.address() && _.fatLen() == other.fatLen();
        }

        /// Total ordering by `(address, fatLen)`.
        pub fn cmp(other: Self): Order {
            const primary = cmpUsize(_.address(), other.address());
            if (primary != .Equal) return primary;
            return cmpUsize(_.fatLen(), other.fatLen());
        }

        /// Strict less-than comparison by address.
        pub fn lt(other: Self): bool {
            return _.cmp(other) == .Less;
        }

        /// Less-than-or-equal comparison by address.
        pub fn le(other: Self): bool {
            return _.cmp(other) != .Greater;
        }

        /// Strict greater-than comparison by address.
        pub fn gt(other: Self): bool {
            return _.cmp(other) == .Greater;
        }

        /// Greater-than-or-equal comparison by address.
        pub fn ge(other: Self): bool {
            return _.cmp(other) != .Less;
        }

        /// Compute a 64-bit hash of the pointer identity (`address` + `fatLen`).
        pub fn hash(): u64 {
            if (isFatPointerType(T)) {
                return hashFat(_.address(), _.fatLen());
            }
            return hashThin(_.address());
        }

        /// Feed the pointer identity into a `std.hash` hasher (e.g. `Wyhash`, `Fnv1a_64`).
        pub fn hashWith(hasher: anytype) {
            let a_buf: [8]u8 = undefined;
            std.mem.writeInt(u64, &a_buf, @as(u64, @intCast(_.address())), .little);
            hasher.update(&a_buf);
            if (isFatPointerType(T)) {
                let l_buf: [8]u8 = undefined;
                std.mem.writeInt(u64, &l_buf, @as(u64, @intCast(_.fatLen())), .little);
                hasher.update(&l_buf);
            }
        }

        /// Borrow a const pointer to the inner wrapped pointer (`Deref`).
        pub fn deref(): *const T {
            return &_.inner;
        }

        /// Borrow a mutable pointer to the inner wrapped pointer (`DerefMut`).
        pub fn derefMut(*_): *T {
            return &_.inner;
        }

        /// Unwrap and return the inner pointer value.
        pub fn intoInner(): T {
            return _.inner;
        }

        /// Format as `ByAddress(@ 0x<hex>)` into `buf`, returning the written slice.
        pub fn formatDebug(buf: []u8): ![]const u8 {
            if (isFatPointerType(T)) {
                return std.fmt.bufPrint(buf, "ByAddress(@ 0x{x} len={d})", .{ _.address(), _.fatLen() });
            }
            return std.fmt.bufPrint(buf, "ByAddress(@ 0x{x})", .{ _.address() });
        }
    };
}

/// Wrapper for pointer types that compares, orders, and hashes by thin data address only,
/// omitting slice length / fat-pointer metadata — matching Rust's `ByThinAddress<T>`.
pub fn ByThinAddress(comptime T: type): type {
    return struct {
        const Self = @This();
        pub const Inner = T;

        /// The wrapped pointer value.
        inner: T,

        /// Wrap a pointer value in `ByThinAddress(T)`.
        pub static fn init(val: T): Self {
            return Self { inner: val };
        }

        /// Alias for `init`, mirroring Rust `From<T> for ByThinAddress<T>`.
        pub static fn from(val: T): Self {
            return Self { inner: val };
        }

        /// Convert `*const T` to `*const ByThinAddress(T)` without copying.
        pub static fn fromRef(r: *const T): *const Self {
            return unsafe { @ptrCast(r) };
        }

        /// Return the underlying thin data pointer address as `usize`.
        pub fn address(): usize {
            return rawAddr(_.inner);
        }

        /// Thin by-address equality (ignores slice length / fat metadata).
        pub fn eql(other: Self): bool {
            return _.address() == other.address();
        }

        /// Total ordering by thin data address only.
        pub fn cmp(other: Self): Order {
            return cmpUsize(_.address(), other.address());
        }

        /// Strict less-than comparison by thin address.
        pub fn lt(other: Self): bool {
            return _.address() < other.address();
        }

        /// Less-than-or-equal comparison by thin address.
        pub fn le(other: Self): bool {
            return _.address() <= other.address();
        }

        /// Strict greater-than comparison by thin address.
        pub fn gt(other: Self): bool {
            return _.address() > other.address();
        }

        /// Greater-than-or-equal comparison by thin address.
        pub fn ge(other: Self): bool {
            return _.address() >= other.address();
        }

        /// Compute a 64-bit hash of the thin pointer address only.
        pub fn hash(): u64 {
            return hashThin(_.address());
        }

        /// Feed the thin pointer address into a `std.hash` hasher.
        pub fn hashWith(hasher: anytype) {
            let a_buf: [8]u8 = undefined;
            std.mem.writeInt(u64, &a_buf, @as(u64, @intCast(_.address())), .little);
            hasher.update(&a_buf);
        }

        /// Borrow a const pointer to the inner wrapped pointer (`Deref`).
        pub fn deref(): *const T {
            return &_.inner;
        }

        /// Borrow a mutable pointer to the inner wrapped pointer (`DerefMut`).
        pub fn derefMut(*_): *T {
            return &_.inner;
        }

        /// Unwrap and return the inner pointer value.
        pub fn intoInner(): T {
            return _.inner;
        }

        /// Format as `ByThinAddress(@ 0x<hex>)` into `buf`, returning the written slice.
        pub fn formatDebug(buf: []u8): ![]const u8 {
            return std.fmt.bufPrint(buf, "ByThinAddress(@ 0x{x})", .{ _.address() });
        }
    };
}

/// Ergonomic constructor inferring `T` for `ByAddress(T)`.
pub fn byAddress(val: anytype): ByAddress(@TypeOf(val)) {
    return ByAddress(@TypeOf(val)).init(val);
}

/// Ergonomic constructor inferring `T` for `ByThinAddress(T)`.
pub fn byThinAddress(val: anytype): ByThinAddress(@TypeOf(val)) {
    return ByThinAddress(@TypeOf(val)).init(val);
}

/// `std.HashMap` context for `ByAddress(T)` keys.
pub fn ByAddressContext(comptime T: type): type {
    return struct {
        pub fn hash(key: ByAddress(T)): u64 {
            return key.hash();
        }
        pub fn eql(a: ByAddress(T), b: ByAddress(T)): bool {
            return a.eql(b);
        }
    };
}

/// `std.HashMap` context for `ByThinAddress(T)` keys.
pub fn ByThinAddressContext(comptime T: type): type {
    return struct {
        pub fn hash(key: ByThinAddress(T)): u64 {
            return key.hash();
        }
        pub fn eql(a: ByThinAddress(T), b: ByThinAddress(T)): bool {
            return a.eql(b);
        }
    };
}

/// Convenience `std.HashMap` keyed by `ByAddress(K)`.
pub fn ByAddressHashMap(comptime K: type, comptime V: type): type {
    return std.HashMap(ByAddress(K), V, ByAddressContext(K), std.hash_map.default_max_load_percentage);
}

/// Convenience `std.HashMap` keyed by `ByThinAddress(K)`.
pub fn ByThinAddressHashMap(comptime K: type, comptime V: type): type {
    return std.HashMap(ByThinAddress(K), V, ByThinAddressContext(K), std.hash_map.default_max_load_percentage);
}
