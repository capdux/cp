// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-html2md | Synced: 2026-12-03
// Core HTML/DOM to LLM-friendly Markdown converter engine.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import {
    DomTree,
    NodeKind,
    NO_NODE,
    strEq,
    eqIgnoreCase,
    startsWithIgnoreCase,
    trimHtmlSpaces,
    isHtmlSpace,
} from "./dom.cp";
import {
    isHiddenNode,
    isUnsafeHref,
    resolveUrl,
    isBlankText,
} from "./visibility.cp";
import {
    renderMathMlToLatex,
    isMathTexScript,
    renderMathTexScript,
    isMathContainer,
    renderMathContainer,
} from "./mathml.cp";
import {
    isPresentationalTable,
    extractTableSpec,
    sanitizeCellText,
    renderGfmTable,
} from "./table.cp";
import {
    resolveUrlNormalized,
    isHeadingAnchorNoise,
    isSamePageNoiseAnchor,
    collapseLinkLabel,
    mergeAdjacentDuplicateLinks,
} from "./anchors.cp";
import {
    extractImgSrc,
    renderPicture,
    renderEmbeddedMedia,
} from "./media.cp";
import {
    renderInputControl,
    renderSelectControl,
    renderTextareaControl,
    renderButtonControl,
    renderMeterOrProgress,
} from "./form.cp";
import {
    needsTableHtmlFallback,
    renderTableHtmlFallback,
} from "./html_fallback.cp";

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Html2MdOptions {
    /// Maximum DOM traversal depth (root = 0). Deeper nodes are omitted.
    pub max_depth: usize = 1000,
    /// Optional base URL used to resolve relative links and image sources.
    pub base_url: string? = null,
    /// Fallback language info string when a `<pre><code>` block specifies none.
    pub default_code_language: string? = null,
    /// Preserve whitespace inside inline `<code>` spans instead of collapsing it.
    pub preformatted_code: bool = false,
    /// Strip noisy/empty/anchor-only links (`#` or empty href) while keeping inner text.
    pub strip_empty_links: bool = true,
    /// Include Markdown images (`![alt](src)`).
    pub include_images: bool = true,
    /// Normalize trailing spaces and collapse excess blank lines in final output.
    pub normalize_whitespace: bool = true,
}

fn parseUint(s: string): usize? {
    const t = trimHtmlSpaces(s);
    if (t.len == 0) return null;
    let val: usize = 0;
    let i: usize = 0;
    while (i < t.len) : (i += 1) {
        const c = t[i];
        if (c < '0' || c > '9') return null;
        val = val * 10 + ((c - '0') as usize);
    }
    return val;
}

fn appendUsize(out: *OwnedBytes, value: usize): void ! std.mem.Allocator.Error {
    let buf: [24]u8 = [0; 24];
    let n = value;
    let idx: usize = buf.len;
    if (n == 0) {
        out.appendByte('0') catch return error.OutOfMemory;
        return;
    }
    while (n > 0) {
        idx -= 1;
        buf[idx] = ('0' as u8) + ((n % 10) as u8);
        n /= 10;
    }
    out.appendSlice(buf[idx..buf.len]) catch return error.OutOfMemory;
}

fn maxBacktickRun(s: string): usize {
    let best: usize = 0;
    let cur: usize = 0;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (s[i] == '`') {
            cur += 1;
            if (cur > best) best = cur;
        } else {
            cur = 0;
        }
    }
    return best;
}

fn maxTildeRun(s: string): usize {
    let best: usize = 0;
    let cur: usize = 0;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (s[i] == '~') {
            cur += 1;
            if (cur > best) best = cur;
        } else {
            cur = 0;
        }
    }
    return best;
}

fn containsByte(s: string, target: u8): bool {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (s[i] == target) return true;
    }
    return false;
}

fn extractLangFromClass(cls: string): string? {
    let i: usize = 0;
    while (i < cls.len) {
        while (i < cls.len && isHtmlSpace(cls[i])) : (i += 1) {}
        const start = i;
        while (i < cls.len && !isHtmlSpace(cls[i])) : (i += 1) {}
        if (i > start) {
            const tok = cls[start..i];
            if (startsWithIgnoreCase(tok, "language-") && tok.len > 9) {
                return tok[9..tok.len];
            }
            if (startsWithIgnoreCase(tok, "lang-") && tok.len > 5) {
                return tok[5..tok.len];
            }
            if (startsWithIgnoreCase(tok, "highlight-source-") && tok.len > 17) {
                return tok[17..tok.len];
            }
        }
    }
    return null;
}

fn detectCodeLanguage(tree: DomTree, pre_id: u32, code_id: u32, opts: Html2MdOptions): string? {
    if (code_id != NO_NODE) {
        if (cls := tree.getAttr(code_id, "class")) {
            if (lang := extractLangFromClass(cls)) return lang;
        }
        if (dl := tree.getAttr(code_id, "data-lang")) {
            const t = trimHtmlSpaces(dl);
            if (t.len > 0) return t;
        }
    }
    if (cls := tree.getAttr(pre_id, "class")) {
        if (lang := extractLangFromClass(cls)) return lang;
    }
    if (dl := tree.getAttr(pre_id, "data-lang")) {
        const t = trimHtmlSpaces(dl);
        if (t.len > 0) return t;
    }
    if (def_lang := opts.default_code_language) {
        // Markdown info string must end at first line ending
        let end: usize = 0;
        while (end < def_lang.len && def_lang[end] != '\n' && def_lang[end] != '\r') : (end += 1) {}
        const t = trimHtmlSpaces(def_lang[0..end]);
        if (t.len > 0) return t;
    }
    return null;
}

fn headingLevel(tag: string): u8 {
    if (tag.len == 2 && tag[0] == 'h' && tag[1] >= '1' && tag[1] <= '6') {
        return tag[1] - '0';
    }
    return 0;
}

fn appendCollapsedText(
    out: *OwnedBytes,
    text: string,
): void ! std.mem.Allocator.Error {
    let i: usize = 0;
    let prev_space = out.len > 0 && (out.items[out.len - 1] == ' ' || out.items[out.len - 1] == '\n');
    while (i < text.len) : (i += 1) {
        const c = text[i];
        if (isHtmlSpace(c)) {
            if (!prev_space && out.len > 0) {
                out.appendByte(' ') catch return error.OutOfMemory;
                prev_space = true;
            }
        } else {
            out.appendByte(c) catch return error.OutOfMemory;
            prev_space = false;
        }
    }
}

fn collectRawCodeText(
    tree: DomTree,
    node_id: u32,
    depth: usize,
    max_depth: usize,
    out: *OwnedBytes,
): void ! std.mem.Allocator.Error {
    if (depth >= max_depth) return;
    const n = tree.nodes.items[node_id as usize];
    if (n.kind == NodeKind.Text) {
        out.appendSlice(n.text) catch return error.OutOfMemory;
        return;
    }
    if (n.kind == NodeKind.Element) {
        if (isHiddenNode(tree, node_id)) return;
        if (strEq(n.tag, "br")) {
            out.appendByte('\n') catch return error.OutOfMemory;
            return;
        }
    }
    let child = n.first_child;
    while (child != NO_NODE) {
        collectRawCodeText(tree, child, depth + 1, max_depth, out)?;
        child = tree.nodes.items[child as usize].next_sibling;
    }
}

fn ensureBlankLine(out: *OwnedBytes): void ! std.mem.Allocator.Error {
    // Trim trailing spaces/tabs on current line before adding blank line
    while (out.len > 0 && (out.items[out.len - 1] == ' ' || out.items[out.len - 1] == '\t')) {
        out.len -= 1;
        out.items = out.buf[0..out.len];
    }
    if (out.len == 0) return;
    let nl_count: usize = 0;
    let k = out.len;
    while (k > 0 && out.items[k - 1] == '\n') {
        nl_count += 1;
        k -= 1;
    }
    if (nl_count == 0) {
        out.appendSlice("\n\n") catch return error.OutOfMemory;
    } else if (nl_count == 1) {
        out.appendByte('\n') catch return error.OutOfMemory;
    }
}

fn ensureNewLine(out: *OwnedBytes): void ! std.mem.Allocator.Error {
    while (out.len > 0 && (out.items[out.len - 1] == ' ' || out.items[out.len - 1] == '\t')) {
        out.len -= 1;
        out.items = out.buf[0..out.len];
    }
    if (out.len == 0) return;
    if (out.items[out.len - 1] != '\n') {
        out.appendByte('\n') catch return error.OutOfMemory;
    }
}

fn trimTrailingSpaces(buf: *OwnedBytes) {
    while (buf.len > 0 && (buf.items[buf.len - 1] == ' ' || buf.items[buf.len - 1] == '\t')) {
        buf.len -= 1;
        buf.items = buf.buf[0..buf.len];
    }
}

fn renderInlineSpan(
    alloc: std.mem.Allocator,
    tree: DomTree,
    node_id: u32,
    depth: usize,
    opts: Html2MdOptions,
    in_table_cell: bool,
    in_heading: bool,
    delim: string,
    out: *OwnedBytes,
): void ! std.mem.Allocator.Error {
    let inner = OwnedBytes.init(alloc);
    defer inner.deinit();

    let child = tree.nodes.items[node_id as usize].first_child;
    while (child != NO_NODE) {
        convertNode(alloc, tree, child, depth + 1, opts, in_table_cell, in_heading, *inner)?;
        child = tree.nodes.items[child as usize].next_sibling;
    }

    const s = inner.asSlice();
    if (isBlankText(s)) return;

    // Move leading/trailing spaces outside emphasis delimiters for valid Markdown
    let start: usize = 0;
    let end: usize = s.len;
    while (start < end && isHtmlSpace(s[start])) : (start += 1) {}
    while (end > start && isHtmlSpace(s[end - 1])) : (end -= 1) {}

    if (start > 0 && out.len > 0 && out.items[out.len - 1] != ' ' && out.items[out.len - 1] != '\n') {
        out.appendByte(' ') catch return error.OutOfMemory;
    }
    out.appendSlice(delim) catch return error.OutOfMemory;
    out.appendSlice(s[start..end]) catch return error.OutOfMemory;
    out.appendSlice(delim) catch return error.OutOfMemory;
    if (end < s.len) {
        out.appendByte(' ') catch return error.OutOfMemory;
    }
}

fn renderList(
    alloc: std.mem.Allocator,
    tree: DomTree,
    list_id: u32,
    depth: usize,
    opts: Html2MdOptions,
    ordered: bool,
    out: *OwnedBytes,
): void ! std.mem.Allocator.Error {
    let start_num: usize = 1;
    if (ordered) {
        if (st := tree.getAttr(list_id, "start")) {
            if (parsed := parseUint(st)) {
                start_num = parsed;
            }
        }
    }

    let item_idx: usize = 0;
    let child = tree.nodes.items[list_id as usize].first_child;
    while (child != NO_NODE) {
        const cn = tree.nodes.items[child as usize];
        if (cn.kind == NodeKind.Element && !isHiddenNode(tree, child)) {
            if (strEq(cn.tag, "li")) {
                let item_buf = OwnedBytes.init(alloc);
                defer item_buf.deinit();

                let li_child = cn.first_child;
                while (li_child != NO_NODE) {
                    const lcn = tree.nodes.items[li_child as usize];
                    if (lcn.kind == NodeKind.Element && !isHiddenNode(tree, li_child) && (strEq(lcn.tag, "ul") || strEq(lcn.tag, "ol"))) {
                        ensureNewLine(*item_buf)?;
                        renderList(alloc, tree, li_child, depth + 2, opts, strEq(lcn.tag, "ol"), *item_buf)?;
                    } else {
                        convertNode(alloc, tree, li_child, depth + 2, opts, false, false, *item_buf)?;
                    }
                    li_child = tree.nodes.items[li_child as usize].next_sibling;
                }

                const trimmed = trimHtmlSpaces(item_buf.asSlice());
                if (trimmed.len > 0) {
                    if (item_idx > 0) {
                        ensureNewLine(out)?;
                    }
                    if (ordered) {
                        appendUsize(out, start_num + item_idx)?;
                        out.appendSlice(". ") catch return error.OutOfMemory;
                    } else {
                        out.appendSlice("- ") catch return error.OutOfMemory;
                    }

                    // Indent subsequent lines (including nested lists) by 2 spaces
                    let k: usize = 0;
                    while (k < trimmed.len) : (k += 1) {
                        const ch = trimmed[k];
                        out.appendByte(ch) catch return error.OutOfMemory;
                        if (ch == '\n') {
                            // Do not indent empty lines
                            if (k + 1 < trimmed.len && trimmed[k + 1] != '\n') {
                                out.appendSlice("  ") catch return error.OutOfMemory;
                            }
                        }
                    }
                    item_idx += 1;
                }
            } else if (strEq(cn.tag, "ul") || strEq(cn.tag, "ol")) {
                // Direct nested list without wrapping <li>
                let sub_buf = OwnedBytes.init(alloc);
                defer sub_buf.deinit();
                renderList(alloc, tree, child, depth + 1, opts, strEq(cn.tag, "ol"), *sub_buf)?;
                const trimmed = trimHtmlSpaces(sub_buf.asSlice());
                if (trimmed.len > 0) {
                    ensureNewLine(out)?;
                    out.appendSlice("  ") catch return error.OutOfMemory;
                    let k: usize = 0;
                    while (k < trimmed.len) : (k += 1) {
                        out.appendByte(trimmed[k]) catch return error.OutOfMemory;
                        if (trimmed[k] == '\n' && k + 1 < trimmed.len && trimmed[k + 1] != '\n') {
                            out.appendSlice("  ") catch return error.OutOfMemory;
                        }
                    }
                }
            }
        }
        child = cn.next_sibling;
    }
}

fn convertNode(
    alloc: std.mem.Allocator,
    tree: DomTree,
    node_id: u32,
    depth: usize,
    opts: Html2MdOptions,
    in_table_cell: bool,
    in_heading: bool,
    out: *OwnedBytes,
): void ! std.mem.Allocator.Error {
    if (depth >= opts.max_depth) return;
    const n = tree.nodes.items[node_id as usize];

    if (n.kind == NodeKind.Document) {
        let child = n.first_child;
        while (child != NO_NODE) {
            convertNode(alloc, tree, child, depth + 1, opts, in_table_cell, in_heading, out)?;
            child = tree.nodes.items[child as usize].next_sibling;
        }
        return;
    }

    if (n.kind == NodeKind.Text) {
        appendCollapsedText(out, n.text)?;
        return;
    }

    // MathJax/TeX <script type="math/tex"> must be extracted BEFORE noise-tag filtering
    if (isMathTexScript(tree, node_id)) {
        renderMathTexScript(alloc, tree, node_id, out)?;
        return;
    }

    // Element node
    if (isHiddenNode(tree, node_id)) return;

    const tag = n.tag;

    // MathML -> LaTeX
    if (strEq(tag, "math")) {
        renderMathMlToLatex(alloc, tree, node_id, depth, opts.max_depth, out)?;
        return;
    }

    // KaTeX / MathJax containers (.katex, .MathJax, mjx-container)
    if (isMathContainer(tree, node_id)) {
        if (renderMathContainer(alloc, tree, node_id, depth, opts.max_depth, out)?) {
            return;
        }
    }

    // Headings h1..h6
    const h_lvl = headingLevel(tag);
    if (h_lvl > 0) {
        let h_buf = OwnedBytes.init(alloc);
        defer h_buf.deinit();
        let child = n.first_child;
        while (child != NO_NODE) {
            convertNode(alloc, tree, child, depth + 1, opts, in_table_cell, true, *h_buf)?;
            child = tree.nodes.items[child as usize].next_sibling;
        }
        const trimmed = trimHtmlSpaces(h_buf.asSlice());
        if (trimmed.len > 0) {
            if (!in_table_cell) ensureBlankLine(out)?;
            let k: u8 = 0;
            while (k < h_lvl) : (k += 1) {
                out.appendByte('#') catch return error.OutOfMemory;
            }
            out.appendByte(' ') catch return error.OutOfMemory;
            // Flatten newlines inside heading text
            let idx: usize = 0;
            while (idx < trimmed.len) : (idx += 1) {
                const c = trimmed[idx];
                if (c == '\n' || c == '\r') {
                    out.appendByte(' ') catch return error.OutOfMemory;
                } else {
                    out.appendByte(c) catch return error.OutOfMemory;
                }
            }
            if (!in_table_cell) ensureBlankLine(out)?;
        }
        return;
    }

    // Horizontal rule
    if (strEq(tag, "hr")) {
        if (!in_table_cell) {
            ensureBlankLine(out)?;
            out.appendSlice("---") catch return error.OutOfMemory;
            ensureBlankLine(out)?;
        }
        return;
    }

    // Line break
    if (strEq(tag, "br")) {
        if (in_table_cell) {
            out.appendSlice("<br>") catch return error.OutOfMemory;
        } else {
            trimTrailingSpaces(out);
            out.appendSlice("  \n") catch return error.OutOfMemory;
        }
        return;
    }

    // Bold
    if (strEq(tag, "strong") || strEq(tag, "b")) {
        renderInlineSpan(alloc, tree, node_id, depth, opts, in_table_cell, in_heading, "**", out)?;
        return;
    }

    // Italic
    if (strEq(tag, "em") || strEq(tag, "i")) {
        renderInlineSpan(alloc, tree, node_id, depth, opts, in_table_cell, in_heading, "*", out)?;
        return;
    }

    // Strikethrough
    if (strEq(tag, "del") || strEq(tag, "s") || strEq(tag, "strike")) {
        renderInlineSpan(alloc, tree, node_id, depth, opts, in_table_cell, in_heading, "~~", out)?;
        return;
    }

    // Inline code
    if (strEq(tag, "code") || strEq(tag, "kbd") || strEq(tag, "samp")) {
        let code_buf = OwnedBytes.init(alloc);
        defer code_buf.deinit();
        collectRawCodeText(tree, node_id, depth + 1, opts.max_depth, *code_buf)?;

        let processed = OwnedBytes.init(alloc);
        defer processed.deinit();
        if (opts.preformatted_code) {
            let k: usize = 0;
            while (k < code_buf.len) : (k += 1) {
                const c = code_buf.items[k];
                if (c == '\r' || c == '\n') {
                    processed.appendByte(' ') catch return error.OutOfMemory;
                } else {
                    processed.appendByte(c) catch return error.OutOfMemory;
                }
            }
        } else {
            appendCollapsedText(*processed, code_buf.asSlice())?;
        }

        const content = if (opts.preformatted_code) processed.asSlice() else trimHtmlSpaces(processed.asSlice());
        if (content.len == 0) return;

        const max_bt = maxBacktickRun(content);
        const fence_len = max_bt + 1;
        const needs_pad = (content[0] == '`' || content[content.len - 1] == '`');

        let f: usize = 0;
        while (f < fence_len) : (f += 1) out.appendByte('`') catch return error.OutOfMemory;
        if (needs_pad) out.appendByte(' ') catch return error.OutOfMemory;
        out.appendSlice(content) catch return error.OutOfMemory;
        if (needs_pad) out.appendByte(' ') catch return error.OutOfMemory;
        f = 0;
        while (f < fence_len) : (f += 1) out.appendByte('`') catch return error.OutOfMemory;
        return;
    }

    // Fenced code block: <pre> or <pre><code class="language-xxx">
    if (strEq(tag, "pre")) {
        let code_child: u32 = NO_NODE;
        let child = n.first_child;
        while (child != NO_NODE) {
            const cn = tree.nodes.items[child as usize];
            if (cn.kind == NodeKind.Element && strEq(cn.tag, "code")) {
                code_child = child;
                break;
            }
            child = cn.next_sibling;
        }

        let raw_code = OwnedBytes.init(alloc);
        defer raw_code.deinit();
        const src_node = if (code_child != NO_NODE) code_child else node_id;
        collectRawCodeText(tree, src_node, depth + 1, opts.max_depth, *raw_code)?;

        // Normalize CRLF -> LF and strip a single leading/trailing newline if empty wrapper
        let code_norm = OwnedBytes.init(alloc);
        defer code_norm.deinit();
        let k: usize = 0;
        while (k < raw_code.len) : (k += 1) {
            if (raw_code.items[k] == '\r') {
                if (k + 1 < raw_code.len && raw_code.items[k + 1] == '\n') {
                    continue;
                }
                code_norm.appendByte('\n') catch return error.OutOfMemory;
            } else {
                code_norm.appendByte(raw_code.items[k]) catch return error.OutOfMemory;
            }
        }
        let code_slice = code_norm.asSlice();
        if (code_slice.len > 0 && code_slice[0] == '\n') {
            code_slice = code_slice[1..code_slice.len];
        }
        while (code_slice.len > 0 && code_slice[code_slice.len - 1] == '\n') {
            code_slice = code_slice[0 .. code_slice.len - 1];
        }

        if (code_slice.len == 0) return;

        const lang_opt = detectCodeLanguage(tree, node_id, code_child, opts);
        const use_tilde = if (l := lang_opt) containsByte(l, '`') else false;
        const fence_char: u8 = if (use_tilde) '~' else '`';
        const longest = if (use_tilde) maxTildeRun(code_slice) else maxBacktickRun(code_slice);
        const fence_len: usize = if (longest >= 3) longest + 1 else 3;

        ensureBlankLine(out)?;
        let f: usize = 0;
        while (f < fence_len) : (f += 1) out.appendByte(fence_char) catch return error.OutOfMemory;
        if (l := lang_opt) {
            out.appendSlice(l) catch return error.OutOfMemory;
        }
        out.appendByte('\n') catch return error.OutOfMemory;
        out.appendSlice(code_slice) catch return error.OutOfMemory;
        out.appendByte('\n') catch return error.OutOfMemory;
        f = 0;
        while (f < fence_len) : (f += 1) out.appendByte(fence_char) catch return error.OutOfMemory;
        ensureBlankLine(out)?;
        return;
    }

    // Hyperlink <a href="...">
    if (strEq(tag, "a")) {
        let link_text_buf = OwnedBytes.init(alloc);
        defer link_text_buf.deinit();
        let child = n.first_child;
        while (child != NO_NODE) {
            convertNode(alloc, tree, child, depth + 1, opts, in_table_cell, in_heading, *link_text_buf)?;
            child = tree.nodes.items[child as usize].next_sibling;
        }
        const label = collapseLinkLabel(alloc, link_text_buf.asSlice())?;
        defer {
            unsafe {
                alloc.free(label);
            }
        }

        // Strip decorative permalink / anchor links inside headings (e.g. `<a class="headerlink" href="#sec">¶</a>`)
        if (in_heading && isHeadingAnchorNoise(tree, node_id, label)) {
            return;
        }
        if (label.len == 0) return;

        const raw_href_opt = tree.getAttr(node_id, "href");
        if (raw_href_opt == null) {
            out.appendSlice(label) catch return error.OutOfMemory;
            return;
        }
        const raw_href = trimHtmlSpaces(raw_href_opt.?);
        if (raw_href.len == 0 || isUnsafeHref(raw_href)) {
            out.appendSlice(label) catch return error.OutOfMemory;
            return;
        }
        if (isSamePageNoiseAnchor(opts.base_url, raw_href, opts.strip_empty_links)) {
            out.appendSlice(label) catch return error.OutOfMemory;
            return;
        }

        const resolved = resolveUrlNormalized(alloc, opts.base_url, raw_href)?;
        defer {
            unsafe {
                alloc.free(resolved);
            }
        }

        out.appendByte('[') catch return error.OutOfMemory;
        out.appendSlice(label) catch return error.OutOfMemory;
        out.appendSlice("](") catch return error.OutOfMemory;
        out.appendSlice(resolved) catch return error.OutOfMemory;
        if (title := tree.getAttr(node_id, "title")) {
            const tt = trimHtmlSpaces(title);
            if (tt.len > 0) {
                out.appendSlice(" \"") catch return error.OutOfMemory;
                out.appendSlice(tt) catch return error.OutOfMemory;
                out.appendByte('"') catch return error.OutOfMemory;
            }
        }
        out.appendByte(')') catch return error.OutOfMemory;
        return;
    }

    // Picture <picture><source srcset>...<img></picture>
    if (strEq(tag, "picture")) {
        renderPicture(alloc, tree, node_id, opts.base_url, opts.include_images, out)?;
        return;
    }

    // Image <img alt="..." src="..." data-src="..." srcset="...">
    if (strEq(tag, "img")) {
        if (!opts.include_images) return;
        const raw_src_opt = extractImgSrc(tree, node_id);
        const raw_alt = trimHtmlSpaces(tree.getAttr(node_id, "alt") ?? "");
        if (raw_src_opt == null) {
            if (raw_alt.len > 0) {
                out.appendSlice(raw_alt) catch return error.OutOfMemory;
            }
            return;
        }
        const raw_src = raw_src_opt.?;
        if (raw_src.len == 0 || isUnsafeHref(raw_src)) {
            if (raw_alt.len > 0) {
                out.appendSlice(raw_alt) catch return error.OutOfMemory;
            }
            return;
        }
        const resolved = resolveUrlNormalized(alloc, opts.base_url, raw_src)?;
        defer {
            unsafe {
                alloc.free(resolved);
            }
        }

        out.appendSlice("![") catch return error.OutOfMemory;
        out.appendSlice(raw_alt) catch return error.OutOfMemory;
        out.appendSlice("](") catch return error.OutOfMemory;
        out.appendSlice(resolved) catch return error.OutOfMemory;
        if (title := tree.getAttr(node_id, "title")) {
            const tt = trimHtmlSpaces(title);
            if (tt.len > 0) {
                out.appendSlice(" \"") catch return error.OutOfMemory;
                out.appendSlice(tt) catch return error.OutOfMemory;
                out.appendByte('"') catch return error.OutOfMemory;
            }
        }
        out.appendByte(')') catch return error.OutOfMemory;
        return;
    }

    // Embedded media: <video>, <audio>, <iframe>
    if (strEq(tag, "video") || strEq(tag, "audio") || strEq(tag, "iframe")) {
        if (!in_table_cell) ensureBlankLine(out)?;
        const emitted = renderEmbeddedMedia(alloc, tree, node_id, tag, opts.base_url, opts.include_images, out)?;
        if (!emitted && !strEq(tag, "iframe")) {
            // Render fallback inner content if no sources/poster found
            let child = n.first_child;
            while (child != NO_NODE) {
                convertNode(alloc, tree, child, depth + 1, opts, in_table_cell, false, out)?;
                child = tree.nodes.items[child as usize].next_sibling;
            }
        }
        if (!in_table_cell) ensureBlankLine(out)?;
        return;
    }

    // Form controls
    if (strEq(tag, "input")) {
        renderInputControl(alloc, tree, node_id, out)?;
        return;
    }
    if (strEq(tag, "select")) {
        renderSelectControl(alloc, tree, node_id, out)?;
        return;
    }
    if (strEq(tag, "textarea")) {
        renderTextareaControl(alloc, tree, node_id, out)?;
        return;
    }
    if (strEq(tag, "button")) {
        renderButtonControl(alloc, tree, node_id, out)?;
        return;
    }
    if (strEq(tag, "meter") || strEq(tag, "progress")) {
        renderMeterOrProgress(alloc, tree, node_id, out)?;
        return;
    }
    if (strEq(tag, "legend")) {
        let leg_buf = OwnedBytes.init(alloc);
        defer leg_buf.deinit();
        let child = n.first_child;
        while (child != NO_NODE) {
            convertNode(alloc, tree, child, depth + 1, opts, in_table_cell, false, *leg_buf)?;
            child = tree.nodes.items[child as usize].next_sibling;
        }
        const lt = trimHtmlSpaces(leg_buf.asSlice());
        if (lt.len > 0) {
            if (!in_table_cell) ensureBlankLine(out)?;
            out.appendSlice("**") catch return error.OutOfMemory;
            out.appendSlice(lt) catch return error.OutOfMemory;
            out.appendSlice("**") catch return error.OutOfMemory;
            if (!in_table_cell) ensureBlankLine(out)?;
        }
        return;
    }

    // Unordered / ordered lists
    if (strEq(tag, "ul") || strEq(tag, "ol")) {
        ensureBlankLine(out)?;
        renderList(alloc, tree, node_id, depth, opts, strEq(tag, "ol"), out)?;
        ensureBlankLine(out)?;
        return;
    }

    // Blockquote
    if (strEq(tag, "blockquote")) {
        let q_buf = OwnedBytes.init(alloc);
        defer q_buf.deinit();
        let child = n.first_child;
        while (child != NO_NODE) {
            convertNode(alloc, tree, child, depth + 1, opts, false, false, *q_buf)?;
            child = tree.nodes.items[child as usize].next_sibling;
        }
        const trimmed = trimHtmlSpaces(q_buf.asSlice());
        if (trimmed.len > 0) {
            ensureBlankLine(out)?;
            let idx: usize = 0;
            while (idx <= trimmed.len) {
                let line_end = idx;
                while (line_end < trimmed.len && trimmed[line_end] != '\n') : (line_end += 1) {}
                const line = trimmed[idx..line_end];
                if (line.len == 0) {
                    out.appendByte('>') catch return error.OutOfMemory;
                } else {
                    out.appendSlice("> ") catch return error.OutOfMemory;
                    out.appendSlice(line) catch return error.OutOfMemory;
                }
                if (line_end < trimmed.len) {
                    out.appendByte('\n') catch return error.OutOfMemory;
                    idx = line_end + 1;
                } else {
                    break;
                }
            }
            ensureBlankLine(out)?;
        }
        return;
    }

    // GFM Table (with clean HTML fallback for complex colspan/rowspan, nested tables, or multi-block cells)
    if (strEq(tag, "table")) {
        if (isPresentationalTable(tree, node_id)) {
            // Expand presentational tables as ordinary blocks
            let child = n.first_child;
            while (child != NO_NODE) {
                convertNode(alloc, tree, child, depth + 1, opts, false, false, out)?;
                child = tree.nodes.items[child as usize].next_sibling;
            }
            return;
        }

        if (needsTableHtmlFallback(tree, node_id, depth, opts.max_depth)) {
            ensureBlankLine(out)?;
            renderTableHtmlFallback(alloc, tree, node_id, depth, opts.max_depth, opts.base_url, out)?;
            ensureBlankLine(out)?;
            return;
        }

        let spec = extractTableSpec(alloc, tree, node_id)?;
        defer spec.deinit();

        // Render captions first as separate blocks
        let cap_i: usize = 0;
        while (cap_i < spec.captions.items.len) : (cap_i += 1) {
            let cap_buf = OwnedBytes.init(alloc);
            defer cap_buf.deinit();
            let cc = tree.nodes.items[spec.captions.items[cap_i] as usize].first_child;
            while (cc != NO_NODE) {
                convertNode(alloc, tree, cc, depth + 2, opts, false, false, *cap_buf)?;
                cc = tree.nodes.items[cc as usize].next_sibling;
            }
            const ct = trimHtmlSpaces(cap_buf.asSlice());
            if (ct.len > 0) {
                ensureBlankLine(out)?;
                out.appendSlice(ct) catch return error.OutOfMemory;
                ensureBlankLine(out)?;
            }
        }

        if (spec.rows.items.len == 0) return;

        // Convert each cell into sanitized Markdown string
        let rows_rendered = ManagedVec<[][]u8>.init(alloc);
        defer {
            unsafe {
                let ri: usize = 0;
                while (ri < rows_rendered.items.len) : (ri += 1) {
                    let ci: usize = 0;
                    while (ci < rows_rendered.items[ri].len) : (ci += 1) {
                        alloc.free(rows_rendered.items[ri][ci]);
                    }
                    alloc.free(rows_rendered.items[ri]);
                }
            }
            rows_rendered.deinit();
        }

        let r: usize = 0;
        while (r < spec.rows.items.len) : (r += 1) {
            const row_spec = spec.rows.items[r];
            let row_cells = unsafe { alloc.alloc([]u8, row_spec.cells.items.len) }?;
            let c: usize = 0;
            while (c < row_spec.cells.items.len) : (c += 1) {
                let cell_buf = OwnedBytes.init(alloc);
                defer cell_buf.deinit();
                let cell_child = tree.nodes.items[row_spec.cells.items[c] as usize].first_child;
                while (cell_child != NO_NODE) {
                    convertNode(alloc, tree, cell_child, depth + 3, opts, true, false, *cell_buf)?;
                    cell_child = tree.nodes.items[cell_child as usize].next_sibling;
                }
                row_cells[c] = sanitizeCellText(alloc, cell_buf.asSlice())?;
            }
            rows_rendered.push(row_cells) catch return error.OutOfMemory;
        }

        ensureBlankLine(out)?;
        renderGfmTable(alloc, rows_rendered.items, spec.aligns.items, spec.has_header, out)?;
        ensureBlankLine(out)?;
        return;
    }

    // Paragraphs & block containers
    const is_block = strEq(tag, "p")
        || strEq(tag, "div")
        || strEq(tag, "section")
        || strEq(tag, "article")
        || strEq(tag, "main")
        || strEq(tag, "header")
        || strEq(tag, "footer")
        || strEq(tag, "nav")
        || strEq(tag, "aside")
        || strEq(tag, "figure")
        || strEq(tag, "figcaption")
        || strEq(tag, "address")
        || strEq(tag, "details")
        || strEq(tag, "summary")
        || strEq(tag, "form")
        || strEq(tag, "fieldset")
        || strEq(tag, "dl")
        || strEq(tag, "dt")
        || strEq(tag, "dd")
        || strEq(tag, "tr");

    if (is_block) {
        if (!in_table_cell) {
            ensureBlankLine(out)?;
        } else if (out.len > 0) {
            out.appendSlice("<br>") catch return error.OutOfMemory;
        }
        let child = n.first_child;
        while (child != NO_NODE) {
            convertNode(alloc, tree, child, depth + 1, opts, in_table_cell, in_heading, out)?;
            child = tree.nodes.items[child as usize].next_sibling;
        }
        if (!in_table_cell) {
            ensureBlankLine(out)?;
        }
        return;
    }

    // Inline / unknown elements: traverse children transparently
    let child = n.first_child;
    while (child != NO_NODE) {
        convertNode(alloc, tree, child, depth + 1, opts, in_table_cell, in_heading, out)?;
        child = tree.nodes.items[child as usize].next_sibling;
    }
}

/// Normalizes final Markdown output: strips trailing spaces (except two-space hard breaks),
/// collapses 3+ consecutive newlines to 2, and trims leading/trailing blank lines.
fn normalizeMarkdownOutput(alloc: std.mem.Allocator, raw: string): ([]u8) ! std.mem.Allocator.Error {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    let i: usize = 0;
    let consecutive_newlines: usize = 0;
    let in_code_fence = false;
    let fence_char: u8 = 0;
    let fence_len: usize = 0;

    while (i < raw.len) {
        let line_end = i;
        while (line_end < raw.len && raw[line_end] != '\n') : (line_end += 1) {}
        let line = raw[i..line_end];

        // Track fenced code blocks so we do not alter whitespace inside them
        const tline = trimHtmlSpaces(line);
        if (!in_code_fence) {
            if (tline.len >= 3 && (tline[0] == '`' || tline[0] == '~')) {
                let cnt: usize = 0;
                while (cnt < tline.len && tline[cnt] == tline[0]) : (cnt += 1) {}
                if (cnt >= 3) {
                    in_code_fence = true;
                    fence_char = tline[0];
                    fence_len = cnt;
                }
            }
        } else {
            if (tline.len >= fence_len && tline[0] == fence_char) {
                let cnt: usize = 0;
                while (cnt < tline.len && tline[cnt] == fence_char) : (cnt += 1) {}
                if (cnt >= fence_len && cnt == tline.len) {
                    in_code_fence = false;
                }
            }
        }

        if (in_code_fence) {
            out.appendSlice(line) catch return error.OutOfMemory;
            if (line_end < raw.len) out.appendByte('\n') catch return error.OutOfMemory;
            consecutive_newlines = 0;
        } else {
            // Preserve two-space Markdown hard break (`  \n`), strip other trailing spaces
            const has_hard_break = line.len >= 2 && line[line.len - 1] == ' ' && line[line.len - 2] == ' ';
            let trimmed_end = line.len;
            while (trimmed_end > 0 && (line[trimmed_end - 1] == ' ' || line[trimmed_end - 1] == '\t' || line[trimmed_end - 1] == '\r')) {
                trimmed_end -= 1;
            }
            const clean_line = line[0..trimmed_end];

            if (clean_line.len == 0) {
                if (out.len > 0 && consecutive_newlines < 2) {
                    out.appendByte('\n') catch return error.OutOfMemory;
                    consecutive_newlines += 1;
                }
            } else {
                out.appendSlice(clean_line) catch return error.OutOfMemory;
                if (has_hard_break && line_end < raw.len) {
                    out.appendSlice("  ") catch return error.OutOfMemory;
                }
                if (line_end < raw.len) {
                    out.appendByte('\n') catch return error.OutOfMemory;
                    consecutive_newlines = 1;
                } else {
                    consecutive_newlines = 0;
                }
            }
        }

        i = if (line_end < raw.len) line_end + 1 else raw.len;
    }

    // Trim trailing newlines
    while (out.len > 0 && out.items[out.len - 1] == '\n') {
        out.len -= 1;
        out.items = out.buf[0..out.len];
    }

    return out.toOwnedSlice() catch return error.OutOfMemory;
}

/// Converts an HTML string to LLM-friendly Markdown using the provided options.
pub fn htmlToMarkdown(
    alloc: std.mem.Allocator,
    html: string,
    opts: Html2MdOptions,
): ([]u8) ! std.mem.Allocator.Error {
    let tree = DomTree.parse(alloc, html)?;
    defer tree.deinit();

    const root_id = tree.findBody();
    let out = OwnedBytes.init(alloc);
    defer out.deinit();

    if (tree.nodes.items[root_id as usize].kind == NodeKind.Element && strEq(tree.nodes.items[root_id as usize].tag, "body")) {
        let child = tree.nodes.items[root_id as usize].first_child;
        while (child != NO_NODE) {
            convertNode(alloc, tree, child, 1, opts, false, false, *out)?;
            child = tree.nodes.items[child as usize].next_sibling;
        }
    } else {
        convertNode(alloc, tree, root_id, 0, opts, false, false, *out)?;
    }

    const merged = mergeAdjacentDuplicateLinks(alloc, out.asSlice())?;
    defer {
        unsafe {
            alloc.free(merged);
        }
    }

    if (opts.normalize_whitespace) {
        return normalizeMarkdownOutput(alloc, merged);
    }
    return unsafe { alloc.dupe(u8, merged) };
}

/// Converts an HTML string to LLM-friendly Markdown with default options.
pub fn htmlToMarkdownDefault(
    alloc: std.mem.Allocator,
    html: string,
): ([]u8) ! std.mem.Allocator.Error {
    const opts = Html2MdOptions{};
    return htmlToMarkdown(alloc, html, opts);
}
