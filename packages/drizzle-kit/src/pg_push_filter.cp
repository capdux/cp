// PostgreSQL Push Filter & Entity Policy Guardrails:
// Filters schemas, tables, PostGIS system tables, Supabase/Neon managed roles,
// and existing views before diffing during `drizzle-kit push`.
// Ported from drizzle-kit@0.31.11 (src/cli/commands/pgPushUtils.ts).
const std = @import("std");
import {
    DEFAULT_PG_SCHEMA,
    RolesConfig,
    SqlBuilder,
    eqlIgnoreCase,
    matchesTablesFilter,
    matchesSchemaFilter,
    isPostgisSystemTable,
} from "./types.cp";
import {
    PgSchema,
    PgTable,
    PgEnum,
    PgSequence,
    PgRole,
    PgView,
} from "./pg_schema.cp";
import { JsonStatement, JsonStatementKind } from "./json_statements.cp";

// ============================================================================
// PostgreSQL Push Filter Configuration
// ============================================================================

pub struct PgPushFilterOptions {
    pub schema_filter: []const []const u8 = &.{DEFAULT_PG_SCHEMA},
    pub tables_filter: []const []const u8 = &.{},
    pub exclude_postgis: bool = false,
    pub roles: RolesConfig = RolesConfig{},
    pub include_views: bool = true,
    pub include_sequences: bool = true,
    pub include_enums: bool = true,
    pub include_policies: bool = true,
}

/// Checks if a PostgreSQL schema name is an internal system schema that must never be dropped or altered.
pub fn isPgInternalSchema(schema_name: []const u8): bool {
    return eqlIgnoreCase(schema_name, "pg_catalog") or
        eqlIgnoreCase(schema_name, "information_schema") or
        eqlIgnoreCase(schema_name, "pg_toast") or
        eqlIgnoreCase(schema_name, "pg_temp_1") or
        eqlIgnoreCase(schema_name, "pg_toast_temp_1");
}

/// Checks if a PostgreSQL table should be included in `push` comparison.
pub fn shouldIncludePgTable(table: PgTable, opts: PgPushFilterOptions): bool {
    if (isPgInternalSchema(table.schema)) return false;
    if (!matchesSchemaFilter(table.schema, opts.schema_filter)) return false;
    if (opts.exclude_postgis and isPostgisSystemTable(table.name)) return false;
    if (!matchesTablesFilter(table.name, opts.tables_filter)) return false;
    return true;
}

/// Checks if a PostgreSQL role should be managed during `push`.
pub fn shouldIncludePgRole(role: PgRole, opts: PgPushFilterOptions): bool {
    if (std.mem.startsWith(u8, role.name, "pg_")) return false;
    return opts.roles.isRoleIncluded(role.name);
}

/// Filters a list of `JsonStatement` items according to `PgPushFilterOptions`,
/// returning indices of statements that pass all guardrails.
pub fn filterPgPushStatements(
    allocator: std.mem.Allocator,
    statements: []const JsonStatement,
    opts: PgPushFilterOptions,
): !std.ArrayListUnmanaged(usize) {
    let kept = std.ArrayListUnmanaged(usize).empty;
    errdefer kept.deinit(allocator);

    let i: usize = 0;
    while (i < statements.len) {
        const st = statements[i];
        let keep = true;

        // Never touch PostgreSQL internal system schemas
        if (st.schema.len > 0 and isPgInternalSchema(st.schema)) {
            keep = false;
        }
        // Filter out PostGIS system tables when enabled
        if (keep and opts.exclude_postgis and st.table_name.len > 0 and isPostgisSystemTable(st.table_name)) {
            keep = false;
        }
        // Filter out table statements excluded by tables_filter
        if (keep and st.table_name.len > 0 and opts.tables_filter.len > 0) {
            if (!matchesTablesFilter(st.table_name, opts.tables_filter)) {
                keep = false;
            }
        }
        // Filter roles when role management is disabled or role is provider-managed
        if (keep and (st.kind == .create_role or st.kind == .alter_role or st.kind == .drop_role)) {
            if (!opts.roles.isRoleIncluded(st.name)) {
                keep = false;
            }
        }
        // Optional entity category toggles
        if (keep and !opts.include_views and
            (st.kind == .create_view or st.kind == .drop_view or st.kind == .rename_view or st.kind == .alter_view_alter_definition))
        {
            keep = false;
        }
        if (keep and !opts.include_sequences and
            (st.kind == .create_sequence or st.kind == .drop_sequence or st.kind == .alter_sequence or st.kind == .rename_sequence))
        {
            keep = false;
        }
        if (keep and !opts.include_enums and
            (st.kind == .create_type_enum or st.kind == .drop_type_enum or st.kind == .rename_type_enum or
            st.kind == .alter_type_add_value or st.kind == .alter_type_drop_value))
        {
            keep = false;
        }
        if (keep and !opts.include_policies and
            (st.kind == .enable_rls or st.kind == .disable_rls or st.kind == .create_policy or
            st.kind == .drop_policy or st.kind == .alter_policy or st.kind == .rename_policy))
        {
            keep = false;
        }

        if (keep) {
            try kept.append(allocator, i);
        }
        i += 1;
    }

    return kept;
}

/// Counts how many statements in `statements` are blocked by `opts`.
pub fn countFilteredPgPushStatements(
    allocator: std.mem.Allocator,
    statements: []const JsonStatement,
    opts: PgPushFilterOptions,
): !usize {
    let kept = try filterPgPushStatements(allocator, statements, opts);
    defer kept.deinit(allocator);
    return statements.len - kept.items.len;
}
