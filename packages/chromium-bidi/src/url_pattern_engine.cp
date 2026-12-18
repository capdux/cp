// packages/chromium-bidi/src/url_pattern_engine.cp
// W3C WebDriver BiDi `network.UrlPattern` wildcard & structured pattern compiler/matcher
// (`src/bidiMapper/modules/network/NetworkUtils.js` + `src/utils/urlHelpers.js`).

const std = @import("std");
import { eqIgnoreCase } from "cap:ascii";
import { parseBidiUrl, defaultPortForProtocol } from "./utils_core.cp";

/// Glob-style wildcard matcher supporting `*` (0+ chars) and `?` (1 char).
pub fn wildcardMatch(pattern: string, text: string, caseInsensitive: bool): bool {
    let pi: usize = 0;
    let ti: usize = 0;
    let starPi: usize? = null;
    let starTi: usize = 0;

    while (ti < text.len) {
        if (pi < pattern.len && pattern[pi] == '*') {
            starPi = pi;
            starTi = ti;
            pi += 1;
        } else if (pi < pattern.len && (pattern[pi] == '?' || charsEqual(pattern[pi], text[ti], caseInsensitive))) {
            pi += 1;
            ti += 1;
        } else if (sp := starPi) {
            pi = sp + 1;
            starTi += 1;
            ti = starTi;
        } else {
            return false;
        }
    }
    while (pi < pattern.len && pattern[pi] == '*') {
        pi += 1;
    }
    return pi == pattern.len;
}

fn charsEqual(a: u8, b: u8, ci: bool): bool {
    if (a == b) return true;
    if (!ci) return false;
    const la: u8 = if (a >= 'A' && a <= 'Z') a + 32 else a;
    const lb: u8 = if (b >= 'A' && b <= 'Z') b + 32 else b;
    return la == lb;
}

/// Escape special URLPattern characters (`*`, `?`, `:`, `(`, `)`, `{`, `}`, `\`).
pub fn escapeUrlPatternChars(alloc: std.mem.Allocator, input: string): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < input.len) {
        const ch = input[i];
        if (ch == '*' || ch == '?' || ch == ':' || ch == '(' || ch == ')' || ch == '{' || ch == '}' || ch == '\\') {
            try out.append(alloc, '\\');
        }
        try out.append(alloc, ch);
        i += 1;
    }
    return out.toOwnedSlice(alloc);
}

/// Unescape backslash-escaped URLPattern characters (`NetworkUtils.js` `unescapeURLPattern`).
pub fn unescapeUrlPatternChars(alloc: std.mem.Allocator, input: string): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == '\\' && i + 1 < input.len) {
            try out.append(alloc, input[i + 1]);
            i += 2;
        } else {
            try out.append(alloc, input[i]);
            i += 1;
        }
    }
    return out.toOwnedSlice(alloc);
}

/// Compiled structured URL pattern with wildcard support per component.
pub struct CompiledUrlPattern {
    pub protocol: string = "*";
    pub hostname: string = "*";
    pub port: string = "*";
    pub pathname: string = "*";
    pub search: string = "*";

    /// Parse a string pattern like `"https://*.example.com:8443/api/*?v=1"` into components.
    pub static fn fromStringPattern(raw: string): CompiledUrlPattern {
        if (std.mem.eql(u8, raw, "*") || raw.len == 0) {
            return CompiledUrlPattern{};
        }
        const parsed = parseBidiUrl(raw);
        if (!parsed.valid) {
            return CompiledUrlPattern{ pathname: raw };
        }
        return CompiledUrlPattern{
            protocol: parsed.protocol,
            hostname: parsed.hostname,
            port: if (parsed.port.len > 0) parsed.port else "*",
            pathname: parsed.pathname,
            search: if (parsed.search.len > 0) parsed.search else "*",
        };
    }

    /// Match a concrete URL against all 5 URLPattern components.
    pub fn matchesUrl(url: string): bool {
        const p = parseBidiUrl(url);
        if (!p.valid) return false;
        if (!wildcardMatch(_.protocol, p.protocol, true)) return false;
        if (!wildcardMatch(_.hostname, p.hostname, true)) return false;
        const effPort = if (p.port.len > 0) p.port else defaultPortForProtocol(p.protocol);
        if (!std.mem.eql(u8, _.port, "*") && !wildcardMatch(_.port, effPort, false)) return false;
        if (!wildcardMatch(_.pathname, p.pathname, false)) return false;
        if (!std.mem.eql(u8, _.search, "*") && !wildcardMatch(_.search, p.search, false)) return false;
        return true;
    }
}

/// Collection of `CompiledUrlPattern`s (`urlPatterns` array in `network.addIntercept`).
pub struct UrlPatternMatcherSet {
    pub patterns: std.ArrayListUnmanaged(CompiledUrlPattern);

    pub static fn init(): UrlPatternMatcherSet {
        return UrlPatternMatcherSet{ patterns: .empty };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.patterns.deinit(alloc);
    }

    pub fn add(*_, alloc: std.mem.Allocator, pat: CompiledUrlPattern): void! {
        try _.patterns.append(alloc, pat);
    }

    /// Empty pattern set matches all URLs per W3C WebDriver BiDi spec.
    pub fn matchesAny(url: string): bool {
        if (_.patterns.items.len == 0) return true;
        let i: usize = 0;
        while (i < _.patterns.items.len) {
            if (_.patterns.items[i].matchesUrl(url)) return true;
            i += 1;
        }
        return false;
    }
}
