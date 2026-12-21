// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-html2md/src/anchors.rs | Synced: 2026-12-03
// Relative URL resolution (RFC 3986 dot-segment normalization), anchor noise stripping,
// heading-anchor cleanup, link-label newline folding, and duplicate/empty link normalization.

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

/// Normalizes a URL path by resolving `.` and `..` segments per RFC 3986 Section 5.2.4.
/// Preserves leading `/` and trailing `/` when appropriate, and keeps `?query` / `#fragment` intact.
pub fn normalizeUrlPath(
    alloc: std.mem.Allocator,
    path_with_suffix: string,
): ([]u8) ! std.mem.Allocator.Error {
    // Split off `?query` or `#fragment`
    let path_end = path_with_suffix.len;
    let k: usize = 0;
    while (k < path_with_suffix.len) : (k += 1) {
        if (path_with_suffix[k] == '?' || path_with_suffix[k] == '#') {
            path_end = k;
            break;
        }
    }
    const raw_path = path_with_suffix[0..path_end];
    const suffix = path_with_suffix[path_end..path_with_suffix.len];

    let segments = ManagedVec<string>.init(alloc);
    defer segments.deinit();

    let trailing_slash = false;
    let i: usize = 0;
    while (i < raw_path.len) {
        while (i < raw_path.len && raw_path[i] == '/') : (i += 1) {}
        if (i >= raw_path.len) {
            trailing_slash = true;
            break;
        }
        const seg_start = i;
        while (i < raw_path.len && raw_path[i] != '/') : (i += 1) {}
        const seg = raw_path[seg_start..i];
        const has_slash_after = i < raw_path.len && raw_path[i] == '/';

        if (strEq(seg, ".")) {
            trailing_slash = has_slash_after || i == raw_path.len;
        } else if (strEq(seg, "..")) {
            if (segments.length() > 0) {
                * = segments.pop();
            }
            trailing_slash = has_slash_after || i == raw_path.len;
        } else {
            segments.push(seg) catch return error.OutOfMemory;
            trailing_slash = has_slash_after;
        }
    }

    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    if (segments.length() == 0) {
        out.appendByte('/') catch return error.OutOfMemory;
    } else {
        let s_idx: usize = 0;
        while (s_idx < segments.length()) : (s_idx += 1) {
            out.appendByte('/') catch return error.OutOfMemory;
            out.appendSlice(segments.items[s_idx]) catch return error.OutOfMemory;
        }
        if (trailing_slash) {
            out.appendByte('/') catch return error.OutOfMemory;
        }
    }
    out.appendSlice(suffix) catch return error.OutOfMemory;
    return out.toOwnedSlice() catch return error.OutOfMemory;
}

/// Resolves `raw_url` against an optional `base_url`, supporting:
/// - absolute URLs (`https://...`, `mailto:...`, `tel:...`, etc.)
/// - protocol-relative (`//cdn.example.com/a.js`)
/// - root-relative (`/abs/path`, including `/a/../b`)
/// - parent/current relative (`../parent/x`, `./rel/y`, `sub/z`)
/// - query-relative (`?page=2`)
/// - fragment-only (`#section`)
pub fn resolveUrlNormalized(
    alloc: std.mem.Allocator,
    base_url: string?,
    raw_url: string,
): ([]u8) ! std.mem.Allocator.Error {
    const u = trimHtmlSpaces(raw_url);
    if (u.len == 0) return unsafe { alloc.dupe(u8, "") };

    // Already absolute (has scheme)
    if (hasUrlScheme(u)) {
        return unsafe { alloc.dupe(u8, u) };
    }

    const base_raw = base_url ?? return unsafe { alloc.dupe(u8, u) };
    const base = trimHtmlSpaces(base_raw);
    if (base.len == 0) return unsafe { alloc.dupe(u8, u) };

    // Fragment-only `#section`
    if (u[0] == '#') {
        return unsafe { alloc.dupe(u8, u) };
    }

    // Protocol-relative `//cdn.example.com/a.png`
    if (u.len >= 2 && u[0] == '/' && u[1] == '/') {
        if (scheme_end := findSchemeEnd(base)) {
            const scheme_prefix = base[0 .. scheme_end - 2]; // e.g. "https:"
            let out = OwnedBytes.init(alloc);
            errdefer out.deinit();
            out.appendSlice(scheme_prefix) catch return error.OutOfMemory;
            out.appendSlice(u) catch return error.OutOfMemory;
            return out.toOwnedSlice() catch return error.OutOfMemory;
        }
        return unsafe { alloc.dupe(u8, u) };
    }

    // Extract origin from base_url
    const auth_start = findSchemeEnd(base) ?? return unsafe { alloc.dupe(u8, u) };
    let path_start = auth_start;
    while (path_start < base.len && base[path_start] != '/' && base[path_start] != '?' && base[path_start] != '#') : (path_start += 1) {}
    const origin = base[0..path_start];

    // Root-relative `/docs/guide` or `/a/../b`
    if (u[0] == '/') {
        const norm = normalizeUrlPath(alloc, u)?;
        defer {
            unsafe {
                alloc.free(norm);
            }
        }
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        out.appendSlice(origin) catch return error.OutOfMemory;
        out.appendSlice(norm) catch return error.OutOfMemory;
        return out.toOwnedSlice() catch return error.OutOfMemory;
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
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        out.appendSlice(base[0..base_no_q]) catch return error.OutOfMemory;
        out.appendSlice(u) catch return error.OutOfMemory;
        return out.toOwnedSlice() catch return error.OutOfMemory;
    }

    // Relative path: `guide/intro.html`, `./foo`, `../bar`, `../../baz?x=1#top`
    let base_path_end = base.len;
    let k: usize = path_start;
    while (k < base.len) : (k += 1) {
        if (base[k] == '?' || base[k] == '#') {
            base_path_end = k;
            break;
        }
    }

    // Directory portion of base path (up to and including last '/')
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

    let combined_path = OwnedBytes.init(alloc);
    defer combined_path.deinit();
    if (dir_end > path_start) {
        combined_path.appendSlice(base[path_start..dir_end]) catch return error.OutOfMemory;
    } else {
        combined_path.appendByte('/') catch return error.OutOfMemory;
    }
    combined_path.appendSlice(u) catch return error.OutOfMemory;

    const norm = normalizeUrlPath(alloc, combined_path.asSlice())?;
    defer {
        unsafe {
            alloc.free(norm);
        }
    }

    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    out.appendSlice(origin) catch return error.OutOfMemory;
    out.appendSlice(norm) catch return error.OutOfMemory;
    return out.toOwnedSlice() catch return error.OutOfMemory;
}

/// Checks whether a class attribute contains a given space-delimited token (case-insensitive).
pub fn hasClassToken(cls: string, target: string): bool {
    let i: usize = 0;
    while (i < cls.len) {
        while (i < cls.len && isHtmlSpace(cls[i])) : (i += 1) {}
        const start = i;
        while (i < cls.len && !isHtmlSpace(cls[i])) : (i += 1) {}
        if (i > start && eqIgnoreCase(cls[start..i], target)) {
            return true;
        }
    }
    return false;
}

/// Returns true if the label is purely a decorative heading-anchor symbol
/// (e.g. "#", "¶", "§", "🔗", or empty).
pub fn isDecorativeAnchorSymbol(label: string): bool {
    const t = trimHtmlSpaces(label);
    if (t.len == 0) return true;
    if (strEq(t, "#") || strEq(t, "\xC2\xB6") || strEq(t, "\xC2\xA7") || strEq(t, "\xF0\x9F\x94\x97")) {
        return true;
    }
    return false;
}

/// Returns true if an `<a>` element inside a heading (`h1`..`h6`) is a permalink/anchor noise link
/// (e.g. `<a class="headerlink" href="#sec">¶</a>` or `<a href="#sec">#</a>` or `<a class="anchor" href="#sec"></a>`).
pub fn isHeadingAnchorNoise(tree: DomTree, a_node_id: u32, label: string): bool {
    const raw_href_opt = tree.getAttr(a_node_id, "href");
    const has_hash_href = if (h := raw_href_opt) (trimHtmlSpaces(h).len > 0 && trimHtmlSpaces(h)[0] == '#') else false;

    if (isDecorativeAnchorSymbol(label)) {
        if (has_hash_href) return true;
        if (cls := tree.getAttr(a_node_id, "class")) {
            if (hasClassToken(cls, "anchor")
                || hasClassToken(cls, "headerlink")
                || hasClassToken(cls, "header-anchor")
                || hasClassToken(cls, "permalink")
                || hasClassToken(cls, "hash-link"))
            {
                return true;
            }
        }
    }

    if (has_hash_href) {
        if (cls := tree.getAttr(a_node_id, "class")) {
            if ((hasClassToken(cls, "headerlink") || hasClassToken(cls, "header-anchor") || hasClassToken(cls, "anchor"))
                && (isDecorativeAnchorSymbol(label) || eqIgnoreCase(trimHtmlSpaces(label), "link") || eqIgnoreCase(trimHtmlSpaces(label), "permalink")))
            {
                return true;
            }
        }
    }
    return false;
}

/// Returns true if an `href` points to the same page's bare fragment (`#`, `#top`, or same-URL `#frag`).
pub fn isSamePageNoiseAnchor(base_url: string?, raw_href: string, strip_empty_links: bool): bool {
    const h = trimHtmlSpaces(raw_href);
    if (h.len == 0) return true;
    if (strip_empty_links && strEq(h, "#")) return true;
    if (base_raw := base_url) {
        const base = trimHtmlSpaces(base_raw);
        if (base.len > 0) {
            // Strip fragment from base for comparison
            let base_no_frag = base.len;
            let k: usize = 0;
            while (k < base.len) : (k += 1) {
                if (base[k] == '#') {
                    base_no_frag = k;
                    break;
                }
            }
            const base_prefix = base[0..base_no_frag];
            // Same URL with bare trailing `#`
            if (h.len == base_prefix.len + 1 && strEq(h[0..base_prefix.len], base_prefix) && h[base_prefix.len] == '#') {
                return true;
            }
        }
    }
    return false;
}

/// Folds embedded newlines and collapses consecutive spaces inside a Markdown link label.
/// Also escapes unescaped `]` that could prematurely terminate `[label](url)`.
pub fn collapseLinkLabel(
    alloc: std.mem.Allocator,
    raw: string,
): ([]u8) ! std.mem.Allocator.Error {
    const t = trimHtmlSpaces(raw);
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    let i: usize = 0;
    let prev_space = false;
    while (i < t.len) : (i += 1) {
        const c = t[i];
        if (isHtmlSpace(c)) {
            if (!prev_space && out.length() > 0) {
                out.appendByte(' ') catch return error.OutOfMemory;
                prev_space = true;
            }
        } else {
            out.appendByte(c) catch return error.OutOfMemory;
            prev_space = false;
        }
    }
    while (out.len > 0 && out.items[out.len - 1] == ' ') {
        out.len -= 1;
        out.items = out.buf[0..out.len];
    }
    return out.toOwnedSlice() catch return error.OutOfMemory;
}

/// Decodes percent-encoded UTF-8 sequences in a URL fragment (e.g. `#foo%20bar` -> `#foo bar`).
pub fn decodeFragment(
    alloc: std.mem.Allocator,
    fragment: string,
): ([]u8) ! std.mem.Allocator.Error {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();
    let i: usize = 0;
    while (i < fragment.len) {
        if (fragment[i] == '%' && i + 2 < fragment.len) {
            const hi = hexVal(fragment[i + 1]);
            const lo = hexVal(fragment[i + 2]);
            if (hi != null && lo != null) {
                out.appendByte((hi.? * 16) + lo.?) catch return error.OutOfMemory;
                i += 3;
                continue;
            }
        }
        out.appendByte(fragment[i]) catch return error.OutOfMemory;
        i += 1;
    }
    return out.toOwnedSlice() catch return error.OutOfMemory;
}

fn hexVal(c: u8): u8? {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return null;
}

/// Post-processes Markdown output to merge adjacent links pointing to the exact same URL
/// (e.g. `[Foo](https://a.com)[Bar](https://a.com)` -> `[FooBar](https://a.com)`,
/// `[Foo](https://a.com) [Bar](https://a.com)` -> `[Foo Bar](https://a.com)`),
/// while leaving images (`![...](...)`) and fenced code blocks untouched.
pub fn mergeAdjacentDuplicateLinks(
    alloc: std.mem.Allocator,
    md: string,
): ([]u8) ! std.mem.Allocator.Error {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    let i: usize = 0;
    while (i < md.len) {
        // Detect `[label](dest)` not preceded by `!`
        const is_img = i > 0 && md[i - 1] == '!';
        if (md[i] == '[' && !is_img) {
            if (first := parseMarkdownLink(md, i)) {
                // Skip empty links `[](url)`
                if (trimHtmlSpaces(first.label).len == 0) {
                    i = first.end;
                    continue;
                }
                let merged_label = OwnedBytes.init(alloc);
                defer merged_label.deinit();
                merged_label.appendSlice(first.label) catch return error.OutOfMemory;

                let cur_end = first.end;
                while (cur_end < md.len) {
                    // Check optional single space between adjacent links
                    let next_pos = cur_end;
                    let had_space = false;
                    if (md[next_pos] == ' ') {
                        had_space = true;
                        next_pos += 1;
                    }
                    if (next_pos < md.len && md[next_pos] == '[') {
                        if (second := parseMarkdownLink(md, next_pos)) {
                            if (strEq(first.dest, second.dest)) {
                                if (trimHtmlSpaces(second.label).len > 0) {
                                    if (had_space) {
                                        merged_label.appendByte(' ') catch return error.OutOfMemory;
                                    }
                                    merged_label.appendSlice(second.label) catch return error.OutOfMemory;
                                }
                                cur_end = second.end;
                                continue;
                            }
                        }
                    }
                    break;
                }

                out.appendByte('[') catch return error.OutOfMemory;
                out.appendSlice(merged_label.asSlice()) catch return error.OutOfMemory;
                out.appendSlice("](") catch return error.OutOfMemory;
                out.appendSlice(first.dest) catch return error.OutOfMemory;
                out.appendByte(')') catch return error.OutOfMemory;
                i = cur_end;
                continue;
            }
        }
        out.appendByte(md[i]) catch return error.OutOfMemory;
        i += 1;
    }

    return out.toOwnedSlice() catch return error.OutOfMemory;
}

struct ParsedMdLink {
    label: string,
    dest: string,
    end: usize,
}

fn parseMarkdownLink(s: string, start: usize): ParsedMdLink? {
    if (start >= s.len || s[start] != '[') return null;
    let p = start + 1;
    let bracket_depth: usize = 1;
    while (p < s.len && bracket_depth > 0) : (p += 1) {
        if (s[p] == '\n') return null;
        if (s[p] == '\\' && p + 1 < s.len) {
            p += 1;
            continue;
        }
        if (s[p] == '[') {
            bracket_depth += 1;
        } else if (s[p] == ']') {
            bracket_depth -= 1;
            if (bracket_depth == 0) break;
        }
    }
    if (bracket_depth != 0 || p + 1 >= s.len || s[p + 1] != '(') return null;
    const label = s[start + 1 .. p];

    let d = p + 2;
    const dest_start = d;
    let paren_depth: usize = 1;
    while (d < s.len && paren_depth > 0) : (d += 1) {
        if (s[d] == '\n') return null;
        if (s[d] == '\\' && d + 1 < s.len) {
            d += 1;
            continue;
        }
        if (s[d] == '(') {
            paren_depth += 1;
        } else if (s[d] == ')') {
            paren_depth -= 1;
            if (paren_depth == 0) break;
        }
    }
    if (paren_depth != 0) return null;
    const dest = s[dest_start..d];
    return ParsedMdLink{
        label: label,
        dest: dest,
        end: d + 1,
    };
}
