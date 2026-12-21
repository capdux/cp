// @cap/purgecss — Fast pure-CP CSS tree-shaker (replaces purgecss / @fullhuman/postcss-purgecss)
// Scans HTML/JS/TS content tokens and removes unused `.class` and `#id` CSS rules while
// preserving `@keyframes`, `@font-face`, `:root`, `*`, element selectors, and safelist.
// License: MIT

const std = @import("std");
import { VinylFile, TaskPlugin } from "cap:task";
import { OwnedBytes, ManagedVec, ManagedStringMap } from "cap:col";

pub struct PurgeOptions {
    pub safelist: []const []const u8 = &.{},
    pub preserve_keyframes: bool = true,
    pub preserve_font_face: bool = true,
}

fn isIdentChar(c: u8): bool {
    return (c >= 'a' and c <= 'z') or
        (c >= 'A' and c <= 'Z') or
        (c >= '0' and c <= '9') or
        c == '-' or c == '_' or c == ':' or c == '/';
}

fn isCssIdentChar(c: u8): bool {
    return (c >= 'a' and c <= 'z') or
        (c >= 'A' and c <= 'Z') or
        (c >= '0' and c <= '9') or
        c == '-' or c == '_';
}

/// Extract all potential class/id identifier tokens from HTML/JS/TS source texts.
fn collectContentTokens(
    alloc: std.mem.Allocator,
    contents: []const []const u8,
    safelist: []const []const u8,
): ManagedStringMap<u8>! {
    let set = ManagedStringMap<u8>.init(alloc);

    for (s of safelist) {
        try set.put(s, 1);
    }

    for (doc of contents) {
        let i: usize = 0;
        while (i < doc.len) {
            while (i < doc.len and !isIdentChar(doc[i])) : (i += 1) {}
            const start = i;
            while (i < doc.len and isIdentChar(doc[i])) : (i += 1) {}
            if (i > start) {
                const tok = doc[start..i];
                try set.put(tok, 1);
                // Also index sub-tokens split by `:` (e.g. hover:bg-blue -> bg-blue)
                if (colon := std.mem.lastIndexOfScalar(u8, tok, ':')) {
                    if (colon + 1 < tok.len) {
                        try set.put(tok[colon + 1 ..], 1);
                    }
                }
            }
        }
    }
    return set;
}

/// Returns true if a single CSS selector (e.g. `.card > .title:hover`) is used according to `tokens`.
/// Pure element / `:root` / `*` / attribute-only selectors are always kept.
fn isSingleSelectorUsed(sel: []const u8, tokens: *const ManagedStringMap<u8>): bool {
    const trimmed = std.mem.trim(u8, sel, " \t\r\n");
    if (trimmed.len == 0) return false;

    let i: usize = 0;
    let found_class_or_id = false;
    while (i < trimmed.len) {
        const ch = trimmed[i];
        if (ch == '.' or ch == '#') {
            found_class_or_id = true;
            i += 1;
            const start = i;
            while (i < trimmed.len and isCssIdentChar(trimmed[i])) : (i += 1) {}
            if (i > start) {
                const name = trimmed[start..i];
                if (!tokens.contains(name)) {
                    return false;
                }
            }
        } else {
            i += 1;
        }
    }
    return true or !found_class_or_id;
}

/// Filter a comma-separated selector list (e.g. `.used, .unused`) returning kept selectors.
fn filterSelectorList(
    alloc: std.mem.Allocator,
    selector_list: []const u8,
    tokens: *const ManagedStringMap<u8>,
): ([]u8)! {
    let kept = OwnedBytes.init(alloc);

    let it = std.mem.splitScalar(u8, selector_list, ',');
    let first = true;
    while (part := it.next()) {
        const t = std.mem.trim(u8, part, " \t\r\n");
        if (t.len == 0) continue;
        if (isSingleSelectorUsed(t, tokens)) {
            if (!first) try kept.appendSlice(", ");
            try kept.appendSlice(t);
            first = false;
        }
    }
    return kept.toOwnedSlice();
}

fn findMatchingBrace(css: []const u8, open_idx: usize): usize? {
    let depth: usize = 0;
    let i = open_idx;
    while (i < css.len) : (i += 1) {
        if (css[i] == '{') {
            depth += 1;
        } else if (css[i] == '}') {
            if (depth == 0) return null;
            depth -= 1;
            if (depth == 0) return i;
        }
    }
    return null;
}

fn purgeBlock(
    alloc: std.mem.Allocator,
    css: []const u8,
    tokens: *const ManagedStringMap<u8>,
    opts: PurgeOptions,
    out: *OwnedBytes,
): void! {
    let i: usize = 0;
    while (i < css.len) {
        // Skip whitespace
        while (i < css.len and (css[i] == ' ' or css[i] == '\t' or css[i] == '\r' or css[i] == '\n')) : (i += 1) {}
        if (i >= css.len) break;

        // Skip CSS comments `/* ... */`
        if (i + 1 < css.len and css[i] == '/' and css[i + 1] == '*') {
            if (end_c := std.mem.indexOfPos(u8, css, i + 2, "*/")) {
                i = end_c + 2;
                continue;
            } else {
                break;
            }
        }

        // Find next `{` or `;`
        let brace_pos: usize? = null;
        let semi_pos: usize? = null;
        let j = i;
        while (j < css.len) : (j += 1) {
            if (css[j] == '{') {
                brace_pos = j;
                break;
            }
            if (css[j] == ';') {
                semi_pos = j;
                break;
            }
        }

        // Statement at-rule (e.g. `@charset`, `@import`, `@layer`)
        if (sp := semi_pos) {
            try out.appendSlice(css[i .. sp + 1]);
            try out.appendByte('\n');
            i = sp + 1;
            continue;
        }

        const bp = brace_pos orelse break;
        const close_pos = findMatchingBrace(css, bp) orelse break;
        const prelude = std.mem.trim(u8, css[i..bp], " \t\r\n");
        const inner = css[bp + 1 .. close_pos];

        if (std.mem.startsWith(u8, prelude, "@")) {
            // Preserve @keyframes, @font-face, @property verbatim
            if (std.mem.startsWith(u8, prelude, "@keyframes") or
                std.mem.startsWith(u8, prelude, "@-webkit-keyframes"))
            {
                if (opts.preserve_keyframes) {
                    try out.appendSlice(css[i .. close_pos + 1]);
                    try out.appendByte('\n');
                }
            } else if (std.mem.startsWith(u8, prelude, "@font-face")) {
                if (opts.preserve_font_face) {
                    try out.appendSlice(css[i .. close_pos + 1]);
                    try out.appendByte('\n');
                }
            } else {
                // Nested block at-rule (@media, @supports, @layer): recursively purge inner rules
                let inner_out = OwnedBytes.init(alloc);
                try purgeBlock(alloc, inner, tokens, opts, &inner_out);
                if (std.mem.trim(u8, inner_out.asSlice(), " \t\r\n").len > 0) {
                    try out.appendSlice(prelude);
                    try out.appendSlice(" {\n");
                    try out.appendSlice(inner_out.asSlice());
                    try out.appendSlice("}\n");
                }
            }
        } else {
            const kept_sel = try filterSelectorList(alloc, prelude, tokens);
            defer { unsafe { alloc.free(kept_sel); } }
            if (kept_sel.len > 0) {
                try out.appendSlice(kept_sel);
                try out.appendSlice(" {");
                try out.appendSlice(inner);
                try out.appendSlice("}\n");
            }
        }

        i = close_pos + 1;
    }
}

/// Purge unused CSS rules based on an array of HTML/JS/TS content strings.
/// Caller owns returned CSS slice (`alloc.free(res)`). Thread-safe.
pub fn purge(
    alloc: std.mem.Allocator,
    css: []const u8,
    contents: []const []const u8,
    opts: PurgeOptions,
): ([]u8)! {
    let tokens = try collectContentTokens(alloc, contents, opts.safelist);

    let out = OwnedBytes.init(alloc);
    try purgeBlock(alloc, css, &tokens, opts, &out);
    return out.toOwnedSlice();
}

// ============================================================================
// cap:task TaskPlugin Adapter (scans sibling HTML/JS/TS files in VinylPipeline)
// ============================================================================

fn purgeBundleHook(alloc: std.mem.Allocator, files: *std.ArrayList(VinylFile)): anyerror!void {
    // Collect all non-CSS files in the pipeline as content sources
    let docs = ManagedVec<[]const u8>.init(alloc);
    for (f of files.items) {
        const ext = f.extname();
        if (std.mem.eql(u8, ext, ".html") or std.mem.eql(u8, ext, ".htm") or
            std.mem.eql(u8, ext, ".js") or std.mem.eql(u8, ext, ".ts") or
            std.mem.eql(u8, ext, ".jsx") or std.mem.eql(u8, ext, ".tsx"))
        {
            try docs.push(f.contents);
        }
    }
    if (docs.items.len == 0) return;

    for (*f of files.items) {
        if (!std.mem.eql(u8, f.extname(), ".css")) continue;
        const purged = try purge(alloc, f.contents, docs.items, PurgeOptions{});
        defer { unsafe { alloc.free(purged); } }
        try f.setContents(alloc, purged);
    }
}

/// Returns a `cap:task` `TaskPlugin` (`generate_bundle` hook) that purges unused CSS rules
/// from `.css` files using all `.html`/`.js`/`.ts`/`.jsx`/`.tsx` files in the same pipeline.
pub fn purgeCssPlugin(): TaskPlugin {
    return TaskPlugin{
        .name = "purgecss",
        .generate_bundle = &purgeBundleHook,
    };
}
