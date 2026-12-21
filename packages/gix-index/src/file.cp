// On-disk Git index File wrapper (open/at/write/verifyIntegrity/verifyEntries & split-index dissolve) (crates.io/gix-index@0.59.0)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { Kind as HashKind, ObjectId } from "gix-hash";
import { TreeLookupFn } from "./extensions_tree.cp";
import {
    Version,
    IndexError,
    IndexErrorKind,
    FileTime,
    ByteRange,
    rfindByte,
    emptyMutBytes,
} from "./version.cp";
import { Entry, Flags } from "./entry.cp";
import { Metadata, SharedPermissions } from "./fs.cp";
import { Link } from "./extensions.cp";
import { State } from "./state.cp";
import { DecodeOptions, decodeStateFromBytes, verifyBytesChecksum } from "./decode.cp";
import { WriteOptions, WriteResult, writeIndexBytes } from "./write.cp";

/// Result of opening or initializing a `File`.
pub struct FileResult {
    pub ok: bool,
    pub file: File,
    pub err: IndexError,
}

/// An index file backed by a filesystem path and optional trailing checksum.
/// Mirrors `gix_index::File`.
pub struct File {
    /// The decoded or mutable in-memory index state.
    pub state: State,
    /// Owned filesystem path where this index was read from or will be written to.
    pub file_path: []u8,
    /// Trailing checksum over the file bytes (or `null` if never written / `skip_hash`).
    pub checksum_val: ObjectId?,

    /// Construct a `File` from an existing `State` and `target_path`, with `checksum = null`.
    pub static fn fromState(alloc: std.mem.Allocator, state: State, target_path: []const u8): !File {
        return File{
            state: state,
            file_path: try unsafe { alloc.dupe(u8, target_path) },
            checksum_val: null,
        };
    }

    /// Free all heap memory owned by this `File` (including its `State` and `path`).
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.state.deinit(alloc);
        if (_.file_path.len > 0) unsafe { alloc.free(_.file_path); }
        _.file_path = emptyMutBytes();
    }

    /// Open and decode a Git index file at `path`.
    /// If `skip_hash` is `false`, verifies the trailing SHA-1/SHA-256 checksum before decoding.
    /// Automatically dissolves a `link` split-index extension if present.
    /// Mirrors `gix_index::File::at`.
    pub static fn at(
        alloc: std.mem.Allocator,
        target_path: []const u8,
        object_hash: HashKind,
        skip_hash: bool,
        options: DecodeOptions,
    ): FileResult {
        const zpath = alloc.dupeSentinel(u8, target_path, 0) catch {
            return fileErr(object_hash, IndexErrorKind.OutOfMemory, "Could not allocate index path");
        };
        defer { unsafe { alloc.free(zpath); } }
        const rc = std.posix.system.open(zpath.ptr, .{ .ACCMODE = .RDONLY }, @as(std.posix.mode_t, 0));
        if (rc < 0) {
            const kind = if (std.posix.errno(rc) == .NOENT) IndexErrorKind.NotFound else IndexErrorKind.IoError;
            return fileErr(object_hash, kind, "Could not open index file");
        }
        const fd: std.posix.fd_t = @as(std.posix.fd_t, @intCast(rc));
        defer { * = std.posix.system.close(fd); }

        const meta_res = Metadata.fromFd(fd);
        const mtime = if (meta_res.ok) (meta_res.value.modified() ?? FileTime.now()) else FileTime.now();

        let data_buf: std.ArrayList(u8) = .empty;
        defer data_buf.deinit(alloc);
        if (!readAllFromFd(alloc, fd, &data_buf)) {
            return fileErr(object_hash, IndexErrorKind.IoError, "Could not read index file");
        }
        const data = data_buf.items;

        if (!skip_hash && data.len >= object_hash.lenInBytes()) {
            const hash_err = verifyBytesChecksum(data, object_hash);
            if (hash_err.isErr()) return FileResult{ ok: false, file: emptyFile(object_hash), err: hash_err };
        }

        const decoded = decodeStateFromBytes(alloc, data, mtime, object_hash, options);
        if (!decoded.ok) return FileResult{ ok: false, file: emptyFile(object_hash), err: decoded.err };

        const owned_path = unsafe { alloc.dupe(u8, target_path) } catch {
            let st = decoded.state;
            st.deinit(alloc);
            return fileErr(object_hash, IndexErrorKind.OutOfMemory, "Could not allocate index path");
        };

        let file = File{
            state: decoded.state,
            file_path: owned_path,
            checksum_val: decoded.checksum,
        };

        if (link_val := file.state.takeLink()) {
            let link_mut = link_val;
            defer link_mut.deinit(alloc);
            const dis_err = dissolveLinkInto(alloc, link_mut, &file, object_hash, skip_hash, options);
            if (dis_err.isErr()) {
                file.deinit(alloc);
                return FileResult{ ok: false, file: emptyFile(object_hash), err: dis_err };
            }
        }

        return FileResult{ ok: true, file: file, err: IndexError.ok() };
    }

    /// Alias for `File.at`.
    pub static fn open(
        alloc: std.mem.Allocator,
        target_path: []const u8,
        object_hash: HashKind,
        skip_hash: bool,
        options: DecodeOptions,
    ): FileResult {
        return File.at(alloc, target_path, object_hash, skip_hash, options);
    }

    /// Open the index at `target_path`, or return a new empty in-memory `File` if it does not exist.
    /// Mirrors `gix_index::File::at_or_default`.
    pub static fn atOrDefault(
        alloc: std.mem.Allocator,
        target_path: []const u8,
        object_hash: HashKind,
        skip_hash: bool,
        options: DecodeOptions,
    ): FileResult {
        const res = File.at(alloc, target_path, object_hash, skip_hash, options);
        if (res.ok) return res;
        if (res.err.kind == IndexErrorKind.NotFound) {
            const f = File.fromState(alloc, State.new(object_hash), target_path) catch {
                return FileResult{
                    ok: false,
                    file: emptyFile(object_hash),
                    err: IndexError.fail(IndexErrorKind.OutOfMemory, "Could not allocate default index file"),
                };
            };
            return FileResult{
                ok: true,
                file: f,
                err: IndexError.ok(),
            };
        }
        return res;
    }

    /// Return the path associated with this index file.
    pub fn path(): []const u8 {
        return _.file_path;
    }

    /// Update the path to which `write()` will persist this index.
    pub fn setPath(*_, alloc: std.mem.Allocator, new_path: []const u8): !void {
        const dup = try unsafe { alloc.dupe(u8, new_path) };
        if (_.file_path.len > 0) unsafe { alloc.free(_.file_path); }
        _.file_path = dup;
    }

    /// Return the last read or written checksum, or `null` if omitted/unsaved.
    pub fn checksum(): ObjectId? {
        return _.checksum_val;
    }

    /// Serialize this index (including trailing checksum) into `out`.
    pub fn writeTo(alloc: std.mem.Allocator, out: *std.ArrayList(u8), options: WriteOptions): WriteResult {
        return writeIndexBytes(alloc, _.state, out, options);
    }

    /// Persist this index atomically to `_.file_path` via `<path>.lock` + rename,
    /// updating `state.version` and `checksum_val`.
    pub fn write(
        *_,
        alloc: std.mem.Allocator,
        options: WriteOptions,
        permissions: SharedPermissions,
    ): IndexError {
        * = permissions;
        let buf: std.ArrayList(u8) = .empty;
        defer buf.deinit(alloc);

        const wres = writeIndexBytes(alloc, _.state, &buf, options);
        if (!wres.ok) return wres.err;

        // Build `<path>.lock` path.
        let lock_path = OwnedBytes.init(alloc);
        lock_path.appendSlice(_.file_path) catch {
            return IndexError.fail(IndexErrorKind.OutOfMemory, "Out of memory allocating lock path");
        };
        lock_path.appendSlice(".lock") catch {
            return IndexError.fail(IndexErrorKind.OutOfMemory, "Out of memory allocating lock path");
        };

        const zlock = alloc.dupeSentinel(u8, lock_path.items, 0) catch {
            return IndexError.fail(IndexErrorKind.OutOfMemory, "Out of memory allocating lock path");
        };
        defer { unsafe { alloc.free(zlock); } }
        const lrc = std.posix.system.open(
            zlock.ptr,
            .{ .ACCMODE = .WRONLY, .CREAT = true, .EXCL = true },
            permissions.fileMode(),
        );
        if (lrc < 0) {
            return IndexError.fail(IndexErrorKind.IoError, "Could not acquire lock file for index");
        }
        const lock_fd: std.posix.fd_t = @as(std.posix.fd_t, @intCast(lrc));
        if (!writeAllToFd(lock_fd, buf.items)) {
            * = std.posix.system.close(lock_fd);
            * = std.posix.system.unlink(zlock.ptr);
            return IndexError.fail(IndexErrorKind.IoError, "Could not write index lock file");
        }
        * = std.posix.system.close(lock_fd);

        if (!renamePath(alloc, lock_path.items, _.file_path)) {
            * = std.posix.system.unlink(zlock.ptr);
            return IndexError.fail(IndexErrorKind.IoError, "Could not commit index lock file");
        }

        _.state.version = wres.version;
        _.checksum_val = if (wres.checksum.isNull()) null else wres.checksum;
        return IndexError.ok();
    }

    /// Verify on-disk integrity by re-reading `_.file_path` and checking its hash against `_.checksum_val`.
    /// Mirrors `gix_index::File::verify_integrity`.
    pub fn verifyIntegrity(alloc: std.mem.Allocator): IndexError {
        if (_.checksum_val == null) return IndexError.ok();
        const expected = _.checksum_val.?;

        const zpath = alloc.dupeSentinel(u8, _.file_path, 0) catch {
            return IndexError.fail(IndexErrorKind.OutOfMemory, "Out of memory allocating index path");
        };
        defer { unsafe { alloc.free(zpath); } }
        const rc = std.posix.system.open(zpath.ptr, .{ .ACCMODE = .RDONLY }, @as(std.posix.mode_t, 0));
        if (rc < 0) {
            return IndexError.fail(IndexErrorKind.IoError, "Could not open index file to verify integrity");
        }
        const fd: std.posix.fd_t = @as(std.posix.fd_t, @intCast(rc));
        defer { * = std.posix.system.close(fd); }

        let data_buf: std.ArrayList(u8) = .empty;
        defer data_buf.deinit(alloc);
        if (!readAllFromFd(alloc, fd, &data_buf)) {
            return IndexError.fail(IndexErrorKind.IoError, "Could not read index file to verify integrity");
        }
        const data = data_buf.items;

        const hash_len = expected.kind().lenInBytes();
        if (data.len < hash_len) {
            return IndexError.fail(IndexErrorKind.InvalidTrailer, "Index file shorter than checksum");
        }
        const err = verifyBytesChecksum(data, expected.kind());
        if (err.isErr()) return err;

        const disk_tail_opt = ObjectId.tryFromBytes(data[data.len - hash_len..]);
        if (disk_tail_opt == null) {
            return IndexError.fail(IndexErrorKind.InvalidTrailer, "Invalid trailing checksum on disk");
        }
        const disk_tail = disk_tail_opt.?;
        if (!disk_tail.eql(expected)) {
            return IndexError.fail(IndexErrorKind.ChecksumMismatch, "On-disk index checksum does not match in-memory checksum");
        }
        return IndexError.ok();
    }

    /// Verify entry sort ordering.
    pub fn verifyEntries(): IndexError {
        return _.state.verifyEntries();
    }

    /// Verify extension structural consistency.
    pub fn verifyExtensions(): IndexError {
        return _.state.verifyExtensions();
    }

    /// Verify extensions against an object store lookup callback.
    pub fn verifyExtensionsWithLookup(ctx: *anyopaque, lookup: TreeLookupFn): IndexError {
        return _.state.verifyExtensionsWithLookup(ctx, lookup);
    }
}

fn emptyFile(object_hash: HashKind): File {
    return File{
        state: State.new(object_hash),
        file_path: emptyMutBytes(),
        checksum_val: null,
    };
}

fn fileErr(object_hash: HashKind, kind: IndexErrorKind, detail: []const u8): FileResult {
    return FileResult{ ok: false, file: emptyFile(object_hash), err: IndexError.fail(kind, detail) };
}

fn readAllFromFd(alloc: std.mem.Allocator, fd: std.posix.fd_t, out: *std.ArrayList(u8)): bool {
    let chunk: [16384]u8 = @splat(0);
    while (true) {
        const n = std.posix.system.read(fd, &chunk, chunk.len);
        if (n < 0) return false;
        if (n == 0) return true;
        out.appendSlice(alloc, chunk[0..@as(usize, @intCast(n))]) catch return false;
    }
}

fn writeAllToFd(fd: std.posix.fd_t, data: []const u8): bool {
    let off: usize = 0;
    while (off < data.len) {
        const n = std.posix.system.write(fd, data[off..].ptr, data.len - off);
        if (n <= 0) return false;
        off += @as(usize, @intCast(n));
    }
    return true;
}

fn renamePath(alloc: std.mem.Allocator, src: []const u8, dst: []const u8): bool {
    const zs = alloc.dupeSentinel(u8, src, 0) catch return false;
    defer { unsafe { alloc.free(zs); } }
    const zd = alloc.dupeSentinel(u8, dst, 0) catch return false;
    defer { unsafe { alloc.free(zd); } }
    return std.posix.system.rename(zs.ptr, zd.ptr) == 0;
}

// ---------------------------------------------------------------------------
// Split-index `link` extension dissolution
// ---------------------------------------------------------------------------

struct ReplaceCtx {
    shared_entries: []Entry,
    split_entries: []const Entry,
    split_entry_index: usize,
    err: IndexError,
}

fn linkReplaceCb(ctx: *ReplaceCtx, replace_index: usize): bool {
    if (replace_index >= ctx.shared_entries.len) {
        ctx.err = IndexError.fail(
            IndexErrorKind.CorruptExtension,
            "replace bitmap index exceeds shared index length",
        );
        return false;
    }
    if (ctx.shared_entries[replace_index].flags.contains(Flags.REMOVE)) {
        ctx.err = IndexError.fail(
            IndexErrorKind.CorruptExtension,
            "entry is marked as both replace and delete",
        );
        return false;
    }
    if (ctx.split_entry_index >= ctx.split_entries.len) {
        ctx.err = IndexError.fail(
            IndexErrorKind.CorruptExtension,
            "replace bitmap length exceeds split index length",
        );
        return false;
    }
    const split_e = ctx.split_entries[ctx.split_entry_index];
    if (!split_e.path.isEmpty()) {
        ctx.err = IndexError.fail(
            IndexErrorKind.CorruptExtension,
            "paths in split index replacement entries should be empty",
        );
        return false;
    }
    if (ctx.shared_entries[replace_index].path.isEmpty()) {
        ctx.err = IndexError.fail(
            IndexErrorKind.CorruptExtension,
            "paths in shared index entries being replaced should not be empty",
        );
        return false;
    }
    ctx.shared_entries[replace_index].stat = split_e.stat;
    ctx.shared_entries[replace_index].id = split_e.id;
    ctx.shared_entries[replace_index].flags = split_e.flags;
    ctx.shared_entries[replace_index].mode = split_e.mode;
    ctx.split_entry_index += 1;
    return true;
}

struct DeleteCtx {
    shared_entries: []Entry,
    err: IndexError,
}

fn linkDeleteCb(ctx: *DeleteCtx, delete_index: usize): bool {
    if (delete_index >= ctx.shared_entries.len) {
        ctx.err = IndexError.fail(
            IndexErrorKind.CorruptExtension,
            "delete bitmap index exceeds shared index length",
        );
        return false;
    }
    ctx.shared_entries[delete_index].flags.insert(Flags.REMOVE);
    return true;
}

/// Dissolve a split-index `Link` extension into `split_index` by loading `sharedindex.<hex>`
/// from the same directory, applying replace/delete bitmaps, appending new entries, and sorting.
/// Mirrors `gix_index::extension::Link::dissolve_into`.
pub fn dissolveLinkInto(
    alloc: std.mem.Allocator,
    link: Link,
    split_index: *File,
    object_hash: HashKind,
    skip_hash: bool,
    options: DecodeOptions,
): IndexError {
    // Construct `<parent>/sharedindex.<hex>` path.
    let shared_path = OwnedBytes.init(alloc);

    const slash_opt = rfindByte(split_index.file_path, '/');
    if (slash_opt != null) {
        shared_path.appendSlice(split_index.file_path[0..slash_opt.? + 1]) catch {
            return IndexError.fail(IndexErrorKind.OutOfMemory, "Out of memory building shared index path");
        };
    }
    shared_path.appendSlice("sharedindex.") catch {
        return IndexError.fail(IndexErrorKind.OutOfMemory, "Out of memory building shared index path");
    };
    let hex_buf: [64]u8 = @splat(0);
    const hex = link.shared_index_checksum.hexToBuf(&hex_buf);
    shared_path.appendSlice(hex) catch {
        return IndexError.fail(IndexErrorKind.OutOfMemory, "Out of memory building shared index path");
    };

    const shared_opts = DecodeOptions{
        thread_limit: options.thread_limit,
        min_extension_block_in_bytes_for_threading: options.min_extension_block_in_bytes_for_threading,
        expected_checksum: link.shared_index_checksum,
        alloc_limit_bytes: options.alloc_limit_bytes,
    };
    const shared_res = File.at(alloc, shared_path.items, object_hash, skip_hash, shared_opts);
    if (!shared_res.ok) return shared_res.err;
    let shared_file = shared_res.file;
    defer shared_file.deinit(alloc);

    if (link.bitmaps != null) {
        const bm = link.bitmaps.?;
        let rep_ctx = ReplaceCtx{
            shared_entries: shared_file.state.entries_list.items,
            split_entries: split_index.state.entries_list.items,
            split_entry_index: 0,
            err: IndexError.ok(),
        };
        const rep_ok = bm.replace.forEachSetBit(ReplaceCtx, &rep_ctx, linkReplaceCb);
        if (rep_ctx.err.isErr()) return rep_ctx.err;
        if (!rep_ok) {
            return IndexError.fail(IndexErrorKind.CorruptExtension, "replace bitmap is malformed");
        }

        // Append remaining non-replacement entries from split_index into shared_file.
        const split_backing = split_index.state.path_backing_buf.items;
        let si = rep_ctx.split_entry_index;
        while (si < split_index.state.entries_list.items.len) {
            let e = split_index.state.entries_list.items[si];
            const p = e.pathIn(split_backing);
            const new_start = shared_file.state.path_backing_buf.items.len;
            shared_file.state.path_backing_buf.appendSlice(alloc, p) catch {
                return IndexError.fail(IndexErrorKind.OutOfMemory, "Out of memory merging split index paths");
            };
            e.path = ByteRange.new(new_start, shared_file.state.path_backing_buf.items.len);
            shared_file.state.entries_list.append(alloc, e) catch {
                return IndexError.fail(IndexErrorKind.OutOfMemory, "Out of memory merging split index entries");
            };
            si += 1;
        }

        // Apply delete bitmap.
        let del_ctx = DeleteCtx{
            shared_entries: shared_file.state.entries_list.items,
            err: IndexError.ok(),
        };
        const del_ok = bm.delete.forEachSetBit(DeleteCtx, &del_ctx, linkDeleteCb);
        if (del_ctx.err.isErr()) return del_ctx.err;
        if (!del_ok) {
            return IndexError.fail(IndexErrorKind.CorruptExtension, "delete bitmap is malformed");
        }

        // Retain entries not marked REMOVE.
        let write_i: usize = 0;
        let read_i: usize = 0;
        while (read_i < shared_file.state.entries_list.items.len) {
            const e = shared_file.state.entries_list.items[read_i];
            if (!e.flags.contains(Flags.REMOVE)) {
                shared_file.state.entries_list.items[write_i] = e;
                write_i += 1;
            }
            read_i += 1;
        }
        shared_file.state.entries_list.items.len = write_i;

        // Sort merged entries and swap into split_index.
        shared_file.state.sortEntries();

        split_index.state.entries_list.deinit(alloc);
        split_index.state.path_backing_buf.deinit(alloc);
        split_index.state.entries_list = shared_file.state.entries_list;
        split_index.state.path_backing_buf = shared_file.state.path_backing_buf;
        shared_file.state.entries_list = .empty;
        shared_file.state.path_backing_buf = .empty;
    }

    return IndexError.ok();
}
