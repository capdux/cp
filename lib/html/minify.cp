// lib/html/minify.cp
// Pure-CP HTML Minifier (replaces gulp-htmlmin / html-minifier-terser)
// Supports whitespace collapse, comment removal, raw-text preservation (<pre>, <code>, <textarea>, <script>, <style>),
// boolean attribute normalization, and empty `href=""` -> `href="javascript:;"` rewriting.

const std = @import("std");

pub struct HtmlMinifyOptions {
    pub collapse_whitespace: bool = true,
    pub remove_comments: bool = true,
    pub keep_conditional_comments: bool = true,
    pub fix_empty_href: bool = false,
    pub remove_attribute_whitespace: bool = true,

    pub static fn default(): HtmlMinifyOptions {
        return HtmlMinifyOptions{};
    }

    pub static fn aggressive(): HtmlMinifyOptions {
        return HtmlMinifyOptions{
            .collapse_whitespace = true,
            .remove_comments = true,
            .keep_conditional_comments = false,
            .fix_empty_href = true,
            .remove_attribute_whitespace = true,
        };
    }
}

pub struct HtmlMinifyStats {
    pub input_bytes: usize,
    pub output_bytes: usize,
    pub comments_removed: usize,

    pub fn savedBytes(): usize {
        if (_.input_bytes <= _.output_bytes) return 0;
        return _.input_bytes - _.output_bytes;
    }
}

pub struct HtmlMinifyResult {
    pub html: []u8,
    pub stats: HtmlMinifyStats,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        allocator.free(_.html);
        _.html = "";
    }
}

/// Minify an HTML document string and return the minified HTML bytes.
pub fn minifyHtml(allocator: std.mem.Allocator, html_src: []const u8, opts: HtmlMinifyOptions): ![]u8 {
    const res = try minifyHtmlWithStats(allocator, html_src, opts);
    return res.html;
}

/// Minify an HTML document string and return both the minified output and compression statistics.
pub fn minifyHtmlWithStats(allocator: std.mem.Allocator, html_src: []const u8, opts: HtmlMinifyOptions): !HtmlMinifyResult {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);

    let comments_removed: usize = 0;
    let i: usize = 0;
    let raw_tag: []const u8 = "";

    while (i < html_src.len) {
        // Inside raw-text / whitespace-sensitive tags (`<pre>`, `<code>`, `<textarea>`, `<script>`, `<style>`)
        if (raw_tag.len > 0) {
            if (end_idx := findClosingTag(html_src, i, raw_tag)) {
                try out.appendSlice(allocator, html_src[i..end_idx]);
                i = end_idx;
                raw_tag = "";
                continue;
            }
            try out.appendSlice(allocator, html_src[i..]);
            break;
        }

        // 1. HTML comment `<!-- ... -->`
        if (std.mem.startsWith(u8, html_src[i..], "<!--")) {
            const close_c = std.mem.indexOfPos(u8, html_src, i + 4, "-->") orelse (html_src.len - 3);
            const end_pos = if (close_c + 3 <= html_src.len) close_c + 3 else html_src.len;
            const is_cond = std.mem.startsWith(u8, html_src[i..], "<!--[if");
            if (!opts.remove_comments or (opts.keep_conditional_comments and is_cond)) {
                try out.appendSlice(allocator, html_src[i..end_pos]);
            } else {
                comments_removed += 1;
            }
            i = end_pos;
            continue;
        }

        // 2. HTML Tag `<...>`
        if (html_src[i] == '<') {
            const close_gt = findTagClose(html_src, i + 1) orelse html_src.len;
            const tag_end = if (close_gt < html_src.len) close_gt + 1 else html_src.len;
            const raw_slice = html_src[i..tag_end];

            // Detect opening of whitespace-preserving tag
            if (raw_slice.len >= 3 and raw_slice[1] != '/' and raw_slice[1] != '!') {
                const tname = extractTagName(raw_slice);
                if (!isSelfClosingTag(raw_slice)) {
                    if (canon := matchPreserveWhitespaceTag(tname)) {
                        raw_tag = canon;
                    }
                }
            }

            try emitMinifiedTag(allocator, raw_slice, opts, &out);
            i = tag_end;
            continue;
        }

        // 3. Text node
        const next_lt = std.mem.indexOfScalarPos(u8, html_src, i, '<') orelse html_src.len;
        const text = html_src[i..next_lt];
        if (opts.collapse_whitespace) {
            try appendCollapsedText(allocator, text, &out);
        } else {
            try out.appendSlice(allocator, text);
        }
        i = next_lt;
    }

    const final_html = try out.toOwnedSlice(allocator);
    return HtmlMinifyResult{
        .html = final_html,
        .stats = HtmlMinifyStats{
            .input_bytes = html_src.len,
            .output_bytes = final_html.len,
            .comments_removed = comments_removed,
        },
    };
}

fn emitMinifiedTag(
    allocator: std.mem.Allocator,
    tag: []const u8,
    opts: HtmlMinifyOptions,
    out: *std.ArrayListUnmanaged(u8),
): !void {
    if (!opts.remove_attribute_whitespace and !opts.fix_empty_href) {
        try out.appendSlice(allocator, tag);
        return;
    }

    let i: usize = 0;
    let in_q: u8 = 0;
    while (i < tag.len) {
        const ch = tag[i];
        if (in_q != 0) {
            try out.append(allocator, ch);
            if (ch == in_q) in_q = 0;
            i += 1;
            continue;
        }
        if (opts.fix_empty_href and startsWithIgnoreCase(tag[i..], "href")) {
            let p = i + 4;
            while (p < tag.len and isWs(tag[p])) p += 1;
            if (p < tag.len and tag[p] == '=') {
                p += 1;
                while (p < tag.len and isWs(tag[p])) p += 1;
                if (p < tag.len and (tag[p] == '"' or tag[p] == '\'')) {
                    const q = tag[p];
                    let q2 = p + 1;
                    while (q2 < tag.len and isWs(tag[q2])) q2 += 1;
                    if (q2 < tag.len and tag[q2] == q) {
                        try out.appendSlice(allocator, "href=\"javascript:;\"");
                        i = q2 + 1;
                        continue;
                    }
                }
            }
        }
        if (ch == '"' or ch == '\'') {
            in_q = ch;
            try out.append(allocator, ch);
            i += 1;
            continue;
        }
        if (isWs(ch)) {
            while (i < tag.len and isWs(tag[i])) i += 1;
            const prev = if (out.items.len > 0) out.items[out.items.len - 1] else 0;
            const next = if (i < tag.len) tag[i] else 0;
            if (prev != '<' and prev != '=' and next != '>' and next != '=' and next != '/') {
                try out.append(allocator, ' ');
            }
            continue;
        }
        try out.append(allocator, ch);
        i += 1;
    }
}

fn appendCollapsedText(allocator: std.mem.Allocator, text: []const u8, out: *std.ArrayListUnmanaged(u8)): !void {
    // Check if text is pure whitespace between tags
    let all_ws = true;
    let k: usize = 0;
    while (k < text.len) {
        if (!isWs(text[k])) {
            all_ws = false;
            break;
        }
        k += 1;
    }
    if (all_ws) {
        // Drop pure inter-tag indentation/newlines; keep a single space only if no newline was present.
        const has_nl = std.mem.indexOfScalar(u8, text, '\n') != null or std.mem.indexOfScalar(u8, text, '\r') != null;
        if (!has_nl and text.len > 0 and out.items.len > 0 and out.items[out.items.len - 1] != ' ') {
            try out.append(allocator, ' ');
        }
        return;
    }

    let i: usize = 0;
    let in_ws = false;
    while (i < text.len) {
        if (isWs(text[i])) {
            if (!in_ws) {
                try out.append(allocator, ' ');
                in_ws = true;
            }
        } else {
            try out.append(allocator, text[i]);
            in_ws = false;
        }
        i += 1;
    }
}

fn findTagClose(src: []const u8, start: usize): usize? {
    let i = start;
    let in_q: u8 = 0;
    while (i < src.len) {
        const ch = src[i];
        if (in_q != 0) {
            if (ch == in_q) in_q = 0;
        } else if (ch == '"' or ch == '\'') {
            in_q = ch;
        } else if (ch == '>') {
            return i;
        }
        i += 1;
    }
    return null;
}

fn extractTagName(tag: []const u8): []const u8 {
    let i: usize = 1;
    while (i < tag.len and isWs(tag[i])) i += 1;
    const start = i;
    while (i < tag.len and !isWs(tag[i]) and tag[i] != '>' and tag[i] != '/') i += 1;
    return tag[start..i];
}

fn isSelfClosingTag(tag: []const u8): bool {
    return tag.len >= 2 and tag[tag.len - 2] == '/';
}

fn matchPreserveWhitespaceTag(name: []const u8): ([]const u8)? {
    if (eqlIgnoreCase(name, "pre")) return "pre";
    if (eqlIgnoreCase(name, "code")) return "code";
    if (eqlIgnoreCase(name, "textarea")) return "textarea";
    if (eqlIgnoreCase(name, "script")) return "script";
    if (eqlIgnoreCase(name, "style")) return "style";
    return null;
}

fn findClosingTag(src: []const u8, start: usize, tag_name: []const u8): usize? {
    let i = start;
    while (i + 2 + tag_name.len < src.len) {
        if (src[i] == '<' and src[i + 1] == '/') {
            if (startsWithIgnoreCase(src[i + 2 ..], tag_name)) {
                const after = i + 2 + tag_name.len;
                if (after < src.len and (isWs(src[after]) or src[after] == '>')) {
                    return i;
                }
            }
        }
        i += 1;
    }
    return null;
}

fn isWs(c: u8): bool {
    return c == ' ' or c == '\t' or c == '\r' or c == '\n';
}

fn toLower(c: u8): u8 {
    if (c >= 'A' and c <= 'Z') return c + 32;
    return c;
}

fn eqlIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (toLower(a[i]) != toLower(b[i])) return false;
        i += 1;
    }
    return true;
}

fn startsWithIgnoreCase(s: []const u8, prefix: []const u8): bool {
    if (s.len < prefix.len) return false;
    return eqlIgnoreCase(s[0..prefix.len], prefix);
}
