// packages/rocksdb/src/sst_format.cp — RocksDB BlockBasedTable SSTable binary format, BlockBuilder, BlockReader, Footer, TableProperties

const std = @import("std");
import { Status, RocksError, bytesCompare, crc32cCompute, encodeVarint64, decodeVarint64, encodeFixed32Le, decodeFixed32Le, encodeFixed64Le, decodeFixed64Le } from "./error.cp";
import { DBCompressionType, ChecksumType } from "./options_types.cp";
import { BloomFilter } from "./column_family.cp";

pub const ROCKSDB_BLOCK_BASED_TABLE_MAGIC: u64 = 0x88e241b785f4cff7;
pub const ROCKSDB_LEGACY_TABLE_MAGIC: u64 = 0xdb4775248b80fb57;
pub const ROCKSDB_PLAIN_TABLE_MAGIC: u64 = 0x8242229663bf9564;
pub const ROCKSDB_CUCKOO_TABLE_MAGIC: u64 = 0x926789d0c5f17873;
pub const FOOTER_ENCODED_LEN: usize = 53;
pub const BLOCK_TRAILER_SIZE: usize = 5;
pub const MAX_BLOCK_BYTES: usize = 2048;
pub const MAX_RESTART_POINTS: usize = 64;
pub const MAX_INDEX_ENTRIES: usize = 64;

pub struct BlockHandle {
    pub offset: u64;
    pub size: u64;

    pub static fn init(offset: u64, size: u64): BlockHandle {
        return BlockHandle { offset: offset, size: size };
    }

    pub static fn nullHandle(): BlockHandle {
        return BlockHandle { offset: 0, size: 0 };
    }

    pub fn isNull(): bool { return _.offset == 0 && _.size == 0; }

    pub fn encode(out: *[20]u8): usize {
        let b1 = std.mem.zeroes([10]u8);
        let n1 = encodeVarint64(_.offset, &b1);
        @memcpy(out[0..n1], b1[0..n1]);
        let b2 = std.mem.zeroes([10]u8);
        let n2 = encodeVarint64(_.size, &b2);
        @memcpy(out[n1..n1 + n2], b2[0..n2]);
        return n1 + n2;
    }

    pub static fn decode(buf: []const u8, consumed: *usize): BlockHandle {
        let c1: usize = 0;
        let off = decodeVarint64(buf, &c1);
        let c2: usize = 0;
        let sz = if (c1 < buf.len) decodeVarint64(buf[c1..buf.len], &c2) else 0;
        consumed.* = c1 + c2;
        return BlockHandle { offset: off, size: sz };
    }
}

pub struct TableFooter {
    pub format_version: u32;
    pub checksum_type: ChecksumType;
    pub metaindex_handle: BlockHandle;
    pub index_handle: BlockHandle;
    pub magic: u64;

    pub static fn init(meta: BlockHandle, index: BlockHandle, version: u32): TableFooter {
        return TableFooter {
            format_version: version,
            checksum_type: ChecksumType.CRC32c,
            metaindex_handle: meta,
            index_handle: index,
            magic: ROCKSDB_BLOCK_BASED_TABLE_MAGIC,
        };
    }

    pub fn isValidMagic(): bool {
        return _.magic == ROCKSDB_BLOCK_BASED_TABLE_MAGIC || _.magic == ROCKSDB_LEGACY_TABLE_MAGIC;
    }

    pub fn encode(out: *[FOOTER_ENCODED_LEN]u8): usize {
        out.* = std.mem.zeroes([FOOTER_ENCODED_LEN]u8);
        out[0] = switch (_.checksum_type) {
            ChecksumType.NoChecksum => 0,
            ChecksumType.CRC32c => 1,
            ChecksumType.XXHash => 2,
            ChecksumType.XXHash64 => 3,
            ChecksumType.XXH3 => 4,
        };
        let mbuf = std.mem.zeroes([20]u8);
        let mn = _.metaindex_handle.encode(&mbuf);
        @memcpy(out[1..1 + mn], mbuf[0..mn]);
        let ibuf = std.mem.zeroes([20]u8);
        let in_len = _.index_handle.encode(&ibuf);
        @memcpy(out[1 + mn..1 + mn + in_len], ibuf[0..in_len]);
        let vbuf = std.mem.zeroes([4]u8);
        encodeFixed32Le(_.format_version, &vbuf);
        @memcpy(out[41..45], vbuf[0..4]);
        let mag_buf = std.mem.zeroes([8]u8);
        encodeFixed64Le(_.magic, &mag_buf);
        @memcpy(out[45..53], mag_buf[0..8]);
        return FOOTER_ENCODED_LEN;
    }

    pub static fn decode(buf: []const u8): (TableFooter)? {
        if (buf.len < FOOTER_ENCODED_LEN) { return null; }
        let magic = decodeFixed64Le(buf[45..53]);
        if (magic != ROCKSDB_BLOCK_BASED_TABLE_MAGIC && magic != ROCKSDB_LEGACY_TABLE_MAGIC) { return null; }
        let ver = decodeFixed32Le(buf[41..45]);
        let c1: usize = 0;
        let mh = BlockHandle.decode(buf[1..41], &c1);
        let c2: usize = 0;
        let ih = BlockHandle.decode(buf[1 + c1..41], &c2);
        let csum = switch (buf[0]) {
            0 => ChecksumType.NoChecksum,
            2 => ChecksumType.XXHash,
            3 => ChecksumType.XXHash64,
            4 => ChecksumType.XXH3,
            else => ChecksumType.CRC32c,
        };
        return TableFooter {
            format_version: ver,
            checksum_type: csum,
            metaindex_handle: mh,
            index_handle: ih,
            magic: magic,
        };
    }
}

pub struct BlockBuilder {
    pub buf: [MAX_BLOCK_BYTES]u8;
    pub len_val: usize;
    pub restarts: [MAX_RESTART_POINTS]u32;
    pub restart_count: usize;
    pub restart_interval: usize;
    pub counter: usize;
    pub last_key_buf: [64]u8;
    pub last_key_len: usize;
    pub entry_count: usize;
    pub finished: bool;

    pub static fn init(restart_interval: usize): BlockBuilder {
        let b = std.mem.zeroes(BlockBuilder);
        b.restart_interval = if (restart_interval == 0) 16 else restart_interval;
        b.restarts[0] = 0;
        b.restart_count = 1;
        return b;
    }

    pub fn reset(*_) {
        _.len_val = 0;
        _.restarts[0] = 0;
        _.restart_count = 1;
        _.counter = 0;
        _.last_key_len = 0;
        _.entry_count = 0;
        _.finished = false;
    }

    pub fn add(*_, key: []const u8, value: []const u8): bool {
        if (_.finished) { return false; }
        let shared: usize = 0;
        if (_.counter < _.restart_interval) {
            let min_l = if (key.len < _.last_key_len) key.len else _.last_key_len;
            while (shared < min_l && _.last_key_buf[shared] == key[shared]) { shared += 1; }
        } else {
            if (_.restart_count < MAX_RESTART_POINTS) {
                _.restarts[_.restart_count] = @as(u32, @truncate(_.len_val));
                _.restart_count += 1;
            }
            _.counter = 0;
        }
        let non_shared = key.len - shared;
        let needed = 30 + non_shared + value.len;
        if (_.len_val + needed >= MAX_BLOCK_BYTES - 256) { return false; }
        let v1 = std.mem.zeroes([10]u8);
        let n1 = encodeVarint64(@as(u64, shared), &v1);
        @memcpy(_.buf[_.len_val.._.len_val + n1], v1[0..n1]);
        _.len_val += n1;
        let v2 = std.mem.zeroes([10]u8);
        let n2 = encodeVarint64(@as(u64, non_shared), &v2);
        @memcpy(_.buf[_.len_val.._.len_val + n2], v2[0..n2]);
        _.len_val += n2;
        let v3 = std.mem.zeroes([10]u8);
        let n3 = encodeVarint64(@as(u64, value.len), &v3);
        @memcpy(_.buf[_.len_val.._.len_val + n3], v3[0..n3]);
        _.len_val += n3;
        @memcpy(_.buf[_.len_val.._.len_val + non_shared], key[shared..key.len]);
        _.len_val += non_shared;
        @memcpy(_.buf[_.len_val.._.len_val + value.len], value);
        _.len_val += value.len;
        let lkn = if (key.len < 64) key.len else 64;
        @memcpy(_.last_key_buf[0..lkn], key[0..lkn]);
        _.last_key_len = lkn;
        _.counter += 1;
        _.entry_count += 1;
        return true;
    }

    pub fn finish(*_): []const u8 {
        if (!_.finished) {
            let i: usize = 0;
            while (i < _.restart_count && _.len_val + 4 <= MAX_BLOCK_BYTES - 4) {
                let rb = std.mem.zeroes([4]u8);
                encodeFixed32Le(_.restarts[i], &rb);
                @memcpy(_.buf[_.len_val.._.len_val + 4], rb[0..4]);
                _.len_val += 4;
                i += 1;
            }
            let cb = std.mem.zeroes([4]u8);
            encodeFixed32Le(@as(u32, @truncate(_.restart_count)), &cb);
            @memcpy(_.buf[_.len_val.._.len_val + 4], cb[0..4]);
            _.len_val += 4;
            _.finished = true;
        }
        return _.buf[0.._.len_val];
    }

    pub fn currentSizeEstimate(): usize {
        return _.len_val + (_.restart_count * 4) + 4;
    }

    pub fn isEmpty(): bool { return _.entry_count == 0; }
}

pub struct BlockReader {
    pub data: []const u8;
    pub num_restarts: usize;
    pub restart_offset: usize;

    pub static fn init(raw: []const u8): (BlockReader)? {
        if (raw.len < 4) { return null; }
        let n = @as(usize, decodeFixed32Le(raw[raw.len - 4..raw.len]));
        if (4 + n * 4 > raw.len) { return null; }
        return BlockReader {
            data: raw,
            num_restarts: n,
            restart_offset: raw.len - 4 - (n * 4),
        };
    }

    pub fn findKey(target: []const u8, out_val: []u8): (usize)? {
        let pos: usize = 0;
        let cur_key = std.mem.zeroes([64]u8);
        let cur_key_len: usize = 0;
        while (pos < _.restart_offset) {
            let c1: usize = 0;
            let shared = @as(usize, @intCast(decodeVarint64(_.data[pos.._.restart_offset], &c1)));
            pos += c1;
            let c2: usize = 0;
            let non_shared = @as(usize, @intCast(decodeVarint64(_.data[pos.._.restart_offset], &c2)));
            pos += c2;
            let c3: usize = 0;
            let vlen = @as(usize, @intCast(decodeVarint64(_.data[pos.._.restart_offset], &c3)));
            pos += c3;
            if (pos + non_shared + vlen > _.restart_offset) { break; }
            if (shared + non_shared <= 64) {
                @memcpy(cur_key[shared..shared + non_shared], _.data[pos..pos + non_shared]);
                cur_key_len = shared + non_shared;
            }
            pos += non_shared;
            let val_slice = _.data[pos..pos + vlen];
            pos += vlen;
            let cmp = bytesCompare(cur_key[0..cur_key_len], target);
            if (cmp == 0) {
                let copy_n = if (vlen <= out_val.len) vlen else out_val.len;
                @memcpy(out_val[0..copy_n], val_slice[0..copy_n]);
                return copy_n;
            }
            if (cmp > 0) { return null; }
        }
        return null;
    }
}

pub struct TableProperties {
    pub data_size: u64;
    pub index_size: u64;
    pub filter_size: u64;
    pub raw_key_size: u64;
    pub raw_value_size: u64;
    pub num_data_blocks: u64;
    pub num_entries: u64;
    pub num_deletions: u64;
    pub num_merge_operands: u64;
    pub num_range_deletions: u64;
    pub format_version: u64;
    pub fixed_key_len: u64;
    pub column_family_id: u32;
    pub compression_type: DBCompressionType;
    pub creation_time: u64;
    pub oldest_key_time: u64;

    pub static fn init(): TableProperties {
        let p = std.mem.zeroes(TableProperties);
        p.format_version = 5;
        p.compression_type = DBCompressionType.Lz4;
        return p;
    }

    pub fn totalFileSize(): u64 {
        return _.data_size + _.index_size + _.filter_size + FOOTER_ENCODED_LEN;
    }

    pub fn compressionRatio(): f64 {
        let raw = _.raw_key_size + _.raw_value_size;
        if (_.data_size == 0) { return 1.0; }
        return @as(f64, @floatFromInt(raw)) / @as(f64, @floatFromInt(_.data_size));
    }
}

pub fn maskCrc32c(crc: u32): u32 {
    return ((crc >> 15) | (crc << 17)) +% 0xa282ead8;
}

pub fn unmaskCrc32c(masked: u32): u32 {
    let rot = masked -% 0xa282ead8;
    return (rot >> 17) | (rot << 15);
}

pub fn verifyBlockChecksum(block_data: []const u8, compression_tag: u8, expected_masked_crc: u32): bool {
    let raw_crc = crc32cCompute(block_data);
    let tag_arr = std.mem.zeroes([1]u8);
    tag_arr[0] = compression_tag;
    let combined = raw_crc ^ crc32cCompute(tag_arr[0..1]);
    return maskCrc32c(combined) == expected_masked_crc;
}
