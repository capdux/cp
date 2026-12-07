// lodash.isequal deep comparison engines: equalArrays, equalByTag, equalObjects, baseIsEqualDeep
const std = @import("std");
import {
    COMPARE_PARTIAL_FLAG,
    COMPARE_UNORDERED_FLAG,
    EqualError,
    JsTag,
    JsProp,
    JsMapEntry,
    JsObject,
    JsValue,
    baseGetTag,
    isObjectLike,
    isTypedArrayTag,
    eq,
} from "./types.cp";
import {
    IndexSetCache,
    Stack,
} from "./cache.cp";

pub enum CustomizerResult {
    undecided,
    equal,
    not_equal,
}

pub const OptStr = ([]const u8)?;
pub const OptUsize = usize?;
pub const CustomizerFn = *const fn (obj_val: *const JsValue, oth_val: *const JsValue, key_name: OptStr, index: OptUsize) CustomizerResult;

fn invokeCustomizer(
    customizer: CustomizerFn?,
    a: *const JsValue,
    b: *const JsValue,
    key_name: ([]const u8)?,
    index: usize?,
): CustomizerResult {
    if (cust := customizer) {
        return cust(a, b, key_name, index);
    }
    return .undecided;
}

/// Checks if two object pointers are already stacked as a cyclic pair.
/// Returns: 1 = confirmed cyclic match, 0 = cyclic mismatch, -1 = not yet stacked.
fn checkCyclicStack(stack: *const Stack, a: *const JsValue, b: *const JsValue, is_partial: bool): i8 {
    const stacked_a = stack.get(a);
    const stacked_b = stack.get(b);
    if (sa := stacked_a) {
        if (sb := stacked_b) {
            return if (sa == b && sb == a) 1 else 0;
        }
        return if (sa == b) 1 else 0;
    }
    if (sb := stacked_b) {
        if (is_partial) return if (sb == a) 1 else 0;
        return 0;
    }
    return -1;
}

/// Specialized version of `baseIsEqualDeep` for arrays (supporting partial & unordered flags).
pub fn equalArrays(
    alloc: std.mem.Allocator,
    arr_val: *const JsValue,
    oth_val: *const JsValue,
    array: []const *const JsValue,
    other: []const *const JsValue,
    bitmask: u8,
    customizer: CustomizerFn?,
    stack: *Stack,
): EqualError!bool {
    const is_partial = (bitmask & COMPARE_PARTIAL_FLAG) != 0;
    const arr_length = array.len;
    const oth_length = other.len;

    if (arr_length != oth_length && !(is_partial && oth_length > arr_length)) {
        return false;
    }

    const cyclic = checkCyclicStack(stack, arr_val, oth_val, is_partial);
    if (cyclic == 1) return true;
    if (cyclic == 0) return false;

    const is_unordered = (bitmask & COMPARE_UNORDERED_FLAG) != 0;
    let seen = IndexSetCache.init(alloc);
    defer seen.deinit();

    try stack.set(arr_val, oth_val);
    try stack.set(oth_val, arr_val);

    let result = true;
    for (index of 0..arr_length) {
        const a_item = array[index];
        const o_item = other[index];

        let compared = CustomizerResult.undecided;
        if (customizer != null) {
            compared = if (is_partial)
                invokeCustomizer(customizer, o_item, a_item, null, index)
            else
                invokeCustomizer(customizer, a_item, o_item, null, index);
        }

        if (compared != .undecided) {
            if (compared == .equal) continue;
            result = false;
            break;
        }

        if (is_unordered) {
            let matched = false;
            for (oth_idx of 0..oth_length) {
                if (seen.has(oth_idx)) continue;
                const cand = other[oth_idx];
                if (a_item == cand || try baseIsEqual(alloc, a_item, cand, bitmask, customizer, stack)) {
                    try seen.add(oth_idx);
                    matched = true;
                    break;
                }
            }
            if (!matched) {
                result = false;
                break;
            }
        } else {
            if (a_item != o_item && !(try baseIsEqual(alloc, a_item, o_item, bitmask, customizer, stack))) {
                result = false;
                break;
            }
        }
    }

    * = stack.delete(arr_val);
    * = stack.delete(oth_val);
    return result;
}

/// Specialized unordered Map comparison matching lodash's `equalByTag` for `[object Map]`.
fn equalMaps(
    alloc: std.mem.Allocator,
    obj_val: *const JsValue,
    oth_val: *const JsValue,
    entries_a: []const JsMapEntry,
    entries_b: []const JsMapEntry,
    bitmask: u8,
    customizer: CustomizerFn?,
    stack: *Stack,
): EqualError!bool {
    const is_partial = (bitmask & COMPARE_PARTIAL_FLAG) != 0;
    if (entries_a.len != entries_b.len && !is_partial) {
        return false;
    }
    if (is_partial && entries_b.len < entries_a.len) {
        return false;
    }

    const cyclic = checkCyclicStack(stack, obj_val, oth_val, is_partial);
    if (cyclic == 1) return true;
    if (cyclic == 0) return false;

    try stack.set(obj_val, oth_val);
    try stack.set(oth_val, obj_val);

    let seen = IndexSetCache.init(alloc);
    defer seen.deinit();

    const child_mask = bitmask | COMPARE_UNORDERED_FLAG;
    let result = true;

    for (ea of entries_a) {
        let matched = false;
        for (j of 0..entries_b.len) {
            if (seen.has(j)) continue;
            const eb = entries_b[j];
            const key_eq = try baseIsEqual(alloc, ea.key, eb.key, child_mask, customizer, stack);
            if (!key_eq) continue;
            const val_eq = try baseIsEqual(alloc, ea.val, eb.val, bitmask, customizer, stack);
            if (val_eq) {
                try seen.add(j);
                matched = true;
                break;
            }
        }
        if (!matched) {
            result = false;
            break;
        }
    }

    * = stack.delete(obj_val);
    * = stack.delete(oth_val);
    return result;
}

/// Specialized unordered Set comparison matching lodash's `equalByTag` for `[object Set]`.
fn equalSets(
    alloc: std.mem.Allocator,
    obj_val: *const JsValue,
    oth_val: *const JsValue,
    items_a: []const *const JsValue,
    items_b: []const *const JsValue,
    bitmask: u8,
    customizer: CustomizerFn?,
    stack: *Stack,
): EqualError!bool {
    const is_partial = (bitmask & COMPARE_PARTIAL_FLAG) != 0;
    if (items_a.len != items_b.len && !is_partial) {
        return false;
    }
    return equalArrays(alloc, obj_val, oth_val, items_a, items_b, bitmask | COMPARE_UNORDERED_FLAG, customizer, stack);
}

/// Specialized version of `baseIsEqualDeep` for comparing objects of the same `toStringTag`.
pub fn equalByTag(
    alloc: std.mem.Allocator,
    object: *const JsValue,
    other: *const JsValue,
    tag: JsTag,
    bitmask: u8,
    customizer: CustomizerFn?,
    stack: *Stack,
): EqualError!bool {
    switch (tag) {
        .bool_tag => {
            return switch (object.*) {
                .bool_val => |a| switch (other.*) { .bool_val => |b| a == b, else => false },
                else => false,
            };
        },
        .date_tag => {
            return switch (object.*) {
                .date_ms => |a| switch (other.*) {
                    .date_ms => |b| (std.math.isNan(a) && std.math.isNan(b)) || a == b,
                    else => false,
                },
                else => false,
            };
        },
        .number_tag => {
            return eq(object, other);
        },
        .string_tag => {
            return switch (object.*) {
                .str_val => |a| switch (other.*) { .str_val => |b| std.mem.eql(u8, a, b), else => false },
                else => false,
            };
        },
        .symbol_tag => {
            return switch (object.*) {
                .sym_val => |a| switch (other.*) { .sym_val => |b| a == b, else => false },
                else => false,
            };
        },
        .regexp_tag => {
            return switch (object.*) {
                .regexp_val => |a| switch (other.*) { .regexp_val => |b| a.eql(b), else => false },
                else => false,
            };
        },
        .error_tag => {
            return switch (object.*) {
                .err_val => |a| switch (other.*) { .err_val => |b| a.eql(b), else => false },
                else => false,
            };
        },
        .map_tag => {
            return switch (object.*) {
                .map_val => |ma| switch (other.*) {
                    .map_val => |mb| equalMaps(alloc, object, other, ma, mb, bitmask, customizer, stack),
                    else => false,
                },
                else => false,
            };
        },
        .set_tag => {
            return switch (object.*) {
                .set_val => |sa| switch (other.*) {
                    .set_val => |sb| equalSets(alloc, object, other, sa, sb, bitmask, customizer, stack),
                    else => false,
                },
                else => false,
            };
        },
        .array_buffer_tag, .data_view_tag => {
            return switch (object.*) {
                .typed_array_val => |a| switch (other.*) { .typed_array_val => |b| a.eql(b), else => false },
                .buffer_val => |a| switch (other.*) { .buffer_val => |b| std.mem.eql(u8, a, b), else => false },
                else => false,
            };
        },
        else => {
            if (isTypedArrayTag(tag)) {
                return switch (object.*) {
                    .buffer_val => |a| switch (other.*) {
                        .buffer_val => |b| std.mem.eql(u8, a, b),
                        .typed_array_val => |b| std.mem.eql(u8, a, b.activeSlice()),
                        else => false,
                    },
                    .typed_array_val => |a| switch (other.*) {
                        .typed_array_val => |b| a.eql(b),
                        .buffer_val => |b| std.mem.eql(u8, a.activeSlice(), b),
                        else => false,
                    },
                    else => false,
                };
            }
            return false;
        },
    }
}

/// Specialized version of `baseIsEqualDeep` for plain & constructed objects,
/// including own enumerable string keys, own symbol keys, constructor check, and cyclic stack.
pub fn equalObjects(
    alloc: std.mem.Allocator,
    obj_val: *const JsValue,
    oth_val: *const JsValue,
    obj: JsObject,
    other: JsObject,
    bitmask: u8,
    customizer: CustomizerFn?,
    stack: *Stack,
): EqualError!bool {
    const is_partial = (bitmask & COMPARE_PARTIAL_FLAG) != 0;
    const obj_len = obj.enumerableCount();
    const oth_len = other.enumerableCount();

    if (obj_len != oth_len && !is_partial) {
        return false;
    }

    const cyclic = checkCyclicStack(stack, obj_val, oth_val, is_partial);
    if (cyclic == 1) return true;
    if (cyclic == 0) return false;

    // Fast key-presence check before recursing into property values
    for (p of obj.props) {
        if (!p.enumerable) continue;
        if (p.is_symbol) {
            const found = other.findSymbol(p.symbol_id);
            if (found == null || !found.?.enumerable) return false;
        } else {
            const found = other.findProp(p.key);
            if (found == null || !found.?.enumerable) return false;
        }
    }

    try stack.set(obj_val, oth_val);
    try stack.set(oth_val, obj_val);

    let result = true;
    let skip_ctor = is_partial;

    for (p of obj.props) {
        if (!p.enumerable) continue;
        const other_prop = if (p.is_symbol) other.findSymbol(p.symbol_id) else other.findProp(p.key);
        if (other_prop == null) {
            result = false;
            break;
        }
        const op = other_prop.?;

        const key_name: ([]const u8)? = if (p.is_symbol) null else p.key;
        let compared = CustomizerResult.undecided;
        if (customizer != null) {
            compared = if (is_partial)
                invokeCustomizer(customizer, op.val, p.val, key_name, null)
            else
                invokeCustomizer(customizer, p.val, op.val, key_name, null);
        }

        if (compared == .not_equal) {
            result = false;
            break;
        }
        if (compared == .undecided) {
            const child_eq = try baseIsEqual(alloc, p.val, op.val, bitmask, customizer, stack);
            if (!child_eq) {
                result = false;
                break;
            }
        }
        if (!skip_ctor && !p.is_symbol && std.mem.eql(u8, p.key, "constructor")) {
            skip_ctor = true;
        }
    }

    if (result && !skip_ctor) {
        if (obj.ctor_id != other.ctor_id) {
            if (!obj.is_plain || !other.is_plain) {
                result = false;
            }
        }
    }

    * = stack.delete(obj_val);
    * = stack.delete(oth_val);
    return result;
}

/// Specialized version of `baseIsEqual` for arrays and objects which performs deep comparisons.
pub fn baseIsEqualDeep(
    alloc: std.mem.Allocator,
    object: *const JsValue,
    other: *const JsValue,
    bitmask: u8,
    customizer: CustomizerFn?,
    stack: *Stack,
): EqualError!bool {
    const obj_tag = baseGetTag(object);
    const oth_tag = baseGetTag(other);

    const obj_is_arr = obj_tag == .array_tag;
    const oth_is_arr = oth_tag == .array_tag;
    const obj_is_args = obj_tag == .args_tag;
    const oth_is_args = oth_tag == .args_tag;

    if (obj_is_arr && oth_is_arr) {
        return equalArrays(alloc, object, other, object.array_val, other.array_val, bitmask, customizer, stack);
    }
    if (obj_is_arr != oth_is_arr) {
        return false;
    }
    if (obj_is_args && oth_is_args) {
        return equalArrays(alloc, object, other, object.args_val, other.args_val, bitmask, customizer, stack);
    }
    if (obj_is_args != oth_is_args) {
        return false;
    }

    const same_tag = obj_tag == oth_tag;
    if (same_tag && obj_tag == .object_tag) {
        return equalObjects(alloc, object, other, object.object_val, other.object_val, bitmask, customizer, stack);
    }

    if (same_tag) {
        return equalByTag(alloc, object, other, obj_tag, bitmask, customizer, stack);
    }

    // Cross-tag check for Uint8Array vs Buffer (both raw byte sequences)
    if (isTypedArrayTag(obj_tag) && isTypedArrayTag(oth_tag)) {
        return false;
    }

    return false;
}

/// The base implementation of `isEqual` supporting partial/unordered bitmasks,
/// customizer callbacks, and cyclic reference stacks.
pub fn baseIsEqual(
    alloc: std.mem.Allocator,
    value: *const JsValue,
    other: *const JsValue,
    bitmask: u8,
    customizer: CustomizerFn?,
    stack: *Stack,
): EqualError!bool {
    if (value == other) return true;
    if (eq(value, other)) return true;
    if (!isObjectLike(value) && !isObjectLike(other)) {
        return value.isNaN() && other.isNaN();
    }
    if (!isObjectLike(value) || !isObjectLike(other)) {
        return false;
    }
    return baseIsEqualDeep(alloc, value, other, bitmask, customizer, stack);
}
