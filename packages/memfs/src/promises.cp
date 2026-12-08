// packages/memfs/src/promises.cp
// FileHandle and FsPromises API mirroring Node.js `fs.promises`
// Migrated from @jsonjoy.com/fs-node/lib/FileHandle.js & FsPromises.js

const std = @import("std");
import {
    F_OK,
    DEFAULT_FILE_MODE,
    DEFAULT_DIR_MODE,
    Encoding,
    flagsToNumber,
} from "./constants.cp";
import { FsError } from "./errors.cp";
import { Stats, StatFs } from "./stats.cp";
import { Dirent, Dir } from "./dirent.cp";
import { Superblock } from "./superblock.cp";
import {
    StatOptions,
    ReaddirOptions,
    ReadFileOptions,
    OpendirOptions,
    GlobOptions,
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
} from "./volume_meta.cp";
import { ReadStream, ReadStreamOptions, WriteStream, WriteStreamOptions } from "./streams.cp";

/// High-level file handle returned by `FsPromises.open()`, mirroring Node.js `fs.promises.FileHandle`
pub struct FileHandle {
    pub sb: *Superblock,
    pub fd: i32,
    pub closed: bool,

    pub static fn init(sb: *Superblock, fd: i32): FileHandle {
        return FileHandle{
            .sb = sb,
            .fd = fd,
            .closed = false,
        };
    }

    pub fn getFd(): i32 {
        return _.fd;
    }

    pub fn isClosed(): bool {
        return _.closed;
    }

    pub fn stat(*_, bigint: bool): Stats! {
        if (_.closed) return FsError.EBADF;
        return sbFstatSync(_.sb, _.fd, bigint);
    }

    pub fn read(
        *_,
        buffer: []u8,
        offset: usize,
        length: usize,
        position: usize?,
    ): usize! {
        if (_.closed) return FsError.EBADF;
        return sbReadSync(_.sb, _.fd, buffer, offset, length, position);
    }

    pub fn readv(*_, buffers: []const []u8, position: usize?): usize! {
        if (_.closed) return FsError.EBADF;
        return sbReadvSync(_.sb, _.fd, buffers, position);
    }

    pub fn readFile(*_, enc: Encoding): ([]u8)! {
        if (_.closed) return FsError.EBADF;
        return sbReadFileFdSync(_.sb, _.fd, enc);
    }

    pub fn write(
        *_,
        buffer: []const u8,
        offset: usize,
        length: usize,
        position: usize?,
    ): usize! {
        if (_.closed) return FsError.EBADF;
        return sbWriteSync(_.sb, _.fd, buffer, offset, length, position);
    }

    pub fn writev(*_, buffers: []const []const u8, position: usize?): usize! {
        if (_.closed) return FsError.EBADF;
        return sbWritevSync(_.sb, _.fd, buffers, position);
    }

    pub fn writeFile(*_, data: []const u8): void! {
        if (_.closed) return FsError.EBADF;
        * = try sbWriteSync(_.sb, _.fd, data, 0, data.len, null);
    }

    pub fn appendFile(*_, data: []const u8): void! {
        if (_.closed) return FsError.EBADF;
        const st = try sbFstatSync(_.sb, _.fd, false);
        * = try sbWriteSync(_.sb, _.fd, data, 0, data.len, @intCast(st.size));
    }

    pub fn truncate(*_, new_len: usize): void! {
        if (_.closed) return FsError.EBADF;
        return sbFtruncateSync(_.sb, _.fd, new_len);
    }

    pub fn chmod(*_, mode: u32): void! {
        if (_.closed) return FsError.EBADF;
        return sbFchmodSync(_.sb, _.fd, mode);
    }

    pub fn chown(*_, uid: u32, gid: u32): void! {
        if (_.closed) return FsError.EBADF;
        return sbFchownSync(_.sb, _.fd, uid, gid);
    }

    pub fn utimes(*_, atime_ms: i64, mtime_ms: i64): void! {
        if (_.closed) return FsError.EBADF;
        return sbFutimesSync(_.sb, _.fd, atime_ms, mtime_ms);
    }

    pub fn sync(*_): void! {
        if (_.closed) return FsError.EBADF;
        return sbFsyncSync(_.sb, _.fd);
    }

    pub fn datasync(*_): void! {
        if (_.closed) return FsError.EBADF;
        return sbFdatasyncSync(_.sb, _.fd);
    }

    pub fn createReadStream(*_, opts: ReadStreamOptions): ReadStream! {
        if (_.closed) return FsError.EBADF;
        return ReadStream.init(_.sb, "", ReadStreamOptions{
            .flags = opts.flags,
            .encoding = opts.encoding,
            .fd = _.fd,
            .mode = opts.mode,
            .auto_close = opts.auto_close,
            .start = opts.start,
            .end = opts.end,
            .high_water_mark = opts.high_water_mark,
        });
    }

    pub fn createWriteStream(*_, opts: WriteStreamOptions): WriteStream! {
        if (_.closed) return FsError.EBADF;
        return WriteStream.init(_.sb, "", WriteStreamOptions{
            .flags = opts.flags,
            .encoding = opts.encoding,
            .fd = _.fd,
            .mode = opts.mode,
            .auto_close = opts.auto_close,
            .start = opts.start,
            .high_water_mark = opts.high_water_mark,
        });
    }

    pub fn close(*_): void! {
        if (_.closed) return;
        _.closed = true;
        return sbCloseSync(_.sb, _.fd);
    }
}

/// Promise-style filesystem facade mirroring Node.js `fs.promises` / `vol.promises`
pub struct FsPromises {
    pub sb: *Superblock,

    pub static fn init(sb: *Superblock): FsPromises {
        return FsPromises{ .sb = sb };
    }

    pub fn access(*_, path: []const u8, mode: u32): void! {
        return sbAccessSync(_.sb, path, mode);
    }

    pub fn open(*_, path: []const u8, flags: []const u8, mode: u32): FileHandle! {
        const fd = try sbOpenSync(_.sb, path, flags, mode);
        return FileHandle.init(_.sb, fd);
    }

    pub fn readFile(*_, path: []const u8, opts: ReadFileOptions): ([]u8)! {
        return sbReadFileSync(_.sb, path, opts);
    }

    pub fn readFileUtf8(*_, path: []const u8): ([]u8)! {
        return sbReadFileSync(_.sb, path, ReadFileOptions{ .encoding = Encoding.Utf8 });
    }

    pub fn writeFile(*_, path: []const u8, data: []const u8, opts: WriteFileOptions): void! {
        return sbWriteFileSync(_.sb, path, data, opts);
    }

    pub fn appendFile(*_, path: []const u8, data: []const u8, mode: u32): void! {
        return sbAppendFileSync(_.sb, path, data, mode);
    }

    pub fn stat(*_, path: []const u8, opts: StatOptions): (Stats?)! {
        return sbStatSync(_.sb, path, opts);
    }

    pub fn lstat(*_, path: []const u8, opts: StatOptions): (Stats?)! {
        return sbLstatSync(_.sb, path, opts);
    }

    pub fn statfs(*_, path: []const u8, bigint: bool): StatFs! {
        return sbStatfsSync(_.sb, path, bigint);
    }

    pub fn mkdir(*_, path: []const u8, opts: MkdirOptions): (([]u8)?)! {
        return sbMkdirSync(_.sb, path, opts);
    }

    pub fn rmdir(*_, path: []const u8, opts: RmdirOptions): void! {
        return sbRmdirSync(_.sb, path, opts);
    }

    pub fn rm(*_, path: []const u8, opts: RmOptions): void! {
        return sbRmSync(_.sb, path, opts);
    }

    pub fn readdir(*_, path: []const u8, opts: ReaddirOptions): std.ArrayListUnmanaged([]u8)! {
        return sbReaddirSync(_.sb, path, opts);
    }

    pub fn readdirWithFileTypes(*_, path: []const u8, opts: ReaddirOptions): std.ArrayListUnmanaged(Dirent)! {
        return sbReaddirWithFileTypesSync(_.sb, path, opts);
    }

    pub fn opendir(*_, path: []const u8, opts: OpendirOptions): Dir! {
        return sbOpendirSync(_.sb, path, opts);
    }

    pub fn unlink(*_, path: []const u8): void! {
        return sbUnlinkSync(_.sb, path);
    }

    pub fn rename(*_, old_path: []const u8, new_path: []const u8): void! {
        return sbRenameSync(_.sb, old_path, new_path);
    }

    pub fn copyFile(*_, src: []const u8, dest: []const u8, flags: u32): void! {
        return sbCopyFileSync(_.sb, src, dest, flags);
    }

    pub fn cp(*_, src: []const u8, dest: []const u8, opts: CpOptions): void! {
        return sbCpSync(_.sb, src, dest, opts);
    }

    pub fn link(*_, existing_path: []const u8, new_path: []const u8): void! {
        return sbLinkSync(_.sb, existing_path, new_path);
    }

    pub fn symlink(*_, target: []const u8, link_path: []const u8): void! {
        return sbSymlinkSync(_.sb, target, link_path);
    }

    pub fn readlink(*_, path: []const u8, enc: Encoding): ([]u8)! {
        return sbReadlinkSync(_.sb, path, enc);
    }

    pub fn realpath(*_, path: []const u8, enc: Encoding): ([]u8)! {
        return sbRealpathSync(_.sb, path, enc);
    }

    pub fn chmod(*_, path: []const u8, mode: u32): void! {
        return sbChmodSync(_.sb, path, mode);
    }

    pub fn lchmod(*_, path: []const u8, mode: u32): void! {
        return sbLchmodSync(_.sb, path, mode);
    }

    pub fn chown(*_, path: []const u8, uid: u32, gid: u32): void! {
        return sbChownSync(_.sb, path, uid, gid);
    }

    pub fn lchown(*_, path: []const u8, uid: u32, gid: u32): void! {
        return sbLchownSync(_.sb, path, uid, gid);
    }

    pub fn utimes(*_, path: []const u8, atime_ms: i64, mtime_ms: i64): void! {
        return sbUtimesSync(_.sb, path, atime_ms, mtime_ms);
    }

    pub fn lutimes(*_, path: []const u8, atime_ms: i64, mtime_ms: i64): void! {
        return sbLutimesSync(_.sb, path, atime_ms, mtime_ms);
    }

    pub fn truncate(*_, path: []const u8, new_len: usize): void! {
        return sbTruncateSync(_.sb, path, new_len);
    }

    pub fn mkdtemp(*_, prefix: []const u8): ([]u8)! {
        return sbMkdtempSync(_.sb, prefix);
    }

    pub fn glob(*_, pattern: []const u8, opts: GlobOptions): std.ArrayListUnmanaged([]u8)! {
        return sbGlobSync(_.sb, pattern, opts);
    }
}
