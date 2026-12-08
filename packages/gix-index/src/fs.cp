// Filesystem metadata abstraction matching Git's stat semantics (crates.io/gix-index@0.59.0)
const std = @import("std");
import { FileTime, IndexError, IndexErrorKind } from "./version.cp";

/// POSIX file type mask and constants matching `<sys/stat.h>`.
pub const S_IFMT: u32 = 0o170000;
pub const S_IFDIR: u32 = 0o040000;
pub const S_IFREG: u32 = 0o100000;
pub const S_IFLNK: u32 = 0o120000;
pub const S_IXUSR: u32 = 0o000100;

/// Repository file-sharing permission policy (mirrors `gix_fs::SharedPermissions`).
pub enum SharedPermissions {
    /// Use the process umask without group/world sharing adjustments.
    None,
    /// Make files group-readable/writable (`0660`).
    Group,
    /// Make files group-writable and world-readable (`0664`).
    All,
    /// Make files world-readable/writable (`0666`).
    World,
    /// Explicit POSIX file mode bits.
    Custom,

    pub fn fileMode(): u32 {
        return switch (_) {
            SharedPermissions.None => 0o644,
            SharedPermissions.Group => 0o660,
            SharedPermissions.All => 0o664,
            SharedPermissions.World => 0o666,
            SharedPermissions.Custom => 0o644,
        };
    }
}

/// Result of reading filesystem `Metadata`.
pub struct MetadataResult {
    pub ok: bool = false,
    pub value: Metadata = Metadata{},
    pub err: IndexError = IndexError.ok(),
}

/// Normalized `(secs, nsecs)` timestamp pair.
pub struct NormalizedTime {
    pub secs: i64 = 0,
    pub nsecs: u32 = 0,
}

/// Normalize platform-specific `(secs, nsecs)` pairs (including pre-epoch negative nanos)
/// into standard Unix `(secs, nsecs)` with `0 <= nsecs < 1_000_000_000`.
pub fn normalizeSecsNanos(secs_in: i64, nanos_in: i64): NormalizedTime? {
    let secs = secs_in;
    let nanos = nanos_in;
    if (nanos < 0) {
        if (nanos <= -1_000_000_000) return null;
        if (secs == std.math.minInt(i64)) return null;
        secs -= 1;
        nanos += 1_000_000_000;
    }
    if (nanos >= 1_000_000_000) {
        const extra = @divTrunc(nanos, 1_000_000_000);
        secs += extra;
        nanos = @rem(nanos, 1_000_000_000);
    }
    if (nanos < 0) return null;
    return NormalizedTime{
        secs: secs,
        nsecs: @as(u32, @intCast(nanos)),
    };
}

/// Filesystem metadata mirroring `gix_index::fs::Metadata`.
///
/// Captures Unix `ctime` (inode change time, matching Git's behavior rather than birth time),
/// `mtime`, `dev`, `ino`, `uid`, `gid`, `size`, and POSIX `mode`.
pub struct Metadata {
    /// POSIX `st_mode` (file type + permission bits).
    pub st_mode: u32 = 0,
    /// File size in bytes.
    pub st_size: u64 = 0,
    /// Device identifier (`st_dev`).
    pub st_dev: u64 = 0,
    /// Inode number (`st_ino`).
    pub st_ino: u64 = 0,
    /// Owner user ID (`st_uid`).
    pub st_uid: u32 = 0,
    /// Owner group ID (`st_gid`).
    pub st_gid: u32 = 0,
    /// Modification time seconds since Unix epoch.
    pub mtime_secs: i64 = 0,
    /// Modification time nanoseconds (`0..=999_999_999`).
    pub mtime_nsecs: u32 = 0,
    /// Status-change time (`ctime`) seconds since Unix epoch.
    pub ctime_secs: i64 = 0,
    /// Status-change time (`ctime`) nanoseconds (`0..=999_999_999`).
    pub ctime_nsecs: u32 = 0,
    /// Whether `mtime` was populated.
    pub has_mtime: bool = false,
    /// Whether `ctime` was populated.
    pub has_ctime: bool = false,

    /// Construct `Metadata` directly from raw POSIX stat fields (useful for synthetic tests and custom platforms).
    pub static fn fromRaw(
        st_mode: u32,
        st_size: u64,
        st_dev: u64,
        st_ino: u64,
        st_uid: u32,
        st_gid: u32,
        mtime: FileTime,
        ctime: FileTime,
    ): Metadata {
        return Metadata{
            st_mode: st_mode,
            st_size: st_size,
            st_dev: st_dev,
            st_ino: st_ino,
            st_uid: st_uid,
            st_gid: st_gid,
            mtime_secs: mtime.secs,
            mtime_nsecs: mtime.nsecs,
            ctime_secs: ctime.secs,
            ctime_nsecs: ctime.nsecs,
            has_mtime: true,
            has_ctime: true,
        };
    }

    /// Convert a `std.os.linux.Statx` into `Metadata`.
    pub static fn fromStatx(stx: std.os.linux.Statx): Metadata {
        const norm_mt = normalizeSecsNanos(@as(i64, @intCast(stx.mtime.sec)), @as(i64, @intCast(stx.mtime.nsec)));
        const norm_ct = normalizeSecsNanos(@as(i64, @intCast(stx.ctime.sec)), @as(i64, @intCast(stx.ctime.nsec)));
        return Metadata{
            st_mode: @as(u32, stx.mode),
            st_size: stx.size,
            st_dev: (@as(u64, stx.dev_major) << 32) | @as(u64, stx.dev_minor),
            st_ino: stx.ino,
            st_uid: stx.uid,
            st_gid: stx.gid,
            mtime_secs: if (norm_mt != null) norm_mt.?.secs else 0,
            mtime_nsecs: if (norm_mt != null) norm_mt.?.nsecs else 0,
            ctime_secs: if (norm_ct != null) norm_ct.?.secs else 0,
            ctime_nsecs: if (norm_ct != null) norm_ct.?.nsecs else 0,
            has_mtime: norm_mt != null,
            has_ctime: norm_ct != null,
        };
    }

    /// Obtain filesystem metadata at `path` without following symbolic links (`lstat`).
    pub static fn fromPathNoFollow(path: []const u8): MetadataResult {
        if (path.len >= 4096) return MetadataResult{ ok: false, value: Metadata{}, err: IndexError.fail(IndexErrorKind.IoError, "Path too long") };
        let buf: [4096]u8 = @splat(0);
        if (path.len > 0) @memcpy(buf[0..path.len], path);
        let stx: std.os.linux.Statx = std.mem.zeroes(std.os.linux.Statx);
        const mask = std.os.linux.STATX{ .TYPE = true, .MODE = true, .UID = true, .GID = true, .MTIME = true, .CTIME = true, .INO = true, .SIZE = true };
        if (std.os.linux.statx(std.os.linux.AT.FDCWD, buf[0..path.len :0].ptr, std.os.linux.AT.SYMLINK_NOFOLLOW, mask, &stx) != 0) {
            return MetadataResult{ ok: false, value: Metadata{}, err: IndexError.fail(IndexErrorKind.IoError, "Could not lstat path") };
        }
        return MetadataResult{ ok: true, value: Metadata.fromStatx(stx), err: IndexError.ok() };
    }

    /// Obtain filesystem metadata from an open POSIX file descriptor (`fstat`).
    pub static fn fromFd(fd: std.posix.fd_t): MetadataResult {
        let stx: std.os.linux.Statx = std.mem.zeroes(std.os.linux.Statx);
        const mask = std.os.linux.STATX{ .TYPE = true, .MODE = true, .UID = true, .GID = true, .MTIME = true, .CTIME = true, .INO = true, .SIZE = true };
        const empty_z: [:0]const u8 = "";
        if (std.os.linux.statx(fd, empty_z.ptr, std.os.linux.AT.EMPTY_PATH, mask, &stx) != 0) {
            return MetadataResult{ ok: false, value: Metadata{}, err: IndexError.fail(IndexErrorKind.IoError, "Could not fstat file") };
        }
        return MetadataResult{ ok: true, value: Metadata.fromStatx(stx), err: IndexError.ok() };
    }

    /// Return `true` if the metadata belongs to a directory.
    pub fn isDir(): bool {
        return (_.st_mode & S_IFMT) == S_IFDIR;
    }

    /// Return `true` if this is a regular file (executable or not).
    pub fn isFile(): bool {
        return (_.st_mode & S_IFMT) == S_IFREG;
    }

    /// Return `true` if this is a symbolic link.
    pub fn isSymlink(): bool {
        return (_.st_mode & S_IFMT) == S_IFLNK;
    }

    /// Return `true` if this is a regular file with the owner executable bit set.
    pub fn isExecutable(): bool {
        return (_.st_mode & S_IFMT) == S_IFREG && (_.st_mode & S_IXUSR) == S_IXUSR;
    }

    /// Return the size of the file in bytes.
    pub fn len(): u64 {
        return _.st_size;
    }

    /// Return the device ID on which the file resides.
    pub fn dev(): u64 {
        return _.st_dev;
    }

    /// Return the inode ID tracking the file.
    pub fn ino(): u64 {
        return _.st_ino;
    }

    /// Return the owner user ID of the file.
    pub fn uid(): u32 {
        return _.st_uid;
    }

    /// Return the owner group ID of the file.
    pub fn gid(): u32 {
        return _.st_gid;
    }

    /// Return the modification time as a `FileTime`, if available.
    pub fn modified(): FileTime? {
        if (!_.has_mtime) return null;
        return FileTime.fromUnixSecsNanos(_.mtime_secs, _.mtime_nsecs);
    }

    /// Return the inode change time (`ctime`) as a `FileTime`, if available.
    pub fn created(): FileTime? {
        if (!_.has_ctime) return null;
        return FileTime.fromUnixSecsNanos(_.ctime_secs, _.ctime_nsecs);
    }
}
