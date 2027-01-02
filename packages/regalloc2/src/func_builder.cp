// Concrete Function IR, FuncBuilder, MachineEnvBuilder, SerializableFunction, and deterministic IR generator.
// Ported from `crates.io/regalloc2@0.15.4/src/{fuzzing/func.rs, serialize.rs}`.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { Block, Inst, InstRange } from "./entity_index.cp";
import {
    DebugValueLabel,
    Function,
    FunctionVTable,
    MachineEnv,
    Operand,
    OperandConstraint,
    OperandKind,
    OperandPos,
    PReg,
    PRegSet,
    RegClass,
    VReg,
} from "./types.cp";
import { calculatePostorder } from "./postorder.cp";
import { DomTree } from "./domtree.cp";

/// Opcode classification for concrete IR instructions in `Func`.
pub enum InstOpcode: u8 {
    Op = 0,
    Ret = 1,
    Branch = 2,

    pub fn name(): []const u8 {
        return switch (_) {
            .Op => "op",
            .Ret => "ret",
            .Branch => "branch",
        };
    }
}

/// Concrete instruction representation holding opcode, operands, and clobber set.
pub struct InstData {
    pub op: InstOpcode = InstOpcode.Op,
    pub operands: ManagedVec<Operand> = ManagedVec<Operand>.init(std.heap.page_allocator),
    pub clobbers: PRegSet = PRegSet.empty(),

    pub static fn init(op: InstOpcode): InstData {
        return InstData { op: op };
    }

    pub static fn branch(): InstData {
        return InstData { op: InstOpcode.Branch };
    }

    pub static fn ret(): InstData {
        return InstData { op: InstOpcode.Ret };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.operands.deinit();
    }

    pub fn clone(alloc: std.mem.Allocator): !InstData {
        let out = InstData {
            op: _.op,
            operands: ManagedVec<Operand>.init(alloc),
            clobbers: _.clobbers,
        };
        try out.operands.appendSlice(_.operands.items);
        return out;
    }

    pub fn addOperand(*_, alloc: std.mem.Allocator, operand: Operand): !void {
        if (_.operands.buf.len == 0) {
            _.operands.alloc = alloc;
        }
        try _.operands.push(operand);
    }

    pub fn addClobber(*_, preg: PReg) {
        _.clobbers.add(preg);
    }
}

/// Concrete `Function` implementation suitable for testing, serialization, and client embedding.
pub struct Func {
    pub insts: ManagedVec<InstData> = ManagedVec<InstData>.init(std.heap.page_allocator),
    pub blocks: ManagedVec<InstRange> = ManagedVec<InstRange>.init(std.heap.page_allocator),
    pub block_preds: ManagedVec<ManagedVec<Block> > = ManagedVec<ManagedVec<Block> >.init(std.heap.page_allocator),
    pub block_succs: ManagedVec<ManagedVec<Block> > = ManagedVec<ManagedVec<Block> >.init(std.heap.page_allocator),
    pub block_params_in: ManagedVec<ManagedVec<VReg> > = ManagedVec<ManagedVec<VReg> >.init(std.heap.page_allocator),
    pub block_params_out: ManagedVec<ManagedVec<ManagedVec<VReg> > > = ManagedVec<ManagedVec<ManagedVec<VReg> > >.init(std.heap.page_allocator),
    pub num_vregs: usize = 0,
    pub entry_block_id: Block = Block.new(0),
    pub debug_value_labels: ManagedVec<DebugValueLabel> = ManagedVec<DebugValueLabel>.init(std.heap.page_allocator),
    pub cold_blocks: ManagedVec<bool> = ManagedVec<bool>.init(std.heap.page_allocator),
    pub spillslot_sizes: [3]usize = [1, 1, 2],
    pub multi_spillslot_last: bool = false,
    pub allow_multi_defs: bool = false,

    pub static fn init(): Func {
        return Func {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.insts.items.len) : (i += 1) {
            _.insts.items[i].deinit(alloc);
        }
        _.insts.deinit();
        _.blocks.deinit();

        i = 0;
        while (i < _.block_preds.items.len) : (i += 1) {
            _.block_preds.items[i].deinit();
        }
        _.block_preds.deinit();

        i = 0;
        while (i < _.block_succs.items.len) : (i += 1) {
            _.block_succs.items[i].deinit();
        }
        _.block_succs.deinit();

        i = 0;
        while (i < _.block_params_in.items.len) : (i += 1) {
            _.block_params_in.items[i].deinit();
        }
        _.block_params_in.deinit();

        i = 0;
        while (i < _.block_params_out.items.len) : (i += 1) {
            let j: usize = 0;
            while (j < _.block_params_out.items[i].items.len) : (j += 1) {
                _.block_params_out.items[i].items[j].deinit();
            }
            _.block_params_out.items[i].deinit();
        }
        _.block_params_out.deinit();

        _.debug_value_labels.deinit();
        _.cold_blocks.deinit();
    }

    /// Snapshot any type-erased `Function` into an owned `Func`.
    pub static fn fromFunction(alloc: std.mem.Allocator, f: Function): !Func {
        let out = Func {
            insts: ManagedVec<InstData>.init(alloc),
            blocks: ManagedVec<InstRange>.init(alloc),
            block_preds: ManagedVec<ManagedVec<Block> >.init(alloc),
            block_succs: ManagedVec<ManagedVec<Block> >.init(alloc),
            block_params_in: ManagedVec<ManagedVec<VReg> >.init(alloc),
            block_params_out: ManagedVec<ManagedVec<ManagedVec<VReg> > >.init(alloc),
            debug_value_labels: ManagedVec<DebugValueLabel>.init(alloc),
            cold_blocks: ManagedVec<bool>.init(alloc),
        };
        errdefer out.deinit(alloc);

        out.entry_block_id = f.entryBlock();
        out.num_vregs = f.numVregs();
        out.spillslot_sizes[0] = f.spillslotSize(RegClass.Int);
        out.spillslot_sizes[1] = f.spillslotSize(RegClass.Float);
        out.spillslot_sizes[2] = f.spillslotSize(RegClass.Vector);
        out.multi_spillslot_last = f.multiSpillslotNamedByLastSlot();
        out.allow_multi_defs = f.allowMultipleVregDefs();

        const ni = f.numInsts();
        let ii: usize = 0;
        while (ii < ni) : (ii += 1) {
            const inst = Inst.new(ii);
            const opc = if (f.isRet(inst))
                InstOpcode.Ret
            else if (f.isBranch(inst))
                InstOpcode.Branch
            else
                InstOpcode.Op;
            let idata = InstData {
                op: opc,
                operands: ManagedVec<Operand>.init(alloc),
                clobbers: f.instClobbers(inst),
            };
            errdefer idata.deinit(alloc);
            try idata.operands.appendSlice(f.instOperands(inst));
            try out.insts.push(idata);
        }

        const nb = f.numBlocks();
        let bi: usize = 0;
        while (bi < nb) : (bi += 1) {
            const blk = Block.new(bi);
            try out.blocks.push(f.blockInsns(blk));

            let preds = ManagedVec<Block>.init(alloc);
            try preds.appendSlice(f.blockPreds(blk));
            try out.block_preds.push(preds);

            let succs = ManagedVec<Block>.init(alloc);
            try succs.appendSlice(f.blockSuccs(blk));
            try out.block_succs.push(succs);

            let pin = ManagedVec<VReg>.init(alloc);
            try pin.appendSlice(f.blockParams(blk));
            try out.block_params_in.push(pin);

            let pout = ManagedVec<ManagedVec<VReg> >.init(alloc);
            const last = f.blockInsns(blk).last();
            let si: usize = 0;
            while (si < f.blockSuccs(blk).len) : (si += 1) {
                let sargs = ManagedVec<VReg>.init(alloc);
                if (f.isBranch(last)) {
                    try sargs.appendSlice(f.branchBlockparams(blk, last, si));
                }
                try pout.push(sargs);
            }
            try out.block_params_out.push(pout);

            try out.cold_blocks.push(f.isBlockCold(blk));
        }

        try out.debug_value_labels.appendSlice(f.debugValueLabels());
        return out;
    }

    pub fn asFunction(*_): Function {
        return Function {
            ctx: unsafe { @ptrCast(_) },
            vtable: &FUNC_VTABLE,
        };
    }

    /// Format a human-readable representation of this `Func` (matching `serialize.rs`).
    pub fn formatText(writer: anytype): !void {
        try writer.print("Func(blocks={d}, insts={d}, vregs={d})\n", .{
            _.blocks.items.len,
            _.insts.items.len,
            _.num_vregs,
        });
        let bi: usize = 0;
        while (bi < _.blocks.items.len) : (bi += 1) {
            const cold_str: []const u8 = if (bi < _.cold_blocks.items.len and _.cold_blocks.items[bi]) " cold" else "";
            try writer.print("  block{d}{s}: params={d} preds={d} succs={d}\n", .{
                bi,
                cold_str,
                _.block_params_in.items[bi].items.len,
                _.block_preds.items[bi].items.len,
                _.block_succs.items[bi].items.len,
            });
            let it = _.blocks.items[bi].iter();
            while (inst := it.next()) {
                let id = &_.insts.items[inst.index()];
                try writer.print("    inst{d}: {s} ops={d} clobbers={d}\n", .{
                    inst.index(),
                    id.op.name(),
                    id.operands.items.len,
                    id.clobbers.len(),
                });
            }
        }
    }
}

fn funcNumInsts(raw: *const anyopaque): usize {
    const f: *const Func = unsafe { @ptrCast(@alignCast(raw)) };
    return f.insts.items.len;
}

fn funcNumBlocks(raw: *const anyopaque): usize {
    const f: *const Func = unsafe { @ptrCast(@alignCast(raw)) };
    return f.blocks.items.len;
}

fn funcEntryBlock(raw: *const anyopaque): Block {
    const f: *const Func = unsafe { @ptrCast(@alignCast(raw)) };
    return f.entry_block_id;
}

fn funcBlockInsns(raw: *const anyopaque, block: Block): InstRange {
    const f: *const Func = unsafe { @ptrCast(@alignCast(raw)) };
    return f.blocks.items[block.index()];
}

fn funcBlockSuccs(raw: *const anyopaque, block: Block): []const Block {
    const f: *const Func = unsafe { @ptrCast(@alignCast(raw)) };
    return f.block_succs.items[block.index()].items;
}

fn funcBlockPreds(raw: *const anyopaque, block: Block): []const Block {
    const f: *const Func = unsafe { @ptrCast(@alignCast(raw)) };
    return f.block_preds.items[block.index()].items;
}

fn funcBlockParams(raw: *const anyopaque, block: Block): []const VReg {
    const f: *const Func = unsafe { @ptrCast(@alignCast(raw)) };
    return f.block_params_in.items[block.index()].items;
}

fn funcIsRet(raw: *const anyopaque, insn: Inst): bool {
    const f: *const Func = unsafe { @ptrCast(@alignCast(raw)) };
    return f.insts.items[insn.index()].op == InstOpcode.Ret;
}

fn funcIsBranch(raw: *const anyopaque, insn: Inst): bool {
    const f: *const Func = unsafe { @ptrCast(@alignCast(raw)) };
    return f.insts.items[insn.index()].op == InstOpcode.Branch;
}

fn funcBranchBlockparams(raw: *const anyopaque, block: Block, _insn: Inst, succ_idx: usize): []const VReg {
    * = _insn;
    const f: *const Func = unsafe { @ptrCast(@alignCast(raw)) };
    const b_out = &f.block_params_out.items[block.index()];
    if (succ_idx >= b_out.items.len) {
        return &.{};
    }
    return b_out.items[succ_idx].items;
}

fn funcInstOperands(raw: *const anyopaque, insn: Inst): []const Operand {
    const f: *const Func = unsafe { @ptrCast(@alignCast(raw)) };
    return f.insts.items[insn.index()].operands.items;
}

fn funcInstClobbers(raw: *const anyopaque, insn: Inst): PRegSet {
    const f: *const Func = unsafe { @ptrCast(@alignCast(raw)) };
    return f.insts.items[insn.index()].clobbers;
}

fn funcNumVregs(raw: *const anyopaque): usize {
    const f: *const Func = unsafe { @ptrCast(@alignCast(raw)) };
    return f.num_vregs;
}

fn funcDebugValueLabels(raw: *const anyopaque): []const DebugValueLabel {
    const f: *const Func = unsafe { @ptrCast(@alignCast(raw)) };
    return f.debug_value_labels.items;
}

fn funcSpillslotSize(raw: *const anyopaque, rc: RegClass): usize {
    const f: *const Func = unsafe { @ptrCast(@alignCast(raw)) };
    return f.spillslot_sizes[rc.index()];
}

fn funcMultiSpillslotLast(raw: *const anyopaque): bool {
    const f: *const Func = unsafe { @ptrCast(@alignCast(raw)) };
    return f.multi_spillslot_last;
}

fn funcAllowMultiDefs(raw: *const anyopaque): bool {
    const f: *const Func = unsafe { @ptrCast(@alignCast(raw)) };
    return f.allow_multi_defs;
}

fn funcIsBlockCold(raw: *const anyopaque, block: Block): bool {
    const f: *const Func = unsafe { @ptrCast(@alignCast(raw)) };
    if (block.index() >= f.cold_blocks.items.len) {
        return false;
    }
    return f.cold_blocks.items[block.index()];
}

pub const FUNC_VTABLE: FunctionVTable = FunctionVTable {
    num_insts: funcNumInsts,
    num_blocks: funcNumBlocks,
    entry_block: funcEntryBlock,
    block_insns: funcBlockInsns,
    block_succs: funcBlockSuccs,
    block_preds: funcBlockPreds,
    block_params: funcBlockParams,
    is_ret: funcIsRet,
    is_branch: funcIsBranch,
    branch_blockparams: funcBranchBlockparams,
    inst_operands: funcInstOperands,
    inst_clobbers: funcInstClobbers,
    num_vregs: funcNumVregs,
    debug_value_labels: funcDebugValueLabels,
    spillslot_size: funcSpillslotSize,
    multi_spillslot_named_by_last_slot: funcMultiSpillslotLast,
    allow_multiple_vreg_defs: funcAllowMultiDefs,
    is_block_cold: funcIsBlockCold,
};

/// Ergonomic builder for constructing SSA `Func` instances block by block.
pub struct FuncBuilder {
    pub alloc: std.mem.Allocator,
    pub func: Func = Func.init(),
    pub insts_per_block: ManagedVec<ManagedVec<InstData> > = ManagedVec<ManagedVec<InstData> >.init(std.heap.page_allocator),

    pub static fn init(alloc: std.mem.Allocator): FuncBuilder {
        return FuncBuilder {
            alloc: alloc,
            func: Func {
                insts: ManagedVec<InstData>.init(alloc),
                blocks: ManagedVec<InstRange>.init(alloc),
                block_preds: ManagedVec<ManagedVec<Block> >.init(alloc),
                block_succs: ManagedVec<ManagedVec<Block> >.init(alloc),
                block_params_in: ManagedVec<ManagedVec<VReg> >.init(alloc),
                block_params_out: ManagedVec<ManagedVec<ManagedVec<VReg> > >.init(alloc),
                debug_value_labels: ManagedVec<DebugValueLabel>.init(alloc),
                cold_blocks: ManagedVec<bool>.init(alloc),
            },
            insts_per_block: ManagedVec<ManagedVec<InstData> >.init(alloc),
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.insts_per_block.items.len) : (i += 1) {
            let j: usize = 0;
            while (j < _.insts_per_block.items[i].items.len) : (j += 1) {
                _.insts_per_block.items[i].items[j].deinit(_.alloc);
            }
            _.insts_per_block.items[i].deinit();
        }
        _.insts_per_block.deinit();
        _.func.deinit(_.alloc);
    }

    pub fn newVreg(*_, rc: RegClass): VReg {
        const idx = _.func.num_vregs;
        _.func.num_vregs += 1;
        return VReg.new(idx, rc);
    }

    pub fn addBlock(*_): !Block {
        const b = Block.new(_.func.blocks.items.len);
        try _.func.blocks.push(InstRange.empty());
        try _.func.block_preds.push(ManagedVec<Block>.init(_.alloc));
        try _.func.block_succs.push(ManagedVec<Block>.init(_.alloc));
        try _.func.block_params_in.push(ManagedVec<VReg>.init(_.alloc));
        try _.func.block_params_out.push(ManagedVec<ManagedVec<VReg> >.init(_.alloc));
        try _.func.cold_blocks.push(false);
        try _.insts_per_block.push(ManagedVec<InstData>.init(_.alloc));
        return b;
    }

    pub fn setBlockCold(*_, block: Block, is_cold: bool) {
        _.func.cold_blocks.items[block.index()] = is_cold;
    }

    pub fn addEdge(*_, src: Block, dst: Block): !void {
        try _.func.block_succs.items[src.index()].push(dst);
        try _.func.block_preds.items[dst.index()].push(src);
        try _.func.block_params_out.items[src.index()].push(ManagedVec<VReg>.init(_.alloc));
    }

    pub fn setBlockParamsIn(*_, block: Block, params: []const VReg): !void {
        _.func.block_params_in.items[block.index()].clearRetainingCapacity();
        try _.func.block_params_in.items[block.index()].appendSlice(params);
    }

    pub fn setBranchArgs(*_, block: Block, succ_idx: usize, args: []const VReg): !void {
        while (_.func.block_params_out.items[block.index()].items.len <= succ_idx) {
            try _.func.block_params_out.items[block.index()].push(ManagedVec<VReg>.init(_.alloc));
        }
        _.func.block_params_out.items[block.index()].items[succ_idx].clearRetainingCapacity();
        try _.func.block_params_out.items[block.index()].items[succ_idx].appendSlice(args);
    }

    pub fn addInst(*_, block: Block, data: InstData): !void {
        try _.insts_per_block.items[block.index()].push(data);
    }

    pub fn addOp(*_, block: Block, ops: []const Operand, clobbers: PRegSet): !void {
        let data = InstData {
            op: InstOpcode.Op,
            operands: ManagedVec<Operand>.init(_.alloc),
            clobbers: clobbers,
        };
        errdefer data.deinit(_.alloc);
        try data.operands.appendSlice(ops);
        try _.addInst(block, data);
    }

    pub fn addBranch(*_, block: Block, ops: []const Operand): !void {
        let data = InstData {
            op: InstOpcode.Branch,
            operands: ManagedVec<Operand>.init(_.alloc),
        };
        errdefer data.deinit(_.alloc);
        try data.operands.appendSlice(ops);
        try _.addInst(block, data);
    }

    pub fn addRet(*_, block: Block, ops: []const Operand): !void {
        let data = InstData {
            op: InstOpcode.Ret,
            operands: ManagedVec<Operand>.init(_.alloc),
        };
        errdefer data.deinit(_.alloc);
        try data.operands.appendSlice(ops);
        try _.addInst(block, data);
    }

    pub fn addDebugLabel(*_, vr: VReg, start: Inst, end: Inst, label: u32): !void {
        try _.func.debug_value_labels.push(DebugValueLabel {
            vreg: vr,
            start: start,
            end: end,
            label: label,
        });
    }

    /// Finalize all per-block instruction lists into the flat `Func.insts` array and return `Func`.
    pub fn finalize(*_): !Func {
        let bi: usize = 0;
        while (bi < _.func.blocks.items.len) : (bi += 1) {
            const begin_inst = _.func.insts.items.len;
            let blist = &_.insts_per_block.items[bi];
            let ii: usize = 0;
            while (ii < blist.items.len) : (ii += 1) {
                try _.func.insts.push(blist.items[ii]);
            }
            blist.clearRetainingCapacity();
            const end_inst = _.func.insts.items.len;
            _.func.blocks.items[bi] = InstRange.new(Inst.new(begin_inst), Inst.new(end_inst));
        }

        const out = _.func;
        _.func = Func.init();
        return out;
    }
}

/// Helper builder for creating `MachineEnv` instances with preferred/non-preferred/scratch regs.
pub struct MachineEnvBuilder {
    pub env: MachineEnv = MachineEnv.empty(),

    pub static fn init(): MachineEnvBuilder {
        return MachineEnvBuilder { env: MachineEnv.empty() };
    }

    pub fn addPreferred(*_, preg: PReg) {
        _.env.preferred_regs_by_class[preg.regClass().index()].add(preg);
    }

    pub fn addNonPreferred(*_, preg: PReg) {
        _.env.non_preferred_regs_by_class[preg.regClass().index()].add(preg);
    }

    pub fn setScratch(*_, rc: RegClass, preg: PReg) {
        _.env.scratch_by_class[rc.index()] = preg;
    }

    pub fn addFixedStackSlot(*_, alloc: std.mem.Allocator, preg: PReg): !void {
        if (_.env.fixed_stack_slots.buf.len == 0) {
            _.env.fixed_stack_slots.alloc = alloc;
        }
        try _.env.fixed_stack_slots.push(preg);
    }

    /// Create a standard test `MachineEnv` with `n_int` int regs, `n_float` float regs, `n_vec` vector regs.
    pub static fn standard(
        n_int_pref: usize,
        n_int_nonpref: usize,
        n_float_pref: usize,
        n_vec_pref: usize,
        with_scratch: bool,
    ): MachineEnv {
        let b = MachineEnvBuilder.init();
        let i: usize = 0;
        while (i < n_int_pref) : (i += 1) {
            b.addPreferred(PReg.new(i, RegClass.Int));
        }
        let j: usize = 0;
        while (j < n_int_nonpref) : (j += 1) {
            b.addNonPreferred(PReg.new(n_int_pref + j, RegClass.Int));
        }
        if (with_scratch) {
            b.setScratch(RegClass.Int, PReg.new(n_int_pref + n_int_nonpref, RegClass.Int));
        }

        i = 0;
        while (i < n_float_pref) : (i += 1) {
            b.addPreferred(PReg.new(i, RegClass.Float));
        }
        if (with_scratch) {
            b.setScratch(RegClass.Float, PReg.new(n_float_pref, RegClass.Float));
        }

        i = 0;
        while (i < n_vec_pref) : (i += 1) {
            b.addPreferred(PReg.new(i, RegClass.Vector));
        }
        if (with_scratch) {
            b.setScratch(RegClass.Vector, PReg.new(n_vec_pref, RegClass.Vector));
        }
        return b.env;
    }

    pub fn build(*_): MachineEnv {
        const out = _.env;
        _.env = MachineEnv.empty();
        return out;
    }
}

/// Serializable snapshot of a `(Function, MachineEnv)` pair.
pub struct SerializableFunction {
    pub machine_env: MachineEnv = MachineEnv.empty(),
    pub func: Func = Func.init(),

    pub static fn capture(alloc: std.mem.Allocator, f: Function, env: *const MachineEnv): !SerializableFunction {
        let cloned_env = try env.clone(alloc);
        errdefer cloned_env.deinit(alloc);
        let snap = try Func.fromFunction(alloc, f);
        return SerializableFunction {
            machine_env: cloned_env,
            func: snap,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.machine_env.deinit(alloc);
        _.func.deinit(alloc);
    }

    pub fn asFunction(*_): Function {
        return _.func.asFunction();
    }
}
