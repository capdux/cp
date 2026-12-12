// packages/ark-bn254/src/fields.cp
// Ported from ark-bn254@0.6.0 `src/fields/{fq,fr,fq2,fq6,fq12,mod}.rs`
// Exact BN254 (alt_bn128) prime fields Fq, Fr and tower extensions Fq2, Fq6, Fq12 built on `ark-ec`.

import {
    U256,
    FpConfig,
    Fp,
    Fp2Config,
    Fp2,
    Fp6Config,
    Fp6,
    Fp12Config,
    Fp12,
    FieldError,
} from "ark-ec";

/// BN254 base field modulus:
/// q = 21888242871839275222246405745257275088696311157297823662689037894645226208583
pub fn bn254FqModulus(): U256 {
    return U256.fromLimbs(
        0x3C208C16D87CFD47,
        0x97816A916871CA8D,
        0xB85045B68181585D,
        0x30644E72E131A029,
    );
}

/// BN254 scalar field modulus:
/// r = 21888242871839275222246405745257275088548364400416034343698204186575808495617
pub fn bn254FrModulus(): U256 {
    return U256.fromLimbs(
        0x43E1F593F0000001,
        0x2833E84879B97091,
        0xB85045B68181585D,
        0x30644E72E131A029,
    );
}

pub const BN254_FQ_GENERATOR: u64 = 3;
pub const BN254_FR_GENERATOR: u64 = 5;
pub const BN254_FR_SMALL_SUBGROUP_BASE: u64 = 3;
pub const BN254_FR_SMALL_SUBGROUP_POWER: u32 = 2;

/// Construct the BN254 base field Fq configuration.
pub fn initFqConfig(): FpConfig {
    return FpConfig.init(bn254FqModulus(), BN254_FQ_GENERATOR);
}

/// Construct the BN254 scalar field Fr configuration.
pub fn initFrConfig(): FpConfig {
    return FpConfig.init(bn254FrModulus(), BN254_FR_GENERATOR);
}

/// Construct Fq2 = Fq[u] / (u^2 + 1) configuration (non-residue = -1).
pub fn initFq2Config(fq: *const FpConfig): Fp2Config {
    return Fp2Config.initStandardNegOne(fq);
}

/// Construct Fq6 = Fq2[v] / (v^3 - (9 + u)) configuration (non-residue = 9 + u).
pub fn initFq6Config(fq2: *const Fp2Config): Fp6Config {
    let nr = Fp2.new(fq2, Fp.fromU64(fq2.fp, 9), Fp.one(fq2.fp));
    return Fp6Config.init(fq2, nr);
}

/// Construct Fq12 = Fq6[w] / (w^2 - v) configuration.
pub fn initFq12Config(fq6: *const Fp6Config): Fp12Config {
    return Fp12Config.init(fq6);
}

/// Convenience wrapper holding pointers to a complete BN254 field tower (Fq, Fr, Fq2, Fq6, Fq12).
pub struct Bn254FieldTower {
    fq: FpConfig;
    fr: FpConfig;

    pub static fn init(): Bn254FieldTower {
        return Bn254FieldTower {
            fq: initFqConfig(),
            fr: initFrConfig(),
        };
    }

    pub fn fqZero(*_): Fp {
        return Fp.zero(&_.fq);
    }

    pub fn fqOne(*_): Fp {
        return Fp.one(&_.fq);
    }

    pub fn fqFromU64(*_, v: u64): Fp {
        return Fp.fromU64(&_.fq, v);
    }

    pub fn fqFromU256(*_, v: U256): Fp {
        return Fp.fromU256(&_.fq, v);
    }

    pub fn frZero(*_): Fp {
        return Fp.zero(&_.fr);
    }

    pub fn frOne(*_): Fp {
        return Fp.one(&_.fr);
    }

    pub fn frFromU64(*_, v: u64): Fp {
        return Fp.fromU64(&_.fr, v);
    }

    pub fn frFromU256(*_, v: U256): Fp {
        return Fp.fromU256(&_.fr, v);
    }

    pub fn frFromBeBytesModOrder(*_, bytes: []const u8): Fp {
        return Fp.fromBeBytesModOrder(&_.fr, bytes);
    }

    pub fn fqFromBeBytesModOrder(*_, bytes: []const u8): Fp {
        return Fp.fromBeBytesModOrder(&_.fq, bytes);
    }
}

/// Multiply an Fq2 element by the Fq6 non-residue (9 + u):
/// (c0 + c1*u) * (9 + u) = (9*c0 - c1) + (c0 + 9*c1)*u.
pub fn mulFq2ByNonResidue(a: Fp2): Fp2 {
    let nine = Fp.fromU64(a.cfg.fp, 9);
    let c0 = a.c0.mul(nine).sub(a.c1);
    let c1 = a.c0.add(a.c1.mul(nine));
    return Fp2.new(a.cfg, c0, c1);
}

/// Multiply an Fq2 element by the inverse of (9 + u) in Fq2.
pub fn mulFq2ByNonResidueInv(a: Fp2): FieldError!Fp2 {
    let nr = Fp2.new(a.cfg, Fp.fromU64(a.cfg.fp, 9), Fp.one(a.cfg.fp));
    let inv = try nr.inverse();
    return a.mul(inv);
}

/// Frobenius map on Fq2 for BN254: (c0 + c1*u)^q = c0 - c1*u.
pub fn fq2Frobenius(a: Fp2, power: usize): Fp2 {
    return a.frobeniusMap(power);
}

/// Compute norm of an Fq2 element: N(c0 + c1*u) = c0^2 + c1^2 in Fq.
pub fn fq2Norm(a: Fp2): Fp {
    return a.c0.square().add(a.c1.square());
}

/// Compute square root of an Fq2 element (when it exists in Fq2) using standard algebraic reduction.
pub fn fq2Sqrt(a: Fp2): FieldError!Fp2 {
    if (a.isZero()) return a;
    if (a.c1.isZero()) {
        let s0 = a.c0.sqrt() catch {
            let neg_s = try a.c0.neg().sqrt();
            return Fp2.new(a.cfg, Fp.zero(a.cfg.fp), neg_s);
        };
        return Fp2.new(a.cfg, s0, Fp.zero(a.cfg.fp));
    }
    let alpha = try fq2Norm(a).sqrt();
    let two_inv = try Fp.fromU64(a.cfg.fp, 2).inverse();
    let delta = a.c0.add(alpha).mul(two_inv);
    let x0 = delta.sqrt() catch blk: {
        let delta2 = a.c0.sub(alpha).mul(two_inv);
        break :blk try delta2.sqrt();
    };
    let two_x0_inv = try x0.double().inverse();
    let x1 = a.c1.mul(two_x0_inv);
    return Fp2.new(a.cfg, x0, x1);
}
