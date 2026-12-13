// cap/test/testPkgRocksdb.cp — Comprehensive test suite for packages/rocksdb (crates.io/rocksdb@0.25.0)

const std = @import("std");
import {
    ROCKSDB_VERSION,
    ErrorKind,
    RocksError,
    Ticker,
    tickerToString,
    tickerFromName,
    Histogram,
    histogramToString,
    PROP_ESTIMATE_NUM_KEYS,
    numFilesAtLevel,
    PerfMetric,
    DBCompressionType,
    DBCompactionStyle,
    BlockBasedOptions,
    Cache,
    Options,
    ReadOptions,
    WriteOptions,
    ColumnFamilyDescriptor,
    SliceTransform,
    Comparator,
    MergeOperator,
    WriteBatch,
    Direction,
    IteratorMode,
    DB,
    Snapshot,
    SstFileWriter,
    Checkpoint,
    BackupEngineOptions,
    BackupEngine,
    TransactionDB,
    OptimisticTransactionDB,
} from "../../packages/rocksdb/src/index.cp";

fn assertTrue(cond: bool, msg: []const u8) {
    if (!cond) {
        std.debug.print("FAIL: {s}\n", .{msg});
        std.process.exit(1);
    }
}

pub fn main() {
    assertTrue(std.mem.eql(u8, ROCKSDB_VERSION, "0.25.0"), "rocksdb version");

    // 1. Error & Statistics & Properties
    let e = RocksError.init("NotFound: key missing");
    assertTrue(e.isNotFound(), "error kind NotFound");
    assertTrue(std.mem.eql(u8, tickerToString(Ticker.BlockCacheHit), "rocksdb.block.cache.hit"), "ticker name");
    assertTrue(tickerFromName("rocksdb.block.cache.miss") != null, "ticker lookup");
    assertTrue(std.mem.eql(u8, histogramToString(Histogram.DbGet), "rocksdb.db.get.micros"), "histogram name");
    let lv_prop = numFilesAtLevel(3);
    assertTrue(std.mem.eql(u8, lv_prop.asStr(), "rocksdb.num-files-at-level3"), "level property");

    // 2. Options & DB put/get/delete/flush/compact
    let opts = Options.init();
    opts.createIfMissing(true);
    opts.optimizeLevelStyleCompaction(64 * 1024 * 1024);
    opts.setCompressionType(DBCompressionType.Zstd);
    assertTrue(opts.validate(), "options validate");
    assertTrue(opts.getCompactionStyle() == DBCompactionStyle.Level, "compaction style");

    let bb = BlockBasedOptions.init();
    bb.setBlockCache(Cache.newLruCache(16 * 1024 * 1024));
    bb.setBloomFilter(10.0, false);
    opts.setBlockBasedTableFactory(bb);

    let db = DB.open(opts, "/tmp/rocksdb_test");
    assertTrue(db.put("k1", "v1").isOk(), "put k1");
    assertTrue(db.put("k2", "v2").isOk(), "put k2");
    assertTrue(db.put("k3", "v3").isOk(), "put k3");
    assertTrue(db.keyMayExist("k1"), "bloom may exist k1");

    let buf = std.mem.zeroes([256]u8);
    let n1 = db.get("k1", buf[0..256]);
    assertTrue(n1 != null, "get k1 found");
    if (len1 := n1) {
        assertTrue(std.mem.eql(u8, buf[0..len1], "v1"), "get k1 == v1");
    }

    // 3. Snapshot isolation
    let snap = Snapshot.create(&db);
    assertTrue(db.put("k1", "v1_updated").isOk(), "update k1");
    let n_snap = snap.get(&db, "k1", buf[0..256]);
    if (ls := n_snap) {
        assertTrue(std.mem.eql(u8, buf[0..ls], "v1"), "snapshot sees old v1");
    } else {
        assertTrue(false, "snapshot missing k1");
    }
    let n_new = db.get("k1", buf[0..256]);
    if (ln := n_new) {
        assertTrue(std.mem.eql(u8, buf[0..ln], "v1_updated"), "db sees new v1_updated");
    }
    snap.release(&db);

    // 4. WriteBatch & serialization roundtrip
    let batch = WriteBatch.new();
    batch.put("b1", "val1");
    batch.put("b2", "val2");
    batch.setSavePoint();
    batch.put("b3", "val3");
    assertTrue(batch.rollbackToSavePoint(), "rollback savepoint");
    assertTrue(batch.len() == 2, "batch len after rollback");
    let wire = std.mem.zeroes([1024]u8);
    let wlen = batch.serialize(wire[0..1024]);
    assertTrue(wlen > 12, "batch serialized");
    let decoded = WriteBatch.fromData(wire[0..wlen]);
    assertTrue(decoded.len() == 2, "decoded batch len");
    assertTrue(db.write(decoded).isOk(), "write decoded batch");

    // 5. Column Families & MergeOperator
    assertTrue(db.createCf("metrics", Options.init()).isOk(), "create cf metrics");
    let cf_opt = db.cfHandle("metrics");
    assertTrue(cf_opt != null, "cf handle found");
    if (cf := cf_opt) {
        db.setMergeOperator(cf.id, MergeOperator.commaJoin());
        assertTrue(db.putCf(cf, "tags", "a").isOk(), "putCf tags");
        assertTrue(db.mergeCf(cf, "tags", "b").isOk(), "mergeCf tags");
        assertTrue(db.mergeCf(cf, "tags", "c").isOk(), "mergeCf tags 2");
        if (mlen := db.getCf(cf, "tags", buf[0..256])) {
            assertTrue(std.mem.eql(u8, buf[0..mlen], "a,b,c"), "merge commaJoin == a,b,c");
        } else {
            assertTrue(false, "merge getCf failed");
        }
    }

    // 6. Iterator & PrefixIterator
    let it = db.iterator(IteratorMode.start());
    let cnt = it.countRemaining();
    assertTrue(cnt == 5, "iterator count == 5");

    let pit = db.prefixIterator("b");
    assertTrue(pit.countRemaining() == 2, "prefixIterator b == 2");

    // 7. Flush, Compaction, Properties, SstFileWriter, Checkpoint, BackupEngine
    assertTrue(db.flush().isOk(), "flush");
    db.compactRange(null, null);
    if (est := db.propertyIntValue(PROP_ESTIMATE_NUM_KEYS)) {
        assertTrue(est == 5, "estimate num keys == 5");
    } else {
        assertTrue(false, "propertyIntValue failed");
    }

    let sst = SstFileWriter.create(Options.init());
    assertTrue(sst.open("/tmp/test.sst").isOk(), "sst open");
    assertTrue(sst.put("a", "1").isOk(), "sst put a");
    assertTrue(sst.put("b", "2").isOk(), "sst put b");
    assertTrue(sst.put("a", "3").isErr(), "sst rejects out-of-order key");
    assertTrue(sst.finish().isOk(), "sst finish");
    assertTrue(sst.fileSize() > 48, "sst size > footer");

    let cp = Checkpoint.new(&db);
    assertTrue(cp.createCheckpoint("/tmp/cp1").isOk(), "checkpoint");

    let be = BackupEngine.open(BackupEngineOptions.new("/tmp/backups"));
    assertTrue(be.createNewBackupFlush(&db, true).isOk(), "backup 1");
    assertTrue(be.createNewBackup(&db).isOk(), "backup 2");
    assertTrue(be.getBackupCount() == 2, "backup count == 2");
    assertTrue(be.purgeOldBackups(1).isOk(), "purge backups");
    assertTrue(be.getBackupCount() == 1, "backup count == 1");

    // 8. Transactions & OptimisticTransactionDB
    let tdb = TransactionDB.openDefault("/tmp/txn_db");
    let txn = tdb.transaction();
    assertTrue(txn.put("txk", "txv").isOk(), "txn put");
    txn.setSavepoint();
    assertTrue(txn.put("txk", "txv2").isOk(), "txn put 2");
    assertTrue(txn.rollbackToSavepoint().isOk(), "txn rollback savepoint");
    assertTrue(txn.prepare().isOk(), "txn prepare");
    assertTrue(txn.commit(&tdb.db).isOk(), "txn commit");
    if (tlen := tdb.get("txk", buf[0..256])) {
        assertTrue(std.mem.eql(u8, buf[0..tlen], "txv"), "txn committed value == txv");
    } else {
        assertTrue(false, "txn get failed");
    }

    let odb = OptimisticTransactionDB.openDefault("/tmp/opt_txn_db");
    let otxn = odb.transaction();
    assertTrue(otxn.put("ok", "ov").isOk(), "opt txn put");
    assertTrue(otxn.commit(&odb.db).isOk(), "opt txn commit");

    // 9. SliceTransform & Comparator
    let st = SliceTransform.createFixedPrefix(3);
    assertTrue(std.mem.eql(u8, st.transform("abcdef"), "abc"), "fixed prefix transform");
    let cmp = Comparator.reverseBytewise();
    assertTrue(cmp.compare("a", "b") > 0, "reverse bytewise comparator");

    let pm = PerfMetric.GetReadBytes;
    assertTrue(pm == PerfMetric.GetReadBytes, "PerfMetric enum");

    std.debug.print("PASS testPkgRocksdb (all assertions succeeded)\n", .{});
}
