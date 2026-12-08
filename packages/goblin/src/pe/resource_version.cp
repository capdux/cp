// goblin/src/pe/resource_version.cp — PE Resource Version Info (`VS_VERSIONINFO`, `VS_FIXEDFILEINFO`, UTF-16LE)

import { GoblinError } from "../error.cp";
import { LE, preadU16, greadU16, greadU32, checkedAdd } from "../container.cp";
import { alignUp } from "./utils.cp";

pub const VS_FFI_SIGNATURE: u32 = 0xfeef_04bd;
pub const VS_FFI_STRUCVERSION: u32 = 0x0001_0000;
pub const SIZEOF_VS_FIXEDFILEINFO: usize = 52;

// File flags (VS_FF_*)
pub const VS_FF_DEBUG: u32 = 0x0000_0001;
pub const VS_FF_PRERELEASE: u32 = 0x0000_0002;
pub const VS_FF_PATCHED: u32 = 0x0000_0004;
pub const VS_FF_PRIVATEBUILD: u32 = 0x0000_0008;
pub const VS_FF_INFOINFERRED: u32 = 0x0000_0010;
pub const VS_FF_SPECIALBUILD: u32 = 0x0000_0020;

// Target OS (VOS_*)
pub const VOS_UNKNOWN: u32 = 0x0000_0000;
pub const VOS_DOS: u32 = 0x0001_0000;
pub const VOS_OS216: u32 = 0x0002_0000;
pub const VOS_OS232: u32 = 0x0003_0000;
pub const VOS_NT: u32 = 0x0004_0000;
pub const VOS_WINCE: u32 = 0x0005_0000;
pub const VOS__WINDOWS16: u32 = 0x0000_0001;
pub const VOS__PM16: u32 = 0x0000_0002;
pub const VOS__PM32: u32 = 0x0000_0003;
pub const VOS__WINDOWS32: u32 = 0x0000_0004;
pub const VOS_NT_WINDOWS32: u32 = 0x0004_0004;

// File types (VFT_*)
pub const VFT_UNKNOWN: u32 = 0x0000_0000;
pub const VFT_APP: u32 = 0x0000_0001;
pub const VFT_DLL: u32 = 0x0000_0002;
pub const VFT_DRV: u32 = 0x0000_0003;
pub const VFT_FONT: u32 = 0x0000_0004;
pub const VFT_VXD: u32 = 0x0000_0005;
pub const VFT_STATIC_LIB: u32 = 0x0000_0007;

/// Decodes a NUL-terminated UTF-16LE string into UTF-8 using `allocator`.
pub fn decodeUtf16LeZ(allocator: std.mem.Allocator, bytes: []const u8, offset: *usize): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);

    while (offset.* + 2 <= bytes.len) {
        const unit = try greadU16(bytes, offset, LE);
        if (unit == 0) break;
        if (unit < 0x80) {
            out.append(allocator, @truncate(unit)) catch return GoblinError.OutOfMemory;
        } else if (unit < 0x800) {
            out.append(allocator, @truncate(0xc0 | (unit >> 6))) catch return GoblinError.OutOfMemory;
            out.append(allocator, @truncate(0x80 | (unit & 0x3f))) catch return GoblinError.OutOfMemory;
        } else {
            out.append(allocator, @truncate(0xe0 | (unit >> 12))) catch return GoblinError.OutOfMemory;
            out.append(allocator, @truncate(0x80 | ((unit >> 6) & 0x3f))) catch return GoblinError.OutOfMemory;
            out.append(allocator, @truncate(0x80 | (unit & 0x3f))) catch return GoblinError.OutOfMemory;
        }
    }
    return out.toOwnedSlice(allocator) catch return GoblinError.OutOfMemory;
}

/// Decodes a length-prefixed PE Resource Directory Unicode string (`IMAGE_RESOURCE_DIR_STRING_U`).
pub fn decodeResourceDirString(allocator: std.mem.Allocator, bytes: []const u8, offset: usize): ![]u8 {
    if (offset + 2 > bytes.len) return GoblinError.BufferTooShort;
    const char_count: usize = @as(usize, try preadU16(bytes, offset, LE));
    const end = try checkedAdd(offset + 2, char_count * 2);
    if (end > bytes.len) return GoblinError.BufferTooShort;

    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    let cur = offset + 2;
    let i: usize = 0;
    while (i < char_count) {
        const unit = try greadU16(bytes, *cur, LE);
        if (unit < 0x80) {
            out.append(allocator, @truncate(unit)) catch return GoblinError.OutOfMemory;
        } else if (unit < 0x800) {
            out.append(allocator, @truncate(0xc0 | (unit >> 6))) catch return GoblinError.OutOfMemory;
            out.append(allocator, @truncate(0x80 | (unit & 0x3f))) catch return GoblinError.OutOfMemory;
        } else {
            out.append(allocator, @truncate(0xe0 | (unit >> 12))) catch return GoblinError.OutOfMemory;
            out.append(allocator, @truncate(0x80 | ((unit >> 6) & 0x3f))) catch return GoblinError.OutOfMemory;
            out.append(allocator, @truncate(0x80 | (unit & 0x3f))) catch return GoblinError.OutOfMemory;
        }
        i += 1;
    }
    return out.toOwnedSlice(allocator) catch return GoblinError.OutOfMemory;
}

/// 52-byte `VS_FIXEDFILEINFO` structure inside a `RT_VERSION` resource.
pub struct VsFixedFileInfo {
    pub signature: u32;
    pub struct_version: u32;
    pub file_version_ms: u32;
    pub file_version_ls: u32;
    pub product_version_ms: u32;
    pub product_version_ls: u32;
    pub file_flags_mask: u32;
    pub file_flags: u32;
    pub file_os: u32;
    pub file_type: u32;
    pub file_subtype: u32;
    pub file_date_ms: u32;
    pub file_date_ls: u32;

    pub static fn parse(bytes: []const u8, offset: *usize): !VsFixedFileInfo {
        const end = try checkedAdd(offset.*, SIZEOF_VS_FIXEDFILEINFO);
        if (end > bytes.len) return GoblinError.BufferTooShort;
        const signature = try greadU32(bytes, offset, LE);
        if (signature != VS_FFI_SIGNATURE) return GoblinError.BadMagic;
        const struct_version = try greadU32(bytes, offset, LE);
        const fv_ms = try greadU32(bytes, offset, LE);
        const fv_ls = try greadU32(bytes, offset, LE);
        const pv_ms = try greadU32(bytes, offset, LE);
        const pv_ls = try greadU32(bytes, offset, LE);
        const ffm = try greadU32(bytes, offset, LE);
        const ff = try greadU32(bytes, offset, LE);
        const fos = try greadU32(bytes, offset, LE);
        const ft = try greadU32(bytes, offset, LE);
        const fst = try greadU32(bytes, offset, LE);
        const fd_ms = try greadU32(bytes, offset, LE);
        const fd_ls = try greadU32(bytes, offset, LE);
        return VsFixedFileInfo{
            signature: signature,
            struct_version: struct_version,
            file_version_ms: fv_ms,
            file_version_ls: fv_ls,
            product_version_ms: pv_ms,
            product_version_ls: pv_ls,
            file_flags_mask: ffm,
            file_flags: ff,
            file_os: fos,
            file_type: ft,
            file_subtype: fst,
            file_date_ms: fd_ms,
            file_date_ls: fd_ls,
        };
    }

    pub fn fileVersionMajor(): u16 {
        return @truncate(_.file_version_ms >> 16);
    }

    pub fn fileVersionMinor(): u16 {
        return @truncate(_.file_version_ms & 0xffff);
    }

    pub fn fileVersionBuild(): u16 {
        return @truncate(_.file_version_ls >> 16);
    }

    pub fn fileVersionRevision(): u16 {
        return @truncate(_.file_version_ls & 0xffff);
    }

    pub fn isDebug(): bool {
        return (_.file_flags & VS_FF_DEBUG) != 0;
    }

    pub fn isPrerelease(): bool {
        return (_.file_flags & VS_FF_PRERELEASE) != 0;
    }
}

/// Parsed `VS_VERSIONINFO` resource root.
pub struct VsVersionInfo {
    pub length: u16;
    pub value_length: u16;
    pub typ: u16;
    pub key: []u8;
    pub fixed_file_info: VsFixedFileInfo?;
    pub allocator: std.mem.Allocator;

    pub static fn parse(allocator: std.mem.Allocator, bytes: []const u8): !VsVersionInfo {
        if (bytes.len < 6) return GoblinError.BufferTooShort;
        let off: usize = 0;
        const length = try greadU16(bytes, *off, LE);
        const value_length = try greadU16(bytes, *off, LE);
        const typ = try greadU16(bytes, *off, LE);
        const key = try decodeUtf16LeZ(allocator, bytes, *off);
        errdefer allocator.free(key);

        off = alignUp(off, 4);
        let ffi: VsFixedFileInfo? = null;
        if (value_length >= SIZEOF_VS_FIXEDFILEINFO and off + SIZEOF_VS_FIXEDFILEINFO <= bytes.len) {
            ffi = VsFixedFileInfo.parse(bytes, *off) catch null;
        }

        return VsVersionInfo{
            length: length,
            value_length: value_length,
            typ: typ,
            key: key,
            fixed_file_info: ffi,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.allocator.free(_.key);
    }
}
