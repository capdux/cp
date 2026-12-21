// Database connection descriptor resolver, driver selector, URL builder/redactor,
// SSL/TLS parameter resolution, and health-check SQL helpers across all drizzle-kit drivers.
// Ported from drizzle-kit@0.31.11 (src/cli/connections.ts).
const std = @import("std");
import {
    Dialect,
    Driver,
    SslMode,
    DbCredentials,
    SqlBuilder,
    eqlIgnoreCase,
    startsWithIgnoreCase,
} from "./types.cp";
import { parseConnectionUrl } from "./cli_config.cp";

// ============================================================================
// Resolved Driver Kind (mirrors drizzle-kit's automatic driver detection)
// ============================================================================

pub enum ResolvedDriver {
    pg,
    postgres_js,
    neon_http,
    vercel_postgres,
    pglite,
    aws_data_api_pg,
    mysql2,
    planetscale,
    tidb,
    better_sqlite3,
    libsql,
    d1_http,
    expo_sqlite,
    durable_sqlite,
    singlestore,
    gel,

    pub fn packageName(): []const u8 {
        return switch (_) {
            .pg => "pg",
            .postgres_js => "postgres",
            .neon_http => "@neondatabase/serverless",
            .vercel_postgres => "@vercel/postgres",
            .pglite => "@electric-sql/pglite",
            .aws_data_api_pg => "@aws-sdk/client-rds-data",
            .mysql2 => "mysql2",
            .planetscale => "@planetscale/database",
            .tidb => "@tidbcloud/serverless",
            .better_sqlite3 => "better-sqlite3",
            .libsql => "@libsql/client",
            .d1_http => "cloudflare-d1-http",
            .expo_sqlite => "expo-sqlite",
            .durable_sqlite => "cloudflare-durable-sqlite",
            .singlestore => "mysql2",
            .gel => "gel",
        };
    }

    pub fn healthCheckSql(): []const u8 {
        return switch (_) {
            .gel => "SELECT 1;",
            else => "SELECT 1;",
        };
    }

    pub fn isHttpDriver(): bool {
        return switch (_) {
            .neon_http, .vercel_postgres, .aws_data_api_pg, .planetscale, .tidb, .d1_http => true,
            else => false,
        };
    }

    pub fn isEmbeddedDriver(): bool {
        return switch (_) {
            .pglite, .better_sqlite3, .expo_sqlite, .durable_sqlite => true,
            else => false,
        };
    }
}

pub struct ConnectionDescriptor {
    pub dialect: Dialect = .postgresql,
    pub driver: ResolvedDriver = .pg,
    pub host: []const u8 = "127.0.0.1",
    pub port: u16 = 5432,
    pub user: []const u8 = "",
    pub database: []const u8 = "",
    pub ssl_mode: SslMode = .unset,
    pub is_local_file: bool = false,
    pub file_path: []const u8 = "",
}

/// Selects the optimal `ResolvedDriver` for a `(Dialect, Driver, DbCredentials)` tuple.
pub fn resolveDriver(dialect: Dialect, driver: Driver, creds: DbCredentials): ResolvedDriver {
    if (driver == .pglite) return .pglite;
    if (driver == .aws_data_api) return .aws_data_api_pg;
    if (driver == .d1_http) return .d1_http;
    if (driver == .expo) return .expo_sqlite;
    if (driver == .durable_sqlite) return .durable_sqlite;

    return switch (dialect) {
        .postgresql => blk: {
            if (creds.hasUrl()) {
                if (std.mem.indexOf(u8, creds.url, "neon.tech") != null) break :blk .neon_http;
                if (std.mem.indexOf(u8, creds.url, "vercel-storage.com") != null) break :blk .vercel_postgres;
            }
            break :blk .pg;
        },
        .mysql => blk: {
            if (creds.hasUrl()) {
                if (std.mem.indexOf(u8, creds.url, "psdb.cloud") != null) break :blk .planetscale;
                if (std.mem.indexOf(u8, creds.url, "tidbcloud.com") != null) break :blk .tidb;
            }
            break :blk .mysql2;
        },
        .sqlite => blk: {
            if (creds.hasUrl() and (startsWithIgnoreCase(creds.url, "libsql://") or
                startsWithIgnoreCase(creds.url, "https://")))
            {
                break :blk .libsql;
            }
            break :blk .better_sqlite3;
        },
        .turso => .libsql,
        .singlestore => .singlestore,
        .gel => .gel,
    };
}

/// Builds a normalized `ConnectionDescriptor` from dialect, driver, and credentials.
pub fn resolveConnectionDescriptor(
    dialect: Dialect,
    driver: Driver,
    creds: DbCredentials,
): ConnectionDescriptor {
    const resolved = resolveDriver(dialect, driver, creds);
    let desc = ConnectionDescriptor{
        .dialect = dialect,
        .driver = resolved,
        .port = dialect.defaultPort(),
        .ssl_mode = creds.ssl.mode,
    };

    if (creds.hasUrl()) {
        const parsed = parseConnectionUrl(creds.url);
        if (parsed.is_file_or_memory) {
            desc.is_local_file = true;
            desc.file_path = parsed.database;
            desc.database = parsed.database;
            desc.host = "";
            desc.port = 0;
        } else {
            if (parsed.host.len > 0) desc.host = parsed.host;
            if (parsed.port > 0) desc.port = parsed.port;
            if (parsed.user.len > 0) desc.user = parsed.user;
            if (parsed.database.len > 0) desc.database = parsed.database;
            if (parsed.ssl_mode != .unset) desc.ssl_mode = parsed.ssl_mode;
        }
    } else {
        if (creds.host.len > 0) desc.host = creds.host;
        if (creds.port > 0) desc.port = creds.port;
        if (creds.user.len > 0) desc.user = creds.user;
        if (creds.database.len > 0) desc.database = creds.database;
    }

    return desc;
}

/// Redacts sensitive passwords and query tokens from a connection URL for safe CLI logging.
pub fn redactConnectionUrl(allocator: std.mem.Allocator, url: []const u8): ![]u8 {
    const scheme_sep_opt = std.mem.indexOf(u8, url, "://");
    if (scheme_sep_opt == null) return try unsafe { allocator.dupe(u8, url) };
    const after_scheme = scheme_sep_opt.? + 3;

    const at_pos_opt = std.mem.indexOfScalarPos(u8, url, after_scheme, '@');
    if (at_pos_opt == null) return try unsafe { allocator.dupe(u8, url) };
    const at_pos = at_pos_opt.?;

    const userinfo = url[after_scheme..at_pos];
    const colon_opt = std.mem.indexOfScalar(u8, userinfo, ':');
    if (colon_opt == null) return try unsafe { allocator.dupe(u8, url) };
    const colon = colon_opt.?;

    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, url[0 .. after_scheme + colon + 1]);
    try sb.append(allocator, "****");
    try sb.append(allocator, url[at_pos..]);
    return try sb.toOwnedSlice(allocator);
}

/// Builds a connection URL string from structured `DbCredentials`.
pub fn buildConnectionUrl(
    allocator: std.mem.Allocator,
    dialect: Dialect,
    creds: DbCredentials,
): ![]u8 {
    if (creds.hasUrl()) return try unsafe { allocator.dupe(u8, creds.url) };

    const scheme: []const u8 = switch (dialect) {
        .postgresql => "postgresql",
        .mysql => "mysql",
        .singlestore => "mysql",
        .turso => "libsql",
        .gel => "gel",
        .sqlite => "file",
    };

    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);

    if (dialect == .sqlite) {
        try sb.append(allocator, "file:");
        try sb.append(allocator, if (creds.database.len > 0) creds.database else ":memory:");
        return try sb.toOwnedSlice(allocator);
    }

    try sb.append(allocator, scheme);
    try sb.append(allocator, "://");
    if (creds.user.len > 0) {
        try sb.append(allocator, creds.user);
        if (creds.password.len > 0) {
            try sb.appendByte(allocator, ':');
            try sb.append(allocator, creds.password);
        }
        try sb.appendByte(allocator, '@');
    }
    try sb.append(allocator, if (creds.host.len > 0) creds.host else "127.0.0.1");
    const port = if (creds.port > 0) creds.port else dialect.defaultPort();
    if (port > 0) {
        try sb.appendByte(allocator, ':');
        try sb.appendUsize(allocator, port);
    }
    if (creds.database.len > 0) {
        try sb.appendByte(allocator, '/');
        try sb.append(allocator, creds.database);
    }
    if (creds.ssl.mode != .unset and creds.ssl.mode != .custom) {
        try sb.append(allocator, "?sslmode=");
        try sb.append(allocator, creds.ssl.mode.asStr());
    }
    return try sb.toOwnedSlice(allocator);
}
