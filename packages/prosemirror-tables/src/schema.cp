import {
    Schema,
    SchemaSpec,
    NodeSpec,
    MarkSpec,
    AttributeSpec,
    Attrs,
    AttrValue,
    Node,
    Fragment,
} from "../../prosemirror-model/src/index.cp";
const std = @import("std");

import { ManagedVec } from "cap:col";

pub err TableError {
    OutOfMemory,
    NotATable,
    InvalidCell,
    InvalidRect,
    CannotMerge,
    CannotSplit,
    InvalidPosition,
}

pub enum TableRole {
    Table,
    Row,
    Cell,
    HeaderCell,
    None,
}

pub struct TableNodesOptions {
    pub table_group: []const u8 = "block",
    pub cell_content: []const u8 = "block+",
}

pub struct TableNodeTypes {
    pub table: []const u8 = "table",
    pub row: []const u8 = "table_row",
    pub cell: []const u8 = "table_cell",
    pub header_cell: []const u8 = "table_header",
}

pub fn tableRoleOf(schema: *const Schema, type_name: []const u8): TableRole {
    const nt = schema.nodeType(type_name) orelse return TableRole.None;
    if (std.mem.eql(u8, nt.table_role, "table")) return TableRole.Table;
    if (std.mem.eql(u8, nt.table_role, "row")) return TableRole.Row;
    if (std.mem.eql(u8, nt.table_role, "cell")) return TableRole.Cell;
    if (std.mem.eql(u8, nt.table_role, "header_cell")) return TableRole.HeaderCell;
    return TableRole.None;
}

pub fn tableNodeTypes(schema: *const Schema): TableNodeTypes {
    let res = TableNodeTypes{};
    for (nt of schema.nodes.items) {
        if (std.mem.eql(u8, nt.table_role, "table")) res.table = nt.name;
        if (std.mem.eql(u8, nt.table_role, "row")) res.row = nt.name;
        if (std.mem.eql(u8, nt.table_role, "cell")) res.cell = nt.name;
        if (std.mem.eql(u8, nt.table_role, "header_cell")) res.header_cell = nt.name;
    }
    return res;
}

pub fn isCellRole(role: TableRole): bool {
    return role == TableRole.Cell || role == TableRole.HeaderCell;
}

/// Create a complete ProseMirror Schema with standard table nodes (table, table_row, table_cell, table_header)
/// alongside doc, paragraph, heading, text, strong, em.
pub fn createTableSchema(allocator: std.mem.Allocator, options: TableNodesOptions): !Schema {
    const cell_attrs: [3]AttributeSpec = [
        AttributeSpec{ name: "colspan", has_default: true, default_val: AttrValue.initInt(1) },
        AttributeSpec{ name: "rowspan", has_default: true, default_val: AttrValue.initInt(1) },
        AttributeSpec{ name: "colwidth", has_default: true, default_val: AttrValue.initNull() },
    ];
    const heading_attrs: [1]AttributeSpec = [
        AttributeSpec{ name: "level", has_default: true, default_val: AttrValue.initInt(1) },
    ];
    const nodes: [8]NodeSpec = [
        NodeSpec{ name: "doc", content: "block+" },
        NodeSpec{ name: "paragraph", content: "inline*", group: "block", dom_tag: "p" },
        NodeSpec{ name: "heading", content: "inline*", group: "block", attrs: &heading_attrs, dom_tag: "h1" },
        NodeSpec{ name: "text", group: "inline", inline_node: true },
        NodeSpec{
            name: "table",
            content: "table_row+",
            group: options.table_group,
            isolating: true,
            table_role: "table",
            dom_tag: "table",
        },
        NodeSpec{
            name: "table_row",
            content: "(table_cell | table_header)*",
            table_role: "row",
            dom_tag: "tr",
        },
        NodeSpec{
            name: "table_cell",
            content: options.cell_content,
            attrs: &cell_attrs,
            isolating: true,
            table_role: "cell",
            dom_tag: "td",
        },
        NodeSpec{
            name: "table_header",
            content: options.cell_content,
            attrs: &cell_attrs,
            isolating: true,
            table_role: "header_cell",
            dom_tag: "th",
        },
    ];
    const marks: [2]MarkSpec = [
        MarkSpec{ name: "em", dom_tag: "em" },
        MarkSpec{ name: "strong", dom_tag: "strong" },
    ];
    return try Schema.init(allocator, SchemaSpec{
        nodes: &nodes,
        marks: &marks,
        top_node: "doc",
    });
}

pub fn cellColspan(cell: *const Node): usize {
    const v = cell.attrs.getInt("colspan", 1);
    return if (v < 1) @as(usize, 1) else @as(usize, @intCast(v));
}

pub fn cellRowspan(cell: *const Node): usize {
    const v = cell.attrs.getInt("rowspan", 1);
    return if (v < 1) @as(usize, 1) else @as(usize, @intCast(v));
}

pub fn addColSpan(allocator: std.mem.Allocator, attrs: Attrs, pos: usize, n: usize): !Attrs {
    * = pos;
    let out = try attrs.clone(allocator);
    const cur = out.getInt("colspan", 1);
    try out.setInt(allocator, "colspan", cur + @as(i64, @intCast(n)));
    return out;
}

pub fn removeColSpan(allocator: std.mem.Allocator, attrs: Attrs, pos: usize, n: usize): !Attrs {
    * = pos;
    let out = try attrs.clone(allocator);
    const cur = out.getInt("colspan", 1);
    const next = cur - @as(i64, @intCast(n));
    try out.setInt(allocator, "colspan", if (next < 1) @as(i64, 1) else next);
    return out;
}

/// Helper to build a well-formed empty cell node with an empty paragraph inside.
pub fn createEmptyCell(allocator: std.mem.Allocator, schema: *const Schema, is_header: bool): !Node {
    const types = tableNodeTypes(schema);
    let p = try Node.create(allocator, schema, "paragraph", null, Fragment.empty(), null);
    defer p.deinit(allocator);
    const arr: [1]Node = [p];
    let frag = try Fragment.fromSlice(allocator, &arr);
    defer frag.deinit(allocator);
    return try Node.create(allocator, schema, if (is_header) types.header_cell else types.cell, null, frag, null);
}

/// Helper to build a cell node containing a single text paragraph.
pub fn createTextCell(allocator: std.mem.Allocator, schema: *const Schema, text: []const u8, is_header: bool): !Node {
    const types = tableNodeTypes(schema);
    let p_frag = Fragment.empty();
    defer p_frag.deinit(allocator);
    if (text.len > 0) {
        let tn = try Node.createText(allocator, text, null);
        defer tn.deinit(allocator);
        const tarr: [1]Node = [tn];
        p_frag = try Fragment.fromSlice(allocator, &tarr);
    }
    let p = try Node.create(allocator, schema, "paragraph", null, p_frag, null);
    defer p.deinit(allocator);
    const parr: [1]Node = [p];
    let cfrag = try Fragment.fromSlice(allocator, &parr);
    defer cfrag.deinit(allocator);
    return try Node.create(allocator, schema, if (is_header) types.header_cell else types.cell, null, cfrag, null);
}

/// Helper to construct a `rows x cols` table node (optionally with a header first row).
pub fn createTableNode(
    allocator: std.mem.Allocator,
    schema: *const Schema,
    rows: usize,
    cols: usize,
    with_header_row: bool,
): !Node {
    const types = tableNodeTypes(schema);
    let row_nodes = ManagedVec<Node>.init(allocator);
    defer {
        for (i of 0..row_nodes.items.len) row_nodes.items[@as(usize, @intCast(i))].deinit(allocator);
        row_nodes.deinit();
    }
    let r: usize = 0;
    while (r < rows) {
        let cell_nodes = ManagedVec<Node>.init(allocator);
        defer {
            for (i of 0..cell_nodes.items.len) cell_nodes.items[@as(usize, @intCast(i))].deinit(allocator);
            cell_nodes.deinit();
        }
        let c: usize = 0;
        while (c < cols) {
            const is_hdr = with_header_row && r == 0;
            try cell_nodes.push(try createEmptyCell(allocator, schema, is_hdr));
            c += 1;
        }
        let rfrag = try Fragment.fromSlice(allocator, cell_nodes.items);
        defer rfrag.deinit(allocator);
        try row_nodes.push(try Node.create(allocator, schema, types.row, null, rfrag, null));
        r += 1;
    }
    let tfrag = try Fragment.fromSlice(allocator, row_nodes.items);
    defer tfrag.deinit(allocator);
    return try Node.create(allocator, schema, types.table, null, tfrag, null);
}
