// TrueType bytecode disassembler, static analyzer, and VM execution tracer.
//
// Companion to `skrifa::outline::glyf::hint::engine` for debugging, verification,
// and static validation of `fpgm` / `prep` / `glyf` programs.

const std = @import("std");
import { HintError } from "../../error.cp";
import { inlineOperandBytes } from "./ops_arith.cp";

// ============================================================================
// Opcode Mnemonic Table (0x00 .. 0xFF)
// ============================================================================

/// Returns the canonical OpenType TrueType instruction mnemonic for `opcode`.
pub fn opcodeMnemonic(opcode: u8): []const u8 {
    return switch (opcode) {
        0x00 => "SVTCA[y]",
        0x01 => "SVTCA[x]",
        0x02 => "SPVTCA[y]",
        0x03 => "SPVTCA[x]",
        0x04 => "SFVTCA[y]",
        0x05 => "SFVTCA[x]",
        0x06 => "SPVTL[0]",
        0x07 => "SPVTL[1]",
        0x08 => "SFVTL[0]",
        0x09 => "SFVTL[1]",
        0x0A => "SPVFS",
        0x0B => "SFVFS",
        0x0C => "GPV",
        0x0D => "GFV",
        0x0E => "SFVTPV",
        0x0F => "ISECT",
        0x10 => "SRP0",
        0x11 => "SRP1",
        0x12 => "SRP2",
        0x13 => "SZP0",
        0x14 => "SZP1",
        0x15 => "SZP2",
        0x16 => "SZPS",
        0x17 => "SLOOP",
        0x18 => "RTG",
        0x19 => "RTHG",
        0x1A => "SMD",
        0x1B => "ELSE",
        0x1C => "JMPR",
        0x1D => "SCVTCI",
        0x1E => "SSWCI",
        0x1F => "SSW",
        0x20 => "DUP",
        0x21 => "POP",
        0x22 => "CLEAR",
        0x23 => "SWAP",
        0x24 => "DEPTH",
        0x25 => "CINDEX",
        0x26 => "MINDEX",
        0x27 => "ALIGNPTS",
        0x29 => "UTP",
        0x2A => "LOOPCALL",
        0x2B => "CALL",
        0x2C => "FDEF",
        0x2D => "ENDF",
        0x2E => "MDAP[0]",
        0x2F => "MDAP[1]",
        0x30 => "IUP[y]",
        0x31 => "IUP[x]",
        0x32 => "SHP[0]",
        0x33 => "SHP[1]",
        0x34 => "SHC[0]",
        0x35 => "SHC[1]",
        0x36 => "SHZ[0]",
        0x37 => "SHZ[1]",
        0x38 => "SHPIX",
        0x39 => "IP",
        0x3A => "MSIRP[0]",
        0x3B => "MSIRP[1]",
        0x3C => "ALIGNRP",
        0x3D => "RTDG",
        0x3E => "MIAP[0]",
        0x3F => "MIAP[1]",
        0x40 => "NPUSHB",
        0x41 => "NPUSHW",
        0x42 => "WS",
        0x43 => "RS",
        0x44 => "WCVTP",
        0x45 => "RCVT",
        0x46 => "GC[0]",
        0x47 => "GC[1]",
        0x48 => "SCFS",
        0x49 => "MD[0]",
        0x4A => "MD[1]",
        0x4B => "MPPEM",
        0x4C => "MPS",
        0x4D => "FLIPON",
        0x4E => "FLIPOFF",
        0x4F => "DEBUG",
        0x50 => "LT",
        0x51 => "LTEQ",
        0x52 => "GT",
        0x53 => "GTEQ",
        0x54 => "EQ",
        0x55 => "NEQ",
        0x56 => "ODD",
        0x57 => "EVEN",
        0x58 => "IF",
        0x59 => "EIF",
        0x5A => "AND",
        0x5B => "OR",
        0x5C => "NOT",
        0x5D => "DELTAP1",
        0x5E => "SDB",
        0x5F => "SDS",
        0x60 => "ADD",
        0x61 => "SUB",
        0x62 => "DIV",
        0x63 => "MUL",
        0x64 => "ABS",
        0x65 => "NEG",
        0x66 => "FLOOR",
        0x67 => "CEILING",
        0x68 => "ROUND[00]",
        0x69 => "ROUND[01]",
        0x6A => "ROUND[10]",
        0x6B => "ROUND[11]",
        0x6C => "NROUND[00]",
        0x6D => "NROUND[01]",
        0x6E => "NROUND[10]",
        0x6F => "NROUND[11]",
        0x70 => "WCVTF",
        0x71 => "DELTAP2",
        0x72 => "DELTAP3",
        0x73 => "DELTAC1",
        0x74 => "DELTAC2",
        0x75 => "DELTAC3",
        0x76 => "SROUND",
        0x77 => "S45ROUND",
        0x78 => "JROT",
        0x79 => "JROF",
        0x7A => "ROFF",
        0x7C => "RUTG",
        0x7D => "RDTG",
        0x7E => "SANGW",
        0x7F => "AA",
        0x80 => "FLIPPT",
        0x81 => "FLIPRGON",
        0x82 => "FLIPRGOFF",
        0x85 => "SCANCTRL",
        0x86 => "SDPVTL[0]",
        0x87 => "SDPVTL[1]",
        0x88 => "GETINFO",
        0x89 => "IDEF",
        0x8A => "ROLL",
        0x8B => "MAX",
        0x8C => "MIN",
        0x8D => "SCANTYPE",
        0x8E => "INSTCTRL",
        0x91 => "GETVARIATION",
        0x92 => "GETDATA",
        0xB0 => "PUSHB[0]",
        0xB1 => "PUSHB[1]",
        0xB2 => "PUSHB[2]",
        0xB3 => "PUSHB[3]",
        0xB4 => "PUSHB[4]",
        0xB5 => "PUSHB[5]",
        0xB6 => "PUSHB[6]",
        0xB7 => "PUSHB[7]",
        0xB8 => "PUSHW[0]",
        0xB9 => "PUSHW[1]",
        0xBA => "PUSHW[2]",
        0xBB => "PUSHW[3]",
        0xBC => "PUSHW[4]",
        0xBD => "PUSHW[5]",
        0xBE => "PUSHW[6]",
        0xBF => "PUSHW[7]",
        else => if (opcode >= 0xC0 and opcode <= 0xDF)
            "MDRP"
        else if (opcode >= 0xE0)
            "MIRP"
        else
            "UNKNOWN",
    };
}

// ============================================================================
// ProgramStats — Static Analysis of TrueType Bytecode
// ============================================================================

/// Summary statistics extracted by statically scanning a TrueType bytecode stream.
pub struct ProgramStats {
    /// Total number of decoded instructions.
    instructionCount: usize,
    /// Number of `FDEF` definitions encountered.
    fdefCount: usize,
    /// Number of `IDEF` definitions encountered.
    idefCount: usize,
    /// Number of `CALL` / `LOOPCALL` invocations.
    callCount: usize,
    /// Number of `IF` blocks.
    ifCount: usize,
    /// Maximum nesting depth of `IF`..`EIF` blocks.
    maxIfDepth: usize,
    /// Number of `IUP[x]` / `IUP[y]` instructions.
    iupCount: usize,
    /// Number of `DELTAP` / `DELTAC` instructions.
    deltaCount: usize,
    /// True if all `IF`/`EIF` and `FDEF`/`ENDF` blocks are balanced and no push is truncated.
    isBalanced: bool,

    /// Statically analyzes `bytecode` without executing it.
    pub static fn analyze(bytecode: []const u8): ProgramStats {
        let stats = ProgramStats {
            .instructionCount = 0,
            .fdefCount = 0,
            .idefCount = 0,
            .callCount = 0,
            .ifCount = 0,
            .maxIfDepth = 0,
            .iupCount = 0,
            .deltaCount = 0,
            .isBalanced = true,
        };
        let pc: usize = 0;
        let ifDepth: usize = 0;
        let inDef = false;

        while (pc < bytecode.len) {
            const op = bytecode[pc];
            pc += 1;
            stats.instructionCount += 1;

            const skip = inlineOperandBytes(bytecode, pc, op) catch {
                stats.isBalanced = false;
                break;
            };
            if (pc + skip > bytecode.len) {
                stats.isBalanced = false;
                break;
            }
            pc += skip;

            switch (op) {
                0x2C => {
                    stats.fdefCount += 1;
                    if (inDef) stats.isBalanced = false;
                    inDef = true;
                },
                0x89 => {
                    stats.idefCount += 1;
                    if (inDef) stats.isBalanced = false;
                    inDef = true;
                },
                0x2D => {
                    if (!inDef) stats.isBalanced = false;
                    inDef = false;
                },
                0x2A, 0x2B => stats.callCount += 1,
                0x58 => {
                    stats.ifCount += 1;
                    ifDepth += 1;
                    if (ifDepth > stats.maxIfDepth) stats.maxIfDepth = ifDepth;
                },
                0x59 => {
                    if (ifDepth == 0) {
                        stats.isBalanced = false;
                    } else {
                        ifDepth -= 1;
                    }
                },
                0x30, 0x31 => stats.iupCount += 1,
                0x5D, 0x71, 0x72, 0x73, 0x74, 0x75 => stats.deltaCount += 1,
                else => {},
            }
        }

        if (ifDepth != 0 or inDef) {
            stats.isBalanced = false;
        }
        return stats;
    }
}

/// Disassembles `bytecode` into a human-readable multi-line listing.
pub fn disassembleBytecode(allocator: std.mem.Allocator, bytecode: []const u8): ([]u8)! {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    let tmp: [96]u8 = undefined;

    let pc: usize = 0;
    while (pc < bytecode.len) {
        const startPc = pc;
        const op = bytecode[pc];
        pc += 1;
        const mnem = opcodeMnemonic(op);
        const header = std.fmt.bufPrint(&tmp, "{x:0>4}: {s}", .{ startPc, mnem }) catch "";
        try out.appendSlice(allocator, header);

        const skip = inlineOperandBytes(bytecode, pc, op) catch 0;
        if (skip > 0 and pc + skip <= bytecode.len) {
            const info = std.fmt.bufPrint(&tmp, " (+{d} bytes)", .{skip}) catch "";
            try out.appendSlice(allocator, info);
            pc += skip;
        }
        try out.append(allocator, '\n');
    }
    return out.toOwnedSlice(allocator);
}
