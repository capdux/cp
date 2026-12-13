// packages/rocksdb/src/memtable_skiplist.cp — RocksDB Arena, InternalKeyCodec & Inline SkipList MemTable

const std = @import("std");
import { bytesCompare, bytesEqual, fnv1aHash64, encodeFixed64Le, decodeFixed64Le } from "./error.cp";
import { BloomFilter } from "./column_family.cp";

pub const SKIPLIST_MAX_HEIGHT: usize = 8;
pub const SKIPLIST_MAX_NODES: usize = 128;
pub const ARENA_BLOCK_BYTES: usize = 4096;

pub enum InternalValueType {
    Deletion,
    Value,
    Merge,
    LogData,
    ColumnFamilyDeletion,
    ColumnFamilyValue,
    ColumnFamilyMerge,
    SingleDeletion,
    ColumnFamilySingleDeletion,
    RangeDeletion,
    ColumnFamilyRangeDeletion,
    BlobIndex,
    WideColumnEntity,
}

pub fn internalValueTypeCode(t: InternalValueType): u8 {
    switch (t) {
        InternalValueType.Deletion => return 0,
        InternalValueType.Value => return 1,
        InternalValueType.Merge => return 2,
        InternalValueType.LogData => return 3,
        InternalValueType.ColumnFamilyDeletion => return 4,
        InternalValueType.ColumnFamilyValue => return 5,
        InternalValueType.ColumnFamilyMerge => return 6,
        InternalValueType.SingleDeletion => return 7,
        InternalValueType.ColumnFamilySingleDeletion => return 8,
        InternalValueType.RangeDeletion => return 15,
        InternalValueType.ColumnFamilyRangeDeletion => return 16,
        InternalValueType.BlobIndex => return 17,
        InternalValueType.WideColumnEntity => return 22,
    }
}

pub fn packSequenceAndType(seq: u64, vtype: InternalValueType): u64 {
    return (seq << 8) | @as(u64, internalValueTypeCode(vtype));
}

pub fn unpackSequence(tag: u64): u64 {
    return tag >> 8;
}

pub fn unpackValueTypeCode(tag: u64): u8 {
    return @as(u8, @truncate(tag & 0xFF));
}

pub struct InternalKey {
    pub user_key_buf: [64]u8;
    pub user_key_len: usize;
    pub seq: u64;
    pub vtype: InternalValueType;

    pub static fn init(uk: []const u8, seq: u64, vt: InternalValueType): InternalKey {
        let k = std.mem.zeroes(InternalKey);
        let n = if (uk.len < 64) uk.len else 64;
        @memcpy(k.user_key_buf[0..n], uk[0..n]);
        k.user_key_len = n;
        k.seq = seq;
        k.vtype = vt;
        return k;
    }

    pub fn userKey(*_): []const u8 { return _.user_key_buf[0.._.user_key_len]; }

    pub fn encode(out: []u8): usize {
        if (out.len < _.user_key_len + 8) { return 0; }
        @memcpy(out[0.._.user_key_len], _.user_key_buf[0.._.user_key_len]);
        let tag = packSequenceAndType(_.seq, _.vtype);
        let tb = std.mem.zeroes([8]u8);
        encodeFixed64Le(tag, &tb);
        @memcpy(out[_.user_key_len.._.user_key_len + 8], tb[0..8]);
        return _.user_key_len + 8;
    }

    pub static fn compareInternal(a: InternalKey, b: InternalKey): i32 {
        let c = bytesCompare(a.user_key_buf[0..a.user_key_len], b.user_key_buf[0..b.user_key_len]);
        if (c != 0) { return c; }
        // Higher sequence number sorts first
        if (a.seq > b.seq) { return -1; }
        if (a.seq < b.seq) { return 1; }
        return 0;
    }
}

pub struct ArenaStats {
    pub bytes_allocated: usize;
    pub block_count: usize;
    pub wasted_bytes: usize;
    pub allocation_count: u64;
}

pub struct ArenaBuffer {
    pub data: [ARENA_BLOCK_BYTES]u8;
    pub offset: usize;
    pub alloc_count: u64;

    pub static fn init(): ArenaBuffer { return std.mem.zeroes(ArenaBuffer); }

    pub fn allocate(*_, n: usize): (usize)? {
        let aligned = (n + 7) & ~@as(usize, 7);
        if (_.offset + aligned > ARENA_BLOCK_BYTES) { return null; }
        let start = _.offset;
        _.offset += aligned;
        _.alloc_count += 1;
        return start;
    }

    pub fn bytesRemaining(): usize { return ARENA_BLOCK_BYTES - _.offset; }
    pub fn memoryUsage(): usize { return _.offset; }
    pub fn reset(*_) { _.offset = 0; _.alloc_count = 0; }

    pub fn stats(): ArenaStats {
        return ArenaStats {
            bytes_allocated: _.offset,
            block_count: 1,
            wasted_bytes: ARENA_BLOCK_BYTES - _.offset,
            allocation_count: _.alloc_count,
        };
    }
}

pub struct SkipListNode {
    pub in_use: bool;
    pub key: InternalKey;
    pub val_buf: [64]u8;
    pub val_len: usize;
    pub height: usize;
    pub next: [SKIPLIST_MAX_HEIGHT]i32;
}

pub struct MemTableSkipList {
    pub nodes: [SKIPLIST_MAX_NODES]SkipListNode;
    pub node_count: usize;
    pub head_next: [SKIPLIST_MAX_HEIGHT]i32;
    pub max_height: usize;
    pub rng_state: u64;
    pub bloom: BloomFilter;
    pub approximate_bytes: u64;
    pub num_entries: u64;
    pub num_deletes: u64;

    pub static fn init(): MemTableSkipList {
        let sl = std.mem.zeroes(MemTableSkipList);
        sl.max_height = 1;
        sl.rng_state = 0x9e3779b97f4a7c15;
        sl.bloom = BloomFilter.init(10);
        let i: usize = 0;
        while (i < SKIPLIST_MAX_HEIGHT) {
            sl.head_next[i] = -1;
            i += 1;
        }
        return sl;
    }

    pub fn randomHeight(*_): usize {
        let h: usize = 1;
        while (h < SKIPLIST_MAX_HEIGHT) {
            _.rng_state = _.rng_state *% 6364136223846793005 +% 1442695040888963407;
            if (((_.rng_state >> 32) & 3) != 0) { break; }
            h += 1;
        }
        return h;
    }

    pub fn insert(*_, ikey: InternalKey, value: []const u8): bool {
        if (_.node_count >= SKIPLIST_MAX_NODES) { return false; }
        let prev = std.mem.zeroes([SKIPLIST_MAX_HEIGHT]i32);
        let i_init: usize = 0;
        while (i_init < SKIPLIST_MAX_HEIGHT) { prev[i_init] = -1; i_init += 1; }

        let cur: i32 = -1;
        let lvl: i32 = @as(i32, @intCast(_.max_height)) - 1;
        while (lvl >= 0) {
            let u_lvl = @as(usize, @intCast(lvl));
            while (true) {
                let nxt = if (cur < 0) _.head_next[u_lvl] else _.nodes[@as(usize, @intCast(cur))].next[u_lvl];
                if (nxt < 0) { break; }
                let n_idx = @as(usize, @intCast(nxt));
                if (InternalKey.compareInternal(_.nodes[n_idx].key, ikey) < 0) {
                    cur = nxt;
                } else {
                    break;
                }
            }
            prev[u_lvl] = cur;
            lvl -= 1;
        }

        let h = _.randomHeight();
        if (h > _.max_height) {
            let k: usize = _.max_height;
            while (k < h) { prev[k] = -1; k += 1; }
            _.max_height = h;
        }

        let slot = _.node_count;
        _.node_count += 1;
        _.nodes[slot] = std.mem.zeroes(SkipListNode);
        _.nodes[slot].in_use = true;
        _.nodes[slot].key = ikey;
        let vn = if (value.len < 64) value.len else 64;
        @memcpy(_.nodes[slot].val_buf[0..vn], value[0..vn]);
        _.nodes[slot].val_len = vn;
        _.nodes[slot].height = h;

        let lv: usize = 0;
        while (lv < h) {
            if (prev[lv] < 0) {
                _.nodes[slot].next[lv] = _.head_next[lv];
                _.head_next[lv] = @as(i32, @intCast(slot));
            } else {
                let pidx = @as(usize, @intCast(prev[lv]));
                _.nodes[slot].next[lv] = _.nodes[pidx].next[lv];
                _.nodes[pidx].next[lv] = @as(i32, @intCast(slot));
            }
            lv += 1;
        }

        _.bloom.add(ikey.user_key_buf[0..ikey.user_key_len]);
        _.approximate_bytes += @as(u64, ikey.user_key_len + vn + 48);
        _.num_entries += 1;
        if (ikey.vtype == InternalValueType.Deletion) { _.num_deletes += 1; }
        return true;
    }

    pub fn lookup(user_key: []const u8, max_seq: u64, out_val: []u8): (usize)? {
        if (!_.bloom.mayContain(user_key)) { return null; }
        let target = InternalKey.init(user_key, max_seq, InternalValueType.Value);
        let cur: i32 = -1;
        let lvl: i32 = @as(i32, @intCast(_.max_height)) - 1;
        while (lvl >= 0) {
            let u_lvl = @as(usize, @intCast(lvl));
            while (true) {
                let nxt = if (cur < 0) _.head_next[u_lvl] else _.nodes[@as(usize, @intCast(cur))].next[u_lvl];
                if (nxt < 0) { break; }
                let n_idx = @as(usize, @intCast(nxt));
                if (InternalKey.compareInternal(_.nodes[n_idx].key, target) < 0) {
                    cur = nxt;
                } else {
                    break;
                }
            }
            lvl -= 1;
        }
        let cand = if (cur < 0) _.head_next[0] else _.nodes[@as(usize, @intCast(cur))].next[0];
        if (cand < 0) { return null; }
        let cidx = @as(usize, @intCast(cand));
        let nk = _.nodes[cidx].key;
        if (!bytesEqual(nk.user_key_buf[0..nk.user_key_len], user_key)) { return null; }
        if (nk.seq > max_seq) { return null; }
        if (nk.vtype == InternalValueType.Deletion) { return null; }
        let vn = _.nodes[cidx].val_len;
        let copy_n = if (vn <= out_val.len) vn else out_val.len;
        @memcpy(out_val[0..copy_n], _.nodes[cidx].val_buf[0..copy_n]);
        return copy_n;
    }

    pub fn count(): usize { return _.node_count; }
}
