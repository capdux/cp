// packages/postgres/src/query_cursor.cp
// Named-parameter SQL rewriter (:name -> $1), Result projections/transforms, Cursor state machine,
// and EXPLAIN plan parser for postgres@4.2.0.

const std = @import("std");
import { trim, eqIgnoreCase } from "cap:ascii";
import { PgValue, toCamel, fromCamel } from "./types.cp";
import { QueryResult, PgRow } from "./connection.cp";

/// Column naming transform policy (`transform: postgres.camel` / `postgres.toCamel`).
pub enum ColumnTransform {
    None = 0,
    CamelCase = 1,
    SnakeCase = 2,
    LowerCase = 3,
}

/// Transform a column identifier according to `ColumnTransform`.
pub fn transformColumnName(alloc: std.mem.Allocator, name: string, mode: ColumnTransform): []u8! {
    switch (mode) {
        ColumnTransform.None => return unsafe { alloc.dupe(u8, name) },
        ColumnTransform.CamelCase => return toCamel(alloc, name),
        ColumnTransform.SnakeCase => return fromCamel(alloc, name),
        ColumnTransform.LowerCase => {
            let out = try unsafe { alloc.dupe(u8, name) };
            let i: usize = 0;
            while (i < out.len) {
                if (out[i] >= 'A' && out[i] <= 'Z') out[i] += 32;
                i += 1;
            }
            return out;
        },
    }
}

/// Named parameter binding (`:user_id` -> `$1`).
pub struct NamedParam {
    pub name: string = "";
    pub value: PgValue = PgValue.nullVal();
}

/// Result of rewriting a `:name` SQL template into PostgreSQL `$1, $2` positional syntax.
pub struct RewrittenNamedQuery {
    pub sql: []u8 = "";
    pub values: std.ArrayListUnmanaged(PgValue) = .empty,
    pub missingNames: std.ArrayListUnmanaged(string) = .empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.sql.len > 0) unsafe { alloc.free(_.sql); }
        _.values.deinit(alloc);
        _.missingNames.deinit(alloc);
    }
}

/// Rewrite `:param` placeholders into `$1, $2, ...` while ignoring `::cast`, `'literals'`, `"idents"`,
/// and `--` / `/* */` comments. Reuses the same `$N` index when a named param repeats.
pub fn rewriteNamedParams(alloc: std.mem.Allocator, sql: string, bindings: []const NamedParam): RewrittenNamedQuery! {
    let out = RewrittenNamedQuery{};
    errdefer out.deinit(alloc);

    let buf: std.ArrayListUnmanaged(u8) = .empty;
    errdefer buf.deinit(alloc);

    let assignedNames: std.ArrayListUnmanaged(string) = .empty;
    defer assignedNames.deinit(alloc);

    let i: usize = 0;
    let inSingle = false;
    let inDouble = false;

    while (i < sql.len) {
        const ch = sql[i];
        if (inSingle) {
            try buf.append(alloc, ch);
            if (ch == '\'' && i + 1 < sql.len && sql[i + 1] == '\'') {
                try buf.append(alloc, '\'');
                i += 2;
                continue;
            }
            if (ch == '\'') inSingle = false;
            i += 1;
            continue;
        }
        if (inDouble) {
            try buf.append(alloc, ch);
            if (ch == '"') inDouble = false;
            i += 1;
            continue;
        }
        if (ch == '\'') {
            inSingle = true;
            try buf.append(alloc, ch);
            i += 1;
            continue;
        }
        if (ch == '"') {
            inDouble = true;
            try buf.append(alloc, ch);
            i += 1;
            continue;
        }
        if (ch == '-' && i + 1 < sql.len && sql[i + 1] == '-') {
            while (i < sql.len && sql[i] != '\n') {
                try buf.append(alloc, sql[i]);
                i += 1;
            }
            continue;
        }
        if (ch == ':' && i + 1 < sql.len && sql[i + 1] == ':') {
            // PostgreSQL type cast `::text`
            try buf.appendSlice(alloc, "::");
            i += 2;
            continue;
        }
        if (ch == ':' && i + 1 < sql.len && isIdentStart(sql[i + 1])) {
            const start = i + 1;
            let end = start;
            while (end < sql.len && isIdentCont(sql[end])) end += 1;
            const pname = sql[start..end];

            let existingIdx: usize? = null;
            let k: usize = 0;
            while (k < assignedNames.items.len) {
                if (std.mem.eql(u8, assignedNames.items[k], pname)) {
                    existingIdx = k + 1;
                    break;
                }
                k += 1;
            }

            if (idx := existingIdx) {
                const ph = try std.fmt.allocPrint(alloc, "${d}", .{ idx });
                defer { unsafe { alloc.free(ph); } }
                try buf.appendSlice(alloc, ph);
            } else {
                let foundVal: PgValue? = null;
                let bi: usize = 0;
                while (bi < bindings.len) {
                    if (std.mem.eql(u8, bindings[bi].name, pname)) {
                        foundVal = bindings[bi].value;
                        break;
                    }
                    bi += 1;
                }
                if (fv := foundVal) {
                    try assignedNames.append(alloc, pname);
                    try out.values.append(alloc, fv);
                    const ph = try std.fmt.allocPrint(alloc, "${d}", .{ out.values.items.len });
                    defer { unsafe { alloc.free(ph); } }
                    try buf.appendSlice(alloc, ph);
                } else {
                    try out.missingNames.append(alloc, pname);
                    try buf.append(alloc, ':');
                    try buf.appendSlice(alloc, pname);
                }
            }
            i = end;
            continue;
        }
        try buf.append(alloc, ch);
        i += 1;
    }

    out.sql = try buf.toOwnedSlice(alloc);
    return out;
}

fn isIdentStart(ch: u8): bool {
    return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || ch == '_';
}

fn isIdentCont(ch: u8): bool {
    return isIdentStart(ch) || (ch >= '0' && ch <= '9');
}

/// Extract the single scalar value from row 0, col 0 of a `QueryResult`.
pub fn resultScalar(res: QueryResult): PgValue? {
    if (res.rows.items.len == 0) return null;
    if (res.rows.items[0].values.items.len == 0) return null;
    return res.rows.items[0].values.items[0];
}

/// Pluck a single column across all rows of a `QueryResult`.
pub fn resultPluckColumn(alloc: std.mem.Allocator, res: QueryResult, colName: string): std.ArrayListUnmanaged(PgValue)! {
    let out: std.ArrayListUnmanaged(PgValue) = .empty;
    errdefer out.deinit(alloc);
    const colIdx = res.columnIndex(colName) orelse return out;
    let r: usize = 0;
    while (r < res.rows.items.len) {
        if (colIdx < res.rows.items[r].values.items.len) {
            try out.append(alloc, res.rows.items[r].values.items[colIdx]);
        }
        r += 1;
    }
    return out;
}

/// Streaming cursor state machine (`query.cursor(batchSize)` in `src/query.js`).
pub enum CursorPhase {
    Init = 0,
    Open = 1,
    Exhausted = 2,
    Closed = 3,
}

pub struct QueryCursor {
    pub portalName: string;
    pub batchSize: u32;
    pub phase: CursorPhase;
    pub totalRowsYielded: u64;
    pub batchesFetched: u64;

    pub static fn init(portalName: string, batchSize: u32): QueryCursor {
        return QueryCursor{
            portalName: portalName,
            batchSize: if (batchSize > 0) batchSize else 100,
            phase: CursorPhase.Init,
            totalRowsYielded: 0,
            batchesFetched: 0,
        };
    }

    pub fn open(*_) {
        _.phase = CursorPhase.Open;
    }

    pub fn recordBatch(*_, rowsInBatch: usize, portalSuspended: bool) {
        _.totalRowsYielded += u64(rowsInBatch);
        _.batchesFetched += 1;
        if (!portalSuspended || rowsInBatch < usize(_.batchSize)) {
            _.phase = CursorPhase.Exhausted;
        }
    }

    pub fn close(*_) {
        _.phase = CursorPhase.Closed;
    }

    pub fn isDone(): bool {
        return _.phase == CursorPhase.Exhausted || _.phase == CursorPhase.Closed;
    }
}

/// Parsed summary of a PostgreSQL `EXPLAIN` text output line (`Seq Scan`, `Index Scan`, cost, rows).
pub struct ExplainSummary {
    pub nodeType: string = "";
    pub startupCost: f64 = 0.0;
    pub totalCost: f64 = 0.0;
    pub estimatedRows: u64 = 0;
    pub width: u32 = 0;
    pub isSeqScan: bool = false;
    pub isIndexScan: bool = false;
}

/// Parse the top-level plan node from PostgreSQL `EXPLAIN` text output.
pub fn parseExplainLine(line: string): ExplainSummary {
    let s = ExplainSummary{};
    const trimmed = trim(line);
    if (paren := std.mem.indexOfScalar(u8, trimmed, '(')) {
        s.nodeType = trim(trimmed[0..paren]);
        s.isSeqScan = std.mem.indexOf(u8, s.nodeType, "Seq Scan") != null;
        s.isIndexScan = std.mem.indexOf(u8, s.nodeType, "Index") != null;

        const rest = trimmed[paren + 1 ..];
        if (costPos := std.mem.indexOf(u8, rest, "cost=")) {
            const cStart = costPos + 5;
            if (dots := std.mem.indexOfPos(u8, rest, cStart, "..")) {
                s.startupCost = std.fmt.parseFloat(f64, rest[cStart..dots]) catch 0.0;
                const tStart = dots + 2;
                let tEnd = tStart;
                while (tEnd < rest.len && rest[tEnd] != ' ' && rest[tEnd] != ')') tEnd += 1;
                s.totalCost = std.fmt.parseFloat(f64, rest[tStart..tEnd]) catch 0.0;
            }
        }
        if (rowsPos := std.mem.indexOf(u8, rest, "rows=")) {
            const rStart = rowsPos + 5;
            let rEnd = rStart;
            while (rEnd < rest.len && rest[rEnd] >= '0' && rest[rEnd] <= '9') rEnd += 1;
            s.estimatedRows = std.fmt.parseInt(u64, rest[rStart..rEnd], 10) catch 0;
        }
        if (wPos := std.mem.indexOf(u8, rest, "width=")) {
            const wStart = wPos + 6;
            let wEnd = wStart;
            while (wEnd < rest.len && rest[wEnd] >= '0' && rest[wEnd] <= '9') wEnd += 1;
            s.width = std.fmt.parseInt(u32, rest[wStart..wEnd], 10) catch 0;
        }
    }
    return s;
}

/// Pagination metadata helper for offset/limit or keyset pagination.
pub struct PageWindow {
    pub page: u64 = 1;
    pub pageSize: u64 = 20;
    pub totalItems: u64 = 0;

    pub fn offset(): u64 {
        if (_.page <= 1) return 0;
        return (_.page - 1) * _.pageSize;
    }

    pub fn totalPages(): u64 {
        if (_.pageSize == 0) return 0;
        return (_.totalItems + _.pageSize - 1) / _.pageSize;
    }

    pub fn hasNext(): bool {
        return _.page < _.totalPages();
    }

    pub fn hasPrev(): bool {
        return _.page > 1;
    }
}
