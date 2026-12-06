// cap/test/testPkgSimdCesu8.cp — Comprehensive unit tests for simd-cesu8 package
// Covers:
//   1. CESU-8 encode/decode for 1-byte, 2-byte, 3-byte BMP, and 4-byte supplementary (6-byte surrogate pair)
//   2. CESU-8 decodeStrict vs decode on raw 4-byte UTF-8 and invalid surrogates
//   3. CESU-8 decodeLossy & decodeLossyStrict with U+FFFD replacement
//   4. Java Modified UTF-8 (MUTF-8) NUL encoding ([0xC0, 0x80]), decoding, and strict rejection of raw 0x00
//   5. SWAR word scanner and SIMD 16-lane scanner parity on long inputs (>32 bytes)

import { test, expect } from "cap:test";
import {
    CowKind,
    DecodingError,
    DecodeResult,
    EncodeResult,
    Mutf8,
    decode,
    decodeStrict,
    decodeLossy,
    decodeLossyStrict,
    encode,
    encodeInto,
    needsEncoded,
    encodedLen,
    isValidCesu8,
    mutf8Decode,
    mutf8DecodeStrict,
    mutf8DecodeLossy,
    mutf8DecodeLossyStrict,
    mutf8Encode,
    mutf8NeedsEncoded,
    isValidMutf8,
    fallbackContainsUtf84ByteCharHeader,
    wordScanContainsUtf84ByteCharHeader,
    simdContainsUtf84ByteCharHeader,
    simdContainsNullOrUtf84ByteCharHeader,
} from "simd-cesu8";

fn bytesEq(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) return false;
        i += 1;
    }
    return true;
}

test("simd-cesu8: encode and decode ASCII and BMP zero-copy borrowed", () => {
    let out: [64]u8 = [0; 64];
    const ascii = "Hello, world!";
    expect(needsEncoded(ascii)).toBe(false);
    const enc = encode(ascii, out[0..64]);
    expect(enc.isBorrowed()).toBe(true);
    expect(bytesEq(enc.data, ascii)).toBe(true);

    const decoded_ascii = decodeStrict(ascii, out[0..64]);
    expect(decoded_ascii.isBorrowed()).toBe(true);
    expect(bytesEq(decoded_ascii.data, ascii)).toBe(true);

    // 3-byte BMP (€ = 0xE2 0x82 0xAC) needs no CESU-8 encoding
    const euro: [3]u8 = [0xE2, 0x82, 0xAC];
    expect(needsEncoded(euro[0..3])).toBe(false);
    const enc_euro = encode(euro[0..3], out[0..64]);
    expect(enc_euro.isBorrowed()).toBe(true);
});

test("simd-cesu8: encode and decode 4-byte supplementary U+10400 and emoji U+1F496", () => {
    let enc_buf: [64]u8 = [0; 64];
    let dec_buf: [64]u8 = [0; 64];

    // U+10400 (𐐀) UTF-8: [0xF0, 0x90, 0x90, 0x80] -> CESU-8: [0xED, 0xA0, 0x81, 0xED, 0xB0, 0x80]
    const utf8_deseret: [4]u8 = [0xF0, 0x90, 0x90, 0x80];
    const cesu8_deseret: [6]u8 = [0xED, 0xA0, 0x81, 0xED, 0xB0, 0x80];

    expect(needsEncoded(utf8_deseret[0..4])).toBe(true);
    expect(encodedLen(utf8_deseret[0..4]) == 6).toBe(true);

    const enc = encode(utf8_deseret[0..4], enc_buf[0..64]);
    expect(enc.isOwned()).toBe(true);
    expect(bytesEq(enc.data, cesu8_deseret[0..6])).toBe(true);

    const decoded_deseret = decodeStrict(cesu8_deseret[0..6], dec_buf[0..64]);
    expect(decoded_deseret.isOwned()).toBe(true);
    expect(bytesEq(decoded_deseret.data, utf8_deseret[0..4])).toBe(true);

    // 💖 (U+1F496) CESU-8: [0xED, 0xA0, 0xBD, 0xED, 0xB2, 0x96] -> UTF-8: [0xF0, 0x9F, 0x92, 0x96]
    const cesu8_heart: [6]u8 = [0xED, 0xA0, 0xBD, 0xED, 0xB2, 0x96];
    const utf8_heart: [4]u8 = [0xF0, 0x9F, 0x92, 0x96];
    const dec_heart = decode(cesu8_heart[0..6], dec_buf[0..64]);
    expect(dec_heart.isOk()).toBe(true);
    expect(bytesEq(dec_heart.data, utf8_heart[0..4])).toBe(true);
});

test("simd-cesu8: strict vs permissive decode and lossy replacement", () => {
    let out: [64]u8 = [0; 64];
    const utf8_heart: [4]u8 = [0xF0, 0x9F, 0x92, 0x96];

    // Permissive decode borrows valid 4-byte UTF-8
    const perm = decode(utf8_heart[0..4], out[0..64]);
    expect(perm.isBorrowed()).toBe(true);

    // Strict decode rejects valid 4-byte UTF-8
    const strict = decodeStrict(utf8_heart[0..4], out[0..64]);
    expect(strict.isErr()).toBe(true);
    expect(isValidCesu8(utf8_heart[0..4])).toBe(false);

    // Lossy strict replaces all 4 bytes with 4 x U+FFFD (12 bytes)
    const lossy_strict = decodeLossyStrict(utf8_heart[0..4], out[0..64]);
    expect(lossy_strict.isOwned()).toBe(true);
    expect(lossy_strict.written == 12).toBe(true);

    // Unpaired surrogate followed by valid surrogate pair -> 3x U+FFFD + 💖 (9 + 4 = 13 bytes)
    const unpaired: [9]u8 = [0xED, 0xA0, 0xBD, 0xED, 0xA0, 0xBD, 0xED, 0xB2, 0x96];
    const lossy = decodeLossy(unpaired[0..9], out[0..64]);
    expect(lossy.isOwned()).toBe(true);
    expect(lossy.written == 13).toBe(true);
});

test("simd-cesu8: Java Modified UTF-8 (MUTF-8) NUL and surrogate pair codec", () => {
    let enc_buf: [64]u8 = [0; 64];
    let dec_buf: [64]u8 = [0; 64];

    const with_nul: [3]u8 = ['a', 0x00, 'b'];
    const expected_mutf8: [4]u8 = ['a', 0xC0, 0x80, 'b'];

    expect(Mutf8.needsEncoded(with_nul[0..3])).toBe(true);
    const enc = Mutf8.encode(with_nul[0..3], enc_buf[0..64]);
    expect(enc.isOwned()).toBe(true);
    expect(bytesEq(enc.data, expected_mutf8[0..4])).toBe(true);

    expect(isValidMutf8(expected_mutf8[0..4])).toBe(true);
    expect(isValidMutf8(with_nul[0..3])).toBe(false);

    const decoded_nul = Mutf8.decodeStrict(expected_mutf8[0..4], dec_buf[0..64]);
    expect(decoded_nul.isOwned()).toBe(true);
    expect(bytesEq(decoded_nul.data, with_nul[0..3])).toBe(true);

    // Strict MUTF-8 rejects raw 0x00
    const bad = mutf8DecodeStrict(with_nul[0..3], dec_buf[0..64]);
    expect(bad.isErr()).toBe(true);

    // Lossy strict MUTF-8 replaces raw 0x00 with U+FFFD
    const raw_nuls: [3]u8 = [0x00, 0x00, 0x00];
    const lossy = mutf8DecodeLossyStrict(raw_nuls[0..3], dec_buf[0..64]);
    expect(lossy.isOwned()).toBe(true);
    expect(lossy.written == 9).toBe(true);
});

test("simd-cesu8: SIMD and SWAR scanners match fallback on long buffers", () => {
    let buf: [40]u8 = ['x'; 40];
    expect(fallbackContainsUtf84ByteCharHeader(buf[0..40])).toBe(false);
    expect(wordScanContainsUtf84ByteCharHeader(buf[0..40])).toBe(false);
    expect(simdContainsUtf84ByteCharHeader(buf[0..40])).toBe(false);
    expect(simdContainsNullOrUtf84ByteCharHeader(buf[0..40])).toBe(false);

    buf[35] = 0xF0;
    expect(fallbackContainsUtf84ByteCharHeader(buf[0..40])).toBe(true);
    expect(wordScanContainsUtf84ByteCharHeader(buf[0..40])).toBe(true);
    expect(simdContainsUtf84ByteCharHeader(buf[0..40])).toBe(true);

    buf[35] = 'x';
    buf[19] = 0x00;
    expect(simdContainsUtf84ByteCharHeader(buf[0..40])).toBe(false);
    expect(simdContainsNullOrUtf84ByteCharHeader(buf[0..40])).toBe(true);
});
