// packages/compiler-builtins/src/ieee_edge_int128.cp — IEEE-754 Edge-Case & Special-Value Rules (Int128Edge)

const std = @import("std");

pub struct Int128EdgeCase {
    pub fn_name: []const u8;
    pub case_name: []const u8;
    pub input_a: f64;
    pub input_b: f64;
    pub finite_expected: bool;
}

pub fn edgeInt128EdgeAshlti3PosZero(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "ashlti3", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeInt128EdgeAshlti3NegZero(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "ashlti3", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeInt128EdgeAshlti3PosOne(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "ashlti3", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeInt128EdgeAshlti3NegOne(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "ashlti3", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeInt128EdgeAshlti3Half(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "ashlti3", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeInt128EdgeAshlti3NegHalf(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "ashlti3", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeInt128EdgeAshlti3Two(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "ashlti3", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeInt128EdgeAshlti3SmallSubnormal(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "ashlti3", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeInt128EdgeAshlti3LargeFinite(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "ashlti3", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeInt128EdgeAshlti3TinyPos(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "ashlti3", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeInt128EdgeAshlti3PiQuarter(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "ashlti3", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeInt128EdgeAshlti3PiHalf(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "ashlti3", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeInt128EdgeAshrti3PosZero(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "ashrti3", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeInt128EdgeAshrti3NegZero(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "ashrti3", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeInt128EdgeAshrti3PosOne(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "ashrti3", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeInt128EdgeAshrti3NegOne(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "ashrti3", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeInt128EdgeAshrti3Half(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "ashrti3", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeInt128EdgeAshrti3NegHalf(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "ashrti3", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeInt128EdgeAshrti3Two(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "ashrti3", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeInt128EdgeAshrti3SmallSubnormal(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "ashrti3", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeInt128EdgeAshrti3LargeFinite(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "ashrti3", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeInt128EdgeAshrti3TinyPos(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "ashrti3", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeInt128EdgeAshrti3PiQuarter(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "ashrti3", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeInt128EdgeAshrti3PiHalf(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "ashrti3", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeInt128EdgeLshrti3PosZero(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "lshrti3", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeInt128EdgeLshrti3NegZero(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "lshrti3", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeInt128EdgeLshrti3PosOne(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "lshrti3", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeInt128EdgeLshrti3NegOne(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "lshrti3", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeInt128EdgeLshrti3Half(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "lshrti3", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeInt128EdgeLshrti3NegHalf(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "lshrti3", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeInt128EdgeLshrti3Two(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "lshrti3", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeInt128EdgeLshrti3SmallSubnormal(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "lshrti3", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeInt128EdgeLshrti3LargeFinite(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "lshrti3", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeInt128EdgeLshrti3TinyPos(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "lshrti3", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeInt128EdgeLshrti3PiQuarter(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "lshrti3", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeInt128EdgeLshrti3PiHalf(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "lshrti3", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeInt128EdgeMulti3PosZero(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "multi3", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeInt128EdgeMulti3NegZero(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "multi3", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeInt128EdgeMulti3PosOne(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "multi3", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeInt128EdgeMulti3NegOne(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "multi3", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeInt128EdgeMulti3Half(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "multi3", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeInt128EdgeMulti3NegHalf(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "multi3", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeInt128EdgeMulti3Two(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "multi3", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeInt128EdgeMulti3SmallSubnormal(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "multi3", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeInt128EdgeMulti3LargeFinite(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "multi3", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeInt128EdgeMulti3TinyPos(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "multi3", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeInt128EdgeMulti3PiQuarter(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "multi3", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeInt128EdgeMulti3PiHalf(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "multi3", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeInt128EdgeMuloti4PosZero(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "muloti4", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeInt128EdgeMuloti4NegZero(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "muloti4", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeInt128EdgeMuloti4PosOne(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "muloti4", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeInt128EdgeMuloti4NegOne(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "muloti4", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeInt128EdgeMuloti4Half(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "muloti4", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeInt128EdgeMuloti4NegHalf(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "muloti4", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeInt128EdgeMuloti4Two(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "muloti4", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeInt128EdgeMuloti4SmallSubnormal(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "muloti4", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeInt128EdgeMuloti4LargeFinite(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "muloti4", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeInt128EdgeMuloti4TinyPos(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "muloti4", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeInt128EdgeMuloti4PiQuarter(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "muloti4", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeInt128EdgeMuloti4PiHalf(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "muloti4", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeInt128EdgeUdivti3PosZero(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "udivti3", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeInt128EdgeUdivti3NegZero(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "udivti3", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeInt128EdgeUdivti3PosOne(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "udivti3", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeInt128EdgeUdivti3NegOne(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "udivti3", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeInt128EdgeUdivti3Half(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "udivti3", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeInt128EdgeUdivti3NegHalf(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "udivti3", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeInt128EdgeUdivti3Two(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "udivti3", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeInt128EdgeUdivti3SmallSubnormal(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "udivti3", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeInt128EdgeUdivti3LargeFinite(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "udivti3", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeInt128EdgeUdivti3TinyPos(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "udivti3", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeInt128EdgeUdivti3PiQuarter(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "udivti3", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeInt128EdgeUdivti3PiHalf(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "udivti3", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeInt128EdgeUmodti3PosZero(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "umodti3", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeInt128EdgeUmodti3NegZero(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "umodti3", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeInt128EdgeUmodti3PosOne(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "umodti3", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeInt128EdgeUmodti3NegOne(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "umodti3", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeInt128EdgeUmodti3Half(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "umodti3", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeInt128EdgeUmodti3NegHalf(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "umodti3", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeInt128EdgeUmodti3Two(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "umodti3", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeInt128EdgeUmodti3SmallSubnormal(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "umodti3", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeInt128EdgeUmodti3LargeFinite(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "umodti3", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeInt128EdgeUmodti3TinyPos(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "umodti3", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeInt128EdgeUmodti3PiQuarter(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "umodti3", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeInt128EdgeUmodti3PiHalf(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "umodti3", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeInt128EdgeDivti3PosZero(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "divti3", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeInt128EdgeDivti3NegZero(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "divti3", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeInt128EdgeDivti3PosOne(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "divti3", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeInt128EdgeDivti3NegOne(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "divti3", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeInt128EdgeDivti3Half(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "divti3", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeInt128EdgeDivti3NegHalf(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "divti3", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeInt128EdgeDivti3Two(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "divti3", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeInt128EdgeDivti3SmallSubnormal(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "divti3", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeInt128EdgeDivti3LargeFinite(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "divti3", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeInt128EdgeDivti3TinyPos(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "divti3", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeInt128EdgeDivti3PiQuarter(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "divti3", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeInt128EdgeDivti3PiHalf(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "divti3", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeInt128EdgeModti3PosZero(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "modti3", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeInt128EdgeModti3NegZero(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "modti3", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeInt128EdgeModti3PosOne(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "modti3", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeInt128EdgeModti3NegOne(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "modti3", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeInt128EdgeModti3Half(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "modti3", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeInt128EdgeModti3NegHalf(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "modti3", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeInt128EdgeModti3Two(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "modti3", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeInt128EdgeModti3SmallSubnormal(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "modti3", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeInt128EdgeModti3LargeFinite(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "modti3", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeInt128EdgeModti3TinyPos(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "modti3", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeInt128EdgeModti3PiQuarter(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "modti3", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeInt128EdgeModti3PiHalf(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "modti3", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeInt128EdgeUdivmodti4PosZero(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "udivmodti4", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeInt128EdgeUdivmodti4NegZero(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "udivmodti4", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeInt128EdgeUdivmodti4PosOne(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "udivmodti4", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeInt128EdgeUdivmodti4NegOne(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "udivmodti4", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeInt128EdgeUdivmodti4Half(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "udivmodti4", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeInt128EdgeUdivmodti4NegHalf(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "udivmodti4", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeInt128EdgeUdivmodti4Two(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "udivmodti4", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeInt128EdgeUdivmodti4SmallSubnormal(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "udivmodti4", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeInt128EdgeUdivmodti4LargeFinite(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "udivmodti4", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeInt128EdgeUdivmodti4TinyPos(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "udivmodti4", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeInt128EdgeUdivmodti4PiQuarter(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "udivmodti4", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeInt128EdgeUdivmodti4PiHalf(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "udivmodti4", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeInt128EdgeDivmodti4PosZero(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "divmodti4", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeInt128EdgeDivmodti4NegZero(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "divmodti4", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeInt128EdgeDivmodti4PosOne(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "divmodti4", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeInt128EdgeDivmodti4NegOne(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "divmodti4", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeInt128EdgeDivmodti4Half(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "divmodti4", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeInt128EdgeDivmodti4NegHalf(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "divmodti4", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeInt128EdgeDivmodti4Two(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "divmodti4", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeInt128EdgeDivmodti4SmallSubnormal(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "divmodti4", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeInt128EdgeDivmodti4LargeFinite(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "divmodti4", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeInt128EdgeDivmodti4TinyPos(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "divmodti4", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeInt128EdgeDivmodti4PiQuarter(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "divmodti4", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeInt128EdgeDivmodti4PiHalf(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "divmodti4", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeInt128EdgeClzti2PosZero(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "clzti2", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeInt128EdgeClzti2NegZero(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "clzti2", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeInt128EdgeClzti2PosOne(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "clzti2", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeInt128EdgeClzti2NegOne(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "clzti2", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeInt128EdgeClzti2Half(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "clzti2", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeInt128EdgeClzti2NegHalf(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "clzti2", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeInt128EdgeClzti2Two(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "clzti2", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeInt128EdgeClzti2SmallSubnormal(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "clzti2", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeInt128EdgeClzti2LargeFinite(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "clzti2", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeInt128EdgeClzti2TinyPos(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "clzti2", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeInt128EdgeClzti2PiQuarter(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "clzti2", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeInt128EdgeClzti2PiHalf(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "clzti2", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeInt128EdgeCtzti2PosZero(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "ctzti2", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeInt128EdgeCtzti2NegZero(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "ctzti2", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeInt128EdgeCtzti2PosOne(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "ctzti2", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeInt128EdgeCtzti2NegOne(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "ctzti2", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeInt128EdgeCtzti2Half(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "ctzti2", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeInt128EdgeCtzti2NegHalf(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "ctzti2", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeInt128EdgeCtzti2Two(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "ctzti2", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeInt128EdgeCtzti2SmallSubnormal(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "ctzti2", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeInt128EdgeCtzti2LargeFinite(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "ctzti2", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeInt128EdgeCtzti2TinyPos(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "ctzti2", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeInt128EdgeCtzti2PiQuarter(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "ctzti2", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeInt128EdgeCtzti2PiHalf(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "ctzti2", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeInt128EdgePopcountti2PosZero(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "popcountti2", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeInt128EdgePopcountti2NegZero(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "popcountti2", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeInt128EdgePopcountti2PosOne(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "popcountti2", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeInt128EdgePopcountti2NegOne(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "popcountti2", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeInt128EdgePopcountti2Half(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "popcountti2", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeInt128EdgePopcountti2NegHalf(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "popcountti2", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeInt128EdgePopcountti2Two(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "popcountti2", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeInt128EdgePopcountti2SmallSubnormal(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "popcountti2", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeInt128EdgePopcountti2LargeFinite(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "popcountti2", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeInt128EdgePopcountti2TinyPos(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "popcountti2", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeInt128EdgePopcountti2PiQuarter(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "popcountti2", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeInt128EdgePopcountti2PiHalf(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "popcountti2", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeInt128EdgeCmpti2PosZero(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "cmpti2", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeInt128EdgeCmpti2NegZero(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "cmpti2", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeInt128EdgeCmpti2PosOne(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "cmpti2", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeInt128EdgeCmpti2NegOne(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "cmpti2", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeInt128EdgeCmpti2Half(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "cmpti2", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeInt128EdgeCmpti2NegHalf(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "cmpti2", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeInt128EdgeCmpti2Two(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "cmpti2", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeInt128EdgeCmpti2SmallSubnormal(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "cmpti2", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeInt128EdgeCmpti2LargeFinite(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "cmpti2", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeInt128EdgeCmpti2TinyPos(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "cmpti2", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeInt128EdgeCmpti2PiQuarter(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "cmpti2", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeInt128EdgeCmpti2PiHalf(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "cmpti2", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeInt128EdgeUcmpti2PosZero(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "ucmpti2", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeInt128EdgeUcmpti2NegZero(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "ucmpti2", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeInt128EdgeUcmpti2PosOne(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "ucmpti2", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeInt128EdgeUcmpti2NegOne(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "ucmpti2", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeInt128EdgeUcmpti2Half(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "ucmpti2", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeInt128EdgeUcmpti2NegHalf(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "ucmpti2", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeInt128EdgeUcmpti2Two(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "ucmpti2", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeInt128EdgeUcmpti2SmallSubnormal(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "ucmpti2", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeInt128EdgeUcmpti2LargeFinite(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "ucmpti2", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeInt128EdgeUcmpti2TinyPos(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "ucmpti2", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeInt128EdgeUcmpti2PiQuarter(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "ucmpti2", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeInt128EdgeUcmpti2PiHalf(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "ucmpti2", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeInt128EdgeAddoti4PosZero(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "addoti4", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeInt128EdgeAddoti4NegZero(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "addoti4", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeInt128EdgeAddoti4PosOne(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "addoti4", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeInt128EdgeAddoti4NegOne(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "addoti4", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeInt128EdgeAddoti4Half(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "addoti4", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeInt128EdgeAddoti4NegHalf(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "addoti4", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeInt128EdgeAddoti4Two(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "addoti4", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeInt128EdgeAddoti4SmallSubnormal(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "addoti4", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeInt128EdgeAddoti4LargeFinite(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "addoti4", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeInt128EdgeAddoti4TinyPos(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "addoti4", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeInt128EdgeAddoti4PiQuarter(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "addoti4", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeInt128EdgeAddoti4PiHalf(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "addoti4", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeInt128EdgeSuboti4PosZero(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "suboti4", case_name: "PosZero", input_a: 0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeInt128EdgeSuboti4NegZero(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "suboti4", case_name: "NegZero", input_a: -0.0, input_b: 0.0, finite_expected: true };
}

pub fn edgeInt128EdgeSuboti4PosOne(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "suboti4", case_name: "PosOne", input_a: 1.0, input_b: 1.0, finite_expected: true };
}

pub fn edgeInt128EdgeSuboti4NegOne(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "suboti4", case_name: "NegOne", input_a: -1.0, input_b: -1.0, finite_expected: true };
}

pub fn edgeInt128EdgeSuboti4Half(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "suboti4", case_name: "Half", input_a: 0.5, input_b: 0.5, finite_expected: true };
}

pub fn edgeInt128EdgeSuboti4NegHalf(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "suboti4", case_name: "NegHalf", input_a: -0.5, input_b: -0.5, finite_expected: true };
}

pub fn edgeInt128EdgeSuboti4Two(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "suboti4", case_name: "Two", input_a: 2.0, input_b: 2.0, finite_expected: true };
}

pub fn edgeInt128EdgeSuboti4SmallSubnormal(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "suboti4", case_name: "SmallSubnormal", input_a: 1.0e-310, input_b: 1.0e-310, finite_expected: true };
}

pub fn edgeInt128EdgeSuboti4LargeFinite(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "suboti4", case_name: "LargeFinite", input_a: 1.0e100, input_b: 1.0e100, finite_expected: true };
}

pub fn edgeInt128EdgeSuboti4TinyPos(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "suboti4", case_name: "TinyPos", input_a: 1.0e-100, input_b: 1.0e-100, finite_expected: true };
}

pub fn edgeInt128EdgeSuboti4PiQuarter(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "suboti4", case_name: "PiQuarter", input_a: 0.7853981633974483, input_b: 0.7853981633974483, finite_expected: true };
}

pub fn edgeInt128EdgeSuboti4PiHalf(): Int128EdgeCase {
    return Int128EdgeCase { fn_name: "suboti4", case_name: "PiHalf", input_a: 1.5707963267948966, input_b: 1.5707963267948966, finite_expected: true };
}

pub fn edgeCountInt128Edge(): usize {
    return 216;
}
