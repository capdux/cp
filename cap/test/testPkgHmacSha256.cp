// Tests for hmac-sha256 (crates.io/hmac-sha256@1.1.15)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    SHA256_BLOCK_SIZE,
    SHA256_DIGEST_SIZE,
    HKDF_MAX_OUTPUT_LEN,
    Hash,
    HMAC,
    HKDF,
    WrappedHash,
    BlockState,
    verify,
    encodeHex,
    decodeHex,
    verifyHex,
} from "hmac-sha256";

test("hmac-sha256: upstream HMAC test vectors (one-shot & streaming)", () => {
    // Vector 1: HMAC::mac([], [0u8; 32])
    let key1: [32]u8 = undefined;
    @memset(&key1, 0);
    const h1 = HMAC.mac("", &key1);
    const exp1: [32]u8 = [
        182, 19, 103, 154, 8, 20, 217, 236, 119, 47, 149, 215, 120, 195, 95, 197,
        255, 22, 151, 196, 147, 113, 86, 83, 198, 199, 18, 20, 66, 146, 197, 173,
    ];
    expect(std.mem.eql(u8, &h1, &exp1)).toBe(true);

    // Vector 2: HMAC::mac([42u8; 69], [])
    let msg2: [69]u8 = undefined;
    @memset(&msg2, 42);
    const h2 = HMAC.mac(&msg2, "");
    const exp2: [32]u8 = [
        225, 88, 35, 8, 78, 185, 165, 6, 235, 124, 28, 250, 112, 124, 159, 119,
        159, 88, 184, 61, 7, 37, 166, 229, 71, 154, 83, 153, 151, 181, 182, 72,
    ];
    expect(std.mem.eql(u8, &h2, &exp2)).toBe(true);

    // Vector 3: HMAC::mac([69u8; 250], [42u8; 50]) + streaming + verify
    let msg3: [250]u8 = undefined;
    @memset(&msg3, 69);
    let key3: [50]u8 = undefined;
    @memset(&key3, 42);
    const exp3: [32]u8 = [
        112, 156, 120, 216, 86, 25, 79, 210, 155, 193, 32, 120, 116, 134, 237, 14,
        198, 1, 64, 41, 124, 196, 103, 91, 109, 216, 36, 133, 4, 234, 218, 228,
    ];
    const h3 = HMAC.mac(&msg3, &key3);
    expect(std.mem.eql(u8, &h3, &exp3)).toBe(true);

    let s = HMAC.new(&key3);
    s.update(msg3[0..150]);
    s.update(msg3[150..250]);
    const hs = s.finalize();
    expect(std.mem.eql(u8, &hs, &exp3)).toBe(true);

    // Verify APIs
    expect(HMAC.verify(&msg3, &key3, &exp3)).toBe(true);
    let msg3_diff: [251]u8 = undefined;
    @memset(&msg3_diff, 69);
    expect(HMAC.verify(&msg3_diff, &key3, &exp3)).toBe(false);
    let key3_diff: [50]u8 = undefined;
    @memset(&key3_diff, 43);
    expect(HMAC.verify(&msg3, &key3_diff, &exp3)).toBe(false);

    let hv = HMAC.new(&key3);
    hv.update(&msg3);
    expect(hv.finalizeVerify(&exp3)).toBe(true);
});

test("hmac-sha256: Hash one-shot, streaming, verify, WrappedHash, and BlockState", () => {
    expect(SHA256_BLOCK_SIZE == 64).toBe(true);
    expect(SHA256_DIGEST_SIZE == 32).toBe(true);

    let data: [123]u8 = undefined;
    @memset(&data, 42);
    const expected = Hash.hash(&data);
    expect(Hash.verify(&data, &expected)).toBe(true);

    let diff_data: [124]u8 = undefined;
    @memset(&diff_data, 42);
    expect(Hash.verify(&diff_data, &expected)).toBe(false);

    let hasher = Hash.new();
    hasher.update(data[0..60]);
    hasher.update(data[60..123]);
    expect(hasher.finalizeVerify(&expected)).toBe(true);

    // Known NIST vector: SHA-256("abc")
    const abc_hash = Hash.hash("abc");
    const abc_hex = "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad";
    expect(verifyHex(&abc_hash, abc_hex)).toBe(true);
    const encoded = encodeHex(&abc_hash);
    expect(std.mem.eql(u8, &encoded, abc_hex)).toBe(true);
    const decoded = decodeHex(abc_hex);
    expect(decoded != null).toBe(true);
    expect(verify(&decoded.?, &abc_hash)).toBe(true);

    // WrappedHash reset & chaining
    let wh = WrappedHash.newWithPrefix("a");
    * = wh.chainUpdate("bc");
    const w1 = wh.finalizeReset();
    expect(std.mem.eql(u8, &w1, &abc_hash)).toBe(true);
    wh.update("abc");
    const w2 = wh.finalize();
    expect(std.mem.eql(u8, &w2, &abc_hash)).toBe(true);

    // BlockState compression matches NIST SHA-256("abc") padded block
    let padded: [64]u8 = undefined;
    @memset(&padded, 0);
    padded[0] = 'a';
    padded[1] = 'b';
    padded[2] = 'c';
    padded[3] = 0x80;
    padded[63] = 24;
    let st = BlockState.new();
    st.compressBlock(&padded);
    let raw_out: [32]u8 = undefined;
    st.store(&raw_out);
    expect(std.mem.eql(u8, &raw_out, &abc_hash)).toBe(true);
});

test("hmac-sha256: upstream RFC 5869 HKDF-SHA256 vector", () => {
    expect(HKDF_MAX_OUTPUT_LEN == 8160).toBe(true);

    let ikm: [22]u8 = undefined;
    @memset(&ikm, 0x0b);
    const salt: [13]u8 = [0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0a, 0x0b, 0x0c];
    const context: [10]u8 = [0xf0, 0xf1, 0xf2, 0xf3, 0xf4, 0xf5, 0xf6, 0xf7, 0xf8, 0xf9];

    const prk = HKDF.extract(&salt, &ikm);
    let okm: [40]u8 = undefined;
    @memset(&okm, 0);
    HKDF.expand(&okm, &prk, &context);

    const expected: [40]u8 = [
        60, 178, 95, 37, 250, 172, 213, 122, 144, 67, 79, 100, 208, 54, 47, 42,
        45, 45, 10, 144, 207, 26, 90, 76, 93, 176, 45, 86, 236, 196, 197, 191,
        52, 0, 114, 8, 213, 184, 135, 24,
    ];
    expect(std.mem.eql(u8, &okm, &expected)).toBe(true);

    // Checked deriveAlloc
    const alloc = std.testing.allocator;
    const derived = (try HKDF.deriveAlloc(alloc, &salt, &ikm, &context, 40)).?;
    defer alloc.free(derived);
    expect(std.mem.eql(u8, derived, &expected)).toBe(true);

    // Overflow check
    const too_long = try HKDF.deriveAlloc(alloc, &salt, &ikm, &context, HKDF_MAX_OUTPUT_LEN + 1);
    expect(too_long == null).toBe(true);
});
