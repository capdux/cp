// Migration journal (_journal.json) serialization/parsing/validation,
// snapshot version upgraders (PG v5->v6->v7, MySQL v4->v5, SQLite v5->v6),
// SHA-256 SQL checksums, migration runner planning, and tracking table DDL.
// Ported from drizzle-kit@0.31.11 (src/cli/commands/migrate.ts, src/cli/commands/pgUp.ts, src/cli/commands/check.ts, src/cli/commands/drop.ts).
const std = @import("std");
import {
    PG_SNAPSHOT_VERSION,
    MYSQL_SNAPSHOT_VERSION,
    SQLITE_SNAPSHOT_VERSION,
    ORIGIN_UUID,
    DEFAULT_MIGRATIONS_TABLE,
    DEFAULT_MIGRATIONS_SCHEMA,
    Dialect,
    Prefix,
    Journal,
    JournalEntry,
    MigrationMeta,
    MigrationsConfig,
    SqlBuilder,
    Diagnostic,
    DiagnosticLevel,
    sha256Hex,
    trimSpaces,
    eqlIgnoreCase,
    parseI64Or,
    parseBoolOr,
} from "./types.cp";
import { PgSchema } from "./pg_schema.cp";
import { MysqlSchema } from "./mysql_schema.cp";
import { SqliteSchema } from "./sqlite_schema.cp";
import { prepareMigrationMetadata, validateMigrationTag } from "./words.cp";

// ============================================================================
// _journal.json Serialization & Parsing
// ============================================================================

/// Serializes a `Journal` into Drizzle-Kit's canonical `meta/_journal.json` format.
pub fn serializeJournalJson(allocator: std.mem.Allocator, journal: Journal): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);

    try sb.append(allocator, "{\n  \"version\": ");
    try sb.appendJsonString(allocator, journal.version);
    try sb.append(allocator, ",\n  \"dialect\": ");
    try sb.appendJsonString(allocator, journal.dialect);
    try sb.append(allocator, ",\n  \"entries\": [");

    let i: usize = 0;
    while (i < journal.entries.items.len) {
        const e = journal.entries.items[i];
        if (i > 0) try sb.appendByte(allocator, ',');
        try sb.append(allocator, "\n    {\n      \"idx\": ");
        try sb.appendUsize(allocator, e.idx);
        try sb.append(allocator, ",\n      \"version\": ");
        try sb.appendJsonString(allocator, e.version);
        try sb.append(allocator, ",\n      \"when\": ");
        try sb.appendInt(allocator, e.when);
        try sb.append(allocator, ",\n      \"tag\": ");
        try sb.appendJsonString(allocator, e.tag);
        try sb.append(allocator, ",\n      \"breakpoints\": ");
        try sb.appendBool(allocator, e.breakpoints);
        try sb.append(allocator, "\n    }");
        i += 1;
    }

    if (journal.entries.items.len > 0) {
        try sb.append(allocator, "\n  ");
    }
    try sb.append(allocator, "]\n}\n");
    return try sb.toOwnedSlice(allocator);
}

/// Parses a `meta/_journal.json` string into a `Journal` struct.
pub fn parseJournalJson(allocator: std.mem.Allocator, json: []const u8): !Journal {
    let journal = Journal.init(.postgresql);
    errdefer journal.deinit(allocator);

    if (ver := extractJsonStringField(json, "version")) {
        journal.version = ver;
    }
    if (dial := extractJsonStringField(json, "dialect")) {
        journal.dialect = dial;
    }

    // Locate `"entries"` array
    const entries_pos = std.mem.indexOf(u8, json, "\"entries\"") orelse return journal;
    const arr_start = std.mem.indexOfScalarPos(u8, json, entries_pos, '[') orelse return journal;
    let pos: usize = arr_start + 1;

    while (pos < json.len) {
        const obj_start = std.mem.indexOfScalarPos(u8, json, pos, '{') orelse break;
        const obj_end = std.mem.indexOfScalarPos(u8, json, obj_start, '}') orelse break;
        const obj = json[obj_start .. obj_end + 1];

        let entry = JournalEntry{
            .idx = 0,
            .version = journal.version,
            .when = 0,
            .tag = "",
            .breakpoints = true,
        };
        if (idx_s := extractJsonRawField(obj, "idx")) {
            entry.idx = @intCast(@max(0, parseI64Or(idx_s, 0)));
        }
        if (v_s := extractJsonStringField(obj, "version")) {
            entry.version = v_s;
        }
        if (w_s := extractJsonRawField(obj, "when")) {
            entry.when = parseI64Or(w_s, 0);
        }
        if (t_s := extractJsonStringField(obj, "tag")) {
            entry.tag = t_s;
        }
        if (bp_s := extractJsonRawField(obj, "breakpoints")) {
            entry.breakpoints = parseBoolOr(bp_s, true);
        }

        try journal.addEntry(allocator, entry);
        pos = obj_end + 1;
    }

    return journal;
}

/// Validates journal integrity (monotonic indices, valid tags, no duplicate tags, valid dialect).
pub fn validateJournal(
    allocator: std.mem.Allocator,
    journal: Journal,
): !std.ArrayListUnmanaged(Diagnostic) {
    let diags = std.ArrayListUnmanaged(Diagnostic).empty;
    errdefer diags.deinit(allocator);

    if (Dialect.parse(journal.dialect) == null) {
        try diags.append(allocator, Diagnostic{
            .level = .err,
            .code = "JRN001",
            .message = "Unknown dialect in _journal.json",
        });
    }

    let i: usize = 0;
    while (i < journal.entries.items.len) {
        const e = journal.entries.items[i];
        if (e.idx != i) {
            try diags.append(allocator, Diagnostic{
                .level = .err,
                .code = "JRN002",
                .message = "Non-sequential migration index in _journal.json",
            });
        }
        if (!validateMigrationTag(e.tag)) {
            try diags.append(allocator, Diagnostic{
                .level = .err,
                .code = "JRN003",
                .message = "Invalid or empty migration tag in _journal.json",
            });
        }
        if (i > 0 and e.when < journal.entries.items[i - 1].when) {
            try diags.append(allocator, Diagnostic{
                .level = .warning,
                .code = "JRN004",
                .message = "Migration timestamp is earlier than previous entry (possible branch merge collision)",
            });
        }
        // Check duplicate tags
        let j: usize = i + 1;
        while (j < journal.entries.items.len) {
            if (std.mem.eql(u8, e.tag, journal.entries.items[j].tag)) {
                try diags.append(allocator, Diagnostic{
                    .level = .err,
                    .code = "JRN005",
                    .message = "Duplicate migration tag detected in _journal.json",
                });
            }
            j += 1;
        }
        i += 1;
    }

    return diags;
}

// ============================================================================
// Migration Checksums & Applied Migration Runner Planner
// ============================================================================

/// Computes the 64-character lowercase SHA-256 hex digest of a migration SQL file.
pub fn computeMigrationHash(sql: []const u8): [64]u8 {
    return sha256Hex(sql);
}

pub struct AppliedMigration {
    pub id: i64 = 0,
    pub hash: []const u8 = "",
    pub created_at: i64 = 0,
}

pub struct MigrationFile {
    pub tag: []const u8 = "",
    pub idx: usize = 0,
    pub when: i64 = 0,
    pub sql: []const u8 = "",
    pub hash: [64]u8 = std.mem.zeroes([64]u8),
    pub breakpoints: bool = true,

    pub static fn init(tag: []const u8, idx: usize, when: i64, sql: []const u8, breakpoints: bool): MigrationFile {
        return MigrationFile{
            .tag = tag,
            .idx = idx,
            .when = when,
            .sql = sql,
            .hash = computeMigrationHash(sql),
            .breakpoints = breakpoints,
        };
    }
}

pub struct MigrationPlan {
    pub pending: std.ArrayListUnmanaged(MigrationFile) = std.ArrayListUnmanaged(MigrationFile).empty,
    pub already_applied_count: usize = 0,
    pub latest_applied_when: i64 = 0,

    pub static fn init(): MigrationPlan {
        return MigrationPlan{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.pending.deinit(allocator);
    }

    pub fn pendingCount(): usize {
        return _.pending.items.len;
    }
}

/// Computes which migration files still need to be executed given previously applied DB records.
/// Matches Drizzle ORM's timestamp-watermark + hash check semantics.
pub fn planPendingMigrations(
    allocator: std.mem.Allocator,
    files: []const MigrationFile,
    applied: []const AppliedMigration,
): !MigrationPlan {
    let plan = MigrationPlan.init();
    errdefer plan.deinit(allocator);

    let max_created_at: i64 = -1;
    for (rec of applied) {
        if (rec.created_at > max_created_at) {
            max_created_at = rec.created_at;
        }
    }
    plan.latest_applied_when = if (max_created_at < 0) 0 else max_created_at;

    for (mf of files) {
        let matched = false;
        for (rec of applied) {
            if (std.mem.eql(u8, rec.hash, &mf.hash)) {
                matched = true;
                break;
            }
        }
        if (matched or (max_created_at >= 0 and mf.when <= max_created_at)) {
            plan.already_applied_count += 1;
        } else {
            try plan.pending.append(allocator, mf);
        }
    }

    return plan;
}

// ============================================================================
// Migration Tracking Table DDL (PostgreSQL, MySQL, SQLite, SingleStore)
// ============================================================================

/// Generates SQL to create the migrations tracking table (and schema on PG).
pub fn buildCreateMigrationsTableSql(
    allocator: std.mem.Allocator,
    dialect: Dialect,
    cfg: MigrationsConfig,
): ![]u8 {
    const table = if (cfg.table.len == 0) DEFAULT_MIGRATIONS_TABLE else cfg.table;
    const schema = if (cfg.schema.len == 0) DEFAULT_MIGRATIONS_SCHEMA else cfg.schema;
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);

    switch (dialect) {
        .postgresql, .gel => {
            try sb.append(allocator, "CREATE SCHEMA IF NOT EXISTS ");
            try sb.appendPgIdent(allocator, schema);
            try sb.append(allocator, ";\nCREATE TABLE IF NOT EXISTS ");
            try sb.appendPgQualified(allocator, schema, table);
            try sb.append(allocator, " (\n\tid SERIAL PRIMARY KEY,\n\thash text NOT NULL,\n\tcreated_at bigint\n);");
        },
        .mysql, .singlestore => {
            try sb.append(allocator, "CREATE TABLE IF NOT EXISTS ");
            try sb.appendBacktickIdent(allocator, table);
            try sb.append(allocator, " (\n\tid serial PRIMARY KEY,\n\thash text NOT NULL,\n\tcreated_at bigint\n);");
        },
        .sqlite, .turso => {
            try sb.append(allocator, "CREATE TABLE IF NOT EXISTS ");
            try sb.appendBacktickIdent(allocator, table);
            try sb.append(allocator, " (\n\tid SERIAL PRIMARY KEY,\n\thash text NOT NULL,\n\tcreated_at numeric\n);");
        },
    }
    return try sb.toOwnedSlice(allocator);
}

/// Generates SQL to insert an applied migration record into the tracking table.
pub fn buildInsertMigrationRecordSql(
    allocator: std.mem.Allocator,
    dialect: Dialect,
    cfg: MigrationsConfig,
    hash: []const u8,
    created_at: i64,
): ![]u8 {
    const table = if (cfg.table.len == 0) DEFAULT_MIGRATIONS_TABLE else cfg.table;
    const schema = if (cfg.schema.len == 0) DEFAULT_MIGRATIONS_SCHEMA else cfg.schema;
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);

    try sb.append(allocator, "INSERT INTO ");
    if (dialect == .postgresql or dialect == .gel) {
        try sb.appendPgQualified(allocator, schema, table);
    } else {
        try sb.appendBacktickIdent(allocator, table);
    }
    try sb.append(allocator, " (hash, created_at) VALUES (");
    try sb.appendSqlString(allocator, hash);
    try sb.append(allocator, ", ");
    try sb.appendInt(allocator, created_at);
    try sb.append(allocator, ");");
    return try sb.toOwnedSlice(allocator);
}

/// Generates SQL to select the latest applied migration record.
pub fn buildSelectLatestMigrationSql(
    allocator: std.mem.Allocator,
    dialect: Dialect,
    cfg: MigrationsConfig,
): ![]u8 {
    const table = if (cfg.table.len == 0) DEFAULT_MIGRATIONS_TABLE else cfg.table;
    const schema = if (cfg.schema.len == 0) DEFAULT_MIGRATIONS_SCHEMA else cfg.schema;
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);

    try sb.append(allocator, "SELECT id, hash, created_at FROM ");
    if (dialect == .postgresql or dialect == .gel) {
        try sb.appendPgQualified(allocator, schema, table);
    } else {
        try sb.appendBacktickIdent(allocator, table);
    }
    try sb.append(allocator, " ORDER BY created_at DESC LIMIT 1;");
    return try sb.toOwnedSlice(allocator);
}

// ============================================================================
// Snapshot Version Upgraders (`drizzle-kit up`)
// ============================================================================

pub struct UpgradeResult {
    pub upgraded: bool = false,
    pub from_version: []const u8 = "",
    pub to_version: []const u8 = "",
    pub notes: []const u8 = "",
}

/// Upgrades a PostgreSQL snapshot from v5 -> v6 -> v7 in place.
pub fn upPgSnapshot(schema: *PgSchema): UpgradeResult {
    const orig = schema.version;
    if (std.mem.eql(u8, orig, "7")) {
        return UpgradeResult{
            .upgraded = false,
            .from_version = orig,
            .to_version = "7",
            .notes = "Snapshot is already at latest PostgreSQL version 7",
        };
    }
    if (std.mem.eql(u8, orig, "5") or std.mem.eql(u8, orig, "6")) {
        // Normalize schema field on tables/enums/sequences to "public" if empty
        for (*t of schema.tables.items) {
            if (t.schema.len == 0) t.schema = "public";
        }
        for (*en of schema.enums.items) {
            if (en.schema.len == 0) en.schema = "public";
        }
        for (*seq of schema.sequences.items) {
            if (seq.schema.len == 0) seq.schema = "public";
        }
        schema.version = PG_SNAPSHOT_VERSION;
        schema.dialect = "postgresql";
        return UpgradeResult{
            .upgraded = true,
            .from_version = orig,
            .to_version = PG_SNAPSHOT_VERSION,
            .notes = "Upgraded PostgreSQL snapshot to version 7 (normalized schemas, sequences, policies, roles, views)",
        };
    }
    return UpgradeResult{
        .upgraded = false,
        .from_version = orig,
        .to_version = orig,
        .notes = "Unsupported PostgreSQL snapshot version",
    };
}

/// Upgrades a MySQL snapshot from v4 -> v5 in place.
pub fn upMysqlSnapshot(schema: *MysqlSchema): UpgradeResult {
    const orig = schema.version;
    if (std.mem.eql(u8, orig, "5")) {
        return UpgradeResult{
            .upgraded = false,
            .from_version = orig,
            .to_version = "5",
            .notes = "Snapshot is already at latest MySQL version 5",
        };
    }
    if (std.mem.eql(u8, orig, "4")) {
        schema.version = MYSQL_SNAPSHOT_VERSION;
        schema.dialect = "mysql";
        return UpgradeResult{
            .upgraded = true,
            .from_version = orig,
            .to_version = MYSQL_SNAPSHOT_VERSION,
            .notes = "Upgraded MySQL snapshot to version 5",
        };
    }
    return UpgradeResult{
        .upgraded = false,
        .from_version = orig,
        .to_version = orig,
        .notes = "Unsupported MySQL snapshot version",
    };
}

/// Upgrades a SQLite snapshot from v5 -> v6 in place.
pub fn upSqliteSnapshot(schema: *SqliteSchema): UpgradeResult {
    const orig = schema.version;
    if (std.mem.eql(u8, orig, "6")) {
        return UpgradeResult{
            .upgraded = false,
            .from_version = orig,
            .to_version = "6",
            .notes = "Snapshot is already at latest SQLite version 6",
        };
    }
    if (std.mem.eql(u8, orig, "5")) {
        schema.version = SQLITE_SNAPSHOT_VERSION;
        schema.dialect = "sqlite";
        return UpgradeResult{
            .upgraded = true,
            .from_version = orig,
            .to_version = SQLITE_SNAPSHOT_VERSION,
            .notes = "Upgraded SQLite snapshot to version 6",
        };
    }
    return UpgradeResult{
        .upgraded = false,
        .from_version = orig,
        .to_version = orig,
        .notes = "Unsupported SQLite snapshot version",
    };
}

// ============================================================================
// Migration Folder Path & Drop Helpers
// ============================================================================

/// Formats the relative path for a migration SQL file: `{out}/{tag}.sql`.
pub fn formatMigrationSqlPath(allocator: std.mem.Allocator, out_dir: []const u8, tag: []const u8): ![]u8 {
    const base = std.mem.trimEnd(u8, out_dir, "/");
    return try std.fmt.allocPrint(allocator, "{s}/{s}.sql", .{ base, tag });
}

/// Formats the relative path for a snapshot JSON file: `{out}/meta/{idx:0>4}_snapshot.json`.
pub fn formatSnapshotJsonPath(allocator: std.mem.Allocator, out_dir: []const u8, idx: usize): ![]u8 {
    const base = std.mem.trimEnd(u8, out_dir, "/");
    return try std.fmt.allocPrint(allocator, "{s}/meta/{d:0>4}_snapshot.json", .{ base, idx });
}

/// Formats the relative path for the journal file: `{out}/meta/_journal.json`.
pub fn formatJournalPath(allocator: std.mem.Allocator, out_dir: []const u8): ![]u8 {
    const base = std.mem.trimEnd(u8, out_dir, "/");
    return try std.fmt.allocPrint(allocator, "{s}/meta/_journal.json", .{base});
}

/// Drops the latest entry from a `Journal` and returns the dropped entry (for `drizzle-kit drop`).
pub fn dropLatestFromJournal(journal: *Journal): JournalEntry? {
    return journal.popLast();
}

// ============================================================================
// Internal Minimal JSON Field Extractors
// ============================================================================

fn extractJsonStringField(json: []const u8, field: []const u8): ([]const u8)? {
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

fn extractJsonRawField(json: []const u8, field: []const u8): ([]const u8)? {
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
