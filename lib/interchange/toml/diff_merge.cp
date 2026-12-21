// Source: crates.io/toml (https://github.com/toml-rs/toml)
// Structural TOML diffing, RFC 6902-style TOML patching, lossless CST patch application, and 3-way merge engine.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import { TomlValue, TomlValueKind, TomlTable, TomlArray } from "./map.cp";
import { tomlValueToEditValue, tomlTableToEditTable } from "./value.cp";
import { Key } from "./edit_key.cp";
import { EditValue } from "./edit_value.cp";
import { EditItem, EditTable } from "./edit_table.cp";
import { DocumentMut } from "./edit_document.cp";

/// Compile-time feature gate for TOML diff, patch, and 3-way merge engine.
const FEATURE_TOML_DIFF_MERGE: bool = true;

/// Kind of structural difference between two TOML documents.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum TomlDiffKind: u8 {
    /// Key was added in the right-hand document.
    Added = 0,
    /// Key was removed in the right-hand document.
    Removed = 1,
    /// Value at key was modified (same or different type).
    Replaced = 2,
    /// Value type changed (e.g. integer -> string or table -> scalar).
    TypeChanged = 3,
}

/// A single atomic diff entry between two TOML documents.
pub struct TomlDiffOp {
    /// Operation kind.
    pub kind: TomlDiffKind = .Replaced,
    /// Owned dotted path where the change occurred (e.g. `"package.version"`).
    pub path: []u8 = "",
    /// Previous value (present for `.Removed`, `.Replaced`, `.TypeChanged`).
    pub old_value: TomlValue? = null,
    /// New value (present for `.Added`, `.Replaced`, `.TypeChanged`).
    pub new_value: TomlValue? = null,

    /// Frees owned path and cloned values.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.path.len > 0) {
            unsafe { allocator.free(_.path); }
        }
        if (ov := _.old_value) {
            let mut_ov = ov;
            mut_ov.deinit(allocator);
        }
        if (nv := _.new_value) {
            let mut_nv = nv;
            mut_nv.deinit(allocator);
        }
    }
}

/// Collection of structural diff operations between two `TomlTable`s.
pub struct TomlDiff {
    /// Allocator owning `ops`.
    pub allocator: std.mem.Allocator,
    /// Ordered list of diff operations.
    pub ops: ManagedVec<TomlDiffOp>,

    /// Creates an empty `TomlDiff`.
    pub static fn init(allocator: std.mem.Allocator): TomlDiff {
        return TomlDiff{ allocator: allocator, ops: ManagedVec<TomlDiffOp>.init(allocator) };
    }

    /// Releases all diff operations.
    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.ops.items.len) {
            _.ops.items[i].deinit(_.allocator);
            i += 1;
        }
        _.ops.deinit();
    }

    /// Returns `true` if the two documents were structurally identical.
    pub fn isEmpty(): bool {
        return _.ops.items.len == 0;
    }

    /// Returns the total number of diff operations.
    pub fn len(): usize {
        return _.ops.items.len;
    }

    /// Counts operations of a given `TomlDiffKind`.
    pub fn countKind(kind: TomlDiffKind): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.ops.items.len) {
            if (_.ops.items[i].kind == kind) {
                count += 1;
            }
            i += 1;
        }
        return count;
    }

    /// Formats a human-readable summary of all diff operations.
    pub fn formatSummary(allocator: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(allocator);
        let i: usize = 0;
        while (i < _.ops.items.len) {
            let op = &_.ops.items[i];
            let prefix: []const u8 = "~ ";
            if (op.kind == .Added) {
                prefix = "+ ";
            } else if (op.kind == .Removed) {
                prefix = "- ";
            } else if (op.kind == .TypeChanged) {
                prefix = "! ";
            }
            try out.appendSlice(prefix);
            try out.appendSlice(op.path);
            try out.appendByte('\n');
            i += 1;
        }
        return try out.toOwnedSlice();
    }
}

/// Computes a structural `TomlDiff` transforming `left` into `right`.
@cfg(FEATURE_TOML_DIFF_MERGE)
pub fn diffTables(
    allocator: std.mem.Allocator,
    left: *const TomlTable,
    right: *const TomlTable,
): !TomlDiff {
    let diff = TomlDiff.init(allocator);
    errdefer diff.deinit();
    let prefix = OwnedBytes.init(allocator);
    try diffTablesRec(allocator, left, right, &prefix, &diff);
    return diff;
}

fn diffTablesRec(
    allocator: std.mem.Allocator,
    left: *const TomlTable,
    right: *const TomlTable,
    prefix: *OwnedBytes,
    diff: *TomlDiff,
): !void {
    // Pass 1: keys in left (removed, replaced, or recursively diffed)
    let i: usize = 0;
    while (i < left.slots.items.len) {
        let lslot = &left.slots.items[i];
        let saved_len = prefix.len;
        if (saved_len > 0) {
            try prefix.appendByte('.');
        }
        try prefix.appendSlice(lslot.key);

        if (ridx := right.indexOf(lslot.key)) {
            let rval = &right.slots.items[ridx].value;
            if (lslot.value.kind == .Table and rval.kind == .Table) {
                try diffTablesRec(allocator, &lslot.value.table_val, &rval.table_val, prefix, diff);
            } else if (lslot.value.kind != rval.kind) {
                let pdup = try unsafe { allocator.dupe(u8, prefix.asSlice()) };
                let old_c = try lslot.value.deepClone(allocator);
                let new_c = try rval.deepClone(allocator);
                try diff.ops.push(TomlDiffOp{
                    kind: .TypeChanged,
                    path: pdup,
                    old_value: old_c,
                    new_value: new_c,
                });
            } else if (!lslot.value.deepEql(*rval)) {
                let pdup = try unsafe { allocator.dupe(u8, prefix.asSlice()) };
                let old_c = try lslot.value.deepClone(allocator);
                let new_c = try rval.deepClone(allocator);
                try diff.ops.push(TomlDiffOp{
                    kind: .Replaced,
                    path: pdup,
                    old_value: old_c,
                    new_value: new_c,
                });
            }
        } else {
            let pdup = try unsafe { allocator.dupe(u8, prefix.asSlice()) };
            let old_c = try lslot.value.deepClone(allocator);
            try diff.ops.push(TomlDiffOp{
                kind: .Removed,
                path: pdup,
                old_value: old_c,
                new_value: null,
            });
        }
        prefix.len = saved_len;
        prefix.items = if (saved_len == 0) prefix.buf[0..0] else prefix.buf[0..saved_len];
        i += 1;
    }

    // Pass 2: keys only in right (added)
    let j: usize = 0;
    while (j < right.slots.items.len) {
        let rslot = &right.slots.items[j];
        if (!left.containsKey(rslot.key)) {
            let saved_len = prefix.len;
            if (saved_len > 0) {
                try prefix.appendByte('.');
            }
            try prefix.appendSlice(rslot.key);
            let pdup = try unsafe { allocator.dupe(u8, prefix.asSlice()) };
            let new_c = try rslot.value.deepClone(allocator);
            try diff.ops.push(TomlDiffOp{
                kind: .Added,
                path: pdup,
                old_value: null,
                new_value: new_c,
            });
            prefix.len = saved_len;
            prefix.items = if (saved_len == 0) prefix.buf[0..0] else prefix.buf[0..saved_len];
        }
        j += 1;
    }
}

/// Applies a `TomlDiff` patch to a `TomlTable` in place.
@cfg(FEATURE_TOML_DIFF_MERGE)
pub fn applyDiffToTable(
    allocator: std.mem.Allocator,
    target: *TomlTable,
    diff: *const TomlDiff,
): !usize {
    let applied: usize = 0;
    let i: usize = 0;
    while (i < diff.ops.items.len) {
        let op = &diff.ops.items[i];
        if (op.kind == .Removed) {
            if (removeDottedFromTable(allocator, target, op.path)) {
                applied += 1;
            }
        } else if (nv := op.new_value) {
            let cloned = try nv.deepClone(allocator);
            try setDottedInTable(allocator, target, op.path, cloned);
            applied += 1;
        }
        i += 1;
    }
    return applied;
}

/// Applies a `TomlDiff` losslessly to a `DocumentMut`, preserving comments and formatting on untouched keys.
@cfg(FEATURE_TOML_DIFF_MERGE)
pub fn applyDiffToDocument(
    allocator: std.mem.Allocator,
    doc: *DocumentMut,
    diff: *const TomlDiff,
): !usize {
    let applied: usize = 0;
    let i: usize = 0;
    while (i < diff.ops.items.len) {
        let op = &diff.ops.items[i];
        if (op.kind == .Removed) {
            if (removeDottedFromEditTable(allocator, &doc.root, op.path)) {
                applied += 1;
            }
        } else if (nv := op.new_value) {
            let item: EditItem = EditItem.none();
            if (nv.kind == .Table) {
                let et = try tomlTableToEditTable(allocator, &nv.table_val);
                item = EditItem.fromTable(et);
            } else {
                let ev = try tomlValueToEditValue(allocator, &nv);
                item = EditItem.fromValue(ev);
            }
            try setDottedInEditTable(allocator, &doc.root, op.path, item);
            applied += 1;
        }
        i += 1;
    }
    return applied;
}

/// Removes a dotted key path from a `TomlTable`, returning `true` if found and removed.
fn removeDottedFromTable(allocator: std.mem.Allocator, root: *TomlTable, path: []const u8): bool {
    let cur: *TomlTable = root;
    let start: usize = 0;
    let i: usize = 0;
    while (i <= path.len) {
        if (i == path.len or path[i] == '.') {
            let seg = path[start..i];
            if (i == path.len) {
                if (removed := cur.remove(seg)) {
                    let mut_r = removed;
                    mut_r.deinit(allocator);
                    return true;
                }
                return false;
            }
            if (next_v := cur.getMut(seg)) {
                if (next_v.kind == .Table) {
                    cur = &next_v.table_val;
                    start = i + 1;
                } else {
                    return false;
                }
            } else {
                return false;
            }
        }
        i += 1;
    }
    return false;
}

/// Sets a dotted key path in a `TomlTable`, creating intermediate tables as needed.
fn setDottedInTable(allocator: std.mem.Allocator, root: *TomlTable, path: []const u8, value: TomlValue): !void {
    let cur: *TomlTable = root;
    let start: usize = 0;
    let i: usize = 0;
    while (i <= path.len) {
        if (i == path.len or path[i] == '.') {
            let seg = path[start..i];
            if (i == path.len) {
                let kdup = try unsafe { allocator.dupe(u8, seg) };
                if (old := try cur.insert(allocator, kdup, value)) {
                    let mut_old = old;
                    mut_old.deinit(allocator);
                }
                return;
            }
            if (next_v := cur.getMut(seg)) {
                if (next_v.kind != .Table) {
                    next_v.deinit(allocator);
                    *next_v = TomlValue.emptyTable();
                }
                cur = &next_v.table_val;
            } else {
                let kdup = try unsafe { allocator.dupe(u8, seg) };
                * = try cur.insert(allocator, kdup, TomlValue.emptyTable());
                if (created := cur.getMut(seg)) {
                    cur = &created.table_val;
                } else {
                    return;
                }
            }
            start = i + 1;
        }
        i += 1;
    }
}

/// Removes a dotted key path from an `EditTable`, preserving all sibling comments and decor.
fn removeDottedFromEditTable(allocator: std.mem.Allocator, root: *EditTable, path: []const u8): bool {
    let cur: *EditTable = root;
    let start: usize = 0;
    let i: usize = 0;
    while (i <= path.len) {
        if (i == path.len or path[i] == '.') {
            let seg = path[start..i];
            if (i == path.len) {
                if (removed := cur.remove(seg)) {
                    let mut_r = removed;
                    mut_r.deinit(allocator);
                    return true;
                }
                return false;
            }
            if (next_item := cur.getMut(seg)) {
                if (next_item.kind == .Table) {
                    cur = &next_item.table_val;
                    start = i + 1;
                } else {
                    return false;
                }
            } else {
                return false;
            }
        }
        i += 1;
    }
    return false;
}

/// Sets a dotted key path in an `EditTable`, preserving existing key decor when updating in place.
fn setDottedInEditTable(allocator: std.mem.Allocator, root: *EditTable, path: []const u8, item: EditItem): !void {
    let cur: *EditTable = root;
    let start: usize = 0;
    let i: usize = 0;
    while (i <= path.len) {
        if (i == path.len or path[i] == '.') {
            let seg = path[start..i];
            if (i == path.len) {
                let kdup = try unsafe { allocator.dupe(u8, seg) };
                if (old := try cur.insert(allocator, kdup, item)) {
                    let mut_old = old;
                    mut_old.deinit(allocator);
                }
                return;
            }
            if (next_item := cur.getMut(seg)) {
                if (next_item.kind != .Table) {
                    next_item.deinit(allocator);
                    *next_item = EditItem.fromTable(EditTable.new());
                }
                cur = &next_item.table_val;
            } else {
                let kdup = try unsafe { allocator.dupe(u8, seg) };
                * = try cur.insert(allocator, kdup, EditItem.fromTable(EditTable.new()));
                if (created := cur.getMut(seg)) {
                    cur = &created.table_val;
                } else {
                    return;
                }
            }
            start = i + 1;
        }
        i += 1;
    }
}

/// Conflict resolution policy for 3-way TOML merging.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum TomlMergeStrategy: u8 {
    /// Prefer `ours` on conflict and record the conflict.
    PreferOurs = 0,
    /// Prefer `theirs` on conflict and record the conflict.
    PreferTheirs = 1,
    /// Keep `base` on conflict and record the conflict.
    PreferBase = 2,
}

/// Record of a 3-way merge conflict at a specific dotted key path.
pub struct TomlMergeConflict {
    /// Owned dotted path where `ours` and `theirs` diverged from `base`.
    pub path: []u8 = "",
    /// Description of the conflict.
    pub reason: []const u8 = "both sides modified key differently",
}

/// Result of a 3-way merge (`mergeThreeWay`).
pub struct TomlThreeWayResult {
    /// Allocator owning `merged` and `conflicts`.
    pub allocator: std.mem.Allocator,
    /// Resulting merged `TomlTable`.
    pub merged: TomlTable = TomlTable{},
    /// List of conflicts encountered (empty if clean merge).
    pub conflicts: ManagedVec<TomlMergeConflict>,

    /// Frees the merged table and conflict list.
    pub fn deinit(*_) {
        _.merged.deinit(_.allocator);
        let i: usize = 0;
        while (i < _.conflicts.items.len) {
            unsafe { _.allocator.free(_.conflicts.items[i].path); }
            i += 1;
        }
        _.conflicts.deinit();
    }

    /// Returns `true` if the 3-way merge completed with zero conflicts.
    pub fn isClean(): bool {
        return _.conflicts.items.len == 0;
    }
}

/// Performs a structural 3-way merge of `ours` and `theirs` relative to common ancestor `base`.
@cfg(FEATURE_TOML_DIFF_MERGE)
pub fn mergeThreeWay(
    allocator: std.mem.Allocator,
    base: *const TomlTable,
    ours: *const TomlTable,
    theirs: *const TomlTable,
    strategy: TomlMergeStrategy,
): !TomlThreeWayResult {
    let merged = try ours.deepClone(allocator);
    errdefer merged.deinit(allocator);

    let diff_ours = try diffTables(allocator, base, ours);
    defer diff_ours.deinit();
    let diff_theirs = try diffTables(allocator, base, theirs);
    defer diff_theirs.deinit();

    let conflicts = ManagedVec<TomlMergeConflict>.init(allocator);

    // Apply every operation from `diff_theirs`, detecting conflicts against `diff_ours`
    let i: usize = 0;
    while (i < diff_theirs.ops.items.len) {
        let top = &diff_theirs.ops.items[i];
        let ours_conflict_idx: usize? = null;
        let j: usize = 0;
        while (j < diff_ours.ops.items.len) {
            if (std.mem.eql(u8, diff_ours.ops.items[j].path, top.path)) {
                ours_conflict_idx = j;
                break;
            }
            j += 1;
        }

        if (oidx := ours_conflict_idx) {
            let oop = &diff_ours.ops.items[oidx];
            let identical = oop.kind == top.kind and optionalValueEql(oop.new_value, top.new_value);
            if (!identical) {
                let pdup = try unsafe { allocator.dupe(u8, top.path) };
                try conflicts.push(TomlMergeConflict{
                    path: pdup,
                    reason: "divergent modification in ours and theirs",
                });
                if (strategy == .PreferTheirs) {
                    try applySingleOp(allocator, &merged, top);
                } else if (strategy == .PreferBase) {
                    if (ov := top.old_value) {
                        let c = try ov.deepClone(allocator);
                        try setDottedInTable(allocator, &merged, top.path, c);
                    } else {
                        * = removeDottedFromTable(allocator, &merged, top.path);
                    }
                }
            }
        } else {
            try applySingleOp(allocator, &merged, top);
        }
        i += 1;
    }

    return TomlThreeWayResult{
        allocator: allocator,
        merged: merged,
        conflicts: conflicts,
    };
}

/// Applies one `TomlDiffOp` to `target`.
fn applySingleOp(allocator: std.mem.Allocator, target: *TomlTable, op: *const TomlDiffOp): !void {
    if (op.kind == .Removed) {
        * = removeDottedFromTable(allocator, target, op.path);
    } else if (nv := op.new_value) {
        let cloned = try nv.deepClone(allocator);
        try setDottedInTable(allocator, target, op.path, cloned);
    }
}

/// Compares two optional `TomlValue`s for deep structural equality.
fn optionalValueEql(a: TomlValue?, b: TomlValue?): bool {
    if (av := a) {
        if (bv := b) {
            return av.deepEql(bv);
        }
        return false;
    }
    return b == null;
}

/// Computes a deterministic 64-bit FNV-1a structural fingerprint of a `TomlTable` (order-independent on keys).
@cfg(FEATURE_TOML_DIFF_MERGE)
pub fn computeTableFingerprint(table: *const TomlTable): u64 {
    let acc: u64 = 14695981039346656037;
    let i: usize = 0;
    while (i < table.slots.items.len) {
        let slot = &table.slots.items[i];
        let entry_h = fnv1aBytes(slot.key, 14695981039346656037);
        entry_h = hashTomlValue(&slot.value, entry_h);
        // XOR-combine for key-order independence
        acc = acc ^ entry_h;
        i += 1;
    }
    return acc;
}

fn fnv1aBytes(bytes: []const u8, seed: u64): u64 {
    let h = seed;
    let i: usize = 0;
    while (i < bytes.len) {
        h = (h ^ (bytes[i] as u64)) *% 1099511628211;
        i += 1;
    }
    return h;
}

fn hashTomlValue(v: *const TomlValue, seed: u64): u64 {
    let h = (seed ^ (@intFromEnum(v.kind) as u64)) *% 1099511628211;
    switch (v.kind) {
        .String => return fnv1aBytes(v.str_val, h),
        .Boolean => return (h ^ (if (v.bool_val) { 1 as u64 } else { 0 as u64 })) *% 1099511628211,
        .Integer => {
            let bits: u64 = @bitCast(v.int_val);
            return (h ^ bits) *% 1099511628211;
        },
        .Float => {
            let bits: u64 = @bitCast(v.float_val);
            return (h ^ bits) *% 1099511628211;
        },
        .Datetime => {
            if (d := v.datetime_val.date) {
                h = (h ^ (d.year as u64)) *% 1099511628211;
                h = (h ^ (d.month as u64)) *% 1099511628211;
                h = (h ^ (d.day as u64)) *% 1099511628211;
            }
            if (t := v.datetime_val.time) {
                h = (h ^ (t.hour as u64)) *% 1099511628211;
                h = (h ^ (t.minute as u64)) *% 1099511628211;
                h = (h ^ (t.secondOrZero() as u64)) *% 1099511628211;
            }
            return h;
        },
        .Array => {
            let i: usize = 0;
            while (i < v.array_val.items.len) {
                h = hashTomlValue(&v.array_val.items[i], h);
                i += 1;
            }
            return h;
        },
        .Table => return h ^ computeTableFingerprint(&v.table_val),
    }
}
