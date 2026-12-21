// XML 1.0 Reader matching xmlbuilder2 `XMLReader` (with prolog, DOCTYPE, comments, PIs, CDATA, and cap:xml reuse).

const std = @import("std");
import { XmlParser, XmlNode, XmlNodeKind } from "cap:xml";
import {
    XmlBuilderError,
    decodeXmlEntities,
    isAsciiSpace,
    trimSpaces,
} from "./constants.cp";
import { XmlDom, NodeId } from "./dom.cp";

pub struct XMLReader {
    dom: *XmlDom,
    src: []const u8,
    pos: usize = 0,

    pub static fn parseInto(dom: *XmlDom, parent_id: NodeId, xml: []const u8): void ! XmlBuilderError {
        let r = XMLReader{ .dom = dom, .src = xml, .pos = 0 };
        try r.parseNodes(parent_id, null);
    }

    /// Fast-path import using `cap:xml`'s SIMD-accelerated `XmlParser` when no prolog/comments/PIs are present.
    pub static fn parseViaCapXml(dom: *XmlDom, parent_id: NodeId, xml: []const u8): void ! XmlBuilderError {
        let xdoc = XmlParser.parse(dom.alloc, xml) catch return XmlBuilderError.InvalidXml;
        defer xdoc.deinit();
        try importCapXmlNode(dom, parent_id, xdoc.root);
    }

    fn skipWs(*_) {
        while (_.pos < _.src.len and isAsciiSpace(_.src[_.pos])) _.pos += 1;
    }

    fn matchPrefix(lit: []const u8): bool {
        return _.pos + lit.len <= _.src.len and std.mem.eql(u8, _.src[_.pos .. _.pos + lit.len], lit);
    }

    fn parseNodes(*_, parent_id: NodeId, closing_tag: ([]const u8)?): void ! XmlBuilderError {
        while (_.pos < _.src.len) {
            if (_.src[_.pos] == '<') {
                // Closing tag </name>
                if (_.matchPrefix("</")) {
                    _.pos += 2;
                    const name_start = _.pos;
                    while (_.pos < _.src.len and !isAsciiSpace(_.src[_.pos]) and _.src[_.pos] != '>') _.pos += 1;
                    const tag_name = _.src[name_start.._.pos];
                    _.skipWs();
                    if (_.pos >= _.src.len or _.src[_.pos] != '>') return XmlBuilderError.InvalidXml;
                    _.pos += 1;
                    if (exp := closing_tag) {
                        if (!std.mem.eql(u8, exp, tag_name)) return XmlBuilderError.InvalidXml;
                        return;
                    }
                    return XmlBuilderError.InvalidXml;
                }

                // Comment <!-- ... -->
                if (_.matchPrefix("<!--")) {
                    _.pos += 4;
                    const end_idx = std.mem.indexOfPos(u8, _.src, _.pos, "-->") orelse return XmlBuilderError.InvalidXml;
                    * = try _.dom.createComment(parent_id, _.src[_.pos..end_idx]);
                    _.pos = end_idx + 3;
                    continue;
                }

                // CDATA <![CDATA[ ... ]]>
                if (_.matchPrefix("<![CDATA[")) {
                    _.pos += 9;
                    const end_idx = std.mem.indexOfPos(u8, _.src, _.pos, "]]>") orelse return XmlBuilderError.InvalidXml;
                    * = try _.dom.createCData(parent_id, _.src[_.pos..end_idx]);
                    _.pos = end_idx + 3;
                    continue;
                }

                // DOCTYPE <!DOCTYPE ... >
                if (_.matchPrefix("<!DOCTYPE")) {
                    _.pos += 9;
                    try _.parseDocType();
                    continue;
                }

                // XML Declaration or Processing Instruction <?target ... ?>
                if (_.matchPrefix("<?")) {
                    _.pos += 2;
                    const end_idx = std.mem.indexOfPos(u8, _.src, _.pos, "?>") orelse return XmlBuilderError.InvalidXml;
                    const inner = trimSpaces(_.src[_.pos..end_idx]);
                    _.pos = end_idx + 2;
                    try _.handlePI(parent_id, inner);
                    continue;
                }

                // Opening element tag <name attrs...>
                try _.parseElement(parent_id);
                continue;
            }

            // Text content up to next '<'
            const text_start = _.pos;
            while (_.pos < _.src.len and _.src[_.pos] != '<') _.pos += 1;
            const raw_text = _.src[text_start.._.pos];
            // Skip pure whitespace at document root level
            if (closing_tag == null and trimSpaces(raw_text).len == 0) continue;
            const decoded = try decodeXmlEntities(_.dom.alloc, raw_text);
            defer { unsafe { _.dom.alloc.free(decoded); } }
            * = try _.dom.createText(parent_id, decoded);
        }

        if (closing_tag != null) return XmlBuilderError.InvalidXml;
    }

    fn handlePI(*_, parent_id: NodeId, inner: []const u8): void ! XmlBuilderError {
        let i: usize = 0;
        while (i < inner.len and !isAsciiSpace(inner[i])) i += 1;
        const target = inner[0..i];
        const rest = trimSpaces(inner[i..]);
        if (std.mem.eql(u8, target, "xml")) {
            let ver: []const u8 = "1.0";
            let enc: ([]const u8)? = null;
            let standalone: bool? = null;
            if (v := extractPseudoAttr(rest, "version")) ver = v;
            if (e := extractPseudoAttr(rest, "encoding")) enc = e;
            if (s := extractPseudoAttr(rest, "standalone")) {
                standalone = std.mem.eql(u8, s, "yes");
            }
            try _.dom.setDeclaration(ver, enc, standalone);
        } else {
            * = try _.dom.createPI(parent_id, target, rest);
        }
    }

    fn parseDocType(*_): void ! XmlBuilderError {
        _.skipWs();
        const name_start = _.pos;
        while (_.pos < _.src.len and !isAsciiSpace(_.src[_.pos]) and _.src[_.pos] != '>' and _.src[_.pos] != '[') _.pos += 1;
        const name = _.src[name_start.._.pos];
        let pub_id: []const u8 = "";
        let sys_id: []const u8 = "";

        _.skipWs();
        if (_.matchPrefix("PUBLIC")) {
            _.pos += 6;
            _.skipWs();
            pub_id = try _.readQuoted();
            _.skipWs();
            if (_.pos < _.src.len and (_.src[_.pos] == '"' or _.src[_.pos] == '\'')) {
                sys_id = try _.readQuoted();
            }
        } else if (_.matchPrefix("SYSTEM")) {
            _.pos += 6;
            _.skipWs();
            sys_id = try _.readQuoted();
        }

        // Skip internal subset [...] if present until '>'
        let depth: usize = 0;
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            if (c == '[') depth += 1
            else if (c == ']' and depth > 0) depth -= 1
            else if (c == '>' and depth == 0) {
                _.pos += 1;
                break;
            }
            _.pos += 1;
        }
        * = try _.dom.createDocType(name, pub_id, sys_id);
    }

    fn readQuoted(*_): ([]const u8) ! XmlBuilderError {
        if (_.pos >= _.src.len) return XmlBuilderError.InvalidXml;
        const q = _.src[_.pos];
        if (q != '"' and q != '\'') return XmlBuilderError.InvalidXml;
        _.pos += 1;
        const start = _.pos;
        while (_.pos < _.src.len and _.src[_.pos] != q) _.pos += 1;
        if (_.pos >= _.src.len) return XmlBuilderError.InvalidXml;
        const val = _.src[start.._.pos];
        _.pos += 1;
        return val;
    }

    fn parseElement(*_, parent_id: NodeId): void ! XmlBuilderError {
        _.pos += 1; // skip '<'
        const name_start = _.pos;
        while (_.pos < _.src.len and !isAsciiSpace(_.src[_.pos]) and _.src[_.pos] != '>' and _.src[_.pos] != '/') _.pos += 1;
        if (_.pos == name_start) return XmlBuilderError.InvalidXml;
        const tag_name = _.src[name_start.._.pos];

        const elem_id = try _.dom.createElement(parent_id, tag_name, null);
        let self_closing = false;

        while (_.pos < _.src.len) {
            _.skipWs();
            if (_.pos >= _.src.len) return XmlBuilderError.InvalidXml;
            if (_.src[_.pos] == '>') {
                _.pos += 1;
                break;
            }
            if (_.src[_.pos] == '/') {
                if (_.pos + 1 >= _.src.len or _.src[_.pos + 1] != '>') return XmlBuilderError.InvalidXml;
                self_closing = true;
                _.pos += 2;
                break;
            }
            const astart = _.pos;
            while (_.pos < _.src.len and !isAsciiSpace(_.src[_.pos]) and _.src[_.pos] != '=' and _.src[_.pos] != '>' and _.src[_.pos] != '/') _.pos += 1;
            if (_.pos == astart) return XmlBuilderError.InvalidXml;
            const aname = _.src[astart.._.pos];
            _.skipWs();
            if (_.pos >= _.src.len or _.src[_.pos] != '=') return XmlBuilderError.InvalidXml;
            _.pos += 1;
            _.skipWs();
            const raw_val = try _.readQuoted();
            const decoded_val = try decodeXmlEntities(_.dom.alloc, raw_val);
            defer { unsafe { _.dom.alloc.free(decoded_val); } }
            try _.dom.setAttribute(elem_id, aname, decoded_val, "");
        }

        if (!self_closing) {
            try _.parseNodes(elem_id, tag_name);
        }
    }
}

fn extractPseudoAttr(src: []const u8, attr: []const u8): ([]const u8)? {
    let i: usize = 0;
    while (i + attr.len < src.len) {
        if (std.mem.eql(u8, src[i .. i + attr.len], attr)) {
            let k = i + attr.len;
            while (k < src.len and isAsciiSpace(src[k])) k += 1;
            if (k < src.len and src[k] == '=') {
                k += 1;
                while (k < src.len and isAsciiSpace(src[k])) k += 1;
                if (k < src.len and (src[k] == '"' or src[k] == '\'')) {
                    const q = src[k];
                    k += 1;
                    const vstart = k;
                    while (k < src.len and src[k] != q) k += 1;
                    if (k < src.len) return src[vstart..k];
                }
            }
        }
        i += 1;
    }
    return null;
}

fn importCapXmlNode(dom: *XmlDom, parent_id: NodeId, xnode: XmlNode): void ! XmlBuilderError {
    if (xnode.kind == XmlNodeKind.Text) {
        * = try dom.createText(parent_id, xnode.text);
        return;
    }
    if (xnode.kind == XmlNodeKind.CData) {
        * = try dom.createCData(parent_id, xnode.text);
        return;
    }
    const elem_id = try dom.createElement(parent_id, xnode.tag, null);
    let i: usize = 0;
    while (i < xnode.attrs.len) {
        try dom.setAttribute(elem_id, xnode.attrs[i].name, xnode.attrs[i].value, "");
        i += 1;
    }
    i = 0;
    while (i < xnode.children.len) {
        try importCapXmlNode(dom, elem_id, xnode.children[i]);
        i += 1;
    }
}
