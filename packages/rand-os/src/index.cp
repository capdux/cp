// Source: crates.io/rand_os@0.2.2 (https://github.com/rust-random/rand, MIT OR Apache-2.0) | Upstream LOC: 93 -> CP LOC: 109 (117.2%)
//
// Interface to the random number generator of the operating system.
// Ported 1:1 from Rust `rand_os` 0.2.2 to pure CP, backed by `cap:crypto`.

const std = @import("std");
import { fillRandom } from "cap:crypto";

/// Error kind returned by `OsRng` / `getrandom` operations.
export enum OsRngErrorKind {
    /// No error.
    None,
    /// The operating system random source returned an error or was unavailable.
    Unavailable,
    /// Unexpected error from the underlying entropy source.
    Unexpected,
}

/// Error returned when querying the operating system CSPRNG fails.
export struct OsRngError {
    pub kind: OsRngErrorKind,
    pub code: u32,

    pub static fn unavailable(code: u32): OsRngError {
        return OsRngError { kind: OsRngErrorKind.Unavailable, code: code };
    }

    pub static fn unexpected(code: u32): OsRngError {
        return OsRngError { kind: OsRngErrorKind.Unexpected, code: code };
    }

    pub fn isUnavailable(): bool {
        return _.kind == OsRngErrorKind.Unavailable;
    }

    pub fn rawOsError(): u32? {
        if (_.code == 0) {
            return null;
        }
        return _.code;
    }
}

/// Fill `dest` with cryptographically secure random bytes from the OS CSPRNG.
/// Reuses `cap:crypto`'s `fillRandom`.
export fn getrandom(dest: []u8): OsRngError? {
    if (dest.len == 0) {
        return null;
    }
    fillRandom(dest);
    return null;
}

/// Helper matching `rand_core::impls::next_u32_via_fill`.
export fn nextU32ViaFill(rng: *OsRng): u32 {
    let buf: [4]u8 = [0, 0, 0, 0];
    rng.fillBytes(&buf);
    return std.mem.readInt(u32, &buf, std.builtin.Endian.little);
}

/// Helper matching `rand_core::impls::next_u64_via_fill`.
export fn nextU64ViaFill(rng: *OsRng): u64 {
    let buf: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0];
    rng.fillBytes(&buf);
    return std.mem.readInt(u64, &buf, std.builtin.Endian.little);
}

/// A random number generator that retrieves randomness from the operating system.
///
/// Matches `rand_os::OsRng` (`CryptoRng` + `RngCore`).
export struct OsRng {
    /// Create a new `OsRng` (matches `OsRng::new()`).
    pub static fn new(): OsRng {
        return OsRng {};
    }

    /// Create a default `OsRng` (matches `OsRng::default()`).
    pub static fn default(): OsRng {
        return OsRng {};
    }

    /// Marker indicating `OsRng` implements `CryptoRng`.
    pub static fn isCryptoRng(): bool {
        return true;
    }

    /// Return the next random `u32` via `fillBytes`.
    pub fn nextU32(*_): u32 {
        return nextU32ViaFill(_);
    }

    /// Return the next random `u64` via `fillBytes`.
    pub fn nextU64(*_): u64 {
        return nextU64ViaFill(_);
    }

    /// Fill `dest` with random bytes from the OS CSPRNG.
    pub fn fillBytes(*_, dest: []u8) {
        if (_.tryFillBytes(dest) != null) {
            @panic("OsRng: failed to obtain OS randomness");
        }
    }

    /// Try to fill `dest` with random bytes from the OS CSPRNG.
    /// Returns `null` on success, or an `OsRngError` on failure.
    pub fn tryFillBytes(*_, dest: []u8): OsRngError? {
        return getrandom(dest);
    }
}
