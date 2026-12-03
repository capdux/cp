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
    OpfsStorage,
    FileSystemDirectoryHandle,
    FileSystemFileHandle,
    FileSystemWritableFileStream,
    FileSystemSyncAccessHandle,
} from "./store.cp";
