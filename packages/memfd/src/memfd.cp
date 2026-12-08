// Linux memfd_create, HugetlbSize, MemfdOptions, and Memfd file descriptor management.
const std = @import("std");
import { MemfdError } from "./errors.cp";
import { FileSeal, SealsHashSet, sealsToBitflags, bitflagsToSeals } from "./sealing.cp";

pub const MFD_CLOEXEC: u32 = 0x0001;
pub const MFD_ALLOW_SEALING: u32 = 0x0002;
pub const MFD_HUGETLB: u32 = 0x0004;

pub const MFD_HUGE_SHIFT: u5 = 26;
pub const MFD_HUGE_64KB: u32 = @as(u32, 16) << MFD_HUGE_SHIFT;
pub const MFD_HUGE_512KB: u32 = @as(u32, 19) << MFD_HUGE_SHIFT;
pub const MFD_HUGE_1MB: u32 = @as(u32, 20) << MFD_HUGE_SHIFT;
pub const MFD_HUGE_2MB: u32 = @as(u32, 21) << MFD_HUGE_SHIFT;
pub const MFD_HUGE_8MB: u32 = @as(u32, 23) << MFD_HUGE_SHIFT;
pub const MFD_HUGE_16MB: u32 = @as(u32, 24) << MFD_HUGE_SHIFT;
pub const MFD_HUGE_256MB: u32 = @as(u32, 28) << MFD_HUGE_SHIFT;
pub const MFD_HUGE_1GB: u32 = @as(u32, 30) << MFD_HUGE_SHIFT;
pub const MFD_HUGE_2GB: u32 = @as(u32, 31) << MFD_HUGE_SHIFT;

pub const F_ADD_SEALS: i32 = 1033;
pub const F_GET_SEALS: i32 = 1034;

pub const HugetlbSize = enum {
    huge_64kb,
    huge_512kb,
    huge_1mb,
    huge_2mb,
    huge_8mb,
    huge_16mb,
    huge_256mb,
    huge_1gb,
    huge_2gb,

    pub fn bitflags(): u32 {
        return switch (_) {
            .huge_64kb => MFD_HUGE_64KB,
            .huge_512kb => MFD_HUGE_512KB,
            .huge_1mb => MFD_HUGE_1MB,
            .huge_2mb => MFD_HUGE_2MB,
            .huge_8mb => MFD_HUGE_8MB,
            .huge_16mb => MFD_HUGE_16MB,
            .huge_256mb => MFD_HUGE_256MB,
            .huge_1gb => MFD_HUGE_1GB,
            .huge_2gb => MFD_HUGE_2GB,
        };
    }
};

fn isSyscallError(rc: usize): bool {
    return @as(isize, @bitCast(rc)) < 0;
}

pub struct MemfdOptions {
    pub allow_sealing_opt: bool,
    pub cloexec_opt: bool,
    pub hugetlb_opt: HugetlbSize?,

    pub static fn init(): MemfdOptions {
        return MemfdOptions{
            .allow_sealing_opt = false,
            .cloexec_opt = true,
            .hugetlb_opt = null,
        };
    }

    pub static fn default(): MemfdOptions {
        return MemfdOptions.init();
    }

    pub fn allowSealing(value: bool): MemfdOptions {
        return MemfdOptions{
            .allow_sealing_opt = value,
            .cloexec_opt = _.cloexec_opt,
            .hugetlb_opt = _.hugetlb_opt,
        };
    }

    pub fn closeOnExec(value: bool): MemfdOptions {
        return MemfdOptions{
            .allow_sealing_opt = _.allow_sealing_opt,
            .cloexec_opt = value,
            .hugetlb_opt = _.hugetlb_opt,
        };
    }

    pub fn hugetlb(size: HugetlbSize?): MemfdOptions {
        return MemfdOptions{
            .allow_sealing_opt = _.allow_sealing_opt,
            .cloexec_opt = _.cloexec_opt,
            .hugetlb_opt = size,
        };
    }

    pub fn bitflags(): u32 {
        let bits: u32 = 0;
        if (_.allow_sealing_opt) {
            bits |= MFD_ALLOW_SEALING;
        }
        if (_.cloexec_opt) {
            bits |= MFD_CLOEXEC;
        }
        if (h := _.hugetlb_opt) {
            bits |= h.bitflags();
            bits |= MFD_HUGETLB;
        }
        return bits;
    }

    pub fn create(name: []const u8): !Memfd {
        if (comptime @import("builtin").os.tag != .linux) {
            return MemfdError.UnsupportedPlatform;
        }
        if (name.len == 0 or name.len > 248) {
            return MemfdError.InvalidName;
        }
        let name_buf: [250]u8 = undefined;
        @memcpy(name_buf[0..name.len], name);
        name_buf[name.len] = 0;
        const name_ptr: [*:0]const u8 = unsafe { @ptrCast(&name_buf[0]) };
        const rc = std.os.linux.memfd_create(name_ptr, _.bitflags());
        if (isSyscallError(rc)) {
            return MemfdError.CreateFailed;
        }
        return Memfd{ .fd = @intCast(rc) };
    }
}

pub struct Memfd {
    pub fd: i32,

    pub static fn fromRawFd(fd: i32): Memfd {
        return Memfd{ .fd = fd };
    }

    pub static fn tryFromFd(fd: i32): !Memfd {
        if (!isMemfd(fd)) {
            return MemfdError.NotMemfd;
        }
        return Memfd{ .fd = fd };
    }

    pub fn asRawFd(): i32 {
        return _.fd;
    }

    pub fn intoRawFd(*_): i32 {
        const raw = _.fd;
        _.fd = -1;
        return raw;
    }

    pub fn close(*_) {
        if (_.fd >= 0) {
            if (comptime @import("builtin").os.tag == .linux) {
                * = std.os.linux.close(_.fd);
            }
            _.fd = -1;
        }
    }

    pub fn setLen(size: u64): !void {
        if (comptime @import("builtin").os.tag != .linux) {
            return MemfdError.UnsupportedPlatform;
        }
        const rc = std.os.linux.ftruncate(_.fd, @intCast(size));
        if (isSyscallError(rc)) {
            return MemfdError.IoFailed;
        }
    }

    pub fn writeAt(data: []const u8, offset: u64): !usize {
        if (comptime @import("builtin").os.tag != .linux) {
            return MemfdError.UnsupportedPlatform;
        }
        const rc = std.os.linux.pwrite(_.fd, data.ptr, data.len, @intCast(offset));
        if (isSyscallError(rc)) {
            return MemfdError.IoFailed;
        }
        return rc;
    }

    pub fn readAt(buf: []u8, offset: u64): !usize {
        if (comptime @import("builtin").os.tag != .linux) {
            return MemfdError.UnsupportedPlatform;
        }
        const rc = std.os.linux.pread(_.fd, buf.ptr, buf.len, @intCast(offset));
        if (isSyscallError(rc)) {
            return MemfdError.IoFailed;
        }
        return rc;
    }

    pub fn seals(): !SealsHashSet {
        const flags = try fileGetSeals(_.fd);
        return bitflagsToSeals(flags);
    }

    pub fn addSeal(seal: FileSeal): !void {
        try _.addSealFlags(seal.bitflags());
    }

    pub fn addSeals(seal_list: []const FileSeal): !void {
        const flags = sealsToBitflags(seal_list);
        try _.addSealFlags(flags);
    }

    fn addSealFlags(flags: u32): !void {
        if (comptime @import("builtin").os.tag != .linux) {
            return MemfdError.UnsupportedPlatform;
        }
        const rc = std.os.linux.fcntl(_.fd, F_ADD_SEALS, @as(usize, flags));
        if (isSyscallError(rc)) {
            return MemfdError.AddSealsFailed;
        }
    }
}

pub fn fileGetSeals(fd: i32): !u32 {
    if (comptime @import("builtin").os.tag != .linux) {
        return MemfdError.UnsupportedPlatform;
    }
    const rc = std.os.linux.fcntl(fd, F_GET_SEALS, 0);
    if (isSyscallError(rc)) {
        return MemfdError.GetSealsFailed;
    }
    return @intCast(rc);
}

pub fn isMemfd(fd: i32): bool {
    if (fd < 0) return false;
    const res = fileGetSeals(fd) catch return false;
    * = res;
    return true;
}
