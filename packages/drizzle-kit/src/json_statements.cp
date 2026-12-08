// Complete JsonStatement IR representing every schema migration operation across
// PostgreSQL, MySQL, SQLite/Turso, SingleStore, and Gel.
// Ported from drizzle-kit@0.31.11 (src/jsonStatements.ts).
const std = @import("std");
import {
    DEFAULT_PG_SCHEMA,
    Dialect,
    SqlBuilder,
    StringPair,
} from "./types.cp";

// ============================================================================
// JsonStatementKind — Exhaustive Enum of Drizzle-Kit Migration Operations
// ============================================================================

pub enum JsonStatementKind {
    // Schema operations (PG/Gel)
    create_schema,
    drop_schema,
    rename_schema,

    // Enum operations (PG)
    create_type_enum,
    drop_type_enum,
    rename_type_enum,
    move_type_enum,
    alter_type_add_value,
    alter_type_rename_value,
    alter_type_drop_value,

    // Sequence operations (PG)
    create_sequence,
    drop_sequence,
    rename_sequence,
    move_sequence,
    alter_sequence,

    // Role operations (PG)
    create_role,
    drop_role,
    alter_role,

    // Table operations (All dialects)
    create_table,
    drop_table,
    rename_table,
    alter_table_set_schema,
    sqlite_recreate_table,

    // Column operations
    alter_table_add_column,
    alter_table_drop_column,
    alter_table_rename_column,
    alter_table_alter_column_set_type,
    alter_table_alter_column_set_notnull,
    alter_table_alter_column_drop_notnull,
    alter_table_alter_column_set_default,
    alter_table_alter_column_drop_default,
    alter_table_alter_column_set_generated,
    alter_table_alter_column_drop_generated,
    alter_table_alter_column_set_identity,
    alter_table_alter_column_drop_identity,
    alter_table_modify_column,
    alter_table_set_autoincrement,
    alter_table_drop_autoincrement,
    alter_table_set_on_update,
    alter_table_drop_on_update,

    // Index operations
    create_index,
    drop_index,

    // Primary key operations
    create_pk,
    drop_pk,

    // Foreign key operations
    create_fk,
    drop_fk,
    alter_fk,

    // Unique constraint operations
    create_unique,
    drop_unique,

    // Check constraint operations
    create_check,
    drop_check,

    // RLS & Policy operations (PG)
    enable_rls,
    disable_rls,
    create_policy,
    drop_policy,
    alter_policy,
    rename_policy,

    // View operations
    create_view,
    drop_view,
    rename_view,
    alter_view_schema,
    alter_view_alter_definition,
    alter_view_with_options,
    alter_view_tablespace,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .create_schema => "create_schema",
            .drop_schema => "drop_schema",
            .rename_schema => "rename_schema",
            .create_type_enum => "create_type_enum",
            .drop_type_enum => "drop_type_enum",
            .rename_type_enum => "rename_type_enum",
            .move_type_enum => "move_type_enum",
            .alter_type_add_value => "alter_type_add_value",
            .alter_type_rename_value => "alter_type_rename_value",
            .alter_type_drop_value => "alter_type_drop_value",
            .create_sequence => "create_sequence",
            .drop_sequence => "drop_sequence",
            .rename_sequence => "rename_sequence",
            .move_sequence => "move_sequence",
            .alter_sequence => "alter_sequence",
            .create_role => "create_role",
            .drop_role => "drop_role",
            .alter_role => "alter_role",
            .create_table => "create_table",
            .drop_table => "drop_table",
            .rename_table => "rename_table",
            .alter_table_set_schema => "alter_table_set_schema",
            .sqlite_recreate_table => "sqlite_recreate_table",
            .alter_table_add_column => "alter_table_add_column",
            .alter_table_drop_column => "alter_table_drop_column",
            .alter_table_rename_column => "alter_table_rename_column",
            .alter_table_alter_column_set_type => "alter_table_alter_column_set_type",
            .alter_table_alter_column_set_notnull => "alter_table_alter_column_set_notnull",
            .alter_table_alter_column_drop_notnull => "alter_table_alter_column_drop_notnull",
            .alter_table_alter_column_set_default => "alter_table_alter_column_set_default",
            .alter_table_alter_column_drop_default => "alter_table_alter_column_drop_default",
            .alter_table_alter_column_set_generated => "alter_table_alter_column_set_generated",
            .alter_table_alter_column_drop_generated => "alter_table_alter_column_drop_generated",
            .alter_table_alter_column_set_identity => "alter_table_alter_column_set_identity",
            .alter_table_alter_column_drop_identity => "alter_table_alter_column_drop_identity",
            .alter_table_modify_column => "alter_table_modify_column",
            .alter_table_set_autoincrement => "alter_table_set_autoincrement",
            .alter_table_drop_autoincrement => "alter_table_drop_autoincrement",
            .alter_table_set_on_update => "alter_table_set_on_update",
            .alter_table_drop_on_update => "alter_table_drop_on_update",
            .create_index => "create_index",
            .drop_index => "drop_index",
            .create_pk => "create_pk",
            .drop_pk => "drop_pk",
            .create_fk => "create_fk",
            .drop_fk => "drop_fk",
            .alter_fk => "alter_fk",
            .create_unique => "create_unique",
            .drop_unique => "drop_unique",
            .create_check => "create_check",
            .drop_check => "drop_check",
            .enable_rls => "enable_rls",
            .disable_rls => "disable_rls",
            .create_policy => "create_policy",
            .drop_policy => "drop_policy",
            .alter_policy => "alter_policy",
            .rename_policy => "rename_policy",
            .create_view => "create_view",
            .drop_view => "drop_view",
            .rename_view => "rename_view",
            .alter_view_schema => "alter_view_schema",
            .alter_view_alter_definition => "alter_view_alter_definition",
            .alter_view_with_options => "alter_view_with_options",
            .alter_view_tablespace => "alter_view_tablespace",
        };
    }

    /// Returns true if this statement can cause irreversible data loss.
    pub fn isDestructive(): bool {
        return switch (_) {
            .drop_schema,
            .drop_table,
            .drop_type_enum,
            .alter_type_drop_value,
            .drop_sequence,
            .drop_role,
            .alter_table_drop_column,
            .drop_view,
            => true,
            else => false,
        };
    }

    /// Returns execution phase priority (lower runs first) for safe DDL ordering.
    pub fn executionPhase(): u8 {
        return switch (_) {
            .create_schema, .rename_schema => 10,
            .create_type_enum, .rename_type_enum, .move_type_enum, .alter_type_add_value, .alter_type_rename_value => 20,
            .create_sequence, .rename_sequence, .move_sequence, .alter_sequence => 25,
            .create_role, .alter_role => 28,
            .drop_policy => 30,
            .drop_view => 32,
            .drop_fk => 35,
            .drop_index, .drop_unique, .drop_check, .drop_pk => 38,
            .create_table, .rename_table, .alter_table_set_schema, .sqlite_recreate_table => 40,
            .alter_table_rename_column,
            .alter_table_add_column,
            .alter_table_alter_column_set_type,
            .alter_table_alter_column_set_notnull,
            .alter_table_alter_column_drop_notnull,
            .alter_table_alter_column_set_default,
            .alter_table_alter_column_drop_default,
            .alter_table_alter_column_set_generated,
            .alter_table_alter_column_drop_generated,
            .alter_table_alter_column_set_identity,
            .alter_table_alter_column_drop_identity,
            .alter_table_modify_column,
            .alter_table_set_autoincrement,
            .alter_table_drop_autoincrement,
            .alter_table_set_on_update,
            .alter_table_drop_on_update,
            => 50,
            .create_pk, .create_unique, .create_check => 55,
            .create_fk, .alter_fk => 60,
            .create_index => 65,
            .enable_rls, .disable_rls, .create_policy, .alter_policy, .rename_policy => 70,
            .create_view, .rename_view, .alter_view_schema, .alter_view_alter_definition, .alter_view_with_options, .alter_view_tablespace => 75,
            .alter_table_drop_column => 80,
            .drop_table => 85,
            .alter_type_drop_value, .drop_type_enum => 90,
            .drop_sequence, .drop_role => 92,
            .drop_schema => 95,
        };
    }

    /// Returns true if this statement is an `ALTER TABLE` operation eligible for combining.
    pub fn isCombinableAlterTable(): bool {
        return switch (_) {
            .alter_table_add_column,
            .alter_table_drop_column,
            .alter_table_alter_column_set_type,
            .alter_table_alter_column_set_notnull,
            .alter_table_alter_column_drop_notnull,
            .alter_table_alter_column_set_default,
            .alter_table_alter_column_drop_default,
            .alter_table_modify_column,
            => true,
            else => false,
        };
    }
}

// ============================================================================
// Column, Constraint, and Table Payload Structs for JsonStatement
// ============================================================================

pub struct StmtColumnDef {
    pub name: []const u8 = "",
    pub col_type: []const u8 = "",
    pub type_schema: ([]const u8)? = null,
    pub primary_key: bool = false,
    pub not_null: bool = false,
    pub autoincrement: bool = false,
    pub default_val: ([]const u8)? = null,
    pub default_is_expr: bool = false,
    pub on_update: bool = false,
    pub generated_expr: ([]const u8)? = null,
    pub generated_type: []const u8 = "stored",
    pub identity_type: ([]const u8)? = null,
    pub identity_name: ([]const u8)? = null,
    pub identity_increment: ([]const u8)? = null,
    pub identity_start: ([]const u8)? = null,
    pub identity_min: ([]const u8)? = null,
    pub identity_max: ([]const u8)? = null,
    pub identity_cache: ([]const u8)? = null,
    pub identity_cycle: bool = false,
}

pub struct StmtIndexCol {
    pub expression: []const u8 = "",
    pub is_expression: bool = false,
    pub asc: bool = true,
    pub nulls_first: bool = false,
    pub opclass: ([]const u8)? = null,
}

pub struct StmtForeignKeyDef {
    pub name: []const u8 = "",
    pub table_from: []const u8 = "",
    pub schema_from: []const u8 = DEFAULT_PG_SCHEMA,
    pub table_to: []const u8 = "",
    pub schema_to: []const u8 = DEFAULT_PG_SCHEMA,
    pub columns_from: std.ArrayListUnmanaged([]const u8) = std.ArrayListUnmanaged([]const u8).empty,
    pub columns_to: std.ArrayListUnmanaged([]const u8) = std.ArrayListUnmanaged([]const u8).empty,
    pub on_delete: ([]const u8)? = null,
    pub on_update: ([]const u8)? = null,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.columns_from.deinit(allocator);
        _.columns_to.deinit(allocator);
    }
}

pub struct StmtUniqueDef {
    pub name: []const u8 = "",
    pub columns: std.ArrayListUnmanaged([]const u8) = std.ArrayListUnmanaged([]const u8).empty,
    pub nulls_not_distinct: bool = false,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.columns.deinit(allocator);
    }
}

pub struct StmtCheckDef {
    pub name: []const u8 = "",
    pub value: []const u8 = "",
}

pub struct StmtPkDef {
    pub name: []const u8 = "",
    pub columns: std.ArrayListUnmanaged([]const u8) = std.ArrayListUnmanaged([]const u8).empty,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.columns.deinit(allocator);
    }
}

// ============================================================================
// JsonStatement — Unified Migration Operation Descriptor
// ============================================================================

pub struct JsonStatement {
    pub kind: JsonStatementKind = .create_table,
    pub dialect: Dialect = .postgresql,

    // Target identifiers
    pub schema: []const u8 = DEFAULT_PG_SCHEMA,
    pub schema_from: []const u8 = DEFAULT_PG_SCHEMA,
    pub schema_to: []const u8 = DEFAULT_PG_SCHEMA,
    pub table_name: []const u8 = "",
    pub table_name_from: []const u8 = "",
    pub table_name_to: []const u8 = "",
    pub name: []const u8 = "",
    pub old_name: []const u8 = "",
    pub new_name: []const u8 = "",

    // Column payload
    pub column: StmtColumnDef = StmtColumnDef{},
    pub old_type: []const u8 = "",
    pub new_type: []const u8 = "",
    pub using_expr: ([]const u8)? = null,

    // Multi-column / Table / Enum / Copy-column lists
    pub columns: std.ArrayListUnmanaged(StmtColumnDef) = std.ArrayListUnmanaged(StmtColumnDef).empty,
    pub col_names: std.ArrayListUnmanaged([]const u8) = std.ArrayListUnmanaged([]const u8).empty,
    pub ref_col_names: std.ArrayListUnmanaged([]const u8) = std.ArrayListUnmanaged([]const u8).empty,
    pub values: std.ArrayListUnmanaged([]const u8) = std.ArrayListUnmanaged([]const u8).empty,
    pub index_cols: std.ArrayListUnmanaged(StmtIndexCol) = std.ArrayListUnmanaged(StmtIndexCol).empty,
    pub foreign_keys: std.ArrayListUnmanaged(StmtForeignKeyDef) = std.ArrayListUnmanaged(StmtForeignKeyDef).empty,
    pub composite_pks: std.ArrayListUnmanaged(StmtPkDef) = std.ArrayListUnmanaged(StmtPkDef).empty,
    pub uniques: std.ArrayListUnmanaged(StmtUniqueDef) = std.ArrayListUnmanaged(StmtUniqueDef).empty,
    pub checks: std.ArrayListUnmanaged(StmtCheckDef) = std.ArrayListUnmanaged(StmtCheckDef).empty,

    // Index / Constraint options
    pub is_unique: bool = false,
    pub concurrently: bool = false,
    pub nulls_not_distinct: bool = false,
    pub method: []const u8 = "",
    pub where_clause: ([]const u8)? = null,
    pub algorithm: ([]const u8)? = null,
    pub lock: ([]const u8)? = null,
    pub on_delete: ([]const u8)? = null,
    pub on_update: ([]const u8)? = null,
    pub ref_table: []const u8 = "",
    pub ref_schema: []const u8 = DEFAULT_PG_SCHEMA,
    pub check_value: []const u8 = "",

    // Enum value positioning
    pub before_value: ([]const u8)? = null,

    // Sequence & Role options
    pub increment: []const u8 = "1",
    pub min_value: []const u8 = "1",
    pub max_value: []const u8 = "9223372036854775807",
    pub start_with: []const u8 = "1",
    pub cache: []const u8 = "1",
    pub cycle: bool = false,
    pub create_db: bool = false,
    pub create_role: bool = false,
    pub inherit: bool = true,

    // Policy & View options
    pub policy_as: []const u8 = "PERMISSIVE",
    pub policy_for: []const u8 = "ALL",
    pub with_check_expr: ([]const u8)? = null,
    pub definition: []const u8 = "",
    pub materialized: bool = false,
    pub with_no_data: bool = false,
    pub tablespace: ([]const u8)? = null,
    pub sql_security: []const u8 = "",
    pub with_check_option: ([]const u8)? = null,
    pub view_replace: bool = false,

    pub static fn init(kind: JsonStatementKind, dialect: Dialect): JsonStatement {
        return JsonStatement{
            .kind = kind,
            .dialect = dialect,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.columns.deinit(allocator);
        _.col_names.deinit(allocator);
        _.ref_col_names.deinit(allocator);
        _.values.deinit(allocator);
        _.index_cols.deinit(allocator);
        for (*fk of _.foreign_keys.items) {
            fk.deinit(allocator);
        }
        _.foreign_keys.deinit(allocator);
        for (*pk of _.composite_pks.items) {
            pk.deinit(allocator);
        }
        _.composite_pks.deinit(allocator);
        for (*uq of _.uniques.items) {
            uq.deinit(allocator);
        }
        _.uniques.deinit(allocator);
        _.checks.deinit(allocator);
    }

    pub fn isDestructive(): bool {
        return _.kind.isDestructive();
    }

    /// Serializes a compact JSON representation of this statement for debugging/logging.
    pub fn toJson(allocator: std.mem.Allocator): ![]u8 {
        let sb = SqlBuilder.init();
        errdefer sb.deinit(allocator);
        try sb.append(allocator, "{ \"type\": ");
        try sb.appendJsonString(allocator, _.kind.asStr());
        try sb.append(allocator, ", \"dialect\": ");
        try sb.appendJsonString(allocator, _.dialect.asStr());
        if (_.schema.len > 0 and _.dialect.supportsSchemas()) {
            try sb.append(allocator, ", \"schema\": ");
            try sb.appendJsonString(allocator, _.schema);
        }
        if (_.table_name.len > 0) {
            try sb.append(allocator, ", \"tableName\": ");
            try sb.appendJsonString(allocator, _.table_name);
        }
        if (_.name.len > 0) {
            try sb.append(allocator, ", \"name\": ");
            try sb.appendJsonString(allocator, _.name);
        }
        if (_.old_name.len > 0) {
            try sb.append(allocator, ", \"oldName\": ");
            try sb.appendJsonString(allocator, _.old_name);
        }
        if (_.new_name.len > 0) {
            try sb.append(allocator, ", \"newName\": ");
            try sb.appendJsonString(allocator, _.new_name);
        }
        if (_.column.name.len > 0) {
            try sb.append(allocator, ", \"column\": ");
            try sb.appendJsonString(allocator, _.column.name);
        }
        try sb.append(allocator, " }");
        return try sb.toOwnedSlice(allocator);
    }
}

// ============================================================================
// Convenience Builders for Common JsonStatements
// ============================================================================

pub fn makeCreateSchemaStmt(schema_name: []const u8): JsonStatement {
    let st = JsonStatement.init(.create_schema, .postgresql);
    st.name = schema_name;
    st.schema = schema_name;
    return st;
}

pub fn makeDropSchemaStmt(schema_name: []const u8): JsonStatement {
    let st = JsonStatement.init(.drop_schema, .postgresql);
    st.name = schema_name;
    st.schema = schema_name;
    return st;
}

pub fn makeRenameSchemaStmt(from_name: []const u8, to_name: []const u8): JsonStatement {
    let st = JsonStatement.init(.rename_schema, .postgresql);
    st.schema_from = from_name;
    st.schema_to = to_name;
    st.old_name = from_name;
    st.new_name = to_name;
    return st;
}

pub fn makeDropTableStmt(dialect: Dialect, schema: []const u8, table_name: []const u8): JsonStatement {
    let st = JsonStatement.init(.drop_table, dialect);
    st.schema = schema;
    st.table_name = table_name;
    return st;
}

pub fn makeRenameTableStmt(
    dialect: Dialect,
    schema: []const u8,
    from_table: []const u8,
    to_table: []const u8,
): JsonStatement {
    let st = JsonStatement.init(.rename_table, dialect);
    st.schema = schema;
    st.schema_from = schema;
    st.schema_to = schema;
    st.table_name_from = from_table;
    st.table_name_to = to_table;
    st.old_name = from_table;
    st.new_name = to_table;
    return st;
}

pub fn makeAddColumnStmt(
    dialect: Dialect,
    schema: []const u8,
    table_name: []const u8,
    col: StmtColumnDef,
): JsonStatement {
    let st = JsonStatement.init(.alter_table_add_column, dialect);
    st.schema = schema;
    st.table_name = table_name;
    st.column = col;
    return st;
}

pub fn makeDropColumnStmt(
    dialect: Dialect,
    schema: []const u8,
    table_name: []const u8,
    col_name: []const u8,
): JsonStatement {
    let st = JsonStatement.init(.alter_table_drop_column, dialect);
    st.schema = schema;
    st.table_name = table_name;
    st.column.name = col_name;
    return st;
}

pub fn makeRenameColumnStmt(
    dialect: Dialect,
    schema: []const u8,
    table_name: []const u8,
    old_col: []const u8,
    new_col: []const u8,
): JsonStatement {
    let st = JsonStatement.init(.alter_table_rename_column, dialect);
    st.schema = schema;
    st.table_name = table_name;
    st.old_name = old_col;
    st.new_name = new_col;
    return st;
}

pub fn makeDropIndexStmt(
    dialect: Dialect,
    schema: []const u8,
    table_name: []const u8,
    index_name: []const u8,
): JsonStatement {
    let st = JsonStatement.init(.drop_index, dialect);
    st.schema = schema;
    st.table_name = table_name;
    st.name = index_name;
    return st;
}

pub fn makeDropFkStmt(
    dialect: Dialect,
    schema: []const u8,
    table_name: []const u8,
    fk_name: []const u8,
): JsonStatement {
    let st = JsonStatement.init(.drop_fk, dialect);
    st.schema = schema;
    st.table_name = table_name;
    st.name = fk_name;
    return st;
}

pub fn makeDropUniqueStmt(
    dialect: Dialect,
    schema: []const u8,
    table_name: []const u8,
    uq_name: []const u8,
): JsonStatement {
    let st = JsonStatement.init(.drop_unique, dialect);
    st.schema = schema;
    st.table_name = table_name;
    st.name = uq_name;
    return st;
}

pub fn makeDropCheckStmt(
    dialect: Dialect,
    schema: []const u8,
    table_name: []const u8,
    chk_name: []const u8,
): JsonStatement {
    let st = JsonStatement.init(.drop_check, dialect);
    st.schema = schema;
    st.table_name = table_name;
    st.name = chk_name;
    return st;
}

pub fn makeDropPkStmt(
    dialect: Dialect,
    schema: []const u8,
    table_name: []const u8,
    pk_name: []const u8,
): JsonStatement {
    let st = JsonStatement.init(.drop_pk, dialect);
    st.schema = schema;
    st.table_name = table_name;
    st.name = pk_name;
    return st;
}

pub fn makeCreateCheckStmt(
    dialect: Dialect,
    schema: []const u8,
    table_name: []const u8,
    chk_name: []const u8,
    value: []const u8,
): JsonStatement {
    let st = JsonStatement.init(.create_check, dialect);
    st.schema = schema;
    st.table_name = table_name;
    st.name = chk_name;
    st.check_value = value;
    return st;
}

pub fn makeRlsStmt(enable: bool, schema: []const u8, table_name: []const u8): JsonStatement {
    let st = JsonStatement.init(if (enable) .enable_rls else .disable_rls, .postgresql);
    st.schema = schema;
    st.table_name = table_name;
    return st;
}

pub fn makeDropViewStmt(
    dialect: Dialect,
    schema: []const u8,
    view_name: []const u8,
    materialized: bool,
): JsonStatement {
    let st = JsonStatement.init(.drop_view, dialect);
    st.schema = schema;
    st.name = view_name;
    st.materialized = materialized;
    return st;
}

pub fn makeDropEnumStmt(schema: []const u8, enum_name: []const u8): JsonStatement {
    let st = JsonStatement.init(.drop_type_enum, .postgresql);
    st.schema = schema;
    st.name = enum_name;
    return st;
}

pub fn makeDropSequenceStmt(schema: []const u8, seq_name: []const u8): JsonStatement {
    let st = JsonStatement.init(.drop_sequence, .postgresql);
    st.schema = schema;
    st.name = seq_name;
    return st;
}

pub fn makeDropRoleStmt(role_name: []const u8): JsonStatement {
    let st = JsonStatement.init(.drop_role, .postgresql);
    st.name = role_name;
    return st;
}

/// Frees a list of `JsonStatement` items and the list itself.
pub fn deinitStatementList(allocator: std.mem.Allocator, list: *std.ArrayListUnmanaged(JsonStatement)) {
    for (*st of list.items) {
        st.deinit(allocator);
    }
    list.deinit(allocator);
}
