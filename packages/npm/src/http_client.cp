// Registry HTTP request builder, retry/backoff scheduler, proxy/NO_PROXY matcher, and Accept header negotiation.
// Ported from npm@12.2.3 (npm-registry-fetch, make-fetch-happen, @npmcli/agent).
const std = @import("std");
import {
    TinyStr,
    SmallStr,
    MedStr,
    LongStr,
    HugeStr,
    NPM_VERSION,
    trimAscii,
    eqlIgnoreCase,
    startsWithIgnoreCase,
    isAsciiDigit,
} from "./types.cp";
import { RegistryAuth, buildAuthHeader } from "./registry.cp";

pub const ACCEPT_CORGI_DOC: []const u8 = "application/vnd.npm.install-v1+json; q=1.0, application/json; q=0.8, */*";
pub const ACCEPT_FULL_DOC: []const u8 = "application/json";

pub struct RetryConfig {
    pub retries: u32 = 2,
    pub factor: u32 = 10,
    pub min_timeout_ms: u64 = 10000,
    pub max_timeout_ms: u64 = 60000,
}

/// Returns whether an HTTP status code is retryable by npm's registry client (408, 420, 429, 5xx).
pub fn isRetryableHttpStatus(status: u16): bool {
    return status == 408 or status == 420 or status == 429 or (status >= 500 and status <= 599);
}

/// Computes exponential backoff delay in milliseconds for retry attempt `attempt` (0-indexed).
pub fn computeRetryDelayMs(cfg: RetryConfig, attempt: u32): u64 {
    if (attempt >= cfg.retries) return 0;
    let delay = cfg.min_timeout_ms;
    let i: u32 = 0;
    while (i < attempt) {
        delay = delay * @as(u64, cfg.factor);
        if (delay >= cfg.max_timeout_ms) return cfg.max_timeout_ms;
        i += 1;
    }
    return if (delay > cfg.max_timeout_ms) cfg.max_timeout_ms else delay;
}

/// Parses an HTTP `Retry-After` numeric seconds header into milliseconds.
pub fn parseRetryAfterMs(header_val: []const u8): u64? {
    const s = trimAscii(header_val);
    if (s.len == 0) return null;
    let secs: u64 = 0;
    let i: usize = 0;
    while (i < s.len) {
        if (!isAsciiDigit(s[i])) return null;
        secs = secs * 10 + @as(u64, s[i] - '0');
        i += 1;
    }
    return secs * 1000;
}

// ============================================================================
// URL Host Extraction & NO_PROXY Matcher
// ============================================================================

/// Extracts the hostname (without scheme, userinfo, port, or path) from an HTTP/HTTPS URL.
pub fn extractUrlHost(url: []const u8): []const u8 {
    let s = trimAscii(url);
    if (sep := std.mem.indexOf(u8, s, "://")) {
        s = s[sep + 3 ..];
    }
    if (slash := std.mem.indexOfScalar(u8, s, '/')) {
        s = s[0..slash];
    }
    if (at := std.mem.lastIndexOfScalar(u8, s, '@')) {
        s = s[at + 1 ..];
    }
    if (colon := std.mem.indexOfScalar(u8, s, ':')) {
        s = s[0..colon];
    }
    return s;
}

/// Checks whether a target URL should bypass the configured proxy according to `NO_PROXY` rules.
pub fn shouldBypassProxy(target_url: []const u8, no_proxy: []const u8): bool {
    const np = trimAscii(no_proxy);
    if (np.len == 0) return false;
    if (std.mem.eql(u8, np, "*")) return true;
    const host = extractUrlHost(target_url);
    if (host.len == 0) return false;

    let start: usize = 0;
    while (start <= np.len) {
        let end = start;
        while (end < np.len and np[end] != ',') end += 1;
        let rule = trimAscii(np[start..end]);
        if (rule.len > 0) {
            if (std.mem.eql(u8, rule, "*")) return true;
            if (rule[0] == '.') rule = rule[1..];
            if (eqlIgnoreCase(host, rule)) return true;
            if (host.len > rule.len and eqlIgnoreCase(host[host.len - rule.len ..], rule) and host[host.len - rule.len - 1] == '.') {
                return true;
            }
        }
        if (end == np.len) break;
        start = end + 1;
    }
    return false;
}

/// Resolves the effective proxy URL for a target registry URL, honoring `https_proxy`, `http_proxy`, and `no_proxy`.
pub fn resolveProxyForUrl(
    target_url: []const u8,
    http_proxy: []const u8,
    https_proxy: []const u8,
    no_proxy: []const u8,
): ([]const u8)? {
    if (shouldBypassProxy(target_url, no_proxy)) return null;
    if (startsWithIgnoreCase(target_url, "https://")) {
        if (https_proxy.len > 0) return https_proxy;
        if (http_proxy.len > 0) return http_proxy;
        return null;
    }
    if (http_proxy.len > 0) return http_proxy;
    return null;
}

// ============================================================================
// Registry HTTP Request Headers Builder
// ============================================================================

pub struct HttpHeader {
    pub name: SmallStr = SmallStr{},
    pub value: LongStr = LongStr{},
}

pub struct RegistryRequest {
    pub method: TinyStr = TinyStr.from("GET"),
    pub url: LongStr = LongStr{},
    pub headers: [12]HttpHeader = std.mem.zeroes([12]HttpHeader),
    pub header_count: usize = 0,

    pub fn addHeader(*_, name: []const u8, val: []const u8): bool {
        if (_.header_count >= 12) return false;
        let h = HttpHeader{};
        h.name.set(name);
        h.value.set(val);
        _.headers[_.header_count] = h;
        _.header_count += 1;
        return true;
    }

    pub fn getHeader(name: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.header_count) {
            if (eqlIgnoreCase(_.headers[i].name.slice(), name)) return _.headers[i].value.slice();
            i += 1;
        }
        return null;
    }
}

/// Builds a standard npm registry HTTP request with User-Agent, Accept (corgi/full), npm-command, Authorization, and npm-otp.
pub fn buildRegistryRequest(
    method: []const u8,
    url: []const u8,
    command_name: []const u8,
    corgi_mode: bool,
    auth: RegistryAuth,
    etag: []const u8,
): RegistryRequest {
    let req = RegistryRequest{};
    req.method.set(method);
    req.url.set(url);

    let ua = LongStr.from("npm/");
    ua.append(NPM_VERSION);
    ua.append(" node/v22.12.0 linux x64");
    * = req.addHeader("user-agent", ua.slice());
    * = req.addHeader("accept", if (corgi_mode) ACCEPT_CORGI_DOC else ACCEPT_FULL_DOC);
    if (command_name.len > 0) {
        * = req.addHeader("npm-command", command_name);
    }
    let auth_hdr = LongStr{};
    if (buildAuthHeader(auth, &auth_hdr)) {
        * = req.addHeader("authorization", auth_hdr.slice());
    }
    if (!auth.otp.isEmpty()) {
        * = req.addHeader("npm-otp", auth.otp.slice());
    }
    if (etag.len > 0) {
        * = req.addHeader("if-none-match", etag);
    }
    return req;
}
