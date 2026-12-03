// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-indexeddb | Synced: 2026-12-03
// Core error types, transaction modes, cursor directions, and options for IndexedDB.

pub err IDBError {
    OutOfMemory,
    InvalidKey,
    InvalidKeyRange,
    ConstraintError,
    NotFoundError,
    ReadOnlyError,
    InvalidStateError,
    TransactionInactiveError,
    VersionError,
    DataError,
    StorageError,
}

pub enum IDBTransactionMode: u8 {
    ReadOnly = 0,
    ReadWrite = 1,
    VersionChange = 2,
}

pub enum IDBCursorDirection: u8 {
    Next = 0,
    NextUnique = 1,
    Prev = 2,
    PrevUnique = 3,

    pub fn isReverse(): bool {
        return _ == IDBCursorDirection.Prev || _ == IDBCursorDirection.PrevUnique;
    }

    pub fn isUnique(): bool {
        return _ == IDBCursorDirection.NextUnique || _ == IDBCursorDirection.PrevUnique;
    }
}

pub struct ObjectStoreOptions {
    pub key_path: ([]const u8)? = null,
    pub auto_increment: bool = false,
}

pub struct IndexOptions {
    pub unique: bool = false,
    pub multi_entry: bool = false,
}
