// Windows symlink / reparse point constants, UTF-16 path validation, and
// reparse-tag classification helpers ported from `symlink` v0.1.0
// (`src/windows/c.rs` and `src/windows/mod.rs`).

const std = @import("std");

/// Classification of a path's symlink kind, matching upstream `SymlinkType`.
pub enum SymlinkType: u8 {
    /// Path is not a symbolic link.
    not,
    /// Path is a symbolic link to a regular file (or non-directory target).
    file,
    /// Path is a symbolic link to a directory (or mount point on Windows).
    dir,
}

/// Errors specific to cross-platform symlink inspection and Windows path encoding.
pub error SymlinkError {
    PathContainsNul,
    NotASymlink,
    UnsupportedPlatform,
    InvalidReparseData,
}

// ============================================================================
// Windows Win32 API constants (from upstream `src/windows/c.rs`)
// ============================================================================

pub const FILE_SHARE_READ: u32 = 0x00000001;
pub const FILE_SHARE_WRITE: u32 = 0x00000002;
pub const FILE_SHARE_DELETE: u32 = 0x00000004;

pub const OPEN_EXISTING: u32 = 3;

pub const FILE_ATTRIBUTE_DIRECTORY: u32 = 0x00000010;
pub const FILE_ATTRIBUTE_REPARSE_POINT: u32 = 0x00000400;

pub const FILE_FLAG_BACKUP_SEMANTICS: u32 = 0x02000000;
pub const FILE_FLAG_OPEN_REPARSE_POINT: u32 = 0x00200000;

pub const MAXIMUM_REPARSE_DATA_BUFFER_SIZE: usize = 16 * 1024;
pub const FSCTL_GET_REPARSE_POINT: u32 = 0x000900a8;

pub const IO_REPARSE_TAG_SYMLINK: u32 = 0xa000000c;
pub const IO_REPARSE_TAG_MOUNT_POINT: u32 = 0xa0000003;

pub const SYMBOLIC_LINK_FLAG_DIRECTORY: u32 = 0x1;
pub const SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE: u32 = 0x2;

/// Parsed header of a Windows `REPARSE_DATA_BUFFER` structure.
pub struct ReparseDataHeader {
    reparse_tag: u32 = 0,
    reparse_data_length: u16 = 0,
    reserved: u16 = 0,
}

/// Decodes the first 8 bytes of a little-endian `REPARSE_DATA_BUFFER`.
pub fn decodeReparseDataHeader(buf: []const u8): !ReparseDataHeader {
    if (buf.len < 8) {
        return SymlinkError.InvalidReparseData;
    }
    const tag: u32 = std.mem.readInt(u32, buf[0..4], .little);
    const data_len: u16 = std.mem.readInt(u16, buf[4..6], .little);
    const resv: u16 = std.mem.readInt(u16, buf[6..8], .little);
    return ReparseDataHeader {
        reparse_tag: tag,
        reparse_data_length: data_len,
        reserved: resv,
    };
}

/// Classifies a Windows file handle's attributes and reparse tag into a
/// `SymlinkType`, matching upstream `src/windows/mod.rs`.
///
/// Rules:
/// - If `FILE_ATTRIBUTE_REPARSE_POINT` is not set -> `.not`
/// - If non-directory + `IO_REPARSE_TAG_SYMLINK` -> `.file`
/// - If directory + `IO_REPARSE_TAG_SYMLINK` -> `.dir`
/// - If directory + `IO_REPARSE_TAG_MOUNT_POINT` -> `.dir`
/// - Otherwise -> `.not`
pub fn classifyWindowsReparsePoint(file_attributes: u32, reparse_tag: u32): SymlinkType {
    const is_reparse = (file_attributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0;
    if (!is_reparse) {
        return .not;
    }
    const is_dir = (file_attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
    if (!is_dir and reparse_tag == IO_REPARSE_TAG_SYMLINK) {
        return .file;
    }
    if (is_dir and (reparse_tag == IO_REPARSE_TAG_SYMLINK or reparse_tag == IO_REPARSE_TAG_MOUNT_POINT)) {
        return .dir;
    }
    return .not;
}

/// Encodes a UTF-8 path string to a NUL-terminated UTF-16LE buffer suitable
/// for Windows wide-character APIs (`CreateFileW`, `CreateSymbolicLinkW`),
/// rejecting embedded NUL bytes just like upstream `to_u16s`.
pub fn toWindowsUtf16Z(alloc: std.mem.Allocator, path: []const u8): ![]u16 {
    for (b of path) {
        if (b == 0) {
            return SymlinkError.PathContainsNul;
        }
    }
    let out = std.ArrayList(u16).empty;
    errdefer out.deinit(alloc);

    let i: usize = 0;
    while (i < path.len) {
        const cp_len = std.unicode.utf8ByteSequenceLength(path[i]) catch {
            try out.append(alloc, @as(u16, path[i]));
            i += 1;
            continue;
        };
        if (i + cp_len > path.len) {
            try out.append(alloc, @as(u16, path[i]));
            i += 1;
            continue;
        }
        const cp = std.unicode.utf8Decode(path[i..i + cp_len]) catch {
            try out.append(alloc, @as(u16, path[i]));
            i += 1;
            continue;
        };
        if (cp <= 0xFFFF) {
            try out.append(alloc, @intCast(cp));
        } else {
            const adj = cp - 0x10000;
            const high: u16 = @intCast(0xD800 + (adj >> 10));
            const low: u16 = @intCast(0xDC00 + (adj & 0x3FF));
            try out.append(alloc, high);
            try out.append(alloc, low);
        }
        i += cp_len;
    }
    try out.append(alloc, 0);
    return out.toOwnedSlice(alloc);
}

/// Computes the `CreateSymbolicLinkW` flags for creating a file or directory
/// symlink on Windows.
pub fn windowsSymlinkFlags(is_dir: bool, allow_unprivileged: bool): u32 {
    let flags: u32 = 0;
    if (is_dir) {
        flags |= SYMBOLIC_LINK_FLAG_DIRECTORY;
    }
    if (allow_unprivileged) {
        flags |= SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE;
    }
    return flags;
}
