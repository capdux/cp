// Type definitions for CP

export enum IDBTransactionMode {
    ReadOnly,
    ReadWrite,
    VersionChange
}

export enum IDBCursorDirection {
    Next,
    NextUnique,
    Prev,
    PrevUnique
}

export enum IDBProxyKind {
    Index,
    ObjectStore,
    Cursor,
    Database,
    Transaction,
    Request,
    Primitive
}

export class IDBKeyRange {
    lower: string?,
    upper: string?,
    lowerOpen: bool,
    upperOpen: bool,
}

export fn keyRangeOnly(value: string): IDBKeyRange;
export fn keyRangeLowerBound(lower: string, open: bool): IDBKeyRange;
export fn keyRangeUpperBound(upper: string, open: bool): IDBKeyRange;
export fn keyRangeBound(lower: string, upper: string, lowerOpen: bool, upperOpen: bool): IDBKeyRange;
export fn keyRangeIncludes(range: IDBKeyRange, key: string): bool;
export class IDBEntry {
    key: string,
    value: string,
    indexKey: string,
    occupied: bool,
}

export class IDBIndexDef {
    name: string,
    keyPath: string,
    unique: bool,
    active: bool,
}

export class IDBObjectStore {
    name: string,
    keyPath: string?,
    autoIncrement: bool,
    active: bool,
    entries: [MAX_ENTRIES]IDBEntry,
    countVal: usize,
    indexes: [MAX_INDEXES]IDBIndexDef,
    indexCount: usize,
}

export class IDBCursor {
    entryOrder: [MAX_ENTRIES]usize,
    len: usize,
    pos: usize,
    direction: IDBCursorDirection,
    done: bool,
}

export class IDBTransaction {
    mode: IDBTransactionMode,
    storeNames: [MAX_STORES]string,
    storeCount: usize,
    completed: bool,
    aborted: bool,
    errorName: string?,
}

export class IDBDatabase {
    name: string,
    version: u64,
    closed: bool,
    active: bool,
    stores: [MAX_STORES]IDBObjectStore,
    storeCount: usize,
}

export class IDBWrapped {
    kind: IDBProxyKind,
    rawId: usize,
    isWrapped: bool,
}

export class OpenDBCallbacks {
    onUpgrade: (&(&mut IDBDatabase, u64, u64) => void)?,
    onBlocked: (&(u64, u64) => void)?,
    onBlocking: (&(u64, u64) => void)?,
    onTerminated: (&() => void)?,
}

export class IDBFactory {
    dbs: [MAX_DBS]IDBDatabase,
    dbCount: usize,
}

export class ShortcutResolution {
    valid: bool,
    targetMethod: string,
    useIndex: bool,
    isWrite: bool,
}

export fn isReadMethod(name: string): bool;
export fn isWriteMethod(name: string): bool;
export fn isCursorAdvanceMethod(name: string): bool;
export fn resolveShortcutMethod(prop: string): ShortcutResolution;
export fn wrap(kind: IDBProxyKind, rawId: usize): IDBWrapped;
export fn unwrap(wrapped: IDBWrapped): usize?;
export fn createFactory(): IDBFactory;
export fn openDB(factory: &mut IDBFactory, name: string, version: u64, callbacks: OpenDBCallbacks): !&mut IDBDatabase;
export fn deleteDB(factory: &mut IDBFactory, name: string, onBlocked: (&(u64) => void)?): bool;
export fn closeDB(db: &mut IDBDatabase, onTerminated: (&() => void)?);
export fn createObjectStore(db: &mut IDBDatabase, name: string, keyPath: string?, autoIncrement: bool): !&mut IDBObjectStore;
export fn deleteObjectStore(db: &mut IDBDatabase, name: string): bool;
export fn getStore(db: &mut IDBDatabase, name: string): (&mut IDBObjectStore)?;
export fn createIndex(store: &mut IDBObjectStore, name: string, keyPath: string, unique: bool): !void;
export fn beginTransaction(storeNames: &[]string, mode: IDBTransactionMode): !IDBTransaction;
export fn txSingleStoreName(tx: IDBTransaction): string?;
export fn txComplete(tx: &mut IDBTransaction);
export fn txAbort(tx: &mut IDBTransaction, reason: string?);
export fn txDone(tx: IDBTransaction): !void;
export fn storePut(store: &mut IDBObjectStore, key: string, value: string, indexKey: string): !string;
export fn storeAdd(store: &mut IDBObjectStore, key: string, value: string, indexKey: string): !string;
export fn storeGet(store: &IDBObjectStore, key: string): string?;
export fn storeGetFromIndex(store: &IDBObjectStore, indexKey: string): string?;
export fn storeDelete(store: &mut IDBObjectStore, key: string): bool;
export fn storeClear(store: &mut IDBObjectStore);
export fn storeCount(store: &IDBObjectStore, range: IDBKeyRange?): usize;
export fn openCursor(store: &IDBObjectStore, range: IDBKeyRange?, direction: IDBCursorDirection): IDBCursor;
export fn cursorCurrent(cur: IDBCursor, store: &IDBObjectStore): IDBEntry?;
export fn cursorAdvance(cur: &mut IDBCursor, count: usize): bool;
export fn cursorContinue(cur: &mut IDBCursor, store: &IDBObjectStore, targetKey: string?): bool;
export fn dbGet(db: &mut IDBDatabase, storeName: string, key: string): !string?;
export fn dbPut(db: &mut IDBDatabase, storeName: string, key: string, value: string, indexKey: string): !string;
export fn dbAdd(db: &mut IDBDatabase, storeName: string, key: string, value: string, indexKey: string): !string;
export fn dbDelete(db: &mut IDBDatabase, storeName: string, key: string): !bool;
export fn dbClear(db: &mut IDBDatabase, storeName: string): !void;
export fn dbCount(db: &mut IDBDatabase, storeName: string, range: IDBKeyRange?): !usize;
export fn dbGetFromIndex(db: &mut IDBDatabase, storeName: string, indexKey: string): !string?;
