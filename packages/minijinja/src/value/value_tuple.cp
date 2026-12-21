// Typed tuple helpers, fluent `ValueBuilder`, deep path access (`a.b[0].c`),
// deep merge, structural diff, and deterministic value hashing for MiniJinja.
// Ported from `minijinja@3.1.0/src/value/{tuple.rs, type_erase.rs}` & value utilities.

const std = @import("std");
import { bytesEq } from "cap:bin";
import { isDigit } from "cap:ascii";
import { MjError, ErrorKind, Result } from "../error.cp";
import { Value, ValueKind, NumberKind, SeqData, MapData } from "./value_core.cp";

/// 2-element typed value tuple.
pub struct ValuePair {
    first: Value = Value.none(),
    second: Value = Value.none(),

    pub static fn init(a: Value, b: Value): ValuePair {
        return ValuePair{ first: a, second: b };
    }

    pub fn toSeqValue(alloc: std.mem.Allocator): Value! {
        const seq = SeqData.create(alloc)?;
        errdefer {
            unsafe {
                seq.deinit(alloc);
                unsafe { alloc.destroy(seq); }
            }
        }
        unsafe {
            seq.push(alloc, _.first.clone(alloc)?)?;
            seq.push(alloc, _.second.clone(alloc)?)?;
        }
        return Value.fromSeqPtr(seq);
    }

    pub static fn fromValue(alloc: std.mem.Allocator, val: Value): Result(ValuePair) {
        const items = val.asSeqSlice() ?? return Result(ValuePair){ .Err = MjError.new(ErrorKind.CannotUnpack, "expected 2-tuple sequence") };
        if (items.len != 2) return Result(ValuePair){ .Err = MjError.new(ErrorKind.CannotUnpack, "expected sequence of length 2") };
        const a = items[0].clone(alloc) catch return Result(ValuePair){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        const b = items[1].clone(alloc) catch {
            let ta = a;
            ta.deinit(alloc);
            return Result(ValuePair){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        return Result(ValuePair){ .Ok = ValuePair{ first: a, second: b } };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.first.deinit(alloc);
        _.second.deinit(alloc);
    }
}

/// 3-element typed value tuple.
pub struct ValueTriple {
    first: Value = Value.none(),
    second: Value = Value.none(),
    third: Value = Value.none(),

    pub static fn init(a: Value, b: Value, c: Value): ValueTriple {
        return ValueTriple{ first: a, second: b, third: c };
    }

    pub fn toSeqValue(alloc: std.mem.Allocator): Value! {
        const seq = SeqData.create(alloc)?;
        errdefer {
            unsafe {
                seq.deinit(alloc);
                unsafe { alloc.destroy(seq); }
            }
        }
        unsafe {
            seq.push(alloc, _.first.clone(alloc)?)?;
            seq.push(alloc, _.second.clone(alloc)?)?;
            seq.push(alloc, _.third.clone(alloc)?)?;
        }
        return Value.fromSeqPtr(seq);
    }

    pub static fn fromValue(alloc: std.mem.Allocator, val: Value): Result(ValueTriple) {
        const items = val.asSeqSlice() ?? return Result(ValueTriple){ .Err = MjError.new(ErrorKind.CannotUnpack, "expected 3-tuple sequence") };
        if (items.len != 3) return Result(ValueTriple){ .Err = MjError.new(ErrorKind.CannotUnpack, "expected sequence of length 3") };
        const a = items[0].clone(alloc) catch return Result(ValueTriple){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        const b = items[1].clone(alloc) catch {
            let ta = a;
            ta.deinit(alloc);
            return Result(ValueTriple){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        const c = items[2].clone(alloc) catch {
            let ta = a;
            let tb = b;
            ta.deinit(alloc);
            tb.deinit(alloc);
            return Result(ValueTriple){ .Err = MjError.new(ErrorKind.InternalError, "out of memory") };
        };
        return Result(ValueTriple){ .Ok = ValueTriple{ first: a, second: b, third: c } };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.first.deinit(alloc);
        _.second.deinit(alloc);
        _.third.deinit(alloc);
    }
}

/// Deterministic 64-bit FNV-1a hash of any `Value` (consistent across numbers, strings, seqs, maps).
pub fn hashValue(val: Value): u64 {
    return hashValueWithSeed(val, 0xcbf29ce484222325);
}

fn fnvMixByte(h: u64, b: u8): u64 {
    return (h ^ u64(b)) *% 0x100000001b3;
}

fn fnvMixU64(h: u64, v: u64): u64 {
    let acc = h;
    let x = v;
    let i: usize = 0;
    while (i < 8) : (i += 1) {
        acc = fnvMixByte(acc, (x & 0xFF) as u8);
        x >>= 8;
    }
    return acc;
}

fn hashValueWithSeed(val: Value, seed: u64): u64 {
    let h = fnvMixByte(seed, @intFromEnum(val.kind_val));
    switch (val.kind_val) {
        .Undefined, .None => return h,
        .Bool => return fnvMixByte(h, if (val.bool_val) 1 else 0),
        .Number => {
            switch (val.num_kind) {
                .I64 => return fnvMixU64(h, @bitCast(val.i64_val)),
                .U64 => return fnvMixU64(h, val.u64_val),
                .F64 => return fnvMixU64(h, @bitCast(val.f64_val)),
            }
        },
        .String, .Bytes => {
            let i: usize = 0;
            while (i < val.str_val.len) : (i += 1) {
                h = fnvMixByte(h, val.str_val[i]);
            }
            return h;
        },
        .Seq => {
            if (items := val.asSeqSlice()) {
                h = fnvMixU64(h, u64(items.len));
                let i: usize = 0;
                while (i < items.len) : (i += 1) {
                    h = hashValueWithSeed(items[i], h);
                }
            }
            return h;
        },
        .Map => {
            if (entries := val.asMapEntries()) {
                h = fnvMixU64(h, u64(entries.len));
                // Order-independent XOR mixing of entry hashes
                let acc: u64 = 0;
                let i: usize = 0;
                while (i < entries.len) : (i += 1) {
                    const kh = hashValueWithSeed(entries[i].key, 0x9e3779b97f4a7c15);
                    const vh = hashValueWithSeed(entries[i].val, kh);
                    acc ^= vh;
                }
                h = fnvMixU64(h, acc);
            }
            return h;
        },
        .Object => {
            h = fnvMixByte(h, @intFromEnum(val.obj_kind));
            return fnvMixU64(h, u64(val.obj_id));
        },
    }
}

/// Deep-merges two `Value`s: when both are maps, recursively merges nested maps with `overlay`
/// overriding `base`. For non-map values, returns a clone of `overlay`.
pub fn deepMergeValues(alloc: std.mem.Allocator, base: Value, overlay: Value): Value! {
    if (base.kind_val != ValueKind.Map || overlay.kind_val != ValueKind.Map) {
        return overlay.clone(alloc);
    }
    const merged = MapData.create(alloc)?;
    errdefer {
        unsafe {
            merged.deinit(alloc);
            unsafe { alloc.destroy(merged); }
        }
    }
    if (b_ents := base.asMapEntries()) {
        let i: usize = 0;
        while (i < b_ents.len) : (i += 1) {
            let ck = b_ents[i].key.clone(alloc)?;
            const cv = b_ents[i].val.clone(alloc)?;
            unsafe {
                merged.set(alloc, ck, cv)?;
            }
        }
    }
    if (o_ents := overlay.asMapEntries()) {
        let i: usize = 0;
        while (i < o_ents.len) : (i += 1) {
            const o_key = o_ents[i].key;
            const o_val = o_ents[i].val;
            let existing: Value? = null;
            unsafe {
                existing = merged.get(o_key);
            }
            if (ex := existing) {
                if (ex.kind_val == ValueKind.Map && o_val.kind_val == ValueKind.Map) {
                    const sub = deepMergeValues(alloc, ex, o_val)?;
                    let ck = o_key.clone(alloc)?;
                    unsafe {
                        merged.set(alloc, ck, sub)?;
                    }
                    continue;
                }
            }
            let ck = o_key.clone(alloc)?;
            const cv = o_val.clone(alloc)?;
            unsafe {
                merged.set(alloc, ck, cv)?;
            }
        }
    }
    return Value.fromMapPtr(merged);
}

/// Resolves a path expression like `"user.addresses[0].city"` against a nested `Value`.
/// Returns a cloned owned `Value`, or `Value.undefinedVal()` if any segment is missing.
pub fn resolveValuePath(alloc: std.mem.Allocator, root: Value, path: []const u8): Value! {
    let cur = root.clone(alloc)?;
    let pos: usize = 0;
    while (pos < path.len) {
        if (path[pos] == '.') {
            pos += 1;
            continue;
        }
        if (path[pos] == '[') {
            pos += 1;
            const num_start = pos;
            while (pos < path.len && path[pos] != ']') : (pos += 1) {}
            const idx_slice = path[num_start..pos];
            if (pos < path.len && path[pos] == ']') pos += 1;

            const idx_val = std.fmt.parseInt(i64, idx_slice, 10) catch {
                cur.deinit(alloc);
                return Value.undefinedVal();
            };
            if (items := cur.asSeqSlice()) {
                let norm = idx_val;
                if (norm < 0) norm += (items.len as i64);
                if (norm < 0 || norm >= (items.len as i64)) {
                    cur.deinit(alloc);
                    return Value.undefinedVal();
                }
                const next = items[usize(norm)].clone(alloc)?;
                cur.deinit(alloc);
                cur = next;
                continue;
            }
            cur.deinit(alloc);
            return Value.undefinedVal();
        }
        const seg_start = pos;
        while (pos < path.len && path[pos] != '.' && path[pos] != '[') : (pos += 1) {}
        const seg = path[seg_start..pos];
        if (seg.len == 0) continue;

        if (cur.kind_val == ValueKind.Map && cur.map_ptr != null) {
            let found_opt: Value? = null;
            unsafe {
                found_opt = cur.map_ptr.?.getStr(seg);
            }
            if (found := found_opt) {
                const next = found.clone(alloc)?;
                cur.deinit(alloc);
                cur = next;
                continue;
            }
        }
        cur.deinit(alloc);
        return Value.undefinedVal();
    }
    return cur;
}

/// Kind of structural difference between two `Value` trees.
pub enum DiffKind {
    Added,
    Removed,
    Changed,
}

/// A single structural diff entry produced by `diffValues`.
pub struct ValueDiffEntry {
    path: []u8,
    kind: DiffKind,
    old_val: Value = Value.undefinedVal(),
    new_val: Value = Value.undefinedVal(),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.path); }
        _.old_val.deinit(alloc);
        _.new_val.deinit(alloc);
    }
}

/// Computes a structural diff between two `Value` trees.
pub fn diffValues(
    alloc: std.mem.Allocator,
    old_v: Value,
    new_v: Value,
): std.ArrayListUnmanaged(ValueDiffEntry)! {
    let diffs: std.ArrayListUnmanaged(ValueDiffEntry) = .empty;
    errdefer {
        let i: usize = 0;
        while (i < diffs.items.len) : (i += 1) diffs.items[i].deinit(alloc);
        diffs.deinit(alloc);
    }
    diffRecursive(alloc, "", old_v, new_v, *diffs)?;
    return diffs;
}

fn diffRecursive(
    alloc: std.mem.Allocator,
    prefix: []const u8,
    old_v: Value,
    new_v: Value,
    out: *std.ArrayListUnmanaged(ValueDiffEntry),
)! {
    if (old_v.basicEql(new_v)) return;
    if (old_v.kind_val == ValueKind.Map && new_v.kind_val == ValueKind.Map) {
        const old_ents = old_v.asMapEntries() ?? &.{};
        const new_ents = new_v.asMapEntries() ?? &.{};
        // Check removed or changed keys
        let i: usize = 0;
        while (i < old_ents.len) : (i += 1) {
            const kname = old_ents[i].key.asStr() ?? "<key>";
            const child_path = if (prefix.len == 0)
                unsafe { alloc.dupe(u8, kname) }?
            else
                std.fmt.allocPrint(alloc, "{s}.{s}", .{ prefix, kname })?;
            defer { unsafe { alloc.free(child_path); } }

            let found_new: Value? = null;
            if (new_v.map_ptr != null) {
                unsafe {
                    found_new = new_v.map_ptr.?.get(old_ents[i].key);
                }
            }
            if (nv := found_new) {
                diffRecursive(alloc, child_path, old_ents[i].val, nv, out)?;
            } else {
                out.append(alloc, ValueDiffEntry{
                    path: unsafe { alloc.dupe(u8, child_path) }?,
                    kind: DiffKind.Removed,
                    old_val: old_ents[i].val.clone(alloc)?,
                    new_val: Value.undefinedVal(),
                })?;
            }
        }
        // Check added keys
        let j: usize = 0;
        while (j < new_ents.len) : (j += 1) {
            let found_old = false;
            if (old_v.map_ptr != null) {
                unsafe {
                    found_old = old_v.map_ptr.?.get(new_ents[j].key) != null;
                }
            }
            if (!found_old) {
                const kname = new_ents[j].key.asStr() ?? "<key>";
                const child_path = if (prefix.len == 0)
                    unsafe { alloc.dupe(u8, kname) }?
                else
                    std.fmt.allocPrint(alloc, "{s}.{s}", .{ prefix, kname })?;
                out.append(alloc, ValueDiffEntry{
                    path: child_path,
                    kind: DiffKind.Added,
                    old_val: Value.undefinedVal(),
                    new_val: new_ents[j].val.clone(alloc)?,
                })?;
            }
        }
        return;
    }

    out.append(alloc, ValueDiffEntry{
        path: unsafe { alloc.dupe(u8, if (prefix.len == 0) "$" else prefix) }?,
        kind: DiffKind.Changed,
        old_val: old_v.clone(alloc)?,
        new_val: new_v.clone(alloc)?,
    })?;
}
