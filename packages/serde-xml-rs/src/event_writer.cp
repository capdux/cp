// Streaming XML event writer reusing cap:xml escaping (`EventWriter`, `WriteAttribute`)
const std = @import("std");
import { escapeXmlText, escapeXmlAttr } from "cap:xml";
import { EmitterConfig, Namespaces, NS_NO_PREFIX } from "./config";

/// Borrowed attribute name/value pair passed to `EventWriter.startElementWithAttributes`.
pub struct WriteAttribute {
    name: []const u8,
    value: []const u8,

    pub static fn init(attr_name: []const u8, attr_val: []const u8): WriteAttribute {
        return WriteAttribute { name: attr_name, value: attr_val };
    }
}

fn appendEscapedText(out: *std.ArrayList(u8), alloc: std.mem.Allocator, text: []const u8): !void {
    if (text.len == 0) return;
    // Worst-case expansion is 6x (`&quot;` / `&apos;` / `&amp;` / `&lt;` / `&gt;`)
    let tmp = try unsafe { alloc.alloc(u8, text.len * 6 + 16) };
    defer { unsafe { alloc.free(tmp); } }
    const escaped = escapeXmlText(text, tmp) orelse return error.Writer;
    try out.appendSlice(alloc, escaped);
}

fn appendEscapedAttr(out: *std.ArrayList(u8), alloc: std.mem.Allocator, val: []const u8): !void {
    if (val.len == 0) return;
    let tmp = try unsafe { alloc.alloc(u8, val.len * 6 + 16) };
    defer { unsafe { alloc.free(tmp); } }
    const escaped = escapeXmlAttr(val, tmp) orelse return error.Writer;
    try out.appendSlice(alloc, escaped);
}

/// Streaming XML writer with indentation, namespace injection, and self-closing tag normalization.
pub struct EventWriter {
    out: std.ArrayList(u8) = .empty,
    config: EmitterConfig,
    namespaces: Namespaces,
    tag_stack: std.ArrayList([]u8) = .empty,
    wrote_declaration: bool = false,
    /// True when a start tag's closing `>` has not yet been flushed (allows self-closing `<tag />`).
    tag_open: bool = false,
    /// True when the current open element has received child elements (for pretty-printing).
    has_child_elements: std.ArrayList(bool) = .empty,
    /// Tracks whether root namespaces have already been emitted on the root element.
    namespaces_emitted: bool = false,

    pub static fn new(): EventWriter {
        return EventWriter.fromConfig(EmitterConfig.new(), Namespaces.new());
    }

    pub static fn fromConfig(cfg: EmitterConfig, ns: Namespaces): EventWriter {
        return EventWriter {
            out: .empty,
            config: cfg,
            namespaces: ns,
            tag_stack: .empty,
            wrote_declaration: false,
            tag_open: false,
            has_child_elements: .empty,
            namespaces_emitted: false,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.out.deinit(alloc);
        _.namespaces.deinit(alloc);
        for (t of _.tag_stack.items) {
            unsafe { alloc.free(t); }
        }
        _.tag_stack.deinit(alloc);
        _.has_child_elements.deinit(alloc);
    }

    fn writeIndent(*_, alloc: std.mem.Allocator, depth: usize): !void {
        if (!_.config.perform_indent) return;
        for (i of 0..depth) {
            * = i;
            try _.out.appendSlice(alloc, _.config.indent_string);
        }
    }

    fn ensureDeclaration(*_, alloc: std.mem.Allocator): !void {
        if (_.wrote_declaration) return;
        _.wrote_declaration = true;
        if (!_.config.write_document_declaration) return;
        try _.out.appendSlice(alloc, "<?xml version=\"");
        try _.out.appendSlice(alloc, _.config.xml_version);
        try _.out.appendSlice(alloc, "\" encoding=\"");
        try _.out.appendSlice(alloc, _.config.encoding);
        try _.out.appendSlice(alloc, "\"?>");
        if (_.config.perform_indent) {
            try _.out.appendSlice(alloc, _.config.line_separator);
        }
    }

    fn flushOpenTag(*_, alloc: std.mem.Allocator): !void {
        if (_.tag_open) {
            try _.out.append(alloc, '>');
            _.tag_open = false;
        }
    }

    /// Write an explicit XML declaration header.
    pub fn writeDocumentDeclaration(*_, alloc: std.mem.Allocator): !void {
        _.wrote_declaration = false;
        const prev = _.config.write_document_declaration;
        _.config.write_document_declaration = true;
        try _.ensureDeclaration(alloc);
        _.config.write_document_declaration = prev;
    }

    /// Start an XML element with no attributes.
    pub fn startElement(*_, alloc: std.mem.Allocator, name: []const u8): !void {
        return _.startElementWithAttributes(alloc, name, &.{});
    }

    /// Start an XML element with the given attributes (and configured root namespaces on the first element).
    pub fn startElementWithAttributes(
        *_,
        alloc: std.mem.Allocator,
        name: []const u8,
        attributes: []const WriteAttribute,
    ): !void {
        try _.ensureDeclaration(alloc);
        try _.flushOpenTag(alloc);

        const depth = _.tag_stack.items.len;
        if (depth > 0) {
            _.has_child_elements.items[depth - 1] = true;
            if (_.config.perform_indent) {
                try _.out.appendSlice(alloc, _.config.line_separator);
                try _.writeIndent(alloc, depth);
            }
        }

        try _.out.append(alloc, '<');
        try _.out.appendSlice(alloc, name);

        // Emit configured namespaces on the root element
        if (!_.namespaces_emitted && !_.namespaces.isEmpty()) {
            _.namespaces_emitted = true;
            for (entry of _.namespaces.items()) {
                if (std.mem.eql(u8, entry.prefix, NS_NO_PREFIX)) {
                    try _.out.appendSlice(alloc, " xmlns=\"");
                } else {
                    try _.out.appendSlice(alloc, " xmlns:");
                    try _.out.appendSlice(alloc, entry.prefix);
                    try _.out.appendSlice(alloc, "=\"");
                }
                try appendEscapedAttr(&_.out, alloc, entry.uri);
                try _.out.append(alloc, '"');
            }
        }

        for (attr of attributes) {
            try _.out.append(alloc, ' ');
            try _.out.appendSlice(alloc, attr.name);
            try _.out.appendSlice(alloc, "=\"");
            try appendEscapedAttr(&_.out, alloc, attr.value);
            try _.out.append(alloc, '"');
        }

        const saved = try unsafe { alloc.dupe(u8, name) };
        errdefer { unsafe { alloc.free(saved); } }
        try _.tag_stack.append(alloc, saved);
        try _.has_child_elements.append(alloc, false);

        if (_.config.normalize_empty_elements) {
            _.tag_open = true;
        } else {
            try _.out.append(alloc, '>');
            _.tag_open = false;
        }
    }

    /// Close the most recently opened XML element.
    pub fn endElement(*_, alloc: std.mem.Allocator): !void {
        if (_.tag_stack.items.len == 0) {
            return error.Writer;
        }
        const tag_name = _.tag_stack.pop().?;
        defer { unsafe { alloc.free(tag_name); } }
        const had_children = _.has_child_elements.pop().?;

        if (_.tag_open && _.config.normalize_empty_elements) {
            if (_.config.pad_self_closing) {
                try _.out.appendSlice(alloc, " />");
            } else {
                try _.out.appendSlice(alloc, "/>");
            }
            _.tag_open = false;
            return;
        }

        try _.flushOpenTag(alloc);
        if (had_children && _.config.perform_indent) {
            try _.out.appendSlice(alloc, _.config.line_separator);
            try _.writeIndent(alloc, _.tag_stack.items.len);
        }
        try _.out.appendSlice(alloc, "</");
        try _.out.appendSlice(alloc, tag_name);
        try _.out.append(alloc, '>');
    }

    /// Write escaped character data inside the current element.
    pub fn characters(*_, alloc: std.mem.Allocator, text: []const u8): !void {
        try _.ensureDeclaration(alloc);
        try _.flushOpenTag(alloc);
        try appendEscapedText(&_.out, alloc, text);
    }

    /// Write a `<![CDATA[...]]>` section (or escaped text if `cdata_to_characters` is enabled).
    pub fn cdata(*_, alloc: std.mem.Allocator, text: []const u8): !void {
        if (_.config.cdata_to_characters) {
            return _.characters(alloc, text);
        }
        try _.ensureDeclaration(alloc);
        try _.flushOpenTag(alloc);
        try _.out.appendSlice(alloc, "<![CDATA[");
        try _.out.appendSlice(alloc, text);
        try _.out.appendSlice(alloc, "]]>");
    }

    /// Write an XML comment `<!-- text -->`.
    pub fn comment(*_, alloc: std.mem.Allocator, text: []const u8): !void {
        try _.ensureDeclaration(alloc);
        try _.flushOpenTag(alloc);
        try _.out.appendSlice(alloc, "<!-- ");
        try _.out.appendSlice(alloc, text);
        try _.out.appendSlice(alloc, " -->");
    }

    /// Write a processing instruction `<?target data?>`.
    pub fn processingInstruction(*_, alloc: std.mem.Allocator, target: []const u8, data: ([]const u8)?): !void {
        try _.ensureDeclaration(alloc);
        try _.flushOpenTag(alloc);
        try _.out.appendSlice(alloc, "<?");
        try _.out.appendSlice(alloc, target);
        if (d := data) {
            try _.out.append(alloc, ' ');
            try _.out.appendSlice(alloc, d);
        }
        try _.out.appendSlice(alloc, "?>");
    }

    /// Convenience helper to emit an empty element with optional attributes.
    pub fn emptyElement(*_, alloc: std.mem.Allocator, name: []const u8, attributes: []const WriteAttribute): !void {
        try _.startElementWithAttributes(alloc, name, attributes);
        try _.endElement(alloc);
    }

    /// Borrow the accumulated XML output bytes.
    pub fn asSlice(): []const u8 {
        return _.out.items;
    }

    /// Transfer ownership of the accumulated XML output bytes to the caller.
    pub fn intoOwnedSlice(*_, alloc: std.mem.Allocator): ![]u8 {
        return _.out.toOwnedSlice(alloc);
    }
}
