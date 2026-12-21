// PostgreSQL database metadata introspection queries, row-to-snapshot builder,
// and Drizzle ORM TypeScript / CP schema & relations code generator.
// Ported from drizzle-kit@0.31.11 (src/introspect-pg.ts, src/cli/commands/pgIntrospect.ts).
const std = @import("std");
import {
    DEFAULT_PG_SCHEMA,
    IntrospectCasing,
    SqlBuilder,
    eqlIgnoreCase,
    startsWithIgnoreCase,
    toCamelCase,
    isValidJsIdentifier,
    trimSpaces,
} from "./types.cp";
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
    PgSequence,
    PgRole,
    PgView,
    PgSchema,
} from "./pg_schema.cp";
import { parsePgType, normalizePgType } from "./pg_serializer.cp";

// ============================================================================
// PostgreSQL Introspection SQL Queries (pg_catalog / information_schema)
// ============================================================================

pub fn buildPgTablesQuery(allocator: std.mem.Allocator, schemas: []const []const u8): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, "SELECT table_schema, table_name FROM information_schema.tables WHERE table_type = 'BASE TABLE' AND table_schema IN (");
    try appendSqlStringList(allocator, &sb, if (schemas.len == 0) &.{DEFAULT_PG_SCHEMA} else schemas);
    try sb.append(allocator, ") ORDER BY table_schema, table_name;");
    return try sb.toOwnedSlice(allocator);
}

pub fn buildPgColumnsQuery(allocator: std.mem.Allocator, schemas: []const []const u8): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, "SELECT table_schema, table_name, column_name, data_type, udt_name, is_nullable, column_default, character_maximum_length, numeric_precision, numeric_scale, is_identity, identity_generation FROM information_schema.columns WHERE table_schema IN (");
    try appendSqlStringList(allocator, &sb, if (schemas.len == 0) &.{DEFAULT_PG_SCHEMA} else schemas);
    try sb.append(allocator, ") ORDER BY table_schema, table_name, ordinal_position;");
    return try sb.toOwnedSlice(allocator);
}

pub fn buildPgIndexesQuery(allocator: std.mem.Allocator, schemas: []const []const u8): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, "SELECT schemaname, tablename, indexname, indexdef FROM pg_indexes WHERE schemaname IN (");
    try appendSqlStringList(allocator, &sb, if (schemas.len == 0) &.{DEFAULT_PG_SCHEMA} else schemas);
    try sb.append(allocator, ") ORDER BY schemaname, tablename, indexname;");
    return try sb.toOwnedSlice(allocator);
}

pub fn buildPgForeignKeysQuery(allocator: std.mem.Allocator, schemas: []const []const u8): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, "SELECT tc.constraint_name, tc.table_schema, tc.table_name, kcu.column_name, ccu.table_schema AS foreign_table_schema, ccu.table_name AS foreign_table_name, ccu.column_name AS foreign_column_name, rc.update_rule, rc.delete_rule FROM information_schema.table_constraints AS tc JOIN information_schema.key_column_usage AS kcu ON tc.constraint_name = kcu.constraint_name AND tc.table_schema = kcu.table_schema JOIN information_schema.constraint_column_usage AS ccu ON ccu.constraint_name = tc.constraint_name JOIN information_schema.referential_constraints AS rc ON rc.constraint_name = tc.constraint_name WHERE tc.constraint_type = 'FOREIGN KEY' AND tc.table_schema IN (");
    try appendSqlStringList(allocator, &sb, if (schemas.len == 0) &.{DEFAULT_PG_SCHEMA} else schemas);
    try sb.append(allocator, ") ORDER BY tc.table_schema, tc.table_name, tc.constraint_name;");
    return try sb.toOwnedSlice(allocator);
}

pub fn buildPgEnumsQuery(allocator: std.mem.Allocator, schemas: []const []const u8): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, "SELECT n.nspname AS enum_schema, t.typname AS enum_name, e.enumlabel AS enum_value FROM pg_type t JOIN pg_enum e ON t.oid = e.enumtypid JOIN pg_catalog.pg_namespace n ON n.oid = t.typnamespace WHERE n.nspname IN (");
    try appendSqlStringList(allocator, &sb, if (schemas.len == 0) &.{DEFAULT_PG_SCHEMA} else schemas);
    try sb.append(allocator, ") ORDER BY n.nspname, t.typname, e.enumsortorder;");
    return try sb.toOwnedSlice(allocator);
}

pub fn buildPgSequencesQuery(allocator: std.mem.Allocator, schemas: []const []const u8): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, "SELECT schemaname, sequencename, start_value, min_value, max_value, increment_by, cache_size, cycle FROM pg_sequences WHERE schemaname IN (");
    try appendSqlStringList(allocator, &sb, if (schemas.len == 0) &.{DEFAULT_PG_SCHEMA} else schemas);
    try sb.append(allocator, ") ORDER BY schemaname, sequencename;");
    return try sb.toOwnedSlice(allocator);
}

pub fn buildPgViewsQuery(allocator: std.mem.Allocator, schemas: []const []const u8): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, "SELECT schemaname, viewname, definition FROM pg_views WHERE schemaname IN (");
    try appendSqlStringList(allocator, &sb, if (schemas.len == 0) &.{DEFAULT_PG_SCHEMA} else schemas);
    try sb.append(allocator, ") ORDER BY schemaname, viewname;");
    return try sb.toOwnedSlice(allocator);
}

pub fn buildPgPoliciesQuery(allocator: std.mem.Allocator, schemas: []const []const u8): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, "SELECT schemaname, tablename, policyname, permissive, roles, cmd, qual, with_check FROM pg_policies WHERE schemaname IN (");
    try appendSqlStringList(allocator, &sb, if (schemas.len == 0) &.{DEFAULT_PG_SCHEMA} else schemas);
    try sb.append(allocator, ") ORDER BY schemaname, tablename, policyname;");
    return try sb.toOwnedSlice(allocator);
}

// ============================================================================
// Introspection Row Models & Snapshot Builder
// ============================================================================

pub struct PgIntrospectColumnRow {
    pub schema: []const u8 = DEFAULT_PG_SCHEMA,
    pub table: []const u8 = "",
    pub column: []const u8 = "",
    pub data_type: []const u8 = "text",
    pub is_nullable: bool = true,
    pub is_primary_key: bool = false,
    pub default_val: ([]const u8)? = null,
}

pub struct PgIntrospectEnumRow {
    pub schema: []const u8 = DEFAULT_PG_SCHEMA,
    pub name: []const u8 = "",
    pub value: []const u8 = "",
}

pub struct PgIntrospectFkRow {
    pub name: []const u8 = "",
    pub schema_from: []const u8 = DEFAULT_PG_SCHEMA,
    pub table_from: []const u8 = "",
    pub col_from: []const u8 = "",
    pub schema_to: []const u8 = DEFAULT_PG_SCHEMA,
    pub table_to: []const u8 = "",
    pub col_to: []const u8 = "",
    pub on_delete: ([]const u8)? = null,
    pub on_update: ([]const u8)? = null,
}

/// Builds a `PgSchema` snapshot from introspected database metadata rows.
pub fn buildPgSchemaFromRows(
    allocator: std.mem.Allocator,
    col_rows: []const PgIntrospectColumnRow,
    enum_rows: []const PgIntrospectEnumRow,
    fk_rows: []const PgIntrospectFkRow,
): !PgSchema {
    let schema = PgSchema.init();
    errdefer schema.deinit(allocator);

    // Group enums
    for (er of enum_rows) {
        let found = false;
        for (*en of schema.enums.items) {
            if (std.mem.eql(u8, en.schema, er.schema) and std.mem.eql(u8, en.name, er.name)) {
                try en.addValue(allocator, er.value);
                found = true;
                break;
            }
        }
        if (!found) {
            let en = PgEnum.init(er.name, er.schema);
            try en.addValue(allocator, er.value);
            try schema.addEnum(allocator, en);
        }
    }

    // Group columns into tables
    for (cr of col_rows) {
        if (!std.mem.eql(u8, cr.schema, DEFAULT_PG_SCHEMA)) {
            try schema.addSchema(allocator, cr.schema);
        }
        let col = PgColumn.init(cr.column, try normalizePgType(allocator, cr.data_type));
        col.primary_key = cr.is_primary_key;
        col.not_null = !cr.is_nullable or cr.is_primary_key;
        col.default_val = cr.default_val;

        let found = false;
        for (*t of schema.tables.items) {
            if (std.mem.eql(u8, t.schema, cr.schema) and std.mem.eql(u8, t.name, cr.table)) {
                try t.addColumn(allocator, col);
                found = true;
                break;
            }
        }
        if (!found) {
            let t = PgTable.init(cr.table, cr.schema);
            try t.addColumn(allocator, col);
            try schema.addTable(allocator, t);
        }
    }

    // Attach foreign keys to tables
    for (fr of fk_rows) {
        for (*t of schema.tables.items) {
            if (std.mem.eql(u8, t.schema, fr.schema_from) and std.mem.eql(u8, t.name, fr.table_from)) {
                let fk = PgForeignKey.init(fr.name, fr.table_from, fr.table_to);
                fk.schema_from = fr.schema_from;
                fk.schema_to = fr.schema_to;
                fk.on_delete = fr.on_delete;
                fk.on_update = fr.on_update;
                try fk.addMapping(allocator, fr.col_from, fr.col_to);
                try t.addForeignKey(allocator, fk);
                break;
            }
        }
    }

    return schema;
}

// ============================================================================
// Drizzle ORM TypeScript Code Generator (schema.ts & relations.ts)
// ============================================================================

/// Maps a normalized PostgreSQL column type to its `drizzle-orm/pg-core` builder function name.
pub fn pgTypeToDrizzleBuilder(col_type: []const u8): []const u8 {
    const p = parsePgType(col_type);
    const b = p.base_type;
    if (eqlIgnoreCase(b, "serial")) return "serial";
    if (eqlIgnoreCase(b, "bigserial")) return "bigserial";
    if (eqlIgnoreCase(b, "smallserial")) return "smallserial";
    if (eqlIgnoreCase(b, "integer")) return "integer";
    if (eqlIgnoreCase(b, "smallint")) return "smallint";
    if (eqlIgnoreCase(b, "bigint")) return "bigint";
    if (eqlIgnoreCase(b, "boolean")) return "boolean";
    if (eqlIgnoreCase(b, "real")) return "real";
    if (eqlIgnoreCase(b, "double precision")) return "doublePrecision";
    if (eqlIgnoreCase(b, "numeric")) return "numeric";
    if (eqlIgnoreCase(b, "varchar")) return "varchar";
    if (eqlIgnoreCase(b, "char")) return "char";
    if (eqlIgnoreCase(b, "text")) return "text";
    if (eqlIgnoreCase(b, "uuid")) return "uuid";
    if (eqlIgnoreCase(b, "json")) return "json";
    if (eqlIgnoreCase(b, "jsonb")) return "jsonb";
    if (eqlIgnoreCase(b, "date")) return "date";
    if (eqlIgnoreCase(b, "timestamp")) return "timestamp";
    if (eqlIgnoreCase(b, "time")) return "time";
    if (eqlIgnoreCase(b, "interval")) return "interval";
    if (eqlIgnoreCase(b, "inet")) return "inet";
    if (eqlIgnoreCase(b, "cidr")) return "cidr";
    if (eqlIgnoreCase(b, "macaddr")) return "macaddr";
    if (eqlIgnoreCase(b, "macaddr8")) return "macaddr8";
    if (eqlIgnoreCase(b, "point")) return "point";
    if (eqlIgnoreCase(b, "line")) return "line";
    if (eqlIgnoreCase(b, "geometry")) return "geometry";
    if (eqlIgnoreCase(b, "vector")) return "vector";
    if (eqlIgnoreCase(b, "halfvec")) return "halfvec";
    if (eqlIgnoreCase(b, "bit")) return "bit";
    return "text";
}

/// Generates a Drizzle ORM TypeScript `schema.ts` file from a `PgSchema` snapshot.
pub fn pgSchemaToTypeScript(
    allocator: std.mem.Allocator,
    schema: PgSchema,
    casing: IntrospectCasing,
): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);

    // Collect needed imports from drizzle-orm/pg-core
    let imports = std.ArrayListUnmanaged([]const u8).empty;
    defer imports.deinit(allocator);
    try addUniqueStr(allocator, &imports, "pgTable");
    if (schema.enums.items.len > 0) try addUniqueStr(allocator, &imports, "pgEnum");
    if (schema.sequences.items.len > 0) try addUniqueStr(allocator, &imports, "pgSequence");
    if (schema.views.items.len > 0) try addUniqueStr(allocator, &imports, "pgView");
    for (t of schema.tables.items) {
        for (col of t.columns.items) {
            try addUniqueStr(allocator, &imports, pgTypeToDrizzleBuilder(col.col_type));
        }
        if (t.indexes.items.len > 0) try addUniqueStr(allocator, &imports, "index");
        if (t.unique_constraints.items.len > 0) try addUniqueStr(allocator, &imports, "unique");
        if (t.foreign_keys.items.len > 0) try addUniqueStr(allocator, &imports, "foreignKey");
        if (t.policies.items.len > 0) try addUniqueStr(allocator, &imports, "pgPolicy");
    }

    try sb.append(allocator, "import { ");
    let ii: usize = 0;
    while (ii < imports.items.len) {
        if (ii > 0) try sb.append(allocator, ", ");
        try sb.append(allocator, imports.items[ii]);
        ii += 1;
    }
    try sb.append(allocator, " } from \"drizzle-orm/pg-core\";\n");
    try sb.append(allocator, "import { sql } from \"drizzle-orm\";\n\n");

    // Emit enums
    for (en of schema.enums.items) {
        const var_name = try formatJsName(allocator, en.name, casing);
        defer { unsafe { allocator.free(var_name); } }
        try sb.append(allocator, "export const ");
        try sb.append(allocator, var_name);
        try sb.append(allocator, " = pgEnum(\"");
        try sb.append(allocator, en.name);
        try sb.append(allocator, "\", [");
        let vi: usize = 0;
        while (vi < en.values.items.len) {
            if (vi > 0) try sb.append(allocator, ", ");
            try sb.appendJsonString(allocator, en.values.items[vi]);
            vi += 1;
        }
        try sb.append(allocator, "]);\n\n");
    }

    // Emit sequences
    for (seq of schema.sequences.items) {
        const var_name = try formatJsName(allocator, seq.name, casing);
        defer { unsafe { allocator.free(var_name); } }
        try sb.append(allocator, "export const ");
        try sb.append(allocator, var_name);
        try sb.append(allocator, " = pgSequence(\"");
        try sb.append(allocator, seq.name);
        try sb.append(allocator, "\", { startWith: \"");
        try sb.append(allocator, seq.start_with);
        try sb.append(allocator, "\", increment: \"");
        try sb.append(allocator, seq.increment);
        try sb.append(allocator, "\" });\n\n");
    }

    // Emit tables
    for (t of schema.tables.items) {
        const t_var = try formatJsName(allocator, t.name, casing);
        defer { unsafe { allocator.free(t_var); } }
        try sb.append(allocator, "export const ");
        try sb.append(allocator, t_var);
        try sb.append(allocator, " = pgTable(\"");
        try sb.append(allocator, t.name);
        try sb.append(allocator, "\", {\n");
        for (col of t.columns.items) {
            const c_var = try formatJsName(allocator, col.name, casing);
            defer { unsafe { allocator.free(c_var); } }
            const builder = pgTypeToDrizzleBuilder(col.col_type);
            try sb.append(allocator, "\t");
            try sb.append(allocator, c_var);
            try sb.append(allocator, ": ");
            try sb.append(allocator, builder);
            try sb.append(allocator, "(\"");
            try sb.append(allocator, col.name);
            try sb.append(allocator, "\")");
            if (col.primary_key) try sb.append(allocator, ".primaryKey()");
            if (col.not_null and !col.primary_key) try sb.append(allocator, ".notNull()");
            if (dv := col.default_val) {
                if (eqlIgnoreCase(dv, "now()")) {
                    try sb.append(allocator, ".defaultNow()");
                } else {
                    try sb.append(allocator, ".default(");
                    try sb.append(allocator, dv);
                    try sb.appendByte(allocator, ')');
                }
            }
            try sb.append(allocator, ",\n");
        }
        try sb.append(allocator, "});\n\n");
    }

    // Emit views
    for (v of schema.views.items) {
        const v_var = try formatJsName(allocator, v.name, casing);
        defer { unsafe { allocator.free(v_var); } }
        try sb.append(allocator, "export const ");
        try sb.append(allocator, v_var);
        try sb.append(allocator, " = pgView(\"");
        try sb.append(allocator, v.name);
        try sb.append(allocator, "\").as(sql`");
        try sb.append(allocator, v.definition);
        try sb.append(allocator, "`);\n\n");
    }

    return try sb.toOwnedSlice(allocator);
}

/// Generates Drizzle ORM `relations.ts` from foreign keys in a `PgSchema`.
pub fn pgRelationsToTypeScript(
    allocator: std.mem.Allocator,
    schema: PgSchema,
    casing: IntrospectCasing,
): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, "import { relations } from \"drizzle-orm/relations\";\n");

    let has_fks = false;
    for (t of schema.tables.items) {
        if (t.foreign_keys.items.len > 0) {
            has_fks = true;
            break;
        }
    }
    if (!has_fks) {
        return try sb.toOwnedSlice(allocator);
    }

    try sb.append(allocator, "import { ");
    let ti: usize = 0;
    while (ti < schema.tables.items.len) {
        if (ti > 0) try sb.append(allocator, ", ");
        const t_var = try formatJsName(allocator, schema.tables.items[ti].name, casing);
        defer { unsafe { allocator.free(t_var); } }
        try sb.append(allocator, t_var);
        ti += 1;
    }
    try sb.append(allocator, " } from \"./schema\";\n\n");

    for (t of schema.tables.items) {
        if (t.foreign_keys.items.len == 0) continue;
        const t_var = try formatJsName(allocator, t.name, casing);
        defer { unsafe { allocator.free(t_var); } }
        try sb.append(allocator, "export const ");
        try sb.append(allocator, t_var);
        try sb.append(allocator, "Relations = relations(");
        try sb.append(allocator, t_var);
        try sb.append(allocator, ", ({ one }) => ({\n");
        for (fk of t.foreign_keys.items) {
            const ref_var = try formatJsName(allocator, fk.table_to, casing);
            defer { unsafe { allocator.free(ref_var); } }
            try sb.append(allocator, "\t");
            try sb.append(allocator, ref_var);
            try sb.append(allocator, ": one(");
            try sb.append(allocator, ref_var);
            try sb.append(allocator, ", {\n\t\tfields: [");
            let ci: usize = 0;
            while (ci < fk.columns_from.items.len) {
                if (ci > 0) try sb.append(allocator, ", ");
                const cf_var = try formatJsName(allocator, fk.columns_from.items[ci], casing);
                defer { unsafe { allocator.free(cf_var); } }
                try sb.append(allocator, t_var);
                try sb.appendByte(allocator, '.');
                try sb.append(allocator, cf_var);
                ci += 1;
            }
            try sb.append(allocator, "],\n\t\treferences: [");
            let ri: usize = 0;
            while (ri < fk.columns_to.items.len) {
                if (ri > 0) try sb.append(allocator, ", ");
                const ct_var = try formatJsName(allocator, fk.columns_to.items[ri], casing);
                defer { unsafe { allocator.free(ct_var); } }
                try sb.append(allocator, ref_var);
                try sb.appendByte(allocator, '.');
                try sb.append(allocator, ct_var);
                ri += 1;
            }
            try sb.append(allocator, "]\n\t}),\n");
        }
        try sb.append(allocator, "}));\n\n");
    }

    return try sb.toOwnedSlice(allocator);
}

fn formatJsName(allocator: std.mem.Allocator, raw: []const u8, casing: IntrospectCasing): ![]u8 {
    if (casing == .camel) {
        return try toCamelCase(allocator, raw);
    }
    return try unsafe { allocator.dupe(u8, raw) };
}

fn addUniqueStr(allocator: std.mem.Allocator, list: *std.ArrayListUnmanaged([]const u8), val: []const u8): !void {
    for (item of list.items) {
        if (std.mem.eql(u8, item, val)) return;
    }
    try list.append(allocator, val);
}

fn appendSqlStringList(allocator: std.mem.Allocator, sb: *SqlBuilder, items: []const []const u8): !void {
    let i: usize = 0;
    while (i < items.len) {
        if (i > 0) try sb.append(allocator, ", ");
        try sb.appendSqlString(allocator, items[i]);
        i += 1;
    }
}
