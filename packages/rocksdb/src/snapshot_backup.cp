// packages/rocksdb/src/snapshot_backup.cp — Snapshot, SstFileWriter, Checkpoint, BackupEngine

const std = @import("std");
import { Status, RocksError, bytesCompare } from "./error.cp";
import { ReadOptions } from "./options_types.cp";
import { Options } from "./options_db.cp";
import { DBIterator, DBRawIterator, IteratorMode } from "./iterator.cp";
import { MAX_KEY_BYTES, MAX_VAL_BYTES } from "./write_batch.cp";
import { DB } from "./db.cp";

pub struct Snapshot {
    pub seq: u64;

    pub static fn create(db: *DB): Snapshot {
        db.active_snapshots += 1;
        return Snapshot { seq: db.latestSequenceNumber() };
    }

    pub fn release(*_, db: *DB) {
        if (db.active_snapshots > 0) { db.active_snapshots -= 1; }
    }

    pub fn sequenceNumber(): u64 { return _.seq; }

    pub fn get(db: *DB, key: []const u8, out_buf: []u8): (usize)? {
        let ropt = ReadOptions.init();
        ropt.setSnapshotSeq(_.seq);
        return db.getOpt(key, ropt, out_buf);
    }

    pub fn iterator(db: *DB, mode: IteratorMode): DBIterator {
        let ropt = ReadOptions.init();
        ropt.setSnapshotSeq(_.seq);
        return db.iteratorOpt(mode, ropt);
    }

    pub fn rawIterator(db: *DB): DBRawIterator {
        let ropt = ReadOptions.init();
        ropt.setSnapshotSeq(_.seq);
        return db.rawIteratorOpt(ropt);
    }
}

pub struct SstFileWriter {
    pub options: Options;
    pub path_buf: [256]u8;
    pub path_len: usize;
    pub is_open: bool;
    pub is_finished: bool;
    pub num_entries: u64;
    pub bytes_written: u64;
    pub last_key_buf: [MAX_KEY_BYTES]u8;
    pub last_key_len: usize;
    pub has_last_key: bool;

    pub static fn create(opts: Options): SstFileWriter {
        let w = std.mem.zeroes(SstFileWriter);
        w.options = opts;
        return w;
    }

    pub fn open(*_, path: []const u8): Status {
        let n = if (path.len < 256) path.len else 256;
        @memcpy(_.path_buf[0..n], path[0..n]);
        _.path_len = n;
        _.is_open = true;
        _.is_finished = false;
        return Status.ok();
    }

    pub fn put(*_, key: []const u8, value: []const u8): Status {
        if (!_.is_open || _.is_finished) {
            return Status.fail(RocksError.invalidArgument("SstFileWriter not open"));
        }
        if (_.has_last_key && bytesCompare(key, _.last_key_buf[0.._.last_key_len]) <= 0) {
            return Status.fail(RocksError.invalidArgument("Keys must be added in strict ascending order"));
        }
        let kn = if (key.len < MAX_KEY_BYTES) key.len else MAX_KEY_BYTES;
        @memcpy(_.last_key_buf[0..kn], key[0..kn]);
        _.last_key_len = kn;
        _.has_last_key = true;
        _.num_entries += 1;
        _.bytes_written += @as(u64, key.len + value.len + 12);
        return Status.ok();
    }

    pub fn merge(*_, key: []const u8, value: []const u8): Status { return _.put(key, value); }
    pub fn delete(*_, key: []const u8): Status { return _.put(key, ""); }

    pub fn finish(*_): Status {
        if (!_.is_open) { return Status.fail(RocksError.invalidArgument("SstFileWriter not open")); }
        _.is_finished = true;
        _.bytes_written += 48; // SST footer
        return Status.ok();
    }

    pub fn fileSize(): u64 { return _.bytes_written; }
}

pub struct Checkpoint {
    pub db_seq: u64;
    pub created_count: u64;

    pub static fn new(db: *DB): Checkpoint {
        return Checkpoint { db_seq: db.latestSequenceNumber(), created_count: 0 };
    }

    pub fn createCheckpoint(*_, path: []const u8): Status {
        if (path.len == 0) { return Status.fail(RocksError.invalidArgument("Empty checkpoint path")); }
        _.created_count += 1;
        return Status.ok();
    }

    pub fn createCheckpointWithLogSize(*_, path: []const u8, log_size_for_flush: u64): Status {
        * = log_size_for_flush;
        return _.createCheckpoint(path);
    }
}

pub struct BackupEngineOptions {
    pub backup_dir: []const u8;
    pub share_table_files: bool;
    pub sync: bool;
    pub destroy_old_data: bool;
    pub backup_log_files: bool;
    pub max_background_operations: i32;

    pub static fn new(dir: []const u8): BackupEngineOptions {
        return BackupEngineOptions {
            backup_dir: dir,
            share_table_files: true,
            sync: true,
            destroy_old_data: false,
            backup_log_files: true,
            max_background_operations: 1,
        };
    }

    pub fn setShareTableFiles(*_, v: bool) { _.share_table_files = v; }
    pub fn setSync(*_, v: bool) { _.sync = v; }
    pub fn setDestroyOldData(*_, v: bool) { _.destroy_old_data = v; }
    pub fn setBackupLogFiles(*_, v: bool) { _.backup_log_files = v; }
    pub fn setMaxBackgroundOperations(*_, n: i32) { _.max_background_operations = n; }
}

pub struct RestoreOptions {
    pub keep_log_files: bool;

    pub static fn init(): RestoreOptions { return RestoreOptions { keep_log_files: false }; }
    pub fn setKeepLogFiles(*_, v: bool) { _.keep_log_files = v; }
}

pub struct BackupEngineInfo {
    pub backup_id: u32;
    pub timestamp: i64;
    pub size: u64;
    pub num_files: u32;
    pub seq_number: u64;
}

pub struct BackupEngine {
    pub opts: BackupEngineOptions;
    pub backups: [32]BackupEngineInfo;
    pub backup_count: usize;
    pub next_backup_id: u32;

    pub static fn open(opts: BackupEngineOptions): BackupEngine {
        let b = std.mem.zeroes(BackupEngine);
        b.opts = opts;
        b.next_backup_id = 1;
        return b;
    }

    pub fn createNewBackup(*_, db: *DB): Status {
        return _.createNewBackupFlush(db, false);
    }

    pub fn createNewBackupFlush(*_, db: *DB, flush_before_backup: bool): Status {
        if (flush_before_backup) { * = db.flush(); }
        if (_.backup_count >= 32) {
            return Status.fail(RocksError.busy("BackupEngine full"));
        }
        let mem = db.getMemoryUsage();
        let info = BackupEngineInfo {
            backup_id: _.next_backup_id,
            timestamp: 1700000000 + @as(i64, _.next_backup_id),
            size: mem.totalBytes() + 64,
            num_files: @as(u32, @truncate(db.cfs[0].sst_file_count + 1)),
            seq_number: db.latestSequenceNumber(),
        };
        _.next_backup_id += 1;
        _.backups[_.backup_count] = info;
        _.backup_count += 1;
        return Status.ok();
    }

    pub fn purgeOldBackups(*_, num_backups_to_keep: usize): Status {
        if (_.backup_count <= num_backups_to_keep) { return Status.ok(); }
        let drop = _.backup_count - num_backups_to_keep;
        let i: usize = 0;
        while (i < num_backups_to_keep) {
            _.backups[i] = _.backups[i + drop];
            i += 1;
        }
        _.backup_count = num_backups_to_keep;
        return Status.ok();
    }

    pub fn verifyBackup(*_, backup_id: u32): Status {
        let i: usize = 0;
        while (i < _.backup_count) {
            if (_.backups[i].backup_id == backup_id) { return Status.ok(); }
            i += 1;
        }
        return Status.fail(RocksError.notFound("Backup ID not found"));
    }

    pub fn getBackupCount(): usize { return _.backup_count; }
}
