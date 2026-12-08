// WebAssembly SIMD (`0xfd`) & Relaxed SIMD instruction descriptors, opcode tables, and parsers.
// Ported from crates.io/wast@264.0.0 src/core/expr.rs (SIMD & Relaxed SIMD sections).

import { Span } from "../error.cp";
import { V128Const, MemArg, Float32, Float64 } from "../token.cp";
import { Parser } from "../parser.cp";

const std = @import("std");

/// Immediate format for a `0xfd` SIMD instruction.
pub enum SimdImmKind {
    None,
    MemArg,
    MemArgLane,
    V128Const,
    ShuffleLanes,
    LaneIdx,
}

/// Metadata for a single WebAssembly SIMD (`0xfd`) instruction.
pub struct SimdOpInfo {
    pub sub_opcode: u32,
    pub imm: SimdImmKind,
    pub natural_align: u64,
    pub max_lane: u8,
}

/// Looks up a WebAssembly SIMD / Relaxed SIMD instruction mnemonic.
/// Returns its `0xfd` sub-opcode and immediate descriptor, or `null` if not a SIMD op.
pub fn lookupSimdOp(name: []const u8): SimdOpInfo? {
    // -------------------------------------------------------------------------
    // Memory loads & stores (0x00 .. 0x0b, 0x54 .. 0x5d)
    // -------------------------------------------------------------------------
    if (std.mem.eql(u8, name, "v128.load")) return SimdOpInfo { sub_opcode: 0x00, imm: SimdImmKind.MemArg, natural_align: 16, max_lane: 0 };
    if (std.mem.eql(u8, name, "v128.load8x8_s")) return SimdOpInfo { sub_opcode: 0x01, imm: SimdImmKind.MemArg, natural_align: 8, max_lane: 0 };
    if (std.mem.eql(u8, name, "v128.load8x8_u")) return SimdOpInfo { sub_opcode: 0x02, imm: SimdImmKind.MemArg, natural_align: 8, max_lane: 0 };
    if (std.mem.eql(u8, name, "v128.load16x4_s")) return SimdOpInfo { sub_opcode: 0x03, imm: SimdImmKind.MemArg, natural_align: 8, max_lane: 0 };
    if (std.mem.eql(u8, name, "v128.load16x4_u")) return SimdOpInfo { sub_opcode: 0x04, imm: SimdImmKind.MemArg, natural_align: 8, max_lane: 0 };
    if (std.mem.eql(u8, name, "v128.load32x2_s")) return SimdOpInfo { sub_opcode: 0x05, imm: SimdImmKind.MemArg, natural_align: 8, max_lane: 0 };
    if (std.mem.eql(u8, name, "v128.load32x2_u")) return SimdOpInfo { sub_opcode: 0x06, imm: SimdImmKind.MemArg, natural_align: 8, max_lane: 0 };
    if (std.mem.eql(u8, name, "v128.load8_splat")) return SimdOpInfo { sub_opcode: 0x07, imm: SimdImmKind.MemArg, natural_align: 1, max_lane: 0 };
    if (std.mem.eql(u8, name, "v128.load16_splat")) return SimdOpInfo { sub_opcode: 0x08, imm: SimdImmKind.MemArg, natural_align: 2, max_lane: 0 };
    if (std.mem.eql(u8, name, "v128.load32_splat")) return SimdOpInfo { sub_opcode: 0x09, imm: SimdImmKind.MemArg, natural_align: 4, max_lane: 0 };
    if (std.mem.eql(u8, name, "v128.load64_splat")) return SimdOpInfo { sub_opcode: 0x0a, imm: SimdImmKind.MemArg, natural_align: 8, max_lane: 0 };
    if (std.mem.eql(u8, name, "v128.store")) return SimdOpInfo { sub_opcode: 0x0b, imm: SimdImmKind.MemArg, natural_align: 16, max_lane: 0 };
    if (std.mem.eql(u8, name, "v128.load32_zero")) return SimdOpInfo { sub_opcode: 0x5c, imm: SimdImmKind.MemArg, natural_align: 4, max_lane: 0 };
    if (std.mem.eql(u8, name, "v128.load64_zero")) return SimdOpInfo { sub_opcode: 0x5d, imm: SimdImmKind.MemArg, natural_align: 8, max_lane: 0 };

    // Lane load/store
    if (std.mem.eql(u8, name, "v128.load8_lane")) return SimdOpInfo { sub_opcode: 0x54, imm: SimdImmKind.MemArgLane, natural_align: 1, max_lane: 16 };
    if (std.mem.eql(u8, name, "v128.load16_lane")) return SimdOpInfo { sub_opcode: 0x55, imm: SimdImmKind.MemArgLane, natural_align: 2, max_lane: 8 };
    if (std.mem.eql(u8, name, "v128.load32_lane")) return SimdOpInfo { sub_opcode: 0x56, imm: SimdImmKind.MemArgLane, natural_align: 4, max_lane: 4 };
    if (std.mem.eql(u8, name, "v128.load64_lane")) return SimdOpInfo { sub_opcode: 0x57, imm: SimdImmKind.MemArgLane, natural_align: 8, max_lane: 2 };
    if (std.mem.eql(u8, name, "v128.store8_lane")) return SimdOpInfo { sub_opcode: 0x58, imm: SimdImmKind.MemArgLane, natural_align: 1, max_lane: 16 };
    if (std.mem.eql(u8, name, "v128.store16_lane")) return SimdOpInfo { sub_opcode: 0x59, imm: SimdImmKind.MemArgLane, natural_align: 2, max_lane: 8 };
    if (std.mem.eql(u8, name, "v128.store32_lane")) return SimdOpInfo { sub_opcode: 0x5a, imm: SimdImmKind.MemArgLane, natural_align: 4, max_lane: 4 };
    if (std.mem.eql(u8, name, "v128.store64_lane")) return SimdOpInfo { sub_opcode: 0x5b, imm: SimdImmKind.MemArgLane, natural_align: 8, max_lane: 2 };

    // Const, shuffle, swizzle, splats
    if (std.mem.eql(u8, name, "v128.const")) return SimdOpInfo { sub_opcode: 0x0c, imm: SimdImmKind.V128Const, natural_align: 0, max_lane: 0 };
    if (std.mem.eql(u8, name, "i8x16.shuffle")) return SimdOpInfo { sub_opcode: 0x0d, imm: SimdImmKind.ShuffleLanes, natural_align: 0, max_lane: 32 };
    if (std.mem.eql(u8, name, "i8x16.swizzle")) return SimdOpInfo { sub_opcode: 0x0e, imm: SimdImmKind.None, natural_align: 0, max_lane: 0 };
    if (std.mem.eql(u8, name, "i8x16.splat")) return SimdOpInfo { sub_opcode: 0x0f, imm: SimdImmKind.None, natural_align: 0, max_lane: 0 };
    if (std.mem.eql(u8, name, "i16x8.splat")) return SimdOpInfo { sub_opcode: 0x10, imm: SimdImmKind.None, natural_align: 0, max_lane: 0 };
    if (std.mem.eql(u8, name, "i32x4.splat")) return SimdOpInfo { sub_opcode: 0x11, imm: SimdImmKind.None, natural_align: 0, max_lane: 0 };
    if (std.mem.eql(u8, name, "i64x2.splat")) return SimdOpInfo { sub_opcode: 0x12, imm: SimdImmKind.None, natural_align: 0, max_lane: 0 };
    if (std.mem.eql(u8, name, "f32x4.splat")) return SimdOpInfo { sub_opcode: 0x13, imm: SimdImmKind.None, natural_align: 0, max_lane: 0 };
    if (std.mem.eql(u8, name, "f64x2.splat")) return SimdOpInfo { sub_opcode: 0x14, imm: SimdImmKind.None, natural_align: 0, max_lane: 0 };

    // Extract & replace lane
    if (std.mem.eql(u8, name, "i8x16.extract_lane_s")) return SimdOpInfo { sub_opcode: 0x15, imm: SimdImmKind.LaneIdx, natural_align: 0, max_lane: 16 };
    if (std.mem.eql(u8, name, "i8x16.extract_lane_u")) return SimdOpInfo { sub_opcode: 0x16, imm: SimdImmKind.LaneIdx, natural_align: 0, max_lane: 16 };
    if (std.mem.eql(u8, name, "i8x16.replace_lane")) return SimdOpInfo { sub_opcode: 0x17, imm: SimdImmKind.LaneIdx, natural_align: 0, max_lane: 16 };
    if (std.mem.eql(u8, name, "i16x8.extract_lane_s")) return SimdOpInfo { sub_opcode: 0x18, imm: SimdImmKind.LaneIdx, natural_align: 0, max_lane: 8 };
    if (std.mem.eql(u8, name, "i16x8.extract_lane_u")) return SimdOpInfo { sub_opcode: 0x19, imm: SimdImmKind.LaneIdx, natural_align: 0, max_lane: 8 };
    if (std.mem.eql(u8, name, "i16x8.replace_lane")) return SimdOpInfo { sub_opcode: 0x1a, imm: SimdImmKind.LaneIdx, natural_align: 0, max_lane: 8 };
    if (std.mem.eql(u8, name, "i32x4.extract_lane")) return SimdOpInfo { sub_opcode: 0x1b, imm: SimdImmKind.LaneIdx, natural_align: 0, max_lane: 4 };
    if (std.mem.eql(u8, name, "i32x4.replace_lane")) return SimdOpInfo { sub_opcode: 0x1c, imm: SimdImmKind.LaneIdx, natural_align: 0, max_lane: 4 };
    if (std.mem.eql(u8, name, "i64x2.extract_lane")) return SimdOpInfo { sub_opcode: 0x1d, imm: SimdImmKind.LaneIdx, natural_align: 0, max_lane: 2 };
    if (std.mem.eql(u8, name, "i64x2.replace_lane")) return SimdOpInfo { sub_opcode: 0x1e, imm: SimdImmKind.LaneIdx, natural_align: 0, max_lane: 2 };
    if (std.mem.eql(u8, name, "f32x4.extract_lane")) return SimdOpInfo { sub_opcode: 0x1f, imm: SimdImmKind.LaneIdx, natural_align: 0, max_lane: 4 };
    if (std.mem.eql(u8, name, "f32x4.replace_lane")) return SimdOpInfo { sub_opcode: 0x20, imm: SimdImmKind.LaneIdx, natural_align: 0, max_lane: 4 };
    if (std.mem.eql(u8, name, "f64x2.extract_lane")) return SimdOpInfo { sub_opcode: 0x21, imm: SimdImmKind.LaneIdx, natural_align: 0, max_lane: 2 };
    if (std.mem.eql(u8, name, "f64x2.replace_lane")) return SimdOpInfo { sub_opcode: 0x22, imm: SimdImmKind.LaneIdx, natural_align: 0, max_lane: 2 };

    // Comparisons
    if (std.mem.eql(u8, name, "i8x16.eq")) return simpleSimd(0x23);
    if (std.mem.eql(u8, name, "i8x16.ne")) return simpleSimd(0x24);
    if (std.mem.eql(u8, name, "i8x16.lt_s")) return simpleSimd(0x25);
    if (std.mem.eql(u8, name, "i8x16.lt_u")) return simpleSimd(0x26);
    if (std.mem.eql(u8, name, "i8x16.gt_s")) return simpleSimd(0x27);
    if (std.mem.eql(u8, name, "i8x16.gt_u")) return simpleSimd(0x28);
    if (std.mem.eql(u8, name, "i8x16.le_s")) return simpleSimd(0x29);
    if (std.mem.eql(u8, name, "i8x16.le_u")) return simpleSimd(0x2a);
    if (std.mem.eql(u8, name, "i8x16.ge_s")) return simpleSimd(0x2b);
    if (std.mem.eql(u8, name, "i8x16.ge_u")) return simpleSimd(0x2c);

    if (std.mem.eql(u8, name, "i16x8.eq")) return simpleSimd(0x2d);
    if (std.mem.eql(u8, name, "i16x8.ne")) return simpleSimd(0x2e);
    if (std.mem.eql(u8, name, "i16x8.lt_s")) return simpleSimd(0x2f);
    if (std.mem.eql(u8, name, "i16x8.lt_u")) return simpleSimd(0x30);
    if (std.mem.eql(u8, name, "i16x8.gt_s")) return simpleSimd(0x31);
    if (std.mem.eql(u8, name, "i16x8.gt_u")) return simpleSimd(0x32);
    if (std.mem.eql(u8, name, "i16x8.le_s")) return simpleSimd(0x33);
    if (std.mem.eql(u8, name, "i16x8.le_u")) return simpleSimd(0x34);
    if (std.mem.eql(u8, name, "i16x8.ge_s")) return simpleSimd(0x35);
    if (std.mem.eql(u8, name, "i16x8.ge_u")) return simpleSimd(0x36);

    if (std.mem.eql(u8, name, "i32x4.eq")) return simpleSimd(0x37);
    if (std.mem.eql(u8, name, "i32x4.ne")) return simpleSimd(0x38);
    if (std.mem.eql(u8, name, "i32x4.lt_s")) return simpleSimd(0x39);
    if (std.mem.eql(u8, name, "i32x4.lt_u")) return simpleSimd(0x3a);
    if (std.mem.eql(u8, name, "i32x4.gt_s")) return simpleSimd(0x3b);
    if (std.mem.eql(u8, name, "i32x4.gt_u")) return simpleSimd(0x3c);
    if (std.mem.eql(u8, name, "i32x4.le_s")) return simpleSimd(0x3d);
    if (std.mem.eql(u8, name, "i32x4.le_u")) return simpleSimd(0x3e);
    if (std.mem.eql(u8, name, "i32x4.ge_s")) return simpleSimd(0x3f);
    if (std.mem.eql(u8, name, "i32x4.ge_u")) return simpleSimd(0x40);

    if (std.mem.eql(u8, name, "f32x4.eq")) return simpleSimd(0x41);
    if (std.mem.eql(u8, name, "f32x4.ne")) return simpleSimd(0x42);
    if (std.mem.eql(u8, name, "f32x4.lt")) return simpleSimd(0x43);
    if (std.mem.eql(u8, name, "f32x4.gt")) return simpleSimd(0x44);
    if (std.mem.eql(u8, name, "f32x4.le")) return simpleSimd(0x45);
    if (std.mem.eql(u8, name, "f32x4.ge")) return simpleSimd(0x46);

    if (std.mem.eql(u8, name, "f64x2.eq")) return simpleSimd(0x47);
    if (std.mem.eql(u8, name, "f64x2.ne")) return simpleSimd(0x48);
    if (std.mem.eql(u8, name, "f64x2.lt")) return simpleSimd(0x49);
    if (std.mem.eql(u8, name, "f64x2.gt")) return simpleSimd(0x4a);
    if (std.mem.eql(u8, name, "f64x2.le")) return simpleSimd(0x4b);
    if (std.mem.eql(u8, name, "f64x2.ge")) return simpleSimd(0x4c);

    // Bitwise v128 ops
    if (std.mem.eql(u8, name, "v128.not")) return simpleSimd(0x4d);
    if (std.mem.eql(u8, name, "v128.and")) return simpleSimd(0x4e);
    if (std.mem.eql(u8, name, "v128.andnot")) return simpleSimd(0x4f);
    if (std.mem.eql(u8, name, "v128.or")) return simpleSimd(0x50);
    if (std.mem.eql(u8, name, "v128.xor")) return simpleSimd(0x51);
    if (std.mem.eql(u8, name, "v128.bitselect")) return simpleSimd(0x52);
    if (std.mem.eql(u8, name, "v128.any_true")) return simpleSimd(0x53);

    // f32x4/f64x2 conversions
    if (std.mem.eql(u8, name, "f32x4.demote_f64x2_zero")) return simpleSimd(0x5e);
    if (std.mem.eql(u8, name, "f64x2.promote_low_f32x4")) return simpleSimd(0x5f);

    // i8x16 arithmetic
    if (std.mem.eql(u8, name, "i8x16.abs")) return simpleSimd(0x60);
    if (std.mem.eql(u8, name, "i8x16.neg")) return simpleSimd(0x61);
    if (std.mem.eql(u8, name, "i8x16.popcnt")) return simpleSimd(0x62);
    if (std.mem.eql(u8, name, "i8x16.all_true")) return simpleSimd(0x63);
    if (std.mem.eql(u8, name, "i8x16.bitmask")) return simpleSimd(0x64);
    if (std.mem.eql(u8, name, "i8x16.narrow_i16x8_s")) return simpleSimd(0x65);
    if (std.mem.eql(u8, name, "i8x16.narrow_i16x8_u")) return simpleSimd(0x66);
    if (std.mem.eql(u8, name, "f32x4.ceil")) return simpleSimd(0x67);
    if (std.mem.eql(u8, name, "f32x4.floor")) return simpleSimd(0x68);
    if (std.mem.eql(u8, name, "f32x4.trunc")) return simpleSimd(0x69);
    if (std.mem.eql(u8, name, "f32x4.nearest")) return simpleSimd(0x6a);
    if (std.mem.eql(u8, name, "i8x16.shl")) return simpleSimd(0x6b);
    if (std.mem.eql(u8, name, "i8x16.shr_s")) return simpleSimd(0x6c);
    if (std.mem.eql(u8, name, "i8x16.shr_u")) return simpleSimd(0x6d);
    if (std.mem.eql(u8, name, "i8x16.add")) return simpleSimd(0x6e);
    if (std.mem.eql(u8, name, "i8x16.add_sat_s")) return simpleSimd(0x6f);
    if (std.mem.eql(u8, name, "i8x16.add_sat_u")) return simpleSimd(0x70);
    if (std.mem.eql(u8, name, "i8x16.sub")) return simpleSimd(0x71);
    if (std.mem.eql(u8, name, "i8x16.sub_sat_s")) return simpleSimd(0x72);
    if (std.mem.eql(u8, name, "i8x16.sub_sat_u")) return simpleSimd(0x73);
    if (std.mem.eql(u8, name, "f64x2.ceil")) return simpleSimd(0x74);
    if (std.mem.eql(u8, name, "f64x2.floor")) return simpleSimd(0x75);
    if (std.mem.eql(u8, name, "i8x16.min_s")) return simpleSimd(0x76);
    if (std.mem.eql(u8, name, "i8x16.min_u")) return simpleSimd(0x77);
    if (std.mem.eql(u8, name, "i8x16.max_s")) return simpleSimd(0x78);
    if (std.mem.eql(u8, name, "i8x16.max_u")) return simpleSimd(0x79);
    if (std.mem.eql(u8, name, "f64x2.trunc")) return simpleSimd(0x7a);
    if (std.mem.eql(u8, name, "i8x16.avgr_u")) return simpleSimd(0x7b);
    if (std.mem.eql(u8, name, "i16x8.extadd_pairwise_i8x16_s")) return simpleSimd(0x7c);
    if (std.mem.eql(u8, name, "i16x8.extadd_pairwise_i8x16_u")) return simpleSimd(0x7d);
    if (std.mem.eql(u8, name, "i32x4.extadd_pairwise_i16x8_s")) return simpleSimd(0x7e);
    if (std.mem.eql(u8, name, "i32x4.extadd_pairwise_i16x8_u")) return simpleSimd(0x7f);

    // i16x8 arithmetic
    if (std.mem.eql(u8, name, "i16x8.abs")) return simpleSimd(0x80);
    if (std.mem.eql(u8, name, "i16x8.neg")) return simpleSimd(0x81);
    if (std.mem.eql(u8, name, "i16x8.q15mulr_sat_s")) return simpleSimd(0x82);
    if (std.mem.eql(u8, name, "i16x8.all_true")) return simpleSimd(0x83);
    if (std.mem.eql(u8, name, "i16x8.bitmask")) return simpleSimd(0x84);
    if (std.mem.eql(u8, name, "i16x8.narrow_i32x4_s")) return simpleSimd(0x85);
    if (std.mem.eql(u8, name, "i16x8.narrow_i32x4_u")) return simpleSimd(0x86);
    if (std.mem.eql(u8, name, "i16x8.extend_low_i8x16_s")) return simpleSimd(0x87);
    if (std.mem.eql(u8, name, "i16x8.extend_high_i8x16_s")) return simpleSimd(0x88);
    if (std.mem.eql(u8, name, "i16x8.extend_low_i8x16_u")) return simpleSimd(0x89);
    if (std.mem.eql(u8, name, "i16x8.extend_high_i8x16_u")) return simpleSimd(0x8a);
    if (std.mem.eql(u8, name, "i16x8.shl")) return simpleSimd(0x8b);
    if (std.mem.eql(u8, name, "i16x8.shr_s")) return simpleSimd(0x8c);
    if (std.mem.eql(u8, name, "i16x8.shr_u")) return simpleSimd(0x8d);
    if (std.mem.eql(u8, name, "i16x8.add")) return simpleSimd(0x8e);
    if (std.mem.eql(u8, name, "i16x8.add_sat_s")) return simpleSimd(0x8f);
    if (std.mem.eql(u8, name, "i16x8.add_sat_u")) return simpleSimd(0x90);
    if (std.mem.eql(u8, name, "i16x8.sub")) return simpleSimd(0x91);
    if (std.mem.eql(u8, name, "i16x8.sub_sat_s")) return simpleSimd(0x92);
    if (std.mem.eql(u8, name, "i16x8.sub_sat_u")) return simpleSimd(0x93);
    if (std.mem.eql(u8, name, "f64x2.nearest")) return simpleSimd(0x94);
    if (std.mem.eql(u8, name, "i16x8.mul")) return simpleSimd(0x95);
    if (std.mem.eql(u8, name, "i16x8.min_s")) return simpleSimd(0x96);
    if (std.mem.eql(u8, name, "i16x8.min_u")) return simpleSimd(0x97);
    if (std.mem.eql(u8, name, "i16x8.max_s")) return simpleSimd(0x98);
    if (std.mem.eql(u8, name, "i16x8.max_u")) return simpleSimd(0x99);
    if (std.mem.eql(u8, name, "i16x8.avgr_u")) return simpleSimd(0x9b);
    if (std.mem.eql(u8, name, "i16x8.extmul_low_i8x16_s")) return simpleSimd(0x9c);
    if (std.mem.eql(u8, name, "i16x8.extmul_high_i8x16_s")) return simpleSimd(0x9d);
    if (std.mem.eql(u8, name, "i16x8.extmul_low_i8x16_u")) return simpleSimd(0x9e);
    if (std.mem.eql(u8, name, "i16x8.extmul_high_i8x16_u")) return simpleSimd(0x9f);

    // i32x4 arithmetic
    if (std.mem.eql(u8, name, "i32x4.abs")) return simpleSimd(0xa0);
    if (std.mem.eql(u8, name, "i32x4.neg")) return simpleSimd(0xa1);
    if (std.mem.eql(u8, name, "i32x4.all_true")) return simpleSimd(0xa3);
    if (std.mem.eql(u8, name, "i32x4.bitmask")) return simpleSimd(0xa4);
    if (std.mem.eql(u8, name, "i32x4.extend_low_i16x8_s")) return simpleSimd(0xa7);
    if (std.mem.eql(u8, name, "i32x4.extend_high_i16x8_s")) return simpleSimd(0xa8);
    if (std.mem.eql(u8, name, "i32x4.extend_low_i16x8_u")) return simpleSimd(0xa9);
    if (std.mem.eql(u8, name, "i32x4.extend_high_i16x8_u")) return simpleSimd(0xaa);
    if (std.mem.eql(u8, name, "i32x4.shl")) return simpleSimd(0xab);
    if (std.mem.eql(u8, name, "i32x4.shr_s")) return simpleSimd(0xac);
    if (std.mem.eql(u8, name, "i32x4.shr_u")) return simpleSimd(0xad);
    if (std.mem.eql(u8, name, "i32x4.add")) return simpleSimd(0xae);
    if (std.mem.eql(u8, name, "i32x4.sub")) return simpleSimd(0xb1);
    if (std.mem.eql(u8, name, "i32x4.mul")) return simpleSimd(0xb5);
    if (std.mem.eql(u8, name, "i32x4.min_s")) return simpleSimd(0xb6);
    if (std.mem.eql(u8, name, "i32x4.min_u")) return simpleSimd(0xb7);
    if (std.mem.eql(u8, name, "i32x4.max_s")) return simpleSimd(0xb8);
    if (std.mem.eql(u8, name, "i32x4.max_u")) return simpleSimd(0xb9);
    if (std.mem.eql(u8, name, "i32x4.dot_i16x8_s")) return simpleSimd(0xba);
    if (std.mem.eql(u8, name, "i32x4.extmul_low_i16x8_s")) return simpleSimd(0xbc);
    if (std.mem.eql(u8, name, "i32x4.extmul_high_i16x8_s")) return simpleSimd(0xbd);
    if (std.mem.eql(u8, name, "i32x4.extmul_low_i16x8_u")) return simpleSimd(0xbe);
    if (std.mem.eql(u8, name, "i32x4.extmul_high_i16x8_u")) return simpleSimd(0xbf);

    // i64x2 arithmetic
    if (std.mem.eql(u8, name, "i64x2.abs")) return simpleSimd(0xc0);
    if (std.mem.eql(u8, name, "i64x2.neg")) return simpleSimd(0xc1);
    if (std.mem.eql(u8, name, "i64x2.all_true")) return simpleSimd(0xc3);
    if (std.mem.eql(u8, name, "i64x2.bitmask")) return simpleSimd(0xc4);
    if (std.mem.eql(u8, name, "i64x2.extend_low_i32x4_s")) return simpleSimd(0xc7);
    if (std.mem.eql(u8, name, "i64x2.extend_high_i32x4_s")) return simpleSimd(0xc8);
    if (std.mem.eql(u8, name, "i64x2.extend_low_i32x4_u")) return simpleSimd(0xc9);
    if (std.mem.eql(u8, name, "i64x2.extend_high_i32x4_u")) return simpleSimd(0xca);
    if (std.mem.eql(u8, name, "i64x2.shl")) return simpleSimd(0xcb);
    if (std.mem.eql(u8, name, "i64x2.shr_s")) return simpleSimd(0xcc);
    if (std.mem.eql(u8, name, "i64x2.shr_u")) return simpleSimd(0xcd);
    if (std.mem.eql(u8, name, "i64x2.add")) return simpleSimd(0xce);
    if (std.mem.eql(u8, name, "i64x2.sub")) return simpleSimd(0xd1);
    if (std.mem.eql(u8, name, "i64x2.mul")) return simpleSimd(0xd5);
    if (std.mem.eql(u8, name, "i64x2.eq")) return simpleSimd(0xd6);
    if (std.mem.eql(u8, name, "i64x2.ne")) return simpleSimd(0xd7);
    if (std.mem.eql(u8, name, "i64x2.lt_s")) return simpleSimd(0xd8);
    if (std.mem.eql(u8, name, "i64x2.gt_s")) return simpleSimd(0xd9);
    if (std.mem.eql(u8, name, "i64x2.le_s")) return simpleSimd(0xda);
    if (std.mem.eql(u8, name, "i64x2.ge_s")) return simpleSimd(0xdb);
    if (std.mem.eql(u8, name, "i64x2.extmul_low_i32x4_s")) return simpleSimd(0xdc);
    if (std.mem.eql(u8, name, "i64x2.extmul_high_i32x4_s")) return simpleSimd(0xdd);
    if (std.mem.eql(u8, name, "i64x2.extmul_low_i32x4_u")) return simpleSimd(0xde);
    if (std.mem.eql(u8, name, "i64x2.extmul_high_i32x4_u")) return simpleSimd(0xdf);

    // f32x4 arithmetic
    if (std.mem.eql(u8, name, "f32x4.abs")) return simpleSimd(0xe0);
    if (std.mem.eql(u8, name, "f32x4.neg")) return simpleSimd(0xe1);
    if (std.mem.eql(u8, name, "f32x4.sqrt")) return simpleSimd(0xe3);
    if (std.mem.eql(u8, name, "f32x4.add")) return simpleSimd(0xe4);
    if (std.mem.eql(u8, name, "f32x4.sub")) return simpleSimd(0xe5);
    if (std.mem.eql(u8, name, "f32x4.mul")) return simpleSimd(0xe6);
    if (std.mem.eql(u8, name, "f32x4.div")) return simpleSimd(0xe7);
    if (std.mem.eql(u8, name, "f32x4.min")) return simpleSimd(0xe8);
    if (std.mem.eql(u8, name, "f32x4.max")) return simpleSimd(0xe9);
    if (std.mem.eql(u8, name, "f32x4.pmin")) return simpleSimd(0xea);
    if (std.mem.eql(u8, name, "f32x4.pmax")) return simpleSimd(0xeb);

    // f64x2 arithmetic
    if (std.mem.eql(u8, name, "f64x2.abs")) return simpleSimd(0xec);
    if (std.mem.eql(u8, name, "f64x2.neg")) return simpleSimd(0xed);
    if (std.mem.eql(u8, name, "f64x2.sqrt")) return simpleSimd(0xef);
    if (std.mem.eql(u8, name, "f64x2.add")) return simpleSimd(0xf0);
    if (std.mem.eql(u8, name, "f64x2.sub")) return simpleSimd(0xf1);
    if (std.mem.eql(u8, name, "f64x2.mul")) return simpleSimd(0xf2);
    if (std.mem.eql(u8, name, "f64x2.div")) return simpleSimd(0xf3);
    if (std.mem.eql(u8, name, "f64x2.min")) return simpleSimd(0xf4);
    if (std.mem.eql(u8, name, "f64x2.max")) return simpleSimd(0xf5);
    if (std.mem.eql(u8, name, "f64x2.pmin")) return simpleSimd(0xf6);
    if (std.mem.eql(u8, name, "f64x2.pmax")) return simpleSimd(0xf7);

    // Conversions
    if (std.mem.eql(u8, name, "i32x4.trunc_sat_f32x4_s")) return simpleSimd(0xf8);
    if (std.mem.eql(u8, name, "i32x4.trunc_sat_f32x4_u")) return simpleSimd(0xf9);
    if (std.mem.eql(u8, name, "f32x4.convert_i32x4_s")) return simpleSimd(0xfa);
    if (std.mem.eql(u8, name, "f32x4.convert_i32x4_u")) return simpleSimd(0xfb);
    if (std.mem.eql(u8, name, "i32x4.trunc_sat_f64x2_s_zero")) return simpleSimd(0xfc);
    if (std.mem.eql(u8, name, "i32x4.trunc_sat_f64x2_u_zero")) return simpleSimd(0xfd);
    if (std.mem.eql(u8, name, "f64x2.convert_low_i32x4_s")) return simpleSimd(0xfe);
    if (std.mem.eql(u8, name, "f64x2.convert_low_i32x4_u")) return simpleSimd(0xff);

    // Relaxed SIMD (0x100 .. 0x113)
    if (std.mem.eql(u8, name, "i8x16.relaxed_swizzle")) return simpleSimd(0x100);
    if (std.mem.eql(u8, name, "i32x4.relaxed_trunc_f32x4_s")) return simpleSimd(0x101);
    if (std.mem.eql(u8, name, "i32x4.relaxed_trunc_f32x4_u")) return simpleSimd(0x102);
    if (std.mem.eql(u8, name, "i32x4.relaxed_trunc_f64x2_s_zero")) return simpleSimd(0x103);
    if (std.mem.eql(u8, name, "i32x4.relaxed_trunc_f64x2_u_zero")) return simpleSimd(0x104);
    if (std.mem.eql(u8, name, "f32x4.relaxed_madd")) return simpleSimd(0x105);
    if (std.mem.eql(u8, name, "f32x4.relaxed_nmadd")) return simpleSimd(0x106);
    if (std.mem.eql(u8, name, "f64x2.relaxed_madd")) return simpleSimd(0x107);
    if (std.mem.eql(u8, name, "f64x2.relaxed_nmadd")) return simpleSimd(0x108);
    if (std.mem.eql(u8, name, "i8x16.relaxed_laneselect")) return simpleSimd(0x109);
    if (std.mem.eql(u8, name, "i16x8.relaxed_laneselect")) return simpleSimd(0x10a);
    if (std.mem.eql(u8, name, "i32x4.relaxed_laneselect")) return simpleSimd(0x10b);
    if (std.mem.eql(u8, name, "i64x2.relaxed_laneselect")) return simpleSimd(0x10c);
    if (std.mem.eql(u8, name, "f32x4.relaxed_min")) return simpleSimd(0x10d);
    if (std.mem.eql(u8, name, "f32x4.relaxed_max")) return simpleSimd(0x10e);
    if (std.mem.eql(u8, name, "f64x2.relaxed_min")) return simpleSimd(0x10f);
    if (std.mem.eql(u8, name, "f64x2.relaxed_max")) return simpleSimd(0x110);
    if (std.mem.eql(u8, name, "i16x8.relaxed_q15mulr_s")) return simpleSimd(0x111);
    if (std.mem.eql(u8, name, "i16x8.relaxed_dot_i8x16_i7x16_s")) return simpleSimd(0x112);
    if (std.mem.eql(u8, name, "i32x4.relaxed_dot_i8x16_i7x16_add_s")) return simpleSimd(0x113);

    return null;
}

fn simpleSimd(op: u32): SimdOpInfo {
    return SimdOpInfo {
        sub_opcode: op,
        imm: SimdImmKind.None,
        natural_align: 0,
        max_lane: 0,
    };
}

/// Parses a `v128.const` literal shape and lane values (e.g., `i32x4 1 2 3 4`).
pub fn parseV128Const(p: *Parser): V128Const! {
    const shape = try p.parseAnyKeyword();
    if (std.mem.eql(u8, shape, "i8x16")) {
        let lanes: [16]u8 = [0; 16];
        let i: usize = 0;
        while (i < 16) {
            lanes[i] = try p.parseI8();
            i += 1;
        }
        return V128Const.fromI8x16(lanes);
    }
    if (std.mem.eql(u8, shape, "i16x8")) {
        let lanes: [8]u16 = [0; 8];
        let i: usize = 0;
        while (i < 8) {
            lanes[i] = try p.parseI16();
            i += 1;
        }
        return V128Const.fromI16x8(lanes);
    }
    if (std.mem.eql(u8, shape, "i32x4")) {
        let lanes: [4]u32 = [0; 4];
        let i: usize = 0;
        while (i < 4) {
            const v = try p.parseI32();
            lanes[i] = @as(u32, @bitCast(v));
            i += 1;
        }
        return V128Const.fromI32x4(lanes);
    }
    if (std.mem.eql(u8, shape, "i64x2")) {
        let lanes: [2]u64 = [0; 2];
        let i: usize = 0;
        while (i < 2) {
            const v = try p.parseI64();
            lanes[i] = @as(u64, @bitCast(v));
            i += 1;
        }
        return V128Const.fromI64x2(lanes);
    }
    if (std.mem.eql(u8, shape, "f32x4")) {
        let lanes: [4]Float32 = undefined;
        let i: usize = 0;
        while (i < 4) {
            lanes[i] = try p.parseF32();
            i += 1;
        }
        return V128Const.fromF32x4(lanes);
    }
    if (std.mem.eql(u8, shape, "f64x2")) {
        let lanes: [2]Float64 = undefined;
        let i: usize = 0;
        while (i < 2) {
            lanes[i] = try p.parseF64();
            i += 1;
        }
        return V128Const.fromF64x2(lanes);
    }
    p.fail("expected v128 shape (i8x16, i16x8, i32x4, i64x2, f32x4, f64x2)");
    return error.UnexpectedToken;
}

/// Parses 16 lane indices for `i8x16.shuffle` (each 0..31).
pub fn parseShuffleLanes(p: *Parser): [16]u8! {
    let lanes: [16]u8 = [0; 16];
    let i: usize = 0;
    while (i < 16) {
        const lane = try p.parseU8();
        if (lane >= 32) {
            p.fail("shuffle lane index out of bounds (must be < 32)");
            return error.InvalidIndex;
        }
        lanes[i] = lane;
        i += 1;
    }
    return lanes;
}
