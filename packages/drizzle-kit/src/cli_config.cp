// drizzle.config parsing, connection URL parsing, dialect & credential validation,
// and `defineConfig` helper.
// Ported from drizzle-kit@0.31.11 (src/cli/validations/*.ts, src/index.ts).
const std = @import("std");
import {
    DEFAULT_OUT_DIR,
    DEFAULT_PG_SCHEMA,
    DEFAULT_MIGRATIONS_TABLE,
    DEFAULT_MIGRATIONS_SCHEMA,
    Dialect,
    Driver,
    Prefix,
    CasingType,
    IntrospectCasing,
    SslMode,
    SslOptions,
    DbCredentials,
    MigrationsConfig,
    Config,
    Diagnostic,
    DiagnosticLevel,
    SqlBuilder,
    trimSpaces,
    stripOuterQuotes,
    eqlIgnoreCase,
    startsWithIgnoreCase,
    parseU16Or,
    parseBoolOr,
} from "./types.cp";

// ============================================================================
// Connection URL Parser (postgres://, mysql://, libsql://, file:, :memory:)
// ============================================================================

pub struct ParsedConnectionUrl {
    pub scheme: []const u8 = "",
    pub user: []const u8 = "",
    pub password: []const u8 = "",
    pub host: []const u8 = "",
    pub port: u16 = 0,
    pub database: []const u8 = "",
    pub query: []const u8 = "",
    pub ssl_mode: SslMode = .unset,
    pub is_file_or_memory: bool = false,
    pub valid: bool = false,
}

/// Parses a database connection URL into its constituent parts.
pub fn parseConnectionUrl(url: []const u8): ParsedConnectionUrl {
    const t = trimSpaces(url);
    if (t.len == 0) return ParsedConnectionUrl{};

    // SQLite special forms: `:memory:`, `file:...`, or plain file path
    if (std.mem.eql(u8, t, ":memory:")) {
        return ParsedConnectionUrl{
            .scheme = "sqlite",
            .database = ":memory:",
            .is_file_or_memory = true,
            .valid = true,
        };
    }
    if (startsWithIgnoreCase(t, "file:")) {
        return ParsedConnectionUrl{
            .scheme = "file",
            .database = t["file:".len..],
            .is_file_or_memory = true,
            .valid = t.len > "file:".len,
        };
    }

    const sep = std.mem.indexOf(u8, t, "://") orelse {
        // Treat relative/absolute filesystem path as SQLite file
        return ParsedConnectionUrl{
            .scheme = "file",
            .database = t,
            .is_file_or_memory = true,
            .valid = true,
        };
    };

    const scheme = t[0..sep];
    let rest = t[sep + 3 ..];

    let query: []const u8 = "";
    if (qpos := std.mem.indexOfScalar(u8, rest, '?')) {
        query = rest[qpos + 1 ..];
        rest = rest[0..qpos];
    }

    let authority = rest;
    let database: []const u8 = "";
    if (slash := std.mem.indexOfScalar(u8, rest, '/')) {
        authority = rest[0..slash];
        database = rest[slash + 1 ..];
    }

    let user: []const u8 = "";
    let password: []const u8 = "";
    let host_port = authority;
    if (at := std.mem.lastIndexOfScalar(u8, authority, '@')) {
        const userinfo = authority[0..at];
        host_port = authority[at + 1 ..];
        if (colon := std.mem.indexOfScalar(u8, userinfo, ':')) {
            user = userinfo[0..colon];
            password = userinfo[colon + 1 ..];
        } else {
            user = userinfo;
        }
    }

    let host = host_port;
    let port: u16 = 0;
    if (host_port.len > 0 and host_port[0] == '[') {
        // IPv6 host `[::1]:5432`
        if (rb := std.mem.indexOfScalar(u8, host_port, ']')) {
            host = host_port[1..rb];
            if (rb + 1 < host_port.len and host_port[rb + 1] == ':') {
                port = parseU16Or(host_port[rb + 2 ..], 0);
            }
        }
    } else if (colon := std.mem.lastIndexOfScalar(u8, host_port, ':')) {
        host = host_port[0..colon];
        port = parseU16Or(host_port[colon + 1 ..], 0);
    }

    // Extract sslmode query parameter if present
    let ssl_mode = SslMode.unset;
    if (query.len > 0) {
        if (sm := extractQueryParam(query, "sslmode")) {
            if (parsed_sm := SslMode.parse(sm)) {
                ssl_mode = parsed_sm;
            }
        }
    }

    return ParsedConnectionUrl{
        .scheme = scheme,
        .user = user,
        .password = password,
        .host = host,
        .port = port,
        .database = database,
        .query = query,
        .ssl_mode = ssl_mode,
        .is_file_or_memory = false,
        .valid = host.len > 0,
    };
}

fn extractQueryParam(query: []const u8, key: []const u8): ([]const u8)? {
    let start: usize = 0;
    while (start <= query.len) {
        const end = std.mem.indexOfScalarPos(u8, query, start, '&') orelse query.len;
        const pair = query[start..end];
        if (eq := std.mem.indexOfScalar(u8, pair, '=')) {
            if (eqlIgnoreCase(pair[0..eq], key)) {
                return pair[eq + 1 ..];
            }
        }
        if (end >= query.len) break;
        start = end + 1;
    }
    return null;
}

// ============================================================================
// Config Validation (per-dialect & per-driver rules)
// ============================================================================

/// Identity helper matching `export function defineConfig(config: Config): Config` in `src/index.ts`.
pub fn defineConfig(cfg: Config): Config {
    return cfg;
}

/// Validates a `Config` for a given command (whether DB credentials are required).
pub fn validateConfig(
    allocator: std.mem.Allocator,
    cfg: Config,
    requires_db: bool,
): !std.ArrayListUnmanaged(Diagnostic) {
    let diags = std.ArrayListUnmanaged(Diagnostic).empty;
    errdefer diags.deinit(allocator);

    if (cfg.out.len == 0) {
        try diags.append(allocator, Diagnostic{
            .level = .warning,
            .code = "CFG001",
            .message = "Config 'out' is empty; defaulting to './drizzle'",
        });
    }

    // Validate driver compatibility with dialect
    if (cfg.driver != .none) {
        switch (cfg.driver) {
            .d1_http, .expo, .durable_sqlite => {
                if (cfg.dialect != .sqlite) {
                    try diags.append(allocator, Diagnostic{
                        .level = .err,
                        .code = "CFG002",
                        .message = "SQLite driver (d1-http/expo/durable-sqlite) requires dialect 'sqlite'",
                    });
                }
            },
            .aws_data_api, .pglite => {
                if (cfg.dialect != .postgresql) {
                    try diags.append(allocator, Diagnostic{
                        .level = .err,
                        .code = "CFG003",
                        .message = "PostgreSQL driver (aws-data-api/pglite) requires dialect 'postgresql'",
                    });
                }
            },
            .none => {},
        }
    }

    if (requires_db) {
        try validateDbCredentials(allocator, &diags, cfg.dialect, cfg.driver, cfg.db_credentials);
    }

    return diags;
}

/// Validates database credentials for the configured dialect and driver.
pub fn validateDbCredentials(
    allocator: std.mem.Allocator,
    diags: *std.ArrayListUnmanaged(Diagnostic),
    dialect: Dialect,
    driver: Driver,
    creds: DbCredentials,
): !void {
    if (driver == .d1_http) {
        if (!creds.hasD1Credentials()) {
            try diags.append(allocator, Diagnostic{
                .level = .err,
                .code = "CRED001",
                .message = "d1-http driver requires accountId, databaseId, and token in dbCredentials",
            });
        }
        return;
    }
    if (driver == .aws_data_api) {
        if (!creds.hasAwsDataApiCredentials()) {
            try diags.append(allocator, Diagnostic{
                .level = .err,
                .code = "CRED002",
                .message = "aws-data-api driver requires database, secretArn, and resourceArn in dbCredentials",
            });
        }
        return;
    }

    switch (dialect) {
        .postgresql => {
            if (!creds.hasUrl() and !creds.hasHostAndDb()) {
                try diags.append(allocator, Diagnostic{
                    .level = .err,
                    .code = "CRED003",
                    .message = "PostgreSQL dbCredentials require either 'url' or ('host' + 'database')",
                });
            } else if (creds.hasUrl()) {
                const parsed = parseConnectionUrl(creds.url);
                if (!parsed.valid or (!eqlIgnoreCase(parsed.scheme, "postgres") and !eqlIgnoreCase(parsed.scheme, "postgresql"))) {
                    try diags.append(allocator, Diagnostic{
                        .level = .warning,
                        .code = "CRED004",
                        .message = "PostgreSQL url should use 'postgres://' or 'postgresql://' scheme",
                    });
                }
            }
        },
        .mysql, .singlestore => {
            if (!creds.hasUrl() and !creds.hasHostAndDb()) {
                try diags.append(allocator, Diagnostic{
                    .level = .err,
                    .code = "CRED005",
                    .message = "MySQL/SingleStore dbCredentials require either 'url' or ('host' + 'database')",
                });
            }
        },
        .sqlite => {
            if (!creds.hasUrl()) {
                try diags.append(allocator, Diagnostic{
                    .level = .err,
                    .code = "CRED006",
                    .message = "SQLite dbCredentials require 'url' (file path or ':memory:')",
                });
            }
        },
        .turso => {
            if (!creds.hasUrl()) {
                try diags.append(allocator, Diagnostic{
                    .level = .err,
                    .code = "CRED007",
                    .message = "Turso dbCredentials require 'url' (libsql:// or file:)",
                });
            }
        },
        .gel => {
            // Gel can use GEL_DSN / GEL_INSTANCE env vars or empty dbCredentials
        },
    }
}

/// Parses a lightweight JSON/key-value `drizzle.config` text into a `Config`.
pub fn parseConfigJson(json: []const u8): Config {
    let cfg = Config.defaultFor(.postgresql);

    if (d := findJsonStr(json, "dialect")) {
        if (parsed_d := Dialect.parse(d)) {
            cfg.dialect = parsed_d;
        }
    }
    if (drv := findJsonStr(json, "driver")) {
        if (parsed_drv := Driver.parse(drv)) {
            cfg.driver = parsed_drv;
        }
    }
    if (o := findJsonStr(json, "out")) {
        cfg.out = o;
    }
    if (cs := findJsonStr(json, "casing")) {
        if (parsed_cs := CasingType.parse(cs)) {
            cfg.casing = parsed_cs;
        }
    }
    if (bp := findJsonRaw(json, "breakpoints")) {
        cfg.breakpoints = parseBoolOr(bp, true);
    }
    if (vb := findJsonRaw(json, "verbose")) {
        cfg.verbose = parseBoolOr(vb, false);
    }
    if (st := findJsonRaw(json, "strict")) {
        cfg.strict = parseBoolOr(st, false);
    }
    if (url := findJsonStr(json, "url")) {
        cfg.db_credentials.url = url;
    }
    if (host := findJsonStr(json, "host")) {
        cfg.db_credentials.host = host;
    }
    if (db := findJsonStr(json, "database")) {
        cfg.db_credentials.database = db;
    }
    if (user := findJsonStr(json, "user")) {
        cfg.db_credentials.user = user;
    }
    if (port_s := findJsonRaw(json, "port")) {
        cfg.db_credentials.port = parseU16Or(port_s, cfg.dialect.defaultPort());
    }
    if (tbl := findJsonStr(json, "table")) {
        cfg.migrations.table = tbl;
    }
    if (pfx := findJsonStr(json, "prefix")) {
        if (parsed_pfx := Prefix.parse(pfx)) {
            cfg.migrations.prefix = parsed_pfx;
        }
    }

    return cfg;
}

/// Serializes a `Config` into formatted JSON for inspection or debugging.
pub fn configToJson(allocator: std.mem.Allocator, cfg: Config): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, "{\n  \"dialect\": ");
    try sb.appendJsonString(allocator, cfg.dialect.asStr());
    if (cfg.driver != .none) {
        try sb.append(allocator, ",\n  \"driver\": ");
        try sb.appendJsonString(allocator, cfg.driver.asStr());
    }
    try sb.append(allocator, ",\n  \"out\": ");
    try sb.appendJsonString(allocator, cfg.effectiveOut());
    try sb.append(allocator, ",\n  \"breakpoints\": ");
    try sb.appendBool(allocator, cfg.breakpoints);
    try sb.append(allocator, ",\n  \"verbose\": ");
    try sb.appendBool(allocator, cfg.verbose);
    try sb.append(allocator, ",\n  \"strict\": ");
    try sb.appendBool(allocator, cfg.strict);
    if (cfg.casing != .none) {
        try sb.append(allocator, ",\n  \"casing\": ");
        try sb.appendJsonString(allocator, cfg.casing.asStr());
    }
    try sb.append(allocator, ",\n  \"migrations\": {\n    \"table\": ");
    try sb.appendJsonString(allocator, cfg.effectiveMigrationsTable());
    try sb.append(allocator, ",\n    \"schema\": ");
    try sb.appendJsonString(allocator, cfg.effectiveMigrationsSchema());
    try sb.append(allocator, ",\n    \"prefix\": ");
    try sb.appendJsonString(allocator, cfg.migrations.prefix.asStr());
    try sb.append(allocator, "\n  }\n}");
    return try sb.toOwnedSlice(allocator);
}

fn findJsonStr(json: []const u8, field: []const u8): ([]const u8)? {
    let i: usize = 0;
    while (i + field.len + 2 < json.len) {
        if (json[i] == '"' and
            std.mem.eql(u8, json[i + 1 .. i + 1 + field.len], field) and
            json[i + 1 + field.len] == '"')
        {
            let p = i + 2 + field.len;
            while (p < json.len and (json[p] == ' ' or json[p] == '\t' or json[p] == ':')) p += 1;
            if (p < json.len and json[p] == '"') {
                const start = p + 1;
                let end = start;
                while (end < json.len and json[end] != '"') {
                    if (json[end] == '\\') {
                        end += 2;
                        continue;
                    }
                    end += 1;
                }
                if (end < json.len) return json[start..end];
            }
        }
        i += 1;
    }
    return null;
}

fn findJsonRaw(json: []const u8, field: []const u8): ([]const u8)? {
    let i: usize = 0;
    while (i + field.len + 2 < json.len) {
        if (json[i] == '"' and
            std.mem.eql(u8, json[i + 1 .. i + 1 + field.len], field) and
            json[i + 1 + field.len] == '"')
        {
            let p = i + 2 + field.len;
            while (p < json.len and (json[p] == ' ' or json[p] == '\t' or json[p] == ':')) p += 1;
            const start = p;
            while (p < json.len and json[p] != ',' and json[p] != '}' and json[p] != '\n') p += 1;
            return trimSpaces(json[start..p]);
        }
        i += 1;
    }
    return null;
}
