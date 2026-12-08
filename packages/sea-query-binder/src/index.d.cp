// Type definitions for CP

export class SqlValue {
    kind: ValueKind,
    bool_v: bool,
    i64_v: i64,
    u64_v: u64,
    f64_v: f64,
    str_v: &[]u8,
    bytes_v: &[]u8,
    uuid_v: [16]u8,
    fn nullVal(): SqlValue;
    fn fromBool(v: bool): SqlValue;
    fn fromI8(v: i8): SqlValue;
    fn fromI16(v: i16): SqlValue;
    fn fromI32(v: i32): SqlValue;
    fn fromI64(v: i64): SqlValue;
    fn fromU8(v: u8): SqlValue;
    fn fromU16(v: u16): SqlValue;
    fn fromU32(v: u32): SqlValue;
    fn fromU64(v: u64): SqlValue;
    fn fromF32(v: f32): SqlValue;
    fn fromF64(v: f64): SqlValue;
    fn fromStr(v: &[]u8): SqlValue;
    fn fromBytes(v: &[]u8): SqlValue;
    fn fromJson(v: &[]u8): SqlValue;
    fn fromDecimal(v: &[]u8): SqlValue;
    fn fromUuid(v: [16]u8): SqlValue;
    fn isNull(): bool;
}

export class SqlxValues {
    allocator: std.mem.Allocator,
    values: std.ArrayListUnmanaged(SqlValue),
    fn init(allocator: std.mem.Allocator): SqlxValues;
    fn deinit(_: auto);
    fn push(_: auto, val: SqlValue): !void;
    fn len(): usize;
    fn isEmpty(): bool;
    fn get(idx: usize): SqlValue?;
    fn clear(_: auto);
}

export class BoundArg {
    index: usize,
    sql_type: &[]u8,
    encoded: []u8,
    is_null: bool,
}

export class BoundQuery {
    allocator: std.mem.Allocator,
    dialect: SqlDialect,
    sql: []u8,
    args: std.ArrayListUnmanaged(BoundArg),
    fn init(allocator: std.mem.Allocator, dialect: SqlDialect, sql: []u8): BoundQuery;
    fn deinit(_: auto);
    fn argCount(): usize;
}

export fn formatUuidHex(allocator: std.mem.Allocator, bytes: [16]u8): ![]u8;
export fn formatBytesHex(allocator: std.mem.Allocator, bytes: &[]u8, prefix: &[]u8): ![]u8;
export fn bindPostgresArg(allocator: std.mem.Allocator, idx: usize, val: SqlValue): !BoundArg;
export fn bindMysqlArg(allocator: std.mem.Allocator, idx: usize, val: SqlValue): !BoundArg;
export fn bindSqliteArg(allocator: std.mem.Allocator, idx: usize, val: SqlValue): !BoundArg;
export fn bindAnyArg(allocator: std.mem.Allocator, idx: usize, val: SqlValue): !BoundArg;
export fn rewritePlaceholders(allocator: std.mem.Allocator, sql_template: &[]u8, dialect: SqlDialect): ![]u8;
export fn buildSqlxQuery(allocator: std.mem.Allocator, dialect: SqlDialect, sql_template: &[]u8, values: &SqlxValues): !BoundQuery;
export class StatementBinder {
    kind: StatementKind,
    sql_template: &[]u8,
    values: SqlxValues,
    fn init(allocator: std.mem.Allocator, kind: StatementKind, sql_template: &[]u8): StatementBinder;
    fn deinit(_: auto);
    fn bind(_: auto, val: SqlValue): !void;
    fn bindInt(_: auto, v: i64): !void;
    fn bindStr(_: auto, s: &[]u8): !void;
    fn bindBool(_: auto, b: bool): !void;
    fn bindNull(_: auto): !void;
    fn buildSqlx(_: auto, allocator: std.mem.Allocator, dialect: SqlDialect): !BoundQuery;
    fn buildAnySqlx(_: auto, allocator: std.mem.Allocator): !BoundQuery;
}

export class SelectStatement {
    allocator: std.mem.Allocator,
    table: &[]u8,
    columns: std.ArrayListUnmanaged([]const u8),
    where_clauses: std.ArrayListUnmanaged([]const u8),
    values: SqlxValues,
    limit_val: u64?,
    offset_val: u64?,
    fn init(allocator: std.mem.Allocator, table: &[]u8): SelectStatement;
    fn deinit(_: auto);
    fn column(_: auto, col: &[]u8): !void;
    fn andWhere(_: auto, expr: &[]u8, val: SqlValue): !void;
    fn limit(_: auto, n: u64);
    fn offset(_: auto, n: u64);
    fn buildSqlx(_: auto, allocator: std.mem.Allocator, dialect: SqlDialect): !BoundQuery;
}

export class InsertStatement {
    allocator: std.mem.Allocator,
    table: &[]u8,
    columns: std.ArrayListUnmanaged([]const u8),
    values: SqlxValues,
    fn init(allocator: std.mem.Allocator, table: &[]u8): InsertStatement;
    fn deinit(_: auto);
    fn addColumnValue(_: auto, col: &[]u8, val: SqlValue): !void;
    fn buildSqlx(_: auto, allocator: std.mem.Allocator, dialect: SqlDialect): !BoundQuery;
}

export fn quoteIdentifier(allocator: std.mem.Allocator, dialect: SqlDialect, ident: &[]u8): ![]u8;
export fn countPlaceholders(sql_template: &[]u8): usize;
export fn validateArity(sql_template: &[]u8, values: &SqlxValues): bool;
export fn debugRenderQuery(allocator: std.mem.Allocator, q: &BoundQuery): ![]u8;
