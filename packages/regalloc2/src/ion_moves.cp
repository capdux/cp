// Ion move generation (intra-block, inter-block, blockparams, multi-fixed-reg fixups,
// reused-input copies) and parallel-move + redundant-move resolution.
// Ported from `crates.io/regalloc2@0.15.4/src/ion/moves.rs`.

const std = @import("std");
import { Block, Inst, u64Key } from "./entity_index.cp";
import {
    Allocation,
    DebugLocation,
    InstPosition,
    OperandConstraint,
    OperandKind,
    PReg,
    ProgPoint,
    RegClass,
    SpillSlot,
    VOID_UNIT,
    VReg,
} from "./types.cp";
import { MoveAndScratchResolver, ParallelMoves, ScratchResolverCallbacks } from "./moves.cp";
import {
    CodeRange,
    FixedRegFixupLevel,
    InsertedMove,
    InsertedMoves,
    InsertMovePrio,
    IonEdits,
    IonEnv,
    LiveRangeFlag,
    LiveRangeKey,
    LiveRangeListEntry,
    RedundantMoveEliminator,
    RegTraversalIter,
    VRegIndex,
} from "./ion_data.cp";
import { isLiveIn } from "./ion_liveranges.cp";
import { allocateSpillslot } from "./ion_spill.cp";

struct PrevBuffer {
    prev: LiveRangeListEntry? = null,
    prev_ins_idx: usize = 0,
    buffered: LiveRangeListEntry? = null,
    buffered_ins_idx: usize = 0,

    pub static fn init(ins_idx: usize): PrevBuffer {
        return PrevBuffer {
            prev: null,
            prev_ins_idx: ins_idx,
            buffered: null,
            buffered_ins_idx: ins_idx,
        };
    }

    pub fn advance(*_, current: LiveRangeListEntry) {
        if (buf := _.buffered) {
            if (buf.range.start.lt(current.range.start)) {
                _.prev = buf;
                _.prev_ins_idx = _.buffered_ins_idx;
            }
        }
        if (buf := _.buffered) {
            if (buf.range.end.lt(current.range.end)) {
                _.buffered = current;
            }
        } else {
            _.buffered = current;
        }
    }
}

struct MoveLoc {
    pos: ProgPoint,
    prio: InsertMovePrio,
}

fn chooseMoveLocation(env: *const IonEnv, src_blk: Block, dst_blk: Block): MoveLoc {
    const src_last = env.func.blockInsns(src_blk).last();
    const dst_first = env.func.blockInsns(dst_blk).first();
    const src_is_ret = env.func.isRet(src_last);
    const dst_is_entry = env.func.entryBlock().eql(dst_blk);
    const src_outs = env.func.blockSuccs(src_blk).len + (if (src_is_ret) @as(usize, 1) else @as(usize, 0));
    const dst_ins = env.func.blockPreds(dst_blk).len + (if (dst_is_entry) @as(usize, 1) else @as(usize, 0));

    if (dst_ins > 1 and src_outs <= 1) {
        return MoveLoc {
            pos: ProgPoint.before(src_last),
            prio: InsertMovePrio.OutEdgeMoves,
        };
    }
    return MoveLoc {
        pos: ProgPoint.before(dst_first),
        prio: InsertMovePrio.InEdgeMoves,
    };
}

struct InterBlockDest {
    dst: Block,
    src: Block,
    alloc: Allocation,

    pub fn key(): u64 {
        return u64Key(_.src.raw, _.dst.raw);
    }
}

fn interBlockDestLessThan(_ctx: void, a: InterBlockDest, b: InterBlockDest): bool {
    * = _ctx;
    return a.key() < b.key();
}

struct BlockparamDest {
    src_block: Block,
    dst_block: Block,
    dst_vreg: VRegIndex,
    alloc: Allocation,

    pub fn sourceKey(): u64 {
        return u64Key(_.src_block.raw, _.dst_vreg.raw);
    }
}

fn lrEntryLessThan(_ctx: void, a: LiveRangeListEntry, b: LiveRangeListEntry): bool {
    * = _ctx;
    return a.range.start.lt(b.range.start);
}

fn debugLocLessThan(_ctx: void, a: DebugLocation, b: DebugLocation): bool {
    * = _ctx;
    if (a.label != b.label) return a.label < b.label;
    if (!a.start.eql(b.start)) return a.start.lt(b.start);
    if (!a.end.eql(b.end)) return a.end.lt(b.end);
    return a.alloc.lt(b.alloc);
}

fn insertedMoveLessThan(_ctx: void, a: InsertedMove, b: InsertedMove): bool {
    * = _ctx;
    return a.pos_prio.key() < b.pos_prio.key();
}

/// Apply final bundle/spillslot allocations to all instruction operands and collect all required moves.
pub fn applyAllocationsAndInsertMoves(env: *IonEnv): !InsertedMoves {
    const alloc = env.alloc;
    let inserted_moves = InsertedMoves.init();
    errdefer inserted_moves.deinit(alloc);

    // Sort all VReg range lists and refresh their final CodeRanges.
    let vi: usize = 0;
    while (vi < env.ctx.vregs.items.len) : (vi += 1) {
        let vr_ranges = env.ctx.vregs.items[vi].ranges.items;
        let ri: usize = 0;
        while (ri < vr_ranges.len) : (ri += 1) {
            vr_ranges[ri].range = env.ctx.ranges.items[vr_ranges[ri].index.index()].range;
        }
        std.mem.sort(LiveRangeListEntry, vr_ranges, VOID_UNIT, lrEntryLessThan);
    }

    let inter_block_sources = std.AutoHashMapUnmanaged(u32, Allocation).empty;
    defer inter_block_sources.deinit(alloc);
    let inter_block_dests = std.ArrayListUnmanaged(InterBlockDest).empty;
    defer inter_block_dests.deinit(alloc);

    let block_param_sources = std.AutoHashMapUnmanaged(u64, Allocation).empty;
    defer block_param_sources.deinit(alloc);
    let block_param_dests = std.ArrayListUnmanaged(BlockparamDest).empty;
    defer block_param_dests.deinit(alloc);

    let reuse_input_insts = std.ArrayListUnmanaged(Inst).empty;
    defer reuse_input_insts.deinit(alloc);

    const debug_labels = env.func.debugValueLabels();
    const num_blocks = env.func.numBlocks();

    let blockparam_in_idx: usize = 0;
    let blockparam_out_idx: usize = 0;

    vi = 0;
    while (vi < env.ctx.vregs.items.len) : (vi += 1) {
        const vreg_idx = VRegIndex.new(vi);
        if (!env.isVregUsed(vreg_idx)) {
            continue;
        }

        inter_block_sources.clearRetainingCapacity();

        while (blockparam_in_idx < env.ctx.blockparam_ins.items.len and
            env.ctx.blockparam_ins.items[blockparam_in_idx].to_vreg.lt(vreg_idx))
        {
            blockparam_in_idx += 1;
        }

        let prev = PrevBuffer.init(blockparam_in_idx);
        let vr_ranges = env.ctx.vregs.items[vi].ranges.items;
        let range_idx: usize = 0;
        while (range_idx < vr_ranges.len) : (range_idx += 1) {
            const entry = vr_ranges[range_idx];
            const range_alloc = env.getAllocForRange(entry.index);
            const range = entry.range;

            prev.advance(entry);

            // Intra-block abutting range move.
            if (p := prev.prev) {
                const prev_alloc = env.getAllocForRange(p.index);
                if (p.range.end.ge(range.start) and
                    (p.range.end.gt(range.start) or !env.isStartOfBlock(range.start)) and
                    !env.ctx.ranges.items[entry.index.index()].hasFlag(LiveRangeFlag.StartsAtDef))
                {
                    try inserted_moves.push(
                        alloc,
                        range.start,
                        InsertMovePrio.Regular,
                        prev_alloc,
                        range_alloc,
                        env.vreg(vreg_idx),
                    );
                }
            }

            // Scan blocks whose exits are covered by this range.
            let blk = env.ctx.cfginfo.insn_block.items[range.start.inst().index()];
            while (blk.isValid() and blk.index() < num_blocks) {
                if (range.end.lt(env.ctx.cfginfo.block_exit.items[blk.index()].next())) {
                    break;
                }
                let gop = try inter_block_sources.getOrPut(alloc, blk.raw);
                if (!gop.found_existing or !gop.value_ptr.isReg()) {
                    gop.value_ptr.* = range_alloc;
                }

                while (blockparam_out_idx < env.ctx.blockparam_outs.items.len) {
                    const bpo = env.ctx.blockparam_outs.items[blockparam_out_idx];
                    if (bpo.from_vreg.raw > vreg_idx.raw or
                        (bpo.from_vreg.raw == vreg_idx.raw and bpo.from_block.raw > blk.raw))
                    {
                        break;
                    }
                    if (bpo.from_vreg.eql(vreg_idx) and bpo.from_block.eql(blk)) {
                        const skey = u64Key(bpo.from_block.raw, bpo.to_vreg.raw);
                        let sgop = try block_param_sources.getOrPut(alloc, skey);
                        if (!sgop.found_existing or !sgop.value_ptr.isReg()) {
                            sgop.value_ptr.* = range_alloc;
                        }
                    }
                    blockparam_out_idx += 1;
                }
                blk = blk.next();
            }

            // Scan blocks whose entries are covered by this range.
            blk = env.ctx.cfginfo.insn_block.items[range.start.inst().index()];
            if (env.ctx.cfginfo.block_entry.items[blk.index()].lt(range.start)) {
                blk = blk.next();
            }
            let idx = prev.prev_ins_idx;
            while (blk.isValid() and blk.index() < num_blocks) {
                if (env.ctx.cfginfo.block_entry.items[blk.index()].ge(range.end)) {
                    break;
                }

                while (idx < env.ctx.blockparam_ins.items.len) {
                    const bpi = env.ctx.blockparam_ins.items[idx];
                    if (bpi.to_vreg.raw > vreg_idx.raw or
                        (bpi.to_vreg.raw == vreg_idx.raw and bpi.to_block.raw > blk.raw))
                    {
                        break;
                    }
                    if (bpi.to_vreg.eql(vreg_idx) and bpi.to_block.eql(blk)) {
                        try block_param_dests.append(alloc, BlockparamDest {
                            src_block: bpi.from_block,
                            dst_block: bpi.to_block,
                            dst_vreg: bpi.to_vreg,
                            alloc: range_alloc,
                        });
                    }
                    idx += 1;
                }
                prev.buffered_ins_idx = idx;

                if (isLiveIn(env, blk, vreg_idx)) {
                    for (pred of env.func.blockPreds(blk)) {
                        if (range.containsPoint(env.ctx.cfginfo.block_exit.items[pred.index()])) {
                            continue;
                        }
                        try inter_block_dests.append(alloc, InterBlockDest {
                            src: pred,
                            dst: blk,
                            alloc: range_alloc,
                        });
                    }
                }
                blk = blk.next();
            }

            // Apply allocations to all uses/defs in this range.
            for (u of env.ctx.ranges.items[entry.index.index()].uses.items) {
                const inst = u.pos.inst();
                env.setAlloc(inst, @as(usize, u.slot), range_alloc);
                switch (u.operand.constraint()) {
                    .Reuse => {
                        try reuse_input_insts.append(alloc, inst);
                    },
                    else => {},
                }
            }

            // Emit debug value locations overlapping this range.
            if (debug_labels.len > 0) {
                let lo: usize = 0;
                let hi: usize = debug_labels.len;
                while (lo < hi) {
                    const mid = lo + (hi - lo) / 2;
                    if (debug_labels[mid].vreg.vreg() < vi) {
                        lo = mid + 1;
                    } else {
                        hi = mid;
                    }
                }
                let di = lo;
                while (di < debug_labels.len) : (di += 1) {
                    const lbl = debug_labels[di];
                    if (lbl.vreg.vreg() != vi) {
                        break;
                    }
                    const lstart = ProgPoint.before(lbl.start);
                    const lend = ProgPoint.before(lbl.end);
                    const lr = CodeRange { start: lstart, end: lend };
                    if (!range.overlaps(lr)) {
                        continue;
                    }
                    const s = if (lstart.gt(range.start)) lstart else range.start;
                    const e = if (lend.lt(range.end)) lend else range.end;
                    try env.ctx.output.debug_locations.append(alloc, DebugLocation {
                        label: lbl.label,
                        start: s,
                        end: e,
                        alloc: range_alloc,
                    });
                }
            }
        }

        if (inter_block_dests.items.len > 0) {
            env.ctx.output.stats.halfmoves_count += inter_block_dests.items.len * 2;
            std.mem.sort(InterBlockDest, inter_block_dests.items, VOID_UNIT, interBlockDestLessThan);
            const vr = env.vreg(vreg_idx);
            for (dest of inter_block_dests.items) {
                if (src_alloc := inter_block_sources.get(dest.src.raw)) {
                    const loc = chooseMoveLocation(env, dest.src, dest.dst);
                    try inserted_moves.push(alloc, loc.pos, loc.prio, src_alloc, dest.alloc, vr);
                }
            }
            inter_block_dests.clearRetainingCapacity();
        }

        blockparam_in_idx = prev.prev_ins_idx;
    }

    // Emit blockparam moves.
    if (block_param_dests.items.len > 0) {
        env.ctx.output.stats.halfmoves_count += block_param_sources.count() + block_param_dests.items.len;
        for (dest of block_param_dests.items) {
            if (src_alloc := block_param_sources.get(dest.sourceKey())) {
                const loc = chooseMoveLocation(env, dest.src_block, dest.dst_block);
                try inserted_moves.push(alloc, loc.pos, loc.prio, src_alloc, dest.alloc, env.vreg(dest.dst_vreg));
            }
        }
    }

    // Handle multi-fixed-reg fixup copies.
    for (fixup of env.ctx.multi_fixed_reg_fixups.items) {
        const src_alloc = env.getAlloc(fixup.pos.inst(), @as(usize, fixup.from_slot));
        const dst_alloc = Allocation.reg(PReg.fromIndex(fixup.to_preg.index()));
        const prio = if (fixup.level == FixedRegFixupLevel.Initial)
            InsertMovePrio.MultiFixedRegInitial
        else
            InsertMovePrio.MultiFixedRegSecondary;
        try inserted_moves.push(alloc, fixup.pos, prio, src_alloc, dst_alloc, env.vreg(fixup.vreg));
        env.setAlloc(fixup.pos.inst(), @as(usize, fixup.to_slot), dst_alloc);
    }
    env.ctx.multi_fixed_reg_fixups.clearRetainingCapacity();

    // Handle reused-input outputs: insert copy before instruction if input_alloc != output_alloc.
    for (inst of reuse_input_insts.items) {
        const ops = env.func.instOperands(inst);
        let out_idx: usize = 0;
        while (out_idx < ops.len) : (out_idx += 1) {
            const op = ops[out_idx];
            switch (op.constraint()) {
                .Reuse => |in_idx| {
                    const input_alloc = env.getAlloc(inst, in_idx);
                    const output_alloc = env.getAlloc(inst, out_idx);
                    if (!input_alloc.eql(output_alloc)) {
                        try inserted_moves.push(
                            alloc,
                            ProgPoint.before(inst),
                            InsertMovePrio.ReusedInput,
                            input_alloc,
                            output_alloc,
                            ops[in_idx].vreg(),
                        );
                        env.setAlloc(inst, in_idx, output_alloc);
                    }
                },
                else => {},
            }
        }
    }

    std.mem.sort(DebugLocation, env.ctx.output.debug_locations.items, VOID_UNIT, debugLocLessThan);
    return inserted_moves;
}

struct IonScratchCtx {
    env: *const IonEnv,
    dedicated_scratch: PReg?,
    scratch_iter: RegTraversalIter,
    key: LiveRangeKey,
    moves: []const InsertedMove,
    stackslot_idx: usize,
}

fn ionFindFreeReg(raw: *anyopaque): Allocation? {
    let ctx: *IonScratchCtx = unsafe { @ptrCast(@alignCast(raw)) };
    if (reg := ctx.dedicated_scratch) {
        ctx.dedicated_scratch = null;
        return Allocation.reg(reg);
    }
    while (preg := ctx.scratch_iter.next()) {
        if (!ctx.env.ctx.pregs.items[preg.index()].allocations.containsOverlap(ctx.key)) {
            const a = Allocation.reg(preg);
            let used_in_moves = false;
            for (m of ctx.moves) {
                if (m.from_alloc.eql(a) or m.to_alloc.eql(a)) {
                    used_in_moves = true;
                    break;
                }
            }
            if (!used_in_moves) {
                return a;
            }
        }
    }
    return null;
}

fn ionGetStackSlot(raw: *anyopaque): Allocation {
    let ctx: *IonScratchCtx = unsafe { @ptrCast(@alignCast(raw)) };
    const idx = ctx.stackslot_idx;
    ctx.stackslot_idx += 1;
    return Allocation.stack(SpillSlot.new(SpillSlot.MAX - idx));
}

fn ionIsStackAlloc(raw: *anyopaque, a: Allocation): bool {
    const ctx: *const IonScratchCtx = unsafe { @ptrCast(@alignCast(raw)) };
    if (preg := a.asReg()) {
        return ctx.env.ctx.pregs.items[preg.index()].is_stack;
    }
    return a.isStack();
}

fn redundantMoveProcessSideEffects(
    env: *const IonEnv,
    rm: *RedundantMoveEliminator,
    start_pp: ProgPoint,
    end_pp: ProgPoint,
) {
    if (!env.ctx.cfginfo.insn_block.items[start_pp.inst().index()].eql(
        env.ctx.cfginfo.insn_block.items[end_pp.inst().index()],
    )) {
        rm.clear();
        return;
    }

    const start_inst = if (start_pp.pos() == InstPosition.Before) start_pp.inst() else start_pp.inst().next();
    const end_inst = if (end_pp.pos() == InstPosition.Before) end_pp.inst() else end_pp.inst().next();

    let ii = start_inst.index();
    while (ii < end_inst.index()) : (ii += 1) {
        const inst = Inst.new(ii);
        const ops = env.func.instOperands(inst);
        let oi: usize = 0;
        while (oi < ops.len) : (oi += 1) {
            if (ops[oi].kind() == OperandKind.Def) {
                rm.clearAlloc(env.getAlloc(inst, oi));
            }
        }
        let clob_it = env.func.instClobbers(inst).iter();
        while (reg := clob_it.next()) {
            rm.clearAlloc(Allocation.reg(reg));
        }
        for (maybe_sc of env.env.scratch_by_class) {
            if (reg := maybe_sc) {
                rm.clearAlloc(Allocation.reg(reg));
            }
        }
    }
}

/// Resolve all inserted parallel moves into sequential edits, breaking cycles,
/// lowering stack-to-stack moves, and eliding redundant moves.
pub fn resolveInsertedMoves(env: *IonEnv, inserted_moves: *InsertedMoves): !IonEdits {
    const alloc = env.alloc;
    std.mem.sort(InsertedMove, inserted_moves.moves.items, VOID_UNIT, insertedMoveLessThan);

    let redundant_moves = RedundantMoveEliminator.init();
    defer redundant_moves.deinit(alloc);

    let edits = IonEdits.init();
    errdefer edits.deinit(alloc);

    let last_pos = ProgPoint.before(Inst.new(0));
    let i: usize = 0;

    let class_moves: [3]std.ArrayListUnmanaged(InsertedMove) = [
        std.ArrayListUnmanaged(InsertedMove).empty,
        std.ArrayListUnmanaged(InsertedMove).empty,
        std.ArrayListUnmanaged(InsertedMove).empty,
    ];
    defer class_moves[0].deinit(alloc);
    defer class_moves[1].deinit(alloc);
    defer class_moves[2].deinit(alloc);

    let rewrites = std.AutoHashMapUnmanaged(u32, Allocation).empty;
    defer rewrites.deinit(alloc);

    while (i < inserted_moves.moves.items.len) {
        const group_start = i;
        const pos_prio = inserted_moves.moves.items[i].pos_prio;
        while (i < inserted_moves.moves.items.len and inserted_moves.moves.items[i].pos_prio.eql(pos_prio)) {
            i += 1;
        }
        const group = inserted_moves.moves.items[group_start..i];

        redundantMoveProcessSideEffects(env, &redundant_moves, last_pos, pos_prio.pos);
        last_pos = pos_prio.pos;

        class_moves[0].clearRetainingCapacity();
        class_moves[1].clearRetainingCapacity();
        class_moves[2].clearRetainingCapacity();

        for (m of group) {
            try class_moves[m.to_vreg.regClass().index()].append(alloc, m);
        }

        let rc_idx: usize = 0;
        while (rc_idx < 3) : (rc_idx += 1) {
            if (class_moves[rc_idx].items.len == 0) {
                continue;
            }
            const rc = RegClass.fromIndex(rc_idx);
            let pm = ParallelMoves.init();
            defer pm.deinit(alloc);

            for (m of class_moves[rc_idx].items) {
                try pm.add(alloc, m.from_alloc, m.to_alloc, m.to_vreg.bits);
            }

            let resolved_ws = try pm.resolve(alloc);
            defer resolved_ws.deinit(alloc);

            let scratch_ctx = IonScratchCtx {
                env: env,
                dedicated_scratch: env.env.scratch_by_class[rc_idx],
                scratch_iter: RegTraversalIter.init(env.env, rc, null, null, 0, null),
                key: LiveRangeKey.fromRange(CodeRange.singleton(pos_prio.pos)),
                moves: class_moves[rc_idx].items,
                stackslot_idx: 0,
            };

            let resolver = MoveAndScratchResolver.init(ScratchResolverCallbacks {
                ctx: unsafe { @ptrCast(&scratch_ctx) },
                find_free_reg: ionFindFreeReg,
                get_stackslot: ionGetStackSlot,
                is_stack_alloc: ionIsStackAlloc,
                borrowed_scratch_reg: env.ctx.preferred_victim_by_class[rc_idx],
            });

            let resolved = try resolver.compute(alloc, &resolved_ws);
            defer resolved.deinit(alloc);

            rewrites.clearRetainingCapacity();
            let si: usize = 0;
            while (si < scratch_ctx.stackslot_idx) : (si += 1) {
                if (si >= env.ctx.extra_spillslots_by_class[rc_idx].items.len) {
                    const slot = allocateSpillslot(env, @intCast(env.func.spillslotSize(rc)));
                    try env.ctx.extra_spillslots_by_class[rc_idx].append(alloc, slot);
                }
                const placeholder = Allocation.stack(SpillSlot.new(SpillSlot.MAX - si));
                try rewrites.put(alloc, placeholder.rawBits(), env.ctx.extra_spillslots_by_class[rc_idx].items[si]);
            }

            for (m of resolved.items) {
                const src = rewrites.get(m.src.rawBits()) orelse m.src;
                const dst = rewrites.get(m.dst.rawBits()) orelse m.dst;
                const to_vr: VReg? = if (m.data != 0) VReg.fromBits(m.data) else null;
                const action = try redundant_moves.processMove(alloc, src, dst, to_vr);
                if (!action.elide) {
                    try edits.add(alloc, pos_prio, src, dst);
                }
            }
        }
    }

    edits.sort();
    env.ctx.output.stats.edits_count = edits.len();
    return edits;
}
