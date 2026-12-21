// Streaming XML pull-parser and lookahead event buffer (`EventReader`, `Event`, `Element`, `Attribute`)
const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";

import { unescapeXml } from "cap:xml";
import { ParserConfig } from "./config";
import { SerdeXmlError } from "./error";

/// Owned qualified XML name (`prefix:local_name`).
pub struct OwnedName {
    prefix: ([]u8)? = null,
    local_name: []u8,

    pub static fn parse(alloc: std.mem.Allocator, raw: []const u8): !OwnedName {
        if (colon := std.mem.indexOfScalar(u8, raw, ':')) {
            const p = try unsafe { alloc.dupe(u8, raw[0..colon]) };
            errdefer { unsafe { alloc.free(p); } }
            const l = try unsafe { alloc.dupe(u8, raw[colon + 1 ..]) };
            return OwnedName { prefix: p, local_name: l };
        }
        return OwnedName {
            prefix: null,
            local_name: try unsafe { alloc.dupe(u8, raw) },
        };
    }

    pub fn qname(alloc: std.mem.Allocator): ![]u8 {
        if (p := _.prefix) {
            return std.fmt.allocPrint(alloc, "{s}:{s}", .{ p, _.local_name });
        }
        return unsafe { alloc.dupe(u8, _.local_name) };
    }

    pub fn clone(alloc: std.mem.Allocator): !OwnedName {
        const p: ([]u8)? = if (pre := _.prefix) try unsafe { alloc.dupe(u8, pre) } else null;
        errdefer if (pp := p) unsafe { alloc.free(pp); }
        const l = try unsafe { alloc.dupe(u8, _.local_name) };
        return OwnedName { prefix: p, local_name: l };
    }

    pub fn eql(other: OwnedName): bool {
        if (!std.mem.eql(u8, _.local_name, other.local_name)) return false;
        if (_.prefix == null && other.prefix == null) return true;
        if (_.prefix != null && other.prefix != null) {
            return std.mem.eql(u8, _.prefix.?, other.prefix.?);
        }
        return false;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (p := _.prefix) {
            unsafe { alloc.free(p); }
            _.prefix = null;
        }
        unsafe { alloc.free(_.local_name); }
    }
}

/// Owned XML attribute (`prefix:name="value"`).
pub struct Attribute {
    prefix: ([]u8)? = null,
    name: []u8,
    value: []u8,

    pub static fn init(alloc: std.mem.Allocator, raw_name: []const u8, val: []const u8): !Attribute {
        let on = try OwnedName.parse(alloc, raw_name);
        errdefer on.deinit(alloc);
        const dup_val = try unsafe { alloc.dupe(u8, val) };
        return Attribute {
            prefix: on.prefix,
            name: on.local_name,
            value: dup_val,
        };
    }

    pub fn qname(alloc: std.mem.Allocator): ![]u8 {
        if (p := _.prefix) {
            return std.fmt.allocPrint(alloc, "{s}:{s}", .{ p, _.name });
        }
        return unsafe { alloc.dupe(u8, _.name) };
    }

    pub fn matchesName(target: []const u8): bool {
        if (p := _.prefix) {
            if (target.len == p.len + 1 + _.name.len &&
                std.mem.startsWith(u8, target, p) &&
                target[p.len] == ':' &&
                std.mem.endsWith(u8, target, _.name))
            {
                return true;
            }
        }
        return std.mem.eql(u8, _.name, target);
    }

    pub fn clone(alloc: std.mem.Allocator): !Attribute {
        const p: ([]u8)? = if (pre := _.prefix) try unsafe { alloc.dupe(u8, pre) } else null;
        errdefer if (pp := p) unsafe { alloc.free(pp); }
        const n = try unsafe { alloc.dupe(u8, _.name) };
        errdefer { unsafe { alloc.free(n); } }
        const v = try unsafe { alloc.dupe(u8, _.value) };
        return Attribute { prefix: p, name: n, value: v };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (p := _.prefix) {
            unsafe { alloc.free(p); }
            _.prefix = null;
        }
        unsafe { alloc.free(_.name); }
        unsafe { alloc.free(_.value); }
    }
}

/// Start-of-element event payload with optional prefix, local name, and attributes.
pub struct Element {
    prefix: ([]u8)? = null,
    name: []u8,
    attributes: std.ArrayList(Attribute) = .empty,

    pub static fn init(alloc: std.mem.Allocator, raw_name: []const u8): !Element {
        let on = try OwnedName.parse(alloc, raw_name);
        return Element {
            prefix: on.prefix,
            name: on.local_name,
            attributes: .empty,
        };
    }

    pub fn qname(alloc: std.mem.Allocator): ![]u8 {
        if (p := _.prefix) {
            return std.fmt.allocPrint(alloc, "{s}:{s}", .{ p, _.name });
        }
        return unsafe { alloc.dupe(u8, _.name) };
    }

    pub fn getAttr(attr_name: []const u8): ([]const u8)? {
        for (a of _.attributes.items) {
            if (a.matchesName(attr_name)) {
                return a.value;
            }
        }
        return null;
    }

    pub fn matchesRawName(raw: []const u8): bool {
        if (colon := std.mem.indexOfScalar(u8, raw, ':')) {
            if (p := _.prefix) {
                return std.mem.eql(u8, p, raw[0..colon]) && std.mem.eql(u8, _.name, raw[colon + 1 ..]);
            }
            return false;
        }
        return _.prefix == null && std.mem.eql(u8, _.name, raw);
    }

    pub fn clone(alloc: std.mem.Allocator): !Element {
        const p: ([]u8)? = if (pre := _.prefix) try unsafe { alloc.dupe(u8, pre) } else null;
        errdefer if (pp := p) unsafe { alloc.free(pp); }
        const n = try unsafe { alloc.dupe(u8, _.name) };
        errdefer { unsafe { alloc.free(n); } }
        let attrs = ManagedVec<Attribute>.init(alloc);
        errdefer {
            for (i of 0..attrs.items.len) attrs.items[i].deinit(alloc);
            attrs.deinit();
        }
        for (a of _.attributes.items) {
            try attrs.push(try a.clone(alloc));
        }
        return Element { prefix: p, name: n, attributes: attrs };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (p := _.prefix) {
            unsafe { alloc.free(p); }
            _.prefix = null;
        }
        unsafe { alloc.free(_.name); }
        for (i of 0.._.attributes.items.len) {
            _.attributes.items[i].deinit(alloc);
        }
        _.attributes.deinit(alloc);
    }
}

/// High-level XML event emitted by `EventReader` (mirrors `serde_xml_rs::de::reader::Event`).
pub const Event = union(enum) {
    StartElement: Element,
    Text: []u8,
    EndElement: void,
    Eof: void,

    pub fn kindName(): []const u8 {
        return switch (_) {
            .StartElement => "StartElement",
            .Text => "Text",
            .EndElement => "EndElement",
            .Eof => "Eof",
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.*) {
            .StartElement => |*e| e.deinit(alloc),
            .Text => |t| unsafe { alloc.free(t) },
            .EndElement, .Eof => {},
        }
    }
}

/// Parse an XML boolean literal (`true`, `1`, `false`, `0`), matching `serde_xml_rs::de::reader::parse_xml_bool`.
pub fn parse_xml_bool(text: []const u8): SerdeXmlError!bool {
    const trimmed = std.mem.trim(u8, text, " \t\r\n");
    if (std.mem.eql(u8, trimmed, "true") || std.mem.eql(u8, trimmed, "1")) {
        return true;
    }
    if (std.mem.eql(u8, trimmed, "false") || std.mem.eql(u8, trimmed, "0")) {
        return false;
    }
    return error.ParseBool;
}

/// CamelCase alias for `parse_xml_bool`.
pub fn parseXmlBool(text: []const u8): SerdeXmlError!bool {
    return parse_xml_bool(text);
}

fn isXmlWhitespace(ch: u8): bool {
    return ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n';
}

fn isXmlNameStart(ch: u8): bool {
    return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || ch == '_' || ch == ':' || ch >= 0x80;
}

fn isXmlNameChar(ch: u8): bool {
    return isXmlNameStart(ch) || (ch >= '0' && ch <= '9') || ch == '-' || ch == '.';
}

fn unescapeAlloc(alloc: std.mem.Allocator, raw: []const u8): ![]u8 {
    if (std.mem.indexOfScalar(u8, raw, '&') == null) {
        return unsafe { alloc.dupe(u8, raw) };
    }
    let buf = try unsafe { alloc.alloc(u8, raw.len + 16) };
    errdefer { unsafe { alloc.free(buf); } }
    const decoded = unescapeXml(raw, buf) orelse return error.InvalidEntity;
    const result = try unsafe { alloc.dupe(u8, decoded) };
    unsafe { alloc.free(buf); }
    return result;
}

/// Streaming pull-parser with lookahead event queue and tag-matching validation.
pub struct EventReader {
    src: []const u8,
    pos: usize = 0,
    line: usize = 1,
    column: usize = 1,
    config: ParserConfig,
    /// Open element stack of raw qnames for closing-tag verification.
    open_tags: std.ArrayList([]u8) = .empty,
    /// Pending self-closing EndElement count.
    pending_end: bool = false,
    /// Lookahead buffer supporting `peek()`, `peekNth()`, `takeNth()`.
    buffer: std.ArrayList(Event) = .empty,
    reached_eof: bool = false,

    pub static fn new(input: []const u8): EventReader {
        return EventReader.fromConfig(input, ParserConfig.serdeDefault());
    }

    pub static fn fromConfig(input: []const u8, cfg: ParserConfig): EventReader {
        let start_pos: usize = 0;
        // Skip UTF-8 BOM if present
        if (input.len >= 3 && input[0] == 0xEF && input[1] == 0xBB && input[2] == 0xBF) {
            start_pos = 3;
        }
        return EventReader {
            src: input,
            pos: start_pos,
            line: 1,
            column: 1,
            config: cfg,
            open_tags: .empty,
            pending_end: false,
            buffer: .empty,
            reached_eof: false,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (t of _.open_tags.items) {
            unsafe { alloc.free(t); }
        }
        _.open_tags.deinit(alloc);
        for (i of 0.._.buffer.items.len) {
            _.buffer.items[i].deinit(alloc);
        }
        _.buffer.deinit(alloc);
    }

    fn advance(*_, count: usize) {
        let i: usize = 0;
        while (i < count && _.pos < _.src.len) {
            if (_.src[_.pos] == '\n') {
                _.line += 1;
                _.column = 1;
            } else {
                _.column += 1;
            }
            _.pos += 1;
            i += 1;
        }
    }

    fn skipWhitespace(*_) {
        while (_.pos < _.src.len && isXmlWhitespace(_.src[_.pos])) {
            _.advance(1);
        }
    }

    fn readName(*_): ![]const u8 {
        if (_.pos >= _.src.len || !isXmlNameStart(_.src[_.pos])) {
            return error.MalformedXml;
        }
        const start = _.pos;
        _.advance(1);
        while (_.pos < _.src.len && isXmlNameChar(_.src[_.pos])) {
            _.advance(1);
        }
        return _.src[start.._.pos];
    }

    fn skipComment(*_): !void {
        // Assumes positioned at "<!--"
        _.advance(4);
        const rest = _.src[_.pos..];
        const end_idx = std.mem.indexOf(u8, rest, "-->") orelse return error.UnexpectedEof;
        _.advance(end_idx + 3);
    }

    fn skipProcessingInstruction(*_): !void {
        // Assumes positioned at "<?"
        _.advance(2);
        const rest = _.src[_.pos..];
        const end_idx = std.mem.indexOf(u8, rest, "?>") orelse return error.UnexpectedEof;
        _.advance(end_idx + 2);
    }

    fn skipDoctype(*_): !void {
        // Assumes positioned at "<!DOCTYPE"
        _.advance(9);
        let depth: usize = 1;
        let in_quote: u8 = 0;
        while (_.pos < _.src.len && depth > 0) {
            const ch = _.src[_.pos];
            _.advance(1);
            if (in_quote != 0) {
                if (ch == in_quote) in_quote = 0;
            } else if (ch == '"' || ch == '\'') {
                in_quote = ch;
            } else if (ch == '<' || ch == '[') {
                depth += 1;
            } else if (ch == '>' || ch == ']') {
                depth -= 1;
            }
        }
        if (depth != 0) return error.UnexpectedEof;
    }

    fn readCdata(*_, alloc: std.mem.Allocator): ![]u8 {
        // Assumes positioned at "<![CDATA["
        _.advance(9);
        const rest = _.src[_.pos..];
        const end_idx = std.mem.indexOf(u8, rest, "]]>") orelse return error.UnexpectedEof;
        const content = rest[0..end_idx];
        _.advance(end_idx + 3);
        return unsafe { alloc.dupe(u8, content) };
    }

    fn readStartTag(*_, alloc: std.mem.Allocator): !Event {
        // Assumes positioned at '<'
        _.advance(1);
        const raw_name = try _.readName();
        let elem = try Element.init(alloc, raw_name);
        errdefer elem.deinit(alloc);

        let self_closing = false;
        while (true) {
            _.skipWhitespace();
            if (_.pos >= _.src.len) return error.UnexpectedEof;
            if (_.src[_.pos] == '>') {
                _.advance(1);
                break;
            }
            if (_.pos + 1 < _.src.len && _.src[_.pos] == '/' && _.src[_.pos + 1] == '>') {
                _.advance(2);
                self_closing = true;
                break;
            }
            const attr_name = try _.readName();
            _.skipWhitespace();
            if (_.pos >= _.src.len || _.src[_.pos] != '=') return error.MalformedXml;
            _.advance(1);
            _.skipWhitespace();
            if (_.pos >= _.src.len || (_.src[_.pos] != '"' && _.src[_.pos] != '\'')) {
                return error.MalformedXml;
            }
            const quote = _.src[_.pos];
            _.advance(1);
            const val_start = _.pos;
            while (_.pos < _.src.len && _.src[_.pos] != quote) {
                _.advance(1);
            }
            if (_.pos >= _.src.len) return error.UnexpectedEof;
            const raw_val = _.src[val_start.._.pos];
            _.advance(1);

            const unescaped = try unescapeAlloc(alloc, raw_val);
            defer { unsafe { alloc.free(unescaped); } }
            // Ignore xmlns / xmlns:* declarations as attributes (namespaces handled separately)
            if (std.mem.eql(u8, attr_name, "xmlns") || std.mem.startsWith(u8, attr_name, "xmlns:")) {
                continue;
            }
            const attr = try Attribute.init(alloc, attr_name, unescaped);
            try elem.attributes.append(alloc, attr);
        }

        if (self_closing) {
            _.pending_end = true;
        } else {
            if (_.open_tags.items.len >= _.config.max_depth) {
                return error.MaxDepthExceeded;
            }
            const saved_name = try unsafe { alloc.dupe(u8, raw_name) };
            try _.open_tags.append(alloc, saved_name);
        }
        return Event { .StartElement = elem };
    }

    fn readEndTag(*_, alloc: std.mem.Allocator): !Event {
        // Assumes positioned at "</"
        _.advance(2);
        const raw_name = try _.readName();
        _.skipWhitespace();
        if (_.pos >= _.src.len || _.src[_.pos] != '>') return error.MalformedXml;
        _.advance(1);

        if (_.open_tags.items.len == 0) return error.MismatchedTag;
        const expected = _.open_tags.pop().?;
        defer { unsafe { alloc.free(expected); } }
        if (!std.mem.eql(u8, expected, raw_name)) {
            return error.MismatchedTag;
        }
        return Event.EndElement;
    }

    /// Pull the next raw event from the XML byte stream.
    fn readRawEvent(*_, alloc: std.mem.Allocator): !Event {
        if (_.pending_end) {
            _.pending_end = false;
            return Event.EndElement;
        }

        while (true) {
            if (_.pos >= _.src.len) {
                if (_.open_tags.items.len > 0) {
                    return error.UnexpectedEof;
                }
                return Event.Eof;
            }

            if (_.src[_.pos] == '<') {
                if (_.pos + 1 >= _.src.len) return error.UnexpectedEof;
                const next_ch = _.src[_.pos + 1];
                if (next_ch == '?') {
                    try _.skipProcessingInstruction();
                    continue;
                }
                if (next_ch == '!') {
                    if (std.mem.startsWith(u8, _.src[_.pos..], "<!--")) {
                        try _.skipComment();
                        continue;
                    }
                    if (std.mem.startsWith(u8, _.src[_.pos..], "<![CDATA[")) {
                        const cdata = try _.readCdata(alloc);
                        return Event { .Text = cdata };
                    }
                    if (std.mem.startsWith(u8, _.src[_.pos..], "<!DOCTYPE") ||
                        std.mem.startsWith(u8, _.src[_.pos..], "<!doctype"))
                    {
                        try _.skipDoctype();
                        continue;
                    }
                    return error.MalformedXml;
                }
                if (next_ch == '/') {
                    return _.readEndTag(alloc);
                }
                return _.readStartTag(alloc);
            }

            // Text content (possibly coalesced across CDATA/comments)
            let text_buf = OwnedBytes.init(alloc);

            while (_.pos < _.src.len) {
                if (_.src[_.pos] == '<') {
                    if (_.config.coalesce_characters && std.mem.startsWith(u8, _.src[_.pos..], "<![CDATA[")) {
                        const cdata = try _.readCdata(alloc);
                        defer { unsafe { alloc.free(cdata); } }
                        try text_buf.appendSlice(cdata);
                        continue;
                    }
                    if (_.config.ignore_comments && std.mem.startsWith(u8, _.src[_.pos..], "<!--")) {
                        try _.skipComment();
                        continue;
                    }
                    break;
                }
                const start = _.pos;
                while (_.pos < _.src.len && _.src[_.pos] != '<') {
                    _.advance(1);
                }
                const chunk = _.src[start.._.pos];
                const decoded = try unescapeAlloc(alloc, chunk);
                defer { unsafe { alloc.free(decoded); } }
                try text_buf.appendSlice(decoded);
            }

            const slice = if (_.config.trim_whitespace)
                std.mem.trim(u8, text_buf.items, " \t\r\n")
            else
                text_buf.items;

            if (slice.len == 0) {
                text_buf.deinit();
                continue;
            }
            if (_.open_tags.items.len == 0 && _.config.ignore_root_level_whitespace) {
                if (std.mem.trim(u8, slice, " \t\r\n").len == 0) {
                    text_buf.deinit();
                    continue;
                }
            }
            const owned = try unsafe { alloc.dupe(u8, slice) };
            text_buf.deinit();
            return Event { .Text = owned };
        }
    }

    fn ensureBuffered(*_, alloc: std.mem.Allocator, index: usize): !void {
        while (_.buffer.items.len <= index) {
            if (_.reached_eof) {
                try _.buffer.append(alloc, Event.Eof);
                continue;
            }
            const ev = try _.readRawEvent(alloc);
            if (ev == .Eof) {
                _.reached_eof = true;
            }
            try _.buffer.append(alloc, ev);
        }
    }

    /// Look at the next event without consuming it.
    pub fn peek(*_, alloc: std.mem.Allocator): !*const Event {
        return _.peekNth(alloc, 0);
    }

    /// Look at the `n`-th buffered event without consuming it.
    pub fn peekNth(*_, alloc: std.mem.Allocator, n: usize): !*const Event {
        try _.ensureBuffered(alloc, n);
        return &_.buffer.items[n];
    }

    /// Consume and return the `n`-th buffered event.
    pub fn takeNth(*_, alloc: std.mem.Allocator, n: usize): !Event {
        try _.ensureBuffered(alloc, n);
        return _.buffer.orderedRemove(n);
    }

    /// Consume and return the next event.
    pub fn next(*_, alloc: std.mem.Allocator): !Event {
        return _.takeNth(alloc, 0);
    }

    /// Consume the next event as a text string.
    pub fn chars(*_, alloc: std.mem.Allocator): ![]u8 {
        let ev = try _.next(alloc);
        switch (ev) {
            .Text => |t| return t,
            else => {
                ev.deinit(alloc);
                return error.Unexpected;
            },
        }
    }

    /// Consume the next event as a boolean.
    pub fn readBool(*_, alloc: std.mem.Allocator): !bool {
        const text = try _.chars(alloc);
        defer { unsafe { alloc.free(text); } }
        return parse_xml_bool(text);
    }

    /// Consume the next event as a `StartElement`.
    pub fn startElement(*_, alloc: std.mem.Allocator): !Element {
        let ev = try _.next(alloc);
        switch (ev) {
            .StartElement => |el| return el,
            else => {
                ev.deinit(alloc);
                return error.Unexpected;
            },
        }
    }

    /// Consume the next event as an `EndElement`.
    pub fn endElement(*_, alloc: std.mem.Allocator): !void {
        let ev = try _.next(alloc);
        switch (ev) {
            .EndElement => {
                return;
            },
            else => {
                ev.deinit(alloc);
                return error.Unexpected;
            },
        }
    }

    /// Skip the remainder of the current element (including all nested descendants) up to its matching `EndElement`.
    pub fn skipRestOfElement(*_, alloc: std.mem.Allocator): !void {
        let depth: usize = 1;
        while (depth > 0) {
            let ev = try _.next(alloc);
            defer ev.deinit(alloc);
            switch (ev) {
                .StartElement => depth += 1,
                .EndElement => depth -= 1,
                .Eof => return error.UnexpectedEof,
                .Text => {},
            }
        }
    }

    /// Skip an entire child element starting from its `StartElement` event.
    pub fn skipElement(*_, alloc: std.mem.Allocator): !void {
        let el = try _.startElement(alloc);
        el.deinit(alloc);
        try _.skipRestOfElement(alloc);
    }
}
