// Bytecode peephole optimizer, constant folder, verifier, and statistics for MiniJinja.
// Operates on `Instructions` produced by `compiler/codegen.cp`.

const std = @import("std");
import { MjError, ErrorKind, Result } from "../error.cp";
import { Value, ValueKind } from "../value/value_core.cp";
import { opAdd, opSub, opMul, opDiv, opIntDiv, opRem, opPow, opNeg, opStringConcat, opEq, opNe } from "../value/value_ops.cp";
import { Instructions, Instruction, InstructionKind, UNPATCHED_JUMP } from "./instructions.cp";

/// Summary statistics of a compiled `Instructions` bytecode chunk.
pub struct InstructionStats {
    total_instructions: usize = 0,
    emit_raw_count: usize = 0,
    emit_expr_count: usize = 0,
    const_count: usize = 0,
    jump_count: usize = 0,
    filter_count: usize = 0,
    test_count: usize = 0,
    call_count: usize = 0,
    loop_count: usize = 0,
    block_count: usize = 0,
    macro_count: usize = 0,
    total_raw_bytes: usize = 0,

    /// Computes statistics for `instrs`.
    pub static fn analyze(instrs: *const Instructions): InstructionStats {
        let stats = InstructionStats{
            total_instructions: instrs.code.items.len,
            const_count: instrs.consts.items.len,
            block_count: instrs.blocks.items.len,
            macro_count: instrs.macro_defs.items.len,
        };
        let i: usize = 0;
        while (i < instrs.code.items.len) : (i += 1) {
            const ins = instrs.code.items[i];
            switch (ins.kind) {
                .EmitRaw => {
                    stats.emit_raw_count += 1;
                    stats.total_raw_bytes += ins.name.len;
                },
                .Emit => stats.emit_expr_count += 1,
                .Jump, .JumpIfFalse, .JumpIfFalseOrPop, .JumpIfTrueOrPop => stats.jump_count += 1,
                .ApplyFilter => stats.filter_count += 1,
                .PerformTest => stats.test_count += 1,
                .CallFunction, .CallMethod, .CallObject, .CallBlock => stats.call_count += 1,
                .PushLoop => stats.loop_count += 1,
                else => {},
            }
        }
        return stats;
    }

    /// Formats statistics as a human-readable summary string.
    pub fn formatAlloc(alloc: std.mem.Allocator): ([]u8)! {
        return std.fmt.allocPrint(
            alloc,
            "Instructions(total={d}, emit_raw={d} [{d}B], emit={d}, consts={d}, jumps={d}, filters={d}, tests={d}, calls={d}, loops={d}, blocks={d}, macros={d})",
            .{
                _.total_instructions,
                _.emit_raw_count,
                _.total_raw_bytes,
                _.emit_expr_count,
                _.const_count,
                _.jump_count,
                _.filter_count,
                _.test_count,
                _.call_count,
                _.loop_count,
                _.block_count,
                _.macro_count,
            },
        );
    }
}

/// Result of verifying a bytecode chunk's structural integrity.
pub struct VerificationReport {
    valid: bool = true,
    unpatched_jumps: usize = 0,
    out_of_bounds_jumps: usize = 0,
    out_of_bounds_consts: usize = 0,
    out_of_bounds_macros: usize = 0,
    unbalanced_frames: i64 = 0,
    unbalanced_escapes: i64 = 0,

    pub fn isValid(): bool {
        return _.valid &&
            _.unpatched_jumps == 0 &&
            _.out_of_bounds_jumps == 0 &&
            _.out_of_bounds_consts == 0 &&
            _.out_of_bounds_macros == 0;
    }
}

/// Verifies bytecode integrity: checks that all jump targets, constant indices,
/// macro indices, and frame/autoescape pairs are valid.
pub fn verifyInstructions(instrs: *const Instructions): VerificationReport {
    let report = VerificationReport{};
    const code_len = instrs.code.items.len;
    const const_len = instrs.consts.items.len;
    const macro_len = instrs.macro_defs.items.len;

    let i: usize = 0;
    while (i < code_len) : (i += 1) {
        const ins = instrs.code.items[i];
        switch (ins.kind) {
            .Jump, .JumpIfFalse, .JumpIfFalseOrPop, .JumpIfTrueOrPop, .Iterate => {
                if (ins.jump_target == UNPATCHED_JUMP) {
                    report.unpatched_jumps += 1;
                    report.valid = false;
                } else if (usize(ins.jump_target) > code_len) {
                    report.out_of_bounds_jumps += 1;
                    report.valid = false;
                }
            },
            .LoadConst => {
                if (usize(ins.arg) >= const_len) {
                    report.out_of_bounds_consts += 1;
                    report.valid = false;
                }
            },
            .BuildMacro => {
                if (usize(ins.arg) >= macro_len) {
                    report.out_of_bounds_macros += 1;
                    report.valid = false;
                }
            },
            .PushWith, .PushLoop => report.unbalanced_frames += 1,
            .PopFrame => report.unbalanced_frames -= 1,
            .PushAutoEscape => report.unbalanced_escapes += 1,
            .PopAutoEscape => report.unbalanced_escapes -= 1,
            else => {},
        }
    }
    return report;
}

/// Summary of optimizations applied by `optimizeInstructions`.
pub struct OptimizationReport {
    folded_constants: usize = 0,
    merged_raw_emits: usize = 0,
    removed_nops: usize = 0,
    simplified_jumps: usize = 0,
}

/// Runs in-place peephole optimizations on `instrs` without invalidating jump targets:
/// 1. Folds `LoadConst(a), LoadConst(b), BinOp` -> `LoadConst(result), Nop, Nop`
///    (only when the second and third instructions are not jump targets).
/// 2. Folds `LoadConst(a), UnaryOp` -> `LoadConst(result), Nop`.
/// 3. Coalesces adjacent `EmitRaw(s1), EmitRaw(s2)` -> `EmitRaw(s1 ++ s2), Nop`
///    when the second `EmitRaw` is not a jump target.
/// 4. Simplifies `Jump(ip + 1)` -> `Nop`.
pub fn optimizeInstructions(alloc: std.mem.Allocator, instrs: *Instructions): OptimizationReport! {
    let report = OptimizationReport{};
    const n = instrs.code.items.len;
    if (n == 0) return report;

    // Mark all jump targets so we never fold across a basic block boundary
    let is_target = alloc.alloc(bool, n + 1)?;
    defer alloc.free(is_target);
    @memset(is_target, false);

    let i: usize = 0;
    while (i < n) : (i += 1) {
        const ins = instrs.code.items[i];
        switch (ins.kind) {
            .Jump, .JumpIfFalse, .JumpIfFalseOrPop, .JumpIfTrueOrPop, .Iterate, .BuildMacro => {
                if (ins.jump_target != UNPATCHED_JUMP && usize(ins.jump_target) <= n) {
                    is_target[usize(ins.jump_target)] = true;
                }
            },
            else => {},
        }
    }

    // Pass 1: Constant folding for binary & unary ops
    let p: usize = 0;
    while (p < n) : (p += 1) {
        const cur = instrs.code.items[p];

        // Simplify fall-through jumps: `Jump -> p + 1` becomes `Nop`
        if (cur.kind == InstructionKind.Jump && usize(cur.jump_target) == p + 1) {
            instrs.code.items[p] = Instruction{ kind: InstructionKind.Nop, span: cur.span };
            report.simplified_jumps += 1;
            continue;
        }

        // Unary constant folding: `LoadConst(a), Neg/Not`
        if (cur.kind == InstructionKind.LoadConst && p + 1 < n && !is_target[p + 1]) {
            const next = instrs.code.items[p + 1];
            if (next.kind == InstructionKind.Neg) {
                const cv = instrs.consts.items[usize(cur.arg)];
                const folded = opNeg(cv);
                if (folded.isOk()) {
                    const new_idx = instrs.addConst(alloc, folded.unwrap())?;
                    instrs.code.items[p].arg = new_idx;
                    instrs.code.items[p + 1] = Instruction{ kind: InstructionKind.Nop, span: next.span };
                    report.folded_constants += 1;
                    continue;
                }
            } else if (next.kind == InstructionKind.Not) {
                const cv = instrs.consts.items[usize(cur.arg)];
                if (!cv.isUndefined()) {
                    const new_idx = instrs.addConst(alloc, Value.fromBool(!cv.isTrue()))?;
                    instrs.code.items[p].arg = new_idx;
                    instrs.code.items[p + 1] = Instruction{ kind: InstructionKind.Nop, span: next.span };
                    report.folded_constants += 1;
                    continue;
                }
            }
        }

        // Binary constant folding: `LoadConst(a), LoadConst(b), BinOp`
        if (cur.kind == InstructionKind.LoadConst &&
            p + 2 < n &&
            !is_target[p + 1] &&
            !is_target[p + 2] &&
            instrs.code.items[p + 1].kind == InstructionKind.LoadConst)
        {
            const op_ins = instrs.code.items[p + 2];
            const lhs = instrs.consts.items[usize(cur.arg)];
            const rhs = instrs.consts.items[usize(instrs.code.items[p + 1].arg)];
            const folded_opt = tryFoldBinaryConst(alloc, op_ins.kind, lhs, rhs);
            if (folded := folded_opt) {
                const new_idx = instrs.addConst(alloc, folded)?;
                instrs.code.items[p].arg = new_idx;
                instrs.code.items[p + 1] = Instruction{ kind: InstructionKind.Nop, span: op_ins.span };
                instrs.code.items[p + 2] = Instruction{ kind: InstructionKind.Nop, span: op_ins.span };
                report.folded_constants += 1;
                continue;
            }
        }

        // Adjacent EmitRaw coalescing
        if (cur.kind == InstructionKind.EmitRaw &&
            p + 1 < n &&
            !is_target[p + 1] &&
            instrs.code.items[p + 1].kind == InstructionKind.EmitRaw)
        {
            const next = instrs.code.items[p + 1];
            let combined: std.ArrayListUnmanaged(u8) = .empty;
            defer combined.deinit(alloc);
            combined.appendSlice(alloc, cur.name)?;
            combined.appendSlice(alloc, next.name)?;
            const interned = instrs.internStr(alloc, combined.items)?;
            instrs.code.items[p].name = interned;
            instrs.code.items[p + 1] = Instruction{ kind: InstructionKind.Nop, span: next.span };
            report.merged_raw_emits += 1;
        }
    }

    // Optimize nested blocks recursively
    let b: usize = 0;
    while (b < instrs.blocks.items.len) : (b += 1) {
        const sub_rep = optimizeInstructions(alloc, *instrs.blocks.items[b].instructions)?;
        report.folded_constants += sub_rep.folded_constants;
        report.merged_raw_emits += sub_rep.merged_raw_emits;
        report.simplified_jumps += sub_rep.simplified_jumps;
    }

    return report;
}

fn tryFoldBinaryConst(alloc: std.mem.Allocator, kind: InstructionKind, lhs: Value, rhs: Value): Value? {
    if (lhs.isUndefined() || rhs.isUndefined()) return null;
    switch (kind) {
        .Add => {
            const r = opAdd(alloc, lhs, rhs);
            return if (r.isOk()) r.unwrap() else null;
        },
        .Sub => {
            const r = opSub(lhs, rhs);
            return if (r.isOk()) r.unwrap() else null;
        },
        .Mul => {
            const r = opMul(alloc, lhs, rhs);
            return if (r.isOk()) r.unwrap() else null;
        },
        .Div => {
            const r = opDiv(lhs, rhs);
            return if (r.isOk()) r.unwrap() else null;
        },
        .IntDiv => {
            const r = opIntDiv(lhs, rhs);
            return if (r.isOk()) r.unwrap() else null;
        },
        .Rem => {
            const r = opRem(lhs, rhs);
            return if (r.isOk()) r.unwrap() else null;
        },
        .Pow => {
            const r = opPow(lhs, rhs);
            return if (r.isOk()) r.unwrap() else null;
        },
        .StringConcat => {
            const r = opStringConcat(alloc, lhs, rhs);
            return if (r.isOk()) r.unwrap() else null;
        },
        .Eq => return Value.fromBool(opEq(lhs, rhs)),
        .Ne => return Value.fromBool(opNe(lhs, rhs)),
        else => return null,
    }
}
