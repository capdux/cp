// XAST -> SVG Stringifier & Data URI Encoder
// Ported from svgo@4.1.0 lib/stringifier.js & lib/svgo/tools.js

const std = @import("std");
import { XastDoc, XastNode, XastNodeKind, NO_NODE } from "./xast.cp";
import { isTextElem } from "./collections_elems.cp";

pub enum EolKind {
    Lf,
    Crlf,
}

pub enum DataUriKind {
    None,
    Base64,
    Enc,
    Unenc,
}

pub struct StringifyOptions {
    pub doctype_start: []const u8 = "<!DOCTYPE",
    pub doctype_end: []const u8 = ">",
    pub proc_inst_start: []const u8 = "<?",
    pub proc_inst_end: []const u8 = "?>",
    pub tag_open_start: []const u8 = "<",
    pub tag_open_end: []const u8 = ">",
    pub tag_close_start: []const u8 = "</",
    pub tag_close_end: []const u8 = ">",
    pub tag_short_start: []const u8 = "<",
    pub tag_short_end: []const u8 = "/>",
    pub attr_start: []const u8 = "=\"",
    pub attr_end: []const u8 = "\"",
    pub comment_start: []const u8 = "<!--",
    pub comment_end: []const u8 = "-->",
    pub cdata_start: []const u8 = "<![CDATA[",
    pub cdata_end: []const u8 = "]]>",
    pub text_start: []const u8 = "",
    pub text_end: []const u8 = "",
    pub indent: usize = 4,
    pub pretty: bool = false,
    pub use_short_tags: bool = true,
    pub eol: EolKind = .Lf,
    pub final_newline: bool = false,
}

fn eolStr(eol: EolKind): []const u8 {
    return if (eol == .Crlf) "\r\n" else "\n";
}

fn appendIndent(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), level: usize, indent_width: usize): void! {
    const total = level * indent_width;
    let i: usize = 0;
    while (i < total) : (i += 1) {
        try out.append(alloc, ' ');
    }
}

/// Encodes XML special characters for text content (`&`, `<`, `>`).
pub fn encodeTextEntities(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), text: []const u8): void! {
    let i: usize = 0;
    while (i < text.len) : (i += 1) {
        const c = text[i];
        if (c == '&') {
            try out.appendSlice(alloc, "&amp;");
        } else if (c == '<') {
            try out.appendSlice(alloc, "&lt;");
        } else if (c == '>') {
            try out.appendSlice(alloc, "&gt;");
        } else {
            try out.append(alloc, c);
        }
    }
}

/// Encodes XML special characters for double-quoted attribute values (`&`, `<`, `>`, `"`).
pub fn encodeAttrEntities(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), val: []const u8): void! {
    let i: usize = 0;
    while (i < val.len) : (i += 1) {
        const c = val[i];
        if (c == '&') {
            try out.appendSlice(alloc, "&amp;");
        } else if (c == '<') {
            try out.appendSlice(alloc, "&lt;");
        } else if (c == '>') {
            try out.appendSlice(alloc, "&gt;");
        } else if (c == '"') {
            try out.appendSlice(alloc, "&quot;");
        } else {
            try out.append(alloc, c);
        }
    }
}

/// Encodes XML special characters for single-quoted attribute values (`&`, `<`, `>`, `'`).
pub fn encodeAttrEntitiesSingle(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), val: []const u8): void! {
    let i: usize = 0;
    while (i < val.len) : (i += 1) {
        const c = val[i];
        if (c == '&') {
            try out.appendSlice(alloc, "&amp;");
        } else if (c == '<') {
            try out.appendSlice(alloc, "&lt;");
        } else if (c == '>') {
            try out.appendSlice(alloc, "&gt;");
        } else if (c == '\'') {
            try out.appendSlice(alloc, "&apos;");
        } else {
            try out.append(alloc, c);
        }
    }
}

struct StringifierCtx {
    alloc: std.mem.Allocator,
    doc: *const XastDoc,
    opts: StringifyOptions,
    out: std.ArrayListUnmanaged(u8) = .empty,
    indent_level: usize = 0,
    in_text_context: bool = false,

    fn newline(*_): void! {
        try _.out.appendSlice(_.alloc, eolStr(_.opts.eol));
    }

    fn writeIndent(*_): void! {
        if (_.opts.pretty && !_.in_text_context && _.indent_level > 0) {
            try appendIndent(_.alloc, &_.out, _.indent_level, _.opts.indent);
        }
    }

    fn stringifyChildren(*_, parent_id: usize): void! {
        const parent = _.doc.getNode(parent_id);
        let i: usize = 0;
        while (i < parent.children.items.len) : (i += 1) {
            const cid = parent.children.items[i];
            try _.stringifyNode(cid);
        }
    }

    fn stringifyNode(*_, node_id: usize): void! {
        const node = _.doc.getNode(node_id);
        switch (node.kind) {
            .Root => {
                try _.stringifyChildren(node_id);
            },
            .Doctype => {
                try _.out.appendSlice(_.alloc, _.opts.doctype_start);
                try _.out.appendSlice(_.alloc, node.value);
                try _.out.appendSlice(_.alloc, _.opts.doctype_end);
                if (_.opts.pretty) try _.newline();
            },
            .Instruction => {
                try _.out.appendSlice(_.alloc, _.opts.proc_inst_start);
                try _.out.appendSlice(_.alloc, node.name);
                if (node.value.len > 0) {
                    try _.out.append(_.alloc, ' ');
                    try _.out.appendSlice(_.alloc, node.value);
                }
                try _.out.appendSlice(_.alloc, _.opts.proc_inst_end);
                if (_.opts.pretty) try _.newline();
            },
            .Comment => {
                try _.writeIndent();
                try _.out.appendSlice(_.alloc, _.opts.comment_start);
                try _.out.appendSlice(_.alloc, node.value);
                try _.out.appendSlice(_.alloc, _.opts.comment_end);
                if (_.opts.pretty && !_.in_text_context) try _.newline();
            },
            .Cdata => {
                try _.writeIndent();
                try _.out.appendSlice(_.alloc, _.opts.cdata_start);
                try _.out.appendSlice(_.alloc, node.value);
                try _.out.appendSlice(_.alloc, _.opts.cdata_end);
                if (_.opts.pretty && !_.in_text_context) try _.newline();
            },
            .Text => {
                try _.writeIndent();
                try _.out.appendSlice(_.alloc, _.opts.text_start);
                try encodeTextEntities(_.alloc, &_.out, node.value);
                try _.out.appendSlice(_.alloc, _.opts.text_end);
                if (_.opts.pretty && !_.in_text_context) try _.newline();
            },
            .Element => {
                try _.stringifyElement(node_id);
            },
        }
    }

    fn stringifyAttrs(*_, node: *const XastNode): void! {
        let i: usize = 0;
        while (i < node.attrs.items.len) : (i += 1) {
            const attr = node.attrs.items[i];
            try _.out.append(_.alloc, ' ');
            try _.out.appendSlice(_.alloc, attr.name);
            try _.out.appendSlice(_.alloc, _.opts.attr_start);
            try encodeAttrEntities(_.alloc, &_.out, attr.value);
            try _.out.appendSlice(_.alloc, _.opts.attr_end);
        }
    }

    fn stringifyElement(*_, node_id: usize): void! {
        const node = _.doc.getNode(node_id);
        const is_empty = node.children.items.len == 0;

        if (is_empty && _.opts.use_short_tags) {
            try _.writeIndent();
            try _.out.appendSlice(_.alloc, _.opts.tag_short_start);
            try _.out.appendSlice(_.alloc, node.name);
            try _.stringifyAttrs(node);
            try _.out.appendSlice(_.alloc, _.opts.tag_short_end);
            if (_.opts.pretty && !_.in_text_context) try _.newline();
            return;
        }

        const prev_in_text = _.in_text_context;
        const elem_is_text = isTextElem(node.name) ||
            std.mem.eql(u8, node.name, "style") ||
            std.mem.eql(u8, node.name, "script");

        try _.writeIndent();
        try _.out.appendSlice(_.alloc, _.opts.tag_open_start);
        try _.out.appendSlice(_.alloc, node.name);
        try _.stringifyAttrs(node);
        try _.out.appendSlice(_.alloc, _.opts.tag_open_end);

        if (elem_is_text) {
            _.in_text_context = true;
        }

        if (_.opts.pretty && !_.in_text_context && !is_empty) {
            try _.newline();
            _.indent_level += 1;
            try _.stringifyChildren(node_id);
            _.indent_level -= 1;
            try _.writeIndent();
        } else {
            try _.stringifyChildren(node_id);
        }

        _.in_text_context = prev_in_text;

        try _.out.appendSlice(_.alloc, _.opts.tag_close_start);
        try _.out.appendSlice(_.alloc, node.name);
        try _.out.appendSlice(_.alloc, _.opts.tag_close_end);
        if (_.opts.pretty && !_.in_text_context) try _.newline();
    }
}

/// Converts an `XastDoc` back to an SVG/XML string.
pub fn stringifySvg(alloc: std.mem.Allocator, doc: *const XastDoc, opts: StringifyOptions): []u8! {
    let ctx = StringifierCtx{
        alloc: alloc,
        doc: doc,
        opts: opts,
        out: .empty,
        indent_level: 0,
        in_text_context: false,
    };
    errdefer ctx.out.deinit(alloc);

    try ctx.stringifyNode(doc.root_id);

    // Trim trailing newline added by pretty mode unless final_newline is requested
    const eol = eolStr(opts.eol);
    if (opts.pretty && !opts.final_newline) {
        if (ctx.out.items.len >= eol.len &&
            std.mem.eql(u8, ctx.out.items[ctx.out.items.len - eol.len ..], eol))
        {
            ctx.out.shrinkRetainingCapacity(ctx.out.items.len - eol.len);
        }
    } else if (opts.final_newline) {
        if (ctx.out.items.len < eol.len ||
            !std.mem.eql(u8, ctx.out.items[ctx.out.items.len - eol.len ..], eol))
        {
            try ctx.out.appendSlice(alloc, eol);
        }
    }

    return ctx.out.toOwnedSlice(alloc);
}

/// Converts a single subtree node to an SVG/XML string.
pub fn stringifyNode(alloc: std.mem.Allocator, doc: *const XastDoc, node_id: usize, opts: StringifyOptions): []u8! {
    let ctx = StringifierCtx{
        alloc: alloc,
        doc: doc,
        opts: opts,
        out: .empty,
        indent_level: 0,
        in_text_context: false,
    };
    errdefer ctx.out.deinit(alloc);
    try ctx.stringifyNode(node_id);
    return ctx.out.toOwnedSlice(alloc);
}

// ============================================================================
// Data URI Encoding / Decoding (from lib/svgo/tools.js)
// ============================================================================

const BASE64_TABLE: []const u8 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
const HEX_UPPER: []const u8 = "0123456789ABCDEF";

fn isUnreservedUriByte(b: u8): bool {
    return (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') ||
        (b >= '0' && b <= '9') || b == '-' || b == '_' || b == '.' ||
        b == '!' || b == '~' || b == '*' || b == '\'' || b == '(' || b == ')';
}

/// Encodes an SVG string as a `data:image/svg+xml` URI (`Base64`, `Enc`, or `Unenc`).
pub fn encodeSVGDatauri(alloc: std.mem.Allocator, data: []const u8, kind: DataUriKind): []u8! {
    if (kind == .None) {
        return try alloc.dupe(u8, data);
    }

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    if (kind == .Base64) {
        try out.appendSlice(alloc, "data:image/svg+xml;base64,");
        let i: usize = 0;
        while (i < data.len) : (i += 3) {
            const b0: u32 = data[i];
            const has1 = i + 1 < data.len;
            const has2 = i + 2 < data.len;
            const b1: u32 = if (has1) data[i + 1] else 0;
            const b2: u32 = if (has2) data[i + 2] else 0;
            const triple: u32 = (b0 << 16) | (b1 << 8) | b2;

            try out.append(alloc, BASE64_TABLE[(triple >> 18) & 0x3F]);
            try out.append(alloc, BASE64_TABLE[(triple >> 12) & 0x3F]);
            try out.append(alloc, if (has1) BASE64_TABLE[(triple >> 6) & 0x3F] else '=');
            try out.append(alloc, if (has2) BASE64_TABLE[triple & 0x3F] else '=');
        }
        return out.toOwnedSlice(alloc);
    }

    if (kind == .Enc) {
        try out.appendSlice(alloc, "data:image/svg+xml,");
        let i: usize = 0;
        while (i < data.len) : (i += 1) {
            const b = data[i];
            if (isUnreservedUriByte(b)) {
                try out.append(alloc, b);
            } else {
                try out.append(alloc, '%');
                try out.append(alloc, HEX_UPPER[b >> 4]);
                try out.append(alloc, HEX_UPPER[b & 0x0F]);
            }
        }
        return out.toOwnedSlice(alloc);
    }

    // Unenc: raw UTF-8 data URI
    try out.appendSlice(alloc, "data:image/svg+xml;utf8,");
    try out.appendSlice(alloc, data);
    return out.toOwnedSlice(alloc);
}

fn svgoHexVal(b: u8): u8? {
    if (b >= '0' && b <= '9') return b - '0';
    if (b >= 'a' && b <= 'f') return b - 'a' + 10;
    if (b >= 'A' && b <= 'F') return b - 'A' + 10;
    return null;
}

/// Decodes a `data:image/svg+xml` URI back to raw SVG markup (or returns a copy if not a data URI).
pub fn decodeSVGDatauri(alloc: std.mem.Allocator, data: []const u8): []u8! {
    const prefix = "data:image/svg+xml";
    if (!std.mem.startsWith(u8, data, prefix)) {
        return try alloc.dupe(u8, data);
    }
    const comma_opt = std.mem.indexOfScalar(u8, data, ',');
    const comma = comma_opt orelse return try alloc.dupe(u8, data);
    const meta = data[prefix.len..comma];
    const payload = data[comma + 1 ..];

    if (std.mem.indexOf(u8, meta, ";base64") != null) {
        const decoder = std.base64.standard.Decoder;
        const decoded_len = decoder.calcSizeForSlice(payload) catch return try alloc.dupe(u8, payload);
        const buf = try alloc.alloc(u8, decoded_len);
        decoder.decode(buf, payload) catch {
            alloc.free(buf);
            return try alloc.dupe(u8, payload);
        };
        return buf;
    }

    // Percent-decode
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < payload.len) {
        if (payload[i] == '%' && i + 2 < payload.len) {
            if (hi := svgoHexVal(payload[i + 1])) {
                if (lo := svgoHexVal(payload[i + 2])) {
                    try out.append(alloc, (hi << 4) | lo);
                    i += 3;
                    continue;
                }
            }
        }
        try out.append(alloc, payload[i]);
        i += 1;
    }
    return out.toOwnedSlice(alloc);
}
