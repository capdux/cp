// Symbolic abstract-interpretation checker verifying register allocation correctness.
// Ported from `crates.io/regalloc2@0.15.4/src/checker.rs`.

const std = @import("std");
import { Block, Inst, u64Key } from "./entity_index.cp";
import {
    Allocation,
    AllocationKind,
    Edit,
    Function,
    InstOrEdit,
    InstPosition,
    MachineEnv,
    Operand,
    OperandConstraint,
    OperandConstraintTag,
    OperandKind,
    OperandPos,
    Output,
    PReg,
    PRegSet,
    VOID_UNIT,
    VReg,
} from "./types.cp";

/// Discriminant for `CheckerError`.
pub enum CheckerErrorKind: u8 {
    MissingAllocation = 0,
    UnknownValueInAllocation = 1,
    ConflictedValueInAllocation = 2,
    IncorrectValuesInAllocation = 3,
    ConstraintViolated = 4,
    AllocationIsNotReg = 5,
    AllocationIsNotFixedReg = 6,
    AllocationIsNotReuse = 7,
    AllocationIsNotStack = 8,
    StackToStackMove = 9,
    AllocationOutsideLimit = 10,
}

/// A single error detected by the symbolic allocation checker.
pub struct CheckerError {
    pub kind: CheckerErrorKind = CheckerErrorKind.MissingAllocation,
    pub inst: Inst = Inst.invalid(),
    pub op: Operand = Operand {},
    pub alloc: Allocation = Allocation.none(),
    pub expected_alloc: Allocation = Allocation.none(),
    pub src_alloc: Allocation = Allocation.none(),
    pub dst_alloc: Allocation = Allocation.none(),
    pub limit_max: usize = 0,
}

/// Collection of errors reported by `Checker.run()`.
pub struct CheckerErrors {
    pub errors: std.ArrayListUnmanaged(CheckerError) = std.ArrayListUnmanaged(CheckerError).empty,

    pub static fn init(): CheckerErrors {
        return CheckerErrors {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.errors.deinit(alloc);
    }

    pub fn isOk(): bool {
        return _.errors.items.len == 0;
    }

    pub fn len(): usize {
        return _.errors.items.len;
    }
}

/// Lattice value for a single `Allocation`: either `Universe` (top) or a concrete set of `VReg`s.
pub struct CheckerValue {
    pub is_universe: bool = true,
    pub vregs: std.AutoHashMapUnmanaged(u32, void) = std.AutoHashMapUnmanaged(u32, void).empty,

    pub static fn universe(): CheckerValue {
        return CheckerValue { is_universe: true };
    }

    pub static fn empty(): CheckerValue {
        return CheckerValue { is_universe: false };
    }

    pub static fn fromReg(alloc: std.mem.Allocator, reg: VReg): !CheckerValue {
        let val = CheckerValue { is_universe: false };
        try val.vregs.put(alloc, reg.bits, VOID_UNIT);
        return val;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.vregs.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): !CheckerValue {
        if (_.is_universe) {
            return CheckerValue.universe();
        }
        return CheckerValue {
            is_universe: false,
            vregs: try _.vregs.clone(alloc),
        };
    }

    pub fn eql(other: *const CheckerValue): bool {
        if (_.is_universe != other.is_universe) {
            return false;
        }
        if (_.is_universe) {
            return true;
        }
        if (_.vregs.count() != other.vregs.count()) {
            return false;
        }
        let it = _.vregs.keyIterator();
        while (k := it.next()) {
            if (!other.vregs.contains(k.*)) {
                return false;
            }
        }
        return true;
    }

    /// Lattice meet (set intersection).
    pub fn meetWith(*_, alloc: std.mem.Allocator, other: *const CheckerValue): !void {
        if (other.is_universe) {
            return;
        }
        if (_.is_universe) {
            _.is_universe = false;
            _.vregs = try other.vregs.clone(alloc);
            return;
        }
        let to_remove = std.ArrayListUnmanaged(u32).empty;
        defer to_remove.deinit(alloc);
        let it = _.vregs.keyIterator();
        while (k := it.next()) {
            if (!other.vregs.contains(k.*)) {
                try to_remove.append(alloc, k.*);
            }
        }
        for (rk of to_remove.items) {
            * = _.vregs.remove(rk);
        }
    }

    pub fn removeVreg(*_, reg: VReg) {
        if (!_.is_universe) {
            * = _.vregs.remove(reg.bits);
        }
    }

    pub fn copyVreg(*_, alloc: std.mem.Allocator, src: VReg, dst: VReg): !void {
        if (!_.is_universe) {
            if (_.vregs.contains(src.bits)) {
                try _.vregs.put(alloc, dst.bits, VOID_UNIT);
            }
        }
    }

    pub fn containsVreg(reg: VReg): bool {
        if (_.is_universe) {
            return false;
        }
        return _.vregs.contains(reg.bits);
    }
}

/// Abstract dataflow state at a program point: `Top` (unvisited) or map `Allocation -> CheckerValue`.
pub struct CheckerState {
    pub is_top: bool = true,
    pub allocs: std.AutoHashMapUnmanaged(u32, CheckerValue) = std.AutoHashMapUnmanaged(u32, CheckerValue).empty,

    pub static fn top(): CheckerState {
        return CheckerState { is_top: true };
    }

    pub static fn initial(): CheckerState {
        return CheckerState { is_top: false };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let it = _.allocs.valueIterator();
        while (v := it.next()) {
            v.deinit(alloc);
        }
        _.allocs.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): !CheckerState {
        if (_.is_top) {
            return CheckerState.top();
        }
        let out = CheckerState.initial();
        errdefer out.deinit(alloc);
        try out.allocs.ensureTotalCapacity(alloc, _.allocs.count());
        let it = _.allocs.iterator();
        while (entry := it.next()) {
            const cloned = try entry.value_ptr.clone(alloc);
            out.allocs.putAssumeCapacity(entry.key_ptr.*, cloned);
        }
        return out;
    }

    pub fn eql(other: *const CheckerState): bool {
        if (_.is_top != other.is_top) {
            return false;
        }
        if (_.is_top) {
            return true;
        }
        if (_.allocs.count() != other.allocs.count()) {
            return false;
        }
        let it = _.allocs.iterator();
        while (entry := it.next()) {
            if (ov := other.allocs.getPtr(entry.key_ptr.*)) {
                if (!entry.value_ptr.eql(ov)) {
                    return false;
                }
            } else {
                return false;
            }
        }
        return true;
    }

    pub fn becomeDefined(*_) {
        _.is_top = false;
    }

    pub fn getValue(a: Allocation): (*const CheckerValue)? {
        if (_.is_top) {
            return null;
        }
        return _.allocs.getPtr(a.rawBits());
    }

    pub fn setValue(*_, alloc: std.mem.Allocator, a: Allocation, val: CheckerValue): !void {
        _.becomeDefined();
        let gop = try _.allocs.getOrPut(alloc, a.rawBits());
        if (gop.found_existing) {
            gop.value_ptr.deinit(alloc);
        }
        gop.value_ptr.* = val;
    }

    pub fn removeValue(*_, alloc: std.mem.Allocator, a: Allocation) {
        if (_.is_top) {
            return;
        }
        if (kv := _.allocs.fetchRemove(a.rawBits())) {
            let v = kv.value;
            v.deinit(alloc);
        }
    }

    pub fn removeVreg(*_, reg: VReg) {
        if (_.is_top) {
            return;
        }
        let it = _.allocs.valueIterator();
        while (v := it.next()) {
            v.removeVreg(reg);
        }
    }

    /// Lattice meet with `other` at a CFG join point.
    pub fn meetWith(*_, alloc: std.mem.Allocator, other: *const CheckerState): !void {
        if (other.is_top) {
            return;
        }
        if (_.is_top) {
            let cloned = try other.clone(alloc);
            _.is_top = cloned.is_top;
            _.allocs = cloned.allocs;
            return;
        }
        let to_remove = std.ArrayListUnmanaged(u32).empty;
        defer to_remove.deinit(alloc);
        let it = _.allocs.keyIterator();
        while (k := it.next()) {
            if (!other.allocs.contains(k.*)) {
                try to_remove.append(alloc, k.*);
            }
        }
        for (rk of to_remove.items) {
            if (kv := _.allocs.fetchRemove(rk)) {
                let v = kv.value;
                v.deinit(alloc);
            }
        }
        let mit = _.allocs.iterator();
        while (entry := mit.next()) {
            let ov = other.allocs.getPtr(entry.key_ptr.*).?;
            try entry.value_ptr.meetWith(alloc, ov);
        }
    }
}

pub struct VRegMove {
    pub dst: VReg = VReg.invalid(),
    pub src: VReg = VReg.invalid(),
}

pub enum CheckerInstKind: u8 {
    Move = 0,
    ParallelMove = 1,
    Op = 2,
}

/// Abstract instruction tracked in each basic block or CFG edge by `Checker`.
pub struct CheckerInst {
    pub kind: CheckerInstKind = CheckerInstKind.Move,
    pub src: Allocation = Allocation.none(),
    pub dst: Allocation = Allocation.none(),
    pub inst: Inst = Inst.invalid(),
    pub parallel_moves: std.ArrayListUnmanaged(VRegMove) = std.ArrayListUnmanaged(VRegMove).empty,
    pub operands: std.ArrayListUnmanaged(Operand) = std.ArrayListUnmanaged(Operand).empty,
    pub allocs: std.ArrayListUnmanaged(Allocation) = std.ArrayListUnmanaged(Allocation).empty,
    pub clobbers: std.ArrayListUnmanaged(PReg) = std.ArrayListUnmanaged(PReg).empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.parallel_moves.deinit(alloc);
        _.operands.deinit(alloc);
        _.allocs.deinit(alloc);
        _.clobbers.deinit(alloc);
    }
}

/// Symbolic register allocation verifier.
pub struct Checker {
    pub alloc: std.mem.Allocator,
    pub func: Function,
    pub machine_env: *const MachineEnv,
    pub stack_pregs: PRegSet = PRegSet.empty(),
    pub bb_in: std.ArrayListUnmanaged(CheckerState) = std.ArrayListUnmanaged(CheckerState).empty,
    pub bb_insts: std.ArrayListUnmanaged(std.ArrayListUnmanaged(CheckerInst)) = std.ArrayListUnmanaged(std.ArrayListUnmanaged(CheckerInst)).empty,
    pub edge_insts: std.AutoHashMapUnmanaged(u64, std.ArrayListUnmanaged(CheckerInst)) = std.AutoHashMapUnmanaged(u64, std.ArrayListUnmanaged(CheckerInst)).empty,

    pub static fn init(
        alloc: std.mem.Allocator,
        func: Function,
        machine_env: *const MachineEnv,
    ): !Checker {
        let stack_pregs = PRegSet.empty();
        for (preg of machine_env.fixed_stack_slots.items) {
            stack_pregs.add(preg);
        }

        let out = Checker {
            alloc: alloc,
            func: func,
            machine_env: machine_env,
            stack_pregs: stack_pregs,
        };
        errdefer out.deinit();

        const nb = func.numBlocks();
        try out.bb_in.ensureTotalCapacity(alloc, nb);
        try out.bb_insts.ensureTotalCapacity(alloc, nb);

        let bi: usize = 0;
        while (bi < nb) : (bi += 1) {
            out.bb_in.appendAssumeCapacity(CheckerState.top());
            out.bb_insts.appendAssumeCapacity(std.ArrayListUnmanaged(CheckerInst).empty);
            const blk = Block.new(bi);
            for (succ of func.blockSuccs(blk)) {
                const ekey = u64Key(blk.raw, succ.raw);
                try out.edge_insts.put(alloc, ekey, std.ArrayListUnmanaged(CheckerInst).empty);
            }
        }

        return out;
    }

    pub fn deinit(*_) {
        const alloc = _.alloc;
        let i: usize = 0;
        while (i < _.bb_in.items.len) : (i += 1) {
            _.bb_in.items[i].deinit(alloc);
        }
        _.bb_in.deinit(alloc);

        i = 0;
        while (i < _.bb_insts.items.len) : (i += 1) {
            let j: usize = 0;
            while (j < _.bb_insts.items[i].items.len) : (j += 1) {
                _.bb_insts.items[i].items[j].deinit(alloc);
            }
            _.bb_insts.items[i].deinit(alloc);
        }
        _.bb_insts.deinit(alloc);

        let it = _.edge_insts.valueIterator();
        while (list := it.next()) {
            let j: usize = 0;
            while (j < list.items.len) : (j += 1) {
                list.items[j].deinit(alloc);
            }
            list.deinit(alloc);
        }
        _.edge_insts.deinit(alloc);
    }

    fn isStackAlloc(a: Allocation): bool {
        if (preg := a.asReg()) {
            return _.stack_pregs.contains(preg);
        }
        return a.isStack();
    }

    /// Populate checker instructions from `out` (interleaving edits and original instructions).
    pub fn prepare(*_, out: *const Output): !void {
        const nb = _.func.numBlocks();
        let bi: usize = 0;
        while (bi < nb) : (bi += 1) {
            const blk = Block.new(bi);
            let it = out.blockInstsAndEdits(_.func, blk);
            while (item := it.next()) {
                switch (item) {
                    .Inst => |inst| try _.handleInst(blk, inst, out),
                    .Edit => |edit| try _.handleEdit(blk, edit),
                }
            }
        }
    }

    fn handleInst(*_, block: Block, inst: Inst, out: *const Output): !void {
        const alloc = _.alloc;
        let ci = CheckerInst {
            kind: CheckerInstKind.Op,
            inst: inst,
        };
        errdefer ci.deinit(alloc);

        try ci.operands.appendSlice(alloc, _.func.instOperands(inst));
        try ci.allocs.appendSlice(alloc, out.instAllocs(inst));
        let clob_it = _.func.instClobbers(inst).iter();
        while (preg := clob_it.next()) {
            try ci.clobbers.append(alloc, preg);
        }
        try _.bb_insts.items[block.index()].append(alloc, ci);

        if (_.func.isBranch(inst)) {
            const succs = _.func.blockSuccs(block);
            let si: usize = 0;
            while (si < succs.len) : (si += 1) {
                const succ = succs[si];
                const args = _.func.branchBlockparams(block, inst, si);
                const params = _.func.blockParams(succ);
                if (args.len > 0) {
                    let pm = CheckerInst {
                        kind: CheckerInstKind.ParallelMove,
                    };
                    errdefer pm.deinit(alloc);
                    let pi: usize = 0;
                    while (pi < args.len and pi < params.len) : (pi += 1) {
                        try pm.parallel_moves.append(alloc, VRegMove {
                            dst: params[pi],
                            src: args[pi],
                        });
                    }
                    const ekey = u64Key(block.raw, succ.raw);
                    if (list := _.edge_insts.getPtr(ekey)) {
                        try list.append(alloc, pm);
                    } else {
                        pm.deinit(alloc);
                    }
                }
            }
        }
    }

    fn handleEdit(*_, block: Block, edit: Edit): !void {
        try _.bb_insts.items[block.index()].append(_.alloc, CheckerInst {
            kind: CheckerInstKind.Move,
            src: edit.src,
            dst: edit.dst,
        });
    }

    fn updateState(*_, state: *CheckerState, ci: *const CheckerInst): !void {
        const alloc = _.alloc;
        state.becomeDefined();

        switch (ci.kind) {
            .Move => {
                if (val_ptr := state.getValue(ci.src)) {
                    const cloned = try val_ptr.clone(alloc);
                    try state.setValue(alloc, ci.dst, cloned);
                }
            },
            .ParallelMove => {
                let additions = std.AutoHashMapUnmanaged(u32, std.ArrayListUnmanaged(u32)).empty;
                defer {
                    let ait = additions.valueIterator();
                    while (l := ait.next()) {
                        l.deinit(alloc);
                    }
                    additions.deinit(alloc);
                }
                let deletions = std.AutoHashMapUnmanaged(u32, void).empty;
                defer deletions.deinit(alloc);

                for (m of ci.parallel_moves.items) {
                    try deletions.put(alloc, m.dst.bits, VOID_UNIT);
                    let gop = try additions.getOrPut(alloc, m.src.bits);
                    if (!gop.found_existing) {
                        gop.value_ptr.* = std.ArrayListUnmanaged(u32).empty;
                    }
                    try gop.value_ptr.append(alloc, m.dst.bits);
                }

                let insertions = std.ArrayListUnmanaged(u32).empty;
                defer insertions.deinit(alloc);

                let vit = state.allocs.valueIterator();
                while (val := vit.next()) {
                    if (val.is_universe) {
                        continue;
                    }
                    insertions.clearRetainingCapacity();
                    let kit = val.vregs.keyIterator();
                    while (vr_bits := kit.next()) {
                        if (adds := additions.getPtr(vr_bits.*)) {
                            try insertions.appendSlice(alloc, adds.items);
                        }
                    }
                    let dit = deletions.keyIterator();
                    while (d := dit.next()) {
                        * = val.vregs.remove(d.*);
                    }
                    for (ins of insertions.items) {
                        try val.vregs.put(alloc, ins, VOID_UNIT);
                    }
                }
            },
            .Op => {
                let oi: usize = 0;
                while (oi < ci.operands.items.len and oi < ci.allocs.items.len) : (oi += 1) {
                    const op = ci.operands.items[oi];
                    if (op.kind() != OperandKind.Def) {
                        continue;
                    }
                    state.removeVreg(op.vreg());
                    const fresh = try CheckerValue.fromReg(alloc, op.vreg());
                    try state.setValue(alloc, ci.allocs.items[oi], fresh);
                }
                for (clob of ci.clobbers.items) {
                    state.removeValue(alloc, Allocation.reg(clob));
                }
            },
        }
    }

    fn checkConstraint(
        inst: Inst,
        op: Operand,
        a: Allocation,
        allocs: []const Allocation,
    ): CheckerError? {
        switch (op.constraint()) {
            .Any => return null,
            .Reg => {
                if (preg := a.asReg()) {
                    if (!_.machine_env.isFixedStackSlot(preg)) {
                        return null;
                    }
                }
                return CheckerError {
                    kind: CheckerErrorKind.AllocationIsNotReg,
                    inst: inst,
                    op: op,
                    alloc: a,
                };
            },
            .Stack => {
                if (a.kind() == AllocationKind.Stack) {
                    return null;
                }
                if (preg := a.asReg()) {
                    if (_.machine_env.isFixedStackSlot(preg)) {
                        return null;
                    }
                }
                return CheckerError {
                    kind: CheckerErrorKind.AllocationIsNotStack,
                    inst: inst,
                    op: op,
                    alloc: a,
                };
            },
            .FixedReg => |preg| {
                if (!a.eql(Allocation.reg(preg))) {
                    return CheckerError {
                        kind: CheckerErrorKind.AllocationIsNotFixedReg,
                        inst: inst,
                        op: op,
                        alloc: a,
                    };
                }
                return null;
            },
            .Reuse => |idx| {
                if (a.kind() != AllocationKind.Reg) {
                    return CheckerError {
                        kind: CheckerErrorKind.AllocationIsNotReg,
                        inst: inst,
                        op: op,
                        alloc: a,
                    };
                }
                if (!a.eql(allocs[idx])) {
                    return CheckerError {
                        kind: CheckerErrorKind.AllocationIsNotReuse,
                        inst: inst,
                        op: op,
                        alloc: a,
                        expected_alloc: allocs[idx],
                    };
                }
                return null;
            },
            .Limit => |max_lim| {
                if (preg := a.asReg()) {
                    if (preg.hwEnc() >= max_lim) {
                        return CheckerError {
                            kind: CheckerErrorKind.AllocationOutsideLimit,
                            inst: inst,
                            op: op,
                            alloc: a,
                            limit_max: max_lim,
                        };
                    }
                }
                return null;
            },
        }
    }

    fn checkInst(
        state: *const CheckerState,
        pos: InstPosition,
        ci: *const CheckerInst,
    ): CheckerError? {
        switch (ci.kind) {
            .Op => {
                let has_reused = false;
                for (op of ci.operands.items) {
                    if (std.meta.activeTag(op.constraint()) == OperandConstraintTag.Reuse) {
                        has_reused = true;
                        break;
                    }
                }
                if (has_reused and pos == InstPosition.After) {
                    return null;
                }
                let oi: usize = 0;
                while (oi < ci.operands.items.len and oi < ci.allocs.items.len) : (oi += 1) {
                    const op = ci.operands.items[oi];
                    const a = ci.allocs.items[oi];
                    const is_here = (op.pos() == OperandPos.Early and pos == InstPosition.Before) or
                        (op.pos() == OperandPos.Late and pos == InstPosition.After);
                    if (!is_here) {
                        continue;
                    }
                    if (a.isNone()) {
                        return CheckerError {
                            kind: CheckerErrorKind.MissingAllocation,
                            inst: ci.inst,
                            op: op,
                        };
                    }
                    if (op.kind() == OperandKind.Use and op.asFixedNonallocatable() == null) {
                        if (val := state.getValue(a)) {
                            if (val.is_universe) {
                                return CheckerError {
                                    kind: CheckerErrorKind.UnknownValueInAllocation,
                                    inst: ci.inst,
                                    op: op,
                                    alloc: a,
                                };
                            }
                            if (!val.containsVreg(op.vreg())) {
                                return CheckerError {
                                    kind: CheckerErrorKind.IncorrectValuesInAllocation,
                                    inst: ci.inst,
                                    op: op,
                                    alloc: a,
                                };
                            }
                        } else {
                            return CheckerError {
                                kind: CheckerErrorKind.UnknownValueInAllocation,
                                inst: ci.inst,
                                op: op,
                                alloc: a,
                            };
                        }
                    }
                    if (cerr := _.checkConstraint(ci.inst, op, a, ci.allocs.items)) {
                        return cerr;
                    }
                }
                return null;
            },
            .Move => {
                if (_.isStackAlloc(ci.dst) and _.isStackAlloc(ci.src)) {
                    return CheckerError {
                        kind: CheckerErrorKind.StackToStackMove,
                        src_alloc: ci.src,
                        dst_alloc: ci.dst,
                    };
                }
                return null;
            },
            .ParallelMove => return null,
        }
    }

    fn analyze(*_): !void {
        const alloc = _.alloc;
        const nb = _.func.numBlocks();

        let queue = std.ArrayListUnmanaged(Block).empty;
        defer queue.deinit(alloc);
        let queue_set = std.AutoHashMapUnmanaged(u32, void).empty;
        defer queue_set.deinit(alloc);

        let bi: usize = nb;
        while (bi > 0) {
            bi -= 1;
            const blk = Block.new(bi);
            try queue.append(alloc, blk);
            try queue_set.put(alloc, blk.raw, VOID_UNIT);
        }

        while (queue.items.len > 0) {
            const block = queue.pop().?;
            * = queue_set.remove(block.raw);

            let state = try _.bb_in.items[block.index()].clone(alloc);
            defer state.deinit(alloc);

            for (ci of _.bb_insts.items[block.index()].items) {
                try _.updateState(&state, &ci);
            }

            for (succ of _.func.blockSuccs(block)) {
                let new_state = try state.clone(alloc);
                errdefer new_state.deinit(alloc);

                const ekey = u64Key(block.raw, succ.raw);
                if (elist := _.edge_insts.getPtr(ekey)) {
                    for (eci of elist.items) {
                        try _.updateState(&new_state, &eci);
                    }
                }

                let cur_succ_in = &_.bb_in.items[succ.index()];
                try new_state.meetWith(alloc, cur_succ_in);
                if (!new_state.eql(cur_succ_in)) {
                    _.bb_in.items[succ.index()].deinit(alloc);
                    _.bb_in.items[succ.index()] = new_state;
                    let gop = try queue_set.getOrPut(alloc, succ.raw);
                    if (!gop.found_existing) {
                        try queue.append(alloc, succ);
                    }
                } else {
                    new_state.deinit(alloc);
                }
            }
        }
    }

    /// Run dataflow fixpoint analysis and verify every instruction and edit.
    pub fn run(*_): !CheckerErrors {
        const alloc = _.alloc;
        try _.analyze();

        let errs = CheckerErrors.init();
        errdefer errs.deinit(alloc);

        const nb = _.func.numBlocks();
        let bi: usize = 0;
        while (bi < nb) : (bi += 1) {
            let state = try _.bb_in.items[bi].clone(alloc);
            defer state.deinit(alloc);

            for (ci of _.bb_insts.items[bi].items) {
                if (e := _.checkInst(&state, InstPosition.Before, &ci)) {
                    try errs.errors.append(alloc, e);
                }
                try _.updateState(&state, &ci);
                if (e := _.checkInst(&state, InstPosition.After, &ci)) {
                    try errs.errors.append(alloc, e);
                }
            }
        }

        return errs;
    }
}
