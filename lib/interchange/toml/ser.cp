// Source: crates.io/toml (https://github.com/toml-rs/toml)
// 1:1 CP port of `toml::ser` (`TomlSerError`, `TomlStyle`, `TomlDocSerializer`, `toString`, `toStringPretty`, `serializeTable`, `serializeValue`).

const std = @import("std");
import { ManagedVec } from "cap:col";
import { Datetime } from "./datetime.cp";
import {
    BufferTomlWriter,
    TomlStringBuilder,
    writeTomlKeyStr,
    writeTomlFloat64,
    writeTomlStringAuto,
    writeMlBasicString,
    writeMlLiteralString,
    canUseMlLiteralString,
} from "./writer.cp";
import { TomlValue, TomlTable, TomlArray } from "./map.cp";
import { isArrayOfTables } from "./value.cp";

/// Compile-time feature gate for `toml::ser` high-level serialization API.
const FEATURE_TOML_SER: bool = true;

/// Trait for types that can serialize themselves into a `TomlDocSerializer`.
pub trait TomlSerialize {
    /// Writes this value as TOML into `ser`.
    fn serializeToml(ser: *TomlDocSerializer): !void;
}

/// Structured serialization error category mirroring `toml::ser::Error`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum TomlSerErrorKind: u8 {
    /// Attempted to serialize a non-table value at document root.
    UnsupportedType = 0,
    /// Attempted to serialize a null/None value.
    UnsupportedNone = 1,
    /// Attempted to serialize a value after a table without table-last reordering.
    ValueAfterTable = 2,
    /// Non-string key in map.
    KeyNotString = 3,
    /// Integer out of `i64` range.
    OutOfRange = 4,
    /// Custom serialization error.
    Custom = 5,
}

/// High-level TOML serialization error mirroring `toml::ser::Error`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct TomlSerError {
    /// Error category.
    pub kind: TomlSerErrorKind = .Custom,
    /// Human-readable message.
    pub message: []const u8 = "",

    pub static fn unsupportedType(msg: []const u8): TomlSerError {
        return TomlSerError{ kind: .UnsupportedType, message: msg };
    }

    pub static fn unsupportedNone(): TomlSerError {
        return TomlSerError{ kind: .UnsupportedNone, message: "cannot serialize None in TOML" };
    }

    pub static fn valueAfterTable(): TomlSerError {
        return TomlSerError{ kind: .ValueAfterTable, message: "values must be emitted before tables" };
    }

    pub static fn keyNotString(): TomlSerError {
        return TomlSerError{ kind: .KeyNotString, message: "TOML keys must be strings" };
    }

    pub static fn outOfRange(msg: []const u8): TomlSerError {
        return TomlSerError{ kind: .OutOfRange, message: msg };
    }

    pub static fn custom(msg: []const u8): TomlSerError {
        return TomlSerError{ kind: .Custom, message: msg };
    }

    pub fn format(allocator: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(allocator, "TOML serialization error: {s}", .{_.message});
    }
}

/// Formatting style options mirroring `toml::ser::style::Style` (`to_string` vs `to_string_pretty`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct TomlStyle {
    /// Emit multiline arrays with indentation and trailing commas (`to_string_pretty`).
    pub multiline_array: bool = false,
    /// Emit multiline basic/literal strings when strings contain `\n`.
    pub multiline_string: bool = false,
    /// Indentation string for multiline arrays (default 4 spaces matching `toml` crate).
    pub array_indent: []const u8 = "    ",
    /// Emit empty parent headers only when the table itself is empty (implicit super-tables).
    pub implicit_parent_tables: bool = true,
    /// Use literal strings (`'...'`) when a string contains `"` or `\` and no single quotes.
    pub prefer_literal_strings: bool = true,
    /// Sort keys lexicographically before emitting.
    pub sort_keys: bool = false,
    /// Emit spaces around `=` (`key = value`).
    pub spaces_around_equals: bool = true,
    /// Emit spaces inside inline tables (`{ a = 1 }`).
    pub inline_table_spaces: bool = true,

    /// Compact default style (`toml::to_string`).
    pub static fn compact(): TomlStyle {
        return TomlStyle{
            multiline_array: false,
            multiline_string: false,
            array_indent: "    ",
            implicit_parent_tables: true,
            prefer_literal_strings: false,
            sort_keys: false,
            spaces_around_equals: true,
            inline_table_spaces: true,
        };
    }

    /// Pretty style (`toml::to_string_pretty`).
    pub static fn pretty(): TomlStyle {
        return TomlStyle{
            multiline_array: true,
            multiline_string: true,
            array_indent: "    ",
            implicit_parent_tables: true,
            prefer_literal_strings: true,
            sort_keys: false,
            spaces_around_equals: true,
            inline_table_spaces: true,
        };
    }
}

/// Document-level TOML serializer mirroring `toml::ser::Serializer` (`document` + `value` + `strategy`).
///
/// Automatically partitions each table into scalar/array entries first, followed by `[subtable]`
/// headers and `[[array.of.tables]]` sections so output is always valid TOML regardless of
/// map insertion order (`values before tables`).
pub struct TomlDocSerializer {
    /// Allocator for temporary key path stacks and output buffer.
    pub allocator: std.mem.Allocator,
    /// Underlying `BufferTomlWriter`.
    pub writer: BufferTomlWriter,
    /// Formatting style configuration.
    pub style: TomlStyle = TomlStyle{},
    /// Active table header path stack.
    pub path: ManagedVec<[]const u8> = ManagedVec<[]const u8>.init(std.heap.page_allocator),

    /// Creates a new `TomlDocSerializer` with the given `style`.
    pub static fn init(allocator: std.mem.Allocator, style: TomlStyle): TomlDocSerializer {
        return TomlDocSerializer{
            allocator: allocator,
            writer: BufferTomlWriter.init(allocator),
            style: style,
            path: ManagedVec<[]const u8>.init(allocator),
        };
    }

    /// Creates a compact `TomlDocSerializer` (`toml::Serializer::new`).
    pub static fn new(allocator: std.mem.Allocator): TomlDocSerializer {
        return TomlDocSerializer.init(allocator, TomlStyle.compact());
    }

    /// Creates a pretty `TomlDocSerializer` (`toml::Serializer::pretty`).
    pub static fn pretty(allocator: std.mem.Allocator): TomlDocSerializer {
        return TomlDocSerializer.init(allocator, TomlStyle.pretty());
    }

    /// Releases internal buffers.
    pub fn deinit(*_) {
        _.writer.deinit();
        _.path.deinit();
    }

    /// Detaches and returns the serialized UTF-8 TOML string.
    pub fn toOwnedSlice(*_): ![]u8 {
        return try _.writer.toOwnedSlice();
    }

    /// Serializes a root `TomlTable` into the internal buffer.
    pub fn serializeTable(*_, table: *const TomlTable): !void {
        try _.emitTableBody(table, true);
    }

    /// Serializes any standalone `TomlValue` (scalar, array, or inline table).
    pub fn serializeValue(*_, value: *const TomlValue, indent_level: usize): !void {
        switch (value.kind) {
            .String => try _.emitString(value.str_val),
            .Integer => try _.writer.writeI64(value.int_val),
            .Float => try writeTomlFloat64(&_.writer, value.float_val),
            .Boolean => try _.writer.writeBool(value.bool_val),
            .Datetime => try _.writer.writeDatetime(value.datetime_val),
            .Array => try _.emitArray(&value.array_val, indent_level),
            .Table => try _.emitInlineTable(&value.table_val),
        }
    }

    /// Emits a table body: Pass 1 emits direct values & non-AoT arrays; Pass 2 emits `[table]` and `[[aot]]`.
    fn emitTableBody(*_, table: *const TomlTable, is_root: bool): !void {
        // Pass 1: direct scalar values and regular arrays
        let i: usize = 0;
        while (i < table.slots.items.len) {
            let slot = &table.slots.items[i];
            let is_subtable = slot.value.kind == .Table;
            let is_aot = slot.value.kind == .Array and isArrayOfTables(&slot.value.array_val);
            if (!is_subtable and !is_aot) {
                try writeTomlKeyStr(&_.writer, slot.key);
                if (_.style.spaces_around_equals) {
                    try _.writer.writeStr(" = ");
                } else {
                    try _.writer.keyvalSep();
                }
                try _.serializeValue(&slot.value, 0);
                try _.writer.newline();
            }
            i += 1;
        }

        // Pass 2: standard subtables and arrays of tables
        let j: usize = 0;
        while (j < table.slots.items.len) {
            let slot = &table.slots.items[j];
            if (slot.value.kind == .Table) {
                _.path.push(slot.key) catch return error.OutOfMemory;
                let sub = &slot.value.table_val;
                let has_direct = _.tableHasDirectEntries(sub);
                let emit_header = !_.style.implicit_parent_tables or sub.isEmpty() or has_direct;
                if (emit_header) {
                    if (_.writer.len() > 0) {
                        try _.writer.newline();
                    }
                    try _.emitHeaderPath(false);
                    try _.writer.newline();
                }
                try _.emitTableBody(sub, false);
                * = _.path.pop();
            } else if (slot.value.kind == .Array and isArrayOfTables(&slot.value.array_val)) {
                _.path.push(slot.key) catch return error.OutOfMemory;
                let k: usize = 0;
                while (k < slot.value.array_val.items.len) {
                    if (_.writer.len() > 0) {
                        try _.writer.newline();
                    }
                    try _.emitHeaderPath(true);
                    try _.writer.newline();
                    let elem_tbl = &slot.value.array_val.items[k].table_val;
                    try _.emitTableBody(elem_tbl, false);
                    k += 1;
                }
                * = _.path.pop();
            }
            j += 1;
        }
        * = is_root;
    }

    /// Returns `true` if `table` contains at least one direct non-subtable / non-AoT value.
    fn tableHasDirectEntries(table: *const TomlTable): bool {
        let i: usize = 0;
        while (i < table.slots.items.len) {
            let v = &table.slots.items[i].value;
            if (v.kind != .Table and !(v.kind == .Array and isArrayOfTables(&v.array_val))) {
                return true;
            }
            i += 1;
        }
        return false;
    }

    /// Emits `[a.b.c]` or `[[a.b.c]]` from `_.path`.
    fn emitHeaderPath(*_, is_aot: bool): !void {
        if (is_aot) {
            try _.writer.openArrayOfTablesHeader();
        } else {
            try _.writer.openTableHeader();
        }
        let i: usize = 0;
        while (i < _.path.items.len) {
            if (i > 0) {
                try _.writer.keySep();
            }
            try writeTomlKeyStr(&_.writer, _.path.items[i]);
            i += 1;
        }
        if (is_aot) {
            try _.writer.closeArrayOfTablesHeader();
        } else {
            try _.writer.closeTableHeader();
        }
    }

    /// Emits a TOML string respecting `_.style.multiline_string` and `_.style.prefer_literal_strings`.
    fn emitString(*_, s: []const u8): !void {
        let builder = TomlStringBuilder{
            value: s,
            style: null,
            prefer_literal: _.style.prefer_literal_strings,
            allow_multiline: _.style.multiline_string,
        };
        try builder.writeTo(&_.writer);
    }

    /// Emits a TOML array in compact `[1, 2, 3]` or pretty multiline form.
    fn emitArray(*_, arr: *const TomlArray, indent_level: usize): !void {
        if (arr.items.len == 0) {
            try _.writer.writeStr("[]");
            return;
        }
        if (!_.style.multiline_array) {
            try _.writer.openArray();
            let i: usize = 0;
            while (i < arr.items.len) {
                if (i > 0) {
                    try _.writer.writeStr(", ");
                }
                try _.serializeValue(&arr.items[i], indent_level + 1);
                i += 1;
            }
            try _.writer.closeArray();
            return;
        }
        try _.writer.openArray();
        try _.writer.newline();
        let i: usize = 0;
        while (i < arr.items.len) {
            try _.emitIndent(indent_level + 1);
            try _.serializeValue(&arr.items[i], indent_level + 1);
            try _.writer.valSep();
            try _.writer.newline();
            i += 1;
        }
        try _.emitIndent(indent_level);
        try _.writer.closeArray();
    }

    /// Emits an inline table `{ k1 = v1, k2 = v2 }`.
    fn emitInlineTable(*_, tbl: *const TomlTable): !void {
        if (tbl.slots.items.len == 0) {
            try _.writer.writeStr("{}");
            return;
        }
        try _.writer.openInlineTable();
        if (_.style.inline_table_spaces) {
            try _.writer.space();
        }
        let i: usize = 0;
        while (i < tbl.slots.items.len) {
            if (i > 0) {
                try _.writer.writeStr(", ");
            }
            let slot = &tbl.slots.items[i];
            try writeTomlKeyStr(&_.writer, slot.key);
            if (_.style.spaces_around_equals) {
                try _.writer.writeStr(" = ");
            } else {
                try _.writer.keyvalSep();
            }
            try _.serializeValue(&slot.value, 0);
            i += 1;
        }
        if (_.style.inline_table_spaces) {
            try _.writer.space();
        }
        try _.writer.closeInlineTable();
    }

    /// Writes `level` repetitions of `_.style.array_indent`.
    fn emitIndent(*_, level: usize): !void {
        let i: usize = 0;
        while (i < level) {
            try _.writer.writeStr(_.style.array_indent);
            i += 1;
        }
    }
}

impl TomlSerialize for TomlTable {
    pub fn serializeToml(ser: *TomlDocSerializer): !void {
        try ser.serializeTable(&_);
    }
}

/// Serializes a `TomlTable` into a compact TOML string (`toml::to_string`).
@cfg(FEATURE_TOML_SER)
pub fn toString(allocator: std.mem.Allocator, table: *const TomlTable): ![]u8 {
    let ser = TomlDocSerializer.new(allocator);
    errdefer ser.deinit();
    try ser.serializeTable(table);
    let out = try ser.toOwnedSlice();
    ser.deinit();
    return out;
}

/// Serializes a `TomlTable` into a pretty-formatted TOML string (`toml::to_string_pretty`).
@cfg(FEATURE_TOML_SER)
pub fn toStringPretty(allocator: std.mem.Allocator, table: *const TomlTable): ![]u8 {
    let ser = TomlDocSerializer.pretty(allocator);
    errdefer ser.deinit();
    try ser.serializeTable(table);
    let out = try ser.toOwnedSlice();
    ser.deinit();
    return out;
}

/// Serializes a standalone `TomlValue` into a TOML string.
@cfg(FEATURE_TOML_SER)
pub fn valueToString(allocator: std.mem.Allocator, value: *const TomlValue): ![]u8 {
    if (value.kind == .Table) {
        return try toString(allocator, &value.table_val);
    }
    let ser = TomlDocSerializer.new(allocator);
    errdefer ser.deinit();
    try ser.serializeValue(value, 0);
    let out = try ser.toOwnedSlice();
    ser.deinit();
    return out;
}
