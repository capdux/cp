// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-html2md/src/media.rs | Synced: 2026-12-03
// Media & lazy-loading extraction: img (src, srcset, data-src, data-lazy-src, data-original,
// placeholder filtering), picture/source, figure/figcaption, video (poster + sources), audio, iframe.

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
    asciiLower,
} from "./dom.cp";
import { isHiddenNode } from "./visibility.cp";
import { resolveUrlNormalized } from "./anchors.cp";

@[Copy, Clone, PartialEq, Debug, Hash]
pub struct SrcsetCandidate {
    pub url: string,
    pub width: u64?,
    pub height: u64?,
    pub density: f64?,
}

fn containsSubstrIgnoreCase(haystack: string, needle: string): bool {
    if (needle.len == 0) return true;
    if (needle.len > haystack.len) return false;
    let i: usize = 0;
    while (i + needle.len <= haystack.len) : (i += 1) {
        if (eqIgnoreCase(haystack[i .. i + needle.len], needle)) return true;
    }
    return false;
}

/// Returns true if a URL is safe for media or link resources.
pub fn isSafeMediaUrl(raw: string, allow_data_image: bool): bool {
    const t = trimHtmlSpaces(raw);
    if (t.len == 0) return false;
    if (t[0] == '#') return false;
    if (eqIgnoreCase(t, "about:blank")) return false;

    // Find ':' before '/', '#', '?'
    let i: usize = 0;
    let colon: usize? = null;
    while (i < t.len) : (i += 1) {
        const c = t[i];
        if (c == '/' || c == '#' || c == '?') break;
        if (c == ':') {
            colon = i;
            break;
        }
    }
    if (colon == null) return true; // Relative URL

    const scheme = t[0..colon.?];
    if (eqIgnoreCase(scheme, "http")
        || eqIgnoreCase(scheme, "https")
        || eqIgnoreCase(scheme, "ftp")
        || eqIgnoreCase(scheme, "file")
        || eqIgnoreCase(scheme, "blob"))
    {
        return true;
    }
    if (allow_data_image && startsWithIgnoreCase(t, "data:image/")) {
        return true;
    }
    return false;
}

/// Detects common lazy-loading placeholder image URLs (1x1 transparent GIF/SVG, spacer/blank/loading).
pub fn isPlaceholderImageUrl(raw: string): bool {
    const t = trimHtmlSpaces(raw);
    if (t.len == 0) return true;
    if (startsWithIgnoreCase(t, "data:image/gif;base64,R0lGOD")) return true;
    if (startsWithIgnoreCase(t, "data:image/svg+xml")) {
        // Inline tiny SVG placeholder (typically <svg .../> without real artwork)
        if (t.len < 256) return true;
    }
    if (containsSubstrIgnoreCase(t, "spacer.gif")
        || containsSubstrIgnoreCase(t, "blank.gif")
        || containsSubstrIgnoreCase(t, "pixel.gif")
        || containsSubstrIgnoreCase(t, "transparent.png")
        || containsSubstrIgnoreCase(t, "1x1.png")
        || containsSubstrIgnoreCase(t, "1x1.gif")
        || containsSubstrIgnoreCase(t, "placeholder.")
        || containsSubstrIgnoreCase(t, "loading.gif"))
    {
        return true;
    }
    return false;
}

fn parsePositiveU64(s: string): u64? {
    if (s.len == 0) return null;
    let val: u64 = 0;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c < '0' || c > '9') return null;
        val = val * 10 + ((c - '0') as u64);
    }
    if (val == 0) return null;
    return val;
}

fn parsePositiveF64(s: string): f64? {
    if (s.len == 0) return null;
    let val: f64 = 0.0;
    let i: usize = 0;
    let has_digit = false;
    while (i < s.len && s[i] >= '0' && s[i] <= '9') : (i += 1) {
        has_digit = true;
        val = val * 10.0 + (((s[i] - '0') as u8) as f64);
    }
    if (i < s.len && s[i] == '.') {
        i += 1;
        let factor: f64 = 0.1;
        let frac_digits = false;
        while (i < s.len && s[i] >= '0' && s[i] <= '9') : (i += 1) {
            frac_digits = true;
            has_digit = true;
            val += (((s[i] - '0') as u8) as f64) * factor;
            factor *= 0.1;
        }
        if (!frac_digits) return null;
    }
    if (!has_digit || i != s.len || val <= 0.0) return null;
    return val;
}

/// Parses an HTML `srcset` attribute and returns the highest-resolution safe candidate URL.
/// Supports width descriptors (`800w`, `1600w`), pixel density descriptors (`1x`, `2x`, `1.5x`),
/// and bare URL candidates.
pub fn selectBestSrcsetUrl(srcset: string): string? {
    let best_url: string? = null;
    let best_score: f64 = -1.0;

    let i: usize = 0;
    while (i < srcset.len) {
        while (i < srcset.len && (isHtmlSpace(srcset[i]) || srcset[i] == ',')) : (i += 1) {}
        if (i >= srcset.len) break;

        const url_start = i;
        while (i < srcset.len && !isHtmlSpace(srcset[i])) : (i += 1) {}
        let url_end = i;
        let ended_with_comma = false;
        while (url_end > url_start && srcset[url_end - 1] == ',') {
            url_end -= 1;
            ended_with_comma = true;
        }
        const url = srcset[url_start..url_end];

        let score: f64 = 1.0;
        let valid = url.len > 0;

        if (!ended_with_comma) {
            const desc_start = i;
            let in_paren = false;
            while (i < srcset.len) : (i += 1) {
                const c = srcset[i];
                if (c == '(') {
                    in_paren = true;
                } else if (c == ')') {
                    in_paren = false;
                } else if (c == ',' && !in_paren) {
                    break;
                }
            }
            const desc = trimHtmlSpaces(srcset[desc_start..i]);
            if (desc.len > 0) {
                // Parse descriptor token(s): e.g. "1200w" or "2x"
                let d_idx: usize = 0;
                let parsed_any = false;
                let has_w = false;
                let has_x = false;
                while (d_idx < desc.len) {
                    while (d_idx < desc.len && isHtmlSpace(desc[d_idx])) : (d_idx += 1) {}
                    const tok_start = d_idx;
                    while (d_idx < desc.len && !isHtmlSpace(desc[d_idx])) : (d_idx += 1) {}
                    if (d_idx == tok_start) break;
                    const tok = desc[tok_start..d_idx];
                    const last = asciiLower(tok[tok.len - 1]);
                    if (last == 'w' && tok.len > 1) {
                        if (w := parsePositiveU64(tok[0 .. tok.len - 1])) {
                            // Width descriptors take precedence and scale naturally (e.g. 1600 > 800)
                            score = (w as f64);
                            has_w = true;
                            parsed_any = true;
                        } else {
                            valid = false;
                        }
                    } else if (last == 'x' && tok.len > 1) {
                        if (x := parsePositiveF64(tok[0 .. tok.len - 1])) {
                            score = x;
                            has_x = true;
                            parsed_any = true;
                        } else {
                            valid = false;
                        }
                    } else if (last == 'h' && tok.len > 1) {
                        if (parsePositiveU64(tok[0 .. tok.len - 1]) == null) {
                            valid = false;
                        } else {
                            parsed_any = true;
                        }
                    } else {
                        valid = false;
                    }
                }
                if (!parsed_any || (has_w && has_x)) {
                    valid = false;
                }
            }
        }

        if (valid && isSafeMediaUrl(url, true) && !isPlaceholderImageUrl(url)) {
            if (best_url == null || score > best_score) {
                best_url = url;
                best_score = score;
            }
        }
    }

    return best_url;
}

fn getDirectMediaAttr(tree: DomTree, node_id: u32, attr_name: string, allow_data_image: bool): string? {
    if (val := tree.getAttr(node_id, attr_name)) {
        const t = trimHtmlSpaces(val);
        if (isSafeMediaUrl(t, allow_data_image)) {
            return t;
        }
    }
    return null;
}

/// Extracts the best real image URL from an `<img>` element, handling:
/// 1. `srcset` (highest resolution non-placeholder)
/// 2. `src` (if non-placeholder)
/// 3. `data-srcset` / `data-lazy-srcset` (highest resolution)
/// 4. `data-src` / `data-lazy-src` / `data-original` / `data-url`
/// 5. Fallback to `src` even if it was a data:image placeholder
pub fn extractImgSrc(tree: DomTree, img_id: u32): string? {
    if (ss := tree.getAttr(img_id, "srcset")) {
        if (best := selectBestSrcsetUrl(ss)) {
            return best;
        }
    }

    const direct_src = getDirectMediaAttr(tree, img_id, "src", true);
    if (src := direct_src) {
        if (!isPlaceholderImageUrl(src)) {
            return src;
        }
    }

    // Lazy-loading srcset attributes
    if (dss := tree.getAttr(img_id, "data-srcset")) {
        if (best := selectBestSrcsetUrl(dss)) {
            return best;
        }
    }
    if (dlss := tree.getAttr(img_id, "data-lazy-srcset")) {
        if (best := selectBestSrcsetUrl(dlss)) {
            return best;
        }
    }

    // Lazy-loading direct source attributes
    if (ds := getDirectMediaAttr(tree, img_id, "data-src", true)) {
        if (!isPlaceholderImageUrl(ds)) return ds;
    }
    if (dls := getDirectMediaAttr(tree, img_id, "data-lazy-src", true)) {
        if (!isPlaceholderImageUrl(dls)) return dls;
    }
    if (dorig := getDirectMediaAttr(tree, img_id, "data-original", true)) {
        if (!isPlaceholderImageUrl(dorig)) return dorig;
    }
    if (durl := getDirectMediaAttr(tree, img_id, "data-url", true)) {
        if (!isPlaceholderImageUrl(durl)) return durl;
    }

    return direct_src;
}

/// Extracts the best image URL and metadata from a `<picture>` element
/// by inspecting child `<source srcset/data-srcset>` and `<img>`.
pub fn renderPicture(
    alloc: std.mem.Allocator,
    tree: DomTree,
    pic_id: u32,
    base_url: string?,
    include_images: bool,
    out: *OwnedBytes,
): void ! std.mem.Allocator.Error {
    if (!include_images) return;

    let best_source_url: string? = null;
    let img_id: u32 = NO_NODE;

    let child = tree.nodes.items[pic_id as usize].first_child;
    while (child != NO_NODE) {
        const cn = tree.nodes.items[child as usize];
        if (cn.kind == NodeKind.Element && !isHiddenNode(tree, child)) {
            if (strEq(cn.tag, "source") && best_source_url == null) {
                if (ss := tree.getAttr(child, "srcset")) {
                    best_source_url = selectBestSrcsetUrl(ss);
                }
                if (best_source_url == null) {
                    if (dss := tree.getAttr(child, "data-srcset")) {
                        best_source_url = selectBestSrcsetUrl(dss);
                    }
                }
                if (best_source_url == null) {
                    best_source_url = getDirectMediaAttr(tree, child, "src", true);
                }
            } else if (strEq(cn.tag, "img") && img_id == NO_NODE) {
                img_id = child;
            }
        }
        child = cn.next_sibling;
    }

    const img_src = if (img_id != NO_NODE) extractImgSrc(tree, img_id) else null;
    // Prefer <source> srcset when present; otherwise fall back to <img> best source
    const chosen = best_source_url ?? img_src;
    const alt = if (img_id != NO_NODE) trimHtmlSpaces(tree.getAttr(img_id, "alt") ?? "") else "";
    const title = if (img_id != NO_NODE) trimHtmlSpaces(tree.getAttr(img_id, "title") ?? "") else "";

    if (raw := chosen) {
        const resolved = resolveUrlNormalized(alloc, base_url, raw)?;
        defer {
            unsafe {
                alloc.free(resolved);
            }
        }

        out.appendSlice("![") catch return error.OutOfMemory;
        out.appendSlice(alt) catch return error.OutOfMemory;
        out.appendSlice("](") catch return error.OutOfMemory;
        out.appendSlice(resolved) catch return error.OutOfMemory;
        if (title.len > 0) {
            out.appendSlice(" \"") catch return error.OutOfMemory;
            out.appendSlice(title) catch return error.OutOfMemory;
            out.appendByte('"') catch return error.OutOfMemory;
        }
        out.appendByte(')') catch return error.OutOfMemory;
    } else if (alt.len > 0) {
        out.appendSlice(alt) catch return error.OutOfMemory;
    }
}

/// Extracts media label from `aria-label`, `title`, or default fallback by tag.
pub fn mediaLabel(tree: DomTree, node_id: u32, tag: string): string {
    if (al := tree.getAttr(node_id, "aria-label")) {
        const t = trimHtmlSpaces(al);
        if (t.len > 0) return t;
    }
    if (ti := tree.getAttr(node_id, "title")) {
        const t = trimHtmlSpaces(ti);
        if (t.len > 0) return t;
    }
    if (strEq(tag, "video")) return "Video";
    if (strEq(tag, "audio")) return "Audio";
    return "Embedded content";
}

fn directNonImageSrc(tree: DomTree, node_id: u32): string? {
    if (s := getDirectMediaAttr(tree, node_id, "src", false)) return s;
    if (s := getDirectMediaAttr(tree, node_id, "data-src", false)) return s;
    if (s := getDirectMediaAttr(tree, node_id, "data-lazy-src", false)) return s;
    if (s := getDirectMediaAttr(tree, node_id, "data-original", false)) return s;
    return null;
}

/// Renders `<video>`, `<audio>`, and `<iframe>` into Markdown links / poster image.
/// Returns true if any media content was emitted.
pub fn renderEmbeddedMedia(
    alloc: std.mem.Allocator,
    tree: DomTree,
    node_id: u32,
    tag: string,
    base_url: string?,
    include_images: bool,
    out: *OwnedBytes,
): bool ! std.mem.Allocator.Error {
    const label = mediaLabel(tree, node_id, tag);
    let emitted = false;

    // Video poster image
    if (strEq(tag, "video") && include_images) {
        if (poster_raw := getDirectMediaAttr(tree, node_id, "poster", true)) {
            const resolved = resolveUrlNormalized(alloc, base_url, poster_raw)?;
            defer {
                unsafe {
                    alloc.free(resolved);
                }
            }
            out.appendSlice("![") catch return error.OutOfMemory;
            out.appendSlice(label) catch return error.OutOfMemory;
            out.appendSlice(" poster](") catch return error.OutOfMemory;
            out.appendSlice(resolved) catch return error.OutOfMemory;
            out.appendByte(')') catch return error.OutOfMemory;
            emitted = true;
        }
    }

    // Collect unique media source URLs from element itself and child <source> tags
    let urls = ManagedVec<string>.init(alloc);
    defer urls.deinit();

    if (src := directNonImageSrc(tree, node_id)) {
        urls.push(src) catch return error.OutOfMemory;
    }

    if (!strEq(tag, "iframe")) {
        let child = tree.nodes.items[node_id as usize].first_child;
        while (child != NO_NODE) {
            const cn = tree.nodes.items[child as usize];
            if (cn.kind == NodeKind.Element && strEq(cn.tag, "source") && !isHiddenNode(tree, child)) {
                if (src := directNonImageSrc(tree, child)) {
                    let dup = false;
                    let k: usize = 0;
                    while (k < urls.items.len) : (k += 1) {
                        if (strEq(urls.items[k], src)) {
                            dup = true;
                            break;
                        }
                    }
                    if (!dup) {
                        urls.push(src) catch return error.OutOfMemory;
                    }
                }
            }
            child = cn.next_sibling;
        }
    }

    let u_idx: usize = 0;
    while (u_idx < urls.items.len) : (u_idx += 1) {
        const resolved = resolveUrlNormalized(alloc, base_url, urls.items[u_idx])?;
        defer {
            unsafe {
                alloc.free(resolved);
            }
        }
        if (emitted) {
            out.appendByte(' ') catch return error.OutOfMemory;
        }
        out.appendByte('[') catch return error.OutOfMemory;
        out.appendSlice(label) catch return error.OutOfMemory;
        out.appendSlice("](") catch return error.OutOfMemory;
        out.appendSlice(resolved) catch return error.OutOfMemory;
        out.appendByte(')') catch return error.OutOfMemory;
        emitted = true;
    }

    return emitted;
}
