// Top-level HTML Document wrapper combining Tree, HTML parser, CSS Matcher, MiniSelector, Selection, and Markdown.
// Mirrors crates.io/dom_query document.rs.
const std = @import("std");
import { NodeId, NodeData } from "./node_data.cp";
import { Tree, ValidationError } from "./tree.cp";
import { QuirksMode, parseHtmlDocument, parseHtmlFragment } from "./html_parser.cp";
import { Matcher } from "./matcher.cp";
import { MiniSelector } from "./mini_selector.cp";
import { NodeRef } from "./node_ref.cp";
import { Selection } from "./selection.cp";
import { MdConfig } from "./md_config.cp";
import { serializeToMarkdown } from "./md_serializer.cp";

/// Parsed HTML document or fragment supporting CSS querying, DOM manipulation, and Markdown export.
pub struct Document {
    alloc: std.mem.Allocator,
    tree: Tree,
    quirks_mode: QuirksMode,

    /// Parse a full HTML document (ensuring `<html>`, `<head>`, `<body>` structure).
    pub static fn fromHtml(alloc: std.mem.Allocator, src_html: []const u8): !Document {
        const parsed = try parseHtmlDocument(alloc, src_html);
        return Document {
            alloc: alloc,
            tree: parsed.tree,
            quirks_mode: parsed.quirks_mode,
        };
    }

    /// Parse an HTML fragment without implicit `<html>`/`<body>` wrapping.
    pub static fn fragment(alloc: std.mem.Allocator, src_html: []const u8): !Document {
        const t = try parseHtmlFragment(alloc, src_html);
        return Document {
            alloc: alloc,
            tree: t,
            quirks_mode: QuirksMode.NoQuirks,
        };
    }

    /// Create an empty Document containing only the root Document node.
    pub static fn empty(alloc: std.mem.Allocator): !Document {
        const t = try Tree.init(alloc, NodeData.document());
        return Document {
            alloc: alloc,
            tree: t,
            quirks_mode: QuirksMode.NoQuirks,
        };
    }

    pub fn deinit(*_) {
        _.tree.deinit();
    }

    pub fn root(*_): NodeRef {
        return NodeRef.init(_.tree.rootId(), &_.tree);
    }

    pub fn htmlRoot(*_): NodeRef? {
        const hid = _.tree.htmlRootId() orelse return null;
        return NodeRef.init(hid, &_.tree);
    }

    pub fn head(*_): !NodeRef? {
        return try _.root().selectSingle(_.alloc, "head");
    }

    pub fn body(*_): !NodeRef? {
        return try _.root().selectSingle(_.alloc, "body");
    }

    pub fn html(*_, alloc: std.mem.Allocator): ![]u8 {
        return try _.root().html(alloc);
    }

    pub fn innerHtml(*_, alloc: std.mem.Allocator): ![]u8 {
        return try _.root().innerHtml(alloc);
    }

    pub fn text(*_, alloc: std.mem.Allocator): ![]u8 {
        return try _.root().text(alloc);
    }

    pub fn formattedText(*_, alloc: std.mem.Allocator): ![]u8 {
        return try _.root().formattedText(alloc);
    }

    /// Select all elements matching the CSS selector string.
    pub fn select(*_, sel: []const u8): !Selection {
        let m = try Matcher.init(_.alloc, sel);
        defer m.deinit(_.alloc);
        return try _.selectMatcher(&m);
    }

    /// Select all elements matching a pre-compiled `Matcher`.
    pub fn selectMatcher(*_, m: *const Matcher): !Selection {
        let ids = try m.selectDescendants(_.alloc, &_.tree, _.tree.rootId());
        defer ids.deinit(_.alloc);
        return try Selection.fromIds(_.alloc, &_.tree, ids.items);
    }

    /// Select at most the first element matching the CSS selector string.
    pub fn selectSingle(*_, sel: []const u8): !Selection {
        let m = try Matcher.init(_.alloc, sel);
        defer m.deinit(_.alloc);
        const found = (try m.selectFirstDescendant(_.alloc, &_.tree, _.tree.rootId())) orelse return Selection.empty(_.alloc);
        return try Selection.fromNode(_.alloc, NodeRef.init(found, &_.tree));
    }

    /// Fallible selection returning `null` if `sel` is an invalid CSS selector.
    pub fn trySelect(*_, sel: []const u8): Selection? {
        return _.select(sel) catch null;
    }

    /// Select elements using a lightweight `MiniSelector` (supports `:has-text(...)`, `:only-text(...)`, etc.).
    pub fn selectMini(*_, mini_sel: []const u8): !Selection {
        let ms = try MiniSelector.parse(_.alloc, mini_sel);
        defer ms.deinit(_.alloc);
        let ids = try ms.selectDescendants(_.alloc, &_.tree, _.tree.rootId());
        defer ids.deinit(_.alloc);
        return try Selection.fromIds(_.alloc, &_.tree, ids.items);
    }

    /// Convert the entire document to Markdown with default configuration.
    pub fn md(*_, alloc: std.mem.Allocator): ![]u8 {
        return try serializeToMarkdown(alloc, &_.tree, _.tree.rootId(), MdConfig.defaultConfig());
    }

    /// Convert the document to Markdown with custom `MdConfig`.
    pub fn mdWithConfig(*_, alloc: std.mem.Allocator, cfg: MdConfig): ![]u8 {
        return try serializeToMarkdown(alloc, &_.tree, _.tree.rootId(), cfg);
    }

    /// Validate structural invariants of the underlying DOM tree.
    pub fn validate(): ValidationError? {
        return _.tree.validate();
    }
}
