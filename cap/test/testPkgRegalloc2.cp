// Comprehensive test suite for `packages/regalloc2` (`crates.io/regalloc2@0.15.4` port).

import {
    Algorithm,
    Allocation,
    AllocationKind,
    analyzeOutput,
    Block,
    calculatePostorder,
    CFGInfo,
    CFGInfoCtx,
    Checker,
    checkOutput,
    deserializeFunction,
    DomTree,
    Edit,
    FuncBuilder,
    FuncGenOptions,
    generateDeterministicFunc,
    IndexSet,
    Inst,
    InstPosition,
    InstRange,
    IonCtx,
    MachineEnvBuilder,
    MoveElem,
    Operand,
    OperandConstraint,
    OperandKind,
    OperandPos,
    ParallelMoves,
    PReg,
    PRegSet,
    ProgPoint,
    RegAllocErrorKind,
    RegallocOptions,
    RegClass,
    run,
    runWithCtx,
    SerializableFunction,
    serializeFunction,
    SpillSlot,
    validateFunctionSsa,
    validateMachineEnv,
    verifyAllocWithChecker,
    verifyDomTreeInvariants,
    verifyParallelMovesEquivalence,
    VReg,
} from "../../packages/regalloc2/src/index.cp";

const std = @import("std");

fn testBitPackedTypes(): !void {
    // PReg bit-packing
    const p0i = PReg.new(0, RegClass.Int);
    const p5f = PReg.new(5, RegClass.Float);
    const p12v = PReg.new(12, RegClass.Vector);
    try std.testing.expectEqual(@as(usize, 0), p0i.hwEnc());
    try std.testing.expectEqual(RegClass.Int, p0i.regClass());
    try std.testing.expectEqual(@as(usize, 5), p5f.hwEnc());
    try std.testing.expectEqual(RegClass.Float, p5f.regClass());
    try std.testing.expectEqual(@as(usize, 12), p12v.hwEnc());
    try std.testing.expectEqual(RegClass.Vector, p12v.regClass());
    try std.testing.expect(PReg.fromIndex(p5f.index()).eql(p5f));
    try std.testing.expect(PReg.invalid().isInvalid());
    try std.testing.expect(PReg.invalid().asValid() == null);

    // PRegSet operations
    let pset = PRegSet.empty().with(p0i).with(p5f).with(p12v);
    try std.testing.expectEqual(@as(u32, 3), pset.len());
    try std.testing.expect(pset.contains(p0i));
    try std.testing.expect(pset.contains(p5f));
    try std.testing.expect(pset.contains(p12v));
    try std.testing.expect(pset.maxPreg().?.eql(p12v));
    pset.remove(p5f);
    try std.testing.expectEqual(@as(u32, 2), pset.len());
    try std.testing.expect(!pset.contains(p5f));

    // VReg bit-packing
    const v7i = VReg.new(7, RegClass.Int);
    const v42f = VReg.new(42, RegClass.Float);
    try std.testing.expectEqual(@as(usize, 7), v7i.vreg());
    try std.testing.expectEqual(RegClass.Int, v7i.regClass());
    try std.testing.expectEqual(@as(usize, 42), v42f.vreg());
    try std.testing.expectEqual(RegClass.Float, v42f.regClass());
    try std.testing.expect(VReg.fromBits(@intCast(v42f.rawBits())).eql(v42f));
    try std.testing.expect(VReg.invalid().isInvalid());

    // SpillSlot & Allocation bit-packing
    const s3 = SpillSlot.new(3);
    try std.testing.expectEqual(@as(usize, 3), s3.index());
    try std.testing.expectEqual(@as(usize, 5), s3.plus(2).index());
    try std.testing.expect(SpillSlot.invalid().isInvalid());

    const a_none = Allocation.none();
    const a_reg = Allocation.reg(p5f);
    const a_stk = Allocation.stack(s3);
    try std.testing.expect(a_none.isNone());
    try std.testing.expect(a_reg.isReg());
    try std.testing.expect(a_reg.asReg().?.eql(p5f));
    try std.testing.expect(a_stk.isStack());
    try std.testing.expect(a_stk.asStack().?.eql(s3));

    // Operand bit-packing
    const op_use = Operand.regUse(v7i);
    try std.testing.expect(op_use.vreg().eql(v7i));
    try std.testing.expectEqual(OperandKind.Use, op_use.kind());
    try std.testing.expectEqual(OperandPos.Early, op_use.pos());
    try std.testing.expect(op_use.constraint().eql(OperandConstraint.Reg));

    const op_fixed = Operand.regFixedDef(v42f, p5f);
    try std.testing.expect(op_fixed.vreg().eql(v42f));
    try std.testing.expectEqual(OperandKind.Def, op_fixed.kind());
    try std.testing.expectEqual(OperandPos.Late, op_fixed.pos());
    try std.testing.expect(op_fixed.constraint().eql(OperandConstraint { .FixedReg = p5f }));

    const op_reuse = Operand.regReuseDef(v7i, 1);
    try std.testing.expect(op_reuse.constraint().eql(OperandConstraint { .Reuse = 1 }));

    const op_lim = Operand.new(v7i, OperandConstraint { .Limit = 8 }, OperandKind.Use, OperandPos.Early);
    try std.testing.expect(op_lim.constraint().eql(OperandConstraint { .Limit = 8 }));

    const op_nonalloc = Operand.fixedNonallocatable(p12v);
    try std.testing.expect(op_nonalloc.asFixedNonallocatable().?.eql(p12v));

    // ProgPoint & Edit
    const pp_b = ProgPoint.before(Inst.new(4));
    const pp_a = ProgPoint.after(Inst.new(4));
    try std.testing.expect(pp_b.next().eql(pp_a));
    try std.testing.expect(pp_a.prev().eql(pp_b));
    try std.testing.expectEqual(InstPosition.Before, pp_b.pos());
    try std.testing.expectEqual(InstPosition.After, pp_a.pos());
    try std.testing.expectEqual(@as(usize, 4), pp_a.inst().index());
    try std.testing.expect(pp_a.next().eql(ProgPoint.before(Inst.new(5))));

    const ed = Edit.move(a_reg, a_stk);
    try std.testing.expect(ed.src.eql(a_reg));
    try std.testing.expect(ed.dst.eql(a_stk));

    // InstRange
    const ir = InstRange.new(Inst.new(2), Inst.new(5));
    try std.testing.expectEqual(@as(usize, 3), ir.len());
    try std.testing.expectEqual(@as(usize, 2), ir.first().index());
    try std.testing.expectEqual(@as(usize, 4), ir.last().index());
}

fn testIndexSetAndParallelMoves(alloc: std.mem.Allocator): !void {
    // IndexSet small-mode reuse + large-mode expansion
    let iset = IndexSet.init();
    defer iset.deinit(alloc);

    let i: usize = 0;
    while (i < 12) : (i += 1) {
        try iset.set(alloc, 64 * i, true);
    }
    try std.testing.expect(iset.isSmall());
    try iset.set(alloc, 64 * 5, false);
    try iset.set(alloc, 64 * 100, true);
    try std.testing.expect(iset.isSmall());
    try std.testing.expect(iset.get(64 * 100));
    try std.testing.expect(!iset.get(64 * 5));

    // Force expansion to large mode
    try iset.set(alloc, 64 * 200, true);
    try iset.set(alloc, 64 * 201, true);
    try std.testing.expect(!iset.isSmall());
    try std.testing.expect(iset.get(64 * 200));

    let iset2 = IndexSet.init();
    defer iset2.deinit(alloc);
    try iset2.set(alloc, 17, true);
    try iset2.set(alloc, 64 * 100, true);
    const changed = try iset.unionWith(alloc, &iset2);
    try std.testing.expect(changed);
    try std.testing.expect(iset.get(17));

    // ParallelMoves cycle (3-cycle: p0 -> p1, p1 -> p2, p2 -> p0)
    const r0 = Allocation.reg(PReg.new(0, RegClass.Int));
    const r1 = Allocation.reg(PReg.new(1, RegClass.Int));
    const r2 = Allocation.reg(PReg.new(2, RegClass.Int));
    const r_sc = Allocation.reg(PReg.new(7, RegClass.Int));

    const cycle_moves: [3]MoveElem = [
        MoveElem.init(r0, r1, 1),
        MoveElem.init(r1, r2, 2),
        MoveElem.init(r2, r0, 3),
    ];
    try std.testing.expect(try verifyParallelMovesEquivalence(alloc, &cycle_moves, r_sc));

    // ParallelMoves chain + self-move (p0 -> p1, p1 -> p2, p3 -> p3)
    const r3 = Allocation.reg(PReg.new(3, RegClass.Int));
    const chain_moves: [3]MoveElem = [
        MoveElem.init(r0, r1, 1),
        MoveElem.init(r1, r2, 2),
        MoveElem.init(r3, r3, 3),
    ];
    try std.testing.expect(try verifyParallelMovesEquivalence(alloc, &chain_moves, r_sc));
}

fn testDiamondCfgBothAllocators(alloc: std.mem.Allocator): !void {
    // Build a 4-block diamond CFG with branch args, fixed regs, clobbers, and spills:
    //   b0 -> b1, b2
    //   b1 -> b3 (passing branch arg)
    //   b2 -> b3 (passing branch arg)
    //   b3 -> ret
    let fb = FuncBuilder.init(alloc);
    defer fb.deinit();

    const b0 = try fb.addBlock();
    const b1 = try fb.addBlock();
    const b2 = try fb.addBlock();
    const b3 = try fb.addBlock();

    try fb.addEdge(b0, b1);
    try fb.addEdge(b0, b2);
    try fb.addEdge(b1, b3);
    try fb.addEdge(b2, b3);

    const v0 = fb.newVreg(RegClass.Int);
    const v1 = fb.newVreg(RegClass.Int);
    const v2 = fb.newVreg(RegClass.Int);
    const v3 = fb.newVreg(RegClass.Int);
    const v4 = fb.newVreg(RegClass.Int);
    const v5 = fb.newVreg(RegClass.Int); // blockparam of b3
    const v6 = fb.newVreg(RegClass.Int);

    const bp_b3: [1]VReg = [v5];
    try fb.setBlockParamsIn(b3, &bp_b3);

    // b0: define v0 (fixed p0), v1, v2, branch to b1/b2
    const b0_op0: [1]Operand = [Operand.regFixedDef(v0, PReg.new(0, RegClass.Int))];
    try fb.addOp(b0, &b0_op0, PRegSet.empty());
    const b0_op1: [2]Operand = [Operand.regUse(v0), Operand.regDef(v1)];
    try fb.addOp(b0, &b0_op1, PRegSet.empty());
    const b0_op2: [3]Operand = [Operand.regUse(v0), Operand.regUse(v1), Operand.regDef(v2)];
    try fb.addOp(b0, &b0_op2, PRegSet.empty());
    const b0_br: [1]Operand = [Operand.regUse(v2)];
    try fb.addBranch(b0, &b0_br);

    // b1: clobber p0 and p1 while v1 and v2 are live, define v3, branch to b3(v3)
    const clob_set = PRegSet.empty().with(PReg.new(0, RegClass.Int)).with(PReg.new(1, RegClass.Int));
    const b1_op0: [2]Operand = [Operand.regUse(v1), Operand.regDef(v3)];
    try fb.addOp(b1, &b1_op0, clob_set);
    const b1_args: [1]VReg = [v3];
    try fb.setBranchArgs(b1, 0, &b1_args);
    try fb.addBranch(b1, &.{});

    // b2: define v4 from v0 and v2, branch to b3(v4)
    const b2_op0: [3]Operand = [Operand.regFixedUse(v0, PReg.new(1, RegClass.Int)), Operand.regUse(v2), Operand.regDef(v4)];
    try fb.addOp(b2, &b2_op0, PRegSet.empty());
    const b2_args: [1]VReg = [v4];
    try fb.setBranchArgs(b2, 0, &b2_args);
    try fb.addBranch(b2, &.{});

    // b3(v5): combine v5 + v0 -> v6, ret v6
    const b3_op0: [3]Operand = [Operand.regUse(v5), Operand.regUse(v0), Operand.regDef(v6)];
    try fb.addOp(b3, &b3_op0, PRegSet.empty());
    const b3_ret: [1]Operand = [Operand.regFixedUse(v6, PReg.new(0, RegClass.Int))];
    try fb.addRet(b3, &b3_ret);

    let func = try fb.finalize();
    defer func.deinit(alloc);

    const f_iface = func.asFunction();

    // Verify Postorder, CFGInfo, DomTree, and SSA
    let po_vis = std.ArrayListUnmanaged(bool).empty;
    defer po_vis.deinit(alloc);
    let po_out = std.ArrayListUnmanaged(Block).empty;
    defer po_out.deinit(alloc);
    const po_err = try calculatePostorder(alloc, f_iface, &po_vis, &po_out);
    try std.testing.expect(po_err.isOk());
    try std.testing.expectEqual(@as(usize, 4), po_out.items.len);

    try std.testing.expect(try verifyDomTreeInvariants(alloc, f_iface));

    const ssa_err = try validateFunctionSsa(alloc, f_iface);
    try std.testing.expect(ssa_err.isOk());

    // MachineEnv with 3 Int regs + 1 scratch reg (tight enough to exercise clobbers/moves/spills)
    let mach_env = MachineEnvBuilder.standard(2, 1, 2, 2, true);
    defer mach_env.deinit(alloc);
    try std.testing.expect(validateMachineEnv(&mach_env).isOk());

    // 1. Test Ion allocator + Checker
    let ion_res = try run(alloc, f_iface, &mach_env, RegallocOptions {
        verbose_log: false,
        validate_ssa: true,
        algorithm: Algorithm.Ion,
    });
    defer ion_res.deinit(alloc);
    try std.testing.expect(ion_res.isOk());

    let ion_check = try checkOutput(alloc, f_iface, &mach_env, &ion_res.output);
    defer ion_check.deinit(alloc);
    try std.testing.expect(ion_check.isOk());

    const ion_metrics = analyzeOutput(&ion_res.output, &mach_env);
    try std.testing.expect(ion_metrics.edits_sorted);
    try std.testing.expectEqual(@as(usize, 0), ion_metrics.stack_to_stack_moves);

    // 2. Test Fastalloc allocator + Checker
    let fast_res = try run(alloc, f_iface, &mach_env, RegallocOptions {
        verbose_log: false,
        validate_ssa: true,
        algorithm: Algorithm.Fastalloc,
    });
    defer fast_res.deinit(alloc);
    try std.testing.expect(fast_res.isOk());

    let fast_check = try checkOutput(alloc, f_iface, &mach_env, &fast_res.output);
    defer fast_check.deinit(alloc);
    try std.testing.expect(fast_check.isOk());

    const fast_metrics = analyzeOutput(&fast_res.output, &mach_env);
    try std.testing.expect(fast_metrics.edits_sorted);
    try std.testing.expectEqual(@as(usize, 0), fast_metrics.stack_to_stack_moves);

    // 3. Test binary serialization round-trip
    let sf = try SerializableFunction.capture(alloc, f_iface, &mach_env);
    defer sf.deinit(alloc);
    let encoded = try serializeFunction(alloc, &sf);
    defer encoded.deinit(alloc);
    const decoded = try deserializeFunction(alloc, encoded.items);
    try std.testing.expect(decoded.err.isOk());
    let sf2 = decoded.sf;
    defer sf2.deinit(alloc);
    try std.testing.expectEqual(f_iface.numBlocks(), sf2.asFunction().numBlocks());
    try std.testing.expectEqual(f_iface.numInsts(), sf2.asFunction().numInsts());
}

fn testLoopAndHighSpillPressure(alloc: std.mem.Allocator): !void {
    // Loop CFG with backedge blockparams and 6 simultaneously live Int values on only 2 allocatable regs:
    //   b0 (entry) -> b1 (loop header with params v_acc, v_idx)
    //   b1 -> b2 (latch), b3 (exit)
    //   b2 -> b1 (backedge with updated v_acc2, v_idx2)
    //   b3 -> ret
    let fb = FuncBuilder.init(alloc);
    defer fb.deinit();

    const b0 = try fb.addBlock();
    const b1 = try fb.addBlock();
    const b2 = try fb.addBlock();
    const b3 = try fb.addBlock();

    try fb.addEdge(b0, b1);
    try fb.addEdge(b1, b2);
    try fb.addEdge(b1, b3);
    try fb.addEdge(b2, b1);

    const c0 = fb.newVreg(RegClass.Int);
    const c1 = fb.newVreg(RegClass.Int);
    const c2 = fb.newVreg(RegClass.Int);
    const c3 = fb.newVreg(RegClass.Int);
    const v_acc = fb.newVreg(RegClass.Int);
    const v_idx = fb.newVreg(RegClass.Int);
    const v_acc2 = fb.newVreg(RegClass.Int);
    const v_idx2 = fb.newVreg(RegClass.Int);
    const v_final = fb.newVreg(RegClass.Int);

    const b1_params: [2]VReg = [v_acc, v_idx];
    try fb.setBlockParamsIn(b1, &b1_params);

    // b0: define 4 constants live across loop, branch to b1(c0, c1)
    const d0: [1]Operand = [Operand.regDef(c0)];
    const d1: [1]Operand = [Operand.regDef(c1)];
    const d2: [1]Operand = [Operand.regDef(c2)];
    const d3: [1]Operand = [Operand.regDef(c3)];
    try fb.addOp(b0, &d0, PRegSet.empty());
    try fb.addOp(b0, &d1, PRegSet.empty());
    try fb.addOp(b0, &d2, PRegSet.empty());
    try fb.addOp(b0, &d3, PRegSet.empty());
    const b0_args: [2]VReg = [c0, c1];
    try fb.setBranchArgs(b0, 0, &b0_args);
    try fb.addBranch(b0, &.{});

    // b1: compare v_idx with c2, conditional branch to b2 or b3
    const b1_br: [2]Operand = [Operand.regUse(v_idx), Operand.regUse(c2)];
    try fb.addBranch(b1, &b1_br);

    // b2: v_acc2 = v_acc + c3; v_idx2 = v_idx + c1; branch to b1(v_acc2, v_idx2)
    const b2_op0: [3]Operand = [Operand.regUse(v_acc), Operand.regUse(c3), Operand.regDef(v_acc2)];
    try fb.addOp(b2, &b2_op0, PRegSet.empty());
    const b2_op1: [3]Operand = [Operand.regUse(v_idx), Operand.regUse(c1), Operand.regDef(v_idx2)];
    try fb.addOp(b2, &b2_op1, PRegSet.empty());
    const b2_args: [2]VReg = [v_acc2, v_idx2];
    try fb.setBranchArgs(b2, 0, &b2_args);
    try fb.addBranch(b2, &.{});

    // b3: v_final = v_acc + c0; ret v_final
    const b3_op0: [3]Operand = [Operand.regUse(v_acc), Operand.regUse(c0), Operand.regDef(v_final)];
    try fb.addOp(b3, &b3_op0, PRegSet.empty());
    const b3_ret: [1]Operand = [Operand.regUse(v_final)];
    try fb.addRet(b3, &b3_ret);

    let func = try fb.finalize();
    defer func.deinit(alloc);
    const f_iface = func.asFunction();

    // Only 2 allocatable Int regs + 1 scratch -> guaranteed spilling!
    let mach_env = MachineEnvBuilder.standard(2, 0, 2, 2, true);
    defer mach_env.deinit(alloc);

    // Run Ion with reusable IonCtx
    let ctx = IonCtx.init();
    defer ctx.deinit(alloc);
    const ion_err = try runWithCtx(alloc, f_iface, &mach_env, RegallocOptions {
        algorithm: Algorithm.Ion,
        validate_ssa: true,
        verbose_log: false,
    }, &ctx);
    try std.testing.expect(ion_err.isOk());
    try std.testing.expect(ctx.output.num_spillslots > 0);
    let ion_chk = try checkOutput(alloc, f_iface, &mach_env, &ctx.output);
    defer ion_chk.deinit(alloc);
    try std.testing.expect(ion_chk.isOk());

    // Run Fastalloc on the same spilling loop
    let fast_res = try run(alloc, f_iface, &mach_env, RegallocOptions {
        algorithm: Algorithm.Fastalloc,
        validate_ssa: true,
        verbose_log: false,
    });
    defer fast_res.deinit(alloc);
    try std.testing.expect(fast_res.isOk());
    let fast_chk = try checkOutput(alloc, f_iface, &mach_env, &fast_res.output);
    defer fast_chk.deinit(alloc);
    try std.testing.expect(fast_chk.isOk());
}

fn testDeterministicGeneratedFuncs(alloc: std.mem.Allocator): !void {
    let mach_env = MachineEnvBuilder.standard(4, 2, 4, 2, true);
    defer mach_env.deinit(alloc);

    let seed: u64 = 1;
    while (seed <= 5) : (seed += 1) {
        let f = try generateDeterministicFunc(alloc, seed * 1337, FuncGenOptions {
            num_blocks: 5,
            insts_per_block: 6,
            max_block_params: 2,
            include_clobbers: true,
            include_fixed_regs: true,
            include_reuse: false,
            include_loops: false,
            reg_classes: 2,
        });
        defer f.deinit(alloc);
        const fi = f.asFunction();

        try std.testing.expect(try verifyAllocWithChecker(alloc, fi, &mach_env, Algorithm.Ion));
        try std.testing.expect(try verifyAllocWithChecker(alloc, fi, &mach_env, Algorithm.Fastalloc));
    }
}

fn main(): !void {
    const alloc = std.heap.page_allocator;

    try testBitPackedTypes();
    try testIndexSetAndParallelMoves(alloc);
    try testDiamondCfgBothAllocators(alloc);
    try testLoopAndHighSpillPressure(alloc);
    try testDeterministicGeneratedFuncs(alloc);
}
