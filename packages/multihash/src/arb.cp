// Arbitrary / property-test Multihash generators.
// 1:1 port of `multihash/src/arb.rs`.

import { Multihash, MultihashResult, MAX_DIGEST_SIZE } from "./multihash.cp";
import { MultihashError } from "./error.cp";
import { IoError, IoErrorKind } from "./noStdIo.cp";

/// Generates a deterministic valid `Multihash` from a 64-bit seed (SplitMix64 PRNG),
/// biasing hash codes toward smaller values matching `quickcheck::Arbitrary`.
pub fn arbitraryFromSeed(cap: usize, seed_in: u64): Multihash {
    const clamped = if (cap > MAX_DIGEST_SIZE) MAX_DIGEST_SIZE else cap;
    let state = seed_in;
    const r1 = nextSplitMix(&state);
    const bucket = r1 & 7;
    const r2 = nextSplitMix(&state);
    const code: u64 = switch (bucket) {
        0 => r2 & 0x7F,
        1 => (1 << 7) + (r2 & 0x3F7F),
        2 => (1 << 14) + (r2 & 0x1FBFFF),
        3 => (1 << 21) + (r2 & 0x0FDFFFFF),
        else => r2 & 0x7FFFFFFF,
    };
    const size: usize = if (clamped == 0) 0 else ((nextSplitMix(&state) as usize) % (clamped + 1));
    let data: [255]u8 = [0; 255];
    for (i of 0..size) {
        data[i] = (nextSplitMix(&state) & 0xFF) as u8;
    }
    return Multihash.wrapWithCap(clamped, code, data[0..size]).value;
}

/// Generates a `Multihash` from an unstructured byte slice mirroring `arbitrary::Unstructured`.
pub fn arbitraryFromUnstructured(cap: usize, raw: []const u8): MultihashResult {
    const clamped = if (cap > MAX_DIGEST_SIZE) MAX_DIGEST_SIZE else cap;
    let pos: usize = 0;
    if (pos >= raw.len) {
        return MultihashResult { ok: false, value: Multihash {}, err: MultihashError.fromIo(IoError.new(IoErrorKind.UnexpectedEof, "empty input")) };
    }
    let len_choice: u8 = raw[pos] | 1;
    pos += 1;
    let code: u64 = 0;
    while ((len_choice & 1) == 1) {
        len_choice >>= 1;
        if (pos >= raw.len) break;
        if (code > (0xFFFFFFFFFFFFFFFF >> 8)) break;
        code = (code << 8) + (raw[pos] as u64);
        pos += 1;
    }
    if (pos >= raw.len) {
        return MultihashResult { ok: false, value: Multihash {}, err: MultihashError.fromIo(IoError.new(IoErrorKind.UnexpectedEof, "missing size")) };
    }
    const size: usize = if (clamped == 0) 0 else ((raw[pos] as usize) % (clamped + 1));
    pos += 1;
    if (pos + size > raw.len) {
        return MultihashResult { ok: false, value: Multihash {}, err: MultihashError.fromIo(IoError.new(IoErrorKind.UnexpectedEof, "missing digest bytes")) };
    }
    return Multihash.wrapWithCap(clamped, code, raw[pos..pos + size]);
}

fn nextSplitMix(state: *u64): u64 {
    state.* +%= 0x9e3779b97f4a7c15;
    let z = state.*;
    z = (z ^ (z >> 30)) *% 0xbf58476d1ce4e5b9;
    z = (z ^ (z >> 27)) *% 0x94d049bb133111eb;
    return z ^ (z >> 31);
}
