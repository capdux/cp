// packages/enum-map/src/internal.cp — Compile-time enum reflection, indexing, and initialization Guard
// Mirrors crates.io/enum-map src/internal.rs and Guard/TypeEqualizer from src/lib.rs.

const std = @import("std");

/// Error set for enum-map lookup, construction, and serialization operations.
pub err EnumMapError {
    OutOfBounds,
    InvalidKey,
    DuplicateKey,
    MissingKey,
    ParseError,
    BufferTooSmall,
    NotEnoughData,
    OutOfMemory,
}

/// Three-way ordering for lexicographical `EnumMap` comparison.
pub enum Ordering {
    Less,
    Equal,
    Greater,
}

/// Cold panic helper matching `enum_map::internal::out_of_bounds`.
pub fn outOfBounds(): noreturn {
    @panic("enum-map: enum index out of bounds");
}

/// Returns `true` at compile time if `K` is a supported finite key type (`enum`, `bool`, or `u8`).
pub fn isFiniteEnum(comptime K: type): bool {
    if (K == bool or K == u8) return true;
    const info = @typeInfo(K);
    return switch (info) {
        .@"enum" => |e| e.mode == .exhaustive,
        else => false,
    };
}

/// Returns the number of possible values of finite enum type `K` (`enum_map::enum_len`).
pub fn enumLen(comptime K: type): usize {
    if (K == bool) return 2;
    if (K == u8) return 256;
    const info = @typeInfo(K);
    switch (info) {
        .@"enum" => |e| {
            if (e.mode != .exhaustive) {
                @compileError("enum-map: non-exhaustive enums cannot be used as EnumMap keys");
            }
            return e.field_names.len;
        },
        else => @compileError("enum-map: key type must be an exhaustive enum, bool, or u8"),
    }
}

/// Returns the backing fixed-size array type `[enumLen(K)]V` for an `EnumMap<K, V>`.
pub fn EnumStorage(comptime K: type, comptime V: type): type {
    const N = enumLen(K);
    return [N]V;
}

/// Converts a key of finite type `K` into its compact `0..enumLen(K)` array index.
pub fn intoUsize(comptime K: type, key: K): usize {
    if (K == bool) {
        return if (key) 1 else 0;
    }
    if (K == u8) {
        return @as(usize, key);
    }
    const idx_fn = std.enums.EnumIndexer(K).indexOf;
    return idx_fn(key);
}

/// Converts a compact `0..enumLen(K)` index back into its `K` enum variant.
/// Panics if `idx >= enumLen(K)`.
pub fn fromUsize(comptime K: type, idx: usize): K {
    if (idx >= enumLen(K)) {
        outOfBounds();
    }
    if (K == bool) {
        return idx != 0;
    }
    if (K == u8) {
        return @intCast(idx);
    }
    return std.enums.EnumIndexer(K).keyForIndex(idx);
}

/// Non-panicking conversion from compact index `idx` to `K`.
pub fn tryFromUsize(comptime K: type, idx: usize): K? {
    if (idx >= enumLen(K)) return null;
    return fromUsize(K, idx);
}

/// Returns the canonical variant name for `key` (or `"true"`/`"false"` for `bool`).
pub fn keyName(comptime K: type, key: K): string {
    if (K == bool) {
        return if (key) "true" else "false";
    }
    if (K == u8) {
        return "u8";
    }
    return @tagName(key);
}

/// Parses a variant name back into `K`, returning `null` if no variant matches.
pub fn keyFromName(comptime K: type, name: string): K? {
    if (K == bool) {
        if (std.mem.eql(u8, name, "true")) return true;
        if (std.mem.eql(u8, name, "false")) return false;
        return null;
    }
    if (K == u8) {
        const parsed = std.fmt.parseInt(u8, name, 10) catch return null;
        return parsed;
    }
    return std.meta.stringToEnum(K, name);
}

/// Returns a compile-time array of all variants of `K` in declaration order.
pub fn allKeys(comptime K: type): EnumStorage(K, K) {
    const N = enumLen(K);
    let out: [N]K = undefined;
    for (i of 0..N) {
        out[i] = fromUsize(K, i);
    }
    return out;
}

/// Owned `(key, value)` pair yielded by owning iterators.
pub struct Entry<K, V> {
    pub key: K;
    pub value: V;
}

/// Borrowed `(key, *const value)` pair yielded by `Iter`.
pub struct EntryRef<K, V> {
    pub key: K;
    pub value: *const V;
}

/// Mutably borrowed `(key, *value)` pair yielded by `IterMut`.
pub struct EntryMut<K, V> {
    pub key: K;
    pub value: *V;
}

/// Initialization guard tracking how many slots of an `EnumMap` backing array
/// have been initialized during `fromFn` / `tryFromFn`.
pub struct InitGuard<K, V> {
    pub array: *EnumStorage(K, V);
    pub initialized: usize = 0;

    pub static fn init(arr: *EnumStorage(K, V)): InitGuard<K, V> {
        return InitGuard<K, V> {
            array: arr,
            initialized: 0,
        };
    }

    /// Total capacity of the backing array.
    pub fn storageLength(): usize {
        return enumLen(K);
    }

    /// Number of slots initialized so far.
    pub fn initializedCount(): usize {
        return _.initialized;
    }

    /// Returns the key corresponding to the next uninitialized slot.
    pub fn currentKey(): K {
        return fromUsize(K, _.initialized);
    }

    /// Writes `val` into the current slot and advances `initialized`.
    pub fn push(*_, val: V) {
        if (_.initialized >= enumLen(K)) {
            outOfBounds();
        }
        _.array.* [_.initialized] = val;
        _.initialized += 1;
    }

    /// Returns true when every variant slot has been initialized.
    pub fn isComplete(): bool {
        return _.initialized == enumLen(K);
    }
}

/// Lexicographical comparison helper for values of type `V`.
pub fn compareValues(comptime V: type, a: V, b: V): Ordering {
    const info = @typeInfo(V);
    switch (info) {
        .int, .float, .comptime_int, .comptime_float => {
            if (a < b) return Ordering.Less;
            if (a > b) return Ordering.Greater;
            return Ordering.Equal;
        },
        .bool => {
            if (!a and b) return Ordering.Less;
            if (a and !b) return Ordering.Greater;
            return Ordering.Equal;
        },
        .@"enum" => {
            const ia = @intFromEnum(a);
            const ib = @intFromEnum(b);
            if (ia < ib) return Ordering.Less;
            if (ia > ib) return Ordering.Greater;
            return Ordering.Equal;
        },
        else => {
            if (std.meta.eql(a, b)) return Ordering.Equal;
            return Ordering.Less;
        },
    }
}

/// Mix a 64-bit FNV-1a hash with raw bytes of `val`.
pub fn hashValueBytes(comptime V: type, h_in: u64, val: V): u64 {
    let h = h_in;
    const raw = std.mem.asBytes(&val);
    for (b of raw) {
        h ^= b;
        h *%= 1099511628211;
    }
    return h;
}
