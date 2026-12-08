// TrueType hinting VM call stack and program state.
//
// Ported from `skrifa::outline::glyf::hint::{call_stack, program}` (crates.io/skrifa@0.50.0).

const std = @import("std");
import { HintError } from "../../error.cp";

// ============================================================================
// ProgramKind
// ============================================================================

/// Identifies which TrueType bytecode program is currently executing.
pub enum ProgramKind: u8 {
    /// Font program (`fpgm`), executed once when initializing a font instance.
    font,
    /// Control value program (`prep`), executed when size or variation changes.
    controlValue,
    /// Glyph program (embedded inside `glyf`), executed per glyph.
    glyph,
}

// ============================================================================
// CallRecord & CallStack
// ============================================================================

/// Maximum depth of nested `CALL` / `LOOPCALL` / `IDEF` invocations.
pub const MAX_CALL_STACK_DEPTH: usize = 32;

/// A single frame on the TrueType VM call stack.
pub struct CallRecord {
    /// Program from which the call originated.
    callerProgram: ProgramKind,
    /// Byte offset in the caller's bytecode to resume after `ENDF`.
    returnPc: usize,
    /// Remaining loop iterations (for `LOOPCALL`; 1 for normal `CALL`).
    currentCount: u32,
    /// Bytecode offset of the callee function body (for loop restarts).
    calleeStartPc: usize,
    /// End offset of the callee function body in its defining program.
    calleeEndPc: usize,
    /// Program in which the callee function was defined (`fpgm` or `prep`).
    calleeProgram: ProgramKind,
    /// Function or instruction definition ID.
    defId: i32,
}

/// Fixed-capacity TrueType VM call stack.
pub struct CallStack {
    records: [MAX_CALL_STACK_DEPTH]CallRecord,
    lenVal: usize,

    pub static fn new(): CallStack {
        return CallStack {
            .records = std.mem.zeroes([MAX_CALL_STACK_DEPTH]CallRecord),
            .lenVal = 0,
        };
    }

    /// Returns the number of active call frames.
    pub fn len(): usize {
        return _.lenVal;
    }

    /// Returns true if no call frames are active.
    pub fn isEmpty(): bool {
        return _.lenVal == 0;
    }

    /// Clears all call frames.
    pub fn clear(*_) {
        _.lenVal = 0;
    }

    /// Pushes a new call frame onto the stack.
    pub fn push(*_, rec: CallRecord): void! {
        if (_.lenVal >= MAX_CALL_STACK_DEPTH) {
            return HintError.CallStackOverflow;
        }
        _.records[_.lenVal] = rec;
        _.lenVal += 1;
    }

    /// Pops and returns the top call frame.
    pub fn pop(*_): CallRecord! {
        if (_.lenVal == 0) {
            return HintError.CallStackUnderflow;
        }
        _.lenVal -= 1;
        return _.records[_.lenVal];
    }

    /// Returns a mutable pointer to the top call frame, or `null` if empty.
    pub fn peekMut(*_): (*CallRecord)? {
        if (_.lenVal == 0) return null;
        return &_.records[_.lenVal - 1];
    }

    /// Returns the top call frame by value, or `null` if empty.
    pub fn peek(): CallRecord? {
        if (_.lenVal == 0) return null;
        return _.records[_.lenVal - 1];
    }
}

// ============================================================================
// ProgramState
// ============================================================================

/// Holds bytecode slices for `fpgm`, `prep`, and the current `glyf` program,
/// together with the active program counter and call stack.
pub struct ProgramState {
    fontBytes: []const u8,
    cvtBytes: []const u8,
    glyphBytes: []const u8,
    initial: ProgramKind,
    current: ProgramKind,
    pc: usize,
    endPc: usize,
    callStack: CallStack,

    pub static fn new(
        fontBytes: []const u8,
        cvtBytes: []const u8,
        glyphBytes: []const u8,
        initial: ProgramKind,
    ): ProgramState {
        const activeBytes = switch (initial) {
            .font => fontBytes,
            .controlValue => cvtBytes,
            .glyph => glyphBytes,
        };
        return ProgramState {
            .fontBytes = fontBytes,
            .cvtBytes = cvtBytes,
            .glyphBytes = glyphBytes,
            .initial = initial,
            .current = initial,
            .pc = 0,
            .endPc = activeBytes.len,
            .callStack = CallStack.new(),
        };
    }

    /// Returns the bytecode slice for a specific `ProgramKind`.
    pub fn bytecodeFor(kind: ProgramKind): []const u8 {
        return switch (kind) {
            .font => _.fontBytes,
            .controlValue => _.cvtBytes,
            .glyph => _.glyphBytes,
        };
    }

    /// Returns the currently executing bytecode slice.
    pub fn currentBytecode(): []const u8 {
        return _.bytecodeFor(_.current);
    }

    /// Returns true if the program counter has reached the end of the active range.
    pub fn isAtEnd(): bool {
        return _.pc >= _.endPc;
    }

    /// Reads the next opcode byte and advances `pc`.
    pub fn readByte(*_): u8! {
        const code = _.currentBytecode();
        if (_.pc >= _.endPc or _.pc >= code.len) {
            return HintError.InvalidOpcode;
        }
        const b = code[_.pc];
        _.pc += 1;
        return b;
    }

    /// Reads a big-endian signed 16-bit word and advances `pc` by 2.
    pub fn readI16(*_): i16! {
        const hi = try _.readByte();
        const lo = try _.readByte();
        const u: u16 = (@as(u16, hi) << 8) | @as(u16, lo);
        return @bitCast(u);
    }

    /// Jumps relative to `originPc` by signed `delta`.
    pub fn jumpRelative(*_, originPc: usize, delta: i32): void! {
        const targetI64: i64 = @as(i64, @intCast(originPc)) + @as(i64, delta);
        if (targetI64 < 0 or targetI64 > @as(i64, @intCast(_.endPc))) {
            return HintError.InvalidJump;
        }
        _.pc = @intCast(targetI64);
    }

    /// Leaves the current program/function via `ENDF`.
    /// Returns true if execution should continue (returned to caller or next loop),
    /// or false if the top-level program has terminated.
    pub fn leave(*_): bool! {
        if (top := _.callStack.peekMut()) {
            if (top.currentCount > 1) {
                top.currentCount -= 1;
                _.pc = top.calleeStartPc;
                return true;
            }
            const rec = try _.callStack.pop();
            _.current = rec.callerProgram;
            _.pc = rec.returnPc;
            // Restore endPc for caller
            if (parent := _.callStack.peek()) {
                _.endPc = parent.calleeEndPc;
            } else {
                _.endPc = _.bytecodeFor(_.current).len;
            }
            return true;
        }
        return false;
    }
}
