// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-html2md | Synced: 2026-12-03
// Visibility/noise filtering and URL resolution utilities for html2md.

const std = @import("std");
import {
    DomTree,
    NodeKind,
    strEq,
    eqIgnoreCase,
    startsWithIgnoreCase,
    trimHtmlSpaces,
    isHtmlSpace,
} from "./dom.cp";
import { resolveUrlNormalized } from "./anchors.cp";

pub fn isNoiseTag(tag: string): bool {
    return strEq(tag, "script")
        || strEq(tag, "style")
        || strEq(tag, "noscript")
        || strEq(tag, "template")
        || strEq(tag, "head")
        || strEq(tag, "meta")
        || strEq(tag, "link")
        || strEq(tag, "base")
        || strEq(tag, "title");
}

fn stripImportant(raw: string): struct { val: string, important: bool } {
    const t = trimHtmlSpaces(raw);
    const suffix = "!important";
    if (t.len >= suffix.len && eqIgnoreCase(t[t.len - suffix.len .. t.len], suffix)) {
        return .{
            val: trimHtmlSpaces(t[0 .. t.len - suffix.len]),
            important: true,
        };
    }
    return .{ val: t, important: false };
}

/// Checks inline CSS style string for `display: none` or `visibility: hidden`,
/// respecting later declarations and `!important` precedence.
pub fn isHiddenByStyle(style: string): bool {
    let display_hidden = false;
    let display_important = false;
    let vis_hidden = false;
    let vis_important = false;

    let i: usize = 0;
    while (i < style.len) {
        let semi = i;
        while (semi < style.len && style[semi] != ';') : (semi += 1) {}
        const decl = style[i..semi];
        i = if (semi < style.len) semi + 1 else style.len;

        // Find ':'
        let colon: usize = 0;
        let found_colon = false;
        while (colon < decl.len) : (colon += 1) {
            if (decl[colon] == ':') {
                found_colon = true;
                break;
            }
        }
        if (!found_colon) continue;

        const prop = trimHtmlSpaces(decl[0..colon]);
        const parsed = stripImportant(decl[colon + 1 .. decl.len]);

        if (eqIgnoreCase(prop, "display")) {
            if (!(display_important && !parsed.important)) {
                display_hidden = eqIgnoreCase(parsed.val, "none");
                display_important = parsed.important;
            }
        } else if (eqIgnoreCase(prop, "visibility")) {
            if (!(vis_important && !parsed.important)) {
                vis_hidden = eqIgnoreCase(parsed.val, "hidden") || eqIgnoreCase(parsed.val, "collapse");
                vis_important = parsed.important;
            }
        }
    }

    return display_hidden || vis_hidden;
}

/// Returns true if an element should be skipped completely during conversion.
pub fn isHiddenNode(tree: DomTree, node_id: u32): bool {
    const n = tree.nodes.items[node_id as usize];
    if (n.kind != NodeKind.Element) return false;

    if (isNoiseTag(n.tag)) return true;

    // `hidden` boolean attribute (except hidden="until-found" if ever needed, still treat hidden as hidden)
    if (tree.hasAttr(node_id, "hidden")) return true;

    // `aria-hidden="true"`
    if (aria := tree.getAttr(node_id, "aria-hidden")) {
        if (eqIgnoreCase(trimHtmlSpaces(aria), "true")) {
            return true;
        }
    }

    // Inline style `display:none` or `visibility:hidden`
    if (style := tree.getAttr(node_id, "style")) {
        if (isHiddenByStyle(style)) {
            return true;
        }
    }

    return false;
}

/// Returns true if a URL uses an executable or unsafe scheme that should be stripped.
pub fn isUnsafeHref(url: string): bool {
    const t = trimHtmlSpaces(url);
    if (startsWithIgnoreCase(t, "javascript:")) return true;
    if (startsWithIgnoreCase(t, "vbscript:")) return true;
    if (startsWithIgnoreCase(t, "data:text/html")) return true;
    return false;
}

/// Resolves `raw_url` against an optional `base_url` with full RFC 3986 path normalization.
/// Returns an allocated UTF-8 slice owned by `alloc`.
pub fn resolveUrl(alloc: std.mem.Allocator, base_url: string?, raw_url: string): ([]u8) ! std.mem.Allocator.Error {
    return resolveUrlNormalized(alloc, base_url, raw_url);
}

/// Checks whether a string consists solely of HTML whitespace.
pub fn isBlankText(s: string): bool {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (!isHtmlSpace(s[i])) return false;
    }
    return true;
}
