// Source: crates.io/petgraph (https://github.com/petgraph/petgraph)
// Graph6, Digraph6, and Sparse6 ASCII serialization format encoders & decoders
// (petgraph::graph6::{mod, graph6_encoder, graph6_decoder}).

import { AdjView } from "./visit_traits.cp";
import { AdjacencyMatrix } from "./visit_traversal.cp";

const FEATURE_STD: bool = true;

/// Trait for converting a graph into its `graph6` ASCII byte representation (`graph6::ToGraph6`).
pub trait ToGraph6 {
    /// Encode this graph into graph6 ASCII bytes.
    fn graph6_bytes(): []u8;
}

/// Trait for decoding a graph from its `graph6` ASCII byte representation (`graph6::FromGraph6`).
pub trait FromGraph6 {
    /// Decode a graph6 byte buffer into a graph.
    fn is_valid_graph6(bytes: []u8): bool;
}

/// Error returned when decoding an invalid `graph6` / `digraph6` / `sparse6` string (`graph6::Graph6Error`).
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub enum Graph6Error {
    /// Input buffer is empty.
    EmptyInput = 0,
    /// Byte outside valid ASCII range `[63..126]`.
    InvalidCharacter = 1,
    /// Truncated header or adjacency bit vector.
    TruncatedInput = 2,
    /// Encoded order exceeds supported limit.
    OrderTooLarge = 3,
    /// Missing required format prefix (`&` for digraph6, `:` for sparse6).
    InvalidPrefix = 4,
}

/// Encode graph order `n` into graph6 `N(n)` ASCII bytes (`graph6_encoder::encode_n`).
///
/// Per the Brendan McKay graph6 specification:
/// - `0 <= n <= 62`: single byte `n + 63`.
/// - `63 <= n <= 258047`: `126` followed by 3 six-bit chunks (big-endian), each `+ 63`.
/// - `n >= 258048`: `126, 126` followed by 6 six-bit chunks (big-endian), each `+ 63`.
pub fn encode_n(n: usize): []u8 {
    let out: []u8 = [];
    if (n <= 62) {
        out.push((n + 63) as u8);
        return out;
    }
    if (n <= 258047) {
        out.push(126 as u8);
        out.push((((n >> 12) & 63) + 63) as u8);
        out.push((((n >> 6) & 63) + 63) as u8);
        out.push(((n & 63) + 63) as u8);
        return out;
    }
    out.push(126 as u8);
    out.push(126 as u8);
    out.push((((n >> 30) & 63) + 63) as u8);
    out.push((((n >> 24) & 63) + 63) as u8);
    out.push((((n >> 18) & 63) + 63) as u8);
    out.push((((n >> 12) & 63) + 63) as u8);
    out.push((((n >> 6) & 63) + 63) as u8);
    out.push(((n & 63) + 63) as u8);
    return out;
}

/// Decoded graph6 order header `(n, bytes_consumed)`.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct Graph6Header {
    /// Decoded number of vertices `n`.
    pub order: usize;
    /// Number of header bytes consumed.
    pub offset: usize;
}

/// Decode graph6 `N(n)` header from ASCII bytes starting at `start_offset`.
pub fn decode_n_at(bytes: []u8, start_offset: usize): Graph6Header? {
    if (start_offset >= bytes.len) {
        return null;
    }
    let first = bytes[start_offset];
    if (first < (63 as u8) || first > (126 as u8)) {
        return null;
    }
    if (first < (126 as u8)) {
        return Graph6Header{ order: (first - (63 as u8)) as usize, offset: start_offset + 1 };
    }
    if (start_offset + 1 < bytes.len && bytes[start_offset + 1] == (126 as u8)) {
        if (bytes.len < start_offset + 8) {
            return null;
        }
        let n: usize = 0;
        let i = start_offset + 2;
        while (i < start_offset + 8) {
            let b = bytes[i];
            if (b < (63 as u8) || b > (126 as u8)) {
                return null;
            }
            n = (n << 6) | ((b - (63 as u8)) as usize);
            i += 1;
        }
        return Graph6Header{ order: n, offset: start_offset + 8 };
    }
    if (bytes.len < start_offset + 4) {
        return null;
    }
    let n: usize = 0;
    let i = start_offset + 1;
    while (i < start_offset + 4) {
        let b = bytes[i];
        if (b < (63 as u8) || b > (126 as u8)) {
            return null;
        }
        n = (n << 6) | ((b - (63 as u8)) as usize);
        i += 1;
    }
    return Graph6Header{ order: n, offset: start_offset + 4 };
}

/// Decode graph6 `N(n)` header from ASCII bytes (`graph6_decoder::decode_n`).
pub fn decode_n(bytes: []u8): Graph6Header? {
    return decode_n_at(bytes, 0);
}

/// Encode an undirected graph's upper-triangular adjacency matrix into `graph6` ASCII bytes
/// (`petgraph::graph6::get_graph6_representation`).
pub fn get_graph6_representation(g: AdjView): []u8 {
    let n = g.node_bound_val;
    let out = encode_n(n);
    let mat = AdjacencyMatrix.from_adj_view(g);

    let acc: u8 = 0 as u8;
    let bit_pos: u8 = 0 as u8;
    let col: usize = 1;
    while (col < n) {
        let row: usize = 0;
        while (row < col) {
            let has_edge = mat.is_adjacent(row, col) || mat.is_adjacent(col, row);
            acc = acc << 1;
            if (has_edge) {
                acc = acc | (1 as u8);
            }
            bit_pos += 1;
            if (bit_pos == (6 as u8)) {
                out.push(acc + (63 as u8));
                acc = 0 as u8;
                bit_pos = 0 as u8;
            }
            row += 1;
        }
        col += 1;
    }
    if (bit_pos > (0 as u8)) {
        let shift = (6 as u8) - bit_pos;
        acc = acc << (shift as u3);
        out.push(acc + (63 as u8));
    }
    return out;
}

/// Decode a `graph6` ASCII byte slice into an undirected `AdjView`
/// (`petgraph::graph6::from_graph6_representation`).
pub fn from_graph6_representation(bytes: []u8): AdjView? {
    let hdr_opt = decode_n(bytes);
    if (hdr := hdr_opt) {
        let n = hdr.order;
        let g = AdjView.new(n, false);
        if (n <= 1) {
            return g;
        }
        let num_bits = (n * (n - 1)) / 2;
        let needed_bytes = (num_bits + 5) / 6;
        if (bytes.len < hdr.offset + needed_bytes) {
            return null;
        }

        let byte_idx = hdr.offset;
        let bit_in_byte: usize = 0;
        let cur_val: u8 = 0 as u8;
        if (byte_idx < bytes.len) {
            if (bytes[byte_idx] < (63 as u8) || bytes[byte_idx] > (126 as u8)) {
                return null;
            }
            cur_val = bytes[byte_idx] - (63 as u8);
        }

        let col: usize = 1;
        while (col < n) {
            let row: usize = 0;
            while (row < col) {
                if (bit_in_byte == 6) {
                    byte_idx += 1;
                    bit_in_byte = 0;
                    if (byte_idx >= bytes.len) {
                        return null;
                    }
                    let raw = bytes[byte_idx];
                    if (raw < (63 as u8) || raw > (126 as u8)) {
                        return null;
                    }
                    cur_val = raw - (63 as u8);
                }
                let shift = (5 - bit_in_byte) as u3;
                let bit = (cur_val >> shift) & (1 as u8);
                if (bit != (0 as u8)) {
                    g.add_edge(row, col, 1.0);
                }
                bit_in_byte += 1;
                row += 1;
            }
            col += 1;
        }
        return g;
    }
    return null;
}

/// Encode a directed graph into `digraph6` ASCII bytes (`&` prefix + `N(n)` + full `n*n` row-major bits).
pub fn encode_digraph6(g: AdjView): []u8 {
    let out: []u8 = [];
    out.push(38 as u8); // '&'
    let n = g.node_bound_val;
    let hdr = encode_n(n);
    let hi: usize = 0;
    while (hi < hdr.len) {
        out.push(hdr[hi]);
        hi += 1;
    }

    let mat = AdjacencyMatrix.from_adj_view(g);
    let acc: u8 = 0 as u8;
    let bit_pos: u8 = 0 as u8;
    let r: usize = 0;
    while (r < n) {
        let c: usize = 0;
        while (c < n) {
            acc = acc << 1;
            if (mat.is_adjacent(r, c)) {
                acc = acc | (1 as u8);
            }
            bit_pos += 1;
            if (bit_pos == (6 as u8)) {
                out.push(acc + (63 as u8));
                acc = 0 as u8;
                bit_pos = 0 as u8;
            }
            c += 1;
        }
        r += 1;
    }
    if (bit_pos > (0 as u8)) {
        let shift = (6 as u8) - bit_pos;
        acc = acc << (shift as u3);
        out.push(acc + (63 as u8));
    }
    return out;
}

/// Decode a `digraph6` ASCII byte slice (starting with `&`) into a directed `AdjView`.
pub fn decode_digraph6(bytes: []u8): AdjView? {
    if (bytes.len == 0 || bytes[0] != (38 as u8)) {
        return null;
    }
    let hdr_opt = decode_n_at(bytes, 1);
    if (hdr := hdr_opt) {
        let n = hdr.order;
        let g = AdjView.new(n, true);
        if (n == 0) {
            return g;
        }
        let num_bits = n * n;
        let needed_bytes = (num_bits + 5) / 6;
        if (bytes.len < hdr.offset + needed_bytes) {
            return null;
        }

        let byte_idx = hdr.offset;
        let bit_in_byte: usize = 0;
        if (bytes[byte_idx] < (63 as u8) || bytes[byte_idx] > (126 as u8)) {
            return null;
        }
        let cur_val = bytes[byte_idx] - (63 as u8);

        let r: usize = 0;
        while (r < n) {
            let c: usize = 0;
            while (c < n) {
                if (bit_in_byte == 6) {
                    byte_idx += 1;
                    bit_in_byte = 0;
                    if (byte_idx >= bytes.len) {
                        return null;
                    }
                    let raw = bytes[byte_idx];
                    if (raw < (63 as u8) || raw > (126 as u8)) {
                        return null;
                    }
                    cur_val = raw - (63 as u8);
                }
                let shift = (5 - bit_in_byte) as u3;
                let bit = (cur_val >> shift) & (1 as u8);
                if (bit != (0 as u8)) {
                    g.add_edge(r, c, 1.0);
                }
                bit_in_byte += 1;
                c += 1;
            }
            r += 1;
        }
        return g;
    }
    return null;
}

/// Compute `ceil(log2(n))` for `sparse6` bit-width `k`.
fn sparse6_bit_width(n: usize): usize {
    if (n <= 1) {
        return 1;
    }
    let k: usize = 0;
    let p: usize = 1;
    while (p < n) {
        p = p * 2;
        k += 1;
    }
    return k;
}

/// Encode an undirected graph into `sparse6` ASCII bytes (`:` prefix + `N(n)` + packed `(b, x)` stream).
pub fn encode_sparse6(g: AdjView): []u8 {
    let out: []u8 = [];
    out.push(58 as u8); // ':'
    let n = g.node_bound_val;
    let hdr = encode_n(n);
    let hi: usize = 0;
    while (hi < hdr.len) {
        out.push(hdr[hi]);
        hi += 1;
    }
    if (n <= 1) {
        return out;
    }

    let k = sparse6_bit_width(n);
    let bits: []u8 = [];
    let mat = AdjacencyMatrix.from_adj_view(g);
    let cur_v: usize = 0;

    let v: usize = 0;
    while (v < n) {
        let u: usize = 0;
        while (u < v) {
            if (mat.is_adjacent(u, v) || mat.is_adjacent(v, u)) {
                if (v == cur_v) {
                    bits.push(0 as u8);
                } else if (v == cur_v + 1) {
                    bits.push(1 as u8);
                    cur_v = v;
                } else {
                    // Emit `(1, v)` then `(0, u)`.
                    bits.push(1 as u8);
                    let b1 = k;
                    while (b1 > 0) {
                        b1 -= 1;
                        let bit_v = (v >> (b1 as u6)) & 1;
                        bits.push(bit_v as u8);
                    }
                    cur_v = v;
                    bits.push(0 as u8);
                }
                let b2 = k;
                while (b2 > 0) {
                    b2 -= 1;
                    let bit_u = (u >> (b2 as u6)) & 1;
                    bits.push(bit_u as u8);
                }
            }
            u += 1;
        }
        v += 1;
    }

    // Pad with 1-bits to a multiple of 6 per sparse6 spec.
    while ((bits.len % 6) != 0) {
        bits.push(1 as u8);
    }
    let idx: usize = 0;
    while (idx + 6 <= bits.len) {
        let val: u8 = 0 as u8;
        let j: usize = 0;
        while (j < 6) {
            val = (val << 1) | bits[idx + j];
            j += 1;
        }
        out.push(val + (63 as u8));
        idx += 6;
    }
    return out;
}

/// Concrete `AdjView` wrapper implementing `ToGraph6` and `FromGraph6`.
@[Clone, Debug]
pub struct Graph6Codec {
    /// Underlying graph view.
    pub graph: AdjView;

    /// Construct a new `Graph6Codec`.
    pub static fn new(g: AdjView): Graph6Codec {
        return Graph6Codec{ graph: g };
    }
}

impl ToGraph6 for Graph6Codec {
    fn graph6_bytes(): []u8 {
        return get_graph6_representation(_.graph);
    }
}

impl FromGraph6 for Graph6Codec {
    fn is_valid_graph6(bytes: []u8): bool {
        return from_graph6_representation(bytes) != null;
    }
}
