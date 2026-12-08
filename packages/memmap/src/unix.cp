// Unix/Linux mmap(2), munmap(2), mprotect(2), msync(2), and madvise(2) backend for memmap.
const std = @import("std");
const builtin = @import("builtin");
import { MmapError, Protection, Advice, pageSize, pageOffset, alignDownToPage, validateRange } from "./error.cp";

pub const RawFd = i32;

const MS_ASYNC: i32 = 1;
const MS_SYNC: i32 = 4;

fn isSyscallError(rc: usize): bool {
    const signed: isize = @bitCast(rc);
    return signed < 0 and signed >= -4095;
}

fn syscallErrno(rc: usize): i32 {
    const signed: isize = @bitCast(rc);
    return @intCast(-signed);
}

fn linuxProt(read: bool, write: bool, exec: bool): std.os.linux.PROT {
    let p: std.os.linux.PROT = std.mem.zeroes(std.os.linux.PROT);
    p.READ = read;
    p.WRITE = write;
    p.EXEC = exec;
    return p;
}

/// Queries the byte size of a seekable file descriptor via `lseek(2)`.
pub fn getFdSize(fd: RawFd): !u64 {
    if (comptime builtin.os.tag != .linux) return error.Unsupported;
    const cur = std.os.linux.lseek(fd, 0, std.os.linux.SEEK.CUR);
    const cur_s: i64 = @bitCast(cur);
    if (cur_s < 0) return error.StatFailed;
    const end = std.os.linux.lseek(fd, 0, std.os.linux.SEEK.END);
    const end_s: i64 = @bitCast(end);
    * = std.os.linux.lseek(fd, cur_s, std.os.linux.SEEK.SET);
    if (end_s < 0) return error.StatFailed;
    return @intCast(end_s);
}

/// Opens a file path read-only and returns its raw descriptor.
pub fn openReadOnly(path: []const u8): !RawFd {
    if (comptime builtin.os.tag != .linux) return error.Unsupported;
    let buf: [4096]u8 = undefined;
    if (path.len >= buf.len) return error.InvalidInput;
    @memcpy(buf[0..path.len], path);
    buf[path.len] = 0;
    let flags: std.os.linux.O = std.mem.zeroes(std.os.linux.O);
    flags.ACCMODE = .RDONLY;
    flags.CLOEXEC = true;
    const rc = unsafe {
        std.os.linux.openat(std.os.linux.AT.FDCWD, @ptrCast(&buf[0]), flags, 0)
    };
    if (isSyscallError(rc)) return error.OpenFailed;
    return @intCast(@as(isize, @bitCast(rc)));
}

/// Opens a file path read-write and returns its raw descriptor.
pub fn openReadWrite(path: []const u8): !RawFd {
    if (comptime builtin.os.tag != .linux) return error.Unsupported;
    let buf: [4096]u8 = undefined;
    if (path.len >= buf.len) return error.InvalidInput;
    @memcpy(buf[0..path.len], path);
    buf[path.len] = 0;
    let flags: std.os.linux.O = std.mem.zeroes(std.os.linux.O);
    flags.ACCMODE = .RDWR;
    flags.CLOEXEC = true;
    const rc = unsafe {
        std.os.linux.openat(std.os.linux.AT.FDCWD, @ptrCast(&buf[0]), flags, 0)
    };
    if (isSyscallError(rc)) return error.OpenFailed;
    return @intCast(@as(isize, @bitCast(rc)));
}

/// Closes a raw file descriptor.
pub fn closeFd(fd: RawFd) {
    if (comptime builtin.os.tag == .linux) {
        if (fd >= 0) {
            * = std.os.linux.close(fd);
        }
    }
}

/// Low-level platform memory-mapped region backing both `Mmap` and `MmapMut`.
pub const MmapInner = struct {
    base_ptr: ([*]u8)?,
    mapped_len: usize,
    offset_in_page: usize,
    user_len: usize,

    static fn mapRaw(
        length: usize,
        prot: std.os.linux.PROT,
        map_flags: std.os.linux.MAP,
        fd: RawFd,
        offset: u64,
    ): !MmapInner {
        if (comptime builtin.os.tag != .linux) return error.Unsupported;
        const ps: u64 = @intCast(pageSize());
        const alignment: u64 = offset % ps;
        const aligned_offset: u64 = offset - alignment;
        const aligned_offset_i64: i64 = @intCast(aligned_offset);
        const align_usize: usize = @intCast(alignment);
        const aligned_len = std.math.add(usize, length, align_usize) catch return error.LengthOverflow;

        if (aligned_len == 0) {
            return error.ZeroLength;
        }

        const rc = std.os.linux.mmap(
            null,
            aligned_len,
            prot,
            map_flags,
            fd,
            aligned_offset_i64,
        );

        if (isSyscallError(rc)) {
            const err_no = syscallErrno(rc);
            if (err_no == 13 or err_no == 1) return error.PermissionDenied;
            if (err_no == 12) return error.OutOfMemory;
            if (err_no == 22) return error.InvalidInput;
            return error.MmapFailed;
        }

        const p: [*]u8 = @ptrFromInt(rc);
        return MmapInner {
            base_ptr: p,
            mapped_len: aligned_len,
            offset_in_page: align_usize,
            user_len: length,
        };
    }

    /// Maps a file read-only (`PROT_READ`, `MAP_SHARED`).
    pub static fn map(length: usize, fd: RawFd, offset: u64, populate: bool): !MmapInner {
        let flags: std.os.linux.MAP = @bitCast(@as(u32, 0x01));
        flags.POPULATE = populate;
        return MmapInner.mapRaw(length, linuxProt(true, false, false), flags, fd, offset);
    }

    /// Maps a file readable and executable (`PROT_READ | PROT_EXEC`, `MAP_SHARED`).
    pub static fn mapExec(length: usize, fd: RawFd, offset: u64, populate: bool): !MmapInner {
        let flags: std.os.linux.MAP = @bitCast(@as(u32, 0x01));
        flags.POPULATE = populate;
        return MmapInner.mapRaw(length, linuxProt(true, false, true), flags, fd, offset);
    }

    /// Maps a file read-write (`PROT_READ | PROT_WRITE`, `MAP_SHARED`).
    pub static fn mapMut(length: usize, fd: RawFd, offset: u64, populate: bool): !MmapInner {
        let flags: std.os.linux.MAP = @bitCast(@as(u32, 0x01));
        flags.POPULATE = populate;
        return MmapInner.mapRaw(length, linuxProt(true, true, false), flags, fd, offset);
    }

    /// Maps a file copy-on-write (`PROT_READ | PROT_WRITE`, `MAP_PRIVATE`).
    pub static fn mapCopy(length: usize, fd: RawFd, offset: u64, populate: bool): !MmapInner {
        let flags: std.os.linux.MAP = @bitCast(@as(u32, 0x02));
        flags.POPULATE = populate;
        return MmapInner.mapRaw(length, linuxProt(true, true, false), flags, fd, offset);
    }

    /// Creates an anonymous read-write memory mapping (`MAP_SHARED | MAP_ANONYMOUS`).
    pub static fn mapAnon(length: usize, stack: bool, populate: bool): !MmapInner {
        let flags: std.os.linux.MAP = @bitCast(@as(u32, 0x01));
        flags.ANONYMOUS = true;
        flags.STACK = stack;
        flags.POPULATE = populate;
        return MmapInner.mapRaw(length, linuxProt(true, true, false), flags, -1, 0);
    }

    /// Synchronously flushes modified pages in `[offset, offset + length)` via `msync(MS_SYNC)`.
    pub fn flush(offset: usize, length: usize): !void {
        return _.msyncRange(offset, length, MS_SYNC);
    }

    /// Asynchronously flushes modified pages in `[offset, offset + length)` via `msync(MS_ASYNC)`.
    pub fn flushAsync(offset: usize, length: usize): !void {
        return _.msyncRange(offset, length, MS_ASYNC);
    }

    fn msyncRange(offset: usize, length: usize, flags: i32): !void {
        if (comptime builtin.os.tag != .linux) return error.Unsupported;
        validateRange(_.user_len, offset, length)?;
        if (length == 0) return;
        const base = _.base_ptr orelse return error.InvalidInput;
        const user_addr = @intFromPtr(base) + _.offset_in_page + offset;
        const aligned_addr = alignDownToPage(user_addr);
        const diff = user_addr - aligned_addr;
        const aligned_len = length + diff;
        const aligned_ptr: [*]align(std.heap.page_size_min) u8 = @ptrFromInt(aligned_addr);
        const rc = std.os.linux.msync(aligned_ptr, aligned_len, flags);
        if (isSyscallError(rc)) return error.MsyncFailed;
    }

    /// Applies a memory usage hint via `madvise(2)` over `[offset, offset + length)`.
    pub fn adviseRange(offset: usize, length: usize, advice: Advice): !void {
        if (comptime builtin.os.tag != .linux) return error.Unsupported;
        validateRange(_.user_len, offset, length)?;
        if (length == 0) return;
        const base = _.base_ptr orelse return error.InvalidInput;
        const user_addr = @intFromPtr(base) + _.offset_in_page + offset;
        const aligned_addr = alignDownToPage(user_addr);
        const diff = user_addr - aligned_addr;
        const aligned_len = length + diff;
        const aligned_ptr: [*]u8 = @ptrFromInt(aligned_addr);
        const rc = std.os.linux.madvise(aligned_ptr, aligned_len, @intFromEnum(advice));
        if (isSyscallError(rc)) return error.InvalidInput;
    }

    fn setProt(*_, prot: std.os.linux.PROT): !void {
        if (comptime builtin.os.tag != .linux) return error.Unsupported;
        const base = _.base_ptr orelse return error.InvalidInput;
        const rc = std.os.linux.mprotect(base, _.mapped_len, prot);
        if (isSyscallError(rc)) {
            const err_no = syscallErrno(rc);
            if (err_no == 13 or err_no == 1) return error.PermissionDenied;
            return error.MprotectFailed;
        }
    }

    /// Changes protection to `PROT_READ`.
    pub fn makeReadOnly(*_): !void {
        return _.setProt(linuxProt(true, false, false));
    }

    /// Changes protection to `PROT_READ | PROT_EXEC`.
    pub fn makeExec(*_): !void {
        return _.setProt(linuxProt(true, false, true));
    }

    /// Changes protection to `PROT_READ | PROT_WRITE`.
    pub fn makeMut(*_): !void {
        return _.setProt(linuxProt(true, true, false));
    }

    /// Returns a read-only pointer to the start of the user-visible mapped region.
    pub fn ptr(): [*]const u8 {
        const base = _.base_ptr orelse @panic("memmap: use after deinit");
        return base + _.offset_in_page;
    }

    /// Returns a mutable pointer to the start of the user-visible mapped region.
    pub fn mutPtr(*_): [*]u8 {
        const base = _.base_ptr orelse @panic("memmap: use after deinit");
        return base + _.offset_in_page;
    }

    /// Returns the length of the user-visible mapped region in bytes.
    pub fn len(): usize {
        return _.user_len;
    }

    /// Returns the mapped region as an immutable byte slice.
    pub fn asSlice(): []const u8 {
        if (_.user_len == 0 or _.base_ptr == null) return "";
        return _.ptr()[0.._.user_len];
    }

    /// Returns the mapped region as a mutable byte slice.
    pub fn asMutSlice(*_): []u8 {
        if (_.user_len == 0 or _.base_ptr == null) {
            const empty_ptr: [*]u8 = @ptrFromInt(1);
            return empty_ptr[0..0];
        }
        return _.mutPtr()[0.._.user_len];
    }

    /// Locks the mapped pages in RAM via `mlock(2)` to prevent swapping.
    pub fn lock(): !void {
        if (comptime builtin.os.tag != .linux) return error.Unsupported;
        const base = _.base_ptr orelse return error.InvalidInput;
        const rc = std.os.linux.syscall2(.mlock, @intFromPtr(base), _.mapped_len);
        if (isSyscallError(rc)) {
            const err_no = syscallErrno(rc);
            if (err_no == 1 or err_no == 13) return error.PermissionDenied;
            if (err_no == 12) return error.OutOfMemory;
            return error.InvalidInput;
        }
    }

    /// Unlocks previously locked pages via `munlock(2)`.
    pub fn unlock(): !void {
        if (comptime builtin.os.tag != .linux) return error.Unsupported;
        const base = _.base_ptr orelse return error.InvalidInput;
        const rc = std.os.linux.syscall2(.munlock, @intFromPtr(base), _.mapped_len);
        if (isSyscallError(rc)) return error.InvalidInput;
    }

    /// Returns whether this inner mapping is currently active (non-null).
    pub fn isMapped(): bool {
        return _.base_ptr != null and _.mapped_len > 0;
    }

    /// Returns the actual page-aligned byte length reserved in the kernel.
    pub fn mappedLen(): usize {
        return _.mapped_len;
    }

    /// Returns the sub-page alignment offset of the user-visible start pointer.
    pub fn subPageOffset(): usize {
        return _.offset_in_page;
    }

    /// Unmaps the memory region via `munmap(2)`. Safe to call multiple times.
    pub fn deinit(*_) {
        if (base := _.base_ptr) {
            if (comptime builtin.os.tag == .linux) {
                const aligned_ptr: [*]align(std.heap.page_size_min) u8 = @ptrFromInt(@intFromPtr(base));
                * = std.os.linux.munmap(aligned_ptr, _.mapped_len);
            }
            _.base_ptr = null;
            _.mapped_len = 0;
            _.offset_in_page = 0;
            _.user_len = 0;
        }
    }
};
