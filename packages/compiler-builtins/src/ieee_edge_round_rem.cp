// packages/compiler-builtins/src/ieee_edge_round_rem.cp — IEEE-754 Edge-Case & Special-Value Rules (RoundRemEdge)

const std = @import("std");

pub struct RoundRemEdgeCase {
    pub fn_name: []const u8;
    pub case_name: []const u8;
    pub input_a: f64;
    pub input_b: f64;
    pub finite_expected: bool;
}

pub fn edgeRoundRemEdgeFabsPosZero(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fabs", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeFabsNegZero(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fabs", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeFabsPosOne(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fabs", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeFabsNegOne(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fabs", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeFabsHalf(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fabs", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeRoundRemEdgeFabsNegHalf(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fabs", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeRoundRemEdgeFabsTwo(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fabs", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeFabsSmallSubnormal(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fabs", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeRoundRemEdgeFabsLargeFinite(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fabs", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeRoundRemEdgeFabsTinyPos(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fabs", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeRoundRemEdgeFabsPiQuarter(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fabs", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeRoundRemEdgeFabsPiHalf(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fabs", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeRoundRemEdgeFloorPosZero(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "floor", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeFloorNegZero(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "floor", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeFloorPosOne(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "floor", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeFloorNegOne(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "floor", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeFloorHalf(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "floor", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeRoundRemEdgeFloorNegHalf(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "floor", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeRoundRemEdgeFloorTwo(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "floor", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeFloorSmallSubnormal(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "floor", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeRoundRemEdgeFloorLargeFinite(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "floor", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeRoundRemEdgeFloorTinyPos(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "floor", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeRoundRemEdgeFloorPiQuarter(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "floor", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeRoundRemEdgeFloorPiHalf(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "floor", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeRoundRemEdgeCeilPosZero(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "ceil", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeCeilNegZero(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "ceil", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeCeilPosOne(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "ceil", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeCeilNegOne(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "ceil", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeCeilHalf(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "ceil", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeRoundRemEdgeCeilNegHalf(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "ceil", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeRoundRemEdgeCeilTwo(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "ceil", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeCeilSmallSubnormal(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "ceil", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeRoundRemEdgeCeilLargeFinite(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "ceil", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeRoundRemEdgeCeilTinyPos(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "ceil", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeRoundRemEdgeCeilPiQuarter(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "ceil", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeRoundRemEdgeCeilPiHalf(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "ceil", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeRoundRemEdgeTruncPosZero(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "trunc", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeTruncNegZero(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "trunc", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeTruncPosOne(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "trunc", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeTruncNegOne(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "trunc", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeTruncHalf(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "trunc", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeRoundRemEdgeTruncNegHalf(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "trunc", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeRoundRemEdgeTruncTwo(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "trunc", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeTruncSmallSubnormal(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "trunc", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeRoundRemEdgeTruncLargeFinite(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "trunc", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeRoundRemEdgeTruncTinyPos(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "trunc", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeRoundRemEdgeTruncPiQuarter(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "trunc", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeRoundRemEdgeTruncPiHalf(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "trunc", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeRoundRemEdgeRoundPosZero(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "round", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeRoundNegZero(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "round", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeRoundPosOne(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "round", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeRoundNegOne(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "round", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeRoundHalf(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "round", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeRoundRemEdgeRoundNegHalf(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "round", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeRoundRemEdgeRoundTwo(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "round", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeRoundSmallSubnormal(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "round", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeRoundRemEdgeRoundLargeFinite(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "round", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeRoundRemEdgeRoundTinyPos(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "round", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeRoundRemEdgeRoundPiQuarter(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "round", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeRoundRemEdgeRoundPiHalf(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "round", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeRoundRemEdgeRoundevenPosZero(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "roundeven", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeRoundevenNegZero(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "roundeven", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeRoundevenPosOne(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "roundeven", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeRoundevenNegOne(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "roundeven", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeRoundevenHalf(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "roundeven", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeRoundRemEdgeRoundevenNegHalf(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "roundeven", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeRoundRemEdgeRoundevenTwo(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "roundeven", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeRoundevenSmallSubnormal(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "roundeven", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeRoundRemEdgeRoundevenLargeFinite(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "roundeven", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeRoundRemEdgeRoundevenTinyPos(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "roundeven", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeRoundRemEdgeRoundevenPiQuarter(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "roundeven", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeRoundRemEdgeRoundevenPiHalf(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "roundeven", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeRoundRemEdgeRintPosZero(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "rint", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeRintNegZero(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "rint", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeRintPosOne(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "rint", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeRintNegOne(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "rint", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeRintHalf(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "rint", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeRoundRemEdgeRintNegHalf(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "rint", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeRoundRemEdgeRintTwo(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "rint", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeRintSmallSubnormal(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "rint", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeRoundRemEdgeRintLargeFinite(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "rint", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeRoundRemEdgeRintTinyPos(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "rint", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeRoundRemEdgeRintPiQuarter(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "rint", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeRoundRemEdgeRintPiHalf(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "rint", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeRoundRemEdgeFmodPosZero(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fmod", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeFmodNegZero(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fmod", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeFmodPosOne(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fmod", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeFmodNegOne(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fmod", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeFmodHalf(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fmod", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeRoundRemEdgeFmodNegHalf(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fmod", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeRoundRemEdgeFmodTwo(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fmod", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeFmodSmallSubnormal(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fmod", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeRoundRemEdgeFmodLargeFinite(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fmod", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeRoundRemEdgeFmodTinyPos(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fmod", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeRoundRemEdgeFmodPiQuarter(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fmod", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeRoundRemEdgeFmodPiHalf(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fmod", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeRoundRemEdgeRemainderPosZero(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "remainder", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeRemainderNegZero(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "remainder", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeRemainderPosOne(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "remainder", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeRemainderNegOne(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "remainder", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeRemainderHalf(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "remainder", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeRoundRemEdgeRemainderNegHalf(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "remainder", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeRoundRemEdgeRemainderTwo(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "remainder", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeRemainderSmallSubnormal(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "remainder", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeRoundRemEdgeRemainderLargeFinite(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "remainder", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeRoundRemEdgeRemainderTinyPos(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "remainder", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeRoundRemEdgeRemainderPiQuarter(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "remainder", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeRoundRemEdgeRemainderPiHalf(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "remainder", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeRoundRemEdgeRemquoPosZero(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "remquo", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeRemquoNegZero(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "remquo", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeRemquoPosOne(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "remquo", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeRemquoNegOne(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "remquo", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeRemquoHalf(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "remquo", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeRoundRemEdgeRemquoNegHalf(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "remquo", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeRoundRemEdgeRemquoTwo(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "remquo", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeRemquoSmallSubnormal(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "remquo", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeRoundRemEdgeRemquoLargeFinite(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "remquo", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeRoundRemEdgeRemquoTinyPos(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "remquo", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeRoundRemEdgeRemquoPiQuarter(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "remquo", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeRoundRemEdgeRemquoPiHalf(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "remquo", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeRoundRemEdgeCopysignPosZero(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "copysign", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeCopysignNegZero(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "copysign", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeCopysignPosOne(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "copysign", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeCopysignNegOne(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "copysign", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeCopysignHalf(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "copysign", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeRoundRemEdgeCopysignNegHalf(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "copysign", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeRoundRemEdgeCopysignTwo(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "copysign", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeCopysignSmallSubnormal(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "copysign", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeRoundRemEdgeCopysignLargeFinite(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "copysign", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeRoundRemEdgeCopysignTinyPos(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "copysign", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeRoundRemEdgeCopysignPiQuarter(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "copysign", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeRoundRemEdgeCopysignPiHalf(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "copysign", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeRoundRemEdgeFdimPosZero(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fdim", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeFdimNegZero(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fdim", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeFdimPosOne(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fdim", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeFdimNegOne(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fdim", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeFdimHalf(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fdim", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeRoundRemEdgeFdimNegHalf(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fdim", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeRoundRemEdgeFdimTwo(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fdim", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeFdimSmallSubnormal(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fdim", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeRoundRemEdgeFdimLargeFinite(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fdim", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeRoundRemEdgeFdimTinyPos(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fdim", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeRoundRemEdgeFdimPiQuarter(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fdim", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeRoundRemEdgeFdimPiHalf(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fdim", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeRoundRemEdgeFmaxPosZero(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fmax", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeFmaxNegZero(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fmax", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeFmaxPosOne(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fmax", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeFmaxNegOne(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fmax", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeFmaxHalf(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fmax", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeRoundRemEdgeFmaxNegHalf(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fmax", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeRoundRemEdgeFmaxTwo(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fmax", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeFmaxSmallSubnormal(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fmax", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeRoundRemEdgeFmaxLargeFinite(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fmax", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeRoundRemEdgeFmaxTinyPos(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fmax", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeRoundRemEdgeFmaxPiQuarter(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fmax", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeRoundRemEdgeFmaxPiHalf(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fmax", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeRoundRemEdgeFminPosZero(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fmin", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeFminNegZero(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fmin", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeFminPosOne(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fmin", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeFminNegOne(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fmin", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeFminHalf(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fmin", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeRoundRemEdgeFminNegHalf(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fmin", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeRoundRemEdgeFminTwo(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fmin", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeFminSmallSubnormal(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fmin", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeRoundRemEdgeFminLargeFinite(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fmin", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeRoundRemEdgeFminTinyPos(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fmin", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeRoundRemEdgeFminPiQuarter(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fmin", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeRoundRemEdgeFminPiHalf(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fmin", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeRoundRemEdgeFmaximumPosZero(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fmaximum", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeFmaximumNegZero(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fmaximum", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeFmaximumPosOne(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fmaximum", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeFmaximumNegOne(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fmaximum", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeFmaximumHalf(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fmaximum", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeRoundRemEdgeFmaximumNegHalf(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fmaximum", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeRoundRemEdgeFmaximumTwo(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fmaximum", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeFmaximumSmallSubnormal(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fmaximum", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeRoundRemEdgeFmaximumLargeFinite(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fmaximum", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeRoundRemEdgeFmaximumTinyPos(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fmaximum", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeRoundRemEdgeFmaximumPiQuarter(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fmaximum", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeRoundRemEdgeFmaximumPiHalf(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fmaximum", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeRoundRemEdgeFminimumPosZero(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fminimum", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeFminimumNegZero(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fminimum", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeFminimumPosOne(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fminimum", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeFminimumNegOne(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fminimum", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeFminimumHalf(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fminimum", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeRoundRemEdgeFminimumNegHalf(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fminimum", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeRoundRemEdgeFminimumTwo(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fminimum", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeFminimumSmallSubnormal(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fminimum", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeRoundRemEdgeFminimumLargeFinite(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fminimum", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeRoundRemEdgeFminimumTinyPos(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fminimum", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeRoundRemEdgeFminimumPiQuarter(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fminimum", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeRoundRemEdgeFminimumPiHalf(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "fminimum", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeRoundRemEdgeNextafterPosZero(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "nextafter", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeNextafterNegZero(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "nextafter", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeNextafterPosOne(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "nextafter", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeNextafterNegOne(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "nextafter", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeNextafterHalf(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "nextafter", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeRoundRemEdgeNextafterNegHalf(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "nextafter", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeRoundRemEdgeNextafterTwo(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "nextafter", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeNextafterSmallSubnormal(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "nextafter", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeRoundRemEdgeNextafterLargeFinite(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "nextafter", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeRoundRemEdgeNextafterTinyPos(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "nextafter", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeRoundRemEdgeNextafterPiQuarter(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "nextafter", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeRoundRemEdgeNextafterPiHalf(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "nextafter", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeRoundRemEdgeNexttowardPosZero(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "nexttoward", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeNexttowardNegZero(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "nexttoward", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeNexttowardPosOne(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "nexttoward", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeNexttowardNegOne(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "nexttoward", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeNexttowardHalf(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "nexttoward", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeRoundRemEdgeNexttowardNegHalf(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "nexttoward", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeRoundRemEdgeNexttowardTwo(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "nexttoward", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeRoundRemEdgeNexttowardSmallSubnormal(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "nexttoward", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeRoundRemEdgeNexttowardLargeFinite(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "nexttoward", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeRoundRemEdgeNexttowardTinyPos(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "nexttoward", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeRoundRemEdgeNexttowardPiQuarter(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "nexttoward", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeRoundRemEdgeNexttowardPiHalf(): RoundRemEdgeCase {
    return RoundRemEdgeCase { fn_name: "nexttoward", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeCountRoundRemEdge(): usize {
    return 216;
}
