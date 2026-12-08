// Core WebAssembly instruction stack arity table and folded S-expression AST builder.
// Computes operand stack effects (pop/push counts) for all Core WebAssembly instructions.

import { Instruction, InstrKind, Expression } from "./expr.cp";

const std = @import("std");

/// Operand stack effect of a single WebAssembly instruction.
pub struct StackEffect {
    pub pops: u32,
    pub pushes: u32,
    pub is_polymorphic: bool,

    pub static fn fixed(pops: u32, pushes: u32): StackEffect {
        return StackEffect {
            pops: pops,
            pushes: pushes,
            is_polymorphic: false,
        };
    }

    pub static fn poly(pops: u32, pushes: u32): StackEffect {
        return StackEffect {
            pops: pops,
            pushes: pushes,
            is_polymorphic: true,
        };
    }
}

/// Returns the operand stack effect (pops, pushes) for a Core WebAssembly `Instruction`.
pub fn instructionStackEffect(inst: *const Instruction): StackEffect {
    return switch (inst.kind) {
        InstrKind.SimpleOp => simpleOpStackEffect(inst.opcode),
        InstrKind.I32Const, InstrKind.I64Const, InstrKind.F32Const, InstrKind.F64Const => StackEffect.fixed(0, 1),
        InstrKind.LocalGet, InstrKind.GlobalGet, InstrKind.MemorySize, InstrKind.TableSize => StackEffect.fixed(0, 1),
        InstrKind.LocalSet, InstrKind.GlobalSet => StackEffect.fixed(1, 0),
        InstrKind.LocalTee, InstrKind.MemoryGrow, InstrKind.TableGet => StackEffect.fixed(1, 1),
        InstrKind.TableSet => StackEffect.fixed(2, 0),
        InstrKind.TableGrow => StackEffect.fixed(2, 1),
        InstrKind.Select, InstrKind.SelectTyped => StackEffect.fixed(3, 1),
        InstrKind.MemOp => memOpStackEffect(inst.opcode),
        InstrKind.RefNull, InstrKind.RefFunc => StackEffect.fixed(0, 1),
        InstrKind.RefIsNull, InstrKind.RefAsNonNull => StackEffect.fixed(1, 1),
        InstrKind.RefEq => StackEffect.fixed(2, 1),
        InstrKind.Br, InstrKind.ReturnCall, InstrKind.ReturnCallIndirect, InstrKind.ReturnCallRef, InstrKind.Throw, InstrKind.ThrowRef => StackEffect.poly(0, 0),
        InstrKind.BrIf, InstrKind.BrTable => StackEffect.fixed(1, 0),
        InstrKind.BrOnNull, InstrKind.BrOnNonNull => StackEffect.fixed(1, 1),
        InstrKind.MemoryInit, InstrKind.MemoryCopy, InstrKind.MemoryFill, InstrKind.TableInit, InstrKind.TableCopy, InstrKind.TableFill => StackEffect.fixed(3, 0),
        InstrKind.DataDrop, InstrKind.ElemDrop, InstrKind.AtomicFence => StackEffect.fixed(0, 0),
        InstrKind.SimdV128Const => StackEffect.fixed(0, 1),
        InstrKind.SimdShuffle => StackEffect.fixed(2, 1),
        InstrKind.Block, InstrKind.Loop, InstrKind.Else, InstrKind.End, InstrKind.TryTable => StackEffect.fixed(0, 0),
        InstrKind.If => StackEffect.fixed(1, 0),
        else => StackEffect.fixed(0, 0),
    };
}

fn memOpStackEffect(opcode: u8): StackEffect {
    // Loads (0x28 .. 0x35): pop address, push value
    if (opcode >= 0x28 && opcode <= 0x35) return StackEffect.fixed(1, 1);
    // Stores (0x36 .. 0x3e): pop address + value, push nothing
    if (opcode >= 0x36 && opcode <= 0x3e) return StackEffect.fixed(2, 0);
    return StackEffect.fixed(0, 0);
}

fn simpleOpStackEffect(opcode: u8): StackEffect {
    return switch (opcode) {
        0x00, 0x0f => StackEffect.poly(0, 0), // unreachable, return
        0x01 => StackEffect.fixed(0, 0),      // nop
        0x1a => StackEffect.fixed(1, 0),      // drop
        // Unary ops (eqz, clz, ctz, popcnt, float unary, conversions, sign extensions)
        0x45, 0x50,
        0x67, 0x68, 0x69,
        0x79, 0x7a, 0x7b,
        0x8b, 0x8c, 0x8d, 0x8e, 0x8f, 0x90, 0x91,
        0x99, 0x9a, 0x9b, 0x9c, 0x9d, 0x9e, 0x9f,
        0xa7, 0xa8, 0xa9, 0xaa, 0xab, 0xac, 0xad, 0xae, 0xaf,
        0xb0, 0xb1, 0xb2, 0xb3, 0xb4, 0xb5, 0xb6, 0xb7, 0xb8,
        0xb9, 0xba, 0xbb, 0xbc, 0xbd, 0xbe, 0xbf,
        0xc0, 0xc1, 0xc2, 0xc3, 0xc4 => StackEffect.fixed(1, 1),
        // Binary ops (comparisons & arithmetic)
        0x46, 0x47, 0x48, 0x49, 0x4a, 0x4b, 0x4c, 0x4d, 0x4e, 0x4f,
        0x51, 0x52, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5a,
        0x5b, 0x5c, 0x5d, 0x5e, 0x5f, 0x60,
        0x61, 0x62, 0x63, 0x64, 0x65, 0x66,
        0x6a, 0x6b, 0x6c, 0x6d, 0x6e, 0x6f, 0x70, 0x71, 0x72, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78,
        0x7c, 0x7d, 0x7e, 0x7f, 0x80, 0x81, 0x82, 0x83, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89, 0x8a,
        0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98,
        0xa0, 0xa1, 0xa2, 0xa3, 0xa4, 0xa5, 0xa6 => StackEffect.fixed(2, 1),
        else => StackEffect.fixed(0, 0),
    };
}

/// Statistics about instructions in a WebAssembly `Expression`.
pub struct ExprMetrics {
    pub total_instrs: usize,
    pub max_block_depth: usize,
    pub branch_count: usize,
    pub call_count: usize,
    pub memory_op_count: usize,
    pub simd_op_count: usize,
    pub gc_op_count: usize,
    pub atomic_op_count: usize,

    pub static fn analyze(expr: *const Expression): ExprMetrics {
        let m = ExprMetrics {
            total_instrs: expr.instrs.items.len,
            max_block_depth: 0,
            branch_count: 0,
            call_count: 0,
            memory_op_count: 0,
            simd_op_count: 0,
            gc_op_count: 0,
            atomic_op_count: 0,
        };
        let depth: usize = 0;
        for (inst of expr.instrs.items) {
            switch (inst.kind) {
                InstrKind.Block, InstrKind.Loop, InstrKind.If, InstrKind.TryTable => {
                    depth += 1;
                    if (depth > m.max_block_depth) m.max_block_depth = depth;
                },
                InstrKind.End => {
                    if (depth > 0) depth -= 1;
                },
                InstrKind.Br, InstrKind.BrIf, InstrKind.BrTable, InstrKind.BrOnNull, InstrKind.BrOnNonNull, InstrKind.GcBrOnCast => {
                    m.branch_count += 1;
                },
                InstrKind.Call, InstrKind.CallIndirect, InstrKind.ReturnCall, InstrKind.ReturnCallIndirect, InstrKind.CallRef, InstrKind.ReturnCallRef => {
                    m.call_count += 1;
                },
                InstrKind.MemOp, InstrKind.MemorySize, InstrKind.MemoryGrow, InstrKind.MemoryInit, InstrKind.MemoryCopy, InstrKind.MemoryFill => {
                    m.memory_op_count += 1;
                },
                InstrKind.SimdV128Const, InstrKind.SimdShuffle, InstrKind.SimdLane, InstrKind.SimdMemLane => {
                    m.simd_op_count += 1;
                },
                InstrKind.GcTypeOp, InstrKind.GcStructField, InstrKind.GcArrayNewFixed, InstrKind.GcArrayNewData, InstrKind.GcArrayNewElem, InstrKind.GcArrayCopy, InstrKind.GcArrayInitData, InstrKind.GcArrayInitElem, InstrKind.GcRefTest, InstrKind.GcRefCast => {
                    m.gc_op_count += 1;
                },
                InstrKind.AtomicFence => {
                    m.atomic_op_count += 1;
                },
                InstrKind.PrefixedSimple, InstrKind.PrefixedMemArg => {
                    if (inst.prefix == 0xfd) m.simd_op_count += 1
                    else if (inst.prefix == 0xfb) m.gc_op_count += 1
                    else if (inst.prefix == 0xfe) m.atomic_op_count += 1;
                },
                else => {},
            }
        }
        return m;
    }
}
