// MySQL schema serialization, type normalization, default value formatting,
// constraint naming, schema squashing, and validation.
// Ported from drizzle-kit@0.31.11 (src/serializer/mysqlSerializer.ts).
const std = @import("std");
import {
    CasingType,
    SqlBuilder,
    Diagnostic,
    applyCasing,
    trimSpaces,
    eqlIgnoreCase,
    startsWithIgnoreCase,
    endsWithIgnoreCase,
    containsIgnoreCase,
    matchesTablesFilter,
} from "./types.cp";
import {
    MysqlColumn,
    MysqlIndex,
    MysqlForeignKey,
    MysqlPrimaryKey,
    MysqlUniqueConstraint,
    MysqlCheckConstraint,
    MysqlView,
    MysqlTable,
    MysqlSchema,
} from "./mysql_schema.cp";

pub enum MysqlTypeCategory {
    integer,
    floating,
    decimal,
    boolean,
    string,
    binary,
    temporal,
    json,
    enum_or_set,
    spatial,
    other,
}

pub struct ParsedMysqlType {
    pub base_type: []const u8 = "",
    pub params: []const u8 = "",
    pub is_unsigned: bool = false,
    pub is_zerofill: bool = false,
}

/// Parses a MySQL column type string into base type, params, unsigned, and zerofill flags.
pub fn parseMysqlType(raw: []const u8): ParsedMysqlType {
    let s = trimSpaces(raw);
    let is_zerofill = false;
    let is_unsigned = false;
    if (endsWithIgnoreCase(s, " zerofill")) {
        is_zerofill = true;
        s = trimSpaces(s[0 .. s.len - " zerofill".len]);
    }
    if (endsWithIgnoreCase(s, " unsigned")) {
        is_unsigned = true;
        s = trimSpaces(s[0 .. s.len - " unsigned".len]);
    }
    if (lp := std.mem.indexOfScalar(u8, s, '(')) {
        if (rp := std.mem.lastIndexOfScalar(u8, s, ')')) {
            if (rp > lp) {
                return ParsedMysqlType{
                    .base_type = trimSpaces(s[0..lp]),
                    .params = trimSpaces(s[lp + 1 .. rp]),
                    .is_unsigned = is_unsigned,
                    .is_zerofill = is_zerofill,
                };
            }
        }
    }
    return ParsedMysqlType{
        .base_type = s,
        .params = "",
        .is_unsigned = is_unsigned,
        .is_zerofill = is_zerofill,
    };
}

/// Normalizes MySQL type aliases (e.g. `integer` -> `int`, `tinyint(1)` -> `boolean`,
/// strips MySQL 8 deprecated integer display widths like `int(11)` -> `int`).
pub fn normalizeMysqlType(allocator: std.mem.Allocator, raw: []const u8): ![]u8 {
    const p = parseMysqlType(raw);
    const b = p.base_type;
    let canonical: []const u8 = b;
    let keep_params = p.params.len > 0;

    if (eqlIgnoreCase(b, "integer") or eqlIgnoreCase(b, "int")) {
        canonical = "int";
        keep_params = false;
    } else if (eqlIgnoreCase(b, "bigint")) {
        canonical = "bigint";
        keep_params = false;
    } else if (eqlIgnoreCase(b, "smallint")) {
        canonical = "smallint";
        keep_params = false;
    } else if (eqlIgnoreCase(b, "mediumint")) {
        canonical = "mediumint";
        keep_params = false;
    } else if (eqlIgnoreCase(b, "tinyint")) {
        if (std.mem.eql(u8, p.params, "1") and !p.is_unsigned) {
            return try unsafe { allocator.dupe(u8, "boolean") };
        }
        canonical = "tinyint";
        keep_params = false;
    } else if (eqlIgnoreCase(b, "bool") or eqlIgnoreCase(b, "boolean")) {
        return try unsafe { allocator.dupe(u8, "boolean") };
    } else if (eqlIgnoreCase(b, "dec") or eqlIgnoreCase(b, "numeric") or eqlIgnoreCase(b, "decimal")) {
        canonical = "decimal";
    } else if (eqlIgnoreCase(b, "float")) {
        canonical = "float";
    } else if (eqlIgnoreCase(b, "double precision") or eqlIgnoreCase(b, "double") or eqlIgnoreCase(b, "real")) {
        canonical = "double";
    } else if (eqlIgnoreCase(b, "varchar") or eqlIgnoreCase(b, "character varying")) {
        canonical = "varchar";
    } else if (eqlIgnoreCase(b, "char") or eqlIgnoreCase(b, "character")) {
        canonical = "char";
    } else if (eqlIgnoreCase(b, "text")) {
        canonical = "text";
        keep_params = false;
    } else if (eqlIgnoreCase(b, "tinytext")) {
        canonical = "tinytext";
        keep_params = false;
    } else if (eqlIgnoreCase(b, "mediumtext")) {
        canonical = "mediumtext";
        keep_params = false;
    } else if (eqlIgnoreCase(b, "longtext")) {
        canonical = "longtext";
        keep_params = false;
    } else if (eqlIgnoreCase(b, "binary")) {
        canonical = "binary";
    } else if (eqlIgnoreCase(b, "varbinary")) {
        canonical = "varbinary";
    } else if (eqlIgnoreCase(b, "blob")) {
        canonical = "blob";
        keep_params = false;
    } else if (eqlIgnoreCase(b, "json")) {
        canonical = "json";
        keep_params = false;
    } else if (eqlIgnoreCase(b, "datetime")) {
        canonical = "datetime";
    } else if (eqlIgnoreCase(b, "timestamp")) {
        canonical = "timestamp";
    } else if (eqlIgnoreCase(b, "date")) {
        canonical = "date";
        keep_params = false;
    } else if (eqlIgnoreCase(b, "time")) {
        canonical = "time";
    } else if (eqlIgnoreCase(b, "year")) {
        canonical = "year";
        keep_params = false;
    } else if (eqlIgnoreCase(b, "serial")) {
        return try unsafe { allocator.dupe(u8, "serial") };
    }

    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, canonical);
    if (keep_params) {
        try sb.appendByte(allocator, '(');
        try sb.append(allocator, p.params);
        try sb.appendByte(allocator, ')');
    }
    if (p.is_unsigned) {
        try sb.append(allocator, " unsigned");
    }
    if (p.is_zerofill) {
        try sb.append(allocator, " zerofill");
    }
    return try sb.toOwnedSlice(allocator);
}

/// Classifies a MySQL type into its semantic category.
pub fn classifyMysqlType(raw: []const u8): MysqlTypeCategory {
    const p = parseMysqlType(raw);
    const b = p.base_type;
    if (eqlIgnoreCase(b, "int") or eqlIgnoreCase(b, "integer") or eqlIgnoreCase(b, "bigint") or
        eqlIgnoreCase(b, "smallint") or eqlIgnoreCase(b, "mediumint") or eqlIgnoreCase(b, "tinyint") or
        eqlIgnoreCase(b, "serial"))
    {
        if (eqlIgnoreCase(b, "tinyint") and std.mem.eql(u8, p.params, "1")) return .boolean;
        return .integer;
    }
    if (eqlIgnoreCase(b, "boolean") or eqlIgnoreCase(b, "bool")) return .boolean;
    if (eqlIgnoreCase(b, "float") or eqlIgnoreCase(b, "double") or eqlIgnoreCase(b, "real")) return .floating;
    if (eqlIgnoreCase(b, "decimal") or eqlIgnoreCase(b, "numeric")) return .decimal;
    if (eqlIgnoreCase(b, "varchar") or eqlIgnoreCase(b, "char") or eqlIgnoreCase(b, "text") or
        eqlIgnoreCase(b, "tinytext") or eqlIgnoreCase(b, "mediumtext") or eqlIgnoreCase(b, "longtext"))
    {
        return .string;
    }
    if (eqlIgnoreCase(b, "binary") or eqlIgnoreCase(b, "varbinary") or eqlIgnoreCase(b, "blob") or
        eqlIgnoreCase(b, "tinyblob") or eqlIgnoreCase(b, "mediumblob") or eqlIgnoreCase(b, "longblob"))
    {
        return .binary;
    }
    if (eqlIgnoreCase(b, "date") or eqlIgnoreCase(b, "datetime") or eqlIgnoreCase(b, "timestamp") or
        eqlIgnoreCase(b, "time") or eqlIgnoreCase(b, "year"))
    {
        return .temporal;
    }
    if (eqlIgnoreCase(b, "json")) return .json;
    if (eqlIgnoreCase(b, "enum") or eqlIgnoreCase(b, "set")) return .enum_or_set;
    if (eqlIgnoreCase(b, "point") or eqlIgnoreCase(b, "geometry") or eqlIgnoreCase(b, "polygon")) return .spatial;
    return .other;
}

/// Formats a MySQL default value for SQL DDL emission.
pub fn formatMysqlDefaultValue(allocator: std.mem.Allocator, col: MysqlColumn): ![]u8 {
    const raw = col.default_val orelse return try unsafe { allocator.dupe(u8, "") };
    const t = trimSpaces(raw);
    if (t.len == 0) return try unsafe { allocator.dupe(u8, "''") };

    if (t[0] == '\'' or t[0] == '(' or
        eqlIgnoreCase(t, "null") or
        eqlIgnoreCase(t, "true") or
        eqlIgnoreCase(t, "false") or
        startsWithIgnoreCase(t, "current_timestamp") or
        eqlIgnoreCase(t, "now()"))
    {
        return try unsafe { allocator.dupe(u8, t) };
    }

    const cat = classifyMysqlType(col.col_type);
    if (cat == .integer or cat == .floating or cat == .decimal) {
        return try unsafe { allocator.dupe(u8, t) };
    }

    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.appendSqlString(allocator, t);
    return try sb.toOwnedSlice(allocator);
}

/// Generates MySQL default unique constraint name: `{table}_{cols}_unique`.
pub fn mysqlUniqueName(allocator: std.mem.Allocator, table: []const u8, cols: []const []const u8): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, table);
    for (c of cols) {
        try sb.appendByte(allocator, '_');
        try sb.append(allocator, c);
    }
    try sb.append(allocator, "_unique");
    return try sb.toOwnedSlice(allocator);
}

/// Generates MySQL default foreign key name: `{table}_{cols}_{refTable}_{refCols}_fk`.
pub fn mysqlFkName(
    allocator: std.mem.Allocator,
    table_from: []const u8,
    cols_from: []const []const u8,
    table_to: []const u8,
    cols_to: []const []const u8,
): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, table_from);
    for (c of cols_from) {
        try sb.appendByte(allocator, '_');
        try sb.append(allocator, c);
    }
    try sb.appendByte(allocator, '_');
    try sb.append(allocator, table_to);
    for (c of cols_to) {
        try sb.appendByte(allocator, '_');
        try sb.append(allocator, c);
    }
    try sb.append(allocator, "_fk");
    return try sb.toOwnedSlice(allocator);
}

/// Squashes a `MysqlIndex` into a canonical comparison string.
pub fn squashMysqlIndex(allocator: std.mem.Allocator, idx: MysqlIndex): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, idx.name);
    try sb.appendByte(allocator, ';');
    let i: usize = 0;
    while (i < idx.columns.items.len) {
        if (i > 0) try sb.appendByte(allocator, ',');
        try sb.append(allocator, idx.columns.items[i]);
        i += 1;
    }
    try sb.appendByte(allocator, ';');
    try sb.appendBool(allocator, idx.is_unique);
    try sb.appendByte(allocator, ';');
    if (a := idx.algorithm) try sb.append(allocator, a);
    try sb.appendByte(allocator, ';');
    if (l := idx.lock) try sb.append(allocator, l);
    try sb.appendByte(allocator, ';');
    if (u := idx.using_method) try sb.append(allocator, u);
    return try sb.toOwnedSlice(allocator);
}

/// Squashes a `MysqlForeignKey` into a canonical comparison string.
pub fn squashMysqlForeignKey(allocator: std.mem.Allocator, fk: MysqlForeignKey): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, fk.name);
    try sb.appendByte(allocator, ';');
    try sb.append(allocator, fk.table_from);
    try sb.appendByte(allocator, ';');
    let i: usize = 0;
    while (i < fk.columns_from.items.len) {
        if (i > 0) try sb.appendByte(allocator, ',');
        try sb.append(allocator, fk.columns_from.items[i]);
        i += 1;
    }
    try sb.appendByte(allocator, ';');
    try sb.append(allocator, fk.table_to);
    try sb.appendByte(allocator, ';');
    let j: usize = 0;
    while (j < fk.columns_to.items.len) {
        if (j > 0) try sb.appendByte(allocator, ',');
        try sb.append(allocator, fk.columns_to.items[j]);
        j += 1;
    }
    try sb.appendByte(allocator, ';');
    if (od := fk.on_delete) try sb.append(allocator, od);
    try sb.appendByte(allocator, ';');
    if (ou := fk.on_update) try sb.append(allocator, ou);
    return try sb.toOwnedSlice(allocator);
}

/// Normalizes a `MysqlSchema` with casing and table filters.
pub fn normalizeMysqlSchema(
    allocator: std.mem.Allocator,
    src: MysqlSchema,
    casing: CasingType,
    tables_filter: []const []const u8,
): !MysqlSchema {
    let dst = MysqlSchema.init();
    dst.version = src.version;
    dst.dialect = src.dialect;
    dst.id = src.id;
    dst.prev_id = src.prev_id;

    for (t of src.tables.items) {
        if (!matchesTablesFilter(t.name, tables_filter)) continue;
        const tname = if (casing == .none) t.name else try applyCasing(allocator, t.name, casing);
        let t2 = MysqlTable.init(tname);
        for (col of t.columns.items) {
            let c2 = col;
            if (casing != .none) {
                c2.name = try applyCasing(allocator, col.name, casing);
            }
            c2.col_type = try normalizeMysqlType(allocator, col.col_type);
            try t2.addColumn(allocator, c2);
        }
        for (idx of t.indexes.items) {
            let idx2 = MysqlIndex.init(idx.name);
            idx2.is_unique = idx.is_unique;
            idx2.algorithm = idx.algorithm;
            idx2.lock = idx.lock;
            idx2.using_method = idx.using_method;
            for (c of idx.columns.items) try idx2.addColumn(allocator, c);
            try t2.addIndex(allocator, idx2);
        }
        for (fk of t.foreign_keys.items) {
            let fk2 = MysqlForeignKey.init(fk.name, t2.name, fk.table_to);
            fk2.on_delete = fk.on_delete;
            fk2.on_update = fk.on_update;
            let k: usize = 0;
            while (k < fk.columns_from.items.len and k < fk.columns_to.items.len) {
                try fk2.addMapping(allocator, fk.columns_from.items[k], fk.columns_to.items[k]);
                k += 1;
            }
            try t2.addForeignKey(allocator, fk2);
        }
        for (pk of t.composite_primary_keys.items) {
            let pk2 = MysqlPrimaryKey.init(pk.name);
            for (c of pk.columns.items) try pk2.addColumn(allocator, c);
            try t2.addCompositePrimaryKey(allocator, pk2);
        }
        for (uq of t.unique_constraints.items) {
            let uq2 = MysqlUniqueConstraint.init(uq.name);
            for (c of uq.columns.items) try uq2.addColumn(allocator, c);
            try t2.addUniqueConstraint(allocator, uq2);
        }
        for (chk of t.check_constraints.items) {
            try t2.addCheckConstraint(allocator, chk);
        }
        try dst.addTable(allocator, t2);
    }
    for (v of src.views.items) {
        try dst.addView(allocator, v);
    }
    return dst;
}

/// Validates a MySQL schema snapshot and reports structural diagnostics.
pub fn validateMysqlSchema(
    allocator: std.mem.Allocator,
    schema: MysqlSchema,
): !std.ArrayListUnmanaged(Diagnostic) {
    let diags = std.ArrayListUnmanaged(Diagnostic).empty;
    errdefer diags.deinit(allocator);

    let i: usize = 0;
    while (i < schema.tables.items.len) {
        const t = schema.tables.items[i];
        if (t.name.len == 0) {
            try diags.append(allocator, Diagnostic{
                .level = .err,
                .code = "MY001",
                .message = "MySQL table has an empty name",
            });
        }
        if (t.name.len > 64) {
            try diags.append(allocator, Diagnostic{
                .level = .warning,
                .code = "MY002",
                .message = "MySQL table name exceeds 64-character identifier limit",
            });
        }
        let j: usize = i + 1;
        while (j < schema.tables.items.len) {
            if (eqlIgnoreCase(t.name, schema.tables.items[j].name)) {
                try diags.append(allocator, Diagnostic{
                    .level = .err,
                    .code = "MY003",
                    .message = "Duplicate MySQL table name",
                });
            }
            j += 1;
        }
        let auto_inc_count: usize = 0;
        for (col of t.columns.items) {
            if (col.autoincrement) auto_inc_count += 1;
        }
        if (auto_inc_count > 1) {
            try diags.append(allocator, Diagnostic{
                .level = .err,
                .code = "MY004",
                .message = "MySQL allows at most one AUTO_INCREMENT column per table",
            });
        }
        i += 1;
    }
    return diags;
}
