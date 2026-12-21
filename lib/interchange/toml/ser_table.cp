// Source: crates.io/toml (https://github.com/toml-rs/toml)
// 1:1 CP port of `toml::ser::document` strategies (`TomlDocumentBuffer`, `TomlTableStrategy`, `toDottedToml`, `toCanonicalToml`, `toMinifiedToml`).

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import { Datetime } from "./datetime.cp";
import {
    BufferTomlWriter,
    TomlStringBuilder,
    writeTomlKeyStr,
    writeTomlFloat64,
    writeTomlStringAuto,
} from "./writer.cp";
import { TomlValue, TomlTable, TomlArray } from "./map.cp";
import { isArrayOfTables } from "./value.cp";

/// Compile-time feature gate for advanced TOML serialization strategies & canonicalization.
const FEATURE_TOML_SER_STRATEGY: bool = true;

/// Serialization strategy for emitting nested tables (`toml::ser::document::strategy`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum TomlTableStrategy: u8 {
    /// Standard `[table]` headers with implicit parent suppression.
    StandardHeaders = 0,
    /// Dotted-key flat assignments (`a.b.c = 1`) for leaf tables without headers.
    DottedKeys = 1,
    /// Compact inline tables (`a = { b = 1, c = 2 }`) when shallow and small.
    InlineSmallTables = 2,
    /// Canonical deterministic output (sorted keys, standard headers, LF newlines, minimal quotes).
    Canonical = 3,
}

/// A deferred table section buffered during two-pass document serialization (`toml::ser::document::Buffer`).
pub struct TomlBufferSection {
    /// Owned header path (e.g. `"[package.metadata]"` or `"[[bin]]"`).
    pub header: []u8 = "",
    /// Owned serialized body bytes for this section.
    pub body: []u8 = "",
    /// Whether this section is an array-of-tables element.
    pub is_aot: bool = false,

    /// Releases owned header and body slices.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.header.len > 0) {
            unsafe {
                allocator.free(_.header);
            }
        }
        if (_.body.len > 0) {
            unsafe {
                allocator.free(_.body);
            }
        }
    }
}

/// Multi-section document buffer mirroring `toml::ser::document::Buffer`.
///
/// Accumulates top-level key-values separately from child `[table]` and `[[array.of.tables]]`
/// sections so values are always guaranteed to precede headers.
pub struct TomlDocumentBuffer {
    /// Allocator owning all buffered sections.
    pub allocator: std.mem.Allocator,
    /// Root-level key-value buffer.
    pub root_body: BufferTomlWriter,
    /// Deferred child table / array-of-tables sections.
    pub sections: ManagedVec<TomlBufferSection> = ManagedVec<TomlBufferSection>.init(std.heap.page_allocator),

    /// Creates a new empty `TomlDocumentBuffer`.
    pub static fn init(allocator: std.mem.Allocator): TomlDocumentBuffer {
        return TomlDocumentBuffer{
            allocator: allocator,
            root_body: BufferTomlWriter.init(allocator),
            sections: ManagedVec<TomlBufferSection>.init(allocator),
        };
    }

    /// Releases all buffered memory.
    pub fn deinit(*_) {
        _.root_body.deinit();
        let i: usize = 0;
        while (i < _.sections.items.len) {
            _.sections.items[i].deinit(_.allocator);
            i += 1;
        }
        _.sections.deinit();
    }

    /// Appends a deferred section to the buffer.
    pub fn pushSection(*_, header: []u8, body: []u8, is_aot: bool): !void {
        _.sections.push(TomlBufferSection{
            header: header,
            body: body,
            is_aot: is_aot,
        }) catch return error.OutOfMemory;
    }

    /// Flushes `root_body` followed by all deferred `sections` into a single owned TOML string.
    pub fn finish(*_): ![]u8 {
        let out = OwnedBytes.init(_.allocator);
        errdefer out.deinit();
        if (_.root_body.len() > 0) {
            out.appendSlice(_.root_body.items()) catch return error.OutOfMemory;
        }
        let i: usize = 0;
        while (i < _.sections.items.len) {
            let sec = &_.sections.items[i];
            if (out.items.len > 0) {
                out.appendByte('\n') catch return error.OutOfMemory;
            }
            if (sec.header.len > 0) {
                out.appendSlice(sec.header) catch return error.OutOfMemory;
                out.appendByte('\n') catch return error.OutOfMemory;
            }
            if (sec.body.len > 0) {
                out.appendSlice(sec.body) catch return error.OutOfMemory;
            }
            i += 1;
        }
        return out.toOwnedSlice() catch return error.OutOfMemory;
    }
}

/// Configuration for `TomlStrategySerializer`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct TomlStrategyOptions {
    /// Active table emission strategy.
    pub strategy: TomlTableStrategy = .StandardHeaders,
    /// Maximum key count for inlining a shallow table under `.InlineSmallTables`.
    pub inline_max_keys: usize = 3,
    /// Whether to sort keys lexicographically at every table level.
    pub sort_keys: bool = false,
    /// Whether to omit spaces around `=` and `,` (minified output).
    pub minify: bool = false,

    /// Default canonical options (sorted keys, deterministic standard headers).
    pub static fn canonical(): TomlStrategyOptions {
        return TomlStrategyOptions{
            strategy: .Canonical,
            inline_max_keys: 0,
            sort_keys: true,
            minify: false,
        };
    }

    /// Dotted-key flat options.
    pub static fn dotted(): TomlStrategyOptions {
        return TomlStrategyOptions{
            strategy: .DottedKeys,
            inline_max_keys: 0,
            sort_keys: false,
            minify: false,
        };
    }

    /// Minified options (no extra spaces around `=` or `,`, compact inline small tables).
    pub static fn minified(): TomlStrategyOptions {
        return TomlStrategyOptions{
            strategy: .InlineSmallTables,
            inline_max_keys: 4,
            sort_keys: false,
            minify: true,
        };
    }
}

/// Strategy-driven TOML encoder supporting dotted-key compression, canonicalization, and minification.
pub struct TomlStrategySerializer {
    /// Allocator for temporary key stacks and output buffers.
    pub allocator: std.mem.Allocator,
    /// Formatting and strategy options.
    pub opts: TomlStrategyOptions = TomlStrategyOptions{},
    /// Output writer.
    pub writer: BufferTomlWriter,
    /// Active key path stack.
    pub path: ManagedVec<[]const u8> = ManagedVec<[]const u8>.init(std.heap.page_allocator),

    /// Creates a new `TomlStrategySerializer`.
    pub static fn init(allocator: std.mem.Allocator, opts: TomlStrategyOptions): TomlStrategySerializer {
        return TomlStrategySerializer{
            allocator: allocator,
            opts: opts,
            writer: BufferTomlWriter.init(allocator),
            path: ManagedVec<[]const u8>.init(allocator),
        };
    }

    /// Releases internal buffers.
    pub fn deinit(*_) {
        _.writer.deinit();
        _.path.deinit();
    }

    /// Serializes `table` according to `_.opts` and returns the owned UTF-8 TOML string.
    pub fn serialize(*_, table: *const TomlTable): ![]u8 {
        if (_.opts.sort_keys) {
            let cloned = try table.deepClone(_.allocator);
            defer cloned.deinit(_.allocator);
            sortTableRecursive(&cloned);
            try _.emitTable(&cloned, true);
        } else {
            try _.emitTable(table, true);
        }
        return try _.writer.toOwnedSlice();
    }

    /// Emits a table using the configured `TomlTableStrategy`.
    fn emitTable(*_, table: *const TomlTable, is_root: bool): !void {
        if (_.opts.strategy == .DottedKeys) {
            try _.emitDottedTable(table);
            return;
        }

        // Pass 1: direct values and optionally inlined shallow tables
        let i: usize = 0;
        while (i < table.slots.items.len) {
            let slot = &table.slots.items[i];
            let emit_inline = false;
            if (slot.value.kind == .Table) {
                if (_.opts.strategy == .InlineSmallTables and isShallowSmallTable(&slot.value.table_val, _.opts.inline_max_keys)) {
                    emit_inline = true;
                }
            }
            let is_aot = slot.value.kind == .Array and isArrayOfTables(&slot.value.array_val);
            if ((slot.value.kind != .Table and !is_aot) or emit_inline) {
                try writeTomlKeyStr(&_.writer, slot.key);
                try _.writeEq();
                try _.emitValue(&slot.value);
                try _.writer.newline();
            }
            i += 1;
        }

        // Pass 2: standard [subtable] headers and [[aot]] sections
        let j: usize = 0;
        while (j < table.slots.items.len) {
            let slot = &table.slots.items[j];
            if (slot.value.kind == .Table) {
                let was_inlined = _.opts.strategy == .InlineSmallTables
                    and isShallowSmallTable(&slot.value.table_val, _.opts.inline_max_keys);
                if (!was_inlined) {
                    _.path.push(slot.key) catch return error.OutOfMemory;
                    let sub = &slot.value.table_val;
                    let emit_header = sub.isEmpty() or _.hasNonHeaderChild(sub);
                    if (emit_header) {
                        if (_.writer.len() > 0 and !_.opts.minify) {
                            try _.writer.newline();
                        }
                        try _.emitHeader(false);
                        try _.writer.newline();
                    }
                    try _.emitTable(sub, false);
                    * = _.path.pop();
                }
            } else if (slot.value.kind == .Array and isArrayOfTables(&slot.value.array_val)) {
                _.path.push(slot.key) catch return error.OutOfMemory;
                let k: usize = 0;
                while (k < slot.value.array_val.items.len) {
                    if (_.writer.len() > 0 and !_.opts.minify) {
                        try _.writer.newline();
                    }
                    try _.emitHeader(true);
                    try _.writer.newline();
                    try _.emitTable(&slot.value.array_val.items[k].table_val, false);
                    k += 1;
                }
                * = _.path.pop();
            }
            j += 1;
        }
        * = is_root;
    }

    /// Emits all leaf entries in `table` using flat dotted keys (`a.b.c = val`).
    fn emitDottedTable(*_, table: *const TomlTable): !void {
        let i: usize = 0;
        while (i < table.slots.items.len) {
            let slot = &table.slots.items[i];
            _.path.push(slot.key) catch return error.OutOfMemory;
            if (slot.value.kind == .Table and !slot.value.table_val.isEmpty()) {
                try _.emitDottedTable(&slot.value.table_val);
            } else {
                try _.emitPathKeys();
                try _.writeEq();
                try _.emitValue(&slot.value);
                try _.writer.newline();
            }
            * = _.path.pop();
            i += 1;
        }
    }

    /// Emits any `TomlValue` (scalar, array, or inline table).
    fn emitValue(*_, value: *const TomlValue): !void {
        switch (value.kind) {
            .String => try writeTomlStringAuto(&_.writer, value.str_val),
            .Integer => try _.writer.writeI64(value.int_val),
            .Float => try writeTomlFloat64(&_.writer, value.float_val),
            .Boolean => try _.writer.writeBool(value.bool_val),
            .Datetime => try _.writer.writeDatetime(value.datetime_val),
            .Array => {
                try _.writer.openArray();
                let i: usize = 0;
                while (i < value.array_val.items.len) {
                    if (i > 0) {
                        try _.writeComma();
                    }
                    try _.emitValue(&value.array_val.items[i]);
                    i += 1;
                }
                try _.writer.closeArray();
            },
            .Table => {
                try _.writer.openInlineTable();
                if (!_.opts.minify and value.table_val.slots.items.len > 0) {
                    try _.writer.space();
                }
                let i: usize = 0;
                while (i < value.table_val.slots.items.len) {
                    if (i > 0) {
                        try _.writeComma();
                    }
                    let slot = &value.table_val.slots.items[i];
                    try writeTomlKeyStr(&_.writer, slot.key);
                    try _.writeEq();
                    try _.emitValue(&slot.value);
                    i += 1;
                }
                if (!_.opts.minify and value.table_val.slots.items.len > 0) {
                    try _.writer.space();
                }
                try _.writer.closeInlineTable();
            },
        }
    }

    fn emitHeader(*_, is_aot: bool): !void {
        if (is_aot) {
            try _.writer.openArrayOfTablesHeader();
        } else {
            try _.writer.openTableHeader();
        }
        try _.emitPathKeys();
        if (is_aot) {
            try _.writer.closeArrayOfTablesHeader();
        } else {
            try _.writer.closeTableHeader();
        }
    }

    fn emitPathKeys(*_): !void {
        let i: usize = 0;
        while (i < _.path.items.len) {
            if (i > 0) {
                try _.writer.keySep();
            }
            try writeTomlKeyStr(&_.writer, _.path.items[i]);
            i += 1;
        }
    }

    fn writeEq(*_): !void {
        if (_.opts.minify) {
            try _.writer.keyvalSep();
        } else {
            try _.writer.writeStr(" = ");
        }
    }

    fn writeComma(*_): !void {
        if (_.opts.minify) {
            try _.writer.valSep();
        } else {
            try _.writer.writeStr(", ");
        }
    }

    fn hasNonHeaderChild(table: *const TomlTable): bool {
        let i: usize = 0;
        while (i < table.slots.items.len) {
            let v = &table.slots.items[i].value;
            if (v.kind == .Table) {
                if (_.opts.strategy == .InlineSmallTables and isShallowSmallTable(&v.table_val, _.opts.inline_max_keys)) {
                    return true;
                }
            } else if (!(v.kind == .Array and isArrayOfTables(&v.array_val))) {
                return true;
            }
            i += 1;
        }
        return false;
    }
}

/// Returns `true` if `tbl` has at most `max_keys` entries and contains no nested tables or arrays.
pub fn isShallowSmallTable(tbl: *const TomlTable, max_keys: usize): bool {
    if (tbl.slots.items.len == 0 or tbl.slots.items.len > max_keys) {
        return false;
    }
    let i: usize = 0;
    while (i < tbl.slots.items.len) {
        let k = tbl.slots.items[i].value.kind;
        if (k == .Table or k == .Array) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Recursively sorts all keys in `table` and nested subtables lexicographically.
pub fn sortTableRecursive(table: *TomlTable) {
    table.sortKeys();
    let i: usize = 0;
    while (i < table.slots.items.len) {
        let v = &table.slots.items[i].value;
        if (v.kind == .Table) {
            sortTableRecursive(&v.table_val);
        } else if (v.kind == .Array) {
            let j: usize = 0;
            while (j < v.array_val.items.len) {
                if (v.array_val.items[j].kind == .Table) {
                    sortTableRecursive(&v.array_val.items[j].table_val);
                }
                j += 1;
            }
        }
        i += 1;
    }
}

/// Serializes `table` using flat dotted keys (`a.b.c = 1`).
@cfg(FEATURE_TOML_SER_STRATEGY)
pub fn toDottedToml(allocator: std.mem.Allocator, table: *const TomlTable): ![]u8 {
    let ser = TomlStrategySerializer.init(allocator, TomlStrategyOptions.dotted());
    defer ser.deinit();
    return try ser.serialize(table);
}

/// Serializes `table` into canonical deterministic TOML (sorted keys, standard headers).
@cfg(FEATURE_TOML_SER_STRATEGY)
pub fn toCanonicalToml(allocator: std.mem.Allocator, table: *const TomlTable): ![]u8 {
    let ser = TomlStrategySerializer.init(allocator, TomlStrategyOptions.canonical());
    defer ser.deinit();
    return try ser.serialize(table);
}

/// Serializes `table` into compact minified TOML.
@cfg(FEATURE_TOML_SER_STRATEGY)
pub fn toMinifiedToml(allocator: std.mem.Allocator, table: *const TomlTable): ![]u8 {
    let ser = TomlStrategySerializer.init(allocator, TomlStrategyOptions.minified());
    defer ser.deinit();
    return try ser.serialize(table);
}
