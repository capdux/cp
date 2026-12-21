// Source: crates.io/toml (https://github.com/toml-rs/toml)
// Configurable TOML source code formatter & style checker (`TomlFormatConfig`, `TomlFormatter`, `formatTomlSource`, `checkTomlFormatted`).

const std = @import("std");
import { ManagedVec } from "cap:col";
import { BufferTomlWriter, writeTomlKeyStr } from "./writer.cp";
import { EditValue, EditArray, EditInlineTable } from "./edit_value.cp";
import { EditItem, EditTable, EditArrayOfTables } from "./edit_table.cp";
import { DocumentMut } from "./edit_document.cp";
import { parseDocumentMut } from "./edit_parser.cp";
import { SortKeysVisitor } from "./edit_visit.cp";
import { Key, encodeDottedPath } from "./edit_key.cp";

/// Compile-time feature gate for the configurable TOML source formatter.
const FEATURE_TOML_FORMATTER: bool = true;

/// Formatting configuration mirroring Taplo / `toml_edit` pretty-printing options.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct TomlFormatConfig {
    /// Number of spaces per indentation level for multiline arrays.
    pub indent_spaces: usize = 2,
    /// Target maximum line width before expanding arrays across multiple lines.
    pub column_width: usize = 80,
    /// Emit trailing commas in multiline arrays.
    pub array_trailing_comma: bool = true,
    /// Always expand arrays with more than `array_auto_expand_len` elements.
    pub array_auto_expand_len: usize = 4,
    /// Sort keys alphabetically within every table.
    pub reorder_keys: bool = false,
    /// Emit spaces inside inline tables (`{ a = 1 }` vs `{a = 1}`).
    pub inline_table_spaces: bool = true,
    /// Emit a single blank line before `[table]` and `[[array.of.tables]]` headers.
    pub blank_line_before_tables: bool = true,
    /// Use CRLF (`\r\n`) instead of LF (`\n`).
    pub crlf: bool = false,
    /// Ensure the formatted document ends with a trailing newline.
    pub trailing_newline: bool = true,

    /// Default idiomatic TOML formatting options.
    pub static fn defaults(): TomlFormatConfig {
        return TomlFormatConfig{};
    }

    /// Compact single-line-oriented formatting options.
    pub static fn compact(): TomlFormatConfig {
        return TomlFormatConfig{
            indent_spaces: 2,
            column_width: 120,
            array_trailing_comma: false,
            array_auto_expand_len: 16,
            reorder_keys: false,
            inline_table_spaces: true,
            blank_line_before_tables: true,
            crlf: false,
            trailing_newline: true,
        };
    }
}

/// Configurable TOML CST formatter.
pub struct TomlFormatter {
    /// Allocator owning temporary buffers and path stacks.
    pub allocator: std.mem.Allocator,
    /// Active formatting options.
    pub config: TomlFormatConfig = TomlFormatConfig{},
    /// Target output writer.
    pub writer: BufferTomlWriter,
    /// Active table header path stack.
    pub path: ManagedVec<Key>,

    /// Creates a new `TomlFormatter`.
    pub static fn init(allocator: std.mem.Allocator, config: TomlFormatConfig): TomlFormatter {
        return TomlFormatter{
            allocator: allocator,
            config: config,
            writer: BufferTomlWriter.init(allocator),
            path: ManagedVec<Key>.init(allocator),
        };
    }

    /// Releases internal buffers.
    pub fn deinit(*_) {
        _.writer.deinit();
        _.path.deinit();
    }

    /// Formats a `DocumentMut` into an owned UTF-8 TOML string.
    pub fn formatDocument(*_, doc: *DocumentMut): ![]u8 {
        if (_.config.reorder_keys) {
            let sk = SortKeysVisitor.new(true);
            sk.apply(doc);
        }
        try _.emitTableBody(&doc.root, doc.original_raw, true);
        if (!_.config.trailing_newline and _.writer.len() > 0) {
            let items = _.writer.items();
            if (items[items.len - 1] == '\n') {
                _.writer.buf.len -= 1;
                _.writer.buf.items = _.writer.buf.buf[0.._.writer.buf.len];
                if (_.writer.len() > 0 and _.writer.items()[_.writer.len() - 1] == '\r') {
                    _.writer.buf.len -= 1;
                    _.writer.buf.items = _.writer.buf.buf[0.._.writer.buf.len];
                }
            }
        }
        return try _.writer.toOwnedSlice();
    }

    /// Emits a table's direct entries followed by child `[table]` and `[[aot]]` sections.
    fn emitTableBody(*_, tbl: *const EditTable, input: ([]const u8)?, is_root: bool): !void {
        // Pass 1: direct values and dotted tables
        let i: usize = 0;
        while (i < tbl.entries.items.len) {
            let entry = &tbl.entries.items[i];
            if (entry.item.kind == .Value) {
                try writeTomlKeyStr(&_.writer, entry.key.key);
                try _.writer.writeStr(" = ");
                try _.emitValue(&entry.item.value_val, input, 0);
                try _.writeNewline();
            } else if (entry.item.kind == .Table and entry.item.table_val.dotted) {
                let dpath = ManagedVec<Key>.init(_.allocator);
                try dpath.push(entry.key);
                try _.emitDottedEntries(&entry.item.table_val, &dpath, input);
            }
            i += 1;
        }

        // Pass 2: standard subtables and arrays of tables
        let j: usize = 0;
        while (j < tbl.entries.items.len) {
            let entry = &tbl.entries.items[j];
            if (entry.item.kind == .Table and !entry.item.table_val.dotted) {
                try _.path.push(entry.key);
                let sub = &entry.item.table_val;
                let emit_hdr = !sub.implicit or sub.isEmpty() or sub.hasDirectValues();
                if (emit_hdr) {
                    if (_.config.blank_line_before_tables and _.writer.len() > 0) {
                        try _.writeNewline();
                    }
                    try _.writer.openTableHeader();
                    try _.emitPathHeader();
                    try _.writer.closeTableHeader();
                    try _.writeNewline();
                }
                try _.emitTableBody(sub, input, false);
                * = _.path.pop();
            } else if (entry.item.kind == .ArrayOfTables) {
                try _.path.push(entry.key);
                let k: usize = 0;
                while (k < entry.item.aot_val.values.items.len) {
                    if (_.config.blank_line_before_tables and _.writer.len() > 0) {
                        try _.writeNewline();
                    }
                    try _.writer.openArrayOfTablesHeader();
                    try _.emitPathHeader();
                    try _.writer.closeArrayOfTablesHeader();
                    try _.writeNewline();
                    try _.emitTableBody(&entry.item.aot_val.values.items[k], input, false);
                    k += 1;
                }
                * = _.path.pop();
            }
            j += 1;
        }
        * = is_root;
    }

    fn emitDottedEntries(
        *_,
        tbl: *const EditTable,
        prefix: *ManagedVec<Key>,
        input: ([]const u8)?,
    ): !void {
        let i: usize = 0;
        while (i < tbl.entries.items.len) {
            let entry = &tbl.entries.items[i];
            if (entry.item.kind == .Value) {
                let p: usize = 0;
                while (p < prefix.items.len) {
                    try writeTomlKeyStr(&_.writer, prefix.items[p].key);
                    try _.writer.keySep();
                    p += 1;
                }
                try writeTomlKeyStr(&_.writer, entry.key.key);
                try _.writer.writeStr(" = ");
                try _.emitValue(&entry.item.value_val, input, 0);
                try _.writeNewline();
            } else if (entry.item.kind == .Table) {
                try prefix.push(entry.key);
                try _.emitDottedEntries(&entry.item.table_val, prefix, input);
                * = prefix.pop();
            }
            i += 1;
        }
    }

    /// Emits an `EditValue` with automatic multiline array wrapping.
    fn emitValue(*_, val: *const EditValue, input: ([]const u8)?, indent_level: usize): !void {
        switch (val.kind) {
            .String => try val.str_val.encode(&_.writer, input, "", ""),
            .Integer => try val.int_val.encode(&_.writer, input, "", ""),
            .Float => try val.float_val.encode(&_.writer, input, "", ""),
            .Boolean => try val.bool_val.encode(&_.writer, input, "", ""),
            .Datetime => try val.datetime_val.encode(&_.writer, input, "", ""),
            .Array => try _.emitArray(&val.array_val, input, indent_level),
            .InlineTable => try _.emitInlineTable(&val.inline_table_val, input),
        }
    }

    fn emitArray(*_, arr: *const EditArray, input: ([]const u8)?, indent_level: usize): !void {
        if (arr.values.items.len == 0) {
            try _.writer.writeStr("[]");
            return;
        }
        let expand = arr.values.items.len > _.config.array_auto_expand_len or _.arrayContainsCompound(arr);
        if (!expand) {
            try _.writer.openArray();
            let i: usize = 0;
            while (i < arr.values.items.len) {
                if (i > 0) {
                    try _.writer.writeStr(", ");
                }
                try _.emitValue(&arr.values.items[i], input, indent_level + 1);
                i += 1;
            }
            try _.writer.closeArray();
            return;
        }
        try _.writer.openArray();
        try _.writeNewline();
        let i: usize = 0;
        while (i < arr.values.items.len) {
            try _.writeIndent(indent_level + 1);
            try _.emitValue(&arr.values.items[i], input, indent_level + 1);
            if (i + 1 < arr.values.items.len or _.config.array_trailing_comma) {
                try _.writer.valSep();
            }
            try _.writeNewline();
            i += 1;
        }
        try _.writeIndent(indent_level);
        try _.writer.closeArray();
    }

    fn emitInlineTable(*_, tbl: *const EditInlineTable, input: ([]const u8)?): !void {
        if (tbl.entries.items.len == 0) {
            try _.writer.writeStr("{}");
            return;
        }
        try _.writer.openInlineTable();
        if (_.config.inline_table_spaces) {
            try _.writer.space();
        }
        let i: usize = 0;
        while (i < tbl.entries.items.len) {
            if (i > 0) {
                try _.writer.writeStr(", ");
            }
            let e = &tbl.entries.items[i];
            try writeTomlKeyStr(&_.writer, e.key.key);
            try _.writer.writeStr(" = ");
            try _.emitValue(&e.value, input, 0);
            i += 1;
        }
        if (_.config.inline_table_spaces) {
            try _.writer.space();
        }
        try _.writer.closeInlineTable();
    }

    fn arrayContainsCompound(arr: *const EditArray): bool {
        let i: usize = 0;
        while (i < arr.values.items.len) {
            let k = arr.values.items[i].kind;
            if (k == .Array or k == .InlineTable) {
                return true;
            }
            i += 1;
        }
        return false;
    }

    fn emitPathHeader(*_): !void {
        let i: usize = 0;
        while (i < _.path.items.len) {
            if (i > 0) {
                try _.writer.keySep();
            }
            try writeTomlKeyStr(&_.writer, _.path.items[i].key);
            i += 1;
        }
    }

    fn writeIndent(*_, level: usize): !void {
        let count = level * _.config.indent_spaces;
        let i: usize = 0;
        while (i < count) {
            try _.writer.space();
            i += 1;
        }
    }

    fn writeNewline(*_): !void {
        if (_.config.crlf) {
            try _.writer.writeStr("\r\n");
        } else {
            try _.writer.newline();
        }
    }
}

/// Parses and formats a TOML source string according to `config`. Returns `null` if parsing fails.
@cfg(FEATURE_TOML_FORMATTER)
pub fn formatTomlSource(
    allocator: std.mem.Allocator,
    input: []const u8,
    config: TomlFormatConfig,
): !([]u8)? {
    let res = try parseDocumentMut(allocator, input);
    if (!res.is_ok) {
        return null;
    }
    let doc = res.doc;
    defer doc.deinit(allocator);
    let formatter = TomlFormatter.init(allocator, config);
    defer formatter.deinit();
    return try formatter.formatDocument(&doc);
}

/// Returns `true` if `input` is already formatted identically to `formatTomlSource(input, config)`.
@cfg(FEATURE_TOML_FORMATTER)
pub fn checkTomlFormatted(
    allocator: std.mem.Allocator,
    input: []const u8,
    config: TomlFormatConfig,
): !bool {
    if (formatted := try formatTomlSource(allocator, input, config)) {
        defer unsafe { allocator.free(formatted); }
        return std.mem.eql(u8, input, formatted);
    }
    return false;
}
