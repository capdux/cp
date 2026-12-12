// A frontend for building Cranelift IR from other languages.
//
// Provides `FunctionBuilderContext`, `FunctionBuilder`, `FuncInstBuilder`,
// `UseVariableError`, `DefVariableError`, and memory helper emitters.
//
// Ported faithfully from `cranelift-frontend@0.138.1/src/frontend.rs`.

const std = @import("std");
import { EntitySet, PackedOption, PrimaryMap, SecondaryMap } from "cranelift-entity";
import { Variable } from "./variable.cp";
import { SSABuilder, SideEffects } from "./ssa.cp";
import { SafepointSpiller, MakeAliasRegionFn } from "./safepoints.cp";
import {
    AbiParam, Block, BlockArg, Constant, DataFlowGraph, DynamicStackSlot,
    DynamicStackSlotData, ExceptionTable, ExceptionTableData, ExtFuncData,
    ExternalName, FuncCursor, FuncRef, Function, GlobalValue, GlobalValueData,
    Inst, InstructionData, IntCC, JumpTable, JumpTableData, LibCall, MemFlagsData,
    Opcode, RelSourceLoc, SigRef, Signature, SourceLoc, StackSlot, StackSlotData,
    TargetFrontendConfig, Type, Value, ValueLabel, ValueLabelStart,
    INVALID, I8, I16, I32, I64, I128, F16, F32, F64, F128,
} from "./ir.cp";

// ---------------------------------------------------------------------------
// BlockStatus & Error Types
// ---------------------------------------------------------------------------

pub enum BlockStatus: u8 { Empty = 0, Partial = 1, Filled = 2 }

pub enum UseVariableErrorKind: u8 { UsedBeforeDeclared = 0 }

pub struct UseVariableError {
    pub kind: UseVariableErrorKind,
    pub variable: Variable,
    pub static fn usedBeforeDeclared(v: Variable): UseVariableError {
        return UseVariableError { kind: UseVariableErrorKind.UsedBeforeDeclared, variable: v };
    }
}

pub struct TryUseVarResult {
    pub ok: bool,
    pub value: Value,
    pub err: UseVariableError,
}

pub enum DefVariableErrorKind: u8 { TypeMismatch = 0, DefinedBeforeDeclared = 1 }

pub struct DefVariableError {
    pub kind: DefVariableErrorKind,
    pub variable: Variable,
    pub value: Value,
    pub static fn typeMismatch(v: Variable, val: Value): DefVariableError {
        return DefVariableError { kind: DefVariableErrorKind.TypeMismatch, variable: v, value: val };
    }
    pub static fn definedBeforeDeclared(v: Variable): DefVariableError {
        return DefVariableError { kind: DefVariableErrorKind.DefinedBeforeDeclared, variable: v, value: Value.reservedValue() };
    }
}

pub struct TryDefVarResult {
    pub ok: bool,
    pub err: DefVariableError,
}

// ---------------------------------------------------------------------------
// FunctionBuilderContext
// ---------------------------------------------------------------------------

/// Reusable context holding allocations across multiple `FunctionBuilder` invocations.
pub struct FunctionBuilderContext {
    pub ssa: SSABuilder,
    pub status: SecondaryMap(Block, BlockStatus),
    pub variables: PrimaryMap(Variable, Type),
    pub safepoints: SafepointSpiller,
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator): FunctionBuilderContext {
        return FunctionBuilderContext {
            ssa: SSABuilder.init(allocator),
            status: SecondaryMap(Block, BlockStatus).withDefault(BlockStatus.Empty, allocator),
            variables: PrimaryMap(Variable, Type).init(allocator),
            safepoints: SafepointSpiller.init(allocator),
            allocator: allocator,
        };
    }
    pub static fn new(): FunctionBuilderContext { return FunctionBuilderContext.init(std.heap.page_allocator); }
    pub fn deinit(*_) { _.ssa.deinit(); _.status.deinit(); _.variables.deinit(); _.safepoints.deinit(); }
    pub fn clear(*_) {
        _.ssa.clear();
        _.status.clear();
        _.variables.clear();
        _.safepoints.clear();
        _.safepoints.make_alias_region = null;
    }
    pub fn isEmpty(): bool { return _.ssa.isEmpty() and _.status.isEmpty() and _.variables.isEmpty(); }
}

// ---------------------------------------------------------------------------
// FuncInstBuilder
// ---------------------------------------------------------------------------

/// Instruction builder attached to the current `Block` of a `FunctionBuilder`.
pub struct FuncInstBuilder {
    pub builder: *FunctionBuilder,
    pub block: Block,

    pub static fn new(builder: *FunctionBuilder, block: Block): FuncInstBuilder {
        return FuncInstBuilder { builder: builder, block: block };
    }
    pub fn dataFlowGraph(*_): *DataFlowGraph { return &_.builder.func.dfg; }

    /// Build and append an instruction to the current block, updating CFG predecessors
    /// and block filled status.
    pub fn build(*_, data: InstructionData, ctrl_typevar: Type): !Inst {
        try _.builder.ensureInsertedBlock();
        const inst = try _.builder.func.dfg.makeInst(data);
        * = try _.builder.func.dfg.makeInstResults(inst, ctrl_typevar);
        try _.builder.func.layout.appendInst(inst, _.block);
        if (!_.builder.srcloc_val.isDefault()) {
            try _.builder.func.setSrcloc(inst, _.builder.srcloc_val);
        }

        const op = _.builder.func.dfg.insts.atRef(inst).op;
        if (op == Opcode.Jump) {
            const target = _.builder.func.dfg.blockCallBlock(_.builder.func.dfg.insts.atRef(inst).block_calls[0]);
            try _.builder.declareSuccessor(target, inst);
        } else if (op == Opcode.Brif) {
            const b_then = _.builder.func.dfg.blockCallBlock(_.builder.func.dfg.insts.atRef(inst).block_calls[0]);
            const b_else = _.builder.func.dfg.blockCallBlock(_.builder.func.dfg.insts.atRef(inst).block_calls[1]);
            try _.builder.declareSuccessor(b_then, inst);
            if (!b_then.eql(b_else)) { try _.builder.declareSuccessor(b_else, inst); }
        } else if (op == Opcode.BrTable or op == Opcode.TryCall or op == Opcode.TryCallIndirect) {
            const branches = _.builder.func.dfg.instBranchDestinations(inst);
            let unique = EntitySet(Block).init(_.builder.func_ctx.allocator);
            defer unique.deinit();
            let i: usize = 0;
            while (i < branches.len) {
                const target = _.builder.func.dfg.blockCallBlock(branches[i]);
                if (try unique.insert(target)) {
                    try _.builder.func_ctx.ssa.declareBlockPredecessor(target, inst);
                }
                i += 1;
            }
        } else {
            std.debug.assert(!op.isBranch());
        }

        if (op.isTerminator()) { try _.builder.fillCurrentBlock(); }
        return inst;
    }

    pub fn buildAuxInst(*_, data: InstructionData, ctrl_typevar: Type): !Inst { return _.build(data, ctrl_typevar); }

    fn buildImm(*_, op: Opcode, ty: Type, imm: i64): !Value {
        let d = InstructionData.empty(op); d.imm = imm;
        return _.builder.func.dfg.firstResult(try _.build(d, ty));
    }
    fn buildConst(*_, op: Opcode, ty: Type, c: Constant): !Value {
        let d = InstructionData.empty(op); d.constant = PackedOption(Constant).some(c);
        return _.builder.func.dfg.firstResult(try _.build(d, ty));
    }
    fn buildUnary(*_, op: Opcode, ty: Type, x: Value): !Value {
        let d = InstructionData.empty(op);
        * = try d.args.push(x, &_.builder.func.dfg.value_lists);
        return _.builder.func.dfg.firstResult(try _.build(d, ty));
    }
    fn buildBinary(*_, op: Opcode, ty: Type, x: Value, y: Value): !Value {
        let d = InstructionData.empty(op);
        * = try d.args.push(x, &_.builder.func.dfg.value_lists);
        * = try d.args.push(y, &_.builder.func.dfg.value_lists);
        return _.builder.func.dfg.firstResult(try _.build(d, ty));
    }

    // --- Control Flow ---
    pub fn jump(*_, target: Block, args: []const BlockArg): !Inst {
        let d = InstructionData.empty(Opcode.Jump);
        d.block_calls[0] = try _.builder.func.dfg.blockCall(target, args);
        d.block_calls_len = 1;
        return _.build(d, INVALID);
    }
    pub fn brif(*_, cond: Value, b_then: Block, a_then: []const BlockArg, b_else: Block, a_else: []const BlockArg): !Inst {
        let d = InstructionData.empty(Opcode.Brif);
        * = try d.args.push(cond, &_.builder.func.dfg.value_lists);
        d.block_calls[0] = try _.builder.func.dfg.blockCall(b_then, a_then);
        d.block_calls[1] = try _.builder.func.dfg.blockCall(b_else, a_else);
        d.block_calls_len = 2;
        return _.build(d, INVALID);
    }
    pub fn brTable(*_, x: Value, table: JumpTable): !Inst {
        let d = InstructionData.empty(Opcode.BrTable);
        * = try d.args.push(x, &_.builder.func.dfg.value_lists);
        d.jump_table = PackedOption(JumpTable).some(table);
        return _.build(d, INVALID);
    }
    pub fn return_(*_, rvals: []const Value): !Inst {
        let d = InstructionData.empty(Opcode.Return);
        try d.args.extendSlice(rvals, &_.builder.func.dfg.value_lists);
        return _.build(d, INVALID);
    }
    pub fn trap(*_, code: u16): !Inst {
        let d = InstructionData.empty(Opcode.Trap); d.imm = @as(i64, code);
        return _.build(d, INVALID);
    }
    pub fn call(*_, func_ref: FuncRef, args: []const Value): !Inst {
        let d = InstructionData.empty(Opcode.Call);
        d.func_ref = PackedOption(FuncRef).some(func_ref);
        try d.args.extendSlice(args, &_.builder.func.dfg.value_lists);
        return _.build(d, INVALID);
    }
    pub fn callIndirect(*_, sig_ref: SigRef, callee: Value, args: []const Value): !Inst {
        let d = InstructionData.empty(Opcode.CallIndirect);
        d.sig_ref = PackedOption(SigRef).some(sig_ref);
        * = try d.args.push(callee, &_.builder.func.dfg.value_lists);
        try d.args.extendSlice(args, &_.builder.func.dfg.value_lists);
        return _.build(d, INVALID);
    }
    pub fn tryCall(*_, func_ref: FuncRef, args: []const Value, exception: ExceptionTable): !Inst {
        let d = InstructionData.empty(Opcode.TryCall);
        d.func_ref = PackedOption(FuncRef).some(func_ref);
        d.exception_table = PackedOption(ExceptionTable).some(exception);
        try d.args.extendSlice(args, &_.builder.func.dfg.value_lists);
        return _.build(d, INVALID);
    }
    pub fn tryCallIndirect(*_, callee: Value, args: []const Value, exception: ExceptionTable): !Inst {
        let d = InstructionData.empty(Opcode.TryCallIndirect);
        d.exception_table = PackedOption(ExceptionTable).some(exception);
        * = try d.args.push(callee, &_.builder.func.dfg.value_lists);
        try d.args.extendSlice(args, &_.builder.func.dfg.value_lists);
        return _.build(d, INVALID);
    }

    // --- Constants, Arithmetic, Comparisons & Conversions ---
    pub fn iconst(*_, ty: Type, imm: i64): !Value { return _.buildImm(Opcode.Iconst, ty, imm); }
    pub fn f16const(*_, bits: u16): !Value { return _.buildImm(Opcode.F16const, F16, @as(i64, bits)); }
    pub fn f32const(*_, bits: u32): !Value { return _.buildImm(Opcode.F32const, F32, @as(i64, bits)); }
    pub fn f64const(*_, bits: u64): !Value { return _.buildImm(Opcode.F64const, F64, @bitCast(bits)); }
    pub fn f128const(*_, c: Constant): !Value { return _.buildConst(Opcode.F128const, F128, c); }
    pub fn vconst(*_, ty: Type, c: Constant): !Value { return _.buildConst(Opcode.Vconst, ty, c); }
    pub fn splat(*_, ty: Type, x: Value): !Value { return _.buildUnary(Opcode.Splat, ty, x); }
    pub fn iadd(*_, x: Value, y: Value): !Value { return _.buildBinary(Opcode.Iadd, _.builder.func.dfg.valueType(x), x, y); }
    pub fn isub(*_, x: Value, y: Value): !Value { return _.buildBinary(Opcode.Isub, _.builder.func.dfg.valueType(x), x, y); }
    pub fn imul(*_, x: Value, y: Value): !Value { return _.buildBinary(Opcode.Imul, _.builder.func.dfg.valueType(x), x, y); }
    pub fn iconcat(*_, lo: Value, hi: Value): !Value { return _.buildBinary(Opcode.Iconcat, I128, lo, hi); }
    pub fn uextend(*_, ty: Type, x: Value): !Value { return _.buildUnary(Opcode.Uextend, ty, x); }
    pub fn sextend(*_, ty: Type, x: Value): !Value { return _.buildUnary(Opcode.Sextend, ty, x); }
    pub fn ireduce(*_, ty: Type, x: Value): !Value { return _.buildUnary(Opcode.Ireduce, ty, x); }

    pub fn iaddImm(*_, x: Value, imm: i64): !Value {
        let d = InstructionData.empty(Opcode.IaddImm); d.imm = imm;
        * = try d.args.push(x, &_.builder.func.dfg.value_lists);
        return _.builder.func.dfg.firstResult(try _.build(d, _.builder.func.dfg.valueType(x)));
    }
    pub fn iaddImmS(*_, x: Value, imm: i64): !Value { return _.iaddImm(x, imm); }
    pub fn icmp(*_, cond: IntCC, x: Value, y: Value): !Value {
        let d = InstructionData.empty(Opcode.Icmp); d.cond = cond;
        * = try d.args.push(x, &_.builder.func.dfg.value_lists);
        * = try d.args.push(y, &_.builder.func.dfg.value_lists);
        return _.builder.func.dfg.firstResult(try _.build(d, I8));
    }
    pub fn icmpImm(*_, cond: IntCC, x: Value, imm: i64): !Value {
        let d = InstructionData.empty(Opcode.IcmpImm); d.cond = cond; d.imm = imm;
        * = try d.args.push(x, &_.builder.func.dfg.value_lists);
        return _.builder.func.dfg.firstResult(try _.build(d, I8));
    }
    pub fn icmpImmU(*_, cond: IntCC, x: Value, imm: i64): !Value { return _.icmpImm(cond, x, imm); }
    pub fn icmpImmS(*_, cond: IntCC, x: Value, imm: i64): !Value { return _.icmpImm(cond, x, imm); }

    // --- Memory & Stack ---
    pub fn load(*_, ty: Type, flags: MemFlagsData, addr: Value, offset: i32): !Value {
        let d = InstructionData.empty(Opcode.Load); d.flags = flags; d.offset = offset;
        * = try d.args.push(addr, &_.builder.func.dfg.value_lists);
        return _.builder.func.dfg.firstResult(try _.build(d, ty));
    }
    pub fn store(*_, flags: MemFlagsData, val: Value, addr: Value, offset: i32): !Inst {
        let d = InstructionData.empty(Opcode.Store); d.flags = flags; d.offset = offset;
        * = try d.args.push(val, &_.builder.func.dfg.value_lists);
        * = try d.args.push(addr, &_.builder.func.dfg.value_lists);
        return _.build(d, INVALID);
    }
    pub fn stackAddr(*_, ty: Type, slot: StackSlot, offset: i32): !Value {
        let d = InstructionData.empty(Opcode.StackAddr);
        d.stack_slot = PackedOption(StackSlot).some(slot); d.offset = offset;
        return _.builder.func.dfg.firstResult(try _.build(d, ty));
    }
    pub fn stackLoad(*_, ty: Type, slot: StackSlot, offset: i32): !Value {
        let d = InstructionData.empty(Opcode.StackLoad);
        d.stack_slot = PackedOption(StackSlot).some(slot); d.offset = offset;
        return _.builder.func.dfg.firstResult(try _.build(d, ty));
    }
    pub fn stackStore(*_, val: Value, slot: StackSlot, offset: i32): !Inst {
        let d = InstructionData.empty(Opcode.StackStore);
        d.stack_slot = PackedOption(StackSlot).some(slot); d.offset = offset;
        * = try d.args.push(val, &_.builder.func.dfg.value_lists);
        return _.build(d, INVALID);
    }
    pub fn nop(*_): !Inst { return _.build(InstructionData.empty(Opcode.Nop), INVALID); }
}

// ---------------------------------------------------------------------------
// FunctionBuilder
// ---------------------------------------------------------------------------

/// Temporary object used to build a single Cranelift IR `Function`.
pub struct FunctionBuilder {
    pub func: *Function,
    srcloc_val: SourceLoc,
    pub func_ctx: *FunctionBuilderContext,
    position: PackedOption(Block),

    pub static fn new(func: *Function, func_ctx: *FunctionBuilderContext): FunctionBuilder {
        std.debug.assert(func_ctx.isEmpty());
        return FunctionBuilder {
            func: func,
            srcloc_val: SourceLoc.defaultValue(),
            func_ctx: func_ctx,
            position: PackedOption(Block).none(),
        };
    }

    pub fn currentBlock(): Block? { return _.position.expand(); }
    pub fn setSrcloc(*_, loc: SourceLoc) { _.srcloc_val = loc; }
    pub fn srcloc(): SourceLoc { return _.srcloc_val; }

    pub fn createBlock(*_): !Block {
        const block = try _.func.dfg.makeBlock();
        try _.func_ctx.ssa.declareBlock(block);
        return block;
    }
    pub fn setColdBlock(*_, block: Block): !void { try _.func.layout.setCold(block); }
    pub fn insertBlockAfter(*_, block: Block, after: Block): !void { try _.func.layout.insertBlockAfter(block, after); }

    pub fn switchToBlock(*_, block: Block) {
        std.debug.assert(
            _.position.isNone() or _.isUnreachable()
                or _.isPristine(_.position.unwrap()) or _.isFilled(_.position.unwrap()),
        );
        std.debug.assert(!_.isFilled(block));
        _.position = PackedOption(Block).some(block);
    }

    pub fn sealBlock(*_, block: Block): !void {
        let se = try _.func_ctx.ssa.sealBlock(block, _.func);
        defer se.deinit();
        try _.handleSsaSideEffects(&se);
    }

    pub fn sealAllBlocks(*_): !void {
        let se = try _.func_ctx.ssa.sealAllBlocks(_.func);
        defer se.deinit();
        try _.handleSsaSideEffects(&se);
    }

    pub fn declareVar(*_, ty: Type): !Variable { return _.func_ctx.variables.push(ty); }

    pub fn declareVarNeedsStackMap(*_, v: Variable): !void {
        const ty = _.func_ctx.variables.at(v);
        std.debug.assert(!ty.isInvalid() and ty.bytes() <= 16);
        try _.func_ctx.ssa.markVarNeedsStackMap(v);
    }

    pub fn tryUseVar(*_, v: Variable): !TryUseVarResult {
        try _.ensureInsertedBlock();
        const ty_ptr = _.func_ctx.variables.get(v) orelse {
            return TryUseVarResult { ok: false, value: Value.reservedValue(), err: UseVariableError.usedBeforeDeclared(v) };
        };
        const ty = ty_ptr.*;
        std.debug.assert(!ty.isInvalid());
        let res = try _.func_ctx.ssa.useVar(_.func, v, ty, _.position.unwrap());
        defer res.side_effects.deinit();
        try _.handleSsaSideEffects(&res.side_effects);
        return TryUseVarResult { ok: true, value: res.value, err: UseVariableError.usedBeforeDeclared(v) };
    }

    pub fn useVar(*_, v: Variable): !Value {
        const res = try _.tryUseVar(v);
        if (!res.ok) { @panic("variable used before it was declared"); }
        return res.value;
    }

    pub fn tryDefVar(*_, v: Variable, val: Value): !TryDefVarResult {
        const ty_ptr = _.func_ctx.variables.get(v) orelse {
            return TryDefVarResult { ok: false, err: DefVariableError.definedBeforeDeclared(v) };
        };
        if (!ty_ptr.*.eql(_.func.dfg.valueType(val))) {
            return TryDefVarResult { ok: false, err: DefVariableError.typeMismatch(v, val) };
        }
        try _.func_ctx.ssa.defVar(v, val, _.position.unwrap());
        return TryDefVarResult { ok: true, err: DefVariableError.definedBeforeDeclared(v) };
    }

    pub fn defVar(*_, v: Variable, val: Value): !void {
        const res = try _.tryDefVar(v, val);
        if (!res.ok) {
            if (res.err.kind == DefVariableErrorKind.TypeMismatch) {
                @panic("declared type of variable does not match type of value");
            }
            @panic("variable defined before it was declared");
        }
    }

    pub fn setValLabel(*_, val: Value, label: ValueLabel): !void {
        const start = ValueLabelStart {
            from: RelSourceLoc.fromBaseOffset(_.func.base_srcloc, _.srcloc_val),
            label: label,
        };
        try _.func.dfg.appendValueLabel(val, start);
    }

    pub fn declareValueNeedsStackMap(*_, val: Value): !void {
        const size = _.func.dfg.valueType(val).bytes();
        std.debug.assert(size <= 16 and std.math.isPowerOfTwo(size));
        * = try _.func_ctx.ssa.stackMapValuesMut().insert(val);
    }

    pub fn createJumpTable(*_, data: JumpTableData): !JumpTable { return _.func.createJumpTable(data); }
    pub fn createExceptionTable(*_, data: ExceptionTableData): !ExceptionTable { return _.func.createExceptionTable(data); }
    pub fn createSizedStackSlot(*_, data: StackSlotData): !StackSlot { return _.func.createSizedStackSlot(data); }
    pub fn createDynamicStackSlot(*_, data: DynamicStackSlotData): !DynamicStackSlot { return _.func.createDynamicStackSlot(data); }
    pub fn importSignature(*_, sig: Signature): !SigRef { return _.func.importSignature(sig); }
    pub fn importFunction(*_, data: ExtFuncData): !FuncRef { return _.func.importFunction(data); }
    pub fn createGlobalValue(*_, data: GlobalValueData): !GlobalValue { return _.func.createGlobalValue(data); }

    pub fn ins(*_): FuncInstBuilder {
        const block = _.position.expand() orelse @panic("Please call switchToBlock before inserting instructions");
        return FuncInstBuilder.new(_, block);
    }

    pub fn ensureInsertedBlock(*_): !void {
        const block = _.position.unwrap();
        if (_.isPristine(block)) {
            if (!_.func.layout.isBlockInserted(block)) { try _.func.layout.appendBlock(block); }
            try _.func_ctx.status.set(block, BlockStatus.Partial);
        } else {
            std.debug.assert(!_.isFilled(block));
        }
    }

    pub fn cursor(*_): !FuncCursor {
        try _.ensureInsertedBlock();
        let cur = FuncCursor.new(_.func);
        * = cur.withSrcloc(_.srcloc_val);
        * = cur.atBottom(_.position.unwrap());
        return cur;
    }

    pub fn appendBlockParamsForFunctionParams(*_, block: Block): !void {
        std.debug.assert(!_.func_ctx.ssa.hasAnyPredecessors(block) and _.isPristine(block));
        const params = _.func.signature.params.items;
        let i: usize = 0;
        while (i < params.len) { * = try _.func.dfg.appendBlockParam(block, params[i].value_type); i += 1; }
    }

    pub fn appendBlockParamsForFunctionReturns(*_, block: Block): !void {
        std.debug.assert(_.isPristine(block));
        const rets = _.func.signature.returns.items;
        let i: usize = 0;
        while (i < rets.len) { * = try _.func.dfg.appendBlockParam(block, rets[i].value_type); i += 1; }
    }

    pub fn makeStackMapAliasRegion(*_, cb: MakeAliasRegionFn) { _.func_ctx.safepoints.make_alias_region = cb; }

    pub fn finalize(*_, frontend_config: TargetFrontendConfig): !void {
        let i: usize = 0;
        while (i < _.func_ctx.status.len()) {
            const b = Block.new(i);
            if (!_.isPristine(b)) {
                std.debug.assert(_.func_ctx.ssa.isSealed(b));
                std.debug.assert(_.isFilled(b));
                std.debug.assert(_.func.isBlockBasic(b));
            }
            i += 1;
        }
        if (!_.func_ctx.ssa.stackMapValues().isEmpty()) {
            try _.func_ctx.safepoints.run(_.func, _.func_ctx.ssa.stackMapValues(), frontend_config.pointerType());
        }
        _.func_ctx.clear();
    }

    pub fn blockParams(*_, block: Block): []const Value { return _.func.dfg.blockParams(block); }
    pub fn signature(*_, sigref: SigRef): (*const Signature)? { return _.func.dfg.signatures.get(sigref); }
    pub fn appendBlockParam(*_, block: Block, ty: Type): !Value {
        std.debug.assert(_.isPristine(block));
        return _.func.dfg.appendBlockParam(block, ty);
    }
    pub fn instResults(*_, inst: Inst): []const Value { return _.func.dfg.instResults(inst); }

    pub fn changeJumpDestination(*_, inst: Inst, old_block: Block, new_block: Block): !void {
        const dests = _.func.dfg.instBranchDestinations(inst);
        let i: usize = 0;
        while (i < dests.len) {
            const bc = dests[i];
            if (_.func.dfg.blockCallBlock(bc).eql(old_block)) {
                try _.func_ctx.ssa.removeBlockPredecessor(old_block, inst);
                _.func.dfg.blockCallSetBlock(bc, new_block);
                try _.func_ctx.ssa.declareBlockPredecessor(new_block, inst);
            }
            i += 1;
        }
    }

    pub fn isUnreachable(*_): bool {
        const pos = _.position.unwrap();
        let is_entry = false;
        if (entry := _.func.layout.entryBlock()) { is_entry = pos.eql(entry); }
        return !is_entry and _.func_ctx.ssa.isSealed(pos) and !_.func_ctx.ssa.hasAnyPredecessors(pos);
    }
    pub fn isPristine(block: Block): bool { return _.func_ctx.status.at(block) == BlockStatus.Empty; }
    pub fn isFilled(block: Block): bool { return _.func_ctx.status.at(block) == BlockStatus.Filled; }

    // --- Memory Operation Helpers ---

    fn importLibCall3(*_, config: TargetFrontendConfig, lc: LibCall, p1: Type, ret_ty: Type): !FuncRef {
        const ptr_ty = config.pointerType();
        let s = Signature.init(config.default_call_conv, _.func.allocator);
        try s.pushParam(AbiParam.new(ptr_ty));
        try s.pushParam(AbiParam.new(p1));
        try s.pushParam(AbiParam.new(ptr_ty));
        try s.pushReturn(AbiParam.new(ret_ty));
        const sig_ref = try _.importSignature(s);
        return _.importFunction(ExtFuncData {
            name: ExternalName.fromLibCall(lc), signature: sig_ref, colocated: false, patchable: false,
        });
    }

    pub fn callMemcpy(*_, config: TargetFrontendConfig, dest: Value, src: Value, size: Value): !void {
        const f = try _.importLibCall3(config, LibCall.Memcpy, config.pointerType(), config.pointerType());
        let ib = _.ins();
        const args = [dest, src, size];
        * = try ib.call(f, &args);
    }

    pub fn callMemmove(*_, config: TargetFrontendConfig, dest: Value, source: Value, size: Value): !void {
        const f = try _.importLibCall3(config, LibCall.Memmove, config.pointerType(), config.pointerType());
        let ib = _.ins();
        const args = [dest, source, size];
        * = try ib.call(f, &args);
    }

    pub fn callMemset(*_, config: TargetFrontendConfig, buffer: Value, ch: Value, size: Value): !void {
        const f = try _.importLibCall3(config, LibCall.Memset, I32, config.pointerType());
        let ib = _.ins();
        const ch32 = try ib.uextend(I32, ch);
        const args = [buffer, ch32, size];
        * = try ib.call(f, &args);
    }

    pub fn callMemcmp(*_, config: TargetFrontendConfig, left: Value, right: Value, size: Value): !Value {
        const f = try _.importLibCall3(config, LibCall.Memcmp, config.pointerType(), I32);
        let ib = _.ins();
        const args = [left, right, size];
        return _.func.dfg.firstResult(try ib.call(f, &args));
    }

    pub fn emitSmallMemoryCopy(
        *_, config: TargetFrontendConfig, dest: Value, src: Value, size: u64,
        dest_align: u8, src_align: u8, non_overlapping: bool, in_flags: MemFlagsData,
    ): !void {
        const THRESHOLD: u64 = 4;
        if (size == 0) { return; }
        let flags = MemFlagsData { aligned: in_flags.aligned, notrap: in_flags.notrap, readonly: in_flags.readonly, alias_region: in_flags.alias_region };
        const raw_access = greatestDivisiblePowerOfTwo(size);
        std.debug.assert(std.math.isPowerOfTwo(raw_access) and raw_access >= @as(u64, @min(src_align, dest_align)));
        const access_size: u64 = if (raw_access <= 8) raw_access else 8;
        const int_type = if (raw_access <= 8) Type.int(@as(u16, @intCast(raw_access * 8))).? else I64;
        const count = size / access_size;
        if (count > THRESHOLD) {
            let ib = _.ins();
            const size_val = try ib.iconst(config.pointerType(), @bitCast(size));
            if (non_overlapping) { try _.callMemcpy(config, dest, src, size_val); }
            else { try _.callMemmove(config, dest, src, size_val); }
            return;
        }
        if (@as(u64, src_align) >= access_size and @as(u64, dest_align) >= access_size) { flags.setAligned(true); }
        let reg_vals: [4]Value = .{ Value.reservedValue(), Value.reservedValue(), Value.reservedValue(), Value.reservedValue() };
        let reg_offs: [4]i32 = .{ 0, 0, 0, 0 };
        let i: u64 = 0;
        while (i < count) {
            const offset: i32 = @intCast(access_size * i);
            let ib = _.ins();
            const idx = @as(usize, @intCast(i));
            reg_vals[idx] = try ib.load(int_type, flags, src, offset);
            reg_offs[idx] = offset;
            i += 1;
        }
        i = 0;
        while (i < count) {
            let ib = _.ins();
            const idx = @as(usize, @intCast(i));
            * = try ib.store(flags, reg_vals[idx], dest, reg_offs[idx]);
            i += 1;
        }
    }

    pub fn emitSmallMemset(
        *_, config: TargetFrontendConfig, buffer: Value, ch: u8, size: u64,
        buffer_align: u8, in_flags: MemFlagsData,
    ): !void {
        const THRESHOLD: u64 = 4;
        if (size == 0) { return; }
        let flags = MemFlagsData { aligned: in_flags.aligned, notrap: in_flags.notrap, readonly: in_flags.readonly, alias_region: in_flags.alias_region };
        const raw_access = greatestDivisiblePowerOfTwo(size);
        std.debug.assert(std.math.isPowerOfTwo(raw_access) and raw_access >= @as(u64, buffer_align));
        const access_size: u64 = if (raw_access <= 8) raw_access else 8;
        const int_type = if (raw_access <= 8) Type.int(@as(u16, @intCast(raw_access * 8))).? else I64;
        const count = size / access_size;
        if (count > THRESHOLD) {
            let ib = _.ins();
            const ch_val = try ib.iconst(I8, @as(i64, ch));
            const size_val = try ib.iconst(config.pointerType(), @bitCast(size));
            try _.callMemset(config, buffer, ch_val, size_val);
            return;
        }
        if (@as(u64, buffer_align) >= access_size) { flags.setAligned(true); }
        const ch64: u64 = @as(u64, ch);
        let raw_value: u64 = ch64;
        if (int_type.eql(I64)) { raw_value = ch64 * 0x0101010101010101; }
        else if (int_type.eql(I32)) { raw_value = ch64 * 0x01010101; }
        else if (int_type.eql(I16)) { raw_value = (ch64 << 8) | ch64; }
        let ib = _.ins();
        const val = try ib.iconst(int_type, @bitCast(raw_value));
        let i: u64 = 0;
        while (i < count) {
            * = try ib.store(flags, val, buffer, @intCast(access_size * i));
            i += 1;
        }
    }

    pub fn emitSmallMemoryCompare(
        *_, config: TargetFrontendConfig, int_cc: IntCC, left: Value, right: Value,
        size: u64, left_align: u8, right_align: u8, flags: MemFlagsData,
    ): !Value {
        std.debug.assert(left_align > 0 and right_align > 0);
        let zero_cc: IntCC = IntCC.Equal;
        let empty_imm: i64 = 1;
        if (int_cc == IntCC.Equal) { zero_cc = IntCC.Equal; empty_imm = 1; }
        else if (int_cc == IntCC.NotEqual) { zero_cc = IntCC.NotEqual; empty_imm = 0; }
        else if (int_cc == IntCC.UnsignedLessThan) { zero_cc = IntCC.SignedLessThan; empty_imm = 0; }
        else if (int_cc == IntCC.UnsignedGreaterThanOrEqual) { zero_cc = IntCC.SignedGreaterThanOrEqual; empty_imm = 1; }
        else if (int_cc == IntCC.UnsignedGreaterThan) { zero_cc = IntCC.SignedGreaterThan; empty_imm = 0; }
        else if (int_cc == IntCC.UnsignedLessThanOrEqual) { zero_cc = IntCC.SignedLessThanOrEqual; empty_imm = 1; }
        else { @panic("Signed comparison not supported by memcmp"); }

        if (size == 0) { let ib = _.ins(); return ib.iconst(I8, empty_imm); }
        if (size <= 16) {
            if (small_type := Type.intWithByteSize(@as(u16, @intCast(size)))) {
                if (zero_cc == IntCC.Equal or zero_cc == IntCC.NotEqual) {
                    let lf = MemFlagsData { aligned: flags.aligned, notrap: flags.notrap, readonly: flags.readonly, alias_region: flags.alias_region }; if (size == @as(u64, left_align)) { lf.setAligned(true); }
                    let rf = MemFlagsData { aligned: flags.aligned, notrap: flags.notrap, readonly: flags.readonly, alias_region: flags.alias_region }; if (size == @as(u64, right_align)) { rf.setAligned(true); }
                    let ib = _.ins();
                    const lv = try ib.load(small_type, lf, left, 0);
                    const rv = try ib.load(small_type, rf, right, 0);
                    return ib.icmp(int_cc, lv, rv);
                } else if (small_type.eql(I8)) {
                    let af = MemFlagsData { aligned: flags.aligned, notrap: flags.notrap, readonly: flags.readonly, alias_region: flags.alias_region }; af.setAligned(true);
                    let ib = _.ins();
                    const lv = try ib.load(small_type, af, left, 0);
                    const rv = try ib.load(small_type, af, right, 0);
                    return ib.icmp(int_cc, lv, rv);
                }
            }
        }
        let ib = _.ins();
        const size_val = try ib.iconst(config.pointerType(), @bitCast(size));
        const cmp = try _.callMemcmp(config, left, right, size_val);
        return ib.icmpImmS(zero_cc, cmp, 0);
    }

    fn fillCurrentBlock(*_): !void { try _.func_ctx.status.set(_.position.unwrap(), BlockStatus.Filled); }
    fn declareSuccessor(*_, dest_block: Block, jump_inst: Inst): !void {
        try _.func_ctx.ssa.declareBlockPredecessor(dest_block, jump_inst);
    }
    fn handleSsaSideEffects(*_, side_effects: *const SideEffects): !void {
        const blocks = side_effects.instructions_added_to_blocks.items;
        let i: usize = 0;
        while (i < blocks.len) {
            if (_.isPristine(blocks[i])) { try _.func_ctx.status.set(blocks[i], BlockStatus.Partial); }
            i += 1;
        }
    }
}

pub fn greatestDivisiblePowerOfTwo(size: u64): u64 {
    const signed: i64 = @bitCast(size);
    return @bitCast(signed & (0 -% signed));
}
