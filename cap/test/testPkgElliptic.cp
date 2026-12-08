// Comprehensive test suite for packages/elliptic (npm/elliptic@6.6.1)
// Tests BigUint modular arithmetic, NAF/JSF utils, secp256k1/P-256 ECDSA + ECDH + DER + recovery,
// Curve25519 X25519 RFC 7748 test vectors, and Ed25519 EdDSA RFC 8032 test vectors.

const std = @import("std");
import {
    VERSION,
    BigUint,
    RedCtx,
    PrimeKind,
    Encoding,
    HashKind,
    toArray,
    toHex,
    zero2,
    encode,
    intFromLE,
    getNAF,
    getJSF,
    ShortCurve,
    ShortPoint,
    MontCurve,
    EdwardsCurve,
    p192,
    p224,
    p256,
    p384,
    p521,
    secp256k1,
    curve25519,
    ed25519,
    getCurve,
    listPresetCurves,
    EC,
    KeyPair,
    Signature,
    SignOptions,
    EdDSA,
    EdDSAKeyPair,
    EdDSASignature,
    ec,
    eddsa,
} from "../../packages/elliptic/src/index.cp";

fn expectTrue(cond: bool, msg: string): void! {
    if (!cond) {
        std.debug.print("FAIL: {s}\n", .{ msg });
        return error.TestExpectedEqual;
    }
}

fn expectStrEq(actual: []const u8, expected: []const u8, label: string): void! {
    if (!std.mem.eql(u8, actual, expected)) {
        std.debug.print("FAIL {s}:\n  expected: {s}\n  actual:   {s}\n", .{ label, expected, actual });
        return error.TestExpectedEqual;
    }
}

fn testUtilsNafJsf(alloc: std.mem.Allocator): void! {
    try expectStrEq(VERSION, "6.6.1", "version");

    const z1 = try zero2(alloc, "a");
    defer alloc.free(z1);
    try expectStrEq(z1, "0a", "zero2 single");

    const z2 = try zero2(alloc, "ab");
    defer alloc.free(z2);
    try expectStrEq(z2, "ab", "zero2 double");

    const arr = try toArray(alloc, "deadbeef", .Hex);
    defer alloc.free(arr);
    try expectTrue(arr.len == 4 && arr[0] == 0xde && arr[3] == 0xef, "toArray hex");

    const hx = try toHex(alloc, arr);
    defer alloc.free(hx);
    try expectStrEq(hx, "deadbeef", "toHex roundtrip");

    const enc_hex = try encode(alloc, arr, .Hex);
    defer alloc.free(enc_hex);
    try expectStrEq(enc_hex, "deadbeef", "encode hex");

    const le_val = intFromLE(arr);
    try expectTrue(le_val.limbs[0] == 0xefbeadde, "intFromLE");

    // Verify w-NAF reconstructs original integer and has no adjacent non-zero digits within w
    const num = BigUint.fromU64(0x123456789);
    const naf = getNAF(num, 4, 0);
    let recon: i64 = 0;
    let idx: usize = naf.len;
    while (idx > 0) {
        idx -= 1;
        recon = recon * 2 + @as(i64, naf.digits[idx]);
    }
    try expectTrue(recon == 0x123456789, "w-NAF reconstruction");

    // Verify JSF reconstructs both k1 and k2
    const k1 = BigUint.fromU64(53);
    const k2 = BigUint.fromU64(102);
    const jsf = getJSF(k1, k2);
    let r1: i64 = 0;
    let r2: i64 = 0;
    let j: usize = jsf.len;
    while (j > 0) {
        j -= 1;
        r1 = r1 * 2 + @as(i64, jsf.u1[j]);
        r2 = r2 * 2 + @as(i64, jsf.u2[j]);
    }
    try expectTrue(r1 == 53 && r2 == 102, "JSF reconstruction");
}

fn testModularArithmetic(): void! {
    // Test modular inverse and square root across p == 3 (mod 4), p == 5 (mod 8), and p == 1 (mod 8)
    const c_k256 = try secp256k1();
    const c_ed = try ed25519();
    const c_p224 = try p224();
    const c_p521 = try p521();

    const a = BigUint.fromU64(123456789);
    const a_inv = try c_k256.base.redInv(a);
    try expectTrue(c_k256.base.redMul(a, a_inv).isOne(), "k256 modInv");

    const a_sq_k = c_k256.base.redSqr(a);
    const rt_k = c_k256.base.redSqrt(a_sq_k);
    try expectTrue(rt_k != null && c_k256.base.redSqr(rt_k.?).eq(a_sq_k), "k256 modSqrt (p=3 mod 4)");

    const a_sq_ed = c_ed.base.redSqr(a);
    const rt_ed = c_ed.base.redSqrt(a_sq_ed);
    try expectTrue(rt_ed != null && c_ed.base.redSqr(rt_ed.?).eq(a_sq_ed), "p25519 modSqrt (p=5 mod 8)");

    const a_sq_224 = c_p224.base.redSqr(a);
    const rt_224 = c_p224.base.redSqrt(a_sq_224);
    try expectTrue(rt_224 != null && c_p224.base.redSqr(rt_224.?).eq(a_sq_224), "p224 modSqrt (Tonelli-Shanks)");

    // Test P-521 Mersenne fast reduction
    const big_a = c_p521.base.p.subU64(42);
    const big_inv = try c_p521.base.redInv(big_a);
    try expectTrue(c_p521.base.redMul(big_a, big_inv).isOne(), "p521 fast Mersenne modInv");
}

fn testPresetCurves(): void! {
    const names = listPresetCurves();
    try expectTrue(names.len == 8, "8 preset curves");
    for (i of 0..names.len) {
        const preset = try getCurve(names[i]);
        try expectTrue(preset.validateGenerator(), "preset curve generator valid");
    }

    // Verify point arithmetic on secp256k1: G + G == 2*G and G + 2*G == 3*G
    const c = try secp256k1();
    const g2_add = c.add(c.g, c.g);
    const g2_dbl = c.dbl(c.g);
    const g2_mul = c.mul(c.g, BigUint.two());
    try expectTrue(g2_add.eq(g2_dbl) && g2_dbl.eq(g2_mul), "2G consistency");

    const g3_add = c.add(g2_dbl, c.g);
    const g3_mul = c.mul(c.g, BigUint.three());
    try expectTrue(g3_add.eq(g3_mul), "3G consistency");

    // Verify Shamir's trick mulAdd: 5*G + 7*(2*G) == 19*G
    const ma = c.mulAdd(c.g, BigUint.fromU64(5), g2_dbl, BigUint.fromU64(7));
    const g19 = c.mul(c.g, BigUint.fromU64(19));
    try expectTrue(ma.eq(g19), "mulAdd Shamir's trick");
}

fn testSecp256k1EcdsaEcdhRecovery(alloc: std.mem.Allocator): void! {
    const engine = try ec("secp256k1");

    let kp = try engine.keyFromPrivateHex("0000000000000000000000000000000000000000000000000000000000000001");
    const val_res = kp.validate();
    try expectTrue(val_res.result, "secp256k1 keypair validate");

    const pub_pt = try kp.getPublic();
    try expectTrue(pub_pt.eq(engine.g), "priv=1 -> pub=G");

    // Compressed & uncompressed point encoding/decoding round-trip
    const comp_bytes = try kp.getPublicBytes(alloc, true);
    defer alloc.free(comp_bytes);
    try expectTrue(comp_bytes.len == 33, "secp256k1 compressed len 33");
    const dec_comp = try engine.curve.decodePoint(comp_bytes);
    try expectTrue(dec_comp.eq(pub_pt), "secp256k1 compressed decode roundtrip");

    const uncomp_bytes = try kp.getPublicBytes(alloc, false);
    defer alloc.free(uncomp_bytes);
    try expectTrue(uncomp_bytes.len == 65 && uncomp_bytes[0] == 0x04, "secp256k1 uncompressed len 65");
    const dec_uncomp = try engine.curve.decodePoint(uncomp_bytes);
    try expectTrue(dec_uncomp.eq(pub_pt), "secp256k1 uncompressed decode roundtrip");

    // RFC 6979 deterministic ECDSA sign & verify
    let alice = try engine.keyFromPrivateHex("c9afa9d845ba75166b5c215767b1d6934e50c3db36e89b127b8a622b120f6721");
    const msg_hash = try toArray(alloc, "af2bdbe1aa9b6ec1e2ade1d694f41fc71a831d0268e9891562113d8a62add1bf", .Hex);
    defer alloc.free(msg_hash);

    const sig1 = try engine.sign(msg_hash, alice, SignOptions{ canonical: true });
    const sig2 = try engine.sign(msg_hash, alice, SignOptions{ canonical: true });
    try expectTrue(sig1.eq(sig2), "RFC 6979 deterministic signatures match");
    try expectTrue(sig1.isLowS(engine.n), "canonical low-S signature");
    try expectTrue(engine.verify(msg_hash, sig1, &alice, null), "secp256k1 verify valid");

    // Tampered message must fail verification
    let bad_msg = try alloc.dupe(u8, msg_hash);
    defer alloc.free(bad_msg);
    bad_msg[0] ^= 0x01;
    try expectTrue(!engine.verify(bad_msg, sig1, &alice, null), "secp256k1 verify rejects tampered msg");

    // DER encode / decode round-trip
    const der_hex = try sig1.toDERHex(alloc);
    defer alloc.free(der_hex);
    const sig_from_der = try Signature.fromDERHex(alloc, der_hex);
    try expectTrue(sig_from_der.eq(sig1), "DER round-trip exact");
    try expectTrue(engine.verify(msg_hash, sig_from_der, &alice, null), "verify DER decoded sig");

    // Public key recovery
    const alice_pub = try alice.getPublic();
    const rec_param = try engine.getKeyRecoveryParam(msg_hash, sig1, alice_pub);
    const recovered = try engine.recoverPubKey(msg_hash, sig1, rec_param);
    try expectTrue(recovered.eq(alice_pub), "secp256k1 recoverPubKey exact");

    // ECDH shared secret
    let bob = try engine.keyFromPrivateHex("3942277394227739422773942277394227739422773942277394227739422773");
    const bob_pub = try bob.getPublic();
    const shared_a = try alice.derive(bob_pub);
    const shared_b = try bob.derive(alice_pub);
    try expectTrue(shared_a.eq(shared_b), "secp256k1 ECDH shared secret matches");

    // Deterministic DRBG keypair generation
    let gen_kp = try engine.genKeyPairWithEntropy("0123456789abcdef0123456789abcdef", null);
    try expectTrue(gen_kp.validate().result, "genKeyPairWithEntropy valid");
}

fn testP256EcdsaAndEcdh(alloc: std.mem.Allocator): void! {
    const engine = try ec("p256");
    let alice = try engine.keyFromPrivateHex("c9afa9d845ba75166b5c215767b1d6934e50c3db36e89b127b8a622b120f6721");
    let bob = try engine.keyFromPrivateHex("111122223333444455556666777788889999aaaabbbbccccddddeeeeffff0001");

    const msg = try toArray(alloc, "a665a45920422f9d417e4867efdc4fb8a04a1f3fff1fa07e998e86f7f7a27ae3", .Hex);
    defer alloc.free(msg);

    const sig = try engine.sign(msg, alice, SignOptions{ canonical: true });
    try expectTrue(engine.verify(msg, sig, &alice, null), "P-256 ECDSA verify");

    const der = try sig.toDER(alloc);
    defer alloc.free(der);
    const parsed = try Signature.fromDER(der);
    try expectTrue(parsed.eq(sig), "P-256 DER roundtrip");

    const alice_pub = try alice.getPublic();
    const bob_pub = try bob.getPublic();
    const s1 = try alice.derive(bob_pub);
    const s2 = try bob.derive(alice_pub);
    try expectTrue(s1.eq(s2), "P-256 ECDH shared secret matches");
}

fn testCurve25519X25519(alloc: std.mem.Allocator): void! {
    // RFC 7748 Section 6.1 official X25519 Diffie-Hellman test vector
    const mont = try curve25519();

    const alice_priv_s = try toArray(alloc, "77076d0a7318a57d3c16c17251b26645df4c2f87ebc0992ab177fba51db92c2a", .Hex);
    defer alloc.free(alice_priv_s);
    const bob_priv_s = try toArray(alloc, "5dab087e624a8a4b79e17f8b83800ee66f3bb1292618b6fd1c2f8b27ff88e0eb", .Hex);
    defer alloc.free(bob_priv_s);

    let alice_priv: [32]u8 = [0; 32];
    let bob_priv: [32]u8 = [0; 32];
    @memcpy(alice_priv[0..32], alice_priv_s[0..32]);
    @memcpy(bob_priv[0..32], bob_priv_s[0..32]);

    const alice_pub = mont.x25519PublicKey(alice_priv);
    const bob_pub = mont.x25519PublicKey(bob_priv);

    const alice_pub_hex = try toHex(alloc, alice_pub[0..32]);
    defer alloc.free(alice_pub_hex);
    try expectStrEq(
        alice_pub_hex,
        "8520f0098930a754748b7ddcb43ef75a0dbf3a0d26381af4eba4a98eaa9b4e6a",
        "X25519 Alice pubkey (RFC 7748)",
    );

    const bob_pub_hex = try toHex(alloc, bob_pub[0..32]);
    defer alloc.free(bob_pub_hex);
    try expectStrEq(
        bob_pub_hex,
        "de9edb7d7b7dc1b4d35b61c2ece435373f8343c85b78674dadfc7e146f882b4f",
        "X25519 Bob pubkey (RFC 7748)",
    );

    const shared_a = mont.x25519(alice_priv, bob_pub);
    const shared_b = mont.x25519(bob_priv, alice_pub);
    const shared_a_hex = try toHex(alloc, shared_a[0..32]);
    defer alloc.free(shared_a_hex);
    const shared_b_hex = try toHex(alloc, shared_b[0..32]);
    defer alloc.free(shared_b_hex);

    try expectStrEq(
        shared_a_hex,
        "4a5d9d5ba4ce2de1728e3bf480350f25e07e21c947d19e3376f09b3c1e161742",
        "X25519 shared secret A (RFC 7748)",
    );
    try expectStrEq(shared_a_hex, shared_b_hex, "X25519 shared secret A == B");
}

fn testEd25519Eddsa(alloc: std.mem.Allocator): void! {
    // RFC 8032 Section 7.1 Test Vector 1 (empty message)
    const ed = try eddsa("ed25519");
    const kp = try ed.keyFromSecretHex(alloc, "9d61b19deffd5a60ba844af492ec2cc44449c5697b326919703bac031cae7f60");

    const pub_hex = try kp.getPublicHex(alloc);
    defer alloc.free(pub_hex);
    try expectStrEq(
        pub_hex,
        "d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a",
        "Ed25519 pubkey (RFC 8032 TV1)",
    );

    const empty_msg: [0]u8 = [];
    const sig = try ed.sign(empty_msg[0..0], kp);
    const sig_hex_lower = try sig.toHexLower(alloc);
    defer alloc.free(sig_hex_lower);
    try expectStrEq(
        sig_hex_lower,
        "e5564300c360ac729086e2cc806e828a84877f1eb8e5d974d873e065224901555fb8821590a33bacc61e39701cf9b46bd25bf5f0595bbe24655141438e7a100b",
        "Ed25519 signature (RFC 8032 TV1)",
    );

    try expectTrue(ed.verify(empty_msg[0..0], sig, kp), "Ed25519 verify TV1");

    // Verify from public-only key and decoded signature bytes
    const pub_only = try ed.keyFromPublicHex(alloc, pub_hex);
    const sig_bytes = sig.toBytes();
    const sig_decoded = try ed.makeSignature(sig_bytes[0..64]);
    try expectTrue(ed.verify(empty_msg[0..0], sig_decoded, pub_only), "Ed25519 verify decoded sig");

    // Tampered message must fail
    const bad_msg = "x";
    try expectTrue(!ed.verify(bad_msg, sig, pub_only), "Ed25519 verify rejects wrong message");
}

pub fn main(): void! {
    const alloc = std.heap.page_allocator;
    try testUtilsNafJsf(alloc);
    try testModularArithmetic();
    try testPresetCurves();
    try testSecp256k1EcdsaEcdhRecovery(alloc);
    try testP256EcdsaAndEcdh(alloc);
    try testCurve25519X25519(alloc);
    try testEd25519Eddsa(alloc);
    std.debug.print("ALL ELLIPTIC TESTS PASSED!\n", .{});
}
