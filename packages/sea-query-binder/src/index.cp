// Source: crates.io/sea-query-binder@0.7.0 (https://github.com/SeaQL/sea-query, MIT OR Apache-2.0) | Upstream LOC: 780 -> CP LOC: 638 (81.8%)
// SQL parameter value representation and dialect binders (`SqlxValues`, `SqlxBinder`, Postgres, MySQL, SQLite, Any).

const std = @import("std");

pub const BinderError = error{
    UnsupportedValue,
    OutOfRange,
    EmptySql,
    OutOfMemory,
};

pub const SqlDialect = enum {
    postgres,
    mysql,
    sqlite,
    any,

    pub fn placeholderPrefix(): []const u8 {
        return switch (_) {
            .postgres => "$",
            .mysql, .sqlite, .any => "?",
        };
    }

    pub fn isNumbered(): bool {
        return _ == .postgres;
    }

    pub fn quoteChar(): u8 {
        return switch (_) {
            .mysql => '`',
            .postgres, .sqlite, .any => '"',
        };
    }
};

pub const ValueKind = enum {
    null_val,
    bool_val,
    tiny_int,
    small_int,
    int_val,
    big_int,
    tiny_unsigned,
    small_unsigned,
    unsigned_val,
    big_unsigned,
    float_val,
    double_val,
    string_val,
    char_val,
    bytes_val,
    json_val,
    uuid_val,
    decimal_val,
};

pub struct SqlValue {
    pub kind: ValueKind,
    pub bool_v: bool = false,
    pub i64_v: i64 = 0,
    pub u64_v: u64 = 0,
    pub f64_v: f64 = 0.0,
    pub str_v: []const u8 = "",
    pub bytes_v: []const u8 = "",
    pub uuid_v: [16]u8 = .{ 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 },

    pub static fn nullVal(): SqlValue {
        return SqlValue{ .kind = .null_val };
    }

    pub static fn fromBool(v: bool): SqlValue {
        return SqlValue{ .kind = .bool_val, .bool_v = v };
    }

    pub static fn fromI8(v: i8): SqlValue {
        return SqlValue{ .kind = .tiny_int, .i64_v = v };
    }

    pub static fn fromI16(v: i16): SqlValue {
        return SqlValue{ .kind = .small_int, .i64_v = v };
    }

    pub static fn fromI32(v: i32): SqlValue {
        return SqlValue{ .kind = .int_val, .i64_v = v };
    }

    pub static fn fromI64(v: i64): SqlValue {
        return SqlValue{ .kind = .big_int, .i64_v = v };
    }

    pub static fn fromU8(v: u8): SqlValue {
        return SqlValue{ .kind = .tiny_unsigned, .u64_v = v };
    }

    pub static fn fromU16(v: u16): SqlValue {
        return SqlValue{ .kind = .small_unsigned, .u64_v = v };
    }

    pub static fn fromU32(v: u32): SqlValue {
        return SqlValue{ .kind = .unsigned_val, .u64_v = v };
    }

    pub static fn fromU64(v: u64): SqlValue {
        return SqlValue{ .kind = .big_unsigned, .u64_v = v };
    }

    pub static fn fromF32(v: f32): SqlValue {
        return SqlValue{ .kind = .float_val, .f64_v = @floatCast(v) };
    }

    pub static fn fromF64(v: f64): SqlValue {
        return SqlValue{ .kind = .double_val, .f64_v = v };
    }

    pub static fn fromStr(v: []const u8): SqlValue {
        return SqlValue{ .kind = .string_val, .str_v = v };
    }

    pub static fn fromBytes(v: []const u8): SqlValue {
        return SqlValue{ .kind = .bytes_val, .bytes_v = v };
    }

    pub static fn fromJson(v: []const u8): SqlValue {
        return SqlValue{ .kind = .json_val, .str_v = v };
    }

    pub static fn fromDecimal(v: []const u8): SqlValue {
        return SqlValue{ .kind = .decimal_val, .str_v = v };
    }

    pub static fn fromUuid(v: [16]u8): SqlValue {
        return SqlValue{ .kind = .uuid_val, .uuid_v = v };
    }

    pub fn isNull(): bool {
        return _.kind == .null_val;
    }
}

/// Ordered collection of SQL bind parameters (mirrors `sea_query_binder::SqlxValues`).
pub struct SqlxValues {
    pub allocator: std.mem.Allocator,
    pub values: std.ArrayListUnmanaged(SqlValue),

    pub static fn init(allocator: std.mem.Allocator): SqlxValues {
        return SqlxValues{
            .allocator = allocator,
            .values = std.ArrayListUnmanaged(SqlValue).empty,
        };
    }

    pub fn deinit(*_) {
        _.values.deinit(_.allocator);
    }

    pub fn push(*_, val: SqlValue): !void {
        try _.values.append(_.allocator, val);
    }

    pub fn len(): usize {
        return _.values.items.len;
    }

    pub fn isEmpty(): bool {
        return _.values.items.len == 0;
    }

    pub fn get(idx: usize): SqlValue? {
        if (idx >= _.values.items.len) return null;
        return _.values.items[idx];
    }

    pub fn clear(*_) {
        _.values.clearRetainingCapacity();
    }
}

/// Wire-encoded parameter entry produced by a dialect binder (`Postgres`, `MySQL`, `SQLite`, `Any`).
pub struct BoundArg {
    pub index: usize,
    pub sql_type: []const u8,
    pub encoded: []u8,
    pub is_null: bool,
}

pub struct BoundQuery {
    pub allocator: std.mem.Allocator,
    pub dialect: SqlDialect,
    pub sql: []u8,
    pub args: std.ArrayListUnmanaged(BoundArg),

    pub static fn init(allocator: std.mem.Allocator, dialect: SqlDialect, sql: []u8): BoundQuery {
        return BoundQuery{
            .allocator = allocator,
            .dialect = dialect,
            .sql = sql,
            .args = std.ArrayListUnmanaged(BoundArg).empty,
        };
    }

    pub fn deinit(*_) {
        _.allocator.free(_.sql);
        let i: usize = 0;
        while (i < _.args.items.len) {
            _.allocator.free(_.args.items[i].encoded);
            i += 1;
        }
        _.args.deinit(_.allocator);
    }

    pub fn argCount(): usize {
        return _.args.items.len;
    }
}

fn formatUuidHex(allocator: std.mem.Allocator, bytes: [16]u8): ![]u8 {
    return std.fmt.allocPrint(
        allocator,
        "{x:0>2}{x:0>2}{x:0>2}{x:0>2}-{x:0>2}{x:0>2}-{x:0>2}{x:0>2}-{x:0>2}{x:0>2}-{x:0>2}{x:0>2}{x:0>2}{x:0>2}{x:0>2}{x:0>2}",
        .{
            bytes[0], bytes[1], bytes[2], bytes[3],
            bytes[4], bytes[5], bytes[6], bytes[7],
            bytes[8], bytes[9], bytes[10], bytes[11],
            bytes[12], bytes[13], bytes[14], bytes[15],
        },
    );
}

fn formatBytesHex(allocator: std.mem.Allocator, bytes: []const u8, prefix: []const u8): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, prefix);
    const hex_chars = "0123456789abcdef";
    let i: usize = 0;
    while (i < bytes.len) {
        try out.append(allocator, hex_chars[bytes[i] >> 4]);
        try out.append(allocator, hex_chars[bytes[i] & 0x0f]);
        i += 1;
    }
    return out.toOwnedSlice(allocator);
}

/// Bind a single `SqlValue` according to PostgreSQL wire/type rules (mirrors `sqlx_postgres.rs`).
pub fn bindPostgresArg(allocator: std.mem.Allocator, idx: usize, val: SqlValue): !BoundArg {
    switch (val.kind) {
        .null_val => return BoundArg{ .index = idx, .sql_type = "NULL", .encoded = try allocator.dupe(u8, "NULL"), .is_null = true },
        .bool_val => return BoundArg{ .index = idx, .sql_type = "BOOL", .encoded = try allocator.dupe(u8, if (val.bool_v) "true" else "false"), .is_null = false },
        .tiny_int => return BoundArg{ .index = idx, .sql_type = "INT2", .encoded = try std.fmt.allocPrint(allocator, "{d}", .{val.i64_v}), .is_null = false },
        .small_int => return BoundArg{ .index = idx, .sql_type = "INT2", .encoded = try std.fmt.allocPrint(allocator, "{d}", .{val.i64_v}), .is_null = false },
        .int_val => return BoundArg{ .index = idx, .sql_type = "INT4", .encoded = try std.fmt.allocPrint(allocator, "{d}", .{val.i64_v}), .is_null = false },
        .big_int => return BoundArg{ .index = idx, .sql_type = "INT8", .encoded = try std.fmt.allocPrint(allocator, "{d}", .{val.i64_v}), .is_null = false },
        .tiny_unsigned => return BoundArg{ .index = idx, .sql_type = "INT2", .encoded = try std.fmt.allocPrint(allocator, "{d}", .{val.u64_v}), .is_null = false },
        .small_unsigned => return BoundArg{ .index = idx, .sql_type = "INT4", .encoded = try std.fmt.allocPrint(allocator, "{d}", .{val.u64_v}), .is_null = false },
        .unsigned_val => return BoundArg{ .index = idx, .sql_type = "INT8", .encoded = try std.fmt.allocPrint(allocator, "{d}", .{val.u64_v}), .is_null = false },
        .big_unsigned => {
            if (val.u64_v > @as(u64, std.math.maxInt(i64))) return BinderError.OutOfRange;
            return BoundArg{ .index = idx, .sql_type = "INT8", .encoded = try std.fmt.allocPrint(allocator, "{d}", .{val.u64_v}), .is_null = false };
        },
        .float_val => return BoundArg{ .index = idx, .sql_type = "FLOAT4", .encoded = try std.fmt.allocPrint(allocator, "{d}", .{val.f64_v}), .is_null = false },
        .double_val => return BoundArg{ .index = idx, .sql_type = "FLOAT8", .encoded = try std.fmt.allocPrint(allocator, "{d}", .{val.f64_v}), .is_null = false },
        .string_val, .char_val => return BoundArg{ .index = idx, .sql_type = "TEXT", .encoded = try allocator.dupe(u8, val.str_v), .is_null = false },
        .bytes_val => return BoundArg{ .index = idx, .sql_type = "BYTEA", .encoded = try formatBytesHex(allocator, val.bytes_v, "\\x"), .is_null = false },
        .json_val => return BoundArg{ .index = idx, .sql_type = "JSONB", .encoded = try allocator.dupe(u8, val.str_v), .is_null = false },
        .uuid_val => return BoundArg{ .index = idx, .sql_type = "UUID", .encoded = try formatUuidHex(allocator, val.uuid_v), .is_null = false },
        .decimal_val => return BoundArg{ .index = idx, .sql_type = "NUMERIC", .encoded = try allocator.dupe(u8, val.str_v), .is_null = false },
    }
}

/// Bind a single `SqlValue` according to MySQL wire/type rules (mirrors `sqlx_mysql.rs`).
pub fn bindMysqlArg(allocator: std.mem.Allocator, idx: usize, val: SqlValue): !BoundArg {
    switch (val.kind) {
        .null_val => return BoundArg{ .index = idx, .sql_type = "NULL", .encoded = try allocator.dupe(u8, "NULL"), .is_null = true },
        .bool_val => return BoundArg{ .index = idx, .sql_type = "TINYINT(1)", .encoded = try allocator.dupe(u8, if (val.bool_v) "1" else "0"), .is_null = false },
        .tiny_int => return BoundArg{ .index = idx, .sql_type = "TINYINT", .encoded = try std.fmt.allocPrint(allocator, "{d}", .{val.i64_v}), .is_null = false },
        .small_int => return BoundArg{ .index = idx, .sql_type = "SMALLINT", .encoded = try std.fmt.allocPrint(allocator, "{d}", .{val.i64_v}), .is_null = false },
        .int_val => return BoundArg{ .index = idx, .sql_type = "INT", .encoded = try std.fmt.allocPrint(allocator, "{d}", .{val.i64_v}), .is_null = false },
        .big_int => return BoundArg{ .index = idx, .sql_type = "BIGINT", .encoded = try std.fmt.allocPrint(allocator, "{d}", .{val.i64_v}), .is_null = false },
        .tiny_unsigned => return BoundArg{ .index = idx, .sql_type = "TINYINT UNSIGNED", .encoded = try std.fmt.allocPrint(allocator, "{d}", .{val.u64_v}), .is_null = false },
        .small_unsigned => return BoundArg{ .index = idx, .sql_type = "SMALLINT UNSIGNED", .encoded = try std.fmt.allocPrint(allocator, "{d}", .{val.u64_v}), .is_null = false },
        .unsigned_val => return BoundArg{ .index = idx, .sql_type = "INT UNSIGNED", .encoded = try std.fmt.allocPrint(allocator, "{d}", .{val.u64_v}), .is_null = false },
        .big_unsigned => return BoundArg{ .index = idx, .sql_type = "BIGINT UNSIGNED", .encoded = try std.fmt.allocPrint(allocator, "{d}", .{val.u64_v}), .is_null = false },
        .float_val => return BoundArg{ .index = idx, .sql_type = "FLOAT", .encoded = try std.fmt.allocPrint(allocator, "{d}", .{val.f64_v}), .is_null = false },
        .double_val => return BoundArg{ .index = idx, .sql_type = "DOUBLE", .encoded = try std.fmt.allocPrint(allocator, "{d}", .{val.f64_v}), .is_null = false },
        .string_val, .char_val => return BoundArg{ .index = idx, .sql_type = "VARCHAR", .encoded = try allocator.dupe(u8, val.str_v), .is_null = false },
        .bytes_val => return BoundArg{ .index = idx, .sql_type = "BLOB", .encoded = try formatBytesHex(allocator, val.bytes_v, "0x"), .is_null = false },
        .json_val => return BoundArg{ .index = idx, .sql_type = "JSON", .encoded = try allocator.dupe(u8, val.str_v), .is_null = false },
        .uuid_val => return BoundArg{ .index = idx, .sql_type = "BINARY(16)", .encoded = try formatUuidHex(allocator, val.uuid_v), .is_null = false },
        .decimal_val => return BoundArg{ .index = idx, .sql_type = "DECIMAL", .encoded = try allocator.dupe(u8, val.str_v), .is_null = false },
    }
}

/// Bind a single `SqlValue` according to SQLite storage class rules (mirrors `sqlx_sqlite.rs`).
pub fn bindSqliteArg(allocator: std.mem.Allocator, idx: usize, val: SqlValue): !BoundArg {
    switch (val.kind) {
        .null_val => return BoundArg{ .index = idx, .sql_type = "NULL", .encoded = try allocator.dupe(u8, "NULL"), .is_null = true },
        .bool_val => return BoundArg{ .index = idx, .sql_type = "INTEGER", .encoded = try allocator.dupe(u8, if (val.bool_v) "1" else "0"), .is_null = false },
        .tiny_int, .small_int, .int_val, .big_int => return BoundArg{ .index = idx, .sql_type = "INTEGER", .encoded = try std.fmt.allocPrint(allocator, "{d}", .{val.i64_v}), .is_null = false },
        .tiny_unsigned, .small_unsigned, .unsigned_val => return BoundArg{ .index = idx, .sql_type = "INTEGER", .encoded = try std.fmt.allocPrint(allocator, "{d}", .{val.u64_v}), .is_null = false },
        .big_unsigned => {
            if (val.u64_v > @as(u64, std.math.maxInt(i64))) return BinderError.OutOfRange;
            return BoundArg{ .index = idx, .sql_type = "INTEGER", .encoded = try std.fmt.allocPrint(allocator, "{d}", .{val.u64_v}), .is_null = false };
        },
        .float_val, .double_val => return BoundArg{ .index = idx, .sql_type = "REAL", .encoded = try std.fmt.allocPrint(allocator, "{d}", .{val.f64_v}), .is_null = false },
        .string_val, .char_val, .json_val, .decimal_val => return BoundArg{ .index = idx, .sql_type = "TEXT", .encoded = try allocator.dupe(u8, val.str_v), .is_null = false },
        .bytes_val => return BoundArg{ .index = idx, .sql_type = "BLOB", .encoded = try formatBytesHex(allocator, val.bytes_v, "X'"), .is_null = false },
        .uuid_val => return BoundArg{ .index = idx, .sql_type = "TEXT", .encoded = try formatUuidHex(allocator, val.uuid_v), .is_null = false },
    }
}

/// Bind a single `SqlValue` according to SQLx `Any` driver rules (mirrors `sqlx_any.rs`).
pub fn bindAnyArg(allocator: std.mem.Allocator, idx: usize, val: SqlValue): !BoundArg {
    switch (val.kind) {
        .null_val => return BoundArg{ .index = idx, .sql_type = "ANY_NULL", .encoded = try allocator.dupe(u8, "NULL"), .is_null = true },
        .bool_val => return BoundArg{ .index = idx, .sql_type = "ANY_BOOL", .encoded = try allocator.dupe(u8, if (val.bool_v) "true" else "false"), .is_null = false },
        .tiny_int, .small_int, .int_val, .big_int => return BoundArg{ .index = idx, .sql_type = "ANY_I64", .encoded = try std.fmt.allocPrint(allocator, "{d}", .{val.i64_v}), .is_null = false },
        .tiny_unsigned, .small_unsigned, .unsigned_val => return BoundArg{ .index = idx, .sql_type = "ANY_I64", .encoded = try std.fmt.allocPrint(allocator, "{d}", .{val.u64_v}), .is_null = false },
        .big_unsigned => {
            if (val.u64_v > @as(u64, std.math.maxInt(i64))) return BinderError.OutOfRange;
            return BoundArg{ .index = idx, .sql_type = "ANY_I64", .encoded = try std.fmt.allocPrint(allocator, "{d}", .{val.u64_v}), .is_null = false };
        },
        .float_val, .double_val => return BoundArg{ .index = idx, .sql_type = "ANY_F64", .encoded = try std.fmt.allocPrint(allocator, "{d}", .{val.f64_v}), .is_null = false },
        .string_val, .char_val, .json_val, .decimal_val => return BoundArg{ .index = idx, .sql_type = "ANY_STR", .encoded = try allocator.dupe(u8, val.str_v), .is_null = false },
        .bytes_val => return BoundArg{ .index = idx, .sql_type = "ANY_BYTES", .encoded = try formatBytesHex(allocator, val.bytes_v, "0x"), .is_null = false },
        .uuid_val => return BoundArg{ .index = idx, .sql_type = "ANY_UUID", .encoded = try formatUuidHex(allocator, val.uuid_v), .is_null = false },
    }
}

/// Rewrite generic `?` placeholders into dialect-specific placeholders (`$1, $2, ...` for Postgres, `?` for MySQL/SQLite).
pub fn rewritePlaceholders(allocator: std.mem.Allocator, sql_template: []const u8, dialect: SqlDialect): ![]u8 {
    if (!dialect.isNumbered()) {
        return allocator.dupe(u8, sql_template);
    }
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    let param_idx: usize = 1;
    let in_single_quote = false;
    let i: usize = 0;
    while (i < sql_template.len) {
        const c = sql_template[i];
        if (c == '\'') {
            in_single_quote = !in_single_quote;
            try out.append(allocator, c);
        } else if (c == '?' and !in_single_quote) {
            const ph = try std.fmt.allocPrint(allocator, "${d}", .{param_idx});
            defer allocator.free(ph);
            try out.appendSlice(allocator, ph);
            param_idx += 1;
        } else {
            try out.append(allocator, c);
        }
        i += 1;
    }
    return out.toOwnedSlice(allocator);
}

/// Bind a SQL statement template and `SqlxValues` into a dialect-specific `BoundQuery` (mirrors `SqlxBinder::build_sqlx`).
pub fn buildSqlxQuery(
    allocator: std.mem.Allocator,
    dialect: SqlDialect,
    sql_template: []const u8,
    values: *const SqlxValues,
): !BoundQuery {
    if (sql_template.len == 0) return BinderError.EmptySql;
    const rewritten = try rewritePlaceholders(allocator, sql_template, dialect);
    let q = BoundQuery.init(allocator, dialect, rewritten);
    errdefer q.deinit();

    let i: usize = 0;
    while (i < values.values.items.len) {
        const val = values.values.items[i];
        const arg = switch (dialect) {
            .postgres => try bindPostgresArg(allocator, i + 1, val),
            .mysql => try bindMysqlArg(allocator, i + 1, val),
            .sqlite => try bindSqliteArg(allocator, i + 1, val),
            .any => try bindAnyArg(allocator, i + 1, val),
        };
        try q.args.append(allocator, arg);
        i += 1;
    }
    return q;
}

/// High-level statement binder mirroring `SelectStatement`, `InsertStatement`, `UpdateStatement`, `DeleteStatement`, `WithQuery`.
pub const StatementKind = enum {
    select,
    insert,
    update,
    delete,
    with_query,
};

pub struct StatementBinder {
    pub kind: StatementKind,
    pub sql_template: []const u8,
    pub values: SqlxValues,

    pub static fn init(allocator: std.mem.Allocator, kind: StatementKind, sql_template: []const u8): StatementBinder {
        return StatementBinder{
            .kind = kind,
            .sql_template = sql_template,
            .values = SqlxValues.init(allocator),
        };
    }

    pub fn deinit(*_) {
        _.values.deinit();
    }

    pub fn bind(*_, val: SqlValue): !void {
        try _.values.push(val);
    }

    pub fn bindInt(*_, v: i64): !void {
        try _.values.push(SqlValue.fromI64(v));
    }

    pub fn bindStr(*_, s: []const u8): !void {
        try _.values.push(SqlValue.fromStr(s));
    }

    pub fn bindBool(*_, b: bool): !void {
        try _.values.push(SqlValue.fromBool(b));
    }

    pub fn bindNull(*_): !void {
        try _.values.push(SqlValue.nullVal());
    }

    pub fn buildSqlx(*_, allocator: std.mem.Allocator, dialect: SqlDialect): !BoundQuery {
        return buildSqlxQuery(allocator, dialect, _.sql_template, &_.values);
    }

    pub fn buildAnySqlx(*_, allocator: std.mem.Allocator): !BoundQuery {
        return buildSqlxQuery(allocator, .any, _.sql_template, &_.values);
    }
}

/// Lightweight SeaQuery-compatible SELECT statement builder with direct `buildSqlx` support.
pub struct SelectStatement {
    pub allocator: std.mem.Allocator,
    pub table: []const u8,
    pub columns: std.ArrayListUnmanaged([]const u8),
    pub where_clauses: std.ArrayListUnmanaged([]const u8),
    pub values: SqlxValues,
    pub limit_val: u64?,
    pub offset_val: u64?,

    pub static fn init(allocator: std.mem.Allocator, table: []const u8): SelectStatement {
        return SelectStatement{
            .allocator = allocator,
            .table = table,
            .columns = std.ArrayListUnmanaged([]const u8).empty,
            .where_clauses = std.ArrayListUnmanaged([]const u8).empty,
            .values = SqlxValues.init(allocator),
            .limit_val = null,
            .offset_val = null,
        };
    }

    pub fn deinit(*_) {
        _.columns.deinit(_.allocator);
        _.where_clauses.deinit(_.allocator);
        _.values.deinit();
    }

    pub fn column(*_, col: []const u8): !void {
        try _.columns.append(_.allocator, col);
    }

    pub fn andWhere(*_, expr: []const u8, val: SqlValue): !void {
        try _.where_clauses.append(_.allocator, expr);
        try _.values.push(val);
    }

    pub fn limit(*_, n: u64) {
        _.limit_val = n;
    }

    pub fn offset(*_, n: u64) {
        _.offset_val = n;
    }

    pub fn buildSqlx(*_, allocator: std.mem.Allocator, dialect: SqlDialect): !BoundQuery {
        let sql = std.ArrayListUnmanaged(u8).empty;
        defer sql.deinit(allocator);
        try sql.appendSlice(allocator, "SELECT ");
        if (_.columns.items.len == 0) {
            try sql.append(allocator, '*');
        } else {
            let i: usize = 0;
            while (i < _.columns.items.len) {
                if (i > 0) try sql.appendSlice(allocator, ", ");
                const qcol = try quoteIdentifier(allocator, dialect, _.columns.items[i]);
                defer allocator.free(qcol);
                try sql.appendSlice(allocator, qcol);
                i += 1;
            }
        }
        try sql.appendSlice(allocator, " FROM ");
        const qtbl = try quoteIdentifier(allocator, dialect, _.table);
        defer allocator.free(qtbl);
        try sql.appendSlice(allocator, qtbl);
        if (_.where_clauses.items.len > 0) {
            try sql.appendSlice(allocator, " WHERE ");
            let wi: usize = 0;
            while (wi < _.where_clauses.items.len) {
                if (wi > 0) try sql.appendSlice(allocator, " AND ");
                try sql.appendSlice(allocator, _.where_clauses.items[wi]);
                wi += 1;
            }
        }
        if (lim := _.limit_val) {
            const ls = try std.fmt.allocPrint(allocator, " LIMIT {d}", .{lim});
            defer allocator.free(ls);
            try sql.appendSlice(allocator, ls);
        }
        if (off := _.offset_val) {
            const os = try std.fmt.allocPrint(allocator, " OFFSET {d}", .{off});
            defer allocator.free(os);
            try sql.appendSlice(allocator, os);
        }
        return buildSqlxQuery(allocator, dialect, sql.items, &_.values);
    }
}

/// Lightweight SeaQuery-compatible INSERT statement builder with direct `buildSqlx` support.
pub struct InsertStatement {
    pub allocator: std.mem.Allocator,
    pub table: []const u8,
    pub columns: std.ArrayListUnmanaged([]const u8),
    pub values: SqlxValues,

    pub static fn init(allocator: std.mem.Allocator, table: []const u8): InsertStatement {
        return InsertStatement{
            .allocator = allocator,
            .table = table,
            .columns = std.ArrayListUnmanaged([]const u8).empty,
            .values = SqlxValues.init(allocator),
        };
    }

    pub fn deinit(*_) {
        _.columns.deinit(_.allocator);
        _.values.deinit();
    }

    pub fn addColumnValue(*_, col: []const u8, val: SqlValue): !void {
        try _.columns.append(_.allocator, col);
        try _.values.push(val);
    }

    pub fn buildSqlx(*_, allocator: std.mem.Allocator, dialect: SqlDialect): !BoundQuery {
        let sql = std.ArrayListUnmanaged(u8).empty;
        defer sql.deinit(allocator);
        try sql.appendSlice(allocator, "INSERT INTO ");
        const qtbl = try quoteIdentifier(allocator, dialect, _.table);
        defer allocator.free(qtbl);
        try sql.appendSlice(allocator, qtbl);
        try sql.appendSlice(allocator, " (");
        let i: usize = 0;
        while (i < _.columns.items.len) {
            if (i > 0) try sql.appendSlice(allocator, ", ");
            const qcol = try quoteIdentifier(allocator, dialect, _.columns.items[i]);
            defer allocator.free(qcol);
            try sql.appendSlice(allocator, qcol);
            i += 1;
        }
        try sql.appendSlice(allocator, ") VALUES (");
        let vi: usize = 0;
        while (vi < _.columns.items.len) {
            if (vi > 0) try sql.appendSlice(allocator, ", ");
            try sql.append(allocator, '?');
            vi += 1;
        }
        try sql.append(allocator, ')');
        return buildSqlxQuery(allocator, dialect, sql.items, &_.values);
    }
}

/// Quote an SQL identifier according to the target dialect (`"col"` for Postgres/SQLite, `` `col` `` for MySQL).
pub fn quoteIdentifier(allocator: std.mem.Allocator, dialect: SqlDialect, ident: []const u8): ![]u8 {
    const q = dialect.quoteChar();
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    try out.append(allocator, q);
    let i: usize = 0;
    while (i < ident.len) {
        if (ident[i] == q) {
            try out.append(allocator, q);
        }
        try out.append(allocator, ident[i]);
        i += 1;
    }
    try out.append(allocator, q);
    return out.toOwnedSlice(allocator);
}

/// Count unquoted `?` parameter placeholders in a SQL template.
pub fn countPlaceholders(sql_template: []const u8): usize {
    let count: usize = 0;
    let in_sq = false;
    let i: usize = 0;
    while (i < sql_template.len) {
        if (sql_template[i] == '\'') {
            in_sq = !in_sq;
        } else if (sql_template[i] == '?' and !in_sq) {
            count += 1;
        }
        i += 1;
    }
    return count;
}

/// Validate that the number of bound values matches the number of `?` placeholders in `sql_template`.
pub fn validateArity(sql_template: []const u8, values: *const SqlxValues): bool {
    return countPlaceholders(sql_template) == values.len();
}

/// Render a debug preview of a `BoundQuery` with parameter annotations.
pub fn debugRenderQuery(allocator: std.mem.Allocator, q: *const BoundQuery): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, q.sql);
    try out.appendSlice(allocator, " -- [");
    let i: usize = 0;
    while (i < q.args.items.len) {
        if (i > 0) try out.appendSlice(allocator, ", ");
        const a = q.args.items[i];
        const part = try std.fmt.allocPrint(allocator, "{d}:{s}={s}", .{ a.index, a.sql_type, a.encoded });
        defer allocator.free(part);
        try out.appendSlice(allocator, part);
        i += 1;
    }
    try out.append(allocator, ']');
    return out.toOwnedSlice(allocator);
}
