// packages/compiler-builtins/src/ieee_edge_softfloat.cp — IEEE-754 Edge-Case & Special-Value Rules (SoftFloatEdge)

const std = @import("std");

pub struct SoftFloatEdgeCase {
    pub fn_name: []const u8;
    pub case_name: []const u8;
    pub input_a: f64;
    pub input_b: f64;
    pub finite_expected: bool;
}

pub fn edgeSoftFloatEdgeAddsf3PosZero(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "addsf3", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeAddsf3NegZero(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "addsf3", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeAddsf3PosOne(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "addsf3", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeAddsf3NegOne(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "addsf3", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeAddsf3Half(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "addsf3", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeSoftFloatEdgeAddsf3NegHalf(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "addsf3", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeSoftFloatEdgeAddsf3Two(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "addsf3", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeAddsf3SmallSubnormal(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "addsf3", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeSoftFloatEdgeAddsf3LargeFinite(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "addsf3", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeSoftFloatEdgeAddsf3TinyPos(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "addsf3", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeSoftFloatEdgeAddsf3PiQuarter(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "addsf3", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeSoftFloatEdgeAddsf3PiHalf(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "addsf3", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeSoftFloatEdgeAdddf3PosZero(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "adddf3", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeAdddf3NegZero(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "adddf3", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeAdddf3PosOne(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "adddf3", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeAdddf3NegOne(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "adddf3", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeAdddf3Half(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "adddf3", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeSoftFloatEdgeAdddf3NegHalf(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "adddf3", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeSoftFloatEdgeAdddf3Two(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "adddf3", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeAdddf3SmallSubnormal(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "adddf3", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeSoftFloatEdgeAdddf3LargeFinite(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "adddf3", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeSoftFloatEdgeAdddf3TinyPos(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "adddf3", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeSoftFloatEdgeAdddf3PiQuarter(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "adddf3", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeSoftFloatEdgeAdddf3PiHalf(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "adddf3", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeSoftFloatEdgeAddtf3PosZero(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "addtf3", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeAddtf3NegZero(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "addtf3", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeAddtf3PosOne(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "addtf3", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeAddtf3NegOne(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "addtf3", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeAddtf3Half(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "addtf3", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeSoftFloatEdgeAddtf3NegHalf(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "addtf3", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeSoftFloatEdgeAddtf3Two(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "addtf3", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeAddtf3SmallSubnormal(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "addtf3", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeSoftFloatEdgeAddtf3LargeFinite(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "addtf3", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeSoftFloatEdgeAddtf3TinyPos(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "addtf3", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeSoftFloatEdgeAddtf3PiQuarter(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "addtf3", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeSoftFloatEdgeAddtf3PiHalf(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "addtf3", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeSoftFloatEdgeSubsf3PosZero(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "subsf3", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeSubsf3NegZero(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "subsf3", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeSubsf3PosOne(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "subsf3", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeSubsf3NegOne(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "subsf3", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeSubsf3Half(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "subsf3", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeSoftFloatEdgeSubsf3NegHalf(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "subsf3", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeSoftFloatEdgeSubsf3Two(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "subsf3", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeSubsf3SmallSubnormal(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "subsf3", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeSoftFloatEdgeSubsf3LargeFinite(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "subsf3", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeSoftFloatEdgeSubsf3TinyPos(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "subsf3", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeSoftFloatEdgeSubsf3PiQuarter(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "subsf3", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeSoftFloatEdgeSubsf3PiHalf(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "subsf3", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeSoftFloatEdgeSubdf3PosZero(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "subdf3", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeSubdf3NegZero(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "subdf3", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeSubdf3PosOne(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "subdf3", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeSubdf3NegOne(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "subdf3", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeSubdf3Half(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "subdf3", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeSoftFloatEdgeSubdf3NegHalf(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "subdf3", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeSoftFloatEdgeSubdf3Two(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "subdf3", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeSubdf3SmallSubnormal(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "subdf3", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeSoftFloatEdgeSubdf3LargeFinite(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "subdf3", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeSoftFloatEdgeSubdf3TinyPos(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "subdf3", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeSoftFloatEdgeSubdf3PiQuarter(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "subdf3", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeSoftFloatEdgeSubdf3PiHalf(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "subdf3", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeSoftFloatEdgeSubtf3PosZero(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "subtf3", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeSubtf3NegZero(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "subtf3", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeSubtf3PosOne(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "subtf3", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeSubtf3NegOne(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "subtf3", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeSubtf3Half(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "subtf3", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeSoftFloatEdgeSubtf3NegHalf(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "subtf3", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeSoftFloatEdgeSubtf3Two(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "subtf3", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeSubtf3SmallSubnormal(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "subtf3", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeSoftFloatEdgeSubtf3LargeFinite(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "subtf3", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeSoftFloatEdgeSubtf3TinyPos(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "subtf3", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeSoftFloatEdgeSubtf3PiQuarter(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "subtf3", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeSoftFloatEdgeSubtf3PiHalf(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "subtf3", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeSoftFloatEdgeMulsf3PosZero(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "mulsf3", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeMulsf3NegZero(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "mulsf3", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeMulsf3PosOne(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "mulsf3", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeMulsf3NegOne(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "mulsf3", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeMulsf3Half(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "mulsf3", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeSoftFloatEdgeMulsf3NegHalf(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "mulsf3", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeSoftFloatEdgeMulsf3Two(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "mulsf3", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeMulsf3SmallSubnormal(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "mulsf3", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeSoftFloatEdgeMulsf3LargeFinite(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "mulsf3", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeSoftFloatEdgeMulsf3TinyPos(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "mulsf3", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeSoftFloatEdgeMulsf3PiQuarter(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "mulsf3", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeSoftFloatEdgeMulsf3PiHalf(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "mulsf3", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeSoftFloatEdgeMuldf3PosZero(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "muldf3", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeMuldf3NegZero(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "muldf3", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeMuldf3PosOne(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "muldf3", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeMuldf3NegOne(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "muldf3", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeMuldf3Half(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "muldf3", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeSoftFloatEdgeMuldf3NegHalf(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "muldf3", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeSoftFloatEdgeMuldf3Two(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "muldf3", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeMuldf3SmallSubnormal(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "muldf3", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeSoftFloatEdgeMuldf3LargeFinite(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "muldf3", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeSoftFloatEdgeMuldf3TinyPos(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "muldf3", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeSoftFloatEdgeMuldf3PiQuarter(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "muldf3", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeSoftFloatEdgeMuldf3PiHalf(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "muldf3", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeSoftFloatEdgeMultf3PosZero(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "multf3", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeMultf3NegZero(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "multf3", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeMultf3PosOne(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "multf3", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeMultf3NegOne(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "multf3", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeMultf3Half(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "multf3", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeSoftFloatEdgeMultf3NegHalf(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "multf3", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeSoftFloatEdgeMultf3Two(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "multf3", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeMultf3SmallSubnormal(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "multf3", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeSoftFloatEdgeMultf3LargeFinite(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "multf3", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeSoftFloatEdgeMultf3TinyPos(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "multf3", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeSoftFloatEdgeMultf3PiQuarter(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "multf3", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeSoftFloatEdgeMultf3PiHalf(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "multf3", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeSoftFloatEdgeDivsf3PosZero(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "divsf3", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeDivsf3NegZero(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "divsf3", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeDivsf3PosOne(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "divsf3", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeDivsf3NegOne(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "divsf3", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeDivsf3Half(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "divsf3", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeSoftFloatEdgeDivsf3NegHalf(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "divsf3", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeSoftFloatEdgeDivsf3Two(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "divsf3", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeDivsf3SmallSubnormal(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "divsf3", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeSoftFloatEdgeDivsf3LargeFinite(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "divsf3", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeSoftFloatEdgeDivsf3TinyPos(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "divsf3", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeSoftFloatEdgeDivsf3PiQuarter(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "divsf3", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeSoftFloatEdgeDivsf3PiHalf(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "divsf3", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeSoftFloatEdgeDivdf3PosZero(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "divdf3", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeDivdf3NegZero(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "divdf3", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeDivdf3PosOne(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "divdf3", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeDivdf3NegOne(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "divdf3", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeDivdf3Half(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "divdf3", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeSoftFloatEdgeDivdf3NegHalf(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "divdf3", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeSoftFloatEdgeDivdf3Two(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "divdf3", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeDivdf3SmallSubnormal(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "divdf3", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeSoftFloatEdgeDivdf3LargeFinite(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "divdf3", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeSoftFloatEdgeDivdf3TinyPos(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "divdf3", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeSoftFloatEdgeDivdf3PiQuarter(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "divdf3", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeSoftFloatEdgeDivdf3PiHalf(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "divdf3", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeSoftFloatEdgeDivtf3PosZero(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "divtf3", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeDivtf3NegZero(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "divtf3", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeDivtf3PosOne(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "divtf3", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeDivtf3NegOne(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "divtf3", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeDivtf3Half(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "divtf3", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeSoftFloatEdgeDivtf3NegHalf(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "divtf3", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeSoftFloatEdgeDivtf3Two(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "divtf3", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeDivtf3SmallSubnormal(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "divtf3", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeSoftFloatEdgeDivtf3LargeFinite(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "divtf3", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeSoftFloatEdgeDivtf3TinyPos(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "divtf3", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeSoftFloatEdgeDivtf3PiQuarter(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "divtf3", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeSoftFloatEdgeDivtf3PiHalf(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "divtf3", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeSoftFloatEdgeExtendsfdf2PosZero(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "extendsfdf2", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeExtendsfdf2NegZero(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "extendsfdf2", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeExtendsfdf2PosOne(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "extendsfdf2", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeExtendsfdf2NegOne(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "extendsfdf2", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeExtendsfdf2Half(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "extendsfdf2", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeSoftFloatEdgeExtendsfdf2NegHalf(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "extendsfdf2", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeSoftFloatEdgeExtendsfdf2Two(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "extendsfdf2", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeExtendsfdf2SmallSubnormal(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "extendsfdf2", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeSoftFloatEdgeExtendsfdf2LargeFinite(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "extendsfdf2", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeSoftFloatEdgeExtendsfdf2TinyPos(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "extendsfdf2", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeSoftFloatEdgeExtendsfdf2PiQuarter(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "extendsfdf2", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeSoftFloatEdgeExtendsfdf2PiHalf(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "extendsfdf2", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeSoftFloatEdgeTruncdfsf2PosZero(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "truncdfsf2", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeTruncdfsf2NegZero(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "truncdfsf2", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeTruncdfsf2PosOne(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "truncdfsf2", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeTruncdfsf2NegOne(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "truncdfsf2", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeTruncdfsf2Half(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "truncdfsf2", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeSoftFloatEdgeTruncdfsf2NegHalf(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "truncdfsf2", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeSoftFloatEdgeTruncdfsf2Two(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "truncdfsf2", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeTruncdfsf2SmallSubnormal(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "truncdfsf2", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeSoftFloatEdgeTruncdfsf2LargeFinite(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "truncdfsf2", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeSoftFloatEdgeTruncdfsf2TinyPos(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "truncdfsf2", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeSoftFloatEdgeTruncdfsf2PiQuarter(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "truncdfsf2", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeSoftFloatEdgeTruncdfsf2PiHalf(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "truncdfsf2", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeSoftFloatEdgeExtendhfsf2PosZero(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "extendhfsf2", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeExtendhfsf2NegZero(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "extendhfsf2", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeExtendhfsf2PosOne(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "extendhfsf2", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeExtendhfsf2NegOne(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "extendhfsf2", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeExtendhfsf2Half(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "extendhfsf2", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeSoftFloatEdgeExtendhfsf2NegHalf(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "extendhfsf2", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeSoftFloatEdgeExtendhfsf2Two(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "extendhfsf2", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeExtendhfsf2SmallSubnormal(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "extendhfsf2", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeSoftFloatEdgeExtendhfsf2LargeFinite(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "extendhfsf2", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeSoftFloatEdgeExtendhfsf2TinyPos(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "extendhfsf2", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeSoftFloatEdgeExtendhfsf2PiQuarter(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "extendhfsf2", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeSoftFloatEdgeExtendhfsf2PiHalf(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "extendhfsf2", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeSoftFloatEdgeTruncsfhf2PosZero(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "truncsfhf2", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeTruncsfhf2NegZero(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "truncsfhf2", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeTruncsfhf2PosOne(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "truncsfhf2", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeTruncsfhf2NegOne(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "truncsfhf2", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeTruncsfhf2Half(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "truncsfhf2", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeSoftFloatEdgeTruncsfhf2NegHalf(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "truncsfhf2", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeSoftFloatEdgeTruncsfhf2Two(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "truncsfhf2", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgeTruncsfhf2SmallSubnormal(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "truncsfhf2", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeSoftFloatEdgeTruncsfhf2LargeFinite(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "truncsfhf2", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeSoftFloatEdgeTruncsfhf2TinyPos(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "truncsfhf2", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeSoftFloatEdgeTruncsfhf2PiQuarter(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "truncsfhf2", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeSoftFloatEdgeTruncsfhf2PiHalf(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "truncsfhf2", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeSoftFloatEdgePowisf2PosZero(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "powisf2", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgePowisf2NegZero(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "powisf2", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgePowisf2PosOne(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "powisf2", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgePowisf2NegOne(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "powisf2", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgePowisf2Half(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "powisf2", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeSoftFloatEdgePowisf2NegHalf(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "powisf2", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeSoftFloatEdgePowisf2Two(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "powisf2", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgePowisf2SmallSubnormal(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "powisf2", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeSoftFloatEdgePowisf2LargeFinite(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "powisf2", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeSoftFloatEdgePowisf2TinyPos(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "powisf2", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeSoftFloatEdgePowisf2PiQuarter(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "powisf2", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeSoftFloatEdgePowisf2PiHalf(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "powisf2", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeSoftFloatEdgePowidf2PosZero(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "powidf2", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgePowidf2NegZero(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "powidf2", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgePowidf2PosOne(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "powidf2", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgePowidf2NegOne(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "powidf2", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgePowidf2Half(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "powidf2", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeSoftFloatEdgePowidf2NegHalf(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "powidf2", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeSoftFloatEdgePowidf2Two(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "powidf2", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeSoftFloatEdgePowidf2SmallSubnormal(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "powidf2", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeSoftFloatEdgePowidf2LargeFinite(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "powidf2", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeSoftFloatEdgePowidf2TinyPos(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "powidf2", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeSoftFloatEdgePowidf2PiQuarter(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "powidf2", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeSoftFloatEdgePowidf2PiHalf(): SoftFloatEdgeCase {
    return SoftFloatEdgeCase { fn_name: "powidf2", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeCountSoftFloatEdge(): usize {
    return 216;
}
