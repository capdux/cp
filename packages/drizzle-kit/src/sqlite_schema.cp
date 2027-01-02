// SQLite / Turso v6 schema snapshot model: tables, columns, generated columns, indexes,
// foreign keys, composite primary keys, unique constraints, check constraints, and views.
// Ported from drizzle-kit@0.31.11 (src/serializer/sqliteSchema.ts).
const std = @import("std");
import { ManagedVec } from "cap:col";
import {
    SQLITE_SNAPSHOT_VERSION,
    ORIGIN_UUID,
    SqlBuilder,
    SnapshotMeta,
    eqlIgnoreCase,
} from "./types.cp";

// ============================================================================
// SQLite Generated Column & Column Models
// ============================================================================

pub enum SqliteGeneratedType {
    stored,
    virtual,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .stored => "stored",
            .virtual => "virtual",
        };
    }

    pub fn sqlKeyword(): []const u8 {
        return switch (_) {
            .stored => "STORED",
            .virtual => "VIRTUAL",
        };
    }

    pub static fn parse(s: []const u8): SqliteGeneratedType {
        if (eqlIgnoreCase(s, "virtual")) return .virtual;
        return .stored;
    }
}

pub struct SqliteGeneratedColumn {
    pub as_expr: []const u8 = "",
    pub gen_type: SqliteGeneratedType = .virtual,

    pub fn eql(other: SqliteGeneratedColumn): bool {
        return std.mem.eql(u8, _.as_expr, other.as_expr) and _.gen_type == other.gen_type;
    }
}

pub struct SqliteColumn {
    pub name: []const u8 = "",
    pub col_type: []const u8 = "text",
    pub primary_key: bool = false,
    pub not_null: bool = false,
    pub autoincrement: bool = false,
    pub default_val: ([]const u8)? = null,
    pub generated: SqliteGeneratedColumn? = null,

    pub static fn init(name: []const u8, col_type: []const u8): SqliteColumn {
        return SqliteColumn{
            .name = name,
            .col_type = col_type,
        };
    }

    pub fn withPrimaryKey(): SqliteColumn {
        let copy = _.*;
        copy.primary_key = true;
        copy.not_null = true;
        return copy;
    }

    pub fn withAutoIncrement(): SqliteColumn {
        let copy = _.*;
        copy.autoincrement = true;
        return copy;
    }

    pub fn withNotNull(): SqliteColumn {
        let copy = _.*;
        copy.not_null = true;
        return copy;
    }

    pub fn withDefault(val: []const u8): SqliteColumn {
        let copy = _.*;
        copy.default_val = val;
        return copy;
    }

    pub fn withGenerated(expr: []const u8, gen_type: SqliteGeneratedType): SqliteColumn {
        let copy = _.*;
        copy.generated = SqliteGeneratedColumn{ .as_expr = expr, .gen_type = gen_type };
        return copy;
    }

    pub fn eql(other: SqliteColumn): bool {
        if (!std.mem.eql(u8, _.name, other.name)) return false;
        if (!std.mem.eql(u8, _.col_type, other.col_type)) return false;
        if (_.primary_key != other.primary_key) return false;
        if (_.not_null != other.not_null) return false;
        if (_.autoincrement != other.autoincrement) return false;
        if (!optStrEql(_.default_val, other.default_val)) return false;
        if (!optSqliteGenEql(_.generated, other.generated)) return false;
        return true;
    }
}

// ============================================================================
// SQLite Index, Foreign Key, Primary Key, Unique, Check, View Models
// ============================================================================

pub struct SqliteIndex {
    pub name: []const u8 = "",
    pub columns: ManagedVec<[]const u8> = ManagedVec<[]const u8>.init(std.heap.smp_allocator),
    pub is_unique: bool = false,
    pub where_clause: ([]const u8)? = null,

    pub static fn init(name: []const u8): SqliteIndex {
        return SqliteIndex{ .name = name };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.columns.deinit();
    }

    pub fn addColumn(*_, allocator: std.mem.Allocator, col: []const u8): !void {
        if (_.columns.buf.len == 0) _.columns.alloc = allocator;
        try _.columns.push(col);
    }

    pub fn eql(other: SqliteIndex): bool {
        return std.mem.eql(u8, _.name, other.name) and
            _.is_unique == other.is_unique and
            optStrEql(_.where_clause, other.where_clause) and
            strSliceEql(_.columns.items, other.columns.items);
    }
}

pub struct SqliteForeignKey {
    pub name: []const u8 = "",
    pub table_from: []const u8 = "",
    pub table_to: []const u8 = "",
    pub columns_from: ManagedVec<[]const u8> = ManagedVec<[]const u8>.init(std.heap.smp_allocator),
    pub columns_to: ManagedVec<[]const u8> = ManagedVec<[]const u8>.init(std.heap.smp_allocator),
    pub on_update: ([]const u8)? = null,
    pub on_delete: ([]const u8)? = null,

    pub static fn init(name: []const u8, table_from: []const u8, table_to: []const u8): SqliteForeignKey {
        return SqliteForeignKey{
            .name = name,
            .table_from = table_from,
            .table_to = table_to,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.columns_from.deinit();
        _.columns_to.deinit();
    }

    pub fn addMapping(*_, allocator: std.mem.Allocator, col_from: []const u8, col_to: []const u8): !void {
        if (_.columns_from.buf.len == 0) _.columns_from.alloc = allocator;
        if (_.columns_to.buf.len == 0) _.columns_to.alloc = allocator;
        try _.columns_from.push(col_from);
        try _.columns_to.push(col_to);
    }

    pub fn eql(other: SqliteForeignKey): bool {
        return std.mem.eql(u8, _.name, other.name) and
            std.mem.eql(u8, _.table_from, other.table_from) and
            std.mem.eql(u8, _.table_to, other.table_to) and
            optStrEql(_.on_update, other.on_update) and
            optStrEql(_.on_delete, other.on_delete) and
            strSliceEql(_.columns_from.items, other.columns_from.items) and
            strSliceEql(_.columns_to.items, other.columns_to.items);
    }
}

pub struct SqlitePrimaryKey {
    pub name: []const u8 = "",
    pub columns: ManagedVec<[]const u8> = ManagedVec<[]const u8>.init(std.heap.smp_allocator),

    pub static fn init(name: []const u8): SqlitePrimaryKey {
        return SqlitePrimaryKey{ .name = name };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.columns.deinit();
    }

    pub fn addColumn(*_, allocator: std.mem.Allocator, col: []const u8): !void {
        if (_.columns.buf.len == 0) _.columns.alloc = allocator;
        try _.columns.push(col);
    }

    pub fn eql(other: SqlitePrimaryKey): bool {
        return std.mem.eql(u8, _.name, other.name) and
            strSliceEql(_.columns.items, other.columns.items);
    }
}

pub struct SqliteUniqueConstraint {
    pub name: []const u8 = "",
    pub columns: ManagedVec<[]const u8> = ManagedVec<[]const u8>.init(std.heap.smp_allocator),

    pub static fn init(name: []const u8): SqliteUniqueConstraint {
        return SqliteUniqueConstraint{ .name = name };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.columns.deinit();
    }

    pub fn addColumn(*_, allocator: std.mem.Allocator, col: []const u8): !void {
        if (_.columns.buf.len == 0) _.columns.alloc = allocator;
        try _.columns.push(col);
    }

    pub fn eql(other: SqliteUniqueConstraint): bool {
        return std.mem.eql(u8, _.name, other.name) and
            strSliceEql(_.columns.items, other.columns.items);
    }
}

pub struct SqliteCheckConstraint {
    pub name: []const u8 = "",
    pub value: []const u8 = "",

    pub static fn init(name: []const u8, value: []const u8): SqliteCheckConstraint {
        return SqliteCheckConstraint{ .name = name, .value = value };
    }

    pub fn eql(other: SqliteCheckConstraint): bool {
        return std.mem.eql(u8, _.name, other.name) and std.mem.eql(u8, _.value, other.value);
    }
}

pub struct SqliteView {
    pub name: []const u8 = "",
    pub definition: []const u8 = "",
    pub is_existing: bool = false,

    pub static fn init(name: []const u8, definition: []const u8): SqliteView {
        return SqliteView{
            .name = name,
            .definition = definition,
        };
    }

    pub fn eql(other: SqliteView): bool {
        return std.mem.eql(u8, _.name, other.name) and
            std.mem.eql(u8, _.definition, other.definition) and
            _.is_existing == other.is_existing;
    }
}

// ============================================================================
// SQLite Table & Full Snapshot Container (v6)
// ============================================================================

pub struct SqliteTable {
    pub name: []const u8 = "",
    pub columns: ManagedVec<SqliteColumn> = ManagedVec<SqliteColumn>.init(std.heap.smp_allocator),
    pub indexes: ManagedVec<SqliteIndex> = ManagedVec<SqliteIndex>.init(std.heap.smp_allocator),
    pub foreign_keys: ManagedVec<SqliteForeignKey> = ManagedVec<SqliteForeignKey>.init(std.heap.smp_allocator),
    pub composite_primary_keys: ManagedVec<SqlitePrimaryKey> = ManagedVec<SqlitePrimaryKey>.init(std.heap.smp_allocator),
    pub unique_constraints: ManagedVec<SqliteUniqueConstraint> = ManagedVec<SqliteUniqueConstraint>.init(std.heap.smp_allocator),
    pub check_constraints: ManagedVec<SqliteCheckConstraint> = ManagedVec<SqliteCheckConstraint>.init(std.heap.smp_allocator),

    pub static fn init(name: []const u8): SqliteTable {
        return SqliteTable{ .name = name };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.columns.deinit();
        for (*idx of _.indexes.items) {
            idx.deinit(allocator);
        }
        _.indexes.deinit();
        for (*fk of _.foreign_keys.items) {
            fk.deinit(allocator);
        }
        _.foreign_keys.deinit();
        for (*pk of _.composite_primary_keys.items) {
            pk.deinit(allocator);
        }
        _.composite_primary_keys.deinit();
        for (*uq of _.unique_constraints.items) {
            uq.deinit(allocator);
        }
        _.unique_constraints.deinit();
        _.check_constraints.deinit();
    }

    pub fn addColumn(*_, allocator: std.mem.Allocator, col: SqliteColumn): !void {
        if (_.columns.buf.len == 0) _.columns.alloc = allocator;
        try _.columns.push(col);
    }

    pub fn addIndex(*_, allocator: std.mem.Allocator, idx: SqliteIndex): !void {
        if (_.indexes.buf.len == 0) _.indexes.alloc = allocator;
        try _.indexes.push(idx);
    }

    pub fn addForeignKey(*_, allocator: std.mem.Allocator, fk: SqliteForeignKey): !void {
        if (_.foreign_keys.buf.len == 0) _.foreign_keys.alloc = allocator;
        try _.foreign_keys.push(fk);
    }

    pub fn addCompositePrimaryKey(*_, allocator: std.mem.Allocator, pk: SqlitePrimaryKey): !void {
        if (_.composite_primary_keys.buf.len == 0) _.composite_primary_keys.alloc = allocator;
        try _.composite_primary_keys.push(pk);
    }

    pub fn addUniqueConstraint(*_, allocator: std.mem.Allocator, uq: SqliteUniqueConstraint): !void {
        if (_.unique_constraints.buf.len == 0) _.unique_constraints.alloc = allocator;
        try _.unique_constraints.push(uq);
    }

    pub fn addCheckConstraint(*_, allocator: std.mem.Allocator, chk: SqliteCheckConstraint): !void {
        if (_.check_constraints.buf.len == 0) _.check_constraints.alloc = allocator;
        try _.check_constraints.push(chk);
    }

    pub fn findColumn(name: []const u8): SqliteColumn? {
        for (c of _.columns.items) {
            if (std.mem.eql(u8, c.name, name)) return c;
        }
        return null;
    }

    pub fn findIndex(name: []const u8): SqliteIndex? {
        for (idx of _.indexes.items) {
            if (std.mem.eql(u8, idx.name, name)) return idx;
        }
        return null;
    }

    pub fn findForeignKey(name: []const u8): SqliteForeignKey? {
        for (fk of _.foreign_keys.items) {
            if (std.mem.eql(u8, fk.name, name)) return fk;
        }
        return null;
    }

    pub fn findUnique(name: []const u8): SqliteUniqueConstraint? {
        for (uq of _.unique_constraints.items) {
            if (std.mem.eql(u8, uq.name, name)) return uq;
        }
        return null;
    }

    pub fn findCheck(name: []const u8): SqliteCheckConstraint? {
        for (chk of _.check_constraints.items) {
            if (std.mem.eql(u8, chk.name, name)) return chk;
        }
        return null;
    }

    pub fn findCompositePk(name: []const u8): SqlitePrimaryKey? {
        for (pk of _.composite_primary_keys.items) {
            if (std.mem.eql(u8, pk.name, name)) return pk;
        }
        return null;
    }
}

pub struct SqliteSchema {
    pub version: []const u8 = SQLITE_SNAPSHOT_VERSION,
    pub dialect: []const u8 = "sqlite",
    pub id: []const u8 = ORIGIN_UUID,
    pub prev_id: []const u8 = ORIGIN_UUID,
    pub tables: ManagedVec<SqliteTable> = ManagedVec<SqliteTable>.init(std.heap.smp_allocator),
    pub views: ManagedVec<SqliteView> = ManagedVec<SqliteView>.init(std.heap.smp_allocator),
    pub meta: SnapshotMeta = SnapshotMeta.init(),

    pub static fn init(): SqliteSchema {
        return SqliteSchema{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (*t of _.tables.items) {
            t.deinit(allocator);
        }
        _.tables.deinit();
        _.views.deinit();
        _.meta.deinit(allocator);
    }

    pub fn addTable(*_, allocator: std.mem.Allocator, table: SqliteTable): !void {
        if (_.tables.buf.len == 0) _.tables.alloc = allocator;
        try _.tables.push(table);
    }

    pub fn addView(*_, allocator: std.mem.Allocator, view: SqliteView): !void {
        if (_.views.buf.len == 0) _.views.alloc = allocator;
        try _.views.push(view);
    }

    pub fn findTable(name: []const u8): SqliteTable? {
        for (t of _.tables.items) {
            if (std.mem.eql(u8, t.name, name)) return t;
        }
        return null;
    }

    pub fn findView(name: []const u8): SqliteView? {
        for (v of _.views.items) {
            if (std.mem.eql(u8, v.name, name)) return v;
        }
        return null;
    }

    /// Serializes the SQLite v6 snapshot to JSON.
    pub fn toJson(allocator: std.mem.Allocator): ![]u8 {
        let sb = SqlBuilder.init();
        errdefer sb.deinit(allocator);
        try sb.append(allocator, "{\n  \"id\": ");
        try sb.appendJsonString(allocator, _.id);
        try sb.append(allocator, ",\n  \"prevId\": ");
        try sb.appendJsonString(allocator, _.prev_id);
        try sb.append(allocator, ",\n  \"version\": ");
        try sb.appendJsonString(allocator, _.version);
        try sb.append(allocator, ",\n  \"dialect\": ");
        try sb.appendJsonString(allocator, _.dialect);
        try sb.append(allocator, ",\n  \"tables\": {");

        let ti: usize = 0;
        while (ti < _.tables.items.len) {
            const t = _.tables.items[ti];
            if (ti > 0) try sb.appendByte(allocator, ',');
            try sb.append(allocator, "\n    ");
            try sb.appendJsonString(allocator, t.name);
            try sb.append(allocator, ": {\n      \"name\": ");
            try sb.appendJsonString(allocator, t.name);
            try sb.append(allocator, ",\n      \"columns\": {");
            let ci: usize = 0;
            while (ci < t.columns.items.len) {
                const col = t.columns.items[ci];
                if (ci > 0) try sb.appendByte(allocator, ',');
                try sb.append(allocator, "\n        ");
                try sb.appendJsonString(allocator, col.name);
                try sb.append(allocator, ": { \"name\": ");
                try sb.appendJsonString(allocator, col.name);
                try sb.append(allocator, ", \"type\": ");
                try sb.appendJsonString(allocator, col.col_type);
                try sb.append(allocator, ", \"primaryKey\": ");
                try sb.appendBool(allocator, col.primary_key);
                try sb.append(allocator, ", \"notNull\": ");
                try sb.appendBool(allocator, col.not_null);
                try sb.append(allocator, ", \"autoincrement\": ");
                try sb.appendBool(allocator, col.autoincrement);
                if (dv := col.default_val) {
                    try sb.append(allocator, ", \"default\": ");
                    try sb.appendJsonString(allocator, dv);
                }
                try sb.append(allocator, " }");
                ci += 1;
            }
            try sb.append(allocator, "\n      }\n    }");
            ti += 1;
        }
        try sb.append(allocator, "\n  },\n  \"views\": {");
        let vi: usize = 0;
        while (vi < _.views.items.len) {
            const v = _.views.items[vi];
            if (vi > 0) try sb.appendByte(allocator, ',');
            try sb.append(allocator, "\n    ");
            try sb.appendJsonString(allocator, v.name);
            try sb.append(allocator, ": { \"name\": ");
            try sb.appendJsonString(allocator, v.name);
            try sb.append(allocator, ", \"definition\": ");
            try sb.appendJsonString(allocator, v.definition);
            try sb.append(allocator, " }");
            vi += 1;
        }
        try sb.append(allocator, "\n  }\n}");
        return try sb.toOwnedSlice(allocator);
    }
}

fn optStrEql(a: ([]const u8)?, b: ([]const u8)?): bool {
    if (va := a) {
        if (vb := b) return std.mem.eql(u8, va, vb);
        return false;
    }
    return b == null;
}

fn optSqliteGenEql(a: SqliteGeneratedColumn?, b: SqliteGeneratedColumn?): bool {
    if (va := a) {
        if (vb := b) return va.eql(vb);
        return false;
    }
    return b == null;
}

fn strSliceEql(a: []const []const u8, b: []const []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (!std.mem.eql(u8, a[i], b[i])) return false;
        i += 1;
    }
    return true;
}
