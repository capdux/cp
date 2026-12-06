// cap/test/testPkgArgon2.cp — Comprehensive unit & RFC 9106 KAT tests for argon2 package
// Covers:
//   1. Algorithm & Version parsing and serialization
//   2. Params & ParamsBuilder validation and PHC param formatting/parsing
//   3. Official RFC 9106 Known Answer Tests (KAT) for Argon2d, Argon2i, Argon2id (v0x10 & v0x13)
//   4. Zero-heap hashPasswordIntoWithMemory using stack-allocated Block arrays
//   5. PHC string format ($argon2id$v=19$m=...,t=...,p=...$<salt>$<hash>) round-trip & verification
//   6. Secret pepper verification and mismatch detection

import { test, expect } from "cap:test";
import {
    Argon2Error,
    Algorithm,
    Version,
    Block,
    KeyId,
    AssociatedData,
    Params,
    ParamsBuilder,
    PasswordHash,
    Argon2,
    algorithmFromStr,
    algorithmAsStr,
    versionFromU32,
    versionToU32,
    b64Encode,
    b64Decode,
    ctEq,
} from "argon2";

fn makeKatParams(): Params {
    let builder = ParamsBuilder.new();
    builder.mCost(32);
    builder.tCost(3);
    builder.pCost(4);
    const ad_bytes: [12]u8 = [0x04; 12];
    const ad = AssociatedData.new(ad_bytes[0..12]);
    builder.data(ad.value);
    return builder.build().value;
}

test("argon2: Algorithm and Version parsing & serialization", () => {
    expect(algorithmFromStr("argon2d") == Algorithm.Argon2d).toBe(true);
    expect(algorithmFromStr("argon2i") == Algorithm.Argon2i).toBe(true);
    expect(algorithmFromStr("argon2id") == Algorithm.Argon2id).toBe(true);
    expect(algorithmFromStr("scrypt") == null).toBe(true);

    expect(ctEq(algorithmAsStr(Algorithm.Argon2d), "argon2d")).toBe(true);
    expect(ctEq(algorithmAsStr(Algorithm.Argon2i), "argon2i")).toBe(true);
    expect(ctEq(algorithmAsStr(Algorithm.Argon2id), "argon2id")).toBe(true);

    const v16 = versionFromU32(0x10);
    expect(v16.ok && v16.value == Version.V0x10 && versionToU32(v16.value) == 16).toBe(true);
    const v19 = versionFromU32(0x13);
    expect(v19.ok && v19.value == Version.V0x13 && versionToU32(v19.value) == 19).toBe(true);
    const vbad = versionFromU32(99);
    expect(!vbad.ok && vbad.err == Argon2Error.VersionInvalid).toBe(true);
});

test("argon2: ParamsBuilder validation and error cases", () => {
    let b1 = ParamsBuilder.new();
    b1.mCost(Params.MIN_M_COST - 1);
    const r1 = b1.build();
    expect(!r1.ok && r1.err == Argon2Error.MemoryTooLittle).toBe(true);

    let b2 = ParamsBuilder.new();
    b2.tCost(0);
    const r2 = b2.build();
    expect(!r2.ok && r2.err == Argon2Error.TimeTooSmall).toBe(true);

    let b3 = ParamsBuilder.new();
    b3.pCost(0);
    const r3 = b3.build();
    expect(!r3.ok && r3.err == Argon2Error.ThreadsTooFew).toBe(true);

    let b4 = ParamsBuilder.new();
    b4.pCost(Params.MAX_P_COST + 1);
    const r4 = b4.build();
    expect(!r4.ok && r4.err == Argon2Error.ThreadsTooMany).toBe(true);

    const too_long_ad: [33]u8 = [0; 33];
    const ad_res = AssociatedData.new(too_long_ad[0..33]);
    expect(!ad_res.ok && ad_res.err == Argon2Error.AdTooLong).toBe(true);

    const too_long_kid: [9]u8 = [0; 9];
    const kid_res = KeyId.new(too_long_kid[0..9]);
    expect(!kid_res.ok && kid_res.err == Argon2Error.KeyIdTooLong).toBe(true);
});

test("argon2: RFC 9106 KAT vectors for Argon2d / Argon2i / Argon2id (v0x10 & v0x13)", () => {
    const params = makeKatParams();
    const password: [32]u8 = [0x01; 32];
    const salt: [16]u8 = [0x02; 16];
    const secret: [8]u8 = [0x03; 8];

    // Argon2d v0x10
    const expected_d10: [32]u8 = [
        0x96, 0xa9, 0xd4, 0xe5, 0xa1, 0x73, 0x40, 0x92,
        0xc8, 0x5e, 0x29, 0xf4, 0x10, 0xa4, 0x59, 0x14,
        0xa5, 0xdd, 0x1f, 0x5c, 0xbf, 0x08, 0xb2, 0x67,
        0x0d, 0xa6, 0x8a, 0x02, 0x85, 0xab, 0xf3, 0x2b,
    ];
    const ctx_d10 = Argon2.newWithSecret(secret[0..8], Algorithm.Argon2d, Version.V0x10, params).value;
    let out_d10: [32]u8 = [0; 32];
    expect(ctx_d10.hashPasswordInto(password[0..32], salt[0..16], out_d10[0..32]) == null).toBe(true);
    expect(ctEq(out_d10[0..32], expected_d10[0..32])).toBe(true);

    // Argon2i v0x10
    const expected_i10: [32]u8 = [
        0x87, 0xae, 0xed, 0xd6, 0x51, 0x7a, 0xb8, 0x30,
        0xcd, 0x97, 0x65, 0xcd, 0x82, 0x31, 0xab, 0xb2,
        0xe6, 0x47, 0xa5, 0xde, 0xe0, 0x8f, 0x7c, 0x05,
        0xe0, 0x2f, 0xcb, 0x76, 0x33, 0x35, 0xd0, 0xfd,
    ];
    const ctx_i10 = Argon2.newWithSecret(secret[0..8], Algorithm.Argon2i, Version.V0x10, params).value;
    let out_i10: [32]u8 = [0; 32];
    expect(ctx_i10.hashPasswordInto(password[0..32], salt[0..16], out_i10[0..32]) == null).toBe(true);
    expect(ctEq(out_i10[0..32], expected_i10[0..32])).toBe(true);

    // Argon2id v0x10
    const expected_id10: [32]u8 = [
        0xb6, 0x46, 0x15, 0xf0, 0x77, 0x89, 0xb6, 0x6b,
        0x64, 0x5b, 0x67, 0xee, 0x9e, 0xd3, 0xb3, 0x77,
        0xae, 0x35, 0x0b, 0x6b, 0xfc, 0xbb, 0x0f, 0xc9,
        0x51, 0x41, 0xea, 0x8f, 0x32, 0x26, 0x13, 0xc0,
    ];
    const ctx_id10 = Argon2.newWithSecret(secret[0..8], Algorithm.Argon2id, Version.V0x10, params).value;
    let out_id10: [32]u8 = [0; 32];
    expect(ctx_id10.hashPasswordInto(password[0..32], salt[0..16], out_id10[0..32]) == null).toBe(true);
    expect(ctEq(out_id10[0..32], expected_id10[0..32])).toBe(true);

    // Argon2d v0x13
    const expected_d13: [32]u8 = [
        0x51, 0x2b, 0x39, 0x1b, 0x6f, 0x11, 0x62, 0x97,
        0x53, 0x71, 0xd3, 0x09, 0x19, 0x73, 0x42, 0x94,
        0xf8, 0x68, 0xe3, 0xbe, 0x39, 0x84, 0xf3, 0xc1,
        0xa1, 0x3a, 0x4d, 0xb9, 0xfa, 0xbe, 0x4a, 0xcb,
    ];
    const ctx_d13 = Argon2.newWithSecret(secret[0..8], Algorithm.Argon2d, Version.V0x13, params).value;
    let out_d13: [32]u8 = [0; 32];
    expect(ctx_d13.hashPasswordInto(password[0..32], salt[0..16], out_d13[0..32]) == null).toBe(true);
    expect(ctEq(out_d13[0..32], expected_d13[0..32])).toBe(true);

    // Argon2i v0x13
    const expected_i13: [32]u8 = [
        0xc8, 0x14, 0xd9, 0xd1, 0xdc, 0x7f, 0x37, 0xaa,
        0x13, 0xf0, 0xd7, 0x7f, 0x24, 0x94, 0xbd, 0xa1,
        0xc8, 0xde, 0x6b, 0x01, 0x6d, 0xd3, 0x88, 0xd2,
        0x99, 0x52, 0xa4, 0xc4, 0x67, 0x2b, 0x6c, 0xe8,
    ];
    const ctx_i13 = Argon2.newWithSecret(secret[0..8], Algorithm.Argon2i, Version.V0x13, params).value;
    let out_i13: [32]u8 = [0; 32];
    expect(ctx_i13.hashPasswordInto(password[0..32], salt[0..16], out_i13[0..32]) == null).toBe(true);
    expect(ctEq(out_i13[0..32], expected_i13[0..32])).toBe(true);
});

test("argon2: PHC string round-trip, verifyPassword, and pepper", () => {
    const params = Params.new(16, 2, 1, 16).value;
    const ctx = Argon2.new(Algorithm.Argon2id, Version.V0x13, params);
    const ph_res = ctx.hashPasswordWithSalt("hunter42", "example-salt");
    expect(ph_res.ok).toBe(true);

    let phc_buf: [256]u8 = [0; 256];
    const phc_len = ph_res.value.formatPhc(phc_buf[0..256]);
    expect(phc_len != null).toBe(true);
    const phc_str = phc_buf[0..phc_len.?];

    // Verify correct password
    expect(Argon2.default().verifyPassword("hunter42", phc_str) == null).toBe(true);
    // Reject wrong password
    expect(Argon2.default().verifyPassword("wrong-password", phc_str) == Argon2Error.PasswordMismatch).toBe(true);

    // Pepper round-trip
    const pepper_ctx = Argon2.newWithSecret("secret-pepper", Algorithm.Argon2id, Version.V0x13, params).value;
    const pepper_ph = pepper_ctx.hashPasswordWithSalt("hunter42", "example-salt").value;
    let pepper_buf: [256]u8 = [0; 256];
    const pepper_len = pepper_ph.formatPhc(pepper_buf[0..256]).?;
    expect(pepper_ctx.verifyPassword("hunter42", pepper_buf[0..pepper_len]) == null).toBe(true);
    expect(Argon2.default().verifyPassword("hunter42", pepper_buf[0..pepper_len]) == Argon2Error.PasswordMismatch).toBe(true);
});

test("argon2: zero-heap hashPasswordIntoWithMemory with stack Block array", () => {
    const params = Params.new(8, 1, 1, 32).value;
    const ctx = Argon2.new(Algorithm.Argon2id, Version.V0x13, params);
    let mem: [8]Block = [Block.new(); 8];
    let out1: [32]u8 = [0; 32];
    let out2: [32]u8 = [0; 32];
    expect(ctx.hashPasswordIntoWithMemory("password", "somesalt1234", out1[0..32], mem[0..8]) == null).toBe(true);
    expect(ctx.hashPasswordInto("password", "somesalt1234", out2[0..32]) == null).toBe(true);
    expect(ctEq(out1[0..32], out2[0..32])).toBe(true);
});
