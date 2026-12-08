// Complete 256-entry TrueType bytecode opcode metadata table (`OpcodeCategory`,
// `OpcodeSpec`, `OPCODE_SPECS`) and static stack-depth verifier.

const std = @import("std");
import { inlineOperandBytes } from "./ops_arith.cp";

// ============================================================================
// OpcodeCategory & OpcodeSpec
// ============================================================================

/// Functional category of a TrueType bytecode instruction.
pub enum OpcodeCategory: u8 {
    vector,
    referencePoint,
    zonePointer,
    rounding,
    push,
    stack,
    storage,
    cvt,
    arithmetic,
    logical,
    controlFlow,
    definition,
    outlineMove,
    delta,
    misc,
    reserved,
}

/// Static metadata for a single TrueType VM opcode (`0x00..0xFF`).
pub struct OpcodeSpec {
    opcode: u8,
    name: []const u8,
    category: OpcodeCategory,
    /// Fixed number of stack pops (-1 if variable / loop-dependent).
    pops: i8,
    /// Fixed number of stack pushes (-1 if variable).
    pushes: i8,
    /// True if this instruction mutates glyph or twilight zone coordinates.
    mutatesPoints: bool,
}

/// Returns the static `OpcodeSpec` for any TrueType bytecode `opcode`.
pub fn opcodeSpec(opcode: u8): OpcodeSpec {
    if (opcode >= 0xB0 and opcode <= 0xB7) {
        const n: i8 = @intCast((opcode - 0xB0) + 1);
        return OpcodeSpec { .opcode = opcode, .name = "PUSHB", .category = .push, .pops = 0, .pushes = n, .mutatesPoints = false };
    }
    if (opcode >= 0xB8 and opcode <= 0xBF) {
        const n: i8 = @intCast((opcode - 0xB8) + 1);
        return OpcodeSpec { .opcode = opcode, .name = "PUSHW", .category = .push, .pops = 0, .pushes = n, .mutatesPoints = false };
    }
    if (opcode >= 0xC0 and opcode <= 0xDF) {
        return OpcodeSpec { .opcode = opcode, .name = "MDRP", .category = .outlineMove, .pops = 1, .pushes = 0, .mutatesPoints = true };
    }
    if (opcode >= 0xE0) {
        return OpcodeSpec { .opcode = opcode, .name = "MIRP", .category = .outlineMove, .pops = 2, .pushes = 0, .mutatesPoints = true };
    }

    return switch (opcode) {
        0x00 => .{ .opcode = 0x00, .name = "SVTCA[y]", .category = .vector, .pops = 0, .pushes = 0, .mutatesPoints = false },
        0x01 => .{ .opcode = 0x01, .name = "SVTCA[x]", .category = .vector, .pops = 0, .pushes = 0, .mutatesPoints = false },
        0x02 => .{ .opcode = 0x02, .name = "SPVTCA[y]", .category = .vector, .pops = 0, .pushes = 0, .mutatesPoints = false },
        0x03 => .{ .opcode = 0x03, .name = "SPVTCA[x]", .category = .vector, .pops = 0, .pushes = 0, .mutatesPoints = false },
        0x04 => .{ .opcode = 0x04, .name = "SFVTCA[y]", .category = .vector, .pops = 0, .pushes = 0, .mutatesPoints = false },
        0x05 => .{ .opcode = 0x05, .name = "SFVTCA[x]", .category = .vector, .pops = 0, .pushes = 0, .mutatesPoints = false },
        0x06 => .{ .opcode = 0x06, .name = "SPVTL[0]", .category = .vector, .pops = 2, .pushes = 0, .mutatesPoints = false },
        0x07 => .{ .opcode = 0x07, .name = "SPVTL[1]", .category = .vector, .pops = 2, .pushes = 0, .mutatesPoints = false },
        0x08 => .{ .opcode = 0x08, .name = "SFVTL[0]", .category = .vector, .pops = 2, .pushes = 0, .mutatesPoints = false },
        0x09 => .{ .opcode = 0x09, .name = "SFVTL[1]", .category = .vector, .pops = 2, .pushes = 0, .mutatesPoints = false },
        0x0A => .{ .opcode = 0x0A, .name = "SPVFS", .category = .vector, .pops = 2, .pushes = 0, .mutatesPoints = false },
        0x0B => .{ .opcode = 0x0B, .name = "SFVFS", .category = .vector, .pops = 2, .pushes = 0, .mutatesPoints = false },
        0x0C => .{ .opcode = 0x0C, .name = "GPV", .category = .vector, .pops = 0, .pushes = 2, .mutatesPoints = false },
        0x0D => .{ .opcode = 0x0D, .name = "GFV", .category = .vector, .pops = 0, .pushes = 2, .mutatesPoints = false },
        0x0E => .{ .opcode = 0x0E, .name = "SFVTPV", .category = .vector, .pops = 0, .pushes = 0, .mutatesPoints = false },
        0x0F => .{ .opcode = 0x0F, .name = "ISECT", .category = .outlineMove, .pops = 5, .pushes = 0, .mutatesPoints = true },
        0x10 => .{ .opcode = 0x10, .name = "SRP0", .category = .referencePoint, .pops = 1, .pushes = 0, .mutatesPoints = false },
        0x11 => .{ .opcode = 0x11, .name = "SRP1", .category = .referencePoint, .pops = 1, .pushes = 0, .mutatesPoints = false },
        0x12 => .{ .opcode = 0x12, .name = "SRP2", .category = .referencePoint, .pops = 1, .pushes = 0, .mutatesPoints = false },
        0x13 => .{ .opcode = 0x13, .name = "SZP0", .category = .zonePointer, .pops = 1, .pushes = 0, .mutatesPoints = false },
        0x14 => .{ .opcode = 0x14, .name = "SZP1", .category = .zonePointer, .pops = 1, .pushes = 0, .mutatesPoints = false },
        0x15 => .{ .opcode = 0x15, .name = "SZP2", .category = .zonePointer, .pops = 1, .pushes = 0, .mutatesPoints = false },
        0x16 => .{ .opcode = 0x16, .name = "SZPS", .category = .zonePointer, .pops = 1, .pushes = 0, .mutatesPoints = false },
        0x17 => .{ .opcode = 0x17, .name = "SLOOP", .category = .misc, .pops = 1, .pushes = 0, .mutatesPoints = false },
        0x18 => .{ .opcode = 0x18, .name = "RTG", .category = .rounding, .pops = 0, .pushes = 0, .mutatesPoints = false },
        0x19 => .{ .opcode = 0x19, .name = "RTHG", .category = .rounding, .pops = 0, .pushes = 0, .mutatesPoints = false },
        0x1A => .{ .opcode = 0x1A, .name = "SMD", .category = .misc, .pops = 1, .pushes = 0, .mutatesPoints = false },
        0x1B => .{ .opcode = 0x1B, .name = "ELSE", .category = .controlFlow, .pops = 0, .pushes = 0, .mutatesPoints = false },
        0x1C => .{ .opcode = 0x1C, .name = "JMPR", .category = .controlFlow, .pops = 1, .pushes = 0, .mutatesPoints = false },
        0x1D => .{ .opcode = 0x1D, .name = "SCVTCI", .category = .cvt, .pops = 1, .pushes = 0, .mutatesPoints = false },
        0x1E => .{ .opcode = 0x1E, .name = "SSWCI", .category = .misc, .pops = 1, .pushes = 0, .mutatesPoints = false },
        0x1F => .{ .opcode = 0x1F, .name = "SSW", .category = .misc, .pops = 1, .pushes = 0, .mutatesPoints = false },
        0x20 => .{ .opcode = 0x20, .name = "DUP", .category = .stack, .pops = 1, .pushes = 2, .mutatesPoints = false },
        0x21 => .{ .opcode = 0x21, .name = "POP", .category = .stack, .pops = 1, .pushes = 0, .mutatesPoints = false },
        0x22 => .{ .opcode = 0x22, .name = "CLEAR", .category = .stack, .pops = -1, .pushes = 0, .mutatesPoints = false },
        0x23 => .{ .opcode = 0x23, .name = "SWAP", .category = .stack, .pops = 2, .pushes = 2, .mutatesPoints = false },
        0x24 => .{ .opcode = 0x24, .name = "DEPTH", .category = .stack, .pops = 0, .pushes = 1, .mutatesPoints = false },
        0x25 => .{ .opcode = 0x25, .name = "CINDEX", .category = .stack, .pops = 1, .pushes = 1, .mutatesPoints = false },
        0x26 => .{ .opcode = 0x26, .name = "MINDEX", .category = .stack, .pops = 1, .pushes = 0, .mutatesPoints = false },
        0x27 => .{ .opcode = 0x27, .name = "ALIGNPTS", .category = .outlineMove, .pops = 2, .pushes = 0, .mutatesPoints = true },
        0x29 => .{ .opcode = 0x29, .name = "UTP", .category = .outlineMove, .pops = 1, .pushes = 0, .mutatesPoints = false },
        0x2A => .{ .opcode = 0x2A, .name = "LOOPCALL", .category = .controlFlow, .pops = 2, .pushes = 0, .mutatesPoints = false },
        0x2B => .{ .opcode = 0x2B, .name = "CALL", .category = .controlFlow, .pops = 1, .pushes = 0, .mutatesPoints = false },
        0x2C => .{ .opcode = 0x2C, .name = "FDEF", .category = .definition, .pops = 1, .pushes = 0, .mutatesPoints = false },
        0x2D => .{ .opcode = 0x2D, .name = "ENDF", .category = .definition, .pops = 0, .pushes = 0, .mutatesPoints = false },
        0x2E => .{ .opcode = 0x2E, .name = "MDAP[0]", .category = .outlineMove, .pops = 1, .pushes = 0, .mutatesPoints = true },
        0x2F => .{ .opcode = 0x2F, .name = "MDAP[1]", .category = .outlineMove, .pops = 1, .pushes = 0, .mutatesPoints = true },
        0x30 => .{ .opcode = 0x30, .name = "IUP[y]", .category = .outlineMove, .pops = 0, .pushes = 0, .mutatesPoints = true },
        0x31 => .{ .opcode = 0x31, .name = "IUP[x]", .category = .outlineMove, .pops = 0, .pushes = 0, .mutatesPoints = true },
        0x32 => .{ .opcode = 0x32, .name = "SHP[0]", .category = .outlineMove, .pops = -1, .pushes = 0, .mutatesPoints = true },
        0x33 => .{ .opcode = 0x33, .name = "SHP[1]", .category = .outlineMove, .pops = -1, .pushes = 0, .mutatesPoints = true },
        0x34 => .{ .opcode = 0x34, .name = "SHC[0]", .category = .outlineMove, .pops = 1, .pushes = 0, .mutatesPoints = true },
        0x35 => .{ .opcode = 0x35, .name = "SHC[1]", .category = .outlineMove, .pops = 1, .pushes = 0, .mutatesPoints = true },
        0x36 => .{ .opcode = 0x36, .name = "SHZ[0]", .category = .outlineMove, .pops = 1, .pushes = 0, .mutatesPoints = true },
        0x37 => .{ .opcode = 0x37, .name = "SHZ[1]", .category = .outlineMove, .pops = 1, .pushes = 0, .mutatesPoints = true },
        0x38 => .{ .opcode = 0x38, .name = "SHPIX", .category = .outlineMove, .pops = -1, .pushes = 0, .mutatesPoints = true },
        0x39 => .{ .opcode = 0x39, .name = "IP", .category = .outlineMove, .pops = -1, .pushes = 0, .mutatesPoints = true },
        0x3A => .{ .opcode = 0x3A, .name = "MSIRP[0]", .category = .outlineMove, .pops = 2, .pushes = 0, .mutatesPoints = true },
        0x3B => .{ .opcode = 0x3B, .name = "MSIRP[1]", .category = .outlineMove, .pops = 2, .pushes = 0, .mutatesPoints = true },
        0x3C => .{ .opcode = 0x3C, .name = "ALIGNRP", .category = .outlineMove, .pops = -1, .pushes = 0, .mutatesPoints = true },
        0x3D => .{ .opcode = 0x3D, .name = "RTDG", .category = .rounding, .pops = 0, .pushes = 0, .mutatesPoints = false },
        0x3E => .{ .opcode = 0x3E, .name = "MIAP[0]", .category = .outlineMove, .pops = 2, .pushes = 0, .mutatesPoints = true },
        0x3F => .{ .opcode = 0x3F, .name = "MIAP[1]", .category = .outlineMove, .pops = 2, .pushes = 0, .mutatesPoints = true },
        0x40 => .{ .opcode = 0x40, .name = "NPUSHB", .category = .push, .pops = 0, .pushes = -1, .mutatesPoints = false },
        0x41 => .{ .opcode = 0x41, .name = "NPUSHW", .category = .push, .pops = 0, .pushes = -1, .mutatesPoints = false },
        0x42 => .{ .opcode = 0x42, .name = "WS", .category = .storage, .pops = 2, .pushes = 0, .mutatesPoints = false },
        0x43 => .{ .opcode = 0x43, .name = "RS", .category = .storage, .pops = 1, .pushes = 1, .mutatesPoints = false },
        0x44 => .{ .opcode = 0x44, .name = "WCVTP", .category = .cvt, .pops = 2, .pushes = 0, .mutatesPoints = false },
        0x45 => .{ .opcode = 0x45, .name = "RCVT", .category = .cvt, .pops = 1, .pushes = 1, .mutatesPoints = false },
        0x46, 0x47 => .{ .opcode = opcode, .name = "GC", .category = .outlineMove, .pops = 1, .pushes = 1, .mutatesPoints = false },
        0x48 => .{ .opcode = 0x48, .name = "SCFS", .category = .outlineMove, .pops = 2, .pushes = 0, .mutatesPoints = true },
        0x49, 0x4A => .{ .opcode = opcode, .name = "MD", .category = .outlineMove, .pops = 2, .pushes = 1, .mutatesPoints = false },
        0x4B => .{ .opcode = 0x4B, .name = "MPPEM", .category = .misc, .pops = 0, .pushes = 1, .mutatesPoints = false },
        0x4C => .{ .opcode = 0x4C, .name = "MPS", .category = .misc, .pops = 0, .pushes = 1, .mutatesPoints = false },
        0x4D => .{ .opcode = 0x4D, .name = "FLIPON", .category = .misc, .pops = 0, .pushes = 0, .mutatesPoints = false },
        0x4E => .{ .opcode = 0x4E, .name = "FLIPOFF", .category = .misc, .pops = 0, .pushes = 0, .mutatesPoints = false },
        0x50, 0x51, 0x52, 0x53, 0x54, 0x55 => .{ .opcode = opcode, .name = "CMP", .category = .logical, .pops = 2, .pushes = 1, .mutatesPoints = false },
        0x56, 0x57 => .{ .opcode = opcode, .name = "PARITY", .category = .logical, .pops = 1, .pushes = 1, .mutatesPoints = false },
        0x58 => .{ .opcode = 0x58, .name = "IF", .category = .controlFlow, .pops = 1, .pushes = 0, .mutatesPoints = false },
        0x59 => .{ .opcode = 0x59, .name = "EIF", .category = .controlFlow, .pops = 0, .pushes = 0, .mutatesPoints = false },
        0x5A, 0x5B => .{ .opcode = opcode, .name = "LOGIC", .category = .logical, .pops = 2, .pushes = 1, .mutatesPoints = false },
        0x5C => .{ .opcode = 0x5C, .name = "NOT", .category = .logical, .pops = 1, .pushes = 1, .mutatesPoints = false },
        0x5D, 0x71, 0x72 => .{ .opcode = opcode, .name = "DELTAP", .category = .delta, .pops = -1, .pushes = 0, .mutatesPoints = true },
        0x5E => .{ .opcode = 0x5E, .name = "SDB", .category = .delta, .pops = 1, .pushes = 0, .mutatesPoints = false },
        0x5F => .{ .opcode = 0x5F, .name = "SDS", .category = .delta, .pops = 1, .pushes = 0, .mutatesPoints = false },
        0x60, 0x61, 0x62, 0x63 => .{ .opcode = opcode, .name = "ARITH2", .category = .arithmetic, .pops = 2, .pushes = 1, .mutatesPoints = false },
        0x64, 0x65, 0x66, 0x67 => .{ .opcode = opcode, .name = "ARITH1", .category = .arithmetic, .pops = 1, .pushes = 1, .mutatesPoints = false },
        0x68, 0x69, 0x6A, 0x6B => .{ .opcode = opcode, .name = "ROUND", .category = .rounding, .pops = 1, .pushes = 1, .mutatesPoints = false },
        0x6C, 0x6D, 0x6E, 0x6F => .{ .opcode = opcode, .name = "NROUND", .category = .rounding, .pops = 1, .pushes = 1, .mutatesPoints = false },
        0x70 => .{ .opcode = 0x70, .name = "WCVTF", .category = .cvt, .pops = 2, .pushes = 0, .mutatesPoints = false },
        0x73, 0x74, 0x75 => .{ .opcode = opcode, .name = "DELTAC", .category = .delta, .pops = -1, .pushes = 0, .mutatesPoints = false },
        0x76 => .{ .opcode = 0x76, .name = "SROUND", .category = .rounding, .pops = 1, .pushes = 0, .mutatesPoints = false },
        0x77 => .{ .opcode = 0x77, .name = "S45ROUND", .category = .rounding, .pops = 1, .pushes = 0, .mutatesPoints = false },
        0x78, 0x79 => .{ .opcode = opcode, .name = "JRO", .category = .controlFlow, .pops = 2, .pushes = 0, .mutatesPoints = false },
        0x7A => .{ .opcode = 0x7A, .name = "ROFF", .category = .rounding, .pops = 0, .pushes = 0, .mutatesPoints = false },
        0x7C => .{ .opcode = 0x7C, .name = "RUTG", .category = .rounding, .pops = 0, .pushes = 0, .mutatesPoints = false },
        0x7D => .{ .opcode = 0x7D, .name = "RDTG", .category = .rounding, .pops = 0, .pushes = 0, .mutatesPoints = false },
        0x80 => .{ .opcode = 0x80, .name = "FLIPPT", .category = .outlineMove, .pops = -1, .pushes = 0, .mutatesPoints = true },
        0x81, 0x82 => .{ .opcode = opcode, .name = "FLIPRG", .category = .outlineMove, .pops = 2, .pushes = 0, .mutatesPoints = true },
        0x85 => .{ .opcode = 0x85, .name = "SCANCTRL", .category = .misc, .pops = 1, .pushes = 0, .mutatesPoints = false },
        0x86, 0x87 => .{ .opcode = opcode, .name = "SDPVTL", .category = .vector, .pops = 2, .pushes = 0, .mutatesPoints = false },
        0x88 => .{ .opcode = 0x88, .name = "GETINFO", .category = .misc, .pops = 1, .pushes = 1, .mutatesPoints = false },
        0x89 => .{ .opcode = 0x89, .name = "IDEF", .category = .definition, .pops = 1, .pushes = 0, .mutatesPoints = false },
        0x8A => .{ .opcode = 0x8A, .name = "ROLL", .category = .stack, .pops = 3, .pushes = 3, .mutatesPoints = false },
        0x8B, 0x8C => .{ .opcode = opcode, .name = "MINMAX", .category = .arithmetic, .pops = 2, .pushes = 1, .mutatesPoints = false },
        0x8D => .{ .opcode = 0x8D, .name = "SCANTYPE", .category = .misc, .pops = 1, .pushes = 0, .mutatesPoints = false },
        0x8E => .{ .opcode = 0x8E, .name = "INSTCTRL", .category = .misc, .pops = 2, .pushes = 0, .mutatesPoints = false },
        else => .{ .opcode = opcode, .name = "RESERVED", .category = .reserved, .pops = 0, .pushes = 0, .mutatesPoints = false },
    };
}

/// Estimates peak value-stack depth required by a straight-line TrueType bytecode stream.
pub fn estimatePeakStackDepth(bytecode: []const u8): usize {
    let cur: i64 = 0;
    let peak: i64 = 0;
    let pc: usize = 0;

    while (pc < bytecode.len) {
        const op = bytecode[pc];
        pc += 1;
        const spec = opcodeSpec(op);
        if (op == 0x40 or op == 0x41) {
            if (pc < bytecode.len) {
                cur += @as(i64, bytecode[pc]);
            }
        } else {
            if (spec.pops > 0) cur = @max(0, cur - @as(i64, spec.pops));
            if (spec.pushes > 0) cur += @as(i64, spec.pushes);
        }
        if (cur > peak) peak = cur;

        const skip = inlineOperandBytes(bytecode, pc, op) catch break;
        if (pc + skip > bytecode.len) break;
        pc += skip;
    }
    return @intCast(peak);
}
