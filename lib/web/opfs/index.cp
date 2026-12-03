// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-opfs | Synced: 2026-12-03
// Public entrypoint for @cap/opfs (WHATWG Origin Private File System).

export {
    OpfsError,
    EntryKind,
    WritableMode,
    SyncAccessMode,
    LockMode,
    GetHandleOptions,
    RemoveOptions,
    CreateWritableOptions,
    CreateSyncAccessOptions,
    DirectoryEntry,
    FileData,
    StorageEstimate,
    RecoveryReport,
    freeEntries,
    freeStringSlice,
} from "./types.cp";

export {
    MAX_NAME_LEN,
    validateName,
    sanitizeOriginKey,
    OpfsPath,
} from "./path.cp";

export {
    pathsOverlap,
    modesConflict,
    LockTable,
} from "./locks.cp";

export {
    ROOT_ENTRY_ID,
    CATALOG_MAGIC,
    CATALOG_VERSION,
    CATALOG_FILE_NAME,
    CATALOG_TMP_NAME,
    CatalogEntry,
    CreatedEntry,
    MoveOutcome,
    Catalog,
    formatBackingPath,
    parseBackingFileName,
} from "./catalog.cp";

export {
    StagingFile,
    recoverOrigin,
} from "./staging.cp";

export {
    SyncBacking,
} from "./sync_backing.cp";

export {
    OpfsStorage,
    FileSystemDirectoryHandle,
    FileSystemFileHandle,
    FileSystemWritableFileStream,
    FileSystemSyncAccessHandle,
} from "./store.cp";
