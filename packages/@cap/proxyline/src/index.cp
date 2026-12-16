// Source: @openclaw/proxyline (MIT)
// @cap/proxyline — Pure-CP zero-trust LLM egress allowlist, edge secret placeholder injection,
// RFC 9110 HTTP CONNECT tunneling (BYO-Proxy Tier 4), and CapClaw User-Edge Relay wire protocol.

const std = @import("std");

pub err ProxyError {
    HostNotAllowed,
    InvalidUrl,
    InvalidFrame,
    TokenPlaceholderNotFound,
    ConnectFormatError,
    OutOfMemory,
}

// ============================================================================
// Host Validation & Zero-Trust Egress Allowlist
// ============================================================================

const MAX_ALLOWLIST_HOSTS: usize = 64;
const MAX_HOST_LEN: usize = 253;

fn asciiLower(c: u8): u8 {
    if (c >= 'A' && c <= 'Z') {
        return c + 32;
    }
    return c;
}

fn asciiEqlIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) {
        if (asciiLower(a[i]) != asciiLower(b[i])) {
            return false;
        }
        i += 1;
    }
    return true;
}

fn isAlphaNum(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
}

/// Strictly validates a DNS hostname or dotted IPv4 literal.
/// Rejects empty strings, control chars, whitespace, userinfo (`@`), ports (`:`),
/// paths (`/`), backslashes (`\`), leading/trailing/consecutive dots, and invalid labels.
fn isValidHostnameSyntax(host: []const u8): bool {
    if (host.len == 0 || host.len > MAX_HOST_LEN) {
        return false;
    }
    if (host[0] == '.' || host[host.len - 1] == '.') {
        return false;
    }

    let label_len: usize = 0;
    let i: usize = 0;
    while (i < host.len) {
        let c = host[i];
        if (c == '.') {
            if (label_len == 0 || label_len > 63) {
                return false;
            }
            if (host[i - 1] == '-') {
                return false;
            }
            label_len = 0;
        } else if (isAlphaNum(c)) {
            label_len += 1;
        } else if (c == '-') {
            if (label_len == 0) {
                return false;
            }
            label_len += 1;
        } else {
            // Rejects control chars, spaces, '@', ':', '/', '\', '?', '#', '[', ']', non-ASCII, etc.
            return false;
        }
        i += 1;
    }
    if (label_len == 0 || label_len > 63) {
        return false;
    }
    if (host[host.len - 1] == '-') {
        return false;
    }
    return true;
}

/// Returns true if `host` consists solely of digits and dots (IPv4 or decimal IP literal),
/// or hex/octal IPv4 shorthand (`0x...`) that must never participate in subdomain matching.
fn isNumericOrIpLiteral(host: []const u8): bool {
    if (host.len == 0) {
        return false;
    }
    let all_digits_or_dots = true;
    let i: usize = 0;
    while (i < host.len) {
        let c = host[i];
        if (!((c >= '0' && c <= '9') || c == '.')) {
            all_digits_or_dots = false;
            break;
        }
        i += 1;
    }
    if (all_digits_or_dots) {
        return true;
    }
    // Reject hex IP literal forms like 0x7f000001 from subdomain matching
    if (host.len >= 3 && host[0] == '0' && (host[1] == 'x' || host[1] == 'X')) {
        return true;
    }
    return false;
}

/// Zero-trust host allowlist for LLM egress enforcement.
/// Uses a fixed 64-entry inline table (zero heap allocation, zero leak risk).
pub struct AllowlistPolicy {
    entries: [64][]const u8 = undefined,
    count: usize = 0,
    allow_subdomains: bool = true,

    /// Create an allowlist pre-populated with official LLM API hosts and local loopback:
    /// `api.openai.com`, `api.anthropic.com`, `generativelanguage.googleapis.com`,
    /// `api.deepseek.com`, `openrouter.ai`, `localhost`, `127.0.0.1`.
    pub static fn init(): AllowlistPolicy {
        let p = AllowlistPolicy.initEmpty();
        let _1 = p.addHost("api.openai.com");
        let _2 = p.addHost("api.anthropic.com");
        let _3 = p.addHost("generativelanguage.googleapis.com");
        let _4 = p.addHost("api.deepseek.com");
        let _5 = p.addHost("openrouter.ai");
        let _6 = p.addHost("localhost");
        let _7 = p.addHost("127.0.0.1");
        return p;
    }

    /// Create an allowlist with only official cloud LLM API hosts (no `localhost` / `127.0.0.1`).
    pub static fn initStrictCloud(): AllowlistPolicy {
        let p = AllowlistPolicy.initEmpty();
        let _1 = p.addHost("api.openai.com");
        let _2 = p.addHost("api.anthropic.com");
        let _3 = p.addHost("generativelanguage.googleapis.com");
        let _4 = p.addHost("api.deepseek.com");
        let _5 = p.addHost("openrouter.ai");
        return p;
    }

    /// Create an empty allowlist policy (deny-all until hosts are added via `addHost`).
    pub static fn initEmpty(): AllowlistPolicy {
        let p = AllowlistPolicy {
            entries: undefined,
            count: 0,
            allow_subdomains: true,
        };
        let i: usize = 0;
        while (i < MAX_ALLOWLIST_HOSTS) {
            p.entries[i] = "";
            i += 1;
        }
        return p;
    }

    /// Add a validated host pattern to the allowlist.
    /// Returns `false` if the host syntax is invalid or the table is full.
    pub fn addHost(*_, host: []const u8): bool {
        if (!isValidHostnameSyntax(host)) {
            return false;
        }
        if (_.count >= MAX_ALLOWLIST_HOSTS) {
            return false;
        }
        // Deduplicate case-insensitively
        let i: usize = 0;
        while (i < _.count) {
            if (asciiEqlIgnoreCase(_.entries[i], host)) {
                return true;
            }
            i += 1;
        }
        _.entries[_.count] = host;
        _.count += 1;
        return true;
    }

    /// Check whether `host` is permitted by this allowlist policy.
    /// Case-insensitive exact match, or dot-bounded subdomain match for DNS entries.
    /// Rejects malformed hostnames, control characters, userinfo/port spoofing,
    /// suffix spoofing (`api.openai.com.evil.com`), and non-allowlisted IP/SSRF hosts.
    pub fn isHostAllowed(host: []const u8): bool {
        if (!isValidHostnameSyntax(host)) {
            return false;
        }
        let host_is_ip = isNumericOrIpLiteral(host);
        let i: usize = 0;
        while (i < _.count) {
            let entry = _.entries[i];
            if (asciiEqlIgnoreCase(host, entry)) {
                return true;
            }
            if (_.allow_subdomains && !host_is_ip && !isNumericOrIpLiteral(entry) && !asciiEqlIgnoreCase(entry, "localhost")) {
                if (host.len > entry.len + 1) {
                    let dot_pos = host.len - entry.len - 1;
                    if (host[dot_pos] == '.' && asciiEqlIgnoreCase(host[dot_pos + 1 .. host.len], entry)) {
                        return true;
                    }
                }
            }
            i += 1;
        }
        return false;
    }

    /// Enforce allowlist membership, returning `ProxyError.HostNotAllowed` if denied.
    pub fn enforceHost(host: []const u8): void! {
        if (!_.isHostAllowed(host)) {
            return ProxyError.HostNotAllowed;
        }
    }

    /// Extract the host from an `http://` or `https://` URL and verify it against the allowlist.
    /// Rejects userinfo (`@`), invalid schemes, control characters, and disallowed hosts.
    pub fn extractAndCheckUrl(url: []const u8): ([]const u8)! {
        let rest: []const u8 = "";
        if (url.len >= 8 && asciiEqlIgnoreCase(url[0..8], "https://")) {
            rest = url[8..url.len];
        } else if (url.len >= 7 && asciiEqlIgnoreCase(url[0..7], "http://")) {
            rest = url[7..url.len];
        } else {
            return ProxyError.InvalidUrl;
        }

        // Reject control characters anywhere in URL
        let k: usize = 0;
        while (k < url.len) {
            if (url[k] <= 0x20 || url[k] >= 0x7f) {
                return ProxyError.InvalidUrl;
            }
            k += 1;
        }

        // Authority ends at '/', '?', or '#'
        let auth_end: usize = rest.len;
        let i: usize = 0;
        while (i < rest.len) {
            let c = rest[i];
            if (c == '/' || c == '?' || c == '#') {
                auth_end = i;
                break;
            }
            if (c == '@' || c == '\\') {
                // Reject userinfo spoofing (e.g. https://api.openai.com@evil.com) and backslash confusion
                return ProxyError.InvalidUrl;
            }
            i += 1;
        }
        let authority = rest[0..auth_end];
        if (authority.len == 0) {
            return ProxyError.InvalidUrl;
        }

        // Split optional :port
        let host = authority;
        let colon_pos: usize? = null;
        let j: usize = 0;
        while (j < authority.len) {
            if (authority[j] == ':') {
                if (colon_pos != null) {
                    return ProxyError.InvalidUrl;
                }
                colon_pos = j;
            }
            j += 1;
        }
        if (cp := colon_pos) {
            host = authority[0..cp];
            let port_str = authority[cp + 1 .. authority.len];
            if (port_str.len == 0 || port_str.len > 5) {
                return ProxyError.InvalidUrl;
            }
            let port_val: u32 = 0;
            let p_idx: usize = 0;
            while (p_idx < port_str.len) {
                let pc = port_str[p_idx];
                if (pc < '0' || pc > '9') {
                    return ProxyError.InvalidUrl;
                }
                port_val = port_val * 10 + ((pc - '0') as u32);
                p_idx += 1;
            }
            if (port_val == 0 || port_val > 65535) {
                return ProxyError.InvalidUrl;
            }
        }

        if (!isValidHostnameSyntax(host)) {
            return ProxyError.InvalidUrl;
        }
        if (!_.isHostAllowed(host)) {
            return ProxyError.HostNotAllowed;
        }
        return host;
    }
}

// ============================================================================
// Edge Secret Placeholder Injection (Zero-Trust Credential Isolation)
// ============================================================================

fn containsHeaderBreak(s: []const u8): bool {
    let i: usize = 0;
    while (i < s.len) {
        let c = s[i];
        if (c == '\r' || c == '\n' || c == 0) {
            return true;
        }
        i += 1;
    }
    return false;
}

/// Replace all occurrences of `placeholder` (e.g. `{{LOCAL_OAUTH_TOKEN}}` or `{{LOCAL_API_KEY}}`)
/// inside `header_value` with `real_secret` on the user's edge device right before egress.
/// Returns `ProxyError.TokenPlaceholderNotFound` if `placeholder` is empty or absent,
/// and `ProxyError.ConnectFormatError` if `real_secret` contains CR/LF/NUL header-injection bytes.
/// Caller owns returned slice (`alloc.free(res)`).
pub fn injectLocalSecret(
    alloc: std.mem.Allocator,
    header_value: []const u8,
    placeholder: []const u8,
    real_secret: []const u8,
): ([]u8)! {
    if (placeholder.len == 0 || header_value.len < placeholder.len) {
        return ProxyError.TokenPlaceholderNotFound;
    }
    if (containsHeaderBreak(real_secret)) {
        return ProxyError.ConnectFormatError;
    }

    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);

    let replaced_count: usize = 0;
    let i: usize = 0;
    while (i < header_value.len) {
        if (i + placeholder.len <= header_value.len && std.mem.eql(u8, header_value[i .. i + placeholder.len], placeholder)) {
            out.appendSlice(alloc, real_secret) catch return ProxyError.OutOfMemory;
            i += placeholder.len;
            replaced_count += 1;
        } else {
            out.append(alloc, header_value[i]) catch return ProxyError.OutOfMemory;
            i += 1;
        }
    }

    if (replaced_count == 0) {
        return ProxyError.TokenPlaceholderNotFound;
    }
    return out.toOwnedSlice(alloc) catch return ProxyError.OutOfMemory;
}

// ============================================================================
// RFC 9110 HTTP CONNECT Tunneling (BYO-Proxy Tier 4)
// ============================================================================

fn appendU64(out: *std.ArrayList(u8), alloc: std.mem.Allocator, val: u64): void! {
    let buf: [24]u8 = undefined;
    let n: usize = 0;
    let v = val;
    if (v == 0) {
        out.append(alloc, '0') catch return ProxyError.OutOfMemory;
        return;
    }
    while (v > 0) {
        buf[n] = ('0' as u8) + ((v % 10) as u8);
        v = v / 10;
        n += 1;
    }
    let i: usize = n;
    while (i > 0) {
        i -= 1;
        out.append(alloc, buf[i]) catch return ProxyError.OutOfMemory;
    }
}

/// Build an RFC 9110 HTTP `CONNECT` tunnel request for BYO-Proxy Tier 4.
/// When `proxy_auth_b64` is non-empty, appends `Proxy-Authorization: Basic <proxy_auth_b64>`.
/// Rejects invalid hosts, port 0, and header-injection characters in `proxy_auth_b64`.
/// Caller owns returned slice (`alloc.free(req)`).
pub fn buildHttpConnectRequest(
    alloc: std.mem.Allocator,
    target_host: []const u8,
    target_port: u16,
    proxy_auth_b64: []const u8,
): ([]u8)! {
    if (!isValidHostnameSyntax(target_host) || target_port == 0) {
        return ProxyError.ConnectFormatError;
    }
    if (containsHeaderBreak(proxy_auth_b64)) {
        return ProxyError.ConnectFormatError;
    }
    let k: usize = 0;
    while (k < proxy_auth_b64.len) {
        if (proxy_auth_b64[k] <= 0x20 || proxy_auth_b64[k] >= 0x7f) {
            return ProxyError.ConnectFormatError;
        }
        k += 1;
    }

    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);

    out.appendSlice(alloc, "CONNECT ") catch return ProxyError.OutOfMemory;
    out.appendSlice(alloc, target_host) catch return ProxyError.OutOfMemory;
    out.append(alloc, ':') catch return ProxyError.OutOfMemory;
    appendU64(&out, alloc, target_port as u64)?;
    out.appendSlice(alloc, " HTTP/1.1\r\nHost: ") catch return ProxyError.OutOfMemory;
    out.appendSlice(alloc, target_host) catch return ProxyError.OutOfMemory;
    out.append(alloc, ':') catch return ProxyError.OutOfMemory;
    appendU64(&out, alloc, target_port as u64)?;
    out.appendSlice(alloc, "\r\nProxy-Connection: Keep-Alive\r\n") catch return ProxyError.OutOfMemory;

    if (proxy_auth_b64.len > 0) {
        out.appendSlice(alloc, "Proxy-Authorization: Basic ") catch return ProxyError.OutOfMemory;
        out.appendSlice(alloc, proxy_auth_b64) catch return ProxyError.OutOfMemory;
        out.appendSlice(alloc, "\r\n") catch return ProxyError.OutOfMemory;
    }

    out.appendSlice(alloc, "\r\n") catch return ProxyError.OutOfMemory;
    return out.toOwnedSlice(alloc) catch return ProxyError.OutOfMemory;
}

/// Parse the 3-digit HTTP status code from an HTTP CONNECT proxy response
/// (e.g. `HTTP/1.1 200 Connection Established\r\n\r\n` -> `200`,
/// `HTTP/1.1 407 Proxy Authentication Required\r\n...` -> `407`).
/// Returns `ProxyError.ConnectFormatError` on malformed status lines.
pub fn parseHttpConnectResponseStatus(resp: []const u8): u16! {
    // Minimum valid status line: "HTTP/1.1 200" (12 bytes) or "HTTP/2 200" (10 bytes)
    if (resp.len < 10) {
        return ProxyError.ConnectFormatError;
    }
    if (!std.mem.eql(u8, resp[0..5], "HTTP/")) {
        return ProxyError.ConnectFormatError;
    }

    let pos: usize = 5;
    if (pos >= resp.len || resp[pos] < '0' || resp[pos] > '9') {
        return ProxyError.ConnectFormatError;
    }
    pos += 1;
    if (pos < resp.len && resp[pos] == '.') {
        pos += 1;
        if (pos >= resp.len || resp[pos] < '0' || resp[pos] > '9') {
            return ProxyError.ConnectFormatError;
        }
        pos += 1;
    }
    if (pos >= resp.len || resp[pos] != ' ') {
        return ProxyError.ConnectFormatError;
    }
    pos += 1;

    if (pos + 3 > resp.len) {
        return ProxyError.ConnectFormatError;
    }
    let d0 = resp[pos];
    let d1 = resp[pos + 1];
    let d2 = resp[pos + 2];
    if (d0 < '1' || d0 > '5' || d1 < '0' || d1 > '9' || d2 < '0' || d2 > '9') {
        return ProxyError.ConnectFormatError;
    }
    pos += 3;
    if (pos < resp.len) {
        let next = resp[pos];
        if (next != ' ' && next != '\r' && next != '\n') {
            return ProxyError.ConnectFormatError;
        }
    }

    let code: u16 = ((d0 - '0') as u16) * 100 + ((d1 - '0') as u16) * 10 + ((d2 - '0') as u16);
    return code;
}

// ============================================================================
// CapClaw User-Edge Relay Wire Protocol (WebSocket JSON Frames)
// ============================================================================

pub enum RelayFrameKind {
    LlmFetch,
    SseChunk,
    FetchDone,
    FetchError,
    Heartbeat,
    RegisterEdge,
}

/// Convert a `RelayFrameKind` enum value to its canonical wire string.
pub fn relayFrameKindToStr(kind: RelayFrameKind): []const u8 {
    if (kind == RelayFrameKind.LlmFetch) {
        return "llm_fetch";
    } else if (kind == RelayFrameKind.SseChunk) {
        return "sse_chunk";
    } else if (kind == RelayFrameKind.FetchDone) {
        return "fetch_done";
    } else if (kind == RelayFrameKind.FetchError) {
        return "fetch_error";
    } else if (kind == RelayFrameKind.Heartbeat) {
        return "heartbeat";
    } else {
        return "register_edge";
    }
}

/// Parse a canonical wire string into `RelayFrameKind`.
pub fn parseRelayFrameKind(s: []const u8): RelayFrameKind! {
    if (std.mem.eql(u8, s, "llm_fetch")) {
        return RelayFrameKind.LlmFetch;
    } else if (std.mem.eql(u8, s, "sse_chunk")) {
        return RelayFrameKind.SseChunk;
    } else if (std.mem.eql(u8, s, "fetch_done")) {
        return RelayFrameKind.FetchDone;
    } else if (std.mem.eql(u8, s, "fetch_error")) {
        return RelayFrameKind.FetchError;
    } else if (std.mem.eql(u8, s, "heartbeat")) {
        return RelayFrameKind.Heartbeat;
    } else if (std.mem.eql(u8, s, "register_edge")) {
        return RelayFrameKind.RegisterEdge;
    }
    return ProxyError.InvalidFrame;
}

/// Compact WebSocket relay frame exchanged between Capdux/CapClaw servers
/// and user-edge `capclaw-relay` nodes (browser, desktop, or home router).
pub struct RelayFrame {
    kind: RelayFrameKind = RelayFrameKind.Heartbeat,
    request_id: []const u8 = "",
    tenant_id: []const u8 = "",
    url: []const u8 = "",
    method: []const u8 = "",
    payload: []const u8 = "",
    status_code: u16 = 0,
}

fn hexCharLower(nibble: u8): u8 {
    return if (nibble < 10) ('0' + nibble) else ('a' + (nibble - 10));
}

fn appendJsonEscapedString(out: *std.ArrayList(u8), alloc: std.mem.Allocator, s: []const u8): void! {
    out.append(alloc, '"') catch return ProxyError.OutOfMemory;
    let i: usize = 0;
    while (i < s.len) {
        let c = s[i];
        if (c == '"') {
            out.appendSlice(alloc, "\\\"") catch return ProxyError.OutOfMemory;
        } else if (c == '\\') {
            out.appendSlice(alloc, "\\\\") catch return ProxyError.OutOfMemory;
        } else if (c == 0x08) {
            out.appendSlice(alloc, "\\b") catch return ProxyError.OutOfMemory;
        } else if (c == 0x0c) {
            out.appendSlice(alloc, "\\f") catch return ProxyError.OutOfMemory;
        } else if (c == '\n') {
            out.appendSlice(alloc, "\\n") catch return ProxyError.OutOfMemory;
        } else if (c == '\r') {
            out.appendSlice(alloc, "\\r") catch return ProxyError.OutOfMemory;
        } else if (c == '\t') {
            out.appendSlice(alloc, "\\t") catch return ProxyError.OutOfMemory;
        } else if (c < 0x20) {
            let esc: [6]u8 = undefined;
            esc[0] = '\\';
            esc[1] = 'u';
            esc[2] = '0';
            esc[3] = '0';
            esc[4] = hexCharLower((c >> 4) & 0x0f);
            esc[5] = hexCharLower(c & 0x0f);
            out.appendSlice(alloc, esc[0..6]) catch return ProxyError.OutOfMemory;
        } else {
            out.append(alloc, c) catch return ProxyError.OutOfMemory;
        }
        i += 1;
    }
    out.append(alloc, '"') catch return ProxyError.OutOfMemory;
}

/// Encode a `RelayFrame` into a compact RFC 8259 JSON string for WebSocket transport.
/// Omits empty optional string fields and zero `status_code` for minimal wire overhead.
/// Caller owns returned slice (`alloc.free(buf)`).
pub fn encodeRelayFrameJson(alloc: std.mem.Allocator, frame: RelayFrame): ([]u8)! {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);

    out.appendSlice(alloc, "{\"kind\":\"") catch return ProxyError.OutOfMemory;
    out.appendSlice(alloc, relayFrameKindToStr(frame.kind)) catch return ProxyError.OutOfMemory;
    out.append(alloc, '"') catch return ProxyError.OutOfMemory;

    if (frame.request_id.len > 0) {
        out.appendSlice(alloc, ",\"request_id\":") catch return ProxyError.OutOfMemory;
        appendJsonEscapedString(&out, alloc, frame.request_id)?;
    }
    if (frame.tenant_id.len > 0) {
        out.appendSlice(alloc, ",\"tenant_id\":") catch return ProxyError.OutOfMemory;
        appendJsonEscapedString(&out, alloc, frame.tenant_id)?;
    }
    if (frame.url.len > 0) {
        out.appendSlice(alloc, ",\"url\":") catch return ProxyError.OutOfMemory;
        appendJsonEscapedString(&out, alloc, frame.url)?;
    }
    if (frame.method.len > 0) {
        out.appendSlice(alloc, ",\"method\":") catch return ProxyError.OutOfMemory;
        appendJsonEscapedString(&out, alloc, frame.method)?;
    }
    if (frame.payload.len > 0) {
        out.appendSlice(alloc, ",\"payload\":") catch return ProxyError.OutOfMemory;
        appendJsonEscapedString(&out, alloc, frame.payload)?;
    }
    if (frame.status_code > 0) {
        out.appendSlice(alloc, ",\"status_code\":") catch return ProxyError.OutOfMemory;
        appendU64(&out, alloc, frame.status_code as u64)?;
    }

    out.append(alloc, '}') catch return ProxyError.OutOfMemory;
    return out.toOwnedSlice(alloc) catch return ProxyError.OutOfMemory;
}

// ============================================================================
// Zero-Copy RelayFrame JSON Decoder
// ============================================================================

fn isJsonWs(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

fn isHexDigit(c: u8): bool {
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

struct JsonCursor {
    src: []const u8,
    pos: usize = 0,

    fn skipWs(*_) {
        while (_.pos < _.src.len && isJsonWs(_.src[_.pos])) {
            _.pos += 1;
        }
    }

    fn peek(): u8? {
        if (_.pos < _.src.len) {
            return _.src[_.pos];
        }
        return null;
    }

    fn parseStringSlice(*_): ([]const u8)! {
        _.skipWs();
        if (_.pos >= _.src.len || _.src[_.pos] != '"') {
            return ProxyError.InvalidFrame;
        }
        _.pos += 1;
        let start = _.pos;
        while (_.pos < _.src.len) {
            let c = _.src[_.pos];
            if (c == '"') {
                let slice = _.src[start.._.pos];
                _.pos += 1;
                return slice;
            }
            if (c == '\\') {
                _.pos += 1;
                if (_.pos >= _.src.len) {
                    return ProxyError.InvalidFrame;
                }
                let esc = _.src[_.pos];
                if (esc == 'u') {
                    if (_.pos + 4 >= _.src.len) {
                        return ProxyError.InvalidFrame;
                    }
                    let h: usize = 1;
                    while (h <= 4) {
                        if (!isHexDigit(_.src[_.pos + h])) {
                            return ProxyError.InvalidFrame;
                        }
                        h += 1;
                    }
                    _.pos += 5;
                } else if (esc == '"' || esc == '\\' || esc == '/' || esc == 'b' || esc == 'f' || esc == 'n' || esc == 'r' || esc == 't') {
                    _.pos += 1;
                } else {
                    return ProxyError.InvalidFrame;
                }
            } else if (c < 0x20) {
                return ProxyError.InvalidFrame;
            } else {
                _.pos += 1;
            }
        }
        return ProxyError.InvalidFrame;
    }

    fn parseU16(*_): u16! {
        _.skipWs();
        if (_.pos >= _.src.len) {
            return ProxyError.InvalidFrame;
        }
        let c0 = _.src[_.pos];
        if (c0 < '0' || c0 > '9') {
            return ProxyError.InvalidFrame;
        }
        let val: u32 = 0;
        let digits: usize = 0;
        while (_.pos < _.src.len) {
            let c = _.src[_.pos];
            if (c < '0' || c > '9') {
                break;
            }
            val = val * 10 + ((c - '0') as u32);
            if (val > 65535) {
                return ProxyError.InvalidFrame;
            }
            _.pos += 1;
            digits += 1;
        }
        if (digits == 0) {
            return ProxyError.InvalidFrame;
        }
        return val as u16;
    }

    fn skipValue(*_, depth: u8): void! {
        if (depth > 32) {
            return ProxyError.InvalidFrame;
        }
        _.skipWs();
        let ch = _.peek() orelse return ProxyError.InvalidFrame;
        if (ch == '"') {
            * = _.parseStringSlice()?;
            return;
        }
        if (ch == '{') {
            _.pos += 1;
            _.skipWs();
            if (_.pos < _.src.len && _.src[_.pos] == '}') {
                _.pos += 1;
                return;
            }
            while (true) {
                * = _.parseStringSlice()?;
                _.skipWs();
                if (_.pos >= _.src.len || _.src[_.pos] != ':') {
                    return ProxyError.InvalidFrame;
                }
                _.pos += 1;
                _.skipValue(depth + 1)?;
                _.skipWs();
                if (_.pos >= _.src.len) {
                    return ProxyError.InvalidFrame;
                }
                if (_.src[_.pos] == '}') {
                    _.pos += 1;
                    return;
                }
                if (_.src[_.pos] != ',') {
                    return ProxyError.InvalidFrame;
                }
                _.pos += 1;
            }
        }
        if (ch == '[') {
            _.pos += 1;
            _.skipWs();
            if (_.pos < _.src.len && _.src[_.pos] == ']') {
                _.pos += 1;
                return;
            }
            while (true) {
                _.skipValue(depth + 1)?;
                _.skipWs();
                if (_.pos >= _.src.len) {
                    return ProxyError.InvalidFrame;
                }
                if (_.src[_.pos] == ']') {
                    _.pos += 1;
                    return;
                }
                if (_.src[_.pos] != ',') {
                    return ProxyError.InvalidFrame;
                }
                _.pos += 1;
            }
        }
        if (ch == 't') {
            if (_.pos + 4 <= _.src.len && std.mem.eql(u8, _.src[_.pos .. _.pos + 4], "true")) {
                _.pos += 4;
                return;
            }
            return ProxyError.InvalidFrame;
        }
        if (ch == 'f') {
            if (_.pos + 5 <= _.src.len && std.mem.eql(u8, _.src[_.pos .. _.pos + 5], "false")) {
                _.pos += 5;
                return;
            }
            return ProxyError.InvalidFrame;
        }
        if (ch == 'n') {
            if (_.pos + 4 <= _.src.len && std.mem.eql(u8, _.src[_.pos .. _.pos + 4], "null")) {
                _.pos += 4;
                return;
            }
            return ProxyError.InvalidFrame;
        }
        if (ch == '-' || (ch >= '0' && ch <= '9')) {
            if (ch == '-') {
                _.pos += 1;
            }
            let d_start = _.pos;
            while (_.pos < _.src.len && _.src[_.pos] >= '0' && _.src[_.pos] <= '9') {
                _.pos += 1;
            }
            if (_.pos == d_start) {
                return ProxyError.InvalidFrame;
            }
            if (_.pos < _.src.len && _.src[_.pos] == '.') {
                _.pos += 1;
                let f_start = _.pos;
                while (_.pos < _.src.len && _.src[_.pos] >= '0' && _.src[_.pos] <= '9') {
                    _.pos += 1;
                }
                if (_.pos == f_start) {
                    return ProxyError.InvalidFrame;
                }
            }
            if (_.pos < _.src.len && (_.src[_.pos] == 'e' || _.src[_.pos] == 'E')) {
                _.pos += 1;
                if (_.pos < _.src.len && (_.src[_.pos] == '+' || _.src[_.pos] == '-')) {
                    _.pos += 1;
                }
                let e_start = _.pos;
                while (_.pos < _.src.len && _.src[_.pos] >= '0' && _.src[_.pos] <= '9') {
                    _.pos += 1;
                }
                if (_.pos == e_start) {
                    return ProxyError.InvalidFrame;
                }
            }
            return;
        }
        return ProxyError.InvalidFrame;
    }
}

/// Zero-copy decoder for `RelayFrame` JSON wire messages.
/// Returned string slices borrow directly from `json`.
/// Requires a valid JSON object containing a recognized `"kind"` field and no trailing data.
pub fn decodeRelayFrameJson(json: []const u8): RelayFrame! {
    let cur = JsonCursor { src: json, pos: 0 };
    cur.skipWs();
    if (cur.pos >= cur.src.len || cur.src[cur.pos] != '{') {
        return ProxyError.InvalidFrame;
    }
    cur.pos += 1;
    cur.skipWs();

    let frame = RelayFrame {};
    let has_kind = false;

    if (cur.pos < cur.src.len && cur.src[cur.pos] == '}') {
        return ProxyError.InvalidFrame;
    }

    while (true) {
        let key = cur.parseStringSlice()?;
        cur.skipWs();
        if (cur.pos >= cur.src.len || cur.src[cur.pos] != ':') {
            return ProxyError.InvalidFrame;
        }
        cur.pos += 1;

        if (std.mem.eql(u8, key, "kind")) {
            let kind_str = cur.parseStringSlice()?;
            frame.kind = parseRelayFrameKind(kind_str)?;
            has_kind = true;
        } else if (std.mem.eql(u8, key, "request_id")) {
            frame.request_id = cur.parseStringSlice()?;
        } else if (std.mem.eql(u8, key, "tenant_id")) {
            frame.tenant_id = cur.parseStringSlice()?;
        } else if (std.mem.eql(u8, key, "url")) {
            frame.url = cur.parseStringSlice()?;
        } else if (std.mem.eql(u8, key, "method")) {
            frame.method = cur.parseStringSlice()?;
        } else if (std.mem.eql(u8, key, "payload")) {
            frame.payload = cur.parseStringSlice()?;
        } else if (std.mem.eql(u8, key, "status_code")) {
            frame.status_code = cur.parseU16()?;
        } else {
            cur.skipValue(0)?;
        }

        cur.skipWs();
        if (cur.pos >= cur.src.len) {
            return ProxyError.InvalidFrame;
        }
        if (cur.src[cur.pos] == '}') {
            cur.pos += 1;
            break;
        }
        if (cur.src[cur.pos] != ',') {
            return ProxyError.InvalidFrame;
        }
        cur.pos += 1;
    }

    cur.skipWs();
    if (cur.pos != cur.src.len) {
        return ProxyError.InvalidFrame;
    }
    if (!has_kind) {
        return ProxyError.InvalidFrame;
    }
    return frame;
}
