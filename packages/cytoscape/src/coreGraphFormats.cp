// Cytoscape Additional Graph Interchange Formats:
// Graphviz DOT Importer, Pajek (.net) Exporter/Importer, Matrix Market (.mtx) Exporter, and Mermaid Flowchart Exporter
const std = @import("std");
import { GraphStore, NO_ELEM } from "./element.cp";
import { Point } from "./math.cp";
import { trimAscii, isAsciiSpace, isAsciiAlnum, parseFloatLoose } from "./util.cp";

fn isDotIdent(ch: u8): bool {
    return isAsciiAlnum(ch) || ch == '_' || ch == '-' || ch == '.';
}

fn readDotToken(src: []const u8, pos: *usize): []const u8 {
    while (pos.* < src.len && isAsciiSpace(src[pos.*])) pos.* += 1;
    if (pos.* >= src.len) return "";
    if (src[pos.*] == '"') {
        pos.* += 1;
        const start = pos.*;
        while (pos.* < src.len && src[pos.*] != '"') {
            if (src[pos.*] == '\\' && pos.* + 1 < src.len) pos.* += 2 else pos.* += 1;
        }
        const tok = src[start..pos.*];
        if (pos.* < src.len) pos.* += 1;
        return tok;
    }
    const start = pos.*;
    while (pos.* < src.len && isDotIdent(src[pos.*])) pos.* += 1;
    return src[start..pos.*];
}

/// Import a Graphviz DOT string (`digraph G { a -> b; b -> c; }`) into `store`.
pub fn importDot(allocator: std.mem.Allocator, store: *GraphStore, dotSrc: []const u8): !usize {
    let added: usize = 0;
    const openBrace = std.mem.indexOfScalar(u8, dotSrc, '{') orelse return 0;
    const closeBrace = std.mem.lastIndexOfScalar(u8, dotSrc, '}') orelse dotSrc.len;
    if (closeBrace <= openBrace + 1) return 0;

    const body = dotSrc[openBrace + 1..closeBrace];
    let pos: usize = 0;

    while (pos < body.len) {
        // Skip whitespace and semicolons
        while (pos < body.len && (isAsciiSpace(body[pos]) || body[pos] == ';')) pos += 1;
        if (pos >= body.len) break;

        // Skip attribute brackets `[...]` or comments `//...`
        if (body[pos] == '/' && pos + 1 < body.len && body[pos + 1] == '/') {
            while (pos < body.len && body[pos] != '\n') pos += 1;
            continue;
        }
        if (body[pos] == '[') {
            while (pos < body.len && body[pos] != ']') pos += 1;
            if (pos < body.len) pos += 1;
            continue;
        }

        const firstTok = readDotToken(body, &pos);
        if (firstTok.len == 0) {
            pos += 1;
            continue;
        }

        // Skip graph/node/edge global attribute statements
        if (std.mem.eql(u8, firstTok, "node") || std.mem.eql(u8, firstTok, "edge") || std.mem.eql(u8, firstTok, "graph")) {
            while (pos < body.len && body[pos] != ';' && body[pos] != '\n') pos += 1;
            continue;
        }

        if (store.getIndexById(firstTok) == null) {
            * = try store.addNode(allocator, firstTok, Point.zero(), "", "");
            added += 1;
        }

        // Parse chained edges: a -> b -> c or a -- b
        let prevNode = firstTok;
        while (pos < body.len) {
            while (pos < body.len && isAsciiSpace(body[pos])) pos += 1;
            if (pos + 1 < body.len && ((body[pos] == '-' && body[pos + 1] == '>') || (body[pos] == '-' && body[pos + 1] == '-'))) {
                pos += 2;
                const nextTok = readDotToken(body, &pos);
                if (nextTok.len == 0) break;
                if (store.getIndexById(nextTok) == null) {
                    * = try store.addNode(allocator, nextTok, Point.zero(), "", "");
                    added += 1;
                }
                * = try store.addEdge(allocator, "", prevNode, nextTok, "");
                added += 1;
                prevNode = nextTok;
            } else {
                break;
            }
        }

        // Skip trailing `[...]` attributes on statement
        while (pos < body.len && isAsciiSpace(body[pos])) pos += 1;
        if (pos < body.len && body[pos] == '[') {
            while (pos < body.len && body[pos] != ']') pos += 1;
            if (pos < body.len) pos += 1;
        }
    }

    return added;
}

/// Export graph in Mermaid flowchart syntax (`flowchart TD` or `flowchart LR`).
pub fn exportMermaid(allocator: std.mem.Allocator, store: *const GraphStore, leftToRight: bool): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);

    try out.appendSlice(allocator, if (leftToRight) "flowchart LR\n" else "flowchart TD\n");

    for (elem of store.elements.items) {
        if (elem.removed || !elem.isNode()) continue;
        const lbl = if (elem.style.label.len > 0) elem.style.label else elem.id;
        const line = try std.fmt.allocPrint(allocator, "  {s}[\"{s}\"]\n", .{ elem.id, lbl });
        defer allocator.free(line);
        try out.appendSlice(allocator, line);
    }

    for (elem of store.elements.items) {
        if (elem.removed || !elem.isEdge() || elem.sourceIdx == NO_ELEM || elem.targetIdx == NO_ELEM) continue;
        const line = try std.fmt.allocPrint(allocator, "  {s} --> {s}\n", .{
            store.elements.items[elem.sourceIdx].id,
            store.elements.items[elem.targetIdx].id,
        });
        defer allocator.free(line);
        try out.appendSlice(allocator, line);
    }

    return try out.toOwnedSlice(allocator);
}

/// Export graph in Pajek `.net` format (`*Vertices N` / `*Arcs`).
pub fn exportPajek(allocator: std.mem.Allocator, store: *const GraphStore, directed: bool): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);

    const total = store.elements.items.len;
    let elemToOneBased = try allocator.alloc(usize, total);
    defer allocator.free(elemToOneBased);
    @memset(elemToOneBased, 0);

    let nodes = std.ArrayListUnmanaged(usize).empty;
    defer nodes.deinit(allocator);
    let i: usize = 0;
    while (i < total) {
        if (!store.elements.items[i].removed && store.elements.items[i].isNode()) {
            elemToOneBased[i] = nodes.items.len + 1;
            try nodes.append(allocator, i);
        }
        i += 1;
    }

    const hdr = try std.fmt.allocPrint(allocator, "*Vertices {d}\n", .{nodes.items.len});
    defer allocator.free(hdr);
    try out.appendSlice(allocator, hdr);

    i = 0;
    while (i < nodes.items.len) {
        const line = try std.fmt.allocPrint(allocator, "{d} \"{s}\"\n", .{ i + 1, store.elements.items[nodes.items[i]].id });
        defer allocator.free(line);
        try out.appendSlice(allocator, line);
        i += 1;
    }

    try out.appendSlice(allocator, if (directed) "*Arcs\n" else "*Edges\n");
    for (elem of store.elements.items) {
        if (elem.removed || !elem.isEdge() || elem.sourceIdx == NO_ELEM || elem.targetIdx == NO_ELEM) continue;
        const u = elemToOneBased[elem.sourceIdx];
        const v = elemToOneBased[elem.targetIdx];
        if (u > 0 && v > 0) {
            const w = elem.data.getFloat("weight") orelse 1.0;
            const line = try std.fmt.allocPrint(allocator, "{d} {d} {d:.4}\n", .{ u, v, w });
            defer allocator.free(line);
            try out.appendSlice(allocator, line);
        }
    }

    return try out.toOwnedSlice(allocator);
}
