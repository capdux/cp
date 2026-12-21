// lodash.groupby deep structural equality and partial object matching (baseIsEqual, baseIsMatch, getMatchData)
const std = @import("std");
import {
    COMPARE_PARTIAL_FLAG,
    COMPARE_UNORDERED_FLAG,
    JsTag,
    JsProp,
    JsMapEntry,
    JsObject,
    JsValue,
    baseGetTag,
    isObjectLike,
    isStrictComparable,
    eq,
    ptrKey,
} from "./types.cp";
import { IndexSetCache, Stack } from "./cache.cp";

pub struct MatchItem {
    pub key: []const u8,
    pub val: *const JsValue,
    pub strict_comparable: bool,
}

/// Extract `[key, value, isStrictComparable]` tuples from a matcher source object (`getMatchData`).
pub fn getMatchData(alloc: std.mem.Allocator, obj: JsObject): ![]MatchItem {
    let list = std.ArrayListUnmanaged(MatchItem).empty;
    errdefer list.deinit(alloc);
    for (p of obj.props) {
        if (!p.enumerable || p.is_symbol) continue;
        try list.append(alloc, MatchItem {
            key: p.key,
            val: p.val,
            strict_comparable: isStrictComparable(p.val),
        });
    }
    return try list.toOwnedSlice(alloc);
}

/// Strict-comparable single-property match (`matchesStrictComparable`).
pub fn matchesStrictComparable(obj: *const JsValue, key: []const u8, src_val: *const JsValue): bool {
    switch (obj.*) {
        .object_val => |o| {
            if (p := o.findProp(key)) {
                return eq(p.val, src_val);
            }
            return false;
        },
        else => return false,
    }
}

/// Deep structural equality (`baseIsEqual`) with a fresh local cycle-tracking stack.
pub fn baseIsEqualRoot(
    alloc: std.mem.Allocator,
    value: *const JsValue,
    other: *const JsValue,
    bitmask: u8,
): !bool {
    let local_stack = Stack.init(alloc);
    defer local_stack.deinit();
    return try baseIsEqual(alloc, value, other, bitmask, &local_stack);
}

/// Deep structural equality (`baseIsEqual`) supporting cycles, partial mode, and unordered mode.
pub fn baseIsEqual(
    alloc: std.mem.Allocator,
    value: *const JsValue,
    other: *const JsValue,
    bitmask: u8,
    stack: *Stack,
): !bool {
    if (eq(value, other)) return true;
    if (!isObjectLike(value) || !isObjectLike(other)) {
        return value.isNaN() && other.isNaN();
    }
    return try baseIsEqualDeep(alloc, value, other, bitmask, stack);
}

pub fn baseIsEqualDeep(
    alloc: std.mem.Allocator,
    object: *const JsValue,
    other: *const JsValue,
    bitmask: u8,
    stack: *Stack,
): !bool {

    const obj_tag = baseGetTag(object);
    const oth_tag = baseGetTag(other);
    const obj_is_arr = (obj_tag == .array_tag);
    const oth_is_arr = (oth_tag == .array_tag);

    let eff_obj_tag = obj_tag;
    let eff_oth_tag = oth_tag;
    if (eff_obj_tag == .args_tag) eff_obj_tag = .object_tag;
    if (eff_oth_tag == .args_tag) eff_oth_tag = .object_tag;

    const obj_is_obj = (eff_obj_tag == .object_tag);
    const oth_is_obj = (eff_oth_tag == .object_tag);
    const is_same_tag = (eff_obj_tag == eff_oth_tag);

    if (obj_is_arr && oth_is_arr) {
        return try equalArrays(alloc, object, other, bitmask, stack);
    }

    if (is_same_tag && !obj_is_obj) {
        return try equalByTag(alloc, object, other, eff_obj_tag, bitmask, stack);
    }

    if (!is_same_tag) return false;
    return try equalObjects(alloc, object, other, bitmask, stack);
}

pub fn equalArrays(
    alloc: std.mem.Allocator,
    arr_val: *const JsValue,
    oth_val: *const JsValue,
    bitmask: u8,
    stack: *Stack,
): !bool {
    const array = switch (arr_val.*) {
        .array_val => |a| a,
        .args_val => |a| a,
        else => return false,
    };
    const other = switch (oth_val.*) {
        .array_val => |a| a,
        .args_val => |a| a,
        else => return false,
    };
    const is_partial = (bitmask & COMPARE_PARTIAL_FLAG) != 0;
    const is_unordered = (bitmask & COMPARE_UNORDERED_FLAG) != 0;

    if (array.len != other.len && !(is_partial && other.len > array.len)) {
        return false;
    }
    if (stacked := stack.get(arr_val)) {
        if (stacked_oth := stack.get(oth_val)) {
            return stacked == ptrKey(oth_val) && stacked_oth == ptrKey(arr_val);
        }
    }
    try stack.set(arr_val, oth_val);
    try stack.set(oth_val, arr_val);
    defer {
        * = stack.delete(arr_val);
        * = stack.delete(oth_val);
    }

    let seen = IndexSetCache.init(alloc);
    defer seen.deinit();

    for (i of 0..array.len) {
        const a_item = array[i];
        const b_item = other[i];
        if (eq(a_item, b_item)) continue;
        if (is_unordered || is_partial) {
            let matched = false;
            for (j of 0..other.len) {
                const uj: usize = j as usize;
                if (seen.has(uj)) continue;
                if (try baseIsEqual(alloc, a_item, other[uj], bitmask, stack)) {
                    try seen.add(uj);
                    matched = true;
                    break;
                }
            }
            if (!matched) return false;
        } else {
            if (!try baseIsEqual(alloc, a_item, b_item, bitmask, stack)) return false;
        }
    }
    return true;
}

pub fn equalByTag(
    alloc: std.mem.Allocator,
    object: *const JsValue,
    other: *const JsValue,
    tag: JsTag,
    bitmask: u8,
    stack: *Stack,
): !bool {
    switch (tag) {
        .date_tag => {
            const a = switch (object.*) { .date_ms => |d| d, else => return false };
            const b = switch (other.*) { .date_ms => |d| d, else => return false };
            if (std.math.isNan(a) && std.math.isNan(b)) return true;
            return a == b;
        },
        .regexp_tag => {
            const a = switch (object.*) { .regexp_val => |r| r, else => return false };
            const b = switch (other.*) { .regexp_val => |r| r, else => return false };
            return a.eql(b);
        },
        .error_tag => {
            const a = switch (object.*) { .err_val => |e| e, else => return false };
            const b = switch (other.*) { .err_val => |e| e, else => return false };
            return a.eql(b);
        },
        .map_tag => {
            const ma = switch (object.*) { .map_val => |m| m, else => return false };
            const mb = switch (other.*) { .map_val => |m| m, else => return false };
            const is_partial = (bitmask & COMPARE_PARTIAL_FLAG) != 0;
            if (ma.len != mb.len && !is_partial) return false;
            if (stacked := stack.get(object)) {
                return stacked == ptrKey(other);
            }
            try stack.set(object, other);
            defer { * = stack.delete(object); }
            let seen = IndexSetCache.init(alloc);
            defer seen.deinit();
            for (ea of ma) {
                let matched = false;
                for (j of 0..mb.len) {
                    const uj: usize = j as usize;
                    if (seen.has(uj)) continue;
                    const k_eq = try baseIsEqual(alloc, ea.key, mb[uj].key, bitmask | COMPARE_UNORDERED_FLAG, stack);
                    if (k_eq) {
                        const v_eq = try baseIsEqual(alloc, ea.val, mb[uj].val, bitmask | COMPARE_UNORDERED_FLAG, stack);
                        if (v_eq) {
                            try seen.add(uj);
                            matched = true;
                            break;
                        }
                    }
                }
                if (!matched) return false;
            }
            return true;
        },
        .set_tag => {
            const sa = switch (object.*) { .set_val => |s| s, else => return false };
            const sb = switch (other.*) { .set_val => |s| s, else => return false };
            const is_partial = (bitmask & COMPARE_PARTIAL_FLAG) != 0;
            if (sa.len != sb.len && !is_partial) return false;
            if (stacked := stack.get(object)) {
                return stacked == ptrKey(other);
            }
            try stack.set(object, other);
            defer { * = stack.delete(object); }
            let seen = IndexSetCache.init(alloc);
            defer seen.deinit();
            for (va of sa) {
                let matched = false;
                for (j of 0..sb.len) {
                    const uj: usize = j as usize;
                    if (seen.has(uj)) continue;
                    if (try baseIsEqual(alloc, va, sb[uj], bitmask | COMPARE_UNORDERED_FLAG, stack)) {
                        try seen.add(uj);
                        matched = true;
                        break;
                    }
                }
                if (!matched) return false;
            }
            return true;
        },
        .uint8_tag => {
            switch (object.*) {
                .buffer_val => |ba| switch (other.*) {
                    .buffer_val => |bb| return std.mem.eql(u8, ba, bb),
                    else => return false,
                },
                .typed_array_val => |ta| switch (other.*) {
                    .typed_array_val => |tb| return ta.eql(tb),
                    else => return false,
                },
                else => return false,
            }
        },
        else => {
            switch (object.*) {
                .typed_array_val => |ta| switch (other.*) {
                    .typed_array_val => |tb| return ta.eql(tb),
                    else => return false,
                },
                else => return eq(object, other),
            }
        },
    }
}

pub fn equalObjects(
    alloc: std.mem.Allocator,
    obj_val: *const JsValue,
    oth_val: *const JsValue,
    bitmask: u8,
    stack: *Stack,
): !bool {
    const oa = switch (obj_val.*) { .object_val => |o| o, else => return false };
    const ob = switch (oth_val.*) { .object_val => |o| o, else => return false };
    const is_partial = (bitmask & COMPARE_PARTIAL_FLAG) != 0;

    if (!is_partial && oa.enumerableCount() != ob.enumerableCount()) {
        return false;
    }
    if (stacked := stack.get(obj_val)) {
        if (stacked_oth := stack.get(oth_val)) {
            return stacked == ptrKey(oth_val) && stacked_oth == ptrKey(obj_val);
        }
    }
    try stack.set(obj_val, oth_val);
    try stack.set(oth_val, obj_val);
    defer {
        * = stack.delete(obj_val);
        * = stack.delete(oth_val);
    }

    for (pa of oa.props) {
        if (!pa.enumerable) continue;
        const pb_opt: JsProp? = if (pa.is_symbol) ob.findSymbol(pa.symbol_id) else ob.findProp(pa.key);
        const pb = pb_opt orelse return false;
        if (!pb.enumerable) return false;
        if (!try baseIsEqual(alloc, pa.val, pb.val, bitmask, stack)) return false;
    }

    if (!is_partial && oa.ctor_id != ob.ctor_id) {
        return false;
    }
    return true;
}

/// Partial deep match of `object` against `match_data` (`baseIsMatch`).
pub fn baseIsMatch(
    alloc: std.mem.Allocator,
    object: *const JsValue,
    match_data: []const MatchItem,
): !bool {
    if (match_data.len == 0) return true;
    const obj = switch (object.*) {
        .object_val => |o| o,
        else => return false,
    };

    // Pass 1: fast strict-comparable checks
    for (item of match_data) {
        const prop = obj.findProp(item.key) orelse return false;
        if (item.strict_comparable) {
            if (!eq(item.val, prop.val)) return false;
        }
    }

    // Pass 2: deep structural checks for non-strict values
    let stack = Stack.init(alloc);
    defer stack.deinit();
    for (item of match_data) {
        if (item.strict_comparable) continue;
        const prop = obj.findProp(item.key) orelse return false;
        if (!try baseIsEqual(alloc, item.val, prop.val, COMPARE_PARTIAL_FLAG | COMPARE_UNORDERED_FLAG, &stack)) {
            return false;
        }
    }
    return true;
}

/// Full `baseMatches(source)` check against a candidate `object`.
pub fn matchesObject(alloc: std.mem.Allocator, object: *const JsValue, source: *const JsValue): !bool {
    const src_obj = switch (source.*) {
        .object_val => |o| o,
        else => return eq(object, source),
    };
    const data = try getMatchData(alloc, src_obj);
    defer { unsafe { alloc.free(data); } }
    if (data.len == 1 && data[0].strict_comparable) {
        return matchesStrictComparable(object, data[0].key, data[0].val);
    }
    return try baseIsMatch(alloc, object, data);
}
