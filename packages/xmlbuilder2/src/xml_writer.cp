// XML 1.0 Serializer, Well-Formedness Validator, and Canonical XML (C14N) Writer for xmlbuilder2@4.1.0.

const std = @import("std");
import {
    XmlBuilderError,
    WriterOptions,
    encodeTextValue,
    encodeAttributeValue,
    isValidXmlName,
} from "./constants.cp";
import { XmlDom, DomNode, NodeId, NodeKind } from "./dom.cp";

/// Validates that `dom` satisfies XML 1.0 well-formedness rules (single root element, valid names,
/// no `--` in comments, no `]]>` in CDATA, no `?>` in PIs).
pub fn validateWellFormed(dom: *const XmlDom): void ! XmlBuilderError {
    let elem_count: usize = 0;
    const root = dom.getNode(dom.root_id);
    let i: usize = 0;
    while (i < root.children.items.len) {
        const cid = root.children.items[i];
        const child = dom.getNode(cid);
        if (child.kind == NodeKind.Element) elem_count += 1;
        try validateNodeRec(dom, cid);
        i += 1;
    }
    if (!dom.is_fragment and elem_count != 1) {
        return XmlBuilderError.WellFormedError;
    }
}

fn validateNodeRec(dom: *const XmlDom, node_id: NodeId): void ! XmlBuilderError {
    const n = dom.getNode(node_id);
    if (n.kind == NodeKind.Element) {
        if (!isValidXmlName(n.name)) return XmlBuilderError.WellFormedError;
        let a: usize = 0;
        while (a < n.attrs.items.len) {
            if (!isValidXmlName(n.attrs.items[a].name)) return XmlBuilderError.WellFormedError;
            let b: usize = a + 1;
            while (b < n.attrs.items.len) {
                if (std.mem.eql(u8, n.attrs.items[a].name, n.attrs.items[b].name)) {
                    return XmlBuilderError.WellFormedError;
                }
                b += 1;
            }
            a += 1;
        }
        let c: usize = 0;
        while (c < n.children.items.len) {
            try validateNodeRec(dom, n.children.items[c]);
            c += 1;
        }
    } else if (n.kind == NodeKind.Comment) {
        if (std.mem.indexOf(u8, n.data, "--") != null) return XmlBuilderError.WellFormedError;
        if (n.data.len > 0 and n.data[n.data.len - 1] == '-') return XmlBuilderError.WellFormedError;
    } else if (n.kind == NodeKind.CData) {
        if (std.mem.indexOf(u8, n.data, "]]>") != null) return XmlBuilderError.WellFormedError;
    } else if (n.kind == NodeKind.ProcessingInstruction) {
        if (!isValidXmlName(n.name)) return XmlBuilderError.WellFormedError;
        if (std.ascii.eqlIgnoreCase(n.name, "xml")) return XmlBuilderError.WellFormedError;
        if (std.mem.indexOf(u8, n.data, "?>") != null) return XmlBuilderError.WellFormedError;
    } else if (n.kind == NodeKind.DocumentType) {
        if (!isValidXmlName(n.doctype.name)) return XmlBuilderError.WellFormedError;
    }
}

/// Full XML 1.0 Writer matching xmlbuilder2 `XMLWriter`.
pub struct XMLWriter {
    alloc: std.mem.Allocator,
    opts: WriterOptions,
    out: std.ArrayList(u8) = std.ArrayList(u8).empty,
    line_len: usize = 0,

    pub static fn serialize(alloc: std.mem.Allocator, dom: *const XmlDom, opts: WriterOptions): ([]u8) ! XmlBuilderError {
        if (opts.well_formed) {
            try validateWellFormed(dom);
        }
        let w = XMLWriter{ .alloc = alloc, .opts = opts };
        errdefer w.out.deinit(alloc);
        try w.writeDocument(dom);
        return w.out.toOwnedSlice(alloc) catch return XmlBuilderError.OutOfMemory;
    }

    pub static fn serializeNode(alloc: std.mem.Allocator, dom: *const XmlDom, node_id: NodeId, opts: WriterOptions): ([]u8) ! XmlBuilderError {
        let w = XMLWriter{ .alloc = alloc, .opts = opts };
        errdefer w.out.deinit(alloc);
        try w.writeNode(dom, node_id, opts.offset);
        return w.out.toOwnedSlice(alloc) catch return XmlBuilderError.OutOfMemory;
    }

    fn appendStr(*_, s: []const u8): void ! XmlBuilderError {
        _.out.appendSlice(_.alloc, s) catch return XmlBuilderError.OutOfMemory;
        _.line_len += s.len;
    }

    fn appendByte(*_, b: u8): void ! XmlBuilderError {
        _.out.append(_.alloc, b) catch return XmlBuilderError.OutOfMemory;
        _.line_len += 1;
    }

    fn appendNewline(*_): void ! XmlBuilderError {
        _.out.appendSlice(_.alloc, _.opts.newline) catch return XmlBuilderError.OutOfMemory;
        _.line_len = 0;
    }

    fn appendIndent(*_, level: usize): void ! XmlBuilderError {
        if (!_.opts.pretty_print) return;
        let i: usize = 0;
        while (i < level) {
            try _.appendStr(_.opts.indent);
            i += 1;
        }
    }

    fn writeDocument(*_, dom: *const XmlDom): void ! XmlBuilderError {
        let wrote_anything = false;

        // Emit XML declaration unless headless or fragment
        if (!_.opts.headless and !dom.is_fragment) {
            const ver: []const u8 = if (dom.decl.present and dom.decl.version.len > 0)
                dom.decl.version
            else
                dom.options.version;
            const enc: []const u8 = if (dom.decl.present)
                dom.decl.encoding
            else
                dom.options.encoding;
            const standalone_opt = if (dom.decl.present) dom.decl.standalone else dom.options.standalone;

            try _.appendIndent(_.opts.offset);
            try _.appendStr("<?xml version=\"");
            try _.appendStr(ver);
            try _.appendByte('"');
            if (enc.len > 0) {
                try _.appendStr(" encoding=\"");
                try _.appendStr(enc);
                try _.appendByte('"');
            }
            if (st := standalone_opt) {
                try _.appendStr(" standalone=\"");
                try _.appendStr(if (st) "yes" else "no");
                try _.appendByte('"');
            }
            try _.appendStr("?>");
            wrote_anything = true;
        }

        const root = dom.getNode(dom.root_id);
        let i: usize = 0;
        while (i < root.children.items.len) {
            if (wrote_anything and _.opts.pretty_print) {
                try _.appendNewline();
            }
            try _.writeNode(dom, root.children.items[i], _.opts.offset);
            wrote_anything = true;
            i += 1;
        }
    }

    fn writeNode(*_, dom: *const XmlDom, node_id: NodeId, level: usize): void ! XmlBuilderError {
        const n = dom.getNode(node_id);
        if (n.kind == NodeKind.Element) {
            try _.writeElement(dom, n, level);
        } else if (n.kind == NodeKind.Text) {
            const enc = try encodeTextValue(_.alloc, n.data, _.opts.no_double_encoding);
            defer { unsafe { _.alloc.free(enc); } }
            try _.appendStr(enc);
        } else if (n.kind == NodeKind.CData) {
            try _.appendStr("<![CDATA[");
            try _.appendStr(n.data);
            try _.appendStr("]]>");
        } else if (n.kind == NodeKind.Comment) {
            try _.appendIndent(level);
            try _.appendStr("<!--");
            try _.appendStr(n.data);
            try _.appendStr("-->");
        } else if (n.kind == NodeKind.ProcessingInstruction) {
            try _.appendIndent(level);
            try _.appendStr("<?");
            try _.appendStr(n.name);
            if (n.data.len > 0) {
                try _.appendByte(' ');
                try _.appendStr(n.data);
            }
            try _.appendStr("?>");
        } else if (n.kind == NodeKind.DocumentType) {
            try _.appendIndent(level);
            try _.appendStr("<!DOCTYPE ");
            try _.appendStr(n.doctype.name);
            if (n.doctype.pub_id.len > 0 and n.doctype.sys_id.len > 0) {
                try _.appendStr(" PUBLIC \"");
                try _.appendStr(n.doctype.pub_id);
                try _.appendStr("\" \"");
                try _.appendStr(n.doctype.sys_id);
                try _.appendByte('"');
            } else if (n.doctype.pub_id.len > 0) {
                try _.appendStr(" PUBLIC \"");
                try _.appendStr(n.doctype.pub_id);
                try _.appendByte('"');
            } else if (n.doctype.sys_id.len > 0) {
                try _.appendStr(" SYSTEM \"");
                try _.appendStr(n.doctype.sys_id);
                try _.appendByte('"');
            }
            try _.appendByte('>');
        }
    }

    fn writeElement(*_, dom: *const XmlDom, n: *const DomNode, level: usize): void ! XmlBuilderError {
        try _.appendIndent(level);
        try _.appendByte('<');
        try _.appendStr(n.name);

        let a: usize = 0;
        while (a < n.attrs.items.len) {
            const attr = n.attrs.items[a];
            const enc_val = try encodeAttributeValue(_.alloc, attr.value, _.opts.no_double_encoding);
            defer { unsafe { _.alloc.free(enc_val); } }

            const attr_total_len = 1 + attr.name.len + 2 + enc_val.len + 1;
            if (_.opts.pretty_print and _.opts.width > 0 and _.line_len + attr_total_len > _.opts.width) {
                try _.appendNewline();
                try _.appendIndent(level + 1);
            } else {
                try _.appendByte(' ');
            }
            try _.appendStr(attr.name);
            try _.appendStr("=\"");
            try _.appendStr(enc_val);
            try _.appendByte('"');
            a += 1;
        }

        // Empty element
        if (n.children.items.len == 0) {
            if (_.opts.allow_empty_tags) {
                try _.appendStr("></");
                try _.appendStr(n.name);
                try _.appendByte('>');
            } else if (_.opts.space_before_slash) {
                try _.appendStr(" />");
            } else {
                try _.appendStr("/>");
            }
            return;
        }

        try _.appendByte('>');

        const text_only = n.hasTextOnlyChildren(dom);
        if (text_only and !_.opts.indent_text_only_nodes) {
            let c: usize = 0;
            while (c < n.children.items.len) {
                try _.writeNode(dom, n.children.items[c], level + 1);
                c += 1;
            }
            try _.appendStr("</");
            try _.appendStr(n.name);
            try _.appendByte('>');
            return;
        }

        let c: usize = 0;
        while (c < n.children.items.len) {
            const cid = n.children.items[c];
            const child = dom.getNode(cid);
            if (_.opts.pretty_print) {
                try _.appendNewline();
                if (child.kind == NodeKind.Text or child.kind == NodeKind.CData) {
                    try _.appendIndent(level + 1);
                }
            }
            try _.writeNode(dom, cid, level + 1);
            c += 1;
        }

        if (_.opts.pretty_print) {
            try _.appendNewline();
            try _.appendIndent(level);
        }
        try _.appendStr("</");
        try _.appendStr(n.name);
        try _.appendByte('>');
    }
}

/// Exclusive Canonical XML (C14N 1.0) serializer: sorts attributes lexicographically,
/// omits XML declaration, expands empty elements to `<tag></tag>`, and strips comments unless requested.
pub struct CanonicalXmlWriter {
    alloc: std.mem.Allocator,
    with_comments: bool = false,
    out: std.ArrayList(u8) = std.ArrayList(u8).empty,

    pub static fn serialize(alloc: std.mem.Allocator, dom: *const XmlDom, with_comments: bool): ([]u8) ! XmlBuilderError {
        let w = CanonicalXmlWriter{ .alloc = alloc, .with_comments = with_comments };
        errdefer w.out.deinit(alloc);
        const root = dom.getNode(dom.root_id);
        let i: usize = 0;
        while (i < root.children.items.len) {
            try w.writeNode(dom, root.children.items[i]);
            i += 1;
        }
        return w.out.toOwnedSlice(alloc) catch return XmlBuilderError.OutOfMemory;
    }

    fn writeNode(*_, dom: *const XmlDom, node_id: NodeId): void ! XmlBuilderError {
        const n = dom.getNode(node_id);
        if (n.kind == NodeKind.Text or n.kind == NodeKind.CData) {
            const enc = try encodeTextValue(_.alloc, n.data, false);
            defer { unsafe { _.alloc.free(enc); } }
            _.out.appendSlice(_.alloc, enc) catch return XmlBuilderError.OutOfMemory;
        } else if (n.kind == NodeKind.Comment) {
            if (_.with_comments) {
                _.out.appendSlice(_.alloc, "<!--") catch return XmlBuilderError.OutOfMemory;
                _.out.appendSlice(_.alloc, n.data) catch return XmlBuilderError.OutOfMemory;
                _.out.appendSlice(_.alloc, "-->") catch return XmlBuilderError.OutOfMemory;
            }
        } else if (n.kind == NodeKind.ProcessingInstruction) {
            _.out.appendSlice(_.alloc, "<?") catch return XmlBuilderError.OutOfMemory;
            _.out.appendSlice(_.alloc, n.name) catch return XmlBuilderError.OutOfMemory;
            if (n.data.len > 0) {
                _.out.append(_.alloc, ' ') catch return XmlBuilderError.OutOfMemory;
                _.out.appendSlice(_.alloc, n.data) catch return XmlBuilderError.OutOfMemory;
            }
            _.out.appendSlice(_.alloc, "?>") catch return XmlBuilderError.OutOfMemory;
        } else if (n.kind == NodeKind.Element) {
            _.out.append(_.alloc, '<') catch return XmlBuilderError.OutOfMemory;
            _.out.appendSlice(_.alloc, n.name) catch return XmlBuilderError.OutOfMemory;

            // Sort attribute indices: xmlns declarations first, then normal attributes alphabetically
            let order = unsafe { _.alloc.alloc(usize, n.attrs.items.len) } catch return XmlBuilderError.OutOfMemory;
            defer { unsafe { _.alloc.free(order); } }
            let idx: usize = 0;
            while (idx < order.len) { order[idx] = idx; idx += 1; }

            let i: usize = 0;
            while (i < order.len) {
                let j: usize = i + 1;
                while (j < order.len) {
                    const a_name = n.attrs.items[order[i]].name;
                    const b_name = n.attrs.items[order[j]].name;
                    const a_ns = std.mem.eql(u8, a_name, "xmlns") or std.mem.startsWith(u8, a_name, "xmlns:");
                    const b_ns = std.mem.eql(u8, b_name, "xmlns") or std.mem.startsWith(u8, b_name, "xmlns:");
                    const swap = (!a_ns and b_ns) or (a_ns == b_ns and std.mem.order(u8, a_name, b_name) == std.math.Order.gt);
                    if (swap) {
                        const tmp = order[i];
                        order[i] = order[j];
                        order[j] = tmp;
                    }
                    j += 1;
                }
                i += 1;
            }

            idx = 0;
            while (idx < order.len) {
                const attr = n.attrs.items[order[idx]];
                const enc = try encodeAttributeValue(_.alloc, attr.value, false);
                defer { unsafe { _.alloc.free(enc); } }
                _.out.append(_.alloc, ' ') catch return XmlBuilderError.OutOfMemory;
                _.out.appendSlice(_.alloc, attr.name) catch return XmlBuilderError.OutOfMemory;
                _.out.appendSlice(_.alloc, "=\"") catch return XmlBuilderError.OutOfMemory;
                _.out.appendSlice(_.alloc, enc) catch return XmlBuilderError.OutOfMemory;
                _.out.append(_.alloc, '"') catch return XmlBuilderError.OutOfMemory;
                idx += 1;
            }

            _.out.append(_.alloc, '>') catch return XmlBuilderError.OutOfMemory;
            let c: usize = 0;
            while (c < n.children.items.len) {
                try _.writeNode(dom, n.children.items[c]);
                c += 1;
            }
            _.out.appendSlice(_.alloc, "</") catch return XmlBuilderError.OutOfMemory;
            _.out.appendSlice(_.alloc, n.name) catch return XmlBuilderError.OutOfMemory;
            _.out.append(_.alloc, '>') catch return XmlBuilderError.OutOfMemory;
        }
    }
}
