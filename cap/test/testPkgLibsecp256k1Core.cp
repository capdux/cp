// Verification suite for packages/libsecp256k1-core (crates.io/libsecp256k1-core@0.3.0)
import { test, expect } from "cap:test";
import {
    Field,
    FieldStorage,
    FieldSqrtResult,
    Ordering,
    Scalar,
    Affine,
    Jacobian,
    ECMultContext,
    ECMultGenContext,
    Decoder,
    encodeDerSignature,
    verifyRaw,
    recoverRaw,
    signRaw,
    ecdhRawSha256,
    TAG_PUBKEY_EVEN,
    TAG_PUBKEY_FULL,
    SIGNATURE_SIZE,
} from "libsecp256k1-core";

pub fn main() {
    test("Field arithmetic: add, mul, sqr, inv, sqrt, b32 roundtrip", () => {
        let a = Field.fromInt(7);
        let b = Field.fromInt(13);
        let prod = a.mul(b);
        let expected = Field.fromInt(91);
        expect(prod.eq(expected)).toBe(true);

        let a_inv = a.inv();
        let one = a.mul(a_inv);
        expect(one.eq(Field.fromInt(1))).toBe(true);

        let sq = b.sqr();
        let sr = sq.sqrt();
        expect(sr.ok).toBe(true);
        expect(sr.val.sqr().eq(sq)).toBe(true);

        let g = Affine.generator();
        expect(g.isValidVar()).toBe(true);
        let gx_bytes = g.x.b32();
        let gx_back = Field.default();
        expect(gx_back.setB32(gx_bytes)).toBe(true);
        expect(gx_back.eq(g.x)).toBe(true);

        let st: FieldStorage = g.x.toStorage();
        let gx_from_st = st.toField();
        expect(gx_from_st.eq(g.x)).toBe(true);
        expect(g.x.cmpVar(g.y) != Ordering.Equal).toBe(true);
    });

    test("Scalar arithmetic: add, mul, neg, inv, b32 roundtrip", () => {
        let s1 = Scalar.fromInt(42);
        let s2 = Scalar.fromInt(99);
        let sum = s1.add(s2);
        expect(sum.eq(Scalar.fromInt(141))).toBe(true);

        let prod = s1.mul(s2);
        expect(prod.eq(Scalar.fromInt(4158))).toBe(true);

        let neg_s1 = s1.neg();
        let zero = s1.add(neg_s1);
        expect(zero.isZero()).toBe(true);

        let inv_s1 = s1.inv();
        let one = s1.mul(inv_s1);
        expect(one.isOne()).toBe(true);

        let bytes = prod.b32();
        let back = Scalar.default();
        let overflow = back.setB32(bytes);
        expect(overflow).toBe(false);
        expect(back.eq(prod)).toBe(true);
    });

    test("Group & ECMult: G + G == 2*G, ECMultGen == ECMultConst, ECDSA sign/verify/recover & ECDH", () => {
        let alloc: std.mem.Allocator = std.heap.page_allocator;

        let g = Affine.generator();
        let gj = Jacobian.fromGe(g);
        let g2_add = gj.addVar(gj, null);
        let g2_dbl = gj.doubleVar(null);
        let a_add = Affine.fromGej(g2_add);
        let a_dbl = Affine.fromGej(g2_dbl);
        expect(a_add.isValidVar()).toBe(true);
        expect(a_add.eq(a_dbl)).toBe(true);

        let gen_ctx = ECMultGenContext.newBoxed(alloc) catch unreachable;
        defer gen_ctx.deinit(alloc);
        let mul_ctx = ECMultContext.initWithWindow(alloc, 5) catch unreachable;
        defer mul_ctx.deinit(alloc);

        // Verify 7 * G via ECMultGen matches ECMultConst
        let k = Scalar.fromInt(7);
        let r_gen = Jacobian.default();
        gen_ctx.ecmultGen(&r_gen, k);
        let r_const = Jacobian.default();
        mul_ctx.ecmultConst(&r_const, g, k);
        let aff_gen = Affine.fromGej(r_gen);
        let aff_const = Affine.fromGej(r_const);
        expect(aff_gen.isValidVar()).toBe(true);
        expect(aff_gen.eq(aff_const)).toBe(true);

        // ECDSA sign_raw -> verify_raw -> recover_raw -> DER encode/decode
        let seckey = Scalar.fromInt(0x12345678);
        let msg = Scalar.fromInt(0xCAFEBABE);
        let nonce = Scalar.fromInt(0x9ABCDEF0);

        let pubj = Jacobian.default();
        gen_ctx.ecmultGen(&pubj, seckey);
        let pubkey = Affine.fromGej(pubj);

        let sig = signRaw(gen_ctx, seckey, msg, nonce) catch unreachable;
        expect(sig.s.isHigh()).toBe(false);
        expect(verifyRaw(mul_ctx, sig.r, sig.s, pubkey, msg)).toBe(true);

        // Wrong message must fail verify
        let bad_msg = Scalar.fromInt(0xDEADBEEF);
        expect(verifyRaw(mul_ctx, sig.r, sig.s, pubkey, bad_msg)).toBe(false);

        // Public key recovery must match pubkey
        let recovered = recoverRaw(mul_ctx, sig.r, sig.s, sig.rec_id, msg) catch unreachable;
        expect(recovered.eq(pubkey)).toBe(true);

        // DER roundtrip
        let der_sig = encodeDerSignature(sig.r, sig.s);
        expect(der_sig.len() >= 68 && der_sig.len() <= 72).toBe(true);
        let decoder = Decoder.new(der_sig.asSlice());
        decoder.readConstructedSequence() catch unreachable;
        let seq_len = decoder.readLen() catch unreachable;
        expect(seq_len == decoder.remainingLen()).toBe(true);
        let dec_r = decoder.readInteger() catch unreachable;
        let dec_s = decoder.readInteger() catch unreachable;
        expect(dec_r.eq(sig.r)).toBe(true);
        expect(dec_s.eq(sig.s)).toBe(true);

        // ECDH symmetry: alice_sec * bob_pub == bob_sec * alice_pub
        let alice_sec = Scalar.fromInt(0x11223344);
        let bob_sec = Scalar.fromInt(0x55667788);
        let alice_j = Jacobian.default();
        gen_ctx.ecmultGen(&alice_j, alice_sec);
        let alice_pub = Affine.fromGej(alice_j);
        let bob_j = Jacobian.default();
        gen_ctx.ecmultGen(&bob_j, bob_sec);
        let bob_pub = Affine.fromGej(bob_j);

        let ss_a = ecdhRawSha256(mul_ctx, bob_pub, alice_sec).?;
        let ss_b = ecdhRawSha256(mul_ctx, alice_pub, bob_sec).?;
        expect(std.mem.eql(u8, &ss_a, &ss_b)).toBe(true);
        expect(TAG_PUBKEY_EVEN == 0x02 && TAG_PUBKEY_FULL == 0x04 && SIGNATURE_SIZE == 64).toBe(true);
    });
}
