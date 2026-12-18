// Origin: Pure-CP Deep W3C IndexedDB 3.0 Verification Suite (packages/indexeddb) | Created: 2026-12-03
// Deep verification for @cap/indexeddb:
//   1. openWithUpgrade state machine (v0->v1->v2 upgrade, same-version Open, rollback on failure -> AbortError, Blocked on concurrent open)
//   2. Full W3C error code taxonomy (ConstraintError, DataError, ReadOnlyError, TransactionInactiveError, InvalidStateError, NotFoundError, VersionError, AbortError, DataCloneError)
//   3. Transaction state machine (Active/Inactive/Finished/Aborted) & scope auto-commit
//   4. Compound Array IDBKey & order-preserving binary encoding (number < date < string < binary < array, arbitrary nesting, 0x00 bytes, SQLite BLOB ordering)
//   5. Nested dotted keyPath ("user.profile.id") & compound array keyPath (["dept", "rank"]) + compound index + deleteIndex
//   6. Persistent autoIncrement key_gen across reopen, explicit key advancement, and non-reset on clear()
//   7. multiEntry: true index (array expansion, intra-record deduplication, unique enforcement, scalar fallback, backfill)
//   8. Full IDBCursor (4 directions, advance, continuePrimaryKey forward/reverse, update with index sync & unique guard, delete with index cleanup)

import std from "std";
import { test, expect_eq, expect_true } from "cap:test";
import { remove, exists } from "cap:fs";
import {
    IDBError,
    IDBTransactionMode,
    IDBTransactionState,
    IDBOpenStatus,
    IDBCursorDirection,
    ObjectStoreOptions,
    IndexOptions,
    IDBKey,
    IDBKeyKind,
    IDBKeyRange,
    IDBObjectStore,
    IDBIndex,
    IDBTransaction,
    IDBDatabase,
    IDBOpenResult,
    compareBytes,
    freeRecords,
} from "cap:web/idb";

fn strEq(a: []const u8, b: []const u8): bool {
    return compareBytes(a, b) == 0;
}

fn isOpenErr(res: anyerror!IDBOpenResult, expected: anyerror): bool {
    * = res catch |e| return e == expected;
    return false;
}

fn isKeyErr(res: anyerror!IDBKey, expected: anyerror): bool {
    * = res catch |e| return e == expected;
    return false;
}

fn isStoreErr(res: anyerror!IDBObjectStore, expected: anyerror): bool {
    * = res catch |e| return e == expected;
    return false;
}

fn isIndexErr(res: anyerror!IDBIndex, expected: anyerror): bool {
    * = res catch |e| return e == expected;
    return false;
}

fn isBytesOptErr(alloc: std.mem.Allocator, res: anyerror!(([]u8)?), expected: anyerror): bool {
    const bytes_ok = res catch |e| return e == expected;
    if (b := bytes_ok) alloc.free(b);
    return false;
}

fn isU64Err(res: anyerror!u64, expected: anyerror): bool {
    * = res catch |e| return e == expected;
    return false;
}

fn isBoolErr(res: anyerror!bool, expected: anyerror): bool {
    * = res catch |e| return e == expected;
    return false;
}

fn isVoidErr(res: anyerror!void, expected: anyerror): bool {
    res catch |e| return e == expected;
    return false;
}

fn cleanupDbFiles(path: []const u8) {
    let wal_buf: [520]u8 = undefined;
    let shm_buf: [520]u8 = undefined;
    if (exists(path)) remove(path);
    if (path.len + 4 <= wal_buf.len) {
        @memcpy(wal_buf[0..path.len], path);
        @memcpy(wal_buf[path.len..path.len + 4], "-wal");
        if (exists(wal_buf[0..path.len + 4])) remove(wal_buf[0..path.len + 4]);
        @memcpy(shm_buf[0..path.len], path);
        @memcpy(shm_buf[path.len..path.len + 4], "-shm");
        if (exists(shm_buf[0..path.len + 4])) remove(shm_buf[0..path.len + 4]);
    }
}

// ============================================================================
// Upgrade Callbacks for Test 1
// ============================================================================
fn upgradeV1(tx: *IDBTransaction, old_version: u64, new_version: u64, ctx: usize): anyerror!void {
    const alloc = std.heap.page_allocator;
    * = ctx;
    if (old_version != 0 || new_version != 1) {
        return IDBError.InvalidStateError;
    }
    let users = tx.createObjectStore("users", ObjectStoreOptions { key_path: "id", auto_increment: false })?;
    * = users.createIndex(alloc, "by_email", "email", IndexOptions { unique: true, multi_entry: false })?;
    * = tx.createObjectStore("temp_v1", ObjectStoreOptions { key_path: null, auto_increment: true })?;
    let k1 = users.put(alloc, null, "{\"id\":1,\"email\":\"alice@v1.dev\"}")?;
    k1.deinit(alloc);
}

fn upgradeV2Fail(tx: *IDBTransaction, old_version: u64, new_version: u64, ctx: usize): anyerror!void {
    const alloc = std.heap.page_allocator;
    * = ctx;
    if (old_version != 1 || new_version != 2) {
        return IDBError.InvalidStateError;
    }
    // Perform schema mutations, then fail — everything including version bump must ROLLBACK!
    let ghost = tx.createObjectStore("ghost_store", ObjectStoreOptions { key_path: "id", auto_increment: false })?;
    let k = ghost.put(alloc, null, "{\"id\":99}")?;
    k.deinit(alloc);
    return IDBError.AbortError;
}

fn upgradeV2Ok(tx: *IDBTransaction, old_version: u64, new_version: u64, ctx: usize): anyerror!void {
    const alloc = std.heap.page_allocator;
    * = old_version;
    * = new_version;
    * = ctx;
    tx.deleteObjectStore("temp_v1")?;
    let users = tx.objectStore("users")?;
    users.deleteIndex("by_email")?;
    * = users.createIndex(alloc, "by_handle", "email", IndexOptions { unique: true, multi_entry: false })?;
}

// ============================================================================
// Test 1: openWithUpgrade State Machine (Upgrade, Rollback, Blocked, VersionError)
// ============================================================================
test("indexeddb-deep: openWithUpgrade upgrade, rollback on failure, blocked status, and VersionError", () => {
    const alloc = std.heap.page_allocator;
    const db_path = "/tmp/cp_test_idb_deep_upgrade.sqlite";
    cleanupDbFiles(db_path);
    defer cleanupDbFiles(db_path);

    // 1) Initial v0 -> v1 upgrade
    {
        let res = IDBDatabase.openWithUpgrade(alloc, db_path, "upg_db", 1, upgradeV1, 0) catch unreachable;
        expect_eq(res.status, IDBOpenStatus.Upgraded);
        expect_eq(res.old_version, 0);
        expect_eq(res.new_version, 1);
        expect_true(res.db != null);
        if (db_v0 := res.db) {
            let db = move db_v0;
            defer db.close();
            expect_eq(db.getVersion(), 1);
            expect_true(db.hasObjectStore("users") catch unreachable);
            expect_true(db.hasObjectStore("temp_v1") catch unreachable);
        }
    }

    // 2) Failed v1 -> v2 upgrade MUST return AbortError and ROLLBACK version & ghost_store
    expect_true(isOpenErr(
        IDBDatabase.openWithUpgrade(alloc, db_path, "upg_db", 2, upgradeV2Fail, 0),
        IDBError.AbortError,
    ));

    // Verify DB is still at version 1 and ghost_store does not exist
    {
        let res = IDBDatabase.openWithUpgrade(alloc, db_path, "upg_db", 1, upgradeV2Fail, 0) catch unreachable;
        expect_eq(res.status, IDBOpenStatus.Open);
        expect_eq(res.old_version, 1);
        expect_eq(res.new_version, 1);
        if (db_v1 := res.db) {
            let db1 = move db_v1;
            defer db1.close();
            expect_eq(db1.getVersion(), 1);
            expect_true(!(db1.hasObjectStore("ghost_store") catch unreachable));
            expect_true(db1.hasObjectStore("temp_v1") catch unreachable);

            // 3) While db1 is still open, attempting v1 -> v2 upgrade MUST return Blocked!
            const blocked_res = IDBDatabase.openWithUpgrade(alloc, db_path, "upg_db", 2, upgradeV2Ok, 0) catch unreachable;
            expect_true(blocked_res.isBlocked());
            expect_eq(blocked_res.status, IDBOpenStatus.Blocked);
            expect_true(blocked_res.db == null);
        }
    }

    // 4) After db1 is closed, v1 -> v2 upgrade succeeds: deletes temp_v1 & by_email, adds by_handle
    {
        let res = IDBDatabase.openWithUpgrade(alloc, db_path, "upg_db", 2, upgradeV2Ok, 0) catch unreachable;
        expect_true(res.isUpgraded());
        expect_eq(res.old_version, 1);
        expect_eq(res.new_version, 2);
        if (db_v2 := res.db) {
            let db2 = move db_v2;
            defer db2.close();
            expect_eq(db2.getVersion(), 2);
            expect_true(!(db2.hasObjectStore("temp_v1") catch unreachable));

            let tx = db2.transaction(IDBTransactionMode.ReadOnly) catch unreachable;
            let users = tx.objectStore("users") catch unreachable;
            // Deleted index by_email must return NotFoundError
            expect_true(isIndexErr(users.index("by_email"), IDBError.NotFoundError));

            // New index by_handle must find Alice
            let idx_h = users.index("by_handle") catch unreachable;
            const found = idx_h.get(alloc, IDBKey.stringRef("alice@v1.dev")) catch unreachable;
            expect_true(found != null);
            if (v := found) alloc.free(v);
            tx.commit() catch unreachable;
        }
    }

    // 5) Opening with version 1 < 2 must return exact VersionError
    expect_true(isOpenErr(
        IDBDatabase.openWithUpgrade(alloc, db_path, "upg_db", 1, null, 0),
        IDBError.VersionError,
    ));
});

// ============================================================================
// Test 2: Full W3C Error Code Taxonomy & Transaction State Machine + Auto-Commit
// ============================================================================
test("indexeddb-deep: W3C error codes, transaction state machine, and scope auto-commit", () => {
    const alloc = std.heap.page_allocator;
    let db = IDBDatabase.openMemory(alloc, "err_db", 1) catch unreachable;
    defer db.close();

    // Setup store via VersionChange and let tx auto-commit on scope exit
    {
        let tx = db.transaction(IDBTransactionMode.VersionChange) catch unreachable;
        expect_eq(tx.getState(), IDBTransactionState.Active);
        let s = tx.createObjectStore("items", ObjectStoreOptions { key_path: "id", auto_increment: false }) catch unreachable;
        let k = s.add(alloc, null, "{\"id\":1,\"code\":\"A\"}") catch unreachable;
        k.deinit(alloc);
    }

    // Verify auto-committed record persisted and test ReadOnly/State/Inactive errors
    {
        let tx = db.transaction(IDBTransactionMode.ReadOnly) catch unreachable;
        let s = tx.objectStore("items") catch unreachable;
        const v = s.get(alloc, IDBKey.number(1.0) catch unreachable) catch unreachable;
        expect_true(v != null);
        if (bytes := v) alloc.free(bytes);

        // ReadOnlyError on write
        expect_true(isKeyErr(s.put(alloc, null, "{\"id\":2}"), IDBError.ReadOnlyError));

        // InvalidStateError on createObjectStore outside VersionChange
        expect_true(isStoreErr(tx.createObjectStore("bad", ObjectStoreOptions {}), IDBError.InvalidStateError));

        // NotFoundError on unknown store
        expect_true(isStoreErr(tx.objectStore("does_not_exist"), IDBError.NotFoundError));

        // Inactive state -> TransactionInactiveError
        tx.deactivate();
        expect_eq(tx.getState(), IDBTransactionState.Inactive);
        expect_true(isBytesOptErr(alloc, s.get(alloc, IDBKey.number(1.0) catch unreachable), IDBError.TransactionInactiveError));

        // Reactivate -> works again, then commit -> Finished -> TransactionInactiveError
        tx.reactivate();
        expect_eq(tx.getState(), IDBTransactionState.Active);
        tx.commit() catch unreachable;
        expect_eq(tx.getState(), IDBTransactionState.Finished);

        expect_true(isU64Err(s.count(alloc, null), IDBError.TransactionInactiveError));

        // abort() on Finished tx -> InvalidStateError
        expect_true(isVoidErr(tx.abort(), IDBError.InvalidStateError));
    }

    // ConstraintError, DataError, DataCloneError on ReadWrite tx
    {
        let tx = db.transaction(IDBTransactionMode.ReadWrite) catch unreachable;
        let s = tx.objectStore("items") catch unreachable;

        // ConstraintError: duplicate add
        expect_true(isKeyErr(s.add(alloc, null, "{\"id\":1,\"code\":\"DUP\"}"), IDBError.ConstraintError));

        // DataError: out-of-line key supplied on store with keyPath
        expect_true(isKeyErr(s.put(alloc, IDBKey.number(9.0) catch unreachable, "{\"id\":9}"), IDBError.DataError));

        // DataError: missing keyPath field
        expect_true(isKeyErr(s.put(alloc, null, "{\"no_id\":true}"), IDBError.DataError));

        // DataError: NaN key
        expect_true(isKeyErr(IDBKey.number(std.math.nan(f64)), IDBError.DataError));

        // DataCloneError: uncloneable payload
        expect_true(isKeyErr(s.put(alloc, null, "__idb_uncloneable__fn"), IDBError.DataCloneError));

        tx.commit() catch unreachable;
    }
});

// ============================================================================
// Test 3: Compound Array IDBKey Binary Order-Preserving Encoding & SQLite Ordering
// ============================================================================
test("indexeddb-deep: nested Array IDBKey order-preserving encoding and SQLite BLOB sort", () => {
    const alloc = std.heap.page_allocator;

    const k_num = IDBKey.number(42.0) catch unreachable;
    const k_date = IDBKey.date(1000.0) catch unreachable;
    const k_str_empty = IDBKey.stringRef("");
    const str_nul_bytes: [1]u8 = [0x00];
    const k_str_nul = IDBKey.stringRef(str_nul_bytes[0..]);
    const k_str_a = IDBKey.stringRef("a");
    const k_str_ab = IDBKey.stringRef("ab");
    const bin_a: [2]u8 = [0x00, 0x00];
    const bin_b: [2]u8 = [0x00, 0x01];
    const k_bin_a = IDBKey.binaryRef(bin_a[0..]);
    const k_bin_b = IDBKey.binaryRef(bin_b[0..]);

    // Array keys: [] < [1] < [1, 2] < ["a", "b"] < ["ab"] < [[1]] < [[1], 0] < [[1, 2]]
    const empty_elems: [0]IDBKey = [];
    const k_arr_empty = IDBKey.arrayRef(empty_elems[0..]) catch unreachable;

    const arr_1: [1]IDBKey = [IDBKey.number(1.0) catch unreachable];
    const k_arr_1 = IDBKey.arrayRef(arr_1[0..]) catch unreachable;

    const arr_1_2: [2]IDBKey = [IDBKey.number(1.0) catch unreachable, IDBKey.number(2.0) catch unreachable];
    const k_arr_1_2 = IDBKey.arrayRef(arr_1_2[0..]) catch unreachable;

    const arr_a_b: [2]IDBKey = [IDBKey.stringRef("a"), IDBKey.stringRef("b")];
    const k_arr_a_b = IDBKey.arrayRef(arr_a_b[0..]) catch unreachable;

    const arr_ab: [1]IDBKey = [IDBKey.stringRef("ab")];
    const k_arr_ab = IDBKey.arrayRef(arr_ab[0..]) catch unreachable;

    const nested_1: [1]IDBKey = [k_arr_1];
    const k_nested_1 = IDBKey.arrayRef(nested_1[0..]) catch unreachable;

    const nested_1_0: [2]IDBKey = [k_arr_1, IDBKey.number(0.0) catch unreachable];
    const k_nested_1_0 = IDBKey.arrayRef(nested_1_0[0..]) catch unreachable;

    const nested_1_2: [1]IDBKey = [k_arr_1_2];
    const k_nested_1_2 = IDBKey.arrayRef(nested_1_2[0..]) catch unreachable;

    const ordered: [16]IDBKey = [
        k_num,
        k_date,
        k_str_empty,
        k_str_nul,
        k_str_a,
        k_str_ab,
        k_bin_a,
        k_bin_b,
        k_arr_empty,
        k_arr_1,
        k_arr_1_2,
        k_arr_a_b,
        k_arr_ab,
        k_nested_1,
        k_nested_1_0,
        k_nested_1_2,
    ];

    // Check pairwise strict ordering for both IDBKey.compare and encodeOrdered BLOB memcmp + roundtrip
    let i: usize = 0;
    while (i + 1 < ordered.len) : (i += 1) {
        expect_eq(IDBKey.compare(ordered[i], ordered[i + 1]), -1);
        const enc_a = ordered[i].encodeOrdered(alloc) catch unreachable;
        defer alloc.free(enc_a);
        const enc_b = ordered[i + 1].encodeOrdered(alloc) catch unreachable;
        defer alloc.free(enc_b);
        expect_eq(compareBytes(enc_a, enc_b), -1);

        let decoded_k = IDBKey.decodeOrdered(alloc, enc_a) catch unreachable;
        defer decoded_k.deinit(alloc);
        expect_true(decoded_k.equals(ordered[i]));
    }

    // Insert in reverse order into SQLite-backed ObjectStore and verify getAll returns exact W3C order
    let db = IDBDatabase.openMemory(alloc, "arr_sort_db", 1) catch unreachable;
    defer db.close();
    let store = db.createObjectStore("kstore", ObjectStoreOptions { key_path: null, auto_increment: false }) catch unreachable;

    let rev_i: usize = ordered.len;
    while (rev_i > 0) {
        rev_i -= 1;
        let k = store.put(alloc, ordered[rev_i], "v") catch unreachable;
        k.deinit(alloc);
    }

    const all_recs = store.getAll(alloc, null, 0) catch unreachable;
    defer freeRecords(alloc, all_recs);
    expect_eq(all_recs.len, ordered.len);
    i = 0;
    while (i < ordered.len) : (i += 1) {
        expect_true(all_recs[i].key.equals(ordered[i]));
    }
});

// ============================================================================
// Test 4: Nested keyPath ("user.profile.id"), Compound keyPath (["dept", "rank"]), Compound Index & deleteIndex
// ============================================================================
test("indexeddb-deep: nested dotted keyPath, compound array keyPath, compound index, and deleteIndex", () => {
    const alloc = std.heap.page_allocator;
    let db = IDBDatabase.openMemory(alloc, "kp_db", 1) catch unreachable;
    defer db.close();

    // 1) Nested dotted keyPath "user.profile.id"
    let profiles = db.createObjectStore("profiles", ObjectStoreOptions { key_path: "user.profile.id", auto_increment: false }) catch unreachable;
    let pk_p1 = profiles.put(alloc, null, "{\"user\":{\"profile\":{\"id\":101,\"name\":\"Alice\"}}}") catch unreachable;
    defer pk_p1.deinit(alloc);
    expect_eq(pk_p1.num, 101.0);
    const got_p1 = profiles.get(alloc, IDBKey.number(101.0) catch unreachable) catch unreachable;
    expect_true(got_p1 != null);
    if (v := got_p1) alloc.free(v);

    // 2) Compound array keyPath ["dept", "rank"]
    const compound_paths: [2][]const u8 = ["dept", "rank"];
    let staff = db.createObjectStore("staff", ObjectStoreOptions { key_paths: compound_paths[0..], auto_increment: false }) catch unreachable;

    let ck1 = staff.put(alloc, null, "{\"dept\":\"eng\",\"rank\":2,\"name\":\"Bob\",\"loc\":\"us\"}") catch unreachable;
    defer ck1.deinit(alloc);
    expect_eq(ck1.kind, IDBKeyKind.Array);
    expect_eq(ck1.items.len, 2);
    expect_true(strEq(ck1.items[0].bytes, "eng"));
    expect_eq(ck1.items[1].num, 2.0);

    let ck2 = staff.put(alloc, null, "{\"dept\":\"eng\",\"rank\":1,\"name\":\"Alice\",\"loc\":\"eu\"}") catch unreachable;
    defer ck2.deinit(alloc);
    let ck3 = staff.put(alloc, null, "{\"dept\":\"ai\",\"rank\":5,\"name\":\"Carol\",\"loc\":\"us\"}") catch unreachable;
    defer ck3.deinit(alloc);

    // Sorted by ["dept", "rank"]: ["ai", 5], ["eng", 1], ["eng", 2]
    const sorted_staff = staff.getAll(alloc, null, 0) catch unreachable;
    defer freeRecords(alloc, sorted_staff);
    expect_eq(sorted_staff.len, 3);
    expect_true(strEq(sorted_staff[0].key.items[0].bytes, "ai"));
    expect_eq(sorted_staff[1].key.items[1].num, 1.0);
    expect_eq(sorted_staff[2].key.items[1].num, 2.0);

    // 3) Compound index on ["loc", "dept"]
    const idx_paths: [2][]const u8 = ["loc", "dept"];
    let idx_loc_dept = staff.createIndexCompound(alloc, "by_loc_dept", idx_paths[0..], IndexOptions { unique: false, multi_entry: false }) catch unreachable;

    const lookup_parts: [2]IDBKey = [IDBKey.stringRef("us"), IDBKey.stringRef("eng")];
    const lookup_key = IDBKey.arrayRef(lookup_parts[0..]) catch unreachable;
    const bob_val = idx_loc_dept.get(alloc, lookup_key) catch unreachable;
    expect_true(bob_val != null);
    if (bv := bob_val) {
        defer alloc.free(bv);
        expect_true(strEq(bv, "{\"dept\":\"eng\",\"rank\":2,\"name\":\"Bob\",\"loc\":\"us\"}"));
    }

    // 4) deleteIndex removes index cleanly
    staff.deleteIndex("by_loc_dept") catch unreachable;
    expect_true(isIndexErr(staff.index("by_loc_dept"), IDBError.NotFoundError));
});

// ============================================================================
// Test 5: Persistent autoIncrement key_gen Across Reopen & Advancement
// ============================================================================
test("indexeddb-deep: persistent autoIncrement key_gen across reopen and clear()", () => {
    const alloc = std.heap.page_allocator;
    const db_path = "/tmp/cp_test_idb_deep_keygen.sqlite";
    cleanupDbFiles(db_path);
    defer cleanupDbFiles(db_path);

    {
        let db = IDBDatabase.open(alloc, db_path, "gen_db", 1) catch unreachable;
        defer db.close();
        let s = db.createObjectStore("seq", ObjectStoreOptions { key_path: null, auto_increment: true }) catch unreachable;
        let k1 = s.add(alloc, null, "a") catch unreachable;
        defer k1.deinit(alloc);
        expect_eq(k1.num, 1.0);

        // Explicit key 50 advances persisted key_gen to 50
        let k50 = s.put(alloc, IDBKey.number(50.0) catch unreachable, "fifty") catch unreachable;
        defer k50.deinit(alloc);
        expect_eq(k50.num, 50.0);

        // clear() must NOT reset key_gen per W3C spec
        s.clear() catch unreachable;
    }

    // Reopen from disk and verify next generated key is 51!
    {
        let db = IDBDatabase.open(alloc, db_path, "gen_db", 1) catch unreachable;
        defer db.close();
        let tx = db.transaction(IDBTransactionMode.ReadWrite) catch unreachable;
        let s = tx.objectStore("seq") catch unreachable;
        let k51 = s.add(alloc, null, "after_reopen") catch unreachable;
        defer k51.deinit(alloc);
        expect_eq(k51.num, 51.0);
        tx.commit() catch unreachable;
    }
});

// ============================================================================
// Test 6: multiEntry: true Index (Array Expansion, Deduplication, Unique Guard, Backfill)
// ============================================================================
test("indexeddb-deep: multiEntry index expansion, deduplication, unique constraint, and backfill", () => {
    const alloc = std.heap.page_allocator;
    let db = IDBDatabase.openMemory(alloc, "multi_db", 1) catch unreachable;
    defer db.close();

    let articles = db.createObjectStore("articles", ObjectStoreOptions { key_path: "id", auto_increment: false }) catch unreachable;

    // Insert before creating index (tests multiEntry backfill + deduplication of duplicate "zig" + skipping null)
    let k1 = articles.put(alloc, null, "{\"id\":1,\"tags\":[\"cp\",\"zig\",\"zig\",null]}") catch unreachable;
    defer k1.deinit(alloc);
    let k2 = articles.put(alloc, null, "{\"id\":2,\"tags\":[\"zig\",\"sqlite\"]}") catch unreachable;
    defer k2.deinit(alloc);
    let k3 = articles.put(alloc, null, "{\"id\":3,\"tags\":\"solo\"}") catch unreachable;
    defer k3.deinit(alloc);

    let idx_tags = articles.createIndex(alloc, "by_tag", "tags", IndexOptions { unique: false, multi_entry: true }) catch unreachable;

    // "zig" matches id=1 and id=2 (deduplicated for id=1!)
    const zig_recs = idx_tags.getAll(alloc, IDBKeyRange.only(IDBKey.stringRef("zig")) catch unreachable, 0) catch unreachable;
    defer freeRecords(alloc, zig_recs);
    expect_eq(zig_recs.len, 2);
    expect_eq(zig_recs[0].primary_key.num, 1.0);
    expect_eq(zig_recs[1].primary_key.num, 2.0);

    // Scalar fallback "solo" matches id=3
    const solo_pk = idx_tags.getKey(alloc, IDBKey.stringRef("solo")) catch unreachable;
    expect_true(solo_pk != null);
    if (pk := solo_pk) {
        let mpk = pk;
        defer mpk.deinit(alloc);
        expect_eq(mpk.num, 3.0);
    }

    // Unique multiEntry index: duplicate within same record is deduplicated (OK), duplicate across records fails with ConstraintError
    let tokens = db.createObjectStore("tokens", ObjectStoreOptions { key_path: "id", auto_increment: false }) catch unreachable;
    * = tokens.createIndex(alloc, "by_tok", "toks", IndexOptions { unique: true, multi_entry: true }) catch unreachable;
    let tk1 = tokens.put(alloc, null, "{\"id\":1,\"toks\":[\"t1\",\"t1\",\"t2\"]}") catch unreachable;
    defer tk1.deinit(alloc);

    expect_true(isKeyErr(tokens.put(alloc, null, "{\"id\":2,\"toks\":[\"t2\",\"t3\"]}"), IDBError.ConstraintError));
    expect_eq(tokens.count(alloc, null) catch unreachable, 1);
});

// ============================================================================
// Test 7: Full IDBCursor (continuePrimaryKey, update with Index Sync & Unique Guard, delete)
// ============================================================================
test("indexeddb-deep: IDBCursor continuePrimaryKey, update with index sync/unique guard, and delete", () => {
    const alloc = std.heap.page_allocator;
    let db = IDBDatabase.openMemory(alloc, "cur_deep_db", 1) catch unreachable;
    defer db.close();

    let store = db.createObjectStore("docs", ObjectStoreOptions { key_path: "id", auto_increment: false }) catch unreachable;
    let idx_cat = store.createIndex(alloc, "by_cat", "cat", IndexOptions { unique: false, multi_entry: false }) catch unreachable;
    let idx_slug = store.createIndex(alloc, "by_slug", "slug", IndexOptions { unique: true, multi_entry: false }) catch unreachable;

    let k1 = store.put(alloc, null, "{\"id\":1,\"cat\":\"a\",\"slug\":\"s1\"}") catch unreachable;
    defer k1.deinit(alloc);
    let k2 = store.put(alloc, null, "{\"id\":2,\"cat\":\"b\",\"slug\":\"s2\"}") catch unreachable;
    defer k2.deinit(alloc);
    let k3 = store.put(alloc, null, "{\"id\":3,\"cat\":\"b\",\"slug\":\"s3\"}") catch unreachable;
    defer k3.deinit(alloc);
    let k4 = store.put(alloc, null, "{\"id\":4,\"cat\":\"b\",\"slug\":\"s4\"}") catch unreachable;
    defer k4.deinit(alloc);
    let k5 = store.put(alloc, null, "{\"id\":5,\"cat\":\"c\",\"slug\":\"s5\"}") catch unreachable;
    defer k5.deinit(alloc);

    // 1) continuePrimaryKey forward (Next): from ("a", 1) jump directly to ("b", 3)
    {
        let cur = idx_cat.openCursor(alloc, null, IDBCursorDirection.Next) catch unreachable;
        defer cur.deinit();
        expect_true(strEq(cur.key().?.bytes, "a"));
        expect_eq(cur.primaryKey().?.num, 1.0);

        const moved = cur.continuePrimaryKey(IDBKey.stringRef("b"), IDBKey.number(3.0) catch unreachable) catch unreachable;
        expect_true(moved);
        expect_true(strEq(cur.key().?.bytes, "b"));
        expect_eq(cur.primaryKey().?.num, 3.0);

        // Trying to continuePrimaryKey backwards or to same position must return DataError
        expect_true(isBoolErr(
            cur.continuePrimaryKey(IDBKey.stringRef("b"), IDBKey.number(3.0) catch unreachable),
            IDBError.DataError,
        ));
    }

    // 2) continuePrimaryKey reverse (Prev): from ("c", 5) jump directly to ("b", 3)
    {
        let cur = idx_cat.openCursor(alloc, null, IDBCursorDirection.Prev) catch unreachable;
        defer cur.deinit();
        expect_true(strEq(cur.key().?.bytes, "c"));
        expect_eq(cur.primaryKey().?.num, 5.0);

        const moved = cur.continuePrimaryKey(IDBKey.stringRef("b"), IDBKey.number(3.0) catch unreachable) catch unreachable;
        expect_true(moved);
        expect_true(strEq(cur.key().?.bytes, "b"));
        expect_eq(cur.primaryKey().?.num, 3.0);
    }

    // 3) cursor.update(): updates main table & indexes, rejects unique collision & keyPath mismatch
    {
        let cur = store.openCursor(alloc, null, IDBCursorDirection.Next) catch unreachable;
        defer cur.deinit();
        expect_eq(cur.key().?.num, 1.0);

        // Changing keyPath primary key (id: 1 -> 99) must fail with DataError
        expect_true(isKeyErr(cur.update("{\"id\":99,\"cat\":\"a\",\"slug\":\"s1\"}"), IDBError.DataError));

        // Colliding unique slug "s2" must fail with ConstraintError
        expect_true(isKeyErr(cur.update("{\"id\":1,\"cat\":\"a\",\"slug\":\"s2\"}"), IDBError.ConstraintError));

        // Valid update: slug "s1" -> "s1_new", cat "a" -> "z"
        let upd_k = cur.update("{\"id\":1,\"cat\":\"z\",\"slug\":\"s1_new\"}") catch unreachable;
        defer upd_k.deinit(alloc);
        expect_eq(upd_k.num, 1.0);

        // Verify old slug "s1" is gone and new slug "s1_new" points to id=1
        expect_true((idx_slug.get(alloc, IDBKey.stringRef("s1")) catch unreachable) == null);
        const new_slug_val = idx_slug.get(alloc, IDBKey.stringRef("s1_new")) catch unreachable;
        expect_true(new_slug_val != null);
        if (v := new_slug_val) alloc.free(v);

        // 4) advance(2) -> id=3, then cursor.delete() removes record & its index entries
        expect_true(cur.advance(2));
        expect_eq(cur.key().?.num, 3.0);
        cur.delete() catch unreachable;
    }

    // Verify id=3 is deleted from both main store and indexes
    expect_eq(store.count(alloc, null) catch unreachable, 4);
    expect_true((store.get(alloc, IDBKey.number(3.0) catch unreachable) catch unreachable) == null);
    expect_true((idx_slug.get(alloc, IDBKey.stringRef("s3")) catch unreachable) == null);
    expect_eq(idx_cat.count(alloc, IDBKeyRange.only(IDBKey.stringRef("b")) catch unreachable) catch unreachable, 2);
});
