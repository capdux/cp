import { isDigit, isAlpha } from "cap:ascii";
import { TextToken, TextTokenKind, isWordLikeToken, isDomainPartToken, isEmailLocalToken } from "./scanner.cp";
import { CustomScheme, isKnownTld, eqAsciiIgnoreCase } from "./tlds.cp";
const std = @import("std");

pub enum MultiTokenKind {
    text,
    url,
    email,
    nl,
}

pub struct MultiToken {
    kind: MultiTokenKind,
    value: []const u8,
    start: usize,
    end: usize,
    is_link: bool,
    has_scheme: bool = false,
}

fn isValidIpv4Octet(s: []const u8): bool {
    if (s.len == 0 || s.len > 3) return false;
    let v: u32 = 0;
    for (ch of s) {
        if (!isDigit(ch)) return false;
        v = v * 10 + u32(ch - '0');
    }
    return v <= 255;
}

fn isValidPort(s: []const u8): bool {
    if (s.len == 0 || s.len > 5) return false;
    let v: u32 = 0;
    for (ch of s) {
        if (!isDigit(ch)) return false;
        v = v * 10 + u32(ch - '0');
    }
    return v >= 1 && v <= 65535;
}

fn isTrailingStopPunct(k: TextTokenKind): bool {
    return k == .dot || k == .colon || k == .query || k == .punctuation || k == .sym;
}

fn isHexToken(s: []const u8): bool {
    if (s.len == 0 || s.len > 4) return false;
    for (ch of s) {
        if (!(isDigit(ch) || (ch >= 'a' && ch <= 'f') || (ch >= 'A' && ch <= 'F'))) return false;
    }
    return true;
}

/// Scans an IPv6 bracketed host like `[::1]` or `[2001:db8::1]`, returning index past `]` or null.
fn tryParseIpv6Host(tokens: []const TextToken, pos: usize): usize? {
    if (pos >= tokens.len || tokens[pos].kind != .open_bracket) return null;
    let i = pos + 1;
    let colons: usize = 0;
    while (i < tokens.len && tokens[i].kind != .close_bracket) : (i += 1) {
        const k = tokens[i].kind;
        if (k == .colon) {
            colons += 1;
        } else if (isWordLikeToken(k) && isHexToken(tokens[i].value)) {
            // valid hex segment
        } else {
            return null;
        }
    }
    if (i < tokens.len && tokens[i].kind == .close_bracket && colons >= 2) {
        return i + 1;
    }
    return null;
}

/// Scans an IPv4 host `a.b.c.d`, returning index past `d` or null.
fn tryParseIpv4Host(tokens: []const TextToken, pos: usize): usize? {
    if (pos + 6 >= tokens.len) return null;
    if (tokens[pos].kind != .num || !isValidIpv4Octet(tokens[pos].value)) return null;
    if (tokens[pos + 1].kind != .dot) return null;
    if (tokens[pos + 2].kind != .num || !isValidIpv4Octet(tokens[pos + 2].value)) return null;
    if (tokens[pos + 3].kind != .dot) return null;
    if (tokens[pos + 4].kind != .num || !isValidIpv4Octet(tokens[pos + 4].value)) return null;
    if (tokens[pos + 5].kind != .dot) return null;
    if (tokens[pos + 6].kind != .num || !isValidIpv4Octet(tokens[pos + 6].value)) return null;
    return pos + 7;
}

pub struct DomainScanResult {
    end_idx: usize,
    label_count: usize,
    last_label: []const u8,
    has_known_tld: bool,
    is_localhost: bool,
}

/// Scans a domain label sequence (e.g. `sub.example.co.uk` or `localhost`).
/// Rejects labels starting or ending with `-`.
fn scanDomain(tokens: []const TextToken, pos: usize): DomainScanResult? {
    let i = pos;
    let labels: usize = 0;
    let last_label: []const u8 = "";
    let last_is_tld = false;
    let is_lh = false;

    while (i < tokens.len) {
        const label_start = i;
        if (!isWordLikeToken(tokens[i].kind)) break;
        while (i < tokens.len && isDomainPartToken(tokens[i].kind)) : (i += 1) {}
        // Trim trailing hyphens from label
        while (i > label_start && tokens[i - 1].kind == .hyphen) : (i -= 1) {}
        if (i == label_start) break;

        labels += 1;
        if (i - label_start == 1) {
            last_label = tokens[label_start].value;
            last_is_tld = tokens[label_start].kind == .tld || isKnownTld(last_label);
            is_lh = (labels == 1 && tokens[label_start].kind == .localhost);
        } else {
            last_label = tokens[label_start].value;
            last_is_tld = false;
            is_lh = false;
        }

        if (i < tokens.len && tokens[i].kind == .dot && i + 1 < tokens.len && isWordLikeToken(tokens[i + 1].kind)) {
            i += 1;
            continue;
        }
        break;
    }

    if (labels == 0) return null;
    return DomainScanResult{
        end_idx: i,
        label_count: labels,
        last_label: last_label,
        has_known_tld: last_is_tld,
        is_localhost: is_lh,
    };
}

/// Consumes optional `:port` followed by URL path / query / fragment with balanced brackets/parens.
fn scanUrlTail(tokens: []const TextToken, start_pos: usize): usize {
    let i = start_pos;
    // Optional :port
    if (i + 1 < tokens.len && tokens[i].kind == .colon && tokens[i + 1].kind == .num && isValidPort(tokens[i + 1].value)) {
        i += 2;
    }
    // Path / query / fragment only starts on `/`, `?`, or `#`
    if (i >= tokens.len) return i;
    const first_k = tokens[i].kind;
    if (first_k != .slash && first_k != .query && first_k != .hash) {
        return i;
    }

    let paren_depth: i32 = 0;
    let bracket_depth: i32 = 0;
    let brace_depth: i32 = 0;
    let end = i;

    while (i < tokens.len) : (i += 1) {
        const k = tokens[i].kind;
        if (k == .ws || k == .nl) break;
        if (k == .sym) break;
        if (k == .punctuation) {
            const pv = tokens[i].value;
            if (pv.len == 1 && (pv[0] == '"' || pv[0] == '\'' || pv[0] == '<' || pv[0] == '>')) break;
        }
        if (k == .open_paren) {
            paren_depth += 1;
        } else if (k == .close_paren) {
            if (paren_depth == 0) break;
            paren_depth -= 1;
        } else if (k == .open_bracket) {
            bracket_depth += 1;
        } else if (k == .close_bracket) {
            if (bracket_depth == 0) break;
            bracket_depth -= 1;
        } else if (k == .open_brace) {
            brace_depth += 1;
        } else if (k == .close_brace) {
            if (brace_depth == 0) break;
            brace_depth -= 1;
        }
        end = i + 1;
    }

    // Strip trailing sentence punctuation (`.`, `,`, `;`, `!`, `?`, `:`)
    while (end > start_pos) {
        const last_k = tokens[end - 1].kind;
        if (isTrailingStopPunct(last_k)) {
            end -= 1;
            continue;
        }
        break;
    }
    return end;
}

/// Attempts to parse a `scheme://...` or `mailto:...` URL starting at `pos`.
fn tryParseSchemeUrl(tokens: []const TextToken, pos: usize): usize? {
    const tok = tokens[pos];
    if (tok.kind == .slash_scheme) {
        if (pos + 3 >= tokens.len) return null;
        if (tokens[pos + 1].kind != .colon || tokens[pos + 2].kind != .slash || tokens[pos + 3].kind != .slash) return null;
        let i = pos + 4;
        if (i >= tokens.len) return null;

        // Optional userinfo `user[:pass]@`
        let scan_at = i;
        while (scan_at < tokens.len && tokens[scan_at].kind != .ws && tokens[scan_at].kind != .nl && tokens[scan_at].kind != .slash && tokens[scan_at].kind != .query && tokens[scan_at].kind != .hash) : (scan_at += 1) {
            if (tokens[scan_at].kind == .at) {
                i = scan_at + 1;
                break;
            }
        }
        if (i >= tokens.len) return null;

        // Host: IPv6, IPv4, localhost, or domain
        if (v6_end := tryParseIpv6Host(tokens, i)) {
            return scanUrlTail(tokens, v6_end);
        }
        if (v4_end := tryParseIpv4Host(tokens, i)) {
            return scanUrlTail(tokens, v4_end);
        }
        if (dom := scanDomain(tokens, i)) {
            if (dom.is_localhost || dom.label_count >= 1) {
                return scanUrlTail(tokens, dom.end_idx);
            }
        }
        return null;
    }

    if (tok.kind == .scheme) {
        if (pos + 2 >= tokens.len || tokens[pos + 1].kind != .colon) return null;
        if (eqAsciiIgnoreCase(tok.value, "mailto")) {
            if (email_end := tryParseEmailAt(tokens, pos + 2)) {
                return email_end;
            }
            return null;
        }
        // Generic no-slash scheme (e.g. `tel:+1-555-0100`, `urn:isbn:0451450523`)
        let i = pos + 2;
        if (tokens[i].kind == .ws || tokens[i].kind == .nl) return null;
        while (i < tokens.len && tokens[i].kind != .ws && tokens[i].kind != .nl && tokens[i].kind != .punctuation && tokens[i].kind != .close_paren && tokens[i].kind != .close_bracket) : (i += 1) {}
        while (i > pos + 2 && isTrailingStopPunct(tokens[i - 1].kind)) : (i -= 1) {}
        if (i > pos + 2) return i;
    }

    return null;
}

/// Attempts to parse an email address `local@domain.tld` starting at `pos`.
fn tryParseEmailAt(tokens: []const TextToken, pos: usize): usize? {
    if (pos >= tokens.len || !isWordLikeToken(tokens[pos].kind)) return null;
    let i = pos;
    let prev_dot = false;
    while (i < tokens.len && isEmailLocalToken(tokens[i].kind)) : (i += 1) {
        if (tokens[i].kind == .dot) {
            if (prev_dot) return null;
            prev_dot = true;
        } else {
            prev_dot = false;
        }
    }
    if (i == pos || prev_dot) return null;
    if (i >= tokens.len || tokens[i].kind != .at) return null;
    const domain_start = i + 1;
    if (domain_start >= tokens.len) return null;
    if (dom := scanDomain(tokens, domain_start)) {
        if (dom.label_count >= 2 && dom.has_known_tld) {
            return dom.end_idx;
        }
    }
    return null;
}

/// Attempts to parse a schemeless domain URL like `example.com/path` starting at `pos`.
fn tryParseBareDomainUrl(tokens: []const TextToken, pos: usize): usize? {
    // Do not match if immediately preceded by `@` or `/` or word char
    if (pos > 0) {
        const pk = tokens[pos - 1].kind;
        if (pk == .at || pk == .slash || pk == .dot || pk == .underscore || isWordLikeToken(pk)) {
            return null;
        }
    }
    if (dom := scanDomain(tokens, pos)) {
        if (dom.label_count >= 2 && dom.has_known_tld) {
            return scanUrlTail(tokens, dom.end_idx);
        }
    }
    return null;
}

fn appendTextRange(alloc: std.mem.Allocator, out: *std.ArrayList(MultiToken), input: []const u8, start: usize, end: usize): !void {
    if (start >= end) return;
    if (out.items.len > 0 && out.items[out.items.len - 1].kind == .text) {
        const prev_start = out.items[out.items.len - 1].start;
        out.items[out.items.len - 1].end = end;
        out.items[out.items.len - 1].value = input[prev_start..end];
        return;
    }
    try out.append(alloc, MultiToken{
        kind: .text,
        value: input[start..end],
        start: start,
        end: end,
        is_link: false,
    });
}

/// Parses scanned tokens into high-level `MultiToken`s (`text`, `url`, `email`, `nl`).
pub fn parseMultiTokens(alloc: std.mem.Allocator, input: []const u8, tokens: []const TextToken): ![]MultiToken {
    let out: std.ArrayList(MultiToken) = .empty;
    let i: usize = 0;

    while (i < tokens.len) {
        const tok = tokens[i];
        if (tok.kind == .nl) {
            try out.append(alloc, MultiToken{
                kind: .nl,
                value: tok.value,
                start: tok.start,
                end: tok.end,
                is_link: false,
            });
            i += 1;
            continue;
        }

        // 1. Explicit scheme URL (https://..., ftp://..., mailto:...)
        if (tok.kind == .slash_scheme || tok.kind == .scheme) {
            if (end_idx := tryParseSchemeUrl(tokens, i)) {
                const byte_start = tokens[i].start;
                const byte_end = tokens[end_idx - 1].end;
                const is_mailto = eqAsciiIgnoreCase(tok.value, "mailto");
                try out.append(alloc, MultiToken{
                    kind: if (is_mailto) .email else .url,
                    value: input[byte_start..byte_end],
                    start: byte_start,
                    end: byte_end,
                    is_link: true,
                    has_scheme: true,
                });
                i = end_idx;
                continue;
            }
        }

        // 2. Email address (local@domain.tld)
        if (isWordLikeToken(tok.kind)) {
            if (email_end := tryParseEmailAt(tokens, i)) {
                const byte_start = tokens[i].start;
                const byte_end = tokens[email_end - 1].end;
                try out.append(alloc, MultiToken{
                    kind: .email,
                    value: input[byte_start..byte_end],
                    start: byte_start,
                    end: byte_end,
                    is_link: true,
                    has_scheme: false,
                });
                i = email_end;
                continue;
            }
        }

        // 3. Schemeless domain URL (example.com/path)
        if (isWordLikeToken(tok.kind)) {
            if (url_end := tryParseBareDomainUrl(tokens, i)) {
                const byte_start = tokens[i].start;
                const byte_end = tokens[url_end - 1].end;
                try out.append(alloc, MultiToken{
                    kind: .url,
                    value: input[byte_start..byte_end],
                    start: byte_start,
                    end: byte_end,
                    is_link: true,
                    has_scheme: false,
                });
                i = url_end;
                continue;
            }
        }

        try appendTextRange(alloc, &out, input, tok.start, tok.end);
        i += 1;
    }

    return out.toOwnedSlice(alloc);
}
