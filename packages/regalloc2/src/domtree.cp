// Cooper-Harvey-Kennedy iterative dominator tree computation.
// Ported from `crates.io/regalloc2@0.15.4/src/domtree.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { Block, repopulateList } from "./entity_index.cp";
import { Function } from "./types.cp";

fn mergeSets(
    idom: []const Block,
    block_to_rpo: []const u32?,
    node1_in: Block,
    node2_in: Block,
): Block {
    let node1 = node1_in;
    let node2 = node2_in;
    while (!node1.eql(node2)) {
        if (node1.isInvalid() or node2.isInvalid()) {
            return Block.invalid();
        }
        const rpo1 = block_to_rpo[node1.index()].?;
        const rpo2 = block_to_rpo[node2.index()].?;
        if (rpo1 > rpo2) {
            node1 = idom[node1.index()];
        } else if (rpo2 > rpo1) {
            node2 = idom[node2.index()];
        }
    }
    std.debug.assert(node1.eql(node2));
    return node1;
}

/// Compute immediate dominators (`idom`) for all reachable blocks in `func`.
pub fn calculateDomTree(
    alloc: std.mem.Allocator,
    func: Function,
    post_ord: []const Block,
    block_to_rpo_scratch: *ManagedVec<u32?>,
    out: *ManagedVec<Block>,
): !void {
    const num_blocks = func.numBlocks();
    const start = func.entryBlock();

    let block_to_rpo = try repopulateList(u32?, block_to_rpo_scratch, alloc, num_blocks, null);
    let rpo_idx: usize = 0;
    let rev_i: usize = post_ord.len;
    while (rev_i > 0) {
        rev_i -= 1;
        const blk = post_ord[rev_i];
        block_to_rpo[blk.index()] = @intCast(rpo_idx);
        rpo_idx += 1;
    }

    let idom = try repopulateList(Block, out, alloc, num_blocks, Block.invalid());
    if (start.isValid() and start.index() < num_blocks) {
        idom[start.index()] = start;
    }

    let changed = true;
    while (changed) {
        changed = false;
        let idx: usize = post_ord.len;
        while (idx > 0) {
            idx -= 1;
            const node = post_ord[idx];
            const rponum = block_to_rpo[node.index()].?;

            let parent = Block.invalid();
            const preds = func.blockPreds(node);
            for (pred of preds) {
                if (pred_rpo := block_to_rpo[pred.index()]) {
                    if (pred_rpo < rponum) {
                        parent = pred;
                        break;
                    }
                }
            }

            if (parent.isValid()) {
                for (pred of preds) {
                    if (pred.eql(parent)) {
                        continue;
                    }
                    if (idom[pred.index()].isInvalid()) {
                        continue;
                    }
                    parent = mergeSets(idom, block_to_rpo, parent, pred);
                }
            }

            if (parent.isValid() and !parent.eql(idom[node.index()])) {
                idom[node.index()] = parent;
                changed = true;
            }
        }
    }

    // Set start node's parent to invalid so `dominates()` terminates cleanly.
    if (start.isValid() and start.index() < num_blocks) {
        idom[start.index()] = Block.invalid();
    }
}

/// Returns `true` if block `a` dominates block `b` according to `idom`.
pub fn dominates(idom: []const Block, a: Block, b_in: Block): bool {
    let b = b_in;
    while (true) {
        if (a.eql(b)) {
            return true;
        }
        if (b.isInvalid()) {
            return false;
        }
        b = idom[b.index()];
    }
}

/// Container wrapper around a computed dominator tree.
pub struct DomTree {
    pub idom: ManagedVec<Block> = ManagedVec<Block>.init(std.heap.page_allocator);
    pub rpo_scratch: ManagedVec<u32?> = ManagedVec<u32?>.init(std.heap.page_allocator);

    pub static fn init(): DomTree {
        return DomTree {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.idom.deinit();
        _.rpo_scratch.deinit();
    }

    pub fn compute(*_, alloc: std.mem.Allocator, func: Function, post_ord: []const Block): !void {
        try calculateDomTree(alloc, func, post_ord, &_.rpo_scratch, &_.idom);
    }

    pub fn immediateDominator(block: Block): Block {
        if (block.index() >= _.idom.items.len) {
            return Block.invalid();
        }
        return _.idom.items[block.index()];
    }

    pub fn dominatesBlock(a: Block, b: Block): bool {
        return dominates(_.idom.items, a, b);
    }
}
