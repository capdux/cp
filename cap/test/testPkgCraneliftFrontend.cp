// cap/test/testPkgCraneliftFrontend.cp — Comprehensive tests for cranelift-frontend package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Variable,
    variableNew,
    variableFromU32,
    variableIndex,
    variableAsU32,
    variableEql,
    formatVariable,
    Block,
    Value,
    Inst,
    JumpTable,
    Type,
    I8,
    I16,
    I32,
    I64,
    F32,
    IntCC,
    Opcode,
    SourceLoc,
    CallConv,
    PointerWidth,
    TargetFrontendConfig,
    AbiParam,
    Signature,
    ExternalName,
    ExtFuncData,
    MemFlagsData,
    AliasRegion,
    AliasRegionSet,
    StackSlot,
    ValueLabel,
    BlockArg,
    ExceptionTableItem,
    ExceptionTableData,
    Function,
    SSABuilder,
    LivenessAnalysis,
    SafepointSpiller,
    UseVariableErrorKind,
    DefVariableErrorKind,
    FunctionBuilderContext,
    FunctionBuilder,
    greatestDivisiblePowerOfTwo,
    Switch,
} from "cranelift-frontend";

fn makeTestAliasRegion(regions: *AliasRegionSet, _ty: Type, _slot: StackSlot, _off: u32): AliasRegion? {
    * = _ty;
    * = _slot;
    * = _off;
    return regions.alloc();
}

test("cranelift-frontend: Variable handles and formatting", () => {
    const v0 = variableNew(0);
    const v5 = variableFromU32(5);
    expect(variableIndex(v0) == 0).toBe(true);
    expect(variableAsU32(v5) == 5).toBe(true);
    expect(variableEql(v0, variableNew(0))).toBe(true);
    expect(variableEql(v0, v5)).toBe(false);

    let buf = std.mem.zeroes([16]u8);
    const formatted = formatVariable(v5, &buf) catch unreachable;
    expect(std.mem.eql(u8, formatted, "var5")).toBe(true);
});

test("cranelift-frontend: SSABuilder diamond CFG, trivial phi removal, and undefined vars", () => {
    const alloc = std.heap.page_allocator;
    let sig = Signature.init(CallConv.SystemV, alloc);
    sig.pushParam(AbiParam.new(I32)) catch unreachable;
    sig.pushReturn(AbiParam.new(I32)) catch unreachable;

    let func = Function.init(ExternalName.user(0, 1), sig, alloc);
    defer func.deinit();
    let ctx = FunctionBuilderContext.init(alloc);
    defer ctx.deinit();

    let bx = FunctionBuilder.new(&func, &ctx);
    const b0 = bx.createBlock() catch unreachable;
    const b1 = bx.createBlock() catch unreachable;
    const b2 = bx.createBlock() catch unreachable;
    const b_merge = bx.createBlock() catch unreachable;

    const x = bx.declareVar(I32) catch unreachable;
    const same = bx.declareVar(I32) catch unreachable;
    const undef_v = bx.declareVar(I32) catch unreachable;

    bx.appendBlockParamsForFunctionParams(b0) catch unreachable;
    bx.switchToBlock(b0);
    bx.sealBlock(b0) catch unreachable;

    const cond = bx.blockParams(b0)[0];
    let ib0 = bx.ins();
    const c10 = ib0.iconst(I32, 10) catch unreachable;
    bx.defVar(same, c10) catch unreachable;
    * = ib0.brif(cond, b1, &.{}, b2, &.{}) catch unreachable;

    // Branch 1: x = 1
    bx.switchToBlock(b1);
    bx.sealBlock(b1) catch unreachable;
    let ib1 = bx.ins();
    const c1 = ib1.iconst(I32, 1) catch unreachable;
    bx.defVar(x, c1) catch unreachable;
    * = ib1.jump(b_merge, &.{}) catch unreachable;

    // Branch 2: x = 2
    bx.switchToBlock(b2);
    bx.sealBlock(b2) catch unreachable;
    let ib2 = bx.ins();
    const c2 = ib2.iconst(I32, 2) catch unreachable;
    bx.defVar(x, c2) catch unreachable;
    * = ib2.jump(b_merge, &.{}) catch unreachable;

    // Merge block: x needs a phi (block param), `same` collapses to c10 (no param),
    // `undef_v` emits a zero iconst.
    bx.switchToBlock(b_merge);
    bx.sealBlock(b_merge) catch unreachable;
    const x_val = bx.useVar(x) catch unreachable;
    const same_val = bx.useVar(same) catch unreachable;
    const undef_val = bx.useVar(undef_v) catch unreachable;

    // `b_merge` should have exactly 1 block param (for `x`).
    expect(bx.blockParams(b_merge).len == 1).toBe(true);
    expect(func.dfg.resolveAliases(x_val).eql(bx.blockParams(b_merge)[0])).toBe(true);
    // `same` resolved directly to `c10` without adding a block param.
    expect(func.dfg.resolveAliases(same_val).eql(c10)).toBe(true);
    expect(func.dfg.valueType(undef_val).eql(I32)).toBe(true);

    let ibm = bx.ins();
    const sum1 = ibm.iadd(x_val, same_val) catch unreachable;
    const sum2 = ibm.iadd(sum1, undef_val) catch unreachable;
    const ret_vals = [sum2];
    * = ibm.return_(&ret_vals) catch unreachable;

    bx.finalize(TargetFrontendConfig.defaultX86_64()) catch unreachable;
    expect(ctx.isEmpty()).toBe(true);
});

test("cranelift-frontend: FunctionBuilder loop sealing, errors, and context reuse", () => {
    const alloc = std.heap.page_allocator;
    let sig = Signature.init(CallConv.SystemV, alloc);
    sig.pushParam(AbiParam.new(I32)) catch unreachable;
    sig.pushReturn(AbiParam.new(I32)) catch unreachable;

    let func = Function.init(ExternalName.user(0, 2), sig, alloc);
    defer func.deinit();
    func.dfg.collectDebugInfo();

    let ctx = FunctionBuilderContext.init(alloc);
    defer ctx.deinit();

    let bx = FunctionBuilder.new(&func, &ctx);
    const b0 = bx.createBlock() catch unreachable;
    const b1 = bx.createBlock() catch unreachable;
    const b2 = bx.createBlock() catch unreachable;
    const b3 = bx.createBlock() catch unreachable;

    const x = bx.declareVar(I32) catch unreachable;
    const y = bx.declareVar(I32) catch unreachable;
    const z = bx.declareVar(I32) catch unreachable;

    bx.appendBlockParamsForFunctionParams(b0) catch unreachable;
    bx.switchToBlock(b0);
    bx.sealBlock(b0) catch unreachable;
    bx.setSrcloc(SourceLoc.new(42));
    expect(bx.srcloc().eql(SourceLoc.new(42))).toBe(true);

    // Error paths: undeclared var and type mismatch.
    const bad_var = variableNew(99);
    const bad_use = bx.tryUseVar(bad_var) catch unreachable;
    expect(!bad_use.ok and bad_use.err.kind == UseVariableErrorKind.UsedBeforeDeclared).toBe(true);

    const p0 = bx.blockParams(b0)[0];
    bx.setValLabel(p0, ValueLabel.new(7)) catch unreachable;
    expect(func.dfg.valueLabels(p0).len == 1).toBe(true);

    let ib0 = bx.ins();
    const f_val = ib0.f32const(0) catch unreachable;
    const bad_def = bx.tryDefVar(x, f_val) catch unreachable;
    expect(!bad_def.ok and bad_def.err.kind == DefVariableErrorKind.TypeMismatch).toBe(true);
    const bad_def2 = bx.tryDefVar(bad_var, p0) catch unreachable;
    expect(!bad_def2.ok and bad_def2.err.kind == DefVariableErrorKind.DefinedBeforeDeclared).toBe(true);

    bx.defVar(x, p0) catch unreachable;
    const two = ib0.iconst(I32, 2) catch unreachable;
    bx.defVar(y, two) catch unreachable;
    const z0 = ib0.iadd(bx.useVar(x) catch unreachable, bx.useVar(y) catch unreachable) catch unreachable;
    bx.defVar(z, z0) catch unreachable;
    * = ib0.jump(b1, &.{}) catch unreachable;

    // Loop header `b1` (not sealed yet!).
    bx.switchToBlock(b1);
    const y1 = bx.useVar(y) catch unreachable;
    const z1 = bx.useVar(z) catch unreachable;
    let ib1 = bx.ins();
    const z2 = ib1.iadd(y1, z1) catch unreachable;
    bx.defVar(z, z2) catch unreachable;
    * = ib1.brif(bx.useVar(y) catch unreachable, b3, &.{}, b2, &.{}) catch unreachable;

    // Exit `b2`
    bx.switchToBlock(b2);
    bx.sealBlock(b2) catch unreachable;
    let ib2 = bx.ins();
    const z3 = ib2.isub(bx.useVar(z) catch unreachable, bx.useVar(x) catch unreachable) catch unreachable;
    bx.defVar(z, z3) catch unreachable;
    const ret_y = [bx.useVar(y) catch unreachable];
    * = ib2.return_(&ret_y) catch unreachable;

    // Loop latch `b3`
    bx.switchToBlock(b3);
    bx.sealBlock(b3) catch unreachable;
    let ib3 = bx.ins();
    const y_next = ib3.isub(bx.useVar(y) catch unreachable, bx.useVar(x) catch unreachable) catch unreachable;
    bx.defVar(y, y_next) catch unreachable;
    * = ib3.jump(b1, &.{}) catch unreachable;

    // Seal loop header now that both predecessors (b0 and b3) are filled.
    bx.sealBlock(b1) catch unreachable;
    expect(bx.blockParams(b1).len == 2).toBe(true);

    bx.finalize(TargetFrontendConfig.defaultX86_64()) catch unreachable;
    expect(ctx.isEmpty()).toBe(true);
});

test("cranelift-frontend: Switch binary search tree and jump table emission", () => {
    const alloc = std.heap.page_allocator;
    let sig = Signature.init(CallConv.SystemV, alloc);
    sig.pushParam(AbiParam.new(I32)) catch unreachable;
    let func = Function.init(ExternalName.user(0, 3), sig, alloc);
    defer func.deinit();
    let ctx = FunctionBuilderContext.init(alloc);
    defer ctx.deinit();

    let bx = FunctionBuilder.new(&func, &ctx);
    const entry = bx.createBlock() catch unreachable;
    const fallback = bx.createBlock() catch unreachable;
    bx.appendBlockParamsForFunctionParams(entry) catch unreachable;
    bx.switchToBlock(entry);
    bx.sealBlock(entry) catch unreachable;

    const val = bx.blockParams(entry)[0];

    let sw = Switch.init(alloc);
    defer sw.deinit();

    // 5 disjoint ranges (>3 triggers binary search tree), including a contiguous range 10..=12 (jump table).
    const keys: [8]u128 = [0, 10, 11, 12, 50, 100, 200, 500];
    let targets: [8]Block = undefined;
    let i: usize = 0;
    while (i < keys.len) {
        targets[i] = bx.createBlock() catch unreachable;
        sw.setEntry(keys[i], targets[i]) catch unreachable;
        i += 1;
    }
    expect(sw.len() == 8).toBe(true);

    let ranges = sw.collectContiguousCaseRanges() catch unreachable;
    expect(ranges.items.len == 6).toBe(true);
    expect(ranges.items[1].first_index == 10 and ranges.items[1].blocks.items.len == 3).toBe(true);
    i = 0;
    while (i < ranges.items.len) {
        ranges.items[i].deinit();
        i += 1;
    }
    ranges.deinit(alloc);

    sw.emit(&bx, val, fallback) catch unreachable;
    // Should have emitted at least one jump table for 10..=12 with 3 entries.
    expect(func.dfg.jump_tables.len() == 1).toBe(true);
    expect(func.dfg.jump_tables.atRef(JumpTable.new(0)).entries().len == 3).toBe(true);

    // Fill all target blocks + fallback and seal everything.
    i = 0;
    while (i < targets.len) {
        bx.switchToBlock(targets[i]);
        let ib = bx.ins();
        * = ib.return_(&.{}) catch unreachable;
        i += 1;
    }
    bx.switchToBlock(fallback);
    let ibf = bx.ins();
    * = ibf.return_(&.{}) catch unreachable;

    bx.sealAllBlocks() catch unreachable;
    bx.finalize(TargetFrontendConfig.defaultX86_64()) catch unreachable;
    expect(ctx.isEmpty()).toBe(true);
});

test("cranelift-frontend: Memory helpers (copy, memset, memcmp)", () => {
    const alloc = std.heap.page_allocator;
    const cfg = TargetFrontendConfig.defaultX86_64();
    expect(greatestDivisiblePowerOfTwo(24) == 8).toBe(true);
    expect(greatestDivisiblePowerOfTwo(16) == 16).toBe(true);
    expect(greatestDivisiblePowerOfTwo(6) == 2).toBe(true);

    let sig = Signature.init(CallConv.SystemV, alloc);
    sig.pushParam(AbiParam.new(I64)) catch unreachable;
    sig.pushParam(AbiParam.new(I64)) catch unreachable;
    sig.pushReturn(AbiParam.new(I8)) catch unreachable;

    let func = Function.init(ExternalName.user(0, 4), sig, alloc);
    defer func.deinit();
    let ctx = FunctionBuilderContext.init(alloc);
    defer ctx.deinit();

    let bx = FunctionBuilder.new(&func, &ctx);
    const entry = bx.createBlock() catch unreachable;
    bx.appendBlockParamsForFunctionParams(entry) catch unreachable;
    bx.switchToBlock(entry);
    bx.sealBlock(entry) catch unreachable;

    const dst = bx.blockParams(entry)[0];
    const src = bx.blockParams(entry)[1];

    bx.emitSmallMemoryCopy(cfg, dst, src, 16, 8, 8, true, MemFlagsData.new()) catch unreachable;
    bx.emitSmallMemset(cfg, dst, 0xAB, 8, 8, MemFlagsData.new()) catch unreachable;
    const eq = bx.emitSmallMemoryCompare(cfg, IntCC.Equal, dst, src, 8, 8, 8, MemFlagsData.new()) catch unreachable;
    expect(func.dfg.valueType(eq).eql(I8)).toBe(true);

    let ib = bx.ins();
    const r = [eq];
    * = ib.return_(&r) catch unreachable;

    bx.finalize(cfg) catch unreachable;
    expect(ctx.isEmpty()).toBe(true);
});

test("cranelift-frontend: Safepoints liveness, spilling, reloading, and alias regions", () => {
    const alloc = std.heap.page_allocator;
    const cfg = TargetFrontendConfig.defaultX86_64();

    let sig = Signature.init(CallConv.SystemV, alloc);
    sig.pushParam(AbiParam.new(I64)) catch unreachable;
    sig.pushParam(AbiParam.new(I64)) catch unreachable;
    sig.pushReturn(AbiParam.new(I64)) catch unreachable;

    let func = Function.init(ExternalName.user(0, 5), sig, alloc);
    defer func.deinit();
    let ctx = FunctionBuilderContext.init(alloc);
    defer ctx.deinit();

    let bx = FunctionBuilder.new(&func, &ctx);
    bx.makeStackMapAliasRegion(makeTestAliasRegion);

    const entry = bx.createBlock() catch unreachable;
    bx.appendBlockParamsForFunctionParams(entry) catch unreachable;
    bx.switchToBlock(entry);
    bx.sealBlock(entry) catch unreachable;

    // Import a dummy callee for the safepoint call.
    const callee_sig = Signature.init(CallConv.SystemV, alloc);
    const sig_ref = bx.importSignature(callee_sig) catch unreachable;
    const callee = bx.importFunction(ExtFuncData {
        name: ExternalName.user(1, 0),
        signature: sig_ref,
        colocated: true,
        patchable: false,
    }) catch unreachable;

    const live_ref = bx.blockParams(entry)[0];
    const dead_ref = bx.blockParams(entry)[1];
    // Mark both as GC refs; only `live_ref` is used after the call!
    bx.declareValueNeedsStackMap(live_ref) catch unreachable;
    bx.declareValueNeedsStackMap(dead_ref) catch unreachable;

    let ib = bx.ins();
    const call_inst = ib.call(callee, &.{}) catch unreachable;
    const ret_vals = [live_ref];
    * = ib.return_(&ret_vals) catch unreachable;

    bx.finalize(cfg) catch unreachable;

    // Only 1 stack slot should have been allocated (for `live_ref`, NOT `dead_ref`).
    expect(func.sized_stack_slots.len() == 1).toBe(true);
    // The call instruction must have exactly 1 user stack map entry.
    const sm_entries = func.dfg.userStackMapEntries(call_inst);
    expect(sm_entries.len == 1).toBe(true);
    expect(sm_entries[0].ty.eql(I64)).toBe(true);
    // Custom alias region callback should have allocated regions for the spill + reload.
    expect(func.dfg.alias_regions.next_id >= 2).toBe(true);

    // Verify that a `store` (spill) exists before `call_inst` and a `load` (reload) exists after it.
    let saw_store = false;
    let saw_call = false;
    let saw_load_after_call = false;
    let cur = func.layout.firstInst(entry);
    while (inst := cur) {
        const op = func.dfg.insts.atRef(inst).op;
        if (op == Opcode.Store and !saw_call) { saw_store = true; }
        if (inst.eql(call_inst)) { saw_call = true; }
        if (op == Opcode.Load and saw_call) { saw_load_after_call = true; }
        cur = func.layout.nextInst(inst);
    }
    expect(saw_store and saw_call and saw_load_after_call).toBe(true);
});

test("cranelift-frontend: Safepoints try_call edge splitting", () => {
    const alloc = std.heap.page_allocator;
    const cfg = TargetFrontendConfig.defaultX86_64();

    let sig = Signature.init(CallConv.SystemV, alloc);
    sig.pushParam(AbiParam.new(I64)) catch unreachable;
    sig.pushReturn(AbiParam.new(I64)) catch unreachable;

    let func = Function.init(ExternalName.user(0, 6), sig, alloc);
    defer func.deinit();
    let ctx = FunctionBuilderContext.init(alloc);
    defer ctx.deinit();

    let bx = FunctionBuilder.new(&func, &ctx);
    const entry = bx.createBlock() catch unreachable;
    const normal_ret = bx.createBlock() catch unreachable;
    const exn_handler = bx.createBlock() catch unreachable;

    bx.appendBlockParamsForFunctionParams(entry) catch unreachable;
    const p_norm = bx.appendBlockParam(normal_ret, I64) catch unreachable;
    const p_exn = bx.appendBlockParam(exn_handler, I64) catch unreachable;

    bx.switchToBlock(entry);
    bx.sealBlock(entry) catch unreachable;

    const gc_ref = bx.blockParams(entry)[0];
    bx.declareValueNeedsStackMap(gc_ref) catch unreachable;

    const callee_sig = Signature.init(CallConv.SystemV, alloc);
    const sig_ref = bx.importSignature(callee_sig) catch unreachable;
    const callee = bx.importFunction(ExtFuncData {
        name: ExternalName.user(1, 1),
        signature: sig_ref,
        colocated: true,
        patchable: false,
    }) catch unreachable;

    const norm_args = [BlockArg.fromValue(gc_ref)];
    const exn_args = [BlockArg.fromValue(gc_ref)];
    const bc_norm = func.dfg.blockCall(normal_ret, &norm_args) catch unreachable;
    const bc_exn = func.dfg.blockCall(exn_handler, &exn_args) catch unreachable;
    const items = [ExceptionTableItem.defaultHandler(bc_exn)];
    const et_data = ExceptionTableData.init(sig_ref, bc_norm, &items, alloc) catch unreachable;
    const et = bx.createExceptionTable(et_data) catch unreachable;

    let ib = bx.ins();
    const tc_inst = ib.tryCall(callee, &.{}, et) catch unreachable;

    bx.switchToBlock(normal_ret);
    bx.sealBlock(normal_ret) catch unreachable;
    let ibn = bx.ins();
    const rn = [p_norm];
    * = ibn.return_(&rn) catch unreachable;

    bx.switchToBlock(exn_handler);
    bx.sealBlock(exn_handler) catch unreachable;
    let ibe = bx.ins();
    const re = [p_exn];
    * = ibe.return_(&re) catch unreachable;

    const blocks_before = func.dfg.numBlocks();
    bx.finalize(cfg) catch unreachable;

    // Edge splitting should have created 2 landing blocks (for normal_ret and exn_handler).
    expect(func.dfg.numBlocks() == blocks_before + 2).toBe(true);
    expect(func.dfg.userStackMapEntries(tc_inst).len == 1).toBe(true);
});
