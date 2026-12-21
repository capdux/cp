// Source: crates.io/toml (https://github.com/toml-rs/toml)
// Functional & relational algebra for `TomlTable` and `TomlArray`: projection, omission, filtering, set ops, deep search, and metrics.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import { TomlValue, TomlValueKind, TomlTable, TomlArray } from "./map.cp";

/// Compile-time feature gate for `TomlTable` & `TomlArray` functional/relational utilities.
const FEATURE_TOML_TABLE_OPS: bool = true;

/// Structural metrics computed across a `TomlTable` tree.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct TomlTableMetrics {
    /// Total number of tables (including root).
    pub table_count: usize = 0,
    /// Total number of arrays.
    pub array_count: usize = 0,
    /// Total number of leaf scalar entries.
    pub scalar_count: usize = 0,
    /// Total number of string values.
    pub string_count: usize = 0,
    /// Total UTF-8 bytes across all string values.
    pub total_string_bytes: usize = 0,
    /// Total number of integer values.
    pub int_count: usize = 0,
    /// Total number of float values.
    pub float_count: usize = 0,
    /// Total number of boolean values.
    pub bool_count: usize = 0,
    /// Total number of datetime values.
    pub datetime_count: usize = 0,
    /// Maximum nesting depth observed.
    pub max_depth: usize = 0,
    /// Total key-value slots across all tables.
    pub total_keys: usize = 0,

    /// Computes complete structural metrics for `table`.
    pub static fn compute(table: *const TomlTable): TomlTableMetrics {
        let m = TomlTableMetrics{};
        collectTableMetrics(table, 1, &m);
        return m;
    }
}

fn collectTableMetrics(table: *const TomlTable, depth: usize, m: *TomlTableMetrics) {
    m.table_count += 1;
    if (depth > m.max_depth) {
        m.max_depth = depth;
    }
    m.total_keys += table.slots.items.len;
    let i: usize = 0;
    while (i < table.slots.items.len) {
        collectValueMetrics(&table.slots.items[i].value, depth, m);
        i += 1;
    }
}

fn collectValueMetrics(val: *const TomlValue, depth: usize, m: *TomlTableMetrics) {
    switch (val.kind) {
        .String => {
            m.scalar_count += 1;
            m.string_count += 1;
            m.total_string_bytes += val.str_val.len;
        },
        .Integer => {
            m.scalar_count += 1;
            m.int_count += 1;
        },
        .Float => {
            m.scalar_count += 1;
            m.float_count += 1;
        },
        .Boolean => {
            m.scalar_count += 1;
            m.bool_count += 1;
        },
        .Datetime => {
            m.scalar_count += 1;
            m.datetime_count += 1;
        },
        .Array => {
            m.array_count += 1;
            if (depth + 1 > m.max_depth) {
                m.max_depth = depth + 1;
            }
            let i: usize = 0;
            while (i < val.array_val.items.len) {
                collectValueMetrics(&val.array_val.items[i], depth + 1, m);
                i += 1;
            }
        },
        .Table => collectTableMetrics(&val.table_val, depth + 1, m),
    }
}

/// Projects `table` into a new `TomlTable` containing only the top-level keys listed in `keep_keys`.
@cfg(FEATURE_TOML_TABLE_OPS)
pub fn projectKeys(
    allocator: std.mem.Allocator,
    table: *const TomlTable,
    keep_keys: []const []const u8,
): !TomlTable {
    let out = TomlTable.new();
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < keep_keys.len) {
        let key = keep_keys[i];
        if (idx := table.indexOf(key)) {
            let kdup = try unsafe { allocator.dupe(u8, key) };
            let vdup = try table.slots.items[idx].value.deepClone(allocator);
            * = try out.insert(allocator, kdup, vdup);
        }
        i += 1;
    }
    return out;
}

/// Clones `table` omitting any top-level keys listed in `drop_keys`.
@cfg(FEATURE_TOML_TABLE_OPS)
pub fn omitKeys(
    allocator: std.mem.Allocator,
    table: *const TomlTable,
    drop_keys: []const []const u8,
): !TomlTable {
    let out = TomlTable.new();
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < table.slots.items.len) {
        let slot = &table.slots.items[i];
        if (!sliceContainsStr(drop_keys, slot.key)) {
            let kdup = try unsafe { allocator.dupe(u8, slot.key) };
            let vdup = try slot.value.deepClone(allocator);
            * = try out.insert(allocator, kdup, vdup);
        }
        i += 1;
    }
    return out;
}

/// Clones `table` retaining only entries whose value kind matches `target_kind`.
@cfg(FEATURE_TOML_TABLE_OPS)
pub fn filterByKind(
    allocator: std.mem.Allocator,
    table: *const TomlTable,
    target_kind: TomlValueKind,
): !TomlTable {
    let out = TomlTable.new();
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < table.slots.items.len) {
        let slot = &table.slots.items[i];
        if (slot.value.kind == target_kind) {
            let kdup = try unsafe { allocator.dupe(u8, slot.key) };
            let vdup = try slot.value.deepClone(allocator);
            * = try out.insert(allocator, kdup, vdup);
        }
        i += 1;
    }
    return out;
}

/// Clones `table` retaining only top-level keys starting with `prefix`.
@cfg(FEATURE_TOML_TABLE_OPS)
pub fn retainKeyPrefix(
    allocator: std.mem.Allocator,
    table: *const TomlTable,
    prefix: []const u8,
    strip_prefix: bool,
): !TomlTable {
    let out = TomlTable.new();
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < table.slots.items.len) {
        let slot = &table.slots.items[i];
        if (std.mem.startsWith(u8, slot.key, prefix)) {
            let new_key = if (strip_prefix) { slot.key[prefix.len..slot.key.len] } else { slot.key };
            let kdup = try unsafe { allocator.dupe(u8, new_key) };
            let vdup = try slot.value.deepClone(allocator);
            * = try out.insert(allocator, kdup, vdup);
        }
        i += 1;
    }
    return out;
}

/// Deduplicates `arr` in place using deep structural equality, preserving first-occurrence order.
@cfg(FEATURE_TOML_TABLE_OPS)
pub fn dedupeArrayInPlace(allocator: std.mem.Allocator, arr: *TomlArray): usize {
    let removed: usize = 0;
    let i: usize = 0;
    while (i < arr.items.len) {
        let j = i + 1;
        while (j < arr.items.len) {
            if (arr.items[i].deepEql(arr.items[j])) {
                if (dup := arr.orderedRemove(j)) {
                    let mut_dup = dup;
                    mut_dup.deinit(allocator);
                }
                removed += 1;
            } else {
                j += 1;
            }
        }
        i += 1;
    }
    return removed;
}

/// Returns a new `TomlArray` containing the structural union of `a` and `b` (no duplicates).
@cfg(FEATURE_TOML_TABLE_OPS)
pub fn unionArrays(
    allocator: std.mem.Allocator,
    a: *const TomlArray,
    b: *const TomlArray,
): !TomlArray {
    let out = ManagedVec<TomlValue>.init(allocator);
    errdefer out.deinit();
    let i: usize = 0;
    while (i < a.items.len) {
        if (!arrayContainsValue(&out, &a.items[i])) {
            out.push(try a.items[i].deepClone(allocator)) catch return error.OutOfMemory;
        }
        i += 1;
    }
    let j: usize = 0;
    while (j < b.items.len) {
        if (!arrayContainsValue(&out, &b.items[j])) {
            out.push(try b.items[j].deepClone(allocator)) catch return error.OutOfMemory;
        }
        j += 1;
    }
    return out;
}

/// Returns a new `TomlArray` containing the structural intersection of `a` and `b`.
@cfg(FEATURE_TOML_TABLE_OPS)
pub fn intersectArrays(
    allocator: std.mem.Allocator,
    a: *const TomlArray,
    b: *const TomlArray,
): !TomlArray {
    let out = ManagedVec<TomlValue>.init(allocator);
    errdefer out.deinit();
    let i: usize = 0;
    while (i < a.items.len) {
        if (arrayContainsValue(b, &a.items[i]) and !arrayContainsValue(&out, &a.items[i])) {
            out.push(try a.items[i].deepClone(allocator)) catch return error.OutOfMemory;
        }
        i += 1;
    }
    return out;
}

/// Returns `true` if `arr` contains an element deeply equal to `needle`.
pub fn arrayContainsValue(arr: *const TomlArray, needle: *const TomlValue): bool {
    let i: usize = 0;
    while (i < arr.items.len) {
        if (arr.items[i].deepEql(needle.*)) {
            return true;
        }
        i += 1;
    }
    return false;
}

/// Recursively replaces every occurrence of substring `from` with `to` in all string values inside `table`.
@cfg(FEATURE_TOML_TABLE_OPS)
pub fn replaceAllStringsInTable(
    allocator: std.mem.Allocator,
    table: *TomlTable,
    needle: []const u8,
    replacement: []const u8,
): !usize {
    if (needle.len == 0) {
        return 0;
    }
    let replacements: usize = 0;
    let i: usize = 0;
    while (i < table.slots.items.len) {
        replacements += try replaceAllStringsInValue(allocator, &table.slots.items[i].value, needle, replacement);
        i += 1;
    }
    return replacements;
}

fn replaceAllStringsInValue(
    allocator: std.mem.Allocator,
    val: *TomlValue,
    needle: []const u8,
    replacement: []const u8,
): !usize {
    if (val.kind == .String) {
        let s = val.str_val;
        if (std.mem.indexOf(u8, s, needle) == null) {
            return 0;
        }
        let buf = OwnedBytes.init(allocator);
        errdefer buf.deinit();
        let pos: usize = 0;
        let count: usize = 0;
        while (pos < s.len) {
            if (pos + needle.len <= s.len and std.mem.eql(u8, s[pos..pos + needle.len], needle)) {
                buf.appendSlice(replacement) catch return error.OutOfMemory;
                pos += needle.len;
                count += 1;
            } else {
                buf.appendByte(s[pos]) catch return error.OutOfMemory;
                pos += 1;
            }
        }
        val.str_val = buf.toOwnedSlice() catch return error.OutOfMemory;
        return count;
    }
    if (val.kind == .Array) {
        let total: usize = 0;
        let i: usize = 0;
        while (i < val.array_val.items.len) {
            total += try replaceAllStringsInValue(allocator, &val.array_val.items[i], needle, replacement);
            i += 1;
        }
        return total;
    }
    if (val.kind == .Table) {
        return try replaceAllStringsInTable(allocator, &val.table_val, needle, replacement);
    }
    return 0;
}

/// Recursively collects all leaf values whose key equals `target_key` into `out`.
@cfg(FEATURE_TOML_TABLE_OPS)
pub fn findAllByKey(
    allocator: std.mem.Allocator,
    table: *const TomlTable,
    target_key: []const u8,
    out: *ManagedVec<*const TomlValue>,
): !void {
    let i: usize = 0;
    while (i < table.slots.items.len) {
        let slot = &table.slots.items[i];
        if (std.mem.eql(u8, slot.key, target_key)) {
            out.push(&slot.value) catch return error.OutOfMemory;
        }
        if (slot.value.kind == .Table) {
            try findAllByKey(allocator, &slot.value.table_val, target_key, out);
        } else if (slot.value.kind == .Array) {
            let j: usize = 0;
            while (j < slot.value.array_val.items.len) {
                if (slot.value.array_val.items[j].kind == .Table) {
                    try findAllByKey(allocator, &slot.value.array_val.items[j].table_val, target_key, out);
                }
                j += 1;
            }
        }
        i += 1;
    }
}

/// Recursively removes all empty subtables from `table`. Returns count of pruned tables.
@cfg(FEATURE_TOML_TABLE_OPS)
pub fn pruneEmptyTomlTables(allocator: std.mem.Allocator, table: *TomlTable): usize {
    let pruned: usize = 0;
    let i: usize = 0;
    while (i < table.slots.items.len) {
        if (table.slots.items[i].value.kind == .Table) {
            pruned += pruneEmptyTomlTables(allocator, &table.slots.items[i].value.table_val);
            if (table.slots.items[i].value.table_val.isEmpty()) {
                if (removed := table.slots.orderedRemove(i)) {
                    let mut_v = removed.value;
                    mut_v.deinit(allocator);
                }
                pruned += 1;
                continue;
            }
        }
        i += 1;
    }
    return pruned;
}

fn sliceContainsStr(list: []const []const u8, needle: []const u8): bool {
    let i: usize = 0;
    while (i < list.len) {
        if (std.mem.eql(u8, list[i], needle)) {
            return true;
        }
        i += 1;
    }
    return false;
}
