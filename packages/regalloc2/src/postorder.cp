// Fast iterative DFS postorder computation over a CFG.
// Ported from `crates.io/regalloc2@0.15.4/src/postorder.rs`.

const std = @import("std");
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
    visited_scratch: *std.ArrayListUnmanaged(bool),
    out: *std.ArrayListUnmanaged(Block),
): !RegAllocError {
    const num_blocks = func.numBlocks();
    const entry = func.entryBlock();

    let visited = try repopulateList(bool, visited_scratch, alloc, num_blocks, false);
    out.clearRetainingCapacity();

    if (entry.isInvalid() or entry.index() >= num_blocks) {
        return RegAllocError.bb(entry);
    }

    let stack = std.ArrayListUnmanaged(DfsFrame).empty;
    defer stack.deinit(alloc);

    visited[entry.index()] = true;
    try stack.append(alloc, DfsFrame {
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
                try stack.append(alloc, DfsFrame {
                    block: succ,
                    succs: func.blockSuccs(succ),
                    next_idx: 0,
                });
            }
        } else {
            const finished = stack.pop().?;
            try out.append(alloc, finished.block);
        }
    }

    return RegAllocError.ok();
}
