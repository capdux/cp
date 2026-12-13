// Verification suite for packages/libsecp256k1 (crates.io/libsecp256k1@0.7.2)
import { test, expect } from "cap:test";
import {
    SecretKey,
    PublicKey,
    PublicKeyFormat,
    SecpMessage,
    Signature,
    RecoveryId,
    SharedSecret,
    ECMultContext,
    ECMultGenContext,
    signWithContext,
    verifyWithContext,
    recoverWithContext,
    SECRET_KEY_SIZE,
    SIGNATURE_SIZE,
    FULL_PUBLIC_KEY_SIZE,
    COMPRESSED_PUBLIC_KEY_SIZE,
} from "libsecp256k1";

pub fn main() {
    test("SecretKey & PublicKey parse, serialize, tweak, combine", () => {
        let alloc: std.mem.Allocator = std.heap.page_allocator;
        let gen_ctx = ECMultGenContext.newBoxed(alloc) catch unreachable;
        defer gen_ctx.deinit(alloc);
        let mul_ctx = ECMultContext.initWithWindow(alloc, 5) catch unreachable;
        defer mul_ctx.deinit(alloc);

        let raw_sk: [32]u8 = [0; 32];
        raw_sk[31] = 0x2A;
        let sk = SecretKey.parse(raw_sk) catch unreachable;
        expect(!sk.isZero()).toBe(true);
        let ser_sk = sk.serialize();
        expect(ser_sk[31] == 0x2A).toBe(true);

        let pk = PublicKey.fromSecretKeyWithContext(sk, gen_ctx);
        let full = pk.serialize();
        let comp = pk.serializeCompressed();
        expect(full[0] == 0x04).toBe(true);
        expect(comp[0] == 0x02 || comp[0] == 0x03).toBe(true);

        let pk_full = PublicKey.parse(full) catch unreachable;
        let pk_comp = PublicKey.parseCompressed(comp) catch unreachable;
        let pk_auto = PublicKey.parseSlice(&comp, null) catch unreachable;
        expect(pk.eq(pk_full)).toBe(true);
        expect(pk.eq(pk_comp)).toBe(true);
        expect(pk.eq(pk_auto)).toBe(true);

        // Tweak consistency: (sk + tweak) * G == pk + tweak * G
        let tweak_bytes: [32]u8 = [0; 32];
        tweak_bytes[31] = 0x07;
        let tweak = SecretKey.parse(tweak_bytes) catch unreachable;
        let sk2 = sk;
        sk2.tweakAddAssign(tweak) catch unreachable;
        let pk_from_sk2 = PublicKey.fromSecretKeyWithContext(sk2, gen_ctx);

        let pk2 = pk;
        pk2.tweakAddAssignWithContext(tweak, mul_ctx) catch unreachable;
        expect(pk2.eq(pk_from_sk2)).toBe(true);

        // Combine keys: pk + pk_tweak == pk2
        let pk_tweak = PublicKey.fromSecretKeyWithContext(tweak, gen_ctx);
        let pair: [2]PublicKey = [pk, pk_tweak];
        let combined = PublicKey.combine(&pair) catch unreachable;
        expect(combined.eq(pk2)).toBe(true);
    });

    test("RFC 6979 deterministic ECDSA sign, verify, recover, DER & ECDH", () => {
        let alloc: std.mem.Allocator = std.heap.page_allocator;
        let gen_ctx = ECMultGenContext.newBoxed(alloc) catch unreachable;
        defer gen_ctx.deinit(alloc);
        let mul_ctx = ECMultContext.initWithWindow(alloc, 5) catch unreachable;
        defer mul_ctx.deinit(alloc);

        let sk_bytes: [32]u8 = [0x11; 32];
        let sk = SecretKey.parse(sk_bytes) catch unreachable;
        let pk = PublicKey.fromSecretKeyWithContext(sk, gen_ctx);

        let msg_bytes: [32]u8 = [0x42; 32];
        let msg = SecpMessage.parse(msg_bytes);

        let out1 = signWithContext(msg, sk, gen_ctx);
        let out2 = signWithContext(msg, sk, gen_ctx);
        // RFC 6979 determinism: signing same msg+key produces identical signature
        expect(out1.signature.eq(out2.signature)).toBe(true);
        expect(out1.recovery_id.eq(out2.recovery_id)).toBe(true);

        expect(verifyWithContext(msg, out1.signature, pk, mul_ctx)).toBe(true);

        // Compact + DER roundtrip
        let compact = out1.signature.serialize();
        let parsed_std = Signature.parseStandard(compact) catch unreachable;
        expect(parsed_std.eq(out1.signature)).toBe(true);

        let der = out1.signature.serializeDer();
        let parsed_der = Signature.parseDer(der.asSlice()) catch unreachable;
        expect(parsed_der.eq(out1.signature)).toBe(true);

        // Recovery
        let rec_pk = recoverWithContext(msg, out1.signature, out1.recovery_id, mul_ctx) catch unreachable;
        expect(rec_pk.eq(pk)).toBe(true);

        let rpc_rec = RecoveryId.parseRpc(27 + out1.recovery_id.serialize()) catch unreachable;
        expect(rpc_rec.eq(out1.recovery_id)).toBe(true);

        // ECDH shared secret symmetry
        let sk_b_bytes: [32]u8 = [0x22; 32];
        let sk_b = SecretKey.parse(sk_b_bytes) catch unreachable;
        let pk_b = PublicKey.fromSecretKeyWithContext(sk_b, gen_ctx);

        let ss1 = SharedSecret.newWithContext(pk_b, sk, mul_ctx) catch unreachable;
        let ss2 = SharedSecret.newWithContext(pk, sk_b, mul_ctx) catch unreachable;
        expect(ss1.eq(ss2)).toBe(true);
    });
}
