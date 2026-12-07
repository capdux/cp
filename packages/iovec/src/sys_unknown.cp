// Unknown / WASM platform representation for `iovec` (mirrors `src/sys/unknown.rs`).

const std = @import("std");

/// Maximum length of an unknown/WASM `IoVec` slice (`usize::MAX`).
pub const UNKNOWN_MAX_LENGTH: usize = std.math.maxInt(usize);

/// Portable WASI/WASM `iovec`-compatible pointer + length pair.
pub struct WasmIoVec {
    pub ptr: [*]const u8,
    pub len: usize,
}

/// Mutable portable WASI/WASM `iovec`-compatible pointer + length pair.
pub struct WasmIoVecMut {
    pub ptr: [*]u8,
    pub len: usize,
}

/// Read-only fallback/WASM vectored I/O buffer.
pub struct UnknownIoVec {
    pub raw: WasmIoVec,

    /// Construct from a non-empty byte slice; returns `null` if `src.len == 0`.
    pub static fn fromBytes(src: []const u8): UnknownIoVec? {
        if (src.len == 0) {
            return null;
        }
        return UnknownIoVec {
            raw: WasmIoVec {
                ptr: src.ptr,
                len: src.len,
            },
        };
    }

    /// View this `UnknownIoVec` as a read-only byte slice.
    pub fn asBytes(): []const u8 {
        return unsafe { _.raw.ptr[0.._.raw.len] };
    }

    /// Return the byte length.
    pub fn byteLen(): usize {
        return _.raw.len;
    }
}

/// Mutable fallback/WASM vectored I/O buffer.
pub struct UnknownIoVecMut {
    pub raw: WasmIoVecMut,

    /// Construct from a non-empty mutable byte slice; returns `null` if `src.len == 0`.
    pub static fn fromBytesMut(src: []u8): UnknownIoVecMut? {
        if (src.len == 0) {
            return null;
        }
        return UnknownIoVecMut {
            raw: WasmIoVecMut {
                ptr: src.ptr,
                len: src.len,
            },
        };
    }

    /// View this `UnknownIoVecMut` as a read-only byte slice.
    pub fn asBytes(): []const u8 {
        return unsafe { _.raw.ptr[0.._.raw.len] };
    }

    /// View this `UnknownIoVecMut` as a mutable byte slice.
    pub fn asMutBytes(): []u8 {
        return unsafe { _.raw.ptr[0.._.raw.len] };
    }

    /// Return the byte length.
    pub fn byteLen(): usize {
        return _.raw.len;
    }
}
