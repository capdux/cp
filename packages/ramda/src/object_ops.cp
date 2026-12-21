// Ramda 0.32.0 — Object Operations, Merging, Evolution & Specs Module
// Covers: mergeLeft, mergeRight, mergeAll, mergeWith, mergeWithKey,
// mergeDeepLeft, mergeDeepRight, mergeDeepWith, mergeDeepWithKey,
// evolve, where, whereAny, whereEq, invert, invertObj, mapObjIndexed,
// forEachObjIndexed, mapKeys, renameKeys, filterObj, rejectObj, reduceObj,
// applySpec, rebuild, partialObject.

import {
    RValue,
    ObjEntry,
    equals,
    getEntry,
    toString,
} from "./value.cp";
import { strEq } from "cap:ascii";
const std = @import("std");

import { ManagedVec } from "cap:col";

// ============================================================================
// Shallow Merging: mergeLeft, mergeRight, mergeAll, mergeWith, mergeWithKey
// ============================================================================

/// Merges two objects, preferring values from `left` on key collision (`R.mergeLeft`).
pub fn mergeLeft(alloc: std.mem.Allocator, left: RValue, right: RValue): RValue! {
    return mergeRight(alloc, right, left);
}

/// Merges two objects, preferring values from `right` on key collision (`R.mergeRight`).
pub fn mergeRight(alloc: std.mem.Allocator, left: RValue, right: RValue): RValue! {
    let out: std.ArrayList(ObjEntry) = .empty;
    if (left.tag == .Obj) {
        let i: usize = 0;
        while (i < left.obj_v.len) : (i += 1) {
            try out.append(alloc, left.obj_v[i]);
        }
    }
    if (right.tag == .Obj) {
        let i: usize = 0;
        while (i < right.obj_v.len) : (i += 1) {
            const e = right.obj_v[i];
            let updated = false;
            let j: usize = 0;
            while (j < out.items.len) : (j += 1) {
                if (strEq(out.items[j].key, e.key)) {
                    out.items[j].value = e.value;
                    updated = true;
                    break;
                }
            }
            if (!updated) {
                try out.append(alloc, e);
            }
        }
    }
    return RValue.fromObj(try out.toOwnedSlice(alloc));
}

/// Merges a list of objects into one object from left to right (`R.mergeAll`).
pub fn mergeAll(alloc: std.mem.Allocator, list: []const RValue): RValue! {
    let acc = RValue.fromObj([]);
    let i: usize = 0;
    while (i < list.len) : (i += 1) {
        acc = try mergeRight(alloc, acc, list[i]);
    }
    return acc;
}

/// Merges two objects using `func(left_val, right_val)` to resolve key collisions (`R.mergeWith`).
pub fn mergeWith(alloc: std.mem.Allocator, func: fn (RValue, RValue) RValue, left: RValue, right: RValue): RValue! {
    let out: std.ArrayList(ObjEntry) = .empty;
    if (left.tag == .Obj) {
        let i: usize = 0;
        while (i < left.obj_v.len) : (i += 1) {
            try out.append(alloc, left.obj_v[i]);
        }
    }
    if (right.tag == .Obj) {
        let i: usize = 0;
        while (i < right.obj_v.len) : (i += 1) {
            const e = right.obj_v[i];
            let updated = false;
            let j: usize = 0;
            while (j < out.items.len) : (j += 1) {
                if (strEq(out.items[j].key, e.key)) {
                    out.items[j].value = func(out.items[j].value, e.value);
                    updated = true;
                    break;
                }
            }
            if (!updated) {
                try out.append(alloc, e);
            }
        }
    }
    return RValue.fromObj(try out.toOwnedSlice(alloc));
}

/// Merges two objects using `func(key, left_val, right_val)` to resolve collisions (`R.mergeWithKey`).
pub fn mergeWithKey(
    alloc: std.mem.Allocator,
    func: fn ([]const u8, RValue, RValue) RValue,
    left: RValue,
    right: RValue,
): RValue! {
    let out: std.ArrayList(ObjEntry) = .empty;
    if (left.tag == .Obj) {
        let i: usize = 0;
        while (i < left.obj_v.len) : (i += 1) {
            try out.append(alloc, left.obj_v[i]);
        }
    }
    if (right.tag == .Obj) {
        let i: usize = 0;
        while (i < right.obj_v.len) : (i += 1) {
            const e = right.obj_v[i];
            let updated = false;
            let j: usize = 0;
            while (j < out.items.len) : (j += 1) {
                if (strEq(out.items[j].key, e.key)) {
                    out.items[j].value = func(e.key, out.items[j].value, e.value);
                    updated = true;
                    break;
                }
            }
            if (!updated) {
                try out.append(alloc, e);
            }
        }
    }
    return RValue.fromObj(try out.toOwnedSlice(alloc));
}

// ============================================================================
// Deep Merging: mergeDeepLeft, mergeDeepRight, mergeDeepWith, mergeDeepWithKey
// ============================================================================

/// Deeply merges two objects; on non-object collision, `left` wins (`R.mergeDeepLeft`).
pub fn mergeDeepLeft(alloc: std.mem.Allocator, left: RValue, right: RValue): RValue! {
    if (left.tag != .Obj || right.tag != .Obj) return left;
    let out: std.ArrayList(ObjEntry) = .empty;
    let i: usize = 0;
    while (i < left.obj_v.len) : (i += 1) {
        try out.append(alloc, left.obj_v[i]);
    }
    let r: usize = 0;
    while (r < right.obj_v.len) : (r += 1) {
        const re = right.obj_v[r];
        let found = false;
        let j: usize = 0;
        while (j < out.items.len) : (j += 1) {
            if (strEq(out.items[j].key, re.key)) {
                if (out.items[j].value.tag == .Obj && re.value.tag == .Obj) {
                    out.items[j].value = try mergeDeepLeft(alloc, out.items[j].value, re.value);
                }
                found = true;
                break;
            }
        }
        if (!found) {
            try out.append(alloc, re);
        }
    }
    return RValue.fromObj(try out.toOwnedSlice(alloc));
}

/// Deeply merges two objects; on non-object collision, `right` wins (`R.mergeDeepRight`).
pub fn mergeDeepRight(alloc: std.mem.Allocator, left: RValue, right: RValue): RValue! {
    if (left.tag != .Obj || right.tag != .Obj) return right;
    let out: std.ArrayList(ObjEntry) = .empty;
    let i: usize = 0;
    while (i < left.obj_v.len) : (i += 1) {
        try out.append(alloc, left.obj_v[i]);
    }
    let r: usize = 0;
    while (r < right.obj_v.len) : (r += 1) {
        const re = right.obj_v[r];
        let found = false;
        let j: usize = 0;
        while (j < out.items.len) : (j += 1) {
            if (strEq(out.items[j].key, re.key)) {
                if (out.items[j].value.tag == .Obj && re.value.tag == .Obj) {
                    out.items[j].value = try mergeDeepRight(alloc, out.items[j].value, re.value);
                } else {
                    out.items[j].value = re.value;
                }
                found = true;
                break;
            }
        }
        if (!found) {
            try out.append(alloc, re);
        }
    }
    return RValue.fromObj(try out.toOwnedSlice(alloc));
}

/// Deeply merges two objects using `func(left_val, right_val)` on leaf collisions (`R.mergeDeepWith`).
pub fn mergeDeepWith(
    alloc: std.mem.Allocator,
    func: fn (RValue, RValue) RValue,
    left: RValue,
    right: RValue,
): RValue! {
    if (left.tag != .Obj || right.tag != .Obj) return func(left, right);
    let out: std.ArrayList(ObjEntry) = .empty;
    let i: usize = 0;
    while (i < left.obj_v.len) : (i += 1) {
        try out.append(alloc, left.obj_v[i]);
    }
    let r: usize = 0;
    while (r < right.obj_v.len) : (r += 1) {
        const re = right.obj_v[r];
        let found = false;
        let j: usize = 0;
        while (j < out.items.len) : (j += 1) {
            if (strEq(out.items[j].key, re.key)) {
                if (out.items[j].value.tag == .Obj && re.value.tag == .Obj) {
                    out.items[j].value = try mergeDeepWith(alloc, func, out.items[j].value, re.value);
                } else {
                    out.items[j].value = func(out.items[j].value, re.value);
                }
                found = true;
                break;
            }
        }
        if (!found) {
            try out.append(alloc, re);
        }
    }
    return RValue.fromObj(try out.toOwnedSlice(alloc));
}

/// Deeply merges two objects using `func(key, left_val, right_val)` on leaf collisions (`R.mergeDeepWithKey`).
pub fn mergeDeepWithKey(
    alloc: std.mem.Allocator,
    func: fn ([]const u8, RValue, RValue) RValue,
    left: RValue,
    right: RValue,
): RValue! {
    if (left.tag != .Obj || right.tag != .Obj) return right;
    let out: std.ArrayList(ObjEntry) = .empty;
    let i: usize = 0;
    while (i < left.obj_v.len) : (i += 1) {
        try out.append(alloc, left.obj_v[i]);
    }
    let r: usize = 0;
    while (r < right.obj_v.len) : (r += 1) {
        const re = right.obj_v[r];
        let found = false;
        let j: usize = 0;
        while (j < out.items.len) : (j += 1) {
            if (strEq(out.items[j].key, re.key)) {
                if (out.items[j].value.tag == .Obj && re.value.tag == .Obj) {
                    out.items[j].value = try mergeDeepWithKey(alloc, func, out.items[j].value, re.value);
                } else {
                    out.items[j].value = func(re.key, out.items[j].value, re.value);
                }
                found = true;
                break;
            }
        }
        if (!found) {
            try out.append(alloc, re);
        }
    }
    return RValue.fromObj(try out.toOwnedSlice(alloc));
}

// ============================================================================
// Evolution, Where Predicates & ApplySpec: evolve, where, whereAny, whereEq, applySpec
// ============================================================================

/// Transformation node for `R.evolve`: either a leaf transformer function or a nested spec slice.
pub enum EvolveKind {
    Fn,
    Nested,
}

pub struct EvolveRule {
    key: []const u8,
    kind: EvolveKind,
    func: (fn (RValue) RValue)? = null,
    nested: []const EvolveRule = [],

    pub static fn leaf(key: []const u8, func: fn (RValue) RValue): EvolveRule {
        return EvolveRule{ key: key, kind: .Fn, func: func };
    }

    pub static fn sub(key: []const u8, nested: []const EvolveRule): EvolveRule {
        return EvolveRule{ key: key, kind: .Nested, nested: nested };
    }
}

/// Recursively transforms properties of `obj` according to `rules` (`R.evolve`).
/// Properties not mentioned in `rules` are preserved unchanged; rules for absent keys are skipped.
pub fn evolve(alloc: std.mem.Allocator, rules: []const EvolveRule, obj: RValue): RValue! {
    if (obj.tag != .Obj) return obj;
    let out = try unsafe { alloc.alloc(ObjEntry, obj.obj_v.len) };
    let i: usize = 0;
    while (i < obj.obj_v.len) : (i += 1) {
        const e = obj.obj_v[i];
        let transformed = e.value;
        let r: usize = 0;
        while (r < rules.len) : (r += 1) {
            if (strEq(rules[r].key, e.key)) {
                if (rules[r].kind == .Fn) {
                    if (f := rules[r].func) {
                        transformed = f(e.value);
                    }
                } else if (e.value.tag == .Obj) {
                    transformed = try evolve(alloc, rules[r].nested, e.value);
                }
                break;
            }
        }
        out[i] = ObjEntry{ key: e.key, value: transformed };
    }
    return RValue.fromObj(out);
}

/// Property predicate entry for `R.where` and `R.whereAny`.
pub struct WhereRule {
    key: []const u8,
    pred: fn (RValue) bool,
}

/// Returns `true` if `obj` satisfies every predicate in `spec` (`R.where`).
pub fn where(spec: []const WhereRule, obj: RValue): bool {
    if (obj.tag != .Obj) return spec.len == 0;
    let i: usize = 0;
    while (i < spec.len) : (i += 1) {
        const val = getEntry(obj.obj_v, spec[i].key) ?? RValue.nil();
        if (!spec[i].pred(val)) return false;
    }
    return true;
}

/// Returns `true` if `obj` satisfies at least one predicate in `spec` (`R.whereAny`).
pub fn whereAny(spec: []const WhereRule, obj: RValue): bool {
    if (obj.tag != .Obj) return false;
    let i: usize = 0;
    while (i < spec.len) : (i += 1) {
        const val = getEntry(obj.obj_v, spec[i].key) ?? RValue.nil();
        if (spec[i].pred(val)) return true;
    }
    return false;
}

/// Returns `true` if for every key in `spec`, `obj[key]` deeply equals `spec[key]` (`R.whereEq`).
pub fn whereEq(spec: RValue, obj: RValue): bool {
    if (spec.tag != .Obj) return false;
    if (obj.tag != .Obj) return spec.obj_v.len == 0;
    let i: usize = 0;
    while (i < spec.obj_v.len) : (i += 1) {
        const se = spec.obj_v[i];
        if (ov := getEntry(obj.obj_v, se.key)) {
            if (!equals(ov, se.value)) return false;
        } else {
            return false;
        }
    }
    return true;
}

/// Spec node for `R.applySpec`: builds an object of the same shape by applying functions to `input`.
pub enum SpecKind {
    Fn,
    Nested,
}

pub struct SpecRule {
    key: []const u8,
    kind: SpecKind,
    func: (fn (RValue) RValue)? = null,
    nested: []const SpecRule = [],

    pub static fn leaf(key: []const u8, func: fn (RValue) RValue): SpecRule {
        return SpecRule{ key: key, kind: .Fn, func: func };
    }

    pub static fn sub(key: []const u8, nested: []const SpecRule): SpecRule {
        return SpecRule{ key: key, kind: .Nested, nested: nested };
    }
}

/// Applies a spec of functions to `input`, producing a new `RValue.Obj` (`R.applySpec`).
pub fn applySpec(alloc: std.mem.Allocator, spec: []const SpecRule, input: RValue): RValue! {
    let out = try unsafe { alloc.alloc(ObjEntry, spec.len) };
    let i: usize = 0;
    while (i < spec.len) : (i += 1) {
        const rule = spec[i];
        if (rule.kind == .Fn) {
            let val = RValue.nil();
            if (f := rule.func) {
                val = f(input);
            }
            out[i] = ObjEntry{ key: rule.key, value: val };
        } else {
            const nested_val = try applySpec(alloc, rule.nested, input);
            out[i] = ObjEntry{ key: rule.key, value: nested_val };
        }
    }
    return RValue.fromObj(out);
}

// ============================================================================
// Object Inversion, Mapping, Key Renaming, Filtering & Rebuilding
// ============================================================================

fn valueToKeyStr(alloc: std.mem.Allocator, v: RValue): ([]const u8)! {
    if (v.tag == .Str) return v.str_v;
    return toString(alloc, v);
}

/// Inverts an object, mapping each stringified value to a list of keys that had that value (`R.invert`).
pub fn invert(alloc: std.mem.Allocator, obj: RValue): RValue! {
    if (obj.tag != .Obj) return RValue.fromObj([]);
    let keys_out = ManagedVec<[]const u8>.init(alloc);
    let buckets: std.ArrayList(std.ArrayList(RValue)) = .empty;
    defer buckets.deinit(alloc);

    let i: usize = 0;
    while (i < obj.obj_v.len) : (i += 1) {
        const val_key = try valueToKeyStr(alloc, obj.obj_v[i].value);
        let found: usize? = null;
        let j: usize = 0;
        while (j < keys_out.items.len) : (j += 1) {
            if (strEq(keys_out.items[j], val_key)) {
                found = j;
                break;
            }
        }
        if (idx := found) {
            try buckets.items[idx].append(alloc, RValue.fromStr(obj.obj_v[i].key));
        } else {
            try keys_out.push(val_key);
            let b = ManagedVec<RValue>.init(alloc);
            try b.push(RValue.fromStr(obj.obj_v[i].key));
            try buckets.append(alloc, b);
        }
    }
    let out = try unsafe { alloc.alloc(ObjEntry, keys_out.items.len) };
    let k: usize = 0;
    while (k < keys_out.items.len) : (k += 1) {
        out[k] = ObjEntry{
            key: keys_out.items[k],
            value: RValue.fromList(try buckets.items[k].toOwnedSlice(alloc)),
        };
    }
    return RValue.fromObj(out);
}

/// Inverts an object, mapping each stringified value to the last key that had that value (`R.invertObj`).
pub fn invertObj(alloc: std.mem.Allocator, obj: RValue): RValue! {
    if (obj.tag != .Obj) return RValue.fromObj([]);
    let out: std.ArrayList(ObjEntry) = .empty;
    let i: usize = 0;
    while (i < obj.obj_v.len) : (i += 1) {
        const val_key = try valueToKeyStr(alloc, obj.obj_v[i].value);
        let updated = false;
        let j: usize = 0;
        while (j < out.items.len) : (j += 1) {
            if (strEq(out.items[j].key, val_key)) {
                out.items[j].value = RValue.fromStr(obj.obj_v[i].key);
                updated = true;
                break;
            }
        }
        if (!updated) {
            try out.append(alloc, ObjEntry{ key: val_key, value: RValue.fromStr(obj.obj_v[i].key) });
        }
    }
    return RValue.fromObj(try out.toOwnedSlice(alloc));
}

/// Maps `func(value, key, obj)` over every entry of `obj` (`R.mapObjIndexed`).
pub fn mapObjIndexed(
    alloc: std.mem.Allocator,
    func: fn (RValue, []const u8, RValue) RValue,
    obj: RValue,
): RValue! {
    if (obj.tag != .Obj) return RValue.fromObj([]);
    let out = try unsafe { alloc.alloc(ObjEntry, obj.obj_v.len) };
    let i: usize = 0;
    while (i < obj.obj_v.len) : (i += 1) {
        const e = obj.obj_v[i];
        out[i] = ObjEntry{ key: e.key, value: func(e.value, e.key, obj) };
    }
    return RValue.fromObj(out);
}

/// Iterates `func(value, key, obj)` over every entry of `obj` and returns `obj` (`R.forEachObjIndexed`).
pub fn forEachObjIndexed(func: fn (RValue, []const u8, RValue) void, obj: RValue): RValue {
    if (obj.tag != .Obj) return obj;
    let i: usize = 0;
    while (i < obj.obj_v.len) : (i += 1) {
        func(obj.obj_v[i].value, obj.obj_v[i].key, obj);
    }
    return obj;
}

/// Maps a function over the keys of an object (`R.mapKeys`).
pub fn mapKeys(alloc: std.mem.Allocator, func: fn (std.mem.Allocator, []const u8) []const u8, obj: RValue): RValue! {
    if (obj.tag != .Obj) return RValue.fromObj([]);
    let out: std.ArrayList(ObjEntry) = .empty;
    let i: usize = 0;
    while (i < obj.obj_v.len) : (i += 1) {
        const new_key = func(alloc, obj.obj_v[i].key);
        let updated = false;
        let j: usize = 0;
        while (j < out.items.len) : (j += 1) {
            if (strEq(out.items[j].key, new_key)) {
                out.items[j].value = obj.obj_v[i].value;
                updated = true;
                break;
            }
        }
        if (!updated) {
            try out.append(alloc, ObjEntry{ key: new_key, value: obj.obj_v[i].value });
        }
    }
    return RValue.fromObj(try out.toOwnedSlice(alloc));
}

/// Key rename mapping entry for `R.renameKeys`.
pub struct KeyMapEntry {
    old_key: []const u8,
    new_key: []const u8,
}

/// Creates a new object with keys renamed according to `key_map` (`R.renameKeys`).
pub fn renameKeys(alloc: std.mem.Allocator, key_map: []const KeyMapEntry, obj: RValue): RValue! {
    if (obj.tag != .Obj) return RValue.fromObj([]);
    let out: std.ArrayList(ObjEntry) = .empty;
    let i: usize = 0;
    while (i < obj.obj_v.len) : (i += 1) {
        let target_key = obj.obj_v[i].key;
        let m: usize = 0;
        while (m < key_map.len) : (m += 1) {
            if (strEq(key_map[m].old_key, target_key)) {
                target_key = key_map[m].new_key;
                break;
            }
        }
        let updated = false;
        let j: usize = 0;
        while (j < out.items.len) : (j += 1) {
            if (strEq(out.items[j].key, target_key)) {
                out.items[j].value = obj.obj_v[i].value;
                updated = true;
                break;
            }
        }
        if (!updated) {
            try out.append(alloc, ObjEntry{ key: target_key, value: obj.obj_v[i].value });
        }
    }
    return RValue.fromObj(try out.toOwnedSlice(alloc));
}

/// Filters entries of an `RValue.Obj` by a value predicate (`R.filter` on objects).
pub fn filterObj(alloc: std.mem.Allocator, pred: fn (RValue) bool, obj: RValue): RValue! {
    if (obj.tag != .Obj) return RValue.fromObj([]);
    let out: std.ArrayList(ObjEntry) = .empty;
    let i: usize = 0;
    while (i < obj.obj_v.len) : (i += 1) {
        if (pred(obj.obj_v[i].value)) {
            try out.append(alloc, obj.obj_v[i]);
        }
    }
    return RValue.fromObj(try out.toOwnedSlice(alloc));
}

/// Rejects entries of an `RValue.Obj` matching a value predicate (`R.reject` on objects).
pub fn rejectObj(alloc: std.mem.Allocator, pred: fn (RValue) bool, obj: RValue): RValue! {
    if (obj.tag != .Obj) return RValue.fromObj([]);
    let out: std.ArrayList(ObjEntry) = .empty;
    let i: usize = 0;
    while (i < obj.obj_v.len) : (i += 1) {
        if (!pred(obj.obj_v[i].value)) {
            try out.append(alloc, obj.obj_v[i]);
        }
    }
    return RValue.fromObj(try out.toOwnedSlice(alloc));
}

/// Reduces over all entries `(acc, value, key)` of an `RValue.Obj`.
pub fn reduceObj(
    comptime Acc: type,
    reducer: fn (Acc, RValue, []const u8) Acc,
    init_acc: Acc,
    obj: RValue,
): Acc {
    if (obj.tag != .Obj) return init_acc;
    let acc = init_acc;
    let i: usize = 0;
    while (i < obj.obj_v.len) : (i += 1) {
        acc = reducer(acc, obj.obj_v[i].value, obj.obj_v[i].key);
    }
    return acc;
}

/// Rebuilds an object by mapping each `(key, value)` pair to zero or more new `ObjEntry` pairs (`R.rebuild`).
pub fn rebuild(
    alloc: std.mem.Allocator,
    func: fn (std.mem.Allocator, []const u8, RValue) []const ObjEntry,
    obj: RValue,
): RValue! {
    if (obj.tag != .Obj) return RValue.fromObj([]);
    let out: std.ArrayList(ObjEntry) = .empty;
    let i: usize = 0;
    while (i < obj.obj_v.len) : (i += 1) {
        const produced = func(alloc, obj.obj_v[i].key, obj.obj_v[i].value);
        let p: usize = 0;
        while (p < produced.len) : (p += 1) {
            try out.append(alloc, produced[p]);
        }
    }
    return RValue.fromObj(try out.toOwnedSlice(alloc));
}

/// Partially applies an options object to a function accepting an `RValue.Obj` (`R.partialObject`).
pub struct PartialObjectFn {
    func: fn (RValue) RValue,
    defaults: RValue,

    pub fn call(alloc: std.mem.Allocator, overrides: RValue): RValue! {
        const merged = try mergeDeepRight(alloc, _.defaults, overrides);
        return _.func(merged);
    }
}

pub fn partialObject(func: fn (RValue) RValue, defaults: RValue): PartialObjectFn {
    return PartialObjectFn{ func: func, defaults: defaults };
}
