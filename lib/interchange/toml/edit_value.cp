// Source: crates.io/toml (https://github.com/toml-rs/toml)
// 1:1 CP port of `toml_edit::value`, `toml_edit::array`, & `toml_edit::inline_table` (`EditValue`, `EditArray`, `EditInlineTable`).

const std = @import("std");
import { ManagedVec } from "cap:col";
import { TomlSpan } from "./spanned.cp";
import { Datetime } from "./datetime.cp";
import { BufferTomlWriter } from "./writer.cp";
import {
    RawString,
    Decor,
    FormattedInt,
    FormattedFloat,
    FormattedBool,
    FormattedString,
    FormattedDatetime,
} from "./edit_repr.cp";
import { Key, KeyMut } from "./edit_key.cp";

/// Compile-time feature gate for `toml_edit` value, array, and inline table CST nodes.
const FEATURE_TOML_EDIT_VALUE: bool = true;

/// Discriminant for `EditValue` (`toml_edit::Value`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum EditValueKind: u8 {
    /// Formatted UTF-8 string.
    String = 0,
    /// Formatted 64-bit signed integer.
    Integer = 1,
    /// Formatted 64-bit floating-point number.
    Float = 2,
    /// Formatted boolean.
    Boolean = 3,
    /// Formatted RFC 3339 datetime.
    Datetime = 4,
    /// Lossless TOML array (`[...]`).
    Array = 5,
    /// Lossless TOML inline table (`{...}`).
    InlineTable = 6,

    /// Returns the human-readable TOML type name (`"string"`, `"integer"`, etc.).
    pub fn typeName(): []const u8 {
        switch (_) {
            .String => return "string",
            .Integer => return "integer",
            .Float => return "float",
            .Boolean => return "boolean",
            .Datetime => return "datetime",
            .Array => return "array",
            .InlineTable => return "inline table",
        }
    }
}

/// Entry stored inside an `EditInlineTable` preserving insertion order and key formatting.
pub struct EditInlineTableEntry {
    /// Formatted key.
    pub key: Key = Key{},
    /// Associated `EditValue`.
    pub value: EditValue = EditValue{},
    /// Whether this entry was created via dotted key syntax inside the inline table.
    pub dotted: bool = false,
}

/// Lossless TOML inline table (`{ k1 = v1, k2 = v2 }`) mirroring `toml_edit::InlineTable`.
pub struct EditInlineTable {
    /// Leading/trailing decor inside `{ ... }` (preamble before `}`).
    pub preamble: RawString = RawString{},
    /// Surrounding whitespace/comment decor outside `{ ... }`.
    pub decor: Decor = Decor{},
    /// Optional byte span covering `{ ... }`.
    pub span: TomlSpan? = null,
    /// Whether this inline table is dotted (`a.b = 1` synthetic representation).
    pub dotted: bool = false,
    /// Whether this inline table was implicitly created during dotted key expansion.
    pub implicit: bool = false,
    /// Whether to emit a trailing comma (TOML 1.1).
    pub trailing_comma: bool = false,
    /// Ordered key-value entries.
    pub entries: ManagedVec<EditInlineTableEntry> = ManagedVec<EditInlineTableEntry>.init(std.heap.page_allocator),

    /// Creates a new empty `EditInlineTable`.
    pub static fn new(): EditInlineTable {
        return EditInlineTable{
            preamble: RawString.empty(),
            decor: Decor.empty(),
            span: null,
            dotted: false,
            implicit: false,
            trailing_comma: false,
            entries: ManagedVec<EditInlineTableEntry>.init(std.heap.page_allocator),
        };
    }

    /// Recursively frees all entries owned by this inline table.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.entries.items[i].value.deinit(allocator);
            i += 1;
        }
        _.entries.deinit();
    }

    /// Returns the number of key-value pairs.
    pub fn len(): usize {
        return _.entries.items.len;
    }

    /// Returns `true` if this inline table has no entries.
    pub fn isEmpty(): bool {
        return _.entries.items.len == 0;
    }

    /// Clears all entries.
    pub fn clear(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.entries.items[i].value.deinit(allocator);
            i += 1;
        }
        _.entries.clearRetainingCapacity();
    }

    /// Returns `true` if `key` is present.
    pub fn containsKey(key: []const u8): bool {
        return _.indexOf(key) != null;
    }

    /// Finds the index of `key`, or `null` if absent.
    pub fn indexOf(key: []const u8): usize? {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (_.entries.items[i].key.eqlStr(key)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    /// Looks up a pointer to the `EditValue` for `key`.
    pub fn get(*_, key: []const u8): (*const EditValue)? {
        if (idx := _.indexOf(key)) {
            return &_.entries.items[idx].value;
        }
        return null;
    }

    /// Looks up a mutable pointer to the `EditValue` for `key`.
    pub fn getMut(*_, key: []const u8): (*EditValue)? {
        if (idx := _.indexOf(key)) {
            return &_.entries.items[idx].value;
        }
        return null;
    }

    /// Inserts or replaces `(key, value)` in the inline table. Returns the replaced `EditValue` if any.
    pub fn insert(*_, allocator: std.mem.Allocator, key: []const u8, value: EditValue): !EditValue? {
        return try _.insertFormatted(allocator, Key.new(key), value);
    }

    /// Inserts or replaces `(key, value)` preserving key formatting.
    pub fn insertFormatted(*_, allocator: std.mem.Allocator, key: Key, value: EditValue): !EditValue? {
        if (idx := _.indexOf(key.key)) {
            let old = _.entries.items[idx].value;
            _.entries.items[idx].value = value;
            return old;
        }
        if (_.entries.buf.len == 0) {
            _.entries.alloc = allocator;
        }
        try _.entries.push(EditInlineTableEntry{
            key: key,
            value: value,
            dotted: false,
        });
        return null;
    }

    /// Removes and returns the value associated with `key`, preserving relative order.
    pub fn remove(*_, key: []const u8): EditValue? {
        if (idx := _.indexOf(key)) {
            if (removed := _.entries.orderedRemove(idx)) {
                return removed.value;
            }
        }
        return null;
    }

    /// Sorts entries lexicographically by key.
    pub fn sortValues(*_) {
        let n = _.entries.items.len;
        if (n < 2) {
            return;
        }
        let i: usize = 1;
        while (i < n) {
            let cur = _.entries.items[i];
            let j = i;
            while (j > 0 and std.mem.order(u8, _.entries.items[j - 1].key.key, cur.key.key) == .gt) {
                _.entries.items[j] = _.entries.items[j - 1];
                j -= 1;
            }
            _.entries.items[j] = cur;
            i += 1;
        }
    }

    /// Resets formatting to canonical `{ k = v, ... }`.
    pub fn fmt(*_) {
        _.decor.clear();
        _.preamble = RawString.empty();
        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.entries.items[i].key.fmt();
            _.entries.items[i].value.fmt();
            i += 1;
        }
    }

    /// Marks whether this inline table is represented via dotted keys.
    pub fn setDotted(*_, yes: bool) {
        _.dotted = yes;
    }

    /// Returns `true` if this inline table is dotted.
    pub fn isDotted(): bool {
        return _.dotted;
    }

    /// Encodes this inline table into `writer`.
    pub fn encode(writer: *BufferTomlWriter, input: ([]const u8)?, default_prefix: []const u8, default_suffix: []const u8): !void {
        try _.decor.writePrefix(writer, input, default_prefix);
        try writer.openInlineTable();
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (i > 0) {
                try writer.valSep();
            }
            let entry = _.entries.items[i];
            let key_def_prefix: []const u8 = if (i == 0) { " " } else { " " };
            try entry.key.encodeLeaf(writer, input, key_def_prefix, " ");
            try writer.keyvalSep();
            let val_def_suffix: []const u8 = if (i + 1 == _.entries.items.len and !_.trailing_comma) { " " } else { "" };
            try entry.value.encode(writer, input, " ", val_def_suffix);
            i += 1;
        }
        if (_.trailing_comma and _.entries.items.len > 0) {
            try writer.valSep();
            try writer.space();
        }
        if (!_.preamble.isEmpty()) {
            try writer.writeStr(_.preamble.asStrWithInput(input));
        }
        try writer.closeInlineTable();
        try _.decor.writeSuffix(writer, input, default_suffix);
    }
}

/// Lossless TOML array (`[ v1, v2, ... ]`) mirroring `toml_edit::Array`.
pub struct EditArray {
    /// Trailing raw whitespace/comments before `]`.
    pub trailing: RawString = RawString{},
    /// Whether a trailing comma is emitted after the last element.
    pub trailing_comma: bool = false,
    /// Surrounding whitespace/comment decor outside `[ ... ]`.
    pub decor: Decor = Decor{},
    /// Optional byte span covering `[ ... ]`.
    pub span: TomlSpan? = null,
    /// Ordered array elements.
    pub values: ManagedVec<EditValue> = ManagedVec<EditValue>.init(std.heap.page_allocator),

    /// Creates a new empty `EditArray`.
    pub static fn new(): EditArray {
        return EditArray{
            trailing: RawString.empty(),
            trailing_comma: false,
            decor: Decor.empty(),
            span: null,
            values: ManagedVec<EditValue>.init(std.heap.page_allocator),
        };
    }

    /// Recursively frees all elements owned by this array.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.values.items.len) {
            _.values.items[i].deinit(allocator);
            i += 1;
        }
        _.values.deinit();
    }

    /// Returns the number of elements.
    pub fn len(): usize {
        return _.values.items.len;
    }

    /// Returns `true` if the array is empty.
    pub fn isEmpty(): bool {
        return _.values.items.len == 0;
    }

    /// Clears all elements.
    pub fn clear(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.values.items.len) {
            _.values.items[i].deinit(allocator);
            i += 1;
        }
        _.values.clearRetainingCapacity();
    }

    /// Returns a pointer to the element at `index`, or `null` if out of bounds.
    pub fn get(*_, index: usize): (*const EditValue)? {
        if (index >= _.values.items.len) {
            return null;
        }
        return &_.values.items[index];
    }

    /// Returns a mutable pointer to the element at `index`, or `null` if out of bounds.
    pub fn getMut(*_, index: usize): (*EditValue)? {
        if (index >= _.values.items.len) {
            return null;
        }
        return &_.values.items[index];
    }

    /// Appends `value` to the end of the array.
    pub fn push(*_, allocator: std.mem.Allocator, value: EditValue): !void {
        if (_.values.buf.len == 0) {
            _.values.alloc = allocator;
        }
        try _.values.push(value);
    }

    /// Inserts `value` at `index`.
    pub fn insert(*_, allocator: std.mem.Allocator, index: usize, value: EditValue): !void {
        let clamped = if (index > _.values.items.len) { _.values.items.len } else { index };
        if (_.values.buf.len == 0) {
            _.values.alloc = allocator;
        }
        try _.values.insert(clamped, value);
    }

    /// Replaces the element at `index`, returning the previous value (or `null` if out of bounds).
    pub fn replace(*_, index: usize, value: EditValue): EditValue? {
        if (index >= _.values.items.len) {
            return null;
        }
        let old = _.values.items[index];
        _.values.items[index] = value;
        return old;
    }

    /// Removes and returns the element at `index`, or `null` if out of bounds.
    pub fn remove(*_, index: usize): EditValue? {
        if (index >= _.values.items.len) {
            return null;
        }
        return _.values.orderedRemove(index);
    }

    /// Sets whether to emit a trailing comma after the last element.
    pub fn setTrailingComma(*_, yes: bool) {
        _.trailing_comma = yes;
    }

    /// Returns `true` if trailing comma is enabled.
    pub fn hasTrailingComma(): bool {
        return _.trailing_comma;
    }

    /// Sets trailing raw whitespace/comments before `]`.
    pub fn setTrailing(*_, trailing: []const u8) {
        _.trailing = RawString.explicit(trailing);
    }

    /// Resets formatting to canonical single-line `[v1, v2]`.
    pub fn fmt(*_) {
        _.decor.clear();
        _.trailing = RawString.empty();
        _.trailing_comma = false;
        let i: usize = 0;
        while (i < _.values.items.len) {
            _.values.items[i].fmt();
            i += 1;
        }
    }

    /// Encodes this array into `writer`.
    pub fn encode(writer: *BufferTomlWriter, input: ([]const u8)?, default_prefix: []const u8, default_suffix: []const u8): !void {
        try _.decor.writePrefix(writer, input, default_prefix);
        try writer.openArray();
        let i: usize = 0;
        while (i < _.values.items.len) {
            if (i > 0) {
                try writer.valSep();
            }
            let def_p: []const u8 = if (i == 0) { "" } else { " " };
            try _.values.items[i].encode(writer, input, def_p, "");
            i += 1;
        }
        if (_.trailing_comma and _.values.items.len > 0) {
            try writer.valSep();
        }
        if (!_.trailing.isEmpty()) {
            try writer.writeStr(_.trailing.asStrWithInput(input));
        }
        try writer.closeArray();
        try _.decor.writeSuffix(writer, input, default_suffix);
    }
}

/// Lossless TOML value node mirroring `toml_edit::Value`.
pub struct EditValue {
    /// Active variant kind.
    pub kind: EditValueKind = .Boolean,
    /// String payload (when `kind == .String`).
    pub str_val: FormattedString = FormattedString{},
    /// Integer payload (when `kind == .Integer`).
    pub int_val: FormattedInt = FormattedInt{},
    /// Float payload (when `kind == .Float`).
    pub float_val: FormattedFloat = FormattedFloat{},
    /// Boolean payload (when `kind == .Boolean`).
    pub bool_val: FormattedBool = FormattedBool{},
    /// Datetime payload (when `kind == .Datetime`).
    pub datetime_val: FormattedDatetime = FormattedDatetime{},
    /// Array payload (when `kind == .Array`).
    pub array_val: EditArray = EditArray{},
    /// Inline table payload (when `kind == .InlineTable`).
    pub inline_table_val: EditInlineTable = EditInlineTable{},

    /// Creates a string `EditValue`.
    pub static fn fromString(s: []const u8): EditValue {
        return EditValue{ kind: .String, str_val: FormattedString.new(s) };
    }

    /// Creates a formatted string `EditValue`.
    pub static fn fromFormattedString(fs: FormattedString): EditValue {
        return EditValue{ kind: .String, str_val: fs };
    }

    /// Creates an integer `EditValue`.
    pub static fn fromInt(v: i64): EditValue {
        return EditValue{ kind: .Integer, int_val: FormattedInt.new(v) };
    }

    /// Creates a formatted integer `EditValue`.
    pub static fn fromFormattedInt(fi: FormattedInt): EditValue {
        return EditValue{ kind: .Integer, int_val: fi };
    }

    /// Creates a float `EditValue`.
    pub static fn fromFloat(v: f64): EditValue {
        return EditValue{ kind: .Float, float_val: FormattedFloat.new(v) };
    }

    /// Creates a formatted float `EditValue`.
    pub static fn fromFormattedFloat(ff: FormattedFloat): EditValue {
        return EditValue{ kind: .Float, float_val: ff };
    }

    /// Creates a boolean `EditValue`.
    pub static fn fromBool(v: bool): EditValue {
        return EditValue{ kind: .Boolean, bool_val: FormattedBool.new(v) };
    }

    /// Creates a formatted boolean `EditValue`.
    pub static fn fromFormattedBool(fb: FormattedBool): EditValue {
        return EditValue{ kind: .Boolean, bool_val: fb };
    }

    /// Creates a datetime `EditValue`.
    pub static fn fromDatetime(dt: Datetime): EditValue {
        return EditValue{ kind: .Datetime, datetime_val: FormattedDatetime.new(dt) };
    }

    /// Creates a formatted datetime `EditValue`.
    pub static fn fromFormattedDatetime(fd: FormattedDatetime): EditValue {
        return EditValue{ kind: .Datetime, datetime_val: fd };
    }

    /// Creates an array `EditValue`.
    pub static fn fromArray(arr: EditArray): EditValue {
        return EditValue{ kind: .Array, array_val: arr };
    }

    /// Creates an inline table `EditValue`.
    pub static fn fromInlineTable(tbl: EditInlineTable): EditValue {
        return EditValue{ kind: .InlineTable, inline_table_val: tbl };
    }

    /// Recursively frees any heap memory held by nested arrays or inline tables.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.kind == .Array) {
            _.array_val.deinit(allocator);
        } else if (_.kind == .InlineTable) {
            _.inline_table_val.deinit(allocator);
        }
    }

    /// Returns the human-readable TOML type name.
    pub fn typeName(): []const u8 {
        return _.kind.typeName();
    }

    /// Returns `true` if this value is a string.
    pub fn isStr(): bool {
        return _.kind == .String;
    }

    /// Returns `true` if this value is an integer.
    pub fn isInteger(): bool {
        return _.kind == .Integer;
    }

    /// Returns `true` if this value is a float.
    pub fn isFloat(): bool {
        return _.kind == .Float;
    }

    /// Returns `true` if this value is a boolean.
    pub fn isBool(): bool {
        return _.kind == .Boolean;
    }

    /// Returns `true` if this value is a datetime.
    pub fn isDatetime(): bool {
        return _.kind == .Datetime;
    }

    /// Returns `true` if this value is an array.
    pub fn isArray(): bool {
        return _.kind == .Array;
    }

    /// Returns `true` if this value is an inline table.
    pub fn isInlineTable(): bool {
        return _.kind == .InlineTable;
    }

    /// Extracts the string slice if `kind == .String`.
    pub fn asStr(): ([]const u8)? {
        if (_.kind == .String) {
            return _.str_val.value;
        }
        return null;
    }

    /// Extracts the integer if `kind == .Integer`.
    pub fn asInteger(): i64? {
        if (_.kind == .Integer) {
            return _.int_val.value;
        }
        return null;
    }

    /// Extracts the float if `kind == .Float`.
    pub fn asFloat(): f64? {
        if (_.kind == .Float) {
            return _.float_val.value;
        }
        return null;
    }

    /// Extracts the boolean if `kind == .Boolean`.
    pub fn asBool(): bool? {
        if (_.kind == .Boolean) {
            return _.bool_val.value;
        }
        return null;
    }

    /// Extracts the datetime if `kind == .Datetime`.
    pub fn asDatetime(): Datetime? {
        if (_.kind == .Datetime) {
            return _.datetime_val.value;
        }
        return null;
    }

    /// Returns a mutable pointer to the inner `EditArray` if `kind == .Array`.
    pub fn asArrayMut(*_): (*EditArray)? {
        if (_.kind == .Array) {
            return &_.array_val;
        }
        return null;
    }

    /// Returns a mutable pointer to the inner `EditInlineTable` if `kind == .InlineTable`.
    pub fn asInlineTableMut(*_): (*EditInlineTable)? {
        if (_.kind == .InlineTable) {
            return &_.inline_table_val;
        }
        return null;
    }

    /// Returns a mutable pointer to this value's `Decor`.
    pub fn decorMut(*_): *Decor {
        switch (_.kind) {
            .String => return &_.str_val.decor,
            .Integer => return &_.int_val.decor,
            .Float => return &_.float_val.decor,
            .Boolean => return &_.bool_val.decor,
            .Datetime => return &_.datetime_val.decor,
            .Array => return &_.array_val.decor,
            .InlineTable => return &_.inline_table_val.decor,
        }
    }

    /// Returns the byte span of this value, if available.
    pub fn span(): TomlSpan? {
        switch (_.kind) {
            .String => return _.str_val.span(),
            .Integer => return _.int_val.span(),
            .Float => return _.float_val.span(),
            .Boolean => return _.bool_val.span(),
            .Datetime => return _.datetime_val.span(),
            .Array => return _.array_val.span,
            .InlineTable => return _.inline_table_val.span,
        }
    }

    /// Resets formatting and raw repr on this value recursively.
    pub fn fmt(*_) {
        switch (_.kind) {
            .String => _.str_val.fmt(),
            .Integer => _.int_val.fmt(),
            .Float => _.float_val.fmt(),
            .Boolean => _.bool_val.fmt(),
            .Datetime => _.datetime_val.fmt(),
            .Array => _.array_val.fmt(),
            .InlineTable => _.inline_table_val.fmt(),
        }
    }

    /// Encodes this value (including decor) into `writer`.
    pub fn encode(writer: *BufferTomlWriter, input: ([]const u8)?, default_prefix: []const u8, default_suffix: []const u8): !void {
        switch (_.kind) {
            .String => try _.str_val.encode(writer, input, default_prefix, default_suffix),
            .Integer => try _.int_val.encode(writer, input, default_prefix, default_suffix),
            .Float => try _.float_val.encode(writer, input, default_prefix, default_suffix),
            .Boolean => try _.bool_val.encode(writer, input, default_prefix, default_suffix),
            .Datetime => try _.datetime_val.encode(writer, input, default_prefix, default_suffix),
            .Array => try _.array_val.encode(writer, input, default_prefix, default_suffix),
            .InlineTable => try _.inline_table_val.encode(writer, input, default_prefix, default_suffix),
        }
    }
}
