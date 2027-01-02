// Cytoscape Export & Serialization: Cytoscape JSON, GraphML, Graphviz DOT, Adjacency Matrix, and Edge List CSV
// Ported from cytoscape/src/core/export.mjs
const std = @import("std");
import { OwnedBytes } from "cap:col";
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
    let out = OwnedBytes.init(allocator);

    try out.appendSlice("{\"elements\":{\"nodes\":[");
    let firstNode = true;
    let i: usize = 0;
    while (i < store.elements.items.len) {
        if (!store.elements.items[i].removed && store.elements.items[i].isNode()) {
            if (!firstNode) try out.appendByte(',');
            try writeElementJson(allocator, store, i, &out);
            firstNode = false;
        }
        i += 1;
    }

    try out.appendSlice("],\"edges\":[");
    let firstEdge = true;
    i = 0;
    while (i < store.elements.items.len) {
        if (!store.elements.items[i].removed && store.elements.items[i].isEdge()) {
            if (!firstEdge) try out.appendByte(',');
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

    try out.appendSlice("]},\"zoom\":");
    try out.appendSlice(trimTrailingZeros(zStr));
    try out.appendSlice(",\"pan\":{\"x\":");
    try out.appendSlice(trimTrailingZeros(pxStr));
    try out.appendSlice(",\"y\":");
    try out.appendSlice(trimTrailingZeros(pyStr));
    try out.appendSlice("},\"zoomingEnabled\":");
    try out.appendSlice(if (viewport.zoomingEnabled) "true" else "false");
    try out.appendSlice(",\"panningEnabled\":");
    try out.appendSlice(if (viewport.panningEnabled) "true" else "false");
    try out.appendSlice(",\"boxSelectionEnabled\":");
    try out.appendSlice(if (viewport.boxSelectionEnabled) "true" else "false");
    try out.appendByte('}');
    return try out.toOwnedSlice();
}

/// Export graph in Graphviz DOT format (`digraph G { ... }` or `graph G { ... }`).
pub fn exportDot(allocator: std.mem.Allocator, store: *const GraphStore, directed: bool): ![]u8 {
    let out = OwnedBytes.init(allocator);

    try out.appendSlice(if (directed) "digraph G {\n" else "graph G {\n");
    const op = if (directed) " -> " else " -- ";

    for (elem of store.elements.items) {
        if (elem.removed) continue;
        if (elem.isNode()) {
            try out.appendSlice("  ");
            try appendJsonEscapedString(allocator, &out, elem.id);
            try out.appendSlice(";\n");
        }
    }
    for (elem of store.elements.items) {
        if (elem.removed) continue;
        if (elem.isEdge() && elem.sourceIdx != NO_ELEM && elem.targetIdx != NO_ELEM) {
            try out.appendSlice("  ");
            try appendJsonEscapedString(allocator, &out, store.elements.items[elem.sourceIdx].id);
            try out.appendSlice(op);
            try appendJsonEscapedString(allocator, &out, store.elements.items[elem.targetIdx].id);
            try out.appendSlice(";\n");
        }
    }

    try out.appendSlice("}\n");
    return try out.toOwnedSlice();
}

/// Export graph in standard GraphML XML format.
pub fn exportGraphML(allocator: std.mem.Allocator, store: *const GraphStore, directed: bool): ![]u8 {
    let out = OwnedBytes.init(allocator);

    try out.appendSlice("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n");
    try out.appendSlice("<graphml xmlns=\"http://graphml.graphdrawing.org/xmlns\">\n");
    try out.appendSlice(if (directed) "  <graph id=\"G\" edgedefault=\"directed\">\n" else "  <graph id=\"G\" edgedefault=\"undirected\">\n");

    for (elem of store.elements.items) {
        if (elem.removed) continue;
        if (elem.isNode()) {
            try out.appendSlice("    <node id=\"");
            try appendXmlEscapedString(allocator, &out, elem.id);
            try out.appendSlice("\"/>\n");
        }
    }
    for (elem of store.elements.items) {
        if (elem.removed) continue;
        if (elem.isEdge() && elem.sourceIdx != NO_ELEM && elem.targetIdx != NO_ELEM) {
            try out.appendSlice("    <edge id=\"");
            try appendXmlEscapedString(allocator, &out, elem.id);
            try out.appendSlice("\" source=\"");
            try appendXmlEscapedString(allocator, &out, store.elements.items[elem.sourceIdx].id);
            try out.appendSlice("\" target=\"");
            try appendXmlEscapedString(allocator, &out, store.elements.items[elem.targetIdx].id);
            try out.appendSlice("\"/>\n");
        }
    }

    try out.appendSlice("  </graph>\n</graphml>\n");
    return try out.toOwnedSlice();
}
