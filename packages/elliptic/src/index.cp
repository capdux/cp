// Source: npm/elliptic@6.6.1 (https://github.com/indutny/elliptic, MIT) | Upstream LOC: 3918 -> CP LOC: 4491 (114.6%)
// Unified entry point for pure-CP elliptic cryptography library

const std = @import("std");

pub const VERSION: string = "6.6.1";

export {
    LIMBS,
    WIDE_LIMBS,
    MAX_BITS,
    MAX_BYTES,
    BigIntError,
    AddResult,
    SubResult,
    DivRemResult,
    BigUintWide,
    BigUint,
    PrimeKind,
    RedCtx,
} from "./bigint_mod.cp";

export {
    EllipticError,
    Encoding,
    HashKind,
    assertCond,
    hexNibble,
    zero2,
    toHex,
    toHexUpper,
    toArray,
    encode,
    parseBytes,
    intFromLE,
    intFromBE,
    NafResult,
    getNAF,
    JsfResult,
    getJSF,
    CachedBytes64,
    HmacDrbg,
    randomBytesBuf,
    hashMessage,
} from "./utils.cp";

export {
    CurveType,
    PointFormat,
    BaseCurveConfig,
    BaseCurve,
    BasePointHeader,
    encodeAffineBytes,
    encodeAffineHex,
    decodeAffineHeader,
    decodePointBytesFromInput,
    encodePointCompactInfo,
    optimalNafWindow,
    nafTableSize,
} from "./curve_base.cp";

export {
    EndoBasis,
    EndoParams,
    ShortCurveConfig,
    ShortCurve,
    ShortPoint,
    JPoint,
} from "./curve_short.cp";

export {
    MontCurveConfig,
    MontCurve,
    MontPoint,
} from "./curve_mont.cp";

export {
    EdwardsCurveConfig,
    EdwardsCurve,
    EdwardsPoint,
} from "./curve_edwards.cp";

export {
    PresetCurve,
    p192,
    p224,
    p256,
    p384,
    p521,
    secp256k1,
    curve25519,
    ed25519,
    getShortCurve,
    getCurve,
    listPresetCurves,
} from "./curves.cp";

export {
    SignOptions,
    KeyValidationResult,
    Signature,
    KeyPair,
    EC,
} from "./ec.cp";

export {
    EdDSASignature,
    EdDSAKeyPair,
    EdDSA,
} from "./eddsa.cp";

import { EC } from "./ec.cp";
import { EdDSA } from "./eddsa.cp";
import { randomBytesBuf } from "./utils.cp";

pub fn ec(curve_name: string): EC! {
    return EC.fromName(curve_name);
}

pub fn eddsa(curve_name: string): EdDSA! {
    return EdDSA.fromName(curve_name);
}

pub fn rand(alloc: std.mem.Allocator, len: usize): ([]u8)! {
    const out = try unsafe { alloc.alloc(u8, len) };
    randomBytesBuf(out);
    return out;
}
