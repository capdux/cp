// Source: crates.io/toml (https://github.com/toml-rs/toml)
// 1:1 CP port of `toml_edit::visit` & `toml_edit::visit_mut` (`Visit`, `VisitMut`, migrated `empty_visit!` & `empty_visit_mut!`, concrete AST visitors).

const std = @import("std");
import { TomlSpan } from "./spanned.cp";
import { Datetime } from "./datetime.cp";
import {
    RawString,
    Decor,
    FormattedInt,
    FormattedFloat,
    FormattedBool,
    FormattedString,
    FormattedDatetime,
} from "./edit_repr.cp";
import { Key } from "./edit_key.cp";
import { EditValue, EditArray, EditInlineTable } from "./edit_value.cp";
import { EditItem, EditTable, EditArrayOfTables } from "./edit_table.cp";
import { DocumentMut } from "./edit_document.cp";

/// Compile-time feature gate for `toml_edit` immutable and mutable CST visitors.
const FEATURE_TOML_EDIT_VISIT: bool = true;

/// Immutable CST visitor trait mirroring `toml_edit::visit::Visit<'doc>`.
///
/// Paired with the migrated `empty_visit!` default traversal functions (`visitDocument`,
/// `visitTable`, `visitInlineTable`, `visitTableLikeKv`, `visitArray`, `visitArrayOfTables`,
/// `visitItem`, `visitValue`, `visitInteger`, `visitFloat`, `visitBoolean`, `visitDatetime`,
/// `visitString`, `visitFormatted`).
pub trait Visit {
    /// Visits a `DocumentMut` root.
    fn onDocument(*_, doc: *const DocumentMut);

    /// Visits an `EditItem`.
    fn onItem(*_, item: *const EditItem);

    /// Visits an `EditTable`.
    fn onTable(*_, table: *const EditTable);

    /// Visits an `EditInlineTable`.
    fn onInlineTable(*_, table: *const EditInlineTable);

    /// Visits a key-value pair inside any table-like container.
    fn onTableLikeKv(*_, key: Key, item: *const EditItem);

    /// Visits an `EditArray`.
    fn onArray(*_, array: *const EditArray);

    /// Visits an `EditArrayOfTables`.
    fn onArrayOfTables(*_, aot: *const EditArrayOfTables);

    /// Visits an `EditValue`.
    fn onValue(*_, value: *const EditValue);

    /// Visits a `FormattedBool`.
    fn onBoolean(*_, node: *const FormattedBool);

    /// Visits a `FormattedDatetime`.
    fn onDatetime(*_, node: *const FormattedDatetime);

    /// Visits a `FormattedFloat`.
    fn onFloat(*_, node: *const FormattedFloat);

    /// Visits a `FormattedInt`.
    fn onInteger(*_, node: *const FormattedInt);

    /// Visits a `FormattedString`.
    fn onString(*_, node: *const FormattedString);
}

/// Mutable CST visitor trait mirroring `toml_edit::visit_mut::VisitMut`.
///
/// Paired with the migrated `empty_visit_mut!` default mutable traversal functions.
pub trait VisitMut {
    /// Mutably visits a `DocumentMut` root.
    fn onDocumentMut(*_, doc: *DocumentMut);

    /// Mutably visits an `EditItem`.
    fn onItemMut(*_, item: *EditItem);

    /// Mutably visits an `EditTable`.
    fn onTableMut(*_, table: *EditTable);

    /// Mutably visits an `EditInlineTable`.
    fn onInlineTableMut(*_, table: *EditInlineTable);

    /// Mutably visits a key-item entry inside an `EditTable`.
    fn onTableKvMut(*_, key: *Key, item: *EditItem);

    /// Mutably visits an `EditArray`.
    fn onArrayMut(*_, array: *EditArray);

    /// Mutably visits an `EditArrayOfTables`.
    fn onArrayOfTablesMut(*_, aot: *EditArrayOfTables);

    /// Mutably visits an `EditValue`.
    fn onValueMut(*_, value: *EditValue);

    /// Mutably visits a `FormattedBool`.
    fn onBooleanMut(*_, node: *FormattedBool);

    /// Mutably visits a `FormattedDatetime`.
    fn onDatetimeMut(*_, node: *FormattedDatetime);

    /// Mutably visits a `FormattedFloat`.
    fn onFloatMut(*_, node: *FormattedFloat);

    /// Mutably visits a `FormattedInt`.
    fn onIntegerMut(*_, node: *FormattedInt);

    /// Mutably visits a `FormattedString`.
    fn onStringMut(*_, node: *FormattedString);
}

/// Migrated `empty_visit!` default immutable traversal helper for `DocumentMut`.
@cfg(FEATURE_TOML_EDIT_VISIT)
pub fn emptyVisitDocument(visitor: *StatsVisitor, doc: *const DocumentMut) {
    visitor.onTable(&doc.root);
}

/// Migrated `empty_visit!` default immutable traversal helper for `EditTable`.
@cfg(FEATURE_TOML_EDIT_VISIT)
pub fn emptyVisitTable(visitor: *StatsVisitor, table: *const EditTable) {
    let i: usize = 0;
    while (i < table.entries.items.len) {
        let entry = &table.entries.items[i];
        visitor.onTableLikeKv(entry.key, &entry.item);
        i += 1;
    }
}

/// Migrated `empty_visit!` default immutable traversal helper for `EditItem`.
@cfg(FEATURE_TOML_EDIT_VISIT)
pub fn emptyVisitItem(visitor: *StatsVisitor, item: *const EditItem) {
    switch (item.kind) {
        .None => {},
        .Value => visitor.onValue(&item.value_val),
        .Table => visitor.onTable(&item.table_val),
        .ArrayOfTables => visitor.onArrayOfTables(&item.aot_val),
    }
}

/// Migrated `empty_visit!` default immutable traversal helper for `EditValue`.
@cfg(FEATURE_TOML_EDIT_VISIT)
pub fn emptyVisitValue(visitor: *StatsVisitor, value: *const EditValue) {
    switch (value.kind) {
        .String => visitor.onString(&value.str_val),
        .Integer => visitor.onInteger(&value.int_val),
        .Float => visitor.onFloat(&value.float_val),
        .Boolean => visitor.onBoolean(&value.bool_val),
        .Datetime => visitor.onDatetime(&value.datetime_val),
        .Array => visitor.onArray(&value.array_val),
        .InlineTable => visitor.onInlineTable(&value.inline_table_val),
    }
}

/// Migrated `empty_visit!` default immutable traversal helper for `EditArray`.
@cfg(FEATURE_TOML_EDIT_VISIT)
pub fn emptyVisitArray(visitor: *StatsVisitor, array: *const EditArray) {
    let i: usize = 0;
    while (i < array.values.items.len) {
        visitor.onValue(&array.values.items[i]);
        i += 1;
    }
}

/// Migrated `empty_visit!` default immutable traversal helper for `EditInlineTable`.
@cfg(FEATURE_TOML_EDIT_VISIT)
pub fn emptyVisitInlineTable(visitor: *StatsVisitor, table: *const EditInlineTable) {
    let i: usize = 0;
    while (i < table.entries.items.len) {
        visitor.onValue(&table.entries.items[i].value);
        i += 1;
    }
}

/// Migrated `empty_visit!` default immutable traversal helper for `EditArrayOfTables`.
@cfg(FEATURE_TOML_EDIT_VISIT)
pub fn emptyVisitArrayOfTables(visitor: *StatsVisitor, aot: *const EditArrayOfTables) {
    let i: usize = 0;
    while (i < aot.values.items.len) {
        visitor.onTable(&aot.values.items[i]);
        i += 1;
    }
}

/// Statistics collector implementing `Visit` (counts tables, keys, arrays, scalars, and nesting depth).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct StatsVisitor {
    /// Total standard/dotted tables visited.
    pub table_count: usize = 0,
    /// Total inline tables visited.
    pub inline_table_count: usize = 0,
    /// Total arrays of tables visited.
    pub array_of_tables_count: usize = 0,
    /// Total arrays visited.
    pub array_count: usize = 0,
    /// Total key-value entries visited.
    pub key_count: usize = 0,
    /// Total string scalars visited.
    pub string_count: usize = 0,
    /// Total integer scalars visited.
    pub int_count: usize = 0,
    /// Total float scalars visited.
    pub float_count: usize = 0,
    /// Total boolean scalars visited.
    pub bool_count: usize = 0,
    /// Total datetime scalars visited.
    pub datetime_count: usize = 0,
    /// Current traversal depth.
    pub current_depth: usize = 0,
    /// Maximum traversal depth reached.
    pub max_depth: usize = 0,

    /// Creates a zeroed `StatsVisitor`.
    pub static fn new(): StatsVisitor {
        return StatsVisitor{};
    }

    /// Returns total scalar count across all primitive types.
    pub fn totalScalars(): usize {
        return _.string_count + _.int_count + _.float_count + _.bool_count + _.datetime_count;
    }

    /// Returns total container count across tables, inline tables, arrays, and arrays of tables.
    pub fn totalContainers(): usize {
        return _.table_count + _.inline_table_count + _.array_of_tables_count + _.array_count;
    }

    /// Enters a nested container and updates `max_depth`.
    fn enterDepth(*_) {
        _.current_depth += 1;
        if (_.current_depth > _.max_depth) {
            _.max_depth = _.current_depth;
        }
    }

    /// Exits a nested container.
    fn exitDepth(*_) {
        if (_.current_depth > 0) {
            _.current_depth -= 1;
        }
    }

    /// Walks a `DocumentMut` and populates all counters.
    pub fn walkDocument(*_, doc: *const DocumentMut) {
        _.onDocument(doc);
    }
}

impl Visit for StatsVisitor {
    pub fn onDocument(*_, doc: *const DocumentMut) {
        emptyVisitDocument(_, doc);
    }

    pub fn onItem(*_, item: *const EditItem) {
        emptyVisitItem(_, item);
    }

    pub fn onTable(*_, table: *const EditTable) {
        _.table_count += 1;
        _.enterDepth();
        emptyVisitTable(_, table);
        _.exitDepth();
    }

    pub fn onInlineTable(*_, table: *const EditInlineTable) {
        _.inline_table_count += 1;
        _.enterDepth();
        _.key_count += table.entries.items.len;
        emptyVisitInlineTable(_, table);
        _.exitDepth();
    }

    pub fn onTableLikeKv(*_, key: Key, item: *const EditItem) {
        * = key;
        _.key_count += 1;
        _.onItem(item);
    }

    pub fn onArray(*_, array: *const EditArray) {
        _.array_count += 1;
        _.enterDepth();
        emptyVisitArray(_, array);
        _.exitDepth();
    }

    pub fn onArrayOfTables(*_, aot: *const EditArrayOfTables) {
        _.array_of_tables_count += 1;
        _.enterDepth();
        emptyVisitArrayOfTables(_, aot);
        _.exitDepth();
    }

    pub fn onValue(*_, value: *const EditValue) {
        emptyVisitValue(_, value);
    }

    pub fn onBoolean(*_, node: *const FormattedBool) {
        * = node;
        _.bool_count += 1;
    }

    pub fn onDatetime(*_, node: *const FormattedDatetime) {
        * = node;
        _.datetime_count += 1;
    }

    pub fn onFloat(*_, node: *const FormattedFloat) {
        * = node;
        _.float_count += 1;
    }

    pub fn onInteger(*_, node: *const FormattedInt) {
        * = node;
        _.int_count += 1;
    }

    pub fn onString(*_, node: *const FormattedString) {
        * = node;
        _.string_count += 1;
    }
}

/// Visitor that collects every fully-qualified dotted key path in a `DocumentMut`.
pub struct KeyCollectorVisitor {
    /// Allocator owning collected path strings.
    pub allocator: std.mem.Allocator,
    /// Collected dotted key paths (e.g. `"package.name"`, `"dependencies.serde"`).
    pub paths: std.ArrayListUnmanaged([]u8) = .{},
    /// Current prefix stack.
    pub prefix: std.ArrayListUnmanaged([]const u8) = .{},
    /// Whether to include intermediate table headers in `paths`.
    pub include_tables: bool = false,

    /// Creates a new `KeyCollectorVisitor`.
    pub static fn init(allocator: std.mem.Allocator, include_tables: bool): KeyCollectorVisitor {
        return KeyCollectorVisitor{
            allocator: allocator,
            paths: .{},
            prefix: .{},
            include_tables: include_tables,
        };
    }

    /// Frees all collected path strings and internal buffers.
    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.paths.items.len) {
            _.allocator.free(_.paths.items[i]);
            i += 1;
        }
        _.paths.deinit(_.allocator);
        _.prefix.deinit(_.allocator);
    }

    /// Collects all dotted key paths in `doc`.
    pub fn collect(*_, doc: *const DocumentMut): !void {
        try _.visitTable(&doc.root);
    }

    /// Recursively visits a table and records leaf (and optionally table) paths.
    fn visitTable(*_, table: *const EditTable): !void {
        let i: usize = 0;
        while (i < table.entries.items.len) {
            let entry = &table.entries.items[i];
            try _.prefix.append(_.allocator, entry.key.key);
            if (entry.item.kind == .Value) {
                if (entry.item.value_val.kind == .InlineTable) {
                    if (_.include_tables) {
                        try _.recordCurrentPath();
                    }
                    try _.visitInlineTable(&entry.item.value_val.inline_table_val);
                } else {
                    try _.recordCurrentPath();
                }
            } else if (entry.item.kind == .Table) {
                if (_.include_tables) {
                    try _.recordCurrentPath();
                }
                try _.visitTable(&entry.item.table_val);
            } else if (entry.item.kind == .ArrayOfTables) {
                let k: usize = 0;
                while (k < entry.item.aot_val.values.items.len) {
                    try _.visitTable(&entry.item.aot_val.values.items[k]);
                    k += 1;
                }
            }
            * = _.prefix.pop();
            i += 1;
        }
    }

    /// Recursively visits an inline table.
    fn visitInlineTable(*_, tbl: *const EditInlineTable): !void {
        let i: usize = 0;
        while (i < tbl.entries.items.len) {
            let entry = &tbl.entries.items[i];
            try _.prefix.append(_.allocator, entry.key.key);
            if (entry.value.kind == .InlineTable) {
                if (_.include_tables) {
                    try _.recordCurrentPath();
                }
                try _.visitInlineTable(&entry.value.inline_table_val);
            } else {
                try _.recordCurrentPath();
            }
            * = _.prefix.pop();
            i += 1;
        }
    }

    /// Joins `_.prefix` with `.` and appends to `_.paths`.
    fn recordCurrentPath(*_): !void {
        let buf: std.ArrayListUnmanaged(u8) = .{};
        errdefer buf.deinit(_.allocator);
        let i: usize = 0;
        while (i < _.prefix.items.len) {
            if (i > 0) {
                try buf.append(_.allocator, '.');
            }
            try buf.appendSlice(_.allocator, _.prefix.items[i]);
            i += 1;
        }
        let owned = try buf.toOwnedSlice(_.allocator);
        try _.paths.append(_.allocator, owned);
    }
}

/// Mutable visitor implementing `VisitMut` that canonicalizes formatting across an entire `DocumentMut`
/// (migrating `toml_edit::ser::pretty::Pretty` and `empty_visit_mut!`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct PrettyFormatVisitor {
    /// Whether to make empty/headerless parent tables implicit.
    pub make_parent_tables_implicit: bool = true,
    /// Whether to enable trailing commas on multiline arrays.
    pub array_trailing_comma: bool = false,
    /// Count of nodes normalized.
    pub formatted_nodes: usize = 0,

    /// Creates a new `PrettyFormatVisitor`.
    pub static fn new(): PrettyFormatVisitor {
        return PrettyFormatVisitor{};
    }

    /// Applies pretty formatting across `doc`.
    pub fn apply(*_, doc: *DocumentMut) {
        _.onDocumentMut(doc);
    }
}

impl VisitMut for PrettyFormatVisitor {
    pub fn onDocumentMut(*_, doc: *DocumentMut) {
        doc.trailing = RawString.empty();
        _.onTableMut(&doc.root);
    }

    pub fn onItemMut(*_, item: *EditItem) {
        switch (item.kind) {
            .None => {},
            .Value => _.onValueMut(&item.value_val),
            .Table => _.onTableMut(&item.table_val),
            .ArrayOfTables => _.onArrayOfTablesMut(&item.aot_val),
        }
    }

    pub fn onTableMut(*_, table: *EditTable) {
        table.decor.clear();
        _.formatted_nodes += 1;
        if (_.make_parent_tables_implicit and !table.isEmpty() and !table.hasDirectValues()) {
            table.setImplicit(true);
        }
        let i: usize = 0;
        while (i < table.entries.items.len) {
            _.onTableKvMut(&table.entries.items[i].key, &table.entries.items[i].item);
            i += 1;
        }
    }

    pub fn onInlineTableMut(*_, table: *EditInlineTable) {
        table.decor.clear();
        table.preamble = RawString.empty();
        _.formatted_nodes += 1;
        let i: usize = 0;
        while (i < table.entries.items.len) {
            table.entries.items[i].key.fmt();
            _.onValueMut(&table.entries.items[i].value);
            i += 1;
        }
    }

    pub fn onTableKvMut(*_, key: *Key, item: *EditItem) {
        key.fmt();
        _.onItemMut(item);
    }

    pub fn onArrayMut(*_, array: *EditArray) {
        array.decor.clear();
        array.trailing = RawString.empty();
        array.trailing_comma = _.array_trailing_comma;
        _.formatted_nodes += 1;
        let i: usize = 0;
        while (i < array.values.items.len) {
            _.onValueMut(&array.values.items[i]);
            i += 1;
        }
    }

    pub fn onArrayOfTablesMut(*_, aot: *EditArrayOfTables) {
        _.formatted_nodes += 1;
        let i: usize = 0;
        while (i < aot.values.items.len) {
            _.onTableMut(&aot.values.items[i]);
            i += 1;
        }
    }

    pub fn onValueMut(*_, value: *EditValue) {
        switch (value.kind) {
            .String => _.onStringMut(&value.str_val),
            .Integer => _.onIntegerMut(&value.int_val),
            .Float => _.onFloatMut(&value.float_val),
            .Boolean => _.onBooleanMut(&value.bool_val),
            .Datetime => _.onDatetimeMut(&value.datetime_val),
            .Array => _.onArrayMut(&value.array_val),
            .InlineTable => _.onInlineTableMut(&value.inline_table_val),
        }
    }

    pub fn onBooleanMut(*_, node: *FormattedBool) {
        node.fmt();
        node.decor.clear();
        _.formatted_nodes += 1;
    }

    pub fn onDatetimeMut(*_, node: *FormattedDatetime) {
        node.fmt();
        node.decor.clear();
        _.formatted_nodes += 1;
    }

    pub fn onFloatMut(*_, node: *FormattedFloat) {
        node.fmt();
        node.decor.clear();
        _.formatted_nodes += 1;
    }

    pub fn onIntegerMut(*_, node: *FormattedInt) {
        node.fmt();
        node.decor.clear();
        _.formatted_nodes += 1;
    }

    pub fn onStringMut(*_, node: *FormattedString) {
        node.fmt();
        node.decor.clear();
        _.formatted_nodes += 1;
    }
}

/// Mutable visitor implementing `VisitMut` that strips all comments and whitespace decor while preserving raw value reprs.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct StripDecorVisitor {
    /// Count of decors cleared.
    pub stripped_count: usize = 0,

    /// Creates a new `StripDecorVisitor`.
    pub static fn new(): StripDecorVisitor {
        return StripDecorVisitor{};
    }

    /// Strips all decor across `doc`.
    pub fn apply(*_, doc: *DocumentMut) {
        _.onDocumentMut(doc);
    }
}

impl VisitMut for StripDecorVisitor {
    pub fn onDocumentMut(*_, doc: *DocumentMut) {
        doc.trailing = RawString.empty();
        _.onTableMut(&doc.root);
    }

    pub fn onItemMut(*_, item: *EditItem) {
        switch (item.kind) {
            .None => {},
            .Value => _.onValueMut(&item.value_val),
            .Table => _.onTableMut(&item.table_val),
            .ArrayOfTables => _.onArrayOfTablesMut(&item.aot_val),
        }
    }

    pub fn onTableMut(*_, table: *EditTable) {
        table.decor.clear();
        _.stripped_count += 1;
        let i: usize = 0;
        while (i < table.entries.items.len) {
            _.onTableKvMut(&table.entries.items[i].key, &table.entries.items[i].item);
            i += 1;
        }
    }

    pub fn onInlineTableMut(*_, table: *EditInlineTable) {
        table.decor.clear();
        table.preamble = RawString.empty();
        _.stripped_count += 1;
        let i: usize = 0;
        while (i < table.entries.items.len) {
            table.entries.items[i].key.leaf_decor.clear();
            table.entries.items[i].key.dotted_decor.clear();
            _.onValueMut(&table.entries.items[i].value);
            i += 1;
        }
    }

    pub fn onTableKvMut(*_, key: *Key, item: *EditItem) {
        key.leaf_decor.clear();
        key.dotted_decor.clear();
        _.stripped_count += 1;
        _.onItemMut(item);
    }

    pub fn onArrayMut(*_, array: *EditArray) {
        array.decor.clear();
        array.trailing = RawString.empty();
        _.stripped_count += 1;
        let i: usize = 0;
        while (i < array.values.items.len) {
            _.onValueMut(&array.values.items[i]);
            i += 1;
        }
    }

    pub fn onArrayOfTablesMut(*_, aot: *EditArrayOfTables) {
        let i: usize = 0;
        while (i < aot.values.items.len) {
            _.onTableMut(&aot.values.items[i]);
            i += 1;
        }
    }

    pub fn onValueMut(*_, value: *EditValue) {
        value.decorMut().clear();
        _.stripped_count += 1;
        if (value.kind == .Array) {
            _.onArrayMut(&value.array_val);
        } else if (value.kind == .InlineTable) {
            _.onInlineTableMut(&value.inline_table_val);
        }
    }

    pub fn onBooleanMut(*_, node: *FormattedBool) {
        node.decor.clear();
        _.stripped_count += 1;
    }

    pub fn onDatetimeMut(*_, node: *FormattedDatetime) {
        node.decor.clear();
        _.stripped_count += 1;
    }

    pub fn onFloatMut(*_, node: *FormattedFloat) {
        node.decor.clear();
        _.stripped_count += 1;
    }

    pub fn onIntegerMut(*_, node: *FormattedInt) {
        node.decor.clear();
        _.stripped_count += 1;
    }

    pub fn onStringMut(*_, node: *FormattedString) {
        node.decor.clear();
        _.stripped_count += 1;
    }
}

/// Mutable visitor implementing `VisitMut` that recursively sorts all table and inline-table keys lexicographically.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct SortKeysVisitor {
    /// Whether to sort inline tables in addition to standard tables.
    pub sort_inline_tables: bool = true,
    /// Number of tables sorted.
    pub tables_sorted: usize = 0,

    /// Creates a new `SortKeysVisitor`.
    pub static fn new(sort_inline_tables: bool): SortKeysVisitor {
        return SortKeysVisitor{ sort_inline_tables: sort_inline_tables, tables_sorted: 0 };
    }

    /// Recursively sorts all tables in `doc`.
    pub fn apply(*_, doc: *DocumentMut) {
        _.onDocumentMut(doc);
    }
}

impl VisitMut for SortKeysVisitor {
    pub fn onDocumentMut(*_, doc: *DocumentMut) {
        _.onTableMut(&doc.root);
    }

    pub fn onItemMut(*_, item: *EditItem) {
        switch (item.kind) {
            .None => {},
            .Value => _.onValueMut(&item.value_val),
            .Table => _.onTableMut(&item.table_val),
            .ArrayOfTables => _.onArrayOfTablesMut(&item.aot_val),
        }
    }

    pub fn onTableMut(*_, table: *EditTable) {
        table.sortValues();
        _.tables_sorted += 1;
        let i: usize = 0;
        while (i < table.entries.items.len) {
            _.onTableKvMut(&table.entries.items[i].key, &table.entries.items[i].item);
            i += 1;
        }
    }

    pub fn onInlineTableMut(*_, table: *EditInlineTable) {
        if (_.sort_inline_tables) {
            table.sortValues();
            _.tables_sorted += 1;
        }
        let i: usize = 0;
        while (i < table.entries.items.len) {
            _.onValueMut(&table.entries.items[i].value);
            i += 1;
        }
    }

    pub fn onTableKvMut(*_, key: *Key, item: *EditItem) {
        * = key;
        _.onItemMut(item);
    }

    pub fn onArrayMut(*_, array: *EditArray) {
        let i: usize = 0;
        while (i < array.values.items.len) {
            _.onValueMut(&array.values.items[i]);
            i += 1;
        }
    }

    pub fn onArrayOfTablesMut(*_, aot: *EditArrayOfTables) {
        let i: usize = 0;
        while (i < aot.values.items.len) {
            _.onTableMut(&aot.values.items[i]);
            i += 1;
        }
    }

    pub fn onValueMut(*_, value: *EditValue) {
        if (value.kind == .Array) {
            _.onArrayMut(&value.array_val);
        } else if (value.kind == .InlineTable) {
            _.onInlineTableMut(&value.inline_table_val);
        }
    }

    pub fn onBooleanMut(*_, node: *FormattedBool) { * = node; }
    pub fn onDatetimeMut(*_, node: *FormattedDatetime) { * = node; }
    pub fn onFloatMut(*_, node: *FormattedFloat) { * = node; }
    pub fn onIntegerMut(*_, node: *FormattedInt) { * = node; }
    pub fn onStringMut(*_, node: *FormattedString) { * = node; }
}

/// Mutable visitor implementing `VisitMut` that materializes all spanned `RawString`s against `input` (`despan`).
pub struct DespanVisitor {
    /// Original raw input slice used to materialize spans.
    pub input: ([]const u8)? = null,
    /// Number of nodes despanned.
    pub despanned_count: usize = 0,

    /// Creates a new `DespanVisitor` bound to `input`.
    pub static fn new(input: ([]const u8)?): DespanVisitor {
        return DespanVisitor{ input: input, despanned_count: 0 };
    }

    /// Materializes all spanned strings in `doc` so `doc` no longer depends on the original input buffer.
    pub fn apply(*_, doc: *DocumentMut) {
        _.onDocumentMut(doc);
    }
}

impl VisitMut for DespanVisitor {
    pub fn onDocumentMut(*_, doc: *DocumentMut) {
        doc.trailing.despan(_.input);
        _.onTableMut(&doc.root);
        doc.original_raw = null;
    }

    pub fn onItemMut(*_, item: *EditItem) {
        switch (item.kind) {
            .None => {},
            .Value => _.onValueMut(&item.value_val),
            .Table => _.onTableMut(&item.table_val),
            .ArrayOfTables => _.onArrayOfTablesMut(&item.aot_val),
        }
    }

    pub fn onTableMut(*_, table: *EditTable) {
        table.decor.despan(_.input);
        _.despanned_count += 1;
        let i: usize = 0;
        while (i < table.entries.items.len) {
            _.onTableKvMut(&table.entries.items[i].key, &table.entries.items[i].item);
            i += 1;
        }
    }

    pub fn onInlineTableMut(*_, table: *EditInlineTable) {
        table.decor.despan(_.input);
        table.preamble.despan(_.input);
        _.despanned_count += 1;
        let i: usize = 0;
        while (i < table.entries.items.len) {
            table.entries.items[i].key.despan(_.input);
            _.onValueMut(&table.entries.items[i].value);
            i += 1;
        }
    }

    pub fn onTableKvMut(*_, key: *Key, item: *EditItem) {
        key.despan(_.input);
        _.despanned_count += 1;
        _.onItemMut(item);
    }

    pub fn onArrayMut(*_, array: *EditArray) {
        array.decor.despan(_.input);
        array.trailing.despan(_.input);
        _.despanned_count += 1;
        let i: usize = 0;
        while (i < array.values.items.len) {
            _.onValueMut(&array.values.items[i]);
            i += 1;
        }
    }

    pub fn onArrayOfTablesMut(*_, aot: *EditArrayOfTables) {
        let i: usize = 0;
        while (i < aot.values.items.len) {
            _.onTableMut(&aot.values.items[i]);
            i += 1;
        }
    }

    pub fn onValueMut(*_, value: *EditValue) {
        switch (value.kind) {
            .String => _.onStringMut(&value.str_val),
            .Integer => _.onIntegerMut(&value.int_val),
            .Float => _.onFloatMut(&value.float_val),
            .Boolean => _.onBooleanMut(&value.bool_val),
            .Datetime => _.onDatetimeMut(&value.datetime_val),
            .Array => _.onArrayMut(&value.array_val),
            .InlineTable => _.onInlineTableMut(&value.inline_table_val),
        }
    }

    pub fn onBooleanMut(*_, node: *FormattedBool) {
        node.despan(_.input);
        _.despanned_count += 1;
    }

    pub fn onDatetimeMut(*_, node: *FormattedDatetime) {
        node.despan(_.input);
        _.despanned_count += 1;
    }

    pub fn onFloatMut(*_, node: *FormattedFloat) {
        node.despan(_.input);
        _.despanned_count += 1;
    }

    pub fn onIntegerMut(*_, node: *FormattedInt) {
        node.despan(_.input);
        _.despanned_count += 1;
    }

    pub fn onStringMut(*_, node: *FormattedString) {
        node.despan(_.input);
        _.despanned_count += 1;
    }
}
