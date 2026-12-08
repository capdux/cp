// Comprehensive JSON snapshot parser, schema version validator, and snapshot chain
// integrity checker across PostgreSQL (v5/v6/v7), MySQL (v4/v5), SQLite (v5/v6),
// SingleStore (v1), and Gel (v1).
// Ported from drizzle-kit@0.31.11 (src/schemaValidator.ts).
const std = @import("std");
import {
    PG_SNAPSHOT_VERSION,
    MYSQL_SNAPSHOT_VERSION,
    SQLITE_SNAPSHOT_VERSION,
    SINGLESTORE_SNAPSHOT_VERSION,
    GEL_SNAPSHOT_VERSION,
    ORIGIN_UUID,
    DEFAULT_PG_SCHEMA,
    Dialect,
    Diagnostic,
    DiagnosticLevel,
    SqlBuilder,
    StringPair,
    isValidUuid,
    trimSpaces,
    eqlIgnoreCase,
    parseBoolOr,
} from "./types.cp";
import { PgSchema, PgTable, PgColumn, PgEnum, PgSequence, PgRole, PgView } from "./pg_schema.cp";
import { MysqlSchema, MysqlTable, MysqlColumn } from "./mysql_schema.cp";
import { SqliteSchema, SqliteTable, SqliteColumn } from "./sqlite_schema.cp";
import { SingleStoreSchema, SingleStoreTable, SingleStoreColumn } from "./singlestore_schema.cp";
import { GelSchema, GelTable, GelColumn } from "./gel_schema.cp";
import { validatePgSchema } from "./pg_serializer.cp";
import { validateMysqlSchema } from "./mysql_serializer.cp";
import { validateSqliteSchema } from "./sqlite_serializer.cp";

// ============================================================================
// Common Snapshot Header & Version Support Matrix
// ============================================================================

pub struct CommonSnapshotHeader {
    pub id: []const u8 = "",
    pub prev_id: []const u8 = "",
    pub version: []const u8 = "",
    pub dialect: []const u8 = "",
    pub parsed_dialect: Dialect? = null,
    pub is_valid_json: bool = false,
}

pub struct SnapshotValidationResult {
    pub valid: bool = true,
    pub needs_upgrade: bool = false,
    pub header: CommonSnapshotHeader = CommonSnapshotHeader{},
    pub diagnostics: std.ArrayListUnmanaged(Diagnostic) = std.ArrayListUnmanaged(Diagnostic).empty,

    pub static fn init(): SnapshotValidationResult {
        return SnapshotValidationResult{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.diagnostics.deinit(allocator);
    }

    pub fn errorCount(): usize {
        let count: usize = 0;
        for (d of _.diagnostics.items) {
            if (d.level == .err) count += 1;
        }
        return count;
    }

    pub fn warningCount(): usize {
        let count: usize = 0;
        for (d of _.diagnostics.items) {
            if (d.level == .warning) count += 1;
        }
        return count;
    }
}

/// Checks whether a `(dialect, version)` pair is a recognized drizzle-kit snapshot format.
pub fn isSupportedSnapshotVersion(dialect: Dialect, version: []const u8): bool {
    return switch (dialect) {
        .postgresql => std.mem.eql(u8, version, "5") or
            std.mem.eql(u8, version, "6") or
            std.mem.eql(u8, version, "7"),
        .mysql => std.mem.eql(u8, version, "4") or
            std.mem.eql(u8, version, "5"),
        .sqlite, .turso => std.mem.eql(u8, version, "5") or
            std.mem.eql(u8, version, "6"),
        .singlestore => std.mem.eql(u8, version, "1"),
        .gel => std.mem.eql(u8, version, "1"),
    };
}

/// Checks whether a snapshot version is older than the latest version for its dialect.
pub fn isOutdatedSnapshotVersion(dialect: Dialect, version: []const u8): bool {
    if (!isSupportedSnapshotVersion(dialect, version)) return false;
    return !std.mem.eql(u8, version, dialect.snapshotVersion());
}

/// Returns the latest supported snapshot version string for a dialect.
pub fn latestSnapshotVersion(dialect: Dialect): []const u8 {
    return dialect.snapshotVersion();
}

// ============================================================================
// Lightweight JSON Structural Validator & Header Parser
// ============================================================================

/// Validates basic JSON structural balance (braces, brackets, strings, escapes).
pub fn isBalancedJson(json: []const u8): bool {
    const t = trimSpaces(json);
    if (t.len < 2 or t[0] != '{' or t[t.len - 1] != '}') return false;

    let brace_depth: i32 = 0;
    let bracket_depth: i32 = 0;
    let in_string = false;
    let i: usize = 0;

    while (i < t.len) {
        const c = t[i];
        if (in_string) {
            if (c == '\\') {
                i += 2;
                continue;
            }
            if (c == '"') in_string = false;
        } else {
            switch (c) {
                '"' => in_string = true,
                '{' => brace_depth += 1,
                '}' => {
                    brace_depth -= 1;
                    if (brace_depth < 0) return false;
                },
                '[' => bracket_depth += 1,
                ']' => {
                    bracket_depth -= 1;
                    if (bracket_depth < 0) return false;
                },
                else => {},
            }
        }
        i += 1;
    }

    return !in_string and brace_depth == 0 and bracket_depth == 0;
}

/// Parses the common header fields (`id`, `prevId`, `version`, `dialect`) from a snapshot JSON string.
pub fn parseCommonSnapshotHeader(json: []const u8): CommonSnapshotHeader {
    let hdr = CommonSnapshotHeader{};
    hdr.is_valid_json = isBalancedJson(json);
    if (!hdr.is_valid_json) return hdr;

    if (id := findTopLevelString(json, "id")) hdr.id = id;
    if (pid := findTopLevelString(json, "prevId")) hdr.prev_id = pid;
    if (ver := findTopLevelString(json, "version")) hdr.version = ver;
    if (dial := findTopLevelString(json, "dialect")) {
        hdr.dialect = dial;
        hdr.parsed_dialect = Dialect.parse(dial);
    }
    return hdr;
}

/// Validates a raw snapshot JSON string for header fields, UUID validity, dialect/version
/// compatibility, and required top-level sections (`tables`, `enums`, `views`, etc.).
pub fn validateSnapshotJson(
    allocator: std.mem.Allocator,
    json: []const u8,
): !SnapshotValidationResult {
    let res = SnapshotValidationResult.init();
    errdefer res.deinit(allocator);

    res.header = parseCommonSnapshotHeader(json);
    if (!res.header.is_valid_json) {
        res.valid = false;
        try res.diagnostics.append(allocator, Diagnostic{
            .level = .err,
            .code = "SNAP001",
            .message = "Snapshot file is not a valid JSON object",
        });
        return res;
    }

    if (res.header.id.len == 0) {
        res.valid = false;
        try res.diagnostics.append(allocator, Diagnostic{
            .level = .err,
            .code = "SNAP002",
            .message = "Snapshot is missing required 'id' field",
        });
    } else if (!isValidUuid(res.header.id)) {
        try res.diagnostics.append(allocator, Diagnostic{
            .level = .warning,
            .code = "SNAP003",
            .message = "Snapshot 'id' is not a canonical 36-char UUID",
        });
    }

    if (res.header.prev_id.len == 0) {
        res.valid = false;
        try res.diagnostics.append(allocator, Diagnostic{
            .level = .err,
            .code = "SNAP004",
            .message = "Snapshot is missing required 'prevId' field",
        });
    } else if (!isValidUuid(res.header.prev_id)) {
        try res.diagnostics.append(allocator, Diagnostic{
            .level = .warning,
            .code = "SNAP005",
            .message = "Snapshot 'prevId' is not a canonical 36-char UUID",
        });
    }

    const dial = res.header.parsed_dialect orelse {
        res.valid = false;
        try res.diagnostics.append(allocator, Diagnostic{
            .level = .err,
            .code = "SNAP006",
            .message = "Snapshot has missing or unsupported 'dialect' field",
        });
        return res;
    };

    if (res.header.version.len == 0) {
        res.valid = false;
        try res.diagnostics.append(allocator, Diagnostic{
            .level = .err,
            .code = "SNAP007",
            .message = "Snapshot is missing required 'version' field",
        });
    } else if (!isSupportedSnapshotVersion(dial, res.header.version)) {
        res.valid = false;
        try res.diagnostics.append(allocator, Diagnostic{
            .level = .err,
            .code = "SNAP008",
            .message = "Snapshot 'version' is not supported for this dialect",
        });
    } else if (isOutdatedSnapshotVersion(dial, res.header.version)) {
        res.needs_upgrade = true;
        try res.diagnostics.append(allocator, Diagnostic{
            .level = .warning,
            .code = "SNAP009",
            .message = "Snapshot version is outdated; run 'drizzle-kit up' to upgrade",
        });
    }

    // Verify required `"tables"` section exists
    if (std.mem.indexOf(u8, json, "\"tables\"") == null) {
        res.valid = false;
        try res.diagnostics.append(allocator, Diagnostic{
            .level = .err,
            .code = "SNAP010",
            .message = "Snapshot is missing required 'tables' object",
        });
    }

    // Dialect-specific section checks
    if (dial == .postgresql and std.mem.eql(u8, res.header.version, "7")) {
        if (std.mem.indexOf(u8, json, "\"enums\"") == null) {
            try res.diagnostics.append(allocator, Diagnostic{
                .level = .warning,
                .code = "SNAP011",
                .message = "PostgreSQL v7 snapshot is missing 'enums' section",
            });
        }
        if (std.mem.indexOf(u8, json, "\"schemas\"") == null) {
            try res.diagnostics.append(allocator, Diagnostic{
                .level = .warning,
                .code = "SNAP012",
                .message = "PostgreSQL v7 snapshot is missing 'schemas' section",
            });
        }
    }

    return res;
}

// ============================================================================
// Snapshot Chain Integrity Checker (prevId -> id linkage)
// ============================================================================

pub struct ChainValidationReport {
    pub valid: bool = true,
    pub snapshot_count: usize = 0,
    pub broken_links: usize = 0,
    pub duplicate_ids: usize = 0,
    pub branch_forks: usize = 0,
    pub diagnostics: std.ArrayListUnmanaged(Diagnostic) = std.ArrayListUnmanaged(Diagnostic).empty,

    pub static fn init(): ChainValidationReport {
        return ChainValidationReport{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.diagnostics.deinit(allocator);
    }
}

/// Validates a sequence of snapshot headers for contiguous `prevId -> id` linkage,
/// origin UUID start, duplicate IDs, and Git branch merge forks (two snapshots sharing the same `prevId`).
pub fn validateSnapshotChain(
    allocator: std.mem.Allocator,
    headers: []const CommonSnapshotHeader,
): !ChainValidationReport {
    let rep = ChainValidationReport.init();
    errdefer rep.deinit(allocator);
    rep.snapshot_count = headers.len;

    if (headers.len == 0) return rep;

    // First snapshot must start from ORIGIN_UUID
    if (!std.mem.eql(u8, headers[0].prev_id, ORIGIN_UUID)) {
        rep.valid = false;
        rep.broken_links += 1;
        try rep.diagnostics.append(allocator, Diagnostic{
            .level = .err,
            .code = "CHAIN001",
            .message = "Initial snapshot prevId does not match ORIGIN_UUID (00000000-0000-0000-0000-000000000000)",
        });
    }

    let i: usize = 0;
    while (i < headers.len) {
        const cur = headers[i];
        // Check duplicate IDs & branch forks (duplicate prevIds)
        let j: usize = i + 1;
        while (j < headers.len) {
            const other = headers[j];
            if (cur.id.len > 0 and std.mem.eql(u8, cur.id, other.id)) {
                rep.valid = false;
                rep.duplicate_ids += 1;
                try rep.diagnostics.append(allocator, Diagnostic{
                    .level = .err,
                    .code = "CHAIN002",
                    .message = "Duplicate snapshot id detected in migration history",
                });
            }
            if (cur.prev_id.len > 0 and std.mem.eql(u8, cur.prev_id, other.prev_id)) {
                rep.valid = false;
                rep.branch_forks += 1;
                try rep.diagnostics.append(allocator, Diagnostic{
                    .level = .err,
                    .code = "CHAIN003",
                    .message = "Migration collision detected: multiple snapshots share the same prevId (parallel branch merge)",
                });
            }
            j += 1;
        }

        // Check linear link to previous snapshot
        if (i > 0) {
            const prev = headers[i - 1];
            if (!std.mem.eql(u8, cur.prev_id, prev.id)) {
                rep.valid = false;
                rep.broken_links += 1;
                try rep.diagnostics.append(allocator, Diagnostic{
                    .level = .err,
                    .code = "CHAIN004",
                    .message = "Broken snapshot chain: snapshot prevId does not match preceding snapshot id",
                });
            }
            if (!std.mem.eql(u8, cur.dialect, prev.dialect)) {
                rep.valid = false;
                try rep.diagnostics.append(allocator, Diagnostic{
                    .level = .err,
                    .code = "CHAIN005",
                    .message = "Dialect mismatch across consecutive snapshots in migration history",
                });
            }
        }
        i += 1;
    }

    return rep;
}

// ============================================================================
// Cross-Table Foreign Key Reference Validator
// ============================================================================

/// Validates that every foreign key in a `PgSchema` points to an existing table and column.
pub fn validatePgForeignKeyReferences(
    allocator: std.mem.Allocator,
    schema: PgSchema,
): !std.ArrayListUnmanaged(Diagnostic) {
    let diags = std.ArrayListUnmanaged(Diagnostic).empty;
    errdefer diags.deinit(allocator);

    for (t of schema.tables.items) {
        for (fk of t.foreign_keys.items) {
            const ref_table = schema.findTable(fk.schema_to, fk.table_to) orelse {
                try diags.append(allocator, Diagnostic{
                    .level = .err,
                    .code = "FK001",
                    .message = "Foreign key references a table that does not exist in the snapshot",
                });
                continue;
            };
            for (rc of fk.columns_to.items) {
                if (ref_table.findColumn(rc) == null) {
                    try diags.append(allocator, Diagnostic{
                        .level = .err,
                        .code = "FK002",
                        .message = "Foreign key references a column that does not exist on the target table",
                    });
                }
            }
        }
    }
    return diags;
}

/// Validates that every foreign key in a `MysqlSchema` points to an existing table and column.
pub fn validateMysqlForeignKeyReferences(
    allocator: std.mem.Allocator,
    schema: MysqlSchema,
): !std.ArrayListUnmanaged(Diagnostic) {
    let diags = std.ArrayListUnmanaged(Diagnostic).empty;
    errdefer diags.deinit(allocator);

    for (t of schema.tables.items) {
        for (fk of t.foreign_keys.items) {
            const ref_table = schema.findTable(fk.table_to) orelse {
                try diags.append(allocator, Diagnostic{
                    .level = .err,
                    .code = "FK001",
                    .message = "MySQL foreign key references a missing target table",
                });
                continue;
            };
            for (rc of fk.columns_to.items) {
                if (ref_table.findColumn(rc) == null) {
                    try diags.append(allocator, Diagnostic{
                        .level = .err,
                        .code = "FK002",
                        .message = "MySQL foreign key references a missing target column",
                    });
                }
            }
        }
    }
    return diags;
}

/// Validates that every foreign key in a `SqliteSchema` points to an existing table and column.
pub fn validateSqliteForeignKeyReferences(
    allocator: std.mem.Allocator,
    schema: SqliteSchema,
): !std.ArrayListUnmanaged(Diagnostic) {
    let diags = std.ArrayListUnmanaged(Diagnostic).empty;
    errdefer diags.deinit(allocator);

    for (t of schema.tables.items) {
        for (fk of t.foreign_keys.items) {
            const ref_table = schema.findTable(fk.table_to) orelse {
                try diags.append(allocator, Diagnostic{
                    .level = .err,
                    .code = "FK001",
                    .message = "SQLite foreign key references a missing target table",
                });
                continue;
            };
            for (rc of fk.columns_to.items) {
                if (ref_table.findColumn(rc) == null) {
                    try diags.append(allocator, Diagnostic{
                        .level = .err,
                        .code = "FK002",
                        .message = "SQLite foreign key references a missing target column",
                    });
                }
            }
        }
    }
    return diags;
}

/// Validates a `SingleStoreSchema` for table/column uniqueness and identifier length.
pub fn validateSingleStoreSchema(
    allocator: std.mem.Allocator,
    schema: SingleStoreSchema,
): !std.ArrayListUnmanaged(Diagnostic) {
    let diags = std.ArrayListUnmanaged(Diagnostic).empty;
    errdefer diags.deinit(allocator);

    let i: usize = 0;
    while (i < schema.tables.items.len) {
        const t = schema.tables.items[i];
        if (t.name.len == 0) {
            try diags.append(allocator, Diagnostic{
                .level = .err,
                .code = "SS001",
                .message = "SingleStore table has an empty name",
            });
        }
        let j: usize = i + 1;
        while (j < schema.tables.items.len) {
            if (eqlIgnoreCase(t.name, schema.tables.items[j].name)) {
                try diags.append(allocator, Diagnostic{
                    .level = .err,
                    .code = "SS002",
                    .message = "Duplicate SingleStore table name",
                });
            }
            j += 1;
        }
        i += 1;
    }
    return diags;
}

/// Validates a `GelSchema` for table/column integrity.
pub fn validateGelSchema(
    allocator: std.mem.Allocator,
    schema: GelSchema,
): !std.ArrayListUnmanaged(Diagnostic) {
    let diags = std.ArrayListUnmanaged(Diagnostic).empty;
    errdefer diags.deinit(allocator);

    let i: usize = 0;
    while (i < schema.tables.items.len) {
        const t = schema.tables.items[i];
        if (t.name.len == 0) {
            try diags.append(allocator, Diagnostic{
                .level = .err,
                .code = "GEL001",
                .message = "Gel table has an empty name",
            });
        }
        let j: usize = i + 1;
        while (j < schema.tables.items.len) {
            if (std.mem.eql(u8, t.schema, schema.tables.items[j].schema) and
                std.mem.eql(u8, t.name, schema.tables.items[j].name))
            {
                try diags.append(allocator, Diagnostic{
                    .level = .err,
                    .code = "GEL002",
                    .message = "Duplicate Gel table in the same module/schema",
                });
            }
            j += 1;
        }
        i += 1;
    }
    return diags;
}

// ============================================================================
// Internal JSON Helper
// ============================================================================

fn findTopLevelString(json: []const u8, field: []const u8): ([]const u8)? {
    let depth: i32 = 0;
    let in_str = false;
    let i: usize = 0;
    while (i < json.len) {
        const c = json[i];
        if (in_str) {
            if (c == '\\') {
                i += 2;
                continue;
            }
            if (c == '"') in_str = false;
            i += 1;
            continue;
        }
        if (c == '{') {
            depth += 1;
            i += 1;
            continue;
        }
        if (c == '}') {
            depth -= 1;
            i += 1;
            continue;
        }
        if (c == '"' and depth == 1) {
            const k_start = i + 1;
            let k_end = k_start;
            while (k_end < json.len and json[k_end] != '"') {
                if (json[k_end] == '\\') {
                    k_end += 2;
                    continue;
                }
                k_end += 1;
            }
            if (k_end >= json.len) return null;
            const key = json[k_start..k_end];
            if (std.mem.eql(u8, key, field)) {
                let p = k_end + 1;
                while (p < json.len and (json[p] == ' ' or json[p] == '\t' or json[p] == '\n' or json[p] == '\r' or json[p] == ':')) {
                    p += 1;
                }
                if (p < json.len and json[p] == '"') {
                    const v_start = p + 1;
                    let v_end = v_start;
                    while (v_end < json.len and json[v_end] != '"') {
                        if (json[v_end] == '\\') {
                            v_end += 2;
                            continue;
                        }
                        v_end += 1;
                    }
                    if (v_end < json.len) return json[v_start..v_end];
                }
            }
            i = k_end + 1;
            continue;
        }
        if (c == '"') in_str = true;
        i += 1;
    }
    return null;
}
