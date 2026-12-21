// fslock/src/windows.cp — Windows Win32 LockFileEx/CreateFileW constants, UTF-16 path helpers, and backend model.
// Mirrors upstream `fslock/src/windows.rs` (OVERLAPPED locking, wide string encoding, Win32 error mapping).

import { FsLockError } from "./unix.cp";

const std = @import("std");
const builtin = @import("builtin");

/// Win32 access and sharing constants matching `fslock/src/windows.rs`.
pub const WIN_GENERIC_READ: u32 = 0x8000_0000;
pub const WIN_GENERIC_WRITE: u32 = 0x4000_0000;
pub const WIN_FILE_SHARE_READ: u32 = 0x0000_0001;
pub const WIN_FILE_SHARE_WRITE: u32 = 0x0000_0002;
pub const WIN_FILE_SHARE_DELETE: u32 = 0x0000_0004;
pub const WIN_OPEN_ALWAYS: u32 = 4;
pub const WIN_FILE_ATTRIBUTE_NORMAL: u32 = 0x0000_0080;
pub const WIN_FILE_BEGIN: u32 = 0;

/// Win32 `LockFileEx` flags.
pub const WIN_LOCKFILE_FAIL_IMMEDIATELY: u32 = 0x0000_0001;
pub const WIN_LOCKFILE_EXCLUSIVE_LOCK: u32 = 0x0000_0002;

/// Win32 error codes returned by `GetLastError()`.
pub const WIN_ERROR_FILE_NOT_FOUND: u32 = 2;
pub const WIN_ERROR_PATH_NOT_FOUND: u32 = 3;
pub const WIN_ERROR_ACCESS_DENIED: u32 = 5;
pub const WIN_ERROR_INVALID_HANDLE: u32 = 6;
pub const WIN_ERROR_NOT_ENOUGH_MEMORY: u32 = 8;
pub const WIN_ERROR_SHARING_VIOLATION: u32 = 32;
pub const WIN_ERROR_LOCK_VIOLATION: u32 = 33;
pub const WIN_ERROR_FILENAME_EXCED_RANGE: u32 = 206;
pub const WIN_ERROR_IO_PENDING: u32 = 997;

/// Lock range size used by upstream `fslock/src/windows.rs` (`1` byte at offset `0`).
pub const WIN_LOCK_BYTE_COUNT_LOW: u32 = 1;
pub const WIN_LOCK_BYTE_COUNT_HIGH: u32 = 0;

/// Maximum UTF-16 code units in a stack-buffered Windows wide path.
pub const WIN_MAX_WIDE_PATH: usize = 32768;

/// Win32 `OVERLAPPED` structure layout for `LockFileEx` / `UnlockFileEx`.
pub struct WinOverlapped {
    internal: usize = 0,
    internal_high: usize = 0,
    offset: u32 = 0,
    offset_high: u32 = 0,
    event_handle: usize = 0,

    pub static fn zeroed(): WinOverlapped {
        return WinOverlapped {
            internal: 0,
            internal_high: 0,
            offset: 0,
            offset_high: 0,
            event_handle: 0,
        };
    }

    pub static fn atOffset(byte_offset: u64): WinOverlapped {
        return WinOverlapped {
            internal: 0,
            internal_high: 0,
            offset: @truncate(byte_offset),
            offset_high: @truncate(byte_offset >> 32),
            event_handle: 0,
        };
    }

    pub fn byteOffset(): u64 {
        return (@as(u64, _.offset_high) << 32) | @as(u64, _.offset);
    }
}

/// Parameters for Win32 `CreateFileW` open call.
pub struct WinOpenParams {
    desired_access: u32 = WIN_GENERIC_READ | WIN_GENERIC_WRITE,
    share_mode: u32 = WIN_FILE_SHARE_READ | WIN_FILE_SHARE_WRITE | WIN_FILE_SHARE_DELETE,
    creation_disposition: u32 = WIN_OPEN_ALWAYS,
    flags_and_attributes: u32 = WIN_FILE_ATTRIBUTE_NORMAL,

    pub static fn defaultLockFile(): WinOpenParams {
        return WinOpenParams {};
    }

    pub fn allowsSharedReaders(): bool {
        return (_.share_mode & WIN_FILE_SHARE_READ) != 0;
    }

    pub fn allowsSharedWriters(): bool {
        return (_.share_mode & WIN_FILE_SHARE_WRITE) != 0;
    }
}

/// Parameters for Win32 `LockFileEx` / `UnlockFileEx` call.
pub struct WinLockParams {
    flags: u32,
    bytes_low: u32 = WIN_LOCK_BYTE_COUNT_LOW,
    bytes_high: u32 = WIN_LOCK_BYTE_COUNT_HIGH,
    overlapped: WinOverlapped = WinOverlapped.zeroed(),

    pub static fn blockingExclusive(): WinLockParams {
        return WinLockParams {
            flags: WIN_LOCKFILE_EXCLUSIVE_LOCK,
        };
    }

    pub static fn nonBlockingExclusive(): WinLockParams {
        return WinLockParams {
            flags: WIN_LOCKFILE_EXCLUSIVE_LOCK | WIN_LOCKFILE_FAIL_IMMEDIATELY,
        };
    }

    pub static fn blockingShared(): WinLockParams {
        return WinLockParams {
            flags: 0,
        };
    }

    pub static fn nonBlockingShared(): WinLockParams {
        return WinLockParams {
            flags: WIN_LOCKFILE_FAIL_IMMEDIATELY,
        };
    }

    pub fn isExclusive(): bool {
        return (_.flags & WIN_LOCKFILE_EXCLUSIVE_LOCK) != 0;
    }

    pub fn isNonBlocking(): bool {
        return (_.flags & WIN_LOCKFILE_FAIL_IMMEDIATELY) != 0;
    }
}

/// Map a Win32 error code from `GetLastError()` to `FsLockError`.
pub fn mapWin32Error(code: u32): FsLockError {
    return switch (code) {
        WIN_ERROR_LOCK_VIOLATION, WIN_ERROR_SHARING_VIOLATION, WIN_ERROR_IO_PENDING => FsLockError.WouldBlock,
        WIN_ERROR_ACCESS_DENIED => FsLockError.AccessDenied,
        WIN_ERROR_FILE_NOT_FOUND, WIN_ERROR_PATH_NOT_FOUND => FsLockError.NotFound,
        WIN_ERROR_INVALID_HANDLE => FsLockError.InvalidDescriptor,
        WIN_ERROR_NOT_ENOUGH_MEMORY => FsLockError.OutOfMemory,
        WIN_ERROR_FILENAME_EXCED_RANGE => FsLockError.PathTooLong,
        else => FsLockError.IoFailure,
    };
}

/// Return `true` if a Win32 error code indicates contention (already locked).
pub fn isWin32WouldBlock(code: u32): bool {
    return code == WIN_ERROR_LOCK_VIOLATION || code == WIN_ERROR_IO_PENDING;
}

/// Owned UTF-16LE NUL-terminated wide string mirroring `fslock::windows::OsString`.
pub struct WinWideString {
    units: []u16,
    len_units: usize,
    alloc: std.mem.Allocator,

    /// Encode a UTF-8 path into NUL-terminated UTF-16LE code units.
    /// Rejects interior NUL code units; allows a single trailing NUL.
    pub static fn fromUtf8(alloc: std.mem.Allocator, utf8: []const u8): FsLockError!WinWideString {
        if (utf8.len == 0) return FsLockError.EmptyPath;
        const eff_len = if (utf8[utf8.len - 1] == 0) utf8.len - 1 else utf8.len;
        if (eff_len == 0) return FsLockError.EmptyPath;
        if (std.mem.indexOfScalar(u8, utf8[0..eff_len], 0) != null) {
            return FsLockError.InteriorNul;
        }
        const slice = utf8[0..eff_len];

        // Count required UTF-16 code units.
        let count: usize = 0;
        let idx: usize = 0;
        while (idx < slice.len) {
            const seq_len = std.unicode.utf8ByteSequenceLength(slice[idx]) catch return FsLockError.IoFailure;
            if (idx + seq_len > slice.len) return FsLockError.IoFailure;
            const cp = std.unicode.utf8Decode(slice[idx .. idx + seq_len]) catch return FsLockError.IoFailure;
            count += if (cp <= 0xFFFF) @as(usize, 1) else @as(usize, 2);
            idx += seq_len;
        }

        let buf = unsafe { alloc.alloc(u16, count + 1) } catch return FsLockError.OutOfMemory;
        let out_pos: usize = 0;
        idx = 0;
        while (idx < slice.len) {
            const seq_len = std.unicode.utf8ByteSequenceLength(slice[idx]) catch {
                unsafe { alloc.free(buf); }
                return FsLockError.IoFailure;
            };
            const cp = std.unicode.utf8Decode(slice[idx .. idx + seq_len]) catch {
                unsafe { alloc.free(buf); }
                return FsLockError.IoFailure;
            };
            if (cp <= 0xFFFF) {
                buf[out_pos] = @intCast(cp);
                out_pos += 1;
            } else {
                const v = cp - 0x10000;
                buf[out_pos] = @intCast(0xD800 + (v >> 10));
                buf[out_pos + 1] = @intCast(0xDC00 + (v & 0x3FF));
                out_pos += 2;
            }
            idx += seq_len;
        }
        buf[out_pos] = 0;

        return WinWideString {
            units: buf,
            len_units: out_pos,
            alloc: alloc,
        };
    }

    /// Free the allocated UTF-16LE buffer.
    pub fn deinit(*_) {
        if (_.units.len > 0) {
            unsafe { _.alloc.free(_.units); }
            _.units = _.units[0..0];
            _.len_units = 0;
        }
    }

    /// Return the UTF-16LE code units excluding the trailing NUL.
    pub fn asSlice(): []const u16 {
        return _.units[0.._.len_units];
    }

    /// Return the NUL-terminated UTF-16LE slice.
    pub fn asSentinel(): [:0]const u16 {
        return _.units[0.._.len_units :0];
    }

    /// Return number of UTF-16 code units excluding trailing NUL.
    pub fn len(): usize {
        return _.len_units;
    }

    /// Decode back into UTF-8 bytes in `out_buf`.
    pub fn decodeUtf8(out_buf: []u8): FsLockError![]const u8 {
        let out_pos: usize = 0;
        let i: usize = 0;
        while (i < _.len_units) {
            const u = _.units[i];
            let cp: u21 = 0;
            if (u >= 0xD800 && u <= 0xDBFF) {
                if (i + 1 >= _.len_units) return FsLockError.IoFailure;
                const lo = _.units[i + 1];
                if (lo < 0xDC00 || lo > 0xDFFF) return FsLockError.IoFailure;
                cp = 0x10000 + ((@as(u21, u - 0xD800) << 10) | @as(u21, lo - 0xDC00));
                i += 2;
            } else {
                cp = @intCast(u);
                i += 1;
            }
            let tmp: [4]u8 = undefined;
            const n = std.unicode.utf8Encode(cp, &tmp) catch return FsLockError.IoFailure;
            if (out_pos + n > out_buf.len) return FsLockError.PathTooLong;
            @memcpy(out_buf[out_pos .. out_pos + n], tmp[0..n]);
            out_pos += n;
        }
        return out_buf[0..out_pos];
    }
}

/// Return `true` when compiled for Windows targets.
pub fn isWindowsTarget(): bool {
    return builtin.os.tag == .windows;
}
