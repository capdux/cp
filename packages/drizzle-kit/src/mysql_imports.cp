// MySQL Drizzle ORM import registry, rich column/table/relations TypeScript codegen,
// and CP schema builder codegen.
// Ported from drizzle-kit@0.31.11 (src/serializer/mysqlImports.ts, src/introspect-mysql.ts).
const std = @import("std");
import {
    IntrospectCasing,
    SqlBuilder,
    eqlIgnoreCase,
    toCamelCase,
    trimSpaces,
} from "./types.cp";
import {
    MysqlColumn,
    MysqlTable,
    MysqlSchema,
} from "./mysql_schema.cp";
import { parseMysqlType } from "./mysql_serializer.cp";

pub const MYSQL_CORE_IMPORTS: []const []const u8 = &.{
    "mysqlTable",
    "mysqlEnum",
    "mysqlView",
    "serial",
    "int",
    "tinyint",
    "smallint",
    "mediumint",
    "bigint",
    "real",
    "decimal",
    "double",
    "float",
    "boolean",
    "varchar",
    "char",
    "text",
    "tinytext",
    "mediumtext",
    "longtext",
    "binary",
    "varbinary",
    "json",
    "date",
    "datetime",
    "time",
    "timestamp",
    "year",
    "index",
    "uniqueIndex",
    "unique",
    "primaryKey",
    "foreignKey",
    "check",
};

pub fn isMysqlCoreImport(symbol: []const u8): bool {
    for (s of MYSQL_CORE_IMPORTS) {
        if (std.mem.eql(u8, s, symbol)) return true;
    }
    return false;
}

/// Formats a rich Drizzle ORM TypeScript column expression for a `MysqlColumn`.
pub fn formatMysqlColumnTs(allocator: std.mem.Allocator, col: MysqlColumn): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);

    const p = parseMysqlType(col.col_type);
    const b = p.base_type;

    if (eqlIgnoreCase(b, "varchar") or eqlIgnoreCase(b, "char")) {
        try sb.append(allocator, if (eqlIgnoreCase(b, "char")) "char(\"" else "varchar(\"");
        try sb.append(allocator, col.name);
        if (p.params.len > 0) {
            try sb.append(allocator, "\", { length: ");
            try sb.append(allocator, p.params);
            try sb.append(allocator, " })");
        } else {
            try sb.append(allocator, "\", { length: 255 })");
        }
    } else if (eqlIgnoreCase(b, "decimal") or eqlIgnoreCase(b, "numeric")) {
        try sb.append(allocator, "decimal(\"");
        try sb.append(allocator, col.name);
        if (comma := std.mem.indexOfScalar(u8, p.params, ',')) {
            try sb.append(allocator, "\", { precision: ");
            try sb.append(allocator, trimSpaces(p.params[0..comma]));
            try sb.append(allocator, ", scale: ");
            try sb.append(allocator, trimSpaces(p.params[comma + 1 ..]));
            try sb.append(allocator, " })");
        } else if (p.params.len > 0) {
            try sb.append(allocator, "\", { precision: ");
            try sb.append(allocator, p.params);
            try sb.append(allocator, " })");
        } else {
            try sb.append(allocator, "\")");
        }
    } else if (eqlIgnoreCase(b, "bigint")) {
        try sb.append(allocator, "bigint(\"");
        try sb.append(allocator, col.name);
        if (p.is_unsigned) {
            try sb.append(allocator, "\", { mode: \"number\", unsigned: true })");
        } else {
            try sb.append(allocator, "\", { mode: \"number\" })");
        }
    } else if (eqlIgnoreCase(b, "int") or eqlIgnoreCase(b, "integer")) {
        try sb.append(allocator, "int(\"");
        try sb.append(allocator, col.name);
        if (p.is_unsigned) {
            try sb.append(allocator, "\", { unsigned: true })");
        } else {
            try sb.append(allocator, "\")");
        }
    } else if (eqlIgnoreCase(b, "enum")) {
        try sb.append(allocator, "mysqlEnum(\"");
        try sb.append(allocator, col.name);
        try sb.append(allocator, "\", [");
        try sb.append(allocator, p.params);
        try sb.append(allocator, "])");
    } else {
        const fn_name = mapMysqlBaseToFn(b);
        try sb.append(allocator, fn_name);
        try sb.append(allocator, "(\"");
        try sb.append(allocator, col.name);
        try sb.append(allocator, "\")");
    }

    if (col.autoincrement) try sb.append(allocator, ".autoincrement()");
    if (col.primary_key) {
        try sb.append(allocator, ".primaryKey()");
    } else if (col.not_null) {
        try sb.append(allocator, ".notNull()");
    }
    if (dv := col.default_val) {
        if (eqlIgnoreCase(dv, "current_timestamp") or eqlIgnoreCase(dv, "now()")) {
            try sb.append(allocator, ".defaultNow()");
        } else {
            try sb.append(allocator, ".default(");
            try sb.append(allocator, dv);
            try sb.appendByte(allocator, ')');
        }
    }
    if (col.on_update) try sb.append(allocator, ".onUpdateNow()");

    return try sb.toOwnedSlice(allocator);
}

/// Generates Drizzle ORM `relations.ts` for a `MysqlSchema`.
pub fn mysqlRelationsToTypeScript(
    allocator: std.mem.Allocator,
    schema: MysqlSchema,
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
    if (!has_fks) return try sb.toOwnedSlice(allocator);

    try sb.append(allocator, "import { ");
    let ti: usize = 0;
    while (ti < schema.tables.items.len) {
        if (ti > 0) try sb.append(allocator, ", ");
        const v = if (casing == .camel) try toCamelCase(allocator, schema.tables.items[ti].name) else try unsafe { allocator.dupe(u8, schema.tables.items[ti].name) };
        defer { unsafe { allocator.free(v); } }
        try sb.append(allocator, v);
        ti += 1;
    }
    try sb.append(allocator, " } from \"./schema\";\n\n");

    for (t of schema.tables.items) {
        if (t.foreign_keys.items.len == 0) continue;
        const tv = if (casing == .camel) try toCamelCase(allocator, t.name) else try unsafe { allocator.dupe(u8, t.name) };
        defer { unsafe { allocator.free(tv); } }
        try sb.append(allocator, "export const ");
        try sb.append(allocator, tv);
        try sb.append(allocator, "Relations = relations(");
        try sb.append(allocator, tv);
        try sb.append(allocator, ", ({ one }) => ({\n");
        for (fk of t.foreign_keys.items) {
            const rv = if (casing == .camel) try toCamelCase(allocator, fk.table_to) else try unsafe { allocator.dupe(u8, fk.table_to) };
            defer { unsafe { allocator.free(rv); } }
            try sb.append(allocator, "\t");
            try sb.append(allocator, rv);
            try sb.append(allocator, ": one(");
            try sb.append(allocator, rv);
            try sb.append(allocator, ", { fields: [");
            let ci: usize = 0;
            while (ci < fk.columns_from.items.len) {
                if (ci > 0) try sb.append(allocator, ", ");
                const cf = if (casing == .camel) try toCamelCase(allocator, fk.columns_from.items[ci]) else try unsafe { allocator.dupe(u8, fk.columns_from.items[ci]) };
                defer { unsafe { allocator.free(cf); } }
                try sb.append(allocator, tv);
                try sb.appendByte(allocator, '.');
                try sb.append(allocator, cf);
                ci += 1;
            }
            try sb.append(allocator, "], references: [");
            let ri: usize = 0;
            while (ri < fk.columns_to.items.len) {
                if (ri > 0) try sb.append(allocator, ", ");
                const ct = if (casing == .camel) try toCamelCase(allocator, fk.columns_to.items[ri]) else try unsafe { allocator.dupe(u8, fk.columns_to.items[ri]) };
                defer { unsafe { allocator.free(ct); } }
                try sb.append(allocator, rv);
                try sb.appendByte(allocator, '.');
                try sb.append(allocator, ct);
                ri += 1;
            }
            try sb.append(allocator, "] }),\n");
        }
        try sb.append(allocator, "}));\n\n");
    }

    return try sb.toOwnedSlice(allocator);
}

/// Generates a CP-native builder snippet representing a `MysqlSchema`.
pub fn mysqlSchemaToCpCode(allocator: std.mem.Allocator, schema: MysqlSchema): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, "// Auto-generated CP MySQL schema definition (drizzle-kit@0.31.11)\n");
    try sb.append(allocator, "const std = @import(\"std\");\n");
    try sb.append(allocator, "import { MysqlSchema, MysqlTable, MysqlColumn } from \"drizzle-kit\";\n\n");
    try sb.append(allocator, "pub fn buildMysqlSchema(allocator: std.mem.Allocator): !MysqlSchema {\n");
    try sb.append(allocator, "    let schema = MysqlSchema.init();\n");
    for (t of schema.tables.items) {
        try sb.append(allocator, "    {\n        let tbl = MysqlTable.init(");
        try sb.appendJsonString(allocator, t.name);
        try sb.append(allocator, ");\n");
        for (col of t.columns.items) {
            try sb.append(allocator, "        try tbl.addColumn(allocator, MysqlColumn.init(");
            try sb.appendJsonString(allocator, col.name);
            try sb.append(allocator, ", ");
            try sb.appendJsonString(allocator, col.col_type);
            try sb.append(allocator, ")");
            if (col.primary_key) try sb.append(allocator, ".withPrimaryKey()");
            if (col.autoincrement) try sb.append(allocator, ".withAutoIncrement()");
            if (col.not_null and !col.primary_key) try sb.append(allocator, ".withNotNull()");
            try sb.append(allocator, ");\n");
        }
        try sb.append(allocator, "        try schema.addTable(allocator, tbl);\n    }\n");
    }
    try sb.append(allocator, "    return schema;\n}\n");
    return try sb.toOwnedSlice(allocator);
}

fn mapMysqlBaseToFn(b: []const u8): []const u8 {
    if (eqlIgnoreCase(b, "serial")) return "serial";
    if (eqlIgnoreCase(b, "smallint")) return "smallint";
    if (eqlIgnoreCase(b, "mediumint")) return "mediumint";
    if (eqlIgnoreCase(b, "tinyint")) return "tinyint";
    if (eqlIgnoreCase(b, "boolean") or eqlIgnoreCase(b, "bool")) return "boolean";
    if (eqlIgnoreCase(b, "float")) return "float";
    if (eqlIgnoreCase(b, "double")) return "double";
    if (eqlIgnoreCase(b, "tinytext")) return "tinytext";
    if (eqlIgnoreCase(b, "mediumtext")) return "mediumtext";
    if (eqlIgnoreCase(b, "longtext")) return "longtext";
    if (eqlIgnoreCase(b, "json")) return "json";
    if (eqlIgnoreCase(b, "datetime")) return "datetime";
    if (eqlIgnoreCase(b, "timestamp")) return "timestamp";
    if (eqlIgnoreCase(b, "date")) return "date";
    if (eqlIgnoreCase(b, "time")) return "time";
    if (eqlIgnoreCase(b, "year")) return "year";
    if (eqlIgnoreCase(b, "binary")) return "binary";
    if (eqlIgnoreCase(b, "varbinary")) return "varbinary";
    return "text";
}
