// Source: Clean-room pure-CP implementation of WHATWG URLPattern Standard (https://urlpattern.spec.whatwg.org/)
// lib/url/pattern.cp — Main URLPattern API and exports (cap:url/pattern, re-exported by cap:url).

import {
    upEq,
} from "./_pattern/types.cp";

import {
    defaultPortForProtocol,
    stripTrailingColon,
    stripLeadingQuestion,
    stripLeadingHash,
    escapePatternString,
    canonicalizeProtocol,
    canonicalizePort,
    canonicalizeHostname,
    resolveRelativePatternPath,
} from "./_pattern/url_parser.cp";

import {
    CompiledComponent,
    compileComponent,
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
        const proto_pat = canonicalizeProtocol(proto_raw) ?? return null;

        const user_pat = if (init.username != null) init.username.? else "*";
        const pass_pat = if (init.password != null) init.password.? else "*";

        const host_raw = if (init.hostname != null)
            init.hostname.?
        else if (has_base && !has_proto)
            escapePatternString(base.hostname)
        else
            "*";
        const host_pat = canonicalizeHostname(host_raw) ?? return null;

        const port_raw = if (init.port != null)
            init.port.?
        else if (has_base && !has_proto && !has_host)
            escapePatternString(base.port)
        else
            "*";
        const port_pat = canonicalizePort(port_raw, proto_pat) ?? return null;

        let path_pat: string = "*";
        if (init.pathname != null) {
            const rp = init.pathname.?;
            if (has_base && !has_proto && !has_host && !has_port && rp.len > 0 && rp[0] != '/') {
                path_pat = resolveRelativePatternPath(base.pathname, rp);
            } else {
                path_pat = rp;
            }
        } else if (has_base && !has_proto && !has_host && !has_port) {
            path_pat = escapePatternString(base.pathname);
        }

        const search_pat = if (init.search != null)
            stripLeadingQuestion(init.search.?)
        else if (has_base && !has_proto && !has_host && !has_port && !has_path)
            escapePatternString(base.search)
        else
            "*";

        const hash_pat = if (init.hash != null)
            stripLeadingHash(init.hash.?)
        else if (has_base && !has_proto && !has_host && !has_port && !has_path && !has_search)
            escapePatternString(base.hash)
        else
            "*";

        const c_proto = compileComponent(proto_pat, 0, true);
        if (!c_proto.ok) return null;
        const c_user = compileComponent(user_pat, 0, opts.ignoreCase);
        if (!c_user.ok) return null;
        const c_pass = compileComponent(pass_pat, 0, opts.ignoreCase);
        if (!c_pass.ok) return null;
        const c_host = compileComponent(host_pat, '.', true);
        if (!c_host.ok) return null;
        const c_port = compileComponent(port_pat, 0, opts.ignoreCase);
        if (!c_port.ok) return null;
        const c_path = compileComponent(path_pat, '/', opts.ignoreCase);
        if (!c_path.ok) return null;
        const c_search = compileComponent(search_pat, 0, opts.ignoreCase);
        if (!c_search.ok) return null;
        const c_hash = compileComponent(hash_pat, 0, opts.ignoreCase);
        if (!c_hash.ok) return null;

        return URLPattern{
            protocol: proto_pat,
            username: user_pat,
            password: pass_pat,
            hostname: host_pat,
            port: port_pat,
            pathname: path_pat,
            search: search_pat,
            hash: hash_pat,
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
        };
        if (init.baseURL != null) {
            base = parseAbsoluteUrl(init.baseURL.?);
            if (!base.ok) return null;
        }

        const has_proto = init.protocol != null;
        const has_user = init.username != null;
        const has_pass = init.password != null;
        const has_host = init.hostname != null;
        const has_port = init.port != null;
        const has_path = init.pathname != null;
        const has_search = init.search != null;
        const has_hash = init.hash != null;

        const proto = if (has_proto) stripTrailingColon(init.protocol.?) else base.protocol;
        const user = if (has_user) init.username.? else if (!has_proto) base.username else "";
        const pass = if (has_pass) init.password.? else if (!has_proto) base.password else "";
        const host = if (has_host) init.hostname.? else if (!has_proto) base.hostname else "";
        let port = if (has_port) init.port.? else if (!has_proto && !has_host) base.port else "";
        const def_port = defaultPortForProtocol(proto);
        if (def_port.len > 0 && upEq(port, def_port)) {
            port = "";
        }
        const path = if (has_path) init.pathname.? else if (!has_proto && !has_host && !has_port) base.pathname else "";
        const search = if (has_search) stripLeadingQuestion(init.search.?) else if (!has_proto && !has_host && !has_port && !has_path) base.search else "";
        const hash = if (has_hash) stripLeadingHash(init.hash.?) else if (!has_proto && !has_host && !has_port && !has_path && !has_search) base.hash else "";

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
        });
    }

    /// Returns `true` if the `URLPatternInit` dictionary matches this pattern.
    pub fn testInit(init: URLPatternInit): bool {
        return _.execInit(init) != null;
    }
}
