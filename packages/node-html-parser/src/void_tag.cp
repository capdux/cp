// Void element handling and HTML5 implicit tag-closing rules for node-html-parser.
// Mirrors upstream `src/void-tag.ts` and closing tables in `src/nodes/html.ts`.
const std = @import("std");

pub const DEFAULT_VOID_TAGS: [14][]const u8 = [
    "area", "base", "br", "col", "embed", "hr", "img",
    "input", "link", "meta", "param", "source", "track", "wbr",
];

pub const BLOCK_ELEMENTS: [30][]const u8 = [
    "h1", "h2", "h3", "h4", "h5", "h6", "header", "hgroup",
    "details", "dialog", "dd", "div", "dt",
    "fieldset", "figcaption", "figure", "footer", "form",
    "table", "td", "tr",
    "address", "article", "aside", "blockquote", "br", "hr", "li", "main", "nav",
];

pub const EXTRA_BLOCK_ELEMENTS: [4][]const u8 = ["ol", "p", "pre", "section"];

/// Void tag configuration and formatter mirroring `src/void-tag.ts`.
pub struct VoidTag {
    pub add_closing_slash: bool = false,
    pub custom_tags: ([]const []const u8)? = null,

    pub static fn default(): VoidTag {
        return .{};
    }

    pub fn isVoidElement(tag: []const u8): bool {
        if (tags := _.custom_tags) {
            for (t of tags) {
                if (std.ascii.eqlIgnoreCase(t, tag)) return true;
            }
            return false;
        }
        for (t of DEFAULT_VOID_TAGS) {
            if (std.ascii.eqlIgnoreCase(t, tag)) return true;
        }
        return false;
    }

    /// Format an element tag (either void `<tag attrs/>` or `<tag attrs>inner</tag>`).
    pub fn formatNode(
        alloc: std.mem.Allocator,
        tag: []const u8,
        attrs: []const u8,
        inner_html: []const u8,
    ): ![]u8 {
        if (_.isVoidElement(tag)) {
            if (_.add_closing_slash) {
                const need_space = attrs.len > 0 and attrs[attrs.len - 1] != ' ';
                const sep = if (need_space) " /" else "/";
                return try std.fmt.allocPrint(alloc, "<{s}{s}{s}>", .{ tag, attrs, sep });
            }
            return try std.fmt.allocPrint(alloc, "<{s}{s}>", .{ tag, attrs });
        }
        return try std.fmt.allocPrint(alloc, "<{s}{s}>{s}</{s}>", .{ tag, attrs, inner_html, tag });
    }
}

/// Return true if `tag` is an HTML block-level element used by `structuredText`.
pub fn isBlockElement(tag: []const u8): bool {
    if (std.ascii.eqlIgnoreCase(tag, "ul")) return true;
    for (b of BLOCK_ELEMENTS) {
        if (std.ascii.eqlIgnoreCase(b, tag)) return true;
    }
    for (b of EXTRA_BLOCK_ELEMENTS) {
        if (std.ascii.eqlIgnoreCase(b, tag)) return true;
    }
    return false;
}

/// Return true for raw-text elements (`script`, `style`) whose text is not entity-decoded.
pub fn isRawTextElement(tag: []const u8): bool {
    return std.ascii.eqlIgnoreCase(tag, "script") or std.ascii.eqlIgnoreCase(tag, "style");
}

/// HTML5 `kElementsClosedByOpening`: whether opening `next_tag` implicitly closes `open_tag`.
pub fn isClosedByOpening(open_tag: []const u8, next_tag: []const u8): bool {
    if (std.ascii.eqlIgnoreCase(open_tag, "li")) return std.ascii.eqlIgnoreCase(next_tag, "li");
    if (std.ascii.eqlIgnoreCase(open_tag, "p")) {
        return std.ascii.eqlIgnoreCase(next_tag, "p") or std.ascii.eqlIgnoreCase(next_tag, "div");
    }
    if (std.ascii.eqlIgnoreCase(open_tag, "b")) return std.ascii.eqlIgnoreCase(next_tag, "div");
    if (std.ascii.eqlIgnoreCase(open_tag, "td") or std.ascii.eqlIgnoreCase(open_tag, "th")) {
        return std.ascii.eqlIgnoreCase(next_tag, "td") or
            std.ascii.eqlIgnoreCase(next_tag, "th") or
            std.ascii.eqlIgnoreCase(next_tag, "tr");
    }
    if (std.ascii.eqlIgnoreCase(open_tag, "tr")) return std.ascii.eqlIgnoreCase(next_tag, "tr");
    if (std.ascii.eqlIgnoreCase(open_tag, "dt") or std.ascii.eqlIgnoreCase(open_tag, "dd")) {
        return std.ascii.eqlIgnoreCase(next_tag, "dt") or std.ascii.eqlIgnoreCase(next_tag, "dd");
    }
    if (std.ascii.eqlIgnoreCase(open_tag, "option")) {
        return std.ascii.eqlIgnoreCase(next_tag, "option") or std.ascii.eqlIgnoreCase(next_tag, "optgroup");
    }
    if (std.ascii.eqlIgnoreCase(open_tag, "optgroup")) return std.ascii.eqlIgnoreCase(next_tag, "optgroup");
    if (std.ascii.eqlIgnoreCase(open_tag, "thead") or std.ascii.eqlIgnoreCase(open_tag, "tbody")) {
        return std.ascii.eqlIgnoreCase(next_tag, "tbody") or std.ascii.eqlIgnoreCase(next_tag, "tfoot");
    }
    return false;
}

/// HTML5 `kElementsClosedByClosing`: whether closing `close_tag` implicitly closes `open_tag`.
pub fn isClosedByClosing(open_tag: []const u8, close_tag: []const u8): bool {
    if (std.ascii.eqlIgnoreCase(open_tag, "li")) {
        return std.ascii.eqlIgnoreCase(close_tag, "ul") or std.ascii.eqlIgnoreCase(close_tag, "ol");
    }
    if (std.ascii.eqlIgnoreCase(open_tag, "a") or std.ascii.eqlIgnoreCase(open_tag, "b") or
        std.ascii.eqlIgnoreCase(open_tag, "i") or std.ascii.eqlIgnoreCase(open_tag, "p"))
    {
        return std.ascii.eqlIgnoreCase(close_tag, "div");
    }
    if (std.ascii.eqlIgnoreCase(open_tag, "td") or std.ascii.eqlIgnoreCase(open_tag, "th")) {
        return std.ascii.eqlIgnoreCase(close_tag, "tr") or std.ascii.eqlIgnoreCase(close_tag, "table") or
            std.ascii.eqlIgnoreCase(close_tag, "thead") or std.ascii.eqlIgnoreCase(close_tag, "tbody") or
            std.ascii.eqlIgnoreCase(close_tag, "tfoot");
    }
    if (std.ascii.eqlIgnoreCase(open_tag, "tr")) {
        return std.ascii.eqlIgnoreCase(close_tag, "table") or std.ascii.eqlIgnoreCase(close_tag, "thead") or
            std.ascii.eqlIgnoreCase(close_tag, "tbody") or std.ascii.eqlIgnoreCase(close_tag, "tfoot");
    }
    if (std.ascii.eqlIgnoreCase(open_tag, "tbody") or std.ascii.eqlIgnoreCase(open_tag, "tfoot")) {
        return std.ascii.eqlIgnoreCase(close_tag, "table");
    }
    if (std.ascii.eqlIgnoreCase(open_tag, "dt") or std.ascii.eqlIgnoreCase(open_tag, "dd")) {
        return std.ascii.eqlIgnoreCase(close_tag, "dl") or std.ascii.eqlIgnoreCase(close_tag, "body") or
            std.ascii.eqlIgnoreCase(close_tag, "html");
    }
    if (std.ascii.eqlIgnoreCase(open_tag, "option")) {
        return std.ascii.eqlIgnoreCase(close_tag, "select") or std.ascii.eqlIgnoreCase(close_tag, "optgroup") or
            std.ascii.eqlIgnoreCase(close_tag, "datalist");
    }
    if (std.ascii.eqlIgnoreCase(open_tag, "optgroup")) {
        return std.ascii.eqlIgnoreCase(close_tag, "select");
    }
    return false;
}

/// HTML5 `kElementsClosedByClosingExcept`: closing parent closes `<p>` except for phrasing containers.
pub fn isClosedByClosingExceptP(close_tag: []const u8): bool {
    return std.ascii.eqlIgnoreCase(close_tag, "a") or
        std.ascii.eqlIgnoreCase(close_tag, "audio") or
        std.ascii.eqlIgnoreCase(close_tag, "del") or
        std.ascii.eqlIgnoreCase(close_tag, "ins") or
        std.ascii.eqlIgnoreCase(close_tag, "map") or
        std.ascii.eqlIgnoreCase(close_tag, "noscript") or
        std.ascii.eqlIgnoreCase(close_tag, "video");
}
