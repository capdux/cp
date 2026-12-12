// Ion liveness analysis, live-range construction, and multi-fixed-reg fixup pass.
// Ported from `crates.io/regalloc2@0.15.4/src/ion/liveranges.rs`.

const std = @import("std");
import { Block, Inst, repopulateList } from "./entity_index.cp";
import {
    Allocation,
    InstPosition,
    Operand,
    OperandConstraint,
    OperandKind,
    OperandPos,
    PReg,
    ProgPoint,
    RegAllocError,
    VOID_UNIT,
    VReg,
} from "./types.cp";
import { IndexSet } from "./indexset.cp";
import {
    BlockparamIn,
    BlockparamOut,
    CodeRange,
    FixedRegFixupLevel,
    IonEnv,
    LiveRangeFlag,
    LiveRangeIndex,
    LiveRangeKey,
    LiveRangeListEntry,
    MultiFixedRegFixup,
    PRegData,
    PRegIndex,
    spillWeightFromConstraint,
    Use,
    VRegData,
    VRegIndex,
} from "./ion_data.cp";

fn slotIdx(i: usize): u16? {
    if (i > std.math.maxInt(u16)) {
        return null;
    }
    return @intCast(i);
}

fn blockparamInLessThan(_ctx: void, a: BlockparamIn, b: BlockparamIn): bool {
    * = _ctx;
    return a.key() < b.key();
}

fn blockparamOutLessThan(_ctx: void, a: BlockparamOut, b: BlockparamOut): bool {
    * = _ctx;
    return a.key() < b.key();
}

/// Initialize per-PReg, per-VReg, and per-instruction allocation tables.
pub fn createPregsAndVregs(env: *IonEnv): !void {
    const alloc = env.alloc;
    while (env.ctx.pregs.items.len < PReg.NUM_INDEX) {
        try env.ctx.pregs.append(alloc, PRegData.init());
    }
    for (preg of env.env.fixed_stack_slots.items) {
        env.ctx.pregs.items[preg.index()].is_stack = true;
    }
    let ci: usize = 0;
    while (ci < 3) : (ci += 1) {
        const non_pref_max = env.env.non_preferred_regs_by_class[ci].maxPreg();
        const pref_max = env.env.preferred_regs_by_class[ci].maxPreg();
        env.ctx.preferred_victim_by_class[ci] = non_pref_max orelse pref_max orelse PReg.invalid();
    }

    const num_vregs = env.func.numVregs();
    try env.ctx.vregs.ensureTotalCapacity(alloc, num_vregs);
    let vi: usize = 0;
    while (vi < num_vregs) : (vi += 1) {
        env.ctx.vregs.appendAssumeCapacity(VRegData.init());
    }

    const num_insts = env.func.numInsts();
    try env.ctx.output.inst_alloc_offsets.ensureTotalCapacity(alloc, num_insts);
    let ii: usize = 0;
    while (ii < num_insts) : (ii += 1) {
        const start: u32 = @intCast(env.ctx.output.allocs.items.len);
        env.ctx.output.inst_alloc_offsets.appendAssumeCapacity(start);
        const n_ops = env.func.instOperands(Inst.new(ii)).len;
        let oi: usize = 0;
        while (oi < n_ops) : (oi += 1) {
            try env.ctx.output.allocs.append(alloc, Allocation.none());
        }
    }
}

/// Mark `range` as live for `vreg` (called bottom-to-top during `buildLiveranges`).
pub fn addLiverangeToVreg(
    env: *IonEnv,
    vreg: VRegIndex,
    range_in: CodeRange,
): !LiveRangeIndex {
    let range = CodeRange { start: range_in.start, end: range_in.end };
    let vreg_ranges = &env.ctx.vregs.items[vreg.index()].ranges;
    if (vreg_ranges.items.len > 0) {
        const last_lr = vreg_ranges.items[vreg_ranges.items.len - 1].index;
        const last_range = env.ctx.ranges.items[last_lr.index()].range;
        if (env.func.allowMultipleVregDefs()) {
            if (last_range.contains(range)) {
                return last_lr;
            }
            if (range.end.ge(last_range.start) and range.end.le(last_range.end)) {
                range.end = last_range.start;
            }
        }
    }

    if (vreg_ranges.items.len == 0 or
        range.end.lt(env.ctx.ranges.items[vreg_ranges.items[vreg_ranges.items.len - 1].index.index()].range.start))
    {
        const lr = try env.ctx.addRange(env.alloc, range);
        env.ctx.ranges.items[lr.index()].vreg = vreg;
        try env.ctx.vregs.items[vreg.index()].ranges.append(env.alloc, LiveRangeListEntry {
            range: range,
            index: lr,
        });
        return lr;
    } else {
        const lr = vreg_ranges.items[vreg_ranges.items.len - 1].index;
        env.ctx.ranges.items[lr.index()].range.start = range.start;
        return lr;
    }
}

/// Insert a `Use` into `lr` and update its spill weight.
pub fn insertUseIntoLiverange(env: *IonEnv, lr: LiveRangeIndex, u_in: Use): !void {
    let u = Use { operand: u_in.operand, pos: u_in.pos, slot: u_in.slot, weight: u_in.weight };
    const op = u.operand;
    const block = env.ctx.cfginfo.insn_block.items[u.pos.inst().index()];
    const loop_depth: usize = @as(usize, env.ctx.cfginfo.spillWeightLoopDepth(block));
    const weight = spillWeightFromConstraint(
        op.constraint(),
        loop_depth,
        op.kind() != OperandKind.Use,
    );
    u.weight = weight.toBits();

    try env.ctx.ranges.items[lr.index()].uses.append(env.alloc, u);
    const cur_w = env.ctx.ranges.items[lr.index()].usesSpillWeight();
    env.ctx.ranges.items[lr.index()].setUsesSpillWeight(cur_w.add(weight));
}

/// Find the live range of `vreg` containing `pos`.
pub fn findVregLiverangeForPos(env: *const IonEnv, vreg: VRegIndex, pos: ProgPoint): LiveRangeIndex? {
    for (entry of env.ctx.vregs.items[vreg.index()].ranges.items) {
        if (entry.range.containsPoint(pos)) {
            return entry.index;
        }
    }
    return null;
}

/// Reserve `range` directly on physical register `reg` (for clobbers / multi-fixed-reg fixups).
pub fn addLiverangeToPreg(env: *IonEnv, range: CodeRange, reg: PReg): !void {
    const key = LiveRangeKey.fromRange(range);
    * = try env.ctx.pregs.items[reg.index()].allocations.insert(env.alloc, key, LiveRangeIndex.invalid());
}

pub fn isLiveIn(env: *const IonEnv, block: Block, vreg: VRegIndex): bool {
    return env.ctx.liveins.items[block.index()].get(vreg.index());
}

/// Fixed-point backward worklist liveness analysis computing per-block `liveins` and `liveouts`.
pub fn computeLiveness(env: *IonEnv): !RegAllocError {
    const alloc = env.alloc;
    const nb = env.func.numBlocks();

    let bi: usize = 0;
    while (bi < nb) : (bi += 1) {
        try env.ctx.liveins.append(alloc, IndexSet.init());
        try env.ctx.liveouts.append(alloc, IndexSet.init());
    }

    env.ctx.scratch_workqueue.clearRetainingCapacity();
    env.ctx.scratch_workqueue_set.clearRetainingCapacity();

    for (blk of env.ctx.cfginfo.postorder.items) {
        try env.ctx.scratch_workqueue.append(alloc, blk);
        try env.ctx.scratch_workqueue_set.put(alloc, blk.raw, VOID_UNIT);
    }

    let q_head: usize = 0;
    while (q_head < env.ctx.scratch_workqueue.items.len) {
        const block = env.ctx.scratch_workqueue.items[q_head];
        q_head += 1;
        * = env.ctx.scratch_workqueue_set.remove(block.raw);

        const insns = env.func.blockInsns(block);
        env.ctx.output.stats.livein_iterations += 1;

        let live = try env.ctx.liveouts.items[block.index()].clone(alloc);
        errdefer live.deinit(alloc);

        if (env.func.isBranch(insns.last())) {
            const succs = env.func.blockSuccs(block);
            let si: usize = 0;
            while (si < succs.len) : (si += 1) {
                for (param of env.func.branchBlockparams(block, insns.last(), si)) {
                    try live.set(alloc, param.vreg(), true);
                    env.observeVregClass(param);
                }
            }
        }

        let rev = insns.revIter();
        while (inst := rev.next()) {
            const ops = env.func.instOperands(inst);
            const pos_order: [2]OperandPos = [OperandPos.Late, OperandPos.Early];
            for (target_pos of pos_order) {
                for (op of ops) {
                    if (op.asFixedNonallocatable() != null) {
                        continue;
                    }
                    if (op.pos() == target_pos) {
                        if (op.kind() == OperandKind.Use) {
                            try live.set(alloc, op.vreg().vreg(), true);
                        } else {
                            try live.set(alloc, op.vreg().vreg(), false);
                        }
                        env.observeVregClass(op.vreg());
                    }
                }
            }
        }

        for (bp of env.func.blockParams(block)) {
            try live.set(alloc, bp.vreg(), false);
            env.observeVregClass(bp);
        }

        for (pred of env.func.blockPreds(block)) {
            const changed = try env.ctx.liveouts.items[pred.index()].unionWith(alloc, &live);
            if (changed) {
                if (!env.ctx.scratch_workqueue_set.contains(pred.raw)) {
                    try env.ctx.scratch_workqueue_set.put(alloc, pred.raw, VOID_UNIT);
                    try env.ctx.scratch_workqueue.append(alloc, pred);
                }
            }
        }

        env.ctx.liveins.items[block.index()].deinit(alloc);
        env.ctx.liveins.items[block.index()] = live;
    }

    const entry_idx = env.func.entryBlock().index();
    if (!env.ctx.liveins.items[entry_idx].isEmpty()) {
        return RegAllocError.entryLivein();
    }

    return RegAllocError.ok();
}

/// Build per-VReg `LiveRange`s, record uses/defs, clobbers, and blockparam in/out records.
pub fn buildLiveranges(env: *IonEnv): !RegAllocError {
    const alloc = env.alloc;
    const num_vregs = env.func.numVregs();
    let vreg_ranges = try repopulateList(
        LiveRangeIndex,
        &env.ctx.scratch_vreg_ranges,
        alloc,
        num_vregs,
        LiveRangeIndex.invalid(),
    );

    let b_idx: usize = env.func.numBlocks();
    while (b_idx > 0) {
        b_idx -= 1;
        const block = Block.new(b_idx);
        const insns = env.func.blockInsns(block);
        env.ctx.output.stats.livein_blocks += 1;

        let live = try env.ctx.liveouts.items[b_idx].clone(alloc);
        defer live.deinit(alloc);

        if (env.func.isBranch(insns.last())) {
            const succs = env.func.blockSuccs(block);
            let si: usize = 0;
            while (si < succs.len) : (si += 1) {
                const succ = succs[si];
                const bp_in = env.func.blockParams(succ);
                const bp_out = env.func.branchBlockparams(block, insns.last(), si);
                let pi: usize = 0;
                while (pi < bp_in.len and pi < bp_out.len) : (pi += 1) {
                    const out_vr = VRegIndex.new(bp_out[pi].vreg());
                    const in_vr = VRegIndex.new(bp_in[pi].vreg());
                    try env.ctx.blockparam_outs.append(alloc, BlockparamOut {
                        to_vreg: in_vr,
                        to_block: succ,
                        from_block: block,
                        from_vreg: out_vr,
                    });
                    try live.set(alloc, out_vr.index(), true);
                }
            }
        }

        // Initially, live-out vregs span the entire block.
        let live_it = live.iter();
        while (vr_idx := live_it.next()) {
            const r = CodeRange {
                start: env.ctx.cfginfo.block_entry.items[b_idx],
                end: env.ctx.cfginfo.block_exit.items[b_idx].next(),
            };
            const lr = try addLiverangeToVreg(env, VRegIndex.new(vr_idx), r);
            vreg_ranges[vr_idx] = lr;
        }

        for (param of env.func.blockParams(block)) {
            env.ctx.vregs.items[param.vreg()].blockparam = block;
        }

        let rev = insns.revIter();
        while (inst := rev.next()) {
            const clobbers = env.func.instClobbers(inst);
            let clob_it = clobbers.iter();
            while (clob := clob_it.next()) {
                const r = CodeRange {
                    start: ProgPoint.after(inst),
                    end: ProgPoint.before(inst.next()),
                };
                try addLiverangeToPreg(env, r, clob);
            }

            const ops = env.func.instOperands(inst);
            let reused_input: VReg? = null;
            for (op of ops) {
                switch (op.constraint()) {
                    .Reuse => |ri| {
                        reused_input = ops[ri].vreg();
                        break;
                    },
                    else => {},
                }
            }

            // Preprocess fixed early-use colliding with fixed late-def or clobber when downward-live.
            env.ctx.scratch_operand_rewrites.clearRetainingCapacity();
            let late_def_fixed = std.ArrayListUnmanaged(PReg).empty;
            defer late_def_fixed.deinit(alloc);
            for (op of ops) {
                switch (op.constraint()) {
                    .FixedReg => |preg| {
                        if (op.pos() == OperandPos.Late and op.kind() == OperandKind.Def) {
                            try late_def_fixed.append(alloc, preg);
                        }
                    },
                    else => {},
                }
            }

            let oi: usize = 0;
            while (oi < ops.len) : (oi += 1) {
                const op = ops[oi];
                if (op.asFixedNonallocatable() != null) {
                    continue;
                }
                switch (op.constraint()) {
                    .FixedReg => |preg| {
                        if (op.pos() == OperandPos.Early and op.kind() == OperandKind.Use and live.get(op.vreg().vreg())) {
                            let collides = clobbers.contains(preg);
                            if (!collides) {
                                for (ldp of late_def_fixed.items) {
                                    if (ldp.eql(preg)) {
                                        collides = true;
                                        break;
                                    }
                                }
                            }
                            if (collides) {
                                const sl = slotIdx(oi) orelse return RegAllocError.tooManyOperands();
                                const pos = ProgPoint.before(inst);
                                try env.ctx.multi_fixed_reg_fixups.append(alloc, MultiFixedRegFixup {
                                    pos: pos,
                                    from_slot: sl,
                                    to_slot: sl,
                                    to_preg: PRegIndex.new(preg.index()),
                                    vreg: VRegIndex.new(op.vreg().vreg()),
                                    level: FixedRegFixupLevel.Initial,
                                });
                                try addLiverangeToPreg(env, CodeRange.singleton(pos), preg);
                                try env.ctx.scratch_operand_rewrites.put(
                                    alloc,
                                    oi,
                                    Operand.new(op.vreg(), OperandConstraint { .Any = VOID_UNIT }, op.kind(), op.pos()),
                                );
                            }
                        }
                    },
                    else => {},
                }
            }

            // Process After then Before positions.
            const pos_phases: [2]InstPosition = [InstPosition.After, InstPosition.Before];
            for (cur_pos of pos_phases) {
                oi = 0;
                while (oi < ops.len) : (oi += 1) {
                    const op = env.ctx.scratch_operand_rewrites.get(oi) orelse ops[oi];
                    let pos = ProgPoint.before(inst);
                    if (op.kind() == OperandKind.Def and op.pos() == OperandPos.Early) {
                        pos = ProgPoint.before(inst);
                    } else if (op.kind() == OperandKind.Def and op.pos() == OperandPos.Late) {
                        pos = ProgPoint.after(inst);
                    } else if (op.kind() == OperandKind.Use and op.pos() == OperandPos.Late) {
                        pos = ProgPoint.after(inst);
                    } else {
                        if (ru := reused_input) {
                            if (!ru.eql(op.vreg())) {
                                pos = ProgPoint.after(inst);
                            } else {
                                pos = ProgPoint.before(inst);
                            }
                        } else {
                            pos = ProgPoint.before(inst);
                        }
                    }

                    if (pos.pos() != cur_pos) {
                        continue;
                    }

                    if (preg := op.asFixedNonallocatable()) {
                        env.setAlloc(inst, oi, Allocation.reg(preg));
                        continue;
                    }

                    const sl = slotIdx(oi) orelse return RegAllocError.tooManyOperands();
                    const vr_num = op.vreg().vreg();

                    if (op.kind() == OperandKind.Def) {
                        let lr = vreg_ranges[vr_num];
                        if (!live.get(vr_num)) {
                            const r = CodeRange {
                                start: pos,
                                end: ProgPoint.before(pos.inst().next()),
                            };
                            lr = try addLiverangeToVreg(env, VRegIndex.new(vr_num), r);
                            vreg_ranges[vr_num] = lr;
                            try live.set(alloc, vr_num, true);
                        }
                        try insertUseIntoLiverange(env, lr, Use.init(op, pos, sl));
                        if (env.ctx.ranges.items[lr.index()].range.start.eql(env.ctx.cfginfo.block_entry.items[b_idx])) {
                            env.ctx.ranges.items[lr.index()].range.start = pos;
                        }
                        env.ctx.ranges.items[lr.index()].setFlag(LiveRangeFlag.StartsAtDef);
                        try live.set(alloc, vr_num, false);
                        vreg_ranges[vr_num] = LiveRangeIndex.invalid();
                    } else {
                        let lr = vreg_ranges[vr_num];
                        if (!live.get(vr_num)) {
                            const r = CodeRange {
                                start: env.ctx.cfginfo.block_entry.items[b_idx],
                                end: pos.next(),
                            };
                            lr = try addLiverangeToVreg(env, VRegIndex.new(vr_num), r);
                            vreg_ranges[vr_num] = lr;
                        }
                        try insertUseIntoLiverange(env, lr, Use.init(op, pos, sl));
                        try live.set(alloc, vr_num, true);
                    }
                }
            }
        }

        // Block parameters define vregs at block entry.
        for (bp of env.func.blockParams(block)) {
            if (live.get(bp.vreg())) {
                try live.set(alloc, bp.vreg(), false);
            } else {
                const start_pp = env.ctx.cfginfo.block_entry.items[b_idx];
                * = try addLiverangeToVreg(env, VRegIndex.new(bp.vreg()), CodeRange.singleton(start_pp));
            }
            const vr_idx = VRegIndex.new(bp.vreg());
            for (pred of env.func.blockPreds(block)) {
                try env.ctx.blockparam_ins.append(alloc, BlockparamIn {
                    to_vreg: vr_idx,
                    to_block: block,
                    from_block: pred,
                });
            }
        }
    }

    // Reverse range lists and use lists so they are in forward program-point order.
    let vi: usize = 0;
    while (vi < env.ctx.vregs.items.len) : (vi += 1) {
        let vr_ranges = env.ctx.vregs.items[vi].ranges.items;
        std.mem.reverse(LiveRangeListEntry, vr_ranges);
        let ri: usize = 0;
        while (ri < vr_ranges.len) : (ri += 1) {
            vr_ranges[ri].range = env.ctx.ranges.items[vr_ranges[ri].index.index()].range;
        }
    }

    let li: usize = 0;
    while (li < env.ctx.ranges.items.len) : (li += 1) {
        std.mem.reverse(Use, env.ctx.ranges.items[li].uses.items);
    }

    std.mem.sort(BlockparamIn, env.ctx.blockparam_ins.items, VOID_UNIT, blockparamInLessThan);
    std.mem.sort(BlockparamOut, env.ctx.blockparam_outs.items, VOID_UNIT, blockparamOutLessThan);

    env.ctx.output.stats.initial_liverange_count = env.ctx.ranges.items.len;
    env.ctx.output.stats.blockparam_ins_count = env.ctx.blockparam_ins.items.len;
    env.ctx.output.stats.blockparam_outs_count = env.ctx.blockparam_outs.items.len;

    return RegAllocError.ok();
}

struct ExtraClobber {
    preg: PReg,
    pos: ProgPoint,
}

/// Clean up multiple conflicting fixed-register constraints on the same VReg at the same ProgPoint.
pub fn fixupMultiFixedVregs(env: *IonEnv): !void {
    const alloc = env.alloc;
    let extra_clobbers = std.ArrayListUnmanaged(ExtraClobber).empty;
    defer extra_clobbers.deinit(alloc);

    let vi: usize = 0;
    while (vi < env.ctx.vregs.items.len) : (vi += 1) {
        let vreg_ranges = env.ctx.vregs.items[vi].ranges.items;
        let ri: usize = 0;
        while (ri < vreg_ranges.len) : (ri += 1) {
            const lr = vreg_ranges[ri].index;
            const uses = env.ctx.ranges.items[lr.index()].uses.items;

            let start: usize = 0;
            while (start < uses.len) {
                let end: usize = start + 1;
                while (end < uses.len and uses[end].pos.eql(uses[start].pos)) {
                    end += 1;
                }
                let chunk = uses[start..end];
                start = end;

                if (chunk.len < 2) {
                    continue;
                }

                let requires_reg = false;
                let num_fixed_reg: usize = 0;
                let num_fixed_stack: usize = 0;
                let first_reg_slot: u16? = null;
                let first_stack_slot: u16? = null;
                let min_limit: usize = std.math.maxInt(usize);
                let max_fixed_reg: usize = 0;

                for (u of chunk) {
                    switch (u.operand.constraint()) {
                        .Any => {
                            if (first_reg_slot == null) first_reg_slot = u.slot;
                            if (first_stack_slot == null) first_stack_slot = u.slot;
                        },
                        .Reg, .Reuse => {
                            if (first_reg_slot == null) first_reg_slot = u.slot;
                            requires_reg = true;
                        },
                        .Limit => |m| {
                            if (first_reg_slot == null) first_reg_slot = u.slot;
                            if (m < min_limit) min_limit = m;
                            requires_reg = true;
                        },
                        .FixedReg => |preg| {
                            if (preg.hwEnc() > max_fixed_reg) max_fixed_reg = preg.hwEnc();
                            if (env.ctx.pregs.items[preg.index()].is_stack) {
                                num_fixed_stack += 1;
                                if (first_stack_slot == null) first_stack_slot = u.slot;
                            } else {
                                requires_reg = true;
                                num_fixed_reg += 1;
                                if (first_reg_slot == null) first_reg_slot = u.slot;
                            }
                        },
                        .Stack => {},
                    }
                }

                if (num_fixed_reg + num_fixed_stack <= 1 and
                    !(requires_reg and num_fixed_stack != 0) and
                    max_fixed_reg < min_limit)
                {
                    continue;
                }

                const source_slot = if (requires_reg) first_reg_slot.? else first_stack_slot.?;
                let first_preg: PReg? = null;
                let ci: usize = 0;
                while (ci < chunk.len) : (ci += 1) {
                    const u = chunk[ci];
                    switch (u.operand.constraint()) {
                        .FixedReg => |preg| {
                            const vreg_idx = VRegIndex.new(u.operand.vreg().vreg());
                            const preg_idx = PRegIndex.new(preg.index());
                            const is_stack = env.ctx.pregs.items[preg.index()].is_stack;
                            if (first_preg == null and !(requires_reg and is_stack) and preg.hwEnc() < min_limit) {
                                first_preg = preg;
                                continue;
                            }
                            if (fp := first_preg) {
                                if (!(requires_reg and is_stack) and fp.eql(preg) and preg.hwEnc() < min_limit) {
                                    continue;
                                }
                            }
                            try env.ctx.multi_fixed_reg_fixups.append(alloc, MultiFixedRegFixup {
                                pos: u.pos,
                                from_slot: source_slot,
                                to_slot: u.slot,
                                to_preg: preg_idx,
                                vreg: vreg_idx,
                                level: FixedRegFixupLevel.Secondary,
                            });
                            chunk[ci].operand = Operand.new(
                                u.operand.vreg(),
                                OperandConstraint { .Any = VOID_UNIT },
                                u.operand.kind(),
                                u.operand.pos(),
                            );
                            try extra_clobbers.append(alloc, ExtraClobber { preg: preg, pos: u.pos });
                        },
                        else => {},
                    }
                }
            }

            for (ec of extra_clobbers.items) {
                try addLiverangeToPreg(env, CodeRange.singleton(ec.pos), ec.preg);
            }
            extra_clobbers.clearRetainingCapacity();
        }
    }
}
