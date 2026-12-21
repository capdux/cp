// packages/postgres/src/connection.cp
// Pure-CP port of `postgres@4.2.0` `src/connection.js`, `src/query.js`, and `src/result.js`:
// Prepared statement cache, Query/Result containers, and pipelined Connection state machine.

const std = @import("std");
import { ManagedVec } from "cap:col";

import { WireWriter, BackendFrame, ColumnMeta, TxIndicator, NotificationMsg, CommandTag, parseRowDescription, parseDataRow, parseCommandComplete, parseReadyForQuery, parseNotificationResponse, BE_ROW_DESCRIPTION, BE_DATA_ROW, BE_COMMAND_COMPLETE, BE_READY_FOR_QUERY, BE_ERROR_RESPONSE, BE_NOTICE_RESPONSE, BE_NOTIFICATION, BE_PARSE_COMPLETE, BE_BIND_COMPLETE, BE_NO_DATA, BE_EMPTY_QUERY } from "./protocol.cp";
import { PgValue, WireFormat, encodeTextValue, encodeBinaryValue, decodeTextValue, decodeBinaryValue, inferOid } from "./types.cp";
import { PostgresError, parseErrorFields } from "./errors.cp";
import { BuiltQuery } from "./build.cp";

/// Lifecycle state of an individual `Query`.
pub enum QueryPhase {
    Queued = 0,
    Sent = 1,
    Receiving = 2,
    Completed = 3,
    Failed = 4,
    Cancelled = 5,
    TimedOut = 6,
}

/// A single decoded row of `PgValue` cells.
pub struct PgRow {
    pub values: std.ArrayListUnmanaged(PgValue) = .empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.values.deinit(alloc);
    }
}

/// Query result set matching `src/result.js` (`Result` array + `command`, `count`, `columns`).
pub struct QueryResult {
    pub command: string;
    pub count: usize;
    pub columns: std.ArrayListUnmanaged(ColumnMeta);
    pub rows: std.ArrayListUnmanaged(PgRow);
    pub stmtName: string;

    pub static fn init(): QueryResult {
        return QueryResult{
            command: "",
            count: 0,
            columns: .empty,
            rows: .empty,
            stmtName: "",
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.columns.deinit(alloc);
        let i: usize = 0;
        while (i < _.rows.items.len) {
            _.rows.items[i].deinit(alloc);
            i += 1;
        }
        _.rows.deinit(alloc);
    }

    /// Find column index by name.
    pub fn columnIndex(name: string): usize? {
        let i: usize = 0;
        while (i < _.columns.items.len) {
            if (std.mem.eql(u8, _.columns.items[i].name, name)) return i;
            i += 1;
        }
        return null;
    }

    /// Retrieve cell value at `(rowIdx, colName)`.
    pub fn getCell(rowIdx: usize, colName: string): PgValue? {
        if (rowIdx >= _.rows.items.len) return null;
        if (colIdx := _.columnIndex(colName)) {
            if (colIdx < _.rows.items[rowIdx].values.items.len) {
                return _.rows.items[rowIdx].values.items[colIdx];
            }
        }
        return null;
    }
}

/// Prepared statement metadata cached per connection.
pub struct CachedStatement {
    pub key: []u8 = "";
    pub name: []u8 = "";
    pub hitCount: u64 = 0;
    pub lastUsedSeq: u64 = 0;
}

/// Per-connection prepared statement LRU cache (`StatementCache`).
pub struct StatementCache {
    pub entries: std.ArrayListUnmanaged(CachedStatement);
    pub maxEntries: usize;
    pub nextId: u64;
    pub seq: u64;

    pub static fn init(maxEntries: usize): StatementCache {
        return StatementCache{
            entries: .empty,
            maxEntries: if (maxEntries > 0) maxEntries else 256,
            nextId: 1,
            seq: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            unsafe { alloc.free(_.entries.items[i].key); }
            unsafe { alloc.free(_.entries.items[i].name); }
            i += 1;
        }
        _.entries.deinit(alloc);
    }

    /// Lookup an existing prepared statement name by SQL text.
    pub fn get(*_, sql: string): string? {
        _.seq += 1;
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].key, sql)) {
                _.entries.items[i].hitCount += 1;
                _.entries.items[i].lastUsedSeq = _.seq;
                return _.entries.items[i].name;
            }
            i += 1;
        }
        return null;
    }

    /// Register a SQL string and return its generated prepared statement name (`p1`, `p2`, ...).
    pub fn put(*_, alloc: std.mem.Allocator, sql: string): string! {
        if (existing := _.get(sql)) return existing;
        _.seq += 1;

        // Evict LRU entry if at capacity
        if (_.entries.items.len >= _.maxEntries) {
            let lruIdx: usize = 0;
            let lruSeq = _.entries.items[0].lastUsedSeq;
            let i: usize = 1;
            while (i < _.entries.items.len) {
                if (_.entries.items[i].lastUsedSeq < lruSeq) {
                    lruSeq = _.entries.items[i].lastUsedSeq;
                    lruIdx = i;
                }
                i += 1;
            }
            unsafe { alloc.free(_.entries.items[lruIdx].key); }
            unsafe { alloc.free(_.entries.items[lruIdx].name); }
            * = _.entries.swapRemove(lruIdx);
        }

        const id = _.nextId;
        _.nextId += 1;
        const keyOwned = try unsafe { alloc.dupe(u8, sql) };
        errdefer { unsafe { alloc.free(keyOwned); } }
        const nameOwned = try std.fmt.allocPrint(alloc, "p{d}", .{ id });
        errdefer { unsafe { alloc.free(nameOwned); } }

        try _.entries.append(alloc, CachedStatement{
            key: keyOwned,
            name: nameOwned,
            hitCount: 1,
            lastUsedSeq: _.seq,
        });
        return nameOwned;
    }

    pub fn clear(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            unsafe { alloc.free(_.entries.items[i].key); }
            unsafe { alloc.free(_.entries.items[i].name); }
            i += 1;
        }
        _.entries.clearRetainingCapacity();
    }
}

/// Execution options for a single `Query` (`src/query.js`).
pub struct QueryOpts {
    pub simple: bool = false;
    pub prepare: bool = true;
    pub describeOnly: bool = false;
    pub binaryParams: bool = false;
    pub timeoutMs: u32 = 0;
    pub cursorBatchSize: u32 = 0;
}

/// In-flight or queued PostgreSQL query descriptor.
pub struct ActiveQuery {
    pub id: u64 = 0;
    pub sql: string = "";
    pub stmtName: string = "";
    pub phase: QueryPhase = QueryPhase.Queued;
    pub opts: QueryOpts = QueryOpts{},
    pub result: QueryResult = QueryResult.init(),
    pub err: PostgresError? = null,
    pub startedAtMs: u64 = 0,
    pub finishedAtMs: u64 = 0,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.result.deinit(alloc);
    }
}

/// Connection lifecycle state (`src/connection.js`).
pub enum ConnState {
    Connecting = 0,
    Idle = 1,
    Busy = 2,
    Reserved = 3,
    Closing = 4,
    Closed = 5,
}

/// Pipelined PostgreSQL Connection state machine (`Connection` in `src/connection.js`).
pub struct Connection {
    pub id: u64;
    pub state: ConnState;
    pub txStatus: TxIndicator;
    pub processId: i32;
    pub secretKey: i32;
    pub createdAtMs: u64;
    pub lastActiveAtMs: u64;
    pub maxPipeline: usize;
    pub statements: StatementCache;
    pub writer: WireWriter;
    pub inflight: std.ArrayListUnmanaged(ActiveQuery);
    pub notifications: std.ArrayListUnmanaged(NotificationMsg);
    pub notices: std.ArrayListUnmanaged(PostgresError);
    pub nextQueryId: u64;
    pub queriesExecuted: u64;

    pub static fn init(id: u64, nowMs: u64, maxPipeline: usize): Connection {
        return Connection{
            id: id,
            state: ConnState.Idle,
            txStatus: TxIndicator.Idle,
            processId: 0,
            secretKey: 0,
            createdAtMs: nowMs,
            lastActiveAtMs: nowMs,
            maxPipeline: if (maxPipeline > 0) maxPipeline else 100,
            statements: StatementCache.init(256),
            writer: WireWriter.init(),
            inflight: .empty,
            notifications: .empty,
            notices: .empty,
            nextQueryId: 1,
            queriesExecuted: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.statements.deinit(alloc);
        _.writer.deinit(alloc);
        let i: usize = 0;
        while (i < _.inflight.items.len) {
            _.inflight.items[i].deinit(alloc);
            i += 1;
        }
        _.inflight.deinit(alloc);
        _.notifications.deinit(alloc);
        _.notices.deinit(alloc);
    }

    pub fn canAcceptPipeline(): bool {
        if (_.state == ConnState.Closing || _.state == ConnState.Closed) return false;
        return _.inflight.items.len < _.maxPipeline;
    }

    /// Encode and enqueue a simple or extended-protocol query onto the wire buffer.
    pub fn sendQuery(*_, alloc: std.mem.Allocator, built: BuiltQuery, opts: QueryOpts, nowMs: u64): u64! {
        const qid = _.nextQueryId;
        _.nextQueryId += 1;

        let stmtName: string = "";
        if (opts.simple || (built.params.items.len == 0 && !opts.prepare)) {
            try _.writer.writeQuery(alloc, built.sql);
        } else {
            let needParse = true;
            if (opts.prepare) {
                if (cached := _.statements.get(built.sql)) {
                    stmtName = cached;
                    needParse = false;
                } else {
                    stmtName = try _.statements.put(alloc, built.sql);
                }
            }
            if (needParse) {
                try _.writer.writeParse(alloc, stmtName, built.sql, built.paramOids.items);
            }

            if (opts.describeOnly) {
                try _.writer.writeDescribe(alloc, 'S', stmtName);
                try _.writer.writeSync(alloc);
            } else {
                // Encode params
                let encodedParams: std.ArrayListUnmanaged(([]const u8)?) = .empty;
                let ownedBufs = ManagedVec<[]u8>.init(alloc);
                let paramFormats = ManagedVec<u16>.init(alloc);
                defer {
                    let k: usize = 0;
                    while (k < ownedBufs.items.len) {
                        unsafe { alloc.free(ownedBufs.items[k]); }
                        k += 1;
                    }
                    ownedBufs.deinit();
                    encodedParams.deinit(alloc);
                    paramFormats.deinit();
                }

                let pi: usize = 0;
                while (pi < built.params.items.len) {
                    if (opts.binaryParams) {
                        try paramFormats.push(1);
                        if (b := try encodeBinaryValue(alloc, built.params.items[pi])) {
                            try ownedBufs.push(b);
                            try encodedParams.append(alloc, b);
                        } else {
                            try encodedParams.append(alloc, null);
                        }
                    } else {
                        try paramFormats.push(0);
                        if (t := try encodeTextValue(alloc, built.params.items[pi])) {
                            try ownedBufs.push(t);
                            try encodedParams.append(alloc, t);
                        } else {
                            try encodedParams.append(alloc, null);
                        }
                    }
                    pi += 1;
                }

                let resFmts = ManagedVec<u16>.init(alloc);
                try _.writer.writeBind(alloc, "", stmtName, paramFormats.items, encodedParams.items, resFmts.items);
                if (needParse) {
                    try _.writer.writeDescribe(alloc, 'P', "");
                }
                try _.writer.writeExecute(alloc, "", opts.cursorBatchSize);
                try _.writer.writeSync(alloc);
            }
        }

        let q = ActiveQuery{
            id: qid,
            sql: built.sql,
            stmtName: stmtName,
            phase: QueryPhase.Sent,
            opts: opts,
            result: QueryResult.init(),
            startedAtMs: nowMs,
        };
        q.result.stmtName = stmtName;
        try _.inflight.append(alloc, q);
        _.state = ConnState.Busy;
        _.lastActiveAtMs = nowMs;
        return qid;
    }

    /// Feed a decoded backend frame into the connection and update the head in-flight query.
    pub fn handleBackendFrame(*_, alloc: std.mem.Allocator, frame: BackendFrame, nowMs: u64): void! {
        _.lastActiveAtMs = nowMs;

        // Asynchronous messages can arrive at any time
        if (frame.tag == BE_NOTIFICATION) {
            try _.notifications.append(alloc, parseNotificationResponse(frame.payload));
            return;
        }
        if (frame.tag == BE_NOTICE_RESPONSE) {
            try _.notices.append(alloc, parseErrorFields(frame.payload));
            return;
        }

        if (_.inflight.items.len == 0) {
            if (frame.tag == BE_READY_FOR_QUERY) {
                _.txStatus = parseReadyForQuery(frame.payload);
                if (_.state == ConnState.Busy) _.state = ConnState.Idle;
            }
            return;
        }

        const headIdx = _.firstActiveIndex() orelse return;
        let q = &_.inflight.items[headIdx];

        switch (frame.tag) {
            BE_PARSE_COMPLETE, BE_BIND_COMPLETE, BE_NO_DATA => {
                q.phase = QueryPhase.Receiving;
            },
            BE_ROW_DESCRIPTION => {
                q.phase = QueryPhase.Receiving;
                q.result.columns.deinit(alloc);
                q.result.columns = try parseRowDescription(alloc, frame.payload);
            },
            BE_DATA_ROW => {
                q.phase = QueryPhase.Receiving;
                let cells = try parseDataRow(alloc, frame.payload);
                defer cells.deinit(alloc);
                let row = PgRow{};
                errdefer row.deinit(alloc);
                let ci: usize = 0;
                while (ci < cells.items.len) {
                    if (raw := cells.items[ci]) {
                        const oid = if (ci < q.result.columns.items.len) q.result.columns.items[ci].typeOid else 25;
                        const fmt = if (ci < q.result.columns.items.len) q.result.columns.items[ci].format else WireFormat.Text;
                        const val = if (fmt == WireFormat.Binary) decodeBinaryValue(oid, raw) else decodeTextValue(oid, raw);
                        try row.values.append(alloc, val);
                    } else {
                        try row.values.append(alloc, PgValue.nullVal());
                    }
                    ci += 1;
                }
                try q.result.rows.append(alloc, row);
            },
            BE_COMMAND_COMPLETE => {
                const ct = parseCommandComplete(frame.payload);
                q.result.command = ct.command;
                q.result.count = ct.rowCount;
            },
            BE_EMPTY_QUERY => {
                q.result.command = "";
                q.result.count = 0;
            },
            BE_ERROR_RESPONSE => {
                q.err = parseErrorFields(frame.payload);
                q.phase = QueryPhase.Failed;
                q.finishedAtMs = nowMs;
            },
            BE_READY_FOR_QUERY => {
                _.txStatus = parseReadyForQuery(frame.payload);
                if (q.phase != QueryPhase.Failed) {
                    q.phase = QueryPhase.Completed;
                    q.finishedAtMs = nowMs;
                }
                _.queriesExecuted += 1;
                if (_.firstActiveIndex() == null && _.state == ConnState.Busy) {
                    _.state = ConnState.Idle;
                }
            },
            else => {},
        }
    }

    fn firstActiveIndex(): usize? {
        let i: usize = 0;
        while (i < _.inflight.items.len) {
            const p = _.inflight.items[i].phase;
            if (p == QueryPhase.Queued || p == QueryPhase.Sent || p == QueryPhase.Receiving) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    /// Pop the oldest completed/failed query result from the queue.
    pub fn popFinished(*_): ActiveQuery? {
        if (_.inflight.items.len == 0) return null;
        const p = _.inflight.items[0].phase;
        if (p == QueryPhase.Completed || p == QueryPhase.Failed || p == QueryPhase.Cancelled || p == QueryPhase.TimedOut) {
            return _.inflight.orderedRemove(0);
        }
        return null;
    }
}
