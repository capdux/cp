// packages/rocksdb/src/iterator.cp — RocksDB Direction, IteratorMode, IterateBounds, PrefixRange, DBPinnableSlice, DBRawIterator, DBIterator

const std = @import("std");
import { Status, RocksError, bytesCompare, bytesStartsWith } from "./error.cp";
import { MAX_KEY_BYTES, MAX_VAL_BYTES } from "./write_batch.cp";

pub const MAX_ITER_ENTRIES: usize = 128;

pub enum Direction {
    Forward,
    Reverse,
}

pub enum IteratorModeKind {
    Start,
    End,
    From,
}

pub struct IteratorMode {
    pub kind: IteratorModeKind;
    pub from_key: ([]const u8)?;
    pub direction: Direction;

    pub static fn start(): IteratorMode {
        return IteratorMode { kind: IteratorModeKind.Start, from_key: null, direction: Direction.Forward };
    }
    pub static fn end(): IteratorMode {
        return IteratorMode { kind: IteratorModeKind.End, from_key: null, direction: Direction.Reverse };
    }
    pub static fn from(key: []const u8, dir: Direction): IteratorMode {
        return IteratorMode { kind: IteratorModeKind.From, from_key: key, direction: dir };
    }
}

pub struct IterateBounds {
    pub lower: ([]const u8)?;
    pub upper: ([]const u8)?;

    pub static fn unbounded(): IterateBounds { return IterateBounds { lower: null, upper: null }; }
    pub static fn init(lower: ([]const u8)?, upper: ([]const u8)?): IterateBounds {
        return IterateBounds { lower: lower, upper: upper };
    }

    pub fn contains(key: []const u8): bool {
        if (lo := _.lower) {
            if (bytesCompare(key, lo) < 0) { return false; }
        }
        if (hi := _.upper) {
            if (bytesCompare(key, hi) >= 0) { return false; }
        }
        return true;
    }
}

pub struct PrefixRange {
    pub prefix: []const u8;

    pub static fn init(prefix: []const u8): PrefixRange { return PrefixRange { prefix: prefix }; }
    pub fn matches(key: []const u8): bool { return bytesStartsWith(key, _.prefix); }
}

pub struct Range {
    pub start: []const u8;
    pub limit: []const u8;

    pub static fn new(start: []const u8, limit: []const u8): Range {
        return Range { start: start, limit: limit };
    }
    pub fn contains(key: []const u8): bool {
        return bytesCompare(key, _.start) >= 0 && bytesCompare(key, _.limit) < 0;
    }
}

pub struct DBPinnableSlice {
    pub buf: [MAX_VAL_BYTES]u8;
    pub len_val: usize;

    pub static fn fromSlice(s: []const u8): DBPinnableSlice {
        let p = std.mem.zeroes(DBPinnableSlice);
        let n = if (s.len < MAX_VAL_BYTES) s.len else MAX_VAL_BYTES;
        @memcpy(p.buf[0..n], s[0..n]);
        p.len_val = n;
        return p;
    }

    pub fn asSlice(*_): []const u8 { return _.buf[0.._.len_val]; }
    pub fn len(): usize { return _.len_val; }
    pub fn isEmpty(): bool { return _.len_val == 0; }
}

pub struct IterKV {
    pub key_buf: [MAX_KEY_BYTES]u8;
    pub key_len: usize;
    pub val_buf: [MAX_VAL_BYTES]u8;
    pub val_len: usize;
    pub seq: u64;

    pub static fn init(k: []const u8, v: []const u8, seq: u64): IterKV {
        let kv = std.mem.zeroes(IterKV);
        let kn = if (k.len < MAX_KEY_BYTES) k.len else MAX_KEY_BYTES;
        @memcpy(kv.key_buf[0..kn], k[0..kn]);
        kv.key_len = kn;
        let vn = if (v.len < MAX_VAL_BYTES) v.len else MAX_VAL_BYTES;
        @memcpy(kv.val_buf[0..vn], v[0..vn]);
        kv.val_len = vn;
        kv.seq = seq;
        return kv;
    }

    pub fn key(*_): []const u8 { return _.key_buf[0.._.key_len]; }
    pub fn value(*_): []const u8 { return _.val_buf[0.._.val_len]; }
}

pub struct DBRawIterator {
    pub items: [MAX_ITER_ENTRIES]IterKV;
    pub count: usize;
    pub pos: i64;
    pub is_valid: bool;
    pub status_val: Status;
    pub bounds: IterateBounds;
    pub prefix_filter: ([]const u8)?;

    pub static fn empty(): DBRawIterator {
        let it = std.mem.zeroes(DBRawIterator);
        it.pos = -1;
        it.is_valid = false;
        it.status_val = Status.ok();
        return it;
    }

    pub fn addItem(*_, k: []const u8, v: []const u8, seq: u64) {
        if (!_.bounds.contains(k)) { return; }
        if (pf := _.prefix_filter) {
            if (!bytesStartsWith(k, pf)) { return; }
        }
        if (_.count < MAX_ITER_ENTRIES) {
            _.items[_.count] = IterKV.init(k, v, seq);
            _.count += 1;
        }
    }

    pub fn sortItems(*_) {
        if (_.count <= 1) { return; }
        let i: usize = 1;
        while (i < _.count) {
            let cur = _.items[i];
            let j: usize = i;
            while (j > 0) {
                let prev_item = _.items[j - 1];
                if (bytesCompare(prev_item.key_buf[0..prev_item.key_len], cur.key_buf[0..cur.key_len]) > 0) {
                    _.items[j] = prev_item;
                    j -= 1;
                } else {
                    break;
                }
            }
            _.items[j] = cur;
            i += 1;
        }
    }

    pub fn valid(): bool {
        return _.is_valid && _.pos >= 0 && @as(usize, @intCast(_.pos)) < _.count;
    }

    pub fn status(): Status { return _.status_val; }

    pub fn seekToFirst(*_) {
        if (_.count == 0) {
            _.pos = -1;
            _.is_valid = false;
        } else {
            _.pos = 0;
            _.is_valid = true;
        }
    }

    pub fn seekToLast(*_) {
        if (_.count == 0) {
            _.pos = -1;
            _.is_valid = false;
        } else {
            _.pos = @as(i64, @intCast(_.count - 1));
            _.is_valid = true;
        }
    }

    pub fn seek(*_, target: []const u8) {
        let i: usize = 0;
        while (i < _.count) {
            if (bytesCompare(_.items[i].key_buf[0.._.items[i].key_len], target) >= 0) {
                _.pos = @as(i64, @intCast(i));
                _.is_valid = true;
                return;
            }
            i += 1;
        }
        _.pos = @as(i64, @intCast(_.count));
        _.is_valid = false;
    }

    pub fn seekForPrev(*_, target: []const u8) {
        if (_.count == 0) {
            _.pos = -1;
            _.is_valid = false;
            return;
        }
        let i: i64 = @as(i64, @intCast(_.count - 1));
        while (i >= 0) {
            let idx = @as(usize, @intCast(i));
            if (bytesCompare(_.items[idx].key_buf[0.._.items[idx].key_len], target) <= 0) {
                _.pos = i;
                _.is_valid = true;
                return;
            }
            i -= 1;
        }
        _.pos = -1;
        _.is_valid = false;
    }

    pub fn next(*_) {
        if (!_.valid()) { return; }
        _.pos += 1;
        if (@as(usize, @intCast(_.pos)) >= _.count) {
            _.is_valid = false;
        }
    }

    pub fn prev(*_) {
        if (!_.valid()) { return; }
        _.pos -= 1;
        if (_.pos < 0) {
            _.is_valid = false;
        }
    }

    pub fn key(*_): ([]const u8)? {
        if (!_.valid()) { return null; }
        let idx = @as(usize, @intCast(_.pos));
        return _.items[idx].key_buf[0.._.items[idx].key_len];
    }

    pub fn value(*_): ([]const u8)? {
        if (!_.valid()) { return null; }
        let idx = @as(usize, @intCast(_.pos));
        return _.items[idx].val_buf[0.._.items[idx].val_len];
    }

    pub fn len(): usize { return _.count; }
}

pub struct DBIterator {
    pub raw: DBRawIterator;
    pub direction: Direction;
    pub just_seeked: bool;

    pub static fn fromRaw(raw: DBRawIterator, mode: IteratorMode): DBIterator {
        let it = DBIterator { raw: raw, direction: mode.direction, just_seeked: true };
        switch (mode.kind) {
            IteratorModeKind.Start => { it.raw.seekToFirst(); it.direction = Direction.Forward; },
            IteratorModeKind.End => { it.raw.seekToLast(); it.direction = Direction.Reverse; },
            IteratorModeKind.From => {
                if (fk := mode.from_key) {
                    if (mode.direction == Direction.Forward) { it.raw.seek(fk); }
                    else { it.raw.seekForPrev(fk); }
                } else {
                    it.raw.seekToFirst();
                }
            },
        }
        return it;
    }

    pub fn setMode(*_, mode: IteratorMode) {
        _.direction = mode.direction;
        _.just_seeked = true;
        switch (mode.kind) {
            IteratorModeKind.Start => { _.raw.seekToFirst(); _.direction = Direction.Forward; },
            IteratorModeKind.End => { _.raw.seekToLast(); _.direction = Direction.Reverse; },
            IteratorModeKind.From => {
                if (fk := mode.from_key) {
                    if (mode.direction == Direction.Forward) { _.raw.seek(fk); }
                    else { _.raw.seekForPrev(fk); }
                }
            },
        }
    }

    pub fn nextItem(*_): (IterKV)? {
        if (!_.raw.valid()) { return null; }
        if (!_.just_seeked) {
            if (_.direction == Direction.Forward) { _.raw.next(); } else { _.raw.prev(); }
            if (!_.raw.valid()) { return null; }
        }
        _.just_seeked = false;
        let idx = @as(usize, @intCast(_.raw.pos));
        return _.raw.items[idx];
    }

    pub fn countRemaining(*_): usize {
        let n: usize = 0;
        while (_.nextItem() != null) { n += 1; }
        return n;
    }
}
