// In-Memory Migration History & Timeline Simulator.
// Tracks sequential migrations, journals, checksums, and rollback SQL for testing,
// CI verification, and programmatic migration orchestration.
const std = @import("std");
import { ManagedVec } from "cap:col";
import {
    Dialect,
    Journal,
    JournalEntry,
    SqlBuilder,
} from "./types.cp";
import {
    MigrationFile,
    AppliedMigration,
    computeMigrationHash,
    validateJournal,
} from "./migrations.cp";

pub struct HistoryRecord {
    pub idx: usize = 0,
    pub tag: []u8 = &.{},
    pub when_ms: i64 = 0,
    pub up_sql: []u8 = &.{},
    pub down_sql: []u8 = &.{},
    pub hash: [64]u8 = std.mem.zeroes([64]u8),
    pub applied: bool = false,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.tag.len > 0) unsafe { allocator.free(_.tag); }
        if (_.up_sql.len > 0) unsafe { allocator.free(_.up_sql); }
        if (_.down_sql.len > 0) unsafe { allocator.free(_.down_sql); }
    }
}

pub struct MigrationHistory {
    pub dialect: Dialect = .postgresql,
    pub journal: Journal,
    pub records: ManagedVec<HistoryRecord> = ManagedVec<HistoryRecord>.init(std.heap.smp_allocator),

    pub static fn init(dialect: Dialect): MigrationHistory {
        return MigrationHistory{
            .dialect = dialect,
            .journal = Journal.init(dialect),
            .records = ManagedVec<HistoryRecord>.init(std.heap.smp_allocator),
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (*r of _.records.items) r.deinit(allocator);
        _.records.deinit();
        _.journal.deinit(allocator);
    }

    /// Appends a new unapplied migration to the history and updates the internal journal.
    pub fn recordMigration(
        *_,
        allocator: std.mem.Allocator,
        tag: []const u8,
        when_ms: i64,
        up_sql: []const u8,
        down_sql: []const u8,
        breakpoints: bool,
    ): !usize {
        const idx = _.records.items.len;
        const tag_owned = try unsafe { allocator.dupe(u8, tag) };
        errdefer { unsafe { allocator.free(tag_owned); } }
        const up_owned = try unsafe { allocator.dupe(u8, up_sql) };
        errdefer { unsafe { allocator.free(up_owned); } }
        const down_owned = try unsafe { allocator.dupe(u8, down_sql) };
        errdefer { unsafe { allocator.free(down_owned); } }

        const rec = HistoryRecord{
            .idx = idx,
            .tag = tag_owned,
            .when_ms = when_ms,
            .up_sql = up_owned,
            .down_sql = down_owned,
            .hash = computeMigrationHash(up_sql),
            .applied = false,
        };
        if (_.records.buf.len == 0) _.records.alloc = allocator;
        try _.records.push(rec);
        try _.journal.addEntry(allocator, JournalEntry{
            .idx = idx,
            .version = _.dialect.snapshotVersion(),
            .when = when_ms,
            .tag = tag_owned,
            .breakpoints = breakpoints,
        });
        return idx;
    }

    /// Marks the next unapplied migration as applied, returning its index (or null if all applied).
    pub fn applyNext(*_): usize? {
        for (*r of _.records.items) {
            if (!r.applied) {
                r.applied = true;
                return r.idx;
            }
        }
        return null;
    }

    /// Marks all pending migrations as applied and returns how many were applied.
    pub fn applyAll(*_): usize {
        let count: usize = 0;
        for (*r of _.records.items) {
            if (!r.applied) {
                r.applied = true;
                count += 1;
            }
        }
        return count;
    }

    /// Marks the most recently applied migration as unapplied, returning its index (or null if none).
    pub fn rollbackLast(*_): usize? {
        let i: usize = _.records.items.len;
        while (i > 0) {
            i -= 1;
            if (_.records.items[i].applied) {
                _.records.items[i].applied = false;
                return _.records.items[i].idx;
            }
        }
        return null;
    }

    pub fn appliedCount(): usize {
        let c: usize = 0;
        for (r of _.records.items) {
            if (r.applied) c += 1;
        }
        return c;
    }

    pub fn pendingCount(): usize {
        return _.records.items.len - _.appliedCount();
    }

    pub fn findByTag(tag: []const u8): HistoryRecord? {
        for (r of _.records.items) {
            if (std.mem.eql(u8, r.tag, tag)) return r;
        }
        return null;
    }

    pub fn findByHash(hash_hex: []const u8): HistoryRecord? {
        for (r of _.records.items) {
            if (std.mem.eql(u8, &r.hash, hash_hex)) return r;
        }
        return null;
    }

    /// Exports the migration history state as a compact JSON report.
    pub fn exportJson(allocator: std.mem.Allocator): ![]u8 {
        let sb = SqlBuilder.init();
        errdefer sb.deinit(allocator);
        try sb.append(allocator, "{\n  \"dialect\": ");
        try sb.appendJsonString(allocator, _.dialect.asStr());
        try sb.append(allocator, ",\n  \"total\": ");
        try sb.appendUsize(allocator, _.records.items.len);
        try sb.append(allocator, ",\n  \"applied\": ");
        try sb.appendUsize(allocator, _.appliedCount());
        try sb.append(allocator, ",\n  \"pending\": ");
        try sb.appendUsize(allocator, _.pendingCount());
        try sb.append(allocator, ",\n  \"records\": [");
        let i: usize = 0;
        while (i < _.records.items.len) {
            const r = _.records.items[i];
            if (i > 0) try sb.appendByte(allocator, ',');
            try sb.append(allocator, "\n    { \"idx\": ");
            try sb.appendUsize(allocator, r.idx);
            try sb.append(allocator, ", \"tag\": ");
            try sb.appendJsonString(allocator, r.tag);
            try sb.append(allocator, ", \"applied\": ");
            try sb.appendBool(allocator, r.applied);
            try sb.append(allocator, ", \"hash\": ");
            try sb.appendJsonString(allocator, &r.hash);
            try sb.append(allocator, " }");
            i += 1;
        }
        try sb.append(allocator, "\n  ]\n}");
        return try sb.toOwnedSlice(allocator);
    }
}
