// Windows platform representation for `iovec` (mirrors `src/sys/windows.rs`).

const std = @import("std");

/// Maximum length of a Windows `WSABUF`-backed `IoVec` slice (`u32::MAX`).
pub const WINDOWS_MAX_LENGTH: usize = std.math.maxInt(u32);

/// WinSock2 `WSABUF` C-compatible structure (`ULONG len; CHAR *buf;`).
pub struct WsaBuf {
    pub len: u32,
    pub buf: [*]u8,
}

/// Read-only WinSock2 `WSABUF` view.
pub struct WsaBufConst {
    pub len: u32,
    pub buf: [*]const u8,
}

/// Read-only Windows vectored I/O buffer backed by `WSABUF`.
pub struct WindowsIoVec {
    pub raw: WsaBufConst,

    /// Construct from a non-empty byte slice with `len <= WINDOWS_MAX_LENGTH`.
    pub static fn fromBytes(src: []const u8): WindowsIoVec? {
        if (src.len == 0 || src.len > WINDOWS_MAX_LENGTH) {
            return null;
        }
        return WindowsIoVec {
            raw: WsaBufConst {
                len: @intCast(src.len),
                buf: src.ptr,
            },
        };
    }

    /// View this `WindowsIoVec` as a read-only byte slice.
    pub fn asBytes(): []const u8 {
        const n: usize = @intCast(_.raw.len);
        return unsafe { _.raw.buf[0..n] };
    }

    /// Return the underlying `WsaBufConst` struct.
    pub fn toWsaBuf(): WsaBufConst {
        return _.raw;
    }

    /// Return the byte length.
    pub fn byteLen(): usize {
        return @intCast(_.raw.len);
    }
}

/// Mutable Windows vectored I/O buffer backed by `WSABUF`.
pub struct WindowsIoVecMut {
    pub raw: WsaBuf,

    /// Construct from a non-empty mutable byte slice with `len <= WINDOWS_MAX_LENGTH`.
    pub static fn fromBytesMut(src: []u8): WindowsIoVecMut? {
        if (src.len == 0 || src.len > WINDOWS_MAX_LENGTH) {
            return null;
        }
        return WindowsIoVecMut {
            raw: WsaBuf {
                len: @intCast(src.len),
                buf: src.ptr,
            },
        };
    }

    /// View this `WindowsIoVecMut` as a read-only byte slice.
    pub fn asBytes(): []const u8 {
        const n: usize = @intCast(_.raw.len);
        return unsafe { _.raw.buf[0..n] };
    }

    /// View this `WindowsIoVecMut` as a mutable byte slice.
    pub fn asMutBytes(): []u8 {
        const n: usize = @intCast(_.raw.len);
        return unsafe { _.raw.buf[0..n] };
    }

    /// Return the underlying mutable `WsaBuf` struct.
    pub fn toWsaBuf(): WsaBuf {
        return _.raw;
    }

    /// Return the byte length.
    pub fn byteLen(): usize {
        return @intCast(_.raw.len);
    }
}
