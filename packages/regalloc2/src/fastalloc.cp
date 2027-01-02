// Single-pass backwards Fastalloc register allocator.
// Ported from `crates.io/regalloc2@0.15.4/src/fastalloc/mod.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { Block, Inst } from "./entity_index.cp";
import {
    Allocation,
    AllocationKind,
    DebugLocation,
    Edit,
    Function,
    InstPosition,
    IonStats,
    MachineEnv,
    Operand,
    OperandConstraint,
    OperandConstraintTag,
    OperandKind,
    OperandPos,
    Output,
    PReg,
    PRegSet,
    ProgPoint,
    ProgPointEdit,
    RegAllocError,
    RegAllocResult,
    RegClass,
    SpillSlot,
    VOID_UNIT,
    VReg,
} from "./types.cp";
import { CFGInfo, CFGInfoCtx } from "./cfg.cp";
import { validateSsa } from "./ssa.cp";
import { MoveAndScratchResolver, MoveElem, ParallelMoves, ScratchResolverCallbacks } from "./moves.cp";
import { ExclusiveOperandPos, Lrus, VRegSet } from "./fastalloc_lru.cp";

const NO_REUSE_OP: usize = std.math.maxInt(usize);

/// Named result struct returned by `allocRegForOperand` and `allocOperand`.
pub struct AllocOpResult {
    pub alloc: Allocation = Allocation.none(),
    pub err: RegAllocError = RegAllocError.ok(),
}

/// Flat per-instruction operand allocation table for Fastalloc.
struct FastAllocs {
    allocs: ManagedVec<Allocation> = ManagedVec<Allocation>.init(std.heap.page_allocator),
    inst_alloc_offsets: ManagedVec<u32> = ManagedVec<u32>.init(std.heap.page_allocator),
    max_operand_len: usize = 0,

    pub static fn init(alloc: std.mem.Allocator, func: Function): !FastAllocs {
        let out = FastAllocs {
            allocs: ManagedVec<Allocation>.init(alloc),
            inst_alloc_offsets: ManagedVec<u32>.init(alloc),
        };
        const n_insts = func.numInsts();
        try out.inst_alloc_offsets.reserve(n_insts);
        let max_len: usize = 0;
        let total_ops: usize = 0;
        let i: usize = 0;
        while (i < n_insts) : (i += 1) {
            const ops_len = func.instOperands(Inst.new(i)).len;
            if (ops_len > max_len) {
                max_len = ops_len;
            }
            out.inst_alloc_offsets.appendAssumeCapacity(@intCast(total_ops));
            total_ops += ops_len;
        }
        try out.allocs.reserve(total_ops);
        out.allocs.len = total_ops;
        out.allocs.items = out.allocs.buf[0..total_ops];
        @memset(out.allocs.items, Allocation.none());
        out.max_operand_len = max_len;
        return out;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.allocs.deinit();
        _.inst_alloc_offsets.deinit();
    }

    pub fn get(inst_idx: usize, op_idx: usize): Allocation {
        const off: usize = @as(usize, _.inst_alloc_offsets.items[inst_idx]);
        return _.allocs.items[off + op_idx];
    }

    pub fn set(*_, inst_idx: usize, op_idx: usize, val: Allocation) {
        const off: usize = @as(usize, _.inst_alloc_offsets.items[inst_idx]);
        _.allocs.items[off + op_idx] = val;
    }
}

/// Stack spillslot bump allocator respecting class alignment and naming conventions.
struct FastStack {
    num_spillslots: u32 = 0,
    func: Function,

    pub static fn init(func: Function): FastStack {
        return FastStack { num_spillslots: 0, func: func };
    }

    pub fn allocStack(*_, rc: RegClass): SpillSlot {
        const size: u32 = @intCast(_.func.spillslotSize(rc));
        std.debug.assert(std.math.isPowerOfTwo(size));
        let offset = (_.num_spillslots + size - 1) & ~(size - 1);
        const slot = if (_.func.multiSpillslotNamedByLastSlot())
            offset + size - 1
        else
            offset;
        offset += size;
        _.num_spillslots = offset;
        return SpillSlot.new(@as(usize, slot));
    }
}

struct LiveRangeRecord {
    start: ProgPoint = ProgPoint.invalid(),
    end: ProgPoint = ProgPoint.invalid(),
    alloc: Allocation = Allocation.none(),
}

/// Callback state used when lowering parallel branch moves with `MoveAndScratchResolver`.
struct BranchScratchCtx {
    rc: RegClass,
    scratch_regs: *[3]PReg?,
    avail_regs: *PRegSet,
    lrus: *const Lrus,
    stack: *FastStack,
    fixed_stack_slots: PRegSet,
}

fn branchFindFreeReg(raw: *anyopaque): Allocation? {
    let ctx: *BranchScratchCtx = unsafe { @ptrCast(@alignCast(raw)) };
    const idx = ctx.rc.index();
    if (reg := ctx.scratch_regs.*[idx]) {
        ctx.scratch_regs.*[idx] = null;
        return Allocation.reg(reg);
    }
    if (preg := ctx.lrus.items[idx].last(ctx.avail_regs.*)) {
        ctx.avail_regs.remove(preg);
        return Allocation.reg(preg);
    }
    return null;
}

fn branchGetStackSlot(raw: *anyopaque): Allocation {
    let ctx: *BranchScratchCtx = unsafe { @ptrCast(@alignCast(raw)) };
    return Allocation.stack(ctx.stack.allocStack(ctx.rc));
}

fn branchIsStackAlloc(raw: *anyopaque, a: Allocation): bool {
    const ctx: *const BranchScratchCtx = unsafe { @ptrCast(@alignCast(raw)) };
    if (a.isStack()) {
        return true;
    }
    if (preg := a.asReg()) {
        return ctx.fixed_stack_slots.contains(preg);
    }
    return false;
}

fn debugLocLessThan(_ctx: void, a: DebugLocation, b: DebugLocation): bool {
    * = _ctx;
    return a.label < b.label;
}

/// Mutable state for the single-pass backwards Fastalloc allocator.
pub struct FastEnv {
    alloc: std.mem.Allocator,
    func: Function,
    live_vregs: VRegSet,
    reused_input_to_reuse_op: ManagedVec<usize> = ManagedVec<usize>.init(std.heap.page_allocator),
    num_any_reg_ops: [3][3]i16 = [
        [0, 0, 0],
        [0, 0, 0],
        [0, 0, 0],
    ],
    init_num_available_pregs: [3]i16 = [0, 0, 0],
    num_available_pregs: [3][3]i16 = [
        [0, 0, 0],
        [0, 0, 0],
        [0, 0, 0],
    ],
    init_available_pregs: PRegSet = PRegSet.empty(),
    available_pregs: [2]PRegSet = [PRegSet.empty(), PRegSet.empty()],
    allocatable_regs: PRegSet = PRegSet.empty(),
    preferred_victim: [3]PReg = [PReg.invalid(), PReg.invalid(), PReg.invalid()],
    vreg_to_live_inst_range: ManagedVec<LiveRangeRecord> = ManagedVec<LiveRangeRecord>.init(std.heap.page_allocator),
    fixed_stack_slots: PRegSet = PRegSet.empty(),
    scratch_regs: [3]PReg? = [null, null, null],
    dedicated_scratch_regs: [3]PReg? = [null, null, null],
    vreg_allocs: ManagedVec<Allocation> = ManagedVec<Allocation>.init(std.heap.page_allocator),
    vreg_spillslots: ManagedVec<SpillSlot> = ManagedVec<SpillSlot>.init(std.heap.page_allocator),
    vreg_in_preg: [256]VReg = undefined,
    stack: FastStack,
    lrus: Lrus,
    allocs: FastAllocs,
    edits: ManagedVec<ProgPointEdit> = ManagedVec<ProgPointEdit>.init(std.heap.page_allocator),
    debug_locations: ManagedVec<DebugLocation> = ManagedVec<DebugLocation>.init(std.heap.page_allocator),
    stats: IonStats = IonStats {},

    pub static fn init(alloc: std.mem.Allocator, func: Function, mach_env: *const MachineEnv): !FastEnv {
        let regs: [3]PRegSet = [
            mach_env.preferred_regs_by_class[0],
            mach_env.preferred_regs_by_class[1],
            mach_env.preferred_regs_by_class[2],
        ];
        regs[0].unionFrom(mach_env.non_preferred_regs_by_class[0]);
        regs[1].unionFrom(mach_env.non_preferred_regs_by_class[1]);
        regs[2].unionFrom(mach_env.non_preferred_regs_by_class[2]);

        const allocatable_regs = PRegSet.fromMachineEnv(mach_env);
        const init_num_avail: [3]i16 = [
            @as(i16, @intCast(mach_env.preferred_regs_by_class[0].len() + mach_env.non_preferred_regs_by_class[0].len())),
            @as(i16, @intCast(mach_env.preferred_regs_by_class[1].len() + mach_env.non_preferred_regs_by_class[1].len())),
            @as(i16, @intCast(mach_env.preferred_regs_by_class[2].len() + mach_env.non_preferred_regs_by_class[2].len())),
        ];

        let init_available_pregs = allocatable_regs;
        let fixed_stack_slots = PRegSet.empty();
        for (preg of mach_env.fixed_stack_slots.items) {
            init_available_pregs.add(preg);
            fixed_stack_slots.add(preg);
        }

        let allocs = try FastAllocs.init(alloc, func);
        errdefer allocs.deinit(alloc);

        const num_vregs = func.numVregs();
        let live_vregs = try VRegSet.withCapacity(alloc, num_vregs);
        errdefer live_vregs.deinit(alloc);

        let env = FastEnv {
            alloc: alloc,
            func: func,
            live_vregs: live_vregs,
            reused_input_to_reuse_op: ManagedVec<usize>.init(alloc),
            init_num_available_pregs: init_num_avail,
            num_available_pregs: [init_num_avail, init_num_avail, init_num_avail],
            init_available_pregs: init_available_pregs,
            available_pregs: [init_available_pregs, init_available_pregs],
            allocatable_regs: allocatable_regs,
            preferred_victim: [
                regs[0].maxPreg() orelse PReg.invalid(),
                regs[1].maxPreg() orelse PReg.invalid(),
                regs[2].maxPreg() orelse PReg.invalid(),
            ],
            vreg_to_live_inst_range: ManagedVec<LiveRangeRecord>.init(alloc),
            fixed_stack_slots: fixed_stack_slots,
            scratch_regs: mach_env.scratch_by_class,
            dedicated_scratch_regs: mach_env.scratch_by_class,
            vreg_allocs: ManagedVec<Allocation>.init(alloc),
            vreg_spillslots: ManagedVec<SpillSlot>.init(alloc),
            stack: FastStack.init(func),
            lrus: Lrus.init(regs[0], regs[1], regs[2]),
            allocs: allocs,
            edits: ManagedVec<ProgPointEdit>.init(alloc),
            debug_locations: ManagedVec<DebugLocation>.init(alloc),
        };

        let p: usize = 0;
        while (p < PReg.NUM_INDEX) : (p += 1) {
            env.vreg_in_preg[p] = VReg.invalid();
        }

        try env.reused_input_to_reuse_op.reserve(env.allocs.max_operand_len);
        env.reused_input_to_reuse_op.len = env.allocs.max_operand_len;
        env.reused_input_to_reuse_op.items = env.reused_input_to_reuse_op.buf[0..env.allocs.max_operand_len];
        @memset(env.reused_input_to_reuse_op.items, NO_REUSE_OP);

        try env.vreg_to_live_inst_range.reserve(num_vregs);
        env.vreg_to_live_inst_range.len = num_vregs;
        env.vreg_to_live_inst_range.items = env.vreg_to_live_inst_range.buf[0..num_vregs];
        @memset(env.vreg_to_live_inst_range.items, LiveRangeRecord {});

        try env.vreg_allocs.reserve(num_vregs);
        env.vreg_allocs.len = num_vregs;
        env.vreg_allocs.items = env.vreg_allocs.buf[0..num_vregs];
        @memset(env.vreg_allocs.items, Allocation.none());

        try env.vreg_spillslots.reserve(num_vregs);
        env.vreg_spillslots.len = num_vregs;
        env.vreg_spillslots.items = env.vreg_spillslots.buf[0..num_vregs];
        @memset(env.vreg_spillslots.items, SpillSlot.invalid());

        try env.edits.reserve(func.numInsts());
        return env;
    }

    pub fn deinit(*_) {
        _.live_vregs.deinit(_.alloc);
        _.reused_input_to_reuse_op.deinit();
        _.vreg_to_live_inst_range.deinit();
        _.vreg_allocs.deinit();
        _.vreg_spillslots.deinit();
        _.allocs.deinit(_.alloc);
        _.edits.deinit();
        _.debug_locations.deinit();
    }

    fn isStack(a: Allocation): bool {
        if (a.isStack()) {
            return true;
        }
        if (preg := a.asReg()) {
            return _.fixed_stack_slots.contains(preg);
        }
        return false;
    }

    fn getSpillSlot(*_, vr: VReg): SpillSlot {
        const idx = vr.vreg();
        if (_.vreg_spillslots.items[idx].isInvalid()) {
            _.vreg_spillslots.items[idx] = _.stack.allocStack(vr.regClass());
        }
        return _.vreg_spillslots.items[idx];
    }

    fn resetAvailablePregsAndScratchRegs(*_) {
        _.available_pregs[0] = _.init_available_pregs;
        _.available_pregs[1] = _.init_available_pregs;
        _.scratch_regs = _.dedicated_scratch_regs;
        _.num_available_pregs[0] = _.init_num_available_pregs;
        _.num_available_pregs[1] = _.init_num_available_pregs;
        _.num_available_pregs[2] = _.init_num_available_pregs;
        let r: usize = 0;
        while (r < 3) : (r += 1) {
            _.num_any_reg_ops[r][0] = 0;
            _.num_any_reg_ops[r][1] = 0;
            _.num_any_reg_ops[r][2] = 0;
        }
    }

    fn evictVregInPreg(*_, inst: Inst, preg: PReg, pos: InstPosition): !RegAllocError {
        const evicted = _.vreg_in_preg[preg.index()];
        std.debug.assert(evicted.isValid());
        const slot = _.getSpillSlot(evicted);
        const slot_alloc = Allocation.stack(slot);
        _.vreg_allocs.items[evicted.vreg()] = slot_alloc;
        return try _.addMove(inst, slot_alloc, Allocation.reg(preg), evicted.regClass(), pos);
    }

    fn allocScratchReg(*_, inst: Inst, rc: RegClass, pos: InstPosition): !RegAllocError {
        const avail = _.available_pregs[1].bitAnd(_.available_pregs[0]);
        if (preg := _.lrus.items[rc.index()].last(avail)) {
            if (_.vreg_in_preg[preg.index()].isValid()) {
                const err = try _.evictVregInPreg(inst, preg, pos);
                if (!err.isOk()) {
                    return err;
                }
                _.vreg_in_preg[preg.index()] = VReg.invalid();
            }
            _.scratch_regs[rc.index()] = preg;
            _.available_pregs[0].remove(preg);
            _.available_pregs[1].remove(preg);
            return RegAllocError.ok();
        }
        return RegAllocError.tooManyLiveRegs();
    }

    fn addMove(
        *_,
        inst: Inst,
        src: Allocation,
        dst: Allocation,
        rc: RegClass,
        pos: InstPosition,
    ): !RegAllocError {
        if (_.isStack(src) and _.isStack(dst)) {
            if (_.scratch_regs[rc.index()] == null) {
                const err = try _.allocScratchReg(inst, rc, pos);
                if (!err.isOk()) {
                    return err;
                }
                const cidx = rc.index();
                let ep: usize = 0;
                while (ep < 3) : (ep += 1) {
                    if (_.num_available_pregs[ep][cidx] > 0) {
                        _.num_available_pregs[ep][cidx] -= 1;
                    }
                }
            }
            const scratch_reg = _.scratch_regs[rc.index()].?;
            const scratch_alloc = Allocation.reg(scratch_reg);
            // Remember: edits are pushed in reverse order and reversed at the end of `run()`.
            try _.edits.push(ProgPointEdit {
                pos: ProgPoint.new(inst, pos),
                edit: Edit.move(scratch_alloc, dst),
            });
            try _.edits.push(ProgPointEdit {
                pos: ProgPoint.new(inst, pos),
                edit: Edit.move(src, scratch_alloc),
            });
        } else {
            try _.edits.push(ProgPointEdit {
                pos: ProgPoint.new(inst, pos),
                edit: Edit.move(src, dst),
            });
        }
        return RegAllocError.ok();
    }

    fn moveIfDefPredBranch(*_, block: Block, pred: Block, vr: VReg, slot: SpillSlot): !RegAllocError {
        const pred_last = _.func.blockInsns(pred).last();
        let move_src: Allocation? = null;
        for (op of _.func.instOperands(pred_last)) {
            if (op.kind() == OperandKind.Def and op.vreg().eql(vr)) {
                switch (op.constraint()) {
                    .FixedReg => |preg| {
                        move_src = Allocation.reg(preg);
                        break;
                    },
                    .Stack, .Any => {
                        move_src = null;
                        break;
                    },
                    else => {
                        move_src = null;
                        break;
                    },
                }
            }
        }
        if (src := move_src) {
            const dst = Allocation.stack(slot);
            return try _.addMove(_.func.blockInsns(block).first(), src, dst, vr.regClass(), InstPosition.Before);
        }
        return RegAllocError.ok();
    }

    fn reserveRegForOperand(*_, op: Operand, op_idx: usize, preg: PReg): RegAllocError {
        const early_avail = _.available_pregs[0];
        const late_avail = _.available_pregs[1];
        const is_nonalloc = op.asFixedNonallocatable() != null;

        if (op.pos() == OperandPos.Early and op.kind() == OperandKind.Use) {
            if (!is_nonalloc and !early_avail.contains(preg)) {
                return RegAllocError.tooManyLiveRegs();
            }
            _.available_pregs[0].remove(preg);
            if (_.reused_input_to_reuse_op.items[op_idx] != NO_REUSE_OP) {
                if (!is_nonalloc and !late_avail.contains(preg)) {
                    return RegAllocError.tooManyLiveRegs();
                }
                _.available_pregs[1].remove(preg);
            }
        } else if (op.pos() == OperandPos.Late and op.kind() == OperandKind.Def) {
            if (!is_nonalloc and !late_avail.contains(preg)) {
                return RegAllocError.tooManyLiveRegs();
            }
            _.available_pregs[1].remove(preg);
        } else {
            if (!is_nonalloc and (!early_avail.contains(preg) or !late_avail.contains(preg))) {
                return RegAllocError.tooManyLiveRegs();
            }
            _.available_pregs[0].remove(preg);
            _.available_pregs[1].remove(preg);
        }
        return RegAllocError.ok();
    }

    fn allocdWithinConstraint(op: Operand, inst: Inst): bool {
        const cur_alloc = _.vreg_allocs.items[op.vreg().vreg()];
        const pos_idx: usize = @intFromEnum(op.pos());
        return switch (op.constraint()) {
            .Any => blk: {
                if (preg := cur_alloc.asReg()) {
                    const ep = ExclusiveOperandPos.fromOperand(op).index();
                    const ci = op.regClass().index();
                    if (!_.isStack(cur_alloc) and _.num_available_pregs[ep][ci] < _.num_any_reg_ops[ep][ci]) {
                        break :blk false;
                    }
                    if (!_.available_pregs[pos_idx].contains(preg)) {
                        break :blk _.vreg_in_preg[preg.index()].eql(op.vreg()) and
                            (op.pos() != OperandPos.Late or !_.func.instClobbers(inst).contains(preg));
                    }
                    break :blk true;
                }
                break :blk !cur_alloc.isNone();
            },
            .Reg => blk: {
                if (_.isStack(cur_alloc)) {
                    break :blk false;
                }
                if (preg := cur_alloc.asReg()) {
                    if (!_.available_pregs[pos_idx].contains(preg)) {
                        break :blk _.vreg_in_preg[preg.index()].eql(op.vreg()) and
                            (op.pos() != OperandPos.Late or !_.func.instClobbers(inst).contains(preg));
                    }
                    break :blk true;
                }
                break :blk false;
            },
            .FixedReg => |preg| blk: {
                if (ap := cur_alloc.asReg()) {
                    break :blk ap.eql(preg);
                }
                break :blk false;
            },
            .Stack => _.isStack(cur_alloc),
            .Limit => |max_reg| blk: {
                if (_.isStack(cur_alloc)) {
                    break :blk false;
                }
                if (preg := cur_alloc.asReg()) {
                    if (preg.hwEnc() >= max_reg) {
                        break :blk false;
                    }
                    if (!_.available_pregs[pos_idx].contains(preg)) {
                        break :blk _.vreg_in_preg[preg.index()].eql(op.vreg()) and
                            (op.pos() != OperandPos.Late or !_.func.instClobbers(inst).contains(preg));
                    }
                    break :blk true;
                }
                break :blk false;
            },
            .Reuse => false,
        };
    }

    fn freeAlloc(*_, vr: VReg) {
        const cur = _.vreg_allocs.items[vr.vreg()];
        if (cur.kind() == AllocationKind.Reg) {
            const preg = cur.asReg().?;
            _.vreg_in_preg[preg.index()] = VReg.invalid();
        }
        _.vreg_allocs.items[vr.vreg()] = Allocation.none();
        _.live_vregs.remove(vr.vreg());
    }

    fn selectSuitableRegInLru(op: Operand): PReg? {
        let draw_from = if ((op.pos() == OperandPos.Late and op.kind() == OperandKind.Use) or
            (op.pos() == OperandPos.Early and op.kind() == OperandKind.Def))
            _.available_pregs[1].bitAnd(_.available_pregs[0])
        else
            _.available_pregs[@intFromEnum(op.pos())];

        switch (op.constraint()) {
            .Limit => |max_reg| {
                if (max_reg <= PReg.MAX) {
                    let mask = PRegSet.empty();
                    let h: usize = 0;
                    while (h < max_reg) : (h += 1) {
                        mask.add(PReg.new(h, op.regClass()));
                    }
                    draw_from.intersectFrom(mask);
                }
            },
            else => {},
        }

        if (draw_from.isEmpty(op.regClass())) {
            return null;
        }
        return _.lrus.items[op.regClass().index()].last(draw_from);
    }

    fn allocRegForOperand(*_, inst: Inst, op: Operand): !AllocOpResult {
        const maybe_preg = _.selectSuitableRegInLru(op);
        if (maybe_preg == null) {
            return AllocOpResult { alloc: Allocation.none(), err: RegAllocError.tooManyLiveRegs() };
        }
        const preg = maybe_preg.?;
        if (_.vreg_in_preg[preg.index()].isValid()) {
            const err = try _.evictVregInPreg(inst, preg, InstPosition.After);
            if (!err.isOk()) {
                return AllocOpResult { alloc: Allocation.none(), err: err };
            }
            _.vreg_in_preg[preg.index()] = VReg.invalid();
        }
        _.lrus.getMut(op.regClass()).poke(preg);
        _.available_pregs[@intFromEnum(op.pos())].remove(preg);
        if (op.pos() == OperandPos.Late and op.kind() == OperandKind.Use) {
            _.available_pregs[0].remove(preg);
        } else if (op.pos() == OperandPos.Early and op.kind() == OperandKind.Def) {
            _.available_pregs[1].remove(preg);
        } else if (op.pos() == OperandPos.Late and op.kind() == OperandKind.Def and
            std.meta.activeTag(op.constraint()) == OperandConstraintTag.Reuse)
        {
            _.available_pregs[0].remove(preg);
        }
        return AllocOpResult { alloc: Allocation.reg(preg), err: RegAllocError.ok() };
    }

    fn allocOperand(*_, inst: Inst, op: Operand, op_idx: usize): !AllocOpResult {
        const ep = ExclusiveOperandPos.fromOperand(op).index();
        const ci = op.regClass().index();
        let new_alloc = Allocation.none();

        switch (op.constraint()) {
            .Any => {
                if ((op.kind() == OperandKind.Def and _.vreg_allocs.items[op.vreg().vreg()].isNone()) or
                    _.num_any_reg_ops[ep][ci] >= _.num_available_pregs[ep][ci])
                {
                    new_alloc = Allocation.stack(_.getSpillSlot(op.vreg()));
                } else {
                    const res = try _.allocRegForOperand(inst, op);
                    if (res.err.isOk()) {
                        new_alloc = res.alloc;
                    } else if (res.err.kind == .TooManyLiveRegs) {
                        new_alloc = Allocation.stack(_.getSpillSlot(op.vreg()));
                    } else {
                        return res;
                    }
                }
            },
            .Reg, .Limit => {
                const res = try _.allocRegForOperand(inst, op);
                if (!res.err.isOk()) {
                    return res;
                }
                new_alloc = res.alloc;
                if (std.meta.activeTag(op.constraint()) == OperandConstraintTag.Reg) {
                    _.num_any_reg_ops[ep][ci] -= 1;
                }
            },
            .FixedReg => |preg| {
                new_alloc = Allocation.reg(preg);
            },
            .Stack => {
                new_alloc = Allocation.stack(_.getSpillSlot(op.vreg()));
            },
            .Reuse => unreachable,
        }

        _.allocs.set(inst.index(), op_idx, new_alloc);
        return AllocOpResult { alloc: new_alloc, err: RegAllocError.ok() };
    }

    fn processOperandAllocation(*_, inst: Inst, op: Operand, op_idx: usize): !RegAllocError {
        if (preg := op.asFixedNonallocatable()) {
            _.allocs.set(inst.index(), op_idx, Allocation.reg(preg));
            return RegAllocError.ok();
        }
        if (!_.allocdWithinConstraint(op, inst)) {
            const curr_alloc = _.vreg_allocs.items[op.vreg().vreg()];
            const res = try _.allocOperand(inst, op, op_idx);
            if (!res.err.isOk()) {
                return res.err;
            }
            const new_alloc = res.alloc;
            if (curr_alloc.isNone()) {
                _.live_vregs.insert(op.vreg());
                _.vreg_to_live_inst_range.items[op.vreg().vreg()].end =
                    if ((op.pos() == OperandPos.Late and op.kind() == OperandKind.Use) or
                    op.kind() == OperandKind.Def)
                        ProgPoint.before(Inst.new(inst.index() + 1))
                    else
                        ProgPoint.after(inst);
                _.vreg_to_live_inst_range.items[op.vreg().vreg()].alloc = new_alloc;
                _.vreg_allocs.items[op.vreg().vreg()] = new_alloc;
                if (preg := new_alloc.asReg()) {
                    _.vreg_in_preg[preg.index()] = op.vreg();
                }
            } else {
                if (op.kind() == OperandKind.Def) {
                    const err = try _.addMove(inst, new_alloc, curr_alloc, op.regClass(), InstPosition.After);
                    if (!err.isOk()) {
                        return err;
                    }
                }
                if (preg := new_alloc.asReg()) {
                    _.vreg_in_preg[preg.index()] = VReg.invalid();
                }
            }
        } else {
            const existing = _.vreg_allocs.items[op.vreg().vreg()];
            _.allocs.set(inst.index(), op_idx, existing);
            if (std.meta.activeTag(op.constraint()) == OperandConstraintTag.Reg) {
                const ep = ExclusiveOperandPos.fromOperand(op).index();
                _.num_any_reg_ops[ep][op.regClass().index()] -= 1;
            }
            if (preg := existing.asReg()) {
                if (_.allocatable_regs.contains(preg)) {
                    _.lrus.getMut(preg.regClass()).poke(preg);
                }
                _.available_pregs[@intFromEnum(op.pos())].remove(preg);
                if (op.pos() == OperandPos.Late and op.kind() == OperandKind.Use) {
                    _.available_pregs[0].remove(preg);
                } else if (op.pos() == OperandPos.Early and op.kind() == OperandKind.Def) {
                    _.available_pregs[1].remove(preg);
                }
            }
        }
        return RegAllocError.ok();
    }

    fn removeClobbersFromAvailablePregs(*_, clobbers: PRegSet) {
        _.available_pregs[1].intersectFrom(clobbers.invert());
    }

    fn processBranch(*_, block: Block, inst: Inst): !RegAllocError {
        let pm: [3]ParallelMoves = [
            ParallelMoves.init(),
            ParallelMoves.init(),
            ParallelMoves.init(),
        ];
        defer pm[0].deinit(_.alloc);
        defer pm[1].deinit(_.alloc);
        defer pm[2].deinit(_.alloc);

        const inst_ops = _.func.instOperands(inst);
        const succs = _.func.blockSuccs(block);
        let succ_idx: usize = 0;
        while (succ_idx < succs.len) : (succ_idx += 1) {
            const succ = succs[succ_idx];
            const succ_params = _.func.blockParams(succ);
            const branch_args = _.func.branchBlockparams(block, inst, succ_idx);
            let pos: usize = 0;
            while (pos < branch_args.len) : (pos += 1) {
                const vr = branch_args[pos];
                let def_on_branch = false;
                for (op of inst_ops) {
                    if (op.vreg().eql(vr) and op.kind() == OperandKind.Def) {
                        def_on_branch = true;
                        break;
                    }
                }
                if (def_on_branch) {
                    continue;
                }
                const succ_param = succ_params[pos];
                const dst_slot = _.getSpillSlot(succ_param);
                const src_slot = _.getSpillSlot(vr);
                const vreg_spill = Allocation.stack(src_slot);
                const curr_alloc = _.vreg_allocs.items[vr.vreg()];
                if (curr_alloc.isNone()) {
                    _.live_vregs.insert(vr);
                    _.vreg_to_live_inst_range.items[vr.vreg()].end = ProgPoint.before(inst);
                } else if (!curr_alloc.eql(vreg_spill)) {
                    const err = try _.addMove(inst, vreg_spill, curr_alloc, vr.regClass(), InstPosition.Before);
                    if (!err.isOk()) {
                        return err;
                    }
                }
                _.vreg_allocs.items[vr.vreg()] = vreg_spill;
                try pm[vr.regClass().index()].add(_.alloc, vreg_spill, Allocation.stack(dst_slot), vr.bits);
            }
        }

        let scratch_regs = _.scratch_regs;
        let avail_regs = _.available_pregs[0].bitAnd(_.available_pregs[1]);

        let rc_idx: usize = 0;
        while (rc_idx < 3) : (rc_idx += 1) {
            if (pm[rc_idx].isEmpty()) {
                continue;
            }
            const rc = RegClass.fromIndex(rc_idx);
            let resolved = try pm[rc_idx].resolve(_.alloc);
            defer resolved.deinit(_.alloc);

            let cb_ctx = BranchScratchCtx {
                rc: rc,
                scratch_regs: &scratch_regs,
                avail_regs: &avail_regs,
                lrus: &_.lrus,
                stack: &_.stack,
                fixed_stack_slots: _.fixed_stack_slots,
            };
            let resolver = MoveAndScratchResolver.init(ScratchResolverCallbacks {
                ctx: unsafe { @ptrCast(&cb_ctx) },
                find_free_reg: branchFindFreeReg,
                get_stackslot: branchGetStackSlot,
                is_stack_alloc: branchIsStackAlloc,
                borrowed_scratch_reg: _.preferred_victim[rc_idx],
            });
            let moves = try resolver.compute(_.alloc, &resolved);

            let mi: usize = moves.items.len;
            while (mi > 0) {
                mi -= 1;
                const m = moves.items[mi];
                try _.edits.push(ProgPointEdit {
                    pos: ProgPoint.before(inst),
                    edit: Edit.move(m.src, m.dst),
                });
            }
        }

        return RegAllocError.ok();
    }

    fn allocDefOp(
        *_,
        op_idx: usize,
        op: Operand,
        operands: []const Operand,
        block: Block,
        inst: Inst,
    ): !RegAllocError {
        switch (op.constraint()) {
            .Reuse => |reused_idx| {
                const reused_op = operands[reused_idx];
                const new_reuse_op = Operand.new(
                    op.vreg(),
                    reused_op.constraint(),
                    OperandKind.Def,
                    OperandPos.Early,
                );
                const err = try _.processOperandAllocation(inst, new_reuse_op, op_idx);
                if (!err.isOk()) {
                    return err;
                }
            },
            else => {
                if (_.func.isBranch(inst)) {
                    let param_spillslot: SpillSlot? = null;
                    const succs = _.func.blockSuccs(block);
                    let si: usize = 0;
                    outer: while (si < succs.len) : (si += 1) {
                        const succ = succs[si];
                        const bargs = _.func.branchBlockparams(block, inst, si);
                        let pi: usize = 0;
                        while (pi < bargs.len) : (pi += 1) {
                            if (op.vreg().eql(bargs[pi])) {
                                const tag = std.meta.activeTag(op.constraint());
                                if (tag == OperandConstraintTag.Any or tag == OperandConstraintTag.Stack) {
                                    const bp = _.func.blockParams(succ)[pi];
                                    param_spillslot = _.getSpillSlot(bp);
                                }
                                break :outer;
                            }
                        }
                    }
                    if (pslot := param_spillslot) {
                        const saved = _.vreg_spillslots.items[op.vreg().vreg()];
                        _.vreg_spillslots.items[op.vreg().vreg()] = pslot;
                        const stack_op = Operand.new(op.vreg(), OperandConstraint { .Stack = VOID_UNIT }, op.kind(), op.pos());
                        const err = try _.processOperandAllocation(inst, stack_op, op_idx);
                        _.vreg_spillslots.items[op.vreg().vreg()] = saved;
                        if (!err.isOk()) {
                            return err;
                        }
                    } else {
                        const err = try _.processOperandAllocation(inst, op, op_idx);
                        if (!err.isOk()) {
                            return err;
                        }
                    }
                } else {
                    const err = try _.processOperandAllocation(inst, op, op_idx);
                    if (!err.isOk()) {
                        return err;
                    }
                }
            },
        }

        const slot = _.vreg_spillslots.items[op.vreg().vreg()];
        if (slot.isValid()) {
            const slot_alloc = Allocation.stack(slot);
            _.vreg_to_live_inst_range.items[op.vreg().vreg()].alloc = slot_alloc;
            const curr_alloc = _.vreg_allocs.items[op.vreg().vreg()];
            if (!curr_alloc.eql(slot_alloc)) {
                const err = try _.addMove(inst, curr_alloc, slot_alloc, op.regClass(), InstPosition.After);
                if (!err.isOk()) {
                    return err;
                }
            }
        }
        _.vreg_to_live_inst_range.items[op.vreg().vreg()].start = ProgPoint.after(inst);
        _.freeAlloc(op.vreg());
        return RegAllocError.ok();
    }

    fn allocUse(*_, op_idx: usize, op: Operand, inst: Inst): !RegAllocError {
        const reuse_op_idx = _.reused_input_to_reuse_op.items[op_idx];
        if (reuse_op_idx != NO_REUSE_OP) {
            const reuse_alloc = _.allocs.get(inst.index(), reuse_op_idx);
            const preg = reuse_alloc.asReg().?;
            const fixed_op = Operand.new(
                op.vreg(),
                OperandConstraint { .FixedReg = preg },
                op.kind(),
                op.pos(),
            );
            return try _.processOperandAllocation(inst, fixed_op, op_idx);
        }
        return try _.processOperandAllocation(inst, op, op_idx);
    }

    fn allocInst(*_, block: Block, inst: Inst): !RegAllocError {
        _.resetAvailablePregsAndScratchRegs();
        const operands = _.func.instOperands(inst);
        const clobbers = _.func.instClobbers(inst);
        let num_fixed_clobbers: u16 = 0;

        let op_idx: usize = 0;
        while (op_idx < operands.len) : (op_idx += 1) {
            const op = operands[op_idx];
            switch (op.constraint()) {
                .Reuse => |reused_idx| {
                    _.reused_input_to_reuse_op.items[reused_idx] = op_idx;
                    if (std.meta.activeTag(operands[reused_idx].constraint()) == OperandConstraintTag.Reg) {
                        const ci = op.regClass().index();
                        _.num_any_reg_ops[ExclusiveOperandPos.Both.index()][ci] += 1;
                        _.num_any_reg_ops[ExclusiveOperandPos.EarlyOnly.index()][ci] -= 1;
                    }
                },
                .Reg => {
                    const ep = ExclusiveOperandPos.fromOperand(op).index();
                    _.num_any_reg_ops[ep][op.regClass().index()] += 1;
                },
                else => {},
            }
        }

        let seen = PRegSet.empty();
        op_idx = 0;
        while (op_idx < operands.len) : (op_idx += 1) {
            const op = operands[op_idx];
            switch (op.constraint()) {
                .FixedReg => |preg| {
                    const err = _.reserveRegForOperand(op, op_idx, preg);
                    if (!err.isOk()) {
                        return err;
                    }
                    if (!seen.contains(preg)) {
                        seen.add(preg);
                        if (_.allocatable_regs.contains(preg)) {
                            _.lrus.getMut(preg.regClass()).poke(preg);
                            const ep = ExclusiveOperandPos.fromOperand(op).index();
                            _.num_available_pregs[ep][op.regClass().index()] -= 1;
                            if (clobbers.contains(preg)) {
                                num_fixed_clobbers += 1;
                            }
                        }
                    }
                },
                else => {},
            }
        }

        _.removeClobbersFromAvailablePregs(clobbers);

        for (op of operands) {
            switch (op.constraint()) {
                .FixedReg => |preg| {
                    if (_.vreg_in_preg[preg.index()].isValid() and !_.vreg_in_preg[preg.index()].eql(op.vreg())) {
                        const err = try _.evictVregInPreg(inst, preg, InstPosition.After);
                        if (!err.isOk()) {
                            return err;
                        }
                        _.vreg_in_preg[preg.index()] = VReg.invalid();
                    }
                },
                else => {},
            }
        }

        let clob_it = clobbers.iter();
        while (preg := clob_it.next()) {
            if (_.vreg_in_preg[preg.index()].isValid()) {
                const err = try _.evictVregInPreg(inst, preg, InstPosition.After);
                if (!err.isOk()) {
                    return err;
                }
                _.vreg_in_preg[preg.index()] = VReg.invalid();
            }
            if (_.allocatable_regs.contains(preg)) {
                if (num_fixed_clobbers == 0) {
                    const ci = preg.regClass().index();
                    if (_.num_available_pregs[ExclusiveOperandPos.LateOnly.index()][ci] > 0) {
                        _.num_available_pregs[ExclusiveOperandPos.LateOnly.index()][ci] -= 1;
                    }
                    if (_.num_available_pregs[ExclusiveOperandPos.Both.index()][ci] > 0) {
                        _.num_available_pregs[ExclusiveOperandPos.Both.index()][ci] -= 1;
                    }
                } else {
                    num_fixed_clobbers -= 1;
                }
            }
        }

        // Process late operands first (backwards pass).
        op_idx = 0;
        while (op_idx < operands.len) : (op_idx += 1) {
            const op = operands[op_idx];
            if (op.pos() == OperandPos.Late) {
                const err = if (op.kind() == OperandKind.Def)
                    try _.allocDefOp(op_idx, op, operands, block, inst)
                else
                    try _.allocUse(op_idx, op, inst);
                if (!err.isOk()) {
                    return err;
                }
            }
        }

        // Process early operands second.
        op_idx = 0;
        while (op_idx < operands.len) : (op_idx += 1) {
            const op = operands[op_idx];
            if (op.pos() == OperandPos.Early) {
                const err = if (op.kind() == OperandKind.Use)
                    try _.allocUse(op_idx, op, inst)
                else
                    try _.allocDefOp(op_idx, op, operands, block, inst);
                if (!err.isOk()) {
                    return err;
                }
            }
        }

        // Emit pre-instruction moves for use operands whose allocation differs from current vreg_alloc.
        op_idx = 0;
        while (op_idx < operands.len) : (op_idx += 1) {
            const op = operands[op_idx];
            if (op.kind() != OperandKind.Use or op.asFixedNonallocatable() != null) {
                continue;
            }
            const curr_alloc = _.vreg_allocs.items[op.vreg().vreg()];
            const new_alloc = _.allocs.get(inst.index(), op_idx);
            if (!curr_alloc.eql(new_alloc)) {
                const err = try _.addMove(inst, curr_alloc, new_alloc, op.regClass(), InstPosition.Before);
                if (!err.isOk()) {
                    return err;
                }
            }
        }

        if (_.func.isBranch(inst)) {
            const err = try _.processBranch(block, inst);
            if (!err.isOk()) {
                return err;
            }
        }

        let ri: usize = 0;
        while (ri < _.reused_input_to_reuse_op.items.len) : (ri += 1) {
            _.reused_input_to_reuse_op.items[ri] = NO_REUSE_OP;
        }
        return RegAllocError.ok();
    }

    fn reloadAtBegin(*_, block: Block): !RegAllocError {
        _.resetAvailablePregsAndScratchRegs();
        const first_inst = _.func.blockInsns(block).first();

        for (vr of _.func.blockParams(block)) {
            const prev_alloc = _.vreg_allocs.items[vr.vreg()];
            if (prev_alloc.isNone()) {
                continue;
            }
            const slot = Allocation.stack(_.getSpillSlot(vr));
            _.vreg_to_live_inst_range.items[vr.vreg()].alloc = slot;
            _.vreg_to_live_inst_range.items[vr.vreg()].start = ProgPoint.before(first_inst);
            _.freeAlloc(vr);
            if (!slot.eql(prev_alloc)) {
                const err = try _.addMove(first_inst, slot, prev_alloc, vr.regClass(), InstPosition.Before);
                if (!err.isOk()) {
                    return err;
                }
            }
        }

        let live_it = _.live_vregs.iter();
        while (vr := live_it.next()) {
            const prev_alloc = _.vreg_allocs.items[vr.vreg()];
            const slot = Allocation.stack(_.getSpillSlot(vr));
            _.vreg_allocs.items[vr.vreg()] = slot;
            if (preg := prev_alloc.asReg()) {
                _.vreg_in_preg[preg.index()] = VReg.invalid();
            }
            if (!slot.eql(prev_alloc)) {
                const err = try _.addMove(first_inst, slot, prev_alloc, vr.regClass(), InstPosition.Before);
                if (!err.isOk()) {
                    return err;
                }
            }
        }

        _.scratch_regs = _.dedicated_scratch_regs;

        const preds = _.func.blockPreds(block);
        const params = _.func.blockParams(block);
        let pi: usize = 0;
        while (pi < params.len) : (pi += 1) {
            const bp = params[pi];
            if (_.vreg_spillslots.items[bp.vreg()].isInvalid()) {
                continue;
            }
            for (pred of preds) {
                const pred_last = _.func.blockInsns(pred).last();
                const pred_succs = _.func.blockSuccs(pred);
                let succ_idx: usize = 0;
                while (succ_idx < pred_succs.len) : (succ_idx += 1) {
                    if (pred_succs[succ_idx].eql(block)) {
                        break;
                    }
                }
                if (succ_idx < pred_succs.len) {
                    const barg = _.func.branchBlockparams(pred, pred_last, succ_idx)[pi];
                    const err = try _.moveIfDefPredBranch(block, pred, barg, _.vreg_spillslots.items[bp.vreg()]);
                    if (!err.isOk()) {
                        return err;
                    }
                }
            }
        }

        let live_it2 = _.live_vregs.iter();
        while (vr := live_it2.next()) {
            const slot = _.vreg_spillslots.items[vr.vreg()];
            if (slot.isValid()) {
                for (pred of preds) {
                    const err = try _.moveIfDefPredBranch(block, pred, vr, slot);
                    if (!err.isOk()) {
                        return err;
                    }
                }
            }
        }

        return RegAllocError.ok();
    }

    fn allocBlock(*_, block: Block): !RegAllocError {
        let rev = _.func.blockInsns(block).revIter();
        while (inst := rev.next()) {
            const err = try _.allocInst(block, inst);
            if (!err.isOk()) {
                return err;
            }
        }
        return try _.reloadAtBegin(block);
    }

    fn buildDebugInfo(*_): !void {
        for (lbl of _.func.debugValueLabels()) {
            const rec = _.vreg_to_live_inst_range.items[lbl.vreg.vreg()];
            if (rec.start.inst().isValid() and rec.end.inst().isValid() and !rec.alloc.isNone()) {
                if (rec.start.inst().le(lbl.start) and lbl.end.le(rec.end.inst().next())) {
                    try _.debug_locations.push(DebugLocation {
                        label: lbl.label,
                        start: rec.start,
                        end: rec.end,
                        alloc: rec.alloc,
                    });
                }
            }
        }
        std.mem.sort(DebugLocation, _.debug_locations.items, VOID_UNIT, debugLocLessThan);
    }

    pub fn run(*_): !RegAllocError {
        let b: usize = _.func.numBlocks();
        while (b > 0) {
            b -= 1;
            const err = try _.allocBlock(Block.new(b));
            if (!err.isOk()) {
                return err;
            }
        }
        std.mem.reverse(ProgPointEdit, _.edits.items);
        try _.buildDebugInfo();
        _.stats.edits_count = _.edits.items.len;
        return RegAllocError.ok();
    }

    pub fn takeOutput(*_): Output {
        const out = Output {
            num_spillslots: @as(usize, _.stack.num_spillslots),
            edits: _.edits,
            allocs: _.allocs.allocs,
            inst_alloc_offsets: _.allocs.inst_alloc_offsets,
            debug_locations: _.debug_locations,
            stats: _.stats,
        };
        _.edits = ManagedVec<ProgPointEdit>.init(_.alloc);
        _.allocs.allocs = ManagedVec<Allocation>.init(_.alloc);
        _.allocs.inst_alloc_offsets = ManagedVec<u32>.init(_.alloc);
        _.debug_locations = ManagedVec<DebugLocation>.init(_.alloc);
        return out;
    }
}

/// Entry point for the single-pass Fastalloc allocator.
pub fn runFastalloc(
    alloc: std.mem.Allocator,
    func: Function,
    mach_env: *const MachineEnv,
    verbose_log: bool,
    enable_ssa_checker: bool,
): !RegAllocResult {
    * = verbose_log;
    if (enable_ssa_checker) {
        let cfg = CFGInfo.empty();
        defer cfg.deinit(alloc);
        let cfg_ctx = CFGInfoCtx.init();
        defer cfg_ctx.deinit(alloc);
        const cfg_err = try cfg.initFrom(alloc, func, &cfg_ctx);
        if (!cfg_err.isOk()) {
            return RegAllocResult.fail(cfg_err);
        }
        const ssa_err = try validateSsa(alloc, func, &cfg);
        if (!ssa_err.isOk()) {
            return RegAllocResult.fail(ssa_err);
        }
    }

    let env = try FastEnv.init(alloc, func, mach_env);
    defer env.deinit();

    const err = try env.run();
    if (!err.isOk()) {
        return RegAllocResult.fail(err);
    }

    return RegAllocResult.ok(env.takeOutput());
}
