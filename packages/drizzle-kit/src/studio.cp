// Drizzle Studio local server configuration, protocol request/response models,
// safe paginated CRUD SQL query builders, metadata serializer, and TLS cert helpers.
// Ported from drizzle-kit@0.31.11 (src/serializer/studio.ts, src/utils/certs.ts, src/cli/validations/studio.ts).
const std = @import("std");
import {
    DEFAULT_PG_SCHEMA,
    DEFAULT_STUDIO_HOST,
    DEFAULT_STUDIO_PORT,
    Dialect,
    SqlBuilder,
    StringPair,
    eqlIgnoreCase,
    trimSpaces,
} from "./types.cp";
import { PgSchema } from "./pg_schema.cp";
import { MysqlSchema } from "./mysql_schema.cp";
import { SqliteSchema } from "./sqlite_schema.cp";

// ============================================================================
// Studio Server Configuration & TLS Options
// ============================================================================

pub struct StudioTlsConfig {
    pub enabled: bool = false,
    pub key_pem: []const u8 = "",
    pub cert_pem: []const u8 = "",
    pub common_name: []const u8 = "local.drizzle.studio",
}

pub struct StudioServerConfig {
    pub dialect: Dialect = .postgresql,
    pub host: []const u8 = DEFAULT_STUDIO_HOST,
    pub port: u16 = DEFAULT_STUDIO_PORT,
    pub verbose: bool = false,
    pub tls: StudioTlsConfig = StudioTlsConfig{},

    pub static fn defaultFor(dialect: Dialect): StudioServerConfig {
        return StudioServerConfig{
            .dialect = dialect,
            .host = DEFAULT_STUDIO_HOST,
            .port = DEFAULT_STUDIO_PORT,
        };
    }

    pub fn studioUrl(allocator: std.mem.Allocator): ![]u8 {
        const scheme = if (_.tls.enabled) "https" else "http";
        return try std.fmt.allocPrint(allocator, "{s}://{s}:{d}", .{ scheme, _.host, _.port });
    }

    pub fn gatewayUrl(allocator: std.mem.Allocator): ![]u8 {
        if (_.port == DEFAULT_STUDIO_PORT and std.mem.eql(u8, _.host, DEFAULT_STUDIO_HOST)) {
            return try unsafe { allocator.dupe(u8, "https://local.drizzle.studio") };
        }
        return try std.fmt.allocPrint(allocator, "https://local.drizzle.studio?port={d}&host={s}", .{ _.port, _.host });
    }
}

// ============================================================================
// Studio Protocol Actions & Request/Response Envelopes
// ============================================================================

pub enum StudioAction {
    init,
    query,
    proxy,
    schemas,
    tables,
    columns,
    rows,
    insert_row,
    update_row,
    delete_row,
    unknown,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .init => "init",
            .query => "query",
            .proxy => "proxy",
            .schemas => "schemas",
            .tables => "tables",
            .columns => "columns",
            .rows => "rows",
            .insert_row => "insert",
            .update_row => "update",
            .delete_row => "delete",
            .unknown => "unknown",
        };
    }

    pub static fn parse(s: []const u8): StudioAction {
        if (eqlIgnoreCase(s, "init")) return .init;
        if (eqlIgnoreCase(s, "query")) return .query;
        if (eqlIgnoreCase(s, "proxy")) return .proxy;
        if (eqlIgnoreCase(s, "schemas")) return .schemas;
        if (eqlIgnoreCase(s, "tables")) return .tables;
        if (eqlIgnoreCase(s, "columns")) return .columns;
        if (eqlIgnoreCase(s, "rows")) return .rows;
        if (eqlIgnoreCase(s, "insert")) return .insert_row;
        if (eqlIgnoreCase(s, "update")) return .update_row;
        if (eqlIgnoreCase(s, "delete")) return .delete_row;
        return .unknown;
    }
}

pub enum SortDirection {
    asc,
    desc,

    pub fn sqlKeyword(): []const u8 {
        return switch (_) {
            .asc => "ASC",
            .desc => "DESC",
        };
    }
}

pub struct StudioFilter {
    pub column: []const u8 = "",
    pub op: []const u8 = "=",
    pub value: []const u8 = "",
}

pub struct StudioRowsQuery {
    pub dialect: Dialect = .postgresql,
    pub schema: []const u8 = DEFAULT_PG_SCHEMA,
    pub table: []const u8 = "",
    pub limit: usize = 50,
    pub offset: usize = 0,
    pub order_by: ([]const u8)? = null,
    pub order_dir: SortDirection = .asc,
    pub filters: []const StudioFilter = &.{},
}

// ============================================================================
// Safe Studio CRUD SQL Query Builders
// ============================================================================

/// Builds a paginated, filtered, sorted `SELECT * FROM ...` query for Drizzle Studio.
pub fn buildStudioSelectQuery(allocator: std.mem.Allocator, q: StudioRowsQuery): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);

    try sb.append(allocator, "SELECT * FROM ");
    try appendStudioTableRef(allocator, &sb, q.dialect, q.schema, q.table);

    if (q.filters.len > 0) {
        try sb.append(allocator, " WHERE ");
        let i: usize = 0;
        while (i < q.filters.len) {
            const f = q.filters[i];
            if (i > 0) try sb.append(allocator, " AND ");
            try sb.appendDialectIdent(allocator, q.dialect, f.column);
            try sb.appendByte(allocator, ' ');
            try sb.append(allocator, sanitizeFilterOp(f.op));
            try sb.appendByte(allocator, ' ');
            try sb.appendSqlString(allocator, f.value);
            i += 1;
        }
    }

    if (ob := q.order_by) {
        try sb.append(allocator, " ORDER BY ");
        try sb.appendDialectIdent(allocator, q.dialect, ob);
        try sb.appendByte(allocator, ' ');
        try sb.append(allocator, q.order_dir.sqlKeyword());
    }

    try sb.append(allocator, " LIMIT ");
    try sb.appendUsize(allocator, q.limit);
    try sb.append(allocator, " OFFSET ");
    try sb.appendUsize(allocator, q.offset);
    try sb.appendByte(allocator, ';');

    return try sb.toOwnedSlice(allocator);
}

/// Builds a `SELECT COUNT(*) AS count FROM ...` query for Studio pagination.
pub fn buildStudioCountQuery(allocator: std.mem.Allocator, q: StudioRowsQuery): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);

    try sb.append(allocator, "SELECT COUNT(*) AS count FROM ");
    try appendStudioTableRef(allocator, &sb, q.dialect, q.schema, q.table);
    if (q.filters.len > 0) {
        try sb.append(allocator, " WHERE ");
        let i: usize = 0;
        while (i < q.filters.len) {
            const f = q.filters[i];
            if (i > 0) try sb.append(allocator, " AND ");
            try sb.appendDialectIdent(allocator, q.dialect, f.column);
            try sb.appendByte(allocator, ' ');
            try sb.append(allocator, sanitizeFilterOp(f.op));
            try sb.appendByte(allocator, ' ');
            try sb.appendSqlString(allocator, f.value);
            i += 1;
        }
    }
    try sb.appendByte(allocator, ';');
    return try sb.toOwnedSlice(allocator);
}

/// Builds a safe `INSERT INTO ... VALUES (...)` statement for Studio row creation.
pub fn buildStudioInsertQuery(
    allocator: std.mem.Allocator,
    dialect: Dialect,
    schema: []const u8,
    table: []const u8,
    values: []const StringPair,
): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);

    try sb.append(allocator, "INSERT INTO ");
    try appendStudioTableRef(allocator, &sb, dialect, schema, table);
    try sb.append(allocator, " (");
    let i: usize = 0;
    while (i < values.len) {
        if (i > 0) try sb.append(allocator, ", ");
        try sb.appendDialectIdent(allocator, dialect, values[i].key);
        i += 1;
    }
    try sb.append(allocator, ") VALUES (");
    i = 0;
    while (i < values.len) {
        if (i > 0) try sb.append(allocator, ", ");
        try sb.appendSqlString(allocator, values[i].value);
        i += 1;
    }
    try sb.append(allocator, ")");
    if (dialect == .postgresql or dialect == .sqlite or dialect == .turso) {
        try sb.append(allocator, " RETURNING *");
    }
    try sb.appendByte(allocator, ';');
    return try sb.toOwnedSlice(allocator);
}

/// Builds a safe `UPDATE ... SET ... WHERE ...` statement for Studio row editing.
pub fn buildStudioUpdateQuery(
    allocator: std.mem.Allocator,
    dialect: Dialect,
    schema: []const u8,
    table: []const u8,
    sets: []const StringPair,
    pk_where: []const StringPair,
): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);

    try sb.append(allocator, "UPDATE ");
    try appendStudioTableRef(allocator, &sb, dialect, schema, table);
    try sb.append(allocator, " SET ");
    let i: usize = 0;
    while (i < sets.len) {
        if (i > 0) try sb.append(allocator, ", ");
        try sb.appendDialectIdent(allocator, dialect, sets[i].key);
        try sb.append(allocator, " = ");
        try sb.appendSqlString(allocator, sets[i].value);
        i += 1;
    }
    if (pk_where.len > 0) {
        try sb.append(allocator, " WHERE ");
        let j: usize = 0;
        while (j < pk_where.len) {
            if (j > 0) try sb.append(allocator, " AND ");
            try sb.appendDialectIdent(allocator, dialect, pk_where[j].key);
            try sb.append(allocator, " = ");
            try sb.appendSqlString(allocator, pk_where[j].value);
            j += 1;
        }
    }
    try sb.appendByte(allocator, ';');
    return try sb.toOwnedSlice(allocator);
}

/// Builds a safe `DELETE FROM ... WHERE ...` statement for Studio row deletion.
pub fn buildStudioDeleteQuery(
    allocator: std.mem.Allocator,
    dialect: Dialect,
    schema: []const u8,
    table: []const u8,
    pk_where: []const StringPair,
): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);

    try sb.append(allocator, "DELETE FROM ");
    try appendStudioTableRef(allocator, &sb, dialect, schema, table);
    if (pk_where.len > 0) {
        try sb.append(allocator, " WHERE ");
        let j: usize = 0;
        while (j < pk_where.len) {
            if (j > 0) try sb.append(allocator, " AND ");
            try sb.appendDialectIdent(allocator, dialect, pk_where[j].key);
            try sb.append(allocator, " = ");
            try sb.appendSqlString(allocator, pk_where[j].value);
            j += 1;
        }
    }
    try sb.appendByte(allocator, ';');
    return try sb.toOwnedSlice(allocator);
}

/// Builds Studio `init` metadata JSON payload for a PostgreSQL schema.
pub fn buildStudioPgInitJson(allocator: std.mem.Allocator, schema: PgSchema): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, "{\n  \"version\": \"6.0\",\n  \"dialect\": \"postgresql\",\n  \"tableCount\": ");
    try sb.appendUsize(allocator, schema.tables.items.len);
    try sb.append(allocator, ",\n  \"enumCount\": ");
    try sb.appendUsize(allocator, schema.enums.items.len);
    try sb.append(allocator, ",\n  \"viewCount\": ");
    try sb.appendUsize(allocator, schema.views.items.len);
    try sb.append(allocator, ",\n  \"tables\": [");
    let i: usize = 0;
    while (i < schema.tables.items.len) {
        const t = schema.tables.items[i];
        if (i > 0) try sb.append(allocator, ", ");
        try sb.append(allocator, "{ \"schema\": ");
        try sb.appendJsonString(allocator, t.schema);
        try sb.append(allocator, ", \"name\": ");
        try sb.appendJsonString(allocator, t.name);
        try sb.append(allocator, ", \"columnCount\": ");
        try sb.appendUsize(allocator, t.columns.items.len);
        try sb.append(allocator, " }");
        i += 1;
    }
    try sb.append(allocator, "]\n}");
    return try sb.toOwnedSlice(allocator);
}

fn appendStudioTableRef(
    allocator: std.mem.Allocator,
    sb: *SqlBuilder,
    dialect: Dialect,
    schema: []const u8,
    table: []const u8,
): !void {
    if (dialect == .postgresql or dialect == .gel) {
        try sb.appendPgQualified(allocator, schema, table);
    } else {
        try sb.appendBacktickIdent(allocator, table);
    }
}

fn sanitizeFilterOp(op: []const u8): []const u8 {
    const t = trimSpaces(op);
    if (std.mem.eql(u8, t, "=") or
        std.mem.eql(u8, t, "!=") or
        std.mem.eql(u8, t, "<>") or
        std.mem.eql(u8, t, "<") or
        std.mem.eql(u8, t, "<=") or
        std.mem.eql(u8, t, ">") or
        std.mem.eql(u8, t, ">=") or
        eqlIgnoreCase(t, "LIKE") or
        eqlIgnoreCase(t, "ILIKE"))
    {
        return t;
    }
    return "=";
}
