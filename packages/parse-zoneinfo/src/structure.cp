// Port of `parse-zoneinfo/src/structure.rs` — Determining the hierarchical
// module structure of a set of IANA time zone names (`Area/Location/Sublocation`).
//
// Produces parent entries sorted lexicographically (e.g. `America` before
// `America/Argentina`), with each parent's children sorted so that `Submodule`
// entries precede `TimeZone` entries.

const std = @import("std");
import { Table } from "./table.cp";

/// A child entry under a parent area/submodule in a `TableStructure`.
export union(enum) Child {
    /// A nested directory/submodule containing further time zones (e.g. `Argentina`).
    Submodule: []const u8,
    /// A leaf time zone entry (e.g. `New_York`, `Buenos_Aires`).
    TimeZone: []const u8,

    pub fn name() -> []const u8 {
        return switch (_) {
            .Submodule => |s| s,
            .TimeZone => |s| s,
        };
    }

    pub fn isSubmodule() -> bool {
        return switch (_) {
            .Submodule => true,
            .TimeZone => false,
        };
    }

    pub fn isTimeZone() -> bool {
        return switch (_) {
            .Submodule => false,
            .TimeZone => true,
        };
    }

    pub fn eql(other: Child) -> bool {
        return switch (_) {
            .Submodule => |a| switch (other) {
                .Submodule => |b| std.mem.eql(u8, a, b),
                .TimeZone => false,
            },
            .TimeZone => |a| switch (other) {
                .TimeZone => |b| std.mem.eql(u8, a, b),
                .Submodule => false,
            },
        };
    }

    /// Ordering: `Submodule` always sorts before `TimeZone`; ties broken by name.
    pub fn lessThan(other: Child) -> bool {
        const a_rank: u8 = if (_.isSubmodule()) 0 else 1;
        const b_rank: u8 = if (other.isSubmodule()) 0 else 1;
        if (a_rank != b_rank) return a_rank < b_rank;
        return std.mem.order(u8, _.name(), other.name()) == .lt;
    }
}

/// A single parent area entry and its sorted unique children.
export struct TableStructureEntry {
    /// Parent path (may contain slashes, e.g. `America` or `America/Argentina`).
    name: []const u8,
    /// Sorted unique children (submodules first, then time zones).
    children: []Child,

    pub fn deinit(alloc: std.mem.Allocator) {
        alloc.free(_.children);
    }
}

/// Complete sorted hierarchy of all hierarchical zone and link names in a `Table`.
export struct TableStructure {
    alloc: std.mem.Allocator,
    entries: []TableStructureEntry,

    pub fn deinit(*_) {
        for (i of 0.._.entries.len) {
            _.entries[i].deinit(_.alloc);
        }
        _.alloc.free(_.entries);
    }

    pub fn len() -> usize {
        return _.entries.len;
    }

    pub fn isEmpty() -> bool {
        return _.entries.len == 0;
    }

    pub fn get(index: usize) -> TableStructureEntry? {
        if (index >= _.entries.len) return null;
        return _.entries[index];
    }

    pub fn findByName(name: []const u8) -> TableStructureEntry? {
        for (i of 0.._.entries.len) {
            if (std.mem.eql(u8, _.entries[i].name, name)) {
                return _.entries[i];
            }
        }
        return null;
    }
}

/// Computes the hierarchical `TableStructure` for all zones and links in `table`.
/// Returned slices borrow key strings from `table` (so `table` must outlive the result).
export fn computeStructure(alloc: std.mem.Allocator, table: *const Table) -> !TableStructure {
    let mappings = std.StringHashMapUnmanaged(std.ArrayListUnmanaged(Child)).empty;
    defer {
        let it = mappings.iterator();
        while (entry := it.next()) {
            entry.value_ptr.deinit(alloc);
        }
        mappings.deinit(alloc);
    }

    // Collect keys from zonesets
    let zit = table.zonesets.keyIterator();
    while (kptr := zit.next()) {
        try insertHierarchyKey(alloc, &mappings, kptr.*);
    }

    // Collect keys from links
    let lit = table.links.keyIterator();
    while (kptr := lit.next()) {
        try insertHierarchyKey(alloc, &mappings, kptr.*);
    }

    // Extract and sort parent keys ascending (ensuring `America` precedes `America/Kentucky`)
    let keys = std.ArrayListUnmanaged([]const u8).empty;
    defer keys.deinit(alloc);

    let kit = mappings.keyIterator();
    while (kptr := kit.next()) {
        try keys.append(alloc, kptr.*);
    }
    sortStringsAsc(keys.items);

    let entries = try alloc.alloc(TableStructureEntry, keys.items.len);
    let built: usize = 0;
    errdefer {
        for (i of 0..built) {
            entries[i].deinit(alloc);
        }
        alloc.free(entries);
    }

    for (i of 0..keys.items.len) {
        const parent_name = keys.items[i];
        const list_ptr = mappings.getPtr(parent_name).?;
        sortChildrenAsc(list_ptr.items);
        const deduped = try dedupChildren(alloc, list_ptr.items);
        entries[i] = TableStructureEntry {
            name: parent_name,
            children: deduped,
        };
        built += 1;
    }

    return TableStructure {
        alloc: alloc,
        entries: entries,
    };
}

fn insertHierarchyKey(
    alloc: std.mem.Allocator,
    mappings: *std.StringHashMapUnmanaged(std.ArrayListUnmanaged(Child)),
    key: []const u8,
) -> !void {
    const last_slash = std.mem.lastIndexOfScalar(u8, key, '/') orelse return;
    const parent = key[0..last_slash];
    const leaf = key[last_slash + 1 ..];

    try appendChild(alloc, mappings, parent, Child { TimeZone: leaf });

    if (first_slash := std.mem.indexOfScalar(u8, parent, '/')) {
        const grandparent = parent[0..first_slash];
        const submod = parent[first_slash + 1 ..];
        try appendChild(alloc, mappings, grandparent, Child { Submodule: submod });
    }
}

fn appendChild(
    alloc: std.mem.Allocator,
    mappings: *std.StringHashMapUnmanaged(std.ArrayListUnmanaged(Child)),
    parent: []const u8,
    child: Child,
) -> !void {
    if (list_ptr := mappings.getPtr(parent)) {
        try list_ptr.append(alloc, child);
    } else {
        let list = std.ArrayListUnmanaged(Child).empty;
        errdefer list.deinit(alloc);
        try list.append(alloc, child);
        try mappings.put(alloc, parent, list);
    }
}

fn dedupChildren(alloc: std.mem.Allocator, sorted: []const Child) -> ![]Child {
    let out = std.ArrayListUnmanaged(Child).empty;
    errdefer out.deinit(alloc);
    for (i of 0..sorted.len) {
        if (out.items.len == 0 or !out.items[out.items.len - 1].eql(sorted[i])) {
            try out.append(alloc, sorted[i]);
        }
    }
    return try out.toOwnedSlice(alloc);
}

fn sortStringsAsc(slice: [][]const u8) {
    if (slice.len < 2) return;
    for (i of 1..slice.len) {
        const key = slice[i];
        let j = i;
        while (j > 0 and std.mem.order(u8, key, slice[j - 1]) == .lt) {
            slice[j] = slice[j - 1];
            j -= 1;
        }
        slice[j] = key;
    }
}

fn sortChildrenAsc(slice: []Child) {
    if (slice.len < 2) return;
    for (i of 1..slice.len) {
        const key = slice[i];
        let j = i;
        while (j > 0 and key.lessThan(slice[j - 1])) {
            slice[j] = slice[j - 1];
            j -= 1;
        }
        slice[j] = key;
    }
}
