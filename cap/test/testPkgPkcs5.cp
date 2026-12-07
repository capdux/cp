// Tests for pkcs5 (crates.io/pkcs5@0.8.1)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    EncryptionScheme,
    Pbes2Parameters,
    Pbes1Algorithm,
    Pbes1Parameters,
    Pbes1EncryptionScheme,
    Pbkdf2Params,
    Pbkdf2Prf,
    ScryptParams,
    Kdf,
    PBES2_OID,
    PBKDF2_OID,
    SCRYPT_OID,
    AES_256_CBC_OID,
    AES_256_GCM_OID,
    pbkdf1,
} from "pkcs5";

test("pkcs5: PBES2 PBKDF2-SHA256 + AES-256-CBC round-trip & DER codec", () => {
    const alloc = std.testing.allocator;
    const salt: [16]u8 = [1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16];
    const iv: [16]u8 = [0xA0, 0xA1, 0xA2, 0xA3, 0xA4, 0xA5, 0xA6, 0xA7, 0xA8, 0xA9, 0xAA, 0xAB, 0xAC, 0xAD, 0xAE, 0xAF];

    let p2 = try Pbes2Parameters.pbkdf2Sha256Aes256Cbc(1000, &salt, iv);
    let scheme = EncryptionScheme.fromPbes2(p2);

    // DER encode & decode round-trip
    let der_buf: [512]u8 = undefined;
    const der_len = try scheme.encodeDer(&der_buf, 0);
    expect(der_len > 20).toBe(true);

    let decoded = try EncryptionScheme.decodeDer(der_buf[0..der_len]);
    expect(decoded.isPbes2()).toBe(true);
    expect(decoded.oid().eql(PBES2_OID)).toBe(true);
    expect(decoded.pbes2.kdf.oid().eql(PBKDF2_OID)).toBe(true);
    expect(decoded.pbes2.kdf.pbkdf2.iteration_count).toBe(1000);
    expect(decoded.pbes2.kdf.pbkdf2.prf == Pbkdf2Prf.HmacWithSha256).toBe(true);
    expect(decoded.pbes2.encryption.oid().eql(AES_256_CBC_OID)).toBe(true);

    const msg = "Hello, PKCS#5 PBES2 AES-256-CBC!";
    const ct = try scheme.encrypt(alloc, "correct-horse-battery-staple", msg);
    defer alloc.free(ct);
    expect(ct.len).toBe(48); // 32 bytes plaintext -> 16 bytes PKCS#7 pad = 48

    const pt = try decoded.decrypt(alloc, "correct-horse-battery-staple", ct);
    defer alloc.free(pt);
    expect(std.mem.eql(u8, pt, msg)).toBe(true);
});

test("pkcs5: PBES2 scrypt + AES-256-GCM authenticated round-trip & tamper rejection", () => {
    const alloc = std.testing.allocator;
    const salt: [16]u8 = [0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88, 0x99, 0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF, 0x00];
    const nonce: [12]u8 = [1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12];

    // Fast test params: log_n=4 (N=16), r=8, p=1
    let p2 = try Pbes2Parameters.scryptAes256Gcm(4, 8, 1, &salt, nonce);
    let scheme = EncryptionScheme.fromPbes2(p2);

    let der_buf: [512]u8 = undefined;
    const der_len = try scheme.encodeDer(&der_buf, 0);
    let decoded = try EncryptionScheme.decodeDer(der_buf[0..der_len]);
    expect(decoded.pbes2.kdf.oid().eql(SCRYPT_OID)).toBe(true);
    expect(decoded.pbes2.kdf.scrypt.cost_parameter).toBe(16);
    expect(decoded.pbes2.encryption.oid().eql(AES_256_GCM_OID)).toBe(true);

    const msg = "Authenticated PKCS#5 scrypt + AES-256-GCM payload";
    let ct = try scheme.encrypt(alloc, "my-secret-passphrase", msg);
    defer alloc.free(ct);
    expect(ct.len).toBe(msg.len + 16);

    const pt = try decoded.decrypt(alloc, "my-secret-passphrase", ct);
    defer alloc.free(pt);
    expect(std.mem.eql(u8, pt, msg)).toBe(true);

    // Tamper ciphertext byte -> must fail authentication
    ct[0] ^= 0x01;
    let failed = false;
    * = decoded.decrypt(alloc, "my-secret-passphrase", ct) catch {
        failed = true;
    };
    expect(failed).toBe(true);
});

test("pkcs5: PBES1 DER codec & PBKDF1 key derivation", () => {
    const salt: [8]u8 = [0xDE, 0xAD, 0xBE, 0xEF, 0x01, 0x02, 0x03, 0x04];
    const p1_params = try Pbes1Parameters.new(salt, 2048);
    const alg = Pbes1Algorithm.new(.PbeWithSha1AndDesCbc, p1_params);
    let scheme = EncryptionScheme.fromPbes1(alg);

    let der_buf: [128]u8 = undefined;
    const n = try scheme.encodeDer(&der_buf, 0);
    const decoded = try EncryptionScheme.decodeDer(der_buf[0..n]);
    expect(decoded.isPbes1()).toBe(true);
    expect(decoded.pbes1.params.iterations).toBe(2048);
    expect(std.mem.eql(u8, &decoded.pbes1.params.salt, &salt)).toBe(true);

    let key_iv: [16]u8 = undefined;
    try decoded.pbes1.deriveKeyAndIv("password", &key_iv);
    // Verify PBKDF1 matches direct pbkdf1 call
    let direct: [16]u8 = undefined;
    try pbkdf1(.Sha1, "password", &salt, 2048, &direct);
    expect(std.mem.eql(u8, &key_iv, &direct)).toBe(true);
});
