// fslock/src/string.cp — Cross-platform OS-native string handling (`OsStr`, `OsString`, `EitherOsStr`).
// Mirrors upstream `fslock/src/string.rs` + platform string conversions with zero interior NUL invariants.

const std = @import("std");

/// Error returned when validating or allocating an OS-native path string.
pub enum OsStringError: u8 {
    None = 0,
    InteriorNul = 1,
    EmptyPath = 2,
    PathTooLong = 3,
    OutOfMemory = 4,
    InvalidUtf8 = 5,
    InvalidUtf16 = 6,
}

/// Borrowed view of an OS-native byte string (without trailing NUL in `len`).
/// On POSIX this wraps raw UTF-8/arbitrary bytes; trailing NUL is tracked explicitly.
pub struct OsStr {
    bytes: []const u8,
    nul_terminated: bool = false,

    /// Construct a borrowed `OsStr` from raw bytes (strips a single trailing NUL if present).
    pub static fn fromBytes(raw: []const u8): OsStr {
        if (raw.len > 0 && raw[raw.len - 1] == 0) {
            return OsStr {
                bytes: raw[0 .. raw.len - 1],
                nul_terminated: true,
            };
        }
        return OsStr {
            bytes: raw,
            nul_terminated: false,
        };
    }

    /// Construct a borrowed `OsStr` from a NUL-terminated sentinel slice.
    pub static fn fromSentinel(raw: [:0]const u8): OsStr {
        return OsStr {
            bytes: raw[0..raw.len],
            nul_terminated: true,
        };
    }

    /// Return the underlying byte slice (excluding any trailing NUL).
    pub fn asBytes(): []const u8 {
        return _.bytes;
    }

    /// Return byte length excluding trailing NUL.
    pub fn len(): usize {
        return _.bytes.len;
    }

    /// Return `true` if empty.
    pub fn isEmpty(): bool {
        return _.bytes.len == 0;
    }

    /// Return `true` if the backing buffer is already NUL-terminated.
    pub fn isNulTerminated(): bool {
        return _.nul_terminated;
    }

    /// Check whether this path contains an interior NUL byte.
    pub fn hasInteriorNul(): bool {
        return std.mem.indexOfScalar(u8, _.bytes, 0) != null;
    }

    /// Compare two `OsStr` instances for byte equality.
    pub fn eql(other: OsStr): bool {
        return std.mem.eql(u8, _.bytes, other.bytes);
    }

    /// Compare against a plain byte slice.
    pub fn eqlBytes(other: []const u8): bool {
        return std.mem.eql(u8, _.bytes, other);
    }

    /// Return a UTF-8 slice if valid UTF-8, otherwise `null`.
    pub fn toStr(): ([]const u8)? {
        if (std.unicode.utf8ValidateSlice(_.bytes)) {
            return _.bytes;
        }
        return null;
    }

    /// Copy into an owned NUL-terminated `OsString`.
    pub fn intoOsString(alloc: std.mem.Allocator): !OsString {
        return try OsString.fromBytes(alloc, _.bytes);
    }

    /// Format into a caller-provided buffer with lossy replacement for invalid UTF-8 bytes.
    pub fn formatLossy(out: []u8): []const u8 {
        let pos: usize = 0;
        for (i of 0.._.bytes.len) {
            if (pos >= out.len) break;
            const b = _.bytes[i];
            if (b >= 0x20 && b < 0x7f) {
                out[pos] = b;
                pos += 1;
            } else {
                out[pos] = '?';
                pos += 1;
            }
        }
        return out[0..pos];
    }
}

/// Owned, NUL-terminated OS-native string allocation.
/// Always guarantees `buf[len] == 0` so it can be passed directly to POSIX syscalls.
pub struct OsString {
    buf: []u8,
    len_bytes: usize,
    alloc: std.mem.Allocator,
    owns_memory: bool = true,

    /// Allocate a new NUL-terminated `OsString` from `raw` bytes.
    /// Rejects interior NUL bytes; accepts a single trailing NUL byte.
    pub static fn fromBytes(alloc: std.mem.Allocator, raw: []const u8): !OsString {
        const eff_len = if (raw.len > 0 && raw[raw.len - 1] == 0) raw.len - 1 else raw.len;
        if (std.mem.indexOfScalar(u8, raw[0..eff_len], 0) != null) {
            return error.InteriorNul;
        }
        let buf = try unsafe { alloc.alloc(u8, eff_len + 1) };
        if (eff_len > 0) {
            @memcpy(buf[0..eff_len], raw[0..eff_len]);
        }
        buf[eff_len] = 0;
        return OsString {
            buf: buf,
            len_bytes: eff_len,
            alloc: alloc,
            owns_memory: true,
        };
    }

    /// Allocate an empty NUL-terminated `OsString`.
    pub static fn empty(alloc: std.mem.Allocator): !OsString {
        return try OsString.fromBytes(alloc, "");
    }

    /// Release the owned buffer.
    pub fn deinit(*_) {
        if (_.owns_memory && _.buf.len > 0) {
            unsafe { _.alloc.free(_.buf); }
            _.buf = _.buf[0..0];
            _.len_bytes = 0;
            _.owns_memory = false;
        }
    }

    /// Borrow as an `OsStr`.
    pub fn asOsStr(): OsStr {
        return OsStr {
            bytes: _.buf[0.._.len_bytes],
            nul_terminated: true,
        };
    }

    /// Return the underlying byte slice excluding the trailing NUL.
    pub fn asBytes(): []const u8 {
        return _.buf[0.._.len_bytes];
    }

    /// Return a NUL-terminated slice suitable for C/POSIX FFI.
    pub fn asSentinel(): [:0]const u8 {
        return _.buf[0.._.len_bytes :0];
    }

    /// Return length in bytes (excluding trailing NUL).
    pub fn len(): usize {
        return _.len_bytes;
    }

    /// Return `true` if empty.
    pub fn isEmpty(): bool {
        return _.len_bytes == 0;
    }

    /// Clone into an independent `OsString`.
    pub fn clone(): !OsString {
        return try OsString.fromBytes(_.alloc, _.asBytes());
    }

    /// Compare for byte equality.
    pub fn eql(other: OsString): bool {
        return std.mem.eql(u8, _.asBytes(), other.asBytes());
    }
}

/// Tag for `EitherOsStr`.
pub enum EitherOsStrKind: u8 {
    Borrowed = 0,
    Owned = 1,
}

/// Either a borrowed `OsStr` (zero-copy when already NUL-terminated) or an owned `OsString`.
pub struct EitherOsStr {
    kind: EitherOsStrKind,
    borrowed: OsStr,
    owned: OsString?,

    /// Wrap a borrowed `OsStr`.
    pub static fn fromBorrowed(s: OsStr): EitherOsStr {
        return EitherOsStr {
            kind: EitherOsStrKind.Borrowed,
            borrowed: s,
            owned: null,
        };
    }

    /// Wrap an owned `OsString`.
    pub static fn fromOwned(s: OsString): EitherOsStr {
        return EitherOsStr {
            kind: EitherOsStrKind.Owned,
            borrowed: s.asOsStr(),
            owned: s,
        };
    }

    /// Return `true` if this instance holds a borrowed slice.
    pub fn isBorrowed(): bool {
        return _.kind == EitherOsStrKind.Borrowed;
    }

    /// Return `true` if this instance holds an owned allocation.
    pub fn isOwned(): bool {
        return _.kind == EitherOsStrKind.Owned;
    }

    /// Borrow as `OsStr`.
    pub fn asOsStr(): OsStr {
        if (_.kind == EitherOsStrKind.Owned) {
            if (o := _.owned) {
                return o.asOsStr();
            }
        }
        return _.borrowed;
    }

    /// Return the underlying bytes without trailing NUL.
    pub fn asBytes(): []const u8 {
        return _.asOsStr().asBytes();
    }

    /// Convert into an owned `OsString`.
    pub fn intoOsString(alloc: std.mem.Allocator): !OsString {
        if (_.kind == EitherOsStrKind.Owned) {
            if (o := _.owned) {
                return try o.clone();
            }
        }
        return try OsString.fromBytes(alloc, _.borrowed.asBytes());
    }

    /// Release owned memory if `Owned`; no-op if `Borrowed`.
    pub fn deinit(*_) {
        if (_.kind == EitherOsStrKind.Owned) {
            if (_.owned != null) {
                _.owned.?.deinit();
                _.owned = null;
            }
        }
    }
}

/// Validate that `path` has no interior NUL byte. A single trailing NUL byte is allowed.
pub fn validatePathNoInteriorNul(path: []const u8): OsStringError {
    if (path.len == 0) {
        return OsStringError.EmptyPath;
    }
    const check_len = if (path[path.len - 1] == 0) path.len - 1 else path.len;
    if (check_len == 0) {
        return OsStringError.EmptyPath;
    }
    if (std.mem.indexOfScalar(u8, path[0..check_len], 0) != null) {
        return OsStringError.InteriorNul;
    }
    if (check_len >= 4095) {
        return OsStringError.PathTooLong;
    }
    return OsStringError.None;
}

/// Convert a byte slice into `EitherOsStr`:
/// - If already trailing-NUL-terminated (and no interior NUL), returns `Borrowed` without allocation.
/// - Otherwise allocates an `Owned` NUL-terminated `OsString`.
pub fn makeOsStr(alloc: std.mem.Allocator, raw: []const u8): !EitherOsStr {
    const check = validatePathNoInteriorNul(raw);
    if (check == OsStringError.InteriorNul) {
        return error.InteriorNul;
    }
    if (check == OsStringError.EmptyPath) {
        return error.EmptyPath;
    }
    if (raw.len > 0 && raw[raw.len - 1] == 0) {
        return EitherOsStr.fromBorrowed(OsStr.fromBytes(raw));
    }
    const owned = try OsString.fromBytes(alloc, raw);
    return EitherOsStr.fromOwned(owned);
}

/// Encode a path into a stack-allocated NUL-terminated buffer for zero-heap POSIX syscalls.
pub fn copyPathToStackBuf(path: []const u8, out: []u8): ![:0]const u8 {
    const check = validatePathNoInteriorNul(path);
    if (check == OsStringError.InteriorNul) return error.InteriorNul;
    if (check == OsStringError.EmptyPath) return error.EmptyPath;
    const eff_len = if (path[path.len - 1] == 0) path.len - 1 else path.len;
    if (eff_len + 1 > out.len) return error.PathTooLong;
    @memcpy(out[0..eff_len], path[0..eff_len]);
    out[eff_len] = 0;
    return out[0..eff_len :0];
}
