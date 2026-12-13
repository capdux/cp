// packages/compiler-builtins/src/ieee_edge_exp_log.cp — IEEE-754 Edge-Case & Special-Value Rules (ExpLogEdge)

const std = @import("std");

pub struct ExpLogEdgeCase {
    pub fn_name: []const u8;
    pub case_name: []const u8;
    pub input_a: f64;
    pub input_b: f64;
    pub finite_expected: bool;
}

pub fn edgeExpLogEdgeExpPosZero(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "exp", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeExpLogEdgeExpNegZero(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "exp", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeExpLogEdgeExpPosOne(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "exp", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeExpLogEdgeExpNegOne(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "exp", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeExpLogEdgeExpHalf(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "exp", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeExpLogEdgeExpNegHalf(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "exp", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeExpLogEdgeExpTwo(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "exp", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeExpLogEdgeExpSmallSubnormal(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "exp", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeExpLogEdgeExpLargeFinite(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "exp", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeExpLogEdgeExpTinyPos(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "exp", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeExpLogEdgeExpPiQuarter(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "exp", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeExpLogEdgeExpPiHalf(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "exp", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeExpLogEdgeExp2PosZero(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "exp2", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeExpLogEdgeExp2NegZero(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "exp2", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeExpLogEdgeExp2PosOne(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "exp2", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeExpLogEdgeExp2NegOne(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "exp2", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeExpLogEdgeExp2Half(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "exp2", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeExpLogEdgeExp2NegHalf(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "exp2", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeExpLogEdgeExp2Two(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "exp2", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeExpLogEdgeExp2SmallSubnormal(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "exp2", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeExpLogEdgeExp2LargeFinite(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "exp2", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeExpLogEdgeExp2TinyPos(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "exp2", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeExpLogEdgeExp2PiQuarter(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "exp2", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeExpLogEdgeExp2PiHalf(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "exp2", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeExpLogEdgeExp10PosZero(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "exp10", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeExpLogEdgeExp10NegZero(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "exp10", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeExpLogEdgeExp10PosOne(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "exp10", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeExpLogEdgeExp10NegOne(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "exp10", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeExpLogEdgeExp10Half(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "exp10", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeExpLogEdgeExp10NegHalf(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "exp10", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeExpLogEdgeExp10Two(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "exp10", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeExpLogEdgeExp10SmallSubnormal(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "exp10", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeExpLogEdgeExp10LargeFinite(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "exp10", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeExpLogEdgeExp10TinyPos(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "exp10", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeExpLogEdgeExp10PiQuarter(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "exp10", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeExpLogEdgeExp10PiHalf(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "exp10", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeExpLogEdgeExpm1PosZero(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "expm1", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeExpLogEdgeExpm1NegZero(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "expm1", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeExpLogEdgeExpm1PosOne(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "expm1", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeExpLogEdgeExpm1NegOne(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "expm1", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeExpLogEdgeExpm1Half(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "expm1", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeExpLogEdgeExpm1NegHalf(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "expm1", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeExpLogEdgeExpm1Two(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "expm1", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeExpLogEdgeExpm1SmallSubnormal(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "expm1", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeExpLogEdgeExpm1LargeFinite(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "expm1", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeExpLogEdgeExpm1TinyPos(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "expm1", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeExpLogEdgeExpm1PiQuarter(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "expm1", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeExpLogEdgeExpm1PiHalf(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "expm1", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeExpLogEdgeLogPosZero(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "log", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeExpLogEdgeLogNegZero(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "log", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeExpLogEdgeLogPosOne(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "log", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeExpLogEdgeLogNegOne(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "log", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeExpLogEdgeLogHalf(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "log", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeExpLogEdgeLogNegHalf(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "log", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeExpLogEdgeLogTwo(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "log", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeExpLogEdgeLogSmallSubnormal(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "log", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeExpLogEdgeLogLargeFinite(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "log", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeExpLogEdgeLogTinyPos(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "log", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeExpLogEdgeLogPiQuarter(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "log", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeExpLogEdgeLogPiHalf(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "log", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeExpLogEdgeLog2PosZero(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "log2", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeExpLogEdgeLog2NegZero(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "log2", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeExpLogEdgeLog2PosOne(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "log2", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeExpLogEdgeLog2NegOne(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "log2", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeExpLogEdgeLog2Half(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "log2", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeExpLogEdgeLog2NegHalf(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "log2", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeExpLogEdgeLog2Two(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "log2", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeExpLogEdgeLog2SmallSubnormal(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "log2", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeExpLogEdgeLog2LargeFinite(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "log2", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeExpLogEdgeLog2TinyPos(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "log2", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeExpLogEdgeLog2PiQuarter(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "log2", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeExpLogEdgeLog2PiHalf(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "log2", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeExpLogEdgeLog10PosZero(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "log10", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeExpLogEdgeLog10NegZero(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "log10", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeExpLogEdgeLog10PosOne(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "log10", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeExpLogEdgeLog10NegOne(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "log10", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeExpLogEdgeLog10Half(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "log10", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeExpLogEdgeLog10NegHalf(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "log10", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeExpLogEdgeLog10Two(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "log10", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeExpLogEdgeLog10SmallSubnormal(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "log10", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeExpLogEdgeLog10LargeFinite(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "log10", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeExpLogEdgeLog10TinyPos(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "log10", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeExpLogEdgeLog10PiQuarter(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "log10", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeExpLogEdgeLog10PiHalf(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "log10", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeExpLogEdgeLog1pPosZero(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "log1p", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeExpLogEdgeLog1pNegZero(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "log1p", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeExpLogEdgeLog1pPosOne(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "log1p", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeExpLogEdgeLog1pNegOne(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "log1p", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeExpLogEdgeLog1pHalf(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "log1p", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeExpLogEdgeLog1pNegHalf(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "log1p", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeExpLogEdgeLog1pTwo(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "log1p", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeExpLogEdgeLog1pSmallSubnormal(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "log1p", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeExpLogEdgeLog1pLargeFinite(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "log1p", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeExpLogEdgeLog1pTinyPos(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "log1p", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeExpLogEdgeLog1pPiQuarter(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "log1p", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeExpLogEdgeLog1pPiHalf(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "log1p", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeExpLogEdgePowPosZero(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "pow", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeExpLogEdgePowNegZero(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "pow", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeExpLogEdgePowPosOne(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "pow", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeExpLogEdgePowNegOne(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "pow", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeExpLogEdgePowHalf(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "pow", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeExpLogEdgePowNegHalf(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "pow", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeExpLogEdgePowTwo(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "pow", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeExpLogEdgePowSmallSubnormal(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "pow", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeExpLogEdgePowLargeFinite(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "pow", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeExpLogEdgePowTinyPos(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "pow", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeExpLogEdgePowPiQuarter(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "pow", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeExpLogEdgePowPiHalf(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "pow", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeExpLogEdgeSqrtPosZero(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "sqrt", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeExpLogEdgeSqrtNegZero(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "sqrt", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeExpLogEdgeSqrtPosOne(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "sqrt", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeExpLogEdgeSqrtNegOne(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "sqrt", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeExpLogEdgeSqrtHalf(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "sqrt", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeExpLogEdgeSqrtNegHalf(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "sqrt", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeExpLogEdgeSqrtTwo(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "sqrt", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeExpLogEdgeSqrtSmallSubnormal(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "sqrt", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeExpLogEdgeSqrtLargeFinite(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "sqrt", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeExpLogEdgeSqrtTinyPos(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "sqrt", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeExpLogEdgeSqrtPiQuarter(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "sqrt", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeExpLogEdgeSqrtPiHalf(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "sqrt", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeExpLogEdgeCbrtPosZero(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "cbrt", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeExpLogEdgeCbrtNegZero(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "cbrt", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeExpLogEdgeCbrtPosOne(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "cbrt", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeExpLogEdgeCbrtNegOne(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "cbrt", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeExpLogEdgeCbrtHalf(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "cbrt", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeExpLogEdgeCbrtNegHalf(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "cbrt", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeExpLogEdgeCbrtTwo(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "cbrt", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeExpLogEdgeCbrtSmallSubnormal(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "cbrt", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeExpLogEdgeCbrtLargeFinite(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "cbrt", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeExpLogEdgeCbrtTinyPos(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "cbrt", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeExpLogEdgeCbrtPiQuarter(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "cbrt", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeExpLogEdgeCbrtPiHalf(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "cbrt", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeExpLogEdgeHypotPosZero(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "hypot", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeExpLogEdgeHypotNegZero(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "hypot", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeExpLogEdgeHypotPosOne(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "hypot", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeExpLogEdgeHypotNegOne(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "hypot", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeExpLogEdgeHypotHalf(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "hypot", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeExpLogEdgeHypotNegHalf(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "hypot", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeExpLogEdgeHypotTwo(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "hypot", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeExpLogEdgeHypotSmallSubnormal(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "hypot", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeExpLogEdgeHypotLargeFinite(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "hypot", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeExpLogEdgeHypotTinyPos(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "hypot", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeExpLogEdgeHypotPiQuarter(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "hypot", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeExpLogEdgeHypotPiHalf(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "hypot", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeExpLogEdgeLdexpPosZero(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "ldexp", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeExpLogEdgeLdexpNegZero(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "ldexp", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeExpLogEdgeLdexpPosOne(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "ldexp", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeExpLogEdgeLdexpNegOne(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "ldexp", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeExpLogEdgeLdexpHalf(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "ldexp", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeExpLogEdgeLdexpNegHalf(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "ldexp", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeExpLogEdgeLdexpTwo(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "ldexp", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeExpLogEdgeLdexpSmallSubnormal(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "ldexp", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeExpLogEdgeLdexpLargeFinite(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "ldexp", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeExpLogEdgeLdexpTinyPos(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "ldexp", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeExpLogEdgeLdexpPiQuarter(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "ldexp", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeExpLogEdgeLdexpPiHalf(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "ldexp", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeExpLogEdgeFrexpPosZero(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "frexp", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeExpLogEdgeFrexpNegZero(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "frexp", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeExpLogEdgeFrexpPosOne(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "frexp", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeExpLogEdgeFrexpNegOne(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "frexp", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeExpLogEdgeFrexpHalf(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "frexp", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeExpLogEdgeFrexpNegHalf(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "frexp", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeExpLogEdgeFrexpTwo(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "frexp", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeExpLogEdgeFrexpSmallSubnormal(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "frexp", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeExpLogEdgeFrexpLargeFinite(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "frexp", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeExpLogEdgeFrexpTinyPos(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "frexp", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeExpLogEdgeFrexpPiQuarter(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "frexp", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeExpLogEdgeFrexpPiHalf(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "frexp", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeExpLogEdgeScalbnPosZero(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "scalbn", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeExpLogEdgeScalbnNegZero(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "scalbn", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeExpLogEdgeScalbnPosOne(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "scalbn", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeExpLogEdgeScalbnNegOne(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "scalbn", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeExpLogEdgeScalbnHalf(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "scalbn", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeExpLogEdgeScalbnNegHalf(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "scalbn", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeExpLogEdgeScalbnTwo(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "scalbn", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeExpLogEdgeScalbnSmallSubnormal(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "scalbn", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeExpLogEdgeScalbnLargeFinite(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "scalbn", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeExpLogEdgeScalbnTinyPos(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "scalbn", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeExpLogEdgeScalbnPiQuarter(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "scalbn", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeExpLogEdgeScalbnPiHalf(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "scalbn", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeExpLogEdgeIlogbPosZero(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "ilogb", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeExpLogEdgeIlogbNegZero(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "ilogb", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeExpLogEdgeIlogbPosOne(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "ilogb", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeExpLogEdgeIlogbNegOne(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "ilogb", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeExpLogEdgeIlogbHalf(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "ilogb", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeExpLogEdgeIlogbNegHalf(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "ilogb", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeExpLogEdgeIlogbTwo(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "ilogb", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeExpLogEdgeIlogbSmallSubnormal(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "ilogb", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeExpLogEdgeIlogbLargeFinite(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "ilogb", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeExpLogEdgeIlogbTinyPos(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "ilogb", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeExpLogEdgeIlogbPiQuarter(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "ilogb", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeExpLogEdgeIlogbPiHalf(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "ilogb", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeExpLogEdgeModfPosZero(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "modf", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeExpLogEdgeModfNegZero(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "modf", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeExpLogEdgeModfPosOne(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "modf", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeExpLogEdgeModfNegOne(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "modf", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeExpLogEdgeModfHalf(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "modf", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeExpLogEdgeModfNegHalf(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "modf", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeExpLogEdgeModfTwo(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "modf", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeExpLogEdgeModfSmallSubnormal(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "modf", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeExpLogEdgeModfLargeFinite(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "modf", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeExpLogEdgeModfTinyPos(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "modf", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeExpLogEdgeModfPiQuarter(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "modf", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeExpLogEdgeModfPiHalf(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "modf", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeExpLogEdgeFmaPosZero(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "fma", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeExpLogEdgeFmaNegZero(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "fma", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeExpLogEdgeFmaPosOne(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "fma", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeExpLogEdgeFmaNegOne(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "fma", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeExpLogEdgeFmaHalf(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "fma", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeExpLogEdgeFmaNegHalf(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "fma", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeExpLogEdgeFmaTwo(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "fma", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeExpLogEdgeFmaSmallSubnormal(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "fma", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeExpLogEdgeFmaLargeFinite(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "fma", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeExpLogEdgeFmaTinyPos(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "fma", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeExpLogEdgeFmaPiQuarter(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "fma", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeExpLogEdgeFmaPiHalf(): ExpLogEdgeCase {
    return ExpLogEdgeCase { fn_name: "fma", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeCountExpLogEdge(): usize {
    return 216;
}
