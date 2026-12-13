// packages/rocksdb/src/transactions.cp — TransactionOptions, TransactionDBOptions, Transaction, TransactionDB, OptimisticTransactionDB

const std = @import("std");
import { Status, RocksError, bytesEqual } from "./error.cp";
import { Options } from "./options_db.cp";
import { ReadOptions, WriteOptions } from "./options_types.cp";
import { WriteBatch, WriteBatchOpKind, MAX_KEY_BYTES, MAX_VAL_BYTES } from "./write_batch.cp";
import { DB } from "./db.cp";

pub struct TransactionOptions {
    pub set_snapshot: bool;
    pub deadlock_detect: bool;
    pub lock_timeout: i64;
    pub expiration: i64;
    pub deadlock_detect_depth: i64;
    pub max_write_batch_size: usize;
    pub skip_prepare: bool;

    pub static fn new(): TransactionOptions {
        return TransactionOptions {
            set_snapshot: false,
            deadlock_detect: false,
            lock_timeout: -1,
            expiration: -1,
            deadlock_detect_depth: 50,
            max_write_batch_size: 0,
            skip_prepare: true,
        };
    }

    pub fn setSnapshot(*_, v: bool) { _.set_snapshot = v; }
    pub fn setDeadlockDetect(*_, v: bool) { _.deadlock_detect = v; }
    pub fn setLockTimeout(*_, ms: i64) { _.lock_timeout = ms; }
    pub fn setExpiration(*_, ms: i64) { _.expiration = ms; }
    pub fn setDeadlockDetectDepth(*_, depth: i64) { _.deadlock_detect_depth = depth; }
    pub fn setMaxWriteBatchSize(*_, sz: usize) { _.max_write_batch_size = sz; }
    pub fn setSkipPrepare(*_, v: bool) { _.skip_prepare = v; }
}

pub struct TransactionDBOptions {
    pub max_num_locks: i64;
    pub num_stripes: usize;
    pub transaction_lock_timeout: i64;
    pub default_lock_timeout: i64;

    pub static fn new(): TransactionDBOptions {
        return TransactionDBOptions {
            max_num_locks: -1,
            num_stripes: 16,
            transaction_lock_timeout: 1000,
            default_lock_timeout: 1000,
        };
    }

    pub fn setMaxNumLocks(*_, n: i64) { _.max_num_locks = n; }
    pub fn setNumStripes(*_, n: usize) { _.num_stripes = n; }
    pub fn setTxnLockTimeout(*_, ms: i64) { _.transaction_lock_timeout = ms; }
    pub fn setDefaultLockTimeout(*_, ms: i64) { _.default_lock_timeout = ms; }
}

pub struct OptimisticTransactionOptions {
    pub set_snapshot: bool;
    pub static fn new(): OptimisticTransactionOptions { return OptimisticTransactionOptions { set_snapshot: false }; }
    pub fn setSnapshot(*_, v: bool) { _.set_snapshot = v; }
}

pub enum TransactionState {
    Started,
    Prepared,
    Committed,
    RolledBack,
}

pub struct Transaction {
    pub id: u64;
    pub name_buf: [64]u8;
    pub name_len: usize;
    pub state: TransactionState;
    pub batch: WriteBatch;
    pub snapshot_seq: (u64)?;
    pub write_opts: WriteOptions;
    pub txn_opts: TransactionOptions;

    pub static fn begin(id: u64, db_seq: u64, wopt: WriteOptions, topt: TransactionOptions): Transaction {
        let t = std.mem.zeroes(Transaction);
        t.id = id;
        t.state = TransactionState.Started;
        t.batch = WriteBatch.new();
        t.write_opts = wopt;
        t.txn_opts = topt;
        if (topt.set_snapshot) { t.snapshot_seq = db_seq; }
        return t;
    }

    pub fn setName(*_, name: []const u8): Status {
        let n = if (name.len < 64) name.len else 64;
        @memcpy(_.name_buf[0..n], name[0..n]);
        _.name_len = n;
        return Status.ok();
    }

    pub fn getName(*_): []const u8 { return _.name_buf[0.._.name_len]; }

    pub fn put(*_, key: []const u8, value: []const u8): Status {
        if (_.state != TransactionState.Started) {
            return Status.fail(RocksError.invalidArgument("Transaction not active"));
        }
        _.batch.put(key, value);
        return Status.ok();
    }

    pub fn merge(*_, key: []const u8, value: []const u8): Status {
        if (_.state != TransactionState.Started) {
            return Status.fail(RocksError.invalidArgument("Transaction not active"));
        }
        _.batch.merge(key, value);
        return Status.ok();
    }

    pub fn delete(*_, key: []const u8): Status {
        if (_.state != TransactionState.Started) {
            return Status.fail(RocksError.invalidArgument("Transaction not active"));
        }
        _.batch.delete(key);
        return Status.ok();
    }

    pub fn setSavepoint(*_) { _.batch.setSavePoint(); }
    pub fn rollbackToSavepoint(*_): Status {
        if (_.batch.rollbackToSavePoint()) { return Status.ok(); }
        return Status.fail(RocksError.notFound("No savepoint set"));
    }

    pub fn get(db: *DB, key: []const u8, out_buf: []u8): (usize)? {
        // Check local uncommitted writes first (reverse order)
        let i: i64 = @as(i64, @intCast(_.batch.count)) - 1;
        while (i >= 0) {
            let e = _.batch.entries[@as(usize, @intCast(i))];
            if (bytesEqual(e.key_buf[0..e.key_len], key)) {
                if (e.kind == WriteBatchOpKind.Delete || e.kind == WriteBatchOpKind.SingleDelete) { return null; }
                if (e.kind == WriteBatchOpKind.Put) {
                    let n = if (e.val_len <= out_buf.len) e.val_len else out_buf.len;
                    @memcpy(out_buf[0..n], e.val_buf[0..n]);
                    return n;
                }
            }
            i -= 1;
        }
        let ropt = ReadOptions.init();
        if (s := _.snapshot_seq) { ropt.setSnapshotSeq(s); }
        return db.getOpt(key, ropt, out_buf);
    }

    pub fn prepare(*_): Status {
        if (_.state != TransactionState.Started) {
            return Status.fail(RocksError.invalidArgument("Cannot prepare transaction"));
        }
        _.state = TransactionState.Prepared;
        return Status.ok();
    }

    pub fn commit(*_, db: *DB): Status {
        if (_.state != TransactionState.Started && _.state != TransactionState.Prepared) {
            return Status.fail(RocksError.invalidArgument("Transaction already finalized"));
        }
        let st = db.writeOpt(_.batch, _.write_opts);
        if (st.isOk()) { _.state = TransactionState.Committed; }
        return st;
    }

    pub fn rollback(*_): Status {
        _.batch.clear();
        _.state = TransactionState.RolledBack;
        return Status.ok();
    }
}

pub struct TransactionDB {
    pub db: DB;
    pub txn_db_opts: TransactionDBOptions;
    pub next_txn_id: u64;

    pub static fn openDefault(path: []const u8): TransactionDB {
        return TransactionDB {
            db: DB.openDefault(path),
            txn_db_opts: TransactionDBOptions.new(),
            next_txn_id: 1,
        };
    }

    pub static fn open(opts: Options, txn_opts: TransactionDBOptions, path: []const u8): TransactionDB {
        return TransactionDB {
            db: DB.open(opts, path),
            txn_db_opts: txn_opts,
            next_txn_id: 1,
        };
    }

    pub fn transaction(*_): Transaction {
        return _.transactionOpt(WriteOptions.init(), TransactionOptions.new());
    }

    pub fn transactionOpt(*_, wopt: WriteOptions, topt: TransactionOptions): Transaction {
        let id = _.next_txn_id;
        _.next_txn_id += 1;
        return Transaction.begin(id, _.db.latestSequenceNumber(), wopt, topt);
    }

    pub fn put(*_, key: []const u8, value: []const u8): Status { return _.db.put(key, value); }
    pub fn get(*_, key: []const u8, out_buf: []u8): (usize)? { return _.db.get(key, out_buf); }
    pub fn delete(*_, key: []const u8): Status { return _.db.delete(key); }
}

pub struct OptimisticTransactionDB {
    pub db: DB;
    pub next_txn_id: u64;

    pub static fn openDefault(path: []const u8): OptimisticTransactionDB {
        return OptimisticTransactionDB { db: DB.openDefault(path), next_txn_id: 1 };
    }

    pub static fn open(opts: Options, path: []const u8): OptimisticTransactionDB {
        return OptimisticTransactionDB { db: DB.open(opts, path), next_txn_id: 1 };
    }

    pub fn transaction(*_): Transaction {
        let id = _.next_txn_id;
        _.next_txn_id += 1;
        let topt = TransactionOptions.new();
        topt.setSnapshot(true);
        return Transaction.begin(id, _.db.latestSequenceNumber(), WriteOptions.init(), topt);
    }

    pub fn put(*_, key: []const u8, value: []const u8): Status { return _.db.put(key, value); }
    pub fn get(*_, key: []const u8, out_buf: []u8): (usize)? { return _.db.get(key, out_buf); }
    pub fn delete(*_, key: []const u8): Status { return _.db.delete(key); }
}
