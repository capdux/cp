// W3C XML Namespaces 1.0 Serialization Algorithm (DOM Parsing & Serialization Spec Section 3.2)
// mirroring xmlbuilder2 `BaseWriter.js` namespace prefix map, prefix synthesis, and alias resolution.

const std = @import("std");
import {
    XmlBuilderError,
    WriterOptions,
    NamespaceAlias,
    encodeTextValue,
    encodeAttributeValue,
} from "./constants.cp";
import { XmlDom, DomNode, NodeId, NodeKind } from "./dom.cp";

pub const XML_NAMESPACE: []const u8 = "http://www.w3.org/XML/1998/namespace";
pub const XMLNS_NAMESPACE: []const u8 = "http://www.w3.org/2000/xmlns/";
pub const HTML_NAMESPACE: []const u8 = "http://www.w3.org/1999/xhtml";
pub const SVG_NAMESPACE: []const u8 = "http://www.w3.org/2000/svg";
pub const MATHML_NAMESPACE: []const u8 = "http://www.w3.org/1998/Math/MathML";
pub const XLINK_NAMESPACE: []const u8 = "http://www.w3.org/1999/xlink";

pub struct NsEntry {
    prefix: []u8,
    uri: []u8,
    depth: usize,
}

/// Scoped namespace prefix map supporting push/pop per element nesting level and automatic `nsN` generation.
pub struct NamespacePrefixMap {
    alloc: std.mem.Allocator,
    entries: std.ArrayList(NsEntry) = std.ArrayList(NsEntry).empty,
    generated_counter: usize = 1,

    pub static fn init(alloc: std.mem.Allocator): NamespacePrefixMap ! XmlBuilderError {
        let map = NamespacePrefixMap{ .alloc = alloc };
        errdefer map.deinit();
        try map.bind("xml", XML_NAMESPACE, 0);
        return map;
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            unsafe { _.alloc.free(_.entries.items[i].prefix); }
            unsafe { _.alloc.free(_.entries.items[i].uri); }
            i += 1;
        }
        _.entries.deinit(_.alloc);
    }

    pub fn bind(*_, prefix: []const u8, uri: []const u8, depth: usize): void ! XmlBuilderError {
        const p = unsafe { _.alloc.dupe(u8, prefix) } catch return XmlBuilderError.OutOfMemory;
        const u = unsafe { _.alloc.dupe(u8, uri) } catch {
            unsafe { _.alloc.free(p); }
            return XmlBuilderError.OutOfMemory;
        };
        _.entries.append(_.alloc, NsEntry{ .prefix = p, .uri = u, .depth = depth }) catch {
            unsafe { _.alloc.free(p); }
            unsafe { _.alloc.free(u); }
            return XmlBuilderError.OutOfMemory;
        };
    }

    pub fn popDepth(*_, depth: usize) {
        while (_.entries.items.len > 0 and _.entries.items[_.entries.items.len - 1].depth >= depth) {
            const top = _.entries.pop().?;
            unsafe { _.alloc.free(top.prefix); }
            unsafe { _.alloc.free(top.uri); }
        }
    }

    /// Looks up the active namespace URI for `prefix` (or default namespace when `prefix == ""`).
    pub fn lookupUri(prefix: []const u8): ([]const u8)? {
        let i = _.entries.items.len;
        while (i > 0) {
            i -= 1;
            if (std.mem.eql(u8, _.entries.items[i].prefix, prefix)) {
                return _.entries.items[i].uri;
            }
        }
        return null;
    }

    /// Looks up the most recently bound non-empty prefix for `uri`.
    pub fn preferredPrefix(uri: []const u8): ([]const u8)? {
        let i = _.entries.items.len;
        while (i > 0) {
            i -= 1;
            if (_.entries.items[i].prefix.len > 0 and std.mem.eql(u8, _.entries.items[i].uri, uri)) {
                return _.entries.items[i].prefix;
            }
        }
        return null;
    }

    /// Returns true if `(prefix, uri)` is already the active binding in scope.
    pub fn isAlreadyBound(prefix: []const u8, uri: []const u8): bool {
        if (cur := _.lookupUri(prefix)) {
            return std.mem.eql(u8, cur, uri);
        }
        return uri.len == 0;
    }

    /// Synthesizes a fresh unique prefix `ns1`, `ns2`, ... not currently bound in scope.
    pub fn generatePrefix(*_, alloc: std.mem.Allocator): ([]u8) ! XmlBuilderError {
        while (true) {
            const cand = std.fmt.allocPrint(alloc, "ns{d}", .{_.generated_counter}) catch return XmlBuilderError.OutOfMemory;
            _.generated_counter += 1;
            if (_.lookupUri(cand) == null) return cand;
            unsafe { alloc.free(cand); }
        }
    }
}

/// Resolves a namespace alias (`@alias` -> full URI) from `BuilderOptions.namespace_alias`.
pub fn resolveNamespaceAlias(aliases: []const NamespaceAlias, input: []const u8): []const u8 {
    if (input.len > 1 and input[0] == '@') {
        const alias_name = input[1..];
        let i: usize = 0;
        while (i < aliases.len) {
            if (std.mem.eql(u8, aliases[i].alias, alias_name)) {
                return aliases[i].uri;
            }
            i += 1;
        }
    }
    return input;
}

struct PendingAttr {
    name: []u8,
    value: []u8,
}

/// Namespace-aware XML 1.0 serializer performing W3C prefix resolution, redundant `xmlns` suppression,
/// and automatic attribute prefix synthesis.
pub struct NamespaceAwareXmlWriter {
    alloc: std.mem.Allocator,
    opts: WriterOptions,
    ns_map: NamespacePrefixMap,
    out: std.ArrayList(u8) = std.ArrayList(u8).empty,

    pub static fn serialize(alloc: std.mem.Allocator, dom: *const XmlDom, opts: WriterOptions): ([]u8) ! XmlBuilderError {
        let ns_map = try NamespacePrefixMap.init(alloc);
        errdefer ns_map.deinit();
        let w = NamespaceAwareXmlWriter{
            .alloc = alloc,
            .opts = opts,
            .ns_map = ns_map,
        };
        defer w.ns_map.deinit();
        errdefer w.out.deinit(alloc);

        try w.writeDoc(dom);
        return w.out.toOwnedSlice(alloc) catch return XmlBuilderError.OutOfMemory;
    }

    fn appendIndent(*_, level: usize): void ! XmlBuilderError {
        if (!_.opts.pretty_print) return;
        let i: usize = 0;
        while (i < level) {
            _.out.appendSlice(_.alloc, _.opts.indent) catch return XmlBuilderError.OutOfMemory;
            i += 1;
        }
    }

    fn writeDoc(*_, dom: *const XmlDom): void ! XmlBuilderError {
        let wrote_any = false;
        if (!_.opts.headless and !dom.is_fragment) {
            const ver: []const u8 = if (dom.decl.present and dom.decl.version.len > 0) dom.decl.version else dom.options.version;
            const enc: []const u8 = if (dom.decl.present) dom.decl.encoding else dom.options.encoding;
            try _.appendIndent(_.opts.offset);
            _.out.appendSlice(_.alloc, "<?xml version=\"") catch return XmlBuilderError.OutOfMemory;
            _.out.appendSlice(_.alloc, ver) catch return XmlBuilderError.OutOfMemory;
            _.out.append(_.alloc, '"') catch return XmlBuilderError.OutOfMemory;
            if (enc.len > 0) {
                _.out.appendSlice(_.alloc, " encoding=\"") catch return XmlBuilderError.OutOfMemory;
                _.out.appendSlice(_.alloc, enc) catch return XmlBuilderError.OutOfMemory;
                _.out.append(_.alloc, '"') catch return XmlBuilderError.OutOfMemory;
            }
            _.out.appendSlice(_.alloc, "?>") catch return XmlBuilderError.OutOfMemory;
            wrote_any = true;
        }

        const root = dom.getNode(dom.root_id);
        let i: usize = 0;
        while (i < root.children.items.len) {
            if (wrote_any and _.opts.pretty_print) {
                _.out.appendSlice(_.alloc, _.opts.newline) catch return XmlBuilderError.OutOfMemory;
            }
            try _.writeNode(dom, root.children.items[i], _.opts.offset, 1);
            wrote_any = true;
            i += 1;
        }
    }

    fn writeNode(*_, dom: *const XmlDom, node_id: NodeId, level: usize, ns_depth: usize): void ! XmlBuilderError {
        const n = dom.getNode(node_id);
        if (n.kind == NodeKind.Element) {
            try _.writeElementNS(dom, n, level, ns_depth);
        } else if (n.kind == NodeKind.Text) {
            const enc = try encodeTextValue(_.alloc, n.data, _.opts.no_double_encoding);
            defer { unsafe { _.alloc.free(enc); } }
            _.out.appendSlice(_.alloc, enc) catch return XmlBuilderError.OutOfMemory;
        } else if (n.kind == NodeKind.CData) {
            _.out.appendSlice(_.alloc, "<![CDATA[") catch return XmlBuilderError.OutOfMemory;
            _.out.appendSlice(_.alloc, n.data) catch return XmlBuilderError.OutOfMemory;
            _.out.appendSlice(_.alloc, "]]>") catch return XmlBuilderError.OutOfMemory;
        } else if (n.kind == NodeKind.Comment) {
            try _.appendIndent(level);
            _.out.appendSlice(_.alloc, "<!--") catch return XmlBuilderError.OutOfMemory;
            _.out.appendSlice(_.alloc, n.data) catch return XmlBuilderError.OutOfMemory;
            _.out.appendSlice(_.alloc, "-->") catch return XmlBuilderError.OutOfMemory;
        } else if (n.kind == NodeKind.ProcessingInstruction) {
            try _.appendIndent(level);
            _.out.appendSlice(_.alloc, "<?") catch return XmlBuilderError.OutOfMemory;
            _.out.appendSlice(_.alloc, n.name) catch return XmlBuilderError.OutOfMemory;
            if (n.data.len > 0) {
                _.out.append(_.alloc, ' ') catch return XmlBuilderError.OutOfMemory;
                _.out.appendSlice(_.alloc, n.data) catch return XmlBuilderError.OutOfMemory;
            }
            _.out.appendSlice(_.alloc, "?>") catch return XmlBuilderError.OutOfMemory;
        } else if (n.kind == NodeKind.DocumentType) {
            try _.appendIndent(level);
            _.out.appendSlice(_.alloc, "<!DOCTYPE ") catch return XmlBuilderError.OutOfMemory;
            _.out.appendSlice(_.alloc, n.doctype.name) catch return XmlBuilderError.OutOfMemory;
            _.out.append(_.alloc, '>') catch return XmlBuilderError.OutOfMemory;
        }
    }

    fn writeElementNS(*_, dom: *const XmlDom, n: *const DomNode, level: usize, ns_depth: usize): void ! XmlBuilderError {
        defer _.ns_map.popDepth(ns_depth);

        let pending = std.ArrayList(PendingAttr).empty;
        defer {
            let p: usize = 0;
            while (p < pending.items.len) {
                unsafe { _.alloc.free(pending.items[p].name); }
                unsafe { _.alloc.free(pending.items[p].value); }
                p += 1;
            }
            pending.deinit(_.alloc);
        }

        // Step 1: Collect explicit xmlns declarations from element attributes, skipping redundant ones
        let a: usize = 0;
        while (a < n.attrs.items.len) {
            const attr = n.attrs.items[a];
            if (std.mem.eql(u8, attr.name, "xmlns")) {
                if (!_.ns_map.isAlreadyBound("", attr.value)) {
                    try _.ns_map.bind("", attr.value, ns_depth);
                    try appendPending(_.alloc, &pending, "xmlns", attr.value);
                }
            } else if (std.mem.startsWith(u8, attr.name, "xmlns:")) {
                const pref = attr.name[6..];
                if (!_.ns_map.isAlreadyBound(pref, attr.value)) {
                    try _.ns_map.bind(pref, attr.value, ns_depth);
                    try appendPending(_.alloc, &pending, attr.name, attr.value);
                }
            }
            a += 1;
        }

        // Step 2: Ensure element's own namespace URI is bound
        let qname = unsafe { _.alloc.dupe(u8, n.name) } catch return XmlBuilderError.OutOfMemory;
        defer { unsafe { _.alloc.free(qname); } }
        if (n.namespace_uri.len > 0) {
            if (n.prefix.len == 0) {
                if (!_.ns_map.isAlreadyBound("", n.namespace_uri)) {
                    try _.ns_map.bind("", n.namespace_uri, ns_depth);
                    try appendPending(_.alloc, &pending, "xmlns", n.namespace_uri);
                }
            } else {
                if (!_.ns_map.isAlreadyBound(n.prefix, n.namespace_uri)) {
                    try _.ns_map.bind(n.prefix, n.namespace_uri, ns_depth);
                    const decl_name = std.fmt.allocPrint(_.alloc, "xmlns:{s}", .{n.prefix}) catch return XmlBuilderError.OutOfMemory;
                    defer { unsafe { _.alloc.free(decl_name); } }
                    try appendPending(_.alloc, &pending, decl_name, n.namespace_uri);
                }
            }
        }

        // Step 3: Process non-xmlns attributes, synthesizing prefixes for namespaced attributes if needed
        a = 0;
        while (a < n.attrs.items.len) {
            const attr = n.attrs.items[a];
            if (!std.mem.eql(u8, attr.name, "xmlns") and !std.mem.startsWith(u8, attr.name, "xmlns:")) {
                if (attr.namespace_uri.len > 0 and std.mem.indexOfScalar(u8, attr.name, ':') == null) {
                    if (existing := _.ns_map.preferredPrefix(attr.namespace_uri)) {
                        const qual = std.fmt.allocPrint(_.alloc, "{s}:{s}", .{ existing, attr.name }) catch return XmlBuilderError.OutOfMemory;
                        defer { unsafe { _.alloc.free(qual); } }
                        try appendPending(_.alloc, &pending, qual, attr.value);
                    } else {
                        const gen = try _.ns_map.generatePrefix(_.alloc);
                        defer { unsafe { _.alloc.free(gen); } }
                        try _.ns_map.bind(gen, attr.namespace_uri, ns_depth);
                        const decl_name = std.fmt.allocPrint(_.alloc, "xmlns:{s}", .{gen}) catch return XmlBuilderError.OutOfMemory;
                        defer { unsafe { _.alloc.free(decl_name); } }
                        try appendPending(_.alloc, &pending, decl_name, attr.namespace_uri);
                        const qual = std.fmt.allocPrint(_.alloc, "{s}:{s}", .{ gen, attr.name }) catch return XmlBuilderError.OutOfMemory;
                        defer { unsafe { _.alloc.free(qual); } }
                        try appendPending(_.alloc, &pending, qual, attr.value);
                    }
                } else {
                    try appendPending(_.alloc, &pending, attr.name, attr.value);
                }
            }
            a += 1;
        }

        // Step 4: Emit element tag & attributes
        try _.appendIndent(level);
        _.out.append(_.alloc, '<') catch return XmlBuilderError.OutOfMemory;
        _.out.appendSlice(_.alloc, qname) catch return XmlBuilderError.OutOfMemory;

        let p: usize = 0;
        while (p < pending.items.len) {
            const enc = try encodeAttributeValue(_.alloc, pending.items[p].value, _.opts.no_double_encoding);
            defer { unsafe { _.alloc.free(enc); } }
            _.out.append(_.alloc, ' ') catch return XmlBuilderError.OutOfMemory;
            _.out.appendSlice(_.alloc, pending.items[p].name) catch return XmlBuilderError.OutOfMemory;
            _.out.appendSlice(_.alloc, "=\"") catch return XmlBuilderError.OutOfMemory;
            _.out.appendSlice(_.alloc, enc) catch return XmlBuilderError.OutOfMemory;
            _.out.append(_.alloc, '"') catch return XmlBuilderError.OutOfMemory;
            p += 1;
        }

        if (n.children.items.len == 0) {
            if (_.opts.allow_empty_tags) {
                _.out.appendSlice(_.alloc, "></") catch return XmlBuilderError.OutOfMemory;
                _.out.appendSlice(_.alloc, qname) catch return XmlBuilderError.OutOfMemory;
                _.out.append(_.alloc, '>') catch return XmlBuilderError.OutOfMemory;
            } else if (_.opts.space_before_slash) {
                _.out.appendSlice(_.alloc, " />") catch return XmlBuilderError.OutOfMemory;
            } else {
                _.out.appendSlice(_.alloc, "/>") catch return XmlBuilderError.OutOfMemory;
            }
            return;
        }

        _.out.append(_.alloc, '>') catch return XmlBuilderError.OutOfMemory;
        const text_only = n.hasTextOnlyChildren(dom);
        if (text_only and !_.opts.indent_text_only_nodes) {
            let c: usize = 0;
            while (c < n.children.items.len) {
                try _.writeNode(dom, n.children.items[c], level + 1, ns_depth + 1);
                c += 1;
            }
        } else {
            let c: usize = 0;
            while (c < n.children.items.len) {
                if (_.opts.pretty_print) {
                    _.out.appendSlice(_.alloc, _.opts.newline) catch return XmlBuilderError.OutOfMemory;
                }
                try _.writeNode(dom, n.children.items[c], level + 1, ns_depth + 1);
                c += 1;
            }
            if (_.opts.pretty_print) {
                _.out.appendSlice(_.alloc, _.opts.newline) catch return XmlBuilderError.OutOfMemory;
                try _.appendIndent(level);
            }
        }
        _.out.appendSlice(_.alloc, "</") catch return XmlBuilderError.OutOfMemory;
        _.out.appendSlice(_.alloc, qname) catch return XmlBuilderError.OutOfMemory;
        _.out.append(_.alloc, '>') catch return XmlBuilderError.OutOfMemory;
    }
}

fn appendPending(alloc: std.mem.Allocator, list: *std.ArrayList(PendingAttr), name: []const u8, value: []const u8): void ! XmlBuilderError {
    const nd = unsafe { alloc.dupe(u8, name) } catch return XmlBuilderError.OutOfMemory;
    const vd = unsafe { alloc.dupe(u8, value) } catch {
        unsafe { alloc.free(nd); }
        return XmlBuilderError.OutOfMemory;
    };
    list.append(alloc, PendingAttr{ .name = nd, .value = vd }) catch {
        unsafe { alloc.free(nd); }
        unsafe { alloc.free(vd); }
        return XmlBuilderError.OutOfMemory;
    };
}
