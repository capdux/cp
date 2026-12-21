// Cytoscape Compact Binary Graph Codec ("CYTO" v1) & Matrix Market (.mtx) Exporter
// Enables ultra-fast zero-JSON-overhead serialization & deserialization of GraphStore snapshots
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { GraphStore, NO_ELEM } from "./element.cp";
import { Point } from "./math.cp";
import { fnv1a32 } from "./hash.cp";

pub const BINARY_MAGIC: []const u8 = "CYTO";
pub const BINARY_VERSION: u16 = 1;

fn writeU16Le(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), v: u16): !void {
    try out.append(allocator, @as(u8, @truncate(v & 0xFF)));
    try out.append(allocator, @as(u8, @truncate((v >> 8) & 0xFF)));
}

fn writeU32Le(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), v: u32): !void {
    try out.append(allocator, @as(u8, @truncate(v & 0xFF)));
    try out.append(allocator, @as(u8, @truncate((v >> 8) & 0xFF)));
    try out.append(allocator, @as(u8, @truncate((v >> 16) & 0xFF)));
    try out.append(allocator, @as(u8, @truncate((v >> 24) & 0xFF)));
}

fn writeF64Le(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), v: f64): !void {
    const bits: u64 = @bitCast(v);
    let shift: u6 = 0;
    let i: usize = 0;
    while (i < 8) {
        try out.append(allocator, @as(u8, @truncate((bits >> shift) & 0xFF)));
        if (i < 7) shift += 8;
        i += 1;
    }
}

fn writeStr(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), s: []const u8): !void {
    try writeU32Le(allocator, out, @as(u32, @truncate(s.len)));
    try out.appendSlice(allocator, s);
}

fn readU16Le(buf: []const u8, pos: *usize): !u16 {
    if (pos.* + 2 > buf.len) return error.UnexpectedEof;
    const v: u16 = @as(u16, buf[pos.*]) | (@as(u16, buf[pos.* + 1]) << 8);
    pos.* += 2;
    return v;
}

fn readU32Le(buf: []const u8, pos: *usize): !u32 {
    if (pos.* + 4 > buf.len) return error.UnexpectedEof;
    const v: u32 = @as(u32, buf[pos.*])
        | (@as(u32, buf[pos.* + 1]) << 8)
        | (@as(u32, buf[pos.* + 2]) << 16)
        | (@as(u32, buf[pos.* + 3]) << 24);
    pos.* += 4;
    return v;
}

fn readF64Le(buf: []const u8, pos: *usize): !f64 {
    if (pos.* + 8 > buf.len) return error.UnexpectedEof;
    let bits: u64 = 0;
    let shift: u6 = 0;
    let i: usize = 0;
    while (i < 8) {
        bits |= @as(u64, buf[pos.* + i]) << shift;
        if (i < 7) shift += 8;
        i += 1;
    }
    pos.* += 8;
    return @bitCast(bits);
}

fn readStr(buf: []const u8, pos: *usize): ![]const u8 {
    const len = @as(usize, try readU32Le(buf, pos));
    if (pos.* + len > buf.len) return error.UnexpectedEof;
    const s = buf[pos.*..pos.* + len];
    pos.* += len;
    return s;
}

/// Encode active nodes & edges of `store` into compact binary format with trailing FNV-1a 32-bit checksum.
pub fn encodeGraphBinary(allocator: std.mem.Allocator, store: *const GraphStore): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);

    try out.appendSlice(allocator, BINARY_MAGIC);
    try writeU16Le(allocator, &out, BINARY_VERSION);
    try writeU32Le(allocator, &out, @as(u32, @truncate(store.activeNodeCount)));
    try writeU32Le(allocator, &out, @as(u32, @truncate(store.activeEdgeCount)));

    for (elem of store.elements.items) {
        if (elem.removed || !elem.isNode()) continue;
        try writeStr(allocator, &out, elem.id);
        const parentId: []const u8 = if (elem.parentIdx != NO_ELEM && elem.parentIdx < store.elements.items.len)
            store.elements.items[elem.parentIdx].id
        else
            "";
        try writeStr(allocator, &out, parentId);
        const cls = try elem.classes.join(allocator, " ");
        defer { unsafe { allocator.free(cls); } }
        try writeStr(allocator, &out, cls);
        try writeF64Le(allocator, &out, elem.position.x);
        try writeF64Le(allocator, &out, elem.position.y);
        const flags: u8 = (if (elem.selected) @as(u8, 1) else 0) | (if (elem.locked) @as(u8, 2) else 0);
        try out.append(allocator, flags);
    }

    for (elem of store.elements.items) {
        if (elem.removed || !elem.isEdge() || elem.sourceIdx == NO_ELEM || elem.targetIdx == NO_ELEM) continue;
        try writeStr(allocator, &out, elem.id);
        try writeStr(allocator, &out, store.elements.items[elem.sourceIdx].id);
        try writeStr(allocator, &out, store.elements.items[elem.targetIdx].id);
        const cls = try elem.classes.join(allocator, " ");
        defer { unsafe { allocator.free(cls); } }
        try writeStr(allocator, &out, cls);
        const w = elem.data.getFloat("weight") orelse 1.0;
        try writeF64Le(allocator, &out, w);
    }

    const checksum = fnv1a32(out.items);
    try writeU32Le(allocator, &out, checksum);
    return try out.toOwnedSlice(allocator);
}

/// Decode a compact binary graph buffer back into `store`, verifying magic header and FNV-1a checksum.
pub fn decodeGraphBinary(allocator: std.mem.Allocator, store: *GraphStore, data: []const u8): !usize {
    if (data.len < 18) return error.InvalidBinaryHeader;
    if (!std.mem.eql(u8, data[0..4], BINARY_MAGIC)) return error.InvalidBinaryMagic;

    const payload = data[0..data.len - 4];
    let cpos = data.len - 4;
    const expectedCsum = try readU32Le(data, &cpos);
    if (fnv1a32(payload) != expectedCsum) return error.ChecksumMismatch;

    let pos: usize = 4;
    const ver = try readU16Le(payload, &pos);
    if (ver != BINARY_VERSION) return error.UnsupportedBinaryVersion;

    const nodeCount = @as(usize, try readU32Le(payload, &pos));
    const edgeCount = @as(usize, try readU32Le(payload, &pos));

    let added: usize = 0;
    let i: usize = 0;
    while (i < nodeCount) {
        const id = try readStr(payload, &pos);
        const parentId = try readStr(payload, &pos);
        const cls = try readStr(payload, &pos);
        const px = try readF64Le(payload, &pos);
        const py = try readF64Le(payload, &pos);
        if (pos >= payload.len) return error.UnexpectedEof;
        const flags = payload[pos];
        pos += 1;

        const idx = try store.addNode(allocator, id, Point{ x: px, y: py }, parentId, cls);
        store.elements.items[idx].selected = (flags & 1) != 0;
        store.elements.items[idx].locked = (flags & 2) != 0;
        added += 1;
        i += 1;
    }

    i = 0;
    while (i < edgeCount) {
        const id = try readStr(payload, &pos);
        const srcId = try readStr(payload, &pos);
        const tgtId = try readStr(payload, &pos);
        const cls = try readStr(payload, &pos);
        const w = try readF64Le(payload, &pos);

        const idx = try store.addEdge(allocator, id, srcId, tgtId, cls);
        try store.elements.items[idx].data.setFloat(allocator, "weight", w);
        added += 1;
        i += 1;
    }
    return added;
}

/// Export graph in Matrix Market Coordinate Real General (`.mtx`) format.
pub fn exportMatrixMarket(allocator: std.mem.Allocator, store: *const GraphStore): ![]u8 {
    let out = OwnedBytes.init(allocator);

    const total = store.elements.items.len;
    let elemToOne = try unsafe { allocator.alloc(usize, total) };
    defer { unsafe { allocator.free(elemToOne); } }
    @memset(elemToOne, 0);

    let n: usize = 0;
    let i: usize = 0;
    while (i < total) {
        if (!store.elements.items[i].removed && store.elements.items[i].isNode()) {
            n += 1;
            elemToOne[i] = n;
        }
        i += 1;
    }

    let nnz: usize = 0;
    for (e of store.elements.items) {
        if (!e.removed && e.isEdge() && e.sourceIdx != NO_ELEM && e.targetIdx != NO_ELEM) nnz += 1;
    }

    const hdr = try std.fmt.allocPrint(allocator, "%%MatrixMarket matrix coordinate real general\n{d} {d} {d}\n", .{ n, n, nnz });
    defer { unsafe { allocator.free(hdr); } }
    try out.appendSlice(hdr);

    for (e of store.elements.items) {
        if (e.removed || !e.isEdge() || e.sourceIdx == NO_ELEM || e.targetIdx == NO_ELEM) continue;
        const u = elemToOne[e.sourceIdx];
        const v = elemToOne[e.targetIdx];
        if (u > 0 && v > 0) {
            const w = e.data.getFloat("weight") orelse 1.0;
            const line = try std.fmt.allocPrint(allocator, "{d} {d} {d:.6}\n", .{ u, v, w });
            defer { unsafe { allocator.free(line); } }
            try out.appendSlice(line);
        }
    }
    return try out.toOwnedSlice();
}
