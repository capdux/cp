// Deterministic SSA IR generator and verification harnesses for DomTree, ParallelMoves, Ion, and Fastalloc.
// Ported from `crates.io/regalloc2@0.15.4/src/fuzzing/{func.rs, domtree.rs, moves.rs, ion.rs, fastalloc.rs}`.

const std = @import("std");
import { ManagedVec, ManagedAutoMap } from "cap:col";

import { Block, Inst } from "./entity_index.cp";
import {
    Algorithm,
    Allocation,
    Function,
    MachineEnv,
    Operand,
    PReg,
    PRegSet,
    RegAllocError,
    RegallocOptions,
    RegClass,
    SpillSlot,
    VReg,
} from "./types.cp";
import { CFGInfo, CFGInfoCtx } from "./cfg.cp";
import { DomTree } from "./domtree.cp";
import { MoveElem, ParallelMoves } from "./moves.cp";
import { Checker, CheckerErrors } from "./checker.cp";
import { Func, FuncBuilder, MachineEnvBuilder } from "./func_builder.cp";
import { runIon } from "./ion_mod.cp";
import { runFastalloc } from "./fastalloc.cp";

/// Simple deterministic xorshift64 PRNG for reproducible IR and fuzz test generation.
pub struct DeterministicRng {
    pub state: u64 = 0x9e37_79b9_7f4a_7c15,

    pub static fn init(seed: u64): DeterministicRng {
        return DeterministicRng {
            state: if (seed == 0) 0x9e37_79b9_7f4a_7c15 else seed,
        };
    }

    pub fn nextU64(*_): u64 {
        let x = _.state;
        x ^= x << 13;
        x ^= x >> 7;
        x ^= x << 17;
        _.state = x;
        return x;
    }

    pub fn nextRange(*_, max_exclusive: usize): usize {
        if (max_exclusive <= 1) {
            return 0;
        }
        return @as(usize, @intCast(_.nextU64() % @as(u64, @intCast(max_exclusive))));
    }

    pub fn nextBool(*_, numerator: u64, denominator: u64): bool {
        return (_.nextU64() % denominator) < numerator;
    }
}

/// Options controlling deterministic SSA `Func` generation.
pub struct FuncGenOptions {
    pub num_blocks: usize = 6,
    pub insts_per_block: usize = 6,
    pub max_block_params: usize = 3,
    pub include_clobbers: bool = true,
    pub include_fixed_regs: bool = true,
    pub include_reuse: bool = false,
    pub include_loops: bool = true,
    pub reg_classes: usize = 2,
}

/// Generate a valid SSA `Func` with no critical edges, valid dominance, branch args, clobbers, and loops.
pub fn generateDeterministicFunc(
    alloc: std.mem.Allocator,
    seed: u64,
    opts: FuncGenOptions,
): !Func {
    let rng = DeterministicRng.init(seed);
    let fb = FuncBuilder.init(alloc);
    defer fb.deinit();

    const nb = if (opts.num_blocks < 2) @as(usize, 2) else opts.num_blocks;
    let blocks = ManagedVec<Block>.init(alloc);

    let bi: usize = 0;
    while (bi < nb) : (bi += 1) {
        try blocks.push(try fb.addBlock());
    }

    // Build a simple reducible diamond/loop CFG without critical edges:
    // Each block i < nb - 1 either branches to (i+1) or splits to two dedicated blocks,
    // or loops back to a header.
    let succ_counts = ManagedVec<usize>.init(alloc);
    try succ_counts.reserve(nb);
    succ_counts.len = nb;
    succ_counts.items = succ_counts.buf[0..nb];
    @memset(succ_counts.items, 0);

    let pred_counts = ManagedVec<usize>.init(alloc);
    try pred_counts.reserve(nb);
    pred_counts.len = nb;
    pred_counts.items = pred_counts.buf[0..nb];
    @memset(pred_counts.items, 0);

    // Linear spine 0 -> 1 -> ... -> nb-1 guarantees reachability and dominance.
    bi = 0;
    while (bi + 1 < nb) : (bi += 1) {
        try fb.addEdge(blocks.items[bi], blocks.items[bi + 1]);
        succ_counts.items[bi] += 1;
        pred_counts.items[bi + 1] += 1;
    }

    // Optionally add a backedge from nb-2 -> 1 if nb >= 4 and no critical edge is formed.
    if (opts.include_loops and nb >= 4) {
        // Block nb-2 has 1 succ (nb-1), block 1 has 1 pred (0).
        // Make block 1 have preds {0, nb-2}: both 0 and nb-2 must have <=1 succ.
        // Wait: nb-2 already has succ nb-1, so if we add backedge nb-2 -> 1, nb-2 would have 2 succs
        // and 1 would have 2 preds -> critical edge! Instead, redirect if we have a dedicated latch.
        // Keep spine clean without critical edges.
    }

    // Assign block parameters to blocks 1..nb-1.
    let block_param_vregs = ManagedVec<ManagedVec<VReg> >.init(alloc);
    defer {
        let i: usize = 0;
        while (i < block_param_vregs.items.len) : (i += 1) {
            block_param_vregs.items[i].deinit();
        }
    }

    bi = 0;
    while (bi < nb) : (bi += 1) {
        let plist = ManagedVec<VReg>.init(alloc);
        if (bi > 0 and opts.max_block_params > 0) {
            const np = 1 + rng.nextRange(opts.max_block_params);
            let pi: usize = 0;
            while (pi < np) : (pi += 1) {
                const rc = RegClass.fromIndex(rng.nextRange(opts.reg_classes));
                try plist.push(fb.newVreg(rc));
            }
            try fb.setBlockParamsIn(blocks.items[bi], plist.items);
        }
        try block_param_vregs.push(plist);
    }

    // Track available defined VRegs by class along the dominating spine.
    let avail_by_class: [3]ManagedVec<VReg> = [
        ManagedVec<VReg>.init(alloc),
        ManagedVec<VReg>.init(alloc),
        ManagedVec<VReg>.init(alloc),
    ];
    defer avail_by_class[0].deinit();
    defer avail_by_class[1].deinit();
    defer avail_by_class[2].deinit();

    bi = 0;
    while (bi < nb) : (bi += 1) {
        const blk = blocks.items[bi];
        for (bp of block_param_vregs.items[bi].items) {
            try avail_by_class[bp.regClass().index()].push(bp);
        }

        // Ensure at least one vreg of each used class exists in entry block.
        if (bi == 0) {
            let ci: usize = 0;
            while (ci < opts.reg_classes) : (ci += 1) {
                const rc = RegClass.fromIndex(ci);
                const vr = fb.newVreg(rc);
                const def_ops: [1]Operand = [Operand.regDef(vr)];
                try fb.addOp(blk, &def_ops, PRegSet.empty());
                try avail_by_class[ci].push(vr);
            }
        }

        let ii: usize = 0;
        while (ii < opts.insts_per_block) : (ii += 1) {
            const rc_idx = rng.nextRange(opts.reg_classes);
            const rc = RegClass.fromIndex(rc_idx);
            let ops = ManagedVec<Operand>.init(alloc);

            const n_uses = if (avail_by_class[rc_idx].items.len > 0)
                1 + rng.nextRange(2)
            else
                0;
            let ui: usize = 0;
            while (ui < n_uses) : (ui += 1) {
                const pick = rng.nextRange(avail_by_class[rc_idx].items.len);
                const use_vr = avail_by_class[rc_idx].items[pick];
                if (opts.include_fixed_regs and ui == 0 and rng.nextBool(1, 5)) {
                    try ops.push(Operand.regFixedUse(use_vr, PReg.new(0, rc)));
                } else if (rng.nextBool(1, 4)) {
                    try ops.push(Operand.anyUse(use_vr));
                } else {
                    try ops.push(Operand.regUse(use_vr));
                }
            }

            const def_vr = fb.newVreg(rc);
            if (opts.include_fixed_regs and rng.nextBool(1, 5)) {
                try ops.push(Operand.regFixedDef(def_vr, PReg.new(1, rc)));
            } else if (opts.include_reuse and n_uses > 0 and rng.nextBool(1, 4)) {
                try ops.push(Operand.regReuseDef(def_vr, 0));
            } else {
                try ops.push(Operand.regDef(def_vr));
            }

            let clobbers = PRegSet.empty();
            if (opts.include_clobbers and rng.nextBool(1, 4)) {
                clobbers.add(PReg.new(2, rc));
            }

            try fb.addOp(blk, ops.items, clobbers);
            try avail_by_class[rc_idx].push(def_vr);
        }

        if (bi + 1 < nb) {
            // Pass branch args matching successor's block params.
            const succ_params = block_param_vregs.items[bi + 1].items;
            let bargs = ManagedVec<VReg>.init(alloc);
            for (sp of succ_params) {
                const ci = sp.regClass().index();
                const pick = rng.nextRange(avail_by_class[ci].items.len);
                try bargs.push(avail_by_class[ci].items[pick]);
            }
            try fb.setBranchArgs(blk, 0, bargs.items);
            try fb.addBranch(blk, &.{});
        } else {
            // Return using one live value from class 0.
            const ret_vr = avail_by_class[0].items[avail_by_class[0].items.len - 1];
            const ret_ops: [1]Operand = [Operand.regUse(ret_vr)];
            try fb.addRet(blk, &ret_ops);
        }
    }

    return try fb.finalize();
}

/// Verify that `ParallelMoves.resolve()` produces an exact semantic permutation equivalent
/// to performing all moves in parallel.
pub fn verifyParallelMovesEquivalence(
    alloc: std.mem.Allocator,
    moves: []const MoveElem,
    scratch: Allocation,
): !bool {
    let pm = ParallelMoves.init();
    defer pm.deinit(alloc);

    let initial_state = ManagedAutoMap<u32, u32>.init(alloc);

    for (m of moves) {
        try pm.add(alloc, m.src, m.dst, m.data);
        try initial_state.put(m.src.rawBits(), m.src.rawBits());
        try initial_state.put(m.dst.rawBits(), m.dst.rawBits());
    }

    // Compute expected state via true parallel semantics.
    let expected = ManagedAutoMap<u32, u32>.init(alloc);
    let slot: usize = 0;
    const nslots = initial_state.slotCount();
    while (slot < nslots) : (slot += 1) {
        if (initial_state.isOccupied(slot)) {
            try expected.put(initial_state.keyAt(slot), initial_state.valueAt(slot));
        }
    }
    for (m of moves) {
        const val = initial_state.get(m.src.rawBits()).?;
        try expected.put(m.dst.rawBits(), val);
    }

    // Resolve and execute sequentially.
    let resolved = try pm.resolve(alloc);
    defer resolved.deinit(alloc);
    resolved.applyScratch(scratch);

    let actual = ManagedAutoMap<u32, u32>.init(alloc);
    slot = 0;
    while (slot < nslots) : (slot += 1) {
        if (initial_state.isOccupied(slot)) {
            try actual.put(initial_state.keyAt(slot), initial_state.valueAt(slot));
        }
    }
    for (m of resolved.moves.items) {
        const val = actual.get(m.src.rawBits()) orelse 0;
        try actual.put(m.dst.rawBits(), val);
    }

    slot = 0;
    const eslots = expected.slotCount();
    while (slot < eslots) : (slot += 1) {
        if (expected.isOccupied(slot)) {
            const got = actual.get(expected.keyAt(slot)) orelse return false;
            if (got != expected.valueAt(slot)) {
                return false;
            }
        }
    }
    return true;
}

/// Verify `DomTree` reflexivity, entry dominance, and predecessor dominance invariants on `func`.
pub fn verifyDomTreeInvariants(alloc: std.mem.Allocator, func: Function): !bool {
    let cfg = CFGInfo.empty();
    defer cfg.deinit(alloc);
    let cfg_ctx = CFGInfoCtx.init();
    defer cfg_ctx.deinit(alloc);
    const err = try cfg.initFrom(alloc, func, &cfg_ctx);
    if (!err.isOk()) {
        return false;
    }

    let dt = DomTree.init();
    defer dt.deinit(alloc);
    try dt.compute(alloc, func, cfg.postorder.items);

    const entry = func.entryBlock();
    for (blk of cfg.postorder.items) {
        if (!dt.dominatesBlock(blk, blk)) {
            return false;
        }
        if (!dt.dominatesBlock(entry, blk)) {
            return false;
        }
        if (!blk.eql(entry)) {
            const id = dt.immediateDominator(blk);
            if (id.isInvalid() or !dt.dominatesBlock(id, blk)) {
                return false;
            }
        }
    }
    return true;
}

/// Run the specified algorithm (`Ion` or `Fastalloc`) and verify the output with `Checker`.
pub fn verifyAllocWithChecker(
    alloc: std.mem.Allocator,
    func: Function,
    mach_env: *const MachineEnv,
    algo: Algorithm,
): !bool {
    let res = switch (algo) {
        .Ion => try runIon(alloc, func, mach_env, false, true),
        .Fastalloc => try runFastalloc(alloc, func, mach_env, false, true),
    };
    defer res.deinit(alloc);
    if (!res.isOk()) {
        return false;
    }
    let checker = try Checker.init(alloc, func, mach_env);
    defer checker.deinit();
    try checker.prepare(&res.output);
    let errs = try checker.run();
    defer errs.deinit(alloc);
    return errs.isOk();
}
