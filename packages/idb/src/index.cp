// Source: npm/idb@8.0.4 (https://github.com/jakearchibald/idb, ISC) | Upstream LOC: 300 -> CP LOC: 343 (114.3%)
const std = @import("std");

pub const MAX_STORES: usize = 16;
pub const MAX_ENTRIES: usize = 128;
pub const MAX_INDEXES: usize = 8;
pub const MAX_DBS: usize = 16;

pub enum IDBTransactionMode: u8 { ReadOnly, ReadWrite, VersionChange }
pub enum IDBCursorDirection: u8 { Next, NextUnique, Prev, PrevUnique }
pub enum IDBProxyKind: u8 { Index, ObjectStore, Cursor, Database, Transaction, Request, Primitive }

pub struct IDBKeyRange { lower: string? = null, upper: string? = null, lowerOpen: bool = false, upperOpen: bool = false }
pub fn keyRangeOnly(value: string): IDBKeyRange { return IDBKeyRange { lower: value, upper: value }; }
pub fn keyRangeLowerBound(lower: string, open: bool): IDBKeyRange { return IDBKeyRange { lower: lower, lowerOpen: open }; }
pub fn keyRangeUpperBound(upper: string, open: bool): IDBKeyRange { return IDBKeyRange { upper: upper, upperOpen: open }; }
pub fn keyRangeBound(lower: string, upper: string, lowerOpen: bool, upperOpen: bool): IDBKeyRange {
    return IDBKeyRange { lower: lower, upper: upper, lowerOpen: lowerOpen, upperOpen: upperOpen };
}

pub fn keyRangeIncludes(range: IDBKeyRange, key: string): bool {
    if (lo := range.lower) {
        const cmp = std.mem.order(u8, key, lo);
        if (cmp == .lt || (range.lowerOpen && cmp == .eq)) return false;
    }
    if (hi := range.upper) {
        const cmp = std.mem.order(u8, key, hi);
        if (cmp == .gt || (range.upperOpen && cmp == .eq)) return false;
    }
    return true;
}

pub struct IDBEntry { key: string = "", value: string = "", indexKey: string = "", occupied: bool = false }
pub struct IDBIndexDef { name: string = "", keyPath: string = "", unique: bool = false, active: bool = false }

pub struct IDBObjectStore {
    name: string = "",
    keyPath: string? = null,
    autoIncrement: bool = false,
    active: bool = false,
    entries: [MAX_ENTRIES]IDBEntry = [IDBEntry {}; MAX_ENTRIES],
    countVal: usize = 0,
    indexes: [MAX_INDEXES]IDBIndexDef = [IDBIndexDef {}; MAX_INDEXES],
    indexCount: usize = 0,
}

pub struct IDBCursor {
    entryOrder: [MAX_ENTRIES]usize = [0; MAX_ENTRIES],
    len: usize = 0,
    pos: usize = 0,
    direction: IDBCursorDirection = .Next,
    done: bool = true,
}

pub struct IDBTransaction {
    mode: IDBTransactionMode = .ReadOnly,
    storeNames: [MAX_STORES]string = [""; MAX_STORES],
    storeCount: usize = 0,
    completed: bool = false,
    aborted: bool = false,
    errorName: string? = null,
}

pub struct IDBDatabase {
    name: string = "",
    version: u64 = 1,
    closed: bool = false,
    active: bool = false,
    stores: [MAX_STORES]IDBObjectStore = [IDBObjectStore {}; MAX_STORES],
    storeCount: usize = 0,
}

pub struct IDBWrapped { kind: IDBProxyKind = .Primitive, rawId: usize = 0, isWrapped: bool = false }

pub struct OpenDBCallbacks {
    onUpgrade: (*const fn (db: *IDBDatabase, oldVersion: u64, newVersion: u64) void)? = null,
    onBlocked: (*const fn (currentVersion: u64, blockedVersion: u64) void)? = null,
    onBlocking: (*const fn (currentVersion: u64, blockedVersion: u64) void)? = null,
    onTerminated: (*const fn () void)? = null,
}

pub struct IDBFactory {
    dbs: [MAX_DBS]IDBDatabase = [IDBDatabase {}; MAX_DBS],
    dbCount: usize = 0,
}

pub struct ShortcutResolution { valid: bool = false, targetMethod: string = "", useIndex: bool = false, isWrite: bool = false }

pub fn isReadMethod(name: string): bool {
    return std.mem.eql(u8, name, "get") || std.mem.eql(u8, name, "getKey") ||
        std.mem.eql(u8, name, "getAll") || std.mem.eql(u8, name, "getAllKeys") || std.mem.eql(u8, name, "count");
}

pub fn isWriteMethod(name: string): bool {
    return std.mem.eql(u8, name, "put") || std.mem.eql(u8, name, "add") ||
        std.mem.eql(u8, name, "delete") || std.mem.eql(u8, name, "clear");
}

pub fn isCursorAdvanceMethod(name: string): bool {
    return std.mem.eql(u8, name, "advance") || std.mem.eql(u8, name, "continue") || std.mem.eql(u8, name, "continuePrimaryKey");
}

pub fn resolveShortcutMethod(prop: string): ShortcutResolution {
    const suffix = "FromIndex";
    let useIndex = false;
    let base = prop;
    if (prop.len > suffix.len && std.mem.endsWith(u8, prop, suffix)) {
        useIndex = true;
        base = prop[0 .. prop.len - suffix.len];
    }
    const write = isWriteMethod(base);
    const read = isReadMethod(base);
    if ((useIndex && write) || (!read && !write)) return ShortcutResolution {};
    return ShortcutResolution { valid: true, targetMethod: base, useIndex: useIndex, isWrite: write };
}

pub fn wrap(kind: IDBProxyKind, rawId: usize): IDBWrapped {
    return IDBWrapped { kind: kind, rawId: rawId, isWrapped: kind != .Primitive };
}

pub fn unwrap(wrapped: IDBWrapped): usize? { return if (wrapped.isWrapped) wrapped.rawId else null; }
pub fn createFactory(): IDBFactory { return IDBFactory {}; }

pub fn openDB(factory: *IDBFactory, name: string, version: u64, callbacks: OpenDBCallbacks): !*IDBDatabase {
    let i: usize = 0;
    while (i < factory.dbCount) : (i += 1) {
        if (factory.dbs[i].active && std.mem.eql(u8, factory.dbs[i].name, name)) {
            let db = &factory.dbs[i];
            const oldVer = db.version;
            if (version > 0 && version < oldVer) return error.VersionError;
            db.closed = false;
            if (version > oldVer) {
                if (cb := callbacks.onBlocking) cb(oldVer, version);
                db.version = version;
                if (up := callbacks.onUpgrade) up(db, oldVer, version);
            }
            return db;
        }
    }
    if (factory.dbCount >= MAX_DBS) return error.QuotaExceededError;
    const idx = factory.dbCount;
    factory.dbCount += 1;
    const targetVer = if (version == 0) 1 else version;
    factory.dbs[idx] = IDBDatabase { name: name, version: targetVer, active: true };
    if (up := callbacks.onUpgrade) up(&factory.dbs[idx], 0, targetVer);
    return &factory.dbs[idx];
}

pub fn deleteDB(factory: *IDBFactory, name: string, onBlocked: (*const fn (oldVersion: u64) void)?): bool {
    let i: usize = 0;
    while (i < factory.dbCount) : (i += 1) {
        if (factory.dbs[i].active && std.mem.eql(u8, factory.dbs[i].name, name)) {
            if (!factory.dbs[i].closed) { if (cb := onBlocked) cb(factory.dbs[i].version); }
            factory.dbs[i].active = false;
            factory.dbs[i].closed = true;
            return true;
        }
    }
    return false;
}
pub fn closeDB(db: *IDBDatabase, onTerminated: (*const fn () void)?) { db.closed = true; if (cb := onTerminated) cb(); }

pub fn createObjectStore(db: *IDBDatabase, name: string, keyPath: string?, autoIncrement: bool): !*IDBObjectStore {
    let i: usize = 0;
    while (i < db.storeCount) : (i += 1) {
        if (db.stores[i].active && std.mem.eql(u8, db.stores[i].name, name)) return error.ConstraintError;
    }
    if (db.storeCount >= MAX_STORES) return error.QuotaExceededError;
    const idx = db.storeCount;
    db.storeCount += 1;
    db.stores[idx] = IDBObjectStore { name: name, keyPath: keyPath, autoIncrement: autoIncrement, active: true };
    return &db.stores[idx];
}

pub fn deleteObjectStore(db: *IDBDatabase, name: string): bool {
    let i: usize = 0;
    while (i < db.storeCount) : (i += 1) {
        if (db.stores[i].active && std.mem.eql(u8, db.stores[i].name, name)) { db.stores[i].active = false; return true; }
    }
    return false;
}
pub fn getStore(db: *IDBDatabase, name: string): (*IDBObjectStore)? {
    let i: usize = 0;
    while (i < db.storeCount) : (i += 1) {
        if (db.stores[i].active && std.mem.eql(u8, db.stores[i].name, name)) return &db.stores[i];
    }
    return null;
}

pub fn createIndex(store: *IDBObjectStore, name: string, keyPath: string, unique: bool): !void {
    if (store.indexCount >= MAX_INDEXES) return error.QuotaExceededError;
    let i: usize = 0;
    while (i < store.indexCount) : (i += 1) {
        if (store.indexes[i].active && std.mem.eql(u8, store.indexes[i].name, name)) return error.ConstraintError;
    }
    store.indexes[store.indexCount] = IDBIndexDef { name: name, keyPath: keyPath, unique: unique, active: true };
    store.indexCount += 1;
}

pub fn beginTransaction(storeNames: []const string, mode: IDBTransactionMode): !IDBTransaction {
    if (storeNames.len == 0 || storeNames.len > MAX_STORES) return error.InvalidAccessError;
    let tx = IDBTransaction { mode: mode, storeCount: storeNames.len };
    let i: usize = 0;
    while (i < storeNames.len) : (i += 1) { tx.storeNames[i] = storeNames[i]; }
    return tx;
}

pub fn txSingleStoreName(tx: IDBTransaction): string? { return if (tx.storeCount == 1) tx.storeNames[0] else null; }
pub fn txComplete(tx: *IDBTransaction) { if (!tx.aborted) tx.completed = true; }
pub fn txAbort(tx: *IDBTransaction, reason: string?) { tx.aborted = true; tx.completed = false; tx.errorName = reason orelse "AbortError"; }
pub fn txDone(tx: IDBTransaction): !void {
    if (tx.aborted) return error.AbortError;
    if (!tx.completed) return error.TransactionInactiveError;
}

pub fn storePut(store: *IDBObjectStore, key: string, value: string, indexKey: string): !string {
    let i: usize = 0;
    while (i < MAX_ENTRIES) : (i += 1) {
        if (store.entries[i].occupied && std.mem.eql(u8, store.entries[i].key, key)) {
            store.entries[i].value = value;
            store.entries[i].indexKey = indexKey;
            return key;
        }
    }
    i = 0;
    while (i < MAX_ENTRIES) : (i += 1) {
        if (!store.entries[i].occupied) {
            store.entries[i] = IDBEntry { key: key, value: value, indexKey: indexKey, occupied: true };
            store.countVal += 1;
            return key;
        }
    }
    return error.QuotaExceededError;
}

pub fn storeAdd(store: *IDBObjectStore, key: string, value: string, indexKey: string): !string {
    let i: usize = 0;
    while (i < MAX_ENTRIES) : (i += 1) { if (store.entries[i].occupied && std.mem.eql(u8, store.entries[i].key, key)) return error.ConstraintError; }
    return storePut(store, key, value, indexKey);
}
pub fn storeGet(store: *const IDBObjectStore, key: string): string? {
    let i: usize = 0;
    while (i < MAX_ENTRIES) : (i += 1) { if (store.entries[i].occupied && std.mem.eql(u8, store.entries[i].key, key)) return store.entries[i].value; }
    return null;
}
pub fn storeGetFromIndex(store: *const IDBObjectStore, indexKey: string): string? {
    let i: usize = 0;
    while (i < MAX_ENTRIES) : (i += 1) { if (store.entries[i].occupied && std.mem.eql(u8, store.entries[i].indexKey, indexKey)) return store.entries[i].value; }
    return null;
}
pub fn storeDelete(store: *IDBObjectStore, key: string): bool {
    let i: usize = 0;
    while (i < MAX_ENTRIES) : (i += 1) {
        if (store.entries[i].occupied && std.mem.eql(u8, store.entries[i].key, key)) { store.entries[i].occupied = false; store.countVal -= 1; return true; }
    }
    return false;
}
pub fn storeClear(store: *IDBObjectStore) {
    let i: usize = 0;
    while (i < MAX_ENTRIES) : (i += 1) { store.entries[i].occupied = false; }
    store.countVal = 0;
}

pub fn storeCount(store: *const IDBObjectStore, range: IDBKeyRange?): usize {
    if (range == null) return store.countVal;
    const r = range.?;
    let total: usize = 0;
    let i: usize = 0;
    while (i < MAX_ENTRIES) : (i += 1) {
        if (store.entries[i].occupied && keyRangeIncludes(r, store.entries[i].key)) total += 1;
    }
    return total;
}

pub fn openCursor(store: *const IDBObjectStore, range: IDBKeyRange?, direction: IDBCursorDirection): IDBCursor {
    let cur = IDBCursor { direction: direction };
    let i: usize = 0;
    while (i < MAX_ENTRIES) : (i += 1) {
        if (store.entries[i].occupied && (range == null || keyRangeIncludes(range.?, store.entries[i].key))) {
            cur.entryOrder[cur.len] = i;
            cur.len += 1;
        }
    }
    let a: usize = 1;
    while (a < cur.len) : (a += 1) {
        const idx = cur.entryOrder[a];
        let b = a;
        while (b > 0 && std.mem.order(u8, store.entries[cur.entryOrder[b - 1]].key, store.entries[idx].key) == .gt) {
            cur.entryOrder[b] = cur.entryOrder[b - 1];
            b -= 1;
        }
        cur.entryOrder[b] = idx;
    }
    if (direction == .Prev || direction == .PrevUnique) {
        let l: usize = 0;
        let r: usize = cur.len;
        while (l + 1 < r) {
            r -= 1;
            const tmp = cur.entryOrder[l];
            cur.entryOrder[l] = cur.entryOrder[r];
            cur.entryOrder[r] = tmp;
            l += 1;
        }
    }
    cur.done = cur.len == 0;
    return cur;
}

pub fn cursorCurrent(cur: IDBCursor, store: *const IDBObjectStore): IDBEntry? {
    return if (cur.done || cur.pos >= cur.len) null else store.entries[cur.entryOrder[cur.pos]];
}

pub fn cursorAdvance(cur: *IDBCursor, count: usize): bool {
    if (cur.done || count == 0) return false;
    if (cur.pos + count >= cur.len) { cur.pos = cur.len; cur.done = true; return false; }
    cur.pos += count;
    return true;
}

pub fn cursorContinue(cur: *IDBCursor, store: *const IDBObjectStore, targetKey: string?): bool {
    if (cur.done) return false;
    if (targetKey == null) return cursorAdvance(cur, 1);
    const tk = targetKey.?;
    let nextPos = cur.pos + 1;
    while (nextPos < cur.len) : (nextPos += 1) {
        const cmp = std.mem.order(u8, store.entries[cur.entryOrder[nextPos]].key, tk);
        if (if (cur.direction == .Prev || cur.direction == .PrevUnique) (cmp != .gt) else (cmp != .lt)) {
            cur.pos = nextPos;
            return true;
        }
    }
    cur.pos = cur.len;
    cur.done = true;
    return false;
}

pub fn dbGet(db: *IDBDatabase, storeName: string, key: string): !string? { return storeGet(getStore(db, storeName) orelse return error.NotFoundError, key); }
pub fn dbPut(db: *IDBDatabase, storeName: string, key: string, value: string, indexKey: string): !string { return storePut(getStore(db, storeName) orelse return error.NotFoundError, key, value, indexKey); }
pub fn dbAdd(db: *IDBDatabase, storeName: string, key: string, value: string, indexKey: string): !string { return storeAdd(getStore(db, storeName) orelse return error.NotFoundError, key, value, indexKey); }
pub fn dbDelete(db: *IDBDatabase, storeName: string, key: string): !bool { return storeDelete(getStore(db, storeName) orelse return error.NotFoundError, key); }
pub fn dbClear(db: *IDBDatabase, storeName: string): !void { storeClear(getStore(db, storeName) orelse return error.NotFoundError); }
pub fn dbCount(db: *IDBDatabase, storeName: string, range: IDBKeyRange?): !usize { return storeCount(getStore(db, storeName) orelse return error.NotFoundError, range); }
pub fn dbGetFromIndex(db: *IDBDatabase, storeName: string, indexKey: string): !string? { return storeGetFromIndex(getStore(db, storeName) orelse return error.NotFoundError, indexKey); }
