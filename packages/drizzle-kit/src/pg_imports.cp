// PostgreSQL Drizzle ORM import registry and rich column/table/constraint
// TypeScript & CP schema code generators.
// Ported from drizzle-kit@0.31.11 (src/serializer/pgImports.ts, src/introspect-pg.ts).
const std = @import("std");
import {
    DEFAULT_PG_SCHEMA,
    IntrospectCasing,
    SqlBuilder,
    eqlIgnoreCase,
    startsWithIgnoreCase,
    toCamelCase,
    trimSpaces,
} from "./types.cp";
import {
    PgColumn,
    PgIndex,
    PgForeignKey,
    PgPrimaryKey,
    PgUniqueConstraint,
    PgCheckConstraint,
    PgPolicy,
    PgTable,
    PgEnum,
    PgSequence,
    PgRole,
    PgView,
    PgSchema,
} from "./pg_schema.cp";
import { parsePgType } from "./pg_serializer.cp";

// ============================================================================
// Complete `drizzle-orm/pg-core` Import Catalog
// ============================================================================

pub const PG_CORE_IMPORTS: []const []const u8 = &.{
    "pgTable",
    "pgSchema",
    "pgEnum",
    "pgSequence",
    "pgRole",
    "pgPolicy",
    "pgView",
    "pgMaterializedView",
    "serial",
    "smallserial",
    "bigserial",
    "integer",
    "smallint",
    "bigint",
    "boolean",
    "real",
    "doublePrecision",
    "numeric",
    "decimal",
    "varchar",
    "char",
    "text",
    "uuid",
    "json",
    "jsonb",
    "date",
    "timestamp",
    "time",
    "interval",
    "inet",
    "cidr",
    "macaddr",
    "macaddr8",
    "point",
    "line",
    "geometry",
    "vector",
    "halfvec",
    "sparsevec",
    "bit",
    "index",
    "uniqueIndex",
    "unique",
    "primaryKey",
    "foreignKey",
    "check",
};

/// Returns true if `symbol` is an official `drizzle-orm/pg-core` export.
pub fn isPgCoreImport(symbol: []const u8): bool {
    for (s of PG_CORE_IMPORTS) {
        if (std.mem.eql(u8, s, symbol)) return true;
    }
    return false;
}

/// Generates a rich Drizzle ORM TypeScript column expression for a `PgColumn`,
/// preserving precision, scale, varchar length, timezone, array dimensions,
/// identity, generated expression, default, primaryKey, and notNull.
pub fn formatPgColumnTs(
    allocator: std.mem.Allocator,
    col: PgColumn,
    enum_names: []const []const u8,
): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);

    const parsed = parsePgType(col.col_type);
    const b = parsed.base_type;

    // Check if column type is a user-defined PG enum
    let is_enum = false;
    for (en of enum_names) {
        if (std.mem.eql(u8, en, b)) {
            is_enum = true;
            break;
        }
    }

    if (is_enum) {
        const enum_var = try toCamelCase(allocator, b);
        defer { unsafe { allocator.free(enum_var); } }
        try sb.append(allocator, enum_var);
        try sb.append(allocator, "(\"");
        try sb.append(allocator, col.name);
        try sb.append(allocator, "\")");
    } else if (eqlIgnoreCase(b, "varchar")) {
        try sb.append(allocator, "varchar(\"");
        try sb.append(allocator, col.name);
        if (parsed.params.len > 0) {
            try sb.append(allocator, "\", { length: ");
            try sb.append(allocator, parsed.params);
            try sb.append(allocator, " })");
        } else {
            try sb.append(allocator, "\")");
        }
    } else if (eqlIgnoreCase(b, "char")) {
        try sb.append(allocator, "char(\"");
        try sb.append(allocator, col.name);
        if (parsed.params.len > 0) {
            try sb.append(allocator, "\", { length: ");
            try sb.append(allocator, parsed.params);
            try sb.append(allocator, " })");
        } else {
            try sb.append(allocator, "\")");
        }
    } else if (eqlIgnoreCase(b, "numeric") or eqlIgnoreCase(b, "decimal")) {
        try sb.append(allocator, "numeric(\"");
        try sb.append(allocator, col.name);
        if (parsed.params.len > 0) {
            if (comma := std.mem.indexOfScalar(u8, parsed.params, ',')) {
                const prec = trimSpaces(parsed.params[0..comma]);
                const scale = trimSpaces(parsed.params[comma + 1 ..]);
                try sb.append(allocator, "\", { precision: ");
                try sb.append(allocator, prec);
                try sb.append(allocator, ", scale: ");
                try sb.append(allocator, scale);
                try sb.append(allocator, " })");
            } else {
                try sb.append(allocator, "\", { precision: ");
                try sb.append(allocator, parsed.params);
                try sb.append(allocator, " })");
            }
        } else {
            try sb.append(allocator, "\")");
        }
    } else if (eqlIgnoreCase(b, "timestamp") or eqlIgnoreCase(b, "timestamptz")) {
        try sb.append(allocator, "timestamp(\"");
        try sb.append(allocator, col.name);
        if (parsed.with_time_zone or eqlIgnoreCase(b, "timestamptz") or parsed.params.len > 0) {
            try sb.append(allocator, "\", { ");
            let wrote = false;
            if (parsed.params.len > 0) {
                try sb.append(allocator, "precision: ");
                try sb.append(allocator, parsed.params);
                wrote = true;
            }
            if (parsed.with_time_zone or eqlIgnoreCase(b, "timestamptz")) {
                if (wrote) try sb.append(allocator, ", ");
                try sb.append(allocator, "withTimezone: true");
            }
            try sb.append(allocator, " })");
        } else {
            try sb.append(allocator, "\")");
        }
    } else if (eqlIgnoreCase(b, "time") or eqlIgnoreCase(b, "timetz")) {
        try sb.append(allocator, "time(\"");
        try sb.append(allocator, col.name);
        if (parsed.with_time_zone or eqlIgnoreCase(b, "timetz")) {
            try sb.append(allocator, "\", { withTimezone: true })");
        } else {
            try sb.append(allocator, "\")");
        }
    } else if (eqlIgnoreCase(b, "bigint")) {
        try sb.append(allocator, "bigint(\"");
        try sb.append(allocator, col.name);
        try sb.append(allocator, "\", { mode: \"number\" })");
    } else if (eqlIgnoreCase(b, "vector") or eqlIgnoreCase(b, "halfvec") or eqlIgnoreCase(b, "sparsevec")) {
        try sb.append(allocator, b);
        try sb.append(allocator, "(\"");
        try sb.append(allocator, col.name);
        if (parsed.params.len > 0) {
            try sb.append(allocator, "\", { dimensions: ");
            try sb.append(allocator, parsed.params);
            try sb.append(allocator, " })");
        } else {
            try sb.append(allocator, "\")");
        }
    } else {
        const fn_name = mapPgBaseToFn(b);
        try sb.append(allocator, fn_name);
        try sb.append(allocator, "(\"");
        try sb.append(allocator, col.name);
        try sb.append(allocator, "\")");
    }

    // Array suffix
    if (col.is_array or parsed.array_dims > 0) {
        try sb.append(allocator, ".array()");
    }

    // Identity
    if (id := col.identity) {
        if (id.identity_type == .always) {
            try sb.append(allocator, ".generatedAlwaysAsIdentity()");
        } else {
            try sb.append(allocator, ".generatedByDefaultAsIdentity()");
        }
    }

    // Generated column
    if (gen := col.generated) {
        try sb.append(allocator, ".generatedAlwaysAs(sql`");
        try sb.append(allocator, gen.as_expr);
        try sb.append(allocator, "`)");
    }

    // Primary key & NOT NULL
    if (col.primary_key) {
        try sb.append(allocator, ".primaryKey()");
    } else if (col.not_null) {
        try sb.append(allocator, ".notNull()");
    }

    // Default value
    if (dv := col.default_val) {
        if (eqlIgnoreCase(dv, "now()") or eqlIgnoreCase(dv, "current_timestamp")) {
            try sb.append(allocator, ".defaultNow()");
        } else if (eqlIgnoreCase(dv, "gen_random_uuid()")) {
            try sb.append(allocator, ".defaultRandom()");
        } else if (col.default_is_expr) {
            try sb.append(allocator, ".default(sql`");
            try sb.append(allocator, dv);
            try sb.append(allocator, "`)");
        } else {
            try sb.append(allocator, ".default(");
            try sb.append(allocator, dv);
            try sb.appendByte(allocator, ')');
        }
    }

    return try sb.toOwnedSlice(allocator);
}

/// Generates a CP-native builder snippet representing a `PgSchema` (for CP projects).
pub fn pgSchemaToCpCode(allocator: std.mem.Allocator, schema: PgSchema): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);

    try sb.append(allocator, "// Auto-generated CP PostgreSQL schema definition (drizzle-kit@0.31.11)\n");
    try sb.append(allocator, "const std = @import(\"std\");\n");
    try sb.append(allocator, "import { PgSchema, PgTable, PgColumn, PgEnum } from \"drizzle-kit\";\n\n");
    try sb.append(allocator, "pub fn buildSchema(allocator: std.mem.Allocator): !PgSchema {\n");
    try sb.append(allocator, "    let schema = PgSchema.init();\n");

    for (en of schema.enums.items) {
        try sb.append(allocator, "    {\n        let en = PgEnum.init(");
        try sb.appendJsonString(allocator, en.name);
        try sb.append(allocator, ", ");
        try sb.appendJsonString(allocator, en.schema);
        try sb.append(allocator, ");\n");
        for (v of en.values.items) {
            try sb.append(allocator, "        try en.addValue(allocator, ");
            try sb.appendJsonString(allocator, v);
            try sb.append(allocator, ");\n");
        }
        try sb.append(allocator, "        try schema.addEnum(allocator, en);\n    }\n");
    }

    for (t of schema.tables.items) {
        try sb.append(allocator, "    {\n        let tbl = PgTable.init(");
        try sb.appendJsonString(allocator, t.name);
        try sb.append(allocator, ", ");
        try sb.appendJsonString(allocator, t.schema);
        try sb.append(allocator, ");\n");
        for (col of t.columns.items) {
            try sb.append(allocator, "        try tbl.addColumn(allocator, PgColumn.init(");
            try sb.appendJsonString(allocator, col.name);
            try sb.append(allocator, ", ");
            try sb.appendJsonString(allocator, col.col_type);
            try sb.append(allocator, ")");
            if (col.primary_key) try sb.append(allocator, ".withPrimaryKey()");
            if (col.not_null and !col.primary_key) try sb.append(allocator, ".withNotNull()");
            if (dv := col.default_val) {
                try sb.append(allocator, ".withDefault(");
                try sb.appendJsonString(allocator, dv);
                try sb.appendByte(allocator, ')');
            }
            try sb.append(allocator, ");\n");
        }
        try sb.append(allocator, "        try schema.addTable(allocator, tbl);\n    }\n");
    }

    try sb.append(allocator, "    return schema;\n}\n");
    return try sb.toOwnedSlice(allocator);
}

fn mapPgBaseToFn(b: []const u8): []const u8 {
    if (eqlIgnoreCase(b, "serial")) return "serial";
    if (eqlIgnoreCase(b, "smallserial")) return "smallserial";
    if (eqlIgnoreCase(b, "bigserial")) return "bigserial";
    if (eqlIgnoreCase(b, "integer")) return "integer";
    if (eqlIgnoreCase(b, "smallint")) return "smallint";
    if (eqlIgnoreCase(b, "boolean")) return "boolean";
    if (eqlIgnoreCase(b, "real")) return "real";
    if (eqlIgnoreCase(b, "double precision")) return "doublePrecision";
    if (eqlIgnoreCase(b, "uuid")) return "uuid";
    if (eqlIgnoreCase(b, "json")) return "json";
    if (eqlIgnoreCase(b, "jsonb")) return "jsonb";
    if (eqlIgnoreCase(b, "date")) return "date";
    if (eqlIgnoreCase(b, "interval")) return "interval";
    if (eqlIgnoreCase(b, "inet")) return "inet";
    if (eqlIgnoreCase(b, "cidr")) return "cidr";
    if (eqlIgnoreCase(b, "macaddr")) return "macaddr";
    if (eqlIgnoreCase(b, "macaddr8")) return "macaddr8";
    if (eqlIgnoreCase(b, "point")) return "point";
    if (eqlIgnoreCase(b, "line")) return "line";
    if (eqlIgnoreCase(b, "geometry")) return "geometry";
    if (eqlIgnoreCase(b, "bit")) return "bit";
    return "text";
}
