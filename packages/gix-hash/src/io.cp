// I/O hashing utilities and passthrough `HashWriter`.
// 1:1 port of `gix-hash/src/io.rs`.

const std = @import("std");
import { CpVec } from "cap:col";
import { Kind, HashErrorKind, appendBytes } from "./kind.cp";
import { ObjectId } from "./objectId.cp";
import { Hasher, hasher } from "./hasher.cp";

/// Progress & cancellation tracker mirroring `gix_utils::progress::Progress`
/// plus `AtomicBool` interrupt flag.
pub struct HashProgress {
    pub total_bytes: u64 = 0;
    pub processed_bytes: u64 = 0;
    pub should_interrupt: bool = false;

    /// Initializes a new progress tracker.
    pub static fn new(): HashProgress {
        return HashProgress {
            total_bytes: 0,
            processed_bytes: 0,
            should_interrupt: false,
        };
    }

    /// Sets the expected total byte count.
    pub fn initTotal(*_, total: u64) {
        _.total_bytes = total;
        _.processed_bytes = 0;
    }

    /// Increments processed bytes by `delta`.
    pub fn incBy(*_, delta: u64) {
        _.processed_bytes += delta;
    }

    /// Signals cancellation.
    pub fn interrupt(*_) {
        _.should_interrupt = true;
    }
}

/// Result of an I/O hashing operation (`bytes`, `bytesWithHasher`, `bytesOfFile`).
pub struct IoHashResult {
    pub ok: bool = false;
    pub id: ObjectId = ObjectId {};
    pub err_kind: HashErrorKind = HashErrorKind.None;
}

/// Hashes the first `num_bytes_from_start` bytes of `input` using the provided `h`
/// hasher, updating `progress` in 64 KiB chunks and checking for interruption.
/// Mirrors `gix_hash::io::bytes_with_hasher`.
pub fn bytesWithHasher(
    input: []const u8,
    num_bytes_from_start: u64,
    h: *Hasher,
    progress: *HashProgress,
): IoHashResult {
    progress.initTotal(num_bytes_from_start);
    const target_len: usize = @as(usize, @intCast(num_bytes_from_start));
    if (input.len < target_len) {
        return IoHashResult {
            ok: false,
            id: ObjectId {},
            err_kind: HashErrorKind.IoFailure,
        };
    }

    const CHUNK_SIZE: usize = 65535;
    let offset: usize = 0;
    while (offset < target_len) {
        const rem = target_len - offset;
        const step = if (rem < CHUNK_SIZE) rem else CHUNK_SIZE;
        h.update(input[offset..(offset + step)]);
        offset += step;
        progress.incBy(@as(u64, @intCast(step)));
        if (progress.should_interrupt) {
            return IoHashResult {
                ok: false,
                id: ObjectId {},
                err_kind: HashErrorKind.Interrupted,
            };
        }
    }

    return IoHashResult {
        ok: true,
        id: h.tryFinalize(),
        err_kind: HashErrorKind.None,
    };
}

/// Hashes the first `num_bytes_from_start` bytes of `input` using hash `kind_val`.
/// Mirrors `gix_hash::io::bytes`.
pub fn bytes(
    input: []const u8,
    num_bytes_from_start: u64,
    kind_val: Kind,
    progress: *HashProgress,
): IoHashResult {
    let h = hasher(kind_val);
    return bytesWithHasher(input, num_bytes_from_start, &h, progress);
}

/// A utility that automatically computes a hash digest while writing bytes
/// into an inner `CpVec<u8>` buffer.
/// Mirrors `gix_hash::io::Write<T>`.
pub struct HashWriter {
    pub hash: Hasher;
    pub inner: CpVec<u8>;

    /// Creates a new `HashWriter` hashing all written bytes with `object_hash`.
    pub static fn new(object_hash: Kind): HashWriter {
        let buf: CpVec<u8> = CpVec<u8>.new();
        return HashWriter {
            hash: hasher(object_hash),
            inner: buf,
        };
    }

    /// Writes `data` to the inner buffer and feeds it into the running hash.
    pub fn write(*_, data: []const u8): usize {
        appendBytes(&_.inner, data);
        _.hash.update(data);
        return data.len;
    }

    /// Returns the written bytes so far.
    pub fn writtenBytes(): []const u8 {
        return _.inner.asSlice();
    }

    /// Finalizes and returns the hash of all written bytes.
    pub fn finalize(*_): ObjectId {
        return _.hash.tryFinalize();
    }

    /// Releases the inner buffer.
    pub fn deinit(*_) {
        _.inner.deinit();
    }
}
