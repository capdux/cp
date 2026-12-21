// Streaming SAX-style XML 1.0 event scanner, document splitter, and fragment merger for xmlbuilder2@4.1.0.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import {
    XmlBuilderError,
    BuilderOptions,
    WriterOptions,
    decodeXmlEntities,
    isAsciiSpace,
    trimSpaces,
} from "./constants.cp";
import { XmlDom, NodeId, NodeKind } from "./dom.cp";
import { XMLReader } from "./xml_reader.cp";
import { XMLWriter } from "./xml_writer.cp";

pub const XmlEventKind = enum(u8) {
    StartElement = 0,
    EndElement = 1,
    Text = 2,
    CData = 3,
    Comment = 4,
    ProcessingInstruction = 5,
    DocType = 6,
    EndOfDocument = 7,
};

pub struct EventAttr {
    name: []const u8,
    value: []const u8,
}

pub struct XmlEvent {
    kind: XmlEventKind,
    name: []const u8 = "",
    data: []const u8 = "",
    self_closing: bool = false,
    attrs: std.ArrayList(EventAttr) = std.ArrayList(EventAttr).empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.attrs.deinit(alloc);
    }

    pub fn getAttr(attr_name: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.attrs.items.len) {
            if (std.mem.eql(u8, _.attrs.items[i].name, attr_name)) {
                return _.attrs.items[i].value;
            }
            i += 1;
        }
        return null;
    }
}

/// Pull-based zero-copy streaming XML 1.0 event scanner.
pub struct XmlStreamScanner {
    alloc: std.mem.Allocator,
    src: []const u8,
    pos: usize = 0,
    pending_close: ([]const u8)? = null,

    pub static fn init(alloc: std.mem.Allocator, src: []const u8): XmlStreamScanner {
        return XmlStreamScanner{ .alloc = alloc, .src = src, .pos = 0 };
    }

    fn matchPrefix(lit: []const u8): bool {
        return _.pos + lit.len <= _.src.len and std.mem.eql(u8, _.src[_.pos .. _.pos + lit.len], lit);
    }

    fn skipWs(*_) {
        while (_.pos < _.src.len and isAsciiSpace(_.src[_.pos])) _.pos += 1;
    }

    pub fn next(*_): XmlEvent ! XmlBuilderError {
        if (pending := _.pending_close) {
            _.pending_close = null;
            return XmlEvent{ .kind = XmlEventKind.EndElement, .name = pending };
        }

        if (_.pos >= _.src.len) {
            return XmlEvent{ .kind = XmlEventKind.EndOfDocument };
        }

        if (_.src[_.pos] == '<') {
            if (_.matchPrefix("</")) {
                _.pos += 2;
                const start = _.pos;
                while (_.pos < _.src.len and !isAsciiSpace(_.src[_.pos]) and _.src[_.pos] != '>') _.pos += 1;
                const name = _.src[start.._.pos];
                _.skipWs();
                if (_.pos >= _.src.len or _.src[_.pos] != '>') return XmlBuilderError.InvalidXml;
                _.pos += 1;
                return XmlEvent{ .kind = XmlEventKind.EndElement, .name = name };
            }

            if (_.matchPrefix("<!--")) {
                _.pos += 4;
                const end = std.mem.indexOfPos(u8, _.src, _.pos, "-->") orelse return XmlBuilderError.InvalidXml;
                const body = _.src[_.pos..end];
                _.pos = end + 3;
                return XmlEvent{ .kind = XmlEventKind.Comment, .data = body };
            }

            if (_.matchPrefix("<![CDATA[")) {
                _.pos += 9;
                const end = std.mem.indexOfPos(u8, _.src, _.pos, "]]>") orelse return XmlBuilderError.InvalidXml;
                const body = _.src[_.pos..end];
                _.pos = end + 3;
                return XmlEvent{ .kind = XmlEventKind.CData, .data = body };
            }

            if (_.matchPrefix("<!DOCTYPE")) {
                _.pos += 9;
                const start = _.pos;
                let depth: usize = 0;
                while (_.pos < _.src.len) {
                    const c = _.src[_.pos];
                    if (c == '[') depth += 1
                    else if (c == ']' and depth > 0) depth -= 1
                    else if (c == '>' and depth == 0) {
                        const body = trimSpaces(_.src[start.._.pos]);
                        _.pos += 1;
                        return XmlEvent{ .kind = XmlEventKind.DocType, .data = body };
                    }
                    _.pos += 1;
                }
                return XmlBuilderError.InvalidXml;
            }

            if (_.matchPrefix("<?")) {
                _.pos += 2;
                const end = std.mem.indexOfPos(u8, _.src, _.pos, "?>") orelse return XmlBuilderError.InvalidXml;
                const inner = trimSpaces(_.src[_.pos..end]);
                _.pos = end + 2;
                let sp: usize = 0;
                while (sp < inner.len and !isAsciiSpace(inner[sp])) sp += 1;
                return XmlEvent{
                    .kind = XmlEventKind.ProcessingInstruction,
                    .name = inner[0..sp],
                    .data = trimSpaces(inner[sp..]),
                };
            }

            // StartElement
            _.pos += 1;
            const nstart = _.pos;
            while (_.pos < _.src.len and !isAsciiSpace(_.src[_.pos]) and _.src[_.pos] != '>' and _.src[_.pos] != '/') _.pos += 1;
            if (_.pos == nstart) return XmlBuilderError.InvalidXml;
            const tag_name = _.src[nstart.._.pos];

            let ev = XmlEvent{ .kind = XmlEventKind.StartElement, .name = tag_name };
            errdefer ev.deinit(_.alloc);

            while (_.pos < _.src.len) {
                _.skipWs();
                if (_.pos >= _.src.len) return XmlBuilderError.InvalidXml;
                if (_.src[_.pos] == '>') {
                    _.pos += 1;
                    break;
                }
                if (_.src[_.pos] == '/') {
                    if (_.pos + 1 >= _.src.len or _.src[_.pos + 1] != '>') return XmlBuilderError.InvalidXml;
                    ev.self_closing = true;
                    _.pending_close = tag_name;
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
                if (_.pos >= _.src.len) return XmlBuilderError.InvalidXml;
                const q = _.src[_.pos];
                if (q != '"' and q != '\'') return XmlBuilderError.InvalidXml;
                _.pos += 1;
                const vstart = _.pos;
                while (_.pos < _.src.len and _.src[_.pos] != q) _.pos += 1;
                if (_.pos >= _.src.len) return XmlBuilderError.InvalidXml;
                const aval = _.src[vstart.._.pos];
                _.pos += 1;
                ev.attrs.append(_.alloc, EventAttr{ .name = aname, .value = aval }) catch return XmlBuilderError.OutOfMemory;
            }
            return ev;
        }

        const tstart = _.pos;
        while (_.pos < _.src.len and _.src[_.pos] != '<') _.pos += 1;
        return XmlEvent{ .kind = XmlEventKind.Text, .data = _.src[tstart.._.pos] };
    }
}

/// Counts elements, attributes, text nodes, comments, and max nesting depth in an XML stream
/// without constructing a DOM tree.
pub struct StreamSummary {
    element_count: usize = 0,
    attribute_count: usize = 0,
    text_count: usize = 0,
    comment_count: usize = 0,
    cdata_count: usize = 0,
    pi_count: usize = 0,
    max_depth: usize = 0,
}

pub fn summarizeXmlStream(alloc: std.mem.Allocator, xml: []const u8): StreamSummary ! XmlBuilderError {
    let scanner = XmlStreamScanner.init(alloc, xml);
    let summary = StreamSummary{};
    let depth: usize = 0;

    while (true) {
        let ev = try scanner.next();
        defer ev.deinit(alloc);
        if (ev.kind == XmlEventKind.EndOfDocument) break;
        if (ev.kind == XmlEventKind.StartElement) {
            summary.element_count += 1;
            summary.attribute_count += ev.attrs.items.len;
            depth += 1;
            if (depth > summary.max_depth) summary.max_depth = depth;
        } else if (ev.kind == XmlEventKind.EndElement) {
            if (depth > 0) depth -= 1;
        } else if (ev.kind == XmlEventKind.Text) {
            if (trimSpaces(ev.data).len > 0) summary.text_count += 1;
        } else if (ev.kind == XmlEventKind.Comment) {
            summary.comment_count += 1;
        } else if (ev.kind == XmlEventKind.CData) {
            summary.cdata_count += 1;
        } else if (ev.kind == XmlEventKind.ProcessingInstruction) {
            summary.pi_count += 1;
        }
    }
    return summary;
}

/// Merges multiple XML fragments/documents into a single wrapped XML document under `wrapper_tag`.
pub fn mergeXmlFragments(
    alloc: std.mem.Allocator,
    wrapper_tag: []const u8,
    fragments: []const []const u8,
    writer_opts: WriterOptions,
): ([]u8) ! XmlBuilderError {
    let dom = try XmlDom.init(alloc, false, BuilderOptions{});
    defer dom.deinit();
    const root_elem = try dom.createElement(dom.root_id, wrapper_tag, null);

    let i: usize = 0;
    while (i < fragments.len) {
        try XMLReader.parseInto(&dom, root_elem, fragments[i]);
        i += 1;
    }
    return XMLWriter.serialize(alloc, &dom, writer_opts);
}

/// Splits an XML document into standalone XML strings for every direct child matching `item_tag`.
pub fn splitXmlByTag(
    alloc: std.mem.Allocator,
    xml: []const u8,
    item_tag: []const u8,
    writer_opts: WriterOptions,
): ([][]u8) ! XmlBuilderError {
    let dom = try XmlDom.init(alloc, false, BuilderOptions{});
    defer dom.deinit();
    try XMLReader.parseInto(&dom, dom.root_id, xml);

    let out = std.ArrayList([]u8).empty;
    errdefer {
        let k: usize = 0;
        while (k < out.items.len) { unsafe { alloc.free(out.items[k]); } k += 1; }
        out.deinit(alloc);
    }

    if (root_id := dom.documentElement()) {
        const root = dom.getNode(root_id);
        let i: usize = 0;
        while (i < root.children.items.len) {
            const cid = root.children.items[i];
            const child = dom.getNode(cid);
            if (child.kind == NodeKind.Element and std.mem.eql(u8, child.name, item_tag)) {
                const ser = try XMLWriter.serializeNode(alloc, &dom, cid, writer_opts);
                out.append(alloc, ser) catch {
                    unsafe { alloc.free(ser); }
                    return XmlBuilderError.OutOfMemory;
                };
            }
            i += 1;
        }
    }
    return out.toOwnedSlice(alloc) catch return XmlBuilderError.OutOfMemory;
}

/// Decodes and returns concatenated text of all elements matching `tag_name` in a streaming pass.
pub fn extractTagTextsStreaming(alloc: std.mem.Allocator, xml: []const u8, tag_name: []const u8): ([][]u8) ! XmlBuilderError {
    let scanner = XmlStreamScanner.init(alloc, xml);
    let results = std.ArrayList([]u8).empty;
    errdefer {
        let k: usize = 0;
        while (k < results.items.len) { unsafe { alloc.free(results.items[k]); } k += 1; }
        results.deinit(alloc);
    }

    let in_target = false;
    let cur = OwnedBytes.init(alloc);

    while (true) {
        let ev = try scanner.next();
        defer ev.deinit(alloc);
        if (ev.kind == XmlEventKind.EndOfDocument) break;
        if (ev.kind == XmlEventKind.StartElement and std.mem.eql(u8, ev.name, tag_name)) {
            in_target = true;
            cur.clearRetainingCapacity();
        } else if (ev.kind == XmlEventKind.EndElement and std.mem.eql(u8, ev.name, tag_name) and in_target) {
            const owned = cur.toOwnedSlice() catch return XmlBuilderError.OutOfMemory;
            results.append(alloc, owned) catch {
                unsafe { alloc.free(owned); }
                return XmlBuilderError.OutOfMemory;
            };
            in_target = false;
        } else if (in_target and (ev.kind == XmlEventKind.Text or ev.kind == XmlEventKind.CData)) {
            if (ev.kind == XmlEventKind.Text) {
                const decoded = try decodeXmlEntities(alloc, ev.data);
                defer { unsafe { alloc.free(decoded); } }
                cur.appendSlice(decoded) catch return XmlBuilderError.OutOfMemory;
            } else {
                cur.appendSlice(ev.data) catch return XmlBuilderError.OutOfMemory;
            }
        }
    }

    return results.toOwnedSlice(alloc) catch return XmlBuilderError.OutOfMemory;
}
