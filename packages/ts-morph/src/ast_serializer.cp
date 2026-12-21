// AST JSON serializer, indented tree dumper, structural AST hashing, and node-level diffing.
import { strEq } from "cap:ascii";
import { SyntaxKind, syntaxKindName } from "./syntax_kind.cp";
import { CodeBlockWriter } from "./code_writer.cp";
import { AstTree, Node, NodeId, NO_NODE } from "./ast_node.cp";
import { SourceFile } from "./source_file.cp";
const std = @import("std");

/// Options controlling AST serialization and pretty-printing.
pub struct AstDumpOptions {
    include_positions: bool = true,
    include_text: bool = true,
    include_flags: bool = false,
    max_depth: usize = 64,
    max_text_preview: usize = 80,
}

/// Serialize an AST subtree rooted at `node` into a formatted JSON string (ESTree-style).
pub fn dumpAstToJson(alloc: std.mem.Allocator, node: Node, opts: AstDumpOptions): []u8! {
    let w = CodeBlockWriter.initDefault(alloc);
    defer w.deinit();
    try writeNodeJson(&w, node, opts, 0);
    return try w.toOwnedSlice();
}

fn writeNodeJson(w: *CodeBlockWriter, node: Node, opts: AstDumpOptions, depth: usize): !void {
    try w.write("{");
    try w.write("\"kind\":");
    try w.quote(node.getKindName());

    if (opts.include_positions) {
        try w.write(",\"start\":");
        try w.writeUint(@intCast(node.getStart()));
        try w.write(",\"end\":");
        try w.writeUint(@intCast(node.getEnd()));
        try w.write(",\"line\":");
        try w.writeUint(@intCast(node.getStartLineNumber()));
    }

    if (opts.include_flags) {
        try w.write(",\"modifierFlags\":");
        try w.writeUint(@intCast(node.getModifierFlags()));
        try w.write(",\"nodeFlags\":");
        try w.writeUint(@intCast(node.getNodeFlags()));
    }

    if (name_node := node.getNameNode()) {
        try w.write(",\"name\":");
        try w.quote(name_node.getText());
    }

    if (opts.include_text and node.getChildCount() == 0) {
        const raw = node.getText();
        const preview = if (raw.len > opts.max_text_preview) raw[0..opts.max_text_preview] else raw;
        try w.write(",\"text\":");
        try w.quote(preview);
    }

    const child_ids = node.getChildIds();
    if (child_ids.len > 0 and depth < opts.max_depth) {
        try w.write(",\"children\":[");
        let i: usize = 0;
        while (i < child_ids.len) : (i += 1) {
            if (i > 0) try w.write(",");
            const child = Node{ tree: node.tree, id: child_ids[i] };
            try writeNodeJson(w, child, opts, depth + 1);
        }
        try w.write("]");
    }

    try w.write("}");
}

/// Dump an AST subtree as a readable indented tree (useful for debugging and snapshot testing).
pub fn dumpAstToTreeText(alloc: std.mem.Allocator, node: Node, opts: AstDumpOptions): []u8! {
    let w = CodeBlockWriter.initDefault(alloc);
    defer w.deinit();
    try writeNodeTree(&w, node, opts, 0);
    return try w.toOwnedSlice();
}

fn writeNodeTree(w: *CodeBlockWriter, node: Node, opts: AstDumpOptions, depth: usize): !void {
    let d: usize = 0;
    while (d < depth) : (d += 1) {
        try w.write("  ");
    }
    try w.write(node.getKindName());

    if (name_node := node.getNameNode()) {
        try w.write(" <");
        try w.write(name_node.getText());
        try w.write(">");
    }

    if (opts.include_positions) {
        try w.write(" [");
        try w.writeUint(@intCast(node.getStart()));
        try w.write("..");
        try w.writeUint(@intCast(node.getEnd()));
        try w.write("]");
    }

    if (opts.include_text and node.getChildCount() == 0) {
        const raw = node.getText();
        if (raw.len > 0) {
            const preview = if (raw.len > opts.max_text_preview) raw[0..opts.max_text_preview] else raw;
            try w.write(" = ");
            try w.quote(preview);
        }
    }
    try w.newLine();

    if (depth < opts.max_depth) {
        for (cid of node.getChildIds()) {
            const child = Node{ tree: node.tree, id: cid };
            try writeNodeTree(w, child, opts, depth + 1);
        }
    }
}

/// Dump an entire `SourceFile` AST into S-expression format `(SourceFile (FunctionDeclaration ...))`.
pub fn dumpAstToSExpr(alloc: std.mem.Allocator, node: Node, max_depth: usize): []u8! {
    let w = CodeBlockWriter.initDefault(alloc);
    defer w.deinit();
    try writeNodeSExpr(&w, node, max_depth, 0);
    return try w.toOwnedSlice();
}

fn writeNodeSExpr(w: *CodeBlockWriter, node: Node, max_depth: usize, depth: usize): !void {
    try w.write("(");
    try w.write(node.getKindName());
    const child_ids = node.getChildIds();
    if (child_ids.len == 0) {
        const t = node.getText();
        if (t.len > 0 and t.len <= 40) {
            try w.write(" ");
            try w.quote(t);
        }
    } else if (depth < max_depth) {
        for (cid of child_ids) {
            try w.write(" ");
            const child = Node{ tree: node.tree, id: cid };
            try writeNodeSExpr(w, child, max_depth, depth + 1);
        }
    }
    try w.write(")");
}

/// Compute a deterministic 64-bit FNV-1a structural hash of an AST subtree (ignoring whitespace & positions).
pub fn computeAstStructuralHash(node: Node): u64 {
    let h: u64 = 14695981039346656037;
    hashNodeRec(node, &h);
    return h;
}

fn fnvMixByte(h: *u64, b: u8) {
    h.* ^= @as(u64, b);
    h.* *%= 1099511628211;
}

fn fnvMixBytes(h: *u64, bytes: string) {
    for (b of bytes) fnvMixByte(h, b);
}

fn hashNodeRec(node: Node, h: *u64) {
    const kind_val: u16 = @intFromEnum(node.getKind());
    fnvMixByte(h, @truncate(kind_val));
    fnvMixByte(h, @truncate(kind_val >> 8));
    const mod_flags = node.getModifierFlags();
    fnvMixByte(h, @truncate(mod_flags));
    fnvMixByte(h, @truncate(mod_flags >> 8));

    const child_ids = node.getChildIds();
    if (child_ids.len == 0) {
        fnvMixBytes(h, node.getText());
    } else {
        fnvMixByte(h, '(');
        for (cid of child_ids) {
            const child = Node{ tree: node.tree, id: cid };
            hashNodeRec(child, h);
        }
        fnvMixByte(h, ')');
    }
}

/// Check whether two AST subtrees are structurally equivalent (ignoring formatting/comments/whitespace).
pub fn areAstNodesStructurallyEqual(a: Node, b: Node): bool {
    if (a.getKind() != b.getKind()) return false;
    if (a.getModifierFlags() != b.getModifierFlags()) return false;
    const ca = a.getChildIds();
    const cb = b.getChildIds();
    if (ca.len != cb.len) return false;
    if (ca.len == 0) {
        return strEq(a.getText(), b.getText());
    }
    let i: usize = 0;
    while (i < ca.len) : (i += 1) {
        const na = Node{ tree: a.tree, id: ca[i] };
        const nb = Node{ tree: b.tree, id: cb[i] };
        if (!areAstNodesStructurallyEqual(na, nb)) return false;
    }
    return true;
}

/// Histogram entry counting occurrences of each `SyntaxKind` in a `SourceFile`.
pub struct SyntaxKindCount {
    kind: SyntaxKind,
    count: usize,
}

/// Compute a histogram of all `SyntaxKind` occurrences in a `SourceFile`.
pub fn computeSyntaxKindHistogram(alloc: std.mem.Allocator, sf: *SourceFile): ![]SyntaxKindCount {
    let entries = std.ArrayListUnmanaged(SyntaxKindCount).empty;
    errdefer entries.deinit(alloc);

    const root = sf.getRootNode() orelse return try entries.toOwnedSlice(alloc);
    const all = try root.getDescendants(alloc);
    defer { unsafe { alloc.free(all); } }

    for (n of all) {
        const k = n.getKind();
        let found = false;
        let i: usize = 0;
        while (i < entries.items.len) : (i += 1) {
            if (entries.items[i].kind == k) {
                entries.items[i].count += 1;
                found = true;
                break;
            }
        }
        if (!found) {
            try entries.append(alloc, SyntaxKindCount{ kind: k, count: 1 });
        }
    }

    // Sort descending by count
    let a: usize = 1;
    while (a < entries.items.len) : (a += 1) {
        const key = entries.items[a];
        let b = a;
        while (b > 0 and entries.items[b - 1].count < key.count) : (b -= 1) {
            entries.items[b] = entries.items[b - 1];
        }
        entries.items[b] = key;
    }

    return try entries.toOwnedSlice(alloc);
}
