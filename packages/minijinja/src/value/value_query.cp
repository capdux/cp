// Value query, RFC 6901 JSON Pointer lookup, wildcard projection, and map flatten/unflatten
// utilities for MiniJinja template contexts.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

import { bytesEq } from "cap:bin";
import { MjError, ErrorKind, Result } from "../error.cp";
import { startsWith } from "../utils.cp";
import { Value, ValueKind, SeqData, MapData } from "./value_core.cp";

/// Unescapes a single RFC 6901 JSON Pointer reference token (`~1` -> `/`, `~0` -> `~`).
pub fn unescapeJsonPointerToken(alloc: std.mem.Allocator, tok: []const u8): ([]u8)! {
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < tok.len) {
        if (tok[i] == '~' && i + 1 < tok.len) {
            if (tok[i + 1] == '1') {
                out.appendByte('/')?;
                i += 2;
                continue;
            }
            if (tok[i + 1] == '0') {
                out.appendByte('~')?;
                i += 2;
                continue;
            }
        }
        out.appendByte(tok[i])?;
        i += 1;
    }
    return out.toOwnedSlice();
}

/// Evaluates an RFC 6901 JSON Pointer (e.g. `"/users/0/name"`) against a MiniJinja `Value`.
/// Returns a cloned owned `Value`, or `Value.undefinedVal()` if the path does not exist.
pub fn lookupJsonPointer(alloc: std.mem.Allocator, root: Value, pointer: []const u8): Result(Value) {
    if (pointer.len == 0) {
        const c = root.clone(alloc) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        return Result(Value){ .Ok = c };
    }
    if (pointer[0] != '/') {
        return Result(Value){ .Err = MjError.invalidOperation("JSON Pointer must be empty or start with '/'") };
    }

    let cur = root.clone(alloc) catch return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
    let pos: usize = 1;
    while (pos <= pointer.len) {
        let end = pos;
        while (end < pointer.len && pointer[end] != '/') : (end += 1) {}
        const raw_tok = pointer[pos..end];
        const tok = unescapeJsonPointerToken(alloc, raw_tok) catch {
            cur.deinit(alloc);
            return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        defer { unsafe { alloc.free(tok); } }

        if (cur.kind_val == ValueKind.Map && cur.map_ptr != null) {
            let found_opt: Value? = null;
            unsafe {
                found_opt = cur.map_ptr.?.getStr(tok);
            }
            if (found := found_opt) {
                const next = found.clone(alloc) catch {
                    cur.deinit(alloc);
                    return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
                };
                cur.deinit(alloc);
                cur = next;
            } else {
                cur.deinit(alloc);
                return Result(Value){ .Ok = Value.undefinedVal() };
            }
        } else if (cur.kind_val == ValueKind.Seq) {
            const items_opt = cur.asSeqSlice();
            if (items_opt == null) {
                cur.deinit(alloc);
                return Result(Value){ .Ok = Value.undefinedVal() };
            }
            const items = items_opt.?;
            const idx = std.fmt.parseInt(usize, tok, 10) catch {
                cur.deinit(alloc);
                return Result(Value){ .Ok = Value.undefinedVal() };
            };
            if (idx >= items.len) {
                cur.deinit(alloc);
                return Result(Value){ .Ok = Value.undefinedVal() };
            }
            const next = items[idx].clone(alloc) catch {
                cur.deinit(alloc);
                return Result(Value){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
            };
            cur.deinit(alloc);
            cur = next;
        } else {
            cur.deinit(alloc);
            return Result(Value){ .Ok = Value.undefinedVal() };
        }

        if (end >= pointer.len) break;
        pos = end + 1;
    }
    return Result(Value){ .Ok = cur };
}

/// Evaluates a dot-separated wildcard query (e.g. `"users.*.email"`) against `root`,
/// collecting all matching values into a `ValueKind.Seq`.
pub fn queryWildcard(alloc: std.mem.Allocator, root: Value, pattern: []const u8): Value! {
    let segs = ManagedVec<[]const u8>.init(alloc);

    let pos: usize = 0;
    while (pos < pattern.len) {
        let end = pos;
        while (end < pattern.len && pattern[end] != '.') : (end += 1) {}
        if (end > pos) segs.push(pattern[pos..end])?;
        if (end >= pattern.len) break;
        pos = end + 1;
    }

    const out_seq = SeqData.create(alloc)?;
    errdefer {
        unsafe {
            out_seq.deinit(alloc);
            unsafe { alloc.destroy(out_seq); }
        }
    }
    queryWildcardStep(alloc, root, segs.items, 0, out_seq)?;
    return Value.fromSeqPtr(out_seq);
}

fn queryWildcardStep(
    alloc: std.mem.Allocator,
    cur: Value,
    segs: []const []const u8,
    idx: usize,
    out_seq: *SeqData!,
)! {
    if (idx >= segs.len) {
        const c = cur.clone(alloc)?;
        unsafe {
            SeqData.push(out_seq, alloc, c)?;
        }
        return;
    }
    const seg = segs[idx];
    if (bytesEq(seg, "*")) {
        if (items := cur.asSeqSlice()) {
            let i: usize = 0;
            while (i < items.len) : (i += 1) {
                queryWildcardStep(alloc, items[i], segs, idx + 1, out_seq)?;
            }
        } else if (ents := cur.asMapEntries()) {
            let i: usize = 0;
            while (i < ents.len) : (i += 1) {
                queryWildcardStep(alloc, ents[i].val, segs, idx + 1, out_seq)?;
            }
        }
        return;
    }

    if (cur.kind_val == ValueKind.Map && cur.map_ptr != null) {
        let found_opt: Value? = null;
        unsafe {
            found_opt = cur.map_ptr.?.getStr(seg);
        }
        if (found := found_opt) {
            queryWildcardStep(alloc, found, segs, idx + 1, out_seq)?;
        }
    } else if (cur.kind_val == ValueKind.Seq) {
        const elem_idx = std.fmt.parseInt(usize, seg, 10) catch return;
        if (items := cur.asSeqSlice()) {
            if (elem_idx < items.len) {
                queryWildcardStep(alloc, items[elem_idx], segs, idx + 1, out_seq)?;
            }
        }
    }
}

/// Recursively finds all values stored under `target_key` anywhere inside `root`.
pub fn findAllByKey(alloc: std.mem.Allocator, root: Value, target_key: []const u8): Value! {
    const out_seq = SeqData.create(alloc)?;
    errdefer {
        unsafe {
            out_seq.deinit(alloc);
            unsafe { alloc.destroy(out_seq); }
        }
    }
    findKeyRecursive(alloc, root, target_key, out_seq)?;
    return Value.fromSeqPtr(out_seq);
}

fn findKeyRecursive(alloc: std.mem.Allocator, cur: Value, target_key: []const u8, out_seq: *SeqData!)! {
    if (ents := cur.asMapEntries()) {
        let i: usize = 0;
        while (i < ents.len) : (i += 1) {
            if (ks := ents[i].key.asStr()) {
                if (bytesEq(ks, target_key)) {
                    const c = ents[i].val.clone(alloc)?;
                    unsafe {
                        SeqData.push(out_seq, alloc, c)?;
                    }
                }
            }
            findKeyRecursive(alloc, ents[i].val, target_key, out_seq)?;
        }
    } else if (items := cur.asSeqSlice()) {
        let i: usize = 0;
        while (i < items.len) : (i += 1) {
            findKeyRecursive(alloc, items[i], target_key, out_seq)?;
        }
    }
}

/// Flattens a nested map `{"a": {"b": 1}}` into a single-level map `{"a.b": 1}` using `sep`.
pub fn flattenMapValue(alloc: std.mem.Allocator, root: Value, sep: []const u8): Value! {
    const out = MapData.create(alloc)?;
    errdefer {
        unsafe {
            out.deinit(alloc);
            unsafe { alloc.destroy(out); }
        }
    }
    flattenMapRecursive(alloc, "", root, sep, out)?;
    return Value.fromMapPtr(out);
}

fn flattenMapRecursive(
    alloc: std.mem.Allocator,
    prefix: []const u8,
    cur: Value,
    sep: []const u8,
    out: *MapData!,
)! {
    if (ents := cur.asMapEntries()) {
        let i: usize = 0;
        while (i < ents.len) : (i += 1) {
            const ks = ents[i].key.asStr() ?? "<key>";
            const next_key = if (prefix.len == 0)
                unsafe { alloc.dupe(u8, ks) }?
            else
                std.fmt.allocPrint(alloc, "{s}{s}{s}", .{ prefix, sep, ks })?;
            defer { unsafe { alloc.free(next_key); } }

            if (ents[i].val.kind_val == ValueKind.Map && (ents[i].val.len() ?? 0) > 0) {
                flattenMapRecursive(alloc, next_key, ents[i].val, sep, out)?;
            } else {
                const cv = ents[i].val.clone(alloc)?;
                unsafe {
                    MapData.setStr(out, alloc, next_key, cv)?;
                }
            }
        }
    }
}

/// Filters a map to entries whose string keys start with `prefix`, optionally stripping `prefix`.
pub fn selectKeysByPrefix(
    alloc: std.mem.Allocator,
    map_val: Value,
    prefix: []const u8,
    strip_prefix: bool,
): Value! {
    const out = MapData.create(alloc)?;
    errdefer {
        unsafe {
            out.deinit(alloc);
            unsafe { alloc.destroy(out); }
        }
    }
    if (ents := map_val.asMapEntries()) {
        let i: usize = 0;
        while (i < ents.len) : (i += 1) {
            if (ks := ents[i].key.asStr()) {
                if (startsWith(ks, prefix)) {
                    const out_k = if (strip_prefix) ks[prefix.len..] else ks;
                    const cv = ents[i].val.clone(alloc)?;
                    unsafe {
                        out.setStr(alloc, out_k, cv)?;
                    }
                }
            }
        }
    }
    return Value.fromMapPtr(out);
}
