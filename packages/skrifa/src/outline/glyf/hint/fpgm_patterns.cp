// TrueType `fpgm`/`prep` bytecode pattern classifier, trick-font heuristics,
// and instruction frequency histogram (`BytecodeProfile`, `TrickFontClass`).

const std = @import("std");
import { FontRef, FontData } from "../../../../../read-fonts/src/index.cp";
import { inlineOperandBytes } from "./ops_arith.cp";

// ============================================================================
// HintingProgramProfile — Instruction Frequency & Feature Detection
// ============================================================================

/// High-level classification of a font's TrueType hinting programs.
pub enum HintingProfileKind: u8 {
    /// No TrueType hinting tables (`fpgm` and `prep` are absent or empty).
    unhinted,
    /// Minimal hinting (only `prep` setup, no `fpgm` subroutines).
    minimal,
    /// Standard TrueType hinting with `fpgm` function definitions and `prep`.
    standard,
    /// Native ClearType hinting (`prep` invokes `INSTCTRL` selector 3 / `GETINFO`).
    nativeClearType,
}

/// Statistical profile of a font's `fpgm` and `prep` bytecode programs.
pub struct BytecodeProfile {
    kind: HintingProfileKind,
    fpgmLen: usize,
    prepLen: usize,
    cvtEntryCount: usize,
    usesGetInfo: bool,
    usesInstCtrl: bool,
    usesGetVariation: bool,
    usesDeltaP: bool,
    usesDeltaC: bool,
    usesIdef: bool,
    fdefCount: usize,
    opcodeHistogram: [256]u32,

    /// Analyzes `fpgm`, `prep`, and `cvt ` tables of `font`.
    pub static fn inspectFont(font: FontRef): BytecodeProfile {
        const fpgmOpt: FontData? = font.fpgm() catch null;
        const prepOpt: FontData? = font.prep() catch null;
        const cvtOpt: FontData? = font.cvt() catch null;

        const fpgmBytes = if (f := fpgmOpt) f.asBytes() else "";
        const prepBytes = if (p := prepOpt) p.asBytes() else "";
        const cvtLen = if (c := cvtOpt) (c.asBytes().len / 2) else 0;

        let prof = BytecodeProfile {
            .kind = .unhinted,
            .fpgmLen = fpgmBytes.len,
            .prepLen = prepBytes.len,
            .cvtEntryCount = cvtLen,
            .usesGetInfo = false,
            .usesInstCtrl = false,
            .usesGetVariation = false,
            .usesDeltaP = false,
            .usesDeltaC = false,
            .usesIdef = false,
            .fdefCount = 0,
            .opcodeHistogram = std.mem.zeroes([256]u32),
        };

        prof.scanStream(fpgmBytes);
        prof.scanStream(prepBytes);

        if (fpgmBytes.len == 0 and prepBytes.len == 0) {
            prof.kind = .unhinted;
        } else if (prof.usesGetInfo and prof.usesInstCtrl) {
            prof.kind = .nativeClearType;
        } else if (prof.fdefCount > 0) {
            prof.kind = .standard;
        } else {
            prof.kind = .minimal;
        }
        return prof;
    }

    fn scanStream(*_, code: []const u8) {
        let pc: usize = 0;
        while (pc < code.len) {
            const op = code[pc];
            pc += 1;
            _.opcodeHistogram[op] += 1;

            switch (op) {
                0x2C => _.fdefCount += 1,
                0x88 => _.usesGetInfo = true,
                0x89 => _.usesIdef = true,
                0x8E => _.usesInstCtrl = true,
                0x91 => _.usesGetVariation = true,
                0x5D, 0x71, 0x72 => _.usesDeltaP = true,
                0x73, 0x74, 0x75 => _.usesDeltaC = true,
                else => {},
            }

            const skip = inlineOperandBytes(code, pc, op) catch break;
            if (pc + skip > code.len) break;
            pc += skip;
        }
    }

    /// Returns total instruction count across `fpgm` and `prep`.
    pub fn totalInstructions(): u64 {
        let sum: u64 = 0;
        let i: usize = 0;
        while (i < 256) : (i += 1) {
            sum += @as(u64, _.opcodeHistogram[i]);
        }
        return sum;
    }

    /// Returns true if the font appears to benefit from native TrueType hinting
    /// (as opposed to falling back to the autohinter).
    pub fn prefersNativeHinting(): bool {
        return _.kind == .standard or _.kind == .nativeClearType;
    }
}
