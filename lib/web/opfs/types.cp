// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-opfs | Synced: 2026-12-03
// Core WHATWG Origin Private File System (OPFS) types, options, modes, and errors.

import std from "std";

pub err OpfsError {
    OutOfMemory,
    InvalidName,
    NotFoundError,
    TypeMismatchError,
    DirectoryNotEmpty,
    InvalidModificationError,
    NoModificationAllowedError,
    InvalidStateError,
    QuotaExceededError,
    SecurityError,
    IoError,
    CorruptCatalog,
}

pub enum EntryKind: u8 {
    Directory = 1,
    File = 2,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum WritableMode: u8 {
    Siloed = 1,
    Exclusive = 2,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum SyncAccessMode: u8 {
    ReadWrite = 1,
    ReadOnly = 2,
    ReadWriteUnsafe = 3,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum LockMode: u8 {
    SiloedWriter = 1,
    SyncReadOnly = 2,
    SyncReadWriteUnsafe = 3,
    Exclusive = 4,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct GetHandleOptions {
    pub create: bool = false,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct RemoveOptions {
    pub recursive: bool = false,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct CreateWritableOptions {
    pub keep_existing_data: bool = false,
    pub mode: WritableMode = WritableMode.Siloed,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct CreateSyncAccessOptions {
    pub mode: SyncAccessMode = SyncAccessMode.ReadWrite,
}

pub struct DirectoryEntry {
    pub name: []u8 = "",
    pub kind: EntryKind = EntryKind.File,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) {
            unsafe {
                alloc.free(_.name);
            }
        }
        _.name = "";
    }
}

pub struct FileData {
    pub name: []u8 = "",
    pub size: u64 = 0,
    pub last_modified: i64 = 0,
    pub bytes: []u8 = "",

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe {
            if (_.name.len > 0) alloc.free(_.name);
            if (_.bytes.len > 0) alloc.free(_.bytes);
        }
        _.name = "";
        _.bytes = "";
    }
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct StorageEstimate {
    pub quota: u64 = 0,
    pub usage: u64 = 0,
    pub available: u64 = 0,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct RecoveryReport {
    pub cleaned_staging_files: usize = 0,
    pub cleaned_orphan_blobs: usize = 0,
    pub repaired_missing_entries: usize = 0,
    pub recalculated_bytes: u64 = 0,
}

pub fn freeEntries(alloc: std.mem.Allocator, entries: []DirectoryEntry) {
    let i: usize = 0;
    while (i < entries.len) : (i += 1) {
        if (entries[i].name.len > 0) {
            unsafe {
                alloc.free(entries[i].name);
            }
        }
    }
    if (entries.len > 0) {
        unsafe {
            alloc.free(entries);
        }
    }
}

pub fn freeStringSlice(alloc: std.mem.Allocator, items: [][]u8) {
    let i: usize = 0;
    while (i < items.len) : (i += 1) {
        if (items[i].len > 0) {
            unsafe {
                alloc.free(items[i]);
            }
        }
    }
    if (items.len > 0) {
        unsafe {
            alloc.free(items);
        }
    }
}
