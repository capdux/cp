// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-opfs/src/store.rs | Synced: 2026-12-03
// Complete WHATWG Origin Private File System (OPFS) implementation:
//   - Origin-isolated sandbox root with strict traversal defense
//   - FileSystemDirectoryHandle (getFileHandle, getDirectoryHandle, removeEntry, resolve, entries/keys/values)
//   - FileSystemFileHandle (getFile, createWritable, createSyncAccessHandle)
//   - FileSystemWritableFileStream (write, writeAt, seek, truncate, close atomic commit, abort)
//   - FileSystemSyncAccessHandle (exclusive lock, read/write at offset, truncate, getSize, flush, close)
//   - StorageQuota & usage tracking

import std from "std";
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
} from "./types.cp";
import { validateName, sanitizeOriginKey, OpfsPath } from "./path.cp";
import { LockTable } from "./locks.cp";

fn joinPath2(alloc: std.mem.Allocator, a: []const u8, b: []const u8): []u8! {
    let out = alloc.alloc(u8, a.len + 1 + b.len) catch return OpfsError.OutOfMemory;
    std.mem.copyForwards(u8, out[0..a.len], a);
    out[a.len] = '/';
    std.mem.copyForwards(u8, out[a.len + 1 ..], b);
    return out;
}

fn statKind(host_path: []const u8): (EntryKind?)! {
    const st = std.fs.cwd().statFile(host_path) catch |e| {
        if (e == error.FileNotFound) return null;
        if (e == error.IsDir) return EntryKind.Directory;
        return OpfsError.IoError;
    };
    if (st.kind == .directory) return EntryKind.Directory;
    return EntryKind.File;
}

fn getFileSize(host_path: []const u8): u64! {
    const st = std.fs.cwd().statFile(host_path) catch |e| {
        if (e == error.FileNotFound) return OpfsError.NotFoundError;
        return OpfsError.IoError;
    };
    return @intCast(st.size);
}

fn computeTreeUsage(alloc: std.mem.Allocator, dir_path: []const u8): u64! {
    let dir = std.fs.openDirAbsolute(dir_path, .{ .iterate = true }) catch |e| {
        if (e == error.FileNotFound) return 0;
        return OpfsError.IoError;
    };
    defer dir.close();

    let total: u64 = 0;
    let it = dir.iterate();
    while (true) {
        const maybe_entry = it.next() catch return OpfsError.IoError;
        if (maybe_entry == null) break;
        const entry = maybe_entry.?;
        const child_path = joinPath2(alloc, dir_path, entry.name)?;
        defer alloc.free(child_path);
        if (entry.kind == .directory) {
            total += computeTreeUsage(alloc, child_path)?;
        } else if (entry.kind == .file) {
            const sz = getFileSize(child_path) catch 0;
            total += sz;
        }
    }
    return total;
}

fn isDirEmpty(dir_path: []const u8): bool! {
    let dir = std.fs.openDirAbsolute(dir_path, .{ .iterate = true }) catch return OpfsError.IoError;
    defer dir.close();
    let it = dir.iterate();
    const first = it.next() catch return OpfsError.IoError;
    return first == null;
}

fn copyFileContents(src_path: []const u8, dst_file: *std.fs.File): u64! {
    let src = std.fs.openFileAbsolute(src_path, .{}) catch |e| {
        if (e == error.FileNotFound) return 0;
        return OpfsError.IoError;
    };
    defer src.close();

    let buf: [8192]u8 = undefined;
    let total: u64 = 0;
    while (true) {
        const n = src.read(buf[0..]) catch return OpfsError.IoError;
        if (n == 0) break;
        dst_file.writeAll(buf[0..n]) catch return OpfsError.IoError;
        const n_u64: u64 = @intCast(n);
        total += n_u64;
    }
    return total;
}

/// Per-origin sandboxed OPFS storage backend with quota and hierarchical lock table.
pub struct OpfsStorage {
    pub alloc: std.mem.Allocator,
    pub origin: []u8,
    pub origin_key: []u8,
    pub origin_root: []u8,
    pub data_root: []u8,
    pub staging_root: []u8,
    pub quota: u64 = 0,
    pub usage: u64 = 0,
    pub locks: LockTable,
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
        errdefer alloc.free(origin_key);
        const origin_dup = alloc.dupe(u8, origin) catch return OpfsError.OutOfMemory;
        errdefer alloc.free(origin_dup);

        const origin_root = joinPath2(alloc, base_dir, origin_key)?;
        errdefer alloc.free(origin_root);
        const data_root = joinPath2(alloc, origin_root, "data")?;
        errdefer alloc.free(data_root);
        const staging_root = joinPath2(alloc, origin_root, ".staging")?;
        errdefer alloc.free(staging_root);

        std.fs.cwd().makePath(data_root) catch return OpfsError.IoError;
        std.fs.cwd().makePath(staging_root) catch return OpfsError.IoError;

        const initial_usage = computeTreeUsage(alloc, data_root)?;

        return OpfsStorage {
            alloc: alloc,
            origin: origin_dup,
            origin_key: origin_key,
            origin_root: origin_root,
            data_root: data_root,
            staging_root: staging_root,
            quota: quota_bytes,
            usage: initial_usage,
            locks: LockTable.init(alloc),
            staging_seq: 1,
        };
    }

    pub fn deinit(*_) {
        _.locks.deinit();
        _.alloc.free(_.origin);
        _.alloc.free(_.origin_key);
        _.alloc.free(_.origin_root);
        _.alloc.free(_.data_root);
        _.alloc.free(_.staging_root);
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

    pub fn nextStagingPath(*_, alloc: std.mem.Allocator): []u8! {
        const seq = _.staging_seq;
        _.staging_seq += 1;
        return std.fmt.allocPrint(alloc, "{s}/tmp_{d}.stage", .{ _.staging_root, seq }) catch return OpfsError.OutOfMemory;
    }

    pub fn getRoot(*_): FileSystemDirectoryHandle {
        return FileSystemDirectoryHandle {
            storage: _,
            path: OpfsPath.root(_.alloc),
        };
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

        const host_path = child_path.toHostPath(_.storage.alloc, _.storage.data_root)?;
        defer _.storage.alloc.free(host_path);

        const existing = statKind(host_path)?;
        if (k := existing) {
            if (k != EntryKind.File) {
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
        defer _.storage.alloc.free(vpath);
        if (_.storage.locks.hasConflict(0, vpath, LockMode.Exclusive)) {
            return OpfsError.NoModificationAllowedError;
        }

        let file = std.fs.createFileAbsolute(host_path, .{ .exclusive = false }) catch return OpfsError.IoError;
        file.close();

        return FileSystemFileHandle {
            storage: _.storage,
            path: child_path,
        };
    }

    pub fn getDirectoryHandle(*_, entry_name: []const u8, opts: GetHandleOptions): FileSystemDirectoryHandle! {
        let child_path = _.path.child(entry_name)?;
        errdefer child_path.deinit();

        const host_path = child_path.toHostPath(_.storage.alloc, _.storage.data_root)?;
        defer _.storage.alloc.free(host_path);

        const existing = statKind(host_path)?;
        if (k := existing) {
            if (k != EntryKind.Directory) {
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
        defer _.storage.alloc.free(vpath);
        if (_.storage.locks.hasConflict(0, vpath, LockMode.Exclusive)) {
            return OpfsError.NoModificationAllowedError;
        }

        std.fs.makeDirAbsolute(host_path) catch return OpfsError.IoError;

        return FileSystemDirectoryHandle {
            storage: _.storage,
            path: child_path,
        };
    }

    pub fn removeEntry(*_, entry_name: []const u8, opts: RemoveOptions): void! {
        let child_path = _.path.child(entry_name)?;
        defer child_path.deinit();

        const vpath = child_path.display(_.storage.alloc)?;
        defer _.storage.alloc.free(vpath);
        if (_.storage.locks.hasConflict(0, vpath, LockMode.Exclusive)) {
            return OpfsError.NoModificationAllowedError;
        }

        const host_path = child_path.toHostPath(_.storage.alloc, _.storage.data_root)?;
        defer _.storage.alloc.free(host_path);

        const existing = statKind(host_path)?;
        if (existing == null) {
            return OpfsError.NotFoundError;
        }

        if (existing.? == EntryKind.File) {
            const sz = getFileSize(host_path) catch 0;
            std.fs.deleteFileAbsolute(host_path) catch return OpfsError.IoError;
            _.storage.applyUsageDelta(sz, 0);
            return;
        }

        // Directory removal
        const empty = isDirEmpty(host_path)?;
        if (!empty && !opts.recursive) {
            return OpfsError.DirectoryNotEmpty;
        }
        const tree_bytes = computeTreeUsage(_.storage.alloc, host_path)?;
        if (opts.recursive) {
            std.fs.deleteTreeAbsolute(host_path) catch return OpfsError.IoError;
        } else {
            std.fs.deleteDirAbsolute(host_path) catch return OpfsError.IoError;
        }
        _.storage.applyUsageDelta(tree_bytes, 0);
    }

    pub fn resolve(alloc: std.mem.Allocator, possible_descendant: *const OpfsPath): ([][]u8)?! {
        return _.path.resolveRelative(alloc, possible_descendant);
    }

    pub fn entries(alloc: std.mem.Allocator): ([]DirectoryEntry)! {
        const host_path = _.path.toHostPath(alloc, _.storage.data_root)?;
        defer alloc.free(host_path);

        let dir = std.fs.openDirAbsolute(host_path, .{ .iterate = true }) catch |e| {
            if (e == error.FileNotFound) return OpfsError.NotFoundError;
            return OpfsError.IoError;
        };
        defer dir.close();

        let list: std.ArrayList(DirectoryEntry) = .empty;
        errdefer {
            let i: usize = 0;
            while (i < list.items.len) : (i += 1) {
                list.items[i].deinit(alloc);
            }
            list.deinit(alloc);
        }

        let it = dir.iterate();
        while (true) {
            const maybe_entry = it.next() catch return OpfsError.IoError;
            if (maybe_entry == null) break;
            const entry = maybe_entry.?;
            const k = if (entry.kind == .directory) EntryKind.Directory else EntryKind.File;
            const name_dup = alloc.dupe(u8, entry.name) catch return OpfsError.OutOfMemory;
            list.append(alloc, DirectoryEntry {
                name: name_dup,
                kind: k,
            }) catch {
                alloc.free(name_dup);
                return OpfsError.OutOfMemory;
            };
        }
        return list.toOwnedSlice(alloc) catch return OpfsError.OutOfMemory;
    }

    pub fn keys(alloc: std.mem.Allocator): ([][]u8)! {
        const list = _.entries(alloc)?;
        let out = alloc.alloc([]u8, list.len) catch {
            let j: usize = 0;
            while (j < list.len) : (j += 1) {
                alloc.free(list[j].name);
            }
            if (list.len > 0) alloc.free(list);
            return OpfsError.OutOfMemory;
        };
        let i: usize = 0;
        while (i < list.len) : (i += 1) {
            out[i] = list[i].name;
        }
        if (list.len > 0) alloc.free(list);
        return out;
    }

    pub fn values(alloc: std.mem.Allocator): ([]EntryKind)! {
        const list = _.entries(alloc)?;
        let out = alloc.alloc(EntryKind, list.len) catch {
            let j: usize = 0;
            while (j < list.len) : (j += 1) {
                alloc.free(list[j].name);
            }
            if (list.len > 0) alloc.free(list);
            return OpfsError.OutOfMemory;
        };
        let i: usize = 0;
        while (i < list.len) : (i += 1) {
            out[i] = list[i].kind;
            alloc.free(list[i].name);
        }
        if (list.len > 0) alloc.free(list);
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

    pub fn getFile(alloc: std.mem.Allocator): FileData! {
        const host_path = _.path.toHostPath(alloc, _.storage.data_root)?;
        defer alloc.free(host_path);

        let file = std.fs.openFileAbsolute(host_path, .{}) catch |e| {
            if (e == error.FileNotFound) return OpfsError.NotFoundError;
            return OpfsError.IoError;
        };
        defer file.close();

        const st = file.stat() catch return OpfsError.IoError;
        const size_u64: u64 = @intCast(st.size);
        const max_bytes: usize = @intCast(size_u64 + 1024);
        const bytes = file.readToEndAlloc(alloc, max_bytes) catch return OpfsError.OutOfMemory;
        errdefer alloc.free(bytes);

        const fname = alloc.dupe(u8, _.name()) catch return OpfsError.OutOfMemory;
        const mtime_ms: i64 = @intCast(@divTrunc(st.mtime, 1000000));

        return FileData {
            name: fname,
            size: size_u64,
            last_modified: mtime_ms,
            bytes: bytes,
        };
    }

    pub fn createWritable(*_, opts: CreateWritableOptions): FileSystemWritableFileStream! {
        const host_path = _.path.toHostPath(_.storage.alloc, _.storage.data_root)?;
        errdefer _.storage.alloc.free(host_path);

        const existing = statKind(host_path)?;
        if (existing == null) return OpfsError.NotFoundError;
        if (existing.? != EntryKind.File) return OpfsError.TypeMismatchError;

        const vpath = _.path.display(_.storage.alloc)?;
        defer _.storage.alloc.free(vpath);

        const lock_mode = if (opts.mode == WritableMode.Exclusive)
            LockMode.Exclusive
        else
            LockMode.SiloedWriter;
        const lock_id = _.storage.locks.acquire(vpath, lock_mode)?;
        errdefer _.storage.locks.release(lock_id);

        const staging_path = _.storage.nextStagingPath(_.storage.alloc)?;
        errdefer _.storage.alloc.free(staging_path);

        let stage_file = std.fs.createFileAbsolute(staging_path, .{ .read = true, .truncate = true }) catch return OpfsError.IoError;
        errdefer {
            stage_file.close();
            std.fs.deleteFileAbsolute(staging_path) catch {};
        }

        const committed_size = getFileSize(host_path) catch 0;
        let staged_size: u64 = 0;
        if (opts.keep_existing_data) {
            staged_size = copyFileContents(host_path, &stage_file)?;
            stage_file.seekTo(0) catch return OpfsError.IoError;
        }

        return FileSystemWritableFileStream {
            storage: _.storage,
            target_host_path: host_path,
            staging_host_path: staging_path,
            file: stage_file,
            lock_id: lock_id,
            cursor: 0,
            committed_size: committed_size,
            staged_size: staged_size,
            closed: false,
        };
    }

    pub fn createSyncAccessHandle(*_, opts: CreateSyncAccessOptions): FileSystemSyncAccessHandle! {
        const host_path = _.path.toHostPath(_.storage.alloc, _.storage.data_root)?;
        defer _.storage.alloc.free(host_path);

        const existing = statKind(host_path)?;
        if (existing == null) return OpfsError.NotFoundError;
        if (existing.? != EntryKind.File) return OpfsError.TypeMismatchError;

        const vpath = _.path.display(_.storage.alloc)?;
        defer _.storage.alloc.free(vpath);

        const lock_mode = switch (opts.mode) {
            SyncAccessMode.ReadWrite => LockMode.Exclusive,
            SyncAccessMode.ReadOnly => LockMode.SyncReadOnly,
            SyncAccessMode.ReadWriteUnsafe => LockMode.SyncReadWriteUnsafe,
        };
        const lock_id = _.storage.locks.acquire(vpath, lock_mode)?;
        errdefer _.storage.locks.release(lock_id);

        const open_mode: std.fs.File.OpenMode = if (opts.mode == SyncAccessMode.ReadOnly)
            .read_only
        else
            .read_write;
        const file = std.fs.openFileAbsolute(host_path, .{ .mode = open_mode }) catch return OpfsError.IoError;

        return FileSystemSyncAccessHandle {
            storage: _.storage,
            file: file,
            lock_id: lock_id,
            mode: opts.mode,
            closed: false,
        };
    }
}

/// WHATWG FileSystemWritableFileStream with staging temporary file & atomic commit on close().
pub struct FileSystemWritableFileStream {
    pub storage: *OpfsStorage,
    target_host_path: []u8,
    staging_host_path: []u8,
    file: std.fs.File,
    lock_id: u64,
    pub cursor: u64 = 0,
    committed_size: u64 = 0,
    staged_size: u64 = 0,
    pub closed: bool = false,

    pub fn write(*_, data: []const u8): void! {
        if (_.closed) return OpfsError.InvalidStateError;
        const end_pos = _.cursor + @as(u64, @intCast(data.len));
        const new_size = if (end_pos > _.staged_size) end_pos else _.staged_size;
        _.storage.checkQuotaDelta(_.committed_size, new_size)?;

        _.file.seekTo(_.cursor) catch return OpfsError.IoError;
        if (data.len > 0) {
            _.file.writeAll(data) catch return OpfsError.IoError;
        }
        _.cursor = end_pos;
        _.staged_size = new_size;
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

        _.file.setEndPos(new_size) catch return OpfsError.IoError;
        _.staged_size = new_size;
        if (_.cursor > new_size) {
            _.cursor = new_size;
        }
    }

    /// Atomically commit staged temporary file over the target file and release lock.
    pub fn close(*_): void! {
        if (_.closed) return OpfsError.InvalidStateError;
        _.closed = true;
        defer {
            _.storage.locks.release(_.lock_id);
            _.storage.alloc.free(_.target_host_path);
            _.storage.alloc.free(_.staging_host_path);
        }

        // Re-check current target size for accurate quota delta under concurrent siloed writers.
        const current_target_size = getFileSize(_.target_host_path) catch _.committed_size;
        const quota_err = _.storage.checkQuotaDelta(current_target_size, _.staged_size);
        quota_err catch |e| {
            _.file.close();
            std.fs.deleteFileAbsolute(_.staging_host_path) catch {};
            return e;
        };

        _.file.sync() catch {
            _.file.close();
            std.fs.deleteFileAbsolute(_.staging_host_path) catch {};
            return OpfsError.IoError;
        };
        _.file.close();

        std.fs.renameAbsolute(_.staging_host_path, _.target_host_path) catch {
            std.fs.deleteFileAbsolute(_.staging_host_path) catch {};
            return OpfsError.IoError;
        };

        _.storage.applyUsageDelta(current_target_size, _.staged_size);
    }

    /// Discard staged data without modifying the target file and release lock.
    pub fn abort(*_): void! {
        if (_.closed) return OpfsError.InvalidStateError;
        _.closed = true;
        _.file.close();
        std.fs.deleteFileAbsolute(_.staging_host_path) catch {};
        _.storage.locks.release(_.lock_id);
        _.storage.alloc.free(_.target_host_path);
        _.storage.alloc.free(_.staging_host_path);
    }
}

/// WHATWG FileSystemSyncAccessHandle with exclusive locking and random-access I/O.
pub struct FileSystemSyncAccessHandle {
    pub storage: *OpfsStorage,
    file: std.fs.File,
    lock_id: u64,
    pub mode: SyncAccessMode = SyncAccessMode.ReadWrite,
    pub closed: bool = false,

    pub fn getSize(*_): u64! {
        if (_.closed) return OpfsError.InvalidStateError;
        const st = _.file.stat() catch return OpfsError.IoError;
        return @intCast(st.size);
    }

    pub fn read(*_, buf: []u8, offset: u64): usize! {
        if (_.closed) return OpfsError.InvalidStateError;
        _.file.seekTo(offset) catch return OpfsError.IoError;
        return _.file.read(buf) catch return OpfsError.IoError;
    }

    pub fn write(*_, data: []const u8, offset: u64): usize! {
        if (_.closed) return OpfsError.InvalidStateError;
        if (_.mode == SyncAccessMode.ReadOnly) return OpfsError.NoModificationAllowedError;

        const old_size = _.getSize()?;
        const end_pos = offset + @as(u64, @intCast(data.len));
        const new_size = if (end_pos > old_size) end_pos else old_size;
        _.storage.checkQuotaDelta(old_size, new_size)?;

        _.file.seekTo(offset) catch return OpfsError.IoError;
        if (data.len > 0) {
            _.file.writeAll(data) catch return OpfsError.IoError;
        }
        _.storage.applyUsageDelta(old_size, new_size);
        return data.len;
    }

    pub fn truncate(*_, new_size: u64): void! {
        if (_.closed) return OpfsError.InvalidStateError;
        if (_.mode == SyncAccessMode.ReadOnly) return OpfsError.NoModificationAllowedError;

        const old_size = _.getSize()?;
        _.storage.checkQuotaDelta(old_size, new_size)?;
        _.file.setEndPos(new_size) catch return OpfsError.IoError;
        _.storage.applyUsageDelta(old_size, new_size);
    }

    pub fn flush(*_): void! {
        if (_.closed) return OpfsError.InvalidStateError;
        _.file.sync() catch return OpfsError.IoError;
    }

    pub fn close(*_): void! {
        if (_.closed) return OpfsError.InvalidStateError;
        _.closed = true;
        _.file.close();
        _.storage.locks.release(_.lock_id);
    }
}
