// Source: crates.io/petgraph (https://github.com/petgraph/petgraph)
// Graph operators, algebraic graph products, classic & random graph generators,
// and quickcheck arbitrary graph helpers (petgraph::{operator, generate, quickcheck}).

import { AdjView } from "./visit_traits.cp";
import { AdjacencyMatrix } from "./visit_traversal.cp";

const FEATURE_GENERATE: bool = true;
const FEATURE_QUICKCHECK: bool = true;

/// Compute the complement graph of `input` (`petgraph::operator::complement`).
///
/// The complement graph has the same vertices as `input`, with an edge `(u, v)` (`u != v`)
/// present iff `(u, v)` is **not** present in `input`.
pub fn complement(input: AdjView): AdjView {
    let n = input.node_bound_val;
    let out = AdjView.new(n, input.directed);
    let mat = AdjacencyMatrix.from_adj_view(input);
    let i: usize = 0;
    while (i < n) {
        if (i < input.active.len) {
            out.active[i] = input.active[i];
        }
        i += 1;
    }
    let u: usize = 0;
    while (u < n) {
        if (out.active[u]) {
            let v: usize = 0;
            while (v < n) {
                if (u != v && out.active[v]) {
                    if (input.directed || u < v) {
                        if (!mat.is_adjacent(u, v)) {
                            out.add_edge(u, v, 1.0);
                        }
                    }
                }
                v += 1;
            }
        }
        u += 1;
    }
    return out;
}

/// Compute the edge union of two graphs sharing vertex set `0..max(n0, n1)`.
pub fn union_graph(g0: AdjView, g1: AdjView): AdjView {
    let n = g0.node_bound_val;
    if (g1.node_bound_val > n) {
        n = g1.node_bound_val;
    }
    let directed = g0.directed && g1.directed;
    let out = AdjView.new(n, directed);
    let m0 = AdjacencyMatrix.from_adj_view(g0);
    let m1 = AdjacencyMatrix.from_adj_view(g1);

    let u: usize = 0;
    while (u < n) {
        let v: usize = 0;
        while (v < n) {
            if (directed || u <= v) {
                if (m0.is_adjacent(u, v) || m1.is_adjacent(u, v)) {
                    out.add_edge(u, v, 1.0);
                }
            }
            v += 1;
        }
        u += 1;
    }
    return out;
}

/// Compute the edge intersection of two graphs on vertex set `0..min(n0, n1)`.
pub fn intersection_graph(g0: AdjView, g1: AdjView): AdjView {
    let n = g0.node_bound_val;
    if (g1.node_bound_val < n) {
        n = g1.node_bound_val;
    }
    let directed = g0.directed && g1.directed;
    let out = AdjView.new(n, directed);
    let m0 = AdjacencyMatrix.from_adj_view(g0);
    let m1 = AdjacencyMatrix.from_adj_view(g1);

    let u: usize = 0;
    while (u < n) {
        let v: usize = 0;
        while (v < n) {
            if (directed || u <= v) {
                if (m0.is_adjacent(u, v) && m1.is_adjacent(u, v)) {
                    out.add_edge(u, v, 1.0);
                }
            }
            v += 1;
        }
        u += 1;
    }
    return out;
}

/// Compute the edge difference `g0 \ g1` (edges in `g0` not present in `g1`).
pub fn difference_graph(g0: AdjView, g1: AdjView): AdjView {
    let n = g0.node_bound_val;
    let out = AdjView.new(n, g0.directed);
    let m0 = AdjacencyMatrix.from_adj_view(g0);
    let m1 = AdjacencyMatrix.from_adj_view(g1);

    let u: usize = 0;
    while (u < n) {
        let v: usize = 0;
        while (v < n) {
            if (g0.directed || u <= v) {
                if (m0.is_adjacent(u, v) && !m1.is_adjacent(u, v)) {
                    out.add_edge(u, v, 1.0);
                }
            }
            v += 1;
        }
        u += 1;
    }
    return out;
}

/// Compute the symmetric edge difference `g0 Δ g1` (edges in exactly one of `g0` or `g1`).
pub fn symmetric_difference_graph(g0: AdjView, g1: AdjView): AdjView {
    let n = g0.node_bound_val;
    if (g1.node_bound_val > n) {
        n = g1.node_bound_val;
    }
    let directed = g0.directed && g1.directed;
    let out = AdjView.new(n, directed);
    let m0 = AdjacencyMatrix.from_adj_view(g0);
    let m1 = AdjacencyMatrix.from_adj_view(g1);

    let u: usize = 0;
    while (u < n) {
        let v: usize = 0;
        while (v < n) {
            if (directed || u <= v) {
                let a = m0.is_adjacent(u, v);
                let b = m1.is_adjacent(u, v);
                if (a != b) {
                    out.add_edge(u, v, 1.0);
                }
            }
            v += 1;
        }
        u += 1;
    }
    return out;
}

/// Compute the disjoint union `g0 ⊔ g1` on `|V0| + |V1|` vertices.
pub fn disjoint_union_graph(g0: AdjView, g1: AdjView): AdjView {
    let n0 = g0.node_bound_val;
    let n1 = g1.node_bound_val;
    let directed = g0.directed || g1.directed;
    let out = AdjView.new(n0 + n1, directed);

    let a: usize = 0;
    while (a < n0) {
        let nbrs = g0.neighbors(a);
        let j: usize = 0;
        while (j < nbrs.len) {
            let v = nbrs[j];
            if (directed || a <= v) {
                let w: f64 = 1.0;
                if (j < g0.weights[a].len) {
                    w = g0.weights[a][j];
                }
                out.add_edge(a, v, w);
            }
            j += 1;
        }
        a += 1;
    }

    let b: usize = 0;
    while (b < n1) {
        let nbrs = g1.neighbors(b);
        let j: usize = 0;
        while (j < nbrs.len) {
            let v = nbrs[j];
            if (directed || b <= v) {
                let w: f64 = 1.0;
                if (j < g1.weights[b].len) {
                    w = g1.weights[b][j];
                }
                out.add_edge(n0 + b, n0 + v, w);
            }
            j += 1;
        }
        b += 1;
    }
    return out;
}

/// Compute the Cartesian product `g0 □ g1` with `|V0| * |V1|` vertices.
pub fn cartesian_product(g0: AdjView, g1: AdjView): AdjView {
    let n0 = g0.node_bound_val;
    let n1 = g1.node_bound_val;
    let directed = g0.directed || g1.directed;
    let out = AdjView.new(n0 * n1, directed);

    let a_u: usize = 0;
    while (a_u < n0) {
        let b_u: usize = 0;
        while (b_u < n1) {
            let idx = a_u * n1 + b_u;
            let nbrs0 = g0.neighbors(a_u);
            let i: usize = 0;
            while (i < nbrs0.len) {
                let v0 = nbrs0[i];
                if (directed || a_u < v0) {
                    out.add_edge(idx, v0 * n1 + b_u, 1.0);
                }
                i += 1;
            }
            let nbrs1 = g1.neighbors(b_u);
            let j: usize = 0;
            while (j < nbrs1.len) {
                let v1 = nbrs1[j];
                if (directed || b_u < v1) {
                    out.add_edge(idx, a_u * n1 + v1, 1.0);
                }
                j += 1;
            }
            b_u += 1;
        }
        a_u += 1;
    }
    return out;
}

/// Compute the tensor (direct / Kronecker) product `g0 × g1`.
/// Edge `((a0, b0), (a1, b1))` exists iff `(a0, a1) ∈ E(g0)` and `(b0, b1) ∈ E(g1)`.
pub fn tensor_product(g0: AdjView, g1: AdjView): AdjView {
    let n0 = g0.node_bound_val;
    let n1 = g1.node_bound_val;
    let directed = g0.directed || g1.directed;
    let out = AdjView.new(n0 * n1, directed);

    let a_u: usize = 0;
    while (a_u < n0) {
        let nbrs0 = g0.neighbors(a_u);
        let b_u: usize = 0;
        while (b_u < n1) {
            let nbrs1 = g1.neighbors(b_u);
            let idx = a_u * n1 + b_u;
            let i: usize = 0;
            while (i < nbrs0.len) {
                let a_v = nbrs0[i];
                let j: usize = 0;
                while (j < nbrs1.len) {
                    let b_v = nbrs1[j];
                    let target = a_v * n1 + b_v;
                    if (directed || idx < target) {
                        out.add_edge(idx, target, 1.0);
                    }
                    j += 1;
                }
                i += 1;
            }
            b_u += 1;
        }
        a_u += 1;
    }
    return out;
}

/// Compute the strong product `g0 ⊠ g1` (union of Cartesian and tensor products).
pub fn strong_product(g0: AdjView, g1: AdjView): AdjView {
    let cart = cartesian_product(g0, g1);
    let tens = tensor_product(g0, g1);
    return union_graph(cart, tens);
}

// ============================================================================
// Graph Generators (`petgraph::generate`)
// ============================================================================

/// Exhaustive small-graph generator iterating over all simple graphs on `n` vertices
/// (`petgraph::generate::Generator`).
@cfg(FEATURE_GENERATE)
@[Clone, Debug]
pub struct Generator {
    /// Number of vertices `n`.
    pub nodes: usize;
    /// Whether generated graphs are directed.
    pub directed: bool;
    /// Current bitmask cursor across possible edges.
    pub mask: u64 = 0;
    /// Total number of possible edges.
    pub max_edges: usize = 0;
    /// Whether the generator has finished.
    pub done: bool = false;

    /// Construct a new `Generator` for all simple graphs with `nodes` vertices.
    pub static fn all(nodes: usize, directed: bool): Generator {
        let me: usize = 0;
        if (nodes > 1) {
            if (directed) {
                me = nodes * (nodes - 1);
            } else {
                me = (nodes * (nodes - 1)) / 2;
            }
        }
        return Generator{
            nodes: nodes,
            directed: directed,
            mask: 0 as u64,
            max_edges: me,
            done: false,
        };
    }

    /// Generate the next graph in the sequence, or `null` when exhausted.
    pub fn next_graph(*_): AdjView? {
        if (_.done || _.max_edges > 20) {
            return null;
        }
        let g = AdjView.new(_.nodes, _.directed);
        let bit: usize = 0;
        let u: usize = 0;
        while (u < _.nodes) {
            let v: usize = 0;
            while (v < _.nodes) {
                let valid = false;
                if (_.directed) {
                    valid = u != v;
                } else {
                    valid = u < v;
                }
                if (valid) {
                    let shift = (bit % 64) as u6;
                    if (((_.mask >> shift) & (1 as u64)) != (0 as u64)) {
                        g.add_edge(u, v, 1.0);
                    }
                    bit += 1;
                }
                v += 1;
            }
            u += 1;
        }
        let limit = (1 as u64) << ((_.max_edges % 64) as u6);
        _.mask += 1;
        if (_.mask >= limit) {
            _.done = true;
        }
        return g;
    }
}

/// Generate a complete graph `K_n` with `n` vertices.
@cfg(FEATURE_GENERATE)
pub fn complete_graph(n: usize, directed: bool): AdjView {
    let g = AdjView.new(n, directed);
    let u: usize = 0;
    while (u < n) {
        let v: usize = 0;
        while (v < n) {
            if (u != v && (directed || u < v)) {
                g.add_edge(u, v, 1.0);
            }
            v += 1;
        }
        u += 1;
    }
    return g;
}

/// Generate a cycle graph `C_n` with `n` vertices.
@cfg(FEATURE_GENERATE)
pub fn cycle_graph(n: usize, directed: bool): AdjView {
    let g = AdjView.new(n, directed);
    if (n < 2) {
        return g;
    }
    let i: usize = 0;
    while (i < n) {
        let next = (i + 1) % n;
        g.add_edge(i, next, 1.0);
        i += 1;
    }
    return g;
}

/// Generate a path graph `P_n` with `n` vertices (`0 -> 1 -> ... -> n-1`).
@cfg(FEATURE_GENERATE)
pub fn path_graph(n: usize, directed: bool): AdjView {
    let g = AdjView.new(n, directed);
    let i: usize = 0;
    while (i + 1 < n) {
        g.add_edge(i, i + 1, 1.0);
        i += 1;
    }
    return g;
}

/// Generate a star graph `S_n` with center `0` connected to `1..n`.
@cfg(FEATURE_GENERATE)
pub fn star_graph(n: usize, directed: bool): AdjView {
    let g = AdjView.new(n, directed);
    let i: usize = 1;
    while (i < n) {
        g.add_edge(0, i, 1.0);
        i += 1;
    }
    return g;
}

/// Generate a wheel graph `W_n` (hub `0` connected to cycle `1..n`).
@cfg(FEATURE_GENERATE)
pub fn wheel_graph(n: usize): AdjView {
    let g = AdjView.new(n, false);
    if (n < 4) {
        return complete_graph(n, false);
    }
    let rim = n - 1;
    let i: usize = 0;
    while (i < rim) {
        let a = 1 + i;
        let b = 1 + ((i + 1) % rim);
        g.add_edge(0, a, 1.0);
        g.add_edge(a, b, 1.0);
        i += 1;
    }
    return g;
}

/// Generate a complete bipartite graph `K_{m, n}`.
@cfg(FEATURE_GENERATE)
pub fn complete_bipartite_graph(m: usize, n: usize): AdjView {
    let g = AdjView.new(m + n, false);
    let i: usize = 0;
    while (i < m) {
        let j: usize = 0;
        while (j < n) {
            g.add_edge(i, m + j, 1.0);
            j += 1;
        }
        i += 1;
    }
    return g;
}

/// Generate a `d`-dimensional hypercube graph `Q_d` with `2^d` vertices.
@cfg(FEATURE_GENERATE)
pub fn hypercube_graph(d: usize): AdjView {
    if (d > 16) {
        return AdjView.new(0, false);
    }
    let n = (1 as usize) << (d as u6);
    let g = AdjView.new(n, false);
    let u: usize = 0;
    while (u < n) {
        let bit: usize = 0;
        while (bit < d) {
            let v = u ^ ((1 as usize) << (bit as u6));
            if (u < v) {
                g.add_edge(u, v, 1.0);
            }
            bit += 1;
        }
        u += 1;
    }
    return g;
}

/// Generate the classic 10-vertex, 15-edge Petersen graph.
@cfg(FEATURE_GENERATE)
pub fn petersen_graph(): AdjView {
    let g = AdjView.new(10, false);
    // Outer pentagon 0-1-2-3-4-0
    let i: usize = 0;
    while (i < 5) {
        g.add_edge(i, (i + 1) % 5, 1.0);
        g.add_edge(i, i + 5, 1.0);
        g.add_edge(5 + i, 5 + ((i + 2) % 5), 1.0);
        i += 1;
    }
    return g;
}

/// Generate a 2D grid graph with `rows * cols` vertices.
@cfg(FEATURE_GENERATE)
pub fn grid_graph(rows: usize, cols: usize, directed: bool): AdjView {
    let g = AdjView.new(rows * cols, directed);
    let r: usize = 0;
    while (r < rows) {
        let c: usize = 0;
        while (c < cols) {
            let idx = r * cols + c;
            if (c + 1 < cols) {
                g.add_edge(idx, idx + 1, 1.0);
            }
            if (r + 1 < rows) {
                g.add_edge(idx, idx + cols, 1.0);
            }
            c += 1;
        }
        r += 1;
    }
    return g;
}

/// Generate a Barabási-Albert preferential attachment scale-free graph (`n` nodes, `m` edges per new node).
@cfg(FEATURE_GENERATE)
pub fn barabasi_albert_graph(n: usize, m: usize, seed: u64): AdjView {
    let g = AdjView.new(n, false);
    if (n == 0 || m == 0 || m >= n) {
        return g;
    }
    let state = seed;
    if (state == (0 as u64)) {
        state = 0x517cc1b727220a95 as u64;
    }
    // Initial clique of size `m + 1` and degree-repeated stub list.
    let stubs: []usize = [];
    let i: usize = 0;
    while (i <= m) {
        let j = i + 1;
        while (j <= m) {
            g.add_edge(i, j, 1.0);
            stubs.push(i);
            stubs.push(j);
            j += 1;
        }
        i += 1;
    }

    let u = m + 1;
    while (u < n) {
        let added: usize = 0;
        let attempts: usize = 0;
        while (added < m && attempts < m * 16) {
            state = state ^ (state >> 12);
            state = state ^ (state << 25);
            state = state ^ (state >> 27);
            let target = stubs[(state as usize) % stubs.len];
            if (!g.contains_edge(u, target)) {
                g.add_edge(u, target, 1.0);
                stubs.push(u);
                stubs.push(target);
                added += 1;
            }
            attempts += 1;
        }
        u += 1;
    }
    return g;
}

// ============================================================================
// Property-based Testing / QuickCheck Graph Generators (`petgraph::quickcheck`)
// ============================================================================

/// Configuration for deterministic pseudo-random graph generation (`quickcheck`).
@cfg(FEATURE_QUICKCHECK)
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct GraphGenConfig {
    /// Number of nodes to generate.
    pub nodes: usize = 8;
    /// Edge probability numerator out of 100 (`0..=100`).
    pub edge_prob_pct: usize = 30;
    /// Deterministic PRNG seed.
    pub seed: u64 = 0x9e3779b97f4a7c15;
    /// Whether generated graphs are directed.
    pub directed: bool = true;
}

/// Deterministic xorshift64* arbitrary graph generator (`petgraph::quickcheck::Arbitrary`).
@cfg(FEATURE_QUICKCHECK)
pub fn arbitrary_graph(cfg: GraphGenConfig): AdjView {
    let g = AdjView.new(cfg.nodes, cfg.directed);
    let state = cfg.seed;
    if (state == (0 as u64)) {
        state = 0xdeadbeefcafebabe as u64;
    }
    let u: usize = 0;
    while (u < cfg.nodes) {
        let v: usize = 0;
        while (v < cfg.nodes) {
            if (u != v && (cfg.directed || u < v)) {
                state = state ^ (state >> 12);
                state = state ^ (state << 25);
                state = state ^ (state >> 27);
                let pct = (state % (100 as u64)) as usize;
                if (pct < cfg.edge_prob_pct) {
                    g.add_edge(u, v, 1.0);
                }
            }
            v += 1;
        }
        u += 1;
    }
    return g;
}

/// Shrink a graph by producing smaller subgraphs with one vertex removed (`quickcheck::shrink`).
@cfg(FEATURE_QUICKCHECK)
pub fn shrink_graph(g: AdjView): []AdjView {
    let out: []AdjView = [];
    let n = g.node_bound_val;
    if (n == 0) {
        return out;
    }
    let drop: usize = 0;
    while (drop < n) {
        let sub = AdjView.new(n - 1, g.directed);
        let u: usize = 0;
        while (u < n) {
            if (u != drop) {
                let nu = u;
                if (u > drop) {
                    nu = u - 1;
                }
                let nbrs = g.neighbors(u);
                let j: usize = 0;
                while (j < nbrs.len) {
                    let v = nbrs[j];
                    if (v != drop && v < n) {
                        let nv = v;
                        if (v > drop) {
                            nv = v - 1;
                        }
                        if (g.directed || nu <= nv) {
                            sub.add_edge(nu, nv, 1.0);
                        }
                    }
                    j += 1;
                }
            }
            u += 1;
        }
        out.push(sub);
        drop += 1;
    }
    return out;
}
