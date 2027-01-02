// Core WebAssembly instructions, folded S-expression unfolding, and Expression parser.
// Ported from crates.io/wast@264.0.0 src/core/expr.rs.

import { Span } from "../error.cp";
import { Id, Index, Float32, Float64, V128Const, MemArg } from "../token.cp";
import { Parser } from "../parser.cp";
import {
    ValType,
    RefType,
    HeapType,
    HeapTypeKind,
    BlockType,
    TypeUse,
    parseValType,
    parseRefType,
    parseHeapType,
    parseBlockType,
    parseTypeUse,
} from "./types.cp";
import { SimdImmKind, lookupSimdOp, parseV128Const, parseShuffleLanes } from "./expr_simd.cp";
import { ManagedVec } from "cap:col";
import {
    GcImmKind,
    MiscFcImmKind,
    AtomicImmKind,
    CatchKind,
    TryTableCatch,
    BrOnCastImm,
    lookupGcOp,
    lookupMiscFcOp,
    lookupAtomicOp,
} from "./expr_gc.cp";

const std = @import("std");

/// Unified Core WebAssembly instruction discriminant covering MVP, Reference Types,
/// Tail Calls, Multi-Memory, Bulk Memory, SIMD, Relaxed SIMD, Exception Handling, GC, and Threads.
pub enum InstrKind {
    // Control flow
    SimpleOp,        // single-byte opcode with no immediate (unreachable, nop, return, drop, numeric ops)
    Block,
    Loop,
    If,
    Else,
    End,
    TryTable,
    Throw,
    ThrowRef,
    Br,
    BrIf,
    BrTable,
    Call,
    CallIndirect,
    ReturnCall,
    ReturnCallIndirect,
    CallRef,
    ReturnCallRef,
    Select,
    SelectTyped,

    // Variable & Table & Memory
    LocalGet,
    LocalSet,
    LocalTee,
    GlobalGet,
    GlobalSet,
    TableGet,
    TableSet,
    MemOp,           // single-byte load/store opcode + MemArg
    MemorySize,
    MemoryGrow,

    // Constants
    I32Const,
    I64Const,
    F32Const,
    F64Const,

    // Reference types
    RefNull,
    RefIsNull,
    RefFunc,
    RefEq,
    RefAsNonNull,
    BrOnNull,
    BrOnNonNull,

    // Prefixed extensions
    PrefixedSimple,  // prefix (0xfb/0xfc/0xfd/0xfe) + sub_opcode (no immediate)
    PrefixedMemArg,  // prefix (0xfd/0xfe) + sub_opcode + MemArg
    SimdMemLane,     // 0xfd + sub_opcode + MemArg + lane
    SimdV128Const,   // 0xfd 0x0c + [16]u8
    SimdShuffle,     // 0xfd 0x0d + [16]u8
    SimdLane,        // 0xfd + sub_opcode + lane
    AtomicFence,     // 0xfe 0x03 0x00

    // Bulk memory & table (0xfc)
    MemoryInit,      // 0xfc 0x08 data_idx mem_idx
    DataDrop,        // 0xfc 0x09 data_idx
    MemoryCopy,      // 0xfc 0x0a dst_mem src_mem
    MemoryFill,      // 0xfc 0x0b mem_idx
    TableInit,       // 0xfc 0x0c elem_idx table_idx
    ElemDrop,        // 0xfc 0x0d elem_idx
    TableCopy,       // 0xfc 0x0e dst_table src_table
    TableGrow,       // 0xfc 0x0f table_idx
    TableSize,       // 0xfc 0x10 table_idx
    TableFill,       // 0xfc 0x11 table_idx

    // GC (0xfb)
    GcTypeOp,        // 0xfb + sub_opcode + type_idx
    GcStructField,   // 0xfb + sub_opcode + type_idx + field_idx
    GcArrayNewFixed, // 0xfb 0x08 + type_idx + count
    GcArrayNewData,  // 0xfb 0x09 + type_idx + data_idx
    GcArrayNewElem,  // 0xfb 0x0a + type_idx + elem_idx
    GcArrayCopy,     // 0xfb 0x11 + dst_type + src_type
    GcArrayInitData, // 0xfb 0x12 + type_idx + data_idx
    GcArrayInitElem, // 0xfb 0x13 + type_idx + elem_idx
    GcRefTest,       // 0xfb 0x14/0x15 + heap_type
    GcRefCast,       // 0xfb 0x16/0x17 + heap_type
    GcBrOnCast,      // 0xfb 0x18/0x19 + flags + label + heap1 + heap2
}

/// A single WebAssembly instruction AST node.
pub struct Instruction {
    pub kind: InstrKind,
    pub span: Span,
    pub opcode: u8,
    pub prefix: u8,
    pub sub_opcode: u32,
    pub idx1: Index,
    pub idx2: Index,
    pub count: u32,
    pub lane: u8,
    pub i32_val: i32,
    pub i64_val: i64,
    pub f32_val: Float32,
    pub f64_val: Float64,
    pub v128_val: [16]u8,
    pub mem_arg: MemArg,
    pub block_type: BlockType,
    pub type_use: TypeUse,
    pub heap_type: HeapType,
    pub ref_type: RefType,
    pub br_on_cast: BrOnCastImm,
    pub br_targets: ManagedVec<Index>,
    pub select_types: ManagedVec<ValType>,
    pub catches: ManagedVec<TryTableCatch>,
    pub end_label: Id?,

    pub static fn init(kind: InstrKind, span: Span): Instruction {
        return Instruction {
            kind: kind,
            span: span,
            opcode: 0,
            prefix: 0,
            sub_opcode: 0,
            idx1: Index.fromNum(0, span),
            idx2: Index.fromNum(0, span),
            count: 0,
            lane: 0,
            i32_val: 0,
            i64_val: 0,
            f32_val: Float32.fromBits(0),
            f64_val: Float64.fromBits(0),
            v128_val: [0; 16],
            mem_arg: MemArg.default(1, span),
            block_type: BlockType.empty(),
            type_use: TypeUse.empty(),
            heap_type: HeapType.abstract(HeapTypeKind.Func),
            ref_type: RefType.funcref(),
            br_on_cast: BrOnCastImm {
                label: Index.fromNum(0, span),
                from_type: RefType.anyref(),
                to_type: RefType.anyref(),
            },
            br_targets: ManagedVec<Index>.init(std.heap.page_allocator),
            select_types: ManagedVec<ValType>.init(std.heap.page_allocator),
            catches: ManagedVec<TryTableCatch>.init(std.heap.page_allocator),
            end_label: null,
        };
    }

    pub static fn simple(opcode: u8, span: Span): Instruction {
        let inst = Instruction.init(InstrKind.SimpleOp, span);
        inst.opcode = opcode;
        return inst;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.block_type.deinit(alloc);
        _.type_use.deinit(alloc);
        _.br_targets.deinit();
        _.select_types.deinit();
        _.catches.deinit();
    }
}

/// A sequence of Core WebAssembly instructions (used for function bodies, global/elem/data init exprs).
pub struct Expression {
    pub instrs: ManagedVec<Instruction>,

    pub static fn init(): Expression {
        return Expression {
            instrs: ManagedVec<Instruction>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.instrs.items.len) {
            _.instrs.items[i].deinit(alloc);
            i += 1;
        }
        _.instrs.deinit();
    }

    pub fn len(): usize {
        return _.instrs.items.len;
    }
}

/// Lookup table for single-byte no-immediate Core WebAssembly opcodes.
pub fn lookupSimpleOp(name: []const u8): u8? {
    // Control & parametric
    if (std.mem.eql(u8, name, "unreachable")) return 0x00;
    if (std.mem.eql(u8, name, "nop")) return 0x01;
    if (std.mem.eql(u8, name, "return")) return 0x0f;
    if (std.mem.eql(u8, name, "drop")) return 0x1a;

    // i32 comparisons
    if (std.mem.eql(u8, name, "i32.eqz")) return 0x45;
    if (std.mem.eql(u8, name, "i32.eq")) return 0x46;
    if (std.mem.eql(u8, name, "i32.ne")) return 0x47;
    if (std.mem.eql(u8, name, "i32.lt_s")) return 0x48;
    if (std.mem.eql(u8, name, "i32.lt_u")) return 0x49;
    if (std.mem.eql(u8, name, "i32.gt_s")) return 0x4a;
    if (std.mem.eql(u8, name, "i32.gt_u")) return 0x4b;
    if (std.mem.eql(u8, name, "i32.le_s")) return 0x4c;
    if (std.mem.eql(u8, name, "i32.le_u")) return 0x4d;
    if (std.mem.eql(u8, name, "i32.ge_s")) return 0x4e;
    if (std.mem.eql(u8, name, "i32.ge_u")) return 0x4f;

    // i64 comparisons
    if (std.mem.eql(u8, name, "i64.eqz")) return 0x50;
    if (std.mem.eql(u8, name, "i64.eq")) return 0x51;
    if (std.mem.eql(u8, name, "i64.ne")) return 0x52;
    if (std.mem.eql(u8, name, "i64.lt_s")) return 0x53;
    if (std.mem.eql(u8, name, "i64.lt_u")) return 0x54;
    if (std.mem.eql(u8, name, "i64.gt_s")) return 0x55;
    if (std.mem.eql(u8, name, "i64.gt_u")) return 0x56;
    if (std.mem.eql(u8, name, "i64.le_s")) return 0x57;
    if (std.mem.eql(u8, name, "i64.le_u")) return 0x58;
    if (std.mem.eql(u8, name, "i64.ge_s")) return 0x59;
    if (std.mem.eql(u8, name, "i64.ge_u")) return 0x5a;

    // f32 comparisons
    if (std.mem.eql(u8, name, "f32.eq")) return 0x5b;
    if (std.mem.eql(u8, name, "f32.ne")) return 0x5c;
    if (std.mem.eql(u8, name, "f32.lt")) return 0x5d;
    if (std.mem.eql(u8, name, "f32.gt")) return 0x5e;
    if (std.mem.eql(u8, name, "f32.le")) return 0x5f;
    if (std.mem.eql(u8, name, "f32.ge")) return 0x60;

    // f64 comparisons
    if (std.mem.eql(u8, name, "f64.eq")) return 0x61;
    if (std.mem.eql(u8, name, "f64.ne")) return 0x62;
    if (std.mem.eql(u8, name, "f64.lt")) return 0x63;
    if (std.mem.eql(u8, name, "f64.gt")) return 0x64;
    if (std.mem.eql(u8, name, "f64.le")) return 0x65;
    if (std.mem.eql(u8, name, "f64.ge")) return 0x66;

    // i32 numeric
    if (std.mem.eql(u8, name, "i32.clz")) return 0x67;
    if (std.mem.eql(u8, name, "i32.ctz")) return 0x68;
    if (std.mem.eql(u8, name, "i32.popcnt")) return 0x69;
    if (std.mem.eql(u8, name, "i32.add")) return 0x6a;
    if (std.mem.eql(u8, name, "i32.sub")) return 0x6b;
    if (std.mem.eql(u8, name, "i32.mul")) return 0x6c;
    if (std.mem.eql(u8, name, "i32.div_s")) return 0x6d;
    if (std.mem.eql(u8, name, "i32.div_u")) return 0x6e;
    if (std.mem.eql(u8, name, "i32.rem_s")) return 0x6f;
    if (std.mem.eql(u8, name, "i32.rem_u")) return 0x70;
    if (std.mem.eql(u8, name, "i32.and")) return 0x71;
    if (std.mem.eql(u8, name, "i32.or")) return 0x72;
    if (std.mem.eql(u8, name, "i32.xor")) return 0x73;
    if (std.mem.eql(u8, name, "i32.shl")) return 0x74;
    if (std.mem.eql(u8, name, "i32.shr_s")) return 0x75;
    if (std.mem.eql(u8, name, "i32.shr_u")) return 0x76;
    if (std.mem.eql(u8, name, "i32.rotl")) return 0x77;
    if (std.mem.eql(u8, name, "i32.rotr")) return 0x78;

    // i64 numeric
    if (std.mem.eql(u8, name, "i64.clz")) return 0x79;
    if (std.mem.eql(u8, name, "i64.ctz")) return 0x7a;
    if (std.mem.eql(u8, name, "i64.popcnt")) return 0x7b;
    if (std.mem.eql(u8, name, "i64.add")) return 0x7c;
    if (std.mem.eql(u8, name, "i64.sub")) return 0x7d;
    if (std.mem.eql(u8, name, "i64.mul")) return 0x7e;
    if (std.mem.eql(u8, name, "i64.div_s")) return 0x7f;
    if (std.mem.eql(u8, name, "i64.div_u")) return 0x80;
    if (std.mem.eql(u8, name, "i64.rem_s")) return 0x81;
    if (std.mem.eql(u8, name, "i64.rem_u")) return 0x82;
    if (std.mem.eql(u8, name, "i64.and")) return 0x83;
    if (std.mem.eql(u8, name, "i64.or")) return 0x84;
    if (std.mem.eql(u8, name, "i64.xor")) return 0x85;
    if (std.mem.eql(u8, name, "i64.shl")) return 0x86;
    if (std.mem.eql(u8, name, "i64.shr_s")) return 0x87;
    if (std.mem.eql(u8, name, "i64.shr_u")) return 0x88;
    if (std.mem.eql(u8, name, "i64.rotl")) return 0x89;
    if (std.mem.eql(u8, name, "i64.rotr")) return 0x8a;

    // f32 numeric
    if (std.mem.eql(u8, name, "f32.abs")) return 0x8b;
    if (std.mem.eql(u8, name, "f32.neg")) return 0x8c;
    if (std.mem.eql(u8, name, "f32.ceil")) return 0x8d;
    if (std.mem.eql(u8, name, "f32.floor")) return 0x8e;
    if (std.mem.eql(u8, name, "f32.trunc")) return 0x8f;
    if (std.mem.eql(u8, name, "f32.nearest")) return 0x90;
    if (std.mem.eql(u8, name, "f32.sqrt")) return 0x91;
    if (std.mem.eql(u8, name, "f32.add")) return 0x92;
    if (std.mem.eql(u8, name, "f32.sub")) return 0x93;
    if (std.mem.eql(u8, name, "f32.mul")) return 0x94;
    if (std.mem.eql(u8, name, "f32.div")) return 0x95;
    if (std.mem.eql(u8, name, "f32.min")) return 0x96;
    if (std.mem.eql(u8, name, "f32.max")) return 0x97;
    if (std.mem.eql(u8, name, "f32.copysign")) return 0x98;

    // f64 numeric
    if (std.mem.eql(u8, name, "f64.abs")) return 0x99;
    if (std.mem.eql(u8, name, "f64.neg")) return 0x9a;
    if (std.mem.eql(u8, name, "f64.ceil")) return 0x9b;
    if (std.mem.eql(u8, name, "f64.floor")) return 0x9c;
    if (std.mem.eql(u8, name, "f64.trunc")) return 0x9d;
    if (std.mem.eql(u8, name, "f64.nearest")) return 0x9e;
    if (std.mem.eql(u8, name, "f64.sqrt")) return 0x9f;
    if (std.mem.eql(u8, name, "f64.add")) return 0xa0;
    if (std.mem.eql(u8, name, "f64.sub")) return 0xa1;
    if (std.mem.eql(u8, name, "f64.mul")) return 0xa2;
    if (std.mem.eql(u8, name, "f64.div")) return 0xa3;
    if (std.mem.eql(u8, name, "f64.min")) return 0xa4;
    if (std.mem.eql(u8, name, "f64.max")) return 0xa5;
    if (std.mem.eql(u8, name, "f64.copysign")) return 0xa6;

    // Conversions & sign extension
    if (std.mem.eql(u8, name, "i32.wrap_i64")) return 0xa7;
    if (std.mem.eql(u8, name, "i32.trunc_f32_s")) return 0xa8;
    if (std.mem.eql(u8, name, "i32.trunc_f32_u")) return 0xa9;
    if (std.mem.eql(u8, name, "i32.trunc_f64_s")) return 0xaa;
    if (std.mem.eql(u8, name, "i32.trunc_f64_u")) return 0xab;
    if (std.mem.eql(u8, name, "i64.extend_i32_s")) return 0xac;
    if (std.mem.eql(u8, name, "i64.extend_i32_u")) return 0xad;
    if (std.mem.eql(u8, name, "i64.trunc_f32_s")) return 0xae;
    if (std.mem.eql(u8, name, "i64.trunc_f32_u")) return 0xaf;
    if (std.mem.eql(u8, name, "i64.trunc_f64_s")) return 0xb0;
    if (std.mem.eql(u8, name, "i64.trunc_f64_u")) return 0xb1;
    if (std.mem.eql(u8, name, "f32.convert_i32_s")) return 0xb2;
    if (std.mem.eql(u8, name, "f32.convert_i32_u")) return 0xb3;
    if (std.mem.eql(u8, name, "f32.convert_i64_s")) return 0xb4;
    if (std.mem.eql(u8, name, "f32.convert_i64_u")) return 0xb5;
    if (std.mem.eql(u8, name, "f32.demote_f64")) return 0xb6;
    if (std.mem.eql(u8, name, "f64.convert_i32_s")) return 0xb7;
    if (std.mem.eql(u8, name, "f64.convert_i32_u")) return 0xb8;
    if (std.mem.eql(u8, name, "f64.convert_i64_s")) return 0xb9;
    if (std.mem.eql(u8, name, "f64.convert_i64_u")) return 0xba;
    if (std.mem.eql(u8, name, "f64.promote_f32")) return 0xbb;
    if (std.mem.eql(u8, name, "i32.reinterpret_f32")) return 0xbc;
    if (std.mem.eql(u8, name, "i64.reinterpret_f64")) return 0xbd;
    if (std.mem.eql(u8, name, "f32.reinterpret_i32")) return 0xbe;
    if (std.mem.eql(u8, name, "f64.reinterpret_i64")) return 0xbf;
    if (std.mem.eql(u8, name, "i32.extend8_s")) return 0xc0;
    if (std.mem.eql(u8, name, "i32.extend16_s")) return 0xc1;
    if (std.mem.eql(u8, name, "i64.extend8_s")) return 0xc2;
    if (std.mem.eql(u8, name, "i64.extend16_s")) return 0xc3;
    if (std.mem.eql(u8, name, "i64.extend32_s")) return 0xc4;

    return null;
}

/// Memory load/store descriptor.
pub struct MemOpInfo {
    pub opcode: u8,
    pub natural_align: u64,
}

/// Lookup table for Core WebAssembly memory load/store opcodes (`0x28` .. `0x3e`).
pub fn lookupMemOp(name: []const u8): MemOpInfo? {
    if (std.mem.eql(u8, name, "i32.load")) return MemOpInfo { opcode: 0x28, natural_align: 4 };
    if (std.mem.eql(u8, name, "i64.load")) return MemOpInfo { opcode: 0x29, natural_align: 8 };
    if (std.mem.eql(u8, name, "f32.load")) return MemOpInfo { opcode: 0x2a, natural_align: 4 };
    if (std.mem.eql(u8, name, "f64.load")) return MemOpInfo { opcode: 0x2b, natural_align: 8 };
    if (std.mem.eql(u8, name, "i32.load8_s")) return MemOpInfo { opcode: 0x2c, natural_align: 1 };
    if (std.mem.eql(u8, name, "i32.load8_u")) return MemOpInfo { opcode: 0x2d, natural_align: 1 };
    if (std.mem.eql(u8, name, "i32.load16_s")) return MemOpInfo { opcode: 0x2e, natural_align: 2 };
    if (std.mem.eql(u8, name, "i32.load16_u")) return MemOpInfo { opcode: 0x2f, natural_align: 2 };
    if (std.mem.eql(u8, name, "i64.load8_s")) return MemOpInfo { opcode: 0x30, natural_align: 1 };
    if (std.mem.eql(u8, name, "i64.load8_u")) return MemOpInfo { opcode: 0x31, natural_align: 1 };
    if (std.mem.eql(u8, name, "i64.load16_s")) return MemOpInfo { opcode: 0x32, natural_align: 2 };
    if (std.mem.eql(u8, name, "i64.load16_u")) return MemOpInfo { opcode: 0x33, natural_align: 2 };
    if (std.mem.eql(u8, name, "i64.load32_s")) return MemOpInfo { opcode: 0x34, natural_align: 4 };
    if (std.mem.eql(u8, name, "i64.load32_u")) return MemOpInfo { opcode: 0x35, natural_align: 4 };
    if (std.mem.eql(u8, name, "i32.store")) return MemOpInfo { opcode: 0x36, natural_align: 4 };
    if (std.mem.eql(u8, name, "i64.store")) return MemOpInfo { opcode: 0x37, natural_align: 8 };
    if (std.mem.eql(u8, name, "f32.store")) return MemOpInfo { opcode: 0x38, natural_align: 4 };
    if (std.mem.eql(u8, name, "f64.store")) return MemOpInfo { opcode: 0x39, natural_align: 8 };
    if (std.mem.eql(u8, name, "i32.store8")) return MemOpInfo { opcode: 0x3a, natural_align: 1 };
    if (std.mem.eql(u8, name, "i32.store16")) return MemOpInfo { opcode: 0x3b, natural_align: 2 };
    if (std.mem.eql(u8, name, "i64.store8")) return MemOpInfo { opcode: 0x3c, natural_align: 1 };
    if (std.mem.eql(u8, name, "i64.store16")) return MemOpInfo { opcode: 0x3d, natural_align: 2 };
    if (std.mem.eql(u8, name, "i64.store32")) return MemOpInfo { opcode: 0x3e, natural_align: 4 };
    return null;
}

/// Parses an entire `Expression` (flat and/or folded instructions until end of current parser scope).
pub fn parseExpression(p: *Parser): Expression! {
    const alloc = p.alloc();
    let expr = Expression.init();
    expr.instrs.alloc = alloc;
    errdefer expr.deinit(alloc);

    while (!p.isEmpty()) {
        try parseInstructionInto(p, &expr.instrs);
    }
    return expr;
}

/// Parses a single instruction (either folded `(...)` or flat) and appends its unfolded sequence into `out`.
pub fn parseInstructionInto(p: *Parser, out: *ManagedVec<Instruction>): void! {
    if (out.buf.len == 0) out.alloc = p.alloc();
    if (p.peekLParen()) {
        let sub = try p.enterParens();
        try parseFoldedInstruction(&sub, out);
        try sub.expectEmpty();
        return;
    }
    const inst = try parseFlatInstruction(p);
    try out.push(inst);
}

/// Parses a folded S-expression instruction `(op immediates... (child1) (child2)...)` and unfolds it
/// into postfix stack order into `out`.
fn parseFoldedInstruction(p: *Parser, out: *ManagedVec<Instruction>): void! {
    const alloc = p.alloc();
    if (out.buf.len == 0) out.alloc = alloc;
    const span = p.curSpan();

    // Special folded control-flow forms: `block`, `loop`, `if`, `try_table`
    if (p.peekKeyword("block")) {
        * = try p.parseKeyword("block");
        let inst = Instruction.init(InstrKind.Block, span);
        inst.block_type = try parseBlockType(p);
        try out.push(inst);
        while (!p.isEmpty()) {
            try parseInstructionInto(p, out);
        }
        try out.push(Instruction.init(InstrKind.End, p.curSpan()));
        return;
    }

    if (p.peekKeyword("loop")) {
        * = try p.parseKeyword("loop");
        let inst = Instruction.init(InstrKind.Loop, span);
        inst.block_type = try parseBlockType(p);
        try out.push(inst);
        while (!p.isEmpty()) {
            try parseInstructionInto(p, out);
        }
        try out.push(Instruction.init(InstrKind.End, p.curSpan()));
        return;
    }

    if (p.peekKeyword("if")) {
        * = try p.parseKeyword("if");
        let if_inst = Instruction.init(InstrKind.If, span);
        if_inst.block_type = try parseBlockType(p);

        // Parse any condition operand folded expressions before `(then ...)`
        while (p.peekLParen() && !p.peek2Keyword("then")) {
            let cond_sub = try p.enterParens();
            try parseFoldedInstruction(&cond_sub, out);
            try cond_sub.expectEmpty();
        }

        try out.push(if_inst);

        // Mandatory `(then ...)`
        if (p.peek2Keyword("then")) {
            let then_sub = try p.enterParens();
            * = try then_sub.parseKeyword("then");
            while (!then_sub.isEmpty()) {
                try parseInstructionInto(&then_sub, out);
            }
        }

        // Optional `(else ...)`
        if (p.peek2Keyword("else")) {
            let else_sub = try p.enterParens();
            const else_span = try else_sub.parseKeyword("else");
            try out.push(Instruction.init(InstrKind.Else, else_span));
            while (!else_sub.isEmpty()) {
                try parseInstructionInto(&else_sub, out);
            }
        }

        try out.push(Instruction.init(InstrKind.End, p.curSpan()));
        return;
    }

    if (p.peekKeyword("try_table")) {
        * = try p.parseKeyword("try_table");
        let inst = try parseTryTableHeader(p, span);
        try out.push(inst);
        while (!p.isEmpty()) {
            try parseInstructionInto(p, out);
        }
        try out.push(Instruction.init(InstrKind.End, p.curSpan()));
        return;
    }

    // General folded instruction: parse the head instruction + its immediates first,
    // then recursively emit all folded operand sub-expressions BEFORE the head instruction!
    const head = try parseFlatInstruction(p);
    while (!p.isEmpty()) {
        if (!p.peekLParen()) {
            p.fail("expected folded operand expression '('");
            return error.UnexpectedToken;
        }
        let child = try p.enterParens();
        try parseFoldedInstruction(&child, out);
        try child.expectEmpty();
    }
    try out.push(head);
}

fn parseTryTableHeader(p: *Parser, span: Span): Instruction! {
    const alloc = p.alloc();
    let inst = Instruction.init(InstrKind.TryTable, span);
    inst.catches.alloc = alloc;
    errdefer inst.deinit(alloc);
    inst.block_type = try parseBlockType(p);

    while (p.peek2Keyword("catch")
        || p.peek2Keyword("catch_ref")
        || p.peek2Keyword("catch_all")
        || p.peek2Keyword("catch_all_ref"))
    {
        let csub = try p.enterParens();
        if (csub.tryParseKeyword("catch")) {
            const tag = try csub.parseIndex();
            const lbl = try csub.parseIndex();
            try csub.expectEmpty();
            try inst.catches.push(TryTableCatch { kind: CatchKind.Catch, tag: tag, label: lbl });
        } else if (csub.tryParseKeyword("catch_ref")) {
            const tag = try csub.parseIndex();
            const lbl = try csub.parseIndex();
            try csub.expectEmpty();
            try inst.catches.push(TryTableCatch { kind: CatchKind.CatchRef, tag: tag, label: lbl });
        } else if (csub.tryParseKeyword("catch_all")) {
            const lbl = try csub.parseIndex();
            try csub.expectEmpty();
            try inst.catches.push(TryTableCatch { kind: CatchKind.CatchAll, tag: Index.fromNum(0, span), label: lbl });
        } else {
            * = try csub.parseKeyword("catch_all_ref");
            const lbl = try csub.parseIndex();
            try csub.expectEmpty();
            try inst.catches.push(TryTableCatch { kind: CatchKind.CatchAllRef, tag: Index.fromNum(0, span), label: lbl });
        }
    }
    return inst;
}

/// Parses a single flat (non-folded) WebAssembly instruction and its immediate arguments.
pub fn parseFlatInstruction(p: *Parser): Instruction! {
    const alloc = p.alloc();
    const span = p.curSpan();
    const kw = try p.parseAnyKeyword();

    // 1. Simple single-byte no-immediate opcodes
    if (op := lookupSimpleOp(kw)) {
        return Instruction.simple(op, span);
    }

    // 2. Standard memory loads & stores
    if (mop := lookupMemOp(kw)) {
        let inst = Instruction.init(InstrKind.MemOp, span);
        inst.opcode = mop.opcode;
        inst.mem_arg = try p.parseMemArg(mop.natural_align);
        return inst;
    }

    // 3. Control flow
    if (std.mem.eql(u8, kw, "block")) {
        let inst = Instruction.init(InstrKind.Block, span);
        inst.block_type = try parseBlockType(p);
        return inst;
    }
    if (std.mem.eql(u8, kw, "loop")) {
        let inst = Instruction.init(InstrKind.Loop, span);
        inst.block_type = try parseBlockType(p);
        return inst;
    }
    if (std.mem.eql(u8, kw, "if")) {
        let inst = Instruction.init(InstrKind.If, span);
        inst.block_type = try parseBlockType(p);
        return inst;
    }
    if (std.mem.eql(u8, kw, "else")) {
        let inst = Instruction.init(InstrKind.Else, span);
        inst.end_label = try p.tryParseId();
        return inst;
    }
    if (std.mem.eql(u8, kw, "end")) {
        let inst = Instruction.init(InstrKind.End, span);
        inst.end_label = try p.tryParseId();
        return inst;
    }
    if (std.mem.eql(u8, kw, "try_table")) {
        return try parseTryTableHeader(p, span);
    }
    if (std.mem.eql(u8, kw, "throw")) {
        let inst = Instruction.init(InstrKind.Throw, span);
        inst.idx1 = try p.parseIndex();
        return inst;
    }
    if (std.mem.eql(u8, kw, "throw_ref")) {
        return Instruction.init(InstrKind.ThrowRef, span);
    }
    if (std.mem.eql(u8, kw, "br")) {
        let inst = Instruction.init(InstrKind.Br, span);
        inst.idx1 = try p.parseIndex();
        return inst;
    }
    if (std.mem.eql(u8, kw, "br_if")) {
        let inst = Instruction.init(InstrKind.BrIf, span);
        inst.idx1 = try p.parseIndex();
        return inst;
    }
    if (std.mem.eql(u8, kw, "br_table")) {
        let inst = Instruction.init(InstrKind.BrTable, span);
        inst.br_targets.alloc = alloc;
        errdefer inst.deinit(alloc);
        while (p.peekIndex()) {
            try inst.br_targets.push(try p.parseIndex());
        }
        if (inst.br_targets.items.len == 0) {
            p.fail("br_table requires at least one default label");
            return error.UnexpectedToken;
        }
        return inst;
    }
    if (std.mem.eql(u8, kw, "call")) {
        let inst = Instruction.init(InstrKind.Call, span);
        inst.idx1 = try p.parseIndex();
        return inst;
    }
    if (std.mem.eql(u8, kw, "return_call")) {
        let inst = Instruction.init(InstrKind.ReturnCall, span);
        inst.idx1 = try p.parseIndex();
        return inst;
    }
    if (std.mem.eql(u8, kw, "call_indirect")) {
        let inst = Instruction.init(InstrKind.CallIndirect, span);
        inst.idx1 = if (p.peekIndex()) try p.parseIndex() else Index.fromNum(0, span);
        inst.type_use = try parseTypeUse(p);
        return inst;
    }
    if (std.mem.eql(u8, kw, "return_call_indirect")) {
        let inst = Instruction.init(InstrKind.ReturnCallIndirect, span);
        inst.idx1 = if (p.peekIndex()) try p.parseIndex() else Index.fromNum(0, span);
        inst.type_use = try parseTypeUse(p);
        return inst;
    }
    if (std.mem.eql(u8, kw, "call_ref")) {
        let inst = Instruction.init(InstrKind.CallRef, span);
        inst.idx1 = try p.parseIndex();
        return inst;
    }
    if (std.mem.eql(u8, kw, "return_call_ref")) {
        let inst = Instruction.init(InstrKind.ReturnCallRef, span);
        inst.idx1 = try p.parseIndex();
        return inst;
    }
    if (std.mem.eql(u8, kw, "select")) {
        if (p.peek2Keyword("result")) {
            let inst = Instruction.init(InstrKind.SelectTyped, span);
            inst.select_types.alloc = alloc;
            errdefer inst.deinit(alloc);
            while (p.peek2Keyword("result")) {
                let rsub = try p.enterParens();
                * = try rsub.parseKeyword("result");
                while (!rsub.isEmpty()) {
                    try inst.select_types.push(try parseValType(&rsub));
                }
            }
            return inst;
        }
        return Instruction.init(InstrKind.Select, span);
    }

    // 4. Variables, Tables, Memory size/grow
    if (std.mem.eql(u8, kw, "local.get") || std.mem.eql(u8, kw, "get_local")) {
        let inst = Instruction.init(InstrKind.LocalGet, span);
        inst.idx1 = try p.parseIndex();
        return inst;
    }
    if (std.mem.eql(u8, kw, "local.set") || std.mem.eql(u8, kw, "set_local")) {
        let inst = Instruction.init(InstrKind.LocalSet, span);
        inst.idx1 = try p.parseIndex();
        return inst;
    }
    if (std.mem.eql(u8, kw, "local.tee") || std.mem.eql(u8, kw, "tee_local")) {
        let inst = Instruction.init(InstrKind.LocalTee, span);
        inst.idx1 = try p.parseIndex();
        return inst;
    }
    if (std.mem.eql(u8, kw, "global.get") || std.mem.eql(u8, kw, "get_global")) {
        let inst = Instruction.init(InstrKind.GlobalGet, span);
        inst.idx1 = try p.parseIndex();
        return inst;
    }
    if (std.mem.eql(u8, kw, "global.set") || std.mem.eql(u8, kw, "set_global")) {
        let inst = Instruction.init(InstrKind.GlobalSet, span);
        inst.idx1 = try p.parseIndex();
        return inst;
    }
    if (std.mem.eql(u8, kw, "table.get")) {
        let inst = Instruction.init(InstrKind.TableGet, span);
        inst.idx1 = if (p.peekIndex()) try p.parseIndex() else Index.fromNum(0, span);
        return inst;
    }
    if (std.mem.eql(u8, kw, "table.set")) {
        let inst = Instruction.init(InstrKind.TableSet, span);
        inst.idx1 = if (p.peekIndex()) try p.parseIndex() else Index.fromNum(0, span);
        return inst;
    }
    if (std.mem.eql(u8, kw, "memory.size")) {
        let inst = Instruction.init(InstrKind.MemorySize, span);
        inst.idx1 = if (p.peekIndex()) try p.parseIndex() else Index.fromNum(0, span);
        return inst;
    }
    if (std.mem.eql(u8, kw, "memory.grow")) {
        let inst = Instruction.init(InstrKind.MemoryGrow, span);
        inst.idx1 = if (p.peekIndex()) try p.parseIndex() else Index.fromNum(0, span);
        return inst;
    }

    // 5. Numeric constants
    if (std.mem.eql(u8, kw, "i32.const")) {
        let inst = Instruction.init(InstrKind.I32Const, span);
        inst.i32_val = try p.parseI32();
        return inst;
    }
    if (std.mem.eql(u8, kw, "i64.const")) {
        let inst = Instruction.init(InstrKind.I64Const, span);
        inst.i64_val = try p.parseI64();
        return inst;
    }
    if (std.mem.eql(u8, kw, "f32.const")) {
        let inst = Instruction.init(InstrKind.F32Const, span);
        inst.f32_val = try p.parseF32();
        return inst;
    }
    if (std.mem.eql(u8, kw, "f64.const")) {
        let inst = Instruction.init(InstrKind.F64Const, span);
        inst.f64_val = try p.parseF64();
        return inst;
    }

    // 6. Reference Types
    if (std.mem.eql(u8, kw, "ref.null")) {
        let inst = Instruction.init(InstrKind.RefNull, span);
        inst.heap_type = try parseHeapType(p);
        return inst;
    }
    if (std.mem.eql(u8, kw, "ref.is_null")) return Instruction.init(InstrKind.RefIsNull, span);
    if (std.mem.eql(u8, kw, "ref.func")) {
        let inst = Instruction.init(InstrKind.RefFunc, span);
        inst.idx1 = try p.parseIndex();
        return inst;
    }
    if (std.mem.eql(u8, kw, "ref.eq")) return Instruction.init(InstrKind.RefEq, span);
    if (std.mem.eql(u8, kw, "ref.as_non_null")) return Instruction.init(InstrKind.RefAsNonNull, span);
    if (std.mem.eql(u8, kw, "br_on_null")) {
        let inst = Instruction.init(InstrKind.BrOnNull, span);
        inst.idx1 = try p.parseIndex();
        return inst;
    }
    if (std.mem.eql(u8, kw, "br_on_non_null")) {
        let inst = Instruction.init(InstrKind.BrOnNonNull, span);
        inst.idx1 = try p.parseIndex();
        return inst;
    }

    // 7. 0xfc Misc / Bulk Memory / Table ops
    if (fc := lookupMiscFcOp(kw)) {
        switch (fc.imm) {
            MiscFcImmKind.None => {
                let inst = Instruction.init(InstrKind.PrefixedSimple, span);
                inst.prefix = 0xfc;
                inst.sub_opcode = fc.sub_opcode;
                return inst;
            },
            MiscFcImmKind.MemoryInit => {
                let inst = Instruction.init(InstrKind.MemoryInit, span);
                const first = try p.parseIndex();
                if (p.peekIndex()) {
                    // memory.init $mem $data
                    inst.idx2 = first;
                    inst.idx1 = try p.parseIndex();
                } else {
                    inst.idx1 = first;
                    inst.idx2 = Index.fromNum(0, span);
                }
                return inst;
            },
            MiscFcImmKind.DataDrop => {
                let inst = Instruction.init(InstrKind.DataDrop, span);
                inst.idx1 = try p.parseIndex();
                return inst;
            },
            MiscFcImmKind.MemoryCopy => {
                let inst = Instruction.init(InstrKind.MemoryCopy, span);
                if (p.peekIndex()) {
                    inst.idx1 = try p.parseIndex();
                    inst.idx2 = try p.parseIndex();
                } else {
                    inst.idx1 = Index.fromNum(0, span);
                    inst.idx2 = Index.fromNum(0, span);
                }
                return inst;
            },
            MiscFcImmKind.MemoryFill => {
                let inst = Instruction.init(InstrKind.MemoryFill, span);
                inst.idx1 = if (p.peekIndex()) try p.parseIndex() else Index.fromNum(0, span);
                return inst;
            },
            MiscFcImmKind.TableInit => {
                let inst = Instruction.init(InstrKind.TableInit, span);
                const first = try p.parseIndex();
                if (p.peekIndex()) {
                    inst.idx2 = first;
                    inst.idx1 = try p.parseIndex();
                } else {
                    inst.idx1 = first;
                    inst.idx2 = Index.fromNum(0, span);
                }
                return inst;
            },
            MiscFcImmKind.ElemDrop => {
                let inst = Instruction.init(InstrKind.ElemDrop, span);
                inst.idx1 = try p.parseIndex();
                return inst;
            },
            MiscFcImmKind.TableCopy => {
                let inst = Instruction.init(InstrKind.TableCopy, span);
                if (p.peekIndex()) {
                    inst.idx1 = try p.parseIndex();
                    inst.idx2 = try p.parseIndex();
                } else {
                    inst.idx1 = Index.fromNum(0, span);
                    inst.idx2 = Index.fromNum(0, span);
                }
                return inst;
            },
            MiscFcImmKind.TableIdx => {
                const kind = if (fc.sub_opcode == 0x0f) InstrKind.TableGrow else if (fc.sub_opcode == 0x10) InstrKind.TableSize else InstrKind.TableFill;
                let inst = Instruction.init(kind, span);
                inst.idx1 = if (p.peekIndex()) try p.parseIndex() else Index.fromNum(0, span);
                return inst;
            },
        }
    }

    // 8. 0xfd SIMD & Relaxed SIMD ops
    if (simd := lookupSimdOp(kw)) {
        switch (simd.imm) {
            SimdImmKind.None => {
                let inst = Instruction.init(InstrKind.PrefixedSimple, span);
                inst.prefix = 0xfd;
                inst.sub_opcode = simd.sub_opcode;
                return inst;
            },
            SimdImmKind.MemArg => {
                let inst = Instruction.init(InstrKind.PrefixedMemArg, span);
                inst.prefix = 0xfd;
                inst.sub_opcode = simd.sub_opcode;
                inst.mem_arg = try p.parseMemArg(simd.natural_align);
                return inst;
            },
            SimdImmKind.MemArgLane => {
                let inst = Instruction.init(InstrKind.SimdMemLane, span);
                inst.prefix = 0xfd;
                inst.sub_opcode = simd.sub_opcode;
                inst.mem_arg = try p.parseMemArg(simd.natural_align);
                inst.lane = try p.parseU8();
                return inst;
            },
            SimdImmKind.V128Const => {
                let inst = Instruction.init(InstrKind.SimdV128Const, span);
                inst.prefix = 0xfd;
                inst.sub_opcode = 0x0c;
                const v = try parseV128Const(p);
                inst.v128_val = v.toLeBytes();
                return inst;
            },
            SimdImmKind.ShuffleLanes => {
                let inst = Instruction.init(InstrKind.SimdShuffle, span);
                inst.prefix = 0xfd;
                inst.sub_opcode = 0x0d;
                inst.v128_val = try parseShuffleLanes(p);
                return inst;
            },
            SimdImmKind.LaneIdx => {
                let inst = Instruction.init(InstrKind.SimdLane, span);
                inst.prefix = 0xfd;
                inst.sub_opcode = simd.sub_opcode;
                const lane = try p.parseU8();
                if (lane >= simd.max_lane) {
                    p.fail("SIMD lane index out of range");
                    return error.InvalidIndex;
                }
                inst.lane = lane;
                return inst;
            },
        }
    }

    // 9. 0xfb GC ops
    if (gc := lookupGcOp(kw)) {
        switch (gc.imm) {
            GcImmKind.None => {
                let inst = Instruction.init(InstrKind.PrefixedSimple, span);
                inst.prefix = 0xfb;
                inst.sub_opcode = gc.sub_opcode;
                return inst;
            },
            GcImmKind.TypeIdx => {
                let inst = Instruction.init(InstrKind.GcTypeOp, span);
                inst.prefix = 0xfb;
                inst.sub_opcode = gc.sub_opcode;
                inst.idx1 = try p.parseIndex();
                return inst;
            },
            GcImmKind.StructField => {
                let inst = Instruction.init(InstrKind.GcStructField, span);
                inst.prefix = 0xfb;
                inst.sub_opcode = gc.sub_opcode;
                inst.idx1 = try p.parseIndex();
                inst.idx2 = try p.parseIndex();
                return inst;
            },
            GcImmKind.ArrayNewFixed => {
                let inst = Instruction.init(InstrKind.GcArrayNewFixed, span);
                inst.prefix = 0xfb;
                inst.sub_opcode = gc.sub_opcode;
                inst.idx1 = try p.parseIndex();
                inst.count = try p.parseU32();
                return inst;
            },
            GcImmKind.ArrayNewData => {
                let inst = Instruction.init(InstrKind.GcArrayNewData, span);
                inst.prefix = 0xfb;
                inst.sub_opcode = gc.sub_opcode;
                inst.idx1 = try p.parseIndex();
                inst.idx2 = try p.parseIndex();
                return inst;
            },
            GcImmKind.ArrayNewElem => {
                let inst = Instruction.init(InstrKind.GcArrayNewElem, span);
                inst.prefix = 0xfb;
                inst.sub_opcode = gc.sub_opcode;
                inst.idx1 = try p.parseIndex();
                inst.idx2 = try p.parseIndex();
                return inst;
            },
            GcImmKind.ArrayCopy => {
                let inst = Instruction.init(InstrKind.GcArrayCopy, span);
                inst.prefix = 0xfb;
                inst.sub_opcode = gc.sub_opcode;
                inst.idx1 = try p.parseIndex();
                inst.idx2 = try p.parseIndex();
                return inst;
            },
            GcImmKind.ArrayInitData => {
                let inst = Instruction.init(InstrKind.GcArrayInitData, span);
                inst.prefix = 0xfb;
                inst.sub_opcode = gc.sub_opcode;
                inst.idx1 = try p.parseIndex();
                inst.idx2 = try p.parseIndex();
                return inst;
            },
            GcImmKind.ArrayInitElem => {
                let inst = Instruction.init(InstrKind.GcArrayInitElem, span);
                inst.prefix = 0xfb;
                inst.sub_opcode = gc.sub_opcode;
                inst.idx1 = try p.parseIndex();
                inst.idx2 = try p.parseIndex();
                return inst;
            },
            GcImmKind.RefType => {
                const is_test = gc.sub_opcode == 0x14;
                let inst = Instruction.init(if (is_test) InstrKind.GcRefTest else InstrKind.GcRefCast, span);
                inst.prefix = 0xfb;
                inst.ref_type = try parseRefType(p);
                inst.sub_opcode = if (is_test) (if (inst.ref_type.nullable) 0x15 else 0x14) else (if (inst.ref_type.nullable) 0x17 else 0x16);
                return inst;
            },
            GcImmKind.BrOnCast => {
                let inst = Instruction.init(InstrKind.GcBrOnCast, span);
                inst.prefix = 0xfb;
                inst.sub_opcode = gc.sub_opcode;
                inst.br_on_cast.label = try p.parseIndex();
                inst.br_on_cast.from_type = try parseRefType(p);
                inst.br_on_cast.to_type = try parseRefType(p);
                return inst;
            },
        }
    }

    // 10. 0xfe Threads / Atomics ops
    if (atom := lookupAtomicOp(kw)) {
        switch (atom.imm) {
            AtomicImmKind.Fence => {
                let inst = Instruction.init(InstrKind.AtomicFence, span);
                inst.prefix = 0xfe;
                inst.sub_opcode = 0x03;
                return inst;
            },
            AtomicImmKind.MemArg => {
                let inst = Instruction.init(InstrKind.PrefixedMemArg, span);
                inst.prefix = 0xfe;
                inst.sub_opcode = atom.sub_opcode;
                inst.mem_arg = try p.parseMemArg(atom.natural_align);
                return inst;
            },
        }
    }

    p.fail("unknown WebAssembly instruction");
    return error.UnexpectedToken;
}
