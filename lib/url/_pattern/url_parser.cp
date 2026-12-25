// Source: Clean-room pure-CP implementation of WHATWG URLPattern Standard (https://urlpattern.spec.whatwg.org/)
// lib/url/_pattern/url_parser.cp — URL component parser, baseURL resolver & WHATWG §2.2.2 constructor string parser.

const std = @import("std");
import { OwnedBytes } from "../../col/raiiContainers.cp";
import {
    URLPatternInit,
    ParsedUrlComponents,
    upEq,
    upIsAlpha,
} from "./types.cp";
import {
    defaultPortForProtocol,
    isSpecialProtocol,
    isSchemeChar,
    stripTrailingColon,
    stripLeadingQuestion,
    stripLeadingHash,
    hasPatternMeta,
    escapePatternString,
    isAbsolutePathname,
    isIPv6HostnamePattern,
    toLowerAllocIfNeeded,
    stripTabAndNewline,
    canonicalizeProtocol,
    canonicalizeUsername,
    canonicalizePassword,
    canonicalizeHostname,
    canonicalizeIPv6Hostname,
    canonicalizePort,
    canonicalizePathname,
    canonicalizeOpaquePathname,
    canonicalizeSearch,
    canonicalizeHash,
    resolveRelativePatternPath,
} from "./canonicalize.cp";
import {
    Token,
    TokenKind,
    TokenizePolicy,
    tokenize,
} from "./tokenizer.cp";
import {
    EncodingKind,
    compileComponentWithEncoding,
    protocolMatchesSpecialScheme,
} from "./matcher.cp";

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
        has_opaque_path: false,
    };
}

/// Parse an absolute URL into its 8 canonicalized WHATWG URLPattern components.
pub fn parseAbsoluteUrl(raw_input: string): ParsedUrlComponents {
    const input = stripTabAndNewline(raw_input);
    if (input.len == 0 || !upIsAlpha(input[0])) {
        return failParsed();
    }

    let i: usize = 1;
    while (i < input.len && isSchemeChar(input[i])) : (i += 1) {}
    if (i >= input.len || input[i] != ':') {
        return failParsed();
    }

    const protocol = toLowerAllocIfNeeded(input[0..i]);
    const is_special = isSpecialProtocol(protocol);
    let pos: usize = i + 1;

    let username: string = "";
    let password: string = "";
    let hostname: string = "";
    let port: string = "";
    let pathname: string = "";
    let search: string = "";
    let hash: string = "";

    let has_authority = false;
    if (pos + 1 < input.len && (input[pos] == '/' || (is_special && input[pos] == '\\')) &&
        (input[pos + 1] == '/' || (is_special && input[pos + 1] == '\\'))) {
        has_authority = true;
        pos += 2;
        // Skip extra leading slashes for special schemes (e.g. `https:///...`)
        if (is_special && !upEq(protocol, "file")) {
            while (pos < input.len && (input[pos] == '/' || input[pos] == '\\')) : (pos += 1) {}
        }
    } else if (is_special && !upEq(protocol, "file")) {
        // WHATWG URL standard: special scheme without `//` (e.g. `https:foo:bar@example.com`) still parses authority
        has_authority = true;
        while (pos < input.len && (input[pos] == '/' || input[pos] == '\\')) : (pos += 1) {}
    }

    if (has_authority) {
        let auth_end = pos;
        while (auth_end < input.len) : (auth_end += 1) {
            const c = input[auth_end];
            if (c == '/' || c == '?' || c == '#' || (is_special && c == '\\')) break;
        }
        const auth = input[pos..auth_end];
        pos = auth_end;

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
                username = canonicalizeUsername(userinfo[0..colon.?]);
                password = canonicalizePassword(userinfo[colon.? + 1 ..]);
            } else {
                username = canonicalizeUsername(userinfo);
            }
        }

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
                return failParsed();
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

        if (hostname.len > 0) {
            hostname = canonicalizeHostname(hostname) ?? return failParsed();
        }
        if (port.len > 0) {
            port = canonicalizePort(port, protocol) ?? return failParsed();
        }
    }

    const has_opaque_path = !is_special && !has_authority;

    // Parse pathname up to '?' or '#'
    let path_end = pos;
    while (path_end < input.len && input[path_end] != '?' && input[path_end] != '#') : (path_end += 1) {}
    const raw_path = input[pos..path_end];
    if (has_opaque_path) {
        pathname = canonicalizeOpaquePathname(raw_path);
    } else if (has_authority && raw_path.len == 0) {
        pathname = "/";
    } else {
        pathname = canonicalizePathname(raw_path);
    }
    pos = path_end;

    // Parse search (without leading '?')
    if (pos < input.len && input[pos] == '?') {
        pos += 1;
        let q_end = pos;
        while (q_end < input.len && input[q_end] != '#') : (q_end += 1) {}
        search = canonicalizeSearch(input[pos..q_end]);
        pos = q_end;
    }

    // Parse hash (without leading '#')
    if (pos < input.len && input[pos] == '#') {
        hash = canonicalizeHash(input[pos + 1 ..]);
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
        has_opaque_path: has_opaque_path,
    };
}

fn resolveRelativePath(base_path: string, rel_path: string, out: []u8): string {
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
    return canonicalizePathname(out[0..p]);
}

/// Parse an input URL string (with optional `base_url` for relative resolution) into `ParsedUrlComponents`.
pub fn parseUrlComponents(input: string, base_url: string?, path_buf: []u8): ParsedUrlComponents {
    const abs = parseAbsoluteUrl(input);
    if (abs.ok) return abs;

    if (base_url == null) return failParsed();
    const base = parseAbsoluteUrl(base_url.?);
    if (!base.ok) return failParsed();

    // Empty input inherits base minus hash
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
            has_opaque_path: base.has_opaque_path,
        };
    }

    // Hash-only `#...` is allowed even on opaque-path base URLs
    if (input[0] == '#') {
        return ParsedUrlComponents{
            protocol: base.protocol,
            username: base.username,
            password: base.password,
            hostname: base.hostname,
            port: base.port,
            pathname: base.pathname,
            search: base.search,
            hash: canonicalizeHash(input[1..]),
            ok: true,
            has_opaque_path: base.has_opaque_path,
        };
    }

    // Non-hash relative URLs CANNOT be resolved against an opaque-path base URL (e.g. `data:...`)
    if (base.has_opaque_path) return failParsed();

    // Protocol-relative `//host/path`
    if (input.len >= 2 && input[0] == '/' && input[1] == '/') {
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

    // Query-only `?q[#h]`
    if (input[0] == '?') {
        let q_end: usize = 1;
        while (q_end < input.len && input[q_end] != '#') : (q_end += 1) {}
        const search = canonicalizeSearch(input[1..q_end]);
        const hash = if (q_end < input.len && input[q_end] == '#') canonicalizeHash(input[q_end + 1 ..]) else "";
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
            has_opaque_path: false,
        };
    }

    // Root-relative `/path[?q][#h]` or path-relative `rel[?q][#h]`
    let path_end: usize = 0;
    while (path_end < input.len && input[path_end] != '?' && input[path_end] != '#') : (path_end += 1) {}
    const raw_path = input[0..path_end];
    const pathname = if (raw_path.len > 0 && raw_path[0] == '/')
        canonicalizePathname(raw_path)
    else
        resolveRelativePath(base.pathname, raw_path, path_buf);

    let pos = path_end;
    let search: string = "";
    let hash: string = "";
    if (pos < input.len && input[pos] == '?') {
        pos += 1;
        let q_end = pos;
        while (q_end < input.len && input[q_end] != '#') : (q_end += 1) {}
        search = canonicalizeSearch(input[pos..q_end]);
        pos = q_end;
    }
    if (pos < input.len && input[pos] == '#') {
        hash = canonicalizeHash(input[pos + 1 ..]);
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
        has_opaque_path: false,
    };
}

// ============================================================================
// WHATWG URLPattern §2.2.2 Constructor String Parser (Token-Based State Machine)
// ============================================================================

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
enum CtorState {
    Init,
    Protocol,
    Authority,
    Username,
    Password,
    Hostname,
    Port,
    Pathname,
    Search,
    Hash,
    Done,
}

fn stateOrder(s: CtorState): u8 {
    if (s == CtorState.Init) return 0;
    if (s == CtorState.Protocol) return 1;
    if (s == CtorState.Authority) return 2;
    if (s == CtorState.Username) return 3;
    if (s == CtorState.Password) return 4;
    if (s == CtorState.Hostname) return 5;
    if (s == CtorState.Port) return 6;
    if (s == CtorState.Pathname) return 7;
    if (s == CtorState.Search) return 8;
    if (s == CtorState.Hash) return 9;
    return 10;
}

fn isNonSpecialChar(tok: Token, ch: u8): bool {
    if (tok.value.len != 1 || tok.value[0] != ch) return false;
    return tok.kind == TokenKind.Char || tok.kind == TokenKind.EscapedChar || tok.kind == TokenKind.InvalidChar;
}

fn isSearchPrefix(tokens: []const Token, idx: usize): bool {
    const tok = tokens[idx];
    if (tok.value.len != 1 || tok.value[0] != '?') return false;
    if (tok.kind == TokenKind.Char || tok.kind == TokenKind.EscapedChar) return true;
    if (tok.kind == TokenKind.OtherModifier) {
        if (idx == 0) return true;
        const prev = tokens[idx - 1];
        if (prev.kind == TokenKind.Name || prev.kind == TokenKind.Regexp ||
            prev.kind == TokenKind.Close || prev.kind == TokenKind.Asterisk) {
            return false;
        }
        return true;
    }
    return false;
}

fn isAuthoritySlashes(tokens: []const Token, idx: usize): bool {
    if (idx + 1 >= tokens.len) return false;
    return isNonSpecialChar(tokens[idx], '/') && isNonSpecialChar(tokens[idx + 1], '/');
}

struct CtorParser {
    input: string,
    tokens: []const Token,
    init: URLPatternInit,
    state: CtorState,
    token_index: usize,
    component_start: usize,
    group_depth: usize,
    hostname_ipv6_depth: usize,
    protocol_matches_special: bool,
}

fn makeComponentString(p: *CtorParser): string {
    const start_byte = p.tokens[p.component_start].index;
    const end_byte = p.tokens[p.token_index].index;
    if (end_byte <= start_byte) return "";
    return p.input[start_byte..end_byte];
}

fn setComponentByState(init: *URLPatternInit, st: CtorState, val: string) {
    if (st == CtorState.Protocol) {
        init.protocol = val;
    } else if (st == CtorState.Username) {
        init.username = val;
    } else if (st == CtorState.Password) {
        init.password = val;
    } else if (st == CtorState.Hostname) {
        init.hostname = val;
    } else if (st == CtorState.Port) {
        init.port = val;
    } else if (st == CtorState.Pathname) {
        init.pathname = val;
    } else if (st == CtorState.Search) {
        init.search = val;
    } else if (st == CtorState.Hash) {
        init.hash = val;
    }
}

fn changeCtorState(p: *CtorParser, new_state: CtorState, skip: usize) {
    const old_state = p.state;

    if (old_state != CtorState.Init && old_state != CtorState.Authority && old_state != CtorState.Done) {
        setComponentByState(&p.init, old_state, makeComponentString(p));
    }

    if (old_state != CtorState.Init && new_state != CtorState.Done) {
        const old_ord = stateOrder(old_state);
        const new_ord = stateOrder(new_state);
        if (old_ord < stateOrder(CtorState.Hostname) && new_ord > stateOrder(CtorState.Hostname) && p.init.hostname == null) {
            p.init.hostname = "";
        }
        if (old_ord < stateOrder(CtorState.Port) && new_ord > stateOrder(CtorState.Port) && p.init.port == null) {
            p.init.port = "";
        }
        if (old_ord < stateOrder(CtorState.Pathname) && new_ord > stateOrder(CtorState.Pathname) && p.init.pathname == null) {
            p.init.pathname = if (p.protocol_matches_special) "/" else "";
        }
        if (old_ord < stateOrder(CtorState.Search) && new_ord > stateOrder(CtorState.Search) && p.init.search == null) {
            p.init.search = "";
        }
    }

    // When ending directly from Hostname (e.g. `https://example.com` or `foo://bar`), port is `""` (not `*`).
    if (old_state == CtorState.Hostname && new_state == CtorState.Done && p.init.port == null) {
        p.init.port = "";
    }

    p.state = new_state;
    p.token_index += skip;
    p.component_start = p.token_index;
}

fn rewindAndSetState(p: *CtorParser, new_state: CtorState) {
    p.token_index = p.component_start;
    p.state = new_state;
}

/// Parse a WHATWG URLPattern constructor string into a `URLPatternInit` per §2.2.2.
pub fn parseConstructorString(input: string, base_url: string?): URLPatternInit? {
    if (input.len == 0) {
        if (base_url != null) {
            return URLPatternInit{ baseURL: base_url };
        }
        return null;
    }

    const tlist = tokenize(input, TokenizePolicy.Lenient);
    if (!tlist.ok) return null;

    let base_special = false;
    if (bu := base_url) {
        const bp = parseAbsoluteUrl(bu);
        if (!bp.ok) return null;
        base_special = isSpecialProtocol(bp.protocol);
    }

    let p = CtorParser{
        input: input,
        tokens: tlist.tokens[0..tlist.count],
        init: URLPatternInit{ baseURL: base_url },
        state: CtorState.Init,
        token_index: 0,
        component_start: 0,
        group_depth: 0,
        hostname_ipv6_depth: 0,
        protocol_matches_special: false,
    };

    while (p.token_index < p.tokens.len) {
        const tok = p.tokens[p.token_index];

        if (tok.kind == TokenKind.End) {
            if (p.state == CtorState.Init) {
                if (base_url == null) return null;
                p.protocol_matches_special = base_special;
                rewindAndSetState(&p, CtorState.Pathname);
                continue;
            }
            if (p.state == CtorState.Authority) {
                rewindAndSetState(&p, CtorState.Hostname);
                continue;
            }
            changeCtorState(&p, CtorState.Done, 0);
            break;
        }

        if (tok.kind == TokenKind.Open) {
            p.group_depth += 1;
            p.token_index += 1;
            continue;
        }

        if (p.group_depth > 0) {
            if (tok.kind == TokenKind.Close) {
                p.group_depth -= 1;
            }
            p.token_index += 1;
            continue;
        }

        if (p.state == CtorState.Init) {
            if (isNonSpecialChar(tok, ':')) {
                rewindAndSetState(&p, CtorState.Protocol);
                continue;
            }
            if (isNonSpecialChar(tok, '/') || isSearchPrefix(p.tokens, p.token_index) || isNonSpecialChar(tok, '#')) {
                if (base_url == null) return null;
                p.protocol_matches_special = base_special;
                rewindAndSetState(&p, CtorState.Init);
                const first_tok = p.tokens[0];
                if (isAuthoritySlashes(p.tokens, 0)) {
                    changeCtorState(&p, CtorState.Authority, 2);
                } else if (isNonSpecialChar(first_tok, '#')) {
                    changeCtorState(&p, CtorState.Hash, 1);
                } else if (isSearchPrefix(p.tokens, 0)) {
                    changeCtorState(&p, CtorState.Search, 1);
                } else {
                    changeCtorState(&p, CtorState.Pathname, 0);
                }
                continue;
            }
            p.token_index += 1;
            continue;
        }

        if (p.state == CtorState.Protocol) {
            if (isNonSpecialChar(tok, ':')) {
                const proto_str = makeComponentString(&p);
                const c_proto = compileComponentWithEncoding(proto_str, 0, false, EncodingKind.Protocol);
                if (!c_proto.ok) return null;
                p.protocol_matches_special = protocolMatchesSpecialScheme(c_proto);

                if (p.token_index + 2 < p.tokens.len && isAuthoritySlashes(p.tokens, p.token_index + 1)) {
                    changeCtorState(&p, CtorState.Authority, 3);
                } else if (p.protocol_matches_special) {
                    changeCtorState(&p, CtorState.Authority, 1);
                } else {
                    changeCtorState(&p, CtorState.Pathname, 1);
                }
                continue;
            }
            p.token_index += 1;
            continue;
        }

        if (p.state == CtorState.Authority) {
            if (isNonSpecialChar(tok, '@')) {
                rewindAndSetState(&p, CtorState.Username);
                continue;
            }
            if (isNonSpecialChar(tok, '/') || isSearchPrefix(p.tokens, p.token_index) || isNonSpecialChar(tok, '#')) {
                rewindAndSetState(&p, CtorState.Hostname);
                continue;
            }
            p.token_index += 1;
            continue;
        }

        if (p.state == CtorState.Username) {
            if (isNonSpecialChar(tok, ':')) {
                changeCtorState(&p, CtorState.Password, 1);
                continue;
            }
            if (isNonSpecialChar(tok, '@')) {
                changeCtorState(&p, CtorState.Hostname, 1);
                continue;
            }
            p.token_index += 1;
            continue;
        }

        if (p.state == CtorState.Password) {
            if (isNonSpecialChar(tok, '@')) {
                changeCtorState(&p, CtorState.Hostname, 1);
                continue;
            }
            p.token_index += 1;
            continue;
        }

        if (p.state == CtorState.Hostname) {
            if (isNonSpecialChar(tok, '[')) {
                p.hostname_ipv6_depth += 1;
                p.token_index += 1;
                continue;
            }
            if (isNonSpecialChar(tok, ']') && p.hostname_ipv6_depth > 0) {
                p.hostname_ipv6_depth -= 1;
                p.token_index += 1;
                continue;
            }
            if (p.hostname_ipv6_depth == 0 && isNonSpecialChar(tok, ':')) {
                changeCtorState(&p, CtorState.Port, 1);
                continue;
            }
            if (isNonSpecialChar(tok, '/')) {
                changeCtorState(&p, CtorState.Pathname, 0);
                continue;
            }
            if (isSearchPrefix(p.tokens, p.token_index)) {
                changeCtorState(&p, CtorState.Search, 1);
                continue;
            }
            if (isNonSpecialChar(tok, '#')) {
                changeCtorState(&p, CtorState.Hash, 1);
                continue;
            }
            p.token_index += 1;
            continue;
        }

        if (p.state == CtorState.Port) {
            if (isNonSpecialChar(tok, '/')) {
                changeCtorState(&p, CtorState.Pathname, 0);
                continue;
            }
            if (isSearchPrefix(p.tokens, p.token_index)) {
                changeCtorState(&p, CtorState.Search, 1);
                continue;
            }
            if (isNonSpecialChar(tok, '#')) {
                changeCtorState(&p, CtorState.Hash, 1);
                continue;
            }
            p.token_index += 1;
            continue;
        }

        if (p.state == CtorState.Pathname) {
            if (isSearchPrefix(p.tokens, p.token_index)) {
                changeCtorState(&p, CtorState.Search, 1);
                continue;
            }
            if (isNonSpecialChar(tok, '#')) {
                changeCtorState(&p, CtorState.Hash, 1);
                continue;
            }
            p.token_index += 1;
            continue;
        }

        if (p.state == CtorState.Search) {
            if (isNonSpecialChar(tok, '#')) {
                changeCtorState(&p, CtorState.Hash, 1);
                continue;
            }
            p.token_index += 1;
            continue;
        }

        p.token_index += 1;
    }

    return p.init;
}
