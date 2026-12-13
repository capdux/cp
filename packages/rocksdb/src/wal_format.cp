// packages/rocksdb/src/wal_format.cp — RocksDB WAL physical record framing, recovery & MANIFEST VersionEdit

const std = @import("std");
import { Status, RocksError, crc32cCompute, encodeFixed32Le, decodeFixed32Le, encodeFixed64Le, decodeFixed64Le, encodeVarint64, decodeVarint64 } from "./error.cp";
import { maskCrc32c, unmaskCrc32c } from "./sst_format.cp";
import { DBRecoveryMode } from "./options_types.cp";

pub const WAL_BLOCK_SIZE: usize = 32768;
pub const WAL_HEADER_SIZE: usize = 7;
pub const WAL_RECYCLABLE_HEADER_SIZE: usize = 11;
pub const MAX_WAL_BUF: usize = 4096;

pub enum WalRecordType {
    Zero,
    Full,
    First,
    Middle,
    Last,
    RecyclableFull,
    RecyclableFirst,
    RecyclableMiddle,
    RecyclableLast,
}

pub fn walRecordTypeCode(t: WalRecordType): u8 {
    switch (t) {
        WalRecordType.Zero => return 0,
        WalRecordType.Full => return 1,
        WalRecordType.First => return 2,
        WalRecordType.Middle => return 3,
        WalRecordType.Last => return 4,
        WalRecordType.RecyclableFull => return 5,
        WalRecordType.RecyclableFirst => return 6,
        WalRecordType.RecyclableMiddle => return 7,
        WalRecordType.RecyclableLast => return 8,
    }
}

pub fn walRecordTypeFromCode(c: u8): WalRecordType {
    switch (c) {
        1 => return WalRecordType.Full,
        2 => return WalRecordType.First,
        3 => return WalRecordType.Middle,
        4 => return WalRecordType.Last,
        5 => return WalRecordType.RecyclableFull,
        6 => return WalRecordType.RecyclableFirst,
        7 => return WalRecordType.RecyclableMiddle,
        8 => return WalRecordType.RecyclableLast,
        else => return WalRecordType.Zero,
    }
}

pub struct WalWriter {
    pub buf: [MAX_WAL_BUF]u8;
    pub len_val: usize;
    pub block_offset: usize;
    pub log_number: u64;
    pub records_written: u64;
    pub recycle_mode: bool;

    pub static fn init(log_number: u64): WalWriter {
        let w = std.mem.zeroes(WalWriter);
        w.log_number = log_number;
        return w;
    }

    pub fn addRecord(*_, payload: []const u8): Status {
        if (_.len_val + WAL_HEADER_SIZE + payload.len > MAX_WAL_BUF) {
            return Status.fail(RocksError.ioError("WAL buffer full"));
        }
        let rtype = WalRecordType.Full;
        let tcode = walRecordTypeCode(rtype);
        let crc = maskCrc32c(crc32cCompute(payload) ^ @as(u32, tcode));
        let cbuf = std.mem.zeroes([4]u8);
        encodeFixed32Le(crc, &cbuf);
        @memcpy(_.buf[_.len_val.._.len_val + 4], cbuf[0..4]);
        _.buf[_.len_val + 4] = @as(u8, @truncate(payload.len & 0xFF));
        _.buf[_.len_val + 5] = @as(u8, @truncate((payload.len >> 8) & 0xFF));
        _.buf[_.len_val + 6] = tcode;
        _.len_val += WAL_HEADER_SIZE;
        @memcpy(_.buf[_.len_val.._.len_val + payload.len], payload);
        _.len_val += payload.len;
        _.block_offset = (_.block_offset + WAL_HEADER_SIZE + payload.len) % WAL_BLOCK_SIZE;
        _.records_written += 1;
        return Status.ok();
    }

    pub fn data(*_): []const u8 { return _.buf[0.._.len_val]; }
}

pub struct WalReader {
    pub data: []const u8;
    pub pos: usize;
    pub recovery_mode: DBRecoveryMode;
    pub corrupted_records: u64;

    pub static fn init(data: []const u8, mode: DBRecoveryMode): WalReader {
        return WalReader { data: data, pos: 0, recovery_mode: mode, corrupted_records: 0 };
    }

    pub fn readNext(*_, out_buf: []u8): (usize)? {
        if (_.pos + WAL_HEADER_SIZE > _.data.len) { return null; }
        let stored_crc = decodeFixed32Le(_.data[_.pos.._.pos + 4]);
        let plen = @as(usize, _.data[_.pos + 4]) | (@as(usize, _.data[_.pos + 5]) << 8);
        let tcode = _.data[_.pos + 6];
        _.pos += WAL_HEADER_SIZE;
        if (_.pos + plen > _.data.len) {
            _.corrupted_records += 1;
            return null;
        }
        let payload = _.data[_.pos.._.pos + plen];
        _.pos += plen;
        let expected = maskCrc32c(crc32cCompute(payload) ^ @as(u32, tcode));
        if (stored_crc != expected) {
            _.corrupted_records += 1;
            if (_.recovery_mode == DBRecoveryMode.AbsoluteConsistency) { return null; }
        }
        let copy_n = if (plen <= out_buf.len) plen else out_buf.len;
        @memcpy(out_buf[0..copy_n], payload[0..copy_n]);
        return copy_n;
    }
}

pub struct VersionEdit {
    pub has_comparator: bool;
    pub comparator_name: []const u8;
    pub has_log_number: bool;
    pub log_number: u64;
    pub has_next_file_number: bool;
    pub next_file_number: u64;
    pub has_last_sequence: bool;
    pub last_sequence: u64;
    pub has_max_column_family: bool;
    pub max_column_family: u32;
    pub column_family: u32;
    pub added_files: [16]u64;
    pub added_levels: [16]u32;
    pub added_count: usize;
    pub deleted_files: [16]u64;
    pub deleted_levels: [16]u32;
    pub deleted_count: usize;

    pub static fn init(): VersionEdit {
        let v = std.mem.zeroes(VersionEdit);
        v.comparator_name = "leveldb.BytewiseComparator";
        return v;
    }

    pub fn setLogNumber(*_, n: u64) { _.has_log_number = true; _.log_number = n; }
    pub fn setNextFile(*_, n: u64) { _.has_next_file_number = true; _.next_file_number = n; }
    pub fn setLastSequence(*_, s: u64) { _.has_last_sequence = true; _.last_sequence = s; }
    pub fn setColumnFamily(*_, cf: u32) { _.column_family = cf; }
    pub fn addFile(*_, level: u32, file_number: u64) {
        if (_.added_count < 16) {
            _.added_levels[_.added_count] = level;
            _.added_files[_.added_count] = file_number;
            _.added_count += 1;
        }
    }
    pub fn deleteFile(*_, level: u32, file_number: u64) {
        if (_.deleted_count < 16) {
            _.deleted_levels[_.deleted_count] = level;
            _.deleted_files[_.deleted_count] = file_number;
            _.deleted_count += 1;
        }
    }
}
