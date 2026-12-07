// Tests for nkeys (crates.io/nkeys@0.6.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    KeyPair,
    KeyPairType,
    XKey,
    NKeyError,
    ErrorKind,
    crc16,
    validChecksum,
    fromPublicKey,
    decodeSeed,
    encodePublicKeyBuf,
    encodeSeedBuf,
    XKEY_VERSION_V1,
} from "nkeys";

test("nkeys: KeyPair user generate, sign, verify, seed/pubkey roundtrip", () => {
    const alloc = std.testing.allocator;
    const user = KeyPair.newUser();
    const pk = try user.publicKey(alloc);
    defer alloc.free(pk);
    const seed = try user.seed(alloc);
    defer alloc.free(seed);

    expect(pk.len == 56).toBe(true);
    expect(pk[0] == 'U').toBe(true);
    expect(seed.len == 58).toBe(true);
    expect(seed[0] == 'S').toBe(true);
    expect(seed[1] == 'U').toBe(true);

    const msg = "this is super secret";
    const sig = try user.sign(msg);
    try user.verify(msg, sig[0..]);

    // Roundtrip from seed
    const restored = try KeyPair.fromSeed(seed);
    const pk2 = try restored.publicKey(alloc);
    defer alloc.free(pk2);
    expect(std.mem.eql(u8, pk, pk2)).toBe(true);
    try restored.verify(msg, sig[0..]);

    // Public-only keypair verifies but cannot sign or export seed
    const pub_only = try KeyPair.fromPublicKey(pk);
    try pub_only.verify(msg, sig[0..]);
    expect(pub_only.hasSeed()).toBe(false);
    const no_seed = pub_only.seedBuf();
    expect(no_seed == NKeyError.IncorrectKeyType).toBe(true);
    const no_sign = pub_only.sign(msg);
    expect(no_sign == NKeyError.SignatureError).toBe(true);

    // Tampered message fails verify
    const bad = pub_only.verify("tampered", sig[0..]);
    expect(bad == NKeyError.VerifyError).toBe(true);
});

test("nkeys: all identity prefixes and Go/Rust nkeys vector compatibility", () => {
    expect(KeyPair.newAccount().publicKeyBuf()[0] == 'A').toBe(true);
    expect(KeyPair.newOperator().publicKeyBuf()[0] == 'O').toBe(true);
    expect(KeyPair.newCluster().publicKeyBuf()[0] == 'C').toBe(true);
    expect(KeyPair.newServer().publicKeyBuf()[0] == 'N').toBe(true);
    expect(KeyPair.newModule().publicKeyBuf()[0] == 'M').toBe(true);
    expect(KeyPair.newService().publicKeyBuf()[0] == 'V').toBe(true);

    // Curve keys must be rejected by KeyPair
    expect(KeyPair.init(.Curve) == NKeyError.IncorrectKeyType).toBe(true);

    // Real Go nkeys XKey compatibility vector from upstream xkeys.rs
    const x_seed = "SXAKIYZX2POLIHZ5W5YZEWVTH24NLEUETBW3TKIVYRSS3GNHFXO5D4JJZM";
    const x_pk = "XBUJMZHVOPQ2SK5VD3TY4VNBPVU2YFGRLK6EFPEPSMVDUYEBSROWZCEA";

    const xk = try XKey.fromSeed(x_seed);
    const got_seed = try xk.seedBuf();
    const got_pk = xk.publicKeyBuf();
    expect(std.mem.eql(u8, got_seed[0..], x_seed)).toBe(true);
    expect(std.mem.eql(u8, got_pk[0..], x_pk)).toBe(true);

    // KeyPair rejects Curve seeds and public keys
    expect(KeyPair.fromSeed(x_seed) == NKeyError.IncorrectKeyType).toBe(true);
    expect(KeyPair.fromPublicKey(x_pk) == NKeyError.IncorrectKeyType).toBe(true);
});

test("nkeys: XKey seal and open roundtrip with xkv1 framing", () => {
    const alloc = std.testing.allocator;
    const alice = XKey.init();
    const bob = XKey.init();

    const alice_pub = try XKey.fromPublicKey(alice.publicKeyBuf()[0..]);
    const bob_pub = try XKey.fromPublicKey(bob.publicKeyBuf()[0..]);

    const msg = "NATS encrypted xkey payload";
    const sealed = try alice.seal(alloc, msg, bob_pub);
    defer alloc.free(sealed);
    expect(std.mem.startsWith(u8, sealed, XKEY_VERSION_V1)).toBe(true);

    const opened = try bob.open(alloc, sealed, alice_pub);
    defer alloc.free(opened);
    expect(std.mem.eql(u8, opened, msg)).toBe(true);

    // Checksum corruption detection
    let bad_seed = try alice.seedBuf();
    bad_seed[57] = if (bad_seed[57] == 'A') 'B' else 'A';
    expect(XKey.fromSeed(bad_seed[0..]) == NKeyError.ChecksumFailure).toBe(true);
});

test("nkeys: CRC16-XMODEM and KeyPairType.fromStr", () => {
    const data = "123456789";
    const sum = crc16(data);
    expect(sum == 0x31C3).toBe(true);
    expect(validChecksum(data, 0x31C3)).toBe(true);
    expect(validChecksum(data, 0x0000)).toBe(false);

    expect((try KeyPairType.fromStr("user")) == .User).toBe(true);
    expect((try KeyPairType.fromStr("SERVER")) == .Server).toBe(true);
    expect((try KeyPairType.fromStr("Curve")) == .Curve).toBe(true);
    expect(KeyPairType.fromStr("invalid") == NKeyError.IncorrectKeyType).toBe(true);
    expect(std.mem.eql(u8, ErrorKind.ChecksumFailure.asStr(), "Checksum match failure")).toBe(true);
});
