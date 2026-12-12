// SSA validity checker verifying single definitions, dominance, block terminators, and branch args.
// Ported from `crates.io/regalloc2@0.15.4/src/ssa.rs`.

const std = @import("std");
import { Block, Inst } from "./entity_index.cp";
import { Function, OperandKind, RegAllocError, VOID_UNIT, VReg } from "./types.cp";
import { CFGInfo } from "./cfg.cp";
import { DomTree } from "./domtree.cp";

/// Validate that `func` obeys all SSA and CFG structural invariants required by `regalloc2`.
pub fn validateSsa(
    alloc: std.mem.Allocator,
    func: Function,
    cfginfo: *const CFGInfo,
): !RegAllocError {
    let domtree = DomTree.init();
    defer domtree.deinit(alloc);
    try domtree.compute(alloc, func, cfginfo.postorder.items);

    const num_vregs = func.numVregs();
    const num_blocks = func.numBlocks();

    let defined_in = std.ArrayListUnmanaged(Block).empty;
    defer defined_in.deinit(alloc);
    try defined_in.ensureTotalCapacity(alloc, num_vregs);
    defined_in.items.len = num_vregs;
    @memset(defined_in.items, Block.invalid());

    // 1. Check that every block param and instruction def defines each VReg at most once.
    let b_idx: usize = 0;
    while (b_idx < num_blocks) : (b_idx += 1) {
        const block = Block.new(b_idx);
        for (param of func.blockParams(block)) {
            if (param.vreg() >= defined_in.items.len) {
                return RegAllocError.ssa(param, Inst.invalid());
            }
            if (defined_in.items[param.vreg()].isValid()) {
                return RegAllocError.ssa(param, Inst.invalid());
            }
            defined_in.items[param.vreg()] = block;
        }
        const range = func.blockInsns(block);
        let it = range.iter();
        while (inst := it.next()) {
            const allow_multi = func.allowMultipleVregDefs();
            let inst_defs = std.AutoHashMapUnmanaged(u32, void).empty;
            defer inst_defs.deinit(alloc);

            for (op of func.instOperands(inst)) {
                if (op.kind() == OperandKind.Def) {
                    const vr = op.vreg();
                    if (vr.vreg() >= defined_in.items.len) {
                        return RegAllocError.ssa(vr, inst);
                    }
                    if (defined_in.items[vr.vreg()].isValid()) {
                        if (!(allow_multi and inst_defs.contains(vr.bits))) {
                            return RegAllocError.ssa(vr, inst);
                        }
                    } else {
                        defined_in.items[vr.vreg()] = block;
                    }
                    if (allow_multi) {
                        try inst_defs.put(alloc, vr.bits, VOID_UNIT);
                    }
                }
            }
        }
    }

    // 2. Check that every use is dominated by its definition (either earlier in same block or in dominating block).
    let local = std.AutoHashMapUnmanaged(u32, void).empty;
    defer local.deinit(alloc);

    b_idx = 0;
    while (b_idx < num_blocks) : (b_idx += 1) {
        const block = Block.new(b_idx);
        local.clearRetainingCapacity();
        for (param of func.blockParams(block)) {
            try local.put(alloc, param.bits, VOID_UNIT);
        }

        const range = func.blockInsns(block);
        let it = range.iter();
        while (iix := it.next()) {
            const operands = func.instOperands(iix);
            for (op of operands) {
                if (op.asFixedNonallocatable() != null) {
                    continue;
                }
                if (op.kind() == OperandKind.Use) {
                    const vr = op.vreg();
                    if (vr.vreg() >= defined_in.items.len) {
                        return RegAllocError.ssa(vr, iix);
                    }
                    const def_block = defined_in.items[vr.vreg()];
                    const okay = def_block.isValid() and (if (def_block.eql(block))
                        local.contains(vr.bits)
                    else
                        domtree.dominatesBlock(def_block, block));
                    if (!okay) {
                        return RegAllocError.ssa(vr, iix);
                    }
                }
            }

            // Record defs only after uses of the same instruction have been validated.
            for (op of operands) {
                if (op.kind() == OperandKind.Def) {
                    try local.put(alloc, op.vreg().bits, VOID_UNIT);
                }
            }
        }
    }

    // 3. Check block terminators and branch blockparam arities.
    b_idx = 0;
    while (b_idx < num_blocks) : (b_idx += 1) {
        const block = Block.new(b_idx);
        const insns = func.blockInsns(block);
        if (insns.len() == 0) {
            return RegAllocError.bb(block);
        }
        const last_inst = insns.last();
        let it = insns.iter();
        while (insn := it.next()) {
            if (insn.eql(last_inst)) {
                if (!(func.isBranch(insn) or func.isRet(insn))) {
                    return RegAllocError.bb(block);
                }
                if (func.isBranch(insn)) {
                    const succs = func.blockSuccs(block);
                    let si: usize = 0;
                    while (si < succs.len) : (si += 1) {
                        const succ = succs[si];
                        const bp_in = func.blockParams(succ);
                        const bp_out = func.branchBlockparams(block, insn, si);
                        if (bp_in.len != bp_out.len) {
                            return RegAllocError.branch(insn);
                        }
                    }
                }
            } else {
                if (func.isBranch(insn) or func.isRet(insn)) {
                    return RegAllocError.bb(block);
                }
            }
        }
    }

    // 4. Entry block must not have block parameters.
    const entry = func.entryBlock();
    if (func.blockParams(entry).len > 0) {
        return RegAllocError.bb(entry);
    }

    return RegAllocError.ok();
}
