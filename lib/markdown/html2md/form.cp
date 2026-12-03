// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-html2md/src/form.rs | Synced: 2026-12-03
// Form control extraction (<form>, <fieldset>, <legend>, <label>, <input>, <select>/<option>,
// <textarea>, <button>, <meter>, <progress>) into LLM-friendly Markdown.

const std = @import("std");
import {
    DomTree,
    NodeKind,
    NO_NODE,
    strEq,
    eqIgnoreCase,
    trimHtmlSpaces,
    isHtmlSpace,
} from "./dom.cp";
import { isHiddenNode } from "./visibility.cp";

fn collectControlText(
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
    if (n.kind == NodeKind.Element && isHiddenNode(tree, node_id)) return;
    let child = n.first_child;
    while (child != NO_NODE) {
        collectControlText(alloc, tree, child, out)?;
        child = tree.nodes.items[child as usize].next_sibling;
    }
}

fn appendCollapsedControlText(
    alloc: std.mem.Allocator,
    raw: string,
    out: *std.ArrayList(u8),
): void ! std.mem.Allocator.Error {
    const t = trimHtmlSpaces(raw);
    let i: usize = 0;
    let prev_space = false;
    while (i < t.len) : (i += 1) {
        if (isHtmlSpace(t[i])) {
            if (!prev_space && out.items.len > 0) {
                out.append(alloc, ' ')?;
                prev_space = true;
            }
        } else {
            out.append(alloc, t[i])?;
            prev_space = false;
        }
    }
}

/// Renders an `<input>` element to LLM-readable Markdown:
/// - `checkbox` / `radio`: `[x]` (checked) or `[ ]` (unchecked)
/// - `hidden` / `password` / `file`: filtered out (no output)
/// - `submit` / `button` / `reset`: `[value]` / `[aria-label]` / `[title]`
/// - `image`: `alt` / `aria-label` / `title`
/// - `text` / `email` / `search` / `url` / `tel` / `number` / `date` / etc.: `value` or `[placeholder]`
pub fn renderInputControl(
    alloc: std.mem.Allocator,
    tree: DomTree,
    node_id: u32,
    out: *std.ArrayList(u8),
): void ! std.mem.Allocator.Error {
    const kind = trimHtmlSpaces(tree.getAttr(node_id, "type") ?? "text");

    // Excluded sensitive / non-visual inputs
    if (eqIgnoreCase(kind, "hidden")
        || eqIgnoreCase(kind, "password")
        || eqIgnoreCase(kind, "file"))
    {
        return;
    }

    // Checkbox / radio state
    if (eqIgnoreCase(kind, "checkbox") || eqIgnoreCase(kind, "radio")) {
        const is_checked = tree.hasAttr(node_id, "checked");
        if (is_checked) {
            out.appendSlice(alloc, "[x]")?;
        } else {
            out.appendSlice(alloc, "[ ]")?;
        }
        return;
    }

    // Image input
    if (eqIgnoreCase(kind, "image")) {
        const label = tree.getAttr(node_id, "alt")
            ?? tree.getAttr(node_id, "aria-label")
            ?? tree.getAttr(node_id, "title")
            ?? "";
        const t = trimHtmlSpaces(label);
        if (t.len > 0) {
            out.appendSlice(alloc, t)?;
        }
        return;
    }

    // Submit / button / reset
    if (eqIgnoreCase(kind, "submit") || eqIgnoreCase(kind, "button") || eqIgnoreCase(kind, "reset")) {
        const raw = tree.getAttr(node_id, "value")
            ?? tree.getAttr(node_id, "aria-label")
            ?? tree.getAttr(node_id, "title")
            ?? (if (eqIgnoreCase(kind, "submit")) "Submit" else if (eqIgnoreCase(kind, "reset")) "Reset" else "");
        const t = trimHtmlSpaces(raw);
        if (t.len > 0) {
            out.append(alloc, '[')?;
            out.appendSlice(alloc, t)?;
            out.append(alloc, ']')?;
        }
        return;
    }

    // Text-like inputs: prefer value, fall back to placeholder
    if (val := tree.getAttr(node_id, "value")) {
        const t = trimHtmlSpaces(val);
        if (t.len > 0) {
            out.appendSlice(alloc, t)?;
            return;
        }
    }
    if (ph := tree.getAttr(node_id, "placeholder")) {
        const t = trimHtmlSpaces(ph);
        if (t.len > 0) {
            out.append(alloc, '[')?;
            out.appendSlice(alloc, t)?;
            out.append(alloc, ']')?;
        }
    }
}

fn collectOptions(
    alloc: std.mem.Allocator,
    tree: DomTree,
    parent_id: u32,
    selected_list: *std.ArrayList([]u8),
    first_fallback: *([]u8)?,
): void ! std.mem.Allocator.Error {
    let child = tree.nodes.items[parent_id as usize].first_child;
    while (child != NO_NODE) {
        const cn = tree.nodes.items[child as usize];
        if (cn.kind == NodeKind.Element && !isHiddenNode(tree, child)) {
            if (strEq(cn.tag, "optgroup")) {
                collectOptions(alloc, tree, child, selected_list, first_fallback)?;
            } else if (strEq(cn.tag, "option")) {
                let txt: std.ArrayList(u8) = .empty;
                defer txt.deinit(alloc);
                collectControlText(alloc, tree, child, *txt)?;
                let clean: std.ArrayList(u8) = .empty;
                defer clean.deinit(alloc);
                appendCollapsedControlText(alloc, txt.items, *clean)?;

                const label_slice = if (clean.items.len > 0)
                    clean.items
                else
                    trimHtmlSpaces(tree.getAttr(child, "label") ?? tree.getAttr(child, "value") ?? "");

                if (label_slice.len > 0) {
                    if (tree.hasAttr(child, "selected")) {
                        const duped = alloc.dupe(u8, label_slice)?;
                        selected_list.append(alloc, duped)?;
                    } else if (first_fallback.* == null && !tree.hasAttr(child, "disabled")) {
                        first_fallback.* = alloc.dupe(u8, label_slice)?;
                    }
                }
            }
        }
        child = cn.next_sibling;
    }
}

/// Renders a `<select>` control by outputting selected `<option>` labels (comma-separated),
/// or the first enabled `<option>` if none is explicitly marked `selected`.
pub fn renderSelectControl(
    alloc: std.mem.Allocator,
    tree: DomTree,
    select_id: u32,
    out: *std.ArrayList(u8),
): void ! std.mem.Allocator.Error {
    let selected: std.ArrayList([]u8) = .empty;
    defer {
        let i: usize = 0;
        while (i < selected.items.len) : (i += 1) {
            alloc.free(selected.items[i]);
        }
        selected.deinit(alloc);
    }
    let first_fallback: ([]u8)? = null;
    defer {
        if (fb := first_fallback) alloc.free(fb);
    }

    collectOptions(alloc, tree, select_id, *selected, *first_fallback)?;

    if (selected.items.len > 0) {
        let i: usize = 0;
        while (i < selected.items.len) : (i += 1) {
            if (i > 0) out.appendSlice(alloc, ", ")?;
            out.appendSlice(alloc, selected.items[i])?;
        }
    } else if (fb := first_fallback) {
        out.appendSlice(alloc, fb)?;
    }
}

/// Renders a `<textarea>` element's text content (or placeholder if empty).
pub fn renderTextareaControl(
    alloc: std.mem.Allocator,
    tree: DomTree,
    node_id: u32,
    out: *std.ArrayList(u8),
): void ! std.mem.Allocator.Error {
    let raw: std.ArrayList(u8) = .empty;
    defer raw.deinit(alloc);
    collectControlText(alloc, tree, node_id, *raw)?;
    const t = trimHtmlSpaces(raw.items);
    if (t.len > 0) {
        out.appendSlice(alloc, t)?;
        return;
    }
    if (ph := tree.getAttr(node_id, "placeholder")) {
        const pt = trimHtmlSpaces(ph);
        if (pt.len > 0) {
            out.append(alloc, '[')?;
            out.appendSlice(alloc, pt)?;
            out.append(alloc, ']')?;
        }
    }
}

/// Renders a `<button>` element as `[label]`.
pub fn renderButtonControl(
    alloc: std.mem.Allocator,
    tree: DomTree,
    node_id: u32,
    out: *std.ArrayList(u8),
): void ! std.mem.Allocator.Error {
    let raw: std.ArrayList(u8) = .empty;
    defer raw.deinit(alloc);
    collectControlText(alloc, tree, node_id, *raw)?;
    let clean: std.ArrayList(u8) = .empty;
    defer clean.deinit(alloc);
    appendCollapsedControlText(alloc, raw.items, *clean)?;

    const label = if (clean.items.len > 0)
        clean.items
    else
        trimHtmlSpaces(tree.getAttr(node_id, "aria-label") ?? tree.getAttr(node_id, "title") ?? "");

    if (label.len > 0) {
        out.append(alloc, '[')?;
        out.appendSlice(alloc, label)?;
        out.append(alloc, ']')?;
    }
}

/// Renders `<meter>` or `<progress>` as `value/max` (or `value`), falling back to inner text.
pub fn renderMeterOrProgress(
    alloc: std.mem.Allocator,
    tree: DomTree,
    node_id: u32,
    out: *std.ArrayList(u8),
): void ! std.mem.Allocator.Error {
    const val_opt = tree.getAttr(node_id, "value");
    const max_opt = tree.getAttr(node_id, "max");

    if (v := val_opt) {
        const vt = trimHtmlSpaces(v);
        if (vt.len > 0) {
            out.appendSlice(alloc, vt)?;
            if (m := max_opt) {
                const mt = trimHtmlSpaces(m);
                if (mt.len > 0) {
                    out.append(alloc, '/')?;
                    out.appendSlice(alloc, mt)?;
                }
            }
            return;
        }
    }

    // Fallback to inner text
    let raw: std.ArrayList(u8) = .empty;
    defer raw.deinit(alloc);
    collectControlText(alloc, tree, node_id, *raw)?;
    appendCollapsedControlText(alloc, raw.items, out)?;
}
