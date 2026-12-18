// packages/postgres/src/sql_helpers.cp
// Advanced SQL builders (UPSERT, RETURNING, ORDER BY, cursors), batch pipelining, and query diagnostics.

const std = @import("std");
import { PgValue } from "./types.cp";
import { SqlBuilder, ColumnValue, BuiltQuery, escapeIdentifier } from "./build.cp";
import { WireWriter } from "./protocol.cp";

/// Sort direction for `ORDER BY` clauses.
pub enum SortDir {
    Asc = 0,
    Desc = 1,
}

pub struct OrderByItem {
    pub column: string = "";
    pub dir: SortDir = SortDir.Asc;
    pub nullsLast: bool = false;
}

/// Build `INSERT INTO "table" (...) VALUES (...) ON CONFLICT ("conflict_col") DO UPDATE SET ...`.
pub fn buildUpsertQuery(
    alloc: std.mem.Allocator,
    table: string,
    cols: []const ColumnValue,
    conflictCols: []const string,
    updateCols: []const string,
    returningCols: []const string,
): BuiltQuery! {
    let b = SqlBuilder.init();
    defer b.deinit(alloc);

    try b.raw(alloc, "INSERT INTO ");
    try b.ident(alloc, table);
    try b.raw(alloc, " ");
    try b.insertRow(alloc, cols);

    if (conflictCols.len > 0) {
        try b.raw(alloc, " ON CONFLICT (");
        try b.selectColumns(alloc, conflictCols);
        try b.raw(alloc, ")");
        if (updateCols.len == 0) {
            try b.raw(alloc, " DO NOTHING");
        } else {
            try b.raw(alloc, " DO UPDATE SET ");
            let i: usize = 0;
            while (i < updateCols.len) {
                if (i > 0) try b.raw(alloc, ", ");
                try b.ident(alloc, updateCols[i]);
                try b.raw(alloc, " = EXCLUDED.");
                try b.ident(alloc, updateCols[i]);
                i += 1;
            }
        }
    }

    if (returningCols.len > 0) {
        try b.raw(alloc, " RETURNING ");
        try b.selectColumns(alloc, returningCols);
    }

    return b.build(alloc);
}

/// Build an `ORDER BY` clause with optional `LIMIT` and `OFFSET`.
pub fn buildOrderLimitClause(
    alloc: std.mem.Allocator,
    orderBy: []const OrderByItem,
    limit: u64?,
    offset: u64?,
): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    if (orderBy.len > 0) {
        try out.appendSlice(alloc, "ORDER BY ");
        let i: usize = 0;
        while (i < orderBy.len) {
            if (i > 0) try out.appendSlice(alloc, ", ");
            const esc = try escapeIdentifier(alloc, orderBy[i].column);
            defer alloc.free(esc);
            try out.appendSlice(alloc, esc);
            try out.appendSlice(alloc, if (orderBy[i].dir == SortDir.Desc) " DESC" else " ASC");
            if (orderBy[i].nullsLast) try out.appendSlice(alloc, " NULLS LAST");
            i += 1;
        }
    }

    if (lim := limit) {
        if (out.items.len > 0) try out.append(alloc, ' ');
        const s = try std.fmt.allocPrint(alloc, "LIMIT {d}", .{ lim });
        defer alloc.free(s);
        try out.appendSlice(alloc, s);
    }
    if (off := offset) {
        if (out.items.len > 0) try out.append(alloc, ' ');
        const s = try std.fmt.allocPrint(alloc, "OFFSET {d}", .{ off });
        defer alloc.free(s);
        try out.appendSlice(alloc, s);
    }
    return out.toOwnedSlice(alloc);
}

/// Server-side cursor helper (`DECLARE` / `FETCH` / `CLOSE`).
pub fn buildDeclareCursorSql(alloc: std.mem.Allocator, cursorName: string, querySql: string, hold: bool): []u8! {
    const esc = try escapeIdentifier(alloc, cursorName);
    defer alloc.free(esc);
    if (hold) {
        return std.fmt.allocPrint(alloc, "DECLARE {s} CURSOR WITH HOLD FOR {s}", .{ esc, querySql });
    }
    return std.fmt.allocPrint(alloc, "DECLARE {s} CURSOR FOR {s}", .{ esc, querySql });
}

pub fn buildFetchCursorSql(alloc: std.mem.Allocator, cursorName: string, batchSize: u32): []u8! {
    const esc = try escapeIdentifier(alloc, cursorName);
    defer alloc.free(esc);
    return std.fmt.allocPrint(alloc, "FETCH {d} FROM {s}", .{ batchSize, esc });
}

pub fn buildCloseCursorSql(alloc: std.mem.Allocator, cursorName: string): []u8! {
    const esc = try escapeIdentifier(alloc, cursorName);
    defer alloc.free(esc);
    return std.fmt.allocPrint(alloc, "CLOSE {s}", .{ esc });
}

/// Pipelined batch encoder (`sql.batch` / `batch()` in `src/connection.js`).
/// Packs multiple extended queries into one wire buffer with a single trailing `Sync`.
pub struct QueryBatchPipeline {
    pub writer: WireWriter;
    pub queryCount: usize;

    pub static fn init(): QueryBatchPipeline {
        return QueryBatchPipeline{
            writer: WireWriter.init(),
            queryCount: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.writer.deinit(alloc);
    }

    pub fn addSimple(*_, alloc: std.mem.Allocator, sql: string): void! {
        try _.writer.writeQuery(alloc, sql);
        _.queryCount += 1;
    }

    pub fn addPrepared(*_, alloc: std.mem.Allocator, stmtName: string, sql: string, paramOids: []const u32): void! {
        try _.writer.writeParse(alloc, stmtName, sql, paramOids);
        let emptyFmts: std.ArrayListUnmanaged(u16) = .empty;
        let emptyParams: std.ArrayListUnmanaged(([]const u8)?) = .empty;
        defer emptyFmts.deinit(alloc);
        defer emptyParams.deinit(alloc);
        try _.writer.writeBind(alloc, "", stmtName, emptyFmts.items, emptyParams.items, emptyFmts.items);
        try _.writer.writeExecute(alloc, "", 0);
        _.queryCount += 1;
    }

    pub fn finishBatch(*_, alloc: std.mem.Allocator): void! {
        try _.writer.writeSync(alloc);
    }

    pub fn bytes(): []const u8 {
        return _.writer.buf.items;
    }
}

/// Per-client query latency & slow-query diagnostics collector (`src/diagnostics.js` + `slow()`).
pub struct SlowQueryRecord {
    pub sql: string = "";
    pub durationMs: u64 = 0;
    pub rowCount: usize = 0;
}

pub struct QueryDiagnostics {
    pub slowThresholdMs: u64;
    pub totalQueries: u64;
    pub failedQueries: u64;
    pub totalRows: u64;
    pub totalDurationMs: u64;
    pub maxDurationMs: u64;
    pub slowQueries: std.ArrayListUnmanaged(SlowQueryRecord);

    pub static fn init(slowThresholdMs: u64): QueryDiagnostics {
        return QueryDiagnostics{
            slowThresholdMs: if (slowThresholdMs > 0) slowThresholdMs else 1000,
            totalQueries: 0,
            failedQueries: 0,
            totalRows: 0,
            totalDurationMs: 0,
            maxDurationMs: 0,
            slowQueries: .{},
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.slowQueries.deinit(alloc);
    }

    pub fn record(*_, alloc: std.mem.Allocator, sql: string, durationMs: u64, rowCount: usize, failed: bool): void! {
        _.totalQueries += 1;
        if (failed) _.failedQueries += 1;
        _.totalRows += u64(rowCount);
        _.totalDurationMs += durationMs;
        if (durationMs > _.maxDurationMs) _.maxDurationMs = durationMs;
        if (durationMs >= _.slowThresholdMs) {
            try _.slowQueries.append(alloc, SlowQueryRecord{
                sql: sql,
                durationMs: durationMs,
                rowCount: rowCount,
            });
        }
    }

    pub fn avgDurationMs(): f64 {
        if (_.totalQueries == 0) return 0.0;
        return f64(_.totalDurationMs) / f64(_.totalQueries);
    }
}
