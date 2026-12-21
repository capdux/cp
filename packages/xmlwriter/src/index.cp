// Source: crates.io/xmlwriter@0.1.0 (https://github.com/RazrFalcon/xmlwriter, MIT) | Upstream LOC: 608 -> CP LOC: 518 (85.2%)
// A simple, streaming, partially-validating XML writer that writes XML data
// into an internal buffer.
//
// Features:
// - Simple, low-overhead streaming API.
// - Configurable indentation (none, spaces, tabs) for both nodes and attributes.
// - Single-quote or double-quote attribute delimiters with automatic escaping.
// - Automatic element closing (`<tag/>` vs `<tag>...</tag>`).
// - Preserved whitespace mode for inline text elements.
const std = @import("std");

import { OwnedBytes } from "cap:col";

/// Error set returned by `XmlWriter` operations.
pub const XmlWriterError = error {
    DeclarationAlreadyWritten,
    NotInAttributesState,
    NotInElement,
    InvalidUtf8,
    OutOfMemory,
};

/// An XML node or attribute indentation strategy.
pub const Indent = union(enum) {
    /// Disable indentation and new lines.
    none,
    /// Indent with `n` spaces. Preferred range is 0..4.
    spaces: u8,
    /// Indent with tabs.
    tabs,

    /// Compare two `Indent` values for equality.
    pub fn eql(other: Indent): bool {
        return switch (_) {
            .none => other == .none,
            .tabs => other == .tabs,
            .spaces => |a| switch (other) {
                .spaces => |b| a == b,
                else => false,
            },
        };
    }

    /// Returns true if indentation is disabled (`.none`).
    pub fn isNone(): bool {
        return _ == .none;
    }
};

/// XML writing configuration options.
pub struct Options {
    /// Use single quote marks (`'`) instead of double quote (`"`).
    ///
    /// Example:
    /// - `false` (default): `<rect fill="red"/>`
    /// - `true`: `<rect fill='red'/>`
    pub use_single_quote: bool = false,

    /// Set XML node indentation.
    ///
    /// Example:
    /// - `Indent.none`: `<svg><rect fill="red"/></svg>`
    /// - `Indent { .spaces = 4 }` (default): 4-space indented tree with newlines
    /// - `Indent.tabs`: tab indented tree with newlines
    pub indent: Indent = .{ .spaces = 4 },

    /// Set XML attribute indentation.
    ///
    /// Example:
    /// - `Indent.none` (default): attributes separated by a single space
    /// - `Indent { .spaces = 2 }`: each attribute placed on its own indented line
    pub attributes_indent: Indent = .none,

    /// Returns the default `Options`: double quotes, 4-space node indent, no attribute indent.
    pub static fn default(): Options {
        return Options {
            use_single_quote: false,
            indent: .{ .spaces = 4 },
            attributes_indent: .none,
        };
    }
}

/// Internal writer state machine.
enum State {
    empty,
    document,
    attributes,
}

/// Stack entry tracking an open element's tag-name slice range in `buf` and child status.
struct DepthData {
    start: usize,
    end: usize,
    has_children: bool,
}

/// A streaming XML writer that builds UTF-8 XML into an internal growable buffer.
pub struct XmlWriter {
    allocator: std.mem.Allocator,
    buf: std.ArrayList(u8),
    state: State,
    preserve_whitespaces: bool,
    depth_stack: std.ArrayList(DepthData),
    opt: Options,

    /// Creates a new `XmlWriter` with the given `Options`.
    pub static fn init(allocator: std.mem.Allocator, opt: Options): XmlWriter {
        return XmlWriter {
            allocator: allocator,
            buf: .empty,
            state: .empty,
            preserve_whitespaces: false,
            depth_stack: .empty,
            opt: opt,
        };
    }

    /// Creates a new `XmlWriter` with a pre-allocated buffer capacity.
    pub static fn withCapacity(allocator: std.mem.Allocator, capacity: usize, opt: Options): XmlWriterError!XmlWriter {
        let buf = OwnedBytes.init(allocator);
        buf.reserve(capacity) catch return XmlWriterError.OutOfMemory;
        return XmlWriter {
            allocator: allocator,
            buf: buf,
            state: .empty,
            preserve_whitespaces: false,
            depth_stack: .empty,
            opt: opt,
        };
    }

    /// Releases all memory owned by this `XmlWriter` (if `endDocument` was not called).
    pub fn deinit(*_) {
        _.buf.deinit(_.allocator);
        _.depth_stack.deinit(_.allocator);
    }

    /// Returns a read-only view of the currently written bytes.
    pub fn asSlice(): []const u8 {
        return _.buf.items;
    }

    /// Returns the current nesting depth of open elements.
    pub fn depth(): usize {
        return _.depth_stack.items.len;
    }

    /// Writes an XML declaration:
    /// `<?xml version="1.0" encoding="UTF-8" standalone="no"?>`
    ///
    /// Returns `XmlWriterError.DeclarationAlreadyWritten` if called when the writer
    /// is not in the initial empty state.
    pub fn writeDeclaration(*_): XmlWriterError!void {
        if (_.state != .empty) {
            return XmlWriterError.DeclarationAlreadyWritten;
        }

        // Pretend that we are writing an element so `writeAttribute` works uniformly.
        _.state = .attributes;

        try _.pushStr("<?xml");
        try _.writeAttribute("version", "1.0");
        try _.writeAttribute("encoding", "UTF-8");
        try _.writeAttribute("standalone", "no");
        try _.pushStr("?>");

        _.state = .document;
    }

    /// Writes an XML comment string (`<!--text-->`).
    pub fn writeComment(*_, text: []const u8): XmlWriterError!void {
        if (_.state == .attributes) {
            try _.writeOpenElement();
        }

        if (_.state != .empty) {
            try _.writeNewLine();
        }

        try _.writeNodeIndent();

        try _.pushStr("<!--");
        try _.pushStr(text);
        try _.pushStr("-->");

        if (_.state == .attributes) {
            _.depth_stack.append(_.allocator, DepthData {
                start: 0,
                end: 0,
                has_children: false,
            }) catch return XmlWriterError.OutOfMemory;
        }

        _.state = .document;
    }

    /// Writes a formatted XML comment (`<!--...-->`).
    pub fn writeCommentFmt(*_, comptime fmt: []const u8, args: anytype): XmlWriterError!void {
        const rendered = std.fmt.allocPrint(_.allocator, fmt, args) catch return XmlWriterError.OutOfMemory;
        defer { unsafe { _.allocator.free(rendered); } }
        try _.writeComment(rendered);
    }

    /// Starts writing a new element.
    ///
    /// This method writes only the `<tag-name` prefix; subsequent `writeAttribute*`
    /// calls attach attributes until a child element, text node, comment, or `endElement`
    /// closes the start tag.
    pub fn startElement(*_, name: []const u8): XmlWriterError!void {
        if (_.state == .attributes) {
            try _.writeOpenElement();
        }

        if (_.state != .empty) {
            try _.writeNewLine();
        }

        if (!_.preserve_whitespaces) {
            try _.writeNodeIndent();
        }

        try _.pushByte('<');
        const start = _.buf.items.len;
        try _.pushStr(name);

        _.depth_stack.append(_.allocator, DepthData {
            start: start,
            end: _.buf.items.len,
            has_children: false,
        }) catch return XmlWriterError.OutOfMemory;

        _.state = .attributes;
    }

    /// Writes an attribute with a string value.
    ///
    /// Active quote characters in `value` are escaped (`"` -> `&quot;`, `'` -> `&apos;`).
    /// Returns `XmlWriterError.NotInAttributesState` if not called after `startElement`.
    pub fn writeAttribute(*_, name: []const u8, value: []const u8): XmlWriterError!void {
        if (_.state != .attributes) {
            return XmlWriterError.NotInAttributesState;
        }

        try _.writeAttributePrefix(name);
        const start = _.buf.items.len;
        try _.pushStr(value);
        try _.escapeAttributeValue(start);
        try _.writeQuote();
    }

    /// Writes a formatted attribute value using `std.fmt` formatting.
    ///
    /// Active quote characters in the formatted output are escaped.
    /// Returns `XmlWriterError.NotInAttributesState` if not called after `startElement`.
    pub fn writeAttributeFmt(*_, name: []const u8, comptime fmt: []const u8, args: anytype): XmlWriterError!void {
        if (_.state != .attributes) {
            return XmlWriterError.NotInAttributesState;
        }

        const rendered = std.fmt.allocPrint(_.allocator, fmt, args) catch return XmlWriterError.OutOfMemory;
        defer { unsafe { _.allocator.free(rendered); } }

        try _.writeAttributePrefix(name);
        const start = _.buf.items.len;
        try _.pushStr(rendered);
        try _.escapeAttributeValue(start);
        try _.writeQuote();
    }

    /// Writes an integer attribute value.
    pub fn writeAttributeInt(*_, name: []const u8, value: i64): XmlWriterError!void {
        try _.writeAttributeFmt(name, "{d}", .{ value });
    }

    /// Writes a floating-point attribute value.
    pub fn writeAttributeFloat(*_, name: []const u8, value: f64): XmlWriterError!void {
        try _.writeAttributeFmt(name, "{d}", .{ value });
    }

    /// Writes a raw attribute value by invoking callback `f` with a mutable pointer
    /// to the internal byte buffer (`*std.ArrayList(u8)`) and allocator.
    ///
    /// Active quote characters written by `f` are still escaped automatically.
    /// Returns `XmlWriterError.NotInAttributesState` if not called after `startElement`.
    pub fn writeAttributeRaw(
        *_,
        name: []const u8,
        ctx: anytype,
        f: fn (@TypeOf(ctx), std.mem.Allocator, *std.ArrayList(u8)) anyerror!void,
    ): XmlWriterError!void {
        if (_.state != .attributes) {
            return XmlWriterError.NotInAttributesState;
        }

        try _.writeAttributePrefix(name);
        const start = _.buf.items.len;
        f(ctx, _.allocator, &_.buf) catch return XmlWriterError.OutOfMemory;
        try _.escapeAttributeValue(start);
        try _.writeQuote();
    }

    /// Writes the attribute separator/indent, name, `=`, and opening quote.
    fn writeAttributePrefix(*_, name: []const u8): XmlWriterError!void {
        if (_.opt.attributes_indent.isNone()) {
            try _.pushByte(' ');
        } else {
            try _.pushByte('\n');

            const d = _.depth_stack.items.len;
            if (d > 0) {
                try _.writeIndent(d - 1, _.opt.indent);
            }

            try _.writeIndent(1, _.opt.attributes_indent);
        }

        try _.pushStr(name);
        try _.pushByte('=');
        try _.writeQuote();
    }

    /// Escapes the attribute value starting at byte offset `start`:
    /// - `"` -> `&quot;` (when `use_single_quote == false`)
    /// - `'` -> `&apos;` (when `use_single_quote == true`)
    fn escapeAttributeValue(*_, start_offset: usize): XmlWriterError!void {
        const quote = _.getQuoteChar();
        const replacement: []const u8 = if (_.opt.use_single_quote) "&apos;" else "&quot;";
        let start = start_offset;
        while (start < _.buf.items.len) {
            if (idx := std.mem.indexOfScalar(u8, _.buf.items[start..], quote)) {
                const i = start + idx;
                _.buf.replaceRange(_.allocator, i, 1, replacement) catch return XmlWriterError.OutOfMemory;
                start = i + 6;
            } else {
                break;
            }
        }
    }

    /// Sets the preserve whitespaces flag.
    ///
    /// - If `true`, text nodes and child elements are written as-is without extra
    ///   newlines or indentation.
    /// - If `false`, nodes and text are indented according to `opt.indent`.
    ///
    /// Can be toggled at any moment.
    pub fn setPreserveWhitespaces(*_, preserve: bool) {
        _.preserve_whitespaces = preserve;
    }

    /// Returns whether whitespace preservation is currently enabled.
    pub fn preserveWhitespaces(): bool {
        return _.preserve_whitespaces;
    }

    /// Writes a text node.
    ///
    /// `<` characters in `text` are escaped to `&lt;`.
    /// Returns `XmlWriterError.NotInElement` if called before any `startElement`.
    pub fn writeText(*_, text: []const u8): XmlWriterError!void {
        if (_.state == .empty || _.depth_stack.items.len == 0) {
            return XmlWriterError.NotInElement;
        }

        if (_.state == .attributes) {
            try _.writeOpenElement();
        }

        if (_.state != .empty) {
            try _.writeNewLine();
        }

        try _.writeNodeIndent();

        const start = _.buf.items.len;
        try _.pushStr(text);
        try _.escapeText(start);

        if (_.state == .attributes) {
            _.depth_stack.append(_.allocator, DepthData {
                start: 0,
                end: 0,
                has_children: false,
            }) catch return XmlWriterError.OutOfMemory;
        }

        _.state = .document;
    }

    /// Writes a formatted text node using `std.fmt` formatting.
    ///
    /// `<` characters in the formatted output are escaped to `&lt;`.
    pub fn writeTextFmt(*_, comptime fmt: []const u8, args: anytype): XmlWriterError!void {
        const rendered = std.fmt.allocPrint(_.allocator, fmt, args) catch return XmlWriterError.OutOfMemory;
        defer { unsafe { _.allocator.free(rendered); } }
        try _.writeText(rendered);
    }

    /// Escapes `<` to `&lt;` in text written starting at byte offset `start_offset`.
    fn escapeText(*_, start_offset: usize): XmlWriterError!void {
        let start = start_offset;
        while (start < _.buf.items.len) {
            if (idx := std.mem.indexOfScalar(u8, _.buf.items[start..], '<')) {
                const i = start + idx;
                _.buf.replaceRange(_.allocator, i, 1, "&lt;") catch return XmlWriterError.OutOfMemory;
                start = i + 4;
            } else {
                break;
            }
        }
    }

    /// Closes the most recently opened element.
    ///
    /// Writes `/>` for childless elements, or `</tag-name>` when the element has
    /// children or text content.
    pub fn endElement(*_): XmlWriterError!void {
        if (_.depth_stack.items.len > 0) {
            const top = _.depth_stack.pop().?;
            if (top.has_children) {
                if (!_.preserve_whitespaces) {
                    try _.writeNewLine();
                    try _.writeNodeIndent();
                }

                try _.pushStr("</");

                let i = top.start;
                while (i < top.end) {
                    const b = _.buf.items[i];
                    try _.pushByte(b);
                    i += 1;
                }

                try _.pushByte('>');
            } else {
                try _.pushStr("/>");
            }
        }

        _.state = .document;
    }

    /// Closes all open elements, writes the trailing newline (if indented), validates
    /// UTF-8, and returns the owned XML byte slice.
    ///
    /// The caller owns the returned slice and must free it with `allocator.free()`.
    pub fn endDocument(*_): XmlWriterError![]u8 {
        while (_.depth_stack.items.len > 0) {
            try _.endElement();
        }

        try _.writeNewLine();

        if (!std.unicode.utf8ValidateSlice(_.buf.items)) {
            return XmlWriterError.InvalidUtf8;
        }

        _.depth_stack.deinit(_.allocator);
        _.depth_stack = .empty;
        return _.buf.toOwnedSlice(_.allocator) catch return XmlWriterError.OutOfMemory;
    }

    fn pushByte(*_, c: u8): XmlWriterError!void {
        _.buf.append(_.allocator, c) catch return XmlWriterError.OutOfMemory;
    }

    fn pushStr(*_, text: []const u8): XmlWriterError!void {
        _.buf.appendSlice(_.allocator, text) catch return XmlWriterError.OutOfMemory;
    }

    fn getQuoteChar(): u8 {
        return if (_.opt.use_single_quote) '\'' else '"';
    }

    fn writeQuote(*_): XmlWriterError!void {
        try _.pushByte(_.getQuoteChar());
    }

    fn writeOpenElement(*_): XmlWriterError!void {
        const len = _.depth_stack.items.len;
        if (len > 0) {
            _.depth_stack.items[len - 1].has_children = true;
            try _.pushByte('>');
            _.state = .document;
        }
    }

    fn writeNodeIndent(*_): XmlWriterError!void {
        try _.writeIndent(_.depth_stack.items.len, _.opt.indent);
    }

    fn writeIndent(*_, d: usize, indent: Indent): XmlWriterError!void {
        if (indent.isNone() || _.preserve_whitespaces) {
            return;
        }

        for (i of 0..d) {
            * = i;
            switch (indent) {
                .none => {},
                .spaces => |n| {
                    for (j of 0..n) {
                        * = j;
                        try _.pushByte(' ');
                    }
                },
                .tabs => try _.pushByte('\t'),
            }
        }
    }

    fn writeNewLine(*_): XmlWriterError!void {
        if (!_.opt.indent.isNone() && !_.preserve_whitespaces) {
            try _.pushByte('\n');
        }
    }
}
