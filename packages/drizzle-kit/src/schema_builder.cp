// Fluent Schema Builder DSL for PostgreSQL, MySQL, and SQLite.
// Provides ergonomic chainable builders for tables, columns, indexes, foreign keys,
// unique/check constraints, and RLS policies that compile directly into drizzle-kit snapshots.
const std = @import("std");
import { DEFAULT_PG_SCHEMA } from "./types.cp";
import {
    PgColumn,
    PgIndex,
    PgIndexColumn,
    PgForeignKey,
    PgPrimaryKey,
    PgUniqueConstraint,
    PgCheckConstraint,
    PgPolicy,
    PgPolicyAs,
    PgPolicyFor,
    PgTable,
    PgEnum,
    PgSchema,
} from "./pg_schema.cp";
import {
    MysqlColumn,
    MysqlIndex,
    MysqlForeignKey,
    MysqlPrimaryKey,
    MysqlUniqueConstraint,
    MysqlCheckConstraint,
    MysqlTable,
    MysqlSchema,
} from "./mysql_schema.cp";
import {
    SqliteColumn,
    SqliteIndex,
    SqliteForeignKey,
    SqlitePrimaryKey,
    SqliteUniqueConstraint,
    SqliteCheckConstraint,
    SqliteTable,
    SqliteSchema,
} from "./sqlite_schema.cp";
import { pgUniqueName, pgFkName, pgIndexName, pgPkName } from "./pg_serializer.cp";
import { mysqlUniqueName, mysqlFkName } from "./mysql_serializer.cp";
import { sqliteUniqueName, sqliteFkName } from "./sqlite_serializer.cp";

// ============================================================================
// PostgreSQL Table Builder
// ============================================================================

pub struct PgTableBuilder {
    pub table: PgTable,

    pub static fn init(name: []const u8): PgTableBuilder {
        return PgTableBuilder{ .table = PgTable.init(name, DEFAULT_PG_SCHEMA) };
    }

    pub static fn initInSchema(schema: []const u8, name: []const u8): PgTableBuilder {
        return PgTableBuilder{ .table = PgTable.init(name, schema) };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.table.deinit(allocator);
    }

    pub fn serialPk(*_, allocator: std.mem.Allocator, name: []const u8): !void {
        try _.table.addColumn(allocator, PgColumn.init(name, "serial").withPrimaryKey());
    }

    pub fn bigserialPk(*_, allocator: std.mem.Allocator, name: []const u8): !void {
        try _.table.addColumn(allocator, PgColumn.init(name, "bigserial").withPrimaryKey());
    }

    pub fn uuidPk(*_, allocator: std.mem.Allocator, name: []const u8): !void {
        try _.table.addColumn(allocator, PgColumn.init(name, "uuid").withPrimaryKey().withDefaultExpr("gen_random_uuid()"));
    }

    pub fn integer(*_, allocator: std.mem.Allocator, name: []const u8, not_null: bool): !void {
        let c = PgColumn.init(name, "integer");
        c.not_null = not_null;
        try _.table.addColumn(allocator, c);
    }

    pub fn bigint(*_, allocator: std.mem.Allocator, name: []const u8, not_null: bool): !void {
        let c = PgColumn.init(name, "bigint");
        c.not_null = not_null;
        try _.table.addColumn(allocator, c);
    }

    pub fn text(*_, allocator: std.mem.Allocator, name: []const u8, not_null: bool): !void {
        let c = PgColumn.init(name, "text");
        c.not_null = not_null;
        try _.table.addColumn(allocator, c);
    }

    pub fn varchar(*_, allocator: std.mem.Allocator, name: []const u8, length: u32, not_null: bool): !void {
        const t = try std.fmt.allocPrint(allocator, "varchar({d})", .{length});
        let c = PgColumn.init(name, t);
        c.not_null = not_null;
        try _.table.addColumn(allocator, c);
    }

    pub fn boolean(*_, allocator: std.mem.Allocator, name: []const u8, not_null: bool, default_val: ([]const u8)?): !void {
        let c = PgColumn.init(name, "boolean");
        c.not_null = not_null;
        c.default_val = default_val;
        try _.table.addColumn(allocator, c);
    }

    pub fn timestamp(*_, allocator: std.mem.Allocator, name: []const u8, with_tz: bool, default_now: bool): !void {
        let c = PgColumn.init(name, if (with_tz) "timestamp with time zone" else "timestamp");
        c.not_null = true;
        if (default_now) {
            c.default_val = "now()";
            c.default_is_expr = true;
        }
        try _.table.addColumn(allocator, c);
    }

    pub fn jsonb(*_, allocator: std.mem.Allocator, name: []const u8, not_null: bool): !void {
        let c = PgColumn.init(name, "jsonb");
        c.not_null = not_null;
        try _.table.addColumn(allocator, c);
    }

    pub fn numeric(*_, allocator: std.mem.Allocator, name: []const u8, precision: u16, scale: u16, not_null: bool): !void {
        const t = try std.fmt.allocPrint(allocator, "numeric({d}, {d})", .{ precision, scale });
        let c = PgColumn.init(name, t);
        c.not_null = not_null;
        try _.table.addColumn(allocator, c);
    }

    pub fn enumCol(*_, allocator: std.mem.Allocator, name: []const u8, enum_schema: []const u8, enum_name: []const u8, not_null: bool): !void {
        let c = PgColumn.init(name, enum_name).withTypeSchema(enum_schema);
        c.not_null = not_null;
        try _.table.addColumn(allocator, c);
    }

    pub fn index(*_, allocator: std.mem.Allocator, name: []const u8, cols: []const []const u8, is_unique: bool): !void {
        let idx = PgIndex.init(name);
        idx.is_unique = is_unique;
        for (c of cols) try idx.addColumn(allocator, c);
        try _.table.addIndex(allocator, idx);
    }

    pub fn unique(*_, allocator: std.mem.Allocator, name: []const u8, cols: []const []const u8): !void {
        let uq = PgUniqueConstraint.init(name);
        for (c of cols) try uq.addColumn(allocator, c);
        try _.table.addUniqueConstraint(allocator, uq);
    }

    pub fn foreignKey(
        *_,
        allocator: std.mem.Allocator,
        name: []const u8,
        col_from: []const u8,
        ref_table: []const u8,
        col_to: []const u8,
        on_delete: ([]const u8)?,
    ): !void {
        let fk = PgForeignKey.init(name, _.table.name, ref_table);
        fk.schema_from = _.table.schema;
        fk.schema_to = _.table.schema;
        fk.on_delete = on_delete;
        try fk.addMapping(allocator, col_from, col_to);
        try _.table.addForeignKey(allocator, fk);
    }

    pub fn check(*_, allocator: std.mem.Allocator, name: []const u8, expr: []const u8): !void {
        try _.table.addCheckConstraint(allocator, PgCheckConstraint.init(name, expr));
    }

    pub fn enableRls(*_) {
        _.table.is_rls_enabled = true;
    }

    pub fn policy(
        *_,
        allocator: std.mem.Allocator,
        name: []const u8,
        for_cmd: PgPolicyFor,
        role: []const u8,
        using_expr: ([]const u8)?,
    ): !void {
        let p = PgPolicy.init(name);
        p.for_cmd = for_cmd;
        p.using_expr = using_expr;
        p.schema = _.table.schema;
        p.on_table = _.table.name;
        if (role.len > 0) try p.addRole(allocator, role);
        try _.table.addPolicy(allocator, p);
    }

    pub fn build(*_): PgTable {
        const out = _.table;
        _.table = PgTable.init("", DEFAULT_PG_SCHEMA);
        return out;
    }
}

// ============================================================================
// MySQL Table Builder
// ============================================================================

pub struct MysqlTableBuilder {
    pub table: MysqlTable,

    pub static fn init(name: []const u8): MysqlTableBuilder {
        return MysqlTableBuilder{ .table = MysqlTable.init(name) };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.table.deinit(allocator);
    }

    pub fn serialPk(*_, allocator: std.mem.Allocator, name: []const u8): !void {
        try _.table.addColumn(allocator, MysqlColumn.init(name, "int").withPrimaryKey().withAutoIncrement());
    }

    pub fn intCol(*_, allocator: std.mem.Allocator, name: []const u8, not_null: bool): !void {
        let c = MysqlColumn.init(name, "int");
        c.not_null = not_null;
        try _.table.addColumn(allocator, c);
    }

    pub fn varchar(*_, allocator: std.mem.Allocator, name: []const u8, length: u32, not_null: bool): !void {
        const t = try std.fmt.allocPrint(allocator, "varchar({d})", .{length});
        let c = MysqlColumn.init(name, t);
        c.not_null = not_null;
        try _.table.addColumn(allocator, c);
    }

    pub fn text(*_, allocator: std.mem.Allocator, name: []const u8, not_null: bool): !void {
        let c = MysqlColumn.init(name, "text");
        c.not_null = not_null;
        try _.table.addColumn(allocator, c);
    }

    pub fn boolean(*_, allocator: std.mem.Allocator, name: []const u8, not_null: bool): !void {
        let c = MysqlColumn.init(name, "boolean");
        c.not_null = not_null;
        try _.table.addColumn(allocator, c);
    }

    pub fn timestamp(*_, allocator: std.mem.Allocator, name: []const u8, default_now: bool, on_update: bool): !void {
        let c = MysqlColumn.init(name, "timestamp");
        c.not_null = true;
        if (default_now) c.default_val = "CURRENT_TIMESTAMP";
        c.on_update = on_update;
        try _.table.addColumn(allocator, c);
    }

    pub fn index(*_, allocator: std.mem.Allocator, name: []const u8, cols: []const []const u8, is_unique: bool): !void {
        let idx = MysqlIndex.init(name);
        idx.is_unique = is_unique;
        for (c of cols) try idx.addColumn(allocator, c);
        try _.table.addIndex(allocator, idx);
    }

    pub fn foreignKey(
        *_,
        allocator: std.mem.Allocator,
        name: []const u8,
        col_from: []const u8,
        ref_table: []const u8,
        col_to: []const u8,
        on_delete: ([]const u8)?,
    ): !void {
        let fk = MysqlForeignKey.init(name, _.table.name, ref_table);
        fk.on_delete = on_delete;
        try fk.addMapping(allocator, col_from, col_to);
        try _.table.addForeignKey(allocator, fk);
    }

    pub fn build(*_): MysqlTable {
        const out = _.table;
        _.table = MysqlTable.init("");
        return out;
    }
}

// ============================================================================
// SQLite Table Builder
// ============================================================================

pub struct SqliteTableBuilder {
    pub table: SqliteTable,

    pub static fn init(name: []const u8): SqliteTableBuilder {
        return SqliteTableBuilder{ .table = SqliteTable.init(name) };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.table.deinit(allocator);
    }

    pub fn integerPk(*_, allocator: std.mem.Allocator, name: []const u8, auto_inc: bool): !void {
        let c = SqliteColumn.init(name, "integer").withPrimaryKey();
        c.autoincrement = auto_inc;
        try _.table.addColumn(allocator, c);
    }

    pub fn integer(*_, allocator: std.mem.Allocator, name: []const u8, not_null: bool): !void {
        let c = SqliteColumn.init(name, "integer");
        c.not_null = not_null;
        try _.table.addColumn(allocator, c);
    }

    pub fn text(*_, allocator: std.mem.Allocator, name: []const u8, not_null: bool): !void {
        let c = SqliteColumn.init(name, "text");
        c.not_null = not_null;
        try _.table.addColumn(allocator, c);
    }

    pub fn real(*_, allocator: std.mem.Allocator, name: []const u8, not_null: bool): !void {
        let c = SqliteColumn.init(name, "real");
        c.not_null = not_null;
        try _.table.addColumn(allocator, c);
    }

    pub fn blob(*_, allocator: std.mem.Allocator, name: []const u8, not_null: bool): !void {
        let c = SqliteColumn.init(name, "blob");
        c.not_null = not_null;
        try _.table.addColumn(allocator, c);
    }

    pub fn index(*_, allocator: std.mem.Allocator, name: []const u8, cols: []const []const u8, is_unique: bool): !void {
        let idx = SqliteIndex.init(name);
        idx.is_unique = is_unique;
        for (c of cols) try idx.addColumn(allocator, c);
        try _.table.addIndex(allocator, idx);
    }

    pub fn foreignKey(
        *_,
        allocator: std.mem.Allocator,
        name: []const u8,
        col_from: []const u8,
        ref_table: []const u8,
        col_to: []const u8,
        on_delete: ([]const u8)?,
    ): !void {
        let fk = SqliteForeignKey.init(name, _.table.name, ref_table);
        fk.on_delete = on_delete;
        try fk.addMapping(allocator, col_from, col_to);
        try _.table.addForeignKey(allocator, fk);
    }

    pub fn build(*_): SqliteTable {
        const out = _.table;
        _.table = SqliteTable.init("");
        return out;
    }
}
