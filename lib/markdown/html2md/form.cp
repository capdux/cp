// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-html2md/src/form.rs | Synced: 2026-12-03
// Form control extraction (<form>, <fieldset>, <legend>, <label>, <input>, <select>/<option>,
// <textarea>, <button>, <meter>, <progress>) into LLM-friendly Markdown.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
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
    tree: DomTree,
    node_id: u32,
    out: *OwnedBytes,
): void ! std.mem.Allocator.Error {
    const n = tree.nodes.items[node_id as usize];
    if (n.kind == NodeKind.Text) {
        out.appendSlice(n.text) catch return error.OutOfMemory;
        return;
    }
    if (n.kind == NodeKind.Element && isHiddenNode(tree, node_id)) return;
    let child = n.first_child;
    while (child != NO_NODE) {
        collectControlText(tree, child, out)?;
        child = tree.nodes.items[child as usize].next_sibling;
    }
}

fn appendCollapsedControlText(
    raw: string,
    out: *OwnedBytes,
): void ! std.mem.Allocator.Error {
    const t = trimHtmlSpaces(raw);
    let i: usize = 0;
    let prev_space = false;
    while (i < t.len) : (i += 1) {
        if (isHtmlSpace(t[i])) {
            if (!prev_space && out.length() > 0) {
                out.appendByte(' ') catch return error.OutOfMemory;
                prev_space = true;
            }
        } else {
            out.appendByte(t[i]) catch return error.OutOfMemory;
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
    out: *OwnedBytes,
): void ! std.mem.Allocator.Error {
    * = alloc;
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
            out.appendSlice("[x]") catch return error.OutOfMemory;
        } else {
            out.appendSlice("[ ]") catch return error.OutOfMemory;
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
            out.appendSlice(t) catch return error.OutOfMemory;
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
            out.appendByte('[') catch return error.OutOfMemory;
            out.appendSlice(t) catch return error.OutOfMemory;
            out.appendByte(']') catch return error.OutOfMemory;
        }
        return;
    }

    // Text-like inputs: prefer value, fall back to placeholder
    if (val := tree.getAttr(node_id, "value")) {
        const t = trimHtmlSpaces(val);
        if (t.len > 0) {
            out.appendSlice(t) catch return error.OutOfMemory;
            return;
        }
    }
    if (ph := tree.getAttr(node_id, "placeholder")) {
        const t = trimHtmlSpaces(ph);
        if (t.len > 0) {
            out.appendByte('[') catch return error.OutOfMemory;
            out.appendSlice(t) catch return error.OutOfMemory;
            out.appendByte(']') catch return error.OutOfMemory;
        }
    }
}

fn collectOptions(
    alloc: std.mem.Allocator,
    tree: DomTree,
    parent_id: u32,
    selected_list: *ManagedVec<[]u8>,
    first_fallback: *([]u8)?,
): void ! std.mem.Allocator.Error {
    let child = tree.nodes.items[parent_id as usize].first_child;
    while (child != NO_NODE) {
        const cn = tree.nodes.items[child as usize];
        if (cn.kind == NodeKind.Element && !isHiddenNode(tree, child)) {
            if (strEq(cn.tag, "optgroup")) {
                collectOptions(alloc, tree, child, selected_list, first_fallback)?;
            } else if (strEq(cn.tag, "option")) {
                let txt = OwnedBytes.init(alloc);
                defer txt.deinit();
                collectControlText(tree, child, *txt)?;
                let clean = OwnedBytes.init(alloc);
                defer clean.deinit();
                appendCollapsedControlText(txt.asSlice(), *clean)?;

                const label_slice = if (clean.length() > 0)
                    clean.asSlice()
                else
                    trimHtmlSpaces(tree.getAttr(child, "label") ?? tree.getAttr(child, "value") ?? "");

                if (label_slice.len > 0) {
                    if (tree.hasAttr(child, "selected")) {
                        const duped = unsafe { alloc.dupe(u8, label_slice) }?;
                        selected_list.push(duped) catch {
                            unsafe {
                                alloc.free(duped);
                            }
                            return error.OutOfMemory;
                        };
                    } else if (first_fallback.* == null && !tree.hasAttr(child, "disabled")) {
                        first_fallback.* = unsafe { alloc.dupe(u8, label_slice) }?;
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
    out: *OwnedBytes,
): void ! std.mem.Allocator.Error {
    let selected = ManagedVec<[]u8>.init(alloc);
    defer {
        unsafe {
            let i: usize = 0;
            while (i < selected.items.len) : (i += 1) {
                alloc.free(selected.items[i]);
            }
        }
        selected.deinit();
    }
    let first_fallback: ([]u8)? = null;
    defer {
        if (fb := first_fallback) {
            unsafe {
                alloc.free(fb);
            }
        }
    }

    collectOptions(alloc, tree, select_id, *selected, *first_fallback)?;

    if (selected.items.len > 0) {
        let i: usize = 0;
        while (i < selected.items.len) : (i += 1) {
            if (i > 0) out.appendSlice(", ") catch return error.OutOfMemory;
            out.appendSlice(selected.items[i]) catch return error.OutOfMemory;
        }
    } else if (fb := first_fallback) {
        out.appendSlice(fb) catch return error.OutOfMemory;
    }
}

/// Renders a `<textarea>` element's text content (or placeholder if empty).
pub fn renderTextareaControl(
    alloc: std.mem.Allocator,
    tree: DomTree,
    node_id: u32,
    out: *OwnedBytes,
): void ! std.mem.Allocator.Error {
    let raw = OwnedBytes.init(alloc);
    defer raw.deinit();
    collectControlText(tree, node_id, *raw)?;
    const t = trimHtmlSpaces(raw.asSlice());
    if (t.len > 0) {
        out.appendSlice(t) catch return error.OutOfMemory;
        return;
    }
    if (ph := tree.getAttr(node_id, "placeholder")) {
        const pt = trimHtmlSpaces(ph);
        if (pt.len > 0) {
            out.appendByte('[') catch return error.OutOfMemory;
            out.appendSlice(pt) catch return error.OutOfMemory;
            out.appendByte(']') catch return error.OutOfMemory;
        }
    }
}

/// Renders a `<button>` element as `[label]`.
pub fn renderButtonControl(
    alloc: std.mem.Allocator,
    tree: DomTree,
    node_id: u32,
    out: *OwnedBytes,
): void ! std.mem.Allocator.Error {
    let raw = OwnedBytes.init(alloc);
    defer raw.deinit();
    collectControlText(tree, node_id, *raw)?;
    let clean = OwnedBytes.init(alloc);
    defer clean.deinit();
    appendCollapsedControlText(raw.asSlice(), *clean)?;

    const label = if (clean.length() > 0)
        clean.asSlice()
    else
        trimHtmlSpaces(tree.getAttr(node_id, "aria-label") ?? tree.getAttr(node_id, "title") ?? "");

    if (label.len > 0) {
        out.appendByte('[') catch return error.OutOfMemory;
        out.appendSlice(label) catch return error.OutOfMemory;
        out.appendByte(']') catch return error.OutOfMemory;
    }
}

/// Renders `<meter>` or `<progress>` as `value/max` (or `value`), falling back to inner text.
pub fn renderMeterOrProgress(
    alloc: std.mem.Allocator,
    tree: DomTree,
    node_id: u32,
    out: *OwnedBytes,
): void ! std.mem.Allocator.Error {
    const val_opt = tree.getAttr(node_id, "value");
    const max_opt = tree.getAttr(node_id, "max");

    if (v := val_opt) {
        const vt = trimHtmlSpaces(v);
        if (vt.len > 0) {
            out.appendSlice(vt) catch return error.OutOfMemory;
            if (m := max_opt) {
                const mt = trimHtmlSpaces(m);
                if (mt.len > 0) {
                    out.appendByte('/') catch return error.OutOfMemory;
                    out.appendSlice(mt) catch return error.OutOfMemory;
                }
            }
            return;
        }
    }

    // Fallback to inner text
    let raw = OwnedBytes.init(alloc);
    defer raw.deinit();
    collectControlText(tree, node_id, *raw)?;
    appendCollapsedControlText(raw.asSlice(), out)?;
}
