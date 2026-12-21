// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-html2md/src/mathml.rs & math.rs | Synced: 2026-12-03
// Full MathML-to-LaTeX converter (matrices, mfenced->pmatrix/bmatrix/vmatrix, mmultiscripts,
// mstyle, mpadded, mspace, menclose) and KaTeX / MathJax / script[type="math/tex"] extraction.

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
import { isBlankText } from "./visibility.cp";
import { hasClassToken } from "./anchors.cp";

fn collectElementChildren(
    alloc: std.mem.Allocator,
    tree: DomTree,
    parent_id: u32,
): ManagedVec<u32> ! std.mem.Allocator.Error {
    let list = ManagedVec<u32>.init(alloc);
    errdefer list.deinit();
    let child = tree.nodes.items[parent_id as usize].first_child;
    while (child != NO_NODE) {
        const cn = tree.nodes.items[child as usize];
        if (cn.kind == NodeKind.Element) {
            list.push(child) catch return error.OutOfMemory;
        }
        child = cn.next_sibling;
    }
    return list;
}

fn collectRawText(
    tree: DomTree,
    node_id: u32,
    out: *OwnedBytes,
): void ! std.mem.Allocator.Error {
    const n = tree.nodes.items[node_id as usize];
    if (n.kind == NodeKind.Text) {
        out.appendSlice(n.text) catch return error.OutOfMemory;
        return;
    }
    let child = n.first_child;
    while (child != NO_NODE) {
        collectRawText(tree, child, out)?;
        child = tree.nodes.items[child as usize].next_sibling;
    }
}

fn mapMathSymbol(s: string): string? {
    // Common Unicode math operators & Greek symbols -> LaTeX
    if (strEq(s, "\xC3\x97")) return "\\times";          // ×
    if (strEq(s, "\xC3\xB7")) return "\\div";            // ÷
    if (strEq(s, "\xC2\xB1")) return "\\pm";             // ±
    if (strEq(s, "\xE2\x88\x93")) return "\\mp";         // ∓
    if (strEq(s, "\xE2\x89\xA4")) return "\\le";         // ≤
    if (strEq(s, "\xE2\x89\xA5")) return "\\ge";         // ≥
    if (strEq(s, "\xE2\x89\xA0")) return "\\ne";         // ≠
    if (strEq(s, "\xE2\x89\x88")) return "\\approx";     // ≈
    if (strEq(s, "\xE2\x88\x9E")) return "\\infty";      // ∞
    if (strEq(s, "\xE2\x88\x92")) return "-";            // − (minus sign)
    if (strEq(s, "\xE2\x8B\x85")) return "\\cdot";       // ⋅
    if (strEq(s, "\xE2\x86\x92")) return "\\to";         // →
    if (strEq(s, "\xE2\x86\x90")) return "\\leftarrow";  // ←
    if (strEq(s, "\xE2\x87\x92")) return "\\Rightarrow"; // ⇒
    if (strEq(s, "\xE2\x88\x91")) return "\\sum";        // ∑
    if (strEq(s, "\xE2\x88\x8F")) return "\\prod";       // ∏
    if (strEq(s, "\xE2\x88\xAB")) return "\\int";        // ∫
    if (strEq(s, "\xE2\x88\x82")) return "\\partial";    // ∂
    if (strEq(s, "\xE2\x88\x87")) return "\\nabla";      // ∇
    if (strEq(s, "\xCE\xB1")) return "\\alpha";          // α
    if (strEq(s, "\xCE\xB2")) return "\\beta";           // β
    if (strEq(s, "\xCE\xB3")) return "\\gamma";          // γ
    if (strEq(s, "\xCE\xB4")) return "\\delta";          // δ
    if (strEq(s, "\xCE\xB5")) return "\\epsilon";        // ε
    if (strEq(s, "\xCE\xB8")) return "\\theta";          // θ
    if (strEq(s, "\xCE\xBB")) return "\\lambda";         // λ
    if (strEq(s, "\xCE\xBC")) return "\\mu";             // μ
    if (strEq(s, "\xCF\x80")) return "\\pi";             // π
    if (strEq(s, "\xCF\x83")) return "\\sigma";          // σ
    if (strEq(s, "\xCF\x86")) return "\\phi";            // φ
    if (strEq(s, "\xCF\x89")) return "\\omega";          // ω
    if (strEq(s, "\xCE\x94")) return "\\Delta";          // Δ
    if (strEq(s, "\xCE\xA3")) return "\\Sigma";          // Σ
    if (strEq(s, "\xCE\xA9")) return "\\Omega";          // Ω
    return null;
}

fn matrixEnvForDelims(open_ch: string, close_ch: string): string? {
    const o = trimHtmlSpaces(open_ch);
    const c = trimHtmlSpaces(close_ch);
    if (strEq(o, "(") && strEq(c, ")")) return "pmatrix";
    if (strEq(o, "[") && strEq(c, "]")) return "bmatrix";
    if (strEq(o, "{") && strEq(c, "}")) return "Bmatrix";
    if (strEq(o, "|") && strEq(c, "|")) return "vmatrix";
    if ((strEq(o, "||") && strEq(c, "||")) || (strEq(o, "\xE2\x80\x96") && strEq(c, "\xE2\x80\x96"))) {
        return "Vmatrix";
    }
    return null;
}

fn renderMatrixTable(
    alloc: std.mem.Allocator,
    tree: DomTree,
    mtable_id: u32,
    env_name: string,
    depth: usize,
    max_depth: usize,
    out: *OwnedBytes,
): void ! std.mem.Allocator.Error {
    out.appendSlice("\\begin{") catch return error.OutOfMemory;
    out.appendSlice(env_name) catch return error.OutOfMemory;
    out.appendByte('}') catch return error.OutOfMemory;

    let rows = collectElementChildren(alloc, tree, mtable_id)?;
    defer rows.deinit();
    let r: usize = 0;
    let emitted_rows: usize = 0;
    while (r < rows.items.len) : (r += 1) {
        const row_node = tree.nodes.items[rows.items[r] as usize];
        if (!strEq(row_node.tag, "mtr") && !strEq(row_node.tag, "mlabeledtr")) {
            continue;
        }
        if (emitted_rows > 0) out.appendSlice(" \\\\ ") catch return error.OutOfMemory;
        let cols = collectElementChildren(alloc, tree, rows.items[r])?;
        defer cols.deinit();
        // For <mlabeledtr>, skip the first label cell
        const start_col: usize = if (strEq(row_node.tag, "mlabeledtr") && cols.items.len > 1) 1 else 0;
        let c: usize = start_col;
        while (c < cols.items.len) : (c += 1) {
            if (c > start_col) out.appendSlice(" & ") catch return error.OutOfMemory;
            renderMathNode(alloc, tree, cols.items[c], depth + 2, max_depth, out)?;
        }
        emitted_rows += 1;
    }

    out.appendSlice("\\end{") catch return error.OutOfMemory;
    out.appendSlice(env_name) catch return error.OutOfMemory;
    out.appendByte('}') catch return error.OutOfMemory;
}

fn appendMathToken(out: *OwnedBytes, raw: string): void ! std.mem.Allocator.Error {
    const t = trimHtmlSpaces(raw);
    if (t.len == 0) return;

    if (mapped := mapMathSymbol(t)) {
        if (out.items.len > 0) {
            const prev = out.items[out.items.len - 1];
            if (prev != ' ' && prev != '{' && prev != '(' && prev != '[' && prev != '_' && prev != '^') {
                out.appendByte(' ') catch return error.OutOfMemory;
            }
        }
        out.appendSlice(mapped) catch return error.OutOfMemory;
        return;
    }

    // If previous emitted token ended with a LaTeX command like `\alpha` and this starts with ASCII alpha, add space
    if (out.items.len > 0 && ((t[0] >= 'a' && t[0] <= 'z') || (t[0] >= 'A' && t[0] <= 'Z'))) {
        let k = out.items.len;
        while (k > 0 && ((out.items[k - 1] >= 'a' && out.items[k - 1] <= 'z') || (out.items[k - 1] >= 'A' && out.items[k - 1] <= 'Z'))) {
            k -= 1;
        }
        if (k > 0 && out.items[k - 1] == '\\') {
            out.appendByte(' ') catch return error.OutOfMemory;
        }
    }

    out.appendSlice(t) catch return error.OutOfMemory;
}

fn mathVariantMacro(variant: string): string? {
    const v = trimHtmlSpaces(variant);
    if (eqIgnoreCase(v, "bold") || eqIgnoreCase(v, "bold-italic")) return "\\mathbf";
    if (eqIgnoreCase(v, "double-struck")) return "\\mathbb";
    if (eqIgnoreCase(v, "script") || eqIgnoreCase(v, "bold-script")) return "\\mathcal";
    if (eqIgnoreCase(v, "fraktur") || eqIgnoreCase(v, "bold-fraktur")) return "\\mathfrak";
    if (eqIgnoreCase(v, "normal")) return "\\mathrm";
    if (eqIgnoreCase(v, "sans-serif") || eqIgnoreCase(v, "bold-sans-serif")) return "\\mathsf";
    if (eqIgnoreCase(v, "monospace")) return "\\mathtt";
    return null;
}

fn renderMathChildren(
    alloc: std.mem.Allocator,
    tree: DomTree,
    node_id: u32,
    depth: usize,
    max_depth: usize,
    out: *OwnedBytes,
): void ! std.mem.Allocator.Error {
    let child = tree.nodes.items[node_id as usize].first_child;
    while (child != NO_NODE) {
        renderMathNode(alloc, tree, child, depth + 1, max_depth, out)?;
        child = tree.nodes.items[child as usize].next_sibling;
    }
}

fn renderMathNode(
    alloc: std.mem.Allocator,
    tree: DomTree,
    node_id: u32,
    depth: usize,
    max_depth: usize,
    out: *OwnedBytes,
): void ! std.mem.Allocator.Error {
    if (depth >= max_depth) return;
    const n = tree.nodes.items[node_id as usize];

    if (n.kind == NodeKind.Text) {
        if (!isBlankText(n.text)) {
            appendMathToken(out, n.text)?;
        }
        return;
    }
    if (n.kind != NodeKind.Element) return;

    const tag = n.tag;

    if (strEq(tag, "annotation") || strEq(tag, "annotation-xml") || strEq(tag, "script") || strEq(tag, "style") || strEq(tag, "none")) {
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
                            let tex_buf = OwnedBytes.init(alloc);
                            defer tex_buf.deinit();
                            collectRawText(tree, child, *tex_buf)?;
                            const trimmed = trimHtmlSpaces(tex_buf.asSlice());
                            if (trimmed.len > 0) {
                                out.appendSlice(trimmed) catch return error.OutOfMemory;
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
        let buf = OwnedBytes.init(alloc);
        defer buf.deinit();
        collectRawText(tree, node_id, *buf)?;
        const mv_opt = tree.getAttr(node_id, "mathvariant");
        if (mv := mv_opt) {
            if (mv_cmd := mathVariantMacro(mv)) {
                const t = trimHtmlSpaces(buf.asSlice());
                if (t.len > 0) {
                    out.appendSlice(mv_cmd) catch return error.OutOfMemory;
                    out.appendByte('{') catch return error.OutOfMemory;
                    appendMathToken(out, t)?;
                    out.appendByte('}') catch return error.OutOfMemory;
                }
                return;
            }
        }
        appendMathToken(out, buf.asSlice())?;
        return;
    }

    if (strEq(tag, "mtext") || strEq(tag, "merror")) {
        let buf = OwnedBytes.init(alloc);
        defer buf.deinit();
        collectRawText(tree, node_id, *buf)?;
        const t = trimHtmlSpaces(buf.asSlice());
        if (t.len > 0) {
            out.appendSlice("\\text{") catch return error.OutOfMemory;
            out.appendSlice(t) catch return error.OutOfMemory;
            out.appendByte('}') catch return error.OutOfMemory;
        }
        return;
    }

    if (strEq(tag, "mphantom")) {
        out.appendSlice("\\phantom{") catch return error.OutOfMemory;
        renderMathChildren(alloc, tree, node_id, depth, max_depth, out)?;
        out.appendByte('}') catch return error.OutOfMemory;
        return;
    }

    // <mspace width="...">
    if (strEq(tag, "mspace")) {
        if (w := tree.getAttr(node_id, "width")) {
            const wt = trimHtmlSpaces(w);
            if (eqIgnoreCase(wt, "2em") || eqIgnoreCase(wt, "veryverythickmathspace")) {
                out.appendSlice("\\qquad") catch return error.OutOfMemory;
            } else if (eqIgnoreCase(wt, "1em") || eqIgnoreCase(wt, "thickmathspace") || eqIgnoreCase(wt, "verythickmathspace")) {
                out.appendSlice("\\quad") catch return error.OutOfMemory;
            } else if (eqIgnoreCase(wt, "0.5em") || eqIgnoreCase(wt, "mediummathspace")) {
                out.appendSlice("\\;") catch return error.OutOfMemory;
            } else {
                out.appendSlice("\\,") catch return error.OutOfMemory;
            }
        } else {
            out.appendSlice("\\,") catch return error.OutOfMemory;
        }
        return;
    }

    // <mstyle mathvariant="...">
    if (strEq(tag, "mstyle")) {
        if (mv := tree.getAttr(node_id, "mathvariant")) {
            if (mv_cmd := mathVariantMacro(mv)) {
                out.appendSlice(mv_cmd) catch return error.OutOfMemory;
                out.appendByte('{') catch return error.OutOfMemory;
                renderMathChildren(alloc, tree, node_id, depth, max_depth, out)?;
                out.appendByte('}') catch return error.OutOfMemory;
                return;
            }
        }
        renderMathChildren(alloc, tree, node_id, depth, max_depth, out)?;
        return;
    }

    // <mpadded>: render inner children transparently
    if (strEq(tag, "mpadded")) {
        renderMathChildren(alloc, tree, node_id, depth, max_depth, out)?;
        return;
    }

    // <menclose notation="...">
    if (strEq(tag, "menclose")) {
        const notation = trimHtmlSpaces(tree.getAttr(node_id, "notation") ?? "longdiv");
        if (eqIgnoreCase(notation, "box") || eqIgnoreCase(notation, "roundedbox") || eqIgnoreCase(notation, "circle")) {
            out.appendSlice("\\boxed{") catch return error.OutOfMemory;
            renderMathChildren(alloc, tree, node_id, depth, max_depth, out)?;
            out.appendByte('}') catch return error.OutOfMemory;
        } else if (eqIgnoreCase(notation, "updiagonalstrike") || eqIgnoreCase(notation, "horizontalstrike") || eqIgnoreCase(notation, "downdiagonalstrike")) {
            out.appendSlice("\\cancel{") catch return error.OutOfMemory;
            renderMathChildren(alloc, tree, node_id, depth, max_depth, out)?;
            out.appendByte('}') catch return error.OutOfMemory;
        } else if (eqIgnoreCase(notation, "radical")) {
            out.appendSlice("\\sqrt{") catch return error.OutOfMemory;
            renderMathChildren(alloc, tree, node_id, depth, max_depth, out)?;
            out.appendByte('}') catch return error.OutOfMemory;
        } else if (eqIgnoreCase(notation, "top")) {
            out.appendSlice("\\overline{") catch return error.OutOfMemory;
            renderMathChildren(alloc, tree, node_id, depth, max_depth, out)?;
            out.appendByte('}') catch return error.OutOfMemory;
        } else if (eqIgnoreCase(notation, "bottom")) {
            out.appendSlice("\\underline{") catch return error.OutOfMemory;
            renderMathChildren(alloc, tree, node_id, depth, max_depth, out)?;
            out.appendByte('}') catch return error.OutOfMemory;
        } else {
            renderMathChildren(alloc, tree, node_id, depth, max_depth, out)?;
        }
        return;
    }

    // <mfrac> -> \frac{num}{den}
    if (strEq(tag, "mfrac")) {
        let children = collectElementChildren(alloc, tree, node_id)?;
        defer children.deinit();
        out.appendSlice("\\frac{") catch return error.OutOfMemory;
        if (children.items.len >= 1) {
            renderMathNode(alloc, tree, children.items[0], depth + 1, max_depth, out)?;
        }
        out.appendSlice("}{") catch return error.OutOfMemory;
        if (children.items.len >= 2) {
            renderMathNode(alloc, tree, children.items[1], depth + 1, max_depth, out)?;
        }
        out.appendByte('}') catch return error.OutOfMemory;
        return;
    }

    // <msup> -> base^{sup}
    if (strEq(tag, "msup")) {
        let children = collectElementChildren(alloc, tree, node_id)?;
        defer children.deinit();
        if (children.items.len >= 1) {
            renderMathNode(alloc, tree, children.items[0], depth + 1, max_depth, out)?;
        }
        out.appendSlice("^{") catch return error.OutOfMemory;
        if (children.items.len >= 2) {
            renderMathNode(alloc, tree, children.items[1], depth + 1, max_depth, out)?;
        }
        out.appendByte('}') catch return error.OutOfMemory;
        return;
    }

    // <msub> -> base_{sub}
    if (strEq(tag, "msub")) {
        let children = collectElementChildren(alloc, tree, node_id)?;
        defer children.deinit();
        if (children.items.len >= 1) {
            renderMathNode(alloc, tree, children.items[0], depth + 1, max_depth, out)?;
        }
        out.appendSlice("_{") catch return error.OutOfMemory;
        if (children.items.len >= 2) {
            renderMathNode(alloc, tree, children.items[1], depth + 1, max_depth, out)?;
        }
        out.appendByte('}') catch return error.OutOfMemory;
        return;
    }

    // <msubsup> -> base_{sub}^{sup}
    if (strEq(tag, "msubsup")) {
        let children = collectElementChildren(alloc, tree, node_id)?;
        defer children.deinit();
        if (children.items.len >= 1) {
            renderMathNode(alloc, tree, children.items[0], depth + 1, max_depth, out)?;
        }
        out.appendSlice("_{") catch return error.OutOfMemory;
        if (children.items.len >= 2) {
            renderMathNode(alloc, tree, children.items[1], depth + 1, max_depth, out)?;
        }
        out.appendSlice("}^{") catch return error.OutOfMemory;
        if (children.items.len >= 3) {
            renderMathNode(alloc, tree, children.items[2], depth + 1, max_depth, out)?;
        }
        out.appendByte('}') catch return error.OutOfMemory;
        return;
    }

    // <mmultiscripts>: base (postsub postsup)* [<mprescripts/> (presub presup)*]
    if (strEq(tag, "mmultiscripts")) {
        let children = collectElementChildren(alloc, tree, node_id)?;
        defer children.deinit();
        if (children.items.len == 0) return;

        // Find <mprescripts> separator index if present
        let pre_idx: usize = children.items.len;
        let idx: usize = 1;
        while (idx < children.items.len) : (idx += 1) {
            if (strEq(tree.nodes.items[children.items[idx] as usize].tag, "mprescripts")) {
                pre_idx = idx;
                break;
            }
        }

        // Emit prescripts first: {}_{presub}^{presup}
        if (pre_idx + 1 < children.items.len) {
            let p = pre_idx + 1;
            while (p < children.items.len) : (p += 2) {
                const pre_sub = children.items[p];
                const has_pre_sup = p + 1 < children.items.len;
                const pre_sub_ok = !strEq(tree.nodes.items[pre_sub as usize].tag, "none");
                const pre_sup_ok = has_pre_sup && !strEq(tree.nodes.items[children.items[p + 1] as usize].tag, "none");
                if (pre_sub_ok || pre_sup_ok) {
                    out.appendSlice("{}") catch return error.OutOfMemory;
                    if (pre_sub_ok) {
                        out.appendSlice("_{") catch return error.OutOfMemory;
                        renderMathNode(alloc, tree, pre_sub, depth + 1, max_depth, out)?;
                        out.appendByte('}') catch return error.OutOfMemory;
                    }
                    if (pre_sup_ok) {
                        out.appendSlice("^{") catch return error.OutOfMemory;
                        renderMathNode(alloc, tree, children.items[p + 1], depth + 1, max_depth, out)?;
                        out.appendByte('}') catch return error.OutOfMemory;
                    }
                }
            }
        }

        // Emit base
        renderMathNode(alloc, tree, children.items[0], depth + 1, max_depth, out)?;

        // Emit postscripts
        let q: usize = 1;
        while (q < pre_idx) : (q += 2) {
            const post_sub = children.items[q];
            const has_post_sup = q + 1 < pre_idx;
            const post_sub_ok = !strEq(tree.nodes.items[post_sub as usize].tag, "none");
            const post_sup_ok = has_post_sup && !strEq(tree.nodes.items[children.items[q + 1] as usize].tag, "none");
            if (post_sub_ok) {
                out.appendSlice("_{") catch return error.OutOfMemory;
                renderMathNode(alloc, tree, post_sub, depth + 1, max_depth, out)?;
                out.appendByte('}') catch return error.OutOfMemory;
            }
            if (post_sup_ok) {
                out.appendSlice("^{") catch return error.OutOfMemory;
                renderMathNode(alloc, tree, children.items[q + 1], depth + 1, max_depth, out)?;
                out.appendByte('}') catch return error.OutOfMemory;
            }
        }
        return;
    }

    // <msqrt> -> \sqrt{...}
    if (strEq(tag, "msqrt")) {
        out.appendSlice("\\sqrt{") catch return error.OutOfMemory;
        renderMathChildren(alloc, tree, node_id, depth, max_depth, out)?;
        out.appendByte('}') catch return error.OutOfMemory;
        return;
    }

    // <mroot> -> \sqrt[idx]{base}
    if (strEq(tag, "mroot")) {
        let children = collectElementChildren(alloc, tree, node_id)?;
        defer children.deinit();
        out.appendSlice("\\sqrt") catch return error.OutOfMemory;
        if (children.items.len >= 2) {
            out.appendByte('[') catch return error.OutOfMemory;
            renderMathNode(alloc, tree, children.items[1], depth + 1, max_depth, out)?;
            out.appendByte(']') catch return error.OutOfMemory;
        }
        out.appendByte('{') catch return error.OutOfMemory;
        if (children.items.len >= 1) {
            renderMathNode(alloc, tree, children.items[0], depth + 1, max_depth, out)?;
        }
        out.appendByte('}') catch return error.OutOfMemory;
        return;
    }

    // <munder> / <mover> / <munderover>
    if (strEq(tag, "munder")) {
        let children = collectElementChildren(alloc, tree, node_id)?;
        defer children.deinit();
        if (children.items.len >= 1) {
            renderMathNode(alloc, tree, children.items[0], depth + 1, max_depth, out)?;
        }
        if (children.items.len >= 2) {
            out.appendSlice("_{") catch return error.OutOfMemory;
            renderMathNode(alloc, tree, children.items[1], depth + 1, max_depth, out)?;
            out.appendByte('}') catch return error.OutOfMemory;
        }
        return;
    }

    if (strEq(tag, "mover")) {
        let children = collectElementChildren(alloc, tree, node_id)?;
        defer children.deinit();
        if (children.items.len >= 1) {
            renderMathNode(alloc, tree, children.items[0], depth + 1, max_depth, out)?;
        }
        if (children.items.len >= 2) {
            out.appendSlice("^{") catch return error.OutOfMemory;
            renderMathNode(alloc, tree, children.items[1], depth + 1, max_depth, out)?;
            out.appendByte('}') catch return error.OutOfMemory;
        }
        return;
    }

    if (strEq(tag, "munderover")) {
        let children = collectElementChildren(alloc, tree, node_id)?;
        defer children.deinit();
        if (children.items.len >= 1) {
            renderMathNode(alloc, tree, children.items[0], depth + 1, max_depth, out)?;
        }
        if (children.items.len >= 2) {
            out.appendSlice("_{") catch return error.OutOfMemory;
            renderMathNode(alloc, tree, children.items[1], depth + 1, max_depth, out)?;
            out.appendByte('}') catch return error.OutOfMemory;
        }
        if (children.items.len >= 3) {
            out.appendSlice("^{") catch return error.OutOfMemory;
            renderMathNode(alloc, tree, children.items[2], depth + 1, max_depth, out)?;
            out.appendByte('}') catch return error.OutOfMemory;
        }
        return;
    }

    // <mfenced open="(" close=")" separators=",">
    // Automatically maps fenced <mtable> to pmatrix/bmatrix/Bmatrix/vmatrix/Vmatrix.
    if (strEq(tag, "mfenced")) {
        const open_ch = tree.getAttr(node_id, "open") ?? "(";
        const close_ch = tree.getAttr(node_id, "close") ?? ")";
        const sep = tree.getAttr(node_id, "separators") ?? ",";

        let children = collectElementChildren(alloc, tree, node_id)?;
        defer children.deinit();

        if (children.items.len == 1 && strEq(tree.nodes.items[children.items[0] as usize].tag, "mtable")) {
            if (env := matrixEnvForDelims(open_ch, close_ch)) {
                renderMatrixTable(alloc, tree, children.items[0], env, depth + 1, max_depth, out)?;
                return;
            }
        }

        out.appendSlice(open_ch) catch return error.OutOfMemory;
        let idx: usize = 0;
        while (idx < children.items.len) : (idx += 1) {
            if (idx > 0 && sep.len > 0) {
                const s_idx = if (idx - 1 < sep.len) idx - 1 else sep.len - 1;
                out.appendByte(sep[s_idx]) catch return error.OutOfMemory;
            }
            renderMathNode(alloc, tree, children.items[idx], depth + 1, max_depth, out)?;
        }
        out.appendSlice(close_ch) catch return error.OutOfMemory;
        return;
    }

    // <mrow>: detect `<mrow><mo>(</mo><mtable>...</mtable><mo>)</mo></mrow>` matrix pattern
    if (strEq(tag, "mrow")) {
        let children = collectElementChildren(alloc, tree, node_id)?;
        defer children.deinit();
        if (children.items.len == 3
            && strEq(tree.nodes.items[children.items[0] as usize].tag, "mo")
            && strEq(tree.nodes.items[children.items[1] as usize].tag, "mtable")
            && strEq(tree.nodes.items[children.items[2] as usize].tag, "mo"))
        {
            let o_buf = OwnedBytes.init(alloc);
            defer o_buf.deinit();
            let c_buf = OwnedBytes.init(alloc);
            defer c_buf.deinit();
            collectRawText(tree, children.items[0], *o_buf)?;
            collectRawText(tree, children.items[2], *c_buf)?;
            if (env := matrixEnvForDelims(o_buf.asSlice(), c_buf.asSlice())) {
                renderMatrixTable(alloc, tree, children.items[1], env, depth + 1, max_depth, out)?;
                return;
            }
        }
        renderMathChildren(alloc, tree, node_id, depth, max_depth, out)?;
        return;
    }

    // <mtable> -> \begin{matrix} ... \end{matrix}
    if (strEq(tag, "mtable")) {
        renderMatrixTable(alloc, tree, node_id, "matrix", depth, max_depth, out)?;
        return;
    }

    // Container fallback: <math>, <mtd>, etc.
    renderMathChildren(alloc, tree, node_id, depth, max_depth, out)?;
}

/// Converts a `<math>` element subtree to concise LaTeX wrapped in `$...$` or `$$...$$`.
pub fn renderMathMlToLatex(
    alloc: std.mem.Allocator,
    tree: DomTree,
    math_node_id: u32,
    depth: usize,
    max_depth: usize,
    out: *OwnedBytes,
): void ! std.mem.Allocator.Error {
    let body = OwnedBytes.init(alloc);
    defer body.deinit();

    renderMathNode(alloc, tree, math_node_id, depth, max_depth, *body)?;
    const trimmed = trimHtmlSpaces(body.asSlice());
    if (trimmed.len == 0) return;

    let is_block = false;
    if (disp := tree.getAttr(math_node_id, "display")) {
        if (eqIgnoreCase(trimHtmlSpaces(disp), "block")) {
            is_block = true;
        }
    }

    if (is_block) {
        out.appendSlice("$$") catch return error.OutOfMemory;
        out.appendSlice(trimmed) catch return error.OutOfMemory;
        out.appendSlice("$$") catch return error.OutOfMemory;
    } else {
        out.appendByte('$') catch return error.OutOfMemory;
        out.appendSlice(trimmed) catch return error.OutOfMemory;
        out.appendByte('$') catch return error.OutOfMemory;
    }
}

/// Returns true if a `<script>` element is a MathJax/TeX formula script (`type="math/tex..."`).
pub fn isMathTexScript(tree: DomTree, node_id: u32): bool {
    const n = tree.nodes.items[node_id as usize];
    if (n.kind != NodeKind.Element || !strEq(n.tag, "script")) return false;
    if (tp := tree.getAttr(node_id, "type")) {
        const t = trimHtmlSpaces(tp);
        if (startsWithIgnoreCase(t, "math/tex")) return true;
    }
    return false;
}

/// Renders a `<script type="math/tex">` or `<script type="math/tex; mode=display">` node.
pub fn renderMathTexScript(
    alloc: std.mem.Allocator,
    tree: DomTree,
    node_id: u32,
    out: *OwnedBytes,
): void ! std.mem.Allocator.Error {
    let raw = OwnedBytes.init(alloc);
    defer raw.deinit();
    collectRawText(tree, node_id, *raw)?;
    const tex = trimHtmlSpaces(raw.asSlice());
    if (tex.len == 0) return;

    let is_block = false;
    if (tp := tree.getAttr(node_id, "type")) {
        // Check for "mode=display"
        let i: usize = 0;
        const needle = "mode=display";
        while (i + needle.len <= tp.len) : (i += 1) {
            if (eqIgnoreCase(tp[i .. i + needle.len], needle)) {
                is_block = true;
                break;
            }
        }
    }

    if (is_block) {
        out.appendSlice("$$") catch return error.OutOfMemory;
        out.appendSlice(tex) catch return error.OutOfMemory;
        out.appendSlice("$$") catch return error.OutOfMemory;
    } else {
        out.appendByte('$') catch return error.OutOfMemory;
        out.appendSlice(tex) catch return error.OutOfMemory;
        out.appendByte('$') catch return error.OutOfMemory;
    }
}

/// Returns true if an element is a KaTeX or MathJax rendered math container
/// (`.katex`, `.katex-display`, `.MathJax`, `.MathJax_Display`, `mjx-container`).
pub fn isMathContainer(tree: DomTree, node_id: u32): bool {
    const n = tree.nodes.items[node_id as usize];
    if (n.kind != NodeKind.Element) return false;
    if (strEq(n.tag, "mjx-container")) return true;
    if (cls := tree.getAttr(node_id, "class")) {
        if (hasClassToken(cls, "katex-display")
            || hasClassToken(cls, "katex")
            || hasClassToken(cls, "MathJax_Display")
            || hasClassToken(cls, "MathJax"))
        {
            return true;
        }
    }
    return false;
}

fn findDescendantByTag(tree: DomTree, node_id: u32, target_tag: string, depth: usize, limit: usize): u32 {
    if (depth >= limit) return NO_NODE;
    let child = tree.nodes.items[node_id as usize].first_child;
    while (child != NO_NODE) {
        const cn = tree.nodes.items[child as usize];
        if (cn.kind == NodeKind.Element) {
            if (strEq(cn.tag, target_tag)) return child;
            const found = findDescendantByTag(tree, child, target_tag, depth + 1, limit);
            if (found != NO_NODE) return found;
        }
        child = cn.next_sibling;
    }
    return NO_NODE;
}

/// Extracts LaTeX from a KaTeX / MathJax container without duplicating aria-hidden visual copies.
/// Returns true if a formula was extracted; false if caller should fall back to normal traversal.
pub fn renderMathContainer(
    alloc: std.mem.Allocator,
    tree: DomTree,
    node_id: u32,
    depth: usize,
    max_depth: usize,
    out: *OwnedBytes,
): bool ! std.mem.Allocator.Error {
    let is_block = false;
    if (cls := tree.getAttr(node_id, "class")) {
        if (hasClassToken(cls, "katex-display") || hasClassToken(cls, "MathJax_Display")) {
            is_block = true;
        }
    }
    if (disp := tree.getAttr(node_id, "display")) {
        if (eqIgnoreCase(trimHtmlSpaces(disp), "true") || eqIgnoreCase(trimHtmlSpaces(disp), "block")) {
            is_block = true;
        }
    }

    // 1. Check direct data-tex / data-latex attribute
    const attr_tex = tree.getAttr(node_id, "data-tex") ?? tree.getAttr(node_id, "data-latex");
    if (t_raw := attr_tex) {
        const tex = trimHtmlSpaces(t_raw);
        if (tex.len > 0) {
            if (is_block) {
                out.appendSlice("$$") catch return error.OutOfMemory;
                out.appendSlice(tex) catch return error.OutOfMemory;
                out.appendSlice("$$") catch return error.OutOfMemory;
            } else {
                out.appendByte('$') catch return error.OutOfMemory;
                out.appendSlice(tex) catch return error.OutOfMemory;
                out.appendByte('$') catch return error.OutOfMemory;
            }
            return true;
        }
    }

    // 2. Look for embedded <math> (KaTeX .katex-mathml / MathJax assistive MathML)
    const math_id = findDescendantByTag(tree, node_id, "math", 0, 12);
    if (math_id != NO_NODE) {
        let body = OwnedBytes.init(alloc);
        defer body.deinit();
        renderMathNode(alloc, tree, math_id, depth + 1, max_depth, *body)?;
        const trimmed = trimHtmlSpaces(body.asSlice());
        if (trimmed.len > 0) {
            if (!is_block) {
                if (mdisp := tree.getAttr(math_id, "display")) {
                    if (eqIgnoreCase(trimHtmlSpaces(mdisp), "block")) {
                        is_block = true;
                    }
                }
            }
            if (is_block) {
                out.appendSlice("$$") catch return error.OutOfMemory;
                out.appendSlice(trimmed) catch return error.OutOfMemory;
                out.appendSlice("$$") catch return error.OutOfMemory;
            } else {
                out.appendByte('$') catch return error.OutOfMemory;
                out.appendSlice(trimmed) catch return error.OutOfMemory;
                out.appendByte('$') catch return error.OutOfMemory;
            }
            return true;
        }
    }

    // 3. Look for embedded <script type="math/tex">
    const script_id = findDescendantByTag(tree, node_id, "script", 0, 8);
    if (script_id != NO_NODE && isMathTexScript(tree, script_id)) {
        renderMathTexScript(alloc, tree, script_id, out)?;
        return true;
    }

    return false;
}
