// XML/SVG Parser -> XAST Document
// Ported from svgo@4.1.0 lib/parser.js

const std = @import("std");
import { isSpace, isDigit, isHexDigit } from "cap:ascii";
import { XastDoc, XastNodeKind, NO_NODE } from "./xast.cp";
import { isTextElem } from "./collections_elems.cp";

pub err ParseError {
    InvalidXml,
    UnclosedTag,
    MismatchedClosingTag,
    UnexpectedEof,
    InvalidEntity,
    OutOfMemory,
}

pub struct ParseOptions {
    pub path: []const u8 = "",
    pub trim_whitespace: bool = true,
}

struct EntityDef {
    name: []const u8,
    value: []const u8,
}

fn encodeUtf8Codepoint(cp: u21, buf: *[4]u8): usize {
    if (cp <= 0x7F) {
        buf[0] = @as(u8, @intCast(cp));
        return 1;
    } else if (cp <= 0x7FF) {
        buf[0] = @as(u8, @intCast(0xC0 | (cp >> 6)));
        buf[1] = @as(u8, @intCast(0x80 | (cp & 0x3F)));
        return 2;
    } else if (cp <= 0xFFFF) {
        buf[0] = @as(u8, @intCast(0xE0 | (cp >> 12)));
        buf[1] = @as(u8, @intCast(0x80 | ((cp >> 6) & 0x3F)));
        buf[2] = @as(u8, @intCast(0x80 | (cp & 0x3F)));
        return 3;
    } else {
        buf[0] = @as(u8, @intCast(0xF0 | (cp >> 18)));
        buf[1] = @as(u8, @intCast(0x80 | ((cp >> 12) & 0x3F)));
        buf[2] = @as(u8, @intCast(0x80 | ((cp >> 6) & 0x3F)));
        buf[3] = @as(u8, @intCast(0x80 | (cp & 0x3F)));
        return 4;
    }
}

/// Decodes standard XML character entities and optional custom DTD entities.
pub fn decodeXmlEntities(
    alloc: std.mem.Allocator,
    input: []const u8,
    custom_entities: []const EntityDef,
): []u8! {
    if (std.mem.indexOfScalar(u8, input, '&') == null) {
        return try unsafe { alloc.dupe(u8, input) };
    }

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    let i: usize = 0;
    while (i < input.len) {
        if (input[i] != '&') {
            try out.append(alloc, input[i]);
            i += 1;
            continue;
        }
        const semi_opt = std.mem.indexOfScalarPos(u8, input, i + 1, ';');
        if (semi := semi_opt) {
            const ent = input[i + 1 .. semi];
            if (std.mem.eql(u8, ent, "amp")) {
                try out.append(alloc, '&');
                i = semi + 1;
                continue;
            } else if (std.mem.eql(u8, ent, "lt")) {
                try out.append(alloc, '<');
                i = semi + 1;
                continue;
            } else if (std.mem.eql(u8, ent, "gt")) {
                try out.append(alloc, '>');
                i = semi + 1;
                continue;
            } else if (std.mem.eql(u8, ent, "quot")) {
                try out.append(alloc, '"');
                i = semi + 1;
                continue;
            } else if (std.mem.eql(u8, ent, "apos")) {
                try out.append(alloc, '\'');
                i = semi + 1;
                continue;
            } else if (ent.len >= 2 && ent[0] == '#') {
                let codepoint_val: u32 = 0;
                let valid = false;
                if (ent[1] == 'x' || ent[1] == 'X') {
                    if (ent.len > 2) {
                        valid = true;
                        let k: usize = 2;
                        while (k < ent.len) : (k += 1) {
                            const c = ent[k];
                            let d: u32 = 0;
                            if (c >= '0' && c <= '9') {
                                d = @as(u32, c - '0');
                            } else if (c >= 'a' && c <= 'f') {
                                d = @as(u32, c - 'a' + 10);
                            } else if (c >= 'A' && c <= 'F') {
                                d = @as(u32, c - 'A' + 10);
                            } else {
                                valid = false;
                                break;
                            }
                            codepoint_val = codepoint_val * 16 + d;
                            if (codepoint_val > 0x10FFFF) {
                                valid = false;
                                break;
                            }
                        }
                    }
                } else {
                    valid = true;
                    let k: usize = 1;
                    while (k < ent.len) : (k += 1) {
                        const c = ent[k];
                        if (c >= '0' && c <= '9') {
                            codepoint_val = codepoint_val * 10 + @as(u32, c - '0');
                            if (codepoint_val > 0x10FFFF) {
                                valid = false;
                                break;
                            }
                        } else {
                            valid = false;
                            break;
                        }
                    }
                }
                if (valid && codepoint_val <= 0x10FFFF) {
                    let utf8_buf: [4]u8 = undefined;
                    const n = encodeUtf8Codepoint(@as(u21, @intCast(codepoint_val)), &utf8_buf);
                    try out.appendSlice(alloc, utf8_buf[0..n]);
                    i = semi + 1;
                    continue;
                }
            } else {
                // Check custom DTD entities
                let matched = false;
                let ei: usize = 0;
                while (ei < custom_entities.len) : (ei += 1) {
                    if (std.mem.eql(u8, custom_entities[ei].name, ent)) {
                        try out.appendSlice(alloc, custom_entities[ei].value);
                        i = semi + 1;
                        matched = true;
                        break;
                    }
                }
                if (matched) continue;
            }
        }
        try out.append(alloc, input[i]);
        i += 1;
    }

    return out.toOwnedSlice(alloc);
}

fn isXmlNameStart(b: u8): bool {
    return (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') || b == '_' || b == ':' || b >= 0x80;
}

fn isXmlNameChar(b: u8): bool {
    return isXmlNameStart(b) || (b >= '0' && b <= '9') || b == '-' || b == '.';
}

fn isAllWhitespace(s: []const u8): bool {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (!isSpace(s[i])) return false;
    }
    return true;
}

fn trimSpaces(s: []const u8): []const u8 {
    let a: usize = 0;
    while (a < s.len && isSpace(s[a])) : (a += 1) {}
    let b: usize = s.len;
    while (b > a && isSpace(s[b - 1])) : (b -= 1) {}
    return s[a..b];
}

struct XmlParser {
    input: []const u8,
    pos: usize = 0,
    doc: *XastDoc,
    stack: std.ArrayListUnmanaged(usize) = .empty,
    entities: std.ArrayListUnmanaged(EntityDef) = .empty,

    fn currentParent(): usize {
        if (_.stack.items.len == 0) return _.doc.root_id;
        return _.stack.items[_.stack.items.len - 1];
    }

    fn isInsideTextContainer(): bool {
        let i: usize = _.stack.items.len;
        while (i > 0) {
            i -= 1;
            const nid = _.stack.items[i];
            const node = _.doc.getNode(nid);
            if (node.kind == .Element) {
                if (isTextElem(node.name) ||
                    std.mem.eql(u8, node.name, "style") ||
                    std.mem.eql(u8, node.name, "script"))
                {
                    return true;
                }
                if (sp := node.getAttr("xml:space")) {
                    if (std.mem.eql(u8, sp, "preserve")) return true;
                }
            }
        }
        return false;
    }

    fn skipSpaces(*_) {
        while (_.pos < _.input.len && isSpace(_.input[_.pos])) : (_.pos += 1) {}
    }

    fn hasPrefix(prefix: []const u8): bool {
        if (_.pos + prefix.len > _.input.len) return false;
        return std.mem.eql(u8, _.input[_.pos .. _.pos + prefix.len], prefix);
    }

    fn readName(*_): []const u8 {
        const start = _.pos;
        if (_.pos < _.input.len && isXmlNameStart(_.input[_.pos])) {
            _.pos += 1;
            while (_.pos < _.input.len && isXmlNameChar(_.input[_.pos])) : (_.pos += 1) {}
        }
        return _.input[start.._.pos];
    }

    fn parse(*_): void! {
        // Skip UTF-8 BOM if present
        if (_.input.len >= 3 && _.input[0] == 0xEF && _.input[1] == 0xBB && _.input[2] == 0xBF) {
            _.pos = 3;
        }

        while (_.pos < _.input.len) {
            if (_.input[_.pos] == '<') {
                if (_.hasPrefix("<!--")) {
                    try _.parseComment();
                } else if (_.hasPrefix("<![CDATA[")) {
                    try _.parseCdata();
                } else if (_.hasPrefix("<!DOCTYPE") || _.hasPrefix("<!doctype")) {
                    try _.parseDoctype();
                } else if (_.hasPrefix("<?")) {
                    try _.parseInstruction();
                } else if (_.hasPrefix("</")) {
                    try _.parseClosingTag();
                } else if (_.hasPrefix("<!")) {
                    // Skip unknown declaration
                    _.skipDeclaration();
                } else {
                    try _.parseOpeningTag();
                }
            } else {
                try _.parseText();
            }
        }
    }

    fn skipDeclaration(*_) {
        _.pos += 2;
        let depth: usize = 1;
        let in_q: u8 = 0;
        while (_.pos < _.input.len && depth > 0) : (_.pos += 1) {
            const c = _.input[_.pos];
            if (in_q != 0) {
                if (c == in_q) in_q = 0;
            } else {
                if (c == '"' || c == '\'') {
                    in_q = c;
                } else if (c == '<') {
                    depth += 1;
                } else if (c == '>') {
                    depth -= 1;
                }
            }
        }
    }

    fn parseComment(*_): void! {
        _.pos += 4; // skip '<!--'
        const start = _.pos;
        const end_opt = std.mem.indexOfPos(u8, _.input, _.pos, "-->");
        let content: []const u8 = "";
        if (end_idx := end_opt) {
            content = _.input[start..end_idx];
            _.pos = end_idx + 3;
        } else {
            content = _.input[start..];
            _.pos = _.input.len;
        }
        const trimmed = trimSpaces(content);
        const cid = try _.doc.createComment(trimmed);
        try _.doc.appendChild(_.currentParent(), cid);
    }

    fn parseCdata(*_): void! {
        _.pos += 9; // skip '<![CDATA['
        const start = _.pos;
        const end_opt = std.mem.indexOfPos(u8, _.input, _.pos, "]]>");
        let content: []const u8 = "";
        if (end_idx := end_opt) {
            content = _.input[start..end_idx];
            _.pos = end_idx + 3;
        } else {
            content = _.input[start..];
            _.pos = _.input.len;
        }
        const cid = try _.doc.createCdata(content);
        try _.doc.appendChild(_.currentParent(), cid);
    }

    fn parseDoctype(*_): void! {
        _.pos += 9; // skip '<!DOCTYPE'
        const start = _.pos;
        let bracket_depth: usize = 0;
        let in_q: u8 = 0;

        while (_.pos < _.input.len) : (_.pos += 1) {
            const c = _.input[_.pos];
            if (in_q != 0) {
                if (c == in_q) in_q = 0;
            } else {
                if (c == '"' || c == '\'') {
                    in_q = c;
                } else if (c == '[') {
                    bracket_depth += 1;
                } else if (c == ']' && bracket_depth > 0) {
                    bracket_depth -= 1;
                } else if (c == '>' && bracket_depth == 0) {
                    break;
                }
            }
        }

        const raw_doctype = _.input[start.._.pos];
        if (_.pos < _.input.len && _.input[_.pos] == '>') {
            _.pos += 1;
        }

        // Extract any <!ENTITY name "val"> definitions from internal DTD subset
        try _.extractDtdEntities(raw_doctype);

        const did = try _.doc.createDoctype("svg", raw_doctype);
        try _.doc.appendChild(_.currentParent(), did);
    }

    fn extractDtdEntities(*_, dtd: []const u8): void! {
        const alloc = _.doc.allocator();
        let i: usize = 0;
        while (i < dtd.len) {
            const idx_opt = std.mem.indexOfPos(u8, dtd, i, "<!ENTITY");
            const idx = idx_opt orelse break;
            i = idx + 8;
            while (i < dtd.len && isSpace(dtd[i])) : (i += 1) {}
            // Skip parameter entities (% ...)
            if (i < dtd.len && dtd[i] == '%') continue;
            const name_start = i;
            while (i < dtd.len && !isSpace(dtd[i]) && dtd[i] != '>') : (i += 1) {}
            const ent_name = dtd[name_start..i];
            while (i < dtd.len && isSpace(dtd[i])) : (i += 1) {}
            if (i < dtd.len && (dtd[i] == '"' || dtd[i] == '\'')) {
                const q = dtd[i];
                i += 1;
                const val_start = i;
                while (i < dtd.len && dtd[i] != q) : (i += 1) {}
                const ent_val = dtd[val_start..i];
                if (i < dtd.len) i += 1;
                if (ent_name.len > 0) {
                    try _.entities.append(alloc, EntityDef{
                        name: try _.doc.dupeStr(ent_name),
                        value: try _.doc.dupeStr(ent_val),
                    });
                }
            }
        }
    }

    fn parseInstruction(*_): void! {
        _.pos += 2; // skip '<?'
        const name = _.readName();
        _.skipSpaces();
        const val_start = _.pos;
        const end_opt = std.mem.indexOfPos(u8, _.input, _.pos, "?>");
        let val: []const u8 = "";
        if (end_idx := end_opt) {
            val = trimSpaces(_.input[val_start..end_idx]);
            _.pos = end_idx + 2;
        } else {
            val = trimSpaces(_.input[val_start..]);
            _.pos = _.input.len;
        }
        const iid = try _.doc.createInstruction(name, val);
        try _.doc.appendChild(_.currentParent(), iid);
    }

    fn parseOpeningTag(*_): void! {
        _.pos += 1; // skip '<'
        const tag_name = _.readName();
        if (tag_name.len == 0) {
            return ParseError.InvalidXml;
        }

        const elem_id = try _.doc.createElement(tag_name);
        try _.doc.appendChild(_.currentParent(), elem_id);

        const alloc = _.doc.allocator();
        let self_closing = false;

        while (_.pos < _.input.len) {
            _.skipSpaces();
            if (_.pos >= _.input.len) return ParseError.UnclosedTag;
            if (_.input[_.pos] == '>') {
                _.pos += 1;
                break;
            }
            if (_.hasPrefix("/>")) {
                self_closing = true;
                _.pos += 2;
                break;
            }

            const attr_name = _.readName();
            if (attr_name.len == 0) {
                // Skip stray character to avoid infinite loop
                _.pos += 1;
                continue;
            }

            _.skipSpaces();
            let attr_val: []const u8 = "";
            if (_.pos < _.input.len && _.input[_.pos] == '=') {
                _.pos += 1;
                _.skipSpaces();
                if (_.pos < _.input.len && (_.input[_.pos] == '"' || _.input[_.pos] == '\'')) {
                    const q = _.input[_.pos];
                    _.pos += 1;
                    const vstart = _.pos;
                    while (_.pos < _.input.len && _.input[_.pos] != q) : (_.pos += 1) {}
                    const raw_val = _.input[vstart.._.pos];
                    if (_.pos < _.input.len) _.pos += 1;
                    const decoded = try decodeXmlEntities(alloc, raw_val, _.entities.items);
                    attr_val = decoded;
                } else {
                    // Unquoted attribute value (lenient recovery)
                    const vstart = _.pos;
                    while (_.pos < _.input.len && !isSpace(_.input[_.pos]) &&
                        _.input[_.pos] != '>' && _.input[_.pos] != '/') : (_.pos += 1) {}
                    const raw_val = _.input[vstart.._.pos];
                    const decoded = try decodeXmlEntities(alloc, raw_val, _.entities.items);
                    attr_val = decoded;
                }
            }
            try _.doc.setAttr(elem_id, attr_name, attr_val);
        }

        if (!self_closing) {
            try _.stack.append(alloc, elem_id);
        }
    }

    fn parseClosingTag(*_): void! {
        _.pos += 2; // skip '</'
        _.skipSpaces();
        const close_name = _.readName();
        _.skipSpaces();
        if (_.pos < _.input.len && _.input[_.pos] == '>') {
            _.pos += 1;
        }
        if (_.stack.items.len == 0) {
            return ParseError.MismatchedClosingTag;
        }
        // Pop matching tag from stack
        let match_idx: usize = _.stack.items.len;
        while (match_idx > 0) {
            match_idx -= 1;
            const nid = _.stack.items[match_idx];
            if (std.mem.eql(u8, _.doc.getNode(nid).name, close_name)) {
                _.stack.shrinkRetainingCapacity(match_idx);
                return;
            }
        }
        return ParseError.MismatchedClosingTag;
    }

    fn parseText(*_): void! {
        const start = _.pos;
        while (_.pos < _.input.len && _.input[_.pos] != '<') : (_.pos += 1) {}
        const raw = _.input[start.._.pos];
        if (raw.len == 0) return;

        const parent_id = _.currentParent();
        const in_text = _.isInsideTextContainer();

        if (!in_text && isAllWhitespace(raw)) {
            return;
        }

        const alloc = _.doc.allocator();
        const decoded = try decodeXmlEntities(alloc, raw, _.entities.items);
        const text_val = if (in_text) decoded else trimSpaces(decoded);
        if (text_val.len == 0) return;

        const tid = try _.doc.createText(text_val);
        try _.doc.appendChild(parent_id, tid);
    }
}

/// Parses an SVG/XML string into an arena-backed `XastDoc`.
pub fn parseSvg(alloc: std.mem.Allocator, data: []const u8): XastDoc! {
    return try parseSvgWithOptions(alloc, data, ParseOptions{});
}

/// Parses an SVG/XML string with explicit `ParseOptions`.
pub fn parseSvgWithOptions(alloc: std.mem.Allocator, data: []const u8, opts: ParseOptions): XastDoc! {
    * = opts;
    let doc = try XastDoc.init(alloc);
    errdefer doc.deinit();

    let parser = XmlParser{
        input: data,
        pos: 0,
        doc: &doc,
        stack: .empty,
        entities: .empty,
    };
    try parser.parse();
    return doc;
}
