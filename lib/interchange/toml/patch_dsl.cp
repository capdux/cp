// Source: crates.io/toml (https://github.com/toml-rs/toml)
// Declarative TOML schema/config migration DSL (`TomlMigrationPlan`, `MigrationOpKind`, lossless `DocumentMut` application & dry-run).

const std = @import("std");
import { ManagedVec } from "cap:col";
import { TomlValue, TomlTable } from "./map.cp";
import { setTablePath, getTablePath } from "./value.cp";
import { DocumentMut } from "./edit_document.cp";
import { DocumentEditor } from "./edit_ops.cp";

/// Compile-time feature gate for declarative TOML config migration plans.
const FEATURE_TOML_MIGRATION: bool = true;

/// Atomic migration operation kind in a `TomlMigrationPlan`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum MigrationOpKind: u8 {
    /// Set or overwrite a string value at `(table_path, key)`.
    SetString = 0,
    /// Set or overwrite an integer value at `(table_path, key)`.
    SetInt = 1,
    /// Set or overwrite a boolean value at `(table_path, key)`.
    SetBool = 2,
    /// Delete `(table_path, key)` if present.
    DeleteKey = 3,
    /// Rename `key` -> `target_key` within `table_path`.
    RenameKey = 4,
    /// Append a string element to array `(table_path, key)` if not already present.
    AppendArrayUnique = 5,
    /// Remove a string element from array `(table_path, key)`.
    RemoveFromArray = 6,
    /// Ensure table header `table_path` exists.
    EnsureTable = 7,
    /// Prune all empty tables across the document.
    PruneEmptyTables = 8,
}

/// A single declarative step in a `TomlMigrationPlan`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct TomlMigrationStep {
    /// Operation kind.
    pub kind: MigrationOpKind = .SetString,
    /// Target dotted table path (`""` for root table).
    pub table_path: []const u8 = "",
    /// Primary key name.
    pub key: []const u8 = "",
    /// New key name (used by `.RenameKey`).
    pub target_key: []const u8 = "",
    /// String payload (used by `.SetString`, `.AppendArrayUnique`, `.RemoveFromArray`).
    pub str_value: []const u8 = "",
    /// Integer payload (used by `.SetInt`).
    pub int_value: i64 = 0,
    /// Boolean payload (used by `.SetBool`).
    pub bool_value: bool = false,

    /// Creates a `SetString` step.
    pub static fn setStr(table_path: []const u8, key: []const u8, val: []const u8): TomlMigrationStep {
        return TomlMigrationStep{ kind: .SetString, table_path: table_path, key: key, str_value: val };
    }

    /// Creates a `SetInt` step.
    pub static fn setInt(table_path: []const u8, key: []const u8, val: i64): TomlMigrationStep {
        return TomlMigrationStep{ kind: .SetInt, table_path: table_path, key: key, int_value: val };
    }

    /// Creates a `SetBool` step.
    pub static fn setBool(table_path: []const u8, key: []const u8, val: bool): TomlMigrationStep {
        return TomlMigrationStep{ kind: .SetBool, table_path: table_path, key: key, bool_value: val };
    }

    /// Creates a `DeleteKey` step.
    pub static fn deleteKey(table_path: []const u8, key: []const u8): TomlMigrationStep {
        return TomlMigrationStep{ kind: .DeleteKey, table_path: table_path, key: key };
    }

    /// Creates a `RenameKey` step.
    pub static fn renameKey(table_path: []const u8, old_key: []const u8, new_key: []const u8): TomlMigrationStep {
        return TomlMigrationStep{
            kind: .RenameKey,
            table_path: table_path,
            key: old_key,
            target_key: new_key,
        };
    }

    /// Creates an `AppendArrayUnique` step.
    pub static fn appendArrayUnique(table_path: []const u8, key: []const u8, elem: []const u8): TomlMigrationStep {
        return TomlMigrationStep{
            kind: .AppendArrayUnique,
            table_path: table_path,
            key: key,
            str_value: elem,
        };
    }

    /// Creates a `RemoveFromArray` step.
    pub static fn removeFromArray(table_path: []const u8, key: []const u8, elem: []const u8): TomlMigrationStep {
        return TomlMigrationStep{
            kind: .RemoveFromArray,
            table_path: table_path,
            key: key,
            str_value: elem,
        };
    }

    /// Creates an `EnsureTable` step.
    pub static fn ensureTable(table_path: []const u8): TomlMigrationStep {
        return TomlMigrationStep{ kind: .EnsureTable, table_path: table_path };
    }

    /// Creates a `PruneEmptyTables` step.
    pub static fn pruneEmpty(): TomlMigrationStep {
        return TomlMigrationStep{ kind: .PruneEmptyTables };
    }
}

/// Summary outcome returned after executing a `TomlMigrationPlan`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct TomlMigrationReport {
    /// Total steps in the plan.
    pub total_steps: usize = 0,
    /// Steps that actually mutated the document.
    pub applied_steps: usize = 0,
    /// Steps that were no-ops (e.g. deleting an already-absent key).
    pub skipped_steps: usize = 0,
}

/// Ordered sequence of declarative TOML configuration migrations.
pub struct TomlMigrationPlan {
    /// Allocator owning `steps`.
    pub allocator: std.mem.Allocator,
    /// Human-readable plan name (e.g. `"v1-to-v2-config"`).
    pub name: []const u8 = "",
    /// Ordered migration steps.
    pub steps: ManagedVec<TomlMigrationStep> = ManagedVec<TomlMigrationStep>.init(std.heap.page_allocator),

    /// Creates a new empty `TomlMigrationPlan`.
    pub static fn init(allocator: std.mem.Allocator, name: []const u8): TomlMigrationPlan {
        return TomlMigrationPlan{
            allocator: allocator,
            name: name,
            steps: ManagedVec<TomlMigrationStep>.init(allocator),
        };
    }

    /// Releases the internal step list.
    pub fn deinit(*_) {
        _.steps.deinit();
    }

    /// Appends a `TomlMigrationStep` to the plan.
    pub fn addStep(*_, step: TomlMigrationStep): !void {
        _.steps.push(step) catch return error.OutOfMemory;
    }

    /// Executes all steps losslessly against a `DocumentMut`, preserving comments and formatting.
    pub fn applyToDocument(*_, allocator: std.mem.Allocator, doc: *DocumentMut): !TomlMigrationReport {
        let editor = DocumentEditor.init(allocator, doc);
        let report = TomlMigrationReport{ total_steps: _.steps.items.len };

        let i: usize = 0;
        while (i < _.steps.items.len) {
            let st = _.steps.items[i];
            switch (st.kind) {
                .SetString => {
                    try editor.setString(st.table_path, st.key, st.str_value);
                    report.applied_steps += 1;
                },
                .SetInt => {
                    try editor.setInt(st.table_path, st.key, st.int_value);
                    report.applied_steps += 1;
                },
                .SetBool => {
                    try editor.setBool(st.table_path, st.key, st.bool_value);
                    report.applied_steps += 1;
                },
                .DeleteKey => {
                    if (editor.removeKey(st.table_path, st.key)) {
                        report.applied_steps += 1;
                    } else {
                        report.skipped_steps += 1;
                    }
                },
                .RenameKey => {
                    if (try editor.renameKey(st.table_path, st.key, st.target_key)) {
                        report.applied_steps += 1;
                    } else {
                        report.skipped_steps += 1;
                    }
                },
                .AppendArrayUnique => {
                    let already = false;
                    if (tbl := editor.findTablePath(st.table_path)) {
                        if (item := tbl.get(st.key)) {
                            if (item.kind == .Value and item.value_val.kind == .Array) {
                                let k: usize = 0;
                                while (k < item.value_val.array_val.values.items.len) {
                                    if (s := item.value_val.array_val.values.items[k].asStr()) {
                                        if (std.mem.eql(u8, s, st.str_value)) {
                                            already = true;
                                            break;
                                        }
                                    }
                                    k += 1;
                                }
                            }
                        }
                    }
                    if (!already) {
                        try editor.appendStringToArray(st.table_path, st.key, st.str_value);
                        report.applied_steps += 1;
                    } else {
                        report.skipped_steps += 1;
                    }
                },
                .RemoveFromArray => {
                    if (editor.removeStringFromArray(st.table_path, st.key, st.str_value)) {
                        report.applied_steps += 1;
                    } else {
                        report.skipped_steps += 1;
                    }
                },
                .EnsureTable => {
                    * = try editor.ensureTablePath(st.table_path);
                    report.applied_steps += 1;
                },
                .PruneEmptyTables => {
                    let pruned = editor.pruneEmptyTables();
                    if (pruned > 0) {
                        report.applied_steps += 1;
                    } else {
                        report.skipped_steps += 1;
                    }
                },
            }
            i += 1;
        }
        return report;
    }
}
