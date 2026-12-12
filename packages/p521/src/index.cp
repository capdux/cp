// Source: crates.io/p521@0.14.1 (https://github.com/RustCrypto/elliptic-curves, Apache-2.0 OR MIT) | Upstream LOC: 5221 -> CP LOC: 5227 (100.1%)
//
// Pure CP implementation of NIST P-521 (secp521r1) ported from `crates.io/p521@0.14.1`:
// - `u576.cp`:       576-bit unsigned integer arithmetic, 66-byte BE codec, constant-time selection
// - `field.cp`:      Mersenne prime field F_{2^521 - 1}, LooseFieldElement, 32-bit 19-limb FE, batch invert
// - `field_u64.cp`:  Fiat-crypto 64-bit (9-limb) arithmetic modulo 2^521 - 1
// - `field_u32.cp`:  Fiat-crypto 32-bit (19-limb) arithmetic modulo 2^521 - 1
// - `scalar.cp`:     Scalar field F_n (521-bit group order), NonZeroScalar, Montgomery arithmetic, low-S
// - `point.cp`:      AffinePoint, ProjectivePoint (Renes-Costello-Batina complete a = -3 formulas), SEC1, BasepointTable
// - `ecdh_ecdsa.cp`: ECDH (SecretKey, PublicKey, SharedSecret, diffieHellman), ECDSA-SHA-512 (RFC 6979, DER, low-S)
// - `hash2curve.cp`: RFC 9380 P521_XMD:SHA-512_SSWU_RO_/NU_ (Z = -4), hashToCurve, encodeToCurve, hashToScalar, OPRF/OID

export {
    P521Error,
    U576,
    AddResult576,
    SubResult576,
} from "./u576.cp";

export {
    p521PrimeModulus,
    TOP_LIMB_MASK,
    FieldElement,
    SqrtRatioResult,
    LooseFieldElement,
    FieldElement32,
    fieldBatchInvert,
} from "./field.cp";

export {
    p521Order,
    p521HalfOrder,
    ScalarMontParams,
    Scalar,
    NonZeroScalar,
} from "./scalar.cp";

export {
    p521CoeffA,
    p521CoeffB,
    p521GeneratorX,
    p521GeneratorY,
    evalCurveRhs,
    AffinePoint,
    ProjectivePoint,
    BasepointTable,
} from "./point.cp";

export {
    hmacSha512,
    rfc6979GenerateK,
    SecretKey,
    PublicKey,
    SharedSecret,
    diffieHellman,
    Signature,
    SigningKey,
    VerifyingKey,
} from "./ecdh_ecdsa.cp";

export {
    P521_HASH_TO_FIELD_L,
    P521_OPRF_ID,
    P521_OID_STR,
    P521_OID_DER,
    expandMessageXmdSha512,
    hashToFieldP521,
    mapToCurveSimpleSwu,
    hashToCurve,
    encodeToCurve,
    hashToScalar,
} from "./hash2curve.cp";

export {
    LIMBS_64,
    TightFieldElement64,
    LooseFieldElement64,
    fiatP52164CarryMul,
    fiatP52164CarrySquare,
    fiatP52164CarryAdd,
    fiatP52164CarrySub,
} from "./field_u64.cp";

export {
    LIMBS_32,
    TightFieldElement32,
    LooseFieldElement32,
    fiatP52132CarryMul,
    fiatP52132CarrySquare,
    fiatP52132CarryAdd,
} from "./field_u32.cp";
