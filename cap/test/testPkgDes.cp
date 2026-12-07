// cap/test/testPkgDes.cp — Tests for des package (DES, TDES, weak keys)
import { test, expect } from "cap:test";
import {
    Des,
    TdesEde3,
    TdesEee3,
    TdesEde2,
    TdesEee2,
    WeakKeyError,
    weakKeyTest,
} from "des";

const std = @import("std");

test("des: FIPS 46-3 known-answer vector encrypt and decrypt", () => {
    // Standard DES KAT: Key = 133457799BBCDFF1, PT = 0123456789ABCDEF -> CT = 85E813540F0AB405
    const key: [8]u8 = [0x13, 0x34, 0x57, 0x79, 0x9B, 0xBC, 0xDF, 0xF1];
    let block: [8]u8 = [0x01, 0x23, 0x45, 0x67, 0x89, 0xAB, 0xCD, 0xEF];
    const expected_ct: [8]u8 = [0x85, 0xE8, 0x13, 0x54, 0x0F, 0x0A, 0xB4, 0x05];
    const orig_pt: [8]u8 = [0x01, 0x23, 0x45, 0x67, 0x89, 0xAB, 0xCD, 0xEF];

    let cipher = Des.new(key);
    cipher.encryptBlock(&block);
    expect(std.mem.eql(u8, &block, &expected_ct)).toBe(true);

    cipher.decryptBlock(&block);
    expect(std.mem.eql(u8, &block, &orig_pt)).toBe(true);
    cipher.zeroize();
});

test("des: Triple DES (TdesEde3, TdesEee3, TdesEde2, TdesEee2) roundtrip & EDE compatibility", () => {
    const k1: [8]u8 = [0x01, 0x23, 0x45, 0x67, 0x89, 0xAB, 0xCD, 0xEF];
    const key24: [24]u8 = [
        0x01, 0x23, 0x45, 0x67, 0x89, 0xAB, 0xCD, 0xEF,
        0x23, 0x45, 0x67, 0x89, 0xAB, 0xCD, 0xEF, 0x01,
        0x45, 0x67, 0x89, 0xAB, 0xCD, 0xEF, 0x01, 0x23,
    ];
    const key16: [16]u8 = [
        0x01, 0x23, 0x45, 0x67, 0x89, 0xAB, 0xCD, 0xEF,
        0x23, 0x45, 0x67, 0x89, 0xAB, 0xCD, 0xEF, 0x01,
    ];
    const pt: [8]u8 = [0x54, 0x68, 0x65, 0x20, 0x71, 0x75, 0x66, 0x63];

    let b1 = pt;
    const ede3 = TdesEde3.new(key24);
    ede3.encryptBlock(&b1);
    expect(!std.mem.eql(u8, &b1, &pt)).toBe(true);
    ede3.decryptBlock(&b1);
    expect(std.mem.eql(u8, &b1, &pt)).toBe(true);

    let b2 = pt;
    const eee3 = TdesEee3.new(key24);
    eee3.encryptBlock(&b2);
    eee3.decryptBlock(&b2);
    expect(std.mem.eql(u8, &b2, &pt)).toBe(true);

    let b3 = pt;
    const ede2 = TdesEde2.new(key16);
    ede2.encryptBlock(&b3);
    ede2.decryptBlock(&b3);
    expect(std.mem.eql(u8, &b3, &pt)).toBe(true);

    let b4 = pt;
    const eee2 = TdesEee2.new(key16);
    eee2.encryptBlock(&b4);
    eee2.decryptBlock(&b4);
    expect(std.mem.eql(u8, &b4, &pt)).toBe(true);

    // EDE with K1=K2=K3 must equal single DES(K1)
    const same24: [24]u8 = [
        0x01, 0x23, 0x45, 0x67, 0x89, 0xAB, 0xCD, 0xEF,
        0x01, 0x23, 0x45, 0x67, 0x89, 0xAB, 0xCD, 0xEF,
        0x01, 0x23, 0x45, 0x67, 0x89, 0xAB, 0xCD, 0xEF,
    ];
    let single_b = pt;
    let triple_b = pt;
    Des.new(k1).encryptBlock(&single_b);
    TdesEde3.new(same24).encryptBlock(&triple_b);
    expect(std.mem.eql(u8, &single_b, &triple_b)).toBe(true);
});

test("des: weakKeyTest detects weak keys, duplicate TDES keys, and strong keys", () => {
    const weak: [8]u8 = [0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01];
    expect(weakKeyTest(&weak) == WeakKeyError.WeakKey).toBe(true);

    const strong: [8]u8 = [0x13, 0x34, 0x57, 0x79, 0x9B, 0xBC, 0xDF, 0xF1];
    expect(weakKeyTest(&strong) == WeakKeyError.None).toBe(true);

    const dup16: [16]u8 = [
        0x13, 0x34, 0x57, 0x79, 0x9B, 0xBC, 0xDF, 0xF1,
        0x13, 0x34, 0x57, 0x79, 0x9B, 0xBC, 0xDF, 0xF1,
    ];
    expect(weakKeyTest(&dup16) == WeakKeyError.WeakKey).toBe(true);

    const bad_len: [4]u8 = [1, 2, 3, 4];
    expect(weakKeyTest(&bad_len) == WeakKeyError.InvalidKeyLength).toBe(true);
});
