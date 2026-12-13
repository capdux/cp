// packages/compiler-builtins/src/ieee_edge_trig.cp — IEEE-754 Edge-Case & Special-Value Rules (TrigEdge)

const std = @import("std");

pub struct TrigEdgeCase {
    pub fn_name: []const u8;
    pub case_name: []const u8;
    pub input_a: f64;
    pub input_b: f64;
    pub finite_expected: bool;
}

pub fn edgeTrigEdgeSinPosZero(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "sin", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeTrigEdgeSinNegZero(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "sin", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeTrigEdgeSinPosOne(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "sin", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeTrigEdgeSinNegOne(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "sin", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeTrigEdgeSinHalf(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "sin", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeTrigEdgeSinNegHalf(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "sin", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeTrigEdgeSinTwo(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "sin", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeTrigEdgeSinSmallSubnormal(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "sin", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeTrigEdgeSinLargeFinite(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "sin", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeTrigEdgeSinTinyPos(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "sin", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeTrigEdgeSinPiQuarter(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "sin", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeTrigEdgeSinPiHalf(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "sin", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeTrigEdgeCosPosZero(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "cos", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeTrigEdgeCosNegZero(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "cos", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeTrigEdgeCosPosOne(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "cos", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeTrigEdgeCosNegOne(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "cos", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeTrigEdgeCosHalf(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "cos", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeTrigEdgeCosNegHalf(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "cos", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeTrigEdgeCosTwo(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "cos", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeTrigEdgeCosSmallSubnormal(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "cos", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeTrigEdgeCosLargeFinite(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "cos", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeTrigEdgeCosTinyPos(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "cos", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeTrigEdgeCosPiQuarter(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "cos", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeTrigEdgeCosPiHalf(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "cos", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeTrigEdgeTanPosZero(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "tan", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeTrigEdgeTanNegZero(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "tan", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeTrigEdgeTanPosOne(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "tan", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeTrigEdgeTanNegOne(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "tan", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeTrigEdgeTanHalf(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "tan", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeTrigEdgeTanNegHalf(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "tan", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeTrigEdgeTanTwo(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "tan", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeTrigEdgeTanSmallSubnormal(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "tan", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeTrigEdgeTanLargeFinite(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "tan", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeTrigEdgeTanTinyPos(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "tan", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeTrigEdgeTanPiQuarter(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "tan", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeTrigEdgeTanPiHalf(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "tan", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeTrigEdgeAsinPosZero(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "asin", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeTrigEdgeAsinNegZero(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "asin", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeTrigEdgeAsinPosOne(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "asin", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeTrigEdgeAsinNegOne(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "asin", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeTrigEdgeAsinHalf(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "asin", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeTrigEdgeAsinNegHalf(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "asin", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeTrigEdgeAsinTwo(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "asin", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeTrigEdgeAsinSmallSubnormal(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "asin", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeTrigEdgeAsinLargeFinite(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "asin", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeTrigEdgeAsinTinyPos(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "asin", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeTrigEdgeAsinPiQuarter(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "asin", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeTrigEdgeAsinPiHalf(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "asin", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeTrigEdgeAcosPosZero(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "acos", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeTrigEdgeAcosNegZero(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "acos", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeTrigEdgeAcosPosOne(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "acos", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeTrigEdgeAcosNegOne(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "acos", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeTrigEdgeAcosHalf(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "acos", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeTrigEdgeAcosNegHalf(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "acos", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeTrigEdgeAcosTwo(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "acos", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeTrigEdgeAcosSmallSubnormal(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "acos", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeTrigEdgeAcosLargeFinite(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "acos", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeTrigEdgeAcosTinyPos(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "acos", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeTrigEdgeAcosPiQuarter(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "acos", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeTrigEdgeAcosPiHalf(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "acos", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeTrigEdgeAtanPosZero(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "atan", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeTrigEdgeAtanNegZero(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "atan", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeTrigEdgeAtanPosOne(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "atan", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeTrigEdgeAtanNegOne(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "atan", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeTrigEdgeAtanHalf(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "atan", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeTrigEdgeAtanNegHalf(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "atan", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeTrigEdgeAtanTwo(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "atan", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeTrigEdgeAtanSmallSubnormal(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "atan", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeTrigEdgeAtanLargeFinite(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "atan", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeTrigEdgeAtanTinyPos(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "atan", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeTrigEdgeAtanPiQuarter(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "atan", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeTrigEdgeAtanPiHalf(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "atan", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeTrigEdgeAtan2PosZero(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "atan2", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeTrigEdgeAtan2NegZero(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "atan2", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeTrigEdgeAtan2PosOne(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "atan2", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeTrigEdgeAtan2NegOne(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "atan2", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeTrigEdgeAtan2Half(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "atan2", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeTrigEdgeAtan2NegHalf(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "atan2", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeTrigEdgeAtan2Two(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "atan2", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeTrigEdgeAtan2SmallSubnormal(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "atan2", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeTrigEdgeAtan2LargeFinite(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "atan2", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeTrigEdgeAtan2TinyPos(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "atan2", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeTrigEdgeAtan2PiQuarter(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "atan2", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeTrigEdgeAtan2PiHalf(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "atan2", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeTrigEdgeSinhPosZero(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "sinh", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeTrigEdgeSinhNegZero(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "sinh", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeTrigEdgeSinhPosOne(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "sinh", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeTrigEdgeSinhNegOne(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "sinh", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeTrigEdgeSinhHalf(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "sinh", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeTrigEdgeSinhNegHalf(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "sinh", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeTrigEdgeSinhTwo(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "sinh", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeTrigEdgeSinhSmallSubnormal(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "sinh", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeTrigEdgeSinhLargeFinite(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "sinh", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeTrigEdgeSinhTinyPos(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "sinh", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeTrigEdgeSinhPiQuarter(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "sinh", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeTrigEdgeSinhPiHalf(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "sinh", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeTrigEdgeCoshPosZero(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "cosh", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeTrigEdgeCoshNegZero(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "cosh", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeTrigEdgeCoshPosOne(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "cosh", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeTrigEdgeCoshNegOne(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "cosh", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeTrigEdgeCoshHalf(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "cosh", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeTrigEdgeCoshNegHalf(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "cosh", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeTrigEdgeCoshTwo(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "cosh", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeTrigEdgeCoshSmallSubnormal(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "cosh", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeTrigEdgeCoshLargeFinite(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "cosh", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeTrigEdgeCoshTinyPos(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "cosh", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeTrigEdgeCoshPiQuarter(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "cosh", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeTrigEdgeCoshPiHalf(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "cosh", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeTrigEdgeTanhPosZero(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "tanh", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeTrigEdgeTanhNegZero(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "tanh", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeTrigEdgeTanhPosOne(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "tanh", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeTrigEdgeTanhNegOne(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "tanh", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeTrigEdgeTanhHalf(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "tanh", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeTrigEdgeTanhNegHalf(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "tanh", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeTrigEdgeTanhTwo(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "tanh", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeTrigEdgeTanhSmallSubnormal(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "tanh", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeTrigEdgeTanhLargeFinite(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "tanh", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeTrigEdgeTanhTinyPos(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "tanh", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeTrigEdgeTanhPiQuarter(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "tanh", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeTrigEdgeTanhPiHalf(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "tanh", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeTrigEdgeAsinhPosZero(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "asinh", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeTrigEdgeAsinhNegZero(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "asinh", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeTrigEdgeAsinhPosOne(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "asinh", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeTrigEdgeAsinhNegOne(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "asinh", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeTrigEdgeAsinhHalf(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "asinh", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeTrigEdgeAsinhNegHalf(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "asinh", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeTrigEdgeAsinhTwo(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "asinh", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeTrigEdgeAsinhSmallSubnormal(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "asinh", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeTrigEdgeAsinhLargeFinite(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "asinh", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeTrigEdgeAsinhTinyPos(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "asinh", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeTrigEdgeAsinhPiQuarter(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "asinh", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeTrigEdgeAsinhPiHalf(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "asinh", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeTrigEdgeAcoshPosZero(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "acosh", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeTrigEdgeAcoshNegZero(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "acosh", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeTrigEdgeAcoshPosOne(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "acosh", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeTrigEdgeAcoshNegOne(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "acosh", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeTrigEdgeAcoshHalf(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "acosh", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeTrigEdgeAcoshNegHalf(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "acosh", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeTrigEdgeAcoshTwo(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "acosh", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeTrigEdgeAcoshSmallSubnormal(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "acosh", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeTrigEdgeAcoshLargeFinite(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "acosh", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeTrigEdgeAcoshTinyPos(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "acosh", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeTrigEdgeAcoshPiQuarter(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "acosh", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeTrigEdgeAcoshPiHalf(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "acosh", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeTrigEdgeAtanhPosZero(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "atanh", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeTrigEdgeAtanhNegZero(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "atanh", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeTrigEdgeAtanhPosOne(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "atanh", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeTrigEdgeAtanhNegOne(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "atanh", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeTrigEdgeAtanhHalf(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "atanh", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeTrigEdgeAtanhNegHalf(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "atanh", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeTrigEdgeAtanhTwo(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "atanh", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeTrigEdgeAtanhSmallSubnormal(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "atanh", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeTrigEdgeAtanhLargeFinite(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "atanh", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeTrigEdgeAtanhTinyPos(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "atanh", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeTrigEdgeAtanhPiQuarter(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "atanh", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeTrigEdgeAtanhPiHalf(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "atanh", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeTrigEdgeSincosPosZero(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "sincos", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeTrigEdgeSincosNegZero(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "sincos", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeTrigEdgeSincosPosOne(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "sincos", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeTrigEdgeSincosNegOne(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "sincos", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeTrigEdgeSincosHalf(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "sincos", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeTrigEdgeSincosNegHalf(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "sincos", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeTrigEdgeSincosTwo(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "sincos", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeTrigEdgeSincosSmallSubnormal(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "sincos", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeTrigEdgeSincosLargeFinite(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "sincos", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeTrigEdgeSincosTinyPos(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "sincos", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeTrigEdgeSincosPiQuarter(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "sincos", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeTrigEdgeSincosPiHalf(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "sincos", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeTrigEdgeSinpiPosZero(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "sinpi", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeTrigEdgeSinpiNegZero(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "sinpi", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeTrigEdgeSinpiPosOne(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "sinpi", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeTrigEdgeSinpiNegOne(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "sinpi", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeTrigEdgeSinpiHalf(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "sinpi", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeTrigEdgeSinpiNegHalf(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "sinpi", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeTrigEdgeSinpiTwo(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "sinpi", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeTrigEdgeSinpiSmallSubnormal(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "sinpi", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeTrigEdgeSinpiLargeFinite(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "sinpi", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeTrigEdgeSinpiTinyPos(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "sinpi", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeTrigEdgeSinpiPiQuarter(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "sinpi", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeTrigEdgeSinpiPiHalf(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "sinpi", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeTrigEdgeCospiPosZero(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "cospi", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeTrigEdgeCospiNegZero(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "cospi", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeTrigEdgeCospiPosOne(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "cospi", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeTrigEdgeCospiNegOne(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "cospi", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeTrigEdgeCospiHalf(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "cospi", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeTrigEdgeCospiNegHalf(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "cospi", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeTrigEdgeCospiTwo(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "cospi", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeTrigEdgeCospiSmallSubnormal(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "cospi", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeTrigEdgeCospiLargeFinite(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "cospi", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeTrigEdgeCospiTinyPos(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "cospi", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeTrigEdgeCospiPiQuarter(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "cospi", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeTrigEdgeCospiPiHalf(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "cospi", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeTrigEdgeTanpiPosZero(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "tanpi", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeTrigEdgeTanpiNegZero(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "tanpi", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeTrigEdgeTanpiPosOne(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "tanpi", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeTrigEdgeTanpiNegOne(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "tanpi", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeTrigEdgeTanpiHalf(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "tanpi", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeTrigEdgeTanpiNegHalf(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "tanpi", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeTrigEdgeTanpiTwo(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "tanpi", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeTrigEdgeTanpiSmallSubnormal(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "tanpi", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeTrigEdgeTanpiLargeFinite(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "tanpi", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeTrigEdgeTanpiTinyPos(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "tanpi", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeTrigEdgeTanpiPiQuarter(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "tanpi", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeTrigEdgeTanpiPiHalf(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "tanpi", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeTrigEdgeRemPio2PosZero(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "rem_pio2", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeTrigEdgeRemPio2NegZero(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "rem_pio2", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeTrigEdgeRemPio2PosOne(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "rem_pio2", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeTrigEdgeRemPio2NegOne(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "rem_pio2", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeTrigEdgeRemPio2Half(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "rem_pio2", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeTrigEdgeRemPio2NegHalf(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "rem_pio2", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeTrigEdgeRemPio2Two(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "rem_pio2", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeTrigEdgeRemPio2SmallSubnormal(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "rem_pio2", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeTrigEdgeRemPio2LargeFinite(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "rem_pio2", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeTrigEdgeRemPio2TinyPos(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "rem_pio2", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeTrigEdgeRemPio2PiQuarter(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "rem_pio2", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeTrigEdgeRemPio2PiHalf(): TrigEdgeCase {
    return TrigEdgeCase { fn_name: "rem_pio2", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeCountTrigEdge(): usize {
    return 216;
}
