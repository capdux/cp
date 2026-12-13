// packages/compiler-builtins/src/ieee_edge_special.cp — IEEE-754 Edge-Case & Special-Value Rules (SpecialEdge)

const std = @import("std");

pub struct SpecialEdgeCase {
    pub fn_name: []const u8;
    pub case_name: []const u8;
    pub input_a: f64;
    pub input_b: f64;
    pub finite_expected: bool;
}

pub fn edgeSpecialEdgeErfPosZero(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "erf", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSpecialEdgeErfNegZero(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "erf", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSpecialEdgeErfPosOne(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "erf", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeSpecialEdgeErfNegOne(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "erf", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeSpecialEdgeErfHalf(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "erf", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeSpecialEdgeErfNegHalf(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "erf", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeSpecialEdgeErfTwo(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "erf", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeSpecialEdgeErfSmallSubnormal(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "erf", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeSpecialEdgeErfLargeFinite(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "erf", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeSpecialEdgeErfTinyPos(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "erf", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeSpecialEdgeErfPiQuarter(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "erf", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeSpecialEdgeErfPiHalf(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "erf", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeSpecialEdgeErfcPosZero(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "erfc", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSpecialEdgeErfcNegZero(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "erfc", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSpecialEdgeErfcPosOne(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "erfc", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeSpecialEdgeErfcNegOne(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "erfc", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeSpecialEdgeErfcHalf(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "erfc", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeSpecialEdgeErfcNegHalf(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "erfc", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeSpecialEdgeErfcTwo(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "erfc", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeSpecialEdgeErfcSmallSubnormal(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "erfc", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeSpecialEdgeErfcLargeFinite(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "erfc", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeSpecialEdgeErfcTinyPos(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "erfc", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeSpecialEdgeErfcPiQuarter(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "erfc", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeSpecialEdgeErfcPiHalf(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "erfc", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeSpecialEdgeLgammaPosZero(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "lgamma", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSpecialEdgeLgammaNegZero(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "lgamma", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSpecialEdgeLgammaPosOne(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "lgamma", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeSpecialEdgeLgammaNegOne(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "lgamma", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeSpecialEdgeLgammaHalf(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "lgamma", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeSpecialEdgeLgammaNegHalf(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "lgamma", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeSpecialEdgeLgammaTwo(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "lgamma", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeSpecialEdgeLgammaSmallSubnormal(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "lgamma", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeSpecialEdgeLgammaLargeFinite(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "lgamma", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeSpecialEdgeLgammaTinyPos(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "lgamma", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeSpecialEdgeLgammaPiQuarter(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "lgamma", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeSpecialEdgeLgammaPiHalf(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "lgamma", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeSpecialEdgeLgammaRPosZero(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "lgamma_r", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSpecialEdgeLgammaRNegZero(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "lgamma_r", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSpecialEdgeLgammaRPosOne(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "lgamma_r", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeSpecialEdgeLgammaRNegOne(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "lgamma_r", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeSpecialEdgeLgammaRHalf(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "lgamma_r", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeSpecialEdgeLgammaRNegHalf(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "lgamma_r", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeSpecialEdgeLgammaRTwo(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "lgamma_r", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeSpecialEdgeLgammaRSmallSubnormal(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "lgamma_r", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeSpecialEdgeLgammaRLargeFinite(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "lgamma_r", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeSpecialEdgeLgammaRTinyPos(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "lgamma_r", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeSpecialEdgeLgammaRPiQuarter(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "lgamma_r", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeSpecialEdgeLgammaRPiHalf(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "lgamma_r", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeSpecialEdgeTgammaPosZero(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "tgamma", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSpecialEdgeTgammaNegZero(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "tgamma", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSpecialEdgeTgammaPosOne(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "tgamma", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeSpecialEdgeTgammaNegOne(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "tgamma", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeSpecialEdgeTgammaHalf(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "tgamma", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeSpecialEdgeTgammaNegHalf(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "tgamma", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeSpecialEdgeTgammaTwo(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "tgamma", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeSpecialEdgeTgammaSmallSubnormal(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "tgamma", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeSpecialEdgeTgammaLargeFinite(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "tgamma", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeSpecialEdgeTgammaTinyPos(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "tgamma", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeSpecialEdgeTgammaPiQuarter(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "tgamma", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeSpecialEdgeTgammaPiHalf(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "tgamma", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeSpecialEdgeJ0PosZero(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "j0", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSpecialEdgeJ0NegZero(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "j0", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSpecialEdgeJ0PosOne(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "j0", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeSpecialEdgeJ0NegOne(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "j0", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeSpecialEdgeJ0Half(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "j0", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeSpecialEdgeJ0NegHalf(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "j0", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeSpecialEdgeJ0Two(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "j0", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeSpecialEdgeJ0SmallSubnormal(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "j0", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeSpecialEdgeJ0LargeFinite(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "j0", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeSpecialEdgeJ0TinyPos(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "j0", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeSpecialEdgeJ0PiQuarter(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "j0", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeSpecialEdgeJ0PiHalf(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "j0", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeSpecialEdgeJ1PosZero(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "j1", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSpecialEdgeJ1NegZero(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "j1", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSpecialEdgeJ1PosOne(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "j1", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeSpecialEdgeJ1NegOne(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "j1", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeSpecialEdgeJ1Half(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "j1", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeSpecialEdgeJ1NegHalf(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "j1", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeSpecialEdgeJ1Two(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "j1", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeSpecialEdgeJ1SmallSubnormal(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "j1", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeSpecialEdgeJ1LargeFinite(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "j1", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeSpecialEdgeJ1TinyPos(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "j1", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeSpecialEdgeJ1PiQuarter(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "j1", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeSpecialEdgeJ1PiHalf(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "j1", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeSpecialEdgeJnPosZero(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "jn", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSpecialEdgeJnNegZero(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "jn", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSpecialEdgeJnPosOne(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "jn", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeSpecialEdgeJnNegOne(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "jn", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeSpecialEdgeJnHalf(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "jn", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeSpecialEdgeJnNegHalf(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "jn", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeSpecialEdgeJnTwo(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "jn", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeSpecialEdgeJnSmallSubnormal(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "jn", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeSpecialEdgeJnLargeFinite(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "jn", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeSpecialEdgeJnTinyPos(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "jn", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeSpecialEdgeJnPiQuarter(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "jn", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeSpecialEdgeJnPiHalf(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "jn", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeSpecialEdgeY0PosZero(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "y0", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSpecialEdgeY0NegZero(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "y0", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSpecialEdgeY0PosOne(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "y0", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeSpecialEdgeY0NegOne(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "y0", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeSpecialEdgeY0Half(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "y0", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeSpecialEdgeY0NegHalf(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "y0", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeSpecialEdgeY0Two(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "y0", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeSpecialEdgeY0SmallSubnormal(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "y0", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeSpecialEdgeY0LargeFinite(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "y0", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeSpecialEdgeY0TinyPos(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "y0", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeSpecialEdgeY0PiQuarter(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "y0", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeSpecialEdgeY0PiHalf(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "y0", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeSpecialEdgeY1PosZero(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "y1", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSpecialEdgeY1NegZero(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "y1", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSpecialEdgeY1PosOne(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "y1", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeSpecialEdgeY1NegOne(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "y1", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeSpecialEdgeY1Half(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "y1", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeSpecialEdgeY1NegHalf(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "y1", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeSpecialEdgeY1Two(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "y1", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeSpecialEdgeY1SmallSubnormal(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "y1", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeSpecialEdgeY1LargeFinite(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "y1", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeSpecialEdgeY1TinyPos(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "y1", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeSpecialEdgeY1PiQuarter(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "y1", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeSpecialEdgeY1PiHalf(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "y1", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeSpecialEdgeYnPosZero(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "yn", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSpecialEdgeYnNegZero(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "yn", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSpecialEdgeYnPosOne(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "yn", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeSpecialEdgeYnNegOne(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "yn", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeSpecialEdgeYnHalf(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "yn", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeSpecialEdgeYnNegHalf(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "yn", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeSpecialEdgeYnTwo(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "yn", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeSpecialEdgeYnSmallSubnormal(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "yn", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeSpecialEdgeYnLargeFinite(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "yn", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeSpecialEdgeYnTinyPos(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "yn", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeSpecialEdgeYnPiQuarter(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "yn", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeSpecialEdgeYnPiHalf(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "yn", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeSpecialEdgeJ0fPosZero(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "j0f", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSpecialEdgeJ0fNegZero(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "j0f", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSpecialEdgeJ0fPosOne(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "j0f", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeSpecialEdgeJ0fNegOne(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "j0f", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeSpecialEdgeJ0fHalf(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "j0f", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeSpecialEdgeJ0fNegHalf(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "j0f", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeSpecialEdgeJ0fTwo(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "j0f", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeSpecialEdgeJ0fSmallSubnormal(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "j0f", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeSpecialEdgeJ0fLargeFinite(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "j0f", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeSpecialEdgeJ0fTinyPos(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "j0f", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeSpecialEdgeJ0fPiQuarter(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "j0f", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeSpecialEdgeJ0fPiHalf(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "j0f", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeSpecialEdgeJ1fPosZero(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "j1f", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSpecialEdgeJ1fNegZero(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "j1f", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSpecialEdgeJ1fPosOne(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "j1f", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeSpecialEdgeJ1fNegOne(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "j1f", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeSpecialEdgeJ1fHalf(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "j1f", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeSpecialEdgeJ1fNegHalf(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "j1f", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeSpecialEdgeJ1fTwo(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "j1f", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeSpecialEdgeJ1fSmallSubnormal(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "j1f", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeSpecialEdgeJ1fLargeFinite(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "j1f", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeSpecialEdgeJ1fTinyPos(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "j1f", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeSpecialEdgeJ1fPiQuarter(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "j1f", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeSpecialEdgeJ1fPiHalf(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "j1f", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeSpecialEdgeJnfPosZero(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "jnf", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSpecialEdgeJnfNegZero(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "jnf", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSpecialEdgeJnfPosOne(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "jnf", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeSpecialEdgeJnfNegOne(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "jnf", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeSpecialEdgeJnfHalf(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "jnf", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeSpecialEdgeJnfNegHalf(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "jnf", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeSpecialEdgeJnfTwo(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "jnf", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeSpecialEdgeJnfSmallSubnormal(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "jnf", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeSpecialEdgeJnfLargeFinite(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "jnf", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeSpecialEdgeJnfTinyPos(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "jnf", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeSpecialEdgeJnfPiQuarter(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "jnf", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeSpecialEdgeJnfPiHalf(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "jnf", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeSpecialEdgeY0fPosZero(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "y0f", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSpecialEdgeY0fNegZero(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "y0f", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSpecialEdgeY0fPosOne(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "y0f", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeSpecialEdgeY0fNegOne(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "y0f", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeSpecialEdgeY0fHalf(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "y0f", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeSpecialEdgeY0fNegHalf(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "y0f", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeSpecialEdgeY0fTwo(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "y0f", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeSpecialEdgeY0fSmallSubnormal(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "y0f", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeSpecialEdgeY0fLargeFinite(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "y0f", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeSpecialEdgeY0fTinyPos(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "y0f", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeSpecialEdgeY0fPiQuarter(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "y0f", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeSpecialEdgeY0fPiHalf(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "y0f", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeSpecialEdgeY1fPosZero(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "y1f", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSpecialEdgeY1fNegZero(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "y1f", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSpecialEdgeY1fPosOne(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "y1f", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeSpecialEdgeY1fNegOne(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "y1f", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeSpecialEdgeY1fHalf(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "y1f", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeSpecialEdgeY1fNegHalf(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "y1f", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeSpecialEdgeY1fTwo(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "y1f", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeSpecialEdgeY1fSmallSubnormal(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "y1f", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeSpecialEdgeY1fLargeFinite(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "y1f", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeSpecialEdgeY1fTinyPos(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "y1f", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeSpecialEdgeY1fPiQuarter(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "y1f", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeSpecialEdgeY1fPiHalf(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "y1f", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeSpecialEdgeYnfPosZero(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "ynf", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSpecialEdgeYnfNegZero(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "ynf", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSpecialEdgeYnfPosOne(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "ynf", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeSpecialEdgeYnfNegOne(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "ynf", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeSpecialEdgeYnfHalf(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "ynf", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeSpecialEdgeYnfNegHalf(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "ynf", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeSpecialEdgeYnfTwo(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "ynf", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeSpecialEdgeYnfSmallSubnormal(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "ynf", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeSpecialEdgeYnfLargeFinite(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "ynf", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeSpecialEdgeYnfTinyPos(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "ynf", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeSpecialEdgeYnfPiQuarter(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "ynf", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeSpecialEdgeYnfPiHalf(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "ynf", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeSpecialEdgeErffPosZero(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "erff", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSpecialEdgeErffNegZero(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "erff", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSpecialEdgeErffPosOne(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "erff", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeSpecialEdgeErffNegOne(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "erff", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeSpecialEdgeErffHalf(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "erff", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeSpecialEdgeErffNegHalf(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "erff", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeSpecialEdgeErffTwo(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "erff", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeSpecialEdgeErffSmallSubnormal(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "erff", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeSpecialEdgeErffLargeFinite(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "erff", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeSpecialEdgeErffTinyPos(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "erff", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeSpecialEdgeErffPiQuarter(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "erff", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeSpecialEdgeErffPiHalf(): SpecialEdgeCase {
    return SpecialEdgeCase { fn_name: "erff", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeCountSpecialEdge(): usize {
    return 216;
}
