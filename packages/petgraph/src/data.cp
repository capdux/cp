// Source: crates.io/petgraph (https://github.com/petgraph/petgraph)
// Graph data access and construction traits (petgraph::data).
// Provides Element, DataMap, DataMapMut, Build, Create, FromElements,
// ElementIterator, ElementFilter, and ElementFilterMap.

import { macro_access0 } from "./core.cp";

const FEATURE_STD: bool = true;

/// Discriminant for `Element<N, E>` (`data::Element`).
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub enum ElementKind {
    /// A graph node element.
    Node = 0,
    /// A graph edge element.
    Edge = 1,
}

/// A graph element — either a node with weight `N` or an edge `(source, target, weight)` (`data::Element`).
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct Element<N, E> {
    /// Whether this element is a `Node` or an `Edge`.
    pub kind: ElementKind;
    /// Node weight (valid when `kind == .Node`).
    pub node_weight: N?;
    /// Edge source index (valid when `kind == .Edge`).
    pub source: usize = 0;
    /// Edge target index (valid when `kind == .Edge`).
    pub target: usize = 0;
    /// Edge weight (valid when `kind == .Edge`).
    pub edge_weight: E?;

    /// Construct an `Element::Node { weight }`.
    pub static fn node(weight: N): Element<N, E> {
        return Element<N, E>{
            kind: .Node,
            node_weight: weight,
            source: 0,
            target: 0,
            edge_weight: null,
        };
    }

    /// Construct an `Element::Edge { source, target, weight }`.
    pub static fn edge(source: usize, target: usize, weight: E): Element<N, E> {
        return Element<N, E>{
            kind: .Edge,
            node_weight: null,
            source: source,
            target: target,
            edge_weight: weight,
        };
    }

    /// Return `true` if this element is a node.
    pub fn is_node(): bool {
        return _.kind == .Node;
    }

    /// Return `true` if this element is an edge.
    pub fn is_edge(): bool {
        return _.kind == .Edge;
    }
}

/// Access node and edge weights (associated data) (`data::DataMap`).
pub trait DataMap<N, E> {
    /// Return the weight for node `id`, or `null` if it does not exist.
    fn node_weight(id: usize): N?;
    /// Return the weight for edge `id`, or `null` if it does not exist.
    fn edge_weight(id: usize): E?;
}

/// Access node and edge weights mutably (`data::DataMapMut`).
pub trait DataMapMut<N, E> {
    /// Update the weight for node `id`, returning `true` if it existed.
    fn set_node_weight(*_, id: usize, weight: N): bool;
    /// Update the weight for edge `id`, returning `true` if it existed.
    fn set_edge_weight(*_, id: usize, weight: E): bool;
}

/// A graph that can be extended with further nodes and edges (`data::Build`).
pub trait Build<N, E> {
    /// Add a new node with `weight` and return its identifier.
    fn build_add_node(*_, weight: N): usize;
    /// Add a new edge from `a` to `b` with `weight` if it does not already exist;
    /// return the edge id or `null` if an edge already existed.
    fn build_add_edge(*_, a: usize, b: usize, weight: E): usize?;
    /// Add or update the edge from `a` to `b` with `weight`, returning its edge id.
    fn build_update_edge(*_, a: usize, b: usize, weight: E): usize;
}

/// A graph that can be created with initial capacity (`data::Create`).
pub trait Create {
    /// Create a new graph with estimated capacity for `nodes` and `edges`.
    fn create_with_capacity(nodes: usize, edges: usize): bool;
}

/// Create a graph from an iterator of `Element<N, E>` (`data::FromElements`).
pub trait FromElements<N, E> {
    /// Populate this graph from a slice of `Element<N, E>` items.
    fn extend_from_elements(*_, elements: []Element<N, E>);
}

/// Iterator over graph `Element<N, E>` items (`data::ElementIterator`).
pub trait ElementIterator<N, E> {
    /// Return the next `Element<N, E>` or `null` when exhausted.
    fn next_element(*_): Element<N, E>?;
    /// Filter elements keeping only nodes.
    fn filter_nodes_only(): []Element<N, E>;
    /// Filter elements keeping only edges.
    fn filter_edges_only(): []Element<N, E>;
}

/// Concrete slice-backed `Element` stream supporting `filter_elements` and `ElementIterator`.
pub struct ElementStream<N, E> {
    /// Underlying elements array.
    pub elements: []Element<N, E>;
    /// Current read cursor.
    pub cursor: usize = 0;

    /// Construct a new `ElementStream` from a slice of elements.
    pub static fn new(elements: []Element<N, E>): ElementStream<N, E> {
        return ElementStream<N, E>{ elements: elements, cursor: 0 };
    }

    /// Return the underlying elements (`access0!`).
    pub fn inner_elements(): []Element<N, E> {
        return _.elements;
    }

    /// Return the number of remaining elements.
    pub fn remaining(): usize {
        if (_.cursor >= _.elements.len) {
            return 0;
        }
        return _.elements.len - _.cursor;
    }

    /// Reset the stream cursor to the beginning.
    pub fn reset(*_) {
        _.cursor = 0;
    }

    /// Count how many node elements are in the stream.
    pub fn count_nodes(): usize {
        let c: usize = 0;
        let i: usize = 0;
        while (i < _.elements.len) {
            if (_.elements[i].is_node()) {
                c += 1;
            }
            i += 1;
        }
        return c;
    }

    /// Count how many edge elements are in the stream.
    pub fn count_edges(): usize {
        let c: usize = 0;
        let i: usize = 0;
        while (i < _.elements.len) {
            if (_.elements[i].is_edge()) {
                c += 1;
            }
            i += 1;
        }
        return c;
    }
    /// Return the next `Element<N, E>` or `null` when exhausted.
    pub fn next_element(*_): Element<N, E>? {
        if (_.cursor >= _.elements.len) {
            return null;
        }
        let el = _.elements[_.cursor];
        _.cursor += 1;
        return el;
    }

    /// Filter elements keeping only nodes.
    pub fn filter_nodes_only(): []Element<N, E> {
        let out: []Element<N, E> = [];
        let i: usize = 0;
        while (i < _.elements.len) {
            if (_.elements[i].is_node()) {
                out.push(_.elements[i]);
            }
            i += 1;
        }
        return out;
    }

    /// Filter elements keeping only edges.
    pub fn filter_edges_only(): []Element<N, E> {
        let out: []Element<N, E> = [];
        let i: usize = 0;
        while (i < _.elements.len) {
            if (_.elements[i].is_edge()) {
                out.push(_.elements[i]);
            }
            i += 1;
        }
        return out;
    }
}

/// Concrete integer-weighted element stream implementing `ElementIterator<i64, i64>`.
pub struct IntElementStream {
    /// Underlying elements array.
    pub elements: []Element<i64, i64>;
    /// Current read cursor.
    pub cursor: usize = 0;

    /// Construct a new `IntElementStream`.
    pub static fn new(elements: []Element<i64, i64>): IntElementStream {
        return IntElementStream{ elements: elements, cursor: 0 };
    }
}

impl ElementIterator<i64, i64> for IntElementStream {
    fn next_element(*_): Element<i64, i64>? {
        if (_.cursor >= _.elements.len) {
            return null;
        }
        let el = _.elements[_.cursor];
        _.cursor += 1;
        return el;
    }

    fn filter_nodes_only(): []Element<i64, i64> {
        let out: []Element<i64, i64> = [];
        let i: usize = 0;
        while (i < _.elements.len) {
            if (_.elements[i].is_node()) {
                out.push(_.elements[i]);
            }
            i += 1;
        }
        return out;
    }

    fn filter_edges_only(): []Element<i64, i64> {
        let out: []Element<i64, i64> = [];
        let i: usize = 0;
        while (i < _.elements.len) {
            if (_.elements[i].is_edge()) {
                out.push(_.elements[i]);
            }
            i += 1;
        }
        return out;
    }
}

/// Filter `Element<N, E>` items by node index predicate (`data::FilterElements` helper).
///
/// Drops any `Node` at index `i` where `keep_node[i]` is `false`, remaps surviving node indices
/// compactly, and drops any `Edge` whose source or target was filtered out.
pub fn filter_elements_by_mask<N, E>(elements: []Element<N, E>, keep_node: []bool): []Element<N, E> {
    let map: []usize = [];
    let next_id: usize = 0;
    let i: usize = 0;
    while (i < keep_node.len) {
        if (keep_node[i]) {
            map.push(next_id);
            next_id += 1;
        } else {
            map.push(0xffffffffffffffff);
        }
        i += 1;
    }

    let out: []Element<N, E> = [];
    let node_idx: usize = 0;
    let k: usize = 0;
    while (k < elements.len) {
        let el = elements[k];
        if (el.is_node()) {
            if (node_idx < keep_node.len && keep_node[node_idx]) {
                out.push(el);
            }
            node_idx += 1;
        } else {
            let s = el.source;
            let t = el.target;
            if (s < map.len && t < map.len) {
                let ns = map[s];
                let nt = map[t];
                if (ns != 0xffffffffffffffff && nt != 0xffffffffffffffff) {
                    if (ew := el.edge_weight) {
                        out.push(Element<N, E>.edge(ns, nt, ew));
                    }
                }
            }
        }
        k += 1;
    }
    return out;
}
