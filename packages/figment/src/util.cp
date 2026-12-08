// Utility functions for Figment: `nest`, `diffPaths`, `relativePath`,
// `boolFromStrOrInt`, `TupleEntry` / `dictToTuples` / `tuplesToDict`, `dedotPath`, `dictFromPairs`.
// Mirrors `figment::util`.

const std = @import("std");
import { eqIgnoreCase } from "cap:ascii";
import { Value, FigmentDict } from "./value/value.cp";

/// Given a dot-delimited key path `a.b.c`, creates nested dictionaries for each
/// component with the leaf mapping to `value` (`a -> b -> c -> value`).
/// If `key` is empty, returns `value` directly.
pub fn nest(alloc: std.mem.Allocator, key: []const u8, value: Value): Value! {
    if (key.len == 0) {
        return value;
    }

    // Collect non-empty segments from left to right
    let segs = std.ArrayList([]const u8).empty;
    defer segs.deinit(alloc);

    let it = std.mem.splitScalar(u8, key, '.');
    while (seg := it.next()) {
        if (seg.len == 0) break;
        segs.append(alloc, seg)?;
    }

    if (segs.items.len == 0) {
        return value;
    }

    // Build nested Dicts from innermost to outermost
    let cur = value;
    let i: usize = segs.items.len;
    while (i > 0) {
        i -= 1;
        let dict = FigmentDict.init();
        errdefer dict.deinit(alloc);
        dict.insert(alloc, segs.items[i], cur)?;
        cur = Value.fromDict(dict);
    }
    return cur;
}

/// A `(key, value)` pair for building or converting dictionaries (`util::map` / `vec_tuple_map`).
pub struct KeyValuePair {
    key: []const u8 = "",
    value: Value = .{},
}

/// Builds a `FigmentDict` from a slice of `KeyValuePair`s (CP equivalent of `figment::util::map!`).
pub fn dictFromPairs(alloc: std.mem.Allocator, pairs: []const KeyValuePair): FigmentDict! {
    let dict = FigmentDict.init();
    errdefer dict.deinit(alloc);
    for (p of pairs) {
        const v = p.value.clone(alloc)?;
        dict.insert(alloc, p.key, v)?;
    }
    return dict;
}

/// Converts a `FigmentDict` into a `std.ArrayList(KeyValuePair)` (mirroring `vec_tuple_map`).
pub fn dictToTuples(alloc: std.mem.Allocator, dict: FigmentDict): std.ArrayList(KeyValuePair)! {
    let list = std.ArrayList(KeyValuePair).empty;
    errdefer {
        for (*item of list.items) {
            alloc.free(item.key);
            item.value.deinit(alloc);
        }
        list.deinit(alloc);
    }
    for (entry of dict.items()) {
        const k = alloc.dupe(u8, entry.key)?;
        errdefer alloc.free(k);
        const v = entry.value.clone(alloc)?;
        list.append(alloc, KeyValuePair{ key: k, value: v })?;
    }
    return list;
}

/// Converts a slice of `KeyValuePair`s into a `FigmentDict` (inverse of `dictToTuples`).
pub fn tuplesToDict(alloc: std.mem.Allocator, tuples: []const KeyValuePair): FigmentDict! {
    return dictFromPairs(alloc, tuples);
}

/// Deserializes a `Value` as a `bool`, accepting:
/// - `Bool(b)`
/// - `Num(0)` -> `false`, `Num(1)` -> `true`
/// - `String` case-insensitively `"true"` / `"false"`
/// Mirrors `figment::util::bool_from_str_or_int`.
pub fn boolFromStrOrInt(val: Value): bool? {
    if (val.kind == .Bool) return val.bool_val;
    if (val.kind == .String) {
        if (eqIgnoreCase(val.str_val, "true")) return true;
        if (eqIgnoreCase(val.str_val, "false")) return false;
        return null;
    }
    if (val.kind == .Num) {
        if (u := val.num_val.toU128Lossy()) {
            if (u == 0) return false;
            if (u == 1) return true;
        }
        return null;
    }
    return null;
}

/// Path component kind for `diffPaths` and `dedotPath`.
enum PathCompKind {
    Root,
    CurDir,
    ParentDir,
    Normal,
}

struct PathComp {
    kind: PathCompKind = .Normal,
    text: []const u8 = "",
}

fn splitPathComps(alloc: std.mem.Allocator, path: []const u8): std.ArrayList(PathComp)! {
    let comps = std.ArrayList(PathComp).empty;
    errdefer comps.deinit(alloc);

    if (path.len == 0) return comps;
    let start: usize = 0;
    if (path[0] == '/' || path[0] == '\\') {
        comps.append(alloc, PathComp{ kind: .Root, text: "/" })?;
        start = 1;
    }

    let i = start;
    while (i <= path.len) {
        if (i == path.len || path[i] == '/' || path[i] == '\\') {
            if (i > start) {
                const seg = path[start..i];
                if (std.mem.eql(u8, seg, ".")) {
                    comps.append(alloc, PathComp{ kind: .CurDir, text: "." })?;
                } else if (std.mem.eql(u8, seg, "..")) {
                    comps.append(alloc, PathComp{ kind: .ParentDir, text: ".." })?;
                } else {
                    comps.append(alloc, PathComp{ kind: .Normal, text: seg })?;
                }
            }
            start = i + 1;
        }
        i += 1;
    }

    return comps;
}

fn pathHasRoot(path: []const u8): bool {
    return path.len > 0 && (path[0] == '/' || path[0] == '\\');
}

fn joinPathComps(alloc: std.mem.Allocator, comps: []const PathComp): ([]u8)! {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);

    let i: usize = 0;
    while (i < comps.len) : (i += 1) {
        const c = comps[i];
        if (c.kind == .Root) {
            out.append(alloc, '/')?;
        } else {
            if (out.items.len > 0 && out.items[out.items.len - 1] != '/') {
                out.append(alloc, '/')?;
            }
            out.appendSlice(alloc, c.text)?;
        }
    }
    return out.toOwnedSlice(alloc);
}

/// Determines the relative path to `path` from `base`.
/// Returns `null` if one is absolute and the other is relative, or if `base`
/// contains unresolvable `..` components.
/// Mirrors `figment::util::diff_paths`.
pub fn diffPaths(alloc: std.mem.Allocator, path: []const u8, base: []const u8): ([]u8)?! {
    if (pathHasRoot(path) != pathHasRoot(base)) {
        return null;
    }

    let comps_a = splitPathComps(alloc, path)?;
    defer comps_a.deinit(alloc);
    let comps_b = splitPathComps(alloc, base)?;
    defer comps_b.deinit(alloc);

    let result = std.ArrayList(PathComp).empty;
    defer result.deinit(alloc);

    let ia: usize = 0;
    let ib: usize = 0;
    while (true) {
        const has_a = ia < comps_a.items.len;
        const has_b = ib < comps_b.items.len;
        if (!has_a && !has_b) break;
        if (has_a && !has_b) {
            while (ia < comps_a.items.len) : (ia += 1) {
                result.append(alloc, comps_a.items[ia])?;
            }
            break;
        }
        if (!has_a && has_b) {
            result.append(alloc, PathComp{ kind: .ParentDir, text: ".." })?;
            ib += 1;
            continue;
        }
        const ca = comps_a.items[ia];
        const cb = comps_b.items[ib];
        if (result.items.len == 0 && ca.kind == cb.kind && std.mem.eql(u8, ca.text, cb.text)) {
            ia += 1;
            ib += 1;
        } else if (cb.kind == .CurDir) {
            result.append(alloc, ca)?;
            ia += 1;
            ib += 1;
        } else if (cb.kind == .ParentDir) {
            return null;
        } else {
            result.append(alloc, PathComp{ kind: .ParentDir, text: ".." })?;
            ib += 1;
            while (ib < comps_b.items.len) : (ib += 1) {
                result.append(alloc, PathComp{ kind: .ParentDir, text: ".." })?;
            }
            while (ia < comps_a.items.len) : (ia += 1) {
                result.append(alloc, comps_a.items[ia])?;
            }
            break;
        }
    }

    return joinPathComps(alloc, result.items)?;
}

/// Alias for `diffPaths` returning the relative path from `base` to `path`.
pub fn relativePath(alloc: std.mem.Allocator, path: []const u8, base: []const u8): ([]u8)?! {
    return diffPaths(alloc, path, base);
}

/// Normalizes a path by collapsing `.` and `..` components lexically.
/// Mirrors `jail::dedot`.
pub fn dedotPath(alloc: std.mem.Allocator, path: []const u8): ([]u8)! {
    let raw = splitPathComps(alloc, path)?;
    defer raw.deinit(alloc);

    let out = std.ArrayList(PathComp).empty;
    defer out.deinit(alloc);

    for (c of raw.items) {
        if (c.kind == .Root) {
            out.clearRetainingCapacity();
            out.append(alloc, c)?;
        } else if (c.kind == .CurDir) {
            continue;
        } else if (c.kind == .ParentDir) {
            if (out.items.len > 0 && out.items[out.items.len - 1].kind == .Normal) {
                * = out.pop();
            } else if (out.items.len == 0 || out.items[out.items.len - 1].kind != .Root) {
                out.append(alloc, c)?;
            }
        } else {
            out.append(alloc, c)?;
        }
    }

    return joinPathComps(alloc, out.items);
}

/// Splits a dot-delimited path (e.g. `"a.b.c"`) into non-empty owned segments.
pub fn splitDotPath(alloc: std.mem.Allocator, dot_path: []const u8): std.ArrayList([]const u8)! {
    let out = std.ArrayList([]const u8).empty;
    errdefer out.deinit(alloc);
    let it = std.mem.splitScalar(u8, dot_path, '.');
    while (seg := it.next()) {
        if (seg.len > 0) {
            out.append(alloc, seg)?;
        }
    }
    return out;
}

/// Joins path segments with `.`.
pub fn joinDotPath(alloc: std.mem.Allocator, segs: []const []const u8): ([]u8)! {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < segs.len) : (i += 1) {
        if (i > 0) out.append(alloc, '.')?;
        out.appendSlice(alloc, segs[i])?;
    }
    return out.toOwnedSlice(alloc);
}
