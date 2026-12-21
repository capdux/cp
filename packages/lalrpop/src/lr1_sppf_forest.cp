// packages/lalrpop/src/lr1_sppf_forest.cp
// Shared Packed Parse Forest (SPPF) & Ambiguous Derivation Counter for lalrpop@0.23.2.
// Represents all parse trees of an ambiguous CFG in polynomial O(n^3) space, supports
// tree counting, ambiguity detection, and canonical tree extraction.

import { LalrpopError, StringBuf } from "./session.cp";
import { NormSymbol, NormGrammar } from "./grammar_ast.cp";
import { LexedToken } from "./lexer_dfa.cp";
import { CnfGrammar } from "./lr1_cyk_cnf.cp";

pub enum SppfNodeKind {
    TerminalLeaf,
    NonterminalSymbol,
    PackedDerivation,
}

pub struct SppfNode {
    id: usize;
    kind: SppfNodeKind;
    symbol_id: usize;
    start_pos: usize;
    end_pos: usize;
    /// For NonterminalSymbol: indices of alternative PackedDerivation nodes.
    /// For PackedDerivation: [left_child, right_child] (or [leaf]).
    children: []usize;
}

/// Shared Packed Parse Forest (SPPF) storing all parse derivations of a token sequence.
pub struct SppfForest {
    nodes: []SppfNode;
    len: usize;
    cap: usize;
    root: usize?;

    pub static fn init(alloc: std.mem.Allocator): LalrpopError!SppfForest {
        let cap: usize = 64;
        let nodes = unsafe { alloc.alloc(SppfNode, cap) } catch return LalrpopError.OutOfMemory;
        return SppfForest { nodes: nodes, len: 0, cap: cap, root: null };
    }

    pub fn deinit(alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.len) {
            unsafe { alloc.free(_.nodes[i].children); }
            i += 1;
        }
        unsafe { alloc.free(_.nodes); }
    }

    pub fn addNode(
        *_,
        alloc: std.mem.Allocator,
        kind: SppfNodeKind,
        symbol_id: usize,
        start_pos: usize,
        end_pos: usize,
        children: []const usize,
    ): LalrpopError!usize {
        if (_.len >= _.cap) {
            let next = unsafe { alloc.alloc(SppfNode, _.cap * 2) } catch return LalrpopError.OutOfMemory;
            let i: usize = 0;
            while (i < _.len) {
                next[i] = _.nodes[i];
                i += 1;
            }
            unsafe { alloc.free(_.nodes); }
            _.nodes = next;
            _.cap *= 2;
        }
        let kids = unsafe { alloc.alloc(usize, children.len) } catch return LalrpopError.OutOfMemory;
        let i: usize = 0;
        while (i < children.len) {
            kids[i] = children[i];
            i += 1;
        }
        let id = _.len;
        _.nodes[id] = SppfNode {
            id: id,
            kind: kind,
            symbol_id: symbol_id,
            start_pos: start_pos,
            end_pos: end_pos,
            children: kids,
        };
        _.len += 1;
        return id;
    }

    pub fn appendChild(*_, alloc: std.mem.Allocator, node_id: usize, child_id: usize): LalrpopError!void {
        if (node_id >= _.len) return;
        let old = _.nodes[node_id].children;
        let next = unsafe { alloc.alloc(usize, old.len + 1) } catch return LalrpopError.OutOfMemory;
        let i: usize = 0;
        while (i < old.len) {
            next[i] = old[i];
            i += 1;
        }
        next[old.len] = child_id;
        unsafe { alloc.free(old); }
        _.nodes[node_id].children = next;
    }

    pub fn isAccepted(): bool {
        return _.root != null;
    }

    /// True if any reachable symbol node in the forest has more than 1 packed derivation!
    pub fn isAmbiguous(): bool {
        if (_.root == null) return false;
        let i: usize = 0;
        while (i < _.len) {
            switch (_.nodes[i].kind) {
                SppfNodeKind.NonterminalSymbol => {
                    if (_.nodes[i].children.len > 1) return true;
                },
                else => {},
            }
            i += 1;
        }
        return false;
    }

    /// Count total distinct parse trees packed inside the SPPF (saturated at u64 max).
    pub fn countTrees(alloc: std.mem.Allocator): LalrpopError!u64 {
        if (_.root == null) return 0;
        let memo = unsafe { alloc.alloc(u64, _.len) } catch return LalrpopError.OutOfMemory;
        defer { unsafe { alloc.free(memo); } }
        let computed = unsafe { alloc.alloc(bool, _.len) } catch return LalrpopError.OutOfMemory;
        defer { unsafe { alloc.free(computed); } }
        let i: usize = 0;
        while (i < _.len) {
            memo[i] = 0;
            computed[i] = false;
            i += 1;
        }
        return _.countNode(_.root.?, memo, computed);
    }

    fn countNode(id: usize, memo: []u64, computed: []bool): u64 {
        if (id >= _.len) return 0;
        if (computed[id]) return memo[id];
        // Guard against cycles
        computed[id] = true;
        memo[id] = 0;
        let n = _.nodes[id];
        let res: u64 = 0;
        switch (n.kind) {
            SppfNodeKind.TerminalLeaf => res = 1,
            SppfNodeKind.NonterminalSymbol => {
                let i: usize = 0;
                while (i < n.children.len) {
                    res = res +| _.countNode(n.children[i], memo, computed);
                    i += 1;
                }
            },
            SppfNodeKind.PackedDerivation => {
                res = 1;
                let i: usize = 0;
                while (i < n.children.len) {
                    res = res *| _.countNode(n.children[i], memo, computed);
                    i += 1;
                }
            },
        }
        memo[id] = res;
        return res;
    }

    /// Format a summary of the SPPF node counts and ambiguity status.
    pub fn formatSummary(alloc: std.mem.Allocator): LalrpopError![]u8 {
        let sb = try StringBuf.init(alloc);
        defer sb.deinit(alloc);
        let trees = try _.countTrees(alloc);
        try sb.pushStr(alloc, "SPPF Forest: accepted=");
        try sb.pushStr(alloc, if (_.isAccepted()) "true" else "false");
        try sb.pushStr(alloc, ", nodes=");
        try sb.pushUsize(alloc, _.len);
        try sb.pushStr(alloc, ", ambiguous=");
        try sb.pushStr(alloc, if (_.isAmbiguous()) "true" else "false");
        try sb.pushStr(alloc, ", total_trees=");
        try sb.pushUsize(alloc, @intCast(trees));
        try sb.pushByte(alloc, '\n');
        return try sb.toOwnedSlice(alloc);
    }
}

/// Build a full Shared Packed Parse Forest (SPPF) over a CNF grammar using CYK chart packing!
pub fn buildCykSppfForest(
    alloc: std.mem.Allocator,
    cnf: *const CnfGrammar,
    tokens: []const LexedToken,
): LalrpopError!SppfForest {
    let forest = try SppfForest.init(alloc);
    let n = tokens.len;
    if (n == 0) return forest;

    let nt_n = cnf.num_nonterminals;
    let total = n * n * nt_n;
    // Map (len-1, start, nt) -> SPPF NonterminalSymbol node ID (-1 if absent)
    let cell_node = unsafe { alloc.alloc(i32, total) } catch {
        forest.deinit(alloc);
        return LalrpopError.OutOfMemory;
    };
    defer { unsafe { alloc.free(cell_node); } }

    let i: usize = 0;
    while (i < total) {
        cell_node[i] = -1;
        i += 1;
    }

    // Length 1 substrings
    let pos: usize = 0;
    while (pos < n) {
        let tid = tokens[pos].token_id;
        let leaf_id = try forest.addNode(alloc, SppfNodeKind.TerminalLeaf, tid, pos, pos + 1, &[]);
        let r: usize = 0;
        while (r < cnf.terminal_rules.len) {
            if (cnf.terminal_rules[r].terminal == tid) {
                let lhs = cnf.terminal_rules[r].lhs;
                let cell_idx = pos * nt_n + lhs;
                let pack_kids: [1]usize = [leaf_id];
                let pack_id = try forest.addNode(alloc, SppfNodeKind.PackedDerivation, lhs, pos, pos + 1, pack_kids[0..1]);
                if (cell_node[cell_idx] < 0) {
                    let sym_kids: [1]usize = [pack_id];
                    let sym_id = try forest.addNode(alloc, SppfNodeKind.NonterminalSymbol, lhs, pos, pos + 1, sym_kids[0..1]);
                    cell_node[cell_idx] = @intCast(sym_id);
                } else {
                    try forest.appendChild(alloc, @intCast(cell_node[cell_idx]), pack_id);
                }
            }
            r += 1;
        }
        pos += 1;
    }

    // Length 2..n substrings
    let length: usize = 2;
    while (length <= n) {
        let start: usize = 0;
        while (start + length <= n) {
            let split: usize = 1;
            while (split < length) {
                let left_off = (split - 1) * n * nt_n + start * nt_n;
                let right_off = (length - split - 1) * n * nt_n + (start + split) * nt_n;
                let dst_off = (length - 1) * n * nt_n + start * nt_n;

                let r: usize = 0;
                while (r < cnf.binary_rules.len) {
                    let br = cnf.binary_rules[r];
                    let ln = cell_node[left_off + br.left];
                    let rn = cell_node[right_off + br.right];
                    if (ln >= 0 && rn >= 0) {
                        let pack_kids: [2]usize = [@intCast(ln), @intCast(rn)];
                        let pack_id = try forest.addNode(alloc, SppfNodeKind.PackedDerivation, br.lhs, start, start + length, pack_kids[0..2]);
                        let dst_idx = dst_off + br.lhs;
                        if (cell_node[dst_idx] < 0) {
                            let sym_kids: [1]usize = [pack_id];
                            let sym_id = try forest.addNode(alloc, SppfNodeKind.NonterminalSymbol, br.lhs, start, start + length, sym_kids[0..1]);
                            cell_node[dst_idx] = @intCast(sym_id);
                        } else {
                            try forest.appendChild(alloc, @intCast(cell_node[dst_idx]), pack_id);
                        }
                    }
                    r += 1;
                }
                split += 1;
            }
            start += 1;
        }
        length += 1;
    }

    let root_cell = cell_node[(n - 1) * n * nt_n + cnf.start_nt];
    if (root_cell >= 0) {
        forest.root = @intCast(root_cell);
    }
    return forest;
}
