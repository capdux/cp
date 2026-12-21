// lib/css/purge.cp
// Pure-CP Unused CSS Tree-Shaker (PurgeCSS equivalent)
// Extracts used class names, IDs, and HTML tag names from HTML/JS/TS/CP sources and prunes unused CSS rules
// while preserving `@keyframes`, `@font-face`, `:root`, wildcard `*`, and safelist patterns.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

pub struct CssPurgeOptions {
    pub safelist: []const []const u8 = EMPTY_STRS,
    pub safelist_prefixes: []const []const u8 = EMPTY_STRS,
    pub keep_keyframes: bool = true,
    pub keep_font_face: bool = true,
    pub keep_root: bool = true,
    pub keep_tag_selectors: bool = true,

    pub static fn default(): CssPurgeOptions {
        return CssPurgeOptions{};
    }
}

const EMPTY_STRS_BACKING: [1][]const u8 = .{""};
const EMPTY_STRS: []const []const u8 = EMPTY_STRS_BACKING[0..0];

/// Collected set of `.class`, `#id`, and `<tag>` tokens referenced by HTML/JS/CP sources.
pub struct UsedSymbols {
    pub allocator: std.mem.Allocator,
    pub classes: ManagedVec<[]u8>,
    pub ids: ManagedVec<[]u8>,
    pub tags: ManagedVec<[]u8>,

    pub static fn init(allocator: std.mem.Allocator): UsedSymbols {
        return UsedSymbols{
            .allocator = allocator,
            .classes = ManagedVec<[]u8>.init(allocator),
            .ids = ManagedVec<[]u8>.init(allocator),
            .tags = ManagedVec<[]u8>.init(allocator),
        };
    }

    pub fn deinit(*_) {
        freeSliceList(_.allocator, &_.classes);
        freeSliceList(_.allocator, &_.ids);
        freeSliceList(_.allocator, &_.tags);
    }

    pub fn addClass(*_, name: []const u8): !void {
        if (name.len == 0 or _.hasClass(name)) return;
        const dup = try unsafe { _.allocator.dupe(u8, name) };
        _.classes.push(dup) catch return error.OutOfMemory;
    }

    pub fn addId(*_, name: []const u8): !void {
        if (name.len == 0 or _.hasId(name)) return;
        const dup = try unsafe { _.allocator.dupe(u8, name) };
        _.ids.push(dup) catch return error.OutOfMemory;
    }

    pub fn addTag(*_, name: []const u8): !void {
        if (name.len == 0) return;
        let low = try unsafe { _.allocator.alloc(u8, name.len) };
        let i: usize = 0;
        while (i < name.len) {
            low[i] = toLower(name[i]);
            i += 1;
        }
        if (_.hasTag(low)) {
            unsafe {
                _.allocator.free(low);
            }
            return;
        }
        _.tags.push(low) catch return error.OutOfMemory;
    }

    pub fn hasClass(name: []const u8): bool {
        return listContains(_.classes.items, name);
    }

    pub fn hasId(name: []const u8): bool {
        return listContains(_.ids.items, name);
    }

    pub fn hasTag(name: []const u8): bool {
        let i: usize = 0;
        while (i < _.tags.items.len) {
            if (eqlIgnoreCase(_.tags.items[i], name)) return true;
            i += 1;
        }
        return false;
    }

    /// Scan an HTML document for `<tag>`, `class="..."`, and `id="..."` tokens.
    pub fn scanHtml(*_, html: []const u8): !void {
        let i: usize = 0;
        while (i < html.len) {
            if (html[i] == '<' and i + 1 < html.len and html[i + 1] != '/' and html[i + 1] != '!') {
                let tstart = i + 1;
                while (tstart < html.len and isWs(html[tstart])) tstart += 1;
                let tend = tstart;
                while (tend < html.len and isIdentChar(html[tend])) tend += 1;
                if (tend > tstart) try _.addTag(html[tstart..tend]);

                const close_gt = std.mem.indexOfScalarPos(u8, html, tend, '>') orelse html.len;
                const attrs = html[tend..close_gt];
                try _.scanAttrString(attrs, "class", true);
                try _.scanAttrString(attrs, "id", false);
                i = if (close_gt < html.len) close_gt + 1 else html.len;
                continue;
            }
            i += 1;
        }
    }

    /// Scan JS/TS/CP source text for class tokens inside quoted strings (`"btn-primary flex"`).
    pub fn scanScript(*_, script: []const u8): !void {
        let i: usize = 0;
        while (i < script.len) {
            const ch = script[i];
            if (ch == '"' or ch == '\'' or ch == '`') {
                const q = ch;
                let j = i + 1;
                while (j < script.len) {
                    if (script[j] == '\\' and j + 1 < script.len) {
                        j += 2;
                        continue;
                    }
                    if (script[j] == q) break;
                    j += 1;
                }
                const lit = script[i + 1 .. j];
                try _.addWhitespaceTokensAsClasses(lit);
                i = if (j < script.len) j + 1 else script.len;
                continue;
            }
            i += 1;
        }
    }

    fn scanAttrString(*_, attrs: []const u8, attr_name: []const u8, is_class: bool): !void {
        let pos: usize = 0;
        while (pos + attr_name.len < attrs.len) {
            if (startsWithIgnoreCase(attrs[pos..], attr_name) and (pos == 0 or isWs(attrs[pos - 1]))) {
                let p = pos + attr_name.len;
                while (p < attrs.len and isWs(attrs[p])) p += 1;
                if (p < attrs.len and attrs[p] == '=') {
                    p += 1;
                    while (p < attrs.len and isWs(attrs[p])) p += 1;
                    if (p < attrs.len and (attrs[p] == '"' or attrs[p] == '\'')) {
                        const q = attrs[p];
                        const q2 = std.mem.indexOfScalarPos(u8, attrs, p + 1, q) orelse attrs.len;
                        const val = attrs[p + 1 .. q2];
                        if (is_class) {
                            try _.addWhitespaceTokensAsClasses(val);
                        } else {
                            try _.addId(std.mem.trim(u8, val, " \t\r\n"));
                        }
                        pos = if (q2 < attrs.len) q2 + 1 else attrs.len;
                        continue;
                    }
                }
            }
            pos += 1;
        }
    }

    fn addWhitespaceTokensAsClasses(*_, s: []const u8): !void {
        let i: usize = 0;
        while (i < s.len) {
            while (i < s.len and isWs(s[i])) i += 1;
            const start = i;
            while (i < s.len and !isWs(s[i])) i += 1;
            if (i > start) {
                const tok = s[start..i];
                if (isPlausibleClassToken(tok)) {
                    try _.addClass(tok);
                }
            }
        }
    }
}

pub struct PurgeResult {
    pub css: []u8,
    pub rules_total: usize,
    pub rules_kept: usize,
    pub rules_removed: usize,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe {
            allocator.free(_.css);
        }
        _.css = "";
    }
}

/// Purge unused CSS rules from `css_src` against a pre-collected `UsedSymbols` set.
pub fn purgeCss(
    allocator: std.mem.Allocator,
    css_src: []const u8,
    used: *const UsedSymbols,
    opts: CssPurgeOptions,
): !PurgeResult {
    let out = OwnedBytes.init(allocator);
    errdefer out.deinit();

    let total: usize = 0;
    let kept: usize = 0;
    let removed: usize = 0;

    try purgeBlock(allocator, css_src, used, opts, &out, &total, &kept, &removed);

    return PurgeResult{
        .css = out.toOwnedSlice() catch return error.OutOfMemory,
        .rules_total = total,
        .rules_kept = kept,
        .rules_removed = removed,
    };
}

/// Convenience helper: extract symbols from HTML & script slices and purge `css_src` in one call.
pub fn purgeCssFromSources(
    allocator: std.mem.Allocator,
    css_src: []const u8,
    html_sources: []const []const u8,
    script_sources: []const []const u8,
    opts: CssPurgeOptions,
): !PurgeResult {
    let used = UsedSymbols.init(allocator);
    defer used.deinit();

    let i: usize = 0;
    while (i < html_sources.len) {
        try used.scanHtml(html_sources[i]);
        i += 1;
    }
    let j: usize = 0;
    while (j < script_sources.len) {
        try used.scanScript(script_sources[j]);
        j += 1;
    }
    return purgeCss(allocator, css_src, &used, opts);
}

fn purgeBlock(
    allocator: std.mem.Allocator,
    css: []const u8,
    used: *const UsedSymbols,
    opts: CssPurgeOptions,
    out: *OwnedBytes,
    total: *usize,
    kept: *usize,
    removed: *usize,
): anyerror!void {
    let i: usize = 0;
    while (i < css.len) {
        i = skipWsAndComments(css, i);
        if (i >= css.len) break;

        // Top-level at-rule statement without block (`@charset`, `@import`, `@layer a, b;`)
        const next_brace = std.mem.indexOfScalarPos(u8, css, i, '{');
        const next_semi = std.mem.indexOfScalarPos(u8, css, i, ';');
        if (css[i] == '@' and next_semi != null and (next_brace == null or next_semi.? < next_brace.?)) {
            const end_s = next_semi.? + 1;
            out.appendSlice(css[i..end_s]) catch return error.OutOfMemory;
            out.appendByte('\n') catch return error.OutOfMemory;
            i = end_s;
            continue;
        }

        const open_b = next_brace orelse break;
        const close_b = findMatchingBrace(css, open_b) orelse css.len;
        const header = std.mem.trim(u8, css[i..open_b], " \t\r\n");
        const body = css[open_b + 1 .. close_b];

        if (header.len > 0 and header[0] == '@') {
            if (std.mem.startsWith(u8, header, "@keyframes") or std.mem.startsWith(u8, header, "@-webkit-keyframes")) {
                total.* += 1;
                if (opts.keep_keyframes) {
                    out.appendSlice(header) catch return error.OutOfMemory;
                    out.appendSlice(" {") catch return error.OutOfMemory;
                    out.appendSlice(body) catch return error.OutOfMemory;
                    out.appendSlice("}\n") catch return error.OutOfMemory;
                    kept.* += 1;
                } else {
                    removed.* += 1;
                }
            } else if (std.mem.startsWith(u8, header, "@font-face")) {
                total.* += 1;
                if (opts.keep_font_face) {
                    out.appendSlice(header) catch return error.OutOfMemory;
                    out.appendSlice(" {") catch return error.OutOfMemory;
                    out.appendSlice(body) catch return error.OutOfMemory;
                    out.appendSlice("}\n") catch return error.OutOfMemory;
                    kept.* += 1;
                } else {
                    removed.* += 1;
                }
            } else {
                // Nested rule container (`@media`, `@supports`, `@layer`)
                let inner = OwnedBytes.init(allocator);
                defer inner.deinit();
                try purgeBlock(allocator, body, used, opts, &inner, total, kept, removed);
                if (inner.items.len > 0) {
                    out.appendSlice(header) catch return error.OutOfMemory;
                    out.appendSlice(" {\n") catch return error.OutOfMemory;
                    out.appendSlice(inner.items) catch return error.OutOfMemory;
                    out.appendSlice("}\n") catch return error.OutOfMemory;
                }
            }
        } else {
            // Standard selector list rule
            total.* += 1;
            const kept_sels = try filterSelectorList(allocator, header, used, opts);
            defer {
                unsafe {
                    allocator.free(kept_sels);
                }
            }
            if (kept_sels.len > 0) {
                out.appendSlice(kept_sels) catch return error.OutOfMemory;
                out.appendSlice(" {") catch return error.OutOfMemory;
                out.appendSlice(body) catch return error.OutOfMemory;
                out.appendSlice("}\n") catch return error.OutOfMemory;
                kept.* += 1;
            } else {
                removed.* += 1;
            }
        }

        i = if (close_b < css.len) close_b + 1 else css.len;
    }
}

fn filterSelectorList(
    allocator: std.mem.Allocator,
    selector_list: []const u8,
    used: *const UsedSymbols,
    opts: CssPurgeOptions,
): ![]u8 {
    let out = OwnedBytes.init(allocator);
    errdefer out.deinit();

    let pos: usize = 0;
    let count: usize = 0;
    while (pos < selector_list.len) {
        const comma = std.mem.indexOfScalarPos(u8, selector_list, pos, ',') orelse selector_list.len;
        const sel = std.mem.trim(u8, selector_list[pos..comma], " \t\r\n");
        if (sel.len > 0 and isSelectorUsed(sel, used, opts)) {
            if (count > 0) out.appendSlice(", ") catch return error.OutOfMemory;
            out.appendSlice(sel) catch return error.OutOfMemory;
            count += 1;
        }
        pos = if (comma < selector_list.len) comma + 1 else selector_list.len;
    }
    return out.toOwnedSlice() catch return error.OutOfMemory;
}

/// Evaluate whether a single CSS selector is kept given `used` symbols and `opts`.
pub fn isSelectorUsed(selector: []const u8, used: *const UsedSymbols, opts: CssPurgeOptions): bool {
    if (std.mem.eql(u8, selector, "*")) return true;
    if (opts.keep_root and (std.mem.indexOf(u8, selector, ":root") != null or std.mem.eql(u8, selector, "html") or std.mem.eql(u8, selector, "body"))) {
        return true;
    }

    let has_class_or_id = false;
    let i: usize = 0;
    while (i < selector.len) {
        const ch = selector[i];
        if (ch == '.') {
            has_class_or_id = true;
            const start = i + 1;
            let end = start;
            while (end < selector.len) {
                if (selector[end] == '\\' and end + 1 < selector.len) {
                    end += 2;
                    continue;
                }
                if (!isSelectorIdentChar(selector[end])) break;
                end += 1;
            }
            const cname = selector[start..end];
            if (cname.len > 0 and !isSafelisted(cname, opts) and !used.hasClass(cname)) {
                return false;
            }
            i = end;
            continue;
        }
        if (ch == '#') {
            has_class_or_id = true;
            const start = i + 1;
            let end = start;
            while (end < selector.len and isSelectorIdentChar(selector[end])) end += 1;
            const id_name = selector[start..end];
            if (id_name.len > 0 and !isSafelisted(id_name, opts) and !used.hasId(id_name)) {
                return false;
            }
            i = end;
            continue;
        }
        i += 1;
    }

    if (has_class_or_id) return true;
    if (opts.keep_tag_selectors) return true;
    // Check tag name at start of selector
    let tend: usize = 0;
    while (tend < selector.len and isIdentChar(selector[tend])) tend += 1;
    if (tend > 0) return used.hasTag(selector[0..tend]);
    return true;
}

fn isSafelisted(token: []const u8, opts: CssPurgeOptions): bool {
    let i: usize = 0;
    while (i < opts.safelist.len) {
        if (std.mem.eql(u8, token, opts.safelist[i])) return true;
        i += 1;
    }
    let j: usize = 0;
    while (j < opts.safelist_prefixes.len) {
        if (std.mem.startsWith(u8, token, opts.safelist_prefixes[j])) return true;
        j += 1;
    }
    return false;
}

fn freeSliceList(allocator: std.mem.Allocator, list: *ManagedVec<[]u8>) {
    let i: usize = 0;
    while (i < list.items.len) {
        unsafe {
            allocator.free(list.items[i]);
        }
        i += 1;
    }
    list.deinit();
}

fn listContains(items: []const []u8, target: []const u8): bool {
    let i: usize = 0;
    while (i < items.len) {
        if (std.mem.eql(u8, items[i], target)) return true;
        i += 1;
    }
    return false;
}

fn skipWsAndComments(s: []const u8, start: usize): usize {
    let i = start;
    while (i < s.len) {
        if (isWs(s[i])) {
            i += 1;
            continue;
        }
        if (i + 1 < s.len and s[i] == '/' and s[i + 1] == '*') {
            const c = std.mem.indexOfPos(u8, s, i + 2, "*/") orelse (s.len - 2);
            i = if (c + 2 <= s.len) c + 2 else s.len;
            continue;
        }
        break;
    }
    return i;
}

fn findMatchingBrace(s: []const u8, open_idx: usize): usize? {
    let depth: usize = 0;
    let i = open_idx;
    while (i < s.len) {
        if (s[i] == '{') {
            depth += 1;
        } else if (s[i] == '}') {
            depth -= 1;
            if (depth == 0) return i;
        }
        i += 1;
    }
    return null;
}

fn isPlausibleClassToken(tok: []const u8): bool {
    if (tok.len == 0 or tok.len > 128) return false;
    const c0 = tok[0];
    return (c0 >= 'a' and c0 <= 'z') or (c0 >= 'A' and c0 <= 'Z') or c0 == '_' or c0 == '-' or c0 == '!';
}

fn isSelectorIdentChar(c: u8): bool {
    return isIdentChar(c) or c == ':' or c == '[' or c == ']' or c == '/' or c == '%';
}

fn isIdentChar(c: u8): bool {
    return (c >= 'a' and c <= 'z') or (c >= 'A' and c <= 'Z') or (c >= '0' and c <= '9') or c == '-' or c == '_';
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
