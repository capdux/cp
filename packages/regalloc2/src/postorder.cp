// Fast iterative DFS postorder computation over a CFG.
// Ported from `crates.io/regalloc2@0.15.4/src/postorder.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { Block, repopulateList } from "./entity_index.cp";
import { Function, RegAllocError } from "./types.cp";

struct DfsFrame {
    block: Block,
    succs: []const Block,
    next_idx: usize,
}

/// Compute postorder traversal of reachable blocks starting from `entry`.
pub fn calculatePostorder(
    alloc: std.mem.Allocator,
    func: Function,
    visited_scratch: anytype,
    out: anytype,
): !RegAllocError {
    const num_blocks = func.numBlocks();
    const entry = func.entryBlock();

    let out_p = out;
    let visited = try repopulateList(bool, visited_scratch, alloc, num_blocks, false);
    out_p.clearRetainingCapacity();
    if (@hasField(@TypeOf(out_p.*), "buf")) {
        if (out_p.buf.len == 0) {
            out_p.alloc = alloc;
        }
    }

    if (entry.isInvalid() or entry.index() >= num_blocks) {
        return RegAllocError.bb(entry);
    }

    let stack = ManagedVec<DfsFrame>.init(alloc);

    visited[entry.index()] = true;
    try stack.push(DfsFrame {
        block: entry,
        succs: func.blockSuccs(entry),
        next_idx: 0,
    });

    while (stack.items.len > 0) {
        const top_idx = stack.items.len - 1;
        if (stack.items[top_idx].next_idx < stack.items[top_idx].succs.len) {
            const succ = stack.items[top_idx].succs[stack.items[top_idx].next_idx];
            stack.items[top_idx].next_idx += 1;
            if (succ.isInvalid() or succ.index() >= num_blocks) {
                return RegAllocError.bb(succ);
            }
            if (!visited[succ.index()]) {
                visited[succ.index()] = true;
                try stack.push(DfsFrame {
                    block: succ,
                    succs: func.blockSuccs(succ),
                    next_idx: 0,
                });
            }
        } else {
            const finished = stack.pop().?;
            if (@hasDecl(@TypeOf(out_p.*), "push")) {
                try out_p.push(finished.block);
            } else {
                try out_p.append(alloc, finished.block);
            }
        }
    }

    return RegAllocError.ok();
}
