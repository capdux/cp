// Lightweight CFG analyses: postorder, block entry/exit points, critical-edge checks, loop depth.
// Ported from `crates.io/regalloc2@0.15.4/src/cfg.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";

import { Block, Inst, repopulateList } from "./entity_index.cp";
import { Function, ProgPoint, RegAllocError } from "./types.cp";
import { calculatePostorder } from "./postorder.cp";

/// Scratch buffers reused across `CFGInfo.init()` calls.
pub struct CFGInfoCtx {
    pub visited: ManagedVec<bool> = ManagedVec<bool>.init(std.heap.page_allocator);
    pub backedge: ManagedVec<u32> = ManagedVec<u32>.init(std.heap.page_allocator);

    pub static fn init(): CFGInfoCtx {
        return CFGInfoCtx {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.visited.deinit();
        _.backedge.deinit();
    }
}

/// Precomputed CFG metadata for a `Function`.
pub struct CFGInfo {
    /// Postorder traversal of reachable blocks.
    pub postorder: ManagedVec<Block> = ManagedVec<Block>.init(std.heap.page_allocator);
    /// For each instruction, the block it belongs to.
    pub insn_block: ManagedVec<Block> = ManagedVec<Block>.init(std.heap.page_allocator);
    /// For each block, the program point before its first instruction.
    pub block_entry: ManagedVec<ProgPoint> = ManagedVec<ProgPoint>.init(std.heap.page_allocator);
    /// For each block, the program point after its last instruction.
    pub block_exit: ManagedVec<ProgPoint> = ManagedVec<ProgPoint>.init(std.heap.page_allocator);
    /// Approximate loop nesting depth per block.
    pub approx_loop_depth: ManagedVec<u32> = ManagedVec<u32>.init(std.heap.page_allocator);
    /// Whether each block is marked cold.
    pub cold: ManagedVec<bool> = ManagedVec<bool>.init(std.heap.page_allocator);
    /// Whether any block in the function is cold.
    pub any_cold: bool = false;

    pub static fn empty(): CFGInfo {
        return CFGInfo {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.postorder.deinit();
        _.insn_block.deinit();
        _.block_entry.deinit();
        _.block_exit.deinit();
        _.approx_loop_depth.deinit();
        _.cold.deinit();
    }

    pub fn initFrom(*_, alloc: std.mem.Allocator, func: Function, ctx: *CFGInfoCtx): !RegAllocError {
        const nb = func.numBlocks();

        let po_err = try calculatePostorder(alloc, func, &ctx.visited, &_.postorder);
        if (!po_err.isOk()) {
            return po_err;
        }

        let insn_block = try repopulateList(Block, &_.insn_block, alloc, func.numInsts(), Block.invalid());
        let block_entry = try repopulateList(ProgPoint, &_.block_entry, alloc, nb, ProgPoint.before(Inst.invalid()));
        let block_exit = try repopulateList(ProgPoint, &_.block_exit, alloc, nb, ProgPoint.before(Inst.invalid()));
        let backedge = try repopulateList(u32, &ctx.backedge, alloc, nb * 2, 0);
        let backedge_in = backedge[0..nb];
        let backedge_out = backedge[nb .. nb * 2];
        let cold = try repopulateList(bool, &_.cold, alloc, nb, false);
        let any_cold = false;

        const entry_block = func.entryBlock();
        let b_idx: usize = 0;
        while (b_idx < nb) : (b_idx += 1) {
            const block = Block.new(b_idx);
            const range = func.blockInsns(block);
            if (range.len() == 0) {
                return RegAllocError.bb(block);
            }
            let it = range.iter();
            while (inst := it.next()) {
                insn_block[inst.index()] = block;
            }
            block_entry[b_idx] = ProgPoint.before(range.first());
            block_exit[b_idx] = ProgPoint.after(range.last());
            const block_is_cold = func.isBlockCold(block);
            cold[b_idx] = block_is_cold;
            any_cold = any_cold or block_is_cold;

            // Check critical edge condition: if a block has >1 predecessor (counting entry),
            // each predecessor must have at most 1 successor.
            const preds = func.blockPreds(block);
            const pred_count = preds.len + (if (block.eql(entry_block)) @as(usize, 1) else @as(usize, 0));
            if (pred_count > 1) {
                for (pred of preds) {
                    if (func.blockSuccs(pred).len > 1) {
                        return RegAllocError.critEdge(pred, block);
                    }
                }
            }

            // Check branch-arg condition: if any successor has >1 predecessor, the terminating
            // branch cannot have non-blockparam operands.
            let require_no_branch_args = false;
            const succs = func.blockSuccs(block);
            for (succ of succs) {
                const succ_preds = func.blockPreds(succ).len + (if (succ.eql(entry_block)) @as(usize, 1) else @as(usize, 0));
                if (succ_preds > 1) {
                    require_no_branch_args = true;
                    break;
                }
            }
            if (require_no_branch_args) {
                const last = range.last();
                if (func.instOperands(last).len > 0) {
                    return RegAllocError.disallowedBranchArg(last);
                }
            }

            for (succ of succs) {
                if (succ.index() <= b_idx) {
                    backedge_in[succ.index()] += 1;
                    backedge_out[b_idx] += 1;
                }
            }
        }

        _.any_cold = any_cold;

        _.approx_loop_depth.clearRetainingCapacity();
        if (_.approx_loop_depth.buf.len == 0) {
            _.approx_loop_depth.alloc = alloc;
        }
        try _.approx_loop_depth.reserve(nb);
        let backedge_stack = ManagedVec<u32>.init(alloc);

        let cur_depth: u32 = 0;
        let bi: usize = 0;
        while (bi < nb) : (bi += 1) {
            if (backedge_in[bi] > 0) {
                cur_depth += 1;
                try backedge_stack.push(backedge_in[bi]);
            }
            _.approx_loop_depth.appendAssumeCapacity(cur_depth);

            while (backedge_stack.items.len > 0 and backedge_out[bi] > 0) {
                backedge_out[bi] -= 1;
                const top = backedge_stack.items.len - 1;
                backedge_stack.items[top] -= 1;
                if (backedge_stack.items[top] == 0) {
                    cur_depth -= 1;
                    * = backedge_stack.pop();
                }
            }
        }

        return RegAllocError.ok();
    }

    /// Loop depth used for weighing spill costs in `block` (0 for cold blocks).
    pub fn spillWeightLoopDepth(block: Block): u32 {
        if (_.cold.items[block.index()]) {
            return 0;
        }
        return _.approx_loop_depth.items[block.index()];
    }
}
