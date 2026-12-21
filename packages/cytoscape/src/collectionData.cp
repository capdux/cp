// Cytoscape Collection Data, Scratchpad, and Element JSON Serialization
// Ported from cytoscape/src/collection/data.mjs
const std = @import("std");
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
pub fn writeElementJson(allocator: std.mem.Allocator, store: *const GraphStore, idx: usize, out: *std.ArrayListUnmanaged(u8)): !void {
    const elem = &store.elements.items[idx];
    try out.appendSlice(allocator, "{\"data\":");
    try elem.data.writeJson(allocator, out);
    if (elem.isNode()) {
        let pbuf: [96]u8 = undefined;
        const xStr = std.fmt.bufPrint(&pbuf, "{d:.4}", .{elem.position.x}) catch "0";
        try out.appendSlice(allocator, ",\"position\":{\"x\":");
        try out.appendSlice(allocator, trimTrailingZeros(xStr));
        let ybuf: [96]u8 = undefined;
        const yStr = std.fmt.bufPrint(&ybuf, "{d:.4}", .{elem.position.y}) catch "0";
        try out.appendSlice(allocator, ",\"y\":");
        try out.appendSlice(allocator, trimTrailingZeros(yStr));
        try out.append(allocator, '}');
    }
    try out.appendSlice(allocator, ",\"group\":");
    try appendJsonEscapedString(allocator, out, if (elem.isNode()) "nodes" else "edges");
    try out.appendSlice(allocator, ",\"removed\":");
    try out.appendSlice(allocator, if (elem.removed) "true" else "false");
    try out.appendSlice(allocator, ",\"selected\":");
    try out.appendSlice(allocator, if (elem.selected) "true" else "false");
    try out.appendSlice(allocator, ",\"selectable\":");
    try out.appendSlice(allocator, if (elem.selectable) "true" else "false");
    try out.appendSlice(allocator, ",\"locked\":");
    try out.appendSlice(allocator, if (elem.locked) "true" else "false");
    try out.appendSlice(allocator, ",\"grabbable\":");
    try out.appendSlice(allocator, if (elem.grabbable) "true" else "false");
    try out.appendSlice(allocator, ",\"classes\":");
    const cls = try elem.classes.join(allocator, " ");
    defer { unsafe { allocator.free(cls); } }
    try appendJsonEscapedString(allocator, out, cls);
    try out.append(allocator, '}');
}

/// Serialize a collection of elements as a JSON array.
pub fn collectionToJson(allocator: std.mem.Allocator, store: *const GraphStore, col: *const Collection): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    try out.append(allocator, '[');
    let first = true;
    for (idx of col.ids.items) {
        if (idx >= store.elements.items.len) continue;
        if (!first) try out.append(allocator, ',');
        try writeElementJson(allocator, store, idx, &out);
        first = false;
    }
    try out.append(allocator, ']');
    return try out.toOwnedSlice(allocator);
}
