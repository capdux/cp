// TrueType bytecode assembler, variable-font hinting helpers (`GETVARIATION`,
// `GETDATA`), and engine distance compensation (`gray`/`black`/`white`).
//
// Companion to `skrifa::outline::glyf::hint::engine` for building, verifying,
// and executing TrueType hinting programs including variable-font opcodes.

const std = @import("std");
import { F2Dot14 } from "../../../../../font-types/src/index.cp";
import { HintError } from "../../error.cp";
import { ValueStack } from "./value_stack.cp";
import { GraphicsState } from "./graphics.cp";
import { RoundState } from "./round.cp";

// ============================================================================
// DistanceColor & Engine Compensation
// ============================================================================

/// Distance color encoded in the bottom 2 bits of `MDRP`, `MIRP`, `ROUND`, `NROUND`.
pub enum DistanceColor: u2 {
    /// Gray distance (00) — neutral / no optical compensation.
    gray = 0,
    /// Black distance (01) — black stem (filled interior).
    black = 1,
    /// White distance (10) — white counter (unfilled interior).
    white = 2,
    /// Reserved (11).
    reserved = 3,
}

/// Extracts `DistanceColor` from the bottom 2 bits of a TrueType opcode.
pub fn distanceColorFromOpcode(opcode: u8): DistanceColor {
    return @enumFromInt(@as(u2, @truncate(opcode & 0x03)));
}

/// Engine characteristics compensation table (in `F26Dot6`, typically 0 for
/// modern anti-aliased / ClearType renderers, configurable for monochrome).
pub struct EngineCompensation {
    gray: i32,
    black: i32,
    white: i32,

    pub const ZERO: EngineCompensation = .{ .gray = 0, .black = 0, .white = 0 };

    pub fn forColor(color: DistanceColor): i32 {
        return switch (color) {
            .gray, .reserved => _.gray,
            .black => _.black,
            .white => _.white,
        };
    }

    /// Rounds `distance` with color-specific engine compensation.
    pub fn roundWithColor(rs: RoundState, distance: i32, color: DistanceColor): i32 {
        return rs.round(distance, _.forColor(color));
    }
}

// ============================================================================
// Variable Font TrueType Opcodes (`GETVARIATION` 0x91, `GETDATA` 0x92)
// ============================================================================

/// Executes `GETVARIATION` (0x91): pushes each normalized variation coordinate
/// in `coords` (converted to `F2Dot14` bits as `i32`) onto `stack`.
pub fn execGetVariation(coords: []const F2Dot14, stack: *ValueStack): void! {
    for (c of coords) {
        try stack.push(@as(i32, c.toBits()));
    }
}

/// Executes `GETDATA` (0x92): pushes the Apple/OpenType `GETDATA` compatibility
/// version constant (`17`) onto `stack`.
pub fn execGetData(stack: *ValueStack): void! {
    try stack.push(17);
}

// ============================================================================
// BytecodeBuilder — Programmatic TrueType Bytecode Assembler
// ============================================================================

/// Programmatic builder for assembling valid TrueType bytecode streams
/// (`PUSHB`, `PUSHW`, arithmetic, stack, control flow, CVT, outline moves).
pub struct BytecodeBuilder {
    bytes: std.ArrayListUnmanaged(u8),
    allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator): BytecodeBuilder {
        return BytecodeBuilder {
            .bytes = std.ArrayListUnmanaged(u8).empty,
            .allocator = allocator,
        };
    }

    pub fn deinit(*_) {
        _.bytes.deinit(_.allocator);
    }

    pub fn slice(): []const u8 {
        return _.bytes.items;
    }

    pub fn len(): usize {
        return _.bytes.items.len;
    }

    /// Emits a single raw opcode byte.
    pub fn op(*_, opcode: u8): void! {
        try _.bytes.append(_.allocator, opcode);
    }

    /// Emits `PUSHB[0]` for a single byte `v`, or `PUSHW[0]` for a signed 16-bit word.
    pub fn pushInt(*_, v: i16): void! {
        if (v >= 0 and v <= 255) {
            try _.bytes.append(_.allocator, 0xB0); // PUSHB[0]
            try _.bytes.append(_.allocator, @intCast(v));
        } else {
            try _.bytes.append(_.allocator, 0xB8); // PUSHW[0]
            const u: u16 = @bitCast(v);
            try _.bytes.append(_.allocator, @intCast((u >> 8) & 0xFF));
            try _.bytes.append(_.allocator, @intCast(u & 0xFF));
        }
    }

    /// Emits `NPUSHB` or `PUSHB[n-1]` for a slice of unsigned bytes.
    pub fn pushBytes(*_, vals: []const u8): void! {
        if (vals.len == 0) return;
        if (vals.len <= 8) {
            try _.bytes.append(_.allocator, @as(u8, 0xB0) + @as(u8, @intCast(vals.len - 1)));
            try _.bytes.appendSlice(_.allocator, vals);
        } else {
            const count = @min(vals.len, 255);
            try _.bytes.append(_.allocator, 0x40); // NPUSHB
            try _.bytes.append(_.allocator, @intCast(count));
            try _.bytes.appendSlice(_.allocator, vals[0..count]);
        }
    }

    /// Emits `NPUSHW` or `PUSHW[n-1]` for a slice of signed 16-bit words.
    pub fn pushWords(*_, vals: []const i16): void! {
        if (vals.len == 0) return;
        if (vals.len <= 8) {
            try _.bytes.append(_.allocator, @as(u8, 0xB8) + @as(u8, @intCast(vals.len - 1)));
        } else {
            const count = @min(vals.len, 255);
            try _.bytes.append(_.allocator, 0x41); // NPUSHW
            try _.bytes.append(_.allocator, @intCast(count));
        }
        const limit = @min(vals.len, 255);
        let i: usize = 0;
        while (i < limit) : (i += 1) {
            const u: u16 = @bitCast(vals[i]);
            try _.bytes.append(_.allocator, @intCast((u >> 8) & 0xFF));
            try _.bytes.append(_.allocator, @intCast(u & 0xFF));
        }
    }

    pub fn svtcaY(*_): void! { try _.op(0x00); }
    pub fn svtcaX(*_): void! { try _.op(0x01); }
    pub fn rtg(*_): void! { try _.op(0x18); }
    pub fn rthg(*_): void! { try _.op(0x19); }
    pub fn rtdg(*_): void! { try _.op(0x3D); }
    pub fn rdtg(*_): void! { try _.op(0x7D); }
    pub fn rutg(*_): void! { try _.op(0x7C); }
    pub fn roff(*_): void! { try _.op(0x7A); }
    pub fn dup(*_): void! { try _.op(0x20); }
    pub fn pop(*_): void! { try _.op(0x21); }
    pub fn swap(*_): void! { try _.op(0x23); }
    pub fn add(*_): void! { try _.op(0x60); }
    pub fn sub(*_): void! { try _.op(0x61); }
    pub fn mul(*_): void! { try _.op(0x63); }
    pub fn div(*_): void! { try _.op(0x62); }
    pub fn mdap(*_, roundFlag: bool): void! { try _.op(if (roundFlag) 0x2F else 0x2E); }
    pub fn miap(*_, roundFlag: bool): void! { try _.op(if (roundFlag) 0x3F else 0x3E); }
    pub fn shpix(*_): void! { try _.op(0x38); }
    pub fn iupY(*_): void! { try _.op(0x30); }
    pub fn iupX(*_): void! { try _.op(0x31); }
    pub fn fdef(*_): void! { try _.op(0x2C); }
    pub fn endf(*_): void! { try _.op(0x2D); }
    pub fn call(*_): void! { try _.op(0x2B); }
    pub fn loopCall(*_): void! { try _.op(0x2A); }
    pub fn ifOp(*_): void! { try _.op(0x58); }
    pub fn elseOp(*_): void! { try _.op(0x1B); }
    pub fn eifOp(*_): void! { try _.op(0x59); }
}
