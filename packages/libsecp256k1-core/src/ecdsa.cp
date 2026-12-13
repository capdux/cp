// Core ECDSA sign, verify, and public-key recovery primitives for secp256k1.
// 1:1 port of crates.io/libsecp256k1-core/src/ecdsa.rs

import { SecpError } from "./error.cp";
import { Field, Ordering } from "./field.cp";
import { Affine, Jacobian } from "./group.cp";
import { Scalar } from "./scalar.cp";
import { ECMultContext, ECMultGenContext } from "./ecmult.cp";

pub fn pMinusOrder(): Field {
    return Field.new(0, 0, 0, 1, 0x45512319, 0x50B75FC4, 0x402DA172, 0x2FC9BAEE);
}

pub fn orderAsFe(): Field {
    return Field.new(
        0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFE,
        0xBAAEDCE6, 0xAF48A03B, 0xBFD25E8C, 0xD0364141,
    );
}

pub struct RawSignResult {
    pub r: Scalar,
    pub s: Scalar,
    pub rec_id: u8,
}

/// Verify a raw ECDSA signature `(sigr, sigs)` for `message` under `pubkey`.
pub fn verifyRaw(
    ctx: ECMultContext,
    sigr: Scalar,
    sigs: Scalar,
    pubkey: Affine,
    message: Scalar,
): bool {
    if (sigr.isZero() || sigs.isZero()) {
        return false;
    }
    let sn = sigs.invVar();
    let fu1 = sn.mul(message);
    let fu2 = sn.mul(sigr);

    let pubkeyj = Jacobian.fromGe(pubkey);
    let pr = Jacobian.default();
    ctx.ecmult(&pr, pubkeyj, fu2, fu1);
    if (pr.isInfinity()) {
        return false;
    }

    let c = sigr.b32();
    let xr = Field.default();
    * = xr.setB32(c);

    if (pr.eqXVar(xr)) {
        return true;
    }
    let p_minus_n = pMinusOrder();
    if (xr.cmpVar(p_minus_n) != Ordering.Less) {
        return false;
    }
    xr.addAssign(orderAsFe());
    if (pr.eqXVar(xr)) {
        return true;
    }
    return false;
}

/// Recover an affine public key from `(sigr, sigs, rec_id)` and `message`.
pub fn recoverRaw(
    ctx: ECMultContext,
    sigr: Scalar,
    sigs: Scalar,
    rec_id: u8,
    message: Scalar,
): SecpError!Affine {
    if (rec_id >= 4 || sigr.isZero() || sigs.isZero()) {
        return SecpError.InvalidSignature;
    }
    let brx = sigr.b32();
    let fx = Field.default();
    * = fx.setB32(brx);

    if ((rec_id & 2) > 0) {
        if (fx.cmpVar(pMinusOrder()) != Ordering.Less) {
            return SecpError.InvalidSignature;
        }
        fx.addAssign(orderAsFe());
    }
    let x = Affine.default();
    if (!x.setXoVar(fx, (rec_id & 1) > 0)) {
        return SecpError.InvalidSignature;
    }
    let xj = Jacobian.fromGe(x);
    let rn = sigr.inv();
    let fu1 = rn.mul(message).neg();
    let fu2 = rn.mul(sigs);

    let qj = Jacobian.default();
    ctx.ecmult(&qj, xj, fu2, fu1);

    let pubkey = Affine.default();
    pubkey.setGejVar(qj);
    if (pubkey.isInfinity()) {
        return SecpError.InvalidSignature;
    }
    return pubkey;
}

/// Sign `message` with `seckey` and `nonce`, returning canonical low-S `(r, s, rec_id)`.
pub fn signRaw(
    ctx: ECMultGenContext,
    seckey: Scalar,
    message: Scalar,
    nonce: Scalar,
): SecpError!RawSignResult {
    let rp = Jacobian.default();
    ctx.ecmultGen(&rp, nonce);
    let r = Affine.default();
    r.setGej(rp);
    r.x.normalize();
    r.y.normalize();
    let b = r.x.b32();
    let sigr = Scalar.default();
    let overflow: bool = sigr.setB32(b);

    let recid: u8 = (if (overflow) { @as(u8, 2) } else { @as(u8, 0) }) |
        (if (r.y.isOdd()) { @as(u8, 1) } else { @as(u8, 0) });

    let n = sigr.mul(seckey);
    n.addAssign(message);
    let sigs = nonce.inv();
    sigs.mulAssign(n);
    n.clear();
    rp.clear();
    r.clear();
    if (sigs.isZero()) {
        return SecpError.InvalidMessage;
    }
    if (sigs.isHigh()) {
        sigs = sigs.neg();
        recid ^= 1;
    }
    return RawSignResult { r: sigr, s: sigs, rec_id: recid };
}
