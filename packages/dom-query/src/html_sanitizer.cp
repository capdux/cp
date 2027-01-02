// DOM HTML sanitization, boilerplate stripping, and relative URL resolution.
// Complements dom-query's HTML scraping and DOM transformation workflows.
const std = @import("std");
import { isHtmlWhitespace, trimHtmlWhitespace } from "./entities.cp";
import { NodeId, NodeKind } from "./node_data.cp";
import { Tree } from "./tree.cp";
import { collectDescendants } from "./traversal.cp";
import { normalizedCharCount } from "./selection_ext.cp";

const DEFAULT_REMOVE_TAGS: [7][]const u8 = [
    "script", "style", "noscript", "iframe", "object", "embed", "applet",
];

const DEFAULT_SAFE_ATTRS: [12][]const u8 = [
    "id", "class", "href", "src", "alt", "title", "lang", "dir", "colspan", "rowspan", "align", "name",
];

/// Configurable HTML DOM sanitization policy.
pub struct SanitizePolicy {
    remove_tags: []const []const u8,
    allowed_attrs: []const []const u8,
    strip_comments: bool,
    strip_event_handlers: bool,
    strip_javascript_urls: bool,
    prune_empty_elements: bool,

    pub static fn defaultPolicy(): SanitizePolicy {
        return SanitizePolicy {
            remove_tags: &DEFAULT_REMOVE_TAGS,
            allowed_attrs: &DEFAULT_SAFE_ATTRS,
            strip_comments: true,
            strip_event_handlers: true,
            strip_javascript_urls: true,
            prune_empty_elements: false,
        };
    }

    pub fn shouldRemoveTag(tag: []const u8): bool {
        for (t of _.remove_tags) {
            if (std.ascii.eqlIgnoreCase(t, tag)) return true;
        }
        return false;
    }

    pub fn isAttrAllowed(attr_name: []const u8): bool {
        if (_.strip_event_handlers && attr_name.len >= 2 &&
            (attr_name[0] == 'o' || attr_name[0] == 'O') &&
            (attr_name[1] == 'n' || attr_name[1] == 'N'))
        {
            return false;
        }
        if (_.allowed_attrs.len == 0) return true;
        for (a of _.allowed_attrs) {
            if (std.ascii.eqlIgnoreCase(a, attr_name)) return true;
        }
        return false;
    }
}

/// Statistics returned after sanitizing a DOM subtree.
pub struct SanitizeReport {
    removed_elements: usize,
    removed_comments: usize,
    removed_attrs: usize,
    pruned_empty: usize,

    pub static fn zero(): SanitizeReport {
        return SanitizeReport {
            removed_elements: 0,
            removed_comments: 0,
            removed_attrs: 0,
            pruned_empty: 0,
        };
    }
}

/// Returns true if a URL attribute value uses a dangerous scheme (`javascript:`, `vbscript:`, `data:text/html`).
pub fn isUnsafeUrl(raw_url: []const u8): bool {
    const trimmed = trimHtmlWhitespace(raw_url);
    if (trimmed.len == 0) return false;
    // Strip ASCII control characters when checking scheme prefix
    let buf: [24]u8 = undefined;
    let blen: usize = 0;
    for (c of trimmed) {
        if (c <= 0x20) continue;
        buf[blen] = std.ascii.toLower(c);
        blen += 1;
        if (blen >= buf.len) break;
    }
    const clean = buf[0..blen];
    if (std.mem.startsWith(u8, clean, "javascript:")) return true;
    if (std.mem.startsWith(u8, clean, "vbscript:")) return true;
    if (std.mem.startsWith(u8, clean, "data:text/html")) return true;
    return false;
}

/// Sanitize a DOM subtree in-place according to `policy`.
pub fn sanitizeSubtree(alloc: std.mem.Allocator, tree: *Tree, root_id: NodeId, policy: SanitizePolicy): !SanitizeReport {
    let report = SanitizeReport.zero();
    try sanitizeNodeRec(alloc, tree, root_id, policy, &report);

    if (policy.prune_empty_elements) {
        report.pruned_empty = try pruneEmptySubtree(alloc, tree, root_id);
    }
    return report;
}

fn sanitizeNodeRec(
    alloc: std.mem.Allocator,
    tree: *Tree,
    parent_id: NodeId,
    policy: SanitizePolicy,
    report: *SanitizeReport,
): !void {
    const parent = tree.get(parent_id) orelse return;
    let cur = parent.first_child;
    while (cid := cur) {
        const cn = tree.get(cid) orelse break;
        const next = cn.next_sibling;

        if (cn.isComment()) {
            if (policy.strip_comments) {
                tree.removeFromParent(cid);
                report.removed_comments += 1;
            }
            cur = next;
            continue;
        }

        if (cn.isElement()) {
            const tag = cn.tagName() orelse "";
            if (policy.shouldRemoveTag(tag)) {
                tree.removeFromParent(cid);
                report.removed_elements += 1;
                cur = next;
                continue;
            }

            // Filter attributes on element
            if (mut_node := tree.getMut(cid)) {
                if (mut_node.data.element != null) {
                    let i: usize = 0;
                    while (i < mut_node.data.element.?.attrs.items.len) {
                        const a = &mut_node.data.element.?.attrs.items[i];
                        let drop = !policy.isAttrAllowed(a.name);
                        if (!drop && policy.strip_javascript_urls &&
                            (std.ascii.eqlIgnoreCase(a.name, "href") ||
                            std.ascii.eqlIgnoreCase(a.name, "src") ||
                            std.ascii.eqlIgnoreCase(a.name, "action")))
                        {
                            if (isUnsafeUrl(a.value)) drop = true;
                        }
                        if (drop) {
                            if (rem := mut_node.data.element.?.attrs.orderedRemove(i)) {
                                let r = rem;
                                r.deinit(tree.alloc);
                            }
                            report.removed_attrs += 1;
                        } else {
                            i += 1;
                        }
                    }
                }
            }

            try sanitizeNodeRec(alloc, tree, cid, policy, report);
        }

        cur = next;
    }
}

/// Remove empty non-void container elements (`div`, `span`, `p`, `section`, `article`, `aside`, `b`, `i`, `em`, `strong`).
pub fn pruneEmptySubtree(alloc: std.mem.Allocator, tree: *Tree, root_id: NodeId): !usize {
    let pruned: usize = 0;
    const node = tree.get(root_id) orelse return 0;
    let cur = node.first_child;
    while (cid := cur) {
        const cn = tree.get(cid) orelse break;
        const next = cn.next_sibling;
        if (cn.isElement()) {
            pruned += try pruneEmptySubtree(alloc, tree, cid);
            const tag = cn.tagName() orelse "";
            if (isPrunableContainer(tag)) {
                const chars = try normalizedCharCount(alloc, tree, cid);
                if (chars == 0 && !hasMediaDescendant(tree, cid)) {
                    tree.removeFromParent(cid);
                    pruned += 1;
                }
            }
        }
        cur = next;
    }
    return pruned;
}

fn isPrunableContainer(tag: []const u8): bool {
    return std.mem.eql(u8, tag, "p") ||
        std.mem.eql(u8, tag, "div") ||
        std.mem.eql(u8, tag, "span") ||
        std.mem.eql(u8, tag, "section") ||
        std.mem.eql(u8, tag, "article") ||
        std.mem.eql(u8, tag, "aside") ||
        std.mem.eql(u8, tag, "b") ||
        std.mem.eql(u8, tag, "i") ||
        std.mem.eql(u8, tag, "em") ||
        std.mem.eql(u8, tag, "strong");
}

fn hasMediaDescendant(tree: *const Tree, id: NodeId): bool {
    const node = tree.get(id) orelse return false;
    let cur = node.first_child;
    while (cid := cur) {
        const cn = tree.get(cid) orelse break;
        if (cn.isElement()) {
            const t = cn.tagName() orelse "";
            if (std.mem.eql(u8, t, "img") || std.mem.eql(u8, t, "svg") ||
                std.mem.eql(u8, t, "video") || std.mem.eql(u8, t, "audio") ||
                std.mem.eql(u8, t, "canvas") || std.mem.eql(u8, t, "input") ||
                std.mem.eql(u8, t, "hr") || std.mem.eql(u8, t, "br"))
            {
                return true;
            }
            if (hasMediaDescendant(tree, cid)) return true;
        }
        cur = cn.next_sibling;
    }
    return false;
}

/// Resolve a relative URL (`href` or `src`) against a `base_url` (e.g. `"https://example.com/docs/page.html"`).
pub fn resolveUrl(alloc: std.mem.Allocator, base_url: []const u8, rel: []const u8): ![]u8 {
    const trimmed = trimHtmlWhitespace(rel);
    if (trimmed.len == 0) return try unsafe { alloc.dupe(u8, base_url) };

    // Already absolute or special scheme
    if (std.mem.startsWith(u8, trimmed, "http://") ||
        std.mem.startsWith(u8, trimmed, "https://") ||
        std.mem.startsWith(u8, trimmed, "mailto:") ||
        std.mem.startsWith(u8, trimmed, "data:") ||
        std.mem.startsWith(u8, trimmed, "#"))
    {
        return try unsafe { alloc.dupe(u8, trimmed) };
    }

    // Extract scheme + origin from base_url
    const scheme_end = std.mem.indexOf(u8, base_url, "://") orelse return try unsafe { alloc.dupe(u8, trimmed) };
    const scheme = base_url[0..scheme_end];

    if (std.mem.startsWith(u8, trimmed, "//")) {
        return try std.fmt.allocPrint(alloc, "{s}:{s}", .{ scheme, trimmed });
    }

    const after_scheme = scheme_end + 3;
    const path_start_rel = std.mem.indexOfScalar(u8, base_url[after_scheme..], '/');
    let origin_end: usize = base_url.len;
    if (ps := path_start_rel) {
        origin_end = after_scheme + ps;
    }
    const origin = base_url[0..origin_end];

    if (trimmed[0] == '/') {
        return try std.fmt.allocPrint(alloc, "{s}{s}", .{ origin, trimmed });
    }

    // Relative to base directory
    let dir_end = origin_end;
    if (origin_end < base_url.len) {
        if (last_slash := std.mem.lastIndexOfScalar(u8, base_url[origin_end..], '/')) {
            dir_end = origin_end + last_slash + 1;
        }
    }
    const base_prefix = base_url[0..dir_end];
    if (base_prefix.len > 0 && base_prefix[base_prefix.len - 1] == '/') {
        return try std.fmt.allocPrint(alloc, "{s}{s}", .{ base_prefix, trimmed });
    }
    return try std.fmt.allocPrint(alloc, "{s}/{s}", .{ base_prefix, trimmed });
}

/// Rewrite all relative `href` and `src` attributes in `root_id` against `base_url`.
pub fn resolveRelativeUrlsInTree(alloc: std.mem.Allocator, tree: *Tree, root_id: NodeId, base_url: []const u8): !usize {
    let rewritten: usize = 0;
    let desc = try collectDescendants(alloc, tree, root_id, true);

    for (nid of desc.items) {
        const node = tree.get(nid) orelse continue;
        if (href := node.getAttr("href")) {
            const abs = try resolveUrl(alloc, base_url, href);
            defer { unsafe { alloc.free(abs); } }
            if (!std.mem.eql(u8, abs, href)) {
                try tree.getMut(nid).?.setAttr(tree.alloc, "href", abs);
                rewritten += 1;
            }
        }
        if (src := node.getAttr("src")) {
            const abs = try resolveUrl(alloc, base_url, src);
            defer { unsafe { alloc.free(abs); } }
            if (!std.mem.eql(u8, abs, src)) {
                try tree.getMut(nid).?.setAttr(tree.alloc, "src", abs);
                rewritten += 1;
            }
        }
    }
    return rewritten;
}
