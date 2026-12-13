// packages/rocksdb/src/manifest_version.cp — RocksDB FileMetaData, Version, VersionSet, SuperVersion & Manifest Codec

const std = @import("std");
import { Status, RocksError, bytesCompare, encodeVarint64, decodeVarint64 } from "./error.cp";
import { VersionEdit } from "./wal_format.cp";

pub const MAX_LEVELS_VERSION: usize = 7;
pub const MAX_FILES_PER_LEVEL: usize = 16;

pub struct FileMetaData {
    pub file_number: u64;
    pub file_size: u64;
    pub smallest_key_buf: [64]u8;
    pub smallest_key_len: usize;
    pub largest_key_buf: [64]u8;
    pub largest_key_len: usize;
    pub smallest_seqno: u64;
    pub largest_seqno: u64;
    pub num_entries: u64;
    pub num_deletions: u64;
    pub being_compacted: bool;
    pub marked_for_compaction: bool;
    pub temperature: u8;

    pub static fn init(file_num: u64, size: u64, smallest: []const u8, largest: []const u8): FileMetaData {
        let m = std.mem.zeroes(FileMetaData);
        m.file_number = file_num;
        m.file_size = size;
        let sn = if (smallest.len < 64) smallest.len else 64;
        @memcpy(m.smallest_key_buf[0..sn], smallest[0..sn]);
        m.smallest_key_len = sn;
        let ln = if (largest.len < 64) largest.len else 64;
        @memcpy(m.largest_key_buf[0..ln], largest[0..ln]);
        m.largest_key_len = ln;
        return m;
    }

    pub fn smallestKey(*_): []const u8 { return _.smallest_key_buf[0.._.smallest_key_len]; }
    pub fn largestKey(*_): []const u8 { return _.largest_key_buf[0.._.largest_key_len]; }

    pub fn overlapsRange(start: []const u8, end: []const u8): bool {
        if (bytesCompare(_.largest_key_buf[0.._.largest_key_len], start) < 0) { return false; }
        if (bytesCompare(_.smallest_key_buf[0.._.smallest_key_len], end) > 0) { return false; }
        return true;
    }

    pub fn containsKey(key: []const u8): bool {
        return bytesCompare(key, _.smallest_key_buf[0.._.smallest_key_len]) >= 0 &&
               bytesCompare(key, _.largest_key_buf[0.._.largest_key_len]) <= 0;
    }
}

pub struct LevelFiles {
    pub files: [MAX_FILES_PER_LEVEL]FileMetaData;
    pub count: usize;
    pub total_bytes: u64;

    pub static fn init(): LevelFiles { return std.mem.zeroes(LevelFiles); }

    pub fn addFile(*_, meta: FileMetaData): bool {
        if (_.count >= MAX_FILES_PER_LEVEL) { return false; }
        _.files[_.count] = meta;
        _.count += 1;
        _.total_bytes += meta.file_size;
        return true;
    }

    pub fn removeFile(*_, file_number: u64): bool {
        let i: usize = 0;
        while (i < _.count) {
            if (_.files[i].file_number == file_number) {
                _.total_bytes -= _.files[i].file_size;
                let j = i;
                while (j + 1 < _.count) {
                    _.files[j] = _.files[j + 1];
                    j += 1;
                }
                _.count -= 1;
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn overlappingCount(start: []const u8, end: []const u8): usize {
        let n: usize = 0;
        let i: usize = 0;
        while (i < _.count) {
            if (_.files[i].overlapsRange(start, end)) { n += 1; }
            i += 1;
        }
        return n;
    }
}

pub struct Version {
    pub version_number: u64;
    pub levels: [MAX_LEVELS_VERSION]LevelFiles;
    pub total_files: usize;
    pub total_bytes: u64;

    pub static fn init(ver_num: u64): Version {
        let v = std.mem.zeroes(Version);
        v.version_number = ver_num;
        return v;
    }

    pub fn addFileToLevel(*_, level: usize, meta: FileMetaData): bool {
        if (level >= MAX_LEVELS_VERSION) { return false; }
        if (_.levels[level].addFile(meta)) {
            _.total_files += 1;
            _.total_bytes += meta.file_size;
            return true;
        }
        return false;
    }

    pub fn removeFileFromLevel(*_, level: usize, file_number: u64): bool {
        if (level >= MAX_LEVELS_VERSION) { return false; }
        let old_b = _.levels[level].total_bytes;
        if (_.levels[level].removeFile(file_number)) {
            let diff = old_b - _.levels[level].total_bytes;
            _.total_files -= 1;
            _.total_bytes -= diff;
            return true;
        }
        return false;
    }

    pub fn numFilesAtLevel(level: usize): usize {
        if (level >= MAX_LEVELS_VERSION) { return 0; }
        return _.levels[level].count;
    }

    pub fn bytesAtLevel(level: usize): u64 {
        if (level >= MAX_LEVELS_VERSION) { return 0; }
        return _.levels[level].total_bytes;
    }
}

pub struct VersionSet {
    pub current: Version;
    pub next_file_number: u64;
    pub manifest_file_number: u64;
    pub last_sequence: u64;
    pub log_number: u64;
    pub edits_applied: u64;

    pub static fn init(): VersionSet {
        let vs = std.mem.zeroes(VersionSet);
        vs.current = Version.init(1);
        vs.next_file_number = 2;
        vs.manifest_file_number = 1;
        return vs;
    }

    pub fn newFileNumber(*_): u64 {
        let n = _.next_file_number;
        _.next_file_number += 1;
        return n;
    }

    pub fn applyEdit(*_, edit: VersionEdit): Status {
        if (edit.has_log_number) { _.log_number = edit.log_number; }
        if (edit.has_next_file_number && edit.next_file_number > _.next_file_number) {
            _.next_file_number = edit.next_file_number;
        }
        if (edit.has_last_sequence && edit.last_sequence > _.last_sequence) {
            _.last_sequence = edit.last_sequence;
        }
        let d: usize = 0;
        while (d < edit.deleted_count) {
            * = _.current.removeFileFromLevel(@as(usize, edit.deleted_levels[d]), edit.deleted_files[d]);
            d += 1;
        }
        let a: usize = 0;
        while (a < edit.added_count) {
            let meta = FileMetaData.init(edit.added_files[a], 4096, "a", "z");
            * = _.current.addFileToLevel(@as(usize, edit.added_levels[a]), meta);
            a += 1;
        }
        _.current.version_number += 1;
        _.edits_applied += 1;
        return Status.ok();
    }
}
