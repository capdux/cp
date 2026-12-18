// packages/postgres/src/pool.cp
// Pure-CP port of `postgres@4.2.0` `src/pool.js`, `src/large.js`, and `src/subscribe.js`:
// Connection pool scheduler, wait queue, idle/lifetime eviction, LargeObject, and LISTEN/pgoutput WAL.

const std = @import("std");
import { readU16BE, readU32BE, readU64BE } from "cap:bin";
import { PostgresOptions } from "./startup.cp";
import { Connection, ConnState } from "./connection.cp";
import { TxIndicator } from "./protocol.cp";

/// Waiter entry when all pool connections are busy or reserved.
pub struct PoolWaiter {
    pub requestId: u64 = 0;
    pub enqueuedAtMs: u64 = 0;
    pub deadlineMs: u64 = 0;
    pub assignedConnId: u64 = 0;
    pub timedOut: bool = false;
}

/// Snapshot of pool health & utilization metrics.
pub struct PoolStats {
    pub total: usize = 0;
    pub idle: usize = 0;
    pub busy: usize = 0;
    pub reserved: usize = 0;
    pub waiters: usize = 0;
    pub maxSize: usize = 10;
    pub ending: bool = false;
}

/// PostgreSQL Connection Pool (`Pool` in `src/pool.js`).
pub struct Pool {
    pub options: PostgresOptions;
    pub connections: std.ArrayListUnmanaged(Connection);
    pub waiters: std.ArrayListUnmanaged(PoolWaiter);
    pub nextConnId: u64;
    pub nextRequestId: u64;
    pub ending: bool;
    pub ended: bool;

    pub static fn init(opts: PostgresOptions): Pool {
        return Pool{
            options: opts,
            connections: .empty,
            waiters: .empty,
            nextConnId: 1,
            nextRequestId: 1,
            ending: false,
            ended: false,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.connections.items.len) {
            _.connections.items[i].deinit(alloc);
            i += 1;
        }
        _.connections.deinit(alloc);
        _.waiters.deinit(alloc);
    }

    /// Pick the best connection for a query: prefer Idle, then lowest-pipeline Busy, or spawn new up to `max`.
    pub fn acquireForQuery(*_, alloc: std.mem.Allocator, nowMs: u64): usize?! {
        if (_.ending || _.ended) return null;

        // 1. Prefer an idle connection
        let i: usize = 0;
        while (i < _.connections.items.len) {
            if (_.connections.items[i].state == ConnState.Idle) {
                _.connections.items[i].lastActiveAtMs = nowMs;
                return i;
            }
            i += 1;
        }

        // 2. Spawn a new connection if below max pool size
        if (_.connections.items.len < _.options.max) {
            const cid = _.nextConnId;
            _.nextConnId += 1;
            try _.connections.append(alloc, Connection.init(cid, nowMs, _.options.maxPipeline));
            return _.connections.items.len - 1;
        }

        // 3. Pipeline onto the least-loaded non-reserved connection
        let bestIdx: usize? = null;
        let bestDepth: usize = _.options.maxPipeline;
        i = 0;
        while (i < _.connections.items.len) {
            const c = _.connections.items[i];
            if (c.state == ConnState.Busy && c.txStatus == TxIndicator.Idle && c.inflight.items.len < bestDepth) {
                bestDepth = c.inflight.items.len;
                bestIdx = i;
            }
            i += 1;
        }
        return bestIdx;
    }

    /// Exclusively reserve a dedicated connection (for transactions / `sql.reserve()`).
    pub fn reserve(*_, alloc: std.mem.Allocator, nowMs: u64): usize?! {
        if (_.ending || _.ended) return null;
        let i: usize = 0;
        while (i < _.connections.items.len) {
            if (_.connections.items[i].state == ConnState.Idle && _.connections.items[i].inflight.items.len == 0) {
                _.connections.items[i].state = ConnState.Reserved;
                _.connections.items[i].lastActiveAtMs = nowMs;
                return i;
            }
            i += 1;
        }
        if (_.connections.items.len < _.options.max) {
            const cid = _.nextConnId;
            _.nextConnId += 1;
            let conn = Connection.init(cid, nowMs, _.options.maxPipeline);
            conn.state = ConnState.Reserved;
            try _.connections.append(alloc, conn);
            return _.connections.items.len - 1;
        }
        return null;
    }

    /// Release a previously reserved connection back to the idle pool.
    pub fn release(*_, connIdx: usize, nowMs: u64) {
        if (connIdx >= _.connections.items.len) return;
        _.connections.items[connIdx].state = ConnState.Idle;
        _.connections.items[connIdx].lastActiveAtMs = nowMs;
    }

    /// Enqueue a waiter when no connection is immediately available.
    pub fn enqueueWaiter(*_, alloc: std.mem.Allocator, nowMs: u64, timeoutMs: u64): u64! {
        const rid = _.nextRequestId;
        _.nextRequestId += 1;
        try _.waiters.append(alloc, PoolWaiter{
            requestId: rid,
            enqueuedAtMs: nowMs,
            deadlineMs: if (timeoutMs > 0) nowMs + timeoutMs else 0,
        });
        return rid;
    }

    /// Expire timed-out waiters and return count of expired entries.
    pub fn expireWaiters(*_, nowMs: u64): usize {
        let expired: usize = 0;
        let i: usize = 0;
        while (i < _.waiters.items.len) {
            const w = _.waiters.items[i];
            if (w.deadlineMs > 0 && nowMs >= w.deadlineMs && !w.timedOut) {
                _.waiters.items[i].timedOut = true;
                expired += 1;
            }
            i += 1;
        }
        return expired;
    }

    /// Evict idle connections exceeding `idleTimeoutSec` or `maxLifetimeSec`.
    pub fn sweepConnections(*_, alloc: std.mem.Allocator, nowMs: u64): usize {
        let evicted: usize = 0;
        const idleMs: u64 = u64(_.options.idleTimeoutSec) * 1000;
        const lifeMs: u64 = u64(_.options.maxLifetimeSec) * 1000;

        let i: usize = 0;
        while (i < _.connections.items.len) {
            const c = _.connections.items[i];
            const isIdle = c.state == ConnState.Idle && c.inflight.items.len == 0;
            const idleExpired = idleMs > 0 && nowMs >= c.lastActiveAtMs + idleMs;
            const lifeExpired = lifeMs > 0 && nowMs >= c.createdAtMs + lifeMs;
            if (isIdle && (idleExpired || lifeExpired)) {
                let removed = _.connections.orderedRemove(i);
                removed.deinit(alloc);
                evicted += 1;
            } else {
                i += 1;
            }
        }
        return evicted;
    }

    /// Initiate graceful pool shutdown (`sql.end()`).
    pub fn end(*_, alloc: std.mem.Allocator) {
        _.ending = true;
        let i: usize = 0;
        while (i < _.connections.items.len) {
            if (_.connections.items[i].inflight.items.len == 0) {
                _.connections.items[i].state = ConnState.Closed;
                _.connections.items[i].writer.writeTerminate(alloc) catch {};
            } else {
                _.connections.items[i].state = ConnState.Closing;
            }
            i += 1;
        }
        _.ended = true;
    }

    /// Collect current pool statistics.
    pub fn stats(): PoolStats {
        let s = PoolStats{
            total: _.connections.items.len,
            waiters: _.waiters.items.len,
            maxSize: _.options.max,
            ending: _.ending,
        };
        let i: usize = 0;
        while (i < _.connections.items.len) {
            switch (_.connections.items[i].state) {
                ConnState.Idle => s.idle += 1,
                ConnState.Busy => s.busy += 1,
                ConnState.Reserved => s.reserved += 1,
                else => {},
            }
            i += 1;
        }
        return s;
    }
}

/// PostgreSQL Large Object (LO) open mode flags (`src/large.js`).
pub const INV_WRITE: u32 = 0x00020000;
pub const INV_READ: u32 = 0x00040000;

/// Large Object descriptor (`sql.largeObject(oid, mode)`).
pub struct LargeObjectHandle {
    pub oid: u32 = 0;
    pub fd: i32 = -1;
    pub mode: u32 = INV_READ | INV_WRITE;
    pub offset: i64 = 0;
    pub closed: bool = false;

    pub fn seek(*_, pos: i64) {
        _.offset = pos;
    }

    pub fn tell(): i64 {
        return _.offset;
    }

    pub fn close(*_) {
        _.closed = true;
    }
}

/// PostgreSQL Logical Replication `pgoutput` WAL message types (`src/subscribe.js`).
pub enum WalMessageKind {
    Begin = 'B',
    Commit = 'C',
    Origin = 'O',
    Relation = 'R',
    TypeMsg = 'Y',
    Insert = 'I',
    Update = 'U',
    Delete = 'D',
    Truncate = 'T',
    Unknown = 0,
}

/// Parsed `pgoutput` WAL Begin message.
pub struct WalBegin {
    pub finalLsn: u64 = 0;
    pub commitTimestampUs: i64 = 0;
    pub xid: u32 = 0;
}

/// Parsed `pgoutput` WAL Commit message.
pub struct WalCommit {
    pub flags: u8 = 0;
    pub commitLsn: u64 = 0;
    pub endLsn: u64 = 0;
    pub commitTimestampUs: i64 = 0;
}

/// Parsed `pgoutput` WAL Relation header.
pub struct WalRelation {
    pub relationId: u32 = 0;
    pub namespace: string = "";
    pub name: string = "";
    pub replicaIdentity: u8 = 'd';
    pub columnCount: u16 = 0;
}

/// Parse a `pgoutput` logical replication message tag.
pub fn parseWalKind(payload: []const u8): WalMessageKind {
    if (payload.len == 0) return WalMessageKind.Unknown;
    return switch (payload[0]) {
        'B' => WalMessageKind.Begin,
        'C' => WalMessageKind.Commit,
        'O' => WalMessageKind.Origin,
        'R' => WalMessageKind.Relation,
        'Y' => WalMessageKind.TypeMsg,
        'I' => WalMessageKind.Insert,
        'U' => WalMessageKind.Update,
        'D' => WalMessageKind.Delete,
        'T' => WalMessageKind.Truncate,
        else => WalMessageKind.Unknown,
    };
}

/// Parse `pgoutput` Begin ('B') message payload.
pub fn parseWalBegin(payload: []const u8): WalBegin? {
    if (payload.len < 21 || payload[0] != 'B') return null;
    const finalLsn = (readU64BE(payload, 1) ?? 0);
    const tsRaw = (readU64BE(payload, 9) ?? 0);
    const ts: i64 = @bitCast(tsRaw);
    const xid = (readU32BE(payload, 17) ?? 0);
    return WalBegin{
        finalLsn: finalLsn,
        commitTimestampUs: ts,
        xid: xid,
    };
}

/// Parse `pgoutput` Commit ('C') message payload.
pub fn parseWalCommit(payload: []const u8): WalCommit? {
    if (payload.len < 26 || payload[0] != 'C') return null;
    const flags = payload[1];
    const commitLsn = (readU64BE(payload, 2) ?? 0);
    const endLsn = (readU64BE(payload, 10) ?? 0);
    const tsRaw = (readU64BE(payload, 18) ?? 0);
    const ts: i64 = @bitCast(tsRaw);
    return WalCommit{
        flags: flags,
        commitLsn: commitLsn,
        endLsn: endLsn,
        commitTimestampUs: ts,
    };
}

/// Parse `pgoutput` Relation ('R') header metadata.
pub fn parseWalRelation(payload: []const u8): WalRelation? {
    if (payload.len < 8 || payload[0] != 'R') return null;
    const relId = (readU32BE(payload, 1) ?? 0);
    let pos: usize = 5;
    const nsStart = pos;
    while (pos < payload.len && payload[pos] != 0) pos += 1;
    const ns = payload[nsStart..pos];
    if (pos >= payload.len) return null;
    pos += 1;
    const nameStart = pos;
    while (pos < payload.len && payload[pos] != 0) pos += 1;
    const name = payload[nameStart..pos];
    if (pos + 3 >= payload.len) return null;
    pos += 1;
    const repId = payload[pos];
    const colCount = (readU16BE(payload, pos + 1) ?? 0);
    return WalRelation{
        relationId: relId,
        namespace: ns,
        name: name,
        replicaIdentity: repId,
        columnCount: colCount,
    };
}

/// Format an LSN u64 into PostgreSQL `X/YYYYYYYY` notation (`0/16B3748`).
pub fn formatLsn(alloc: std.mem.Allocator, lsn: u64): []u8! {
    const hi: u32 = u32(lsn >> 32);
    const lo: u32 = u32(lsn & 0xffffffff);
    return std.fmt.allocPrint(alloc, "{X}/{X}", .{ hi, lo });
}

/// Parse PostgreSQL `X/Y` LSN string into u64.
pub fn parseLsn(raw: string): u64? {
    const slash = std.mem.indexOfScalar(u8, raw, '/') orelse return null;
    const hi = std.fmt.parseInt(u32, raw[0..slash], 16) catch return null;
    const lo = std.fmt.parseInt(u32, raw[slash + 1 ..], 16) catch return null;
    return (u64(hi) << 32) | u64(lo);
}

/// Subscription pattern matcher (`insert:users`, `*:public.orders`, `*`) matching `src/subscribe.js`.
pub fn matchesSubscribePattern(pattern: string, event: string, schema: string, table: string): bool {
    if (std.mem.eql(u8, pattern, "*")) return true;
    const colon = std.mem.indexOfScalar(u8, pattern, ':') orelse {
        return std.mem.eql(u8, pattern, event);
    };
    const evPat = pattern[0..colon];
    const tblPat = pattern[colon + 1 ..];
    if (!std.mem.eql(u8, evPat, "*") && !std.mem.eql(u8, evPat, event)) return false;
    if (std.mem.eql(u8, tblPat, "*")) return true;
    if (dot := std.mem.indexOfScalar(u8, tblPat, '.')) {
        const sPat = tblPat[0..dot];
        const tPat = tblPat[dot + 1 ..];
        return (std.mem.eql(u8, sPat, "*") || std.mem.eql(u8, sPat, schema)) &&
            (std.mem.eql(u8, tPat, "*") || std.mem.eql(u8, tPat, table));
    }
    return std.mem.eql(u8, tblPat, table);
}
