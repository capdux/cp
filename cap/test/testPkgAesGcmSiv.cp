// cap/test/testPkgAesGcmSiv.cp — RFC 8452 test vectors for aes-gcm-siv package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Aes128GcmSiv,
    Aes256GcmSiv,
    A_MAX,
    P_MAX,
    C_MAX,
} from "aes-gcm-siv";

fn bytesEq(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    for (i of 0..a.len) {
        if (a[i] != b[i]) return false;
    }
    return true;
}

test("aes-gcm-siv: RFC 8452 Appendix C.1 AES-128-GCM-SIV vectors", () => {
    const alloc = std.heap.page_allocator;
    const key: [16]u8 = [1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    const nonce: [12]u8 = [3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    const cipher = Aes128GcmSiv.new(key);

    // Vector 1: empty AAD, empty plaintext
    const ct1 = try cipher.encrypt(alloc, nonce, "", "");
    defer alloc.free(ct1);
    const exp1: [16]u8 = [
        0xdc, 0x20, 0xe2, 0xd8, 0x3f, 0x25, 0x70, 0x5b,
        0xb4, 0x9e, 0x43, 0x9e, 0xca, 0x56, 0xde, 0x25,
    ];
    expect(bytesEq(ct1, &exp1)).toBe(true);
    const pt1 = try cipher.decrypt(alloc, nonce, "", ct1);
    defer alloc.free(pt1);
    expect(pt1.len).toBe(0);

    // Vector 2: empty AAD, 8-byte plaintext
    const pt2_in: [8]u8 = [1, 0, 0, 0, 0, 0, 0, 0];
    const ct2 = try cipher.encrypt(alloc, nonce, "", &pt2_in);
    defer alloc.free(ct2);
    const exp2: [24]u8 = [
        0xb5, 0xd8, 0x39, 0x33, 0x0a, 0xc7, 0xb7, 0x86,
        0x57, 0x87, 0x82, 0xff, 0xf6, 0x01, 0x3b, 0x81,
        0x5b, 0x28, 0x7c, 0x22, 0x49, 0x3a, 0x36, 0x4c,
    ];
    expect(bytesEq(ct2, &exp2)).toBe(true);
    const pt2_out = try cipher.decrypt(alloc, nonce, "", ct2);
    defer alloc.free(pt2_out);
    expect(bytesEq(pt2_out, &pt2_in)).toBe(true);

    // Vector 8: 1-byte AAD, 8-byte plaintext
    const aad8: [1]u8 = [1];
    const pt8_in: [8]u8 = [2, 0, 0, 0, 0, 0, 0, 0];
    const ct8 = try cipher.encrypt(alloc, nonce, &aad8, &pt8_in);
    defer alloc.free(ct8);
    const exp8: [24]u8 = [
        0x1e, 0x6d, 0xab, 0xa3, 0x56, 0x69, 0xf4, 0x27,
        0x3b, 0x0a, 0x1a, 0x25, 0x60, 0x96, 0x9c, 0xdf,
        0x79, 0x0d, 0x99, 0x75, 0x9a, 0xbd, 0x15, 0x08,
    ];
    expect(bytesEq(ct8, &exp8)).toBe(true);
    const pt8_out = try cipher.decrypt(alloc, nonce, &aad8, ct8);
    defer alloc.free(pt8_out);
    expect(bytesEq(pt8_out, &pt8_in)).toBe(true);
});

test("aes-gcm-siv: RFC 8452 Appendix C.2 AES-256-GCM-SIV vectors", () => {
    const alloc = std.heap.page_allocator;
    const key: [32]u8 = [
        1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    ];
    const nonce: [12]u8 = [3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    const cipher = Aes256GcmSiv.new(key);

    // Vector 1: empty AAD, empty plaintext
    const ct1 = try cipher.encrypt(alloc, nonce, "", "");
    defer alloc.free(ct1);
    const exp1: [16]u8 = [
        0x07, 0xf5, 0xf4, 0x16, 0x9b, 0xbf, 0x55, 0xa8,
        0x40, 0x0c, 0xd4, 0x7e, 0xa6, 0xfd, 0x40, 0x0f,
    ];
    expect(bytesEq(ct1, &exp1)).toBe(true);

    // Vector 8: 1-byte AAD, 8-byte plaintext
    const aad8: [1]u8 = [1];
    const pt8_in: [8]u8 = [2, 0, 0, 0, 0, 0, 0, 0];
    const ct8 = try cipher.encrypt(alloc, nonce, &aad8, &pt8_in);
    defer alloc.free(ct8);
    const exp8: [24]u8 = [
        0x1d, 0xe2, 0x29, 0x67, 0x23, 0x7a, 0x81, 0x32,
        0x91, 0x21, 0x3f, 0x26, 0x7e, 0x3b, 0x45, 0x2f,
        0x02, 0xd0, 0x1a, 0xe3, 0x3e, 0x4e, 0xc8, 0x54,
    ];
    expect(bytesEq(ct8, &exp8)).toBe(true);
    const pt8_out = try cipher.decrypt(alloc, nonce, &aad8, ct8);
    defer alloc.free(pt8_out);
    expect(bytesEq(pt8_out, &pt8_in)).toBe(true);
});

test("aes-gcm-siv: tamper detection & in-place rollback", () => {
    const key: [16]u8 = [1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    const nonce: [12]u8 = [3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    const cipher = Aes128GcmSiv.new(key);

    let buf: [16]u8 = [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15];
    let tag = try cipher.encryptInPlaceDetached(nonce, "aad", &buf);
    const saved_ct: [16]u8 = buf;

    // Flip a bit in tag -> decryption must fail and restore ciphertext in-place
    tag[0] ^= 0x01;
    let failed: bool = false;
    cipher.decryptInPlaceDetached(nonce, "aad", &buf, tag) catch {
        failed = true;
    };
    expect(failed).toBe(true);
    expect(bytesEq(&buf, &saved_ct)).toBe(true);

    expect(A_MAX).toBe(@as(u64, 1) << 36);
    expect(P_MAX).toBe(@as(u64, 1) << 36);
    expect(C_MAX).toBe((@as(u64, 1) << 36) + 16);
});
