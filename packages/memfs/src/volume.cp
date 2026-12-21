// packages/memfs/src/volume.cp
// Unified Volume class/struct and MemFs facade (createFsFromVolume, memfs)
// Migrated from @jsonjoy.com/fs-node/lib/volume.js & memfs/lib/index.js

const std = @import("std");
import {
    F_OK,
    R_OK,
    W_OK,
    X_OK,
    DEFAULT_FILE_MODE,
    DEFAULT_DIR_MODE,
    Encoding,
    FsConstants,
    constants,
} from "./constants.cp";
import { FsError, SystemErrorInfo } from "./errors.cp";
import { Stats, StatFs } from "./stats.cp";
import { Dirent, Dir } from "./dirent.cp";
import { Superblock, SuperblockOptions } from "./superblock.cp";
import {
    StatOptions,
    ReaddirOptions,
    ReadFileOptions,
    OpendirOptions,
    GlobOptions,
    sbExistsSync,
    sbAccessSync,
    sbStatSync,
    sbLstatSync,
    sbFstatSync,
    sbStatfsSync,
    sbReadSync,
    sbReadvSync,
    sbReadFileSync,
    sbReadFileFdSync,
    sbReaddirSync,
    sbReaddirWithFileTypesSync,
    sbOpendirSync,
    sbReadlinkSync,
    sbRealpathSync,
    sbGlobSync,
} from "./volume_read.cp";
import {
    MkdirOptions,
    RmdirOptions,
    RmOptions,
    WriteFileOptions,
    CpOptions,
    sbOpenSync,
    sbOpenSyncFlags,
    sbCloseSync,
    sbWriteSync,
    sbWritevSync,
    sbWriteFileSync,
    sbAppendFileSync,
    sbMkdirSync,
    sbRmdirSync,
    sbRmSync,
    sbUnlinkSync,
    sbRenameSync,
    sbCopyFileSync,
    sbCpSync,
    sbMkdtempSync,
    sbTruncateSync,
    sbFtruncateSync,
} from "./volume_write.cp";
import {
    MountEntry,
    sbLinkSync,
    sbSymlinkSync,
    sbChmodSync,
    sbLchmodSync,
    sbFchmodSync,
    sbChownSync,
    sbLchownSync,
    sbFchownSync,
    sbUtimesSync,
    sbLutimesSync,
    sbFutimesSync,
    sbFsyncSync,
    sbFdatasyncSync,
    sbMountSync,
    sbToTreeString,
} from "./volume_meta.cp";
import {
    FlatJsonPair,
    DirectoryJson,
    sbFromJSON,
    sbToJSON,
    sbToJsonString,
    sbFromJsonString,
} from "./volume_json.cp";
import { ReadStream, ReadStreamOptions, WriteStream, WriteStreamOptions } from "./streams.cp";
import { FSWatcher, WatchOptions, StatWatcher, StatWatchOptions } from "./watcher.cp";
import { FsPromises, FileHandle } from "./promises.cp";

/// Primary in-memory POSIX filesystem volume matching `memfs.Volume`
pub struct Volume {
    pub sb: Superblock,

    /// Create an empty Volume with custom Superblock options
    pub static fn init(alloc: std.mem.Allocator, opts: SuperblockOptions): Volume! {
        return Volume{
            .sb = try Superblock.init(alloc, opts),
        };
    }

    /// Create an empty Volume with default options (cwd = "/")
    pub static fn initDefault(alloc: std.mem.Allocator): Volume! {
        return Volume{
            .sb = try Superblock.initDefault(alloc),
        };
    }

    /// Create a Volume pre-populated from flat `{ path: content | null }` entries
    pub static fn fromJSON(
        alloc: std.mem.Allocator,
        entries: []const FlatJsonPair,
        cwd: []const u8,
    ): Volume! {
        let vol = try Volume.init(alloc, SuperblockOptions{
            .cwd = if (cwd.len == 0) "/" else cwd,
        });
        errdefer vol.deinit();
        try vol.populateFromJSON(entries, cwd);
        return vol;
    }

    /// Create a Volume pre-populated from a flat or nested JSON object string
    pub static fn fromNestedJSON(
        alloc: std.mem.Allocator,
        json_text: []const u8,
        cwd: []const u8,
    ): Volume! {
        let vol = try Volume.init(alloc, SuperblockOptions{
            .cwd = if (cwd.len == 0) "/" else cwd,
        });
        errdefer vol.deinit();
        try vol.fromJsonString(json_text, cwd);
        return vol;
    }

    pub fn deinit(*_) {
        _.sb.deinit();
    }

    /// Reset volume back to an empty root "/"
    pub fn reset(*_): void! {
        return _.sb.reset();
    }

    // --- JSON & mounting ---

    pub fn populateFromJSON(*_, entries: []const FlatJsonPair, cwd: []const u8): void! {
        return sbFromJSON(*_.sb, entries, cwd);
    }

    pub fn fromJsonString(*_, json_text: []const u8, cwd: []const u8): void! {
        return sbFromJsonString(*_.sb, json_text, cwd);
    }

    pub fn toJSON(*_, paths: []const []const u8, as_relative_to: ([]const u8)?): DirectoryJson! {
        return sbToJSON(*_.sb, paths, as_relative_to);
    }

    pub fn toJsonString(*_): ([]u8)! {
        return sbToJsonString(*_.sb);
    }

    pub fn mountSync(*_, mount_point: []const u8, entries: []const MountEntry): void! {
        return sbMountSync(*_.sb, mount_point, entries);
    }

    pub fn toTreeString(*_, root_path: []const u8): ([]u8)! {
        return sbToTreeString(*_.sb, root_path);
    }

    // --- Descriptor I/O ---

    pub fn openSync(*_, path: []const u8, flag: []const u8, mode: u32): i32! {
        return sbOpenSync(*_.sb, path, flag, mode);
    }

    pub fn openSyncFlags(*_, path: []const u8, flags: u32, mode: u32): i32! {
        return sbOpenSyncFlags(*_.sb, path, flags, mode);
    }

    pub fn closeSync(*_, fd: i32): void! {
        return sbCloseSync(*_.sb, fd);
    }

    pub fn readSync(
        *_,
        fd: i32,
        buffer: []u8,
        offset: usize,
        length: usize,
        position: usize?,
    ): usize! {
        return sbReadSync(*_.sb, fd, buffer, offset, length, position);
    }

    pub fn readvSync(*_, fd: i32, buffers: []const []u8, position: usize?): usize! {
        return sbReadvSync(*_.sb, fd, buffers, position);
    }

    pub fn writeSync(
        *_,
        fd: i32,
        buffer: []const u8,
        offset: usize,
        length: usize,
        position: usize?,
    ): usize! {
        return sbWriteSync(*_.sb, fd, buffer, offset, length, position);
    }

    pub fn writevSync(*_, fd: i32, buffers: []const []const u8, position: usize?): usize! {
        return sbWritevSync(*_.sb, fd, buffers, position);
    }

    // --- Whole-file I/O ---

    pub fn readFileSync(*_, path: []const u8): ([]u8)! {
        return sbReadFileSync(*_.sb, path, ReadFileOptions{ .encoding = Encoding.Buffer });
    }

    pub fn readFileSyncWithOptions(*_, path: []const u8, opts: ReadFileOptions): ([]u8)! {
        return sbReadFileSync(*_.sb, path, opts);
    }

    pub fn readFileStringSync(*_, path: []const u8): ([]u8)! {
        return sbReadFileSync(*_.sb, path, ReadFileOptions{ .encoding = Encoding.Utf8 });
    }

    pub fn readFileFdSync(*_, fd: i32, enc: Encoding): ([]u8)! {
        return sbReadFileFdSync(*_.sb, fd, enc);
    }

    pub fn writeFileSync(*_, path: []const u8, data: []const u8): void! {
        return sbWriteFileSync(*_.sb, path, data, WriteFileOptions{});
    }

    pub fn writeFileSyncWithOptions(*_, path: []const u8, data: []const u8, opts: WriteFileOptions): void! {
        return sbWriteFileSync(*_.sb, path, data, opts);
    }

    pub fn appendFileSync(*_, path: []const u8, data: []const u8): void! {
        return sbAppendFileSync(*_.sb, path, data, DEFAULT_FILE_MODE);
    }

    // --- Existence, access & stats ---

    pub fn existsSync(*_, path: []const u8): bool {
        return sbExistsSync(*_.sb, path);
    }

    pub fn accessSync(*_, path: []const u8, mode: u32): void! {
        return sbAccessSync(*_.sb, path, mode);
    }

    pub fn statSync(*_, path: []const u8): Stats! {
        const res = try sbStatSync(*_.sb, path, StatOptions{});
        return res.?;
    }

    pub fn statSyncWithOptions(*_, path: []const u8, opts: StatOptions): (Stats?)! {
        return sbStatSync(*_.sb, path, opts);
    }

    pub fn lstatSync(*_, path: []const u8): Stats! {
        const res = try sbLstatSync(*_.sb, path, StatOptions{});
        return res.?;
    }

    pub fn lstatSyncWithOptions(*_, path: []const u8, opts: StatOptions): (Stats?)! {
        return sbLstatSync(*_.sb, path, opts);
    }

    pub fn fstatSync(*_, fd: i32): Stats! {
        return sbFstatSync(*_.sb, fd, false);
    }

    pub fn fstatBigIntSync(*_, fd: i32): Stats! {
        return sbFstatSync(*_.sb, fd, true);
    }

    pub fn statfsSync(*_, path: []const u8): StatFs! {
        return sbStatfsSync(*_.sb, path, false);
    }

    // --- Directories ---

    pub fn mkdirSync(*_, path: []const u8, opts: MkdirOptions): (([]u8)?)! {
        return sbMkdirSync(*_.sb, path, opts);
    }

    pub fn rmdirSync(*_, path: []const u8, opts: RmdirOptions): void! {
        return sbRmdirSync(*_.sb, path, opts);
    }

    pub fn rmSync(*_, path: []const u8, opts: RmOptions): void! {
        return sbRmSync(*_.sb, path, opts);
    }

    pub fn readdirSync(*_, path: []const u8, opts: ReaddirOptions): std.ArrayListUnmanaged([]u8)! {
        return sbReaddirSync(*_.sb, path, opts);
    }

    pub fn readdirWithFileTypesSync(
        *_,
        path: []const u8,
        opts: ReaddirOptions,
    ): std.ArrayListUnmanaged(Dirent)! {
        return sbReaddirWithFileTypesSync(*_.sb, path, opts);
    }

    pub fn opendirSync(*_, path: []const u8, opts: OpendirOptions): Dir! {
        return sbOpendirSync(*_.sb, path, opts);
    }

    pub fn mkdtempSync(*_, prefix: []const u8): ([]u8)! {
        return sbMkdtempSync(*_.sb, prefix);
    }

    // --- Mutations, links & copies ---

    pub fn unlinkSync(*_, path: []const u8): void! {
        return sbUnlinkSync(*_.sb, path);
    }

    pub fn renameSync(*_, old_path: []const u8, new_path: []const u8): void! {
        return sbRenameSync(*_.sb, old_path, new_path);
    }

    pub fn copyFileSync(*_, src: []const u8, dest: []const u8, flags: u32): void! {
        return sbCopyFileSync(*_.sb, src, dest, flags);
    }

    pub fn cpSync(*_, src: []const u8, dest: []const u8, opts: CpOptions): void! {
        return sbCpSync(*_.sb, src, dest, opts);
    }

    pub fn linkSync(*_, existing_path: []const u8, new_path: []const u8): void! {
        return sbLinkSync(*_.sb, existing_path, new_path);
    }

    pub fn symlinkSync(*_, target: []const u8, link_path: []const u8): void! {
        return sbSymlinkSync(*_.sb, target, link_path);
    }

    pub fn readlinkSync(*_, path: []const u8): ([]u8)! {
        return sbReadlinkSync(*_.sb, path, Encoding.Utf8);
    }

    pub fn realpathSync(*_, path: []const u8): ([]u8)! {
        return sbRealpathSync(*_.sb, path, Encoding.Utf8);
    }

    pub fn globSync(*_, pattern: []const u8, opts: GlobOptions): std.ArrayListUnmanaged([]u8)! {
        return sbGlobSync(*_.sb, pattern, opts);
    }

    // --- Permissions, ownership, timestamps & truncation ---

    pub fn chmodSync(*_, path: []const u8, mode: u32): void! {
        return sbChmodSync(*_.sb, path, mode);
    }

    pub fn lchmodSync(*_, path: []const u8, mode: u32): void! {
        return sbLchmodSync(*_.sb, path, mode);
    }

    pub fn fchmodSync(*_, fd: i32, mode: u32): void! {
        return sbFchmodSync(*_.sb, fd, mode);
    }

    pub fn chownSync(*_, path: []const u8, uid: u32, gid: u32): void! {
        return sbChownSync(*_.sb, path, uid, gid);
    }

    pub fn lchownSync(*_, path: []const u8, uid: u32, gid: u32): void! {
        return sbLchownSync(*_.sb, path, uid, gid);
    }

    pub fn fchownSync(*_, fd: i32, uid: u32, gid: u32): void! {
        return sbFchownSync(*_.sb, fd, uid, gid);
    }

    pub fn utimesSync(*_, path: []const u8, atime_ms: i64, mtime_ms: i64): void! {
        return sbUtimesSync(*_.sb, path, atime_ms, mtime_ms);
    }

    pub fn lutimesSync(*_, path: []const u8, atime_ms: i64, mtime_ms: i64): void! {
        return sbLutimesSync(*_.sb, path, atime_ms, mtime_ms);
    }

    pub fn futimesSync(*_, fd: i32, atime_ms: i64, mtime_ms: i64): void! {
        return sbFutimesSync(*_.sb, fd, atime_ms, mtime_ms);
    }

    pub fn truncateSync(*_, path: []const u8, new_len: usize): void! {
        return sbTruncateSync(*_.sb, path, new_len);
    }

    pub fn ftruncateSync(*_, fd: i32, new_len: usize): void! {
        return sbFtruncateSync(*_.sb, fd, new_len);
    }

    pub fn fsyncSync(*_, fd: i32): void! {
        return sbFsyncSync(*_.sb, fd);
    }

    pub fn fdatasyncSync(*_, fd: i32): void! {
        return sbFdatasyncSync(*_.sb, fd);
    }

    // --- Streams, Watchers & Promises ---

    pub fn createReadStream(*_, path: []const u8, opts: ReadStreamOptions): ReadStream! {
        return ReadStream.init(*_.sb, path, opts);
    }

    pub fn createWriteStream(*_, path: []const u8, opts: WriteStreamOptions): WriteStream! {
        return WriteStream.init(*_.sb, path, opts);
    }

    pub fn watch(*_, path: []const u8, opts: WatchOptions): FSWatcher! {
        return FSWatcher.init(*_.sb, path, opts);
    }

    pub fn watchFile(*_, path: []const u8, opts: StatWatchOptions): StatWatcher! {
        return StatWatcher.init(*_.sb, path, opts);
    }

    pub fn promises(*_): FsPromises {
        return FsPromises.init(*_.sb);
    }

    // --- Diagnostics & metadata ---

    pub fn getLastError(*_): (&SystemErrorInfo)? {
        return _.sb.getLastError();
    }

    pub fn inodeCount(): usize {
        return _.sb.inodeCount();
    }

    pub fn linkCount(): usize {
        return _.sb.linkCount();
    }

    pub fn openFdCount(): usize {
        return _.sb.openFdCount();
    }

    pub fn getCwd(): []const u8 {
        return _.sb.getCwd();
    }

    pub fn setCwd(*_, new_cwd: []const u8): void! {
        return _.sb.setCwd(new_cwd);
    }
}

/// Drop-in `fs`-like facade bound to a `*Volume`, mirroring `createFsFromVolume(vol)`
pub struct MemFs {
    pub vol: *Volume,
    pub constants: FsConstants,
    pub f_ok: u32,
    pub r_ok: u32,
    pub w_ok: u32,
    pub x_ok: u32,

    pub static fn init(vol: *Volume): MemFs {
        return MemFs{
            .vol = vol,
            .constants = constants,
            .f_ok = F_OK,
            .r_ok = R_OK,
            .w_ok = W_OK,
            .x_ok = X_OK,
        };
    }

    pub fn promises(*_): FsPromises {
        return _.vol.promises();
    }

    pub fn existsSync(*_, path: []const u8): bool {
        return _.vol.existsSync(path);
    }

    pub fn accessSync(*_, path: []const u8, mode: u32): void! {
        return _.vol.accessSync(path, mode);
    }

    pub fn readFileSync(*_, path: []const u8): ([]u8)! {
        return _.vol.readFileSync(path);
    }

    pub fn readFileStringSync(*_, path: []const u8): ([]u8)! {
        return _.vol.readFileStringSync(path);
    }

    pub fn writeFileSync(*_, path: []const u8, data: []const u8): void! {
        return _.vol.writeFileSync(path, data);
    }

    pub fn appendFileSync(*_, path: []const u8, data: []const u8): void! {
        return _.vol.appendFileSync(path, data);
    }

    pub fn statSync(*_, path: []const u8): Stats! {
        return _.vol.statSync(path);
    }

    pub fn lstatSync(*_, path: []const u8): Stats! {
        return _.vol.lstatSync(path);
    }

    pub fn fstatSync(*_, fd: i32): Stats! {
        return _.vol.fstatSync(fd);
    }

    pub fn statfsSync(*_, path: []const u8): StatFs! {
        return _.vol.statfsSync(path);
    }

    pub fn mkdirSync(*_, path: []const u8, opts: MkdirOptions): (([]u8)?)! {
        return _.vol.mkdirSync(path, opts);
    }

    pub fn rmdirSync(*_, path: []const u8, opts: RmdirOptions): void! {
        return _.vol.rmdirSync(path, opts);
    }

    pub fn rmSync(*_, path: []const u8, opts: RmOptions): void! {
        return _.vol.rmSync(path, opts);
    }

    pub fn readdirSync(*_, path: []const u8, opts: ReaddirOptions): std.ArrayListUnmanaged([]u8)! {
        return _.vol.readdirSync(path, opts);
    }

    pub fn readdirWithFileTypesSync(*_, path: []const u8, opts: ReaddirOptions): std.ArrayListUnmanaged(Dirent)! {
        return _.vol.readdirWithFileTypesSync(path, opts);
    }

    pub fn opendirSync(*_, path: []const u8, opts: OpendirOptions): Dir! {
        return _.vol.opendirSync(path, opts);
    }

    pub fn openSync(*_, path: []const u8, flag: []const u8, mode: u32): i32! {
        return _.vol.openSync(path, flag, mode);
    }

    pub fn closeSync(*_, fd: i32): void! {
        return _.vol.closeSync(fd);
    }

    pub fn readSync(*_, fd: i32, buffer: []u8, offset: usize, length: usize, position: usize?): usize! {
        return _.vol.readSync(fd, buffer, offset, length, position);
    }

    pub fn writeSync(*_, fd: i32, buffer: []const u8, offset: usize, length: usize, position: usize?): usize! {
        return _.vol.writeSync(fd, buffer, offset, length, position);
    }

    pub fn unlinkSync(*_, path: []const u8): void! {
        return _.vol.unlinkSync(path);
    }

    pub fn renameSync(*_, old_path: []const u8, new_path: []const u8): void! {
        return _.vol.renameSync(old_path, new_path);
    }

    pub fn copyFileSync(*_, src: []const u8, dest: []const u8, flags: u32): void! {
        return _.vol.copyFileSync(src, dest, flags);
    }

    pub fn cpSync(*_, src: []const u8, dest: []const u8, opts: CpOptions): void! {
        return _.vol.cpSync(src, dest, opts);
    }

    pub fn linkSync(*_, existing_path: []const u8, new_path: []const u8): void! {
        return _.vol.linkSync(existing_path, new_path);
    }

    pub fn symlinkSync(*_, target: []const u8, link_path: []const u8): void! {
        return _.vol.symlinkSync(target, link_path);
    }

    pub fn readlinkSync(*_, path: []const u8): ([]u8)! {
        return _.vol.readlinkSync(path);
    }

    pub fn realpathSync(*_, path: []const u8): ([]u8)! {
        return _.vol.realpathSync(path);
    }

    pub fn chmodSync(*_, path: []const u8, mode: u32): void! {
        return _.vol.chmodSync(path, mode);
    }

    pub fn chownSync(*_, path: []const u8, uid: u32, gid: u32): void! {
        return _.vol.chownSync(path, uid, gid);
    }

    pub fn utimesSync(*_, path: []const u8, atime_ms: i64, mtime_ms: i64): void! {
        return _.vol.utimesSync(path, atime_ms, mtime_ms);
    }

    pub fn truncateSync(*_, path: []const u8, new_len: usize): void! {
        return _.vol.truncateSync(path, new_len);
    }

    pub fn mkdtempSync(*_, prefix: []const u8): ([]u8)! {
        return _.vol.mkdtempSync(prefix);
    }

    pub fn globSync(*_, pattern: []const u8, opts: GlobOptions): std.ArrayListUnmanaged([]u8)! {
        return _.vol.globSync(pattern, opts);
    }

    pub fn createReadStream(*_, path: []const u8, opts: ReadStreamOptions): ReadStream! {
        return _.vol.createReadStream(path, opts);
    }

    pub fn createWriteStream(*_, path: []const u8, opts: WriteStreamOptions): WriteStream! {
        return _.vol.createWriteStream(path, opts);
    }

    pub fn watch(*_, path: []const u8, opts: WatchOptions): FSWatcher! {
        return _.vol.watch(path, opts);
    }

    pub fn watchFile(*_, path: []const u8, opts: StatWatchOptions): StatWatcher! {
        return _.vol.watchFile(path, opts);
    }
}

/// Bind a `MemFs` facade to an existing `Volume`
pub fn createFsFromVolume(vol: *Volume): MemFs {
    return MemFs.init(vol);
}

/// Owned bundle returned by `memfs()` containing a heap-allocated `Volume` and its bound `MemFs`
pub struct MemFsInstance {
    pub alloc: std.mem.Allocator,
    pub vol: *Volume,
    pub fs: MemFs,

    pub fn deinit(*_) {
        _.vol.deinit();
        unsafe { _.alloc.destroy(_.vol); }
    }
}

/// Convenience factory mirroring `memfs(json, cwd)` from npm `memfs@4.80.1`
pub fn memfs(
    alloc: std.mem.Allocator,
    entries: []const FlatJsonPair,
    cwd: []const u8,
): MemFsInstance! {
    let vol_ptr = try unsafe { alloc.create(Volume) };
    errdefer { unsafe { alloc.destroy(vol_ptr); } }
    vol_ptr.* = try Volume.fromJSON(alloc, entries, cwd);
    return MemFsInstance{
        .alloc = alloc,
        .vol = vol_ptr,
        .fs = createFsFromVolume(vol_ptr),
    };
}

/// Convenience factory creating a `MemFsInstance` from a flat or nested JSON object string
pub fn memfsFromJsonString(
    alloc: std.mem.Allocator,
    json_text: []const u8,
    cwd: []const u8,
): MemFsInstance! {
    let vol_ptr = try unsafe { alloc.create(Volume) };
    errdefer { unsafe { alloc.destroy(vol_ptr); } }
    vol_ptr.* = try Volume.fromNestedJSON(alloc, json_text, cwd);
    return MemFsInstance{
        .alloc = alloc,
        .vol = vol_ptr,
        .fs = createFsFromVolume(vol_ptr),
    };
}
