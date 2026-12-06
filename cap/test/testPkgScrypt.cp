// cap/test/testPkgScrypt.cp — Comprehensive unit tests for scrypt package
// Covers:
//   1. RFC 7914 official test vector 1: scrypt("", "", N=16, r=1, p=1, dkLen=64)
//   2. Params validation (bounds, overflow, RECOMMENDED, newWithOutputLen)
//   3. Zero-alloc scryptWithScratch & error paths (InvalidOutputLen, ScratchTooSmall)
//   4. PHC ($scrypt$ln=...,r=...,p=...$salt$hash) hash & verify round-trip + bad password rejection
//   5. MCF ($7$...) encode64U32/decode64U32, hash & verify round-trip + bad password rejection
//   6. Pure-CP SHA-256, HMAC-SHA256, PBKDF2-HMAC-SHA256, and ctEqual sanity checks

import { test, expect } from "cap:test";
import {
    scrypt,
    scryptWithScratch,
    Scrypt,
    Params,
    ScryptError,
    scryptErrorMessage,
    sha256,
    hmacSha256,
    pbkdf2HmacSha256,
    ctEqual,
    PhcPasswordHash,
    McfPasswordHash,
    encode64U32,
    decode64U32,
    RECOMMENDED_LOG_N,
    RECOMMENDED_R,
    RECOMMENDED_P,
    RECOMMENDED_LEN,
} from "scrypt";

fn bytesEq(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) return false;
        i += 1;
    }
    return true;
}

test("scrypt: SHA-256 and PBKDF2-HMAC-SHA256 standard vectors", () => {
    // SHA-256("abc") = ba7816bf 8f01cfea 414140de 5dae2223 b00361a3 96177a9c b410ff61 f20015ad
    let digest: [32]u8 = [0; 32];
    sha256("abc", digest[0..32]);
    expect(digest[0] == 0xba).toBe(true);
    expect(digest[1] == 0x78).toBe(true);
    expect(digest[2] == 0x16).toBe(true);
    expect(digest[3] == 0xbf).toBe(true);
    expect(digest[31] == 0xad).toBe(true);

    // RFC 6070 PBKDF2-HMAC-SHA256("password", "salt", c=1, dkLen=32)
    // = 120fb6cf fcf8b32c 43e72252 56c4f837 a86548c9 2ccc3548 0805987c b70be17b
    let dk: [32]u8 = [0; 32];
    pbkdf2HmacSha256("password", "salt", 1, dk[0..32]);
    expect(dk[0] == 0x12).toBe(true);
    expect(dk[1] == 0x0f).toBe(true);
    expect(dk[2] == 0xb6).toBe(true);
    expect(dk[3] == 0xcf).toBe(true);
    expect(dk[31] == 0x7b).toBe(true);

    expect(ctEqual(dk[0..32], dk[0..32])).toBe(true);
    expect(ctEqual(dk[0..32], digest[0..32])).toBe(false);
});

test("scrypt: RFC 7914 Test Vector 1 (P='', S='', N=16, r=1, p=1, dkLen=64)", () => {
    const params_opt = Params.new(4, 1, 1);
    expect(params_opt != null).toBe(true);
    if (params := params_opt) {
        expect(params.n() == 16).toBe(true);
        let out: [64]u8 = [0; 64];
        const err = scrypt("", "", params, out[0..64]);
        expect(err == ScryptError.None).toBe(true);

        // RFC 7914 Section 12 Vector 1 expected bytes
        const expected: [64]u8 = [
            0x77, 0xd6, 0x57, 0x62, 0x38, 0x65, 0x7b, 0x20,
            0x3b, 0x19, 0xca, 0x42, 0xc1, 0x8a, 0x04, 0x97,
            0xf1, 0x6b, 0x48, 0x44, 0xe3, 0x07, 0x4a, 0xe8,
            0xdf, 0xdf, 0xfa, 0x3f, 0xed, 0xe2, 0x14, 0x42,
            0xfc, 0xd0, 0x06, 0x9d, 0xed, 0x09, 0x48, 0xf8,
            0x32, 0x6a, 0x75, 0x3a, 0x0f, 0xc8, 0x1f, 0x17,
            0xe8, 0xd3, 0xe0, 0xfb, 0x2e, 0x0d, 0x36, 0x28,
            0xcf, 0x35, 0xe2, 0x0c, 0x38, 0xd1, 0x89, 0x06,
        ];
        expect(bytesEq(out[0..64], expected[0..64])).toBe(true);

        // Also verify zero-alloc scryptWithScratch produces identical bytes
        let scratch: [4096]u8 = [0; 4096];
        let out2: [64]u8 = [0; 64];
        const err2 = scryptWithScratch("", "", params, out2[0..64], scratch[0..4096]);
        expect(err2 == ScryptError.None).toBe(true);
        expect(bytesEq(out2[0..64], expected[0..64])).toBe(true);
    }
});

test("scrypt: Params validation and error handling", () => {
    const rec = Params.recommended();
    expect(rec.logN() == RECOMMENDED_LOG_N).toBe(true);
    expect(rec.getR() == RECOMMENDED_R).toBe(true);
    expect(rec.getP() == RECOMMENDED_P).toBe(true);
    expect(rec.outputLen() == RECOMMENDED_LEN).toBe(true);

    // Invalid params
    expect(Params.new(4, 0, 1) == null).toBe(true);
    expect(Params.new(4, 1, 0) == null).toBe(true);
    expect(Params.new(64, 1, 1) == null).toBe(true);
    expect(Params.newWithOutputLen(4, 1, 1, 9) == null).toBe(true);
    expect(Params.newWithOutputLen(4, 1, 1, 65) == null).toBe(true);

    const p_ok = Params.newWithOutputLen(4, 1, 1, 32);
    expect(p_ok != null).toBe(true);
    if (p := p_ok) {
        let empty_out: [0]u8 = [];
        expect(scrypt("pw", "salt", p, empty_out[0..0]) == ScryptError.InvalidOutputLen).toBe(true);
        let tiny_scratch: [16]u8 = [0; 16];
        let out: [32]u8 = [0; 32];
        expect(scryptWithScratch("pw", "salt", p, out[0..32], tiny_scratch[0..16]) == ScryptError.ScratchTooSmall).toBe(true);
    }
    expect(scryptErrorMessage(ScryptError.InvalidParams).len > 0).toBe(true);
});

test("scrypt: PHC ($scrypt$) hash and verify round-trip", () => {
    const params = Params.new(4, 1, 1) ?? Params.recommended();
    const hasher = Scrypt.newWithParams(params);
    let phc_buf: [256]u8 = [0; 256];
    const hashed = hasher.hashPasswordPhc("hunter42", "my-random-salt-16", phc_buf[0..256]);
    expect(hashed.isOk()).toBe(true);

    const parsed = PhcPasswordHash.parse(hashed.text);
    expect(parsed.isOk()).toBe(true);
    expect(parsed.params.logN() == 4).toBe(true);
    expect(parsed.params.getR() == 1).toBe(true);
    expect(parsed.params.getP() == 1).toBe(true);

    expect(hasher.verifyPasswordPhc("hunter42", hashed.text) == ScryptError.None).toBe(true);
    expect(hasher.verifyPasswordPhc("wrong-password", hashed.text) == ScryptError.PasswordInvalid).toBe(true);
});

test("scrypt: MCF ($7$) encode64U32/decode64U32 and hash/verify round-trip", () => {
    let enc_u32: [5]u8 = [0; 5];
    expect(encode64U32(enc_u32[0..5], 8)).toBe(true);
    expect((decode64U32(enc_u32[0..5]) ?? 0) == 8).toBe(true);

    const params = Params.new(4, 1, 1) ?? Params.recommended();
    const hasher = Scrypt.newWithParams(params);
    let mcf_buf: [256]u8 = [0; 256];
    const hashed = hasher.hashPasswordMcf("pleaseletmein", "NaClSalt12345678", mcf_buf[0..256]);
    expect(hashed.isOk()).toBe(true);

    const parsed = McfPasswordHash.parse(hashed.text);
    expect(parsed.isOk()).toBe(true);
    expect(parsed.params.logN() == 4).toBe(true);

    expect(hasher.verifyPasswordMcf("pleaseletmein", hashed.text) == ScryptError.None).toBe(true);
    expect(hasher.verifyPasswordMcf("nope", hashed.text) == ScryptError.PasswordInvalid).toBe(true);
});
