// Multihash byte-buffer and sequence serialization helpers.
// 1:1 port of `multihash/src/serde.rs`.

import { Vec } from "cap:collections";
import { Multihash, MultihashResult, MAX_DIGEST_SIZE } from "./multihash.cp";
import { SliceWriter } from "./noStdIo.cp";
import { MultihashError } from "./error.cp";

/// Maximum serialized prefix size: 10 bytes for u64 varint code + 2 bytes for u8 varint size.
pub const MAXIMUM_PREFIX_SIZE: usize = 12;

/// Serializes `mh` into a stack-allocated fixed buffer and copies the written bytes into `out`.
pub fn serializeBytes(mh: Multihash, out: *Vec<u8>): bool {
    let stack_buf: [267]u8 = [0; 267];
    let writer = SliceWriter.new(&stack_buf);
    const res = mh.writeToSlice(&writer);
    if (!res.ok) return false;
    const written = writer.written();
    for (i of 0..written.len) out.push(written[i]);
    return true;
}

/// Deserializes a `Multihash` from a byte slice with capacity `cap`.
pub fn deserializeBytes(cap: usize, bytes: []const u8): MultihashResult {
    return Multihash.fromBytesWithCap(cap, bytes);
}

/// Deserializes a `Multihash` from a byte sequence (e.g. JSON array of u8 values)
/// enforcing a maximum total encoded size of `MAXIMUM_PREFIX_SIZE + cap`.
pub fn deserializeSeq(cap: usize, seq: []const u8): MultihashResult {
    const clamped = if (cap > MAX_DIGEST_SIZE) MAX_DIGEST_SIZE else cap;
    const max_len = MAXIMUM_PREFIX_SIZE + clamped;
    if (seq.len > max_len) {
        return MultihashResult { ok: false, value: Multihash {}, err: MultihashError.invalidSize(seq.len as u64) };
    }
    return Multihash.fromBytesWithCap(clamped, seq);
}
