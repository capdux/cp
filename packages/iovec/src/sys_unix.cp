// POSIX / Unix platform representation for `iovec` (mirrors `src/sys/unix.rs` & `src/unix.rs`).

const std = @import("std");

/// Maximum length of a Unix `IoVec` slice (`usize::MAX`).
pub const UNIX_MAX_LENGTH: usize = std.math.maxInt(usize);

/// C ABI-compatible POSIX `struct iovec` layout (`iov_base`, `iov_len`).
pub struct PosixIoVec {
    pub base: [*]u8,
    pub len: usize,
}

/// C ABI-compatible read-only POSIX `struct iovec` layout.
pub struct PosixIoVecConst {
    pub base: [*]const u8,
    pub len: usize,
}

/// Read-only Unix vectored I/O buffer.
pub struct UnixIoVec {
    pub raw: PosixIoVecConst,

    /// Construct from a non-empty byte slice; returns `null` if `src.len == 0`.
    pub static fn fromBytes(src: []const u8): UnixIoVec? {
        if (src.len == 0) {
            return null;
        }
        return UnixIoVec {
            raw: PosixIoVecConst {
                base: src.ptr,
                len: src.len,
            },
        };
    }

    /// View this `UnixIoVec` as a read-only byte slice.
    pub fn asBytes(): []const u8 {
        return unsafe { _.raw.base[0.._.raw.len] };
    }

    /// Return the underlying POSIX `iovec` struct.
    pub fn toPosix(): PosixIoVecConst {
        return _.raw;
    }

    /// Return the byte length.
    pub fn byteLen(): usize {
        return _.raw.len;
    }
}

/// Mutable Unix vectored I/O buffer.
pub struct UnixIoVecMut {
    pub raw: PosixIoVec,

    /// Construct from a non-empty mutable byte slice; returns `null` if `src.len == 0`.
    pub static fn fromBytesMut(src: []u8): UnixIoVecMut? {
        if (src.len == 0) {
            return null;
        }
        return UnixIoVecMut {
            raw: PosixIoVec {
                base: src.ptr,
                len: src.len,
            },
        };
    }

    /// View this `UnixIoVecMut` as a read-only byte slice.
    pub fn asBytes(): []const u8 {
        return unsafe { _.raw.base[0.._.raw.len] };
    }

    /// View this `UnixIoVecMut` as a mutable byte slice.
    pub fn asMutBytes(): []u8 {
        return unsafe { _.raw.base[0.._.raw.len] };
    }

    /// Return the underlying mutable POSIX `iovec` struct.
    pub fn toPosix(): PosixIoVec {
        return _.raw;
    }

    /// Return the byte length.
    pub fn byteLen(): usize {
        return _.raw.len;
    }
}

/// Convert a slice of `UnixIoVec` values into a `PosixIoVecConst` slice (mirrors `unix::as_os_slice`).
pub fn asOsSlice(iov: []const UnixIoVec): []const PosixIoVecConst {
    return unsafe {
        const ptr: [*]const PosixIoVecConst = @ptrCast(iov.ptr);
        ptr[0..iov.len]
    };
}

/// Convert a mutable slice of `UnixIoVecMut` values into a mutable `PosixIoVec` slice (mirrors `unix::as_os_slice_mut`).
pub fn asOsSliceMut(iov: []UnixIoVecMut): []PosixIoVec {
    return unsafe {
        const ptr: [*]PosixIoVec = @ptrCast(iov.ptr);
        ptr[0..iov.len]
    };
}
