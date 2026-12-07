// Source: crates.io/strength_reduce@0.2.4 (http://github.com/ejmahler/strength_reduce, MIT OR Apache-2.0) | Upstream LOC: 1005 -> CP LOC: 926 (92.1%)
//
// `strength_reduce` implements integer division and modulo via arithmetic strength reduction.
// Ported 1:1 from Rust `strength_reduce` 0.2.4 to pure CP.

export {
    multiply256By128Upperbits,
    longMultiply,
} from "./long_multiplication.cp";

export {
    U256Pair,
    divide128,
    divide128By64Helper,
    divide128MaxBy64,
    divide256MaxBy128,
} from "./long_division.cp";

export {
    DivRemU8,
    DivRemU16,
    DivRemU32,
    DivRemU64,
    DivRemUsize,
    DivRemU128,
    StrengthReducedU8,
    StrengthReducedU16,
    StrengthReducedU32,
    StrengthReducedU64,
    StrengthReducedUsize,
    StrengthReducedU128,
} from "./reducers.cp";
