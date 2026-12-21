// lodash.sortby core sorting engine: compareAscending, compareMultiple, baseSortBy, baseOrderBy, sortBy, orderBy
const std = @import("std");
import {
    JsTag,
    JsValue,
    JsProp,
    JsObject,
    JsMapEntry,
    JsTypedArray,
    isSymbol,
    eq,
} from "./types.cp";
import {
    SortKeyFn,
    SortIteratee,
    evalSortIteratee,
    baseToString,
} from "./iteratee.cp";

/// Sort direction for `orderBy` / `compareMultiple`.
pub enum SortOrder {
    asc,
    desc,

    pub static fn parse(s: []const u8): SortOrder {
        if (std.mem.eql(u8, s, "desc")) return .desc;
        return .asc;
    }
}

/// Internal decorated element used by `baseOrderBy` and `baseSortBy` for Schwartzian-transform stable sort.
pub struct SortEntry {
    pub criteria: []JsValue,
    pub index: usize,
    pub value: *const JsValue,
}

/// Owned result of `sortBy` / `orderBy`, holding the sorted slice of `*const JsValue`.
pub struct SortResult {
    pub alloc: std.mem.Allocator,
    pub items: []*const JsValue,

    pub static fn empty(alloc: std.mem.Allocator): SortResult {
        return SortResult {
            alloc: alloc,
            items: &.{},
        };
    }

    pub fn deinit(*_) {
        if (_.items.len > 0) {
            unsafe { _.alloc.free(_.items); }
        }
    }

    pub fn len(): usize {
        return _.items.len;
    }

    pub fn get(idx: usize): (*const JsValue)? {
        if (idx >= _.items.len) return null;
        return _.items[idx];
    }

    pub fn slice(): []const *const JsValue {
        return _.items;
    }
}

/// Convert a primitive `JsValue` to its JavaScript numeric coercion for relational `<` / `>` comparisons.
fn toNumericForCompare(v: *const JsValue): f64? {
    switch (v.*) {
        .int_val => |i| return @floatFromInt(i),
        .num_val => |n| return n,
        .bool_val => |b| return if (b) 1.0 else 0.0,
        .date_ms => |ms| return ms,
        .null_val => return 0.0,
        .str_val => |s| {
            const trimmed = std.mem.trim(u8, s, " \t\n\r");
            if (trimmed.len == 0) return 0.0;
            return std.fmt.parseFloat(f64, trimmed) catch null;
        },
        else => return null,
    }
}

/// Determine whether a `JsValue` is reflexive (`value === value`, false only for `NaN` / `Invalid Date`).
fn isReflexive(v: *const JsValue): bool {
    switch (v.*) {
        .num_val => |n| return !std.math.isNan(n),
        .date_ms => |ms| return !std.math.isNan(ms),
        else => return true,
    }
}

/// Determine JavaScript relational comparison (`value > other` and `value < other`) for non-null, non-undefined, non-symbol values.
/// Returns: -1 if `value < other`, 1 if `value > other`, 0 if neither.
fn jsRelationalCompare(value: *const JsValue, other: *const JsValue): i32 {
    // Both strings -> lexicographical UTF-8 / code-unit comparison
    if (value.* == .str_val && other.* == .str_val) {
        const a = value.str_val;
        const b = other.str_val;
        const ord = std.mem.order(u8, a, b);
        if (ord == .lt) return -1;
        if (ord == .gt) return 1;
        return 0;
    }
    // Numeric comparison (numbers, ints, bools, dates, numeric strings)
    const a_num_opt = toNumericForCompare(value);
    const b_num_opt = toNumericForCompare(other);
    if (a_num := a_num_opt) {
        if (b_num := b_num_opt) {
            if (std.math.isNan(a_num) || std.math.isNan(b_num)) return 0;
            if (a_num > b_num) return 1;
            if (a_num < b_num) return -1;
            return 0;
        }
    }
    // Fallback: string comparison if either is a string
    if (value.* == .str_val || other.* == .str_val) {
        const a_str = if (value.* == .str_val) value.str_val else "";
        const b_str = if (other.* == .str_val) other.str_val else "";
        if (a_str.len > 0 && b_str.len > 0) {
            const ord = std.mem.order(u8, a_str, b_str);
            if (ord == .lt) return -1;
            if (ord == .gt) return 1;
        }
    }
    return 0;
}

/// Compares two `JsValue`s to sort them in ascending order (`compareAscending`).
/// Faithful 1:1 port of lodash `compareAscending`:
///   normal values (ascending) < Symbols < null < undefined < NaN
pub fn compareAscending(value: *const JsValue, other: *const JsValue): i32 {
    if (!eq(value, other)) {
        const val_is_defined = !value.isUndefined();
        const val_is_null = value.isNull();
        const val_is_reflexive = isReflexive(value);
        const val_is_symbol = isSymbol(value);

        const oth_is_defined = !other.isUndefined();
        const oth_is_null = other.isNull();
        const oth_is_reflexive = isReflexive(other);
        const oth_is_symbol = isSymbol(other);

        const rel = if (!val_is_null && !oth_is_null && val_is_defined && oth_is_defined && !val_is_symbol && !oth_is_symbol)
            jsRelationalCompare(value, other)
        else
            0;

        if ((!oth_is_null && !oth_is_symbol && !val_is_symbol && rel > 0) ||
            (val_is_symbol && oth_is_defined && oth_is_reflexive && !oth_is_null && !oth_is_symbol) ||
            (val_is_null && oth_is_defined && oth_is_reflexive) ||
            (!val_is_defined && oth_is_reflexive) ||
            !val_is_reflexive) {
            return 1;
        }
        if ((!val_is_null && !val_is_symbol && !oth_is_symbol && rel < 0) ||
            (oth_is_symbol && val_is_defined && val_is_reflexive && !val_is_null && !val_is_symbol) ||
            (oth_is_null && val_is_defined && val_is_reflexive) ||
            (!oth_is_defined && val_is_reflexive) ||
            !oth_is_reflexive) {
            return -1;
        }
    }
    return 0;
}

/// Used by `orderBy` / `sortBy` to compare multiple criteria of two `SortEntry` items
/// and stable-sort them via original index tie-breaking (`compareMultiple`).
pub fn compareMultiple(object: *const SortEntry, other: *const SortEntry, orders: []const SortOrder): i32 {
    const length = object.criteria.len;
    const orders_len = orders.len;
    let i: usize = 0;
    while (i < length) : (i += 1) {
        const result = compareAscending(&object.criteria[i], &other.criteria[i]);
        if (result != 0) {
            if (i >= orders_len) {
                return result;
            }
            const dir: i32 = if (orders[i] == .desc) -1 else 1;
            return result * dir;
        }
    }
    // Stable sort tie-breaker by original collection index.
    if (object.index < other.index) return -1;
    if (object.index > other.index) return 1;
    return 0;
}

/// Context struct for Zig's `std.sort.pdq` / `std.sort.insertion` comparator.
struct OrderSortCtx {
    orders: []const SortOrder,
}

fn entryLessThan(ctx: OrderSortCtx, a: SortEntry, b: SortEntry): bool {
    return compareMultiple(&a, &b, ctx.orders) < 0;
}

/// Base implementation of `sortBy` which sorts `entries` in-place using `orders`
/// and extracts the sorted `*const JsValue` slice (`baseSortBy`).
pub fn baseSortBy(
    alloc: std.mem.Allocator,
    entries: []SortEntry,
    orders: []const SortOrder,
): !SortResult {
    if (entries.len == 0) {
        return SortResult.empty(alloc);
    }
    const ctx = OrderSortCtx { orders: orders };
    std.sort.pdq(SortEntry, entries, ctx, entryLessThan);

    let out = try unsafe { alloc.alloc(*const JsValue, entries.len) };
    for (i of 0..entries.len) {
        out[i] = entries[i].value;
    }
    return SortResult {
        alloc: alloc,
        items: out,
    };
}

/// Collect elements of any `JsValue` collection (array, arguments, plain object, set, map)
/// into a flat slice for `baseMap` / `baseOrderBy`.
pub fn collectValues(alloc: std.mem.Allocator, collection: *const JsValue): ![]*const JsValue {
    let list = std.ArrayListUnmanaged(*const JsValue).empty;
    errdefer list.deinit(alloc);
    switch (collection.*) {
        .array_val => |arr| {
            try list.appendSlice(alloc, arr);
        },
        .args_val => |arr| {
            try list.appendSlice(alloc, arr);
        },
        .object_val => |obj| {
            for (p of obj.props) {
                if (!p.enumerable || p.is_symbol) continue;
                try list.append(alloc, p.val);
            }
        },
        .set_val => |items| {
            try list.appendSlice(alloc, items);
        },
        .map_val => |entries| {
            for (e of entries) {
                try list.append(alloc, e.val);
            }
        },
        else => {},
    }
    return try list.toOwnedSlice(alloc);
}

/// The base implementation of `_.orderBy` without param guards (`baseOrderBy`).
pub fn baseOrderBy(
    alloc: std.mem.Allocator,
    collection: *const JsValue,
    iteratees: []const SortIteratee,
    orders: []const SortOrder,
): !SortResult {
    if (collection.isNull() || collection.isUndefined()) {
        return SortResult.empty(alloc);
    }
    const raw_values = try collectValues(alloc, collection);
    defer { unsafe { alloc.free(raw_values); } }

    if (raw_values.len == 0) {
        return SortResult.empty(alloc);
    }

    const default_iters: []const SortIteratee = [SortIteratee.id()];
    const effective_iters: []const SortIteratee = if (iteratees.len > 0) iteratees else default_iters;

    let entries = try unsafe { alloc.alloc(SortEntry, raw_values.len) };
    let initialized: usize = 0;
    defer {
        for (k of 0..initialized) {
            unsafe { alloc.free(entries[k].criteria); }
        }
        unsafe { alloc.free(entries); }
    }

    for (idx of 0..raw_values.len) {
        const val = raw_values[idx];
        let crit = try unsafe { alloc.alloc(JsValue, effective_iters.len) };
        for (j of 0..effective_iters.len) {
            crit[j] = try evalSortIteratee(alloc, effective_iters[j], val);
        }
        entries[idx] = SortEntry {
            criteria: crit,
            index: @intCast(idx),
            value: val,
        };
        initialized += 1;
    }

    return try baseSortBy(alloc, entries, orders);
}

/// Primary `_.sortBy(collection, iteratees)` entry point (1:1 port of npm/lodash.sortby@4.7.0).
/// Creates an array of elements sorted in ascending order by the results of running each
/// element in `collection` through each iteratee. Performs a stable sort.
pub fn sortBy(
    alloc: std.mem.Allocator,
    collection: *const JsValue,
    iteratees: []const SortIteratee,
): !SortResult {
    const no_orders: []const SortOrder = [];
    return try baseOrderBy(alloc, collection, iteratees, no_orders);
}

/// Public `_.orderBy(collection, iteratees, orders)` supporting explicit `"asc"` / `"desc"` per iteratee.
pub fn orderBy(
    alloc: std.mem.Allocator,
    collection: *const JsValue,
    iteratees: []const SortIteratee,
    orders: []const SortOrder,
): !SortResult {
    return try baseOrderBy(alloc, collection, iteratees, orders);
}

/// Convenience wrapper: sort collection by identity (natural ascending order).
pub fn sortByIdentity(alloc: std.mem.Allocator, collection: *const JsValue): !SortResult {
    const iters: []const SortIteratee = [SortIteratee.id()];
    return try sortBy(alloc, collection, iters);
}

/// Convenience wrapper: sort collection by a custom callback function.
pub fn sortByFn(alloc: std.mem.Allocator, collection: *const JsValue, f: SortKeyFn): !SortResult {
    const iters: []const SortIteratee = [SortIteratee.fromFn(f)];
    return try sortBy(alloc, collection, iters);
}

/// Convenience wrapper: sort collection by a single property name or deep path (e.g. `"age"`, `"user.name"`).
pub fn sortByProp(alloc: std.mem.Allocator, collection: *const JsValue, path: []const u8): !SortResult {
    const iters: []const SortIteratee = [SortIteratee.fromProp(path)];
    return try sortBy(alloc, collection, iters);
}

/// Convenience wrapper: sort collection by multiple property paths in order (e.g. `["user", "age"]`).
pub fn sortByProps(alloc: std.mem.Allocator, collection: *const JsValue, paths: []const []const u8): !SortResult {
    let iters = try unsafe { alloc.alloc(SortIteratee, paths.len) };
    defer { unsafe { alloc.free(iters); } }
    for (i of 0..paths.len) {
        iters[i] = SortIteratee.fromProp(paths[i]);
    }
    return try sortBy(alloc, collection, iters);
}

/// Convenience wrapper: sort collection by partial object match (`_.matches`).
pub fn sortByMatches(alloc: std.mem.Allocator, collection: *const JsValue, source: *const JsValue): !SortResult {
    const iters: []const SortIteratee = [SortIteratee.fromMatches(source)];
    return try sortBy(alloc, collection, iters);
}

/// Convenience wrapper: sort collection by `[path, srcValue]` match (`_.matchesProperty`).
pub fn sortByMatchesProperty(
    alloc: std.mem.Allocator,
    collection: *const JsValue,
    path: []const u8,
    src_val: *const JsValue,
): !SortResult {
    const iters: []const SortIteratee = [SortIteratee.fromMatchesProp(path, src_val)];
    return try sortBy(alloc, collection, iters);
}

/// Convenience wrapper: `baseTimes(n, iteratee)` — invokes callback `n` times returning `[]JsValue`.
pub type TimesCallbackFn = fn(usize): JsValue;

pub fn baseTimes(alloc: std.mem.Allocator, n: usize, f: TimesCallbackFn): ![]JsValue {
    let out = try unsafe { alloc.alloc(JsValue, n) };
    for (i of 0..n) {
        out[i] = f(i);
    }
    return out;
}

/// Arena helper for building `JsValue` collections in callers and tests.
pub struct SortArena {
    pub arena: std.heap.ArenaAllocator,

    pub static fn init(child_allocator: std.mem.Allocator): SortArena {
        return SortArena { arena: std.heap.ArenaAllocator.init(child_allocator) };
    }

    pub fn deinit(*_) {
        _.arena.deinit();
    }

    pub fn allocValue(*_, val: JsValue): !*JsValue {
        let ptr = try _.arena.allocator().create(JsValue);
        ptr.* = val;
        return ptr;
    }

    pub fn undef(*_): !*JsValue { return try _.allocValue(JsValue.undef()); }
    pub fn nullVal(*_): !*JsValue { return try _.allocValue(JsValue.nullVal()); }
    pub fn boolean(*_, b: bool): !*JsValue { return try _.allocValue(JsValue.fromBool(b)); }
    pub fn number(*_, n: f64): !*JsValue { return try _.allocValue(JsValue.fromNum(n)); }
    pub fn intVal(*_, n: i64): !*JsValue { return try _.allocValue(JsValue.fromInt(n)); }
    pub fn str(*_, s: []const u8): !*JsValue { return try _.allocValue(JsValue.fromStr(s)); }
    pub fn symbol(*_, id: u64): !*JsValue { return try _.allocValue(JsValue.fromSym(id)); }
    pub fn date(*_, ms: f64): !*JsValue { return try _.allocValue(JsValue.fromDate(ms)); }
    pub fn regexp(*_, source: []const u8, flags: []const u8): !*JsValue {
        return try _.allocValue(JsValue.fromRegExp(source, flags));
    }
    pub fn errObj(*_, name: []const u8, msg: []const u8): !*JsValue {
        return try _.allocValue(JsValue.fromErr(name, msg));
    }

    pub fn array(*_, items: []const *const JsValue): !*JsValue {
        let copy = try _.arena.allocator().alloc(*const JsValue, items.len);
        for (i of 0..items.len) copy[i] = items[i];
        return try _.allocValue(JsValue.fromArray(copy));
    }

    pub fn object(*_, props: []const JsProp): !*JsValue {
        let copy = try _.arena.allocator().alloc(JsProp, props.len);
        for (i of 0..props.len) copy[i] = props[i];
        return try _.allocValue(JsValue.fromObject(JsObject.plain(copy)));
    }

    pub fn map(*_, entries: []const JsMapEntry): !*JsValue {
        let copy = try _.arena.allocator().alloc(JsMapEntry, entries.len);
        for (i of 0..entries.len) copy[i] = entries[i];
        return try _.allocValue(JsValue.fromMap(copy));
    }

    pub fn set(*_, items: []const *const JsValue): !*JsValue {
        let copy = try _.arena.allocator().alloc(*const JsValue, items.len);
        for (i of 0..items.len) copy[i] = items[i];
        return try _.allocValue(JsValue.fromSet(copy));
    }

    pub fn typedArray(*_, tag: JsTag, bytes: []const u8): !*JsValue {
        return try _.allocValue(JsValue.fromTypedArray(JsTypedArray.init(tag, bytes)));
    }
}
