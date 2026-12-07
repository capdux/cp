// FST structural introspection, Graphviz DOT export, integrity verification, and key-extremum queries.
const std = @import("std");
import { FstError } from "./error.cp";
import { CompiledAddr, EMPTY_ADDRESS, NONE_ADDRESS, Output } from "./types.cp";
import { Node, StateKind, TRANS_INDEX_THRESHOLD } from "./node.cp";
import { RawFst } from "./raw_fst.cp";

/// Structural and compression statistics for a compiled binary FST.
pub struct FstStats {
    pub key_count: usize,
    pub byte_size: usize,
    pub unique_nodes: usize,
    pub total_transitions: usize,
    pub final_nodes: usize,
    pub one_trans_next_nodes: usize,
    pub one_trans_nodes: usize,
    pub any_trans_nodes: usize,
    pub indexed_nodes: usize,
    pub empty_final_refs: usize,
    pub max_depth: usize,

    /// Average bytes per stored key multiplied by 100 (for integer fixed-point reporting).
    pub fn bytesPerKeyX100(): usize {
        if (_.key_count == 0) return 0;
        return (_.byte_size * 100) / _.key_count;
    }

    /// Average transitions per unique node multiplied by 100.
    pub fn avgTransitionsX100(): usize {
        if (_.unique_nodes == 0) return 0;
        return (_.total_transitions * 100) / _.unique_nodes;
    }
}

struct VisitEntry {
    addr: CompiledAddr,
    depth: usize,
}

/// Traverses all reachable nodes in `fst` (deduplicating shared suffix nodes) and computes `FstStats`.
pub fn computeStats(fst: RawFst, alloc: std.mem.Allocator): !FstStats {
    let stats = FstStats {
        key_count: fst.len(),
        byte_size: fst.size(),
        unique_nodes: 0,
        total_transitions: 0,
        final_nodes: 0,
        one_trans_next_nodes: 0,
        one_trans_nodes: 0,
        any_trans_nodes: 0,
        indexed_nodes: 0,
        empty_final_refs: 0,
        max_depth: 0,
    };
    if (fst.isEmpty()) return stats;

    let visited: std.AutoHashMapUnmanaged(CompiledAddr, void) = .empty;
    defer visited.deinit(alloc);
    let stack: std.ArrayListUnmanaged(VisitEntry) = .empty;
    defer stack.deinit(alloc);

    try stack.append(alloc, VisitEntry { addr: fst.rootAddr(), depth: 0 });
    while (stack.items.len > 0) {
        const cur = stack.pop().?;
        if (cur.depth > stats.max_depth) stats.max_depth = cur.depth;
        if (cur.addr == EMPTY_ADDRESS) {
            stats.empty_final_refs += 1;
            continue;
        }
        if (visited.contains(cur.addr)) continue;
        try visited.put(alloc, cur.addr, {});

        const n = fst.node(cur.addr);
        stats.unique_nodes += 1;
        stats.total_transitions += n.len();
        if (n.isFinal()) stats.final_nodes += 1;
        switch (n.state.kind) {
            .OneTransNext => stats.one_trans_next_nodes += 1,
            .OneTrans => stats.one_trans_nodes += 1,
            .AnyTrans => {
                stats.any_trans_nodes += 1;
                if (n.len() > TRANS_INDEX_THRESHOLD) stats.indexed_nodes += 1;
            },
            .EmptyFinal => {},
        }
        for (i of 0..n.len()) {
            const target = n.transitionAddr(i);
            try stack.append(alloc, VisitEntry { addr: target, depth: cur.depth + 1 });
        }
    }
    return stats;
}

/// Returns the lexicographically smallest key in `fst` in O(depth) time (no full scan).
pub fn minKey(fst: RawFst, alloc: std.mem.Allocator): !([]u8)? {
    if (fst.isEmpty()) return null;
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    let cur = fst.root();
    while (!cur.isFinal()) {
        if (cur.len() == 0) break;
        const t = cur.transition(0);
        try out.append(alloc, t.inp);
        cur = fst.node(t.addr);
    }
    return try out.toOwnedSlice(alloc);
}

/// Returns the lexicographically largest key in `fst` in O(depth) time (no full scan).
pub fn maxKey(fst: RawFst, alloc: std.mem.Allocator): !([]u8)? {
    if (fst.isEmpty()) return null;
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    let cur = fst.root();
    while (cur.len() > 0) {
        const t = cur.transition(cur.len() - 1);
        try out.append(alloc, t.inp);
        cur = fst.node(t.addr);
    }
    return try out.toOwnedSlice(alloc);
}

/// Computes the longest common prefix shared by EVERY key in `fst` in O(prefix_len) time.
pub fn longestCommonPrefix(fst: RawFst, alloc: std.mem.Allocator): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    if (fst.isEmpty()) return try out.toOwnedSlice(alloc);

    let cur = fst.root();
    while (!cur.isFinal() && cur.len() == 1) {
        const t = cur.transition(0);
        try out.append(alloc, t.inp);
        cur = fst.node(t.addr);
    }
    return try out.toOwnedSlice(alloc);
}

/// Counts keys in `fst` that start with `prefix` by descending to the prefix node in O(prefix.len)
/// and traversing only the matching subtrie.
pub fn countWithPrefix(fst: RawFst, prefix: []const u8, alloc: std.mem.Allocator): !usize {
    if (fst.isEmpty()) return 0;
    let cur = fst.root();
    for (i of 0..prefix.len) {
        const ti = cur.findInput(prefix[i]) orelse return 0;
        cur = fst.node(cur.transitionAddr(ti));
    }
    // Memoized path count from `cur` to all final states
    let memo: std.AutoHashMapUnmanaged(CompiledAddr, usize) = .empty;
    defer memo.deinit(alloc);
    return countPathsFrom(fst, cur.addr(), &memo, alloc);
}

fn countPathsFrom(
    fst: RawFst,
    node_addr: CompiledAddr,
    memo: *std.AutoHashMapUnmanaged(CompiledAddr, usize),
    alloc: std.mem.Allocator,
): !usize {
    if (node_addr == EMPTY_ADDRESS) return 1;
    if (cached := memo.get(node_addr)) return cached;
    const n = fst.node(node_addr);
    let total: usize = if (n.isFinal()) 1 else 0;
    for (i of 0..n.len()) {
        total += try countPathsFrom(fst, n.transitionAddr(i), memo, alloc);
    }
    try memo.put(alloc, node_addr, total);
    return total;
}

/// Verifies full FST structural integrity: CRC32C checksum, strictly ascending transitions per node,
/// valid transition addresses, and exact key count match.
pub fn validateIntegrity(fst: RawFst, alloc: std.mem.Allocator): !void {
    try fst.verify();
    if (fst.isEmpty()) return;

    let visited: std.AutoHashMapUnmanaged(CompiledAddr, void) = .empty;
    defer visited.deinit(alloc);
    let stack: std.ArrayListUnmanaged(CompiledAddr) = .empty;
    defer stack.deinit(alloc);

    try stack.append(alloc, fst.rootAddr());
    while (stack.items.len > 0) {
        const a = stack.pop().?;
        if (a == EMPTY_ADDRESS) continue;
        if (a >= fst.data.len - 20) return FstError.FormatInvalid;
        if (visited.contains(a)) continue;
        try visited.put(alloc, a, {});

        const n = fst.node(a);
        let prev_inp: u8 = 0;
        for (i of 0..n.len()) {
            const t = n.transition(i);
            if (i > 0 && t.inp <= prev_inp) return FstError.FormatInvalid;
            prev_inp = t.inp;
            if (t.addr != EMPTY_ADDRESS && t.addr >= a) return FstError.FormatInvalid;
            try stack.append(alloc, t.addr);
        }
    }

    // Verify exact path count matches header key_count
    let memo: std.AutoHashMapUnmanaged(CompiledAddr, usize) = .empty;
    defer memo.deinit(alloc);
    const counted = try countPathsFrom(fst, fst.rootAddr(), &memo, alloc);
    if (counted != fst.len()) return FstError.FormatInvalid;
}

/// Exports the FST graph structure in Graphviz DOT format into `out`.
pub fn exportDot(fst: RawFst, out: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator): !void {
    try out.appendSlice(alloc, "digraph fst {\n  rankdir=LR;\n");
    if (fst.isEmpty()) {
        try out.appendSlice(alloc, "}\n");
        return;
    }

    let visited: std.AutoHashMapUnmanaged(CompiledAddr, void) = .empty;
    defer visited.deinit(alloc);
    let stack: std.ArrayListUnmanaged(CompiledAddr) = .empty;
    defer stack.deinit(alloc);

    try stack.append(alloc, fst.rootAddr());
    let line_buf: [128]u8 = undefined;
    while (stack.items.len > 0) {
        const a = stack.pop().?;
        if (visited.contains(a)) continue;
        try visited.put(alloc, a, {});

        const n = fst.node(a);
        const shape: []const u8 = if (n.isFinal()) "doublecircle" else "circle";
        const node_line = std.fmt.bufPrint(&line_buf, "  n{d} [shape={s}];\n", .{ a, shape }) catch unreachable;
        try out.appendSlice(alloc, node_line);

        for (i of 0..n.len()) {
            const t = n.transition(i);
            const edge_line = if (t.out.val == 0)
                (std.fmt.bufPrint(&line_buf, "  n{d} -> n{d} [label=\"0x{x:0>2}\"];\n", .{ a, t.addr, t.inp }) catch unreachable)
            else
                (std.fmt.bufPrint(&line_buf, "  n{d} -> n{d} [label=\"0x{x:0>2}/{d}\"];\n", .{ a, t.addr, t.inp, t.out.val }) catch unreachable);
            try out.appendSlice(alloc, edge_line);
            try stack.append(alloc, t.addr);
        }
    }
    try out.appendSlice(alloc, "}\n");
}
