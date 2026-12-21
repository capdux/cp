// Source: crates.io/toml (https://github.com/toml-rs/toml)
// 1:1 CP port of `toml/src/macros.rs` (migrating `toml!` and `toml_internal!` declarative builders + fluent `TomlTableBuilder` / `TomlArrayBuilder`).

const std = @import("std");
import { ManagedVec } from "cap:col";
import { Datetime } from "./datetime.cp";
import { TomlValue, TomlMap, TomlTable, TomlArray } from "./map.cp";
import { EditValue, EditArray, EditInlineTable } from "./edit_value.cp";
import { EditItem, EditTable, EditArrayOfTables } from "./edit_table.cp";
import { DocumentMut } from "./edit_document.cp";
import { tomlTableToDocument } from "./value.cp";

/// Compile-time feature gate for migrated `toml!` and `toml_internal!` declarative builders.
const FEATURE_TOML_MACROS: bool = true;

/// Declarative key-value pair entry used by the migrated `toml!` builder functions.
pub struct TomlMacroEntry {
    /// Key string (supports dotted paths such as `"package.name"`).
    pub key: []const u8 = "",
    /// Associated `TomlValue`.
    pub value: TomlValue = TomlValue{},

    /// Creates a `TomlMacroEntry` with a string value.
    pub static fn str(key: []const u8, v: []const u8): TomlMacroEntry {
        return TomlMacroEntry{ key: key, value: TomlValue.fromString(v) };
    }

    /// Creates a `TomlMacroEntry` with an `i64` value.
    pub static fn int(key: []const u8, v: i64): TomlMacroEntry {
        return TomlMacroEntry{ key: key, value: TomlValue.fromInt(v) };
    }

    /// Creates a `TomlMacroEntry` with an `f64` value.
    pub static fn float(key: []const u8, v: f64): TomlMacroEntry {
        return TomlMacroEntry{ key: key, value: TomlValue.fromFloat(v) };
    }

    /// Creates a `TomlMacroEntry` with a `bool` value.
    pub static fn boolean(key: []const u8, v: bool): TomlMacroEntry {
        return TomlMacroEntry{ key: key, value: TomlValue.fromBool(v) };
    }

    /// Creates a `TomlMacroEntry` with a `Datetime` value.
    pub static fn datetime(key: []const u8, dt: Datetime): TomlMacroEntry {
        return TomlMacroEntry{ key: key, value: TomlValue.fromDatetime(dt) };
    }

    /// Creates a `TomlMacroEntry` with an arbitrary `TomlValue`.
    pub static fn val(key: []const u8, v: TomlValue): TomlMacroEntry {
        return TomlMacroEntry{ key: key, value: v };
    }

    /// Creates a `TomlMacroEntry` with a nested `TomlTable`.
    pub static fn table(key: []const u8, tbl: TomlTable): TomlMacroEntry {
        return TomlMacroEntry{ key: key, value: TomlValue.fromTable(tbl) };
    }

    /// Creates a `TomlMacroEntry` with a `TomlArray`.
    pub static fn array(key: []const u8, arr: TomlArray): TomlMacroEntry {
        return TomlMacroEntry{ key: key, value: TomlValue.fromArray(arr) };
    }
}

/// Migrated `toml_internal!` helper: inserts a possibly dotted key-value pair into `tbl`.
@cfg(FEATURE_TOML_MACROS)
pub fn tomlInternalInsert(
    allocator: std.mem.Allocator,
    tbl: *TomlTable,
    dotted_key: []const u8,
    value: TomlValue,
): !void {
    let cur: *TomlTable = tbl;
    let start: usize = 0;
    let i: usize = 0;
    while (i <= dotted_key.len) {
        if (i == dotted_key.len or dotted_key[i] == '.') {
            let seg = dotted_key[start..i];
            if (i == dotted_key.len) {
                let kdup = try unsafe { allocator.dupe(u8, seg) };
                if (old := try cur.insert(allocator, kdup, value)) {
                    let mut_old = old;
                    mut_old.deinit(allocator);
                }
                return;
            }
            if (existing := cur.getMut(seg)) {
                if (existing.kind != .Table) {
                    existing.deinit(allocator);
                    *existing = TomlValue.emptyTable();
                }
                cur = &existing.table_val;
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

/// Migrated `toml_internal!` helper: constructs a `TomlTable` from a slice of `TomlMacroEntry`s.
@cfg(FEATURE_TOML_MACROS)
pub fn tomlInternalTable(allocator: std.mem.Allocator, entries: []const TomlMacroEntry): !TomlTable {
    let tbl = try TomlTable.withCapacity(allocator, entries.len);
    errdefer tbl.deinit(allocator);
    let i: usize = 0;
    while (i < entries.len) {
        let e = entries[i];
        try tomlInternalInsert(allocator, &tbl, e.key, e.value);
        i += 1;
    }
    return tbl;
}

/// Migrated `toml_internal!` helper: constructs a `TomlArray` from a slice of `TomlValue`s.
@cfg(FEATURE_TOML_MACROS)
pub fn tomlInternalArray(allocator: std.mem.Allocator, values: []const TomlValue): !TomlArray {
    let arr = ManagedVec<TomlValue>.init(allocator);
    errdefer arr.deinit();
    arr.reserve(values.len) catch return error.OutOfMemory;
    let i: usize = 0;
    while (i < values.len) {
        arr.push(values[i]) catch return error.OutOfMemory;
        i += 1;
    }
    return arr;
}

/// Migrated `toml!` macro: builds a `TomlTable` declaratively from a slice of `TomlMacroEntry`s.
@cfg(FEATURE_TOML_MACROS)
pub fn tomlTable(allocator: std.mem.Allocator, entries: []const TomlMacroEntry): !TomlTable {
    return try tomlInternalTable(allocator, entries);
}

/// Migrated `toml!` macro: builds a `TomlValue.Array` declaratively from a slice of `TomlValue`s.
@cfg(FEATURE_TOML_MACROS)
pub fn tomlArray(allocator: std.mem.Allocator, values: []const TomlValue): !TomlValue {
    let arr = try tomlInternalArray(allocator, values);
    return TomlValue.fromArray(arr);
}

/// Migrated `toml!` macro: builds a `TomlValue.Array` of strings declaratively.
@cfg(FEATURE_TOML_MACROS)
pub fn tomlStrArray(allocator: std.mem.Allocator, items: []const []const u8): !TomlValue {
    let arr = ManagedVec<TomlValue>.init(allocator);
    errdefer arr.deinit();
    arr.reserve(items.len) catch return error.OutOfMemory;
    let i: usize = 0;
    while (i < items.len) {
        let dup = try unsafe { allocator.dupe(u8, items[i]) };
        arr.push(TomlValue.fromString(dup)) catch return error.OutOfMemory;
        i += 1;
    }
    return TomlValue.fromArray(arr);
}

/// Migrated `toml!` macro: builds a `TomlValue.Array` of integers declaratively.
@cfg(FEATURE_TOML_MACROS)
pub fn tomlIntArray(allocator: std.mem.Allocator, items: []const i64): !TomlValue {
    let arr = ManagedVec<TomlValue>.init(allocator);
    errdefer arr.deinit();
    arr.reserve(items.len) catch return error.OutOfMemory;
    let i: usize = 0;
    while (i < items.len) {
        arr.push(TomlValue.fromInt(items[i])) catch return error.OutOfMemory;
        i += 1;
    }
    return TomlValue.fromArray(arr);
}

/// Migrated `toml!` macro: builds a `DocumentMut` declaratively from a slice of `TomlMacroEntry`s.
@cfg(FEATURE_TOML_MACROS)
pub fn tomlDoc(allocator: std.mem.Allocator, entries: []const TomlMacroEntry): !DocumentMut {
    let tbl = try tomlInternalTable(allocator, entries);
    defer tbl.deinit(allocator);
    return try tomlTableToDocument(allocator, &tbl);
}

/// Fluent builder for constructing a `TomlTable` (ergonomic CP equivalent of nested `toml! { ... }`).
pub struct TomlTableBuilder {
    /// Allocator owning table entries.
    pub allocator: std.mem.Allocator,
    /// Underlying `TomlTable`.
    pub table: TomlTable = TomlTable{},

    /// Creates a new empty `TomlTableBuilder`.
    pub static fn init(allocator: std.mem.Allocator): TomlTableBuilder {
        return TomlTableBuilder{
            allocator: allocator,
            table: TomlTable.new(),
        };
    }

    /// Releases the internal table if not consumed by `build()`.
    pub fn deinit(*_) {
        _.table.deinit(_.allocator);
    }

    /// Adds a string entry (supports dotted keys).
    pub fn setStr(*_, key: []const u8, val: []const u8): !void {
        let dup = try unsafe { _.allocator.dupe(u8, val) };
        try tomlInternalInsert(_.allocator, &_.table, key, TomlValue.fromString(dup));
    }

    /// Adds an integer entry.
    pub fn setInt(*_, key: []const u8, val: i64): !void {
        try tomlInternalInsert(_.allocator, &_.table, key, TomlValue.fromInt(val));
    }

    /// Adds a float entry.
    pub fn setFloat(*_, key: []const u8, val: f64): !void {
        try tomlInternalInsert(_.allocator, &_.table, key, TomlValue.fromFloat(val));
    }

    /// Adds a boolean entry.
    pub fn setBool(*_, key: []const u8, val: bool): !void {
        try tomlInternalInsert(_.allocator, &_.table, key, TomlValue.fromBool(val));
    }

    /// Adds a datetime entry.
    pub fn setDatetime(*_, key: []const u8, dt: Datetime): !void {
        try tomlInternalInsert(_.allocator, &_.table, key, TomlValue.fromDatetime(dt));
    }

    /// Adds an arbitrary `TomlValue` entry.
    pub fn setValue(*_, key: []const u8, val: TomlValue): !void {
        try tomlInternalInsert(_.allocator, &_.table, key, val);
    }

    /// Adds a nested `TomlTable` entry.
    pub fn setTable(*_, key: []const u8, sub: TomlTable): !void {
        try tomlInternalInsert(_.allocator, &_.table, key, TomlValue.fromTable(sub));
    }

    /// Appends a table into an array-of-tables at `key` (creating the array if absent).
    pub fn pushTableItem(*_, key: []const u8, elem: TomlTable): !void {
        if (existing := _.table.getMut(key)) {
            if (existing.kind == .Array) {
                if (existing.array_val.buf.len == 0) {
                    existing.array_val.alloc = _.allocator;
                }
                existing.array_val.push(TomlValue.fromTable(elem)) catch return error.OutOfMemory;
                return;
            }
        }
        let arr = ManagedVec<TomlValue>.init(_.allocator);
        arr.push(TomlValue.fromTable(elem)) catch return error.OutOfMemory;
        let kdup = try unsafe { _.allocator.dupe(u8, key) };
        * = try _.table.insert(_.allocator, kdup, TomlValue.fromArray(arr));
    }

    /// Detaches and returns the built `TomlTable`.
    pub fn build(*_): TomlTable {
        let out = _.table;
        _.table = TomlTable.new();
        return out;
    }

    /// Detaches and returns the built table wrapped as `TomlValue.Table`.
    pub fn buildValue(*_): TomlValue {
        return TomlValue.fromTable(_.build());
    }
}

/// Fluent builder for constructing a `TomlArray` (`toml! { [ ... ] }`).
pub struct TomlArrayBuilder {
    /// Allocator owning array elements.
    pub allocator: std.mem.Allocator,
    /// Underlying array.
    pub items: ManagedVec<TomlValue> = ManagedVec<TomlValue>.init(std.heap.page_allocator),

    /// Creates a new empty `TomlArrayBuilder`.
    pub static fn init(allocator: std.mem.Allocator): TomlArrayBuilder {
        return TomlArrayBuilder{
            allocator: allocator,
            items: ManagedVec<TomlValue>.init(allocator),
        };
    }

    /// Releases the internal array if not consumed by `build()`.
    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.items.items.len) {
            _.items.items[i].deinit(_.allocator);
            i += 1;
        }
        _.items.deinit();
    }

    /// Appends a string element.
    pub fn pushStr(*_, s: []const u8): !void {
        let dup = try unsafe { _.allocator.dupe(u8, s) };
        _.items.push(TomlValue.fromString(dup)) catch return error.OutOfMemory;
    }

    /// Appends an integer element.
    pub fn pushInt(*_, v: i64): !void {
        _.items.push(TomlValue.fromInt(v)) catch return error.OutOfMemory;
    }

    /// Appends a float element.
    pub fn pushFloat(*_, v: f64): !void {
        _.items.push(TomlValue.fromFloat(v)) catch return error.OutOfMemory;
    }

    /// Appends a boolean element.
    pub fn pushBool(*_, v: bool): !void {
        _.items.push(TomlValue.fromBool(v)) catch return error.OutOfMemory;
    }

    /// Appends a datetime element.
    pub fn pushDatetime(*_, dt: Datetime): !void {
        _.items.push(TomlValue.fromDatetime(dt)) catch return error.OutOfMemory;
    }

    /// Appends a `TomlValue` element.
    pub fn pushValue(*_, v: TomlValue): !void {
        _.items.push(v) catch return error.OutOfMemory;
    }

    /// Detaches and returns the built `TomlArray`.
    pub fn build(*_): TomlArray {
        let out = _.items;
        _.items = ManagedVec<TomlValue>.init(_.allocator);
        return out;
    }

    /// Detaches and returns the built array wrapped as `TomlValue.Array`.
    pub fn buildValue(*_): TomlValue {
        return TomlValue.fromArray(_.build());
    }
}
