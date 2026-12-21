// Cytoscape Sparse Graph Matrix (CSR) & Linear Algebra Utilities for Large-Scale Graph Analytics
const std = @import("std");
import { GraphStore, NO_ELEM } from "./element.cp";
import { Collection } from "./collection.cp";
import { defaultEdgeWeight } from "./algorithmsShortestPath.cp";

/// Compressed Sparse Row (CSR) representation of a graph adjacency matrix for memory-efficient SpMV.
pub struct CsrGraphMatrix {
    pub numNodes: usize = 0,
    pub nodeIds: []usize = &.{},
    pub elemToDense: []usize = &.{},
    pub rowPtr: []usize = &.{},
    pub colIdx: []usize = &.{},
    pub values: []f64 = &.{},

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.nodeIds.len > 0) unsafe { allocator.free(_.nodeIds); }
        if (_.elemToDense.len > 0) unsafe { allocator.free(_.elemToDense); }
        if (_.rowPtr.len > 0) unsafe { allocator.free(_.rowPtr); }
        if (_.colIdx.len > 0) unsafe { allocator.free(_.colIdx); }
        if (_.values.len > 0) unsafe { allocator.free(_.values); }
    }

    pub fn nnz(): usize {
        return _.colIdx.len;
    }

    /// Sparse Matrix-Vector multiplication: `out = A * x`.
    pub fn spmv(x: []const f64, out: []f64) {
        let r: usize = 0;
        while (r < _.numNodes) {
            let sum: f64 = 0.0;
            let k = _.rowPtr[r];
            const end = _.rowPtr[r + 1];
            while (k < end) {
                sum += _.values[k] * x[_.colIdx[k]];
                k += 1;
            }
            out[r] = sum;
            r += 1;
        }
    }

    /// Row sum (weighted out-degree) of dense node `r`.
    pub fn rowSum(r: usize): f64 {
        if (r >= _.numNodes) return 0.0;
        let sum: f64 = 0.0;
        let k = _.rowPtr[r];
        const end = _.rowPtr[r + 1];
        while (k < end) {
            sum += _.values[k];
            k += 1;
        }
        return sum;
    }
}

/// Build a CSR sparse adjacency matrix directly from a Cytoscape `GraphStore` subgraph.
pub fn buildCsrMatrix(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    scope: *const Collection,
    directed: bool,
): !CsrGraphMatrix {
    const total = store.elements.items.len;
    let elemToDense = try unsafe { allocator.alloc(usize, total) };
    errdefer { unsafe { allocator.free(elemToDense); } }
    @memset(elemToDense, NO_ELEM);

    let nodes = std.ArrayListUnmanaged(usize).empty;
    errdefer nodes.deinit(allocator);
    for (idx of scope.ids.items) {
        if (idx < total && !store.elements.items[idx].removed && store.elements.items[idx].isNode()) {
            elemToDense[idx] = nodes.items.len;
            try nodes.append(allocator, idx);
        }
    }

    const n = nodes.items.len;
    const nodeIds = try nodes.toOwnedSlice(allocator);
    errdefer { unsafe { allocator.free(nodeIds); } }

    let rowPtr = try unsafe { allocator.alloc(usize, n + 1) };
    errdefer { unsafe { allocator.free(rowPtr); } }
    let colList = std.ArrayListUnmanaged(usize).empty;
    errdefer colList.deinit(allocator);
    let valList = std.ArrayListUnmanaged(f64).empty;
    errdefer valList.deinit(allocator);

    let r: usize = 0;
    while (r < n) {
        rowPtr[r] = colList.items.len;
        const uElem = nodeIds[r];
        for (eIdx of store.elements.items[uElem].incidentEdges.items) {
            const edge = &store.elements.items[eIdx];
            if (edge.removed || !scope.contains(eIdx)) continue;
            if (directed && edge.sourceIdx != uElem) continue;
            const vElem = if (edge.sourceIdx == uElem) edge.targetIdx else edge.sourceIdx;
            if (vElem == NO_ELEM) continue;
            const c = elemToDense[vElem];
            if (c != NO_ELEM) {
                try colList.append(allocator, c);
                try valList.append(allocator, defaultEdgeWeight(store, eIdx));
            }
        }
        r += 1;
    }
    rowPtr[n] = colList.items.len;

    return CsrGraphMatrix{
        numNodes: n,
        nodeIds: nodeIds,
        elemToDense: elemToDense,
        rowPtr: rowPtr,
        colIdx: try colList.toOwnedSlice(allocator),
        values: try valList.toOwnedSlice(allocator),
    };
}
