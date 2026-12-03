// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-html2md | Synced: 2026-12-03
// Concise MathML-to-LaTeX converter for LLM-friendly Markdown output.

const std = @import("std");
import {
    DomTree,
    NodeKind,
    NO_NODE,
    strEq,
    eqIgnoreCase,
    trimHtmlSpaces,
} from "./dom.cp";
import { isBlankText } from "./visibility.cp";

fn collectElementChildren(
    alloc: std.mem.Allocator,
    tree: DomTree,
    parent_id: u32,
): std.ArrayList(u32) ! std.mem.Allocator.Error {
    let list: std.ArrayList(u32) = .empty;
    errdefer list.deinit(alloc);
    let child = tree.nodes.items[parent_id as usize].first_child;
    while (child != NO_NODE) {
        const cn = tree.nodes.items[child as usize];
        if (cn.kind == NodeKind.Element) {
            list.append(alloc, child)?;
        }
        child = cn.next_sibling;
    }
    return list;
}

fn collectRawText(
    alloc: std.mem.Allocator,
    tree: DomTree,
    node_id: u32,
    out: *std.ArrayList(u8),
): void ! std.mem.Allocator.Error {
    const n = tree.nodes.items[node_id as usize];
    if (n.kind == NodeKind.Text) {
        out.appendSlice(alloc, n.text)?;
        return;
    }
    let child = n.first_child;
    while (child != NO_NODE) {
        collectRawText(alloc, tree, child, out)?;
        child = tree.nodes.items[child as usize].next_sibling;
    }
}

fn mapMathSymbol(s: string): string? {
    // Common Unicode math operators & Greek symbols -> LaTeX
    if (strEq(s, "\xC3\x97")) return "\\times";       // ×
    if (strEq(s, "\xC3\xB7")) return "\\div";         // ÷
    if (strEq(s, "\xC2\xB1")) return "\\pm";          // ±
    if (strEq(s, "\xE2\x88\x93")) return "\\mp";      // ∓
    if (strEq(s, "\xE2\x89\xA4")) return "\\le";      // ≤
    if (strEq(s, "\xE2\x89\xA5")) return "\\ge";      // ≥
    if (strEq(s, "\xE2\x89\xA0")) return "\\ne";      // ≠
    if (strEq(s, "\xE2\x89\x88")) return "\\approx";  // ≈
    if (strEq(s, "\xE2\x88\x9E")) return "\\infty";   // ∞
    if (strEq(s, "\xE2\x88\x92")) return "-";         // − (minus sign)
    if (strEq(s, "\xE2\x8B\x85")) return "\\cdot";    // ⋅
    if (strEq(s, "\xE2\x86\x92")) return "\\to";      // →
    if (strEq(s, "\xE2\x86\x90")) return "\\leftarrow"; // ←
    if (strEq(s, "\xE2\x87\x92")) return "\\Rightarrow"; // ⇒
    if (strEq(s, "\xE2\x88\x91")) return "\\sum";     // ∑
    if (strEq(s, "\xE2\x88\x8F")) return "\\prod";    // ∏
    if (strEq(s, "\xE2\x88\xAB")) return "\\int";     // ∫
    if (strEq(s, "\xE2\x88\x82")) return "\\partial"; // ∂
    if (strEq(s, "\xE2\x88\x87")) return "\\nabla";   // ∇
    if (strEq(s, "\xCE\xB1")) return "\\alpha";       // α
    if (strEq(s, "\xCE\xB2")) return "\\beta";        // β
    if (strEq(s, "\xCE\xB3")) return "\\gamma";       // γ
    if (strEq(s, "\xCE\xB4")) return "\\delta";       // δ
    if (strEq(s, "\xCE\xB5")) return "\\epsilon";     // ε
    if (strEq(s, "\xCE\xB8")) return "\\theta";       // θ
    if (strEq(s, "\xCE\xBB")) return "\\lambda";      // λ
    if (strEq(s, "\xCE\xBC")) return "\\mu";          // μ
    if (strEq(s, "\xCF\x80")) return "\\pi";          // π
    if (strEq(s, "\xCF\x83")) return "\\sigma";       // σ
    if (strEq(s, "\xCF\x86")) return "\\phi";         // φ
    if (strEq(s, "\xCF\x89")) return "\\omega";       // ω
    if (strEq(s, "\xCE\x94")) return "\\Delta";       // Δ
    if (strEq(s, "\xCE\xA3")) return "\\Sigma";       // Σ
    if (strEq(s, "\xCE\xA9")) return "\\Omega";       // Ω
    return null;
}

fn appendMathToken(alloc: std.mem.Allocator, out: *std.ArrayList(u8), raw: string): void ! std.mem.Allocator.Error {
    const t = trimHtmlSpaces(raw);
    if (t.len == 0) return;

    if (mapped := mapMathSymbol(t)) {
        // Ensure a space if previous char is alphanumeric or backslash command
        if (out.items.len > 0) {
            const prev = out.items[out.items.len - 1];
            if (prev != ' ' && prev != '{' && prev != '(' && prev != '[' && prev != '_' && prev != '^') {
                out.append(alloc, ' ')?;
            }
        }
        out.appendSlice(alloc, mapped)?;
        return;
    }

    // If previous emitted token ended with a LaTeX command like `\alpha` and this starts with ASCII alpha, add space
    if (out.items.len > 0 && ((t[0] >= 'a' && t[0] <= 'z') || (t[0] >= 'A' && t[0] <= 'Z'))) {
        // Check if last token in out was a \command
        let k = out.items.len;
        while (k > 0 && ((out.items[k - 1] >= 'a' && out.items[k - 1] <= 'z') || (out.items[k - 1] >= 'A' && out.items[k - 1] <= 'Z'))) {
            k -= 1;
        }
        if (k > 0 && out.items[k - 1] == '\\') {
            out.append(alloc, ' ')?;
        }
    }

    out.appendSlice(alloc, t)?;
}

fn renderMathNode(
    alloc: std.mem.Allocator,
    tree: DomTree,
    node_id: u32,
    depth: usize,
    max_depth: usize,
    out: *std.ArrayList(u8),
): void ! std.mem.Allocator.Error {
    if (depth >= max_depth) return;
    const n = tree.nodes.items[node_id as usize];

    if (n.kind == NodeKind.Text) {
        if (!isBlankText(n.text)) {
            appendMathToken(alloc, out, n.text)?;
        }
        return;
    }
    if (n.kind != NodeKind.Element) return;

    const tag = n.tag;

    if (strEq(tag, "annotation") || strEq(tag, "annotation-xml") || strEq(tag, "script") || strEq(tag, "style")) {
        return;
    }

    // <semantics>: prefer TeX annotation if present, otherwise first presentation child
    if (strEq(tag, "semantics")) {
        let child = n.first_child;
        let first_elem: u32 = NO_NODE;
        while (child != NO_NODE) {
            const cn = tree.nodes.items[child as usize];
            if (cn.kind == NodeKind.Element) {
                if (strEq(cn.tag, "annotation")) {
                    if (enc := tree.getAttr(child, "encoding")) {
                        if (eqIgnoreCase(trimHtmlSpaces(enc), "application/x-tex") || eqIgnoreCase(trimHtmlSpaces(enc), "tex")) {
                            let tex_buf: std.ArrayList(u8) = .empty;
                            defer tex_buf.deinit(alloc);
                            collectRawText(alloc, tree, child, *tex_buf)?;
                            const trimmed = trimHtmlSpaces(tex_buf.items);
                            if (trimmed.len > 0) {
                                out.appendSlice(alloc, trimmed)?;
                                return;
                            }
                        }
                    }
                } else if (first_elem == NO_NODE && !strEq(cn.tag, "annotation-xml")) {
                    first_elem = child;
                }
            }
            child = cn.next_sibling;
        }
        if (first_elem != NO_NODE) {
            renderMathNode(alloc, tree, first_elem, depth + 1, max_depth, out)?;
        }
        return;
    }

    // Leaf token elements: <mi>, <mn>, <mo>, <ms>
    if (strEq(tag, "mi") || strEq(tag, "mn") || strEq(tag, "mo") || strEq(tag, "ms")) {
        let buf: std.ArrayList(u8) = .empty;
        defer buf.deinit(alloc);
        collectRawText(alloc, tree, node_id, *buf)?;
        appendMathToken(alloc, out, buf.items)?;
        return;
    }

    if (strEq(tag, "mtext")) {
        let buf: std.ArrayList(u8) = .empty;
        defer buf.deinit(alloc);
        collectRawText(alloc, tree, node_id, *buf)?;
        const t = trimHtmlSpaces(buf.items);
        if (t.len > 0) {
            out.appendSlice(alloc, "\\text{")?;
            out.appendSlice(alloc, t)?;
            out.append(alloc, '}')?;
        }
        return;
    }

    if (strEq(tag, "mspace")) {
        out.appendSlice(alloc, "\\,")?;
        return;
    }

    // <mfrac> -> \frac{num}{den}
    if (strEq(tag, "mfrac")) {
        let children = collectElementChildren(alloc, tree, node_id)?;
        defer children.deinit(alloc);
        out.appendSlice(alloc, "\\frac{")?;
        if (children.items.len >= 1) {
            renderMathNode(alloc, tree, children.items[0], depth + 1, max_depth, out)?;
        }
        out.appendSlice(alloc, "}{")?;
        if (children.items.len >= 2) {
            renderMathNode(alloc, tree, children.items[1], depth + 1, max_depth, out)?;
        }
        out.append(alloc, '}')?;
        return;
    }

    // <msup> -> base^{sup}
    if (strEq(tag, "msup")) {
        let children = collectElementChildren(alloc, tree, node_id)?;
        defer children.deinit(alloc);
        if (children.items.len >= 1) {
            renderMathNode(alloc, tree, children.items[0], depth + 1, max_depth, out)?;
        }
        out.appendSlice(alloc, "^{")?;
        if (children.items.len >= 2) {
            renderMathNode(alloc, tree, children.items[1], depth + 1, max_depth, out)?;
        }
        out.append(alloc, '}')?;
        return;
    }

    // <msub> -> base_{sub}
    if (strEq(tag, "msub")) {
        let children = collectElementChildren(alloc, tree, node_id)?;
        defer children.deinit(alloc);
        if (children.items.len >= 1) {
            renderMathNode(alloc, tree, children.items[0], depth + 1, max_depth, out)?;
        }
        out.appendSlice(alloc, "_{")?;
        if (children.items.len >= 2) {
            renderMathNode(alloc, tree, children.items[1], depth + 1, max_depth, out)?;
        }
        out.append(alloc, '}')?;
        return;
    }

    // <msubsup> -> base_{sub}^{sup}
    if (strEq(tag, "msubsup")) {
        let children = collectElementChildren(alloc, tree, node_id)?;
        defer children.deinit(alloc);
        if (children.items.len >= 1) {
            renderMathNode(alloc, tree, children.items[0], depth + 1, max_depth, out)?;
        }
        out.appendSlice(alloc, "_{")?;
        if (children.items.len >= 2) {
            renderMathNode(alloc, tree, children.items[1], depth + 1, max_depth, out)?;
        }
        out.appendSlice(alloc, "}^{")?;
        if (children.items.len >= 3) {
            renderMathNode(alloc, tree, children.items[2], depth + 1, max_depth, out)?;
        }
        out.append(alloc, '}')?;
        return;
    }

    // <msqrt> -> \sqrt{...}
    if (strEq(tag, "msqrt")) {
        out.appendSlice(alloc, "\\sqrt{")?;
        let child = n.first_child;
        while (child != NO_NODE) {
            renderMathNode(alloc, tree, child, depth + 1, max_depth, out)?;
            child = tree.nodes.items[child as usize].next_sibling;
        }
        out.append(alloc, '}')?;
        return;
    }

    // <mroot> -> \sqrt[idx]{base}
    if (strEq(tag, "mroot")) {
        let children = collectElementChildren(alloc, tree, node_id)?;
        defer children.deinit(alloc);
        out.appendSlice(alloc, "\\sqrt")?;
        if (children.items.len >= 2) {
            out.append(alloc, '[')?;
            renderMathNode(alloc, tree, children.items[1], depth + 1, max_depth, out)?;
            out.append(alloc, ']')?;
        }
        out.append(alloc, '{')?;
        if (children.items.len >= 1) {
            renderMathNode(alloc, tree, children.items[0], depth + 1, max_depth, out)?;
        }
        out.append(alloc, '}')?;
        return;
    }

    // <munder> / <mover> / <munderover>
    if (strEq(tag, "munder")) {
        let children = collectElementChildren(alloc, tree, node_id)?;
        defer children.deinit(alloc);
        if (children.items.len >= 1) {
            renderMathNode(alloc, tree, children.items[0], depth + 1, max_depth, out)?;
        }
        if (children.items.len >= 2) {
            out.appendSlice(alloc, "_{")?;
            renderMathNode(alloc, tree, children.items[1], depth + 1, max_depth, out)?;
            out.append(alloc, '}')?;
        }
        return;
    }

    if (strEq(tag, "mover")) {
        let children = collectElementChildren(alloc, tree, node_id)?;
        defer children.deinit(alloc);
        if (children.items.len >= 1) {
            renderMathNode(alloc, tree, children.items[0], depth + 1, max_depth, out)?;
        }
        if (children.items.len >= 2) {
            out.appendSlice(alloc, "^{")?;
            renderMathNode(alloc, tree, children.items[1], depth + 1, max_depth, out)?;
            out.append(alloc, '}')?;
        }
        return;
    }

    if (strEq(tag, "munderover")) {
        let children = collectElementChildren(alloc, tree, node_id)?;
        defer children.deinit(alloc);
        if (children.items.len >= 1) {
            renderMathNode(alloc, tree, children.items[0], depth + 1, max_depth, out)?;
        }
        if (children.items.len >= 2) {
            out.appendSlice(alloc, "_{")?;
            renderMathNode(alloc, tree, children.items[1], depth + 1, max_depth, out)?;
            out.append(alloc, '}')?;
        }
        if (children.items.len >= 3) {
            out.appendSlice(alloc, "^{")?;
            renderMathNode(alloc, tree, children.items[2], depth + 1, max_depth, out)?;
            out.append(alloc, '}')?;
        }
        return;
    }

    // <mfenced open="(" close=")" separators=",">
    if (strEq(tag, "mfenced")) {
        const open_ch = tree.getAttr(node_id, "open") ?? "(";
        const close_ch = tree.getAttr(node_id, "close") ?? ")";
        const sep = tree.getAttr(node_id, "separators") ?? ",";
        out.appendSlice(alloc, open_ch)?;
        let children = collectElementChildren(alloc, tree, node_id)?;
        defer children.deinit(alloc);
        let idx: usize = 0;
        while (idx < children.items.len) : (idx += 1) {
            if (idx > 0 && sep.len > 0) {
                const s_idx = if (idx - 1 < sep.len) idx - 1 else sep.len - 1;
                out.append(alloc, sep[s_idx])?;
            }
            renderMathNode(alloc, tree, children.items[idx], depth + 1, max_depth, out)?;
        }
        out.appendSlice(alloc, close_ch)?;
        return;
    }

    // <mtable> -> \begin{matrix} ... \end{matrix}
    if (strEq(tag, "mtable")) {
        out.appendSlice(alloc, "\\begin{matrix}")?;
        let rows = collectElementChildren(alloc, tree, node_id)?;
        defer rows.deinit(alloc);
        let r: usize = 0;
        while (r < rows.items.len) : (r += 1) {
            if (r > 0) out.appendSlice(alloc, " \\\\ ")?;
            let cols = collectElementChildren(alloc, tree, rows.items[r])?;
            defer cols.deinit(alloc);
            let c: usize = 0;
            while (c < cols.items.len) : (c += 1) {
                if (c > 0) out.appendSlice(alloc, " & ")?;
                renderMathNode(alloc, tree, cols.items[c], depth + 2, max_depth, out)?;
            }
        }
        out.appendSlice(alloc, "\\end{matrix}")?;
        return;
    }

    // Container fallback: <math>, <mrow>, <mstyle>, <mpadded>, <mtd>, etc.
    let child = n.first_child;
    while (child != NO_NODE) {
        renderMathNode(alloc, tree, child, depth + 1, max_depth, out)?;
        child = tree.nodes.items[child as usize].next_sibling;
    }
}

/// Converts a `<math>` element subtree to concise LaTeX wrapped in `$...$` or `$$...$$`.
pub fn renderMathMlToLatex(
    alloc: std.mem.Allocator,
    tree: DomTree,
    math_node_id: u32,
    depth: usize,
    max_depth: usize,
    out: *std.ArrayList(u8),
): void ! std.mem.Allocator.Error {
    let body: std.ArrayList(u8) = .empty;
    defer body.deinit(alloc);

    renderMathNode(alloc, tree, math_node_id, depth, max_depth, *body)?;
    const trimmed = trimHtmlSpaces(body.items);
    if (trimmed.len == 0) return;

    let is_block = false;
    if (disp := tree.getAttr(math_node_id, "display")) {
        if (eqIgnoreCase(trimHtmlSpaces(disp), "block")) {
            is_block = true;
        }
    }

    if (is_block) {
        out.appendSlice(alloc, "$$")?;
        out.appendSlice(alloc, trimmed)?;
        out.appendSlice(alloc, "$$")?;
    } else {
        out.append(alloc, '$')?;
        out.appendSlice(alloc, trimmed)?;
        out.append(alloc, '$')?;
    }
}
