// Multi-Version Snapshot JSON Upgrader (`drizzle-kit up`).
// Upgrades legacy snapshot JSON strings in-memory across PG v5->v6->v7,
// MySQL v4->v5, and SQLite v5->v6, preserving all tables, columns, enums, and IDs.
// Ported from drizzle-kit@0.31.11 (src/cli/commands/pgUp.ts, mysqlUp.ts, sqliteUp.ts).
const std = @import("std");
import {
    PG_SNAPSHOT_VERSION,
    MYSQL_SNAPSHOT_VERSION,
    SQLITE_SNAPSHOT_VERSION,
    Dialect,
    SqlBuilder,
} from "./types.cp";
import {
    parseCommonSnapshotHeader,
    isOutdatedSnapshotVersion,
    isSupportedSnapshotVersion,
} from "./schema_validator.cp";
import {
    parsePgSnapshotJson,
    parseMysqlSnapshotJson,
    parseSqliteSnapshotJson,
} from "./snapshot_parser.cp";
import {
    upPgSnapshot,
    upMysqlSnapshot,
    upSqliteSnapshot,
    UpgradeResult,
} from "./migrations.cp";

pub struct JsonUpgradeOutput {
    pub upgraded: bool = false,
    pub dialect: Dialect = .postgresql,
    pub from_version: []const u8 = "",
    pub to_version: []const u8 = "",
    pub upgraded_json: []u8 = &.{},
    pub notes: []const u8 = "",

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.upgraded_json.len > 0) unsafe { allocator.free(_.upgraded_json); }
    }
}

/// Automatically detects dialect & version of a raw snapshot JSON string and upgrades it
/// to the latest drizzle-kit@0.31.11 format (PG v7, MySQL v5, SQLite v6).
pub fn upgradeSnapshotJsonAuto(
    allocator: std.mem.Allocator,
    raw_json: []const u8,
): !JsonUpgradeOutput {
    const hdr = parseCommonSnapshotHeader(raw_json);
    if (!hdr.is_valid_json) {
        return JsonUpgradeOutput{
            .upgraded = false,
            .notes = "Invalid JSON snapshot input",
        };
    }
    const dial = hdr.parsed_dialect orelse {
        return JsonUpgradeOutput{
            .upgraded = false,
            .notes = "Unknown or missing dialect in snapshot header",
        };
    };

    if (!isSupportedSnapshotVersion(dial, hdr.version)) {
        return JsonUpgradeOutput{
            .upgraded = false,
            .dialect = dial,
            .from_version = hdr.version,
            .to_version = hdr.version,
            .notes = "Unsupported snapshot version",
        };
    }

    if (!isOutdatedSnapshotVersion(dial, hdr.version)) {
        return JsonUpgradeOutput{
            .upgraded = false,
            .dialect = dial,
            .from_version = hdr.version,
            .to_version = hdr.version,
            .upgraded_json = try unsafe { allocator.dupe(u8, raw_json) },
            .notes = "Snapshot is already at latest version",
        };
    }

    switch (dial) {
        .postgresql => {
            let schema = try parsePgSnapshotJson(allocator, raw_json);
            defer schema.deinit(allocator);
            const res = upPgSnapshot(&schema);
            const out_json = try schema.toJson(allocator);
            return JsonUpgradeOutput{
                .upgraded = res.upgraded,
                .dialect = .postgresql,
                .from_version = res.from_version,
                .to_version = res.to_version,
                .upgraded_json = out_json,
                .notes = res.notes,
            };
        },
        .mysql => {
            let schema = try parseMysqlSnapshotJson(allocator, raw_json);
            defer schema.deinit(allocator);
            const res = upMysqlSnapshot(&schema);
            const out_json = try schema.toJson(allocator);
            return JsonUpgradeOutput{
                .upgraded = res.upgraded,
                .dialect = .mysql,
                .from_version = res.from_version,
                .to_version = res.to_version,
                .upgraded_json = out_json,
                .notes = res.notes,
            };
        },
        .sqlite, .turso => {
            let schema = try parseSqliteSnapshotJson(allocator, raw_json);
            defer schema.deinit(allocator);
            const res = upSqliteSnapshot(&schema);
            const out_json = try schema.toJson(allocator);
            return JsonUpgradeOutput{
                .upgraded = res.upgraded,
                .dialect = dial,
                .from_version = res.from_version,
                .to_version = res.to_version,
                .upgraded_json = out_json,
                .notes = res.notes,
            };
        },
        else => {
            return JsonUpgradeOutput{
                .upgraded = false,
                .dialect = dial,
                .from_version = hdr.version,
                .to_version = hdr.version,
                .upgraded_json = try unsafe { allocator.dupe(u8, raw_json) },
                .notes = "No upgrade required for this dialect",
            };
        },
    }
}

/// Checks how many snapshots in a batch require an upgrade to the latest version.
pub fn countOutdatedSnapshots(raw_jsons: []const []const u8): usize {
    let count: usize = 0;
    for (j of raw_jsons) {
        const hdr = parseCommonSnapshotHeader(j);
        if (hdr.is_valid_json) {
            if (dial := hdr.parsed_dialect) {
                if (isOutdatedSnapshotVersion(dial, hdr.version)) {
                    count += 1;
                }
            }
        }
    }
    return count;
}
