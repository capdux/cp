// Cytoscape Collection Data, Scratchpad, and Element JSON Serialization
// Ported from cytoscape/src/collection/data.mjs
const std = @import("std");
import { OwnedBytes } from "cap:col";
import { GraphStore, Element, ElementGroup, NO_ELEM } from "./element.cp";
import { Collection } from "./collection.cp";
import { Value, appendJsonEscapedString, trimTrailingZeros } from "./util.cp";

/// Get a data property from the first element in `col`.
pub fn collectionGetData(store: *const GraphStore, col: *const Collection, key: []const u8): Value? {
    const idx = col.first() orelse return null;
    if (idx >= store.elements.items.len) return null;
    return store.elements.items[idx].data.get(key);
}

/// Set a data property on all elements in `col`.
pub fn collectionSetData(allocator: std.mem.Allocator, store: *GraphStore, col: *const Collection, key: []const u8, val: Value): !void {
    for (idx of col.ids.items) {
        if (idx >= store.elements.items.len) continue;
        const cloned = try val.clone(allocator);
        try store.elements.items[idx].data.set(allocator, key, cloned);
    }
}

/// Remove a data property from all elements in `col`.
pub fn collectionRemoveData(allocator: std.mem.Allocator, store: *GraphStore, col: *const Collection, key: []const u8) {
    for (idx of col.ids.items) {
        if (idx >= store.elements.items.len) continue;
        * = store.elements.items[idx].data.remove(allocator, key);
    }
}

/// Serialize a single element to Cytoscape JSON object format.
pub fn writeElementJson(allocator: std.mem.Allocator, store: *const GraphStore, idx: usize, out: *OwnedBytes): !void {
    const elem = &store.elements.items[idx];
    try out.appendSlice("{\"data\":");
    try elem.data.writeJson(allocator, out);
    if (elem.isNode()) {
        let pbuf: [96]u8 = undefined;
        const xStr = std.fmt.bufPrint(&pbuf, "{d:.4}", .{elem.position.x}) catch "0";
        try out.appendSlice(",\"position\":{\"x\":");
        try out.appendSlice(trimTrailingZeros(xStr));
        let ybuf: [96]u8 = undefined;
        const yStr = std.fmt.bufPrint(&ybuf, "{d:.4}", .{elem.position.y}) catch "0";
        try out.appendSlice(",\"y\":");
        try out.appendSlice(trimTrailingZeros(yStr));
        try out.appendByte('}');
    }
    try out.appendSlice(",\"group\":");
    try appendJsonEscapedString(allocator, out, if (elem.isNode()) "nodes" else "edges");
    try out.appendSlice(",\"removed\":");
    try out.appendSlice(if (elem.removed) "true" else "false");
    try out.appendSlice(",\"selected\":");
    try out.appendSlice(if (elem.selected) "true" else "false");
    try out.appendSlice(",\"selectable\":");
    try out.appendSlice(if (elem.selectable) "true" else "false");
    try out.appendSlice(",\"locked\":");
    try out.appendSlice(if (elem.locked) "true" else "false");
    try out.appendSlice(",\"grabbable\":");
    try out.appendSlice(if (elem.grabbable) "true" else "false");
    try out.appendSlice(",\"classes\":");
    const cls = try elem.classes.join(allocator, " ");
    defer { unsafe { allocator.free(cls); } }
    try appendJsonEscapedString(allocator, out, cls);
    try out.appendByte('}');
}

/// Serialize a collection of elements as a JSON array.
pub fn collectionToJson(allocator: std.mem.Allocator, store: *const GraphStore, col: *const Collection): ![]u8 {
    let out = OwnedBytes.init(allocator);
    try out.appendByte('[');
    let first = true;
    for (idx of col.ids.items) {
        if (idx >= store.elements.items.len) continue;
        if (!first) try out.appendByte(',');
        try writeElementJson(allocator, store, idx, &out);
        first = false;
    }
    try out.appendByte(']');
    return try out.toOwnedSlice();
}
