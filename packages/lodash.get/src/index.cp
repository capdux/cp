// Source: npm/lodash.get@4.4.2 (https://github.com/lodash/lodash, MIT) | Upstream LOC: 931 -> CP LOC: 877 (94.2%)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { isAlnum, isDigit, strEq } from "cap:ascii";

/// Used as the `TypeError` message for "Functions" methods.
pub const FUNC_ERROR_TEXT: []const u8 = "Expected a function";

/// Used to stand-in for `undefined` hash values.
pub const HASH_UNDEFINED: []const u8 = "__lodash_hash_undefined__";

/// Used as references for various `Number` constants.
pub const INFINITY: f64 = std.math.inf(f64);

/// `Object#toString` result references matching lodash.get@4.4.2.
pub const FUNC_TAG: []const u8 = "[object Function]";
pub const GEN_TAG: []const u8 = "[object GeneratorFunction]";
pub const SYMBOL_TAG: []const u8 = "[object Symbol]";
pub const OBJECT_TAG: []const u8 = "[object Object]";
pub const ARRAY_TAG: []const u8 = "[object Array]";
pub const STRING_TAG: []const u8 = "[object String]";
pub const NUMBER_TAG: []const u8 = "[object Number]";
pub const BOOLEAN_TAG: []const u8 = "[object Boolean]";
pub const NULL_TAG: []const u8 = "[object Null]";
pub const UNDEFINED_TAG: []const u8 = "[object Undefined]";

/// Runtime value category for dynamic objects queried by `lodash.get`.
pub enum ValueKind {
    undefined_val,
    null_val,
    boolean_val,
    number_val,
    string_val,
    symbol_val,
    function_val,
    generator_function_val,
    array_val,
    object_val,
}

/// Key-value pair stored inside a `Value` object.
pub struct ObjectEntry {
    pub key: []const u8,
    pub value: *Value,
}

/// Dynamic JavaScript-like value container supporting nested objects, arrays,
/// primitives, symbols, and `undefined` vs `null` distinction for `lodash.get@4.4.2`.
pub struct Value {
    pub kind: ValueKind,
    pub bool_val: bool = false,
    pub num_val: f64 = 0.0,
    pub str_val: []const u8 = "",
    pub items: std.ArrayListUnmanaged(*Value) = .empty,
    pub entries: std.ArrayListUnmanaged(ObjectEntry) = .empty,

    pub static fn undef(): Value {
        return Value { kind: ValueKind.undefined_val };
    }

    pub static fn nullVal(): Value {
        return Value { kind: ValueKind.null_val };
    }

    pub static fn boolean(b: bool): Value {
        return Value { kind: ValueKind.boolean_val, bool_val: b };
    }

    pub static fn number(n: f64): Value {
        return Value { kind: ValueKind.number_val, num_val: n };
    }

    pub static fn fromInt(n: i64): Value {
        return Value { kind: ValueKind.number_val, num_val: @floatFromInt(n) };
    }

    pub static fn str(s: []const u8): Value {
        return Value { kind: ValueKind.string_val, str_val: s };
    }

    pub static fn symbol(desc: []const u8): Value {
        return Value { kind: ValueKind.symbol_val, str_val: desc };
    }

    pub static fn func(name: []const u8): Value {
        return Value { kind: ValueKind.function_val, str_val: name };
    }

    pub static fn generatorFunc(name: []const u8): Value {
        return Value { kind: ValueKind.generator_function_val, str_val: name };
    }

    pub static fn array(): Value {
        return Value { kind: ValueKind.array_val };
    }

    pub static fn object(): Value {
        return Value { kind: ValueKind.object_val };
    }

    /// Allocates a new heap `Value` initialized to `val`.
    pub static fn create(allocator: std.mem.Allocator, val: Value): !*Value {
        let ptr = try unsafe { allocator.create(Value) };
        ptr.* = val;
        return ptr;
    }

    /// Recursively frees all owned children and containers of this `Value`.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.kind == ValueKind.array_val) {
            let i: usize = 0;
            while (i < _.items.items.len) : (i += 1) {
                _.items.items[i].deinit(allocator);
                unsafe { allocator.destroy(_.items.items[i]); }
            }
            _.items.deinit(allocator);
        } else if (_.kind == ValueKind.object_val) {
            let i: usize = 0;
            while (i < _.entries.items.len) : (i += 1) {
                _.entries.items[i].value.deinit(allocator);
                unsafe { allocator.destroy(_.entries.items[i].value); }
            }
            _.entries.deinit(allocator);
        }
    }

    /// Appends a child `Value` to an array `Value`.
    pub fn push(*_, allocator: std.mem.Allocator, child: *Value): !void {
        try _.items.append(allocator, child);
    }

    /// Sets or replaces a property `key` on an object `Value`.
    pub fn setProp(*_, allocator: std.mem.Allocator, key: []const u8, child: *Value): !void {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (strEq(_.entries.items[i].key, key)) {
                _.entries.items[i].value = child;
                return;
            }
        }
        try _.entries.append(allocator, ObjectEntry { key: key, value: child });
    }

    /// Returns true if `key` is a direct property on this object or valid index on this array.
    pub fn hasDirectKey(key: []const u8): bool {
        if (_.kind == ValueKind.object_val) {
            let i: usize = 0;
            while (i < _.entries.items.len) : (i += 1) {
                if (strEq(_.entries.items[i].key, key)) return true;
            }
            return false;
        }
        if (_.kind == ValueKind.array_val) {
            if (strEq(key, "length")) return true;
            const idx = parseArrayIndex(key) orelse return false;
            return idx < _.items.items.len;
        }
        return false;
    }

    /// Looks up a single property key on an object or array `Value` (`getValue`).
    pub fn getDirectProp(key: []const u8): (*const Value)? {
        if (_.kind == ValueKind.object_val) {
            let i: usize = 0;
            while (i < _.entries.items.len) : (i += 1) {
                if (strEq(_.entries.items[i].key, key)) return _.entries.items[i].value;
            }
            return null;
        }
        if (_.kind == ValueKind.array_val) {
            const idx = parseArrayIndex(key) orelse return null;
            if (idx < _.items.items.len) {
                return _.items.items[idx];
            }
            return null;
        }
        return null;
    }

    /// Returns true if this value is `undefined`.
    pub fn isUndefined(): bool {
        return _.kind == ValueKind.undefined_val;
    }

    /// Returns true if this value is `null`.
    pub fn isNull(): bool {
        return _.kind == ValueKind.null_val;
    }
}

/// Parses a non-negative canonical array index string (e.g. `"0"`, `"12"`).
fn parseArrayIndex(key: []const u8): usize? {
    if (key.len == 0) return null;
    if (key.len > 1 && key[0] == '0') return null;
    let i: usize = 0;
    while (i < key.len) : (i += 1) {
        if (!isDigit(key[i])) return null;
    }
    return std.fmt.parseInt(usize, key, 10) catch null;
}

// ============================================================================
// Lodash Lang Predicates (`eq`, `isArray`, `isFunction`, `isObject`, etc.)
// ============================================================================

/// Resolves the `Object.prototype.toString` tag of a `Value`.
pub fn objectToString(val: Value): []const u8 {
    return switch (val.kind) {
        .undefined_val => UNDEFINED_TAG,
        .null_val => NULL_TAG,
        .boolean_val => BOOLEAN_TAG,
        .number_val => NUMBER_TAG,
        .string_val => STRING_TAG,
        .symbol_val => SYMBOL_TAG,
        .function_val => FUNC_TAG,
        .generator_function_val => GEN_TAG,
        .array_val => ARRAY_TAG,
        .object_val => OBJECT_TAG,
    };
}

/// Performs a `SameValueZero` comparison between two `Value`s (`eq`).
/// `NaN` equals `NaN`, and `-0` equals `+0`.
pub fn eq(a: Value, b: Value): bool {
    if (a.kind != b.kind) return false;
    return switch (a.kind) {
        .undefined_val, .null_val => true,
        .boolean_val => a.bool_val == b.bool_val,
        .number_val => {
            if (std.math.isNan(a.num_val) && std.math.isNan(b.num_val)) return true;
            return a.num_val == b.num_val;
        },
        .string_val, .symbol_val, .function_val, .generator_function_val => strEq(a.str_val, b.str_val),
        .array_val, .object_val => false,
    };
}

/// Checks if `val` is classified as an `Array` (`isArray`).
pub fn isArray(val: Value): bool {
    return val.kind == ValueKind.array_val;
}

/// Checks if `val` is the language type of `Object` (`isObject`).
pub fn isObject(val: Value): bool {
    return switch (val.kind) {
        .object_val, .array_val, .function_val, .generator_function_val => true,
        else => false,
    };
}

/// Checks if `val` is object-like (`isObjectLike`).
pub fn isObjectLike(val: Value): bool {
    return val.kind == ValueKind.object_val || val.kind == ValueKind.array_val;
}

/// Checks if `val` is classified as a `Function` or `GeneratorFunction` (`isFunction`).
pub fn isFunction(val: Value): bool {
    const tag = if (isObject(val)) objectToString(val) else "";
    return strEq(tag, FUNC_TAG) || strEq(tag, GEN_TAG);
}

/// Checks if `val` is classified as a `Symbol` (`isSymbol`).
pub fn isSymbol(val: Value): bool {
    return val.kind == ValueKind.symbol_val;
}

/// Checks if `key` is suitable for use as a unique hash/object key (`isKeyable`).
pub fn isKeyable(key: []const u8): bool {
    return !strEq(key, "__proto__");
}

/// Returns true if `n` is negative zero (`-0.0`).
pub fn isNegativeZero(n: f64): bool {
    return n == 0.0 && std.math.signbit(n);
}

/// The base implementation of `_.toString` preserving `-0` (`baseToString`).
pub fn baseToString(allocator: std.mem.Allocator, val: Value): ![]u8 {
    return switch (val.kind) {
        .string_val => try unsafe { allocator.dupe(u8, val.str_val) },
        .symbol_val => try std.fmt.allocPrint(allocator, "Symbol({s})", .{ val.str_val }),
        .number_val => {
            if (isNegativeZero(val.num_val)) {
                return try unsafe { allocator.dupe(u8, "-0") };
            }
            if (std.math.isNan(val.num_val)) {
                return try unsafe { allocator.dupe(u8, "NaN") };
            }
            if (std.math.isInf(val.num_val)) {
                return try unsafe { allocator.dupe(u8, if (val.num_val < 0.0) "-Infinity" else "Infinity") };
            }
            return try std.fmt.allocPrint(allocator, "{d}", .{ val.num_val });
        },
        .boolean_val => try unsafe { allocator.dupe(u8, if (val.bool_val) "true" else "false") },
        .null_val => try unsafe { allocator.dupe(u8, "null") },
        .undefined_val => try unsafe { allocator.dupe(u8, "undefined") },
        else => try unsafe { allocator.dupe(u8, objectToString(val)) },
    };
}

/// Converts `val` to a string (`null` and `undefined` return `""`, `-0` returns `"-0"`).
pub fn toString(allocator: std.mem.Allocator, val: Value): ![]u8 {
    if (val.kind == ValueKind.null_val || val.kind == ValueKind.undefined_val) {
        return try unsafe { allocator.dupe(u8, "") };
    }
    return try baseToString(allocator, val);
}

/// Converts a `Value` to a property key string, preserving `-0` (`toKey`).
pub fn toKey(allocator: std.mem.Allocator, val: Value): ![]u8 {
    if (val.kind == ValueKind.string_val || val.kind == ValueKind.symbol_val) {
        return try unsafe { allocator.dupe(u8, val.str_val) };
    }
    return try baseToString(allocator, val);
}

// ============================================================================
// Internal Cache Structures (`Hash`, `ListCache`, `MapCache`) for memoization
// ============================================================================

/// Entry stored inside `ListCache` for key-value pairs.
pub struct ListCacheEntry {
    pub key: []u8,
    pub segments: [][]u8,
}

/// Finds the index of `key` in `entries`, or `null` if not found (`assocIndexOf`).
pub fn assocIndexOf(entries: []const ListCacheEntry, key: []const u8): usize? {
    let i: usize = entries.len;
    while (i > 0) {
        i -= 1;
        if (strEq(entries[i].key, key)) return i;
    }
    return null;
}

fn freeSegments(allocator: std.mem.Allocator, segs: [][]u8) {
    let i: usize = 0;
    while (i < segs.len) : (i += 1) {
        unsafe { allocator.free(segs[i]); }
    }
    unsafe { allocator.free(segs); }
}

fn cloneSegments(allocator: std.mem.Allocator, segs: []const []const u8): ![][]u8 {
    let out = try unsafe { allocator.alloc([]u8, segs.len) };
    let filled: usize = 0;
    errdefer {
        let k: usize = 0;
        while (k < filled) : (k += 1) {
            unsafe { allocator.free(out[k]); }
        }
        unsafe { allocator.free(out); }
    }
    let i: usize = 0;
    while (i < segs.len) : (i += 1) {
        out[i] = try unsafe { allocator.dupe(u8, segs[i]) };
        filled += 1;
    }
    return out;
}

/// Hash cache backed by `std.StringHashMapUnmanaged` (matching lodash `Hash`).
pub struct HashCache {
    pub map: std.StringHashMapUnmanaged([][]u8) = .empty,

    pub static fn init(): HashCache {
        return HashCache {};
    }

    pub fn clear(*_, allocator: std.mem.Allocator) {
        let it = _.map.iterator();
        while (entry := it.next()) {
            unsafe { allocator.free(entry.key_ptr.*); }
            freeSegments(allocator, entry.value_ptr.*);
        }
        _.map.clearRetainingCapacity();
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.clear(allocator);
        _.map.deinit(allocator);
    }

    pub fn has(key: []const u8): bool {
        return _.map.contains(key);
    }

    pub fn get(key: []const u8): ([][]u8)? {
        return _.map.get(key);
    }

    pub fn set(*_, allocator: std.mem.Allocator, key: []const u8, segs: [][]u8): !void {
        if (existing := _.map.getPtr(key)) {
            freeSegments(allocator, existing.*);
            existing.* = segs;
            return;
        }
        const key_copy = try unsafe { allocator.dupe(u8, key) };
        errdefer { unsafe { allocator.free(key_copy); } }
        try _.map.put(allocator, key_copy, segs);
    }

    pub fn del(*_, allocator: std.mem.Allocator, key: []const u8): bool {
        if (kv := _.map.fetchRemove(key)) {
            unsafe { allocator.free(kv.key); }
            freeSegments(allocator, kv.value);
            return true;
        }
        return false;
    }
}

/// Linear list cache (matching lodash `ListCache`, used for non-keyable keys like `__proto__`).
pub struct ListCache {
    pub data: std.ArrayListUnmanaged(ListCacheEntry) = .empty,

    pub static fn init(): ListCache {
        return ListCache {};
    }

    pub fn clear(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.data.items.len) : (i += 1) {
            unsafe { allocator.free(_.data.items[i].key); }
            freeSegments(allocator, _.data.items[i].segments);
        }
        _.data.clearRetainingCapacity();
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.clear(allocator);
        _.data.deinit(allocator);
    }

    pub fn has(key: []const u8): bool {
        return assocIndexOf(_.data.items, key) != null;
    }

    pub fn get(key: []const u8): ([][]u8)? {
        const idx = assocIndexOf(_.data.items, key) orelse return null;
        return _.data.items[idx].segments;
    }

    pub fn set(*_, allocator: std.mem.Allocator, key: []const u8, segs: [][]u8): !void {
        if (idx := assocIndexOf(_.data.items, key)) {
            freeSegments(allocator, _.data.items[idx].segments);
            _.data.items[idx].segments = segs;
            return;
        }
        const key_copy = try unsafe { allocator.dupe(u8, key) };
        errdefer { unsafe { allocator.free(key_copy); } }
        try _.data.append(allocator, ListCacheEntry { key: key_copy, segments: segs });
    }

    pub fn del(*_, allocator: std.mem.Allocator, key: []const u8): bool {
        const idx = assocIndexOf(_.data.items, key) orelse return false;
        const removed = _.data.orderedRemove(idx);
        unsafe { allocator.free(removed.key); }
        freeSegments(allocator, removed.segments);
        return true;
    }
}

/// Composite map cache routing keyable strings to `HashCache` and non-keyable keys
/// (such as `"__proto__"`) to `ListCache` (matching lodash `MapCache`).
pub struct MapCache {
    pub string_cache: HashCache = HashCache.init(),
    pub map_cache: ListCache = ListCache.init(),
    pub size: usize = 0,

    pub static fn init(): MapCache {
        return MapCache {};
    }

    pub fn clear(*_, allocator: std.mem.Allocator) {
        _.string_cache.clear(allocator);
        _.map_cache.clear(allocator);
        _.size = 0;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.string_cache.deinit(allocator);
        _.map_cache.deinit(allocator);
        _.size = 0;
    }

    pub fn has(key: []const u8): bool {
        return if (isKeyable(key)) _.string_cache.has(key) else _.map_cache.has(key);
    }

    pub fn get(key: []const u8): ([][]u8)? {
        return if (isKeyable(key)) _.string_cache.get(key) else _.map_cache.get(key);
    }

    pub fn set(*_, allocator: std.mem.Allocator, key: []const u8, segs: [][]u8): !void {
        const existed = _.has(key);
        if (isKeyable(key)) {
            try _.string_cache.set(allocator, key, segs);
        } else {
            try _.map_cache.set(allocator, key, segs);
        }
        if (!existed) _.size += 1;
    }

    pub fn del(*_, allocator: std.mem.Allocator, key: []const u8): bool {
        const removed = if (isKeyable(key))
            _.string_cache.del(allocator, key)
        else
            _.map_cache.del(allocator, key);
        if (removed && _.size > 0) _.size -= 1;
        return removed;
    }
}

// ============================================================================
// Property Path Detection & Parsing (`isKey`, `stringToPath`, `castPath`)
// ============================================================================

/// Returns true if `s` matches `/^\w*$/` (`reIsPlainProp`).
pub fn isPlainProp(s: []const u8): bool {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (!isAlnum(c) && c != '_') return false;
    }
    return true;
}

/// Returns true if `s` matches `reIsDeepProp`:
/// `/\.|\[(?:[^[\]]*|(["'])(?:(?!\1)[^\\]|\\.)*?\1)\]/`.
pub fn isDeepProp(s: []const u8): bool {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (s[i] == '.') return true;
        if (s[i] == '[') {
            let j = i + 1;
            if (j < s.len && (s[j] == '"' || s[j] == '\'')) {
                const quote = s[j];
                j += 1;
                while (j < s.len) {
                    if (s[j] == '\\' && j + 1 < s.len) {
                        j += 2;
                        continue;
                    }
                    if (s[j] == quote) {
                        j += 1;
                        break;
                    }
                    j += 1;
                }
                if (j < s.len && s[j] == ']') return true;
            } else {
                while (j < s.len && s[j] != '[' && s[j] != ']') : (j += 1) {}
                if (j < s.len && s[j] == ']') return true;
            }
        }
    }
    return false;
}

/// Checks if `path` is a direct property name rather than a deep property path (`isKey`).
pub fn isKey(path: []const u8, object: (*const Value)?): bool {
    if (isPlainProp(path) || !isDeepProp(path)) {
        return true;
    }
    if (obj := object) {
        if (obj.hasDirectKey(path)) return true;
    }
    return false;
}

/// Unescapes backslashes inside quoted bracket keys matching `reEscapeChar` (`/\\(\\)?/g` -> `$1`).
fn unescapeQuoted(allocator: std.mem.Allocator, raw: []const u8): ![]u8 {
    let out = OwnedBytes.init(allocator);
    let i: usize = 0;
    while (i < raw.len) {
        if (raw[i] == '\\') {
            if (i + 1 < raw.len && raw[i + 1] == '\\') {
                try out.appendByte('\\');
                i += 2;
            } else {
                i += 1;
            }
        } else {
            try out.appendByte(raw[i]);
            i += 1;
        }
    }
    return try out.toOwnedSlice();
}

/// Checks if `raw` matches a numeric bracket index `/^-?\d+(?:\.\d+)?$/`.
fn isNumericBracketToken(raw: []const u8): bool {
    if (raw.len == 0) return false;
    let i: usize = 0;
    if (raw[0] == '-') {
        i = 1;
        if (i >= raw.len) return false;
    }
    let digits_before: usize = 0;
    while (i < raw.len && isDigit(raw[i])) : (i += 1) {
        digits_before += 1;
    }
    if (digits_before == 0) return false;
    if (i == raw.len) return true;
    if (raw[i] != '.') return false;
    i += 1;
    let digits_after: usize = 0;
    while (i < raw.len && isDigit(raw[i])) : (i += 1) {
        digits_after += 1;
    }
    return digits_after > 0 && i == raw.len;
}

/// Converts a property path string to an owned array of path segments (`stringToPath`).
///
/// Faithfully implements lodash.get@4.4.2's `reLeadingDot`, `rePropName`, and `reEscapeChar`:
/// - `"a[0].b.c"` => `["a", "0", "b", "c"]`
/// - `"a['b.c'].d"` => `["a", "b.c", "d"]`
/// - `".a.b"` => `["", "a", "b"]`
/// - `"a..b"` => `["a", "", "b"]`
/// - `"a[].b"` => `["a", "", "b"]`
pub fn stringToPath(allocator: std.mem.Allocator, input: []const u8): ![][]u8 {
    let result: std.ArrayListUnmanaged([]u8) = .empty;
    errdefer {
        let k: usize = 0;
        while (k < result.items.len) : (k += 1) {
            unsafe { allocator.free(result.items[k]); }
        }
        result.deinit(allocator);
    }

    if (input.len == 0) {
        return try result.toOwnedSlice(allocator);
    }

    // Leading dot: `if (reLeadingDot.test(string)) result.push('');`
    if (input[0] == '.') {
        try result.append(allocator, try unsafe { allocator.dupe(u8, "") });
    }

    let i: usize = 0;
    while (i < input.len) {
        const c = input[i];

        if (c == '.') {
            // Check lookahead: `(?=(?:\.|\[\])(?:\.|\[\]|$))`
            const next = i + 1;
            if (next == input.len) {
                try result.append(allocator, try unsafe { allocator.dupe(u8, "") });
            } else if (input[next] == '.') {
                try result.append(allocator, try unsafe { allocator.dupe(u8, "") });
            } else if (next + 1 < input.len && input[next] == '[' && input[next + 1] == ']') {
                try result.append(allocator, try unsafe { allocator.dupe(u8, "") });
            }
            i += 1;
            continue;
        }

        if (c == '[') {
            // Empty brackets `[]`
            if (i + 1 < input.len && input[i + 1] == ']') {
                const after = i + 2;
                if (after == input.len || input[after] == '.' ||
                    (after + 1 < input.len && input[after] == '[' && input[after + 1] == ']'))
                {
                    try result.append(allocator, try unsafe { allocator.dupe(u8, "") });
                }
                i += 2;
                continue;
            }

            // Quoted bracket `['...']` or `["..."]`
            if (i + 1 < input.len && (input[i + 1] == '\'' || input[i + 1] == '"')) {
                const quote = input[i + 1];
                let j = i + 2;
                let found_close = false;
                while (j < input.len) {
                    if (input[j] == '\\' && j + 1 < input.len) {
                        j += 2;
                        continue;
                    }
                    if (input[j] == quote) {
                        if (j + 1 < input.len && input[j + 1] == ']') {
                            const unescaped = try unescapeQuoted(allocator, input[i + 2 .. j]);
                            try result.append(allocator, unescaped);
                            i = j + 2;
                            found_close = true;
                            break;
                        }
                    }
                    j += 1;
                }
                if (found_close) continue;
            }

            // Unquoted numeric or plain bracket `[0]`, `[-1.5]`, `[foo]`
            let j = i + 1;
            while (j < input.len && input[j] != ']' && input[j] != '[') : (j += 1) {}
            if (j < input.len && input[j] == ']') {
                const inner = input[i + 1 .. j];
                if (isNumericBracketToken(inner)) {
                    try result.append(allocator, try unsafe { allocator.dupe(u8, inner) });
                    i = j + 1;
                    continue;
                }
                // Non-numeric unquoted bracket: lodash matches inner segment via `[^.[\]]+`
                if (inner.len > 0) {
                    try result.append(allocator, try unsafe { allocator.dupe(u8, inner) });
                }
                i = j + 1;
                continue;
            }

            // Unmatched `[` -> skip bracket char
            i += 1;
            continue;
        }

        if (c == ']') {
            i += 1;
            continue;
        }

        // Plain segment: `[^.[\]]+`
        const start = i;
        while (i < input.len && input[i] != '.' && input[i] != '[' && input[i] != ']') : (i += 1) {}
        if (i > start) {
            try result.append(allocator, try unsafe { allocator.dupe(u8, input[start..i]) });
        }
    }

    return try result.toOwnedSlice(allocator);
}

/// Frees the slice of owned path segments returned by `stringToPath`.
pub fn freePath(allocator: std.mem.Allocator, path: [][]u8) {
    freeSegments(allocator, path);
}

/// Memoized `stringToPath` cache matching lodash's `memoize(stringToPath)` using `MapCache`.
pub struct PathCache {
    pub cache: MapCache = MapCache.init(),
    pub max_size: usize = 500,

    pub static fn init(): PathCache {
        return PathCache {};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.cache.deinit(allocator);
    }

    /// Parses `path` with memoization, returning a borrowed slice of path segments.
    /// Automatically clears the cache when `max_size` (500) is reached, matching lodash.
    pub fn resolve(*_, allocator: std.mem.Allocator, path: []const u8): ![]const []u8 {
        if (cached := _.cache.get(path)) {
            return cached;
        }
        if (_.cache.size >= _.max_size) {
            _.cache.clear(allocator);
        }
        const parsed = try stringToPath(allocator, path);
        errdefer freeSegments(allocator, parsed);
        try _.cache.set(allocator, path, parsed);
        return _.cache.get(path).?;
    }
}

// ============================================================================
// Core `getValue`, `baseGet`, `get`, `getByPath`, `getWithCache`
// ============================================================================

/// Gets the direct property value at `key` of `object` (`getValue`).
pub fn getValue(object: (*const Value)?, key: []const u8): (*const Value)? {
    const obj = object orelse return null;
    return obj.getDirectProp(key);
}

/// Traverses `object` along pre-split `segments` (`baseGet` inner loop).
pub fn baseGetBySegments(object: (*const Value)?, segments: []const []const u8): (*const Value)? {
    let cur: (*const Value)? = object;
    let index: usize = 0;
    const length = segments.len;

    while (cur != null && index < length) {
        const node = cur.?;
        if (node.kind == ValueKind.null_val || node.kind == ValueKind.undefined_val) {
            return null;
        }
        cur = node.getDirectProp(segments[index]);
        index += 1;
    }
    return if (index > 0 && index == length) cur else null;
}

/// The base implementation of `_.get` without default value support (`baseGet`).
pub fn baseGet(
    allocator: std.mem.Allocator,
    object: (*const Value)?,
    path: []const u8,
): !(*const Value)? {
    if (object == null) return null;
    if (isKey(path, object)) {
        const single: [1][]const u8 = [path];
        return baseGetBySegments(object, &single);
    }
    const segs = try stringToPath(allocator, path);
    defer freeSegments(allocator, segs);

    let views = try unsafe { allocator.alloc([]const u8, segs.len) };
    defer { unsafe { allocator.free(views); } }
    let i: usize = 0;
    while (i < segs.len) : (i += 1) {
        views[i] = segs[i];
    }
    return baseGetBySegments(object, views);
}

/// Gets the value at `path` of `object`. If the resolved value is `undefined`
/// (missing or `ValueKind.undefined_val`), `default_value` is returned in its place.
///
/// Faithfully matches `lodash.get@4.4.2`:
/// - `get(alloc, obj, "a[0].b.c", null)` => `3`
/// - `get(alloc, obj, "a.b.c", &default_val)` => `&default_val`
/// - Direct keys with dots (e.g. `{ "a.b": 1 }`) take precedence via `isKey`.
/// - Resolved `null` values are returned as-is (do NOT fall back to `default_value`).
pub fn get(
    allocator: std.mem.Allocator,
    object: (*const Value)?,
    path: []const u8,
    default_value: (*const Value)?,
): !(*const Value)? {
    const resolved = if (object == null) null else try baseGet(allocator, object, path);
    if (val := resolved) {
        if (!val.isUndefined()) return val;
    }
    return default_value;
}

/// Array-path overload matching `_.get(object, ['a', '0', 'b', 'c'], defaultValue)`
/// with zero heap allocation.
pub fn getByPath(
    object: (*const Value)?,
    segments: []const []const u8,
    default_value: (*const Value)?,
): (*const Value)? {
    const resolved = if (object == null) null else baseGetBySegments(object, segments);
    if (val := resolved) {
        if (!val.isUndefined()) return val;
    }
    return default_value;
}

/// Memoized `get` using a reusable `PathCache` (matching lodash's internal memoized `stringToPath`).
pub fn getWithCache(
    allocator: std.mem.Allocator,
    cache: *PathCache,
    object: (*const Value)?,
    path: []const u8,
    default_value: (*const Value)?,
): !(*const Value)? {
    if (object == null) return default_value;
    if (isKey(path, object)) {
        const single: [1][]const u8 = [path];
        return getByPath(object, &single, default_value);
    }
    const segs = try cache.resolve(allocator, path);
    let views = try unsafe { allocator.alloc([]const u8, segs.len) };
    defer { unsafe { allocator.free(views); } }
    let i: usize = 0;
    while (i < segs.len) : (i += 1) {
        views[i] = segs[i];
    }
    return getByPath(object, views, default_value);
}
