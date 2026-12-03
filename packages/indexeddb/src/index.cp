// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-indexeddb | Synced: 2026-12-03
// Public entrypoint for @cap/indexeddb (Pure-CP W3C IndexedDB 3.0 engine over cap:sqlite).

export {
    IDBError,
    IDBTransactionMode,
    IDBTransactionState,
    IDBOpenStatus,
    IDBCursorDirection,
    ObjectStoreOptions,
    IndexOptions,
} from "./types.cp";

export {
    KEY_TAG_ARRAY_END,
    KEY_TAG_NUMBER,
    KEY_TAG_DATE,
    KEY_TAG_STRING,
    KEY_TAG_BINARY,
    KEY_TAG_ARRAY,
    IDBKeyKind,
    IDBKey,
    IDBRecord,
    compareBytes,
    freeRecords,
    freeKeys,
    isCompoundKeyPath,
    serializeKeyPaths,
    extractKeyFromJson,
    extractMultiEntryKeysFromJson,
    isUncloneablePayload,
} from "./key.cp";

export { IDBKeyRange } from "./range.cp";
export { IDBCursor } from "./cursor.cp";
export { IDBIndex } from "./index_store.cp";
export { IDBObjectStore } from "./store.cp";
export { IDBTransaction } from "./transaction.cp";
export { IDBDatabase, IDBOpenResult, UpgradeCallback } from "./database.cp";
