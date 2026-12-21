// Capability file descriptor table, preopened directory registry, and WASI/POSIX FdStat
// (mirrors io-lifetimes / WASI fd_table & cap-primitives reopen / is_file_read_write semantics).
const std = @import("std");
import { CapabilityRights } from "./ambient_authority.cp";
import { CapIoError } from "./errors.cp";
import { Advice, FileType, OpenOptions } from "./fs_types.cp";
import { OFlags, computeOFlags } from "./posix_flags.cp";

/// Capability descriptor index inside a `CapFdTable`.
pub const CapFd = u32;

/// Flags attached to an open capability descriptor (`FDFLAGS_*`).
pub struct FdFlags {
    append: bool = false;
    dsync: bool = false;
    nonblock: bool = false;
    rsync: bool = false;
    sync: bool = false;

    pub static fn empty(): FdFlags {
        return .{};
    }

    pub static fn fromOpenOptions(opts: OpenOptions): FdFlags {
        return .{
            .append = opts.append,
            .dsync = opts.dsync_flag,
            .nonblock = opts.nonblock_flag,
            .rsync = false,
            .sync = opts.sync_flag,
        };
    }

    pub fn toBits(): u16 {
        let b: u16 = 0;
        if (_.append) b |= 1 << 0;
        if (_.dsync) b |= 1 << 1;
        if (_.nonblock) b |= 1 << 2;
        if (_.rsync) b |= 1 << 3;
        if (_.sync) b |= 1 << 4;
        return b;
    }

    pub static fn fromBits(b: u16): FdFlags {
        return .{
            .append = (b & (1 << 0)) != 0,
            .dsync = (b & (1 << 1)) != 0,
            .nonblock = (b & (1 << 2)) != 0,
            .rsync = (b & (1 << 3)) != 0,
            .sync = (b & (1 << 4)) != 0,
        };
    }

    pub fn eql(other: FdFlags): bool {
        return _.toBits() == other.toBits();
    }
}

/// WASI-compatible descriptor status (`fdstat`).
pub struct FdStat {
    file_type: FileType = FileType.file();
    flags: FdFlags = .{};
    rights_base: CapabilityRights = CapabilityRights.full();
    rights_inheriting: CapabilityRights = CapabilityRights.full();

    pub fn canRead(): bool {
        return _.rights_base.hasRead();
    }

    pub fn canWrite(): bool {
        return _.rights_base.hasWrite();
    }

    pub fn attenuate(*_, new_base: CapabilityRights, new_inheriting: CapabilityRights): void! {
        if (!new_base.isSubsetOf(_.rights_base) || !new_inheriting.isSubsetOf(_.rights_inheriting)) {
            return CapIoError.PermissionDenied;
        }
        _.rights_base = new_base;
        _.rights_inheriting = new_inheriting;
    }
}

/// Entry stored inside a `CapFdTable`.
pub struct FdTableEntry {
    fd: CapFd;
    stat: FdStat;
    oflags: OFlags;
    preopen_path: ([]u8)?;
    inode_id: u64;
    offset: u64;
    advice: Advice;
    open: bool;

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (p := _.preopen_path) {
            unsafe { allocator.free(p); }
            _.preopen_path = null;
        }
    }

    pub fn isPreopen(): bool {
        return _.preopen_path != null;
    }

    pub fn isReadable(): bool {
        return (_.oflags.isReadOnly() || _.oflags.isReadWrite()) && _.stat.rights_base.hasRead();
    }

    pub fn isWritable(): bool {
        return (_.oflags.isWriteOnly() || _.oflags.isReadWrite()) && _.stat.rights_base.hasWrite();
    }
}

/// Capability file descriptor table tracking preopened directories, rights attenuation,
/// `reopen` compatibility, descriptor duplication, and leak detection.
pub struct CapFdTable {
    allocator: std.mem.Allocator;
    entries: std.AutoHashMapUnmanaged(CapFd, FdTableEntry);
    next_fd: CapFd;
    max_fds: usize;
    total_opened: u64;
    total_closed: u64;

    pub static fn init(allocator: std.mem.Allocator, max_fds: usize): CapFdTable {
        return .{
            .allocator = allocator,
            .entries = .empty,
            .next_fd = 3, // 0, 1, 2 reserved for stdio
            .max_fds = if (max_fds == 0) 1024 else max_fds,
            .total_opened = 0,
            .total_closed = 0,
        };
    }

    pub fn deinit(*_) {
        let iter = _.entries.valueIterator();
        while (ent := iter.next()) {
            ent.deinit(_.allocator);
        }
        _.entries.deinit(_.allocator);
    }

    pub fn openCount(): usize {
        return _.entries.count();
    }

    pub fn activeLeaks(): u64 {
        if (_.total_opened >= _.total_closed) {
            return _.total_opened - _.total_closed;
        }
        return 0;
    }

    fn allocFd(*_): CapFd! {
        if (_.entries.count() >= _.max_fds) {
            return CapIoError.TooManyLinks;
        }
        while (_.entries.contains(_.next_fd)) {
            _.next_fd +%= 1;
            if (_.next_fd < 3) {
                _.next_fd = 3;
            }
        }
        const fd = _.next_fd;
        _.next_fd +%= 1;
        return fd;
    }

    /// Register a preopened root directory capability in the descriptor table.
    pub fn addPreopenDir(
        *_,
        guest_path: []const u8,
        inode_id: u64,
        rights_base: CapabilityRights,
        rights_inheriting: CapabilityRights,
    ): CapFd! {
        const fd = try _.allocFd();
        const path_dup = try unsafe { _.allocator.dupe(u8, guest_path) };
        errdefer { unsafe { _.allocator.free(path_dup); } }

        try _.entries.put(_.allocator, fd, .{
            .fd = fd,
            .stat = .{
                .file_type = FileType.dir(),
                .flags = FdFlags.empty(),
                .rights_base = rights_base,
                .rights_inheriting = rights_inheriting,
            },
            .oflags = OFlags.fromBits(OFlags.RDONLY | OFlags.DIRECTORY | OFlags.CLOEXEC),
            .preopen_path = path_dup,
            .inode_id = inode_id,
            .offset = 0,
            .advice = .normal,
            .open = true,
        });
        _.total_opened += 1;
        return fd;
    }

    /// Insert an opened file or directory descriptor derived from a parent capability directory.
    pub fn insertDerived(
        *_,
        parent_fd: CapFd,
        inode_id: u64,
        file_type: FileType,
        opts: OpenOptions,
    ): CapFd! {
        const parent = _.entries.get(parent_fd) orelse return CapIoError.InvalidInput;
        if (!parent.stat.file_type.isDir()) {
            return CapIoError.NotADirectory;
        }
        const oflags = try computeOFlags(opts);
        const fd = try _.allocFd();

        let requested_rights = CapabilityRights.empty();
        if (opts.read || opts.dir_required) requested_rights = requested_rights.with(CapabilityRights.READ | CapabilityRights.STAT | CapabilityRights.READ_DIR);
        if (opts.write || opts.append) requested_rights = requested_rights.with(CapabilityRights.WRITE);
        if (opts.create || opts.create_new) requested_rights = requested_rights.with(CapabilityRights.CREATE);

        const granted = requested_rights.attenuate(parent.stat.rights_inheriting);
        if (opts.read && !granted.hasRead()) {
            return CapIoError.PermissionDenied;
        }
        if ((opts.write || opts.append) && !granted.hasWrite()) {
            return CapIoError.PermissionDenied;
        }

        try _.entries.put(_.allocator, fd, .{
            .fd = fd,
            .stat = .{
                .file_type = file_type,
                .flags = FdFlags.fromOpenOptions(opts),
                .rights_base = granted,
                .rights_inheriting = parent.stat.rights_inheriting.attenuate(granted),
            },
            .oflags = oflags,
            .preopen_path = null,
            .inode_id = inode_id,
            .offset = 0,
            .advice = .normal,
            .open = true,
        });
        _.total_opened += 1;
        return fd;
    }

    /// Reopen an existing descriptor with new `OpenOptions` (never escalating rights).
    pub fn reopen(*_, fd: CapFd, opts: OpenOptions): CapFd! {
        const existing = _.entries.get(fd) orelse return CapIoError.InvalidInput;
        const oflags = try computeOFlags(opts);
        if (opts.read && !existing.stat.rights_base.hasRead()) {
            return CapIoError.PermissionDenied;
        }
        if ((opts.write || opts.append) && !existing.stat.rights_base.hasWrite()) {
            return CapIoError.PermissionDenied;
        }
        const new_fd = try _.allocFd();
        try _.entries.put(_.allocator, new_fd, .{
            .fd = new_fd,
            .stat = .{
                .file_type = existing.stat.file_type,
                .flags = FdFlags.fromOpenOptions(opts),
                .rights_base = existing.stat.rights_base,
                .rights_inheriting = existing.stat.rights_inheriting,
            },
            .oflags = oflags,
            .preopen_path = null,
            .inode_id = existing.inode_id,
            .offset = 0,
            .advice = existing.advice,
            .open = true,
        });
        _.total_opened += 1;
        return new_fd;
    }

    /// Duplicate an open descriptor with optional rights attenuation.
    pub fn dupWithRights(*_, fd: CapFd, allowed: CapabilityRights): CapFd! {
        const existing = _.entries.get(fd) orelse return CapIoError.InvalidInput;
        const new_fd = try _.allocFd();
        try _.entries.put(_.allocator, new_fd, .{
            .fd = new_fd,
            .stat = .{
                .file_type = existing.stat.file_type,
                .flags = existing.stat.flags,
                .rights_base = existing.stat.rights_base.attenuate(allowed),
                .rights_inheriting = existing.stat.rights_inheriting.attenuate(allowed),
            },
            .oflags = existing.oflags,
            .preopen_path = null,
            .inode_id = existing.inode_id,
            .offset = existing.offset,
            .advice = existing.advice,
            .open = true,
        });
        _.total_opened += 1;
        return new_fd;
    }

    pub fn get(fd: CapFd): FdTableEntry? {
        return _.entries.get(fd);
    }

    pub fn getStat(fd: CapFd): FdStat! {
        const ent = _.entries.get(fd) orelse return CapIoError.InvalidInput;
        return ent.stat;
    }

    pub fn setFlags(*_, fd: CapFd, flags: FdFlags): void! {
        let ent = _.entries.getPtr(fd) orelse return CapIoError.InvalidInput;
        ent.stat.flags = flags;
    }

    pub fn setAdvice(*_, fd: CapFd, advice: Advice): void! {
        let ent = _.entries.getPtr(fd) orelse return CapIoError.InvalidInput;
        ent.advice = advice;
    }

    pub fn attenuateRights(*_, fd: CapFd, base: CapabilityRights, inheriting: CapabilityRights): void! {
        let ent = _.entries.getPtr(fd) orelse return CapIoError.InvalidInput;
        try ent.stat.attenuate(base, inheriting);
    }

    pub fn close(*_, fd: CapFd): void! {
        if (kv := _.entries.fetchRemove(fd)) {
            let ent = kv.value;
            ent.deinit(_.allocator);
            _.total_closed += 1;
            return;
        }
        return CapIoError.InvalidInput;
    }

    /// Find a preopened directory descriptor matching `guest_path`.
    pub fn findPreopen(guest_path: []const u8): CapFd? {
        let iter = _.entries.valueIterator();
        while (ent := iter.next()) {
            if (p := ent.preopen_path) {
                if (std.mem.eql(u8, p, guest_path)) {
                    return ent.fd;
                }
            }
        }
        return null;
    }
}
