// Source: crates.io/toml (https://github.com/toml-rs/toml)
// 1:1 CP port of `toml::value` (`TomlValueIndex`, `TomlValueSealed`, migrated `impl_into_value!`, CST<->DOM converters, path helpers).

const std = @import("std");
import { ManagedVec } from "cap:col";
import { Datetime } from "./datetime.cp";
import { TomlValue, TomlValueKind, TomlMap, TomlTable, TomlArray } from "./map.cp";
import { EditValue, EditArray, EditInlineTable } from "./edit_value.cp";
import { EditItem, EditTable, EditArrayOfTables } from "./edit_table.cp";
import { DocumentMut } from "./edit_document.cp";

/// Compile-time feature gate for `toml::value` indexing, conversions, and `impl_into_value!`.
const FEATURE_TOML_VALUE: bool = true;

/// Sealed marker trait mirroring `toml::value::Sealed`.
pub trait TomlValueSealed {
    /// Returns an internal sealed index discriminant.
    fn valueSealedId(): u8;
}

/// Trait for types that can index into a `TomlValue` (`toml::value::Index`).
pub trait TomlValueIndex {
    /// Indexes into `value`, returning a const pointer to the target `TomlValue` or `null`.
    fn indexValue(value: *TomlValue): (*const TomlValue)?;

    /// Mutably indexes into `value`, returning a mutable pointer to the target `TomlValue` or `null`.
    fn indexValueMut(value: *TomlValue): (*TomlValue)?;
}

/// String key index implementing `TomlValueIndex` for table lookups (`value["key"]`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct TomlKeyIndex {
    /// Key string to look up.
    pub key: []const u8 = "",

    /// Creates a new `TomlKeyIndex`.
    pub static fn new(key: []const u8): TomlKeyIndex {
        return TomlKeyIndex{ key: key };
    }
}

impl TomlValueSealed for TomlKeyIndex {
    pub fn valueSealedId(): u8 {
        return 1;
    }
}

impl TomlValueIndex for TomlKeyIndex {
    pub fn indexValue(value: *TomlValue): (*const TomlValue)? {
        if (value.kind == .Table) {
            return value.table_val.get(_.key);
        }
        return null;
    }

    pub fn indexValueMut(value: *TomlValue): (*TomlValue)? {
        if (value.kind == .Table) {
            return value.table_val.getMut(_.key);
        }
        return null;
    }
}

/// Integer position index implementing `TomlValueIndex` for array lookups (`value[0]`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct TomlArrayIndex {
    /// 0-based array element index.
    pub index: usize = 0,

    /// Creates a new `TomlArrayIndex`.
    pub static fn new(index: usize): TomlArrayIndex {
        return TomlArrayIndex{ index: index };
    }
}

impl TomlValueSealed for TomlArrayIndex {
    pub fn valueSealedId(): u8 {
        return 2;
    }
}

impl TomlValueIndex for TomlArrayIndex {
    pub fn indexValue(value: *TomlValue): (*const TomlValue)? {
        if (value.kind == .Array and _.index < value.array_val.items.len) {
            return &value.array_val.items[_.index];
        }
        return null;
    }

    pub fn indexValueMut(value: *TomlValue): (*TomlValue)? {
        if (value.kind == .Array and _.index < value.array_val.items.len) {
            return &value.array_val.items[_.index];
        }
        return null;
    }
}

/// Trait migrating `impl_into_value!` from `crates/toml/src/value.rs` for converting typed wrappers into `TomlValue`.
pub trait IntoTomlValue {
    /// Converts this value into a `TomlValue`.
    fn intoTomlValue(): TomlValue;
}

/// Migrated `impl_into_value!` constructors for all primitive & compound TOML types.
@cfg(FEATURE_TOML_VALUE)
pub fn tomlFromI8(v: i8): TomlValue { return TomlValue.fromInt(v as i64); }

@cfg(FEATURE_TOML_VALUE)
pub fn tomlFromI16(v: i16): TomlValue { return TomlValue.fromInt(v as i64); }

@cfg(FEATURE_TOML_VALUE)
pub fn tomlFromI32(v: i32): TomlValue { return TomlValue.fromInt(v as i64); }

@cfg(FEATURE_TOML_VALUE)
pub fn tomlFromI64(v: i64): TomlValue { return TomlValue.fromInt(v); }

@cfg(FEATURE_TOML_VALUE)
pub fn tomlFromU8(v: u8): TomlValue { return TomlValue.fromInt(v as i64); }

@cfg(FEATURE_TOML_VALUE)
pub fn tomlFromU16(v: u16): TomlValue { return TomlValue.fromInt(v as i64); }

@cfg(FEATURE_TOML_VALUE)
pub fn tomlFromU32(v: u32): TomlValue { return TomlValue.fromInt(v as i64); }

@cfg(FEATURE_TOML_VALUE)
pub fn tomlFromF32(v: f32): TomlValue { return TomlValue.fromFloat(v as f64); }

@cfg(FEATURE_TOML_VALUE)
pub fn tomlFromF64(v: f64): TomlValue { return TomlValue.fromFloat(v); }

@cfg(FEATURE_TOML_VALUE)
pub fn tomlFromBool(v: bool): TomlValue { return TomlValue.fromBool(v); }

@cfg(FEATURE_TOML_VALUE)
pub fn tomlFromStr(v: []const u8): TomlValue { return TomlValue.fromString(v); }

@cfg(FEATURE_TOML_VALUE)
pub fn tomlFromDatetime(v: Datetime): TomlValue { return TomlValue.fromDatetime(v); }

@cfg(FEATURE_TOML_VALUE)
pub fn tomlFromArray(v: TomlArray): TomlValue { return TomlValue.fromArray(v); }

@cfg(FEATURE_TOML_VALUE)
pub fn tomlFromTable(v: TomlTable): TomlValue { return TomlValue.fromTable(v); }

/// Wrapper implementing `IntoTomlValue` for `Datetime`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct DatetimeIntoValue {
    pub dt: Datetime = Datetime{},

    pub static fn new(dt: Datetime): DatetimeIntoValue {
        return DatetimeIntoValue{ dt: dt };
    }
}

impl IntoTomlValue for DatetimeIntoValue {
    pub fn intoTomlValue(): TomlValue {
        return TomlValue.fromDatetime(_.dt);
    }
}

/// Converts a lossless `EditValue` CST node into a high-level `TomlValue`.
pub fn editValueToTomlValue(allocator: std.mem.Allocator, ev: *const EditValue): !TomlValue {
    switch (ev.kind) {
        .String => {
            let dup = try unsafe { allocator.dupe(u8, ev.str_val.value) };
            return TomlValue.fromString(dup);
        },
        .Integer => return TomlValue.fromInt(ev.int_val.value),
        .Float => return TomlValue.fromFloat(ev.float_val.value),
        .Boolean => return TomlValue.fromBool(ev.bool_val.value),
        .Datetime => return TomlValue.fromDatetime(ev.datetime_val.value),
        .Array => {
            let arr = ManagedVec<TomlValue>.init(allocator);
            errdefer arr.deinit();
            let i: usize = 0;
            while (i < ev.array_val.values.items.len) {
                let child = try editValueToTomlValue(allocator, &ev.array_val.values.items[i]);
                arr.push(child) catch return error.OutOfMemory;
                i += 1;
            }
            return TomlValue.fromArray(arr);
        },
        .InlineTable => {
            let map = TomlMap.new();
            errdefer map.deinit(allocator);
            let i: usize = 0;
            while (i < ev.inline_table_val.entries.items.len) {
                let entry = &ev.inline_table_val.entries.items[i];
                let kdup = try unsafe { allocator.dupe(u8, entry.key.key) };
                let v = try editValueToTomlValue(allocator, &entry.value);
                * = try map.insert(allocator, kdup, v);
                i += 1;
            }
            return TomlValue.fromTable(map);
        },
    }
}

/// Converts a lossless `EditItem` CST node into a high-level `TomlValue` (returns `null` for `EditItem.None`).
pub fn editItemToTomlValue(allocator: std.mem.Allocator, item: *const EditItem): !TomlValue? {
    switch (item.kind) {
        .None => return null,
        .Value => return try editValueToTomlValue(allocator, &item.value_val),
        .Table => {
            let tbl = try editTableToTomlTable(allocator, &item.table_val);
            return TomlValue.fromTable(tbl);
        },
        .ArrayOfTables => {
            let arr = ManagedVec<TomlValue>.init(allocator);
            errdefer arr.deinit();
            let i: usize = 0;
            while (i < item.aot_val.values.items.len) {
                let t = try editTableToTomlTable(allocator, &item.aot_val.values.items[i]);
                arr.push(TomlValue.fromTable(t)) catch return error.OutOfMemory;
                i += 1;
            }
            return TomlValue.fromArray(arr);
        },
    }
}

/// Converts a lossless `EditTable` CST node into a high-level `TomlTable`.
pub fn editTableToTomlTable(allocator: std.mem.Allocator, tbl: *const EditTable): !TomlTable {
    let map = try TomlMap.withCapacity(allocator, tbl.entries.items.len);
    errdefer map.deinit(allocator);
    let i: usize = 0;
    while (i < tbl.entries.items.len) {
        let entry = &tbl.entries.items[i];
        let val_opt = try editItemToTomlValue(allocator, &entry.item);
        if (v := val_opt) {
            let kdup = try unsafe { allocator.dupe(u8, entry.key.key) };
            * = try map.insert(allocator, kdup, v);
        }
        i += 1;
    }
    return map;
}

/// Converts a `DocumentMut` root into a high-level `TomlTable`.
pub fn documentToTomlTable(allocator: std.mem.Allocator, doc: *const DocumentMut): !TomlTable {
    return try editTableToTomlTable(allocator, &doc.root);
}

/// Converts a high-level `TomlValue` into a lossless `EditValue`.
pub fn tomlValueToEditValue(allocator: std.mem.Allocator, v: *const TomlValue): !EditValue {
    switch (v.kind) {
        .String => {
            let dup = try unsafe { allocator.dupe(u8, v.str_val) };
            return EditValue.fromString(dup);
        },
        .Integer => return EditValue.fromInt(v.int_val),
        .Float => return EditValue.fromFloat(v.float_val),
        .Boolean => return EditValue.fromBool(v.bool_val),
        .Datetime => return EditValue.fromDatetime(v.datetime_val),
        .Array => {
            let arr = EditArray.new();
            errdefer arr.deinit(allocator);
            let i: usize = 0;
            while (i < v.array_val.items.len) {
                let ev = try tomlValueToEditValue(allocator, &v.array_val.items[i]);
                try arr.push(allocator, ev);
                i += 1;
            }
            return EditValue.fromArray(arr);
        },
        .Table => {
            let inline_tbl = EditInlineTable.new();
            errdefer inline_tbl.deinit(allocator);
            let i: usize = 0;
            while (i < v.table_val.slots.items.len) {
                let slot = &v.table_val.slots.items[i];
                let kdup = try unsafe { allocator.dupe(u8, slot.key) };
                let ev = try tomlValueToEditValue(allocator, &slot.value);
                * = try inline_tbl.insert(allocator, kdup, ev);
                i += 1;
            }
            return EditValue.fromInlineTable(inline_tbl);
        },
    }
}

/// Converts a high-level `TomlTable` into a lossless `EditTable` (promoting nested tables and arrays of tables).
pub fn tomlTableToEditTable(allocator: std.mem.Allocator, tbl: *const TomlTable): !EditTable {
    let out = EditTable.new();
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < tbl.slots.items.len) {
        let slot = &tbl.slots.items[i];
        let kdup = try unsafe { allocator.dupe(u8, slot.key) };
        if (slot.value.kind == .Table) {
            let sub = try tomlTableToEditTable(allocator, &slot.value.table_val);
            * = try out.insert(allocator, kdup, EditItem.fromTable(sub));
        } else if (slot.value.kind == .Array and isArrayOfTables(&slot.value.array_val)) {
            let aot = EditArrayOfTables.new();
            errdefer aot.deinit(allocator);
            let k: usize = 0;
            while (k < slot.value.array_val.items.len) {
                let elem_tbl = try tomlTableToEditTable(allocator, &slot.value.array_val.items[k].table_val);
                try aot.push(allocator, elem_tbl);
                k += 1;
            }
            * = try out.insert(allocator, kdup, EditItem.fromArrayOfTables(aot));
        } else {
            let ev = try tomlValueToEditValue(allocator, &slot.value);
            * = try out.insert(allocator, kdup, EditItem.fromValue(ev));
        }
        i += 1;
    }
    return out;
}

/// Converts a high-level `TomlTable` into a mutable `DocumentMut`.
pub fn tomlTableToDocument(allocator: std.mem.Allocator, tbl: *const TomlTable): !DocumentMut {
    let root = try tomlTableToEditTable(allocator, tbl);
    return DocumentMut{
        root: root,
        trailing: .{},
        original_raw: null,
        span: null,
    };
}

/// Returns `true` if `arr` is non-empty and every element is a `TomlValue.Table`.
pub fn isArrayOfTables(arr: *const TomlArray): bool {
    if (arr.items.len == 0) {
        return false;
    }
    let i: usize = 0;
    while (i < arr.items.len) {
        if (arr.items[i].kind != .Table) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Traverses a dotted key path (e.g. `"package.metadata.docs"`) inside a `TomlTable`.
pub fn getTablePath(root: *TomlTable, dotted_path: []const u8): (*const TomlValue)? {
    if (dotted_path.len == 0) {
        return null;
    }
    let cur_tbl: *TomlTable = root;
    let start: usize = 0;
    let i: usize = 0;
    while (i <= dotted_path.len) {
        if (i == dotted_path.len or dotted_path[i] == '.') {
            let seg = dotted_path[start..i];
            if (i == dotted_path.len) {
                return cur_tbl.get(seg);
            }
            if (next_val := cur_tbl.getMut(seg)) {
                if (next_val.kind == .Table) {
                    cur_tbl = &next_val.table_val;
                    start = i + 1;
                } else {
                    return null;
                }
            } else {
                return null;
            }
        }
        i += 1;
    }
    return null;
}

/// Mutably traverses a dotted key path inside a `TomlTable`, creating intermediate tables as needed and setting `value`.
pub fn setTablePath(
    allocator: std.mem.Allocator,
    root: *TomlTable,
    dotted_path: []const u8,
    value: TomlValue,
): !void {
    if (dotted_path.len == 0) {
        return;
    }
    let cur_tbl: *TomlTable = root;
    let start: usize = 0;
    let i: usize = 0;
    while (i <= dotted_path.len) {
        if (i == dotted_path.len or dotted_path[i] == '.') {
            let seg = dotted_path[start..i];
            if (i == dotted_path.len) {
                let kdup = try unsafe { allocator.dupe(u8, seg) };
                if (old := try cur_tbl.insert(allocator, kdup, value)) {
                    let mut_old = old;
                    mut_old.deinit(allocator);
                }
                return;
            }
            if (next_val := cur_tbl.getMut(seg)) {
                if (next_val.kind != .Table) {
                    next_val.deinit(allocator);
                    *next_val = TomlValue.emptyTable();
                }
                cur_tbl = &next_val.table_val;
            } else {
                let kdup = try unsafe { allocator.dupe(u8, seg) };
                * = try cur_tbl.insert(allocator, kdup, TomlValue.emptyTable());
                if (created := cur_tbl.getMut(seg)) {
                    cur_tbl = &created.table_val;
                } else {
                    return;
                }
            }
            start = i + 1;
        }
        i += 1;
    }
}

/// Deep-merges `overlay` into `base` (recursively merging nested tables, replacing scalars and arrays).
pub fn mergeTables(allocator: std.mem.Allocator, base: *TomlTable, overlay: *const TomlTable): !void {
    let i: usize = 0;
    while (i < overlay.slots.items.len) {
        let slot = &overlay.slots.items[i];
        if (existing := base.getMut(slot.key)) {
            if (existing.kind == .Table and slot.value.kind == .Table) {
                try mergeTables(allocator, &existing.table_val, &slot.value.table_val);
            } else {
                let cloned = try slot.value.deepClone(allocator);
                existing.deinit(allocator);
                *existing = cloned;
            }
        } else {
            let kdup = try unsafe { allocator.dupe(u8, slot.key) };
            let cloned = try slot.value.deepClone(allocator);
            * = try base.insert(allocator, kdup, cloned);
        }
        i += 1;
    }
}
