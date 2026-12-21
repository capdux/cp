// Port of `serde_cbor/src/value/{mod,ser,de}.rs` — Dynamic CBOR `Value` AST,
// canonical RFC 7049 ordering, deep clone/deinit/equality, map lookup, and
// comptime `toValue` / `fromValue` conversions.

const std = @import("std");
import { CborError } from "./error.cp";

/// A key-value entry in a CBOR `Value.Map`.
export struct MapEntry {
    key: Value,
    value: Value,

    pub fn deinit(alloc: std.mem.Allocator) {
        _.key.deinit(alloc);
        _.value.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator) -> !MapEntry {
        let k = try _.key.clone(alloc);
        errdefer k.deinit(alloc);
        let v = try _.value.clone(alloc);
        return MapEntry { key: k, value: v };
    }
}

/// Heap-allocated payload for `Value.Tag` (avoids infinite recursion in union size).
export struct TagEntry {
    tag: u64,
    value: Value,
}

/// Dynamic CBOR value representation mirroring `serde_cbor::Value`.
export union(enum) Value {
    /// CBOR `null` (0xf6) or `undefined` (0xf7).
    Null,
    /// CBOR boolean (`false` 0xf4 / `true` 0xf5).
    Bool: bool,
    /// CBOR integer covering full major types 0 (`0..=u64::MAX`) and 1 (`-2^64..-1`).
    Integer: i128,
    /// CBOR IEEE-754 floating point (f16, f32, or f64 promoted to `f64`).
    Float: f64,
    /// Owned CBOR byte string (major type 2).
    Bytes: []u8,
    /// Owned CBOR UTF-8 text string (major type 3).
    Text: []u8,
    /// Owned CBOR array (major type 4).
    Array: []Value,
    /// Owned CBOR map (major type 5).
    Map: []MapEntry,
    /// Owned CBOR semantic tag wrapping an inner `Value` (major type 6).
    Tag: *TagEntry,

    // ========================================================================
    // Constructors
    // ========================================================================

    pub static fn nullVal() -> Value {
        return Value.Null;
    }

    pub static fn fromBool(b: bool) -> Value {
        return Value { Bool: b };
    }

    pub static fn fromInt(n: i128) -> Value {
        return Value { Integer: n };
    }

    pub static fn fromFloat(f: f64) -> Value {
        return Value { Float: f };
    }

    pub static fn fromBytes(alloc: std.mem.Allocator, data: []const u8) -> !Value {
        const copy = unsafe { alloc.dupe(u8, data) } catch return CborError.OutOfMemory;
        return Value { Bytes: copy };
    }

    pub static fn fromText(alloc: std.mem.Allocator, text: []const u8) -> !Value {
        const copy = unsafe { alloc.dupe(u8, text) } catch return CborError.OutOfMemory;
        return Value { Text: copy };
    }

    pub static fn fromArray(items: []Value) -> Value {
        return Value { Array: items };
    }

    pub static fn fromMap(entries: []MapEntry) -> Value {
        return Value { Map: entries };
    }

    pub static fn fromTag(alloc: std.mem.Allocator, tag_num: u64, inner: Value) -> !Value {
        let entry = unsafe { alloc.create(TagEntry) } catch return CborError.OutOfMemory;
        entry.* = TagEntry { tag: tag_num, value: inner };
        return Value { Tag: entry };
    }

    // ========================================================================
    // Destruction & Deep Clone
    // ========================================================================

    /// Recursively frees all heap allocations owned by this `Value`.
    pub fn deinit(alloc: std.mem.Allocator) {
        switch (_) {
            .Null, .Bool, .Integer, .Float => {},
            .Bytes => |b| unsafe { alloc.free(b) },
            .Text => |t| unsafe { alloc.free(t) },
            .Array => |arr| {
                for (i of 0..arr.len) {
                    arr[i].deinit(alloc);
                }
                unsafe { alloc.free(arr); }
            },
            .Map => |entries| {
                for (i of 0..entries.len) {
                    entries[i].deinit(alloc);
                }
                unsafe { alloc.free(entries); }
            },
            .Tag => |entry| {
                entry.value.deinit(alloc);
                unsafe { alloc.destroy(entry); }
            },
        }
    }

    /// Deep-clones this `Value` using `alloc`.
    pub fn clone(alloc: std.mem.Allocator) -> !Value {
        switch (_) {
            .Null => return Value.Null,
            .Bool => |b| return Value { Bool: b },
            .Integer => |n| return Value { Integer: n },
            .Float => |f| return Value { Float: f },
            .Bytes => |b| return try Value.fromBytes(alloc, b),
            .Text => |t| return try Value.fromText(alloc, t),
            .Array => |arr| {
                let out = unsafe { alloc.alloc(Value, arr.len) } catch return CborError.OutOfMemory;
                let done: usize = 0;
                errdefer {
                    for (i of 0..done) out[i].deinit(alloc);
                    unsafe { alloc.free(out); }
                }
                for (i of 0..arr.len) {
                    out[i] = try arr[i].clone(alloc);
                    done += 1;
                }
                return Value { Array: out };
            },
            .Map => |entries| {
                let out = unsafe { alloc.alloc(MapEntry, entries.len) } catch return CborError.OutOfMemory;
                let done: usize = 0;
                errdefer {
                    for (i of 0..done) out[i].deinit(alloc);
                    unsafe { alloc.free(out); }
                }
                for (i of 0..entries.len) {
                    out[i] = try entries[i].clone(alloc);
                    done += 1;
                }
                return Value { Map: out };
            },
            .Tag => |entry| {
                let inner = try entry.value.clone(alloc);
                errdefer inner.deinit(alloc);
                return try Value.fromTag(alloc, entry.tag, inner);
            },
        }
    }

    // ========================================================================
    // Type Inspection & Accessors
    // ========================================================================

    pub fn isNull() -> bool { return _ == .Null; }

    pub fn asBool() -> bool? {
        return switch (_) {
            .Bool => |b| b,
            else => null,
        };
    }

    pub fn asInteger() -> i128? {
        return switch (_) {
            .Integer => |n| n,
            else => null,
        };
    }

    pub fn asI64() -> i64? {
        return switch (_) {
            .Integer => |n| {
                if (n >= std.math.minInt(i64) and n <= std.math.maxInt(i64)) {
                    return @intCast(n);
                }
                return null;
            },
            else => null,
        };
    }

    pub fn asU64() -> u64? {
        return switch (_) {
            .Integer => |n| {
                if (n >= 0 and n <= std.math.maxInt(u64)) {
                    return @intCast(n);
                }
                return null;
            },
            else => null,
        };
    }

    pub fn asFloat() -> f64? {
        return switch (_) {
            .Float => |f| f,
            .Integer => |n| @floatFromInt(n),
            else => null,
        };
    }

    pub fn asBytes() -> ([]const u8)? {
        return switch (_) {
            .Bytes => |b| b,
            else => null,
        };
    }

    pub fn asText() -> ([]const u8)? {
        return switch (_) {
            .Text => |t| t,
            else => null,
        };
    }

    pub fn asArray() -> ([]const Value)? {
        return switch (_) {
            .Array => |a| a,
            else => null,
        };
    }

    pub fn asMap() -> ([]const MapEntry)? {
        return switch (_) {
            .Map => |m| m,
            else => null,
        };
    }

    pub fn asTag() -> (*const TagEntry)? {
        return switch (_) {
            .Tag => |t| t,
            else => null,
        };
    }

    /// Looks up a text key in a `Value.Map`, returning a pointer to the value.
    pub fn getStr(key: []const u8) -> (*const Value)? {
        switch (_) {
            .Map => |entries| {
                for (i of 0..entries.len) {
                    if (t := entries[i].key.asText()) {
                        if (std.mem.eql(u8, t, key)) {
                            return &entries[i].value;
                        }
                    }
                }
                return null;
            },
            else => return null,
        }
    }

    /// Looks up an integer key in a `Value.Map`, returning a pointer to the value.
    pub fn getInt(key: i128) -> (*const Value)? {
        switch (_) {
            .Map => |entries| {
                for (i of 0..entries.len) {
                    if (n := entries[i].key.asInteger()) {
                        if (n == key) {
                            return &entries[i].value;
                        }
                    }
                }
                return null;
            },
            else => return null,
        }
    }

    /// Looks up an element by index in a `Value.Array`.
    pub fn getIndex(idx: usize) -> (*const Value)? {
        switch (_) {
            .Array => |arr| {
                if (idx < arr.len) return &arr[idx];
                return null;
            },
            else => return null,
        }
    }

    /// Returns the number of elements for `Array`, `Map`, `Text`, or `Bytes` (else 0).
    pub fn len() -> usize {
        return switch (_) {
            .Bytes => |b| b.len,
            .Text => |t| t.len,
            .Array => |a| a.len,
            .Map => |m| m.len,
            else => 0,
        };
    }

    // ========================================================================
    // Canonical Ordering & Equality (mirrors `Ord`/`Eq` on `serde_cbor::Value`)
    // ========================================================================

    fn discriminantRank() -> u8 {
        return switch (_) {
            .Null => 0,
            .Bool => 1,
            .Integer => 2,
            .Float => 3,
            .Bytes => 4,
            .Text => 5,
            .Array => 6,
            .Map => 7,
            .Tag => 8,
        };
    }

    /// Total canonical ordering across all `Value` variants (handles NaN via total bit order).
    pub fn order(other: Value) -> std.math.Order {
        const ra = _.discriminantRank();
        const rb = other.discriminantRank();
        if (ra != rb) return std.math.order(ra, rb);

        switch (_) {
            .Null => return .eq,
            .Bool => |a| {
                const b = other.Bool;
                if (a == b) return .eq;
                return if (!a and b) .lt else .gt;
            },
            .Integer => |a| return std.math.order(a, other.Integer),
            .Float => |a| return orderF64Total(a, other.Float),
            .Bytes => |a| return std.mem.order(u8, a, other.Bytes),
            .Text => |a| return std.mem.order(u8, a, other.Text),
            .Array => |a| {
                const b = other.Array;
                const min_len = @min(a.len, b.len);
                for (i of 0..min_len) {
                    const ord = a[i].order(b[i]);
                    if (ord != .eq) return ord;
                }
                return std.math.order(a.len, b.len);
            },
            .Map => |a| {
                const b = other.Map;
                const min_len = @min(a.len, b.len);
                for (i of 0..min_len) {
                    const k_ord = a[i].key.order(b[i].key);
                    if (k_ord != .eq) return k_ord;
                    const v_ord = a[i].value.order(b[i].value);
                    if (v_ord != .eq) return v_ord;
                }
                return std.math.order(a.len, b.len);
            },
            .Tag => |a| {
                const b = other.Tag;
                const t_ord = std.math.order(a.tag, b.tag);
                if (t_ord != .eq) return t_ord;
                return a.value.order(b.value);
            },
        }
    }

    pub fn eql(other: Value) -> bool {
        return _.order(other) == .eq;
    }

    /// Sorts map entries in-place in canonical key order (useful for deterministic CBOR).
    pub fn sortMapKeys(*_) {
        switch (_) {
            .Map => |entries| {
                if (entries.len < 2) return;
                for (i of 1..entries.len) {
                    const key = entries[i];
                    let j = i;
                    while (j > 0 and key.key.order(entries[j - 1].key) == .lt) {
                        entries[j] = entries[j - 1];
                        j -= 1;
                    }
                    entries[j] = key;
                }
            },
            else => {},
        }
    }
}

fn orderF64Total(a: f64, b: f64) -> std.math.Order {
    const ab: u64 = @bitCast(a);
    const bb: u64 = @bitCast(b);
    // IEEE-754 totalOrder key transform
    const ak: u64 = if ((ab >> 63) != 0) ~ab else ab ^ (@as(u64, 1) << 63);
    const bk: u64 = if ((bb >> 63) != 0) ~bb else bb ^ (@as(u64, 1) << 63);
    return std.math.order(ak, bk);
}

// ============================================================================
// Comptime `toValue` / `fromValue` Conversions (mirrors `value/ser.rs`, `value/de.rs`)
// ============================================================================

/// Converts any CP value (bool, int, float, string, slice, array, optional,
/// struct, enum, tagged union, `Tagged(T)`, or `Value`) into a dynamic `Value`.
export fn toValue(alloc: std.mem.Allocator, val: anytype) -> !Value {
    const T = @TypeOf(val);
    if (T == Value) {
        return try val.clone(alloc);
    }
    const info = @typeInfo(T);
    switch (info) {
        .void, .null => return Value.Null,
        .bool => return Value.fromBool(val),
        .int, .comptime_int => return Value.fromInt(@as(i128, val)),
        .float, .comptime_float => return Value.fromFloat(@as(f64, val)),
        .optional => {
            if (inner := val) {
                return try toValue(alloc, inner);
            }
            return Value.Null;
        },
        .@"enum" => {
            return try Value.fromText(alloc, @tagName(val));
        },
        .pointer => |ptr| {
            if (ptr.size == .slice) {
                if (ptr.child == u8) {
                    if (std.unicode.utf8ValidateSlice(val)) {
                        return try Value.fromText(alloc, val);
                    }
                    return try Value.fromBytes(alloc, val);
                }
                let arr = unsafe { alloc.alloc(Value, val.len) } catch return CborError.OutOfMemory;
                let done: usize = 0;
                errdefer {
                    for (i of 0..done) arr[i].deinit(alloc);
                    unsafe { alloc.free(arr); }
                }
                for (i of 0..val.len) {
                    arr[i] = try toValue(alloc, val[i]);
                    done += 1;
                }
                return Value.fromArray(arr);
            }
            if (ptr.size == .one) {
                const cinfo = @typeInfo(ptr.child);
                if (cinfo == .array and cinfo.array.child == u8) {
                    const s: []const u8 = val[0..];
                    return try Value.fromText(alloc, s);
                }
                return try toValue(alloc, val.*);
            }
            return CborError.TypeMismatch;
        },
        .array => |arr_info| {
            if (arr_info.child == u8) {
                return try Value.fromBytes(alloc, val[0..]);
            }
            let arr = unsafe { alloc.alloc(Value, arr_info.len) } catch return CborError.OutOfMemory;
            let done: usize = 0;
            errdefer {
                for (i of 0..done) arr[i].deinit(alloc);
                unsafe { alloc.free(arr); }
            }
            for (i of 0..arr_info.len) {
                arr[i] = try toValue(alloc, val[i]);
                done += 1;
            }
            return Value.fromArray(arr);
        },
        .@"struct" => |st| {
            if (@hasDecl(T, "IS_CBOR_TAGGED")) {
                let inner_val = try toValue(alloc, val.value);
                errdefer inner_val.deinit(alloc);
                if (t := val.tag) {
                    return try Value.fromTag(alloc, t, inner_val);
                }
                return inner_val;
            }
            let entries = unsafe { alloc.alloc(MapEntry, st.field_names.len) } catch return CborError.OutOfMemory;
            let done: usize = 0;
            errdefer {
                for (i of 0..done) entries[i].deinit(alloc);
                unsafe { alloc.free(entries); }
            }
            inline for (idx of 0..st.field_names.len) {
                const fname = st.field_names[idx];
                let k = try Value.fromText(alloc, fname);
                errdefer k.deinit(alloc);
                let v = try toValue(alloc, @field(val, fname));
                entries[idx] = MapEntry { key: k, value: v };
                done += 1;
            }
            return Value.fromMap(entries);
        },
        else => return CborError.TypeMismatch,
    }
}

/// Converts a dynamic `Value` into a strongly-typed CP value `T`.
export fn fromValue(comptime T: type, alloc: std.mem.Allocator, val: *const Value) -> !T {
    if (T == Value) {
        return try val.clone(alloc);
    }
    const info = @typeInfo(T);
    switch (info) {
        .void => {
            if (val.isNull()) return {};
            return CborError.TypeMismatch;
        },
        .bool => {
            return val.asBool() orelse return CborError.TypeMismatch;
        },
        .int => {
            const n = val.asInteger() orelse return CborError.TypeMismatch;
            if (n < std.math.minInt(T) or n > std.math.maxInt(T)) {
                return CborError.IntegerOverflow;
            }
            return @intCast(n);
        },
        .float => {
            const f = val.asFloat() orelse return CborError.TypeMismatch;
            return @floatCast(f);
        },
        .optional => |opt| {
            if (val.isNull()) return @as(T, null);
            return try fromValue(opt.child, alloc, val);
        },
        .@"enum" => |en| {
            if (txt := val.asText()) {
                inline for (i of 0..en.field_names.len) {
                    if (std.mem.eql(u8, txt, en.field_names[i])) {
                        return @enumFromInt(en.field_values[i]);
                    }
                }
                return CborError.WrongEnumFormat;
            }
            if (idx := val.asU64()) {
                inline for (i of 0..en.field_names.len) {
                    if (idx == i) return @enumFromInt(en.field_values[i]);
                }
                return CborError.WrongEnumFormat;
            }
            return CborError.WrongEnumFormat;
        },
        .pointer => |ptr| {
            if (ptr.size == .slice and ptr.child == u8) {
                if (txt := val.asText()) {
                    const copy = unsafe { alloc.dupe(u8, txt) } catch return CborError.OutOfMemory;
                    return copy;
                }
                if (bytes := val.asBytes()) {
                    const copy = unsafe { alloc.dupe(u8, bytes) } catch return CborError.OutOfMemory;
                    return copy;
                }
                return CborError.TypeMismatch;
            }
            if (ptr.size == .slice) {
                const arr = val.asArray() orelse return CborError.TypeMismatch;
                let out = unsafe { alloc.alloc(ptr.child, arr.len) } catch return CborError.OutOfMemory;
                errdefer { unsafe { alloc.free(out); } }
                for (i of 0..arr.len) {
                    out[i] = try fromValue(ptr.child, alloc, &arr[i]);
                }
                return out;
            }
            return CborError.TypeMismatch;
        },
        .array => |arr_info| {
            if (arr_info.child == u8) {
                if (bytes := val.asBytes()) {
                    if (bytes.len < arr_info.len) return CborError.ArrayTooShort;
                    if (bytes.len > arr_info.len) return CborError.ArrayTooLong;
                    let out: T = undefined;
                    @memcpy(&out, bytes);
                    return out;
                }
            }
            const arr = val.asArray() orelse return CborError.TypeMismatch;
            if (arr.len < arr_info.len) return CborError.ArrayTooShort;
            if (arr.len > arr_info.len) return CborError.ArrayTooLong;
            let out: T = undefined;
            for (i of 0..arr_info.len) {
                out[i] = try fromValue(arr_info.child, alloc, &arr[i]);
            }
            return out;
        },
        .@"struct" => |st| {
            if (@hasDecl(T, "IS_CBOR_TAGGED")) {
                if (tag_entry := val.asTag()) {
                    const inner = try fromValue(T.ValueType, alloc, &tag_entry.value);
                    return T.init(tag_entry.tag, inner);
                }
                const inner = try fromValue(T.ValueType, alloc, val);
                return T.untagged(inner);
            }
            if (val.asMap() == null) return CborError.WrongStructFormat;
            let out: T = undefined;
            inline for (idx of 0..st.field_names.len) {
                const fname = st.field_names[idx];
                const FType = st.field_types[idx];
                const found_ptr = val.getStr(fname) orelse val.getInt(@as(i128, idx));
                if (fv := found_ptr) {
                    @field(out, fname) = try fromValue(FType, alloc, fv);
                } else if (def_val := st.field_attrs[idx].defaultValue(FType)) {
                    @field(out, fname) = def_val;
                } else {
                    return CborError.MissingField;
                }
            }
            return out;
        },
        else => return CborError.TypeMismatch,
    }
}
