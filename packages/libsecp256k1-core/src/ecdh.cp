// Secp256k1 ECDH raw shared secret derivation (SHA-256 over compressed shared point).
// 1:1 port of crates.io/libsecp256k1-core/src/ecdh.rs

import { Affine, Jacobian } from "./group.cp";
import { Scalar } from "./scalar.cp";
import { ECMultContext } from "./ecmult.cp";

/// Compute raw ECDH shared secret: SHA-256(compressed(scalar * point)).
/// Returns null if `scalar` is zero.
pub fn ecdhRawSha256(ctx: ECMultContext, point: Affine, scalar: Scalar): ([32]u8)? {
    if (scalar.isZero()) {
        return null;
    }
    let pt = Affine { x: point.x, y: point.y, infinity: point.infinity };
    let res = Jacobian.default();
    ctx.ecmultConst(&res, pt, scalar);
    pt.setGej(res);
    pt.x.normalize();
    pt.y.normalize();

    let x = pt.x.b32();
    let y: [1]u8 = [0x02 | (if (pt.y.isOdd()) { @as(u8, 1) } else { @as(u8, 0) })];

    let hasher = std.crypto.hash.sha2.Sha256.init(.{});
    hasher.update(&y);
    hasher.update(&x);
    let out: [32]u8 = [0; 32];
    hasher.final(&out);
    return out;
}
