// TrueType VM arithmetic, logical, comparison, stack, push, CVT, storage,
// rounding, and control-flow opcodes.
//
// Ported from `skrifa::outline::glyf::hint::engine::{arith, logical, stack,
// data, cvt, storage, round, control_flow, definition, misc}` (crates.io/skrifa@0.50.0).

const std = @import("std");
import { HintError } from "../../error.cp";
import { ValueStack } from "./value_stack.cp";
import { ProgramState, CallRecord } from "./call_stack.cp";
import { GraphicsState } from "./graphics.cp";
import { Cvt, Storage, DefinitionMap } from "./cvt.cp";
import { mul26Dot6, div26Dot6, mulFix, floor26Dot6, ceil26Dot6, absI32 } from "./math.cp";

// ============================================================================
// Bytecode Skipping Helper (for IF / ELSE / FDEF / IDEF)
// ============================================================================

/// Returns the number of inline operand bytes that follow `opcode` in the
/// bytecode stream (handling NPUSHB, NPUSHW, PUSHB[0..7], PUSHW[0..7]).
pub fn inlineOperandBytes(code: []const u8, pcAfterOpcode: usize, opcode: u8): usize! {
    if (opcode == 0x40) {
        // NPUSHB: 1 count byte + N bytes
        if (pcAfterOpcode >= code.len) return HintError.InvalidOpcode;
        const n = @as(usize, code[pcAfterOpcode]);
        return 1 + n;
    } else if (opcode == 0x41) {
        // NPUSHW: 1 count byte + 2*N bytes
        if (pcAfterOpcode >= code.len) return HintError.InvalidOpcode;
        const n = @as(usize, code[pcAfterOpcode]);
        return 1 + n * 2;
    } else if (opcode >= 0xB0 and opcode <= 0xB7) {
        // PUSHB[0..7]: (opcode - 0xB0 + 1) bytes
        return @as(usize, opcode - 0xB0) + 1;
    } else if (opcode >= 0xB8 and opcode <= 0xBF) {
        // PUSHW[0..7]: 2 * (opcode - 0xB8 + 1) bytes
        return (@as(usize, opcode - 0xB8) + 1) * 2;
    }
    return 0;
}

/// Skips forward in `prog` from an `IF` (when condition is false) or `ELSE`
/// until the matching `ELSE` (if `stopAtElse == true`) or `EIF`, properly
/// tracking nested `IF`..`EIF` blocks and skipping inline push payloads.
pub fn skipConditionalBranch(prog: *ProgramState, stopAtElse: bool): void! {
    let nesting: usize = 0;
    const code = prog.currentBytecode();
    while (prog.pc < prog.endPc and prog.pc < code.len) {
        const op = code[prog.pc];
        prog.pc += 1;
        const skip = try inlineOperandBytes(code, prog.pc, op);
        if (prog.pc + skip > prog.endPc) return HintError.InvalidOpcode;
        prog.pc += skip;

        if (op == 0x58) {
            // IF
            nesting += 1;
        } else if (op == 0x1B) {
            // ELSE
            if (nesting == 0 and stopAtElse) {
                return;
            }
        } else if (op == 0x59) {
            // EIF
            if (nesting == 0) {
                return;
            }
            nesting -= 1;
        }
    }
    return HintError.UnmatchedConditional;
}

/// Scans forward from `FDEF` or `IDEF` until matching `ENDF` (0x2D),
/// returning the `endPc` (pointing right after `ENDF`).
pub fn scanFunctionBodyEnd(prog: *ProgramState): usize! {
    const code = prog.currentBytecode();
    while (prog.pc < prog.endPc and prog.pc < code.len) {
        const op = code[prog.pc];
        prog.pc += 1;
        const skip = try inlineOperandBytes(code, prog.pc, op);
        if (prog.pc + skip > prog.endPc) return HintError.InvalidOpcode;
        prog.pc += skip;

        if (op == 0x2C or op == 0x89) {
            // Nested FDEF or IDEF is illegal
            return HintError.NestedDefinition;
        }
        if (op == 0x2D) {
            // ENDF
            return prog.pc;
        }
    }
    return HintError.InvalidOpcode;
}

// ============================================================================
// Push Instructions (NPUSHB, NPUSHW, PUSHB, PUSHW)
// ============================================================================

/// Executes `NPUSHB` (0x40), `NPUSHW` (0x41), `PUSHB[0..7]` (0xB0..0xB7),
/// and `PUSHW[0..7]` (0xB8..0xBF).
pub fn execPush(opcode: u8, prog: *ProgramState, stack: *ValueStack): void! {
    if (opcode == 0x40) {
        const count = try prog.readByte();
        let i: usize = 0;
        while (i < count) : (i += 1) {
            const b = try prog.readByte();
            try stack.push(@as(i32, b));
        }
    } else if (opcode == 0x41) {
        const count = try prog.readByte();
        let i: usize = 0;
        while (i < count) : (i += 1) {
            const w = try prog.readI16();
            try stack.push(@as(i32, w));
        }
    } else if (opcode >= 0xB0 and opcode <= 0xB7) {
        const count = @as(usize, opcode - 0xB0) + 1;
        let i: usize = 0;
        while (i < count) : (i += 1) {
            const b = try prog.readByte();
            try stack.push(@as(i32, b));
        }
    } else if (opcode >= 0xB8 and opcode <= 0xBF) {
        const count = @as(usize, opcode - 0xB8) + 1;
        let i: usize = 0;
        while (i < count) : (i += 1) {
            const w = try prog.readI16();
            try stack.push(@as(i32, w));
        }
    }
}

// ============================================================================
// Arithmetic, Logical, Comparison & Rounding Opcodes
// ============================================================================

/// Executes arithmetic, logical, comparison, stack, CVT, storage, rounding,
/// and control-flow opcodes. Returns `true` if `opcode` was handled here,
/// or `false` if it belongs to graphics/outline opcodes.
pub fn execCoreOpcode(
    opcode: u8,
    opcodePc: usize,
    prog: *ProgramState,
    stack: *ValueStack,
    gs: *GraphicsState,
    cvt: *Cvt,
    storage: *Storage,
    fdefs: *DefinitionMap,
    idefs: *DefinitionMap,
): bool! {
    // Push instructions
    if (opcode == 0x40 or opcode == 0x41 or (opcode >= 0xB0 and opcode <= 0xBF)) {
        try execPush(opcode, prog, stack);
        return true;
    }

    switch (opcode) {
        // ---- Stack manipulation ----
        0x20 => {
            // DUP
            try stack.dup();
        },
        0x21 => {
            // POP
            * = try stack.pop();
        },
        0x22 => {
            // CLEAR
            stack.clear();
        },
        0x23 => {
            // SWAP
            try stack.swap();
        },
        0x24 => {
            // DEPTH
            try stack.pushDepth();
        },
        0x25 => {
            // CINDEX
            try stack.copyIndex();
        },
        0x26 => {
            // MINDEX
            try stack.moveIndex();
        },
        0x8A => {
            // ROLL
            try stack.roll();
        },

        // ---- Arithmetic ----
        0x60 => {
            // ADD
            const b = try stack.pop();
            const a = try stack.pop();
            try stack.push(a +% b);
        },
        0x61 => {
            // SUB
            const b = try stack.pop();
            const a = try stack.pop();
            try stack.push(a -% b);
        },
        0x62 => {
            // DIV
            const b = try stack.pop();
            const a = try stack.pop();
            if (b == 0) return HintError.DivisionByZero;
            try stack.push(div26Dot6(a, b));
        },
        0x63 => {
            // MUL
            const b = try stack.pop();
            const a = try stack.pop();
            try stack.push(mul26Dot6(a, b));
        },
        0x64 => {
            // ABS
            const a = try stack.pop();
            try stack.push(absI32(a));
        },
        0x65 => {
            // NEG
            const a = try stack.pop();
            try stack.push(0 -% a);
        },
        0x66 => {
            // FLOOR
            const a = try stack.pop();
            try stack.push(floor26Dot6(a));
        },
        0x67 => {
            // CEILING
            const a = try stack.pop();
            try stack.push(ceil26Dot6(a));
        },
        0x8B => {
            // MAX
            const b = try stack.pop();
            const a = try stack.pop();
            try stack.push(if (a > b) a else b);
        },
        0x8C => {
            // MIN
            const b = try stack.pop();
            const a = try stack.pop();
            try stack.push(if (a < b) a else b);
        },

        // ---- Rounding & No-Rounding ----
        0x68, 0x69, 0x6A, 0x6B => {
            // ROUND[00..11]
            const a = try stack.pop();
            try stack.push(gs.roundState.round(a, 0));
        },
        0x6C, 0x6D, 0x6E, 0x6F => {
            // NROUND[00..11]
            const a = try stack.pop();
            try stack.push(a);
        },
        0x18 => gs.roundState.mode = .toGrid,       // RTG
        0x19 => gs.roundState.mode = .toHalfGrid,   // RTHG
        0x3D => gs.roundState.mode = .toDoubleGrid, // RTDG
        0x7C => gs.roundState.mode = .upToGrid,     // RUTG
        0x7D => gs.roundState.mode = .downToGrid,   // RDTG
        0x7A => gs.roundState.mode = .off,          // ROFF
        0x76 => {
            // SROUND
            const sel = try stack.pop();
            gs.roundState.setSuper(sel);
        },
        0x77 => {
            // S45ROUND
            const sel = try stack.pop();
            gs.roundState.setSuper45(sel);
        },

        // ---- Comparison & Logical ----
        0x50 => {
            // LT
            const b = try stack.pop();
            const a = try stack.pop();
            try stack.push(if (a < b) 1 else 0);
        },
        0x51 => {
            // LTEQ
            const b = try stack.pop();
            const a = try stack.pop();
            try stack.push(if (a <= b) 1 else 0);
        },
        0x52 => {
            // GT
            const b = try stack.pop();
            const a = try stack.pop();
            try stack.push(if (a > b) 1 else 0);
        },
        0x53 => {
            // GTEQ
            const b = try stack.pop();
            const a = try stack.pop();
            try stack.push(if (a >= b) 1 else 0);
        },
        0x54 => {
            // EQ
            const b = try stack.pop();
            const a = try stack.pop();
            try stack.push(if (a == b) 1 else 0);
        },
        0x55 => {
            // NEQ
            const b = try stack.pop();
            const a = try stack.pop();
            try stack.push(if (a != b) 1 else 0);
        },
        0x56 => {
            // ODD
            const a = try stack.pop();
            const r = gs.roundState.round(a, 0);
            try stack.push(if ((r & 64) != 0) 1 else 0);
        },
        0x57 => {
            // EVEN
            const a = try stack.pop();
            const r = gs.roundState.round(a, 0);
            try stack.push(if ((r & 64) == 0) 1 else 0);
        },
        0x5A => {
            // AND
            const b = try stack.pop();
            const a = try stack.pop();
            try stack.push(if (a != 0 and b != 0) 1 else 0);
        },
        0x5B => {
            // OR
            const b = try stack.pop();
            const a = try stack.pop();
            try stack.push(if (a != 0 or b != 0) 1 else 0);
        },
        0x5C => {
            // NOT
            const a = try stack.pop();
            try stack.push(if (a == 0) 1 else 0);
        },

        // ---- Control Flow ----
        0x58 => {
            // IF
            const cond = try stack.pop();
            if (cond == 0) {
                try skipConditionalBranch(prog, true);
            }
        },
        0x1B => {
            // ELSE (reached after true branch completed)
            try skipConditionalBranch(prog, false);
        },
        0x59 => {
            // EIF (no-op)
        },
        0x1C => {
            // JMPR
            const offset = try stack.pop();
            try prog.jumpRelative(opcodePc, offset);
        },
        0x78 => {
            // JROT
            const cond = try stack.pop();
            const offset = try stack.pop();
            if (cond != 0) {
                try prog.jumpRelative(opcodePc, offset);
            }
        },
        0x79 => {
            // JROF
            const cond = try stack.pop();
            const offset = try stack.pop();
            if (cond == 0) {
                try prog.jumpRelative(opcodePc, offset);
            }
        },

        // ---- Function & Instruction Definitions / Calls ----
        0x2C => {
            // FDEF
            const funcId = try stack.pop();
            const bodyStart = prog.pc;
            const bodyEnd = try scanFunctionBodyEnd(prog);
            try fdefs.define(funcId, prog.current, bodyStart, bodyEnd);
        },
        0x89 => {
            // IDEF
            const opId = try stack.pop();
            const bodyStart = prog.pc;
            const bodyEnd = try scanFunctionBodyEnd(prog);
            try idefs.define(opId, prog.current, bodyStart, bodyEnd);
        },
        0x2B => {
            // CALL
            const funcId = try stack.pop();
            const def = fdefs.get(funcId) orelse return HintError.UndefinedFunction;
            try prog.callStack.push(CallRecord {
                .callerProgram = prog.current,
                .returnPc = prog.pc,
                .currentCount = 1,
                .calleeStartPc = def.startPc,
                .calleeEndPc = def.endPc,
                .calleeProgram = def.program,
                .defId = funcId,
            });
            prog.current = def.program;
            prog.pc = def.startPc;
            prog.endPc = def.endPc;
        },
        0x2A => {
            // LOOPCALL
            const funcId = try stack.pop();
            const count = try stack.pop();
            if (count <= 0) return true;
            const def = fdefs.get(funcId) orelse return HintError.UndefinedFunction;
            try prog.callStack.push(CallRecord {
                .callerProgram = prog.current,
                .returnPc = prog.pc,
                .currentCount = @intCast(count),
                .calleeStartPc = def.startPc,
                .calleeEndPc = def.endPc,
                .calleeProgram = def.program,
                .defId = funcId,
            });
            prog.current = def.program;
            prog.pc = def.startPc;
            prog.endPc = def.endPc;
        },
        0x2D => {
            // ENDF
            const cont = try prog.leave();
            if (!cont) {
                prog.pc = prog.endPc;
            }
        },

        // ---- CVT & Storage ----
        0x42 => {
            // WS (Write Store)
            const val = try stack.pop();
            const idx = try stack.popUsize();
            try storage.set(idx, val);
        },
        0x43 => {
            // RS (Read Store)
            const idx = try stack.popUsize();
            const val = try storage.get(idx);
            try stack.push(val);
        },
        0x44 => {
            // WCVTP (Write CVT in pixel units)
            const val = try stack.pop();
            const idx = try stack.popUsize();
            try cvt.set(idx, val);
        },
        0x70 => {
            // WCVTF (Write CVT in FUnits)
            const fVal = try stack.pop();
            const idx = try stack.popUsize();
            const scaled = if (gs.scale != 0) mulFix(fVal, gs.scale) else fVal;
            try cvt.set(idx, scaled);
        },
        0x45 => {
            // RCVT (Read CVT)
            const idx = try stack.popUsize();
            const val = try cvt.get(idx);
            try stack.push(val);
        },

        // ---- Misc / Info / Graphics State Scalars ----
        0x4B => {
            // MPPEM (Measure Pixels Per EM)
            try stack.push(gs.ppem);
        },
        0x4C => {
            // MPS (Measure Point Size)
            try stack.push(gs.pointSize);
        },
        0x88 => {
            // GETINFO
            const selector = try stack.pop();
            let result: i32 = 0;
            // Bit 0: engine version (40 = ClearType v40)
            if ((selector & (1 << 0)) != 0) result |= 40;
            // Bit 5: grayscale
            if ((selector & (1 << 5)) != 0 and !gs.isMono) result |= (1 << 12);
            // Bit 6: ClearType / subpixel hinting enabled
            if ((selector & (1 << 6)) != 0 and gs.isSubpixel) result |= (1 << 13);
            // Bit 10: symmetrical smoothing
            if ((selector & (1 << 10)) != 0 and !gs.isMono) result |= (1 << 17);
            // Bit 11: ClearType subpixel positioning
            if ((selector & (1 << 11)) != 0 and gs.isSubpixel) result |= (1 << 18);
            try stack.push(result);
        },
        0x91 => {
            // GETVARIATION (unsupported here: no-op or push zeros; handled by caller if needed)
        },
        0x8E => {
            // INSTCTRL
            const selector = try stack.pop();
            const value = try stack.pop();
            if (prog.current == .controlValue) {
                if (selector == 1) {
                    if (value != 0) gs.instructControl |= 0x01 else gs.instructControl &= ~@as(u8, 0x01);
                } else if (selector == 2) {
                    if (value != 0) gs.instructControl |= 0x02 else gs.instructControl &= ~@as(u8, 0x02);
                } else if (selector == 3) {
                    if (value != 0) {
                        gs.instructControl |= 0x04;
                        gs.backwardCompatibility = false;
                    } else {
                        gs.instructControl &= ~@as(u8, 0x04);
                    }
                }
            }
        },
        0x85 => {
            // SCANCTRL
            const v = try stack.pop();
            gs.scanControl = @bitCast(v);
        },
        0x8D => {
            // SCANTYPE
            gs.scanType = try stack.pop();
        },
        0x17 => {
            // SLOOP
            const v = try stack.pop();
            gs.loop = if (v > 0) @intCast(v) else 0;
        },
        0x1A => {
            // SMD
            gs.minDistance = try stack.pop();
        },
        0x1D => {
            // SCVTCI
            gs.controlValueCutIn = try stack.pop();
        },
        0x1E => {
            // SSWCI
            gs.singleWidthCutIn = try stack.pop();
        },
        0x1F => {
            // SSW
            const fVal = try stack.pop();
            gs.singleWidthValue = if (gs.scale != 0) mulFix(fVal, gs.scale) else fVal;
        },
        0x4D => gs.autoFlip = true,  // FLIPON
        0x4E => gs.autoFlip = false, // FLIPOFF
        0x5E => {
            // SDB
            const v = try stack.pop();
            gs.deltaBase = if (v >= 0 and v <= 65535) @intCast(v) else 9;
        },
        0x5F => {
            // SDS
            const v = try stack.pop();
            gs.deltaShift = if (v >= 0 and v <= 6) @intCast(v) else 3;
        },
        0x7F => {
            // AA (Adjust Angle — deprecated no-op, pops 1 arg)
            * = try stack.pop();
        },

        else => return false,
    }
    return true;
}
