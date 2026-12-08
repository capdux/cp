// Windows Win32 file-mapping constants, view alignment, and mapping descriptor model.
const std = @import("std");
import { Protection, MapMode, validateRange } from "./error.cp";

// Win32 Virtual Memory protection constants.
pub const PAGE_NOACCESS: u32 = 0x01;
pub const PAGE_READONLY: u32 = 0x02;
pub const PAGE_READWRITE: u32 = 0x04;
pub const PAGE_WRITECOPY: u32 = 0x08;
pub const PAGE_EXECUTE_READ: u32 = 0x20;
pub const PAGE_EXECUTE_READWRITE: u32 = 0x40;
pub const PAGE_EXECUTE_WRITECOPY: u32 = 0x80;

// Win32 MapViewOfFile desired access constants.
pub const FILE_MAP_COPY: u32 = 0x0001;
pub const FILE_MAP_WRITE: u32 = 0x0002;
pub const FILE_MAP_READ: u32 = 0x0004;
pub const FILE_MAP_ALL_ACCESS: u32 = 0x000F001F;
pub const FILE_MAP_EXECUTE: u32 = 0x0020;

/// Default Windows allocation granularity (64 KiB).
pub const WINDOWS_ALLOCATION_GRANULARITY: u64 = 65536;

/// Decomposed 64-bit file offset aligned to Windows allocation granularity.
pub const WindowsViewOffset = struct {
    offset_high: u32,
    offset_low: u32,
    alignment: usize,
    aligned_len: usize,

    pub static fn compute(offset: u64, length: usize, granularity: u64): !WindowsViewOffset {
        if (granularity == 0) return error.InvalidInput;
        const align_u64 = offset % granularity;
        const aligned = offset - align_u64;
        const align_usize: usize = @intCast(align_u64);
        const aligned_len = std.math.add(usize, length, align_usize) catch return error.LengthOverflow;
        if (aligned_len == 0) return error.ZeroLength;

        return WindowsViewOffset {
            offset_high: @intCast(aligned >> 32),
            offset_low: @intCast(aligned & 0xFFFF_FFFF),
            alignment: align_usize,
            aligned_len: aligned_len,
        };
    }

    /// Reconstructs the 64-bit aligned file offset.
    pub fn alignedOffset(): u64 {
        return (@as(u64, _.offset_high) << 32) | @as(u64, _.offset_low);
    }
};

/// Translates a `Protection` + `MapMode` into Win32 `CreateFileMapping` page protection flags.
pub fn toWindowsPageProtect(prot: Protection, mode: MapMode): u32 {
    if (mode == .Private) {
        if (prot.exec) return PAGE_EXECUTE_WRITECOPY;
        return PAGE_WRITECOPY;
    }
    if (prot.write and prot.exec) return PAGE_EXECUTE_READWRITE;
    if (prot.write) return PAGE_READWRITE;
    if (prot.exec) return PAGE_EXECUTE_READ;
    if (prot.read) return PAGE_READONLY;
    return PAGE_NOACCESS;
}

/// Translates a `Protection` + `MapMode` into Win32 `MapViewOfFile` desired access flags.
pub fn toWindowsFileMapAccess(prot: Protection, mode: MapMode): u32 {
    if (mode == .Private) {
        return if (prot.exec) FILE_MAP_COPY | FILE_MAP_EXECUTE else FILE_MAP_COPY;
    }
    let access: u32 = 0;
    if (prot.read) access |= FILE_MAP_READ;
    if (prot.write) access |= FILE_MAP_WRITE;
    if (prot.exec) access |= FILE_MAP_EXECUTE;
    return access;
}

/// Complete Win32 mapping configuration mirroring `CreateFileMappingW` + `MapViewOfFile` parameters.
pub const WindowsMappingSpec = struct {
    page_protect: u32,
    desired_access: u32,
    view_offset: WindowsViewOffset,
    max_size_high: u32,
    max_size_low: u32,
    copy_on_write: bool,
    is_anonymous: bool,

    pub static fn forFile(
        prot: Protection,
        mode: MapMode,
        offset: u64,
        length: usize,
        granularity: u64,
    ): !WindowsMappingSpec {
        const view = WindowsViewOffset.compute(offset, length, granularity)?;
        return WindowsMappingSpec {
            page_protect: toWindowsPageProtect(prot, mode),
            desired_access: toWindowsFileMapAccess(prot, mode),
            view_offset: view,
            max_size_high: 0,
            max_size_low: 0,
            copy_on_write: mode == .Private,
            is_anonymous: false,
        };
    }

    pub static fn forAnon(length: usize): !WindowsMappingSpec {
        if (length == 0) return error.ZeroLength;
        const view = WindowsViewOffset.compute(0, length, WINDOWS_ALLOCATION_GRANULARITY)?;
        const len_u64: u64 = @intCast(length);
        return WindowsMappingSpec {
            page_protect: PAGE_READWRITE,
            desired_access: FILE_MAP_ALL_ACCESS,
            view_offset: view,
            max_size_high: @intCast(len_u64 >> 32),
            max_size_low: @intCast(len_u64 & 0xFFFF_FFFF),
            copy_on_write: false,
            is_anonymous: true,
        };
    }

    /// Computes the `VirtualProtect` constant for `makeReadOnly` / `makeExec` / `makeMut`.
    pub fn transitionProtect(target: Protection): u32 {
        if (_.copy_on_write) {
            if (target.write and target.exec) return PAGE_EXECUTE_WRITECOPY;
            if (target.write) return PAGE_WRITECOPY;
        }
        if (target.write and target.exec) return PAGE_EXECUTE_READWRITE;
        if (target.write) return PAGE_READWRITE;
        if (target.exec) return PAGE_EXECUTE_READ;
        if (target.read) return PAGE_READONLY;
        return PAGE_NOACCESS;
    }

    /// Validates a flush range against the mapped view length.
    pub fn validateFlush(offset: usize, length: usize): !void {
        const user_len = _.view_offset.aligned_len - _.view_offset.alignment;
        return validateRange(user_len, offset, length);
    }
};
