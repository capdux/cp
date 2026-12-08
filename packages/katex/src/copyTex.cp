// KaTeX Copy-TeX Utility (extract original LaTeX annotations from rendered KaTeX HTML/MathML)
// Ported from contrib/copy-tex/katex2tex.ts
const std = @import("std");

pub struct CopyDelimiters {
    inlineLeft: []const u8 = "$",
    inlineRight: []const u8 = "$",
    displayLeft: []const u8 = "$$",
    displayRight: []const u8 = "$$",
}

pub const DEFAULT_COPY_DELIMITERS = CopyDelimiters{};

pub struct ExtractedAnnotation {
    tex: []const u8,
    isDisplay: bool,
    startOffset: usize,
    endOffset: usize,
}

const ANN_OPEN: []const u8 = "<annotation encoding=\"application/x-tex\">";
const ANN_CLOSE: []const u8 = "</annotation>";

/// Unescape basic XML/HTML entities inside a `<annotation encoding="application/x-tex">` body.
pub fn unescapeHtmlEntities(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == '&') {
            if (std.mem.startsWith(u8, input[i..], "&amp;")) {
                try out.append(allocator, '&');
                i += 5;
                continue;
            }
            if (std.mem.startsWith(u8, input[i..], "&lt;")) {
                try out.append(allocator, '<');
                i += 4;
                continue;
            }
            if (std.mem.startsWith(u8, input[i..], "&gt;")) {
                try out.append(allocator, '>');
                i += 4;
                continue;
            }
            if (std.mem.startsWith(u8, input[i..], "&quot;")) {
                try out.append(allocator, '"');
                i += 6;
                continue;
            }
            if (std.mem.startsWith(u8, input[i..], "&#x27;")) {
                try out.append(allocator, '\'');
                i += 6;
                continue;
            }
        }
        try out.append(allocator, input[i]);
        i += 1;
    }

    return try out.toOwnedSlice(allocator);
}

/// Extract the first `<annotation encoding="application/x-tex">...</annotation>` payload from rendered KaTeX markup.
pub fn extractFirstTexAnnotation(allocator: std.mem.Allocator, html: []const u8): !([]u8)? {
    const startOpt = std.mem.indexOf(u8, html, ANN_OPEN);
    if (startOpt == null) return null;
    const bodyStart = startOpt.? + ANN_OPEN.len;
    const endOpt = std.mem.indexOfPos(u8, html, bodyStart, ANN_CLOSE);
    if (endOpt == null) return null;
    return try unescapeHtmlEntities(allocator, html[bodyStart..endOpt.?]);
}

/// Find all `<annotation encoding="application/x-tex">` spans in rendered HTML.
pub fn findAllTexAnnotations(allocator: std.mem.Allocator, html: []const u8): ![]ExtractedAnnotation {
    let out = std.ArrayListUnmanaged(ExtractedAnnotation).empty;
    errdefer out.deinit(allocator);

    let pos: usize = 0;
    while (pos < html.len) {
        const startOpt = std.mem.indexOfPos(u8, html, pos, ANN_OPEN);
        if (startOpt == null) break;
        const openIdx = startOpt.?;
        const bodyStart = openIdx + ANN_OPEN.len;
        const endOpt = std.mem.indexOfPos(u8, html, bodyStart, ANN_CLOSE);
        if (endOpt == null) break;
        const closeIdx = endOpt.?;

        // Check if preceded by display="block" in nearby <math ...> tag
        const lookbackStart = if (openIdx > 160) openIdx - 160 else 0;
        const isDisplay = std.mem.indexOf(u8, html[lookbackStart..openIdx], "display=\"block\"") != null;

        try out.append(allocator, ExtractedAnnotation{
            tex: html[bodyStart..closeIdx],
            isDisplay: isDisplay,
            startOffset: openIdx,
            endOffset: closeIdx + ANN_CLOSE.len,
        });
        pos = closeIdx + ANN_CLOSE.len;
    }

    return try out.toOwnedSlice(allocator);
}

/// Convert rendered KaTeX HTML containing `.katex-mathml` annotations back into delimited LaTeX text.
pub fn katexHtmlToTex(
    allocator: std.mem.Allocator,
    html: []const u8,
    delims: CopyDelimiters,
): ![]u8 {
    const anns = try findAllTexAnnotations(allocator, html);
    defer allocator.free(anns);

    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < anns.len) {
        if (i > 0) try out.append(allocator, ' ');
        const ann = anns[i];
        const unesc = try unescapeHtmlEntities(allocator, ann.tex);
        defer allocator.free(unesc);
        if (ann.isDisplay) {
            try out.appendSlice(allocator, delims.displayLeft);
            try out.appendSlice(allocator, unesc);
            try out.appendSlice(allocator, delims.displayRight);
        } else {
            try out.appendSlice(allocator, delims.inlineLeft);
            try out.appendSlice(allocator, unesc);
            try out.appendSlice(allocator, delims.inlineRight);
        }
        i += 1;
    }

    return try out.toOwnedSlice(allocator);
}
