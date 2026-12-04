// Source: crates.io/toml (https://github.com/toml-rs/toml)
// 1:1 CP port of `toml_edit::document` & `toml_edit::encode` (`Document`, `DocumentMut`, `ImDocument`, `EditEncoder`).

const std = @import("std");
import { TomlSpan } from "./spanned.cp";
import { BufferTomlWriter } from "./writer.cp";
import { RawString, Decor } from "./edit_repr.cp";
import { Key, encodeDottedPath } from "./edit_key.cp";
import { EditValue } from "./edit_value.cp";
import { EditItem, EditTable, EditArrayOfTables } from "./edit_table.cp";

/// Compile-time feature gate for `toml_edit` documents and lossless round-trip encoder.
const FEATURE_TOML_EDIT_DOCUMENT: bool = true;

/// Immutable lossless TOML document holding the original raw source alongside its parsed CST (`toml_edit::ImDocument`).
pub struct ImDocument {
    /// Root table of the TOML document.
    pub root: EditTable = EditTable{},
    /// Trailing whitespace/comments at the end of the document.
    pub trailing: RawString = RawString{},
    /// Original raw UTF-8 source buffer (for zero-copy spanned repr resolution).
    pub raw: []const u8 = "",
    /// Optional byte span covering the entire document.
    pub span: TomlSpan? = null,

    /// Creates an empty `ImDocument`.
    pub static fn empty(): ImDocument {
        return ImDocument{
            root: EditTable.new(),
            trailing: RawString.empty(),
            raw: "",
            span: null,
        };
    }

    /// Frees all CST nodes owned by this document.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.root.deinit(allocator);
    }

    /// Returns the original raw TOML source string.
    pub fn rawStr(): []const u8 {
        return _.raw;
    }

    /// Returns a pointer to the root `EditTable`.
    pub fn asTable(*_): *const EditTable {
        return &_.root;
    }

    /// Returns the trailing raw whitespace/comments.
    pub fn getTrailing(): RawString {
        return _.trailing;
    }

    /// Converts this `ImDocument` into a mutable `DocumentMut` (moving ownership of `root`).
    pub fn intoMut(*_): DocumentMut {
        let doc = DocumentMut{
            root: _.root,
            trailing: _.trailing,
            original_raw: if (_.raw.len > 0) { _.raw } else { null },
            span: _.span,
        };
        _.root = EditTable.new();
        return doc;
    }

    /// Encodes the document losslessly back into a TOML string.
    pub fn toTomlString(allocator: std.mem.Allocator): ![]u8 {
        let w = BufferTomlWriter.init(allocator);
        errdefer w.deinit();
        let src: ([]const u8)? = if (_.raw.len > 0) { _.raw } else { null };
        let enc = EditEncoder.new(allocator, &w, src);
        try enc.encodeDocument(&_.root, _.trailing);
        return try w.toOwnedSlice();
    }
}

/// Mutable format-preserving TOML document (`toml_edit::DocumentMut` / `toml_edit::Document`).
pub struct DocumentMut {
    /// Root table of the TOML document.
    pub root: EditTable = EditTable{},
    /// Trailing whitespace/comments after the final entry.
    pub trailing: RawString = RawString{},
    /// Optional original source buffer for resolving unedited spanned reprs.
    pub original_raw: ([]const u8)? = null,
    /// Optional document byte span.
    pub span: TomlSpan? = null,

    /// Creates a new empty `DocumentMut`.
    pub static fn new(): DocumentMut {
        return DocumentMut{
            root: EditTable.new(),
            trailing: RawString.empty(),
            original_raw: null,
            span: null,
        };
    }

    /// Frees all CST nodes owned by this document.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.root.deinit(allocator);
    }

    /// Returns a const pointer to the root `EditTable`.
    pub fn asTable(*_): *const EditTable {
        return &_.root;
    }

    /// Returns a mutable pointer to the root `EditTable`.
    pub fn asTableMut(*_): *EditTable {
        return &_.root;
    }

    /// Returns the number of top-level entries in the root table.
    pub fn len(): usize {
        return _.root.len();
    }

    /// Returns `true` if the root table has no entries.
    pub fn isEmpty(): bool {
        return _.root.isEmpty();
    }

    /// Returns `true` if top-level `key` exists.
    pub fn containsKey(key: []const u8): bool {
        return _.root.containsKey(key);
    }

    /// Looks up a const pointer to top-level `key`.
    pub fn get(*_, key: []const u8): (*const EditItem)? {
        return _.root.get(key);
    }

    /// Looks up a mutable pointer to top-level `key`.
    pub fn getMut(*_, key: []const u8): (*EditItem)? {
        return _.root.getMut(key);
    }

    /// Inserts or replaces a top-level `(key, item)`.
    pub fn insert(*_, allocator: std.mem.Allocator, key: []const u8, item: EditItem): !EditItem? {
        return try _.root.insert(allocator, key, item);
    }

    /// Removes and returns a top-level item by `key`.
    pub fn remove(*_, key: []const u8): EditItem? {
        return _.root.remove(key);
    }

    /// Sets the trailing raw whitespace/comments at the end of the document.
    pub fn setTrailing(*_, trailing: []const u8) {
        _.trailing = RawString.explicit(trailing);
    }

    /// Returns the trailing `RawString`.
    pub fn getTrailing(): RawString {
        return _.trailing;
    }

    /// Resets formatting across the entire document to canonical TOML style.
    pub fn fmt(*_) {
        _.root.fmt();
        _.trailing = RawString.empty();
    }

    /// Encodes this document into an owned TOML UTF-8 string preserving all comments and whitespace.
    pub fn toTomlString(allocator: std.mem.Allocator): ![]u8 {
        let w = BufferTomlWriter.init(allocator);
        errdefer w.deinit();
        let enc = EditEncoder.new(allocator, &w, _.original_raw);
        try enc.encodeDocument(&_.root, _.trailing);
        return try w.toOwnedSlice();
    }
}

/// Alias matching `toml_edit::Document` (mutable document).
pub const Document = DocumentMut;

/// Lossless TOML CST encoder mirroring `toml_edit::encode`.
///
/// Emits direct key-value pairs first (including dotted subtables), followed by explicit
/// `[table]` headers and `[[array.of.tables]]` sections while preserving all `Decor` and `RawString`s.
pub struct EditEncoder {
    /// Allocator used for temporary header path stacks.
    pub allocator: std.mem.Allocator,
    /// Target `BufferTomlWriter`.
    pub writer: *BufferTomlWriter,
    /// Optional original input buffer for spanned `RawString`s.
    pub input: ([]const u8)? = null,

    /// Creates a new `EditEncoder`.
    pub static fn new(allocator: std.mem.Allocator, writer: *BufferTomlWriter, input: ([]const u8)?): EditEncoder {
        return EditEncoder{
            allocator: allocator,
            writer: writer,
            input: input,
        };
    }

    /// Encodes a complete document (`root` + `trailing`).
    pub fn encodeDocument(*_, root: *const EditTable, trailing: RawString): !void {
        let path: std.ArrayListUnmanaged(Key) = .{};
        defer path.deinit(_.allocator);
        try _.encodeTableBody(root, &path, true);
        if (!trailing.isEmpty()) {
            try _.writer.writeStr(trailing.asStrWithInput(_.input));
        }
    }

    /// Encodes a table's direct entries (values and dotted subtables), then its child `[table]` and `[[aot]]` sections.
    pub fn encodeTableBody(*_, table: *const EditTable, path: *std.ArrayListUnmanaged(Key), is_root: bool): !void {
        // Pass 1: direct values and dotted subtables
        let i: usize = 0;
        while (i < table.entries.items.len) {
            let entry = table.entries.items[i];
            if (entry.item.kind == .Value) {
                try entry.key.encodeLeaf(_.writer, _.input, "", " ");
                try _.writer.keyvalSep();
                try entry.item.value_val.encode(_.writer, _.input, " ", "");
                try _.writer.newline();
            } else if (entry.item.kind == .Table and entry.item.table_val.dotted) {
                let dotted_prefix: std.ArrayListUnmanaged(Key) = .{};
                defer dotted_prefix.deinit(_.allocator);
                try dotted_prefix.append(_.allocator, entry.key);
                try _.encodeDottedTable(&entry.item.table_val, &dotted_prefix);
            }
            i += 1;
        }

        // Pass 2: non-dotted subtables and arrays of tables
        let j: usize = 0;
        while (j < table.entries.items.len) {
            let entry = table.entries.items[j];
            if (entry.item.kind == .Table and !entry.item.table_val.dotted) {
                try path.append(_.allocator, entry.key);
                let sub = &entry.item.table_val;
                let emit_header = !sub.implicit or sub.isEmpty() or sub.hasDirectValues();
                if (emit_header) {
                    let default_prefix: []const u8 = if (is_root and _.writer.len() == 0) { "" } else { "\n" };
                    try sub.decor.writePrefix(_.writer, _.input, default_prefix);
                    try _.writer.openTableHeader();
                    try encodeDottedPath(_.writer, path.items, _.input);
                    try _.writer.closeTableHeader();
                    try sub.decor.writeSuffix(_.writer, _.input, "");
                    try _.writer.newline();
                }
                try _.encodeTableBody(sub, path, false);
                * = path.pop();
            } else if (entry.item.kind == .ArrayOfTables) {
                try path.append(_.allocator, entry.key);
                let aot = &entry.item.aot_val;
                let k: usize = 0;
                while (k < aot.values.items.len) {
                    let elem = &aot.values.items[k];
                    let default_prefix: []const u8 = if (is_root and _.writer.len() == 0 and k == 0) { "" } else { "\n" };
                    try elem.decor.writePrefix(_.writer, _.input, default_prefix);
                    try _.writer.openArrayOfTablesHeader();
                    try encodeDottedPath(_.writer, path.items, _.input);
                    try _.writer.closeArrayOfTablesHeader();
                    try elem.decor.writeSuffix(_.writer, _.input, "");
                    try _.writer.newline();
                    try _.encodeTableBody(elem, path, false);
                    k += 1;
                }
                * = path.pop();
            }
            j += 1;
        }
    }

    /// Recursively encodes a dotted subtable (`a.b.c = val`).
    fn encodeDottedTable(*_, table: *const EditTable, prefix: *std.ArrayListUnmanaged(Key)): !void {
        let i: usize = 0;
        while (i < table.entries.items.len) {
            let entry = table.entries.items[i];
            if (entry.item.kind == .Value) {
                try encodeDottedPath(_.writer, prefix.items, _.input);
                try _.writer.keySep();
                try entry.key.encodeLeaf(_.writer, _.input, "", " ");
                try _.writer.keyvalSep();
                try entry.item.value_val.encode(_.writer, _.input, " ", "");
                try _.writer.newline();
            } else if (entry.item.kind == .Table) {
                try prefix.append(_.allocator, entry.key);
                try _.encodeDottedTable(&entry.item.table_val, prefix);
                * = prefix.pop();
            }
            i += 1;
        }
    }
}
