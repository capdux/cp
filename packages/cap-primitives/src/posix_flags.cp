// POSIX open/at/resolve flags, OpenHow (Linux openat2), ModeBits, and raw stat conversion
// (mirrors src/rustix/fs/oflags.rs & src/rustix/fs/metadata_ext.rs).
const std = @import("std");
import { CapIoError } from "./errors.cp";
import { FileType, Metadata, OpenOptions, Permissions } from "./fs_types.cp";
import { SystemTime, Timespec } from "./time.cp";

/// POSIX `open`/`openat` flags bitmask (`O_*` on Linux x86_64/aarch64).
pub struct OFlags {
    bits: u32 = 0;

    pub const RDONLY: u32 = 0o0;
    pub const WRONLY: u32 = 0o1;
    pub const RDWR: u32 = 0o2;
    pub const ACCMODE: u32 = 0o3;
    pub const CREAT: u32 = 0o100;
    pub const EXCL: u32 = 0o200;
    pub const NOCTTY: u32 = 0o400;
    pub const TRUNC: u32 = 0o1000;
    pub const APPEND: u32 = 0o2000;
    pub const NONBLOCK: u32 = 0o4000;
    pub const DSYNC: u32 = 0o10000;
    pub const DIRECT: u32 = 0o40000;
    pub const LARGEFILE: u32 = 0o100000;
    pub const DIRECTORY: u32 = 0o200000;
    pub const NOFOLLOW: u32 = 0o400000;
    pub const NOATIME: u32 = 0o1000000;
    pub const CLOEXEC: u32 = 0o2000000;
    pub const SYNC: u32 = 0o4010000;
    pub const PATH: u32 = 0o10000000;
    pub const TMPFILE: u32 = 0o20200000;

    pub static fn empty(): OFlags {
        return .{ .bits = 0 };
    }

    pub static fn fromBits(bits: u32): OFlags {
        return .{ .bits = bits };
    }

    pub fn rawBits(): u32 {
        return _.bits;
    }

    pub fn contains(mask: u32): bool {
        return (_.bits & mask) == mask;
    }

    pub fn with(mask: u32): OFlags {
        return .{ .bits = _.bits | mask };
    }

    pub fn without(mask: u32): OFlags {
        return .{ .bits = _.bits & (~mask) };
    }

    pub fn isReadOnly(): bool {
        return (_.bits & ACCMODE) == RDONLY;
    }

    pub fn isWriteOnly(): bool {
        return (_.bits & ACCMODE) == WRONLY;
    }

    pub fn isReadWrite(): bool {
        return (_.bits & ACCMODE) == RDWR;
    }

    pub fn isCreate(): bool {
        return _.contains(CREAT);
    }

    pub fn isExcl(): bool {
        return _.contains(EXCL);
    }

    pub fn isTrunc(): bool {
        return _.contains(TRUNC);
    }

    pub fn isAppend(): bool {
        return _.contains(APPEND);
    }

    pub fn isDirectory(): bool {
        return _.contains(DIRECTORY);
    }

    pub fn isNoFollow(): bool {
        return _.contains(NOFOLLOW);
    }

    pub fn isCloexec(): bool {
        return _.contains(CLOEXEC);
    }

    pub fn isPathOnly(): bool {
        return _.contains(PATH);
    }

    pub fn eql(other: OFlags): bool {
        return _.bits == other.bits;
    }
}

/// POSIX `*at()` flags (`AT_*`).
pub struct AtFlags {
    bits: u32 = 0;

    pub const SYMLINK_NOFOLLOW: u32 = 0x100;
    pub const REMOVEDIR: u32 = 0x200;
    pub const SYMLINK_FOLLOW: u32 = 0x400;
    pub const NO_AUTOMOUNT: u32 = 0x800;
    pub const EMPTY_PATH: u32 = 0x1000;
    pub const EACCESS: u32 = 0x200;

    pub static fn empty(): AtFlags {
        return .{ .bits = 0 };
    }

    pub static fn fromBits(bits: u32): AtFlags {
        return .{ .bits = bits };
    }

    pub fn rawBits(): u32 {
        return _.bits;
    }

    pub fn contains(mask: u32): bool {
        return (_.bits & mask) == mask;
    }

    pub fn with(mask: u32): AtFlags {
        return .{ .bits = _.bits | mask };
    }
}

/// Linux `openat2` resolve flags (`RESOLVE_*`).
pub struct ResolveFlags {
    bits: u64 = 0;

    /// Block mount-point crossings (including bind mounts).
    pub const NO_XDEV: u64 = 0x01;
    /// Block traversal through procfs-style magic-links.
    pub const NO_MAGICLINKS: u64 = 0x02;
    /// Block traversal through all symlinks (including magic-links).
    pub const NO_SYMLINKS: u64 = 0x04;
    /// Do not permit the path resolution to succeed if any component escapes `dirfd`.
    pub const BENEATH: u64 = 0x08;
    /// Treat `dirfd` as the root directory during resolution (chroot-like).
    pub const IN_ROOT: u64 = 0x10;
    /// Only complete if resolution can be performed entirely from cached VFS state.
    pub const CACHED: u64 = 0x20;

    pub static fn empty(): ResolveFlags {
        return .{ .bits = 0 };
    }

    pub static fn beneathDefault(): ResolveFlags {
        return .{ .bits = BENEATH | NO_MAGICLINKS };
    }

    pub static fn strictBeneath(): ResolveFlags {
        return .{ .bits = BENEATH | NO_MAGICLINKS | NO_SYMLINKS | NO_XDEV };
    }

    pub static fn fromBits(bits: u64): ResolveFlags {
        return .{ .bits = bits };
    }

    pub fn rawBits(): u64 {
        return _.bits;
    }

    pub fn contains(mask: u64): bool {
        return (_.bits & mask) == mask;
    }

    pub fn with(mask: u64): ResolveFlags {
        return .{ .bits = _.bits | mask };
    }

    pub fn isBeneath(): bool {
        return _.contains(BENEATH);
    }

    pub fn blocksMagicLinks(): bool {
        return _.contains(NO_MAGICLINKS);
    }

    pub fn blocksSymlinks(): bool {
        return _.contains(NO_SYMLINKS);
    }
}

/// Linux `struct open_how` layout used by `openat2(2)`.
pub struct OpenHow {
    flags: u64 = 0;
    mode: u64 = 0;
    resolve: u64 = 0;

    pub static fn init(oflags: OFlags, mode: u32, resolve: ResolveFlags): OpenHow {
        const effective_mode: u64 = if (oflags.isCreate() || oflags.contains(OFlags.TMPFILE))
            @as(u64, mode & 0o7777)
        else
            0;
        return .{
            .flags = @as(u64, oflags.rawBits()),
            .mode = effective_mode,
            .resolve = resolve.rawBits(),
        };
    }

    pub fn isValid(): bool {
        const creating = (_.flags & @as(u64, OFlags.CREAT | OFlags.TMPFILE)) != 0;
        if (!creating && _.mode != 0) {
            return false;
        }
        if ((_.mode & (~@as(u64, 0o7777))) != 0) {
            return false;
        }
        return true;
    }
}

/// POSIX permission mode bits (`S_I*`).
pub struct ModeBits {
    bits: u32 = 0;

    pub const RUSR: u32 = 0o400;
    pub const WUSR: u32 = 0o200;
    pub const XUSR: u32 = 0o100;
    pub const RWXU: u32 = 0o700;
    pub const RGRP: u32 = 0o040;
    pub const WGRP: u32 = 0o020;
    pub const XGRP: u32 = 0o010;
    pub const RWXG: u32 = 0o070;
    pub const ROTH: u32 = 0o004;
    pub const WOTH: u32 = 0o002;
    pub const XOTH: u32 = 0o001;
    pub const RWXO: u32 = 0o007;
    pub const SUID: u32 = 0o4000;
    pub const SGID: u32 = 0o2000;
    pub const SVTX: u32 = 0o1000;
    pub const ALL_PERMS: u32 = 0o7777;

    pub static fn fromBits(bits: u32): ModeBits {
        return .{ .bits = bits & ALL_PERMS };
    }

    pub fn rawBits(): u32 {
        return _.bits;
    }

    pub fn isOwnerReadable(): bool {
        return (_.bits & RUSR) != 0;
    }

    pub fn isOwnerWritable(): bool {
        return (_.bits & WUSR) != 0;
    }

    pub fn isOwnerExecutable(): bool {
        return (_.bits & XUSR) != 0;
    }

    pub fn isSetUid(): bool {
        return (_.bits & SUID) != 0;
    }

    pub fn isSetGid(): bool {
        return (_.bits & SGID) != 0;
    }

    pub fn isSticky(): bool {
        return (_.bits & SVTX) != 0;
    }

    pub fn toPermissions(): Permissions {
        return Permissions.fromMode(_.bits);
    }
}

/// Translate `OpenOptions` into POSIX `OFlags` (mirrors `rustix/fs/oflags.rs::compute_oflags`).
pub fn computeOFlags(opts: OpenOptions): OFlags! {
    if (!opts.validate()) {
        return CapIoError.InvalidInput;
    }
    let flags: u32 = OFlags.CLOEXEC | OFlags.NOCTTY;

    if (opts.read && (opts.write || opts.append)) {
        flags |= OFlags.RDWR;
    } else if (opts.write || opts.append) {
        flags |= OFlags.WRONLY;
    } else {
        flags |= OFlags.RDONLY;
    }

    if (opts.append) flags |= OFlags.APPEND;
    if (opts.truncate) flags |= OFlags.TRUNC;
    if (opts.create) flags |= OFlags.CREAT;
    if (opts.create_new) flags |= (OFlags.CREAT | OFlags.EXCL);
    if (opts.dir_required) flags |= OFlags.DIRECTORY;
    if (!opts.follow.shouldFollow()) flags |= OFlags.NOFOLLOW;
    if (opts.sync_flag) flags |= OFlags.SYNC;
    if (opts.dsync_flag) flags |= OFlags.DSYNC;
    if (opts.nonblock_flag) flags |= OFlags.NONBLOCK;
    flags |= opts.custom_flags;

    return OFlags.fromBits(flags);
}

/// Portable representation of a POSIX `stat` structure.
pub struct PosixStatRaw {
    dev: u64 = 0;
    ino: u64 = 0;
    mode: u32 = 0;
    nlink: u64 = 1;
    uid: u32 = 0;
    gid: u32 = 0;
    rdev: u64 = 0;
    size: i64 = 0;
    blksize: i64 = 4096;
    blocks: i64 = 0;
    atime: Timespec = .{};
    mtime: Timespec = .{};
    ctime: Timespec = .{};

    pub fn toMetadata(): Metadata {
        const ft = FileType.fromPosixMode(_.mode);
        const perms = Permissions.fromMode(_.mode & 0o7777);
        const sz: u64 = if (_.size < 0) 0 else @intCast(_.size);
        const bs: u64 = if (_.blksize <= 0) 4096 else @intCast(_.blksize);
        const blks: u64 = if (_.blocks < 0) 0 else @intCast(_.blocks);
        return .{
            .file_type = ft,
            .len = sz,
            .permissions = perms,
            .modified = SystemTime.fromTimespec(_.mtime),
            .accessed = SystemTime.fromTimespec(_.atime),
            .created = SystemTime.fromTimespec(_.ctime),
            .dev = _.dev,
            .ino = _.ino,
            .mode = _.mode,
            .nlink = _.nlink,
            .uid = _.uid,
            .gid = _.gid,
            .rdev = _.rdev,
            .blksize = bs,
            .blocks = blks,
        };
    }

    pub static fn fromZigStat(st: std.os.linux.Statx): PosixStatRaw {
        const dev: u64 = (@as(u64, st.dev_major) << 32) | @as(u64, st.dev_minor);
        const rdev: u64 = (@as(u64, st.rdev_major) << 32) | @as(u64, st.rdev_minor);
        return .{
            .dev = dev,
            .ino = st.ino,
            .mode = @as(u32, st.mode),
            .nlink = @as(u64, st.nlink),
            .uid = st.uid,
            .gid = st.gid,
            .rdev = rdev,
            .size = @intCast(st.size),
            .blksize = @intCast(st.blksize),
            .blocks = @intCast(st.blocks),
            .atime = Timespec.init(@intCast(st.atime.sec), @intCast(st.atime.nsec)),
            .mtime = Timespec.init(@intCast(st.mtime.sec), @intCast(st.mtime.nsec)),
            .ctime = Timespec.init(@intCast(st.ctime.sec), @intCast(st.ctime.nsec)),
        };
    }
}

/// Convert a Zig `std.Io.File.Stat` into a `cap-primitives` `Metadata`.
pub fn metadataFromZigFileStat(st: std.Io.File.Stat): Metadata {
    const ft: FileType = switch (st.kind) {
        .file => FileType.file(),
        .directory => FileType.dir(),
        .sym_link => FileType.symlink(),
        .block_device => .{ .kind = .block_device },
        .character_device => .{ .kind = .char_device },
        .named_pipe => .{ .kind = .fifo },
        .unix_domain_socket => .{ .kind = .socket },
        else => .{ .kind = .unknown },
    };
    const mode_u32: u32 = @intCast(st.permissions.toMode());
    const at_ns: i128 = if (a := st.atime) a.nanoseconds else 0;
    return .{
        .file_type = ft,
        .len = st.size,
        .permissions = Permissions.fromMode(mode_u32 & 0o7777),
        .modified = SystemTime.fromUnixNanos(st.mtime.nanoseconds),
        .accessed = SystemTime.fromUnixNanos(at_ns),
        .created = SystemTime.fromUnixNanos(st.ctime.nanoseconds),
        .dev = 0,
        .ino = st.inode,
        .mode = mode_u32,
        .nlink = 1,
        .uid = 0,
        .gid = 0,
        .rdev = 0,
        .blksize = 4096,
        .blocks = (st.size + 511) / 512,
    };
}
