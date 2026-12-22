// Source: Clean-room pure-CP implementation of WHATWG URLPattern Standard (https://urlpattern.spec.whatwg.org/)
// packages/urlpattern/src/url_parser.cp — URL component parser, baseURL resolver & constructor string parser.

const std = @import("std");
import { OwnedBytes } from "../../col/raiiContainers.cp";
import { toAscii as idnaToAscii } from "../../text/idna.cp";
import {
    URLPatternInit,
    ParsedUrlComponents,
    upToLower,
    upEq,
    upEqCI,
    upIsAlpha,
    upIsDigit,
} from "./types.cp";

pub fn defaultPortForProtocol(proto: string): string {
    if (upEqCI(proto, "http") || upEqCI(proto, "ws")) return "80";
    if (upEqCI(proto, "https") || upEqCI(proto, "wss")) return "443";
    if (upEqCI(proto, "ftp")) return "21";
    return "";
}

pub fn isSpecialProtocol(proto: string): bool {
    return upEqCI(proto, "http") ||
        upEqCI(proto, "https") ||
        upEqCI(proto, "ws") ||
        upEqCI(proto, "wss") ||
        upEqCI(proto, "ftp") ||
        upEqCI(proto, "file");
}

fn isSchemeChar(c: u8): bool {
    return upIsAlpha(c) || upIsDigit(c) || c == '+' || c == '-' || c == '.';
}

/// Normalize protocol string by stripping optional trailing `:`.
pub fn stripTrailingColon(s: string): string {
    if (s.len > 0 && s[s.len - 1] == ':') {
        return s[0 .. s.len - 1];
    }
    return s;
}

/// Normalize search string by stripping optional leading `?`.
pub fn stripLeadingQuestion(s: string): string {
    if (s.len > 0 && s[0] == '?') {
        return s[1..];
    }
    return s;
}

/// Normalize hash string by stripping optional leading `#`.
pub fn stripLeadingHash(s: string): string {
    if (s.len > 0 && s[0] == '#') {
        return s[1..];
    }
    return s;
}

/// Returns true if `s` contains any URLPattern syntax metacharacter.
pub fn hasPatternMeta(s: string): bool {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c == '+' || c == '*' || c == '?' || c == ':' || c == '{' || c == '}' || c == '(' || c == ')' || c == '\\') {
            return true;
        }
    }
    return false;
}

/// WHATWG URLPattern §3 "escape a pattern string":
/// Escapes `+`, `*`, `?`, `:`, `{`, `}`, `(`, `)`, `\` with a leading `\`.
/// Zero-allocation fast path when `s` contains no metacharacters.
pub fn escapePatternString(s: string): string {
    if (!hasPatternMeta(s)) return s;
    let out = OwnedBytes.init(std.heap.page_allocator);
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c == '+' || c == '*' || c == '?' || c == ':' || c == '{' || c == '}' || c == '(' || c == ')' || c == '\\') {
            out.appendByte('\\') catch return s;
        }
        out.appendByte(c) catch return s;
    }
    return out.toOwnedSlice() catch return s;
}

fn hasUppercaseAscii(s: string): bool {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (s[i] >= 'A' && s[i] <= 'Z') return true;
    }
    return false;
}

fn toLowerAllocIfNeeded(s: string): string {
    if (!hasUppercaseAscii(s)) return s;
    let out = OwnedBytes.init(std.heap.page_allocator);
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        out.appendByte(upToLower(s[i])) catch return s;
    }
    return out.toOwnedSlice() catch return s;
}

fn hasNonAscii(s: string): bool {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (s[i] >= 0x80) return true;
    }
    return false;
}

fn isForbiddenHostChar(c: u8): bool {
    return c == 0x00 || c == '\t' || c == '\n' || c == '\r' || c == ' ' ||
        c == '#' || c == '/' || c == ':' || c == '<' || c == '>' ||
        c == '?' || c == '@' || c == '[' || c == '\\' || c == ']' ||
        c == '^' || c == '|';
}

/// Validate & canonicalize a literal protocol (no pattern metacharacters).
pub fn canonicalizeProtocol(proto: string): string? {
    if (proto.len == 0) return "";
    if (hasPatternMeta(proto)) return proto;
    if (!upIsAlpha(proto[0])) return null;
    let i: usize = 1;
    while (i < proto.len) : (i += 1) {
        if (!isSchemeChar(proto[i])) return null;
    }
    return toLowerAllocIfNeeded(proto);
}

/// Validate & canonicalize a literal port string (digits only, <= 65535, strips leading zeros and default port).
pub fn canonicalizePort(port: string, proto: string): string? {
    if (port.len == 0) return "";
    if (hasPatternMeta(port)) return port;

    let val: u32 = 0;
    let i: usize = 0;
    while (i < port.len) : (i += 1) {
        const c = port[i];
        if (!upIsDigit(c)) return null;
        val = val * 10 + ((c - '0') as u32);
        if (val > 65535) return null;
    }

    // Strip leading zeros (keeping single "0" if val == 0)
    let start: usize = 0;
    while (start + 1 < port.len && port[start] == '0') : (start += 1) {}
    const norm = port[start..];

    const def_port = defaultPortForProtocol(proto);
    if (def_port.len > 0 && upEq(norm, def_port)) {
        return "";
    }
    return norm;
}

/// Validate & canonicalize a literal hostname (IPv6 bracketed, ASCII lowercase, or IDNA punycode).
pub fn canonicalizeHostname(host: string): string? {
    if (host.len == 0) return "";
    if (hasPatternMeta(host)) return host;

    // Bracketed IPv6 literal `[...]`
    if (host[0] == '[') {
        if (host.len < 3 || host[host.len - 1] != ']') return null;
        return toLowerAllocIfNeeded(host);
    }

    // Non-ASCII domain -> IDNA/punycode toAscii
    if (hasNonAscii(host)) {
        const ascii = idnaToAscii(std.heap.page_allocator, host) catch return null;
        return ascii;
    }

    let i: usize = 0;
    while (i < host.len) : (i += 1) {
        if (isForbiddenHostChar(host[i])) return null;
    }
    return toLowerAllocIfNeeded(host);
}

/// Resolve a relative URLPattern pathname (not starting with `/`) against an escaped `base_path` directory.
pub fn resolveRelativePatternPath(base_path: string, rel_pat: string): string {
    let dir_end: usize = 0;
    let i: usize = 0;
    while (i < base_path.len) : (i += 1) {
        if (base_path[i] == '/') dir_end = i + 1;
    }
    const base_dir = if (dir_end > 0) base_path[0..dir_end] else "/";
    const esc_dir = escapePatternString(base_dir);

    let out = OwnedBytes.init(std.heap.page_allocator);
    out.appendSlice(esc_dir) catch return rel_pat;
    out.appendSlice(rel_pat) catch return rel_pat;
    return out.toOwnedSlice() catch return rel_pat;
}

fn failParsed(): ParsedUrlComponents {
    return ParsedUrlComponents{
        protocol: "",
        username: "",
        password: "",
        hostname: "",
        port: "",
        pathname: "",
        search: "",
        hash: "",
        ok: false,
    };
}

/// Parse an absolute URL into its 8 WHATWG URLPattern components (zero-allocation).
pub fn parseAbsoluteUrl(input: string): ParsedUrlComponents {
    if (input.len == 0 || !upIsAlpha(input[0])) {
        return failParsed();
    }

    let i: usize = 1;
    while (i < input.len && isSchemeChar(input[i])) : (i += 1) {}
    if (i >= input.len || input[i] != ':') {
        return failParsed();
    }

    const protocol = toLowerAllocIfNeeded(input[0..i]);
    let pos: usize = i + 1;

    let username: string = "";
    let password: string = "";
    let hostname: string = "";
    let port: string = "";
    let pathname: string = "";
    let search: string = "";
    let hash: string = "";

    let has_authority = false;
    if (pos + 1 < input.len && input[pos] == '/' && input[pos + 1] == '/') {
        has_authority = true;
        pos += 2;

        // Find end of authority: '/', '?', '#', or end
        let auth_end = pos;
        while (auth_end < input.len) : (auth_end += 1) {
            const c = input[auth_end];
            if (c == '/' || c == '?' || c == '#') break;
        }
        const auth = input[pos..auth_end];
        pos = auth_end;

        // Split userinfo@hostport (last '@')
        let hostport = auth;
        let last_at: usize? = null;
        let k: usize = 0;
        while (k < auth.len) : (k += 1) {
            if (auth[k] == '@') last_at = k;
        }
        if (last_at != null) {
            const userinfo = auth[0..last_at.?];
            hostport = auth[last_at.? + 1 ..];
            let colon: usize? = null;
            let u: usize = 0;
            while (u < userinfo.len) : (u += 1) {
                if (userinfo[u] == ':') {
                    colon = u;
                    break;
                }
            }
            if (colon != null) {
                username = userinfo[0..colon.?];
                password = userinfo[colon.? + 1 ..];
            } else {
                username = userinfo;
            }
        }

        // Split host[:port] (IPv6 bracket-aware)
        if (hostport.len > 0 && hostport[0] == '[') {
            let rb: usize? = null;
            let j: usize = 1;
            while (j < hostport.len) : (j += 1) {
                if (hostport[j] == ']') {
                    rb = j;
                    break;
                }
            }
            if (rb != null) {
                hostname = hostport[0 .. rb.? + 1];
                if (rb.? + 1 < hostport.len && hostport[rb.? + 1] == ':') {
                    port = hostport[rb.? + 2 ..];
                }
            } else {
                hostname = hostport;
            }
        } else {
            let colon: usize? = null;
            let j: usize = 0;
            while (j < hostport.len) : (j += 1) {
                if (hostport[j] == ':') {
                    colon = j;
                    break;
                }
            }
            if (colon != null) {
                hostname = hostport[0..colon.?];
                port = hostport[colon.? + 1 ..];
            } else {
                hostname = hostport;
            }
        }

        // Validate & canonicalize hostname + port
        if (hostname.len > 0) {
            hostname = canonicalizeHostname(hostname) ?? return failParsed();
        }
        if (port.len > 0) {
            port = canonicalizePort(port, protocol) ?? return failParsed();
        }
    }

    // Parse pathname up to '?' or '#'
    let path_end = pos;
    while (path_end < input.len && input[path_end] != '?' && input[path_end] != '#') : (path_end += 1) {}
    pathname = input[pos..path_end];
    if (has_authority && pathname.len == 0) {
        pathname = "/";
    }
    pos = path_end;

    // Parse search (without leading '?')
    if (pos < input.len && input[pos] == '?') {
        pos += 1;
        let q_end = pos;
        while (q_end < input.len && input[q_end] != '#') : (q_end += 1) {}
        search = input[pos..q_end];
        pos = q_end;
    }

    // Parse hash (without leading '#')
    if (pos < input.len && input[pos] == '#') {
        hash = input[pos + 1 ..];
    }

    return ParsedUrlComponents{
        protocol: protocol,
        username: username,
        password: password,
        hostname: hostname,
        port: port,
        pathname: pathname,
        search: search,
        hash: hash,
        ok: true,
    };
}

fn resolveRelativePath(base_path: string, rel_path: string, out: []u8): string {
    // Find last '/' in base_path
    let dir_end: usize = 0;
    let i: usize = 0;
    while (i < base_path.len) : (i += 1) {
        if (base_path[i] == '/') dir_end = i + 1;
    }

    let p: usize = 0;
    if (dir_end == 0) {
        if (p < out.len) {
            out[p] = '/';
            p += 1;
        }
    } else {
        let j: usize = 0;
        while (j < dir_end && p < out.len) : (j += 1) {
            out[p] = base_path[j];
            p += 1;
        }
    }

    let k: usize = 0;
    while (k < rel_path.len && p < out.len) : (k += 1) {
        out[p] = rel_path[k];
        p += 1;
    }
    return out[0..p];
}

/// Parse an input URL string (with optional `base_url` for relative resolution) into `ParsedUrlComponents`.
pub fn parseUrlComponents(input: string, base_url: string?, path_buf: []u8): ParsedUrlComponents {
    // 1. Try absolute URL first
    const abs = parseAbsoluteUrl(input);
    if (abs.ok) return abs;

    // 2. Otherwise require base_url
    if (base_url == null) return failParsed();
    const base = parseAbsoluteUrl(base_url.?);
    if (!base.ok) return failParsed();

    // 3. Protocol-relative `//host/path`
    if (input.len >= 2 && input[0] == '/' && input[1] == '/') {
        // Combine base.protocol + ":" + input into path_buf
        const needed = base.protocol.len + 1 + input.len;
        if (needed <= path_buf.len) {
            let p: usize = 0;
            let i: usize = 0;
            while (i < base.protocol.len) : (i += 1) {
                path_buf[p] = base.protocol[i];
                p += 1;
            }
            path_buf[p] = ':';
            p += 1;
            i = 0;
            while (i < input.len) : (i += 1) {
                path_buf[p] = input[i];
                p += 1;
            }
            return parseAbsoluteUrl(path_buf[0..p]);
        }
        return failParsed();
    }

    // 4. Empty input inherits base minus hash
    if (input.len == 0) {
        return ParsedUrlComponents{
            protocol: base.protocol,
            username: base.username,
            password: base.password,
            hostname: base.hostname,
            port: base.port,
            pathname: base.pathname,
            search: base.search,
            hash: "",
            ok: true,
        };
    }

    // 5. Hash-only `#...`
    if (input[0] == '#') {
        return ParsedUrlComponents{
            protocol: base.protocol,
            username: base.username,
            password: base.password,
            hostname: base.hostname,
            port: base.port,
            pathname: base.pathname,
            search: base.search,
            hash: input[1..],
            ok: true,
        };
    }

    // 6. Query-only `?q[#h]`
    if (input[0] == '?') {
        let q_end: usize = 1;
        while (q_end < input.len && input[q_end] != '#') : (q_end += 1) {}
        const search = input[1..q_end];
        const hash = if (q_end < input.len && input[q_end] == '#') input[q_end + 1 ..] else "";
        return ParsedUrlComponents{
            protocol: base.protocol,
            username: base.username,
            password: base.password,
            hostname: base.hostname,
            port: base.port,
            pathname: base.pathname,
            search: search,
            hash: hash,
            ok: true,
        };
    }

    // 7. Root-relative `/path[?q][#h]` or path-relative `rel[?q][#h]`
    let path_end: usize = 0;
    while (path_end < input.len && input[path_end] != '?' && input[path_end] != '#') : (path_end += 1) {}
    const raw_path = input[0..path_end];
    const pathname = if (raw_path.len > 0 && raw_path[0] == '/')
        raw_path
    else
        resolveRelativePath(base.pathname, raw_path, path_buf);

    let pos = path_end;
    let search: string = "";
    let hash: string = "";
    if (pos < input.len && input[pos] == '?') {
        pos += 1;
        let q_end = pos;
        while (q_end < input.len && input[q_end] != '#') : (q_end += 1) {}
        search = input[pos..q_end];
        pos = q_end;
    }
    if (pos < input.len && input[pos] == '#') {
        hash = input[pos + 1 ..];
    }

    return ParsedUrlComponents{
        protocol: base.protocol,
        username: base.username,
        password: base.password,
        hostname: base.hostname,
        port: base.port,
        pathname: pathname,
        search: search,
        hash: hash,
        ok: true,
    };
}

/// Find the first index of `ch` in `s` starting at `start` at nesting depth 0 (outside `(...)`, `{...}`, and `\x`).
fn findAtDepth0(s: string, start: usize, ch: u8): usize? {
    let i = start;
    let paren_depth: usize = 0;
    let brace_depth: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c == '\\') {
            i += 1;
            continue;
        }
        if (c == '(') {
            paren_depth += 1;
        } else if (c == ')' && paren_depth > 0) {
            paren_depth -= 1;
        } else if (c == '{') {
            brace_depth += 1;
        } else if (c == '}' && brace_depth > 0) {
            brace_depth -= 1;
        } else if (paren_depth == 0 && brace_depth == 0 && c == ch) {
            return i;
        }
    }
    return null;
}

/// Find the first index of any of `/`, `?`, `#` at depth 0.
fn findAuthEndDepth0(s: string, start: usize): usize {
    let i = start;
    let paren_depth: usize = 0;
    let brace_depth: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c == '\\') {
            i += 1;
            continue;
        }
        if (c == '(') {
            paren_depth += 1;
        } else if (c == ')' && paren_depth > 0) {
            paren_depth -= 1;
        } else if (c == '{') {
            brace_depth += 1;
        } else if (c == '}' && brace_depth > 0) {
            brace_depth -= 1;
        } else if (paren_depth == 0 && brace_depth == 0) {
            if (c == '/' || c == '?' || c == '#') return i;
        }
    }
    return s.len;
}

/// Find the first index of `?` or `#` at depth 0 (note: `?` right after `:id`, `)`, `}`, or `*` is a modifier, NOT search start!).
fn findPathEndDepth0(s: string, start: usize): usize {
    let i = start;
    let paren_depth: usize = 0;
    let brace_depth: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c == '\\') {
            i += 1;
            continue;
        }
        if (c == '(') {
            paren_depth += 1;
        } else if (c == ')' && paren_depth > 0) {
            paren_depth -= 1;
        } else if (c == '{') {
            brace_depth += 1;
        } else if (c == '}' && brace_depth > 0) {
            brace_depth -= 1;
        } else if (paren_depth == 0 && brace_depth == 0) {
            if (c == '#') return i;
            if (c == '?') {
                // Distinguish optional modifier `?` on a group/param (e.g. `/:id?`, `{/a}?`, `(\d+)?`)
                // from query string delimiter `?page=:page`.
                // If `?` is at end of string or followed by `/` or `#` or `?`, it's a modifier!
                // If preceded by `)` or `}` and followed by `/` or end or `#`, it's a modifier.
                // If preceded by an identifier inside `:name?` and followed by `/` or end or `#` or `?`, it's a modifier!
                const next_is_sep = (i + 1 >= s.len) || (s[i + 1] == '/') || (s[i + 1] == '#') || (s[i + 1] == '?');
                if (next_is_sep && i > start) {
                    const prev = s[i - 1];
                    if (prev == ')' || prev == '}' || prev == '*' || upIsAlpha(prev) || upIsDigit(prev) || prev == '_') {
                        // Check if `?` is modifying a `:name` or group
                        if (prev == ')' || prev == '}' || prev == '*') {
                            continue;
                        }
                        // Scan back over identifier to see if preceded by `:`
                        let b = i;
                        while (b > start && (upIsAlpha(s[b - 1]) || upIsDigit(s[b - 1]) || s[b - 1] == '_' || s[b - 1] == '$')) {
                            b -= 1;
                        }
                        if (b > start && s[b - 1] == ':') {
                            continue;
                        }
                    }
                }
                return i;
            }
        }
    }
    return s.len;
}

/// Find the last `@` at depth 0 inside an authority slice.
fn findLastAtDepth0(s: string): usize? {
    let i: usize = 0;
    let paren_depth: usize = 0;
    let brace_depth: usize = 0;
    let found: usize? = null;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c == '\\') {
            i += 1;
            continue;
        }
        if (c == '(') {
            paren_depth += 1;
        } else if (c == ')' && paren_depth > 0) {
            paren_depth -= 1;
        } else if (c == '{') {
            brace_depth += 1;
        } else if (c == '}' && brace_depth > 0) {
            brace_depth -= 1;
        } else if (paren_depth == 0 && brace_depth == 0 && c == '@') {
            found = i;
        }
    }
    return found;
}

/// Find host:port colon at depth 0 (outside `[...]` IPv6 and NOT a `:name` parameter at start of host or after `.`).
fn findPortColonDepth0(s: string): usize? {
    let i: usize = 0;
    let paren_depth: usize = 0;
    let brace_depth: usize = 0;
    let in_bracket = false;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c == '\\') {
            i += 1;
            continue;
        }
        if (c == '[') {
            in_bracket = true;
        } else if (c == ']') {
            in_bracket = false;
        } else if (c == '(') {
            paren_depth += 1;
        } else if (c == ')' && paren_depth > 0) {
            paren_depth -= 1;
        } else if (c == '{') {
            brace_depth += 1;
        } else if (c == '}' && brace_depth > 0) {
            brace_depth -= 1;
        } else if (!in_bracket && paren_depth == 0 && brace_depth == 0 && c == ':') {
            // A `:` at index 0 or right after `.` is a `:name` hostname param (e.g. `:sub.example.com` or `a.:b.com`), NOT port!
            if (i == 0 || s[i - 1] == '.') {
                continue;
            }
            return i;
        }
    }
    return null;
}

/// Parse a WHATWG URLPattern constructor string (e.g. `"https://*.example.com/books/:id(\\d+)?page=:page"`)
/// into a `URLPatternInit`.
pub fn parseConstructorString(input: string, base_url: string?): URLPatternInit? {
    if (input.len == 0) {
        if (base_url != null) {
            return URLPatternInit{ baseURL: base_url };
        }
        return null;
    }

    let init = URLPatternInit{ baseURL: base_url };

    // Case A: Hash-only `#...` (relative — requires baseURL)
    if (input[0] == '#') {
        if (base_url == null) return null;
        init.hash = input[1..];
        return init;
    }

    // Case B: Search-only `?q[#h]` (relative — requires baseURL; absent hash stays null -> "*")
    if (input[0] == '?') {
        if (base_url == null) return null;
        const hash_idx = findAtDepth0(input, 1, '#');
        if (hash_idx != null) {
            init.search = input[1..hash_idx.?];
            init.hash = input[hash_idx.? + 1 ..];
        } else {
            init.search = input[1..];
        }
        return init;
    }

    // Case C: Root-relative pathname `/path[?q][#h]` (relative — requires baseURL; absent search/hash stay null -> "*")
    if (input[0] == '/' && !(input.len >= 2 && input[1] == '/')) {
        if (base_url == null) return null;
        const path_end = findPathEndDepth0(input, 0);
        init.pathname = input[0..path_end];
        let pos = path_end;
        if (pos < input.len && input[pos] == '?') {
            const hash_idx = findAtDepth0(input, pos + 1, '#');
            if (hash_idx != null) {
                init.search = input[pos + 1 .. hash_idx.?];
                init.hash = input[hash_idx.? + 1 ..];
            } else {
                init.search = input[pos + 1 ..];
            }
        } else if (pos < input.len && input[pos] == '#') {
            init.hash = input[pos + 1 ..];
        }
        return init;
    }

    // Case D: Protocol-relative `//host[:port][/path][?q][#h]` or Full `protocol://...` or `protocol:opaque`
    let pos: usize = 0;
    let has_authority = false;

    if (input.len >= 2 && input[0] == '/' && input[1] == '/') {
        if (base_url == null) return null;
        has_authority = true;
        pos = 2;
    } else {
        // Look for protocol `:` at depth 0 before any `/`, `?`, `#`
        const proto_end = findAuthEndDepth0(input, 0);
        const colon_idx = findAtDepth0(input[0..proto_end], 0, ':');
        if (colon_idx == null || colon_idx.? == 0) {
            // Relative path without leading `/` (only valid with baseURL)
            if (base_url == null) return null;
            const path_end = findPathEndDepth0(input, 0);
            init.pathname = input[0..path_end];
            let p2 = path_end;
            if (p2 < input.len && input[p2] == '?') {
                const hash_idx = findAtDepth0(input, p2 + 1, '#');
                if (hash_idx != null) {
                    init.search = input[p2 + 1 .. hash_idx.?];
                    init.hash = input[hash_idx.? + 1 ..];
                } else {
                    init.search = input[p2 + 1 ..];
                }
            } else if (p2 < input.len && input[p2] == '#') {
                init.hash = input[p2 + 1 ..];
            }
            return init;
        }

        init.protocol = input[0..colon_idx.?];
        pos = colon_idx.? + 1;
        if (pos + 1 < input.len && input[pos] == '/' && input[pos + 1] == '/') {
            has_authority = true;
            pos += 2;
        }
    }

    if (has_authority) {
        const auth_end = findAuthEndDepth0(input, pos);
        const auth = input[pos..auth_end];
        pos = auth_end;

        let hostport = auth;
        const last_at = findLastAtDepth0(auth);
        if (last_at != null) {
            const userinfo = auth[0..last_at.?];
            hostport = auth[last_at.? + 1 ..];
            const ucolon = findAtDepth0(userinfo, 0, ':');
            if (ucolon != null) {
                init.username = userinfo[0..ucolon.?];
                init.password = userinfo[ucolon.? + 1 ..];
            } else {
                init.username = userinfo;
            }
        }

        const port_colon = findPortColonDepth0(hostport);
        if (port_colon != null) {
            init.hostname = hostport[0..port_colon.?];
            init.port = hostport[port_colon.? + 1 ..];
        } else {
            init.hostname = hostport;
            init.port = "";
        }
    }

    // Parse pathname, search, hash (absent search/hash remain null -> "*")
    const path_end = findPathEndDepth0(input, pos);
    const raw_path = input[pos..path_end];
    if (has_authority && raw_path.len == 0) {
        init.pathname = "/";
    } else {
        init.pathname = raw_path;
    }
    pos = path_end;

    if (pos < input.len && input[pos] == '?') {
        const hash_idx = findAtDepth0(input, pos + 1, '#');
        if (hash_idx != null) {
            init.search = input[pos + 1 .. hash_idx.?];
            init.hash = input[hash_idx.? + 1 ..];
        } else {
            init.search = input[pos + 1 ..];
        }
    } else if (pos < input.len && input[pos] == '#') {
        init.hash = input[pos + 1 ..];
    }

    return init;
}
