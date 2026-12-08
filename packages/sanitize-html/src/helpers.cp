// URL scheme validation, glob matching, srcset sanitization, CSS style filtering,
// and HTML entity helpers for sanitize-html@2.18.2 (reusing cap:html).

const std = @import("std");
import { parseSrcset, SrcsetCandidate } from "../../../lib/html/assetScanner.cp";
import {
    SanitizeError,
    SanitizeOptions,
    TagStyleRule,
    TagClassRule,
    StylePropRule,
    ALWAYS_URL_ATTRIBUTES,
    listContains,
    listContainsIgnoreCase,
} from "./defaults.cp";

pub fn isAsciiSpace(c: u8): bool {
    return c == ' ' or c == '\t' or c == '\n' or c == '\r' or c == 0x0C;
}

pub fn trimAscii(s: []const u8): []const u8 {
    let start: usize = 0;
    let end: usize = s.len;
    while (start < end and isAsciiSpace(s[start])) start += 1;
    while (end > start and isAsciiSpace(s[end - 1])) end -= 1;
    return s[start..end];
}

pub fn toLowerAlloc(alloc: std.mem.Allocator, s: []const u8): ([]u8) ! SanitizeError {
    let out = alloc.alloc(u8, s.len) catch return SanitizeError.OutOfMemory;
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        out[i] = if (c >= 'A' and c <= 'Z') c + 32 else c;
        i += 1;
    }
    return out;
}

/// Validates an HTML attribute name per WHATWG before-attribute-name / attribute-name states.
pub fn isValidHtmlAttributeName(name: []const u8): bool {
    if (name.len == 0) return false;
    let i: usize = 0;
    while (i < name.len) {
        const c = name[i];
        if (c == 0 or c == '\t' or c == '\n' or c == 0x0C or c == '\r' or
            c == ' ' or c == '/' or c == '<' or c == '=' or c == '>')
        {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Wildcard glob matching supporting `*` (matches zero or more chars).
pub fn matchGlob(pattern: []const u8, text: []const u8): bool {
    let p: usize = 0;
    let t: usize = 0;
    let star_p: usize? = null;
    let star_t: usize = 0;

    while (t < text.len) {
        if (p < pattern.len and pattern[p] == text[t]) {
            p += 1;
            t += 1;
        } else if (p < pattern.len and pattern[p] == '*') {
            star_p = p;
            p += 1;
            star_t = t;
        } else if (sp := star_p) {
            p = sp + 1;
            star_t += 1;
            t = star_t;
        } else {
            return false;
        }
    }
    while (p < pattern.len and pattern[p] == '*') p += 1;
    return p == pattern.len;
}

pub fn escapeHtmlAlloc(alloc: std.mem.Allocator, src: []const u8, escape_quotes: bool): ([]u8) ! SanitizeError {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < src.len) {
        const c = src[i];
        if (c == '&') {
            out.appendSlice(alloc, "&amp;") catch return SanitizeError.OutOfMemory;
        } else if (c == '<') {
            out.appendSlice(alloc, "&lt;") catch return SanitizeError.OutOfMemory;
        } else if (c == '>') {
            out.appendSlice(alloc, "&gt;") catch return SanitizeError.OutOfMemory;
        } else if (escape_quotes and c == '"') {
            out.appendSlice(alloc, "&quot;") catch return SanitizeError.OutOfMemory;
        } else {
            out.append(alloc, c) catch return SanitizeError.OutOfMemory;
        }
        i += 1;
    }
    return out.toOwnedSlice(alloc) catch return SanitizeError.OutOfMemory;
}

fn decodeHtmlEntity(body: []const u8): u21? {
    if (body.len == 0) return null;
    if (body[0] == '#') {
        if (body.len < 2) return null;
        let cp: u32 = 0;
        if (body[1] == 'x' or body[1] == 'X') {
            if (body.len < 3) return null;
            let i: usize = 2;
            while (i < body.len) {
                const c = body[i];
                const d: u32 = if (c >= '0' and c <= '9') @as(u32, c - '0')
                    else if (c >= 'a' and c <= 'f') @as(u32, c - 'a' + 10)
                    else if (c >= 'A' and c <= 'F') @as(u32, c - 'A' + 10)
                    else return null;
                cp = cp * 16 + d;
                if (cp > 0x10FFFF) return null;
                i += 1;
            }
        } else {
            let i: usize = 1;
            while (i < body.len) {
                const c = body[i];
                if (c < '0' or c > '9') return null;
                cp = cp * 10 + @as(u32, c - '0');
                if (cp > 0x10FFFF) return null;
                i += 1;
            }
        }
        return @intCast(cp);
    }
    if (std.mem.eql(u8, body, "amp")) return '&';
    if (std.mem.eql(u8, body, "lt")) return '<';
    if (std.mem.eql(u8, body, "gt")) return '>';
    if (std.mem.eql(u8, body, "quot")) return '"';
    if (std.mem.eql(u8, body, "apos")) return '\'';
    if (std.mem.eql(u8, body, "nbsp")) return 0x00A0;
    return null;
}

pub fn unescapeHtmlAlloc(alloc: std.mem.Allocator, src: []const u8): ([]u8) ! SanitizeError {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < src.len) {
        if (src[i] == '&') {
            let k = i + 1;
            const max_k = @min(i + 16, src.len);
            let semi: usize? = null;
            while (k < max_k) {
                if (src[k] == ';') { semi = k; break; }
                if (src[k] == '&' or src[k] == ' ' or src[k] == '<') break;
                k += 1;
            }
            if (sp := semi) {
                if (cp := decodeHtmlEntity(src[i + 1 .. sp])) {
                    let utf8_buf: [4]u8 = undefined;
                    const n = std.unicode.utf8Encode(cp, &utf8_buf) catch 0;
                    if (n > 0) {
                        out.appendSlice(alloc, utf8_buf[0..n]) catch return SanitizeError.OutOfMemory;
                        i = sp + 1;
                        continue;
                    }
                }
            }
        }
        out.append(alloc, src[i]) catch return SanitizeError.OutOfMemory;
        i += 1;
    }
    return out.toOwnedSlice(alloc) catch return SanitizeError.OutOfMemory;
}

/// Checks if an attribute name is always a URL sink (including colon-prefixed names like `xlink:href`).
pub fn isAlwaysUrlAttribute(attr_name: []const u8): bool {
    let start: usize = 0;
    let i: usize = 0;
    while (i <= attr_name.len) {
        if (i == attr_name.len or attr_name[i] == ':') {
            const part = attr_name[start..i];
            if (listContainsIgnoreCase(&ALWAYS_URL_ATTRIBUTES, part)) return true;
            start = i + 1;
        }
        i += 1;
    }
    return false;
}

/// Strips control characters and whitespace from a URL before scheme inspection (mirrors launder/WHATWG).
pub fn stripControlAndSpaces(alloc: std.mem.Allocator, href: []const u8): ([]u8) ! SanitizeError {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < href.len) {
        const c = href[i];
        if (c > 0x20 and c != 0x7F) {
            out.append(alloc, c) catch return SanitizeError.OutOfMemory;
        }
        i += 1;
    }
    return out.toOwnedSlice(alloc) catch return SanitizeError.OutOfMemory;
}

/// Extracts URL scheme if present (e.g. "https" from "https://example.com"). Returns null for relative URLs.
pub fn extractScheme(cleaned: []const u8): ([]const u8)? {
    if (cleaned.len == 0) return null;
    if (cleaned[0] == '/' or cleaned[0] == '#' or cleaned[0] == '?' or cleaned[0] == '.') return null;
    let i: usize = 0;
    while (i < cleaned.len) {
        const c = cleaned[i];
        if (c == ':') {
            if (i == 0) return null;
            return cleaned[0..i];
        }
        if (c == '/' or c == '?' or c == '#') return null;
        const ok = (c >= 'a' and c <= 'z') or (c >= 'A' and c <= 'Z') or
            (i > 0 and ((c >= '0' and c <= '9') or c == '+' or c == '-' or c == '.'));
        if (!ok) return null;
        i += 1;
    }
    return null;
}

/// Determines whether a URL `href` is disallowed for `tag_name` under `options`.
pub fn isNaughtyHref(alloc: std.mem.Allocator, tag_name: []const u8, href: []const u8, options: SanitizeOptions): bool ! SanitizeError {
    const trimmed = trimAscii(href);
    if (trimmed.len == 0) return false;

    const cleaned = try stripControlAndSpaces(alloc, trimmed);
    defer alloc.free(cleaned);
    if (cleaned.len == 0) return false;

    // Protocol-relative URLs (//example.com or \\example.com)
    if (cleaned.len >= 2 and (cleaned[0] == '/' or cleaned[0] == '\\') and (cleaned[1] == '/' or cleaned[1] == '\\')) {
        return !options.allow_protocol_relative;
    }

    if (scheme := extractScheme(cleaned)) {
        let schemes = options.allowed_schemes;
        for (i of 0..options.allowed_schemes_by_tag.len) {
            if (std.ascii.eqlIgnoreCase(options.allowed_schemes_by_tag[i].tag, tag_name)) {
                schemes = options.allowed_schemes_by_tag[i].schemes;
                break;
            }
        }
        return !listContainsIgnoreCase(schemes, scheme);
    }

    return false;
}

/// Extracts the hostname from an HTTP/HTTPS/protocol-relative URL for iframe validation.
pub fn extractHostname(url: []const u8): ([]const u8)? {
    const trimmed = trimAscii(url);
    if (trimmed.len == 0) return null;
    let rest = trimmed;
    if (std.mem.startsWith(u8, rest, "//")) {
        rest = rest[2..];
    } else if (idx := std.mem.indexOf(u8, rest, "://")) {
        rest = rest[idx + 3 ..];
    } else {
        return null;
    }
    // Strip userinfo if present
    let end: usize = 0;
    while (end < rest.len and rest[end] != '/' and rest[end] != '?' and rest[end] != '#') end += 1;
    let authority = rest[0..end];
    if (at_idx := std.mem.lastIndexOfScalar(u8, authority, '@')) {
        authority = authority[at_idx + 1 ..];
    }
    if (authority.len == 0) return null;
    if (authority[0] == '[') {
        if (rb := std.mem.indexOfScalar(u8, authority, ']')) return authority[0 .. rb + 1];
        return null;
    }
    if (colon := std.mem.indexOfScalar(u8, authority, ':')) {
        authority = authority[0..colon];
    }
    if (authority.len == 0) return null;
    return authority;
}

pub fn isAllowedIframeUrl(url: []const u8, options: SanitizeOptions): bool {
    const trimmed = trimAscii(url);
    if (trimmed.len == 0) return false;
    const host_opt = extractHostname(trimmed);
    if (host_opt == null) {
        return options.allow_iframe_relative_urls;
    }
    const host = host_opt.?;
    if (options.allowed_iframe_hostnames.len == 0 and options.allowed_iframe_domains.len == 0) {
        return true;
    }
    if (listContainsIgnoreCase(options.allowed_iframe_hostnames, host)) return true;
    for (i of 0..options.allowed_iframe_domains.len) {
        const domain = options.allowed_iframe_domains[i];
        if (std.ascii.eqlIgnoreCase(host, domain)) return true;
        if (host.len > domain.len and host[host.len - domain.len - 1] == '.' and
            std.ascii.eqlIgnoreCase(host[host.len - domain.len ..], domain))
        {
            return true;
        }
    }
    return false;
}

/// Sanitizes an HTML `srcset` attribute using `cap:html`'s `parseSrcset`.
pub fn sanitizeSrcset(alloc: std.mem.Allocator, tag_name: []const u8, srcset: []const u8, options: SanitizeOptions): ([]u8) ! SanitizeError {
    let candidates: [64]SrcsetCandidate = undefined;
    const count = parseSrcset(srcset, &candidates);
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    let emitted: usize = 0;
    let i: usize = 0;
    while (i < count) {
        const cand = candidates[i];
        if (cand.url.len > 0) {
            const naughty = try isNaughtyHref(alloc, tag_name, cand.url, options);
            if (!naughty) {
                if (emitted > 0) out.appendSlice(alloc, ", ") catch return SanitizeError.OutOfMemory;
                out.appendSlice(alloc, cand.url) catch return SanitizeError.OutOfMemory;
                if (cand.descriptor.len > 0) {
                    out.append(alloc, ' ') catch return SanitizeError.OutOfMemory;
                    out.appendSlice(alloc, cand.descriptor) catch return SanitizeError.OutOfMemory;
                }
                emitted += 1;
            }
        }
        i += 1;
    }
    return out.toOwnedSlice(alloc) catch return SanitizeError.OutOfMemory;
}

/// Filters CSS classes against tag-specific and wildcard (`*`) allowlists (supporting `*` globs).
pub fn filterClasses(alloc: std.mem.Allocator, tag_name: []const u8, classes: []const u8, rules: []const TagClassRule): ([]u8) ! SanitizeError {
    let has_rule = false;
    let allow_all = false;
    for (i of 0..rules.len) {
        if (std.mem.eql(u8, rules[i].tag, tag_name) or std.mem.eql(u8, rules[i].tag, "*")) {
            has_rule = true;
            if (rules[i].classes.len == 0) allow_all = true;
        }
    }
    if (!has_rule or allow_all) {
        return alloc.dupe(u8, classes) catch return SanitizeError.OutOfMemory;
    }

    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    let first = true;
    while (i < classes.len) {
        while (i < classes.len and isAsciiSpace(classes[i])) i += 1;
        const start = i;
        while (i < classes.len and !isAsciiSpace(classes[i])) i += 1;
        if (i > start) {
            const cls = classes[start..i];
            let matched = false;
            for (r of 0..rules.len) {
                if (std.mem.eql(u8, rules[r].tag, tag_name) or std.mem.eql(u8, rules[r].tag, "*")) {
                    for (c of 0..rules[r].classes.len) {
                        if (matchGlob(rules[r].classes[c], cls)) {
                            matched = true;
                            break;
                        }
                    }
                    if (matched) break;
                }
            }
            if (matched) {
                if (!first) out.append(alloc, ' ') catch return SanitizeError.OutOfMemory;
                out.appendSlice(alloc, cls) catch return SanitizeError.OutOfMemory;
                first = false;
            }
        }
    }
    return out.toOwnedSlice(alloc) catch return SanitizeError.OutOfMemory;
}

fn findPropRules(rules: []const TagStyleRule, tag_name: []const u8, prop: []const u8, val: []const u8): bool {
    for (r of 0..rules.len) {
        if (std.mem.eql(u8, rules[r].tag, tag_name) or std.mem.eql(u8, rules[r].tag, "*")) {
            for (p of 0..rules[r].props.len) {
                const pr: StylePropRule = rules[r].props[p];
                if (std.ascii.eqlIgnoreCase(pr.prop, prop)) {
                    if (pr.allowed_values.len == 0) return true;
                    for (v of 0..pr.allowed_values.len) {
                        if (matchGlob(pr.allowed_values[v], val)) return true;
                    }
                }
            }
        }
    }
    return false;
}

/// Parses and filters inline CSS `style` declarations against `allowed_styles`.
pub fn filterStyleAttribute(alloc: std.mem.Allocator, tag_name: []const u8, style_val: []const u8, rules: []const TagStyleRule): ([]u8) ! SanitizeError {
    if (rules.len == 0) {
        return alloc.dupe(u8, style_val) catch return SanitizeError.OutOfMemory;
    }
    let has_tag_rule = false;
    for (r of 0..rules.len) {
        if (std.mem.eql(u8, rules[r].tag, tag_name) or std.mem.eql(u8, rules[r].tag, "*")) {
            has_tag_rule = true;
            break;
        }
    }
    if (!has_tag_rule) {
        return alloc.dupe(u8, style_val) catch return SanitizeError.OutOfMemory;
    }

    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    let emitted: usize = 0;
    while (i < style_val.len) {
        const decl_start = i;
        while (i < style_val.len and style_val[i] != ';') i += 1;
        const decl = trimAscii(style_val[decl_start..i]);
        if (i < style_val.len and style_val[i] == ';') i += 1;
        if (decl.len == 0) continue;

        if (colon := std.mem.indexOfScalar(u8, decl, ':')) {
            const raw_prop = trimAscii(decl[0..colon]);
            let raw_val = trimAscii(decl[colon + 1 ..]);
            let important = false;
            if (raw_val.len >= 10) {
                const tail = raw_val[raw_val.len - 10 ..];
                if (std.ascii.eqlIgnoreCase(tail, "!important")) {
                    important = true;
                    raw_val = trimAscii(raw_val[0 .. raw_val.len - 10]);
                }
            }
            if (raw_prop.len > 0 and raw_val.len > 0 and findPropRules(rules, tag_name, raw_prop, raw_val)) {
                if (emitted > 0) out.append(alloc, ';') catch return SanitizeError.OutOfMemory;
                const lower_prop = try toLowerAlloc(alloc, raw_prop);
                defer alloc.free(lower_prop);
                out.appendSlice(alloc, lower_prop) catch return SanitizeError.OutOfMemory;
                out.append(alloc, ':') catch return SanitizeError.OutOfMemory;
                out.appendSlice(alloc, raw_val) catch return SanitizeError.OutOfMemory;
                if (important) out.appendSlice(alloc, " !important") catch return SanitizeError.OutOfMemory;
                emitted += 1;
            }
        }
    }
    return out.toOwnedSlice(alloc) catch return SanitizeError.OutOfMemory;
}

pub fn replaceCdataOutsideXml(alloc: std.mem.Allocator, html: []const u8): ([]u8) ! SanitizeError {
    const needle = "<![CDATA[";
    const repl = "<!&#91;CDATA[";
    if (std.mem.indexOf(u8, html, needle) == null) {
        return alloc.dupe(u8, html) catch return SanitizeError.OutOfMemory;
    }
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < html.len) {
        if (i + needle.len <= html.len and std.mem.eql(u8, html[i .. i + needle.len], needle)) {
            out.appendSlice(alloc, repl) catch return SanitizeError.OutOfMemory;
            i += needle.len;
        } else {
            out.append(alloc, html[i]) catch return SanitizeError.OutOfMemory;
            i += 1;
        }
    }
    return out.toOwnedSlice(alloc) catch return SanitizeError.OutOfMemory;
}
