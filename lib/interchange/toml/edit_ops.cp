// Source: crates.io/toml (https://github.com/toml-rs/toml)
// High-level lossless CST editing operations on `DocumentMut` preserving comments, whitespace, and key ordering.

const std = @import("std");
import { Datetime } from "./datetime.cp";
import { RawString, Decor, FormattedInt, FormattedFloat, FormattedBool, FormattedString, FormattedDatetime } from "./edit_repr.cp";
import { Key } from "./edit_key.cp";
import { EditValue, EditArray, EditInlineTable } from "./edit_value.cp";
import { EditItem, EditTable, EditArrayOfTables } from "./edit_table.cp";
import { DocumentMut } from "./edit_document.cp";

/// Compile-time feature gate for high-level lossless `DocumentMut` editing helpers.
const FEATURE_TOML_EDIT_OPS: bool = true;

/// High-level lossless editor wrapping a mutable `*DocumentMut`.
///
/// All mutations preserve existing `# comments`, leading blank lines, and sibling formatting
/// whenever updating an existing key or table in place.
pub struct DocumentEditor {
    /// Allocator for newly inserted keys, strings, and containers.
    pub allocator: std.mem.Allocator,
    /// Target mutable CST document.
    pub doc: *DocumentMut,

    /// Wraps `doc` for lossless editing.
    pub static fn init(allocator: std.mem.Allocator, doc: *DocumentMut): DocumentEditor {
        return DocumentEditor{ allocator: allocator, doc: doc };
    }

    /// Ensures a dotted table path (e.g. `"package.metadata.docs"`) exists and returns its mutable `*EditTable`.
    pub fn ensureTablePath(*_, dotted_path: []const u8): !*EditTable {
        if (dotted_path.len == 0) {
            return &_.doc.root;
        }
        let cur: *EditTable = *_.doc.root;
        let start: usize = 0;
        let i: usize = 0;
        while (i <= dotted_path.len) {
            if (i == dotted_path.len or dotted_path[i] == '.') {
                let seg = dotted_path[start..i];
                if (seg.len > 0) {
                    if (existing := cur.getMut(seg)) {
                        if (existing.kind != .Table) {
                            existing.deinit(_.allocator);
                            *existing = EditItem.fromTable(EditTable.new());
                        }
                        cur = &existing.table_val;
                    } else {
                        let kdup = try unsafe { _.allocator.dupe(u8, seg) };
                        let sub = EditTable.new();
                        if (i < dotted_path.len) {
                            sub.setImplicit(true);
                        }
                        * = try cur.insert(_.allocator, kdup, EditItem.fromTable(sub));
                        if (created := cur.getMut(seg)) {
                            cur = &created.table_val;
                        }
                    }
                }
                start = i + 1;
            }
            i += 1;
        }
        return cur;
    }

    /// Resolves a dotted table path if it exists, returning `null` otherwise.
    pub fn findTablePath(*_, dotted_path: []const u8): (*EditTable)? {
        if (dotted_path.len == 0) {
            return &_.doc.root;
        }
        let cur: *EditTable = *_.doc.root;
        let start: usize = 0;
        let i: usize = 0;
        while (i <= dotted_path.len) {
            if (i == dotted_path.len or dotted_path[i] == '.') {
                let seg = dotted_path[start..i];
                if (seg.len > 0) {
                    if (existing := cur.getMut(seg)) {
                        if (existing.kind == .Table) {
                            cur = &existing.table_val;
                        } else {
                            return null;
                        }
                    } else {
                        return null;
                    }
                }
                start = i + 1;
            }
            i += 1;
        }
        return cur;
    }

    /// Sets a string value at `(table_path, key)`, preserving any existing value decor (e.g. inline comments).
    pub fn setString(*_, table_path: []const u8, key: []const u8, value: []const u8): !void {
        let tbl = try _.ensureTablePath(table_path);
        let vdup = try unsafe { _.allocator.dupe(u8, value) };
        if (existing := tbl.getMut(key)) {
            if (existing.kind == .Value) {
                let saved_decor = *existing.value_val.decorMut();
                existing.value_val.deinit(_.allocator);
                existing.value_val = EditValue.fromFormattedString(FormattedString{
                    value: vdup,
                    repr: null,
                    decor: saved_decor,
                });
                return;
            }
        }
        let kdup = try unsafe { _.allocator.dupe(u8, key) };
        * = try tbl.insert(_.allocator, kdup, EditItem.fromValue(EditValue.fromString(vdup)));
    }

    /// Sets an `i64` value at `(table_path, key)`, preserving existing value decor.
    pub fn setInt(*_, table_path: []const u8, key: []const u8, value: i64): !void {
        let tbl = try _.ensureTablePath(table_path);
        if (existing := tbl.getMut(key)) {
            if (existing.kind == .Value) {
                let saved_decor = *existing.value_val.decorMut();
                existing.value_val.deinit(_.allocator);
                existing.value_val = EditValue.fromFormattedInt(FormattedInt{
                    value: value,
                    repr: null,
                    decor: saved_decor,
                });
                return;
            }
        }
        let kdup = try unsafe { _.allocator.dupe(u8, key) };
        * = try tbl.insert(_.allocator, kdup, EditItem.fromValue(EditValue.fromInt(value)));
    }

    /// Sets an `f64` value at `(table_path, key)`, preserving existing value decor.
    pub fn setFloat(*_, table_path: []const u8, key: []const u8, value: f64): !void {
        let tbl = try _.ensureTablePath(table_path);
        if (existing := tbl.getMut(key)) {
            if (existing.kind == .Value) {
                let saved_decor = *existing.value_val.decorMut();
                existing.value_val.deinit(_.allocator);
                existing.value_val = EditValue.fromFormattedFloat(FormattedFloat{
                    value: value,
                    repr: null,
                    decor: saved_decor,
                });
                return;
            }
        }
        let kdup = try unsafe { _.allocator.dupe(u8, key) };
        * = try tbl.insert(_.allocator, kdup, EditItem.fromValue(EditValue.fromFloat(value)));
    }

    /// Sets a `bool` value at `(table_path, key)`, preserving existing value decor.
    pub fn setBool(*_, table_path: []const u8, key: []const u8, value: bool): !void {
        let tbl = try _.ensureTablePath(table_path);
        if (existing := tbl.getMut(key)) {
            if (existing.kind == .Value) {
                let saved_decor = *existing.value_val.decorMut();
                existing.value_val.deinit(_.allocator);
                existing.value_val = EditValue.fromFormattedBool(FormattedBool{
                    value: value,
                    repr: null,
                    decor: saved_decor,
                });
                return;
            }
        }
        let kdup = try unsafe { _.allocator.dupe(u8, key) };
        * = try tbl.insert(_.allocator, kdup, EditItem.fromValue(EditValue.fromBool(value)));
    }

    /// Sets a `Datetime` value at `(table_path, key)`, preserving existing value decor.
    pub fn setDatetime(*_, table_path: []const u8, key: []const u8, dt: Datetime): !void {
        let tbl = try _.ensureTablePath(table_path);
        if (existing := tbl.getMut(key)) {
            if (existing.kind == .Value) {
                let saved_decor = *existing.value_val.decorMut();
                existing.value_val.deinit(_.allocator);
                existing.value_val = EditValue.fromFormattedDatetime(FormattedDatetime{
                    value: dt,
                    repr: null,
                    decor: saved_decor,
                });
                return;
            }
        }
        let kdup = try unsafe { _.allocator.dupe(u8, key) };
        * = try tbl.insert(_.allocator, kdup, EditItem.fromValue(EditValue.fromDatetime(dt)));
    }

    /// Removes `key` from `table_path`, returning `true` if found and deleted.
    pub fn removeKey(*_, table_path: []const u8, key: []const u8): bool {
        if (tbl := _.findTablePath(table_path)) {
            if (removed := tbl.remove(key)) {
                let mut_r = removed;
                mut_r.deinit(_.allocator);
                return true;
            }
        }
        return false;
    }

    /// Renames `old_key` to `new_key` in place within `table_path`, preserving position and decor.
    pub fn renameKey(*_, table_path: []const u8, old_key: []const u8, new_key: []const u8): !bool {
        if (tbl := _.findTablePath(table_path)) {
            if (tbl.containsKey(new_key)) {
                return false;
            }
            if (idx := tbl.indexOf(old_key)) {
                let kdup = try unsafe { _.allocator.dupe(u8, new_key) };
                tbl.entries.items[idx].key.key = kdup;
                tbl.entries.items[idx].key.repr = null;
                return true;
            }
        }
        return false;
    }

    /// Attaches a `# comment` line above the `[table]` header at `table_path`.
    pub fn setTableComment(*_, table_path: []const u8, comment_text: []const u8): !bool {
        if (tbl := _.findTablePath(table_path)) {
            let formatted = try std.fmt.allocPrint(_.allocator, "\n# {s}\n", .{comment_text});
            tbl.decor.prefix = RawString.explicit(formatted);
            return true;
        }
        return false;
    }

    /// Attaches an inline `# comment` after the value at `(table_path, key)`.
    pub fn setInlineComment(*_, table_path: []const u8, key: []const u8, comment_text: []const u8): !bool {
        if (tbl := _.findTablePath(table_path)) {
            if (item := tbl.getMut(key)) {
                if (item.kind == .Value) {
                    let formatted = try std.fmt.allocPrint(_.allocator, " # {s}", .{comment_text});
                    item.value_val.decorMut().suffix = RawString.explicit(formatted);
                    return true;
                }
            }
        }
        return false;
    }

    /// Appends a string to the array at `(table_path, key)`, creating the array if absent.
    pub fn appendStringToArray(*_, table_path: []const u8, key: []const u8, elem: []const u8): !void {
        let tbl = try _.ensureTablePath(table_path);
        let edup = try unsafe { _.allocator.dupe(u8, elem) };
        if (existing := tbl.getMut(key)) {
            if (existing.kind == .Value and existing.value_val.kind == .Array) {
                try existing.value_val.array_val.push(_.allocator, EditValue.fromString(edup));
                return;
            }
        }
        let arr = EditArray.new();
        try arr.push(_.allocator, EditValue.fromString(edup));
        let kdup = try unsafe { _.allocator.dupe(u8, key) };
        * = try tbl.insert(_.allocator, kdup, EditItem.fromValue(EditValue.fromArray(arr)));
    }

    /// Removes the first matching string from the array at `(table_path, key)`. Returns `true` if removed.
    pub fn removeStringFromArray(*_, table_path: []const u8, key: []const u8, target: []const u8): bool {
        if (tbl := _.findTablePath(table_path)) {
            if (existing := tbl.getMut(key)) {
                if (existing.kind == .Value and existing.value_val.kind == .Array) {
                    let arr = &existing.value_val.array_val;
                    let i: usize = 0;
                    while (i < arr.values.items.len) {
                        if (s := arr.values.items[i].asStr()) {
                            if (std.mem.eql(u8, s, target)) {
                                if (removed := arr.remove(i)) {
                                    let mut_r = removed;
                                    mut_r.deinit(_.allocator);
                                }
                                return true;
                            }
                        }
                        i += 1;
                    }
                }
            }
        }
        return false;
    }

    /// Sorts all string elements inside the array at `(table_path, key)` lexicographically.
    pub fn sortStringArray(*_, table_path: []const u8, key: []const u8): bool {
        if (tbl := _.findTablePath(table_path)) {
            if (existing := tbl.getMut(key)) {
                if (existing.kind == .Value and existing.value_val.kind == .Array) {
                    let arr = &existing.value_val.array_val;
                    let n = arr.values.items.len;
                    if (n < 2) {
                        return true;
                    }
                    let i: usize = 1;
                    while (i < n) {
                        let cur = arr.values.items[i];
                        if (cur_s := cur.asStr()) {
                            let j = i;
                            while (j > 0) {
                                if (prev_s := arr.values.items[j - 1].asStr()) {
                                    if (std.mem.order(u8, prev_s, cur_s) == .gt) {
                                        arr.values.items[j] = arr.values.items[j - 1];
                                        j -= 1;
                                        continue;
                                    }
                                }
                                break;
                            }
                            arr.values.items[j] = cur;
                        }
                        i += 1;
                    }
                    return true;
                }
            }
        }
        return false;
    }

    /// Converts an `EditInlineTable` at `(table_path, key)` into a standard `[table]` section.
    pub fn promoteInlineToStandardTable(*_, table_path: []const u8, key: []const u8): !bool {
        if (tbl := _.findTablePath(table_path)) {
            if (item := tbl.getMut(key)) {
                if (item.kind == .Value and item.value_val.kind == .InlineTable) {
                    let std_tbl = EditTable.new();
                    let inl = &item.value_val.inline_table_val;
                    let i: usize = 0;
                    while (i < inl.entries.items.len) {
                        let e = inl.entries.items[i];
                        * = try std_tbl.insertFormatted(_.allocator, e.key, EditItem.fromValue(e.value));
                        i += 1;
                    }
                    inl.entries.deinit(_.allocator);
                    *item = EditItem.fromTable(std_tbl);
                    return true;
                }
            }
        }
        return false;
    }

    /// Converts a flat `[table]` (containing only values) at `(table_path, key)` into an `EditInlineTable`.
    pub fn demoteStandardToInlineTable(*_, table_path: []const u8, key: []const u8): !bool {
        if (tbl := _.findTablePath(table_path)) {
            if (item := tbl.getMut(key)) {
                if (item.kind == .Table) {
                    let src_tbl = &item.table_val;
                    // Verify all children are Values
                    let c: usize = 0;
                    while (c < src_tbl.entries.items.len) {
                        if (src_tbl.entries.items[c].item.kind != .Value) {
                            return false;
                        }
                        c += 1;
                    }
                    let inl = EditInlineTable.new();
                    let i: usize = 0;
                    while (i < src_tbl.entries.items.len) {
                        let e = src_tbl.entries.items[i];
                        * = try inl.insertFormatted(_.allocator, e.key, e.item.value_val);
                        i += 1;
                    }
                    src_tbl.entries.deinit(_.allocator);
                    *item = EditItem.fromValue(EditValue.fromInlineTable(inl));
                    return true;
                }
            }
        }
        return false;
    }

    /// Recursively prunes empty subtables from `_.doc.root`. Returns count of pruned tables.
    pub fn pruneEmptyTables(*_): usize {
        return pruneEmptyTablesRec(_.allocator, &_.doc.root);
    }
}

fn pruneEmptyTablesRec(allocator: std.mem.Allocator, tbl: *EditTable): usize {
    let pruned: usize = 0;
    let i: usize = 0;
    while (i < tbl.entries.items.len) {
        if (tbl.entries.items[i].item.kind == .Table) {
            pruned += pruneEmptyTablesRec(allocator, &tbl.entries.items[i].item.table_val);
            if (tbl.entries.items[i].item.table_val.isEmpty()) {
                let removed = tbl.entries.orderedRemove(i);
                let mut_item = removed.item;
                mut_item.deinit(allocator);
                pruned += 1;
                continue;
            }
        }
        i += 1;
    }
    return pruned;
}
