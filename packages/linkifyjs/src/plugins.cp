import { isAlpha, isDigit } from "cap:ascii";
const std = @import("std");

pub enum PluginMatchKind {
    hashtag,
    mention,
    ticket,
    ip,
}

pub struct PluginMatch {
    kind: PluginMatchKind,
    value: []const u8,
    href: []u8,
    start: usize,
    end: usize,
}

fn isBoundaryBefore(input: []const u8, pos: usize): bool {
    if (pos == 0) return true;
    const prev = input[pos - 1];
    return !(isAlpha(prev) || isDigit(prev) || prev == '_');
}

/// Finds `#hashtag` tokens in `input` (LinkifyJS hashtag plugin).
pub fn findHashtags(alloc: std.mem.Allocator, input: []const u8, base_href: []const u8): ![]PluginMatch {
    let out: std.ArrayList(PluginMatch) = .empty;
    let i: usize = 0;
    while (i < input.len) : (i += 1) {
        if (input[i] == '#' && isBoundaryBefore(input, i) && i + 1 < input.len && isAlpha(input[i + 1])) {
            const start = i;
            let j = i + 1;
            while (j < input.len && (isAlpha(input[j]) || isDigit(input[j]) || input[j] == '_')) : (j += 1) {}
            const tag_text = input[start..j];
            let href_buf: std.ArrayList(u8) = .empty;
            try href_buf.appendSlice(alloc, base_href);
            try href_buf.appendSlice(alloc, input[start + 1 .. j]);
            try out.append(alloc, PluginMatch{
                kind: .hashtag,
                value: tag_text,
                href: try href_buf.toOwnedSlice(alloc),
                start: start,
                end: j,
            });
            i = j - 1;
        }
    }
    return out.toOwnedSlice(alloc);
}

/// Finds `@mention` tokens in `input` (LinkifyJS mention plugin).
pub fn findMentions(alloc: std.mem.Allocator, input: []const u8, base_href: []const u8): ![]PluginMatch {
    let out: std.ArrayList(PluginMatch) = .empty;
    let i: usize = 0;
    while (i < input.len) : (i += 1) {
        if (input[i] == '@' && isBoundaryBefore(input, i) && i + 1 < input.len && (isAlpha(input[i + 1]) || input[i + 1] == '_')) {
            const start = i;
            let j = i + 1;
            while (j < input.len && (isAlpha(input[j]) || isDigit(input[j]) || input[j] == '_' || input[j] == '-')) : (j += 1) {}
            while (j > start + 1 && input[j - 1] == '-') : (j -= 1) {}
            const mention_text = input[start..j];
            let href_buf: std.ArrayList(u8) = .empty;
            try href_buf.appendSlice(alloc, base_href);
            try href_buf.appendSlice(alloc, input[start + 1 .. j]);
            try out.append(alloc, PluginMatch{
                kind: .mention,
                value: mention_text,
                href: try href_buf.toOwnedSlice(alloc),
                start: start,
                end: j,
            });
            i = j - 1;
        }
    }
    return out.toOwnedSlice(alloc);
}

/// Finds `#123` ticket references in `input` (LinkifyJS ticket plugin).
pub fn findTickets(alloc: std.mem.Allocator, input: []const u8, base_href: []const u8): ![]PluginMatch {
    let out: std.ArrayList(PluginMatch) = .empty;
    let i: usize = 0;
    while (i < input.len) : (i += 1) {
        if (input[i] == '#' && isBoundaryBefore(input, i) && i + 1 < input.len && isDigit(input[i + 1])) {
            const start = i;
            let j = i + 1;
            while (j < input.len && isDigit(input[j])) : (j += 1) {}
            const ticket_text = input[start..j];
            let href_buf: std.ArrayList(u8) = .empty;
            try href_buf.appendSlice(alloc, base_href);
            try href_buf.appendSlice(alloc, input[start + 1 .. j]);
            try out.append(alloc, PluginMatch{
                kind: .ticket,
                value: ticket_text,
                href: try href_buf.toOwnedSlice(alloc),
                start: start,
                end: j,
            });
            i = j - 1;
        }
    }
    return out.toOwnedSlice(alloc);
}

fn parseOctetAt(input: []const u8, start: usize): usize? {
    if (start >= input.len || !isDigit(input[start])) return null;
    let i = start;
    let v: u32 = 0;
    while (i < input.len && isDigit(input[i]) && (i - start) < 3) : (i += 1) {
        v = v * 10 + u32(input[i] - '0');
    }
    if (i < input.len && isDigit(input[i])) return null;
    if (v > 255) return null;
    return i;
}

/// Finds standalone IPv4 addresses (optionally with `:port`) in plain text (LinkifyJS IP plugin).
pub fn findIpv4Addresses(alloc: std.mem.Allocator, input: []const u8, default_protocol: []const u8): ![]PluginMatch {
    let out: std.ArrayList(PluginMatch) = .empty;
    let i: usize = 0;
    while (i < input.len) {
        if (isDigit(input[i]) && isBoundaryBefore(input, i)) {
            const start = i;
            const e1_opt = parseOctetAt(input, start);
            if (e1_opt == null || e1_opt.? >= input.len || input[e1_opt.?] != '.') { i += 1; continue; }
            const e1 = e1_opt.?;
            const e2_opt = parseOctetAt(input, e1 + 1);
            if (e2_opt == null || e2_opt.? >= input.len || input[e2_opt.?] != '.') { i += 1; continue; }
            const e2 = e2_opt.?;
            const e3_opt = parseOctetAt(input, e2 + 1);
            if (e3_opt == null || e3_opt.? >= input.len || input[e3_opt.?] != '.') { i += 1; continue; }
            const e3 = e3_opt.?;
            const e4_opt = parseOctetAt(input, e3 + 1);
            if (e4_opt == null) { i += 1; continue; }
            let end = e4_opt.?;
            if (end < input.len && (isAlpha(input[end]) || input[end] == '.')) {
                i = end;
                continue;
            }
            if (end + 1 < input.len && input[end] == ':' && isDigit(input[end + 1])) {
                let p = end + 1;
                let port: u32 = 0;
                while (p < input.len && isDigit(input[p]) && (p - end - 1) < 5) : (p += 1) {
                    port = port * 10 + u32(input[p] - '0');
                }
                if (port >= 1 && port <= 65535) end = p;
            }
            const ip_str = input[start..end];
            let href_buf: std.ArrayList(u8) = .empty;
            try href_buf.appendSlice(alloc, default_protocol);
            try href_buf.appendSlice(alloc, "://");
            try href_buf.appendSlice(alloc, ip_str);
            try out.append(alloc, PluginMatch{
                kind: .ip,
                value: ip_str,
                href: try href_buf.toOwnedSlice(alloc),
                start: start,
                end: end,
            });
            i = end;
            continue;
        }
        i += 1;
    }
    return out.toOwnedSlice(alloc);
}

/// Strips leading scheme (`http://`, `https://`, `mailto:`, etc.) from a URL or email href.
pub fn stripProtocol(url: []const u8): []const u8 {
    if (idx := std.mem.indexOf(u8, url, "://")) {
        return url[idx + 3 ..];
    }
    if (url.len >= 7 && std.mem.eql(u8, url[0..7], "mailto:")) {
        return url[7..];
    }
    return url;
}

/// Extracts the host/domain portion from a URL string (without scheme, port, or path).
pub fn extractDomain(url: []const u8): []const u8 {
    let rest = stripProtocol(url);
    if (at_idx := std.mem.indexOfScalar(u8, rest, '@')) {
        if (slash_idx := std.mem.indexOfScalar(u8, rest, '/')) {
            if (at_idx < slash_idx) rest = rest[at_idx + 1 ..];
        } else {
            rest = rest[at_idx + 1 ..];
        }
    }
    let end = rest.len;
    let i: usize = 0;
    while (i < rest.len) : (i += 1) {
        const ch = rest[i];
        if (ch == '/' || ch == '?' || ch == '#') {
            end = i;
            break;
        }
    }
    let host = rest[0..end];
    if (host.len > 0 && host[0] != '[') {
        if (colon := std.mem.indexOfScalar(u8, host, ':')) {
            host = host[0..colon];
        }
    }
    return host;
}

/// Strips a single trailing `/` if present (preserving root `"/"`).
pub fn stripTrailingSlash(url: []const u8): []const u8 {
    if (url.len > 1 && url[url.len - 1] == '/') {
        return url[0 .. url.len - 1];
    }
    return url;
}
