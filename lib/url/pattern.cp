// Source: Clean-room pure-CP implementation of WHATWG URLPattern Standard (https://urlpattern.spec.whatwg.org/)
// lib/url/pattern.cp — Main URLPattern API and exports (cap:url/pattern, re-exported by cap:url).

import {
    upEq,
} from "./_pattern/types.cp";

import {
    defaultPortForProtocol,
    isSpecialProtocol,
    stripTrailingColon,
    stripLeadingQuestion,
    stripLeadingHash,
    escapePatternString,
    isAbsolutePathname,
    isIPv6HostnamePattern,
    canonicalizeProtocol,
    canonicalizeUsername,
    canonicalizePassword,
    canonicalizeHostname,
    canonicalizePort,
    canonicalizePathname,
    canonicalizeOpaquePathname,
    canonicalizeSearch,
    canonicalizeHash,
    resolveRelativePatternPath,
    resolveRelativeUrlPath,
} from "./_pattern/canonicalize.cp";

import {
    EncodingKind,
    PartKind,
    PartModifier,
    CompiledComponent,
    compileComponentWithEncoding,
    protocolMatchesSpecialScheme,
    execComponent,
} from "./_pattern/matcher.cp";

export {
    MAX_GROUPS,
    URLPatternInit,
    URLPatternOptions,
    URLPatternGroup,
    URLPatternComponentResult,
    URLPatternResult,
    ParsedUrlComponents,
} from "./_pattern/types.cp";

export {
    parseAbsoluteUrl,
    parseUrlComponents,
    parseConstructorString,
} from "./_pattern/url_parser.cp";

/// WHATWG `URLPattern` — matches URLs or `URLPatternInit` dictionaries against per-component patterns
/// supporting named groups (`:id`), wildcards (`*`), optional (`?`), repeat (`+`, `*`), explicit groups (`{...}`),
/// and regular expression groups (`(\d+)`, `:id(\d+)`).
pub struct URLPattern {
    pub protocol: string,
    pub username: string,
    pub password: string,
    pub hostname: string,
    pub port: string,
    pub pathname: string,
    pub search: string,
    pub hash: string,
    pub ignore_case: bool,

    c_protocol: CompiledComponent,
    c_username: CompiledComponent,
    c_password: CompiledComponent,
    c_hostname: CompiledComponent,
    c_port: CompiledComponent,
    c_pathname: CompiledComponent,
    c_search: CompiledComponent,
    c_hash: CompiledComponent,

    /// Construct a `URLPattern` from a `URLPatternInit` dictionary and `URLPatternOptions`.
    pub static fn fromInitOpts(init: URLPatternInit, opts: URLPatternOptions): URLPattern? {
        let has_base = false;
        let base = ParsedUrlComponents{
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
        if (init.baseURL != null) {
            base = parseAbsoluteUrl(init.baseURL.?);
            if (!base.ok) return null;
            has_base = true;
        }

        const has_proto = init.protocol != null;
        const has_host = init.hostname != null;
        const has_port = init.port != null;
        const has_path = init.pathname != null;
        const has_search = init.search != null;

        const proto_raw = if (init.protocol != null)
            stripTrailingColon(init.protocol.?)
        else if (has_base)
            escapePatternString(base.protocol)
        else
            "*";
        const c_proto = compileComponentWithEncoding(proto_raw, 0, false, EncodingKind.Protocol);
        if (!c_proto.ok) return null;

        const proto_is_special = protocolMatchesSpecialScheme(c_proto);

        const user_raw = if (init.username != null) init.username.? else "*";
        const pass_raw = if (init.password != null) init.password.? else "*";

        const host_raw = if (init.hostname != null)
            init.hostname.?
        else if (has_base && !has_proto)
            escapePatternString(base.hostname)
        else
            "*";

        let port_raw = if (init.port != null)
            init.port.?
        else if (has_base && !has_proto && !has_host)
            escapePatternString(base.port)
        else
            "*";

        // WHATWG URLPattern §2.2: strip default port only when protocol is a single fixed special scheme
        // and port_raw exactly equals that scheme's default port (before encoding callback).
        if (c_proto.part_count == 1 &&
            c_proto.parts[0].kind == PartKind.FixedText &&
            c_proto.parts[0].modifier == PartModifier.None) {
            const def_port = defaultPortForProtocol(c_proto.parts[0].value);
            if (def_port.len > 0 && upEq(port_raw, def_port)) {
                port_raw = "";
            }
        }

        let path_raw: string = "*";
        if (init.pathname != null) {
            const rp = init.pathname.?;
            if (has_base && !has_proto && !has_host && !has_port && !base.has_opaque_path && !isAbsolutePathname(rp)) {
                path_raw = resolveRelativePatternPath(base.pathname, rp);
            } else {
                path_raw = rp;
            }
        } else if (has_base && !has_proto && !has_host && !has_port) {
            path_raw = escapePatternString(base.pathname);
        }

        const search_raw = if (init.search != null)
            stripLeadingQuestion(init.search.?)
        else if (has_base && !has_proto && !has_host && !has_port && !has_path)
            escapePatternString(base.search)
        else
            "*";

        const hash_raw = if (init.hash != null)
            stripLeadingHash(init.hash.?)
        else if (has_base && !has_proto && !has_host && !has_port && !has_path && !has_search)
            escapePatternString(base.hash)
        else
            "*";

        // Per WHATWG URLPattern §2.2 & moli: ignoreCase applies ONLY to pathname, search, and hash.
        const c_user = compileComponentWithEncoding(user_raw, 0, false, EncodingKind.Username);
        if (!c_user.ok) return null;
        const c_pass = compileComponentWithEncoding(pass_raw, 0, false, EncodingKind.Password);
        if (!c_pass.ok) return null;
        const host_enc = if (isIPv6HostnamePattern(host_raw)) EncodingKind.IPv6Hostname else EncodingKind.Hostname;
        const c_host = compileComponentWithEncoding(host_raw, '.', false, host_enc);
        if (!c_host.ok) return null;
        const c_port = compileComponentWithEncoding(port_raw, 0, false, EncodingKind.Port);
        if (!c_port.ok) return null;

        const path_delim: u8 = if (proto_is_special) '/' else 0;
        const path_enc = if (proto_is_special) EncodingKind.Pathname else EncodingKind.OpaquePathname;
        const c_path = compileComponentWithEncoding(path_raw, path_delim, opts.ignoreCase, path_enc);
        if (!c_path.ok) return null;

        const c_search = compileComponentWithEncoding(search_raw, 0, opts.ignoreCase, EncodingKind.Search);
        if (!c_search.ok) return null;
        const c_hash = compileComponentWithEncoding(hash_raw, 0, opts.ignoreCase, EncodingKind.Hash);
        if (!c_hash.ok) return null;

        return URLPattern{
            protocol: c_proto.pattern_string,
            username: c_user.pattern_string,
            password: c_pass.pattern_string,
            hostname: c_host.pattern_string,
            port: c_port.pattern_string,
            pathname: c_path.pattern_string,
            search: c_search.pattern_string,
            hash: c_hash.pattern_string,
            ignore_case: opts.ignoreCase,
            c_protocol: c_proto,
            c_username: c_user,
            c_password: c_pass,
            c_hostname: c_host,
            c_port: c_port,
            c_pathname: c_path,
            c_search: c_search,
            c_hash: c_hash,
        };
    }

    /// Construct a `URLPattern` from a `URLPatternInit` dictionary with default options.
    pub static fn fromInit(init: URLPatternInit): URLPattern? {
        return URLPattern.fromInitOpts(init, URLPatternOptions{});
    }

    /// Construct a `URLPattern` from a pattern string, optional `base_url`, and `URLPatternOptions`.
    pub static fn fromStringOpts(pattern: string, base_url: string?, opts: URLPatternOptions): URLPattern? {
        const init = parseConstructorString(pattern, base_url) ?? return null;
        return URLPattern.fromInitOpts(init, opts);
    }

    /// Construct a `URLPattern` from a pattern string and optional `base_url`.
    pub static fn fromString(pattern: string, base_url: string? = null): URLPattern? {
        return URLPattern.fromStringOpts(pattern, base_url, URLPatternOptions{});
    }

    /// Returns true if any component pattern contains an explicit regular expression group.
    pub fn hasRegExpGroups(): bool {
        return _.c_protocol.has_regexp_groups ||
            _.c_username.has_regexp_groups ||
            _.c_password.has_regexp_groups ||
            _.c_hostname.has_regexp_groups ||
            _.c_port.has_regexp_groups ||
            _.c_pathname.has_regexp_groups ||
            _.c_search.has_regexp_groups ||
            _.c_hash.has_regexp_groups;
    }

    fn execComponents(u: ParsedUrlComponents): URLPatternResult? {
        if (!u.ok) return null;
        const r_proto = execComponent(_.c_protocol, u.protocol) ?? return null;
        const r_user = execComponent(_.c_username, u.username) ?? return null;
        const r_pass = execComponent(_.c_password, u.password) ?? return null;
        const r_host = execComponent(_.c_hostname, u.hostname) ?? return null;
        const r_port = execComponent(_.c_port, u.port) ?? return null;
        const r_path = execComponent(_.c_pathname, u.pathname) ?? return null;
        const r_search = execComponent(_.c_search, u.search) ?? return null;
        const r_hash = execComponent(_.c_hash, u.hash) ?? return null;

        return URLPatternResult{
            protocol: r_proto,
            username: r_user,
            password: r_pass,
            hostname: r_host,
            port: r_port,
            pathname: r_path,
            search: r_search,
            hash: r_hash,
        };
    }

    /// Match a URL string (with optional `base_url`) using a caller-owned `path_buf` for relative path resolution.
    pub fn execInto(input: string, base_url: string?, path_buf: []u8): URLPatternResult? {
        const parsed = parseUrlComponents(input, base_url, path_buf);
        return _.execComponents(parsed);
    }

    /// Match a URL string (with optional `base_url`) against this pattern and return per-component match results.
    /// Returns `null` if the URL cannot be parsed or does not match.
    pub fn exec(input: string, base_url: string? = null): URLPatternResult? {
        let path_buf: [1024]u8 = [0; 1024];
        const parsed = parseUrlComponents(input, base_url, path_buf[0..]);
        return _.execComponents(parsed);
    }

    /// Returns `true` if the URL string (with optional `base_url`) matches this pattern.
    /// Note: Because `test` is a reserved keyword in Zig, CP callers should prefer `testUrl` / `matches`.
    pub fn test(input: string, base_url: string? = null): bool {
        return _.exec(input, base_url) != null;
    }

    /// CP-safe alias for WHATWG `URLPattern.prototype.test(input, baseURL)`.
    pub fn testUrl(input: string, base_url: string? = null): bool {
        return _.exec(input, base_url) != null;
    }

    /// Ergonomic alias for `testUrl(input, base_url)`.
    pub fn matches(input: string, base_url: string? = null): bool {
        return _.exec(input, base_url) != null;
    }

    /// Match a `URLPatternInit` dictionary against this pattern and return per-component match results.
    pub fn execInit(init: URLPatternInit): URLPatternResult? {
        let has_base = false;
        let base = ParsedUrlComponents{
            protocol: "",
            username: "",
            password: "",
            hostname: "",
            port: "",
            pathname: "",
            search: "",
            hash: "",
            ok: true,
            has_opaque_path: false,
        };
        if (init.baseURL != null) {
            base = parseAbsoluteUrl(init.baseURL.?);
            if (!base.ok) return null;
            has_base = true;
        }

        const has_proto = init.protocol != null;
        const has_user = init.username != null;
        const has_pass = init.password != null;
        const has_host = init.hostname != null;
        const has_port = init.port != null;
        const has_path = init.pathname != null;
        const has_search = init.search != null;
        const has_hash = init.hash != null;

        const proto = if (has_proto)
            (canonicalizeProtocol(stripTrailingColon(init.protocol.?)) ?? return null)
        else
            base.protocol;

        const user = if (has_user)
            canonicalizeUsername(init.username.?)
        else if (!has_proto)
            base.username
        else
            "";

        const pass = if (has_pass)
            canonicalizePassword(init.password.?)
        else if (!has_proto)
            base.password
        else
            "";

        const host = if (has_host)
            (canonicalizeHostname(init.hostname.?) ?? return null)
        else if (!has_proto)
            base.hostname
        else
            "";

        const port = if (has_port)
            (canonicalizePort(init.port.?, proto) ?? return null)
        else if (!has_proto && !has_host)
            base.port
        else
            "";

        const is_special = proto.len == 0 || isSpecialProtocol(proto);
        let path: string = "";
        if (has_path) {
            const rp = init.pathname.?;
            if (is_special) {
                if (has_base && !has_proto && !has_host && !has_port && !base.has_opaque_path && (rp.len == 0 || rp[0] != '/')) {
                    const resolved = resolveRelativeUrlPath(base.pathname, rp);
                    path = canonicalizePathname(resolved);
                } else {
                    path = canonicalizePathname(rp);
                }
            } else {
                path = canonicalizeOpaquePathname(rp);
            }
        } else if (!has_proto && !has_host && !has_port) {
            path = base.pathname;
        }

        const search = if (has_search)
            canonicalizeSearch(stripLeadingQuestion(init.search.?))
        else if (!has_proto && !has_host && !has_port && !has_path)
            base.search
        else
            "";

        const hash = if (has_hash)
            canonicalizeHash(stripLeadingHash(init.hash.?))
        else if (!has_proto && !has_host && !has_port && !has_path && !has_search)
            base.hash
        else
            "";

        return _.execComponents(ParsedUrlComponents{
            protocol: proto,
            username: user,
            password: pass,
            hostname: host,
            port: port,
            pathname: path,
            search: search,
            hash: hash,
            ok: true,
            has_opaque_path: !is_special,
        });
    }

    /// Returns `true` if the `URLPatternInit` dictionary matches this pattern.
    pub fn testInit(init: URLPatternInit): bool {
        return _.execInit(init) != null;
    }
}
