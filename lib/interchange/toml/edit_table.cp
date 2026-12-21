// Source: crates.io/toml (https://github.com/toml-rs/toml)
// 1:1 CP port of `toml_edit::item`, `toml_edit::table`, `toml_edit::array_of_tables`, & `toml_edit::index` (`EditItem`, `EditTable`, `EditArrayOfTables`, `TableLike`, `EditIndex`).

const std = @import("std");
import { ManagedVec } from "cap:col";
import { TomlSpan } from "./spanned.cp";
import { Datetime } from "./datetime.cp";
import { BufferTomlWriter } from "./writer.cp";
import { RawString, Decor } from "./edit_repr.cp";
import { Key, KeyMut, encodeDottedPath } from "./edit_key.cp";
import { EditValue, EditArray, EditInlineTable } from "./edit_value.cp";

/// Compile-time feature gate for `toml_edit` table, item, and array-of-tables CST nodes.
const FEATURE_TOML_EDIT_TABLE: bool = true;

/// Discriminant for `EditItem` (`toml_edit::Item`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum EditItemKind: u8 {
    /// Absent / empty placeholder (`Item::None`).
    None = 0,
    /// Inline value (`Item::Value`).
    Value = 1,
    /// Standard or dotted table (`Item::Table`).
    Table = 2,
    /// Array of tables (`Item::ArrayOfTables`).
    ArrayOfTables = 3,

    /// Returns the human-readable TOML item type name.
    pub fn typeName(): []const u8 {
        switch (_) {
            .None => return "none",
            .Value => return "value",
            .Table => return "table",
            .ArrayOfTables => return "array of tables",
        }
    }
}

/// Trait abstracting common read/query operations across `EditTable` and `EditInlineTable` (`toml_edit::TableLike`).
pub trait TableLike {
    /// Returns the number of entries in this table-like container.
    fn tableLen(): usize;

    /// Returns `true` if the table-like container has no entries.
    fn tableIsEmpty(): bool;

    /// Returns `true` if `key` exists in this table-like container.
    fn tableContainsKey(key: []const u8): bool;

    /// Returns `true` if this table is represented via dotted key syntax.
    fn tableIsDotted(): bool;

    /// Sets whether this table is represented via dotted key syntax.
    fn tableSetDotted(*_, yes: bool);

    /// Sorts entries lexicographically by key.
    fn tableSortValues(*_);

    /// Resets formatting to canonical defaults.
    fn tableFmt(*_);
}

/// Trait for types that can index into an `EditItem` (`toml_edit::Index`).
pub trait EditIndex {
    /// Indexes into `item`, returning a pointer to the target `EditItem` or `null`.
    fn indexItem(item: *EditItem): (*EditItem)?;
}

/// String key index implementing `EditIndex` for `EditTable` lookup.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct EditKeyIndex {
    pub key: []const u8 = "",

    pub static fn new(key: []const u8): EditKeyIndex {
        return EditKeyIndex{ key: key };
    }
}

impl EditIndex for EditKeyIndex {
    pub fn indexItem(item: *EditItem): (*EditItem)? {
        if (item.kind == .Table) {
            return item.table_val.getMut(_.key);
        }
        return null;
    }
}

/// Integer position index implementing `EditIndex` for `EditArrayOfTables` lookup.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct EditPosIndex {
    pub index: usize = 0,

    pub static fn new(index: usize): EditPosIndex {
        return EditPosIndex{ index: index };
    }
}

impl EditIndex for EditPosIndex {
    pub fn indexItem(item: *EditItem): (*EditItem)? {
        * = item;
        return null;
    }
}

/// Ordered key-value entry stored in an `EditTable`.
pub struct EditTableEntry {
    /// Formatted key.
    pub key: Key = Key{},
    /// Associated `EditItem` (Value, nested Table, or ArrayOfTables).
    pub item: EditItem = EditItem{},
}

/// Lossless TOML standard/dotted table mirroring `toml_edit::Table`.
pub struct EditTable {
    /// Surrounding whitespace/comment decor before `[header]` and after `]`.
    pub decor: Decor = Decor{},
    /// Whether this table is implicit (not explicitly declared with `[header]`).
    pub implicit: bool = false,
    /// Whether this table is represented using dotted keys (`a.b = 1`).
    pub dotted: bool = false,
    /// Optional explicit ordering position in the parent document.
    pub doc_position: isize? = null,
    /// Optional byte span covering the table header or body.
    pub span: TomlSpan? = null,
    /// Ordered key-item entries.
    pub entries: ManagedVec<EditTableEntry> = ManagedVec<EditTableEntry>.init(std.heap.page_allocator),

    /// Creates a new empty `EditTable`.
    pub static fn new(): EditTable {
        return EditTable{
            decor: Decor.empty(),
            implicit: false,
            dotted: false,
            doc_position: null,
            span: null,
            entries: ManagedVec<EditTableEntry>.init(std.heap.page_allocator),
        };
    }

    /// Creates a new implicit `EditTable` (omits `[header]` when it only holds subtables).
    pub static fn newImplicit(): EditTable {
        return EditTable{
            decor: Decor.empty(),
            implicit: true,
            dotted: false,
            doc_position: null,
            span: null,
            entries: ManagedVec<EditTableEntry>.init(std.heap.page_allocator),
        };
    }

    /// Creates a new dotted `EditTable`.
    pub static fn newDotted(): EditTable {
        return EditTable{
            decor: Decor.empty(),
            implicit: true,
            dotted: true,
            doc_position: null,
            span: null,
            entries: ManagedVec<EditTableEntry>.init(std.heap.page_allocator),
        };
    }

    /// Recursively frees all entries owned by this table.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.entries.items[i].item.deinit(allocator);
            i += 1;
        }
        _.entries.deinit();
    }

    /// Returns the number of direct entries.
    pub fn len(): usize {
        return _.entries.items.len;
    }

    /// Returns `true` if this table has no entries.
    pub fn isEmpty(): bool {
        return _.entries.items.len == 0;
    }

    /// Clears all entries.
    pub fn clear(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.entries.items[i].item.deinit(allocator);
            i += 1;
        }
        _.entries.clearRetainingCapacity();
    }

    /// Returns the index of `key`, or `null` if not found.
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

    /// Returns `true` if `key` exists in this table.
    pub fn containsKey(key: []const u8): bool {
        return _.indexOf(key) != null;
    }

    /// Returns `true` if `key` exists and maps to a `Value` item.
    pub fn containsValue(key: []const u8): bool {
        if (idx := _.indexOf(key)) {
            return _.entries.items[idx].item.kind == .Value;
        }
        return false;
    }

    /// Returns `true` if `key` exists and maps to a `Table` item.
    pub fn containsTable(key: []const u8): bool {
        if (idx := _.indexOf(key)) {
            return _.entries.items[idx].item.kind == .Table;
        }
        return false;
    }

    /// Returns `true` if `key` exists and maps to an `ArrayOfTables` item.
    pub fn containsArrayOfTables(key: []const u8): bool {
        if (idx := _.indexOf(key)) {
            return _.entries.items[idx].item.kind == .ArrayOfTables;
        }
        return false;
    }

    /// Looks up a const pointer to the `EditItem` for `key`.
    pub fn get(*_, key: []const u8): (*const EditItem)? {
        if (idx := _.indexOf(key)) {
            return &_.entries.items[idx].item;
        }
        return null;
    }

    /// Looks up a mutable pointer to the `EditItem` for `key`.
    pub fn getMut(*_, key: []const u8): (*EditItem)? {
        if (idx := _.indexOf(key)) {
            return &_.entries.items[idx].item;
        }
        return null;
    }

    /// Inserts or replaces `(key, item)`. Returns the replaced `EditItem` if any.
    pub fn insert(*_, allocator: std.mem.Allocator, key: []const u8, item: EditItem): !EditItem? {
        return try _.insertFormatted(allocator, Key.new(key), item);
    }

    /// Inserts or replaces `(key, item)` preserving key formatting.
    pub fn insertFormatted(*_, allocator: std.mem.Allocator, key: Key, item: EditItem): !EditItem? {
        if (idx := _.indexOf(key.key)) {
            let old = _.entries.items[idx].item;
            _.entries.items[idx].item = item;
            return old;
        }
        if (_.entries.buf.len == 0) {
            _.entries.alloc = allocator;
        }
        try _.entries.push(EditTableEntry{
            key: key,
            item: item,
        });
        return null;
    }

    /// Removes and returns the `EditItem` associated with `key`, preserving order.
    pub fn remove(*_, key: []const u8): EditItem? {
        if (idx := _.indexOf(key)) {
            if (removed := _.entries.orderedRemove(idx)) {
                return removed.item;
            }
        }
        return null;
    }

    /// Sets the `implicit` flag.
    pub fn setImplicit(*_, yes: bool) {
        _.implicit = yes;
    }

    /// Returns `true` if this table is implicit.
    pub fn isImplicit(): bool {
        return _.implicit;
    }

    /// Sets the `dotted` flag.
    pub fn setDotted(*_, yes: bool) {
        _.dotted = yes;
    }

    /// Returns `true` if this table is dotted.
    pub fn isDotted(): bool {
        return _.dotted;
    }

    /// Sets the document ordering position.
    pub fn setPosition(*_, pos: isize?) {
        _.doc_position = pos;
    }

    /// Returns the document ordering position.
    pub fn position(): isize? {
        return _.doc_position;
    }

    /// Returns `true` if this table contains any direct non-table values (or dotted subtables).
    pub fn hasDirectValues(): bool {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            let item = _.entries.items[i].item;
            if (item.kind == .Value) {
                return true;
            }
            if (item.kind == .Table and item.table_val.dotted) {
                return true;
            }
            i += 1;
        }
        return false;
    }

    /// Sorts direct value entries lexicographically by key (leaving subtables in place).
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

    /// Resets formatting recursively across all keys and items.
    pub fn fmt(*_) {
        _.decor.clear();
        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.entries.items[i].key.fmt();
            _.entries.items[i].item.fmt();
            i += 1;
        }
    }
}

impl TableLike for EditTable {
    pub fn tableLen(): usize {
        return _.len();
    }

    pub fn tableIsEmpty(): bool {
        return _.isEmpty();
    }

    pub fn tableContainsKey(key: []const u8): bool {
        return _.containsKey(key);
    }

    pub fn tableIsDotted(): bool {
        return _.dotted;
    }

    pub fn tableSetDotted(*_, yes: bool) {
        _.dotted = yes;
    }

    pub fn tableSortValues(*_) {
        _.sortValues();
    }

    pub fn tableFmt(*_) {
        _.fmt();
    }
}

impl TableLike for EditInlineTable {
    pub fn tableLen(): usize {
        return _.len();
    }

    pub fn tableIsEmpty(): bool {
        return _.isEmpty();
    }

    pub fn tableContainsKey(key: []const u8): bool {
        return _.containsKey(key);
    }

    pub fn tableIsDotted(): bool {
        return _.dotted;
    }

    pub fn tableSetDotted(*_, yes: bool) {
        _.dotted = yes;
    }

    pub fn tableSortValues(*_) {
        _.sortValues();
    }

    pub fn tableFmt(*_) {
        _.fmt();
    }
}

/// Lossless TOML array of tables (`[[table]]`) mirroring `toml_edit::ArrayOfTables`.
pub struct EditArrayOfTables {
    /// Optional byte span covering the array of tables.
    pub span: TomlSpan? = null,
    /// Ordered list of `EditTable` elements.
    pub values: ManagedVec<EditTable> = ManagedVec<EditTable>.init(std.heap.page_allocator),

    /// Creates a new empty `EditArrayOfTables`.
    pub static fn new(): EditArrayOfTables {
        return EditArrayOfTables{
            span: null,
            values: ManagedVec<EditTable>.init(std.heap.page_allocator),
        };
    }

    /// Recursively frees all tables owned by this array of tables.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.values.items.len) {
            _.values.items[i].deinit(allocator);
            i += 1;
        }
        _.values.deinit();
    }

    /// Returns the number of tables.
    pub fn len(): usize {
        return _.values.items.len;
    }

    /// Returns `true` if empty.
    pub fn isEmpty(): bool {
        return _.values.items.len == 0;
    }

    /// Clears all tables.
    pub fn clear(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.values.items.len) {
            _.values.items[i].deinit(allocator);
            i += 1;
        }
        _.values.clearRetainingCapacity();
    }

    /// Appends `table` to the array of tables.
    pub fn push(*_, allocator: std.mem.Allocator, table: EditTable): !void {
        if (_.values.buf.len == 0) {
            _.values.alloc = allocator;
        }
        try _.values.push(table);
    }

    /// Returns a const pointer to the table at `index`, or `null`.
    pub fn get(*_, index: usize): (*const EditTable)? {
        if (index >= _.values.items.len) {
            return null;
        }
        return &_.values.items[index];
    }

    /// Returns a mutable pointer to the table at `index`, or `null`.
    pub fn getMut(*_, index: usize): (*EditTable)? {
        if (index >= _.values.items.len) {
            return null;
        }
        return &_.values.items[index];
    }

    /// Returns a mutable pointer to the last table, or `null` if empty.
    pub fn lastMut(*_): (*EditTable)? {
        if (_.values.items.len == 0) {
            return null;
        }
        return &_.values.items[_.values.items.len - 1];
    }

    /// Removes and returns the table at `index`, or `null`.
    pub fn remove(*_, index: usize): EditTable? {
        if (index >= _.values.items.len) {
            return null;
        }
        return _.values.orderedRemove(index);
    }

    /// Resets formatting recursively on all contained tables.
    pub fn fmt(*_) {
        let i: usize = 0;
        while (i < _.values.items.len) {
            _.values.items[i].fmt();
            i += 1;
        }
    }
}

/// Lossless TOML document item (`None | Value | Table | ArrayOfTables`) mirroring `toml_edit::Item`.
pub struct EditItem {
    /// Active item kind.
    pub kind: EditItemKind = .None,
    /// Inline value payload (when `kind == .Value`).
    pub value_val: EditValue = EditValue{},
    /// Table payload (when `kind == .Table`).
    pub table_val: EditTable = EditTable{},
    /// Array-of-tables payload (when `kind == .ArrayOfTables`).
    pub aot_val: EditArrayOfTables = EditArrayOfTables{},

    /// Creates `EditItem.None`.
    pub static fn none(): EditItem {
        return EditItem{ kind: .None };
    }

    /// Wraps an `EditValue` into an `EditItem`.
    pub static fn fromValue(v: EditValue): EditItem {
        return EditItem{ kind: .Value, value_val: v };
    }

    /// Wraps an `EditTable` into an `EditItem`.
    pub static fn fromTable(t: EditTable): EditItem {
        return EditItem{ kind: .Table, table_val: t };
    }

    /// Wraps an `EditArrayOfTables` into an `EditItem`.
    pub static fn fromArrayOfTables(a: EditArrayOfTables): EditItem {
        return EditItem{ kind: .ArrayOfTables, aot_val: a };
    }

    /// Recursively frees any heap memory owned by this item.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.kind == .Value) {
            _.value_val.deinit(allocator);
        } else if (_.kind == .Table) {
            _.table_val.deinit(allocator);
        } else if (_.kind == .ArrayOfTables) {
            _.aot_val.deinit(allocator);
        }
    }

    /// Returns the human-readable type name.
    pub fn typeName(): []const u8 {
        if (_.kind == .Value) {
            return _.value_val.typeName();
        }
        return _.kind.typeName();
    }

    /// Returns `true` if `kind == .None`.
    pub fn isNone(): bool {
        return _.kind == .None;
    }

    /// Returns `true` if `kind == .Value`.
    pub fn isValue(): bool {
        return _.kind == .Value;
    }

    /// Returns `true` if `kind == .Table`.
    pub fn isTable(): bool {
        return _.kind == .Table;
    }

    /// Returns `true` if `kind == .ArrayOfTables`.
    pub fn isArrayOfTables(): bool {
        return _.kind == .ArrayOfTables;
    }

    /// Returns `true` if `kind == .Table` or `kind == .Value` with an inline table.
    pub fn isTableLike(): bool {
        if (_.kind == .Table) {
            return true;
        }
        return _.kind == .Value and _.value_val.kind == .InlineTable;
    }

    /// Returns a mutable pointer to the inner `EditValue` if `kind == .Value`.
    pub fn asValueMut(*_): (*EditValue)? {
        if (_.kind == .Value) {
            return &_.value_val;
        }
        return null;
    }

    /// Returns a mutable pointer to the inner `EditTable` if `kind == .Table`.
    pub fn asTableMut(*_): (*EditTable)? {
        if (_.kind == .Table) {
            return &_.table_val;
        }
        return null;
    }

    /// Returns a mutable pointer to the inner `EditArrayOfTables` if `kind == .ArrayOfTables`.
    pub fn asArrayOfTablesMut(*_): (*EditArrayOfTables)? {
        if (_.kind == .ArrayOfTables) {
            return &_.aot_val;
        }
        return null;
    }

    /// Convenience accessor for string values.
    pub fn asStr(): ([]const u8)? {
        if (_.kind == .Value) {
            return _.value_val.asStr();
        }
        return null;
    }

    /// Convenience accessor for integer values.
    pub fn asInteger(): i64? {
        if (_.kind == .Value) {
            return _.value_val.asInteger();
        }
        return null;
    }

    /// Convenience accessor for float values.
    pub fn asFloat(): f64? {
        if (_.kind == .Value) {
            return _.value_val.asFloat();
        }
        return null;
    }

    /// Convenience accessor for boolean values.
    pub fn asBool(): bool? {
        if (_.kind == .Value) {
            return _.value_val.asBool();
        }
        return null;
    }

    /// Convenience accessor for datetime values.
    pub fn asDatetime(): Datetime? {
        if (_.kind == .Value) {
            return _.value_val.asDatetime();
        }
        return null;
    }

    /// Returns the byte span of this item, if available.
    pub fn span(): TomlSpan? {
        switch (_.kind) {
            .None => return null,
            .Value => return _.value_val.span(),
            .Table => return _.table_val.span,
            .ArrayOfTables => return _.aot_val.span,
        }
    }

    /// Resets formatting recursively.
    pub fn fmt(*_) {
        switch (_.kind) {
            .None => {},
            .Value => _.value_val.fmt(),
            .Table => _.table_val.fmt(),
            .ArrayOfTables => _.aot_val.fmt(),
        }
    }
}
