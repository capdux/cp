// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-indexeddb | Synced: 2026-12-03
// Core W3C IndexedDB 3.0 error types, transaction states/modes, open statuses,
// cursor directions, and options.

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
    AbortError,
    DataCloneError,
    BlockedError,
    StorageError,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum IDBTransactionMode: u8 {
    ReadOnly = 0,
    ReadWrite = 1,
    VersionChange = 2,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum IDBTransactionState: u8 {
    Active = 0,
    Inactive = 1,
    Committing = 2,
    Finished = 3,
    Aborted = 4,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum IDBOpenStatus: u8 {
    Open = 0,
    Upgraded = 1,
    Blocked = 2,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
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

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ObjectStoreOptions {
    pub key_path: ([]const u8)? = null,
    pub key_paths: ([]const []const u8)? = null,
    pub auto_increment: bool = false,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct IndexOptions {
    pub unique: bool = false,
    pub multi_entry: bool = false,
}
