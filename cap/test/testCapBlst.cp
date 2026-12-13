// Integration tests for @cap/blst — native Rust BLS12-381 signatures & pairings

const std = @import("std");
import { test, expect } from "cap:test";
import {
    version,
    keyGen,
    sign,
    verify,
    aggregateSigs,
    fastAggregateVerify,
} from "@cap/blst";

fn main() {
    test("1. @cap/blst — version check", () => {
        const ver = version();
        expect(std.mem.startsWith(u8, ver, "blst-")).toBe(true);
    });

    test("2. @cap/blst — keyGen, sign, verify & reject tampered message", () => {
        const ikm = "0123456789abcdef0123456789abcdef";
        const dst = "BLS_SIG_BLS12381G2_XMD:SHA-256_SSWU_RO_NUL_";
        const msg = "hello bls12-381 from cp";

        const kp = keyGen(ikm) catch unreachable;
        const sig = sign(kp.sk, msg, dst) catch unreachable;

        expect(verify(kp.pk, sig, msg, dst)).toBe(true);
        expect(verify(kp.pk, sig, "tampered message", dst)).toBe(false);
    });

    test("3. @cap/blst — aggregateSigs & fastAggregateVerify (2 signers)", () => {
        const dst = "BLS_SIG_BLS12381G2_XMD:SHA-256_SSWU_RO_NUL_";
        const msg = "block-header-42";

        const kp1 = keyGen("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa") catch unreachable;
        const kp2 = keyGen("bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb") catch unreachable;

        const sig1 = sign(kp1.sk, msg, dst) catch unreachable;
        const sig2 = sign(kp2.sk, msg, dst) catch unreachable;

        let sigs_flat: [192]u8 = std.mem.zeroes([192]u8);
        @memcpy(sigs_flat[0..96], &sig1);
        @memcpy(sigs_flat[96..192], &sig2);

        let pks_flat: [96]u8 = std.mem.zeroes([96]u8);
        @memcpy(pks_flat[0..48], &kp1.pk);
        @memcpy(pks_flat[48..96], &kp2.pk);

        const agg = aggregateSigs(&sigs_flat, 2) catch unreachable;
        expect(fastAggregateVerify(&pks_flat, 2, agg, msg, dst)).toBe(true);
        expect(fastAggregateVerify(&pks_flat, 2, agg, "wrong-block", dst)).toBe(false);
    });
}
