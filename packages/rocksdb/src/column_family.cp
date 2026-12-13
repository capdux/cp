// packages/rocksdb/src/column_family.cp — ColumnFamily, SliceTransform, Comparator, MergeOperator, CompactionFilter, BloomFilter, RateLimiter

const std = @import("std");
import { bytesCompare, bytesEqual, bytesStartsWith, fnv1aHash64 } from "./error.cp";
import { Options } from "./options_db.cp";

pub const DEFAULT_COLUMN_FAMILY_NAME: []const u8 = "default";

pub enum ColumnFamilyTtlKind {
    Disabled,
    Same,
    Duration,
}

pub struct ColumnFamilyTtl {
    pub kind: ColumnFamilyTtlKind;
    pub seconds: u64;

    pub static fn disabled(): ColumnFamilyTtl {
        return ColumnFamilyTtl { kind: ColumnFamilyTtlKind.Disabled, seconds: 0 };
    }
    pub static fn same(): ColumnFamilyTtl {
        return ColumnFamilyTtl { kind: ColumnFamilyTtlKind.Same, seconds: 0 };
    }
    pub static fn duration(secs: u64): ColumnFamilyTtl {
        return ColumnFamilyTtl { kind: ColumnFamilyTtlKind.Duration, seconds: secs };
    }
    pub fn isEnabled(): bool { return _.kind != ColumnFamilyTtlKind.Disabled; }
    pub fn ttlSeconds(): u64 { return _.seconds; }
}

pub struct ColumnFamilyDescriptor {
    pub cf_name: []const u8;
    pub options: Options;
    pub ttl_val: ColumnFamilyTtl;

    pub static fn new(cf_n: []const u8, options: Options): ColumnFamilyDescriptor {
        return ColumnFamilyDescriptor {
            cf_name: cf_n,
            options: options,
            ttl_val: ColumnFamilyTtl.disabled(),
        };
    }

    pub static fn newWithTtl(cf_n: []const u8, options: Options, ttl_in: ColumnFamilyTtl): ColumnFamilyDescriptor {
        return ColumnFamilyDescriptor {
            cf_name: cf_n,
            options: options,
            ttl_val: ttl_in,
        };
    }

    pub fn setTtl(*_, ttl_in: ColumnFamilyTtl) { _.ttl_val = ttl_in; }
    pub fn name(): []const u8 { return _.cf_name; }
    pub fn ttl(): ColumnFamilyTtl { return _.ttl_val; }
}

pub struct ColumnFamilyHandle {
    pub id: u32;
    pub cf_name: []const u8;
    pub active: bool;

    pub static fn init(id: u32, cf_n: []const u8): ColumnFamilyHandle {
        return ColumnFamilyHandle { id: id, cf_name: cf_n, active: true };
    }

    pub fn isDefault(): bool { return _.id == 0 || bytesEqual(_.cf_name, DEFAULT_COLUMN_FAMILY_NAME); }
    pub fn name(): []const u8 { return _.cf_name; }
    pub fn cfId(): u32 { return _.id; }
}

pub enum SliceTransformKind {
    Noop,
    FixedPrefix,
    CappedPrefix,
    Delimiter,
}

pub struct SliceTransform {
    pub kind: SliceTransformKind;
    pub prefix_len: usize;
    pub delimiter: u8;
    pub name_str: []const u8;

    pub static fn createNoop(): SliceTransform {
        return SliceTransform {
            kind: SliceTransformKind.Noop,
            prefix_len: 0,
            delimiter: 0,
            name_str: "rocksdb.Noop",
        };
    }

    pub static fn createFixedPrefix(len: usize): SliceTransform {
        return SliceTransform {
            kind: SliceTransformKind.FixedPrefix,
            prefix_len: len,
            delimiter: 0,
            name_str: "rocksdb.FixedPrefix",
        };
    }

    pub static fn createCappedPrefix(len: usize): SliceTransform {
        return SliceTransform {
            kind: SliceTransformKind.CappedPrefix,
            prefix_len: len,
            delimiter: 0,
            name_str: "rocksdb.CappedPrefix",
        };
    }

    pub static fn createDelimiter(delim: u8): SliceTransform {
        return SliceTransform {
            kind: SliceTransformKind.Delimiter,
            prefix_len: 0,
            delimiter: delim,
            name_str: "rocksdb.Delimiter",
        };
    }

    pub fn inDomain(key: []const u8): bool {
        switch (_.kind) {
            SliceTransformKind.Noop => return true,
            SliceTransformKind.FixedPrefix => return key.len >= _.prefix_len,
            SliceTransformKind.CappedPrefix => return true,
            SliceTransformKind.Delimiter => {
                let i: usize = 0;
                while (i < key.len) {
                    if (key[i] == _.delimiter) { return true; }
                    i += 1;
                }
                return false;
            },
        }
    }

    pub fn transform(key: []const u8): []const u8 {
        switch (_.kind) {
            SliceTransformKind.Noop => return key,
            SliceTransformKind.FixedPrefix => {
                if (key.len >= _.prefix_len) { return key[0.._.prefix_len]; }
                return key;
            },
            SliceTransformKind.CappedPrefix => {
                let n = if (key.len < _.prefix_len) key.len else _.prefix_len;
                return key[0..n];
            },
            SliceTransformKind.Delimiter => {
                let i: usize = 0;
                while (i < key.len) {
                    if (key[i] == _.delimiter) { return key[0..i]; }
                    i += 1;
                }
                return key;
            },
        }
    }

    pub fn sameResultWhenAppended(key: []const u8): bool {
        return _.inDomain(key);
    }

    pub fn name(): []const u8 { return _.name_str; }
}

pub enum ComparatorKind {
    Bytewise,
    ReverseBytewise,
    LengthFirst,
    TimestampAware,
}

pub struct Comparator {
    pub kind: ComparatorKind;
    pub ts_size: usize;
    pub name_str: []const u8;

    pub static fn bytewise(): Comparator {
        return Comparator { kind: ComparatorKind.Bytewise, ts_size: 0, name_str: "leveldb.BytewiseComparator" };
    }

    pub static fn reverseBytewise(): Comparator {
        return Comparator { kind: ComparatorKind.ReverseBytewise, ts_size: 0, name_str: "rocksdb.ReverseBytewiseComparator" };
    }

    pub static fn lengthFirst(): Comparator {
        return Comparator { kind: ComparatorKind.LengthFirst, ts_size: 0, name_str: "rocksdb.LengthFirstComparator" };
    }

    pub static fn withTimestamp(ts_size: usize): Comparator {
        return Comparator { kind: ComparatorKind.TimestampAware, ts_size: ts_size, name_str: "rocksdb.BytewiseComparator.u64ts" };
    }

    pub fn compare(a: []const u8, b: []const u8): i32 {
        switch (_.kind) {
            ComparatorKind.Bytewise => return bytesCompare(a, b),
            ComparatorKind.ReverseBytewise => return -bytesCompare(a, b),
            ComparatorKind.LengthFirst => {
                if (a.len < b.len) { return -1; }
                if (a.len > b.len) { return 1; }
                return bytesCompare(a, b);
            },
            ComparatorKind.TimestampAware => {
                let ua = if (a.len >= _.ts_size) a[0..a.len - _.ts_size] else a;
                let ub = if (b.len >= _.ts_size) b[0..b.len - _.ts_size] else b;
                let c = bytesCompare(ua, ub);
                if (c != 0) { return c; }
                let ta = if (a.len >= _.ts_size) a[a.len - _.ts_size..a.len] else a[0..0];
                let tb = if (b.len >= _.ts_size) b[b.len - _.ts_size..b.len] else b[0..0];
                return -bytesCompare(ta, tb);
            },
        }
    }

    pub fn compareWithoutTs(a: []const u8, a_has_ts: bool, b: []const u8, b_has_ts: bool): i32 {
        let ua = if (a_has_ts && a.len >= _.ts_size) a[0..a.len - _.ts_size] else a;
        let ub = if (b_has_ts && b.len >= _.ts_size) b[0..b.len - _.ts_size] else b;
        return bytesCompare(ua, ub);
    }

    pub fn equal(a: []const u8, b: []const u8): bool { return _.compare(a, b) == 0; }
    pub fn name(): []const u8 { return _.name_str; }
    pub fn timestampSize(): usize { return _.ts_size; }
}

pub enum MergeOpKind {
    Concat,
    AddU64Le,
    MaxU64Le,
    OverwriteLast,
    CommaJoin,
}

pub struct MergeOperands {
    pub items: [16]([]const u8)?;
    pub count: usize;

    pub static fn init(): MergeOperands { return std.mem.zeroes(MergeOperands); }

    pub fn push(*_, op: []const u8): bool {
        if (_.count >= 16) { return false; }
        _.items[_.count] = op;
        _.count += 1;
        return true;
    }

    pub fn len(): usize { return _.count; }
    pub fn isEmpty(): bool { return _.count == 0; }
    pub fn get(idx: usize): ([]const u8)? {
        if (idx >= _.count) { return null; }
        return _.items[idx];
    }
}

pub struct MergeOperator {
    pub kind: MergeOpKind;
    pub name_str: []const u8;

    pub static fn concat(): MergeOperator {
        return MergeOperator { kind: MergeOpKind.Concat, name_str: "rocksdb.ConcatMergeOperator" };
    }
    pub static fn addU64(): MergeOperator {
        return MergeOperator { kind: MergeOpKind.AddU64Le, name_str: "rocksdb.UInt64AddOperator" };
    }
    pub static fn maxU64(): MergeOperator {
        return MergeOperator { kind: MergeOpKind.MaxU64Le, name_str: "rocksdb.UInt64MaxOperator" };
    }
    pub static fn overwriteLast(): MergeOperator {
        return MergeOperator { kind: MergeOpKind.OverwriteLast, name_str: "rocksdb.OverwriteMergeOperator" };
    }
    pub static fn commaJoin(): MergeOperator {
        return MergeOperator { kind: MergeOpKind.CommaJoin, name_str: "rocksdb.CommaJoinMergeOperator" };
    }

    pub fn fullMerge(existing: ([]const u8)?, operands: MergeOperands, out_buf: []u8): usize {
        switch (_.kind) {
            MergeOpKind.Concat => {
                let pos: usize = 0;
                if (ex := existing) {
                    let n = if (ex.len <= out_buf.len) ex.len else out_buf.len;
                    @memcpy(out_buf[0..n], ex[0..n]);
                    pos = n;
                }
                let i: usize = 0;
                while (i < operands.count) {
                    if (op := operands.items[i]) {
                        let rem = out_buf.len - pos;
                        let n = if (op.len <= rem) op.len else rem;
                        @memcpy(out_buf[pos..pos + n], op[0..n]);
                        pos += n;
                    }
                    i += 1;
                }
                return pos;
            },
            MergeOpKind.CommaJoin => {
                let pos: usize = 0;
                if (ex := existing) {
                    let n = if (ex.len <= out_buf.len) ex.len else out_buf.len;
                    @memcpy(out_buf[0..n], ex[0..n]);
                    pos = n;
                }
                let i: usize = 0;
                while (i < operands.count) {
                    if (op := operands.items[i]) {
                        if (pos > 0 && pos < out_buf.len) {
                            out_buf[pos] = ',';
                            pos += 1;
                        }
                        let rem = out_buf.len - pos;
                        let n = if (op.len <= rem) op.len else rem;
                        @memcpy(out_buf[pos..pos + n], op[0..n]);
                        pos += n;
                    }
                    i += 1;
                }
                return pos;
            },
            MergeOpKind.OverwriteLast => {
                if (operands.count > 0) {
                    if (last := operands.items[operands.count - 1]) {
                        let n = if (last.len <= out_buf.len) last.len else out_buf.len;
                        @memcpy(out_buf[0..n], last[0..n]);
                        return n;
                    }
                }
                if (ex := existing) {
                    let n = if (ex.len <= out_buf.len) ex.len else out_buf.len;
                    @memcpy(out_buf[0..n], ex[0..n]);
                    return n;
                }
                return 0;
            },
            MergeOpKind.AddU64Le => {
                let acc: u64 = 0;
                if (ex := existing) {
                    if (ex.len >= 8) { acc +%= std.mem.readInt(u64, ex[0..8], std.builtin.Endian.little); }
                }
                let i: usize = 0;
                while (i < operands.count) {
                    if (op := operands.items[i]) {
                        if (op.len >= 8) { acc +%= std.mem.readInt(u64, op[0..8], std.builtin.Endian.little); }
                    }
                    i += 1;
                }
                if (out_buf.len >= 8) {
                    std.mem.writeInt(u64, out_buf[0..8], acc, std.builtin.Endian.little);
                    return 8;
                }
                return 0;
            },
            MergeOpKind.MaxU64Le => {
                let best: u64 = 0;
                if (ex := existing) {
                    if (ex.len >= 8) { best = std.mem.readInt(u64, ex[0..8], std.builtin.Endian.little); }
                }
                let i: usize = 0;
                while (i < operands.count) {
                    if (op := operands.items[i]) {
                        if (op.len >= 8) {
                            let v = std.mem.readInt(u64, op[0..8], std.builtin.Endian.little);
                            if (v > best) { best = v; }
                        }
                    }
                    i += 1;
                }
                if (out_buf.len >= 8) {
                    std.mem.writeInt(u64, out_buf[0..8], best, std.builtin.Endian.little);
                    return 8;
                }
                return 0;
            },
        }
    }
}

pub enum CompactionFilterDecision {
    Keep,
    Remove,
    Change,
    RemoveAndSkipUntil,
}

pub struct CompactionFilterContext {
    pub is_full_compaction: bool;
    pub is_manual_compaction: bool;

    pub static fn init(full: bool, manual: bool): CompactionFilterContext {
        return CompactionFilterContext { is_full_compaction: full, is_manual_compaction: manual };
    }
}

pub struct CompactionFilter {
    pub name_str: []const u8;
    pub drop_prefix: ([]const u8)?;
    pub min_value_len: usize;

    pub static fn init(name: []const u8): CompactionFilter {
        return CompactionFilter { name_str: name, drop_prefix: null, min_value_len: 0 };
    }

    pub fn withDropPrefix(*_, prefix: []const u8) { _.drop_prefix = prefix; }
    pub fn withMinValueLen(*_, min_len: usize) { _.min_value_len = min_len; }

    pub fn filter(level: u32, key: []const u8, value: []const u8): CompactionFilterDecision {
        * = level;
        if (dp := _.drop_prefix) {
            if (bytesStartsWith(key, dp)) { return CompactionFilterDecision.Remove; }
        }
        if (_.min_value_len > 0 && value.len < _.min_value_len) {
            return CompactionFilterDecision.Remove;
        }
        return CompactionFilterDecision.Keep;
    }
}

pub struct BloomFilter {
    pub bits: [256]u8;
    pub num_probes: u8;
    pub key_count: usize;

    pub static fn init(bits_per_key: usize): BloomFilter {
        let b = std.mem.zeroes(BloomFilter);
        let k = (bits_per_key * 69) / 100;
        b.num_probes = @as(u8, @truncate(if (k < 1) 1 else if (k > 12) 12 else k));
        return b;
    }

    pub fn add(*_, key: []const u8) {
        let h = fnv1aHash64(key);
        let delta = (h >> 17) | (h << 47);
        let total_bits: u64 = 256 * 8;
        let i: u8 = 0;
        while (i < _.num_probes) {
            let bitpos = h % total_bits;
            let byte_idx = @as(usize, @intCast(bitpos / 8));
            let bit_off = @as(u3, @truncate(bitpos % 8));
            _.bits[byte_idx] |= (@as(u8, 1) << bit_off);
            h +%= delta;
            i += 1;
        }
        _.key_count += 1;
    }

    pub fn mayContain(key: []const u8): bool {
        if (_.key_count == 0) { return false; }
        let h = fnv1aHash64(key);
        let delta = (h >> 17) | (h << 47);
        let total_bits: u64 = 256 * 8;
        let i: u8 = 0;
        while (i < _.num_probes) {
            let bitpos = h % total_bits;
            let byte_idx = @as(usize, @intCast(bitpos / 8));
            let bit_off = @as(u3, @truncate(bitpos % 8));
            if ((_.bits[byte_idx] & (@as(u8, 1) << bit_off)) == 0) { return false; }
            h +%= delta;
            i += 1;
        }
        return true;
    }

    pub fn reset(*_) {
        _.bits = std.mem.zeroes([256]u8);
        _.key_count = 0;
    }
}

pub struct RateLimiter {
    pub bytes_per_sec: i64;
    pub refill_period_us: i64;
    pub fairness: i32;
    pub total_bytes_through: u64;
    pub total_requests: u64;

    pub static fn init(rate_bytes_per_sec: i64, refill_period_us: i64, fairness: i32): RateLimiter {
        return RateLimiter {
            bytes_per_sec: rate_bytes_per_sec,
            refill_period_us: refill_period_us,
            fairness: fairness,
            total_bytes_through: 0,
            total_requests: 0,
        };
    }

    pub fn request(*_, bytes: u64) {
        _.total_bytes_through += bytes;
        _.total_requests += 1;
    }

    pub fn setBytesPerSecond(*_, rate: i64) { _.bytes_per_sec = rate; }
    pub fn getBytesPerSecond(): i64 { return _.bytes_per_sec; }
    pub fn getTotalBytesThrough(): u64 { return _.total_bytes_through; }
    pub fn getTotalRequests(): u64 { return _.total_requests; }
}
