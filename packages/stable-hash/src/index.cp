// Source: npm/stable-hash@0.0.6 (https://github.com/shuding/stable-hash, MIT) | Upstream LOC: 35 -> CP LOC: 374 (1068.6%)
//
// Deterministic stable hash for arbitrary JS/JSON values (SWR / Vercel `stable-hash`).
// - Arrays serialize as `@<elem0>,<elem1>,...`
// - Plain objects serialize as `#<keyN>:<valN>,...` with keys sorted in reverse lexicographical
//   order (matching upstream `Object.keys(arg).sort()` + `keys.pop()`), skipping `undefined` values.
// - Strings serialize via JSON string escaping (`"..."`).
// - Dates serialize via ISO-8601 `toJSON()` (or `"null"` for invalid dates).
// - RegExp serializes via `"" + arg` (e.g. `"/abc/gi"`).
// - Symbols serialize via `Symbol(desc)`.
// - Opaque objects (functions, Maps, Sets, class instances) and circular references receive a
//   deterministic identity token `++counter + "~"` memoized in a WeakMap-equivalent table.

const std = @import("std");

/// Key-value property entry for a `Value.Object`.
pub struct ObjectEntry {
    pub key: []const u8,
    pub value: Value,
}

/// Array payload for `Value.Array`.
pub struct ArrayValue {
    pub id: usize = 0,
    pub items: []const Value,
}

/// Object payload for `Value.Object`.
pub struct ObjectValue {
    pub id: usize = 0,
    pub entries: []const ObjectEntry,
}

/// Representation of a JS/JSON value accepted by `stableHash`.
pub union(enum) Value {
    Undefined,
    Null,
    Bool: bool,
    Int: i64,
    Float: f64,
    String: []const u8,
    /// ISO-8601 string or `null` for an invalid `Date` (mirrors `Date.prototype.toJSON()`).
    DateIso: ([]const u8)?,
    /// Formatted RegExp string such as `"/foo/gi"` (mirrors `"" + regexp`).
    RegExp: []const u8,
    /// Symbol description (formatted as `"Symbol(<desc>)"`).
    Symbol: []const u8,
    /// Array value with optional object identity ID (for circular/memoized hashing).
    Array: ArrayValue,
    /// Plain Object value with optional object identity ID (for circular/memoized hashing).
    Object: ObjectValue,
    /// Non-plain object (Function, Map, Set, class instance, etc.) identified by `id`.
    Opaque: usize,

    pub static fn undef() -> Value {
        return Value.Undefined;
    }

    pub static fn nil() -> Value {
        return Value.Null;
    }

    pub static fn fromBool(b: bool) -> Value {
        return Value { Bool: b };
    }

    pub static fn fromInt(n: i64) -> Value {
        return Value { Int: n };
    }

    pub static fn fromFloat(n: f64) -> Value {
        return Value { Float: n };
    }

    pub static fn fromString(s: []const u8) -> Value {
        return Value { String: s };
    }

    pub static fn fromDateIso(iso: ([]const u8)?) -> Value {
        return Value { DateIso: iso };
    }

    pub static fn fromRegExp(re: []const u8) -> Value {
        return Value { RegExp: re };
    }

    pub static fn fromSymbol(desc: []const u8) -> Value {
        return Value { Symbol: desc };
    }

    pub static fn fromArray(items: []const Value) -> Value {
        return Value { Array: .{ id: 0, items: items } };
    }

    pub static fn fromArrayWithId(id: usize, items: []const Value) -> Value {
        return Value { Array: .{ id: id, items: items } };
    }

    pub static fn fromObject(entries: []const ObjectEntry) -> Value {
        return Value { Object: .{ id: 0, entries: entries } };
    }

    pub static fn fromObjectWithId(id: usize, entries: []const ObjectEntry) -> Value {
        return Value { Object: .{ id: id, entries: entries } };
    }

    pub static fn fromOpaque(id: usize) -> Value {
        return Value { Opaque: id };
    }
}

/// Entry stored in the `StableHasher` object identity cache (mirrors upstream `WeakMap`).
struct CacheEntry {
    pub id: usize,
    pub hash: []u8,
}

/// Stateful hasher maintaining the object identity table and monotonic counter
/// (mirrors module-level `const table = new WeakMap(); let counter = 0;` in upstream `stable-hash`).
pub struct StableHasher {
    allocator: std.mem.Allocator,
    counter: usize,
    table: std.ArrayList(CacheEntry),

    /// Initialize a new `StableHasher`.
    pub static fn init(allocator: std.mem.Allocator) -> StableHasher {
        return StableHasher {
            allocator: allocator,
            counter: 0,
            table: std.ArrayList(CacheEntry).empty,
        };
    }

    /// Release all cached hash strings owned by this hasher.
    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.table.items.len) {
            _.allocator.free(_.table.items[i].hash);
            i += 1;
        }
        _.table.deinit(_.allocator);
    }

    fn lookup(id: usize) -> ([]const u8)? {
        if (id == 0) {
            return null;
        }
        let i: usize = 0;
        while (i < _.table.items.len) {
            if (_.table.items[i].id == id) {
                return _.table.items[i].hash;
            }
            i += 1;
        }
        return null;
    }

    fn store(*_, id: usize, hash_slice: []const u8) -> !void {
        if (id == 0) {
            return;
        }
        const dup = try _.allocator.dupe(u8, hash_slice);
        let i: usize = 0;
        while (i < _.table.items.len) {
            if (_.table.items[i].id == id) {
                _.allocator.free(_.table.items[i].hash);
                _.table.items[i].hash = dup;
                return;
            }
            i += 1;
        }
        try _.table.append(_.allocator, CacheEntry { id: id, hash: dup });
    }

    /// Compute the stable hash string for `val`. Caller owns the returned slice.
    pub fn hash(*_, val: Value) -> ![]u8 {
        switch (val) {
            Value.Undefined => {
                return try _.allocator.dupe(u8, "undefined");
            },
            Value.Null => {
                return try _.allocator.dupe(u8, "null");
            },
            Value.Bool => |b| {
                if (b) {
                    return try _.allocator.dupe(u8, "true");
                }
                return try _.allocator.dupe(u8, "false");
            },
            Value.Int => |n| {
                return try std.fmt.allocPrint(_.allocator, "{d}", .{n});
            },
            Value.Float => |f| {
                if (std.math.isNan(f)) {
                    return try _.allocator.dupe(u8, "NaN");
                }
                if (std.math.isPositiveInf(f)) {
                    return try _.allocator.dupe(u8, "Infinity");
                }
                if (std.math.isNegativeInf(f)) {
                    return try _.allocator.dupe(u8, "-Infinity");
                }
                if (f == 0.0) {
                    return try _.allocator.dupe(u8, "0");
                }
                return try std.fmt.allocPrint(_.allocator, "{d}", .{f});
            },
            Value.String => |s| {
                return try jsonStringify(_.allocator, s);
            },
            Value.DateIso => |iso_opt| {
                if (iso_opt != null) {
                    return try _.allocator.dupe(u8, iso_opt.?);
                }
                return try _.allocator.dupe(u8, "null");
            },
            Value.RegExp => |re| {
                return try _.allocator.dupe(u8, re);
            },
            Value.Symbol => |desc| {
                return try std.fmt.allocPrint(_.allocator, "Symbol({s})", .{desc});
            },
            Value.Opaque => |id| {
                const cached = _.lookup(id);
                if (cached != null) {
                    return try _.allocator.dupe(u8, cached.?);
                }
                _.counter += 1;
                const token = try std.fmt.allocPrint(_.allocator, "{d}~", .{_.counter});
                try _.store(id, token);
                return token;
            },
            Value.Array => |arr| {
                if (arr.id != 0) {
                    const cached = _.lookup(arr.id);
                    if (cached != null) {
                        return try _.allocator.dupe(u8, cached.?);
                    }
                    _.counter += 1;
                    const placeholder = try std.fmt.allocPrint(_.allocator, "{d}~", .{_.counter});
                    defer _.allocator.free(placeholder);
                    try _.store(arr.id, placeholder);
                }
                let out = std.ArrayList(u8).empty;
                errdefer out.deinit(_.allocator);
                try out.append(_.allocator, '@');
                let i: usize = 0;
                while (i < arr.items.len) {
                    const item_hash = try _.hash(arr.items[i]);
                    defer _.allocator.free(item_hash);
                    try out.appendSlice(_.allocator, item_hash);
                    try out.append(_.allocator, ',');
                    i += 1;
                }
                const result = try out.toOwnedSlice(_.allocator);
                if (arr.id != 0) {
                    try _.store(arr.id, result);
                }
                return result;
            },
            Value.Object => |obj| {
                if (obj.id != 0) {
                    const cached = _.lookup(obj.id);
                    if (cached != null) {
                        return try _.allocator.dupe(u8, cached.?);
                    }
                    _.counter += 1;
                    const placeholder = try std.fmt.allocPrint(_.allocator, "{d}~", .{_.counter});
                    defer _.allocator.free(placeholder);
                    try _.store(obj.id, placeholder);
                }
                // Copy entry indices and sort by key ascending, then iterate in reverse
                // to match upstream `Object.keys(arg).sort()` + `keys.pop()`.
                let indices = try _.allocator.alloc(usize, obj.entries.len);
                defer _.allocator.free(indices);
                let i: usize = 0;
                while (i < obj.entries.len) {
                    indices[i] = i;
                    i += 1;
                }
                sortIndicesByKey(obj.entries, indices);

                let out = std.ArrayList(u8).empty;
                errdefer out.deinit(_.allocator);
                try out.append(_.allocator, '#');

                let idx: usize = indices.len;
                while (idx > 0) {
                    idx -= 1;
                    const entry = obj.entries[indices[idx]];
                    if (!isUndefined(entry.value)) {
                        try out.appendSlice(_.allocator, entry.key);
                        try out.append(_.allocator, ':');
                        const val_hash = try _.hash(entry.value);
                        defer _.allocator.free(val_hash);
                        try out.appendSlice(_.allocator, val_hash);
                        try out.append(_.allocator, ',');
                    }
                }
                const result = try out.toOwnedSlice(_.allocator);
                if (obj.id != 0) {
                    try _.store(obj.id, result);
                }
                return result;
            },
        }
    }
}

fn isUndefined(val: Value) -> bool {
    switch (val) {
        Value.Undefined => return true,
        else => return false,
    }
}

/// Insertion-sort entry indices by key in ascending UTF-8 lexicographical order.
fn sortIndicesByKey(entries: []const ObjectEntry, indices: []usize) {
    let i: usize = 1;
    while (i < indices.len) {
        const cur = indices[i];
        let j: usize = i;
        while (j > 0 && std.mem.order(u8, entries[indices[j - 1]].key, entries[cur].key) == std.math.Order.gt) {
            indices[j] = indices[j - 1];
            j -= 1;
        }
        indices[j] = cur;
        i += 1;
    }
}

/// JSON-escape a UTF-8 string with surrounding double quotes (matches `JSON.stringify(str)`).
pub fn jsonStringify(allocator: std.mem.Allocator, input: []const u8) -> ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    try out.append(allocator, '"');
    const hex_digits = "0123456789abcdef";
    let i: usize = 0;
    while (i < input.len) {
        const ch: u8 = input[i];
        if (ch == '"') {
            try out.appendSlice(allocator, "\\\"");
        } else if (ch == '\\') {
            try out.appendSlice(allocator, "\\\\");
        } else if (ch == 0x08) {
            try out.appendSlice(allocator, "\\b");
        } else if (ch == 0x0C) {
            try out.appendSlice(allocator, "\\f");
        } else if (ch == '\n') {
            try out.appendSlice(allocator, "\\n");
        } else if (ch == '\r') {
            try out.appendSlice(allocator, "\\r");
        } else if (ch == '\t') {
            try out.appendSlice(allocator, "\\t");
        } else if (ch < 0x20) {
            try out.appendSlice(allocator, "\\u00");
            try out.append(allocator, hex_digits[(ch >> 4) & 0x0F]);
            try out.append(allocator, hex_digits[ch & 0x0F]);
        } else {
            try out.append(allocator, ch);
        }
        i += 1;
    }
    try out.append(allocator, '"');
    return try out.toOwnedSlice(allocator);
}

/// One-shot deterministic stable hash (mirrors `export function stableHash(arg)`).
/// Caller owns the returned slice.
pub fn stableHash(allocator: std.mem.Allocator, val: Value) -> ![]u8 {
    let hasher = StableHasher.init(allocator);
    defer hasher.deinit();
    return try hasher.hash(val);
}
