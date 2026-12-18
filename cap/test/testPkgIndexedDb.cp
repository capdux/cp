// Origin: Pure-CP Package Test Suite (packages/indexeddb) | Created: 2026-12-03
// Comprehensive verification suite for @cap/indexeddb (IndexedDB over cap:sqlite):
//   1. IDBKey canonical order-preserving encoding (number < date < string < binary) & comparator
//   2. IDBKeyRange (only, lowerBound, upperBound, bound, open/closed, includes, validation)
//   3. IDBDatabase open/WAL persistence, version upgrade & downgrade error, objectStoreNames
//   4. IDBObjectStore CRUD (put/add/get/getAll/delete/clear/count), keyPath & autoIncrement
//   5. IDBIndex (unique constraint enforcement, backfill, point & range queries)
//   6. IDBCursor (Next, Prev, NextUnique, PrevUnique, continueTo)
//   7. IDBTransaction (ReadOnly enforcement, ReadWrite commit, abort() full rollback)

import std from "std";
import { test, expect_eq, expect_true } from "cap:test";
import { remove, exists } from "cap:fs";
import {
    IDBError,
    IDBTransactionMode,
    IDBCursorDirection,
    ObjectStoreOptions,
    IndexOptions,
    IDBKey,
    IDBKeyRange,
    IDBDatabase,
    compareBytes,
    freeRecords,
} from "cap:web/idb";

fn strEq(a: []const u8, b: []const u8): bool {
    return compareBytes(a, b) == 0;
}

fn checkNanRejected(): bool {
    * = IDBKey.number(std.math.nan(f64)) catch return true;
    return false;
}

fn checkBoundRejected(lo: IDBKey, hi: IDBKey, lo_open: bool, hi_open: bool): bool {
    * = IDBKeyRange.bound(lo, hi, lo_open, hi_open) catch return true;
    return false;
}

fn checkDowngradeRejected(alloc: std.mem.Allocator, db_path: []const u8): bool {
    let db = IDBDatabase.open(alloc, db_path, "app_db", 1) catch return true;
    db.close();
    return false;
}

// ============================================================================
// Test 1: IDBKey Canonical Order-Preserving Encoding & Comparator
// ============================================================================
test("indexeddb: IDBKey ordering, encoding roundtrip, and NaN rejection", () => {
    const alloc = std.heap.page_allocator;
    expect_true(checkNanRejected());

    const k_neg_big = IDBKey.number(-100.5) catch unreachable;
    const k_neg_one = IDBKey.number(-1.0) catch unreachable;
    const k_neg_zero = IDBKey.number(-0.0) catch unreachable;
    const k_pos_zero = IDBKey.number(0.0) catch unreachable;
    const k_frac = IDBKey.number(1.5) catch unreachable;
    const k_big = IDBKey.number(1000.0) catch unreachable;
    const k_date0 = IDBKey.date(0.0) catch unreachable;
    const k_date1 = IDBKey.date(1700000000000.0) catch unreachable;
    const k_str_a = IDBKey.stringRef("alpha");
    const k_str_b = IDBKey.stringRef("beta");
    const bin1: [2]u8 = [0x01, 0x02];
    const bin2: [2]u8 = [0x01, 0x03];
    const k_bin1 = IDBKey.binaryRef(bin1[0..]);
    const k_bin2 = IDBKey.binaryRef(bin2[0..]);

    expect_eq(IDBKey.compare(k_neg_zero, k_pos_zero), 0);

    const keys: [11]IDBKey = [
        k_neg_big,
        k_neg_one,
        k_pos_zero,
        k_frac,
        k_big,
        k_date0,
        k_date1,
        k_str_a,
        k_str_b,
        k_bin1,
        k_bin2,
    ];

    let i: usize = 0;
    while (i + 1 < keys.len) : (i += 1) {
        expect_eq(IDBKey.compare(keys[i], keys[i + 1]), -1);
        expect_eq(IDBKey.compare(keys[i + 1], keys[i]), 1);

        const enc_a = keys[i].encodeOrdered(alloc) catch unreachable;
        defer alloc.free(enc_a);
        const enc_b = keys[i + 1].encodeOrdered(alloc) catch unreachable;
        defer alloc.free(enc_b);
        expect_eq(compareBytes(enc_a, enc_b), -1);

        let dec_a = IDBKey.decodeOrdered(alloc, enc_a) catch unreachable;
        defer dec_a.deinit(alloc);
        expect_true(dec_a.equals(keys[i]));
    }
});

// ============================================================================
// Test 2: IDBKeyRange Open/Closed Bounds & includes()
// ============================================================================
test("indexeddb: IDBKeyRange only, lowerBound, upperBound, bound, and validation", () => {
    const k10 = IDBKey.number(10.0) catch unreachable;
    const k20 = IDBKey.number(20.0) catch unreachable;
    const k30 = IDBKey.number(30.0) catch unreachable;
    const k15 = IDBKey.number(15.0) catch unreachable;

    const r_only = IDBKeyRange.only(k20) catch unreachable;
    expect_true(!IDBKeyRange.includes(r_only, k10));
    expect_true(IDBKeyRange.includes(r_only, k20));
    expect_true(!IDBKeyRange.includes(r_only, k30));

    const r_lo_open = IDBKeyRange.lowerBound(k10, true) catch unreachable;
    expect_true(!IDBKeyRange.includes(r_lo_open, k10));
    expect_true(IDBKeyRange.includes(r_lo_open, k15));

    const r_hi_closed = IDBKeyRange.upperBound(k20, false) catch unreachable;
    expect_true(IDBKeyRange.includes(r_hi_closed, k20));
    expect_true(!IDBKeyRange.includes(r_hi_closed, k30));

    const r_bound = IDBKeyRange.bound(k10, k20, true, false) catch unreachable;
    expect_true(!IDBKeyRange.includes(r_bound, k10));
    expect_true(IDBKeyRange.includes(r_bound, k15));
    expect_true(IDBKeyRange.includes(r_bound, k20));
    expect_true(!IDBKeyRange.includes(r_bound, k30));

    expect_true(checkBoundRejected(k30, k10, false, false));
    expect_true(checkBoundRejected(k20, k20, true, false));
});

// ============================================================================
// Test 3: Database Creation, WAL Persistence, Version Upgrade & Store Management
// ============================================================================
test("indexeddb: database WAL persistence, version upgrade/downgrade, objectStoreNames", () => {
    const alloc = std.heap.page_allocator;
    const db_path = "/tmp/cp_test_indexeddb_wal.sqlite";
    if (exists(db_path)) remove(db_path);
    if (exists("/tmp/cp_test_indexeddb_wal.sqlite-wal")) remove("/tmp/cp_test_indexeddb_wal.sqlite-wal");
    if (exists("/tmp/cp_test_indexeddb_wal.sqlite-shm")) remove("/tmp/cp_test_indexeddb_wal.sqlite-shm");
    defer {
        if (exists(db_path)) remove(db_path);
        if (exists("/tmp/cp_test_indexeddb_wal.sqlite-wal")) remove("/tmp/cp_test_indexeddb_wal.sqlite-wal");
        if (exists("/tmp/cp_test_indexeddb_wal.sqlite-shm")) remove("/tmp/cp_test_indexeddb_wal.sqlite-shm");
    }

    // Open v1 and create two object stores
    {
        let db = IDBDatabase.open(alloc, db_path, "app_db", 1) catch unreachable;
        defer db.close();
        expect_eq(db.getVersion(), 1);
        expect_true(db.upgraded);

        let tx = db.transaction(IDBTransactionMode.VersionChange) catch unreachable;
        let users = tx.createObjectStore("users", ObjectStoreOptions { key_path: "id", auto_increment: true }) catch unreachable;
        * = tx.createObjectStore("logs", ObjectStoreOptions { key_path: null, auto_increment: true }) catch unreachable;

        let k1 = users.put(alloc, null, "{\"id\":1,\"name\":\"Alice\"}") catch unreachable;
        defer k1.deinit(alloc);
        expect_eq(k1.num, 1.0);
        tx.commit() catch unreachable;

        const names = db.objectStoreNames(alloc) catch unreachable;
        defer IDBDatabase.freeNames(alloc, names);
        expect_eq(names.len, 2);
        expect_true(strEq(names[0], "logs"));
        expect_true(strEq(names[1], "users"));
    }

    // Reopen with version 2 (upgrade) and verify persisted record
    {
        let db = IDBDatabase.open(alloc, db_path, "app_db", 2) catch unreachable;
        defer db.close();
        expect_eq(db.getVersion(), 2);
        expect_eq(db.old_version, 1);
        expect_true(db.upgraded);

        let tx = db.transaction(IDBTransactionMode.ReadOnly) catch unreachable;
        let users = tx.objectStore("users") catch unreachable;
        const val_opt = users.get(alloc, IDBKey.number(1.0) catch unreachable) catch unreachable;
        expect_true(val_opt != null);
        if (v := val_opt) {
            defer alloc.free(v);
            expect_true(strEq(v, "{\"id\":1,\"name\":\"Alice\"}"));
        }
        tx.commit() catch unreachable;
    }

    // Reopen with lower version 1 must fail with VersionError
    expect_true(checkDowngradeRejected(alloc, db_path));
});

// ============================================================================
// Test 4: ObjectStore CRUD, autoIncrement, keyPath, and Range Queries
// ============================================================================
test("indexeddb: ObjectStore CRUD, autoIncrement, add duplicate error, range count/getAll", () => {
    const alloc = std.heap.page_allocator;
    let db = IDBDatabase.openMemory(alloc, "crud_db", 1) catch unreachable;
    defer db.close();

    let store = db.createObjectStore("items", ObjectStoreOptions { key_path: null, auto_increment: true }) catch unreachable;

    // autoIncrement generates 1, 2
    let k1 = store.add(alloc, null, "first") catch unreachable;
    defer k1.deinit(alloc);
    expect_eq(k1.num, 1.0);

    let k2 = store.add(alloc, null, "second") catch unreachable;
    defer k2.deinit(alloc);
    expect_eq(k2.num, 2.0);

    // Explicit key 10 advances generator so next auto key is 11
    let k10 = store.put(alloc, IDBKey.number(10.0) catch unreachable, "tenth") catch unreachable;
    defer k10.deinit(alloc);
    expect_eq(k10.num, 10.0);

    let k11 = store.add(alloc, null, "eleventh") catch unreachable;
    defer k11.deinit(alloc);
    expect_eq(k11.num, 11.0);

    // add() with existing key must fail with ConstraintError
    let dup_err = false;
    const add_res = store.add(alloc, IDBKey.number(2.0) catch unreachable, "dup");
    if (ok_k := (add_res catch null)) {
        let dk = ok_k;
        dk.deinit(alloc);
    } else {
        dup_err = true;
    }
    expect_true(dup_err);

    // put() overwrites existing key
    let k2_upd = store.put(alloc, IDBKey.number(2.0) catch unreachable, "second_v2") catch unreachable;
    defer k2_upd.deinit(alloc);
    const v2 = store.get(alloc, IDBKey.number(2.0) catch unreachable) catch unreachable;
    expect_true(v2 != null);
    if (s := v2) {
        defer alloc.free(s);
        expect_true(strEq(s, "second_v2"));
    }

    // Count & getAll with open/closed KeyRange (1, 11) -> {2, 10}
    const range = IDBKeyRange.bound(
        IDBKey.number(1.0) catch unreachable,
        IDBKey.number(11.0) catch unreachable,
        true,
        true,
    ) catch unreachable;
    expect_eq(store.count(alloc, range) catch unreachable, 2);

    const recs = store.getAll(alloc, range, 0) catch unreachable;
    defer freeRecords(alloc, recs);
    expect_eq(recs.len, 2);
    expect_eq(recs[0].key.num, 2.0);
    expect_true(strEq(recs[0].value, "second_v2"));
    expect_eq(recs[1].key.num, 10.0);
    expect_true(strEq(recs[1].value, "tenth"));

    // delete & clear
    store.delete(alloc, IDBKey.number(2.0) catch unreachable) catch unreachable;
    expect_eq(store.count(alloc, null) catch unreachable, 3);

    store.clear() catch unreachable;
    expect_eq(store.count(alloc, null) catch unreachable, 0);
});

// ============================================================================
// Test 5: Unique & Non-Unique IDBIndex + Backfill + Range Queries
// ============================================================================
test("indexeddb: IDBIndex unique constraint, backfill, point and range queries", () => {
    const alloc = std.heap.page_allocator;
    let db = IDBDatabase.openMemory(alloc, "index_db", 1) catch unreachable;
    defer db.close();

    let users = db.createObjectStore("users", ObjectStoreOptions { key_path: "id", auto_increment: false }) catch unreachable;

    // Insert initial records BEFORE creating indexes (tests backfill)
    let pk1 = users.put(alloc, null, "{\"id\":1,\"email\":\"alice@cp.dev\",\"role\":\"admin\",\"score\":90}") catch unreachable;
    defer pk1.deinit(alloc);
    let pk2 = users.put(alloc, null, "{\"id\":2,\"email\":\"bob@cp.dev\",\"role\":\"user\",\"score\":75}") catch unreachable;
    defer pk2.deinit(alloc);
    let pk3 = users.put(alloc, null, "{\"id\":3,\"email\":\"carol@cp.dev\",\"role\":\"user\",\"score\":85}") catch unreachable;
    defer pk3.deinit(alloc);

    let idx_email = users.createIndex(alloc, "by_email", "email", IndexOptions { unique: true, multi_entry: false }) catch unreachable;
    let idx_role = users.createIndex(alloc, "by_role", "role", IndexOptions { unique: false, multi_entry: false }) catch unreachable;
    let idx_score = users.createIndex(alloc, "by_score", "score", IndexOptions { unique: false, multi_entry: false }) catch unreachable;

    // Lookup via unique index
    const alice_val = idx_email.get(alloc, IDBKey.stringRef("alice@cp.dev")) catch unreachable;
    expect_true(alice_val != null);
    if (av := alice_val) {
        defer alloc.free(av);
        expect_true(strEq(av, "{\"id\":1,\"email\":\"alice@cp.dev\",\"role\":\"admin\",\"score\":90}"));
    }

    // Duplicate email must fail with ConstraintError and NOT insert record 4
    let uniq_err = false;
    const dup_put = users.put(alloc, null, "{\"id\":4,\"email\":\"alice@cp.dev\",\"role\":\"user\",\"score\":60}");
    if (ok_k := (dup_put catch null)) {
        let dk = ok_k;
        dk.deinit(alloc);
    } else {
        uniq_err = true;
    }
    expect_true(uniq_err);
    expect_eq(users.count(alloc, null) catch unreachable, 3);

    // Non-unique index count & getKey (lowest primary key for "user" is id=2)
    expect_eq(idx_role.count(alloc, IDBKeyRange.only(IDBKey.stringRef("user")) catch unreachable) catch unreachable, 2);
    const first_user_pk = idx_role.getKey(alloc, IDBKey.stringRef("user")) catch unreachable;
    expect_true(first_user_pk != null);
    if (pk_val := first_user_pk) {
        let mut_pk = pk_val;
        defer mut_pk.deinit(alloc);
        expect_eq(mut_pk.num, 2.0);
    }

    // Range query on numeric index score in [80, 95] -> carol (85), alice (90)
    const score_range = IDBKeyRange.bound(
        IDBKey.number(80.0) catch unreachable,
        IDBKey.number(95.0) catch unreachable,
        false,
        false,
    ) catch unreachable;
    const high_scores = idx_score.getAll(alloc, score_range, 0) catch unreachable;
    defer freeRecords(alloc, high_scores);
    expect_eq(high_scores.len, 2);
    expect_eq(high_scores[0].key.num, 85.0);
    expect_eq(high_scores[0].primary_key.num, 3.0);
    expect_eq(high_scores[1].key.num, 90.0);
    expect_eq(high_scores[1].primary_key.num, 1.0);
});

// ============================================================================
// Test 6: IDBCursor Next / Prev / NextUnique / PrevUnique & continueTo
// ============================================================================
test("indexeddb: IDBCursor forward, reverse, unique, and continueTo iteration", () => {
    const alloc = std.heap.page_allocator;
    let db = IDBDatabase.openMemory(alloc, "cursor_db", 1) catch unreachable;
    defer db.close();

    let store = db.createObjectStore("events", ObjectStoreOptions { key_path: "id", auto_increment: false }) catch unreachable;
    let idx_tag = store.createIndex(alloc, "by_tag", "tag", IndexOptions { unique: false, multi_entry: false }) catch unreachable;

    let k1 = store.put(alloc, null, "{\"id\":1,\"tag\":\"a\"}") catch unreachable;
    defer k1.deinit(alloc);
    let k2 = store.put(alloc, null, "{\"id\":2,\"tag\":\"b\"}") catch unreachable;
    defer k2.deinit(alloc);
    let k3 = store.put(alloc, null, "{\"id\":3,\"tag\":\"b\"}") catch unreachable;
    defer k3.deinit(alloc);
    let k4 = store.put(alloc, null, "{\"id\":4,\"tag\":\"c\"}") catch unreachable;
    defer k4.deinit(alloc);

    // ObjectStore Next cursor + continueTo
    {
        let cur = store.openCursor(alloc, null, IDBCursorDirection.Next) catch unreachable;
        defer cur.deinit();
        expect_eq(cur.len(), 4);
        expect_eq(cur.key().?.num, 1.0);
        expect_true(cur.continueTo(IDBKey.number(3.0) catch unreachable));
        expect_eq(cur.key().?.num, 3.0);
        expect_true(cur.next());
        expect_eq(cur.key().?.num, 4.0);
        expect_true(!cur.next());
    }

    // ObjectStore Prev cursor: 4, 3, 2, 1
    {
        let cur = store.openCursor(alloc, null, IDBCursorDirection.Prev) catch unreachable;
        defer cur.deinit();
        expect_eq(cur.len(), 4);
        expect_eq(cur.key().?.num, 4.0);
        expect_true(cur.next());
        expect_eq(cur.key().?.num, 3.0);
        expect_true(cur.next());
        expect_eq(cur.key().?.num, 2.0);
        expect_true(cur.next());
        expect_eq(cur.key().?.num, 1.0);
        expect_true(!cur.next());
    }

    // Index NextUnique: ("a", pk=1), ("b", pk=2), ("c", pk=4)
    {
        let cur = idx_tag.openCursor(alloc, null, IDBCursorDirection.NextUnique) catch unreachable;
        defer cur.deinit();
        expect_eq(cur.len(), 3);
        expect_true(strEq(cur.key().?.bytes, "a"));
        expect_eq(cur.primaryKey().?.num, 1.0);
        expect_true(cur.next());
        expect_true(strEq(cur.key().?.bytes, "b"));
        expect_eq(cur.primaryKey().?.num, 2.0);
        expect_true(cur.next());
        expect_true(strEq(cur.key().?.bytes, "c"));
        expect_eq(cur.primaryKey().?.num, 4.0);
    }

    // Index PrevUnique: ("c", pk=4), ("b", pk=2 [lowest pk!]), ("a", pk=1)
    {
        let cur = idx_tag.openCursor(alloc, null, IDBCursorDirection.PrevUnique) catch unreachable;
        defer cur.deinit();
        expect_eq(cur.len(), 3);
        expect_true(strEq(cur.key().?.bytes, "c"));
        expect_eq(cur.primaryKey().?.num, 4.0);
        expect_true(cur.next());
        expect_true(strEq(cur.key().?.bytes, "b"));
        expect_eq(cur.primaryKey().?.num, 2.0);
        expect_true(cur.next());
        expect_true(strEq(cur.key().?.bytes, "a"));
        expect_eq(cur.primaryKey().?.num, 1.0);
    }
});

// ============================================================================
// Test 7: Transaction ReadOnly Guard & abort() Rollback Verification
// ============================================================================
test("indexeddb: IDBTransaction ReadOnly guard and abort() full SQLite rollback", () => {
    const alloc = std.heap.page_allocator;
    let db = IDBDatabase.openMemory(alloc, "tx_db", 1) catch unreachable;
    defer db.close();

    // Setup committed baseline data
    {
        let tx = db.transaction(IDBTransactionMode.VersionChange) catch unreachable;
        let accounts = tx.createObjectStore("accounts", ObjectStoreOptions { key_path: null, auto_increment: false }) catch unreachable;
        let k1 = accounts.put(alloc, IDBKey.stringRef("alice"), "100") catch unreachable;
        defer k1.deinit(alloc);
        tx.commit() catch unreachable;
    }

    // ReadOnly transaction rejects writes with ReadOnlyError
    {
        let tx = db.transaction(IDBTransactionMode.ReadOnly) catch unreachable;
        let accounts = tx.objectStore("accounts") catch unreachable;
        let ro_err = false;
        const ro_res = accounts.put(alloc, IDBKey.stringRef("bob"), "200");
        if (ok_k := (ro_res catch null)) {
            let dk = ok_k;
            dk.deinit(alloc);
        } else {
            ro_err = true;
        }
        expect_true(ro_err);
        tx.commit() catch unreachable;
    }

    // ReadWrite transaction performs put + overwrite, then abort() rolls back everything
    {
        let tx = db.transaction(IDBTransactionMode.ReadWrite) catch unreachable;
        let accounts = tx.objectStore("accounts") catch unreachable;

        let k_bob = accounts.put(alloc, IDBKey.stringRef("bob"), "500") catch unreachable;
        defer k_bob.deinit(alloc);
        let k_alice = accounts.put(alloc, IDBKey.stringRef("alice"), "999") catch unreachable;
        defer k_alice.deinit(alloc);
        expect_eq(accounts.count(alloc, null) catch unreachable, 2);

        tx.abort() catch unreachable;
        expect_true(tx.aborted);
        expect_true(!tx.isActive());
    }

    // Verify baseline data is completely intact after abort()
    {
        let tx = db.transaction(IDBTransactionMode.ReadOnly) catch unreachable;
        let accounts = tx.objectStore("accounts") catch unreachable;
        expect_eq(accounts.count(alloc, null) catch unreachable, 1);

        const alice_val = accounts.get(alloc, IDBKey.stringRef("alice")) catch unreachable;
        expect_true(alice_val != null);
        if (av := alice_val) {
            defer alloc.free(av);
            expect_true(strEq(av, "100"));
        }

        const bob_val = accounts.get(alloc, IDBKey.stringRef("bob")) catch unreachable;
        expect_true(bob_val == null);
        tx.commit() catch unreachable;
    }
});
