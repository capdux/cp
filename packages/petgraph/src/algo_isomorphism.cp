// Source: crates.io/petgraph (https://github.com/petgraph/petgraph)
// VF2 graph and subgraph isomorphism engine (petgraph::algo::isomorphism).
// Provides NodeMatcher, EdgeMatcher, Vf2State, is_isomorphic, is_isomorphic_matching,
// is_isomorphic_subgraph, is_isomorphic_subgraph_matching, subgraph_isomorphisms_iter,
// and migrated field!, r_succ!, r_pred!, edge_feasibility! macros.

import { Direction, FixedBitSet } from "./core.cp";
import { AdjView } from "./visit_traits.cp";
import { AdjacencyMatrix } from "./visit_traversal.cp";

const FEATURE_STD: bool = true;

/// Unmapped sentinel in VF2 mapping arrays.
pub const VF2_UNMAPPED: usize = 0xffffffffffffffff;

/// Semantic node matching trait (`algo::isomorphism::NodeMatcher`).
pub trait NodeMatcher {
    /// Return `true` if `node_a` in `g0` semantically matches `node_b` in `g1`.
    fn match_nodes(node_a: usize, node_b: usize): bool;
    /// Return `true` if semantic node matching is enabled.
    fn is_node_matcher_enabled(): bool;
}

/// Semantic edge matching trait (`algo::isomorphism::EdgeMatcher`).
pub trait EdgeMatcher {
    /// Return `true` if edge `(src0, dst0)` in `g0` semantically matches `(src1, dst1)` in `g1`.
    fn match_edges(src0: usize, dst0: usize, src1: usize, dst1: usize): bool;
    /// Return `true` if semantic edge matching is enabled.
    fn is_edge_matcher_enabled(): bool;
}

/// Default structural-only matcher (ignores node/edge weights) (`NoSemanticMatch`).
@[Copy, Clone, Debug]
pub struct NoSemanticMatch {
    /// Zero-sized marker payload.
    pub _marker: u8 = 0;
}

impl NodeMatcher for NoSemanticMatch {
    fn match_nodes(node_a: usize, node_b: usize): bool {
        * = node_a;
        * = node_b;
        return true;
    }

    fn is_node_matcher_enabled(): bool {
        return false;
    }
}

impl EdgeMatcher for NoSemanticMatch {
    fn match_edges(src0: usize, dst0: usize, src1: usize, dst1: usize): bool {
        * = src0;
        * = dst0;
        * = src1;
        * = dst1;
        return true;
    }

    fn is_edge_matcher_enabled(): bool {
        return false;
    }
}

/// Label-equality semantic node matcher comparing integer labels on `g0` and `g1`.
@[Clone, Debug]
pub struct LabelNodeMatcher {
    /// Node labels for graph 0.
    pub labels0: []i64;
    /// Node labels for graph 1.
    pub labels1: []i64;

    /// Construct a new `LabelNodeMatcher`.
    pub static fn new(labels0: []i64, labels1: []i64): LabelNodeMatcher {
        return LabelNodeMatcher{ labels0: labels0, labels1: labels1 };
    }
}

impl NodeMatcher for LabelNodeMatcher {
    fn match_nodes(node_a: usize, node_b: usize): bool {
        if (node_a >= _.labels0.len || node_b >= _.labels1.len) {
            return false;
        }
        return _.labels0[node_a] == _.labels1[node_b];
    }

    fn is_node_matcher_enabled(): bool {
        return true;
    }
}

/// Candidate pair `(n0, n1)` proposed by VF2 search.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct Vf2Candidate {
    /// Node in `g0`.
    pub n0: usize;
    /// Node in `g1`.
    pub n1: usize;
}

/// Internal per-graph VF2 matching state (`algo::isomorphism::Vf2State`).
@[Clone, Debug]
pub struct Vf2State {
    /// Underlying graph view.
    pub graph: AdjView;
    /// Precomputed O(1) adjacency matrix.
    pub adj_matrix: AdjacencyMatrix;
    /// `mapping[u]` = matched node in the other graph, or `VF2_UNMAPPED`.
    pub mapping: []usize;
    /// Generation (> 0) at which node `u` entered the outgoing terminal set `T_out`.
    pub out_gen: []usize;
    /// Generation (> 0) at which node `u` entered the incoming terminal set `T_in`.
    pub in_gen: []usize;
    /// Number of nodes currently in `T_out` (unmapped with outgoing edge from mapped set).
    pub out_size: usize = 0;
    /// Number of nodes currently in `T_in` (unmapped with incoming edge to mapped set).
    pub in_size: usize = 0;
    /// Current search depth / generation counter.
    pub generation: usize = 0;
    /// Number of nodes in this graph.
    pub n_nodes: usize = 0;

    /// Initialize a `Vf2State` for `g`.
    pub static fn new(g: AdjView): Vf2State {
        let n = g.node_bound_val;
        let map: []usize = [];
        let og: []usize = [];
        let ig: []usize = [];
        let i: usize = 0;
        while (i < n) {
            map.push(VF2_UNMAPPED);
            og.push(0);
            ig.push(0);
            i += 1;
        }
        return Vf2State{
            graph: g,
            adj_matrix: AdjacencyMatrix.from_adj_view(g),
            mapping: map,
            out_gen: og,
            in_gen: ig,
            out_size: 0,
            in_size: 0,
            generation: 0,
            n_nodes: n,
        };
    }

    /// Return `true` if every node in this graph has been mapped.
    pub fn is_complete(): bool {
        return _.generation == _.n_nodes;
    }

    /// Push a newly mapped node `from_node -> to_node` into the VF2 state.
    pub fn push_mapping(*_, from_node: usize, to_node: usize) {
        _.generation += 1;
        let gen = _.generation;
        _.mapping[from_node] = to_node;

        if (_.out_gen[from_node] > 0) {
            _.out_size -= 1;
        }
        if (_.in_gen[from_node] > 0) {
            _.in_size -= 1;
        }

        // Update outgoing terminal set `T_out`.
        let out_n = _.graph.neighbors(from_node);
        let i: usize = 0;
        while (i < out_n.len) {
            let v = out_n[i];
            if (v < _.n_nodes && _.mapping[v] == VF2_UNMAPPED && _.out_gen[v] == 0) {
                _.out_gen[v] = gen;
                _.out_size += 1;
            }
            i += 1;
        }

        // Update incoming terminal set `T_in` (for directed graphs).
        if (_.graph.directed) {
            let in_n = _.graph.incoming_neighbors(from_node);
            let j: usize = 0;
            while (j < in_n.len) {
                let p = in_n[j];
                if (p < _.n_nodes && _.mapping[p] == VF2_UNMAPPED && _.in_gen[p] == 0) {
                    _.in_gen[p] = gen;
                    _.in_size += 1;
                }
                j += 1;
            }
        }
    }

    /// Undo the mapping of `from_node` at the current generation.
    pub fn pop_mapping(*_, from_node: usize) {
        let gen = _.generation;
        _.mapping[from_node] = VF2_UNMAPPED;

        if (_.out_gen[from_node] > 0) {
            _.out_size += 1;
        }
        if (_.in_gen[from_node] > 0) {
            _.in_size += 1;
        }

        let i: usize = 0;
        while (i < _.n_nodes) {
            if (_.out_gen[i] == gen) {
                _.out_gen[i] = 0;
                if (_.mapping[i] == VF2_UNMAPPED) {
                    _.out_size -= 1;
                }
            }
            if (_.in_gen[i] == gen) {
                _.in_gen[i] = 0;
                if (_.mapping[i] == VF2_UNMAPPED) {
                    _.in_size -= 1;
                }
            }
            i += 1;
        }
        _.generation -= 1;
    }
}

/// Migrated from `algo/isomorphism.rs: macro_rules! field!`.
/// Accesses either `out_gen` (`dir == .Outgoing`) or `in_gen` (`dir == .Incoming`).
pub fn macro_vf2_field_gen(st: Vf2State, node: usize, dir: Direction): usize {
    if (dir == .Outgoing) {
        return st.out_gen[node];
    }
    return st.in_gen[node];
}

/// Migrated from `algo/isomorphism.rs: macro_rules! r_succ!` & `r_pred!`.
/// Checks VF2 syntactic feasibility for candidate pair `(n0, n1)` in direction `dir`.
pub fn macro_vf2_check_dir_feasibility(
    s0: Vf2State,
    s1: Vf2State,
    n0: usize,
    n1: usize,
    dir: Direction,
    subgraph: bool
): bool {
    let succ0 = s0.graph.neighbors_directed(n0, dir);
    let succ1 = s1.graph.neighbors_directed(n1, dir);

    let out0_cnt: usize = 0;
    let in0_cnt: usize = 0;
    let new0_cnt: usize = 0;

    let i: usize = 0;
    while (i < succ0.len) {
        let v0 = succ0[i];
        if (s0.mapping[v0] != VF2_UNMAPPED) {
            let mapped_v1 = s0.mapping[v0];
            let has_edge = false;
            if (dir == .Outgoing) {
                has_edge = s1.adj_matrix.is_adjacent(n1, mapped_v1);
            } else {
                has_edge = s1.adj_matrix.is_adjacent(mapped_v1, n1);
            }
            if (!has_edge) {
                return false;
            }
        } else {
            if (s0.out_gen[v0] > 0) {
                out0_cnt += 1;
            }
            if (s0.in_gen[v0] > 0) {
                in0_cnt += 1;
            }
            if (s0.out_gen[v0] == 0 && s0.in_gen[v0] == 0) {
                new0_cnt += 1;
            }
        }
        i += 1;
    }

    let out1_cnt: usize = 0;
    let in1_cnt: usize = 0;
    let new1_cnt: usize = 0;

    let j: usize = 0;
    while (j < succ1.len) {
        let v1 = succ1[j];
        if (s1.mapping[v1] != VF2_UNMAPPED) {
            let mapped_v0 = s1.mapping[v1];
            let has_edge = false;
            if (dir == .Outgoing) {
                has_edge = s0.adj_matrix.is_adjacent(n0, mapped_v0);
            } else {
                has_edge = s0.adj_matrix.is_adjacent(mapped_v0, n0);
            }
            if (!has_edge) {
                return false;
            }
        } else {
            if (s1.out_gen[v1] > 0) {
                out1_cnt += 1;
            }
            if (s1.in_gen[v1] > 0) {
                in1_cnt += 1;
            }
            if (s1.out_gen[v1] == 0 && s1.in_gen[v1] == 0) {
                new1_cnt += 1;
            }
        }
        j += 1;
    }

    if (subgraph) {
        if (out0_cnt > out1_cnt || in0_cnt > in1_cnt) {
            return false;
        }
    } else {
        if (out0_cnt != out1_cnt || in0_cnt != in1_cnt || new0_cnt != new1_cnt) {
            return false;
        }
    }
    return true;
}

/// Migrated from `algo/isomorphism.rs: macro_rules! edge_feasibility!`.
/// Verifies self-loop consistency and directional syntactic feasibility for `(n0, n1)`.
pub fn macro_vf2_is_feasible(
    s0: Vf2State,
    s1: Vf2State,
    n0: usize,
    n1: usize,
    subgraph: bool,
    labels0: []i64,
    labels1: []i64,
    use_labels: bool
): bool {
    if (use_labels) {
        if (n0 >= labels0.len || n1 >= labels1.len || labels0[n0] != labels1[n1]) {
            return false;
        }
    }
    // Self-loop consistency.
    let loop0 = s0.adj_matrix.is_adjacent(n0, n0);
    let loop1 = s1.adj_matrix.is_adjacent(n1, n1);
    if (loop0 != loop1) {
        return false;
    }
    if (!macro_vf2_check_dir_feasibility(s0, s1, n0, n1, Direction.Outgoing, subgraph)) {
        return false;
    }
    if (s0.graph.directed) {
        if (!macro_vf2_check_dir_feasibility(s0, s1, n0, n1, Direction.Incoming, subgraph)) {
            return false;
        }
    }
    return true;
}

/// Generate candidate pairs `(n0, n1)` for the next VF2 search step.
fn vf2_generate_candidates(s0: Vf2State, s1: Vf2State): []Vf2Candidate {
    let out: []Vf2Candidate = [];

    // Prefer T_out pairs if both states have non-empty T_out.
    if (s0.out_size > 0 && s1.out_size > 0) {
        let min_n0: usize = VF2_UNMAPPED;
        let i: usize = 0;
        while (i < s0.n_nodes) {
            if (s0.mapping[i] == VF2_UNMAPPED && s0.out_gen[i] > 0) {
                min_n0 = i;
                break;
            }
            i += 1;
        }
        if (min_n0 != VF2_UNMAPPED) {
            let j: usize = 0;
            while (j < s1.n_nodes) {
                if (s1.mapping[j] == VF2_UNMAPPED && s1.out_gen[j] > 0) {
                    out.push(Vf2Candidate{ n0: min_n0, n1: j });
                }
                j += 1;
            }
            return out;
        }
    }

    // Otherwise prefer T_in pairs if both states have non-empty T_in.
    if (s0.in_size > 0 && s1.in_size > 0) {
        let min_n0: usize = VF2_UNMAPPED;
        let i: usize = 0;
        while (i < s0.n_nodes) {
            if (s0.mapping[i] == VF2_UNMAPPED && s0.in_gen[i] > 0) {
                min_n0 = i;
                break;
            }
            i += 1;
        }
        if (min_n0 != VF2_UNMAPPED) {
            let j: usize = 0;
            while (j < s1.n_nodes) {
                if (s1.mapping[j] == VF2_UNMAPPED && s1.in_gen[j] > 0) {
                    out.push(Vf2Candidate{ n0: min_n0, n1: j });
                }
                j += 1;
            }
            return out;
        }
    }

    // Fallback: pick lowest unmapped node in `s0` paired with every unmapped node in `s1`.
    let first_n0: usize = VF2_UNMAPPED;
    let i: usize = 0;
    while (i < s0.n_nodes) {
        if (s0.mapping[i] == VF2_UNMAPPED) {
            first_n0 = i;
            break;
        }
        i += 1;
    }
    if (first_n0 != VF2_UNMAPPED) {
        let j: usize = 0;
        while (j < s1.n_nodes) {
            if (s1.mapping[j] == VF2_UNMAPPED) {
                out.push(Vf2Candidate{ n0: first_n0, n1: j });
            }
            j += 1;
        }
    }
    return out;
}

/// Recursive VF2 backtracking search.
fn vf2_search(
    s0: *Vf2State,
    s1: *Vf2State,
    subgraph: bool,
    labels0: []i64,
    labels1: []i64,
    use_labels: bool,
    find_all: bool,
    solutions: *[][]usize
): bool {
    if (s0.is_complete()) {
        let copy: []usize = [];
        let i: usize = 0;
        while (i < s0.mapping.len) {
            copy.push(s0.mapping[i]);
            i += 1;
        }
        solutions.push(copy);
        return true;
    }

    let candidates = vf2_generate_candidates(s0.*, s1.*);
    let found_any = false;
    let i: usize = 0;
    while (i < candidates.len) {
        let c = candidates[i];
        if (macro_vf2_is_feasible(s0.*, s1.*, c.n0, c.n1, subgraph, labels0, labels1, use_labels)) {
            s0.push_mapping(c.n0, c.n1);
            s1.push_mapping(c.n1, c.n0);
            let ok = vf2_search(s0, s1, subgraph, labels0, labels1, use_labels, find_all, solutions);
            s1.pop_mapping(c.n1);
            s0.pop_mapping(c.n0);
            if (ok) {
                found_any = true;
                if (!find_all) {
                    return true;
                }
            }
        }
        i += 1;
    }
    return found_any;
}

/// Return `true` if `g0` and `g1` are structurally isomorphic (`petgraph::algo::is_isomorphic`).
///
/// Uses the VF2 graph isomorphism algorithm.
pub fn is_isomorphic(g0: AdjView, g1: AdjView): bool {
    if (g0.node_count() != g1.node_count() || g0.edge_count() != g1.edge_count()) {
        return false;
    }
    if (g0.node_count() == 0) {
        return true;
    }
    let s0 = Vf2State.new(g0);
    let s1 = Vf2State.new(g1);
    let sols: [][]usize = [];
    let empty_l: []i64 = [];
    return vf2_search(&s0, &s1, false, empty_l, empty_l, false, false, &sols);
}

/// Return `true` if `g0` and `g1` are isomorphic with semantic node label equality
/// (`petgraph::algo::is_isomorphic_matching`).
pub fn is_isomorphic_matching(g0: AdjView, g1: AdjView, labels0: []i64, labels1: []i64): bool {
    if (g0.node_count() != g1.node_count() || g0.edge_count() != g1.edge_count()) {
        return false;
    }
    if (g0.node_count() == 0) {
        return true;
    }
    let s0 = Vf2State.new(g0);
    let s1 = Vf2State.new(g1);
    let sols: [][]usize = [];
    return vf2_search(&s0, &s1, false, labels0, labels1, true, false, &sols);
}

/// Return `true` if `g0` is isomorphic to an induced subgraph of `g1`
/// (`petgraph::algo::is_isomorphic_subgraph`).
pub fn is_isomorphic_subgraph(g0: AdjView, g1: AdjView): bool {
    if (g0.node_count() > g1.node_count() || g0.edge_count() > g1.edge_count()) {
        return false;
    }
    if (g0.node_count() == 0) {
        return true;
    }
    let s0 = Vf2State.new(g0);
    let s1 = Vf2State.new(g1);
    let sols: [][]usize = [];
    let empty_l: []i64 = [];
    return vf2_search(&s0, &s1, true, empty_l, empty_l, false, false, &sols);
}

/// Return `true` if `g0` is isomorphic to an induced subgraph of `g1` respecting node labels
/// (`petgraph::algo::is_isomorphic_subgraph_matching`).
pub fn is_isomorphic_subgraph_matching(
    g0: AdjView,
    g1: AdjView,
    labels0: []i64,
    labels1: []i64
): bool {
    if (g0.node_count() > g1.node_count() || g0.edge_count() > g1.edge_count()) {
        return false;
    }
    if (g0.node_count() == 0) {
        return true;
    }
    let s0 = Vf2State.new(g0);
    let s1 = Vf2State.new(g1);
    let sols: [][]usize = [];
    return vf2_search(&s0, &s1, true, labels0, labels1, true, false, &sols);
}

/// Enumerate all induced subgraph isomorphism mappings from `g0` into `g1`
/// (`petgraph::algo::subgraph_isomorphisms_iter`).
///
/// Each returned slice `m` maps node `u` in `g0` to node `m[u]` in `g1`.
pub fn subgraph_isomorphisms_iter(g0: AdjView, g1: AdjView): [][]usize {
    let sols: [][]usize = [];
    if (g0.node_count() > g1.node_count() || g0.edge_count() > g1.edge_count()) {
        return sols;
    }
    let s0 = Vf2State.new(g0);
    let s1 = Vf2State.new(g1);
    let empty_l: []i64 = [];
    * = vf2_search(&s0, &s1, true, empty_l, empty_l, false, true, &sols);
    return sols;
}

/// Fast necessary-condition pre-check comparing sorted out-degree sequences of `g0` and `g1`.
pub fn degree_sequence_compatible(g0: AdjView, g1: AdjView): bool {
    if (g0.node_count() != g1.node_count() || g0.edge_count() != g1.edge_count()) {
        return false;
    }
    let n = g0.node_bound_val;
    let d0: []usize = [];
    let d1: []usize = [];
    let i: usize = 0;
    while (i < n) {
        if (i < g0.active.len && g0.active[i]) {
            d0.push(g0.neighbors(i).len);
        }
        if (i < g1.active.len && g1.active[i]) {
            d1.push(g1.neighbors(i).len);
        }
        i += 1;
    }
    if (d0.len != d1.len) {
        return false;
    }
    // Sort both degree slices ascending.
    let a: usize = 1;
    while (a < d0.len) {
        let k0 = d0[a];
        let j0 = a;
        while (j0 > 0 && d0[j0 - 1] > k0) {
            d0[j0] = d0[j0 - 1];
            j0 -= 1;
        }
        d0[j0] = k0;

        let k1 = d1[a];
        let j1 = a;
        while (j1 > 0 && d1[j1 - 1] > k1) {
            d1[j1] = d1[j1 - 1];
            j1 -= 1;
        }
        d1[j1] = k1;
        a += 1;
    }
    let c: usize = 0;
    while (c < d0.len) {
        if (d0[c] != d1[c]) {
            return false;
        }
        c += 1;
    }
    return true;
}

/// Find a concrete graph isomorphism mapping `m` where `m[u]` is the image of `u` in `g1`,
/// or `null` if `g0` and `g1` are not isomorphic.
pub fn vf2_find_mapping(g0: AdjView, g1: AdjView): ([]usize)? {
    if (!degree_sequence_compatible(g0, g1)) {
        return null;
    }
    let s0 = Vf2State.new(g0);
    let s1 = Vf2State.new(g1);
    let sols: [][]usize = [];
    let empty_l: []i64 = [];
    if (vf2_search(&s0, &s1, false, empty_l, empty_l, false, false, &sols)) {
        if (sols.len > 0) {
            return sols[0];
        }
    }
    return null;
}

/// Find a concrete induced subgraph isomorphism mapping from `g0` into `g1`, or `null`.
pub fn vf2_find_subgraph_mapping(g0: AdjView, g1: AdjView): ([]usize)? {
    if (g0.node_count() > g1.node_count() || g0.edge_count() > g1.edge_count()) {
        return null;
    }
    let s0 = Vf2State.new(g0);
    let s1 = Vf2State.new(g1);
    let sols: [][]usize = [];
    let empty_l: []i64 = [];
    if (vf2_search(&s0, &s1, true, empty_l, empty_l, false, false, &sols)) {
        if (sols.len > 0) {
            return sols[0];
        }
    }
    return null;
}

/// Verify whether a vertex permutation `perm` is a graph automorphism of `g`.
pub fn is_automorphism(g: AdjView, perm: []usize): bool {
    let n = g.node_bound_val;
    if (perm.len != n) {
        return false;
    }
    let seen = FixedBitSet.with_capacity(n);
    let i: usize = 0;
    while (i < n) {
        let p = perm[i];
        if (p >= n || seen.put(p)) {
            return false;
        }
        i += 1;
    }
    let mat = AdjacencyMatrix.from_adj_view(g);
    let u: usize = 0;
    while (u < n) {
        let v: usize = 0;
        while (v < n) {
            if (mat.is_adjacent(u, v) != mat.is_adjacent(perm[u], perm[v])) {
                return false;
            }
            v += 1;
        }
        u += 1;
    }
    return true;
}

/// Count the total number of distinct graph isomorphisms between `g0` and `g1`.
pub fn count_isomorphisms(g0: AdjView, g1: AdjView): usize {
    if (!degree_sequence_compatible(g0, g1)) {
        return 0;
    }
    let s0 = Vf2State.new(g0);
    let s1 = Vf2State.new(g1);
    let sols: [][]usize = [];
    let empty_l: []i64 = [];
    * = vf2_search(&s0, &s1, false, empty_l, empty_l, false, true, &sols);
    return sols.len;
}

/// Count the size of the automorphism group `|Aut(g)|` of `g`.
pub fn count_automorphisms(g: AdjView): usize {
    return count_isomorphisms(g, g);
}
