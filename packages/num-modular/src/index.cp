// Source: crates.io/num-modular@0.7.0 (https://github.com/cmpute/num-modular, MIT OR Apache-2.0) | Upstream LOC: 4668 -> CP LOC: 3916 (83.9%)
//
// Efficient integer division and modular arithmetic operations for primitive integers
// and 256-bit `udouble`:
// - Core modular ops (`addm`, `subm`, `mulm`, `negm`, `invm`, `dblm`, `sqm`, `powm`, `absm`, `divExact`)
// - Number-theoretic symbols (`checkedLegendre`, `checkedJacobi`, `kronecker`)
// - Precomputed exact division (`PreModInvU8`/`U16`/`U32`/`U64`)
// - Granlund-Montgomery & Möller-Granlund Barrett reducers (`PreMulInv1by1`, `PreMulInv2by1`, `PreMulInv3by2`)
// - Montgomery reducers (`MontgomeryU8`..`U128`, `FixedMontgomery32`/`64`)
// - Specialized prime reducers (`FixedMersenne`, `FixedProth`, `FixedTrinomialSolinas`)
// - Generic modulo ring integer wrapper (`ReducedInt<T, R>`, `Vanilla*`)
//
// Ported 1:1 from crates.io/num-modular@0.7.0.

import { ReducedInt, VanillaU8, VanillaU16, VanillaU32, VanillaU64, VanillaU128 } from "./reduced.cp";
import { MontgomeryU8, MontgomeryU16, MontgomeryU32, MontgomeryU64, MontgomeryU128, FixedMontgomery32, FixedMontgomery64 } from "./monty.cp";
import { FixedMersenne32, FixedMersenne64, FixedMersenne } from "./mersenne.cp";
import { FixedProth32, FixedProth64, FixedProth } from "./proth.cp";
import { FixedTrinomialSolinas32, FixedTrinomialSolinas64, FixedTrinomialSolinas } from "./solinas.cp";

export {
    umax,
    imax,
    Split128,
    DivRem128,
    DivRem256,
    OverflowDouble,
    Udouble,
    udouble,
} from "./double.cp";

export {
    PairU8, PairU16, PairU32, PairU64, PairU128,
    onesU8, extendU8, lowU8, highU8, splitU8, mergeU8, wmulU8, wsqrU8, nremU8,
    onesU16, extendU16, lowU16, highU16, splitU16, mergeU16, wmulU16, wsqrU16, nremU16,
    onesU32, extendU32, lowU32, highU32, splitU32, mergeU32, wmulU32, wsqrU32, nremU32,
    onesU64, extendU64, lowU64, highU64, splitU64, mergeU64, wmulU64, wsqrU64, nremU64,
    onesU128, extendU128, lowU128, highU128, splitU128, mergeU128, wmulU128, wsqrU128, nremU128,
} from "./word.cp";

export {
    addmU8, submU8, mulmU8, negmU8, dblmU8, sqmU8, invmU8, powmU8,
    addmU16, submU16, mulmU16, negmU16, dblmU16, sqmU16, invmU16, powmU16,
    addmU32, submU32, mulmU32, negmU32, dblmU32, sqmU32, invmU32, powmU32,
    addmU64, submU64, mulmU64, negmU64, dblmU64, sqmU64, invmU64, powmU64,
    addmU128, submU128, mulmU128, negmU128, dblmU128, sqmU128, invmU128, powmU128,
    checkedLegendreU64, checkedJacobiU64, kroneckerU64,
    checkedLegendreU128, checkedJacobiU128, kroneckerU128,
    checkedLegendreI64, checkedJacobiI64, kroneckerI64,
    absmI32, absmI64, absmI128,
    divExactU32, divExactU64, divExactU128,
} from "./prim.cp";

export {
    PreModInvU8,
    PreModInvU16,
    PreModInvU32,
    PreModInvU64,
} from "./preinv.cp";

export {
    DivRemU8, DivRemU16, DivRemU32, DivRemU64, DivRemU128,
    DivRem3by2U32, DivRem3by2U64,
    PreMulInv1by1U8, PreMulInv1by1U16, PreMulInv1by1U32, PreMulInv1by1U64,
    Normalized2by1DivisorU8, PreMulInv2by1U8,
    Normalized2by1DivisorU16, PreMulInv2by1U16,
    Normalized2by1DivisorU32, PreMulInv2by1U32,
    Normalized2by1DivisorU64, PreMulInv2by1U64,
    Normalized3by2DivisorU32, Normalized3by2DivisorU64, PreMulInv3by2U128,
} from "./barrett.cp";

export {
    BigDivRem,
    BigUint,
} from "./bigint.cp";

export {
    neginvU8, neginvU16, neginvU32, neginvU64, neginvU128,
    MontgomeryU8, MontgomeryU16, MontgomeryU32, MontgomeryU64, MontgomeryU128,
    FixedMontgomery32, FixedMontgomery64,
} from "./monty.cp";

export {
    FixedMersenne32, FixedMersenne64, FixedMersenne,
} from "./mersenne.cp";

export {
    FixedProth32, FixedProth64, FixedProth,
} from "./proth.cp";

export {
    FixedTrinomialSolinas32, FixedTrinomialSolinas64, FixedTrinomialSolinas,
} from "./solinas.cp";

export {
    vanillaAddU8, vanillaDblU8, vanillaSubU8, vanillaNegU8,
    vanillaAddU16, vanillaDblU16, vanillaSubU16, vanillaNegU16,
    vanillaAddU32, vanillaDblU32, vanillaSubU32, vanillaNegU32,
    vanillaAddU64, vanillaDblU64, vanillaSubU64, vanillaNegU64,
    vanillaAddU128, vanillaDblU128, vanillaSubU128, vanillaNegU128,
    VanillaU8, VanillaU16, VanillaU32, VanillaU64, VanillaU128,
    ReducedInt,
} from "./reduced.cp";

/// Convenience ring integer type aliases matching upstream `VanillaInt`, `MontgomeryInt`, etc.
pub type VanillaIntU8 = ReducedInt<u8, VanillaU8>;
pub type VanillaIntU16 = ReducedInt<u16, VanillaU16>;
pub type VanillaIntU32 = ReducedInt<u32, VanillaU32>;
pub type VanillaIntU64 = ReducedInt<u64, VanillaU64>;
pub type VanillaIntU128 = ReducedInt<u128, VanillaU128>;

pub type MontgomeryIntU8 = ReducedInt<u8, MontgomeryU8>;
pub type MontgomeryIntU16 = ReducedInt<u16, MontgomeryU16>;
pub type MontgomeryIntU32 = ReducedInt<u32, MontgomeryU32>;
pub type MontgomeryIntU64 = ReducedInt<u64, MontgomeryU64>;
pub type MontgomeryIntU128 = ReducedInt<u128, MontgomeryU128>;

pub type FixedMontgomeryInt32 = ReducedInt<u32, FixedMontgomery32>;
pub type FixedMontgomeryInt64 = ReducedInt<u64, FixedMontgomery64>;

pub type FixedMersenneInt32 = ReducedInt<u32, FixedMersenne32>;
pub type FixedMersenneInt64 = ReducedInt<u64, FixedMersenne64>;
pub type FixedMersenneInt = ReducedInt<u128, FixedMersenne>;

pub type FixedProthInt32 = ReducedInt<u32, FixedProth32>;
pub type FixedProthInt64 = ReducedInt<u64, FixedProth64>;
pub type FixedProthInt = ReducedInt<u128, FixedProth>;

pub type FixedSolinasInt32 = ReducedInt<u32, FixedTrinomialSolinas32>;
pub type FixedSolinasInt64 = ReducedInt<u64, FixedTrinomialSolinas64>;
pub type FixedSolinasInt = ReducedInt<u128, FixedTrinomialSolinas>;
