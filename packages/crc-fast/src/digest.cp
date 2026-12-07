// High-level crc-fast API: Digest, checksum, checksum_with_params, checksum_combine, checksum_file
// 1:1 port of crates.io/crc-fast@1.10.0 src/lib.rs

const std = @import("std");
const builtin = @import("builtin");
import { CrcAlgorithm, CrcParams, paramsForAlgorithm } from "./consts.cp";
import { combineChecksums } from "./combine.cp";
import { updateState } from "./software.cp";

/// Error set for file-based checksum computation.
pub const ChecksumFileError = error {
    FileOpenFailed,
    FileReadFailed,
    PathTooLong,
    UnsupportedPlatform,
};

/// Streaming CRC digest matching `crc_fast::Digest`.
pub struct Digest {
    params: CrcParams,
    state: u64,
    amount: u64,

    /// Creates a new `Digest` for a standard `CrcAlgorithm`.
    pub static fn new(algorithm: CrcAlgorithm): Digest {
        return Digest.newWithParams(paramsForAlgorithm(algorithm));
    }

    /// Creates a new `Digest` with custom `CrcParams`.
    pub static fn newWithParams(params: CrcParams): Digest {
        return Digest {
            params: params,
            state: params.init_algorithm,
            amount: 0,
        };
    }

    /// Creates a new `Digest` initialized with a previously finalized checksum and byte count.
    pub static fn newWithInitState(algorithm: CrcAlgorithm, init_state: u64): Digest {
        const params = paramsForAlgorithm(algorithm);
        return Digest {
            params: params,
            state: init_state ^ params.xorout,
            amount: 0,
        };
    }

    /// Feeds `data` into the running CRC state.
    pub fn update(*_, data: []const u8) {
        _.state = updateState(_.state, data, _.params);
        _.amount += @as(u64, data.len);
    }

    /// Returns the finalized checksum value (applying `xorout`).
    pub fn finalize(): u64 {
        return _.state ^ _.params.xorout;
    }

    /// Finalizes and resets the digest to its initial state.
    pub fn finalizeReset(*_): u64 {
        const res = _.finalize();
        _.reset();
        return res;
    }

    /// Resets the digest state and byte counter to initial values.
    pub fn reset(*_) {
        _.state = _.params.init_algorithm;
        _.amount = 0;
    }

    /// Combines another `Digest` (representing subsequent bytes) into this `Digest`.
    pub fn combine(*_, other: Digest) {
        _.amount += other.amount;
        const other_chk = other.finalize();
        const combined = combineChecksums(_.finalize(), other_chk, other.amount, _.params);
        _.state = combined ^ _.params.xorout;
    }

    /// Returns total bytes processed so far.
    pub fn getAmount(): u64 {
        return _.amount;
    }

    /// Returns the active `CrcParams`.
    pub fn getParams(): CrcParams {
        return _.params;
    }
}

/// Computes the CRC checksum of `buf` for a standard `CrcAlgorithm`.
pub fn checksum(algorithm: CrcAlgorithm, buf: []const u8): u64 {
    return checksumWithParams(paramsForAlgorithm(algorithm), buf);
}

/// Computes the CRC checksum of `buf` using custom `CrcParams`.
pub fn checksumWithParams(params: CrcParams, buf: []const u8): u64 {
    let d = Digest.newWithParams(params);
    d.update(buf);
    return d.finalize();
}

/// Combines two checksums (`checksum1` followed by `checksum2` of length `checksum2_len`).
pub fn checksumCombine(algorithm: CrcAlgorithm, checksum1: u64, checksum2: u64, checksum2_len: u64): u64 {
    return combineChecksums(checksum1, checksum2, checksum2_len, paramsForAlgorithm(algorithm));
}

/// Combines two checksums using custom `CrcParams`.
pub fn checksumCombineWithParams(params: CrcParams, checksum1: u64, checksum2: u64, checksum2_len: u64): u64 {
    return combineChecksums(checksum1, checksum2, checksum2_len, params);
}

/// Computes the CRC checksum of a file on disk (POSIX `open`/`read`/`close` streaming in 64 KiB chunks).
pub fn checksumFile(algorithm: CrcAlgorithm, path: []const u8): !u64 {
    return checksumFileWithParams(paramsForAlgorithm(algorithm), path);
}

/// Computes the CRC checksum of a file on disk using custom `CrcParams`.
pub fn checksumFileWithParams(params: CrcParams, path: []const u8): !u64 {
    if (builtin.os.tag == .windows) return ChecksumFileError.UnsupportedPlatform;
    if (path.len == 0 || path.len >= 4096) return ChecksumFileError.PathTooLong;

    let zbuf: [4097]u8 = undefined;
    @memcpy(zbuf[0..path.len], path);
    zbuf[path.len] = 0;

    const fd = std.c.open(zbuf[0..path.len :0].ptr, std.c.O { .ACCMODE = .RDONLY }, @as(std.c.mode_t, 0));
    if (fd < 0) return ChecksumFileError.FileOpenFailed;
    defer * = std.c.close(fd);

    let d = Digest.newWithParams(params);
    let buf: [8192]u8 = undefined;
    while (true) {
        const n = std.c.read(fd, &buf, buf.len);
        if (n < 0) return ChecksumFileError.FileReadFailed;
        if (n == 0) break;
        d.update(buf[0..@intCast(n)]);
    }
    return d.finalize();
}

/// Returns a human-readable identifier for the active calculator backend.
pub fn getCalculatorTarget(): []const u8 {
    return "software-slice16";
}
