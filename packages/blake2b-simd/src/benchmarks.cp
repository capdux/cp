// packages/blake2b-simd/src/benchmarks.cp
// Port of blake2b_simd 1.0.5 `benchmarks` helpers, `force_portable*`, reference BLAKE2bp,
// `paintTestInput`, and standard BLAKE2b-256/384/512 & keyed convenience helpers.

import {
    OUTBYTES,
    KEYBYTES,
    BLOCKBYTES,
    BLAKE2BP_DEGREE,
    writeLeU64,
    copyBytes,
} from "./constants.cp";
import { Finalize, LastNode, Stride, minUsize } from "./guts.cp";
import { Implementation } from "./dispatch.cp";
import { Hash, Params, State } from "./state.cp";
import { Blake2bpParams, Blake2bpState } from "./blake2bp.cp";

/// Force `params` to use the portable scalar implementation (mirrors `benchmarks::force_portable`).
pub fn forcePortable(params: *Params) {
    params.implementation = Implementation.portable();
}

/// Force `params` to use the 2-way SSE4.1-style implementation.
pub fn forceSse41(params: *Params) {
    params.implementation = Implementation.sse41IfSupported() ?? Implementation.portable();
}

/// Force `params` to use the 4-way AVX2-style implementation.
pub fn forceAvx2(params: *Params) {
    params.implementation = Implementation.avx2IfSupported() ?? Implementation.portable();
}

/// Force BLAKE2bp `params` to use the portable scalar implementation (mirrors `benchmarks::force_portable_blake2bp`).
pub fn forcePortableBlake2bp(params: *Blake2bpParams) {
    params.implementation = Implementation.portable();
}

/// Force BLAKE2bp `params` to use the 2-way SSE4.1-style implementation.
pub fn forceSse41Blake2bp(params: *Blake2bpParams) {
    params.implementation = Implementation.sse41IfSupported() ?? Implementation.portable();
}

/// Force BLAKE2bp `params` to use the 4-way AVX2-style implementation.
pub fn forceAvx2Blake2bp(params: *Blake2bpParams) {
    params.implementation = Implementation.avx2IfSupported() ?? Implementation.portable();
}

/// Paint a non-repeating little-endian 32-bit counter byte pattern into `buf`.
///
/// Mirrors `blake2b_simd::paint_test_input` (shared with Bao's test harness) so buffer-offset
/// and stride edge cases are easily detected during testing and benchmarking.
pub fn paintTestInput(buf: []u8) {
    let offset: usize = 0;
    let counter: u32 = 1;
    while (offset < buf.len) {
        let tmp: [4]u8 = [
            @as(u8, @intCast(counter & 0xFF)),
            @as(u8, @intCast((counter >> 8) & 0xFF)),
            @as(u8, @intCast((counter >> 16) & 0xFF)),
            @as(u8, @intCast((counter >> 24) & 0xFF)),
        ];
        const take = minUsize(4, buf.len - offset);
        copyBytes(buf[offset..offset + take], tmp[0..take]);
        counter = counter +% 1;
        offset += take;
    }
}

/// Compute a 32-byte (256-bit) BLAKE2b hash of `input` (BLAKE2b-256).
pub fn blake2b256(input: []const u8): Hash {
    let p = Params.init();
    * = p.hashLength(32);
    return p.hash(input);
}

/// Compute a 48-byte (384-bit) BLAKE2b hash of `input` (BLAKE2b-384).
pub fn blake2b384(input: []const u8): Hash {
    let p = Params.init();
    * = p.hashLength(48);
    return p.hash(input);
}

/// Compute a 64-byte (512-bit) BLAKE2b hash of `input` (BLAKE2b-512).
pub fn blake2b512(input: []const u8): Hash {
    let p = Params.init();
    * = p.hashLength(64);
    return p.hash(input);
}

/// Compute a BLAKE2b hash with custom output length `out_len` (`1..=64`).
pub fn blake2bWithLength(input: []const u8, out_len: usize): Hash {
    let p = Params.init();
    * = p.hashLength(out_len);
    return p.hash(input);
}

/// Compute a keyed BLAKE2b MAC of `input` using `key` and output length `out_len` (`1..=64`).
pub fn blake2bKeyed(key: []const u8, input: []const u8, out_len: usize): Hash {
    let p = Params.init();
    * = p.hashLength(out_len);
    * = p.key(key);
    return p.hash(input);
}

/// Compute a keyed BLAKE2b MAC with salt and personalization strings.
pub fn blake2bFull(
    input: []const u8,
    key: []const u8,
    salt: []const u8,
    personal: []const u8,
    out_len: usize,
): Hash {
    let p = Params.init();
    * = p.hashLength(out_len);
    if (key.len > 0) {
        * = p.key(key);
    }
    if (salt.len > 0) {
        * = p.salt(salt);
    }
    if (personal.len > 0) {
        * = p.personal(personal);
    }
    return p.hash(input);
}

/// Compute a keyed BLAKE2bp MAC of `input` using `key` and output length `out_len` (`1..=64`).
pub fn blake2bpKeyed(key: []const u8, input: []const u8, out_len: usize): Hash {
    let p = Blake2bpParams.init();
    * = p.hashLength(out_len);
    * = p.key(key);
    return p.hash(input);
}

/// Compute a BLAKE2bp hash with custom output length `out_len` (`1..=64`).
pub fn blake2bpWithLength(input: []const u8, out_len: usize): Hash {
    let p = Blake2bpParams.init();
    * = p.hashLength(out_len);
    return p.hash(input);
}

/// Reference unbuffered BLAKE2bp implementation built directly on 4 independent `State` leaves + 1 root `State`.
///
/// Mirrors `blake2bp::test::blake2bp_reference` for verifying that the SIMD/buffered `Blake2bpState`
/// matches the specification across arbitrary input sizes and chunk boundaries.
pub fn blake2bpReference(input: []const u8, key: []const u8, out_len: usize): Hash {
    let base = Params.init();
    * = base.hashLength(out_len);
    if (key.len > 0) {
        * = base.key(key);
    }
    * = base.fanout(@as(u8, @intCast(BLAKE2BP_DEGREE)));
    * = base.maxDepth(2);
    * = base.maxLeafLength(0);
    * = base.innerHashLength(OUTBYTES);

    let p0 = base;
    * = p0.nodeOffset(0);
    * = p0.nodeDepth(0);
    let s0 = p0.toState();

    let p1 = base;
    * = p1.nodeOffset(1);
    * = p1.nodeDepth(0);
    let s1 = p1.toState();

    let p2 = base;
    * = p2.nodeOffset(2);
    * = p2.nodeDepth(0);
    let s2 = p2.toState();

    let p3 = base;
    * = p3.nodeOffset(3);
    * = p3.nodeDepth(0);
    * = p3.lastNode(true);
    let s3 = p3.toState();

    let offset: usize = 0;
    let leaf_idx: usize = 0;
    while (offset < input.len) {
        const end = minUsize(offset + BLOCKBYTES, input.len);
        const chunk = input[offset..end];
        if (leaf_idx == 0) {
            * = s0.update(chunk);
        } else if (leaf_idx == 1) {
            * = s1.update(chunk);
        } else if (leaf_idx == 2) {
            * = s2.update(chunk);
        } else {
            * = s3.update(chunk);
        }
        offset = end;
        leaf_idx = (leaf_idx + 1) % BLAKE2BP_DEGREE;
    }

    let rp = base;
    * = rp.nodeOffset(0);
    * = rp.nodeDepth(1);
    * = rp.lastNode(true);
    // Root node does NOT hash the key block even when key_length > 0 in its parameter block.
    let root_words = rp.toWords();

    const h0 = s0.finalize();
    const h1 = s1.finalize();
    const h2 = s2.finalize();
    const h3 = s3.finalize();

    let root_input: [BLAKE2BP_DEGREE * OUTBYTES]u8 = [0; BLAKE2BP_DEGREE * OUTBYTES];
    copyBytes(root_input[0 * OUTBYTES..1 * OUTBYTES], h0.bytes[0..OUTBYTES]);
    copyBytes(root_input[1 * OUTBYTES..2 * OUTBYTES], h1.bytes[0..OUTBYTES]);
    copyBytes(root_input[2 * OUTBYTES..3 * OUTBYTES], h2.bytes[0..OUTBYTES]);
    copyBytes(root_input[3 * OUTBYTES..4 * OUTBYTES], h3.bytes[0..OUTBYTES]);

    const imp = Implementation.portable();
    imp.compress1Loop(
        root_input[0..],
        &root_words,
        0,
        LastNode.Yes,
        Finalize.Yes,
        Stride.Serial,
    );

    let out_bytes: [OUTBYTES]u8 = [0; OUTBYTES];
    let i: usize = 0;
    while (i < 8) {
        writeLeU64(out_bytes[0..], i * 8, root_words[i]);
        i += 1;
    }
    return Hash.fromRaw(out_bytes, @as(u8, @intCast(out_len)));
}

/// Verify that portable 1-way, SSE4.1 2-way, and AVX2 4-way backends produce identical BLAKE2b digests for `input`.
pub fn verifyBackendsMatch(input: []const u8): bool {
    let p_port = Params.init();
    forcePortable(&p_port);
    const h_port = p_port.hash(input);

    let p_sse = Params.init();
    forceSse41(&p_sse);
    const h_sse = p_sse.hash(input);

    let p_avx = Params.init();
    forceAvx2(&p_avx);
    const h_avx = p_avx.hash(input);

    return h_port.eq(h_sse) && h_port.eq(h_avx);
}

/// Verify that portable and SIMD BLAKE2bp implementations match `blake2bpReference` for `input`.
pub fn verifyBlake2bpMatchesReference(input: []const u8, key: []const u8, out_len: usize): bool {
    const expected = blake2bpReference(input, key, out_len);

    let p_avx = Blake2bpParams.init();
    * = p_avx.hashLength(out_len);
    if (key.len > 0) * = p_avx.key(key);
    const h_avx = p_avx.hash(input);

    let p_port = Blake2bpParams.init();
    * = p_port.hashLength(out_len);
    if (key.len > 0) * = p_port.key(key);
    forcePortableBlake2bp(&p_port);
    const h_port = p_port.hash(input);

    return expected.eq(h_avx) && expected.eq(h_port);
}
