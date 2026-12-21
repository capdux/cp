// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-opfs/src/store.rs | Synced: 2026-12-03
// Complete WHATWG Origin Private File System (OPFS) implementation with durable catalog persistence,
// crash recovery, tracked staging files, atomic move/rename, and cross-handle exclusive locking:
//   - Origin-isolated sandbox root with strict traversal defense
//   - Durable catalog.meta (atomic .catalog.tmp -> rename) + blobs/ backing store
//   - Startup recoverOrigin(): cleans .staging/ & stray .tmp, reconciles blobs, recalculates quota
//   - FileSystemDirectoryHandle (getFileHandle, getDirectoryHandle, removeEntry, resolve, entries/keys/values)
//   - FileSystemFileHandle (getFile, move, moveTo, createWritable, createSyncAccessHandle)
//   - FileSystemWritableFileStream (tracked .staging/<uuid>.tmp, atomic commit on close, abort)
//   - FileSystemSyncAccessHandle (SyncBacking direct I/O, exclusive/shared locking across handles)
//   - StorageQuota & accurate usage tracking

import std from "std";
import { OwnedBytes } from "cap:col";
import { mkdir, exists, remove, readFileSync, writeFileSync } from "cap:fs";
import {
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
} from "./types.cp";
import { validateName, sanitizeOriginKey, OpfsPath } from "./path.cp";
import { LockTable } from "./locks.cp";
import { Catalog, nowMs, formatBackingPath } from "./catalog.cp";
import { StagingFile, recoverOrigin } from "./staging.cp";
import { SyncBacking } from "./sync_backing.cp";

fn joinPath2(alloc: std.mem.Allocator, a: []const u8, b: []const u8): []u8! {
    let out = OwnedBytes.init(alloc);
    out.reserve(a.len + 1 + b.len) catch return OpfsError.OutOfMemory;
    out.appendSlice(a) catch return OpfsError.OutOfMemory;
    out.appendByte('/') catch return OpfsError.OutOfMemory;
    out.appendSlice(b) catch return OpfsError.OutOfMemory;
    return out.toOwnedSlice() catch return OpfsError.OutOfMemory;
}

fn deleteBackingBlobBestEffort(alloc: std.mem.Allocator, blobs_root: []const u8, backing_id: u64) {
    if (backing_id == 0) return;
    const path = formatBackingPath(alloc, blobs_root, backing_id) catch return;
    defer {
        unsafe {
            alloc.free(path);
        }
    }
    if (exists(path)) {
        remove(path);
    }
}

/// Per-origin sandboxed OPFS storage backend with persistent catalog, crash recovery,
/// quota enforcement, and hierarchical cross-handle lock table.
pub struct OpfsStorage {
    pub alloc: std.mem.Allocator,
    pub origin: []u8,
    pub origin_key: []u8,
    pub origin_root: []u8,
    pub data_root: []u8,
    pub blobs_root: []u8,
    pub staging_root: []u8,
    pub quota: u64 = 0,
    pub usage: u64 = 0,
    pub catalog: Catalog,
    pub locks: LockTable,
    pub last_recovery: RecoveryReport = RecoveryReport {},
    staging_seq: u64 = 1,

    pub static fn init(
        alloc: std.mem.Allocator,
        base_dir: []const u8,
        origin: []const u8,
        quota_bytes: u64,
    ): OpfsStorage! {
        if (base_dir.len == 0 || base_dir[0] != '/') {
            return OpfsError.SecurityError;
        }
        const origin_key = sanitizeOriginKey(alloc, origin)?;
        errdefer {
            unsafe {
                alloc.free(origin_key);
            }
        }
        const origin_dup = unsafe { alloc.dupe(u8, origin) } catch return OpfsError.OutOfMemory;
        errdefer {
            unsafe {
                alloc.free(origin_dup);
            }
        }

        const origin_root = joinPath2(alloc, base_dir, origin_key)?;
        errdefer {
            unsafe {
                alloc.free(origin_root);
            }
        }
        const blobs_root = joinPath2(alloc, origin_root, "blobs")?;
        errdefer {
            unsafe {
                alloc.free(blobs_root);
            }
        }
        const data_root = unsafe { alloc.dupe(u8, blobs_root) } catch return OpfsError.OutOfMemory;
        errdefer {
            unsafe {
                alloc.free(data_root);
            }
        }
        const staging_root = joinPath2(alloc, origin_root, ".staging")?;
        errdefer {
            unsafe {
                alloc.free(staging_root);
            }
        }

        if (!exists(blobs_root)) {
            mkdir(blobs_root);
        }
        if (!exists(staging_root)) {
            mkdir(staging_root);
        }

        let catalog: Catalog = undefined;
        const loaded = Catalog.loadFromDisk(alloc, origin_root)?;
        if (cat_val := loaded) {
            catalog = cat_val;
        } else {
            catalog = Catalog.init(alloc, nowMs())?;
            catalog.saveAtomic(origin_root) catch |e| {
                catalog.deinit();
                return e;
            };
        }
        errdefer catalog.deinit();

        const report = recoverOrigin(alloc, origin_root, blobs_root, staging_root, &catalog)?;

        return OpfsStorage {
            alloc: alloc,
            origin: origin_dup,
            origin_key: origin_key,
            origin_root: origin_root,
            data_root: data_root,
            blobs_root: blobs_root,
            staging_root: staging_root,
            quota: quota_bytes,
            usage: report.recalculated_bytes,
            catalog: catalog,
            locks: LockTable.init(alloc),
            last_recovery: report,
            staging_seq: 1,
        };
    }

    pub fn deinit(*_) {
        _.locks.deinit();
        _.catalog.deinit();
        unsafe {
            _.alloc.free(_.origin);
            _.alloc.free(_.origin_key);
            _.alloc.free(_.origin_root);
            _.alloc.free(_.data_root);
            _.alloc.free(_.blobs_root);
            _.alloc.free(_.staging_root);
        }
    }

    /// Explicitly run origin crash recovery and return the resulting RecoveryReport.
    pub fn recover(*_): RecoveryReport! {
        const report = recoverOrigin(_.alloc, _.origin_root, _.blobs_root, _.staging_root, &_.catalog)?;
        _.usage = report.recalculated_bytes;
        _.last_recovery = report;
        return report;
    }

    pub fn persistCatalog(*_): void! {
        _.catalog.saveAtomic(_.origin_root)?;
    }

    pub fn estimate(): StorageEstimate {
        const avail: u64 = if (_.usage >= _.quota) 0 else _.quota - _.usage;
        return StorageEstimate {
            quota: _.quota,
            usage: _.usage,
            available: avail,
        };
    }

    pub fn checkQuotaDelta(old_size: u64, new_size: u64): void! {
        if (new_size <= old_size) return;
        const delta = new_size - old_size;
        if (_.usage > _.quota || delta > _.quota - _.usage) {
            return OpfsError.QuotaExceededError;
        }
    }

    pub fn applyUsageDelta(*_, old_size: u64, new_size: u64) {
        if (new_size >= old_size) {
            _.usage += (new_size - old_size);
        } else {
            const diff = old_size - new_size;
            _.usage = if (_.usage >= diff) _.usage - diff else 0;
        }
    }

    pub fn nextStagingSeq(*_): u64 {
        const seq = _.staging_seq;
        _.staging_seq += 1;
        return seq;
    }

    pub fn getRoot(*_): FileSystemDirectoryHandle {
        return FileSystemDirectoryHandle {
            storage: _,
            path: OpfsPath.root(_.alloc),
        };
    }

    /// Atomically rename or move a file to `(dest_dir_path, new_name)`.
    /// Supports overwriting an existing file at destination, rejects overwriting a directory,
    /// rejects moving if either source or destination holds any active lock, persists catalog.meta,
    /// and maintains exact quota usage.
    pub fn moveFile(
        *_,
        src_path: *const OpfsPath,
        dest_dir_path: *const OpfsPath,
        new_name: []const u8,
    ): void! {
        validateName(new_name)?;
        if (src_path.isRoot()) return OpfsError.InvalidModificationError;

        let dst_path = dest_dir_path.child(new_name)?;
        defer dst_path.deinit();

        const src_vpath = src_path.display(_.alloc)?;
        defer {
            unsafe {
                _.alloc.free(src_vpath);
            }
        }
        const dst_vpath = dst_path.display(_.alloc)?;
        defer {
            unsafe {
                _.alloc.free(dst_vpath);
            }
        }

        if (_.locks.hasConflict(0, src_vpath, LockMode.Exclusive)) {
            return OpfsError.NoModificationAllowedError;
        }
        if (_.locks.hasConflict(0, dst_vpath, LockMode.Exclusive)) {
            return OpfsError.NoModificationAllowedError;
        }

        const src_id = _.catalog.resolveKind(src_path, EntryKind.File)?;
        const dest_parent_id = _.catalog.resolveKind(dest_dir_path, EntryKind.Directory)?;

        if (src_path.equals(&dst_path)) {
            return;
        }

        const outcome = _.catalog.moveFileEntry(src_id, dest_parent_id, new_name, nowMs())?;
        _.usage = _.catalog.used_bytes;
        _.persistCatalog()?;

        if (outcome.replaced && outcome.replaced_backing_id != 0) {
            deleteBackingBlobBestEffort(_.alloc, _.blobs_root, outcome.replaced_backing_id);
        }
    }
}

/// WHATWG FileSystemDirectoryHandle.
pub struct FileSystemDirectoryHandle {
    pub storage: *OpfsStorage,
    pub path: OpfsPath,

    pub fn deinit(*_) {
        _.path.deinit();
    }

    pub fn kind(): EntryKind {
        return EntryKind.Directory;
    }

    pub fn name(): []const u8 {
        return _.path.name();
    }

    pub fn isSameEntry(other: *const FileSystemDirectoryHandle): bool {
        return _.storage == other.storage && _.path.equals(&other.path);
    }

    pub fn getFileHandle(*_, entry_name: []const u8, opts: GetHandleOptions): FileSystemFileHandle! {
        let child_path = _.path.child(entry_name)?;
        errdefer child_path.deinit();

        const parent_id = _.storage.catalog.resolveKind(&_.path, EntryKind.Directory)?;

        if (existing_id := _.storage.catalog.childId(parent_id, entry_name)) {
            const existing = _.storage.catalog.entry(existing_id)?;
            if (existing.kind != EntryKind.File) {
                return OpfsError.TypeMismatchError;
            }
            return FileSystemFileHandle {
                storage: _.storage,
                path: child_path,
            };
        }

        if (!opts.create) {
            return OpfsError.NotFoundError;
        }

        const vpath = child_path.display(_.storage.alloc)?;
        defer {
            unsafe {
                _.storage.alloc.free(vpath);
            }
        }
        if (_.storage.locks.hasConflict(0, vpath, LockMode.Exclusive)) {
            return OpfsError.NoModificationAllowedError;
        }

        const created = _.storage.catalog.createEntry(parent_id, entry_name, EntryKind.File, nowMs())?;
        const blob_path = formatBackingPath(_.storage.alloc, _.storage.blobs_root, created.backing_id) catch |e| {
            * = _.storage.catalog.removeEntryById(created.entry_id);
            return e;
        };
        defer {
            unsafe {
                _.storage.alloc.free(blob_path);
            }
        }

        writeFileSync(blob_path, "");

        _.storage.persistCatalog() catch |e| {
            * = _.storage.catalog.removeEntryById(created.entry_id);
            if (exists(blob_path)) remove(blob_path);
            return e;
        };

        return FileSystemFileHandle {
            storage: _.storage,
            path: child_path,
        };
    }

    pub fn getDirectoryHandle(*_, entry_name: []const u8, opts: GetHandleOptions): FileSystemDirectoryHandle! {
        let child_path = _.path.child(entry_name)?;
        errdefer child_path.deinit();

        const parent_id = _.storage.catalog.resolveKind(&_.path, EntryKind.Directory)?;

        if (existing_id := _.storage.catalog.childId(parent_id, entry_name)) {
            const existing = _.storage.catalog.entry(existing_id)?;
            if (existing.kind != EntryKind.Directory) {
                return OpfsError.TypeMismatchError;
            }
            return FileSystemDirectoryHandle {
                storage: _.storage,
                path: child_path,
            };
        }

        if (!opts.create) {
            return OpfsError.NotFoundError;
        }

        const vpath = child_path.display(_.storage.alloc)?;
        defer {
            unsafe {
                _.storage.alloc.free(vpath);
            }
        }
        if (_.storage.locks.hasConflict(0, vpath, LockMode.Exclusive)) {
            return OpfsError.NoModificationAllowedError;
        }

        const created = _.storage.catalog.createEntry(parent_id, entry_name, EntryKind.Directory, nowMs())?;
        _.storage.persistCatalog() catch |e| {
            * = _.storage.catalog.removeEntryById(created.entry_id);
            return e;
        };

        return FileSystemDirectoryHandle {
            storage: _.storage,
            path: child_path,
        };
    }

    pub fn removeEntry(*_, entry_name: []const u8, opts: RemoveOptions): void! {
        let child_path = _.path.child(entry_name)?;
        defer child_path.deinit();

        const vpath = child_path.display(_.storage.alloc)?;
        defer {
            unsafe {
                _.storage.alloc.free(vpath);
            }
        }
        if (_.storage.locks.hasConflict(0, vpath, LockMode.Exclusive)) {
            return OpfsError.NoModificationAllowedError;
        }

        const parent_id = _.storage.catalog.resolveKind(&_.path, EntryKind.Directory)?;
        const target_id = _.storage.catalog.childId(parent_id, entry_name) orelse return OpfsError.NotFoundError;
        const target = _.storage.catalog.entry(target_id)?;

        if (target.kind == EntryKind.Directory && _.storage.catalog.hasChildren(target_id) && !opts.recursive) {
            return OpfsError.DirectoryNotEmpty;
        }

        const backing_ids = _.storage.catalog.removeSubtree(target_id, _.storage.alloc)?;
        defer {
            if (backing_ids.len > 0) {
                unsafe {
                    _.storage.alloc.free(backing_ids);
                }
            }
        }

        _.storage.usage = _.storage.catalog.used_bytes;
        _.storage.persistCatalog()?;

        let i: usize = 0;
        while (i < backing_ids.len) : (i += 1) {
            deleteBackingBlobBestEffort(_.storage.alloc, _.storage.blobs_root, backing_ids[i]);
        }
    }

    pub fn resolve(alloc: std.mem.Allocator, possible_descendant: *const OpfsPath): ([][]u8)?! {
        return _.path.resolveRelative(alloc, possible_descendant);
    }

    pub fn entries(alloc: std.mem.Allocator): ([]DirectoryEntry)! {
        const dir_id = _.storage.catalog.resolveKind(&_.path, EntryKind.Directory)?;
        return _.storage.catalog.listDirectoryEntries(alloc, dir_id);
    }

    pub fn keys(alloc: std.mem.Allocator): ([][]u8)! {
        const list = _.entries(alloc)?;
        let out = unsafe { alloc.alloc([]u8, list.len) } catch {
            let j: usize = 0;
            while (j < list.len) : (j += 1) {
                unsafe {
                    alloc.free(list[j].name);
                }
            }
            if (list.len > 0) {
                unsafe {
                    alloc.free(list);
                }
            }
            return OpfsError.OutOfMemory;
        };
        let i: usize = 0;
        while (i < list.len) : (i += 1) {
            out[i] = list[i].name;
        }
        if (list.len > 0) {
            unsafe {
                alloc.free(list);
            }
        }
        return out;
    }

    pub fn values(alloc: std.mem.Allocator): ([]EntryKind)! {
        const list = _.entries(alloc)?;
        let out = unsafe { alloc.alloc(EntryKind, list.len) } catch {
            let j: usize = 0;
            while (j < list.len) : (j += 1) {
                unsafe {
                    alloc.free(list[j].name);
                }
            }
            if (list.len > 0) {
                unsafe {
                    alloc.free(list);
                }
            }
            return OpfsError.OutOfMemory;
        };
        let i: usize = 0;
        while (i < list.len) : (i += 1) {
            out[i] = list[i].kind;
            unsafe {
                alloc.free(list[i].name);
            }
        }
        if (list.len > 0) {
            unsafe {
                alloc.free(list);
            }
        }
        return out;
    }
}

/// WHATWG FileSystemFileHandle.
pub struct FileSystemFileHandle {
    pub storage: *OpfsStorage,
    pub path: OpfsPath,

    pub fn deinit(*_) {
        _.path.deinit();
    }

    pub fn kind(): EntryKind {
        return EntryKind.File;
    }

    pub fn name(): []const u8 {
        return _.path.name();
    }

    pub fn isSameEntry(other: *const FileSystemFileHandle): bool {
        return _.storage == other.storage && _.path.equals(&other.path);
    }

    /// Rename this file within its current parent directory.
    pub fn move(*_, new_name: []const u8): void! {
        validateName(new_name)?;
        const parent_opt = _.path.parent()?;
        if (parent_opt == null) return OpfsError.InvalidModificationError;
        let parent_path = parent_opt.?;
        defer parent_path.deinit();

        _.storage.moveFile(&_.path, &parent_path, new_name)?;
        let next_path = parent_path.child(new_name)?;
        _.path.deinit();
        _.path = next_path;
    }

    /// Move this file into `dest_dir` under `new_name`.
    pub fn moveTo(*_, dest_dir: *const FileSystemDirectoryHandle, new_name: []const u8): void! {
        if (_.storage != dest_dir.storage) return OpfsError.SecurityError;
        validateName(new_name)?;

        _.storage.moveFile(&_.path, &dest_dir.path, new_name)?;
        let next_path = dest_dir.path.child(new_name)?;
        _.path.deinit();
        _.path = next_path;
    }

    pub fn getFile(alloc: std.mem.Allocator): FileData! {
        const entry_id = _.storage.catalog.resolveKind(&_.path, EntryKind.File)?;
        const e = _.storage.catalog.entry(entry_id)?;
        if (!e.has_backing) return OpfsError.CorruptCatalog;

        const blob_path = formatBackingPath(alloc, _.storage.blobs_root, e.backing_id)?;
        defer {
            unsafe {
                alloc.free(blob_path);
            }
        }

        if (!exists(blob_path)) {
            return OpfsError.NotFoundError;
        }
        const raw = readFileSync(blob_path);
        defer {
            unsafe {
                std.heap.page_allocator.free(raw);
            }
        }
        const bytes = unsafe { alloc.dupe(u8, raw) } catch return OpfsError.OutOfMemory;
        errdefer {
            unsafe {
                alloc.free(bytes);
            }
        }
        const size_u64: u64 = @intCast(bytes.len);

        const fname = unsafe { alloc.dupe(u8, _.name()) } catch return OpfsError.OutOfMemory;
        return FileData {
            name: fname,
            size: size_u64,
            last_modified: e.mtime_ms,
            bytes: bytes,
        };
    }

    pub fn createWritable(*_, opts: CreateWritableOptions): FileSystemWritableFileStream! {
        const entry_id = _.storage.catalog.resolveKind(&_.path, EntryKind.File)?;
        const e = _.storage.catalog.entry(entry_id)?;
        if (!e.has_backing) return OpfsError.CorruptCatalog;

        const vpath = _.path.display(_.storage.alloc)?;
        defer {
            unsafe {
                _.storage.alloc.free(vpath);
            }
        }

        const lock_mode = if (opts.mode == WritableMode.Exclusive)
            LockMode.Exclusive
        else
            LockMode.SiloedWriter;
        const lock_id = _.storage.locks.acquire(vpath, lock_mode)?;
        errdefer _.storage.locks.release(lock_id);

        const committed_size = e.size;
        let src_blob_path: ([]u8)? = null;
        defer {
            if (p := src_blob_path) {
                unsafe {
                    _.storage.alloc.free(p);
                }
            }
        }
        if (opts.keep_existing_data) {
            src_blob_path = formatBackingPath(_.storage.alloc, _.storage.blobs_root, e.backing_id)?;
        }

        const seq = _.storage.nextStagingSeq();
        const salt: u64 = @bitCast(nowMs());
        let src_slice: ([]const u8)? = null;
        if (p := src_blob_path) {
            src_slice = p;
        }
        const staging = StagingFile.create(_.storage.alloc, _.storage.staging_root, seq, salt, src_slice)?;

        return FileSystemWritableFileStream {
            storage: _.storage,
            entry_id: entry_id,
            staging: staging,
            lock_id: lock_id,
            cursor: 0,
            committed_size: committed_size,
            closed: false,
        };
    }

    pub fn createSyncAccessHandle(*_, opts: CreateSyncAccessOptions): FileSystemSyncAccessHandle! {
        const entry_id = _.storage.catalog.resolveKind(&_.path, EntryKind.File)?;
        const e = _.storage.catalog.entry(entry_id)?;
        if (!e.has_backing) return OpfsError.CorruptCatalog;

        const vpath = _.path.display(_.storage.alloc)?;
        defer {
            unsafe {
                _.storage.alloc.free(vpath);
            }
        }

        const lock_mode = switch (opts.mode) {
            SyncAccessMode.ReadWrite => LockMode.Exclusive,
            SyncAccessMode.ReadOnly => LockMode.SyncReadOnly,
            SyncAccessMode.ReadWriteUnsafe => LockMode.SyncReadWriteUnsafe,
        };
        const lock_id = _.storage.locks.acquire(vpath, lock_mode)?;
        errdefer _.storage.locks.release(lock_id);

        const blob_path = formatBackingPath(_.storage.alloc, _.storage.blobs_root, e.backing_id)?;
        defer {
            unsafe {
                _.storage.alloc.free(blob_path);
            }
        }

        const writable = opts.mode != SyncAccessMode.ReadOnly;
        const backing = SyncBacking.open(blob_path, entry_id, e.backing_id, writable)?;

        return FileSystemSyncAccessHandle {
            storage: _.storage,
            backing: backing,
            lock_id: lock_id,
            mode: opts.mode,
            closed: false,
        };
    }
}

/// WHATWG FileSystemWritableFileStream with tracked `.staging/<uuid>.tmp` file & atomic commit on close().
pub struct FileSystemWritableFileStream {
    pub storage: *OpfsStorage,
    entry_id: u64,
    staging: StagingFile,
    lock_id: u64,
    pub cursor: u64 = 0,
    committed_size: u64 = 0,
    pub closed: bool = false,

    pub fn write(*_, data: []const u8): void! {
        if (_.closed) return OpfsError.InvalidStateError;
        const end_pos = _.cursor + @as(u64, @intCast(data.len));
        const new_size = if (end_pos > _.staging.size) end_pos else _.staging.size;
        _.storage.checkQuotaDelta(_.committed_size, new_size)?;

        * = _.staging.writeAt(_.cursor, data)?;
        _.cursor = end_pos;
    }

    pub fn writeAt(*_, position: u64, data: []const u8): void! {
        if (_.closed) return OpfsError.InvalidStateError;
        _.cursor = position;
        _.write(data)?;
    }

    pub fn seek(*_, position: u64): void! {
        if (_.closed) return OpfsError.InvalidStateError;
        _.cursor = position;
    }

    pub fn truncate(*_, new_size: u64): void! {
        if (_.closed) return OpfsError.InvalidStateError;
        _.storage.checkQuotaDelta(_.committed_size, new_size)?;

        _.staging.truncate(new_size)?;
        if (_.cursor > new_size) {
            _.cursor = new_size;
        }
    }

    /// Atomically promote staged file to a new backing blob, update catalog.meta, and release lock.
    pub fn close(*_): void! {
        if (_.closed) return OpfsError.InvalidStateError;
        _.closed = true;
        defer _.storage.locks.release(_.lock_id);

        const e = _.storage.catalog.entry(_.entry_id) catch |e_cat| {
            _.staging.discard(_.storage.alloc);
            return e_cat;
        };
        const current_target_size = e.size;
        _.storage.checkQuotaDelta(current_target_size, _.staging.size) catch |e_quota| {
            _.staging.discard(_.storage.alloc);
            return e_quota;
        };

        const new_backing_id = _.storage.catalog.takeBackingId();
        const new_blob_path = formatBackingPath(_.storage.alloc, _.storage.blobs_root, new_backing_id) catch |e_path| {
            _.staging.discard(_.storage.alloc);
            return e_path;
        };
        defer {
            unsafe {
                _.storage.alloc.free(new_blob_path);
            }
        }

        _.staging.promote(_.storage.alloc, new_blob_path)?;

        const old_backing_id = _.storage.catalog.replaceFileBacking(_.entry_id, new_backing_id, _.staging.size, nowMs())?;
        _.storage.usage = _.storage.catalog.used_bytes;
        _.storage.persistCatalog()?;

        deleteBackingBlobBestEffort(_.storage.alloc, _.storage.blobs_root, old_backing_id);
    }

    /// Discard staged data without modifying the target file and release lock.
    pub fn abort(*_): void! {
        if (_.closed) return OpfsError.InvalidStateError;
        _.closed = true;
        _.staging.discard(_.storage.alloc);
        _.storage.locks.release(_.lock_id);
    }
}

/// WHATWG FileSystemSyncAccessHandle with exclusive/shared locking and direct backing I/O.
pub struct FileSystemSyncAccessHandle {
    pub storage: *OpfsStorage,
    backing: SyncBacking,
    lock_id: u64,
    pub mode: SyncAccessMode = SyncAccessMode.ReadWrite,
    pub closed: bool = false,

    pub fn getSize(*_): u64! {
        if (_.closed) return OpfsError.InvalidStateError;
        return _.backing.getSize();
    }

    pub fn read(*_, buf: []u8, offset: u64): usize! {
        if (_.closed) return OpfsError.InvalidStateError;
        return _.backing.read(buf, offset);
    }

    pub fn write(*_, data: []const u8, offset: u64): usize! {
        if (_.closed) return OpfsError.InvalidStateError;
        if (_.mode == SyncAccessMode.ReadOnly) return OpfsError.NoModificationAllowedError;

        const old_size = _.backing.getSize()?;
        const end_pos = offset + @as(u64, @intCast(data.len));
        const new_size = if (end_pos > old_size) end_pos else old_size;
        _.storage.checkQuotaDelta(old_size, new_size)?;

        const written = _.backing.write(data, offset)?;
        _.storage.catalog.recordInPlaceMutation(_.backing.entry_id, new_size, nowMs())?;
        _.storage.usage = _.storage.catalog.used_bytes;
        return written;
    }

    pub fn truncate(*_, new_size: u64): void! {
        if (_.closed) return OpfsError.InvalidStateError;
        if (_.mode == SyncAccessMode.ReadOnly) return OpfsError.NoModificationAllowedError;

        const old_size = _.backing.getSize()?;
        _.storage.checkQuotaDelta(old_size, new_size)?;
        _.backing.truncate(new_size)?;
        _.storage.catalog.recordInPlaceMutation(_.backing.entry_id, new_size, nowMs())?;
        _.storage.usage = _.storage.catalog.used_bytes;
    }

    pub fn flush(*_): void! {
        if (_.closed) return OpfsError.InvalidStateError;
        _.backing.flush()?;
        if (_.backing.writable && _.backing.dirty) {
            _.storage.persistCatalog()?;
            _.backing.dirty = false;
        }
    }

    pub fn close(*_): void! {
        if (_.closed) return OpfsError.InvalidStateError;
        _.closed = true;
        defer _.storage.locks.release(_.lock_id);

        if (_.backing.writable && _.backing.dirty) {
            _.backing.flush() catch {};
            const final_size = _.backing.getSize() catch 0;
            _.storage.catalog.recordInPlaceMutation(_.backing.entry_id, final_size, nowMs()) catch {};
            _.storage.usage = _.storage.catalog.used_bytes;
            _.storage.persistCatalog() catch {};
            _.backing.dirty = false;
        }
        _.backing.close() catch {};
    }
}
