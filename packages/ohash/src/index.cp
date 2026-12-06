// Source: npm/ohash@2.0.12 (https://github.com/unjs/ohash, MIT) | Upstream LOC: 464 -> CP LOC: 660 (142.2%)

// UnJS deterministic value serializer (`serialize`), SHA-256 URL-safe Base64 `digest`,
// `hash`, `objectHash`, `murmurHash`, `isEqual`, and structural `diff`.

const std = @import("std");

// ============================================================================
// Deterministic Value Representation
// ============================================================================

/// Key-value pair for plain or named object values.
pub struct ObjectEntry {
    pub key: []const u8,
    pub value: Value,
}

/// Named object / class instance representation (`Name{k:v,...}`).
pub struct NamedObject {
    pub name: []const u8,
    pub entries: []const ObjectEntry,
}

/// Key-value pair for `Map` values (supports arbitrary `Value` keys).
pub struct MapEntry {
    pub key: Value,
    pub value: Value,
}

/// Function metadata representation matching upstream `$function`.
pub struct FunctionVal {
    pub name: []const u8 = "",
    pub arity: usize = 0,
    pub body: []const u8 = "",
    pub is_native: bool = false,
}

/// Universal tagged value supporting all JavaScript / UnJS `ohash` types.
pub const Value = union(enum) {
    null_val: void,
    undefined_val: void,
    boolean: bool,
    int: i64,
    float: f64,
    bigint: i128,
    string: []const u8,
    array: []const Value,
    object: []const ObjectEntry,
    named_object: NamedObject,
    set: []const Value,
    map: []const MapEntry,
    date_iso: ([]const u8)?,
    regex: []const u8,
    url: []const u8,
    err_val: []const u8,
    bytes: []const u8,
    array_buffer: []const u8,
    function_val: FunctionVal,

    pub fn fromNull(): Value {
        return Value { null_val: {} };
    }

    pub fn fromUndefined(): Value {
        return Value { undefined_val: {} };
    }

    pub fn fromBool(v: bool): Value {
        return Value { boolean: v };
    }

    pub fn fromInt(v: i64): Value {
        return Value { int: v };
    }

    pub fn fromFloat(v: f64): Value {
        return Value { float: v };
    }

    pub fn fromBigInt(v: i128): Value {
        return Value { bigint: v };
    }

    pub fn fromString(v: []const u8): Value {
        return Value { string: v };
    }

    pub fn fromArray(v: []const Value): Value {
        return Value { array: v };
    }

    pub fn fromObject(v: []const ObjectEntry): Value {
        return Value { object: v };
    }

    pub fn fromSet(v: []const Value): Value {
        return Value { set: v };
    }

    pub fn fromMap(v: []const MapEntry): Value {
        return Value { map: v };
    }

    pub fn fromBytes(v: []const u8): Value {
        return Value { bytes: v };
    }
};

// ============================================================================
// Upstream ASCII Collation Order (`compareStrings`)
// ============================================================================

/// Exact collation order from UnJS `ohash` (`dist/_chunks/is-equal.mjs`).
const ASCII_ORDER: []const u8 = " _-,;:!?.'\"()[]{}@*/\\&#%`^+<=>|~$0123456789abcdefghijklmnopqrstuvwxyz";

fn asciiWeight(code: u8): u16 {
    let c: u8 = code;
    if (c >= 'A' && c <= 'Z') {
        c += 32;
    }
    let i: usize = 0;
    while (i < ASCII_ORDER.len) : (i += 1) {
        if (ASCII_ORDER[i] == c) {
            return @intCast(i + 1);
        }
    }
    return @as(u16, code) + 128;
}

/// Deterministic string comparator matching upstream `ohash` `compareStrings(a, b)`.
pub fn compareStrings(a: []const u8, b: []const u8): i32 {
    if (std.mem.eql(u8, a, b)) {
        return 0;
    }
    const min_len = if (a.len < b.len) a.len else b.len;
    let tie_breaker: i32 = 0;
    let i: usize = 0;
    while (i < min_len) : (i += 1) {
        const ca = a[i];
        const cb = b[i];
        if (ca == cb) {
            continue;
        }
        const wa = asciiWeight(ca);
        const wb = asciiWeight(cb);
        if (wa != wb) {
            return if (wa < wb) -1 else 1;
        }
        if (tie_breaker == 0) {
            tie_breaker = if (ca > cb) -1 else 1;
        }
    }
    if (a.len != b.len) {
        return if (a.len < b.len) -1 else 1;
    }
    return tie_breaker;
}

// ============================================================================
// Deterministic Value Serializer (`serialize`)
// ============================================================================

fn serializeInto(allocator: std.mem.Allocator, value: Value, no_quotes: bool, out: *std.ArrayList(u8)): !void {
    switch (value) {
        .null_val => {
            try out.appendSlice(allocator, "null");
        },
        .undefined_val => {
            try out.appendSlice(allocator, "undefined");
        },
        .boolean => |b| {
            try out.appendSlice(allocator, if (b) "true" else "false");
        },
        .int => |n| {
            const s = try std.fmt.allocPrint(allocator, "{d}", .{ n });
            defer allocator.free(s);
            try out.appendSlice(allocator, s);
        },
        .float => |f| {
            if (std.math.isNan(f)) {
                try out.appendSlice(allocator, "NaN");
            } else if (std.math.isInf(f)) {
                try out.appendSlice(allocator, if (f < 0) "-Infinity" else "Infinity");
            } else {
                const s = try std.fmt.allocPrint(allocator, "{d}", .{ f });
                defer allocator.free(s);
                try out.appendSlice(allocator, s);
            }
        },
        .bigint => |bi| {
            const s = try std.fmt.allocPrint(allocator, "{d}n", .{ bi });
            defer allocator.free(s);
            try out.appendSlice(allocator, s);
        },
        .string => |str| {
            if (no_quotes) {
                try out.appendSlice(allocator, str);
            } else {
                try out.append(allocator, '\'');
                try out.appendSlice(allocator, str);
                try out.append(allocator, '\'');
            }
        },
        .array => |arr| {
            try out.append(allocator, '[');
            let i: usize = 0;
            while (i < arr.len) : (i += 1) {
                if (i > 0) try out.append(allocator, ',');
                try serializeInto(allocator, arr[i], false, out);
            }
            try out.append(allocator, ']');
        },
        .object => |entries| {
            try serializeObjectEntries(allocator, "", entries, out);
        },
        .named_object => |nobj| {
            try serializeObjectEntries(allocator, nobj.name, nobj.entries, out);
        },
        .set => |items| {
            try out.appendSlice(allocator, "Set[");
            let serialized = try allocator.alloc([]u8, items.len);
            defer {
                let k: usize = 0;
                while (k < items.len) : (k += 1) {
                    allocator.free(serialized[k]);
                }
                allocator.free(serialized);
            }
            let i: usize = 0;
            while (i < items.len) : (i += 1) {
                serialized[i] = try serialize(allocator, items[i]);
            }
            // Insertion sort using compareStrings for deterministic order
            let a_idx: usize = 1;
            while (a_idx < serialized.len) : (a_idx += 1) {
                const cur = serialized[a_idx];
                let j: usize = a_idx;
                while (j > 0 && compareStrings(serialized[j - 1], cur) > 0) : (j -= 1) {
                    serialized[j] = serialized[j - 1];
                }
                serialized[j] = cur;
            }
            let p: usize = 0;
            while (p < serialized.len) : (p += 1) {
                if (p > 0) try out.append(allocator, ',');
                try out.appendSlice(allocator, serialized[p]);
            }
            try out.append(allocator, ']');
        },
        .map => |entries| {
            try out.appendSlice(allocator, "Map{");
            let keys = try allocator.alloc([]u8, entries.len);
            let indices = try allocator.alloc(usize, entries.len);
            defer {
                let k: usize = 0;
                while (k < entries.len) : (k += 1) {
                    allocator.free(keys[k]);
                }
                allocator.free(keys);
                allocator.free(indices);
            }
            let i: usize = 0;
            while (i < entries.len) : (i += 1) {
                let kbuf = std.ArrayList(u8).empty;
                errdefer kbuf.deinit(allocator);
                try serializeInto(allocator, entries[i].key, true, &kbuf);
                keys[i] = try kbuf.toOwnedSlice(allocator);
                indices[i] = i;
            }
            let a_idx: usize = 1;
            while (a_idx < indices.len) : (a_idx += 1) {
                const cur = indices[a_idx];
                let j: usize = a_idx;
                while (j > 0 && compareStrings(keys[indices[j - 1]], keys[cur]) > 0) : (j -= 1) {
                    indices[j] = indices[j - 1];
                }
                indices[j] = cur;
            }
            let p: usize = 0;
            while (p < indices.len) : (p += 1) {
                if (p > 0) try out.append(allocator, ',');
                const idx = indices[p];
                try out.appendSlice(allocator, keys[idx]);
                try out.append(allocator, ':');
                try serializeInto(allocator, entries[idx].value, false, out);
            }
            try out.append(allocator, '}');
        },
        .date_iso => |maybe_iso| {
            try out.appendSlice(allocator, "Date(");
            if (maybe_iso != null) {
                try out.appendSlice(allocator, maybe_iso.?);
            } else {
                try out.appendSlice(allocator, "null");
            }
            try out.append(allocator, ')');
        },
        .regex => |pattern| {
            try out.appendSlice(allocator, "RegExp(");
            try out.appendSlice(allocator, pattern);
            try out.append(allocator, ')');
        },
        .url => |u| {
            try out.appendSlice(allocator, "URL(");
            try out.appendSlice(allocator, u);
            try out.append(allocator, ')');
        },
        .err_val => |e| {
            try out.appendSlice(allocator, "Error(");
            try out.appendSlice(allocator, e);
            try out.append(allocator, ')');
        },
        .bytes => |buf| {
            try out.appendSlice(allocator, "Uint8Array[");
            let i: usize = 0;
            while (i < buf.len) : (i += 1) {
                if (i > 0) try out.append(allocator, ',');
                const s = try std.fmt.allocPrint(allocator, "{d}", .{ buf[i] });
                defer allocator.free(s);
                try out.appendSlice(allocator, s);
            }
            try out.append(allocator, ']');
        },
        .array_buffer => |buf| {
            try out.appendSlice(allocator, "ArrayBuffer[");
            let i: usize = 0;
            while (i < buf.len) : (i += 1) {
                if (i > 0) try out.append(allocator, ',');
                const s = try std.fmt.allocPrint(allocator, "{d}", .{ buf[i] });
                defer allocator.free(s);
                try out.appendSlice(allocator, s);
            }
            try out.append(allocator, ']');
        },
        .function_val => |f| {
            if (f.is_native) {
                try out.appendSlice(allocator, f.name);
                try out.appendSlice(allocator, "()[native]");
            } else {
                const header = try std.fmt.allocPrint(allocator, "{s}({d})", .{ f.name, f.arity });
                defer allocator.free(header);
                try out.appendSlice(allocator, header);
                try out.appendSlice(allocator, f.body);
            }
        },
    }
}

fn serializeObjectEntries(
    allocator: std.mem.Allocator,
    obj_name: []const u8,
    entries: []const ObjectEntry,
    out: *std.ArrayList(u8),
): !void {
    let indices = try allocator.alloc(usize, entries.len);
    defer allocator.free(indices);
    let i: usize = 0;
    while (i < entries.len) : (i += 1) {
        indices[i] = i;
    }
    // Sort keys using upstream `compareStrings`
    let a_idx: usize = 1;
    while (a_idx < indices.len) : (a_idx += 1) {
        const cur = indices[a_idx];
        let j: usize = a_idx;
        while (j > 0 && compareStrings(entries[indices[j - 1]].key, entries[cur].key) > 0) : (j -= 1) {
            indices[j] = indices[j - 1];
        }
        indices[j] = cur;
    }
    try out.appendSlice(allocator, obj_name);
    try out.append(allocator, '{');
    let p: usize = 0;
    while (p < indices.len) : (p += 1) {
        if (p > 0) try out.append(allocator, ',');
        const entry = entries[indices[p]];
        try out.appendSlice(allocator, entry.key);
        try out.append(allocator, ':');
        try serializeInto(allocator, entry.value, false, out);
    }
    try out.append(allocator, '}');
}

/// Deterministically serialize any `Value` into a canonical `ohash` string.
pub fn serialize(allocator: std.mem.Allocator, input: Value): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    try serializeInto(allocator, input, false, &out);
    return out.toOwnedSlice(allocator);
}

/// Convenience helper: serialize a raw string (`'...'`).
pub fn serializeString(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    return serialize(allocator, Value.fromString(input));
}

// ============================================================================
// SHA-256 -> URL-Safe Base64 Digest (`digest`, `hash`, `objectHash`)
// ============================================================================

/// URL-safe Base64 alphabet without padding matching upstream `base64KeyStr`.
const BASE64_URL_ALPHA: []const u8 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";

/// Compute SHA-256 digest of `message` encoded as 43-character URL-safe Base64 (no `=` padding),
/// matching upstream `ohash/crypto` `digest(message)`.
pub fn digest(allocator: std.mem.Allocator, message: []const u8): ![]u8 {
    let raw: [32]u8 = undefined;
    std.crypto.hash.sha2.Sha256.hash(message, &raw, .{});

    let out = try allocator.alloc(u8, 43);
    let out_idx: usize = 0;
    let i: usize = 0;
    while (i < 32) : (i += 3) {
        const b1: u32 = raw[i];
        const b2: u32 = if (i + 1 < 32) raw[i + 1] else 0;
        const b3: u32 = if (i + 2 < 32) raw[i + 2] else 0;
        const triplet: u32 = (b1 << 16) | (b2 << 8) | b3;
        let j: usize = 0;
        while (j < 4 && (i * 8 + j * 6) < 256) : (j += 1) {
            const shift: u5 = @intCast(6 * (3 - j));
            const idx: usize = @intCast((triplet >> shift) & 63);
            out[out_idx] = BASE64_URL_ALPHA[idx];
            out_idx += 1;
        }
    }
    return out;
}

/// Serialize `input` and return its SHA-256 URL-safe Base64 digest.
pub fn hash(allocator: std.mem.Allocator, input: Value): ![]u8 {
    const serialized = try serialize(allocator, input);
    defer allocator.free(serialized);
    return digest(allocator, serialized);
}

/// Alias for `hash`, preserving UnJS `ohash` v1 `objectHash` API.
pub fn objectHash(allocator: std.mem.Allocator, input: Value): ![]u8 {
    return hash(allocator, input);
}

// ============================================================================
// MurmurHash3 x86 32-bit (`murmurHash`)
// ============================================================================

/// Compute MurmurHash3 (x86 32-bit) over a UTF-8 byte slice with an optional seed (default 0).
/// Mirrors UnJS `ohash` `murmurHash`.
pub fn murmurHash(key: []const u8, seed: u32): u32 {
    const c1: u32 = 0xcc9e2d51;
    const c2: u32 = 0x1b873593;
    let h1: u32 = seed;

    const nblocks = key.len / 4;
    let i: usize = 0;
    while (i < nblocks) : (i += 1) {
        const idx = i * 4;
        let k1: u32 = @as(u32, key[idx]) |
            (@as(u32, key[idx + 1]) << 8) |
            (@as(u32, key[idx + 2]) << 16) |
            (@as(u32, key[idx + 3]) << 24);
        k1 = k1 *% c1;
        k1 = std.math.rotl(u32, k1, 15);
        k1 = k1 *% c2;

        h1 ^= k1;
        h1 = std.math.rotl(u32, h1, 13);
        h1 = h1 *% 5 +% 0xe6546b64;
    }

    const tail = key[nblocks * 4 ..];
    let k1: u32 = 0;
    if (tail.len >= 3) k1 ^= @as(u32, tail[2]) << 16;
    if (tail.len >= 2) k1 ^= @as(u32, tail[1]) << 8;
    if (tail.len >= 1) {
        k1 ^= @as(u32, tail[0]);
        k1 = k1 *% c1;
        k1 = std.math.rotl(u32, k1, 15);
        k1 = k1 *% c2;
        h1 ^= k1;
    }

    h1 ^= @as(u32, @intCast(key.len));
    h1 ^= h1 >> 16;
    h1 = h1 *% 0x85ebca6b;
    h1 ^= h1 >> 13;
    h1 = h1 *% 0xc2b2ae35;
    h1 ^= h1 >> 16;
    return h1;
}

/// Serialize `input` and return its 32-bit MurmurHash3 value.
pub fn murmurHashValue(allocator: std.mem.Allocator, input: Value, seed: u32): !u32 {
    const serialized = try serialize(allocator, input);
    defer allocator.free(serialized);
    return murmurHash(serialized, seed);
}

// ============================================================================
// Deep Structural Equality (`isEqual`)
// ============================================================================

/// Returns `true` if `a` and `b` produce identical canonical `ohash` serializations.
pub fn isEqual(allocator: std.mem.Allocator, a: Value, b: Value): !bool {
    const sa = try serialize(allocator, a);
    defer allocator.free(sa);
    const sb = try serialize(allocator, b);
    defer allocator.free(sb);
    return std.mem.eql(u8, sa, sb);
}

// ============================================================================
// Structural Object Diff (`diff`, `DiffEntry`, `DiffType`)
// ============================================================================

const PROTO_KEY: []const u8 = "__proto__";

/// Classification of a structural diff entry.
pub enum DiffType {
    added,
    removed,
    changed,
}

/// Single structural difference produced by `diff(obj1, obj2)`.
pub struct DiffEntry {
    pub key: []u8,
    pub kind: DiffType,
    pub old_value: ([]u8)? = null,
    pub new_value: ([]u8)? = null,

    /// Format this diff entry matching upstream `DiffEntry.prototype.toJSON()`.
    pub fn toString(allocator: std.mem.Allocator): ![]u8 {
        if (_.kind == DiffType.added) {
            return std.fmt.allocPrint(allocator, "Added   `{s}`", .{ _.key });
        }
        if (_.kind == DiffType.removed) {
            return std.fmt.allocPrint(allocator, "Removed `{s}`", .{ _.key });
        }
        const old_str = _.old_value ?? "-";
        const new_str = _.new_value ?? "";
        return std.fmt.allocPrint(allocator, "Changed `{s}` from `{s}` to `{s}`", .{
            _.key,
            old_str,
            new_str,
        });
    }
}

/// Free all heap allocations owned by a `diff` result slice.
pub fn freeDiffEntries(allocator: std.mem.Allocator, entries: []DiffEntry) {
    let i: usize = 0;
    while (i < entries.len) : (i += 1) {
        allocator.free(entries[i].key);
        if (entries[i].old_value != null) {
            allocator.free(entries[i].old_value.?);
        }
        if (entries[i].new_value != null) {
            allocator.free(entries[i].new_value.?);
        }
    }
    allocator.free(entries);
}

fn findObjectEntry(entries: []const ObjectEntry, key: []const u8): Value? {
    let i: usize = 0;
    while (i < entries.len) : (i += 1) {
        if (std.mem.eql(u8, entries[i].key, key)) {
            return entries[i].value;
        }
    }
    return null;
}

fn diffRecursive(
    allocator: std.mem.Allocator,
    v1: Value,
    v2: Value,
    key: []const u8,
    out: *std.ArrayList(DiffEntry),
): !void {
    const is_obj1 = (std.meta.activeTag(v1) == .object);
    const is_obj2 = (std.meta.activeTag(v2) == .object);

    if (is_obj1 && is_obj2) {
        const entries1 = v1.object;
        const entries2 = v2.object;

        let i: usize = 0;
        while (i < entries1.len) : (i += 1) {
            const k = entries1[i].key;
            if (std.mem.eql(u8, k, PROTO_KEY)) continue;
            const child_key = if (key.len > 0)
                try std.fmt.allocPrint(allocator, "{s}.{s}", .{ key, k })
            else
                try allocator.dupe(u8, k);
            const maybe_v2 = findObjectEntry(entries2, k);
            if (maybe_v2 != null) {
                defer allocator.free(child_key);
                try diffRecursive(allocator, entries1[i].value, maybe_v2.?, child_key, out);
            } else {
                const old_s = try serialize(allocator, entries1[i].value);
                try out.append(allocator, DiffEntry {
                    key: child_key,
                    kind: DiffType.removed,
                    old_value: old_s,
                    new_value: null,
                });
            }
        }

        let j: usize = 0;
        while (j < entries2.len) : (j += 1) {
            const k = entries2[j].key;
            if (std.mem.eql(u8, k, PROTO_KEY)) continue;
            if (findObjectEntry(entries1, k) != null) continue;
            const child_key = if (key.len > 0)
                try std.fmt.allocPrint(allocator, "{s}.{s}", .{ key, k })
            else
                try allocator.dupe(u8, k);
            const new_s = try serialize(allocator, entries2[j].value);
            try out.append(allocator, DiffEntry {
                key: child_key,
                kind: DiffType.added,
                old_value: null,
                new_value: new_s,
            });
        }
        return;
    }

    const s1 = try serialize(allocator, v1);
    const s2 = try serialize(allocator, v2);
    if (!std.mem.eql(u8, s1, s2)) {
        const owned_key = try allocator.dupe(u8, key);
        try out.append(allocator, DiffEntry {
            key: owned_key,
            kind: DiffType.changed,
            old_value: s1,
            new_value: s2,
        });
    } else {
        allocator.free(s1);
        allocator.free(s2);
    }
}

/// Compute a list of structural differences between `obj1` and `obj2`.
pub fn diff(allocator: std.mem.Allocator, obj1: Value, obj2: Value): ![]DiffEntry {
    let out = std.ArrayList(DiffEntry).empty;
    errdefer {
        let i: usize = 0;
        while (i < out.items.len) : (i += 1) {
            allocator.free(out.items[i].key);
            if (out.items[i].old_value != null) allocator.free(out.items[i].old_value.?);
            if (out.items[i].new_value != null) allocator.free(out.items[i].new_value.?);
        }
        out.deinit(allocator);
    }
    try diffRecursive(allocator, obj1, obj2, "", &out);
    return out.toOwnedSlice(allocator);
}
