// Core types, dialects, configuration structures, SQL string builder,
// casing utilities, glob filtering, UUID/hash utilities, and journal models.
// Ported from drizzle-kit@0.31.11 (src/global.ts, src/utils.ts, src/cli/validations/common.ts).
const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";

pub const DRIZZLE_KIT_VERSION: []const u8 = "0.31.11";
pub const BREAKPOINT: []const u8 = "--> statement-breakpoint\n";
pub const ORIGIN_UUID: []const u8 = "00000000-0000-0000-0000-000000000000";

pub const PG_SNAPSHOT_VERSION: []const u8 = "7";
pub const MYSQL_SNAPSHOT_VERSION: []const u8 = "5";
pub const SQLITE_SNAPSHOT_VERSION: []const u8 = "6";
pub const SINGLESTORE_SNAPSHOT_VERSION: []const u8 = "1";
pub const GEL_SNAPSHOT_VERSION: []const u8 = "1";

pub const DEFAULT_OUT_DIR: []const u8 = "./drizzle";
pub const DEFAULT_MIGRATIONS_TABLE: []const u8 = "__drizzle_migrations";
pub const DEFAULT_MIGRATIONS_SCHEMA: []const u8 = "drizzle";
pub const DEFAULT_PG_SCHEMA: []const u8 = "public";
pub const DEFAULT_STUDIO_HOST: []const u8 = "127.0.0.1";
pub const DEFAULT_STUDIO_PORT: u16 = 4983;

// ============================================================================
// Dialect, Driver, Prefix, and Casing Enums
// ============================================================================

/// Database dialects supported by drizzle-kit@0.31.11.
pub enum Dialect {
    postgresql,
    mysql,
    sqlite,
    turso,
    singlestore,
    gel,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .postgresql => "postgresql",
            .mysql => "mysql",
            .sqlite => "sqlite",
            .turso => "turso",
            .singlestore => "singlestore",
            .gel => "gel",
        };
    }

    pub fn snapshotVersion(): []const u8 {
        return switch (_) {
            .postgresql => PG_SNAPSHOT_VERSION,
            .mysql => MYSQL_SNAPSHOT_VERSION,
            .sqlite, .turso => SQLITE_SNAPSHOT_VERSION,
            .singlestore => SINGLESTORE_SNAPSHOT_VERSION,
            .gel => GEL_SNAPSHOT_VERSION,
        };
    }

    pub fn journalDialect(): []const u8 {
        return switch (_) {
            .postgresql => "postgresql",
            .mysql => "mysql",
            .sqlite, .turso => "sqlite",
            .singlestore => "singlestore",
            .gel => "gel",
        };
    }

    pub fn quoteChar(): u8 {
        return switch (_) {
            .postgresql, .gel => '"',
            .mysql, .sqlite, .turso, .singlestore => '`',
        };
    }

    pub fn supportsSchemas(): bool {
        return switch (_) {
            .postgresql, .gel => true,
            else => false,
        };
    }

    pub fn supportsMultipleAlterInOneTx(): bool {
        return switch (_) {
            .postgresql, .gel => true,
            else => false,
        };
    }

    pub fn defaultPort(): u16 {
        return switch (_) {
            .postgresql => 5432,
            .mysql => 3306,
            .singlestore => 3306,
            .gel => 5656,
            .sqlite, .turso => 0,
        };
    }

    pub static fn parse(s: []const u8): Dialect? {
        if (eqlIgnoreCase(s, "postgresql") or eqlIgnoreCase(s, "pg") or eqlIgnoreCase(s, "postgres")) {
            return .postgresql;
        }
        if (eqlIgnoreCase(s, "mysql") or eqlIgnoreCase(s, "mysql2")) {
            return .mysql;
        }
        if (eqlIgnoreCase(s, "sqlite") or eqlIgnoreCase(s, "sqlite3") or eqlIgnoreCase(s, "better-sqlite")) {
            return .sqlite;
        }
        if (eqlIgnoreCase(s, "turso") or eqlIgnoreCase(s, "libsql")) {
            return .turso;
        }
        if (eqlIgnoreCase(s, "singlestore")) {
            return .singlestore;
        }
        if (eqlIgnoreCase(s, "gel") or eqlIgnoreCase(s, "edgedb")) {
            return .gel;
        }
        return null;
    }
}

/// Optional specialized database drivers supported by drizzle-kit.
pub enum Driver {
    none,
    d1_http,
    expo,
    aws_data_api,
    pglite,
    durable_sqlite,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .none => "",
            .d1_http => "d1-http",
            .expo => "expo",
            .aws_data_api => "aws-data-api",
            .pglite => "pglite",
            .durable_sqlite => "durable-sqlite",
        };
    }

    pub static fn parse(s: []const u8): Driver? {
        if (s.len == 0) return .none;
        if (eqlIgnoreCase(s, "d1-http")) return .d1_http;
        if (eqlIgnoreCase(s, "expo")) return .expo;
        if (eqlIgnoreCase(s, "aws-data-api")) return .aws_data_api;
        if (eqlIgnoreCase(s, "pglite")) return .pglite;
        if (eqlIgnoreCase(s, "durable-sqlite")) return .durable_sqlite;
        return null;
    }
}

/// Migration file prefix mode.
pub enum Prefix {
    index,
    timestamp,
    supabase,
    unix,
    none,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .index => "index",
            .timestamp => "timestamp",
            .supabase => "supabase",
            .unix => "unix",
            .none => "none",
        };
    }

    pub static fn parse(s: []const u8): Prefix? {
        if (eqlIgnoreCase(s, "index")) return .index;
        if (eqlIgnoreCase(s, "timestamp")) return .timestamp;
        if (eqlIgnoreCase(s, "supabase")) return .supabase;
        if (eqlIgnoreCase(s, "unix")) return .unix;
        if (eqlIgnoreCase(s, "none")) return .none;
        return null;
    }
}

/// Column/table identifier casing transformation mode.
pub enum CasingType {
    none,
    camel_case,
    snake_case,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .none => "",
            .camel_case => "camelCase",
            .snake_case => "snake_case",
        };
    }

    pub static fn parse(s: []const u8): CasingType? {
        if (s.len == 0) return .none;
        if (std.mem.eql(u8, s, "camelCase")) return .camel_case;
        if (std.mem.eql(u8, s, "snake_case")) return .snake_case;
        return null;
    }
}

/// Introspection output identifier casing mode.
pub enum IntrospectCasing {
    camel,
    preserve,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .camel => "camel",
            .preserve => "preserve",
        };
    }

    pub static fn parse(s: []const u8): IntrospectCasing? {
        if (eqlIgnoreCase(s, "camel")) return .camel;
        if (eqlIgnoreCase(s, "preserve")) return .preserve;
        return null;
    }
}

/// SSL mode for PostgreSQL/MySQL/SingleStore connections.
pub enum SslMode {
    unset,
    disable,
    allow,
    prefer,
    require,
    verify_ca,
    verify_full,
    custom,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .unset => "",
            .disable => "disable",
            .allow => "allow",
            .prefer => "prefer",
            .require => "require",
            .verify_ca => "verify-ca",
            .verify_full => "verify-full",
            .custom => "custom",
        };
    }

    pub static fn parse(s: []const u8): SslMode? {
        if (s.len == 0) return .unset;
        if (eqlIgnoreCase(s, "false") or eqlIgnoreCase(s, "disable")) return .disable;
        if (eqlIgnoreCase(s, "allow")) return .allow;
        if (eqlIgnoreCase(s, "prefer")) return .prefer;
        if (eqlIgnoreCase(s, "true") or eqlIgnoreCase(s, "require")) return .require;
        if (eqlIgnoreCase(s, "verify-ca")) return .verify_ca;
        if (eqlIgnoreCase(s, "verify-full")) return .verify_full;
        return null;
    }
}

// ============================================================================
// Configuration Structures
// ============================================================================

pub struct SslOptions {
    pub mode: SslMode = .unset,
    pub pfx: []const u8 = "",
    pub key: []const u8 = "",
    pub passphrase: []const u8 = "",
    pub cert: []const u8 = "",
    pub ca: []const u8 = "",
    pub crl: []const u8 = "",
    pub ciphers: []const u8 = "",
    pub reject_unauthorized: bool = true,
}

pub struct DbCredentials {
    pub url: []const u8 = "",
    pub host: []const u8 = "",
    pub port: u16 = 0,
    pub user: []const u8 = "",
    pub password: []const u8 = "",
    pub database: []const u8 = "",
    pub auth_token: []const u8 = "",
    pub account_id: []const u8 = "",
    pub database_id: []const u8 = "",
    pub token: []const u8 = "",
    pub secret_arn: []const u8 = "",
    pub resource_arn: []const u8 = "",
    pub ssl: SslOptions = SslOptions{},

    pub fn hasUrl(): bool {
        return _.url.len > 0;
    }

    pub fn hasHostAndDb(): bool {
        return _.host.len > 0 and _.database.len > 0;
    }

    pub fn hasD1Credentials(): bool {
        return _.account_id.len > 0 and _.database_id.len > 0 and _.token.len > 0;
    }

    pub fn hasAwsDataApiCredentials(): bool {
        return _.database.len > 0 and _.secret_arn.len > 0 and _.resource_arn.len > 0;
    }
}

pub struct MigrationsConfig {
    pub table: []const u8 = DEFAULT_MIGRATIONS_TABLE,
    pub schema: []const u8 = DEFAULT_MIGRATIONS_SCHEMA,
    pub prefix: Prefix = .index,
}

pub struct RolesConfig {
    pub enabled: bool = false,
    pub provider: []const u8 = "",
    pub exclude: []const []const u8 = &.{},
    pub include: []const []const u8 = &.{},

    pub fn isRoleIncluded(role_name: []const u8): bool {
        if (!_.enabled) return false;
        for (ex of _.exclude) {
            if (std.mem.eql(u8, ex, role_name)) return false;
        }
        if (_.include.len > 0) {
            for (inc of _.include) {
                if (std.mem.eql(u8, inc, role_name)) return true;
            }
            return false;
        }
        if (eqlIgnoreCase(_.provider, "supabase")) {
            return !isSupabaseSystemRole(role_name);
        }
        if (eqlIgnoreCase(_.provider, "neon")) {
            return !isNeonSystemRole(role_name);
        }
        return true;
    }
}

pub struct EntitiesConfig {
    pub roles: RolesConfig = RolesConfig{},
}

pub struct IntrospectConfig {
    pub casing: IntrospectCasing = .camel,
}

pub struct Config {
    pub dialect: Dialect = .postgresql,
    pub driver: Driver = .none,
    pub out: []const u8 = DEFAULT_OUT_DIR,
    pub schema: []const []const u8 = &.{},
    pub breakpoints: bool = true,
    pub tables_filter: []const []const u8 = &.{},
    pub extensions_filters: []const []const u8 = &.{},
    pub schema_filter: []const []const u8 = &.{DEFAULT_PG_SCHEMA},
    pub verbose: bool = false,
    pub strict: bool = false,
    pub casing: CasingType = .none,
    pub migrations: MigrationsConfig = MigrationsConfig{},
    pub introspect: IntrospectConfig = IntrospectConfig{},
    pub entities: EntitiesConfig = EntitiesConfig{},
    pub db_credentials: DbCredentials = DbCredentials{},

    pub static fn defaultFor(dialect: Dialect): Config {
        return Config{
            .dialect = dialect,
            .out = DEFAULT_OUT_DIR,
            .breakpoints = true,
            .schema_filter = &.{DEFAULT_PG_SCHEMA},
            .migrations = MigrationsConfig{},
        };
    }

    pub fn effectiveOut(): []const u8 {
        if (_.out.len == 0) return DEFAULT_OUT_DIR;
        return _.out;
    }

    pub fn effectiveMigrationsTable(): []const u8 {
        if (_.migrations.table.len == 0) return DEFAULT_MIGRATIONS_TABLE;
        return _.migrations.table;
    }

    pub fn effectiveMigrationsSchema(): []const u8 {
        if (_.migrations.schema.len == 0) return DEFAULT_MIGRATIONS_SCHEMA;
        return _.migrations.schema;
    }
}

// ============================================================================
// Migration Journal & Metadata Models
// ============================================================================

pub struct JournalEntry {
    pub idx: usize = 0,
    pub version: []const u8 = PG_SNAPSHOT_VERSION,
    pub when: i64 = 0,
    pub tag: []const u8 = "",
    pub breakpoints: bool = true,
}

pub struct Journal {
    pub version: []const u8 = PG_SNAPSHOT_VERSION,
    pub dialect: []const u8 = "postgresql",
    pub entries: ManagedVec<JournalEntry> = ManagedVec<JournalEntry>.init(std.heap.smp_allocator),

    pub static fn init(dialect: Dialect): Journal {
        return Journal{
            .version = dialect.snapshotVersion(),
            .dialect = dialect.journalDialect(),
            .entries = ManagedVec<JournalEntry>.init(std.heap.smp_allocator),
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.entries.deinit();
    }

    pub fn addEntry(*_, allocator: std.mem.Allocator, entry: JournalEntry): !void {
        if (_.entries.buf.len == 0) _.entries.alloc = allocator;
        try _.entries.push(entry);
    }

    pub fn lastEntry(): JournalEntry? {
        if (_.entries.items.len == 0) return null;
        return _.entries.items[_.entries.items.len - 1];
    }

    pub fn nextIndex(): usize {
        if (_.entries.items.len == 0) return 0;
        return _.entries.items[_.entries.items.len - 1].idx + 1;
    }

    pub fn findByTag(tag: []const u8): JournalEntry? {
        for (entry of _.entries.items) {
            if (std.mem.eql(u8, entry.tag, tag)) return entry;
        }
        return null;
    }

    pub fn popLast(*_): JournalEntry? {
        if (_.entries.items.len == 0) return null;
        return _.entries.pop();
    }
}

pub struct MigrationMeta {
    pub prefix: []const u8 = "",
    pub suffix: []const u8 = "",
    pub tag: []const u8 = "",
    pub idx: usize = 0,
    pub when: i64 = 0,
    pub hash: []const u8 = "",
    pub sql: []const u8 = "",
    pub breakpoints: bool = true,
}

/// Key-value string pair used across snapshot rename maps, options, and metadata.
pub struct StringPair {
    pub key: []const u8 = "",
    pub value: []const u8 = "",
}

/// Snapshot `_meta` tracking renamed tables, columns, and schemas.
pub struct SnapshotMeta {
    pub tables: ManagedVec<StringPair> = ManagedVec<StringPair>.init(std.heap.smp_allocator),
    pub columns: ManagedVec<StringPair> = ManagedVec<StringPair>.init(std.heap.smp_allocator),
    pub schemas: ManagedVec<StringPair> = ManagedVec<StringPair>.init(std.heap.smp_allocator),

    pub static fn init(): SnapshotMeta {
        return SnapshotMeta{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.tables.deinit();
        _.columns.deinit();
        _.schemas.deinit();
    }

    pub fn putTable(*_, allocator: std.mem.Allocator, key: []const u8, val: []const u8): !void {
        for (*item of _.tables.items) {
            if (std.mem.eql(u8, item.key, key)) {
                item.value = val;
                return;
            }
        }
        if (_.tables.buf.len == 0) _.tables.alloc = allocator;
        try _.tables.push(StringPair{ .key = key, .value = val });
    }

    pub fn putColumn(*_, allocator: std.mem.Allocator, key: []const u8, val: []const u8): !void {
        for (*item of _.columns.items) {
            if (std.mem.eql(u8, item.key, key)) {
                item.value = val;
                return;
            }
        }
        if (_.columns.buf.len == 0) _.columns.alloc = allocator;
        try _.columns.push(StringPair{ .key = key, .value = val });
    }

    pub fn putSchema(*_, allocator: std.mem.Allocator, key: []const u8, val: []const u8): !void {
        for (*item of _.schemas.items) {
            if (std.mem.eql(u8, item.key, key)) {
                item.value = val;
                return;
            }
        }
        if (_.schemas.buf.len == 0) _.schemas.alloc = allocator;
        try _.schemas.push(StringPair{ .key = key, .value = val });
    }

    pub fn getTable(key: []const u8): ([]const u8)? {
        for (item of _.tables.items) {
            if (std.mem.eql(u8, item.key, key)) return item.value;
        }
        return null;
    }

    pub fn getColumn(key: []const u8): ([]const u8)? {
        for (item of _.columns.items) {
            if (std.mem.eql(u8, item.key, key)) return item.value;
        }
        return null;
    }

    pub fn getSchema(key: []const u8): ([]const u8)? {
        for (item of _.schemas.items) {
            if (std.mem.eql(u8, item.key, key)) return item.value;
        }
        return null;
    }
}

// ============================================================================
// SqlBuilder — High-performance SQL & JSON String Builder
// ============================================================================

pub struct SqlBuilder {
    pub buf: OwnedBytes = OwnedBytes.init(std.heap.smp_allocator),

    pub static fn init(): SqlBuilder {
        return SqlBuilder{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.buf.deinit();
    }

    pub fn clear(*_) {
        _.buf.clearRetainingCapacity();
    }

    pub fn len(): usize {
        return _.buf.items.len;
    }

    pub fn items(): []const u8 {
        return _.buf.items;
    }

    pub fn append(*_, allocator: std.mem.Allocator, s: []const u8): !void {
        if (_.buf.buf.len == 0) _.buf.alloc = allocator;
        try _.buf.appendSlice(s);
    }

    pub fn appendByte(*_, allocator: std.mem.Allocator, b: u8): !void {
        if (_.buf.buf.len == 0) _.buf.alloc = allocator;
        try _.buf.appendByte(b);
    }

    pub fn appendInt(*_, allocator: std.mem.Allocator, v: i64): !void {
        let tmp: [32]u8 = undefined;
        const s = std.fmt.bufPrint(&tmp, "{d}", .{v}) catch return error.OutOfMemory;
        if (_.buf.buf.len == 0) _.buf.alloc = allocator;
        try _.buf.appendSlice(s);
    }

    pub fn appendUsize(*_, allocator: std.mem.Allocator, v: usize): !void {
        let tmp: [32]u8 = undefined;
        const s = std.fmt.bufPrint(&tmp, "{d}", .{v}) catch return error.OutOfMemory;
        if (_.buf.buf.len == 0) _.buf.alloc = allocator;
        try _.buf.appendSlice(s);
    }

    pub fn appendBool(*_, allocator: std.mem.Allocator, v: bool): !void {
        if (_.buf.buf.len == 0) _.buf.alloc = allocator;
        try _.buf.appendSlice(if (v) "true" else "false");
    }

    /// Appends a PostgreSQL double-quoted identifier with internal `"` escaped as `""`.
    pub fn appendPgIdent(*_, allocator: std.mem.Allocator, ident: []const u8): !void {
        if (_.buf.buf.len == 0) _.buf.alloc = allocator;
        try _.buf.appendByte('"');
        for (c of ident) {
            if (c == '"') {
                try _.buf.appendSlice("\"\"");
            } else {
                try _.buf.appendByte(c);
            }
        }
        try _.buf.appendByte('"');
    }

    /// Appends a schema-qualified PostgreSQL identifier: `"schema"."name"`.
    pub fn appendPgQualified(*_, allocator: std.mem.Allocator, schema: []const u8, name: []const u8): !void {
        const eff_schema = if (schema.len == 0) DEFAULT_PG_SCHEMA else schema;
        try _.appendPgIdent(allocator, eff_schema);
        try _.buf.appendByte('.');
        try _.appendPgIdent(allocator, name);
    }

    /// Appends a backtick-quoted identifier (MySQL, SQLite, SingleStore).
    pub fn appendBacktickIdent(*_, allocator: std.mem.Allocator, ident: []const u8): !void {
        if (_.buf.buf.len == 0) _.buf.alloc = allocator;
        try _.buf.appendByte('`');
        for (c of ident) {
            if (c == '`') {
                try _.buf.appendSlice("``");
            } else {
                try _.buf.appendByte(c);
            }
        }
        try _.buf.appendByte('`');
    }

    /// Appends a dialect-appropriate quoted identifier.
    pub fn appendDialectIdent(*_, allocator: std.mem.Allocator, dialect: Dialect, ident: []const u8): !void {
        if (dialect == .postgresql or dialect == .gel) {
            try _.appendPgIdent(allocator, ident);
        } else {
            try _.appendBacktickIdent(allocator, ident);
        }
    }

    /// Appends a single-quoted SQL string literal with `'` escaped as `''`.
    pub fn appendSqlString(*_, allocator: std.mem.Allocator, val: []const u8): !void {
        if (_.buf.buf.len == 0) _.buf.alloc = allocator;
        try _.buf.appendByte('\'');
        for (c of val) {
            if (c == '\'') {
                try _.buf.appendSlice("''");
            } else {
                try _.buf.appendByte(c);
            }
        }
        try _.buf.appendByte('\'');
    }

    /// Appends a JSON-escaped double-quoted string.
    pub fn appendJsonString(*_, allocator: std.mem.Allocator, val: []const u8): !void {
        if (_.buf.buf.len == 0) _.buf.alloc = allocator;
        try _.buf.appendByte('"');
        for (c of val) {
            switch (c) {
                '"' => try _.buf.appendSlice("\\\""),
                '\\' => try _.buf.appendSlice("\\\\"),
                '\n' => try _.buf.appendSlice("\\n"),
                '\r' => try _.buf.appendSlice("\\r"),
                '\t' => try _.buf.appendSlice("\\t"),
                else => {
                    if (c < 0x20) {
                        let esc: [6]u8 = undefined;
                        const s = std.fmt.bufPrint(&esc, "\\u{x:0>4}", .{c}) catch return error.OutOfMemory;
                        try _.buf.appendSlice(s);
                    } else {
                        try _.buf.appendByte(c);
                    }
                },
            }
        }
        try _.buf.appendByte('"');
    }

    pub fn toOwnedSlice(*_, allocator: std.mem.Allocator): ![]u8 {
        if (_.buf.buf.len == 0) _.buf.alloc = allocator;
        return try _.buf.toOwnedSlice();
    }
}

/// Joins SQL statements with optional `--> statement-breakpoint\n` markers.
pub fn joinStatementsWithBreakpoints(
    allocator: std.mem.Allocator,
    statements: []const []const u8,
    breakpoints: bool,
): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    let i: usize = 0;
    while (i < statements.len) {
        const stmt = statements[i];
        const trimmed = trimSpaces(stmt);
        if (trimmed.len == 0) {
            i += 1;
            continue;
        }
        if (sb.len() > 0) {
            if (breakpoints) {
                try sb.append(allocator, BREAKPOINT);
            } else {
                try sb.appendByte(allocator, '\n');
            }
        }
        try sb.append(allocator, trimmed);
        if (trimmed[trimmed.len - 1] != ';') {
            try sb.appendByte(allocator, ';');
        }
        if (i + 1 < statements.len) {
            try sb.appendByte(allocator, '\n');
        }
        i += 1;
    }
    return try sb.toOwnedSlice(allocator);
}

/// Splits a migration SQL file by `--> statement-breakpoint` into individual statements.
pub fn splitStatementsByBreakpoint(
    allocator: std.mem.Allocator,
    sql: []const u8,
): !ManagedVec<[]const u8> {
    let out = ManagedVec<[]const u8>.init(allocator);
    errdefer out.deinit();
    const marker = "--> statement-breakpoint";
    let start: usize = 0;
    while (start <= sql.len) {
        if (idx := std.mem.indexOfPos(u8, sql, start, marker)) {
            const chunk = trimSpaces(sql[start..idx]);
            if (chunk.len > 0) {
                try out.push(chunk);
            }
            start = idx + marker.len;
        } else {
            const chunk = trimSpaces(sql[start..]);
            if (chunk.len > 0) {
                try out.push(chunk);
            }
            break;
        }
    }
    return out;
}

// ============================================================================
// String, Casing, and Identifier Helpers
// ============================================================================

pub fn asciiLower(c: u8): u8 {
    if (c >= 'A' and c <= 'Z') return c + 32;
    return c;
}

pub fn asciiUpper(c: u8): u8 {
    if (c >= 'a' and c <= 'z') return c - 32;
    return c;
}

pub fn isAsciiAlpha(c: u8): bool {
    return (c >= 'a' and c <= 'z') or (c >= 'A' and c <= 'Z');
}

pub fn isAsciiDigit(c: u8): bool {
    return c >= '0' and c <= '9';
}

pub fn isAsciiAlnum(c: u8): bool {
    return isAsciiAlpha(c) or isAsciiDigit(c);
}

pub fn isAsciiSpace(c: u8): bool {
    return c == ' ' or c == '\t' or c == '\r' or c == '\n';
}

pub fn trimSpaces(s: []const u8): []const u8 {
    return std.mem.trim(u8, s, " \t\r\n");
}

pub fn eqlIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (asciiLower(a[i]) != asciiLower(b[i])) return false;
        i += 1;
    }
    return true;
}

pub fn startsWithIgnoreCase(haystack: []const u8, prefix: []const u8): bool {
    if (haystack.len < prefix.len) return false;
    return eqlIgnoreCase(haystack[0..prefix.len], prefix);
}

pub fn endsWithIgnoreCase(haystack: []const u8, suffix: []const u8): bool {
    if (haystack.len < suffix.len) return false;
    return eqlIgnoreCase(haystack[haystack.len - suffix.len ..], suffix);
}

pub fn containsIgnoreCase(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (haystack.len < needle.len) return false;
    let i: usize = 0;
    while (i + needle.len <= haystack.len) {
        if (eqlIgnoreCase(haystack[i .. i + needle.len], needle)) return true;
        i += 1;
    }
    return false;
}

pub fn toLowerAlloc(allocator: std.mem.Allocator, s: []const u8): ![]u8 {
    let out = try unsafe { allocator.alloc(u8, s.len) };
    let i: usize = 0;
    while (i < s.len) {
        out[i] = asciiLower(s[i]);
        i += 1;
    }
    return out;
}

pub fn toUpperAlloc(allocator: std.mem.Allocator, s: []const u8): ![]u8 {
    let out = try unsafe { allocator.alloc(u8, s.len) };
    let i: usize = 0;
    while (i < s.len) {
        out[i] = asciiUpper(s[i]);
        i += 1;
    }
    return out;
}

/// Converts `camelCase` or `PascalCase` or `kebab-case` into `snake_case`.
pub fn toSnakeCase(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    let i: usize = 0;
    while (i < input.len) {
        const c = input[i];
        if (c == '-' or c == ' ') {
            if (sb.len() > 0 and sb.items()[sb.len() - 1] != '_') {
                try sb.appendByte(allocator, '_');
            }
        } else if (c >= 'A' and c <= 'Z') {
            if (i > 0) {
                const prev = input[i - 1];
                const prev_lower = (prev >= 'a' and prev <= 'z') or isAsciiDigit(prev);
                const next_lower = (i + 1 < input.len) and (input[i + 1] >= 'a' and input[i + 1] <= 'z');
                if ((prev_lower or (prev >= 'A' and prev <= 'Z' and next_lower)) and
                    sb.len() > 0 and sb.items()[sb.len() - 1] != '_')
                {
                    try sb.appendByte(allocator, '_');
                }
            }
            try sb.appendByte(allocator, asciiLower(c));
        } else {
            try sb.appendByte(allocator, c);
        }
        i += 1;
    }
    return try sb.toOwnedSlice(allocator);
}

/// Converts `snake_case` or `kebab-case` into `camelCase`.
pub fn toCamelCase(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    let upper_next = false;
    for (c of input) {
        if (c == '_' or c == '-' or c == ' ') {
            if (sb.len() > 0) upper_next = true;
            continue;
        }
        if (upper_next) {
            try sb.appendByte(allocator, asciiUpper(c));
            upper_next = false;
        } else if (sb.len() == 0) {
            try sb.appendByte(allocator, asciiLower(c));
        } else {
            try sb.appendByte(allocator, c);
        }
    }
    return try sb.toOwnedSlice(allocator);
}

/// Converts identifier according to `CasingType`.
pub fn applyCasing(allocator: std.mem.Allocator, input: []const u8, casing: CasingType): ![]u8 {
    return switch (casing) {
        .none => try unsafe { allocator.dupe(u8, input) },
        .snake_case => try toSnakeCase(allocator, input),
        .camel_case => try toCamelCase(allocator, input),
    };
}

/// Strips outer matching quotes (`"`, `'`, `` ` ``) if present.
pub fn stripOuterQuotes(s: []const u8): []const u8 {
    if (s.len >= 2) {
        const first = s[0];
        const last = s[s.len - 1];
        if ((first == '"' and last == '"') or
            (first == '\'' and last == '\'') or
            (first == '`' and last == '`'))
        {
            return s[1 .. s.len - 1];
        }
    }
    return s;
}

/// Checks if a string is a valid JS/TS identifier (for introspection codegen).
pub fn isValidJsIdentifier(s: []const u8): bool {
    if (s.len == 0) return false;
    const c0 = s[0];
    if (!(isAsciiAlpha(c0) or c0 == '_' or c0 == '$')) return false;
    for (c of s[1..]) {
        if (!(isAsciiAlnum(c) or c == '_' or c == '$')) return false;
    }
    return !isJsReservedWord(s);
}

pub fn isJsReservedWord(s: []const u8): bool {
    const words: []const []const u8 = &.{
        "break", "case", "catch", "class", "const", "continue", "debugger", "default",
        "delete", "do", "else", "enum", "export", "extends", "false", "finally",
        "for", "function", "if", "import", "in", "instanceof", "new", "null",
        "return", "super", "switch", "this", "throw", "true", "try", "typeof",
        "var", "void", "while", "with", "yield", "let", "static", "implements",
        "interface", "package", "private", "protected", "public", "await",
    };
    for (w of words) {
        if (std.mem.eql(u8, s, w)) return true;
    }
    return false;
}

// ============================================================================
// Glob / Table Filter & Provider System Roles
// ============================================================================

/// Matches `text` against a simple glob pattern supporting `*` and `?`.
pub fn globMatch(pattern: []const u8, text: []const u8): bool {
    let pi: usize = 0;
    let ti: usize = 0;
    let star_pi: usize? = null;
    let star_ti: usize = 0;

    while (ti < text.len) {
        if (pi < pattern.len and (pattern[pi] == '?' or pattern[pi] == text[ti])) {
            pi += 1;
            ti += 1;
        } else if (pi < pattern.len and pattern[pi] == '*') {
            star_pi = pi;
            star_ti = ti;
            pi += 1;
        } else if (sp := star_pi) {
            pi = sp + 1;
            star_ti += 1;
            ti = star_ti;
        } else {
            return false;
        }
    }
    while (pi < pattern.len and pattern[pi] == '*') {
        pi += 1;
    }
    return pi == pattern.len;
}

/// Evaluates `tablesFilter` glob rules (including `!pattern` exclusions).
/// Mirrors drizzle-kit's micromatch-based `tablesFilter` behavior.
pub fn matchesTablesFilter(table_name: []const u8, filters: []const []const u8): bool {
    if (filters.len == 0) return true;
    let has_positive = false;
    let matched = false;
    for (pat of filters) {
        if (pat.len == 0) continue;
        if (pat[0] == '!') {
            if (globMatch(pat[1..], table_name)) {
                return false;
            }
        } else {
            has_positive = true;
            if (globMatch(pat, table_name)) {
                matched = true;
            }
        }
    }
    if (!has_positive) return true;
    return matched;
}

/// Checks if a schema is included in `schemaFilter`.
pub fn matchesSchemaFilter(schema_name: []const u8, schema_filter: []const []const u8): bool {
    if (schema_filter.len == 0) return std.mem.eql(u8, schema_name, DEFAULT_PG_SCHEMA);
    for (s of schema_filter) {
        if (std.mem.eql(u8, s, schema_name)) return true;
    }
    return false;
}

/// PostGIS system tables excluded when `extensionsFilters: ["postgis"]` is enabled.
pub const POSTGIS_SYSTEM_TABLES: []const []const u8 = &.{
    "spatial_ref_sys",
    "geometry_columns",
    "geography_columns",
};

pub fn isPostgisSystemTable(table_name: []const u8): bool {
    for (t of POSTGIS_SYSTEM_TABLES) {
        if (std.mem.eql(u8, t, table_name)) return true;
    }
    return false;
}

pub fn getTablesFilterByExtensions(extensions: []const []const u8): []const []const u8 {
    for (ext of extensions) {
        if (eqlIgnoreCase(ext, "postgis")) {
            return &.{ "!spatial_ref_sys", "!geometry_columns", "!geography_columns" };
        }
    }
    return &.{};
}

/// Known Supabase managed PostgreSQL roles.
pub const SUPABASE_SYSTEM_ROLES: []const []const u8 = &.{
    "anon",
    "authenticated",
    "authenticator",
    "dashboard_user",
    "pgbouncer",
    "postgres",
    "service_role",
    "supabase_admin",
    "supabase_auth_admin",
    "supabase_etl_admin",
    "supabase_read_only_user",
    "supabase_realtime_admin",
    "supabase_replication_admin",
    "supabase_storage_admin",
};

pub fn isSupabaseSystemRole(role: []const u8): bool {
    for (r of SUPABASE_SYSTEM_ROLES) {
        if (std.mem.eql(u8, r, role)) return true;
    }
    return false;
}

/// Known Neon managed PostgreSQL roles.
pub const NEON_SYSTEM_ROLES: []const []const u8 = &.{
    "authenticated",
    "anonymous",
    "neon_superuser",
    "cloud_admin",
    "web_access",
};

pub fn isNeonSystemRole(role: []const u8): bool {
    for (r of NEON_SYSTEM_ROLES) {
        if (std.mem.eql(u8, r, role)) return true;
    }
    return false;
}

// ============================================================================
// Hashing (FNV-1a & SHA-256 Hex) and Deterministic UUIDv4 Generator
// ============================================================================

/// Computes 64-bit FNV-1a hash of a byte slice.
pub fn fnv1a64(data: []const u8): u64 {
    let h: u64 = 14695981039346656037;
    for (b of data) {
        h ^= @as(u64, b);
        h *%= 1099511628211;
    }
    return h;
}

/// Computes lowercase hex-encoded SHA-256 digest (64 chars) using std.crypto.
pub fn sha256Hex(data: []const u8): [64]u8 {
    let digest: [32]u8 = undefined;
    std.crypto.hash.sha2.Sha256.hash(data, &digest, .{});
    const hex_chars = "0123456789abcdef";
    let out: [64]u8 = undefined;
    let i: usize = 0;
    while (i < digest.len) {
        const b = digest[i];
        out[i * 2] = hex_chars[b >> 4];
        out[i * 2 + 1] = hex_chars[b & 0x0f];
        i += 1;
    }
    return out;
}

/// Generates a deterministic UUIDv4 string (`8-4-4-4-12`) from a 64-bit seed.
pub fn generateUuidV4FromSeed(seed: u64): [36]u8 {
    let state = seed ^ 0x9e3779b97f4a7c15;
    let bytes: [16]u8 = undefined;
    let i: usize = 0;
    while (i < 16) {
        state = state *% 6364136223846793005 +% 1442695040888963407;
        const mixed = (state ^ (state >> 32));
        bytes[i] = @truncate(mixed & 0xff);
        i += 1;
    }
    // Set RFC 4122 version 4 and variant 10xx
    bytes[6] = (bytes[6] & 0x0f) | 0x40;
    bytes[8] = (bytes[8] & 0x3f) | 0x80;

    const hex_chars = "0123456789abcdef";
    let out: [36]u8 = undefined;
    let pos: usize = 0;
    let idx: usize = 0;
    while (idx < bytes.len) {
        const b = bytes[idx];
        if (idx == 4 or idx == 6 or idx == 8 or idx == 10) {
            out[pos] = '-';
            pos += 1;
        }
        out[pos] = hex_chars[b >> 4];
        out[pos + 1] = hex_chars[b & 0x0f];
        pos += 2;
        idx += 1;
    }
    return out;
}

/// Allocates a UUIDv4 string from a seed.
pub fn generateUuidV4Alloc(allocator: std.mem.Allocator, seed: u64): ![]u8 {
    const arr = generateUuidV4FromSeed(seed);
    return try unsafe { allocator.dupe(u8, &arr) };
}

/// Validates standard 36-char hyphenated UUID format.
pub fn isValidUuid(s: []const u8): bool {
    if (s.len != 36) return false;
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (i == 8 or i == 13 or i == 18 or i == 23) {
            if (c != '-') return false;
        } else {
            const is_hex = (c >= '0' and c <= '9') or
                (c >= 'a' and c <= 'f') or
                (c >= 'A' and c <= 'F');
            if (!is_hex) return false;
        }
        i += 1;
    }
    return true;
}

/// Parses a signed 64-bit integer with fallback default.
pub fn parseI64Or(s: []const u8, fallback: i64): i64 {
    return std.fmt.parseInt(i64, trimSpaces(s), 10) catch fallback;
}

/// Parses an unsigned 16-bit integer with fallback default.
pub fn parseU16Or(s: []const u8, fallback: u16): u16 {
    return std.fmt.parseInt(u16, trimSpaces(s), 10) catch fallback;
}

/// Parses a boolean string ("true"/"1"/"yes" -> true, "false"/"0"/"no" -> false).
pub fn parseBoolOr(s: []const u8, fallback: bool): bool {
    const t = trimSpaces(s);
    if (eqlIgnoreCase(t, "true") or std.mem.eql(u8, t, "1") or eqlIgnoreCase(t, "yes")) return true;
    if (eqlIgnoreCase(t, "false") or std.mem.eql(u8, t, "0") or eqlIgnoreCase(t, "no")) return false;
    return fallback;
}

/// Formats a UTC Unix timestamp (seconds) into `YYYYMMDDHHMMSS` (14 ASCII digits).
pub fn formatUtcTimestamp14(epoch_secs: i64): [14]u8 {
    const secs_u: u64 = if (epoch_secs < 0) 0 else @intCast(epoch_secs);
    const es = std.time.epoch.EpochSeconds{ .secs = secs_u };
    const day_seconds = es.getDaySeconds();
    const epoch_day = es.getEpochDay();
    const year_day = epoch_day.calculateYearDay();
    const month_day = year_day.calculateMonthDay();

    const year: u64 = year_day.year;
    const month: u64 = @intFromEnum(month_day.month);
    const day: u64 = @as(u64, month_day.day_index) + 1;
    const hour: u64 = day_seconds.getHoursIntoDay();
    const minute: u64 = day_seconds.getMinutesIntoHour();
    const second: u64 = day_seconds.getSecondsIntoMinute();

    let out: [14]u8 = undefined;
    * = std.fmt.bufPrint(&out, "{d:0>4}{d:0>2}{d:0>2}{d:0>2}{d:0>2}{d:0>2}", .{
        year, month, day, hour, minute, second,
    }) catch unreachable;
    return out;
}

/// Diagnostic severity for config/schema/migration validation messages.
pub enum DiagnosticLevel {
    info,
    warning,
    err,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .info => "info",
            .warning => "warning",
            .err => "error",
        };
    }
}

pub struct Diagnostic {
    pub level: DiagnosticLevel = .info,
    pub code: []const u8 = "",
    pub message: []const u8 = "",
}
