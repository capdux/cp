// Cytoscape Export & Serialization: Cytoscape JSON, GraphML, Graphviz DOT, Adjacency Matrix, and Edge List CSV
// Ported from cytoscape/src/core/export.mjs
const std = @import("std");
import { GraphStore, NO_ELEM } from "./element.cp";
import { Collection } from "./collection.cp";
import { writeElementJson } from "./collectionData.cp";
import { Viewport } from "./coreViewport.cp";
import { appendJsonEscapedString, appendXmlEscapedString, trimTrailingZeros } from "./util.cp";

/// Export the full Cytoscape graph state as Cytoscape.js-compatible JSON (`cy.json()`).
pub fn exportCytoscapeJson(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    viewport: Viewport,
): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);

    try out.appendSlice(allocator, "{\"elements\":{\"nodes\":[");
    let firstNode = true;
    let i: usize = 0;
    while (i < store.elements.items.len) {
        if (!store.elements.items[i].removed && store.elements.items[i].isNode()) {
            if (!firstNode) try out.append(allocator, ',');
            try writeElementJson(allocator, store, i, &out);
            firstNode = false;
        }
        i += 1;
    }

    try out.appendSlice(allocator, "],\"edges\":[");
    let firstEdge = true;
    i = 0;
    while (i < store.elements.items.len) {
        if (!store.elements.items[i].removed && store.elements.items[i].isEdge()) {
            if (!firstEdge) try out.append(allocator, ',');
            try writeElementJson(allocator, store, i, &out);
            firstEdge = false;
        }
        i += 1;
    }

    let zbuf: [64]u8 = undefined;
    const zStr = std.fmt.bufPrint(&zbuf, "{d:.6}", .{viewport.zoomLevel}) catch "1";
    let pxbuf: [64]u8 = undefined;
    const pxStr = std.fmt.bufPrint(&pxbuf, "{d:.4}", .{viewport.panPos.x}) catch "0";
    let pybuf: [64]u8 = undefined;
    const pyStr = std.fmt.bufPrint(&pybuf, "{d:.4}", .{viewport.panPos.y}) catch "0";

    try out.appendSlice(allocator, "]},\"zoom\":");
    try out.appendSlice(allocator, trimTrailingZeros(zStr));
    try out.appendSlice(allocator, ",\"pan\":{\"x\":");
    try out.appendSlice(allocator, trimTrailingZeros(pxStr));
    try out.appendSlice(allocator, ",\"y\":");
    try out.appendSlice(allocator, trimTrailingZeros(pyStr));
    try out.appendSlice(allocator, "},\"zoomingEnabled\":");
    try out.appendSlice(allocator, if (viewport.zoomingEnabled) "true" else "false");
    try out.appendSlice(allocator, ",\"panningEnabled\":");
    try out.appendSlice(allocator, if (viewport.panningEnabled) "true" else "false");
    try out.appendSlice(allocator, ",\"boxSelectionEnabled\":");
    try out.appendSlice(allocator, if (viewport.boxSelectionEnabled) "true" else "false");
    try out.append(allocator, '}');
    return try out.toOwnedSlice(allocator);
}

/// Export graph in Graphviz DOT format (`digraph G { ... }` or `graph G { ... }`).
pub fn exportDot(allocator: std.mem.Allocator, store: *const GraphStore, directed: bool): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);

    try out.appendSlice(allocator, if (directed) "digraph G {\n" else "graph G {\n");
    const op = if (directed) " -> " else " -- ";

    for (elem of store.elements.items) {
        if (elem.removed) continue;
        if (elem.isNode()) {
            try out.appendSlice(allocator, "  ");
            try appendJsonEscapedString(allocator, &out, elem.id);
            try out.appendSlice(allocator, ";\n");
        }
    }
    for (elem of store.elements.items) {
        if (elem.removed) continue;
        if (elem.isEdge() && elem.sourceIdx != NO_ELEM && elem.targetIdx != NO_ELEM) {
            try out.appendSlice(allocator, "  ");
            try appendJsonEscapedString(allocator, &out, store.elements.items[elem.sourceIdx].id);
            try out.appendSlice(allocator, op);
            try appendJsonEscapedString(allocator, &out, store.elements.items[elem.targetIdx].id);
            try out.appendSlice(allocator, ";\n");
        }
    }

    try out.appendSlice(allocator, "}\n");
    return try out.toOwnedSlice(allocator);
}

/// Export graph in standard GraphML XML format.
pub fn exportGraphML(allocator: std.mem.Allocator, store: *const GraphStore, directed: bool): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);

    try out.appendSlice(allocator, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n");
    try out.appendSlice(allocator, "<graphml xmlns=\"http://graphml.graphdrawing.org/xmlns\">\n");
    try out.appendSlice(allocator, if (directed) "  <graph id=\"G\" edgedefault=\"directed\">\n" else "  <graph id=\"G\" edgedefault=\"undirected\">\n");

    for (elem of store.elements.items) {
        if (elem.removed) continue;
        if (elem.isNode()) {
            try out.appendSlice(allocator, "    <node id=\"");
            try appendXmlEscapedString(allocator, &out, elem.id);
            try out.appendSlice(allocator, "\"/>\n");
        }
    }
    for (elem of store.elements.items) {
        if (elem.removed) continue;
        if (elem.isEdge() && elem.sourceIdx != NO_ELEM && elem.targetIdx != NO_ELEM) {
            try out.appendSlice(allocator, "    <edge id=\"");
            try appendXmlEscapedString(allocator, &out, elem.id);
            try out.appendSlice(allocator, "\" source=\"");
            try appendXmlEscapedString(allocator, &out, store.elements.items[elem.sourceIdx].id);
            try out.appendSlice(allocator, "\" target=\"");
            try appendXmlEscapedString(allocator, &out, store.elements.items[elem.targetIdx].id);
            try out.appendSlice(allocator, "\"/>\n");
        }
    }

    try out.appendSlice(allocator, "  </graph>\n</graphml>\n");
    return try out.toOwnedSlice(allocator);
}
