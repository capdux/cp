import {
    IDBTransactionMode,
    IDBCursorDirection,
    IDBProxyKind,
    IDBDatabase,
    OpenDBCallbacks,
    keyRangeOnly,
    keyRangeBound,
    keyRangeIncludes,
    isReadMethod,
    isWriteMethod,
    isCursorAdvanceMethod,
    resolveShortcutMethod,
    wrap,
    unwrap,
    createFactory,
    openDB,
    deleteDB,
    closeDB,
    createObjectStore,
    deleteObjectStore,
    getStore,
    createIndex,
    beginTransaction,
    txSingleStoreName,
    txComplete,
    txAbort,
    txDone,
    openCursor,
    cursorCurrent,
    cursorAdvance,
    cursorContinue,
    dbGet,
    dbPut,
    dbAdd,
    dbDelete,
    dbClear,
    dbCount,
    dbGetFromIndex
} from "idb";
const std = @import("std");

let upgradeCalls: usize = 0;
let terminatedCalls: usize = 0;

fn onUpgradeV1(db: *IDBDatabase, oldVer: u64, newVer: u64) {
    * = oldVer;
    * = newVer;
    upgradeCalls += 1;
    const store = createObjectStore(db, "users", "id", false) catch return;
    createIndex(store, "by_email", "email", true) catch return;
}

fn onTerminated() {
    terminatedCalls += 1;
}

fn main(): !void {
    if (!isReadMethod("getAll") || isReadMethod("put")) return error.BadReadCheck;
    if (!isWriteMethod("put") || isWriteMethod("get")) return error.BadWriteCheck;
    if (!isCursorAdvanceMethod("continuePrimaryKey")) return error.BadCursorMethod;

    const r1 = resolveShortcutMethod("getFromIndex");
    if (!r1.valid || !r1.useIndex || r1.isWrite || !std.mem.eql(u8, r1.targetMethod, "get")) return error.BadShortcut1;
    const r2 = resolveShortcutMethod("put");
    if (!r2.valid || r2.useIndex || !r2.isWrite) return error.BadShortcut2;
    if (resolveShortcutMethod("putFromIndex").valid) return error.BadShortcut3;

    const w = wrap(.Database, 42);
    if (unwrap(w).? != 42) return error.BadWrap;
    if (unwrap(wrap(.Primitive, 7)) != null) return error.BadPrimitiveWrap;

    const kr = keyRangeBound("b", "d", false, true);
    if (keyRangeIncludes(kr, "a") || !keyRangeIncludes(kr, "b") || !keyRangeIncludes(kr, "c") || keyRangeIncludes(kr, "d")) {
        return error.BadKeyRange;
    }
    if (!keyRangeIncludes(keyRangeOnly("x"), "x")) return error.BadKeyRangeOnly;

    let factory = createFactory();
    const db = try openDB(&factory, "app-db", 1, OpenDBCallbacks { onUpgrade: onUpgradeV1 });
    if (upgradeCalls != 1 || db.version != 1) return error.BadUpgrade;

    * = try dbPut(db, "users", "u2", "Bob", "bob@example.com");
    * = try dbAdd(db, "users", "u1", "Alice", "alice@example.com");
    * = try dbPut(db, "users", "u3", "Carol", "carol@example.com");

    let dupFailed = false;
    * = dbAdd(db, "users", "u1", "Dup", "dup@example.com") catch { dupFailed = true; };
    if (!dupFailed) return error.ExpectedConstraintError;

    if (!std.mem.eql(u8, (try dbGet(db, "users", "u1")).?, "Alice")) return error.BadGet;
    if (!std.mem.eql(u8, (try dbGetFromIndex(db, "users", "carol@example.com")).?, "Carol")) return error.BadIndexGet;
    if ((try dbCount(db, "users", null)) != 3) return error.BadCount;
    if ((try dbCount(db, "users", keyRangeBound("u1", "u2", false, false))) != 2) return error.BadRangeCount;

    const store = getStore(db, "users").?;
    let cur = openCursor(store, null, .Next);
    if (!std.mem.eql(u8, cursorCurrent(cur, store).?.key, "u1")) return error.BadCur1;
    if (!cursorContinue(&cur, store, "u3")) return error.BadCurContinue;
    if (!std.mem.eql(u8, cursorCurrent(cur, store).?.key, "u3")) return error.BadCur3;
    if (cursorAdvance(&cur, 1)) return error.ExpectedCurEnd;

    let rev = openCursor(store, null, .Prev);
    if (!std.mem.eql(u8, cursorCurrent(rev, store).?.key, "u3")) return error.BadRev1;
    if (!cursorAdvance(&rev, 2)) return error.BadRevAdv;
    if (!std.mem.eql(u8, cursorCurrent(rev, store).?.key, "u1")) return error.BadRev3;

    const singleNames: [1]string = ["users"];
    let tx = try beginTransaction(&singleNames, .ReadWrite);
    if (!std.mem.eql(u8, txSingleStoreName(tx).?, "users")) return error.BadTxSingleStore;
    txComplete(&tx);
    try txDone(tx);

    let tx2 = try beginTransaction(&singleNames, .ReadOnly);
    txAbort(&tx2, "QuotaAbort");
    let abortFailed = false;
    txDone(tx2) catch { abortFailed = true; };
    if (!abortFailed) return error.ExpectedAbort;

    if (!(try dbDelete(db, "users", "u2"))) return error.BadDelete;
    if ((try dbCount(db, "users", null)) != 2) return error.BadCountAfterDelete;
    try dbClear(db, "users");
    if ((try dbCount(db, "users", null)) != 0) return error.BadCountAfterClear;

    if (!deleteObjectStore(db, "users")) return error.BadDeleteStore;
    closeDB(db, onTerminated);
    if (terminatedCalls != 1 || !db.closed) return error.BadClose;
    if (!deleteDB(&factory, "app-db", null)) return error.BadDeleteDB;
}
