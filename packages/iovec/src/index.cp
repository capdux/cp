// Source: crates.io/iovec@0.1.4 (https://github.com/carllerche/iovec, MIT/Apache-2.0) | Upstream LOC: 415 -> CP LOC: 468 (112.8%)
//
// iovec — A specialized byte slice type for performing vectored I/O operations.
//
// Provides a portable compatibility layer over OS-specific scatter/gather I/O
// buffer descriptors (`struct iovec` on Unix, `WSABUF` on Windows, `WasmIoVec`
// on unknown/WASM targets).
// Ported 1:1 from `iovec` v0.1.4 (`src/lib.rs`, `src/unix.rs`, `src/sys/*.rs`).

const std = @import("std");
import {
    UNIX_MAX_LENGTH,
    PosixIoVec,
    PosixIoVecConst,
    UnixIoVec,
    UnixIoVecMut,
    asOsSlice,
    asOsSliceMut,
} from "./sys_unix.cp";
import {
    WINDOWS_MAX_LENGTH,
    WsaBuf,
    WsaBufConst,
    WindowsIoVec,
    WindowsIoVecMut,
} from "./sys_windows.cp";
import {
    UNKNOWN_MAX_LENGTH,
    WasmIoVec,
    WasmIoVecMut,
    UnknownIoVec,
    UnknownIoVecMut,
} from "./sys_unknown.cp";

pub {
    UNIX_MAX_LENGTH,
    PosixIoVec,
    PosixIoVecConst,
    UnixIoVec,
    UnixIoVecMut,
    asOsSlice,
    asOsSliceMut,
    WINDOWS_MAX_LENGTH,
    WsaBuf,
    WsaBufConst,
    WindowsIoVec,
    WindowsIoVecMut,
    UNKNOWN_MAX_LENGTH,
    WasmIoVec,
    WasmIoVecMut,
    UnknownIoVec,
    UnknownIoVecMut,
};

/// Max length of an `IoVec` slice on the current host platform.
pub const MAX_LENGTH: usize = UNIX_MAX_LENGTH;

/// A specialized read-only byte slice type for performing vectored I/O operations.
///
/// Mirrors `iovec::IoVec` with C-ABI-compatible OS layout (`PosixIoVecConst` on Unix).
pub struct IoVec {
    pub sys: UnixIoVec,

    /// Create an `IoVec` from a non-empty byte slice.
    /// Returns `null` for zero-length slices (matching upstream `IoVec::from_bytes`).
    pub static fn fromBytes(slice: []const u8): IoVec? {
        const inner = UnixIoVec.fromBytes(slice) orelse return null;
        return IoVec { sys: inner };
    }

    /// View this `IoVec` as a standard byte slice (mirrors `Deref<Target=[u8]>` / `as_bytes`).
    pub fn asBytes(): []const u8 {
        return _.sys.asBytes();
    }

    /// Return the byte length of this `IoVec`.
    pub fn len(): usize {
        return _.sys.byteLen();
    }

    /// Return whether this `IoVec` is empty (always `false` for valid `fromBytes` instances).
    pub fn isEmpty(): bool {
        return _.sys.byteLen() == 0;
    }

    /// Return a sub-slice view `[start..end]` of this `IoVec` if non-empty and in bounds.
    pub fn subslice(start: usize, end: usize): IoVec? {
        const bytes = _.asBytes();
        if (start >= end || end > bytes.len) {
            return null;
        }
        return IoVec.fromBytes(bytes[start..end]);
    }
}

/// A specialized mutable byte slice type for performing vectored I/O read operations.
///
/// Mirrors `&mut iovec::IoVec` with C-ABI-compatible OS layout (`PosixIoVec` on Unix).
pub struct IoVecMut {
    pub sys: UnixIoVecMut,

    /// Create an `IoVecMut` from a non-empty mutable byte slice.
    /// Returns `null` for zero-length slices (matching upstream `IoVec::from_bytes_mut`).
    pub static fn fromBytesMut(slice: []u8): IoVecMut? {
        const inner = UnixIoVecMut.fromBytesMut(slice) orelse return null;
        return IoVecMut { sys: inner };
    }

    /// View this `IoVecMut` as a read-only byte slice.
    pub fn asBytes(): []const u8 {
        return _.sys.asBytes();
    }

    /// View this `IoVecMut` as a mutable byte slice (mirrors `DerefMut` / `as_mut_bytes`).
    pub fn asMutBytes(): []u8 {
        return _.sys.asMutBytes();
    }

    /// Convert to a read-only `IoVec` view.
    pub fn asReadOnly(): IoVec {
        return IoVec {
            sys: UnixIoVec {
                raw: PosixIoVecConst {
                    base: _.sys.raw.base,
                    len: _.sys.raw.len,
                },
            },
        };
    }

    /// Return the byte length of this `IoVecMut`.
    pub fn len(): usize {
        return _.sys.byteLen();
    }
}

/// Convert a slice of `IoVec` into a POSIX `PosixIoVecConst` slice suitable for `writev`.
pub fn iovecsAsOsSlice(iov: []const IoVec): []const PosixIoVecConst {
    return unsafe {
        const ptr: [*]const PosixIoVecConst = @ptrCast(iov.ptr);
        ptr[0..iov.len]
    };
}

/// Convert a mutable slice of `IoVecMut` into a mutable POSIX `PosixIoVec` slice suitable for `readv`.
pub fn iovecsAsOsSliceMut(iov: []IoVecMut): []PosixIoVec {
    return unsafe {
        const ptr: [*]PosixIoVec = @ptrCast(iov.ptr);
        ptr[0..iov.len]
    };
}

/// Compute total byte length across a slice of `IoVec` buffers.
pub fn totalBytes(iovs: []const IoVec): usize {
    let total: usize = 0;
    for (i of 0..iovs.len) {
        total += iovs[i].len();
    }
    return total;
}

/// Gather bytes from a sequence of `IoVec` buffers into `dst`, returning bytes copied.
pub fn gatherInto(iovs: []const IoVec, dst: []u8): usize {
    let offset: usize = 0;
    for (i of 0..iovs.len) {
        if (offset >= dst.len) {
            break;
        }
        const src = iovs[i].asBytes();
        const avail = dst.len - offset;
        const n = if (src.len < avail) src.len else avail;
        @memcpy(dst[offset..(offset + n)], src[0..n]);
        offset += n;
    }
    return offset;
}

/// Scatter bytes from `src` across a sequence of `IoVecMut` buffers, returning bytes copied.
pub fn scatterFrom(src: []const u8, iovs: []IoVecMut): usize {
    let offset: usize = 0;
    for (i of 0..iovs.len) {
        if (offset >= src.len) {
            break;
        }
        const dst = iovs[i].asMutBytes();
        const avail = src.len - offset;
        const n = if (dst.len < avail) dst.len else avail;
        @memcpy(dst[0..n], src[offset..(offset + n)]);
        offset += n;
    }
    return offset;
}
