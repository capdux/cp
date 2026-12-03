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

fn hasUrlScheme(url: string): bool {
    if (url.len == 0) return false;
    const c0 = url[0];
    if (!((c0 >= 'a' && c0 <= 'z') || (c0 >= 'A' && c0 <= 'Z'))) return false;
    let i: usize = 1;
    while (i < url.len) : (i += 1) {
        const c = url[i];
        if (c == ':') return true;
        const ok = (c >= 'a' && c <= 'z')
            || (c >= 'A' && c <= 'Z')
            || (c >= '0' && c <= '9')
            || c == '+'
            || c == '-'
            || c == '.';
        if (!ok) return false;
    }
    return false;
}

fn findSchemeEnd(url: string): usize? {
    let i: usize = 0;
    while (i + 2 < url.len) : (i += 1) {
        if (url[i] == ':' && url[i + 1] == '/' && url[i + 2] == '/') {
            return i + 3;
        }
    }
    return null;
}

/// Resolves `raw_url` against an optional `base_url`.
/// Returns an allocated UTF-8 slice owned by `alloc`.
pub fn resolveUrl(alloc: std.mem.Allocator, base_url: string?, raw_url: string): ([]u8) ! std.mem.Allocator.Error {
    const u = trimHtmlSpaces(raw_url);
    if (u.len == 0) return alloc.dupe(u8, "");

    // Already absolute (has scheme) or fragment-only without base
    if (hasUrlScheme(u)) {
        return alloc.dupe(u8, u);
    }

    const base_raw = base_url ?? return alloc.dupe(u8, u);
    const base = trimHtmlSpaces(base_raw);
    if (base.len == 0) return alloc.dupe(u8, u);

    // Fragment-only `#section`
    if (u[0] == '#') {
        // Keep fragment links concise unless caller wants full resolution; keep as-is when anchor
        return alloc.dupe(u8, u);
    }

    // Protocol-relative `//cdn.example.com/a.png`
    if (u.len >= 2 && u[0] == '/' && u[1] == '/') {
        if (scheme_end := findSchemeEnd(base)) {
            const scheme_prefix = base[0 .. scheme_end - 2]; // e.g. "https:"
            let out: std.ArrayList(u8) = .empty;
            errdefer out.deinit(alloc);
            out.appendSlice(alloc, scheme_prefix)?;
            out.appendSlice(alloc, u)?;
            return out.toOwnedSlice(alloc);
        }
        return alloc.dupe(u8, u);
    }

    // Origin extraction from base_url
    const auth_start = findSchemeEnd(base) ?? return alloc.dupe(u8, u);
    let path_start = auth_start;
    while (path_start < base.len && base[path_start] != '/' && base[path_start] != '?' && base[path_start] != '#') : (path_start += 1) {}
    const origin = base[0..path_start];

    // Root-relative `/docs/guide`
    if (u[0] == '/') {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(alloc);
        out.appendSlice(alloc, origin)?;
        out.appendSlice(alloc, u)?;
        return out.toOwnedSlice(alloc);
    }

    // Query-relative `?page=2`
    if (u[0] == '?') {
        let base_no_q = base.len;
        let k: usize = 0;
        while (k < base.len) : (k += 1) {
            if (base[k] == '?' || base[k] == '#') {
                base_no_q = k;
                break;
            }
        }
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(alloc);
        out.appendSlice(alloc, base[0..base_no_q])?;
        out.appendSlice(alloc, u)?;
        return out.toOwnedSlice(alloc);
    }

    // Relative path `guide/intro.html` or `./foo` or `../bar`
    let base_path_end = base.len;
    let k: usize = path_start;
    while (k < base.len) : (k += 1) {
        if (base[k] == '?' || base[k] == '#') {
            base_path_end = k;
            break;
        }
    }

    // Find last '/' in base path to get directory
    let dir_end = path_start;
    if (base_path_end > path_start) {
        let rev = base_path_end;
        while (rev > path_start) {
            rev -= 1;
            if (base[rev] == '/') {
                dir_end = rev + 1;
                break;
            }
        }
    }

    // Strip leading "./"
    let rel = u;
    while (rel.len >= 2 && rel[0] == '.' && rel[1] == '/') {
        rel = rel[2..rel.len];
    }

    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    out.appendSlice(alloc, origin)?;
    if (dir_end > path_start) {
        out.appendSlice(alloc, base[path_start..dir_end])?;
    } else {
        out.append(alloc, '/')?;
    }
    out.appendSlice(alloc, rel)?;
    return out.toOwnedSlice(alloc);
}

/// Checks whether a string consists solely of HTML whitespace.
pub fn isBlankText(s: string): bool {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (!isHtmlSpace(s[i])) return false;
    }
    return true;
}
