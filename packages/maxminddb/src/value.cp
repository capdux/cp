// Dynamic MaxMind DB data-section value representation (`Value`, `MapEntry`,
// `DataType`), path navigation, typed extractors, and equality comparison.

const std = @import("std");
import { MaxMindDbError } from "./error.cp";

/// Wire-format data type tags defined by the MaxMind DB v2 specification.
pub enum DataType {
    extended,
    pointer,
    utf8_string,
    double,
    bytes,
    uint16,
    uint32,
    map,
    int32,
    uint64,
    uint128,
    array,
    data_cache_container,
    end_marker,
    boolean,
    float,

    pub static fn fromByte(raw: u8): MaxMindDbError!DataType {
        return switch (raw) {
            0 => .extended,
            1 => .pointer,
            2 => .utf8_string,
            3 => .double,
            4 => .bytes,
            5 => .uint16,
            6 => .uint32,
            7 => .map,
            8 => .int32,
            9 => .uint64,
            10 => .uint128,
            11 => .array,
            12 => .data_cache_container,
            13 => .end_marker,
            14 => .boolean,
            15 => .float,
            else => MaxMindDbError.InvalidDatabase,
        };
    }

    pub fn toByte(): u8 {
        return switch (_.*) {
            .extended => 0,
            .pointer => 1,
            .utf8_string => 2,
            .double => 3,
            .bytes => 4,
            .uint16 => 5,
            .uint32 => 6,
            .map => 7,
            .int32 => 8,
            .uint64 => 9,
            .uint128 => 10,
            .array => 11,
            .data_cache_container => 12,
            .end_marker => 13,
            .boolean => 14,
            .float => 15,
        };
    }
}

/// Key-value pair stored inside a `Value.map`.
pub struct MapEntry {
    pub key: []const u8,
    pub value: Value,
}

/// Path component for targeted decoding (`decodePath` / `Value.getPath`).
pub const PathSegment = union(enum) {
    key: []const u8,
    index: usize,
};

/// Decoded MaxMind DB data-section value.
///
/// String and byte slices borrow directly from the underlying `.mmdb` buffer
/// (zero-copy), while `array` and `map` slices are allocated with the caller's
/// allocator and freed recursively via `deinit(alloc)`.
pub const Value = union(enum) {
    utf8_string: []const u8,
    double: f64,
    bytes: []const u8,
    uint16: u16,
    uint32: u32,
    int32: i32,
    uint64: u64,
    uint128: u128,
    boolean: bool,
    float: f32,
    array: []Value,
    map: []MapEntry,

    /// Recursively free any heap-allocated `array` or `map` containers.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.*) {
            .array => |items| {
                for (i of 0..items.len) {
                    items[i].deinit(alloc);
                }
                alloc.free(items);
            },
            .map => |entries| {
                for (i of 0..entries.len) {
                    entries[i].value.deinit(alloc);
                }
                alloc.free(entries);
            },
            else => {},
        }
    }

    pub fn asStr(): ([]const u8)? {
        return switch (_.*) {
            .utf8_string => |s| s,
            else => null,
        };
    }

    pub fn asBytes(): ([]const u8)? {
        return switch (_.*) {
            .bytes => |b| b,
            else => null,
        };
    }

    pub fn asBool(): bool? {
        return switch (_.*) {
            .boolean => |b| b,
            else => null,
        };
    }

    pub fn asU16(): u16? {
        return switch (_.*) {
            .uint16 => |v| v,
            else => null,
        };
    }

    pub fn asU32(): u32? {
        return switch (_.*) {
            .uint32 => |v| v,
            .uint16 => |v| @as(u32, v),
            else => null,
        };
    }

    pub fn asU64(): u64? {
        return switch (_.*) {
            .uint64 => |v| v,
            .uint32 => |v| @as(u64, v),
            .uint16 => |v| @as(u64, v),
            else => null,
        };
    }

    pub fn asU128(): u128? {
        return switch (_.*) {
            .uint128 => |v| v,
            .uint64 => |v| @as(u128, v),
            .uint32 => |v| @as(u128, v),
            .uint16 => |v| @as(u128, v),
            else => null,
        };
    }

    pub fn asI32(): i32? {
        return switch (_.*) {
            .int32 => |v| v,
            else => null,
        };
    }

    pub fn asF32(): f32? {
        return switch (_.*) {
            .float => |v| v,
            else => null,
        };
    }

    pub fn asF64(): f64? {
        return switch (_.*) {
            .double => |v| v,
            .float => |v| @as(f64, v),
            else => null,
        };
    }

    pub fn asArray(): ([]const Value)? {
        return switch (_.*) {
            .array => |arr| arr,
            else => null,
        };
    }

    pub fn asMap(): ([]const MapEntry)? {
        return switch (_.*) {
            .map => |m| m,
            else => null,
        };
    }

    /// Look up a key in a `Value.map`, returning a pointer to the associated value.
    pub fn getKey(key: []const u8): (*const Value)? {
        switch (_.*) {
            .map => |entries| {
                for (i of 0..entries.len) {
                    if (std.mem.eql(u8, entries[i].key, key)) {
                        return &entries[i].value;
                    }
                }
                return null;
            },
            else => return null,
        }
    }

    /// Look up an element at `idx` in a `Value.array`.
    pub fn getIndex(idx: usize): (*const Value)? {
        switch (_.*) {
            .array => |items| {
                if (idx < items.len) {
                    return &items[idx];
                }
                return null;
            },
            else => return null,
        }
    }

    /// Traverse a sequence of `PathSegment`s through nested maps and arrays.
    pub fn getPath(segments: []const PathSegment): (*const Value)? {
        let cur: *const Value = _;
        for (i of 0..segments.len) {
            switch (segments[i]) {
                .key => |k| {
                    cur = cur.getKey(k) orelse return null;
                },
                .index => |idx| {
                    cur = cur.getIndex(idx) orelse return null;
                },
            }
        }
        return cur;
    }

    /// Deep structural equality between two `Value`s.
    pub fn eql(other: *const Value): bool {
        return switch (_.*) {
            .utf8_string => |a| switch (other.*) {
                .utf8_string => |b| std.mem.eql(u8, a, b),
                else => false,
            },
            .bytes => |a| switch (other.*) {
                .bytes => |b| std.mem.eql(u8, a, b),
                else => false,
            },
            .boolean => |a| switch (other.*) {
                .boolean => |b| a == b,
                else => false,
            },
            .uint16 => |a| switch (other.*) {
                .uint16 => |b| a == b,
                else => false,
            },
            .uint32 => |a| switch (other.*) {
                .uint32 => |b| a == b,
                else => false,
            },
            .int32 => |a| switch (other.*) {
                .int32 => |b| a == b,
                else => false,
            },
            .uint64 => |a| switch (other.*) {
                .uint64 => |b| a == b,
                else => false,
            },
            .uint128 => |a| switch (other.*) {
                .uint128 => |b| a == b,
                else => false,
            },
            .float => |a| switch (other.*) {
                .float => |b| a == b,
                else => false,
            },
            .double => |a| switch (other.*) {
                .double => |b| a == b,
                else => false,
            },
            .array => |a| switch (other.*) {
                .array => |b| blk: {
                    if (a.len != b.len) break :blk false;
                    for (i of 0..a.len) {
                        if (!a[i].eql(&b[i])) break :blk false;
                    }
                    break :blk true;
                },
                else => false,
            },
            .map => |a| switch (other.*) {
                .map => |b| blk: {
                    if (a.len != b.len) break :blk false;
                    for (i of 0..a.len) {
                        if (!std.mem.eql(u8, a[i].key, b[i].key)) break :blk false;
                        if (!a[i].value.eql(&b[i].value)) break :blk false;
                    }
                    break :blk true;
                },
                else => false,
            },
        };
    }
};
