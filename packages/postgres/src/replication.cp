// packages/postgres/src/replication.cp
// Full PostgreSQL logical replication (`pgoutput`) tuple/DML decoders, keepalive/standby status,
// and SubscribeRouter (`src/subscribe.js`).

const std = @import("std");
import { readU16BE, readU32BE, readU64BE, writeU64BE } from "cap:bin";
import { WalRelation, matchesSubscribePattern } from "./pool.cp";

/// Tuple column status tag in `pgoutput` TupleData.
pub enum WalColTag {
    Null = 'n',
    UnchangedToast = 'u',
    Text = 't',
    Binary = 'b',
}

pub struct WalTupleCol {
    pub tag: WalColTag = WalColTag.Null;
    pub data: []const u8 = "";
}

/// Decoded `pgoutput` TupleData (`int16 ncols` + columns).
pub struct WalTuple {
    pub columns: std.ArrayListUnmanaged(WalTupleCol) = .empty,
    pub bytesConsumed: usize = 0,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.columns.deinit(alloc);
    }
}

/// Decode a `pgoutput` TupleData structure starting at `payload[0..]`.
pub fn parseWalTuple(alloc: std.mem.Allocator, payload: []const u8): WalTuple! {
    let tup = WalTuple{};
    errdefer tup.deinit(alloc);
    if (payload.len < 2) return tup;
    const ncols = usize((readU16BE(payload, 0) ?? 0));
    let pos: usize = 2;
    let i: usize = 0;
    while (i < ncols && pos < payload.len) {
        const tag = payload[pos];
        pos += 1;
        if (tag == 'n') {
            try tup.columns.append(alloc, WalTupleCol{ tag: WalColTag.Null });
        } else if (tag == 'u') {
            try tup.columns.append(alloc, WalTupleCol{ tag: WalColTag.UnchangedToast });
        } else if (tag == 't' || tag == 'b') {
            if (pos + 4 > payload.len) break;
            const len = usize((readU32BE(payload, pos) ?? 0));
            pos += 4;
            if (pos + len > payload.len) break;
            try tup.columns.append(alloc, WalTupleCol{
                tag: if (tag == 'b') WalColTag.Binary else WalColTag.Text,
                data: payload[pos .. pos + len],
            });
            pos += len;
        }
        i += 1;
    }
    tup.bytesConsumed = pos;
    return tup;
}

/// Decoded `pgoutput` Insert ('I') message.
pub struct WalInsert {
    pub relationId: u32 = 0;
    pub newTuple: WalTuple = WalTuple{},

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.newTuple.deinit(alloc);
    }
}

pub fn parseWalInsert(alloc: std.mem.Allocator, payload: []const u8): WalInsert?! {
    if (payload.len < 8 || payload[0] != 'I') return null;
    const relId = (readU32BE(payload, 1) ?? 0);
    if (payload[5] != 'N') return null;
    const tup = try parseWalTuple(alloc, payload[6..]);
    return WalInsert{ relationId: relId, newTuple: tup };
}

/// Decoded `pgoutput` Update ('U') message (optional old/key tuple + new tuple).
pub struct WalUpdate {
    pub relationId: u32 = 0;
    pub hasOldTuple: bool = false;
    pub oldTuple: WalTuple = WalTuple{},
    pub newTuple: WalTuple = WalTuple{},

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.oldTuple.deinit(alloc);
        _.newTuple.deinit(alloc);
    }
}

pub fn parseWalUpdate(alloc: std.mem.Allocator, payload: []const u8): WalUpdate?! {
    if (payload.len < 8 || payload[0] != 'U') return null;
    const relId = (readU32BE(payload, 1) ?? 0);
    let pos: usize = 5;
    let upd = WalUpdate{ relationId: relId };
    errdefer upd.deinit(alloc);

    if (payload[pos] == 'K' || payload[pos] == 'O') {
        pos += 1;
        upd.oldTuple = try parseWalTuple(alloc, payload[pos..]);
        upd.hasOldTuple = true;
        pos += upd.oldTuple.bytesConsumed;
    }
    if (pos < payload.len && payload[pos] == 'N') {
        pos += 1;
        upd.newTuple = try parseWalTuple(alloc, payload[pos..]);
    }
    return upd;
}

/// Decoded `pgoutput` Delete ('D') message.
pub struct WalDelete {
    pub relationId: u32 = 0;
    pub isKeyOnly: bool = true;
    pub oldTuple: WalTuple = WalTuple{},

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.oldTuple.deinit(alloc);
    }
}

pub fn parseWalDelete(alloc: std.mem.Allocator, payload: []const u8): WalDelete?! {
    if (payload.len < 8 || payload[0] != 'D') return null;
    const relId = (readU32BE(payload, 1) ?? 0);
    const kind = payload[5];
    if (kind != 'K' && kind != 'O') return null;
    const tup = try parseWalTuple(alloc, payload[6..]);
    return WalDelete{
        relationId: relId,
        isKeyOnly: kind == 'K',
        oldTuple: tup,
    };
}

/// Decoded `pgoutput` Truncate ('T') message.
pub struct WalTruncate {
    pub options: u8 = 0;
    pub relationIds: std.ArrayListUnmanaged(u32) = .empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.relationIds.deinit(alloc);
    }
}

pub fn parseWalTruncate(alloc: std.mem.Allocator, payload: []const u8): WalTruncate?! {
    if (payload.len < 6 || payload[0] != 'T') return null;
    const nRels = usize((readU32BE(payload, 1) ?? 0));
    const opts = payload[5];
    let tr = WalTruncate{ options: opts };
    errdefer tr.deinit(alloc);
    let pos: usize = 6;
    let i: usize = 0;
    while (i < nRels && pos + 4 <= payload.len) {
        try tr.relationIds.append(alloc, (readU32BE(payload, pos) ?? 0));
        pos += 4;
        i += 1;
    }
    return tr;
}

/// Primary keepalive message ('k') sent by PostgreSQL walsender.
pub struct PrimaryKeepalive {
    pub walEndLsn: u64 = 0;
    pub serverTimestampUs: i64 = 0;
    pub replyRequested: bool = false;
}

pub fn parsePrimaryKeepalive(payload: []const u8): PrimaryKeepalive? {
    if (payload.len < 18 || payload[0] != 'k') return null;
    const lsn = (readU64BE(payload, 1) ?? 0);
    const tsRaw = (readU64BE(payload, 9) ?? 0);
    const ts: i64 = @bitCast(tsRaw);
    return PrimaryKeepalive{
        walEndLsn: lsn,
        serverTimestampUs: ts,
        replyRequested: payload[17] != 0,
    };
}

/// Encode 34-byte Standby Status Update ('r') feedback message for PostgreSQL walsender.
pub fn encodeStandbyStatusUpdate(writeLsn: u64, flushLsn: u64, applyLsn: u64, timestampUs: i64, replyRequested: bool): [34]u8 {
    let out: [34]u8 = undefined;
    out[0] = 'r';
    writeU64BE(&out, 1, writeLsn);
    writeU64BE(&out, 9, flushLsn);
    writeU64BE(&out, 17, applyLsn);
    const tsU: u64 = @bitCast(timestampUs);
    writeU64BE(&out, 25, tsU);
    out[33] = if (replyRequested) 1 else 0;
    return out;
}

/// Registered logical-replication subscription pattern & hit counter.
pub struct SubscriptionEntry {
    pub id: u64 = 0;
    pub pattern: string = "*";
    pub matchCount: u64 = 0;
    pub active: bool = true;
}

/// Relation cache + subscription dispatcher (`Subscribe` in `src/subscribe.js`).
pub struct SubscribeRouter {
    pub relations: std.ArrayListUnmanaged(WalRelation);
    pub subscriptions: std.ArrayListUnmanaged(SubscriptionEntry);
    pub lastAppliedLsn: u64;
    pub nextSubId: u64;

    pub static fn init(): SubscribeRouter {
        return SubscribeRouter{
            relations: .empty,
            subscriptions: .empty,
            lastAppliedLsn: 0,
            nextSubId: 1,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.relations.deinit(alloc);
        _.subscriptions.deinit(alloc);
    }

    pub fn registerRelation(*_, alloc: std.mem.Allocator, rel: WalRelation): void! {
        let i: usize = 0;
        while (i < _.relations.items.len) {
            if (_.relations.items[i].relationId == rel.relationId) {
                _.relations.items[i] = rel;
                return;
            }
            i += 1;
        }
        try _.relations.append(alloc, rel);
    }

    pub fn findRelation(relId: u32): WalRelation? {
        let i: usize = 0;
        while (i < _.relations.items.len) {
            if (_.relations.items[i].relationId == relId) return _.relations.items[i];
            i += 1;
        }
        return null;
    }

    pub fn subscribe(*_, alloc: std.mem.Allocator, pattern: string): u64! {
        const id = _.nextSubId;
        _.nextSubId += 1;
        try _.subscriptions.append(alloc, SubscriptionEntry{ id: id, pattern: pattern });
        return id;
    }

    pub fn unsubscribe(*_, id: u64): bool {
        let i: usize = 0;
        while (i < _.subscriptions.items.len) {
            if (_.subscriptions.items[i].id == id) {
                _.subscriptions.items[i].active = false;
                return true;
            }
            i += 1;
        }
        return false;
    }

    /// Dispatch a DML event (`insert`/`update`/`delete`) for a relation ID and return matched count.
    pub fn dispatchEvent(*_, event: string, relId: u32): usize {
        const rel = _.findRelation(relId) orelse return 0;
        let matched: usize = 0;
        let i: usize = 0;
        while (i < _.subscriptions.items.len) {
            if (_.subscriptions.items[i].active &&
                matchesSubscribePattern(_.subscriptions.items[i].pattern, event, rel.namespace, rel.name)) {
                _.subscriptions.items[i].matchCount += 1;
                matched += 1;
            }
            i += 1;
        }
        return matched;
    }

    pub fn commitLsn(*_, lsn: u64) {
        if (lsn > _.lastAppliedLsn) _.lastAppliedLsn = lsn;
    }
}
