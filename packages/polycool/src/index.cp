// Source: crates.io/polycool@0.4.0 (https://github.com/linebender/kurbo, MIT OR Apache-2.0) | Upstream LOC: 1353 -> CP LOC: 1320 (97.6%)
//
// Pure CP 1:1 port of crates.io/polycool@0.4.0 (numerical polynomial root-finding
// via Yuksel's safeguarded Newton-bisection algorithm).

export {
    SCALE_DOWN_515, differentSigns, isFiniteF64, isNan, nanF64, absF64, sqrtF64,
    copysignF64, minF64, maxF64, RootPair, EvalDeriv, RootsBuf,
} from "./math.cp";
export { evalHornerSlice, findRootPoly, findRootCubic } from "./yuksel.cp";
export { Linear, Quadratic } from "./quadratic.cp";
export { Cubic } from "./cubic.cp";
export { Quartic, Quintic, Poly6, Poly7, Poly8, Poly9 } from "./poly.cp";
export { PolyDyn } from "./poly_dyn.cp";
