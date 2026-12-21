// Ramda 0.32.0 — Object Core Module
// Covers: prop, propOr, propIs, props, path, pathOr, paths, has, hasIn, hasPath,
// assoc, assocPath, dissoc, dissocPath, modify, modifyPath, keys, keysIn, values,
// valuesIn, toPairs, toPairsIn, fromPairs, objOf, pick, pickAll, pickBy, omit, eqProps.

import {
    RValue,
    ValueKind,
    ObjEntry,
    PathSegment,
    equals,
    is,
    isType,
    getEntry,
    hasEntry,
    normalizeIndex,
} from "./value.cp";
import { strEq } from "cap:ascii";
const std = @import("std");

// ============================================================================
// Property & Path Reading: prop, propOr, propIs, props, path, pathOr, paths
// ============================================================================

/// Returns the value of property `name` on `obj`, or `null` if not found (`R.prop`).
pub fn prop(name: []const u8, obj: RValue): RValue? {
    if (obj.tag != .Obj) return null;
    return getEntry(obj.obj_v, name);
}

/// Returns the value of property `name` on an `ObjEntry` slice.
pub fn propEntries(name: []const u8, entries: []const ObjEntry): RValue? {
    return getEntry(entries, name);
}

/// Returns the value of property `name` on `obj`, or `fallback` if absent or `Nil` (`R.propOr`).
pub fn propOr(fallback: RValue, name: []const u8, obj: RValue): RValue {
    if (val := prop(name, obj)) {
        if (val.tag != .Nil) return val;
    }
    return fallback;
}

/// Returns `true` if `obj[name]` exists and matches `expected_type` (`R.propIs`).
pub fn propIs(expected_type: ValueKind, name: []const u8, obj: RValue): bool {
    if (val := prop(name, obj)) {
        return is(expected_type, val);
    }
    return false;
}

/// Returns `true` if `obj[name]` matches the Ramda type name string (e.g. `"Number"`).
pub fn propIsName(expected_name: []const u8, name: []const u8, obj: RValue): bool {
    if (val := prop(name, obj)) {
        return isType(expected_name, val);
    }
    return false;
}

/// Acts as multiple `prop`: returns a list of values for the given property names (`R.props`).
/// Missing properties yield `RValue.nil()`.
pub fn props(alloc: std.mem.Allocator, names: []const []const u8, obj: RValue): ([]RValue)! {
    let out = try unsafe { alloc.alloc(RValue, names.len) };
    let i: usize = 0;
    while (i < names.len) : (i += 1) {
        if (val := prop(names[i], obj)) {
            out[i] = val;
        } else {
            out[i] = RValue.nil();
        }
    }
    return out;
}

/// Retrieves the value at a given path of `PathSegment`s (supporting both object keys and list indices) (`R.path`).
pub fn path(segments: []const PathSegment, obj: RValue): RValue? {
    let cur = obj;
    let i: usize = 0;
    while (i < segments.len) : (i += 1) {
        const seg = segments[i];
        if (seg.kind == .Key) {
            if (cur.tag != .Obj) return null;
            if (next := getEntry(cur.obj_v, seg.key)) {
                cur = next;
            } else {
                return null;
            }
        } else {
            if (cur.tag != .List) return null;
            if (idx := normalizeIndex(seg.index, cur.list_v.len)) {
                cur = cur.list_v[idx];
            } else {
                return null;
            }
        }
    }
    return cur;
}

/// Convenience `R.path` taking a slice of string keys.
pub fn pathKeys(keys_list: []const []const u8, obj: RValue): RValue? {
    let cur = obj;
    let i: usize = 0;
    while (i < keys_list.len) : (i += 1) {
        if (cur.tag != .Obj) return null;
        if (next := getEntry(cur.obj_v, keys_list[i])) {
            cur = next;
        } else {
            return null;
        }
    }
    return cur;
}

/// Returns the value at `segments`, or `fallback` if missing or `Nil` (`R.pathOr`).
pub fn pathOr(fallback: RValue, segments: []const PathSegment, obj: RValue): RValue {
    if (val := path(segments, obj)) {
        if (val.tag != .Nil) return val;
    }
    return fallback;
}

/// Convenience `R.pathOr` taking string keys.
pub fn pathOrKeys(fallback: RValue, keys_list: []const []const u8, obj: RValue): RValue {
    if (val := pathKeys(keys_list, obj)) {
        if (val.tag != .Nil) return val;
    }
    return fallback;
}

/// Retrieves values at multiple paths (`R.paths`). Missing paths yield `RValue.nil()`.
pub fn paths(alloc: std.mem.Allocator, path_list: []const []const PathSegment, obj: RValue): ([]RValue)! {
    let out = try unsafe { alloc.alloc(RValue, path_list.len) };
    let i: usize = 0;
    while (i < path_list.len) : (i += 1) {
        if (val := path(path_list[i], obj)) {
            out[i] = val;
        } else {
            out[i] = RValue.nil();
        }
    }
    return out;
}

// ============================================================================
// Existence Checks: has, hasIn, hasPath
// ============================================================================

/// Returns `true` if `obj` has property `name` (`R.has`).
pub fn has(name: []const u8, obj: RValue): bool {
    if (obj.tag != .Obj) return false;
    return hasEntry(obj.obj_v, name);
}

/// Alias for `has` in CP's flat object model (`R.hasIn`).
pub fn hasIn(name: []const u8, obj: RValue): bool {
    return has(name, obj);
}

/// Returns `true` if the nested path exists in `obj` (`R.hasPath`).
pub fn hasPath(segments: []const PathSegment, obj: RValue): bool {
    if (segments.len == 0) return false;
    return path(segments, obj) != null;
}

/// Convenience `R.hasPath` taking string keys.
pub fn hasPathKeys(keys_list: []const []const u8, obj: RValue): bool {
    if (keys_list.len == 0) return false;
    return pathKeys(keys_list, obj) != null;
}

// ============================================================================
// Immutable Property & Path Updates: assoc, assocPath, dissoc, dissocPath, modify, modifyPath
// ============================================================================

/// Makes a shallow clone of `obj`, setting or overriding property `name` with `val` (`R.assoc`).
pub fn assoc(alloc: std.mem.Allocator, name: []const u8, val: RValue, obj: RValue): RValue! {
    let out: std.ArrayList(ObjEntry) = .empty;
    let replaced = false;
    if (obj.tag == .Obj) {
        let i: usize = 0;
        while (i < obj.obj_v.len) : (i += 1) {
            if (strEq(obj.obj_v[i].key, name)) {
                try out.append(alloc, ObjEntry{ key: name, value: val });
                replaced = true;
            } else {
                try out.append(alloc, obj.obj_v[i]);
            }
        }
    }
    if (!replaced) {
        try out.append(alloc, ObjEntry{ key: name, value: val });
    }
    return RValue.fromObj(try out.toOwnedSlice(alloc));
}

/// Immutable list index association helper used by `assocPath`.
fn assocIndex(alloc: std.mem.Allocator, idx: i64, val: RValue, obj: RValue): RValue! {
    const existing: []const RValue = if (obj.tag == .List) obj.list_v else [];
    const target_idx: usize = if (idx < 0) blk: {
        const resolved = @as(i64, @intCast(existing.len)) + idx;
        break :blk if (resolved < 0) 0 else @intCast(resolved);
    } else @intCast(idx);
    const new_len = if (target_idx >= existing.len) target_idx + 1 else existing.len;
    let out = try unsafe { alloc.alloc(RValue, new_len) };
    let i: usize = 0;
    while (i < new_len) : (i += 1) {
        out[i] = if (i < existing.len) existing[i] else RValue.nil();
    }
    out[target_idx] = val;
    return RValue.fromList(out);
}

/// Makes a shallow clone along `segments`, setting or overriding the leaf value with `val` (`R.assocPath`).
/// Creates intermediate objects or lists as needed.
pub fn assocPath(alloc: std.mem.Allocator, segments: []const PathSegment, val: RValue, obj: RValue): RValue! {
    if (segments.len == 0) return val;
    const seg = segments[0];
    if (segments.len == 1) {
        if (seg.kind == .Key) {
            return assoc(alloc, seg.key, val, obj);
        }
        return assocIndex(alloc, seg.index, val, obj);
    }
    const rest = segments[1..];
    if (seg.kind == .Key) {
        const child = if (obj.tag == .Obj) (getEntry(obj.obj_v, seg.key) ?? RValue.nil()) else RValue.nil();
        const next_child = try assocPath(alloc, rest, val, child);
        return assoc(alloc, seg.key, next_child, obj);
    } else {
        let child = RValue.nil();
        if (obj.tag == .List) {
            if (idx := normalizeIndex(seg.index, obj.list_v.len)) {
                child = obj.list_v[idx];
            }
        }
        const next_child = try assocPath(alloc, rest, val, child);
        return assocIndex(alloc, seg.index, next_child, obj);
    }
}

/// Convenience `R.assocPath` taking string keys.
pub fn assocPathKeys(alloc: std.mem.Allocator, keys_list: []const []const u8, val: RValue, obj: RValue): RValue! {
    let segs = try unsafe { alloc.alloc(PathSegment, keys_list.len) };
    defer { unsafe { alloc.free(segs); } }
    let i: usize = 0;
    while (i < keys_list.len) : (i += 1) {
        segs[i] = PathSegment.fromKey(keys_list[i]);
    }
    return assocPath(alloc, segs, val, obj);
}

/// Returns a new object that does not contain property `name` (`R.dissoc`).
pub fn dissoc(alloc: std.mem.Allocator, name: []const u8, obj: RValue): RValue! {
    if (obj.tag != .Obj) return obj;
    let out: std.ArrayList(ObjEntry) = .empty;
    let i: usize = 0;
    while (i < obj.obj_v.len) : (i += 1) {
        if (!strEq(obj.obj_v[i].key, name)) {
            try out.append(alloc, obj.obj_v[i]);
        }
    }
    return RValue.fromObj(try out.toOwnedSlice(alloc));
}

/// Removes the element at index `idx` from a list `RValue`.
fn dissocIndex(alloc: std.mem.Allocator, idx: i64, obj: RValue): RValue! {
    if (obj.tag != .List) return obj;
    if (pos := normalizeIndex(idx, obj.list_v.len)) {
        let out = try unsafe { alloc.alloc(RValue, obj.list_v.len - 1) };
        let i: usize = 0;
        let w: usize = 0;
        while (i < obj.list_v.len) : (i += 1) {
            if (i != pos) {
                out[w] = obj.list_v[i];
                w += 1;
            }
        }
        return RValue.fromList(out);
    }
    return obj;
}

/// Makes a shallow clone along `segments`, omitting the property/index at the leaf (`R.dissocPath`).
pub fn dissocPath(alloc: std.mem.Allocator, segments: []const PathSegment, obj: RValue): RValue! {
    if (segments.len == 0) return obj;
    const seg = segments[0];
    if (segments.len == 1) {
        if (seg.kind == .Key) return dissoc(alloc, seg.key, obj);
        return dissocIndex(alloc, seg.index, obj);
    }
    const rest = segments[1..];
    if (seg.kind == .Key) {
        if (obj.tag != .Obj) return obj;
        if (child := getEntry(obj.obj_v, seg.key)) {
            const next_child = try dissocPath(alloc, rest, child);
            return assoc(alloc, seg.key, next_child, obj);
        }
        return obj;
    } else {
        if (obj.tag != .List) return obj;
        if (idx := normalizeIndex(seg.index, obj.list_v.len)) {
            const next_child = try dissocPath(alloc, rest, obj.list_v[idx]);
            return assocIndex(alloc, seg.index, next_child, obj);
        }
        return obj;
    }
}

/// Convenience `R.dissocPath` taking string keys.
pub fn dissocPathKeys(alloc: std.mem.Allocator, keys_list: []const []const u8, obj: RValue): RValue! {
    let segs = try unsafe { alloc.alloc(PathSegment, keys_list.len) };
    defer { unsafe { alloc.free(segs); } }
    let i: usize = 0;
    while (i < keys_list.len) : (i += 1) {
        segs[i] = PathSegment.fromKey(keys_list[i]);
    }
    return dissocPath(alloc, segs, obj);
}

/// Applies `func` to property `name` of `obj` if it exists; returns `obj` unchanged if absent (`R.modify`).
pub fn modify(alloc: std.mem.Allocator, name: []const u8, func: fn (RValue) RValue, obj: RValue): RValue! {
    if (obj.tag != .Obj) return obj;
    if (val := getEntry(obj.obj_v, name)) {
        return assoc(alloc, name, func(val), obj);
    }
    return obj;
}

/// Applies `func` to the value at `segments` if the path exists; returns `obj` unchanged if absent (`R.modifyPath`).
pub fn modifyPath(alloc: std.mem.Allocator, segments: []const PathSegment, func: fn (RValue) RValue, obj: RValue): RValue! {
    if (segments.len == 0) return obj;
    if (val := path(segments, obj)) {
        return assocPath(alloc, segments, func(val), obj);
    }
    return obj;
}

// ============================================================================
// Inspection & Conversion: keys, keysIn, values, valuesIn, toPairs, toPairsIn, fromPairs, objOf
// ============================================================================

/// Returns a list containing the names of all own properties of `obj` (`R.keys`).
pub fn keys(alloc: std.mem.Allocator, obj: RValue): ([][]const u8)! {
    if (obj.tag != .Obj) return unsafe { alloc.alloc([]const u8, 0) };
    let out = try unsafe { alloc.alloc([]const u8, obj.obj_v.len) };
    let i: usize = 0;
    while (i < obj.obj_v.len) : (i += 1) {
        out[i] = obj.obj_v[i].key;
    }
    return out;
}

/// Alias for `keys` (`R.keysIn`).
pub fn keysIn(alloc: std.mem.Allocator, obj: RValue): ([][]const u8)! {
    return keys(alloc, obj);
}

/// Returns a list of all own property values of `obj` (`R.values`).
pub fn values(alloc: std.mem.Allocator, obj: RValue): ([]RValue)! {
    if (obj.tag != .Obj) return unsafe { alloc.alloc(RValue, 0) };
    let out = try unsafe { alloc.alloc(RValue, obj.obj_v.len) };
    let i: usize = 0;
    while (i < obj.obj_v.len) : (i += 1) {
        out[i] = obj.obj_v[i].value;
    }
    return out;
}

/// Alias for `values` (`R.valuesIn`).
pub fn valuesIn(alloc: std.mem.Allocator, obj: RValue): ([]RValue)! {
    return values(alloc, obj);
}

/// Converts an `RValue.Obj` into a list of `ObjEntry` pairs (`R.toPairs`).
pub fn toPairs(alloc: std.mem.Allocator, obj: RValue): ([]ObjEntry)! {
    if (obj.tag != .Obj) return unsafe { alloc.alloc(ObjEntry, 0) };
    return unsafe { alloc.dupe(ObjEntry, obj.obj_v) };
}

/// Alias for `toPairs` (`R.toPairsIn`).
pub fn toPairsIn(alloc: std.mem.Allocator, obj: RValue): ([]ObjEntry)! {
    return toPairs(alloc, obj);
}

/// Creates a new `RValue.Obj` from a list of `ObjEntry` pairs (later duplicate keys win) (`R.fromPairs`).
pub fn fromPairs(alloc: std.mem.Allocator, pairs: []const ObjEntry): RValue! {
    let out: std.ArrayList(ObjEntry) = .empty;
    let i: usize = 0;
    while (i < pairs.len) : (i += 1) {
        let updated = false;
        let j: usize = 0;
        while (j < out.items.len) : (j += 1) {
            if (strEq(out.items[j].key, pairs[i].key)) {
                out.items[j].value = pairs[i].value;
                updated = true;
                break;
            }
        }
        if (!updated) {
            try out.append(alloc, pairs[i]);
        }
    }
    return RValue.fromObj(try out.toOwnedSlice(alloc));
}

/// Creates an `RValue.Obj` containing a single key-value pair (`R.objOf`).
pub fn objOf(alloc: std.mem.Allocator, key: []const u8, val: RValue): RValue! {
    let out = try unsafe { alloc.alloc(ObjEntry, 1) };
    out[0] = ObjEntry{ key: key, value: val };
    return RValue.fromObj(out);
}

// ============================================================================
// Subsetting & Property Equality: pick, pickAll, pickBy, omit, eqProps
// ============================================================================

/// Returns a partial copy of `obj` containing only the specified `names` that exist on `obj` (`R.pick`).
pub fn pick(alloc: std.mem.Allocator, names: []const []const u8, obj: RValue): RValue! {
    if (obj.tag != .Obj) return RValue.fromObj([]);
    let out: std.ArrayList(ObjEntry) = .empty;
    let i: usize = 0;
    while (i < names.len) : (i += 1) {
        if (val := getEntry(obj.obj_v, names[i])) {
            try out.append(alloc, ObjEntry{ key: names[i], value: val });
        }
    }
    return RValue.fromObj(try out.toOwnedSlice(alloc));
}

/// Like `pick`, but includes `Nil` for keys not present on `obj` (`R.pickAll`).
pub fn pickAll(alloc: std.mem.Allocator, names: []const []const u8, obj: RValue): RValue! {
    let out = try unsafe { alloc.alloc(ObjEntry, names.len) };
    let i: usize = 0;
    while (i < names.len) : (i += 1) {
        let v = RValue.nil();
        if (obj.tag == .Obj) {
            if (found := getEntry(obj.obj_v, names[i])) {
                v = found;
            }
        }
        out[i] = ObjEntry{ key: names[i], value: v };
    }
    return RValue.fromObj(out);
}

/// Returns a partial copy of `obj` containing only properties satisfying `pred(val, key)` (`R.pickBy`).
pub fn pickBy(alloc: std.mem.Allocator, pred: fn (RValue, []const u8) bool, obj: RValue): RValue! {
    if (obj.tag != .Obj) return RValue.fromObj([]);
    let out: std.ArrayList(ObjEntry) = .empty;
    let i: usize = 0;
    while (i < obj.obj_v.len) : (i += 1) {
        const e = obj.obj_v[i];
        if (pred(e.value, e.key)) {
            try out.append(alloc, e);
        }
    }
    return RValue.fromObj(try out.toOwnedSlice(alloc));
}

/// Returns a partial copy of `obj` omitting the specified `names` (`R.omit`).
pub fn omit(alloc: std.mem.Allocator, names: []const []const u8, obj: RValue): RValue! {
    if (obj.tag != .Obj) return RValue.fromObj([]);
    let out: std.ArrayList(ObjEntry) = .empty;
    let i: usize = 0;
    while (i < obj.obj_v.len) : (i += 1) {
        let excluded = false;
        let j: usize = 0;
        while (j < names.len) : (j += 1) {
            if (strEq(obj.obj_v[i].key, names[j])) {
                excluded = true;
                break;
            }
        }
        if (!excluded) {
            try out.append(alloc, obj.obj_v[i]);
        }
    }
    return RValue.fromObj(try out.toOwnedSlice(alloc));
}

/// Reports whether two objects have the same value (under deep `equals`) for property `name` (`R.eqProps`).
pub fn eqProps(name: []const u8, obj1: RValue, obj2: RValue): bool {
    const v1 = prop(name, obj1) ?? RValue.nil();
    const v2 = prop(name, obj2) ?? RValue.nil();
    return equals(v1, v2);
}
