// packages/argon2/src/algorithm.cp — Argon2 Algorithm and Version definitions
// Ported 1:1 from RustCrypto argon2 0.6.0 `src/algorithm.rs` & `src/version.rs`

import { Argon2Error } from "./error.cp";

/// Argon2d algorithm identifier string.
pub const ARGON2D_IDENT: string = "argon2d";

/// Argon2i algorithm identifier string.
pub const ARGON2I_IDENT: string = "argon2i";

/// Argon2id algorithm identifier string.
pub const ARGON2ID_IDENT: string = "argon2id";

/// Helper to compare two byte slices for equality.
fn sliceEq(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) return false;
        i += 1;
    }
    return true;
}

/// Serialize a `u32` as 4 little-endian bytes.
pub fn u32ToLeBytes(v: u32): [4]u8 {
    return [
        (v & 0xFF) as u8,
        ((v >> 8) & 0xFF) as u8,
        ((v >> 16) & 0xFF) as u8,
        ((v >> 24) & 0xFF) as u8,
    ];
}

/// Argon2 primitive type: variants of the algorithm.
pub enum Algorithm {
    /// Optimizes against GPU cracking but vulnerable to side-channels.
    ///
    /// Accesses the memory array in a password dependent order, reducing the
    /// possibility of time-memory tradeoff (TMTO).
    Argon2d,

    /// Optimized to resist side-channel leakage.
    ///
    /// Accesses the memory array in a password independent order, increasing the
    /// possibility of time-memory tradeoff (TMTO).
    Argon2i,

    /// Hybrid that mixes Argon2i and Argon2d passes (*default*).
    ///
    /// Uses the Argon2i approach for the first half pass over memory and
    /// Argon2d approach for subsequent passes.
    Argon2id,
}

/// Default Argon2 algorithm (`Algorithm.Argon2id`).
pub fn defaultAlgorithm(): Algorithm {
    return Algorithm.Argon2id;
}

/// Parse an `Algorithm` from a PHC identifier string (`"argon2d"`, `"argon2i"`, `"argon2id"`).
pub fn algorithmFromStr(name: []const u8): Algorithm? {
    if (sliceEq(name, "argon2d")) return Algorithm.Argon2d;
    if (sliceEq(name, "argon2i")) return Algorithm.Argon2i;
    if (sliceEq(name, "argon2id")) return Algorithm.Argon2id;
    return null;
}

/// Result wrapper for `algorithmNew`.
pub struct AlgorithmResult {
    pub ok: bool,
    pub value: Algorithm,
    pub err: Argon2Error,

    pub static fn success(v: Algorithm): AlgorithmResult {
        return AlgorithmResult { ok: true, value: v, err: Argon2Error.AlgorithmInvalid };
    }

    pub static fn failure(e: Argon2Error): AlgorithmResult {
        return AlgorithmResult { ok: false, value: Algorithm.Argon2id, err: e };
    }
}

/// Parse an `Algorithm` from the provided string, returning `Argon2Error.AlgorithmInvalid` on failure.
pub fn algorithmNew(id: []const u8): AlgorithmResult {
    if (alg := algorithmFromStr(id)) {
        return AlgorithmResult.success(alg);
    }
    return AlgorithmResult.failure(Argon2Error.AlgorithmInvalid);
}

/// Get the canonical PHC identifier string for an `Algorithm`.
pub fn algorithmAsStr(alg: Algorithm): string {
    if (alg == Algorithm.Argon2d) return ARGON2D_IDENT;
    if (alg == Algorithm.Argon2i) return ARGON2I_IDENT;
    return ARGON2ID_IDENT;
}

/// Convert an `Algorithm` to its RFC 9106 numeric primitive type (`0`, `1`, `2`).
pub fn algorithmToU32(alg: Algorithm): u32 {
    if (alg == Algorithm.Argon2d) return 0;
    if (alg == Algorithm.Argon2i) return 1;
    return 2;
}

/// Serialize `Algorithm` primitive type as 4 little-endian bytes.
pub fn algorithmToLeBytes(alg: Algorithm): [4]u8 {
    return u32ToLeBytes(algorithmToU32(alg));
}

/// Version of the Argon2 algorithm.
pub enum Version {
    /// Version 16 (`0x10` in hex).
    ///
    /// Performs overwrite internally on all passes.
    V0x10,

    /// Version 19 (`0x13` in hex, default).
    ///
    /// Performs XOR internally on passes after pass 0.
    V0x13,
}

/// Default Argon2 version (`Version.V0x13`).
pub fn defaultVersion(): Version {
    return Version.V0x13;
}

/// Convert a `Version` to its numeric RFC 9106 version identifier (`0x10` or `0x13`).
pub fn versionToU32(ver: Version): u32 {
    if (ver == Version.V0x10) return 0x10;
    return 0x13;
}

/// Result wrapper for `versionFromU32`.
pub struct VersionResult {
    pub ok: bool,
    pub value: Version,
    pub err: Argon2Error,

    pub static fn success(v: Version): VersionResult {
        return VersionResult { ok: true, value: v, err: Argon2Error.VersionInvalid };
    }

    pub static fn failure(e: Argon2Error): VersionResult {
        return VersionResult { ok: false, value: Version.V0x13, err: e };
    }
}

/// Parse a `Version` from a numeric version ID (`0x10` / `16` or `0x13` / `19`).
pub fn versionFromU32(version_id: u32): VersionResult {
    if (version_id == 0x10) return VersionResult.success(Version.V0x10);
    if (version_id == 0x13) return VersionResult.success(Version.V0x13);
    return VersionResult.failure(Argon2Error.VersionInvalid);
}

/// Serialize `Version` as 4 little-endian bytes.
pub fn versionToLeBytes(ver: Version): [4]u8 {
    return u32ToLeBytes(versionToU32(ver));
}
