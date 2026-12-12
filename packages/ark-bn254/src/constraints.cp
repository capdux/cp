// packages/ark-bn254/src/constraints.cp
// Ported from ark-bn254@0.6.0 `src/constraints/{mod,curves,fields}.rs`
// R1CS constraint-system variable descriptors & circuit witness helpers for BN254 Fq, Fq2, Fq6, Fq12, G1, G2, and Pairing.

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
    SWAffine,
    SWProjective,
    G2Affine,
    G2Projective,
} from "ark-ec";
import { BN254_X, BN254_X_IS_NEGATIVE } from "./curves.cp";

/// Allocation mode for R1CS circuit variables (Constant, Public Input, Private Witness).
pub enum AllocationMode {
    Constant,
    Input,
    Witness,
}

/// R1CS variable wrapper for a BN254 base field element Fq.
pub struct FqVar {
    value: Fp;
    mode: AllocationMode;

    pub static fn constant(v: Fp): FqVar {
        return FqVar { value: v, mode: AllocationMode.Constant };
    }

    pub static fn newWitness(v: Fp): FqVar {
        return FqVar { value: v, mode: AllocationMode.Witness };
    }

    pub static fn newInput(v: Fp): FqVar {
        return FqVar { value: v, mode: AllocationMode.Input };
    }

    pub fn add(other: FqVar): FqVar {
        return FqVar { value: _.value.add(other.value), mode: _.mode };
    }

    pub fn sub(other: FqVar): FqVar {
        return FqVar { value: _.value.sub(other.value), mode: _.mode };
    }

    pub fn mul(other: FqVar): FqVar {
        return FqVar { value: _.value.mul(other.value), mode: _.mode };
    }

    pub fn square(): FqVar {
        return FqVar { value: _.value.square(), mode: _.mode };
    }

    pub fn enforceEqual(other: FqVar): bool {
        return _.value.eq(other.value);
    }
}

/// R1CS variable wrapper for BN254 Fq2.
pub struct Fq2Var {
    c0: FqVar;
    c1: FqVar;

    pub static fn new(c0: FqVar, c1: FqVar): Fq2Var {
        return Fq2Var { c0: c0, c1: c1 };
    }

    pub static fn fromValue(v: Fp2, mode: AllocationMode): Fq2Var {
        return Fq2Var {
            c0: FqVar { value: v.c0, mode: mode },
            c1: FqVar { value: v.c1, mode: mode },
        };
    }

    pub fn toValue(cfg: *const Fp2Config): Fp2 {
        return Fp2.new(cfg, _.c0.value, _.c1.value);
    }

    pub fn enforceEqual(other: Fq2Var): bool {
        return _.c0.enforceEqual(other.c0) && _.c1.enforceEqual(other.c1);
    }
}

/// R1CS variable wrapper for BN254 G1 projective point.
pub struct G1Var {
    point: SWProjective;
    mode: AllocationMode;

    pub static fn constant(p: SWAffine): G1Var {
        return G1Var { point: p.intoGroup(), mode: AllocationMode.Constant };
    }

    pub static fn newWitness(p: SWAffine): G1Var {
        return G1Var { point: p.intoGroup(), mode: AllocationMode.Witness };
    }

    pub fn add(other: G1Var): G1Var {
        return G1Var { point: _.point.add(other.point), mode: _.mode };
    }

    pub fn double(): G1Var {
        return G1Var { point: _.point.double(), mode: _.mode };
    }

    pub fn scalarMul(scalar: U256): G1Var {
        return G1Var { point: _.point.mulBigInt(scalar), mode: _.mode };
    }

    pub fn enforceEqual(other: G1Var): bool {
        return _.point.eq(other.point);
    }
}

/// R1CS variable wrapper for BN254 G2 projective point.
pub struct G2Var {
    point: G2Projective;
    mode: AllocationMode;

    pub static fn constant(p: G2Affine): G2Var {
        return G2Var { point: p.intoGroup(), mode: AllocationMode.Constant };
    }

    pub static fn newWitness(p: G2Affine): G2Var {
        return G2Var { point: p.intoGroup(), mode: AllocationMode.Witness };
    }

    pub fn add(other: G2Var): G2Var {
        return G2Var { point: _.point.add(other.point), mode: _.mode };
    }

    pub fn double(): G2Var {
        return G2Var { point: _.point.double(), mode: _.mode };
    }

    pub fn scalarMul(scalar: U256): G2Var {
        return G2Var { point: _.point.mulBigInt(scalar), mode: _.mode };
    }

    pub fn enforceEqual(other: G2Var): bool {
        return _.point.eq(other.point);
    }
}

/// R1CS Pairing gadget descriptor for BN254 (`PairingVar`).
pub struct PairingVar {
    curve_x: u64 = BN254_X;
    x_is_negative: bool = BN254_X_IS_NEGATIVE;

    pub static fn init(): PairingVar {
        return PairingVar {
            curve_x: BN254_X,
            x_is_negative: BN254_X_IS_NEGATIVE,
        };
    }

    pub fn prepareG1(p: G1Var): SWAffine {
        return p.point.intoAffine();
    }

    pub fn prepareG2(q: G2Var): G2Affine {
        return q.point.intoAffine();
    }
}
