// packages/gix-tempfile/src/handle.cp — WritableHandle, ClosedHandle, PersistError, and handle lifecycle

const std = @import("std");
import {
    DEFAULT_TEMPFILE_MODE,
    TempfileError,
    ContainingDirectory,
    AutoRemove,
    HandleMode,
    SeekFrom,
    TempPath,
    NamedTempFile,
    ForksafeTempfile,
    parentPath,
    allocZ,
    freeZ,
    createExclusiveAtZ,
    createRandomIn,
    emptyMutBytes,
    fdWrite,
    fdWriteAll,
    fdRead,
    fdFlush,
    fdSeek,
} from "./forksafe.cp";
import {
    nextHandleId,
    registerTempfile,
    unregisterTempfile,
    isRegistered,
} from "./registry.cp";

pub struct Writable {}
pub struct Closed {}

pub struct WritablePersistOutcome {
    pub ok: bool;
    pub fd: c_int? = null;
    pub recovered_handle: WritableHandle? = null;

    pub fn isOk(): bool { return _.ok; }

    pub fn closeFd(*_) {
        if (f := _.fd) {
            if (f >= 0) * = std.c.close(f);
            _.fd = null;
        }
    }
}

pub struct ClosedPersistOutcome {
    pub ok: bool;
    pub recovered_handle: ClosedHandle? = null;

    pub fn isOk(): bool { return _.ok; }
}

fn freeCleanup(alloc: std.mem.Allocator, cleanup: AutoRemove) {
    if (b := cleanup.boundary_directory) unsafe { alloc.free(b); }
}

fn createAtPath(
    alloc: std.mem.Allocator,
    path: []const u8,
    directory: ContainingDirectory,
    cleanup: AutoRemove,
    mode: HandleMode,
    perm_mode: u32,
): !usize {
    if (p := parentPath(path)) {
        if (p.len > 0) {
            directory.resolve(alloc, p) catch (e) {
                freeCleanup(alloc, cleanup);
                return e;
            };
        }
    }
    const owned_path = unsafe { alloc.dupe(u8, path) } catch {
        freeCleanup(alloc, cleanup);
        return TempfileError.OutOfMemory;
    };
    const zpath = allocZ(alloc, owned_path) catch {
        unsafe { alloc.free(owned_path); }
        freeCleanup(alloc, cleanup);
        return TempfileError.OutOfMemory;
    };
    const fd = createExclusiveAtZ(zpath, perm_mode) catch (e) {
        freeZ(alloc, zpath, owned_path.len);
        unsafe { alloc.free(owned_path); }
        freeCleanup(alloc, cleanup);
        return e;
    };
    const id = nextHandleId();
    const tf = ForksafeTempfile.init(alloc, fd, owned_path, zpath, cleanup, mode);
    if (!registerTempfile(id, tf)) {
        let mut_tf = tf;
        mut_tf.dropImpl();
        return TempfileError.OutOfMemory;
    }
    return id;
}

fn createRandomWritable(
    alloc: std.mem.Allocator,
    containing_dir: []const u8,
    directory: ContainingDirectory,
    cleanup: AutoRemove,
    perm_mode: u32,
): !usize {
    directory.resolve(alloc, containing_dir) catch (e) {
        freeCleanup(alloc, cleanup);
        return e;
    };
    const created = createRandomIn(alloc, containing_dir, perm_mode) catch (e) {
        freeCleanup(alloc, cleanup);
        return e;
    };
    const id = nextHandleId();
    const tf = ForksafeTempfile.init(alloc, created.fd, created.path, created.zpath, cleanup, HandleMode.Writable);
    if (!registerTempfile(id, tf)) {
        let mut_tf = tf;
        mut_tf.dropImpl();
        return TempfileError.OutOfMemory;
    }
    return id;
}

/// A registered closed temporary file handle consuming no OS file descriptor.
pub struct ClosedHandle {
    pub id: usize;

    pub static fn at(
        alloc: std.mem.Allocator,
        path: []const u8,
        directory: ContainingDirectory,
        cleanup: AutoRemove,
    ): !ClosedHandle {
        const id = try createAtPath(alloc, path, directory, cleanup, HandleMode.Closed, DEFAULT_TEMPFILE_MODE);
        return ClosedHandle { id: id };
    }

    pub static fn atWithPermissions(
        alloc: std.mem.Allocator,
        path: []const u8,
        directory: ContainingDirectory,
        cleanup: AutoRemove,
        perm_mode: u32,
    ): !ClosedHandle {
        const id = try createAtPath(alloc, path, directory, cleanup, HandleMode.Closed, perm_mode);
        return ClosedHandle { id: id };
    }

    pub fn isAlive(): bool { return _.id != 0 and isRegistered(_.id); }

    pub fn take(*_): TempPath? {
        if (_.id == 0) return null;
        const old_id = _.id;
        _.id = 0;
        if (tf := unregisterTempfile(old_id)) {
            let owned = tf;
            return owned.intoTempPath();
        }
        return null;
    }

    pub fn persist(*_, dest_path: []const u8): ClosedPersistOutcome {
        if (_.id == 0) return ClosedPersistOutcome { ok: true, recovered_handle: null };
        const cur_id = _.id;
        if (tf := unregisterTempfile(cur_id)) {
            let owned = tf;
            * = owned.persist(dest_path) catch {
                * = registerTempfile(cur_id, owned);
                _.id = 0;
                return ClosedPersistOutcome { ok: false, recovered_handle: ClosedHandle { id: cur_id } };
            };
            _.id = 0;
            return ClosedPersistOutcome { ok: true, recovered_handle: null };
        }
        _.id = 0;
        return ClosedPersistOutcome { ok: true, recovered_handle: null };
    }

    pub fn deinit(*_) {
        if (_.id == 0) return;
        const old_id = _.id;
        _.id = 0;
        if (tf := unregisterTempfile(old_id)) {
            let owned = tf;
            owned.dropImpl();
        }
    }
}

/// A registered writable temporary file handle supporting I/O, closing, taking, and atomic persistence.
pub struct WritableHandle {
    pub id: usize;

    pub static fn new(
        alloc: std.mem.Allocator,
        containing_dir: []const u8,
        directory: ContainingDirectory,
        cleanup: AutoRemove,
    ): !WritableHandle {
        const id = try createRandomWritable(alloc, containing_dir, directory, cleanup, DEFAULT_TEMPFILE_MODE);
        return WritableHandle { id: id };
    }

    pub static fn newWithPermissions(
        alloc: std.mem.Allocator,
        containing_dir: []const u8,
        directory: ContainingDirectory,
        cleanup: AutoRemove,
        perm_mode: u32,
    ): !WritableHandle {
        const id = try createRandomWritable(alloc, containing_dir, directory, cleanup, perm_mode);
        return WritableHandle { id: id };
    }

    pub static fn at(
        alloc: std.mem.Allocator,
        path: []const u8,
        directory: ContainingDirectory,
        cleanup: AutoRemove,
    ): !WritableHandle {
        const id = try createAtPath(alloc, path, directory, cleanup, HandleMode.Writable, DEFAULT_TEMPFILE_MODE);
        return WritableHandle { id: id };
    }

    pub static fn atWithPermissions(
        alloc: std.mem.Allocator,
        path: []const u8,
        directory: ContainingDirectory,
        cleanup: AutoRemove,
        perm_mode: u32,
    ): !WritableHandle {
        const id = try createAtPath(alloc, path, directory, cleanup, HandleMode.Writable, perm_mode);
        return WritableHandle { id: id };
    }

    pub fn isAlive(): bool { return _.id != 0 and isRegistered(_.id); }

    pub fn pathCopy(alloc: std.mem.Allocator): ![]u8 {
        if (_.id == 0) return TempfileError.HandleUnavailable;
        const tf = unregisterTempfile(_.id) orelse return TempfileError.HandleUnavailable;
        const duped = unsafe { alloc.dupe(u8, tf.path) } catch {
            * = registerTempfile(_.id, tf);
            return TempfileError.OutOfMemory;
        };
        * = registerTempfile(_.id, tf);
        return duped;
    }

    pub fn write(*_, buf: []const u8): !usize {
        if (_.id == 0) return TempfileError.HandleUnavailable;
        const tf = unregisterTempfile(_.id) orelse return TempfileError.HandleUnavailable;
        const res = fdWrite(tf.fd, buf);
        * = registerTempfile(_.id, tf);
        return res;
    }

    pub fn writeAll(*_, buf: []const u8): !void {
        if (_.id == 0) return TempfileError.HandleUnavailable;
        const tf = unregisterTempfile(_.id) orelse return TempfileError.HandleUnavailable;
        const res = fdWriteAll(tf.fd, buf);
        * = registerTempfile(_.id, tf);
        try res;
    }

    pub fn read(*_, buf: []u8): !usize {
        if (_.id == 0) return TempfileError.HandleUnavailable;
        const tf = unregisterTempfile(_.id) orelse return TempfileError.HandleUnavailable;
        const res = fdRead(tf.fd, buf);
        * = registerTempfile(_.id, tf);
        return res;
    }

    pub fn flush(*_): !void {
        if (_.id == 0) return TempfileError.HandleUnavailable;
        const tf = unregisterTempfile(_.id) orelse return TempfileError.HandleUnavailable;
        const res = fdFlush(tf.fd);
        * = registerTempfile(_.id, tf);
        try res;
    }

    pub fn seek(*_, origin: SeekFrom, offset: i64): !u64 {
        if (_.id == 0) return TempfileError.HandleUnavailable;
        const tf = unregisterTempfile(_.id) orelse return TempfileError.HandleUnavailable;
        const res = fdSeek(tf.fd, origin, offset);
        * = registerTempfile(_.id, tf);
        return res;
    }

    pub fn close(*_): !ClosedHandle {
        if (_.id == 0) return TempfileError.HandleUnavailable;
        const cur_id = _.id;
        if (tf := unregisterTempfile(cur_id)) {
            let owned = tf;
            owned.closeFd();
            * = registerTempfile(cur_id, owned);
            _.id = 0;
            return ClosedHandle { id: cur_id };
        }
        return TempfileError.HandleUnavailable;
    }

    pub fn take(*_): NamedTempFile? {
        if (_.id == 0) return null;
        const old_id = _.id;
        _.id = 0;
        if (tf := unregisterTempfile(old_id)) {
            let owned = tf;
            return owned.intoNamedTempFile();
        }
        return null;
    }

    pub fn persist(*_, dest_path: []const u8): WritablePersistOutcome {
        if (_.id == 0) return WritablePersistOutcome { ok: true, fd: null, recovered_handle: null };
        const cur_id = _.id;
        if (tf := unregisterTempfile(cur_id)) {
            let owned = tf;
            const maybe_fd = owned.persist(dest_path) catch {
                * = registerTempfile(cur_id, owned);
                _.id = 0;
                return WritablePersistOutcome {
                    ok: false,
                    fd: null,
                    recovered_handle: WritableHandle { id: cur_id },
                };
            };
            _.id = 0;
            return WritablePersistOutcome { ok: true, fd: maybe_fd, recovered_handle: null };
        }
        _.id = 0;
        return WritablePersistOutcome { ok: true, fd: null, recovered_handle: null };
    }

    pub fn deinit(*_) {
        if (_.id == 0) return;
        const old_id = _.id;
        _.id = 0;
        if (tf := unregisterTempfile(old_id)) {
            let owned = tf;
            owned.dropImpl();
        }
    }
}
