// Tests for ecc-jsbn (npm/ecc-jsbn@0.2.0)
const std = @import("std");
import { test, expect } from "cap:test";
import { ECKey, NamedCurve, getCurveByName } from "ecc-jsbn";

test("ecc-jsbn: secp128r1 ECDH shared secret & compressed point roundtrip", () => {
    const alloc = std.testing.allocator;
    let alice = try ECKey.fromPrivateHex(alloc, NamedCurve.secp128r1, "1a2b3c4d5e6f708192a3b4c5d6e7f809");
    defer alice.deinit();
    let bob = try ECKey.fromPrivateHex(alloc, NamedCurve.secp128r1, "90817263544536271809abcdef012345");
    defer bob.deinit();

    // Decode Alice's compressed public key back into an ECKey
    let alice_pub = try ECKey.fromPublicHex(alloc, NamedCurve.secp128r1, alice.public_key_hex.?);
    defer alice_pub.deinit();
    expect(alice_pub.public_key_hex.?).toBe(alice.public_key_hex.?);

    const secret_ab = try alice.deriveSharedSecretHex(alloc, &bob);
    defer alloc.free(secret_ab);
    const secret_ba = try bob.deriveSharedSecretHex(alloc, &alice_pub);
    defer alloc.free(secret_ba);

    expect(secret_ab.len).toBe(32);
    expect(secret_ab).toBe(secret_ba);
});

test("ecc-jsbn: secp256r1 (P-256) ECDH & generator point arithmetic", () => {
    const alloc = std.testing.allocator;
    let p256 = try getCurveByName(alloc, NamedCurve.secp256r1);
    defer p256.deinit();

    // Verify 2*G == G + G
    let g2_dbl = try p256.g.twice(alloc, &p256.curve);
    defer g2_dbl.deinit();
    let g2_add = try p256.g.add(alloc, &p256.curve, &p256.g);
    defer g2_add.deinit();
    expect(try g2_dbl.equals(alloc, &p256.curve, &g2_add)).toBe(true);

    // ECDH on secp256r1
    let k1 = try ECKey.fromPrivateHex(alloc, NamedCurve.secp256r1, "0000000000000000000000000000000000000000000000000000000000000007");
    defer k1.deinit();
    let k2 = try ECKey.fromPrivateHex(alloc, NamedCurve.secp256r1, "000000000000000000000000000000000000000000000000000000000000000b");
    defer k2.deinit();

    const s1 = try k1.deriveSharedSecretHex(alloc, &k2);
    defer alloc.free(s1);
    const s2 = try k2.deriveSharedSecretHex(alloc, &k1);
    defer alloc.free(s2);
    expect(s1.len).toBe(64);
    expect(s1).toBe(s2);
});
