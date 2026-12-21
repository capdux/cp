// Core capability filesystem data types (mirrors fs/file_type.rs, permissions.rs, metadata.rs, open_options.rs, dir_options.rs, dir_entry.rs).
const std = @import("std");
import { SystemTime, SystemTimeSpec } from "./time.cp";

/// Policy for whether symlink indirection should be followed on the final path component.
pub const FollowSymlinks = enum(u8) {
    /// Follow symbolic links on the final path component.
    yes,
    /// Do not follow symbolic links on the final path component (`O_NOFOLLOW` / `AT_SYMLINK_NOFOLLOW`).
    no,

    pub fn shouldFollow(): bool {
        return _ == .yes;
    }
};

/// File type classification matching `cap_primitives::fs::FileType` + `FileTypeExt`.
pub const FileTypeKind = enum(u8) {
    file,
    dir,
    symlink,
    block_device,
    char_device,
    fifo,
    socket,
    unknown,
};

pub struct FileType {
    kind: FileTypeKind = .unknown;

    pub static fn file(): FileType {
        return .{ .kind = .file };
    }

    pub static fn dir(): FileType {
        return .{ .kind = .dir };
    }

    pub static fn symlink(): FileType {
        return .{ .kind = .symlink };
    }

    pub static fn fromPosixMode(mode: u32): FileType {
        const fmt = mode & 0o170000;
        return switch (fmt) {
            0o100000 => .{ .kind = .file },
            0o040000 => .{ .kind = .dir },
            0o120000 => .{ .kind = .symlink },
            0o060000 => .{ .kind = .block_device },
            0o020000 => .{ .kind = .char_device },
            0o010000 => .{ .kind = .fifo },
            0o140000 => .{ .kind = .socket },
            else => .{ .kind = .unknown },
        };
    }

    pub fn isFile(): bool {
        return _.kind == .file;
    }

    pub fn isDir(): bool {
        return _.kind == .dir;
    }

    pub fn isSymlink(): bool {
        return _.kind == .symlink;
    }

    pub fn isBlockDevice(): bool {
        return _.kind == .block_device;
    }

    pub fn isCharDevice(): bool {
        return _.kind == .char_device;
    }

    pub fn isFifo(): bool {
        return _.kind == .fifo;
    }

    pub fn isSocket(): bool {
        return _.kind == .socket;
    }

    pub fn eql(other: FileType): bool {
        return _.kind == other.kind;
    }
}

/// File permissions matching `cap_primitives::fs::Permissions` + `PermissionsExt`.
pub struct Permissions {
    mode: u32 = 0o644;

    pub static fn fromMode(mode: u32): Permissions {
        return .{ .mode = mode & 0o7777 };
    }

    pub static fn defaultFile(): Permissions {
        return .{ .mode = 0o666 };
    }

    pub static fn defaultDir(): Permissions {
        return .{ .mode = 0o777 };
    }

    pub fn readonly(): bool {
        return (_.mode & 0o222) == 0;
    }

    pub fn setReadonly(*_, readonly_flag: bool) {
        if (readonly_flag) {
            _.mode = _.mode & (~@as(u32, 0o222));
        } else {
            _.mode = _.mode | 0o200;
        }
    }

    pub fn unixMode(): u32 {
        return _.mode;
    }

    pub fn setMode(*_, mode: u32) {
        _.mode = mode & 0o7777;
    }

    pub fn eql(other: Permissions): bool {
        return _.mode == other.mode;
    }
}

/// File metadata matching `cap_primitives::fs::Metadata` + `MetadataExt`.
pub struct Metadata {
    file_type: FileType = .{};
    len: u64 = 0;
    permissions: Permissions = .{};
    modified: SystemTime? = null;
    accessed: SystemTime? = null;
    created: SystemTime? = null;
    dev: u64 = 0;
    ino: u64 = 0;
    mode: u32 = 0;
    nlink: u64 = 1;
    uid: u32 = 0;
    gid: u32 = 0;
    rdev: u64 = 0;
    blksize: u64 = 4096;
    blocks: u64 = 0;

    pub fn fileType(): FileType {
        return _.file_type;
    }

    pub fn isDir(): bool {
        return _.file_type.isDir();
    }

    pub fn isFile(): bool {
        return _.file_type.isFile();
    }

    pub fn isSymlink(): bool {
        return _.file_type.isSymlink();
    }

    pub fn size(): u64 {
        return _.len;
    }

    pub fn perms(): Permissions {
        return _.permissions;
    }

    pub fn modifiedTime(): SystemTime? {
        return _.modified;
    }

    pub fn accessedTime(): SystemTime? {
        return _.accessed;
    }

    pub fn createdTime(): SystemTime? {
        return _.created;
    }

    pub fn isSameFile(other: Metadata): bool {
        return _.dev == other.dev && _.ino == other.ino && _.ino != 0;
    }
}

/// File open configuration matching `cap_primitives::fs::OpenOptions`.
pub struct OpenOptions {
    read: bool = false;
    write: bool = false;
    append: bool = false;
    truncate: bool = false;
    create: bool = false;
    create_new: bool = false;
    follow: FollowSymlinks = .yes;
    dir_required: bool = false;
    sync_flag: bool = false;
    dsync_flag: bool = false;
    nonblock_flag: bool = false;
    mode: u32 = 0o666;
    custom_flags: u32 = 0;

    pub static fn init(): OpenOptions {
        return .{};
    }

    pub static fn readOnly(): OpenOptions {
        return .{ .read = true };
    }

    pub static fn writeCreate(): OpenOptions {
        return .{ .write = true, .create = true, .truncate = true };
    }

    pub static fn readWriteCreate(): OpenOptions {
        return .{ .read = true, .write = true, .create = true };
    }

    pub fn setRead(*_, v: bool): *OpenOptions {
        _.read = v;
        return _;
    }

    pub fn setWrite(*_, v: bool): *OpenOptions {
        _.write = v;
        return _;
    }

    pub fn setAppend(*_, v: bool): *OpenOptions {
        _.append = v;
        return _;
    }

    pub fn setTruncate(*_, v: bool): *OpenOptions {
        _.truncate = v;
        return _;
    }

    pub fn setCreate(*_, v: bool): *OpenOptions {
        _.create = v;
        return _;
    }

    pub fn setCreateNew(*_, v: bool): *OpenOptions {
        _.create_new = v;
        return _;
    }

    pub fn setFollow(*_, policy: FollowSymlinks): *OpenOptions {
        _.follow = policy;
        return _;
    }

    pub fn setDirRequired(*_, v: bool): *OpenOptions {
        _.dir_required = v;
        return _;
    }

    pub fn setMode(*_, mode: u32): *OpenOptions {
        _.mode = mode & 0o7777;
        return _;
    }

    pub fn setSync(*_, v: bool): *OpenOptions {
        _.sync_flag = v;
        return _;
    }

    pub fn setDsync(*_, v: bool): *OpenOptions {
        _.dsync_flag = v;
        return _;
    }

    pub fn setNonblock(*_, v: bool): *OpenOptions {
        _.nonblock_flag = v;
        return _;
    }

    pub fn setCustomFlags(*_, flags: u32): *OpenOptions {
        _.custom_flags = flags;
        return _;
    }

    /// Validate logical consistency of the open flags (matching `std::fs::OpenOptions` rules).
    pub fn validate(): bool {
        if (!_.read && !_.write && !_.append && !_.dir_required) {
            return false;
        }
        if (_.truncate && !_.write) {
            return false;
        }
        if ((_.create || _.create_new) && !_.write && !_.append) {
            return false;
        }
        return true;
    }
}

/// Directory creation options matching `cap_primitives::fs::DirOptions`.
pub struct DirOptions {
    mode: u32 = 0o777;

    pub static fn init(): DirOptions {
        return .{ .mode = 0o777 };
    }

    pub fn setMode(*_, mode: u32): *DirOptions {
        _.mode = mode & 0o7777;
        return _;
    }

    pub fn unixMode(): u32 {
        return _.mode;
    }
}

/// Recursive directory creation builder matching `cap_primitives::fs::DirBuilder`.
pub struct DirBuilder {
    recursive: bool = false;
    options: DirOptions = DirOptions.init();

    pub static fn init(): DirBuilder {
        return .{};
    }

    pub fn setRecursive(*_, v: bool): *DirBuilder {
        _.recursive = v;
        return _;
    }

    pub fn setMode(*_, mode: u32): *DirBuilder {
        * = _.options.setMode(mode);
        return _;
    }

    pub fn isRecursive(): bool {
        return _.recursive;
    }

    pub fn unixMode(): u32 {
        return _.options.unixMode();
    }
}

/// POSIX file access advice hints matching `cap_primitives::fs::Advice`.
pub const Advice = enum(u8) {
    normal,
    sequential,
    random,
    will_need,
    dont_need,
    no_reuse,
};

/// File access mode check mask (`F_OK`, `R_OK`, `W_OK`, `X_OK`).
pub struct AccessMode {
    read: bool = false;
    write: bool = false;
    execute: bool = false;

    pub static fn existsOnly(): AccessMode {
        return .{};
    }

    pub static fn readOnly(): AccessMode {
        return .{ .read = true };
    }

    pub static fn readWrite(): AccessMode {
        return .{ .read = true, .write = true };
    }

    pub fn toPosixMask(): u32 {
        let mask: u32 = 0;
        if (_.read) mask |= 4;
        if (_.write) mask |= 2;
        if (_.execute) mask |= 1;
        return mask;
    }
}

/// Timestamp update specification for `setTimes`.
pub struct FileTimes {
    atime: SystemTimeSpec? = null;
    mtime: SystemTimeSpec? = null;

    pub static fn init(): FileTimes {
        return .{};
    }

    pub fn setAccessed(*_, spec: SystemTimeSpec): *FileTimes {
        _.atime = spec;
        return _;
    }

    pub fn setModified(*_, spec: SystemTimeSpec): *FileTimes {
        _.mtime = spec;
        return _;
    }
}

/// Owned entry yielded by `ReadDir` (mirrors `cap_primitives::fs::DirEntry`).
pub struct DirEntry {
    name: []u8;
    file_type: FileType;
    ino: u64;

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.name); }
    }

    pub fn fileName(): []const u8 {
        return _.name;
    }

    pub fn fileType(): FileType {
        return _.file_type;
    }

    pub fn inode(): u64 {
        return _.ino;
    }
}

/// Directory listing iterator (mirrors `cap_primitives::fs::ReadDir`).
pub struct ReadDir {
    allocator: std.mem.Allocator;
    entries: std.ArrayListUnmanaged(DirEntry);
    index: usize;

    pub static fn init(allocator: std.mem.Allocator): ReadDir {
        return .{
            .allocator = allocator,
            .entries = .empty,
            .index = 0,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.entries.items[i].deinit(_.allocator);
            i += 1;
        }
        _.entries.deinit(_.allocator);
    }

    pub fn append(*_, name: []const u8, file_type: FileType, ino: u64): void! {
        const dup = try unsafe { _.allocator.dupe(u8, name) };
        try _.entries.append(_.allocator, .{
            .name = dup,
            .file_type = file_type,
            .ino = ino,
        });
    }

    pub fn next(*_): DirEntry? {
        if (_.index >= _.entries.items.len) {
            return null;
        }
        const entry = _.entries.items[_.index];
        _.index += 1;
        return entry;
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    pub fn remaining(): usize {
        return _.entries.items.len - _.index;
    }

    pub fn reset(*_) {
        _.index = 0;
    }
}
