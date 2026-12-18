// Smart HTTP/HTTPS Git transport, options, authentication headers, content-type validation,
// curl/reqwest backend abstractions, and in-memory HTTP transport testing backend.
// Ported from `crates.io/gix-transport@0.63.0`
// (`src/client/blocking_io/http/mod.rs`, `src/client/blocking_io/http/traits.rs`,
//  `src/client/blocking_io/http/curl/mod.rs`, `src/client/blocking_io/http/reqwest/mod.rs`).

const std = @import("std");
import { encodeAlloc, Base64Variant } from "cap:base64";
import { Url } from "gix-url";
import { Credentials } from "gix-sec";
import {
    PacketLineError,
    PacketLineRef,
    SliceReader,
    StreamingPeekableIter,
} from "gix-packetline";
import {
    Protocol,
    Service,
    WriteMode,
    MessageKind,
    ExtraParam,
    ErrorClass,
    IoErrorKind,
    TransportError,
    AuthenticationRequired,
} from "./types.cp";
import { Capabilities, detectHandshakeFromIter } from "./capabilities.cp";
import {
    V1_STOP_DELIMITERS,
    ExtendedPacketReader,
    SetServiceResponse,
    TransportUnitResult,
} from "./bufread_ext.cp";
import {
    RedirectAction,
    canReuseCredentials,
    appendUrl,
    findHeaderValue,
    parseWwwAuthenticateHeaders,
} from "./http_redirect.cp";

/// Default `User-Agent` HTTP header emitted by `gix-transport@0.63.0`.
pub const DEFAULT_USER_AGENT_HEADER: []const u8 = "User-Agent: git/oxide-0.63.0";

/// Possible settings for the `http.followRedirects` configuration option.
pub enum FollowRedirects {
    /// Follow only the first redirect request (default for Git).
    Initial,
    /// Follow all redirect requests from the server unconditionally.
    All,
    /// Follow no redirect requests.
    None,

    /// Return the default policy (`Initial`).
    pub static fn defaultPolicy(): FollowRedirects {
        return FollowRedirects.Initial;
    }

    /// Check equality with another `FollowRedirects`.
    pub fn eql(other: FollowRedirects): bool {
        return _ == other;
    }
}

/// Proxy authentication method (`http.proxyAuthMethod`).
pub enum ProxyAuthMethod {
    AnyAuth,
    Basic,
    Digest,
    Negotiate,
    Ntlm,

    /// Return the default method (`AnyAuth`).
    pub static fn defaultMethod(): ProxyAuthMethod {
        return ProxyAuthMethod.AnyAuth;
    }

    /// Check equality with another `ProxyAuthMethod`.
    pub fn eql(other: ProxyAuthMethod): bool {
        return _ == other;
    }
}

/// Available SSL/TLS version numbers.
pub enum SslVersion {
    Default = 0,
    TlsV1 = 1,
    SslV2 = 2,
    SslV3 = 3,
    TlsV1_0 = 4,
    TlsV1_1 = 5,
    TlsV1_2 = 6,
    TlsV1_3 = 7,

    /// Return the ordering rank for version comparisons.
    pub fn rank(): u8 {
        return switch (_) {
            .Default => 0,
            .TlsV1 => 1,
            .SslV2 => 2,
            .SslV3 => 3,
            .TlsV1_0 => 4,
            .TlsV1_1 => 5,
            .TlsV1_2 => 6,
            .TlsV1_3 => 7,
        };
    }

    /// Check equality with another `SslVersion`.
    pub fn eql(other: SslVersion): bool {
        return _.rank() == other.rank();
    }
}

/// Available HTTP protocol versions.
pub enum HttpVersion {
    /// HTTP/1.1
    V1_1,
    /// HTTP/2
    V2,

    /// Check equality with another `HttpVersion`.
    pub fn eql(other: HttpVersion): bool {
        return _ == other;
    }
}

/// Ordered pair of inclusive SSL version bounds.
pub struct SslVersionPair {
    pub min: SslVersion;
    pub max: SslVersion;
}

/// The desired range of acceptable SSL versions.
pub struct SslVersionRangeInclusive {
    pub min: SslVersion = SslVersion.Default;
    pub max: SslVersion = SslVersion.Default;

    /// Construct an inclusive range `[min, max]`.
    pub static fn init(min: SslVersion, max: SslVersion): SslVersionRangeInclusive {
        return SslVersionRangeInclusive { min: min, max: max };
    }

    /// Return `(min, max)` normalized so `min <= max`.
    pub fn minMax(): SslVersionPair {
        if (_.min.rank() > _.max.rank()) {
            return SslVersionPair { min: _.max, max: _.min };
        }
        return SslVersionPair { min: _.min, max: _.max };
    }
}

/// Options specific to the `curl` HTTP backend (`http::curl::Options`).
pub struct CurlOptions {
    /// Whether Windows Schannel should check certificate revocation (`None` = backend default).
    pub schannel_check_revoke: bool? = null;

    /// Construct default `CurlOptions`.
    pub static fn defaultOptions(): CurlOptions {
        return CurlOptions {};
    }
}

/// Curl error categories for retryability classification (`curl_is_retryable`).
pub enum CurlErrorKind {
    CouldntConnect,
    CouldntResolveProxy,
    CouldntResolveHost,
    OperationTimedout,
    RecvError,
    SendError,
    Http2Error,
    Http2StreamError,
    SslConnectError,
    PartialFile,
    UrlMalformat,
    UnsupportedProtocol,
    SslCertProblem,
    TooManyRedirects,
    Other,

    /// Return `true` if this curl error kind is considered transient and retryable.
    pub fn isRetryable(): bool {
        return switch (_) {
            .CouldntConnect,
            .CouldntResolveProxy,
            .CouldntResolveHost,
            .OperationTimedout,
            .RecvError,
            .SendError,
            .Http2Error,
            .Http2StreamError,
            .SslConnectError,
            .PartialFile,
            => true,
            else => false,
        };
    }
}

/// Return `true` if the given `CurlErrorKind` is retryable (mirrors `curl::curl_is_retryable`).
pub fn curlIsRetryable(err: CurlErrorKind): bool {
    return err.isRetryable();
}

/// Options to configure HTTP transport requests (`http::Options`).
pub struct HttpOptions {
    /// Extra headers applied to every request (`http.extraHeader`).
    pub extra_headers: std.ArrayListUnmanaged([]u8) = std.ArrayListUnmanaged([]u8).empty;
    /// Redirect handling policy (`http.followRedirects`).
    pub follow_redirects: FollowRedirects = FollowRedirects.Initial;
    /// Minimum transfer speed in bytes/sec (`http.lowSpeedLimit`).
    pub low_speed_limit_bytes_per_second: u32 = 0;
    /// Duration in seconds below `low_speed_limit` before aborting (`http.lowSpeedTime`).
    pub low_speed_time_seconds: u64 = 0;
    /// Curl-style proxy URL (`http.proxy`).
    pub proxy: ([]u8)? = null;
    /// Comma-separated no-proxy host list or `"*"`.
    pub no_proxy: ([]u8)? = null;
    /// Proxy authentication method (`http.proxyAuthMethod`).
    pub proxy_auth_method: ProxyAuthMethod = ProxyAuthMethod.AnyAuth;
    /// Custom HTTP `User-Agent` string (`http.userAgent`).
    pub user_agent: ([]u8)? = null;
    /// Connection timeout in milliseconds (`gitoxide.http.connectTimeout`).
    pub connect_timeout_ms: u64? = null;
    /// Emit verbose diagnostic output when `true`.
    pub verbose: bool = false;
    /// Path to CA certificate bundle (`http.sslCAInfo`).
    pub ssl_ca_info: ([]u8)? = null;
    /// Optional inclusive SSL/TLS version range.
    pub ssl_version: SslVersionRangeInclusive? = null;
    /// Whether to verify peer TLS certificates (default `true`).
    pub ssl_verify: bool = true;
    /// Enforced HTTP version (`null` = implementation default).
    pub http_version: HttpVersion? = null;
    /// Optional curl backend options.
    pub curl: CurlOptions = CurlOptions {};

    /// Construct default `HttpOptions` (`ssl_verify = true`, `follow_redirects = Initial`).
    pub static fn defaultOptions(): HttpOptions {
        return HttpOptions {};
    }

    /// Add an extra HTTP header line (e.g. `"X-Custom: value"`).
    pub fn addExtraHeader(*_, alloc: std.mem.Allocator, header: []const u8): bool {
        const copy = alloc.dupe(u8, header) catch return false;
        _.extra_headers.append(alloc, copy) catch {
            alloc.free(copy);
            return false;
        };
        return true;
    }

    /// Set the proxy URL string.
    pub fn setProxy(*_, alloc: std.mem.Allocator, proxy_url: ([]const u8)?): bool {
        if (old := _.proxy) {
            alloc.free(old);
            _.proxy = null;
        }
        if (p := proxy_url) {
            _.proxy = alloc.dupe(u8, p) catch return false;
        }
        return true;
    }

    /// Set the custom `User-Agent` string.
    pub fn setUserAgent(*_, alloc: std.mem.Allocator, ua: ([]const u8)?): bool {
        if (old := _.user_agent) {
            alloc.free(old);
            _.user_agent = null;
        }
        if (u := ua) {
            _.user_agent = alloc.dupe(u8, u) catch return false;
        }
        return true;
    }

    /// Free all owned strings in `HttpOptions`.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (h of _.extra_headers.items) alloc.free(h);
        _.extra_headers.deinit(alloc);
        if (p := _.proxy) alloc.free(p);
        if (np := _.no_proxy) alloc.free(np);
        if (ua := _.user_agent) alloc.free(ua);
        if (ca := _.ssl_ca_info) alloc.free(ca);
        _.proxy = null;
        _.no_proxy = null;
        _.user_agent = null;
        _.ssl_ca_info = null;
    }
}

/// Whether or not a POST request body is expected to fit into memory (`http::PostBodyDataKind`).
pub enum PostBodyDataKind {
    /// Body fits in memory and can be sent with `Content-Length`.
    BoundedAndFitsIntoMemory,
    /// Body size is unbounded and should be streamed (e.g. `Transfer-Encoding: chunked`).
    Unbounded,

    /// Convert a `WriteMode` into its corresponding `PostBodyDataKind`.
    pub static fn fromWriteMode(mode: WriteMode): PostBodyDataKind {
        return switch (mode) {
            .Binary => PostBodyDataKind.Unbounded,
            .OneLfTerminatedLinePerWriteCall => PostBodyDataKind.BoundedAndFitsIntoMemory,
        };
    }

    /// Check equality with another `PostBodyDataKind`.
    pub fn eql(other: PostBodyDataKind): bool {
        return _ == other;
    }
}

/// Owned list of HTTP header strings (`"Header-Name: value"`).
pub struct HttpHeaderList {
    pub items: std.ArrayListUnmanaged([]u8) = std.ArrayListUnmanaged([]u8).empty;

    /// Construct an empty `HttpHeaderList`.
    pub static fn init(): HttpHeaderList {
        return HttpHeaderList {};
    }

    /// Append a header line, cloning `line`.
    pub fn push(*_, alloc: std.mem.Allocator, line: []const u8): bool {
        const copy = alloc.dupe(u8, line) catch return false;
        _.items.append(alloc, copy) catch {
            alloc.free(copy);
            return false;
        };
        return true;
    }

    /// Return the number of headers.
    pub fn len(): usize {
        return _.items.items.len;
    }

    /// Return the `i`-th header line, or `null`.
    pub fn get(idx: usize): ([]const u8)? {
        if (idx >= _.items.items.len) return null;
        return _.items.items[idx];
    }

    /// Find the first header line starting with `prefix` (case-insensitive).
    pub fn findByName(name: []const u8): ([]const u8)? {
        for (line of _.items.items) {
            if (colon := std.mem.indexOfScalar(u8, line, ':')) {
                const hname = std.mem.trim(u8, line[0..colon], " \t");
                if (std.ascii.eqlIgnoreCase(hname, name)) {
                    return std.mem.trim(u8, line[colon + 1 ..], " \t");
                }
            }
        }
        return null;
    }

    /// Free all owned header strings.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (line of _.items.items) alloc.free(line);
        _.items.deinit(alloc);
    }
}

/// Return `true` if `b` is a valid RFC 7230 token character for HTTP auth schemes.
fn isValidAuthSchemeByte(b: u8): bool {
    if (std.ascii.isAlphanumeric(b)) return true;
    return switch (b) {
        '!', '#', '$', '%', '&', '\'', '*', '+', '-', '.', '^', '_', '`', '|', '~' => true,
        else => false,
    };
}

/// Validate an HTTP authentication scheme token (non-empty RFC 7230 token).
pub fn isValidAuthScheme(authtype: []const u8): bool {
    if (authtype.len == 0) return false;
    for (b of authtype) {
        if (!isValidAuthSchemeByte(b)) return false;
    }
    return true;
}

/// Validate an HTTP authentication credential value (non-empty and free of ASCII control characters).
pub fn isValidAuthCredential(credential: []const u8): bool {
    if (credential.len == 0) return false;
    for (b of credential) {
        if (std.ascii.isControl(b)) return false;
    }
    return true;
}

/// Result of building an `Authorization:` HTTP header.
pub struct AuthHeaderResult {
    pub ok: bool = false;
    pub header: ([]u8)? = null;
    pub err: TransportError = TransportError {};

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (h := _.header) {
            alloc.free(h);
            _.header = null;
        }
        _.err.deinit(alloc);
    }
}

/// Format an `Authorization:` header for `credentials` against `url`.
/// Refuses cleartext `http://` unless `allow_insecure_credentials` is `true`.
/// Mirrors `http::Transport::add_auth_if_present`.
pub fn buildAuthorizationHeader(
    alloc: std.mem.Allocator,
    url: []const u8,
    credentials: Credentials,
    allow_insecure_credentials: bool,
): AuthHeaderResult {
    if (!allow_insecure_credentials && std.mem.startsWith(u8, url, "http://")) {
        return AuthHeaderResult {
            ok: false,
            err: TransportError.authenticationRefused("Will not send credentials in clear text over http"),
        };
    }

    if (credentials.isUsernamePassword()) {
        const user = credentials.username() ?? "";
        const pass = credentials.password() ?? "";

        let pair = std.ArrayListUnmanaged(u8).empty;
        defer pair.deinit(alloc);
        pair.appendSlice(alloc, user) catch {
            return AuthHeaderResult { ok: false, err: TransportError.io(.OutOfMemory, "oom") };
        };
        pair.append(alloc, ':') catch {
            return AuthHeaderResult { ok: false, err: TransportError.io(.OutOfMemory, "oom") };
        };
        pair.appendSlice(alloc, pass) catch {
            return AuthHeaderResult { ok: false, err: TransportError.io(.OutOfMemory, "oom") };
        };

        const encoded = encodeAlloc(alloc, pair.items, Base64Variant.Standard) catch {
            return AuthHeaderResult { ok: false, err: TransportError.io(.OutOfMemory, "base64 encode failed") };
        };
        defer alloc.free(encoded);

        let hdr = std.ArrayListUnmanaged(u8).empty;
        errdefer hdr.deinit(alloc);
        hdr.appendSlice(alloc, "Authorization: Basic ") catch {
            return AuthHeaderResult { ok: false, err: TransportError.io(.OutOfMemory, "oom") };
        };
        hdr.appendSlice(alloc, encoded) catch {
            return AuthHeaderResult { ok: false, err: TransportError.io(.OutOfMemory, "oom") };
        };
        const owned = hdr.toOwnedSlice(alloc) catch {
            return AuthHeaderResult { ok: false, err: TransportError.io(.OutOfMemory, "oom") };
        };
        return AuthHeaderResult { ok: true, header: owned, err: TransportError.ok() };
    }

    // Encoded credentials (`Authorization: <authtype> <credential>`)
    const authtype = credentials.authtype() ?? "";
    const credential = credentials.credential() ?? "";
    if (!isValidAuthScheme(authtype)) {
        return AuthHeaderResult {
            ok: false,
            err: TransportError.authenticationRefused("Invalid HTTP authentication scheme"),
        };
    }
    if (!isValidAuthCredential(credential)) {
        return AuthHeaderResult {
            ok: false,
            err: TransportError.authenticationRefused("Invalid HTTP authentication credential"),
        };
    }

    let hdr = std.ArrayListUnmanaged(u8).empty;
    errdefer hdr.deinit(alloc);
    hdr.appendSlice(alloc, "Authorization: ") catch {
        return AuthHeaderResult { ok: false, err: TransportError.io(.OutOfMemory, "oom") };
    };
    hdr.appendSlice(alloc, authtype) catch {
        return AuthHeaderResult { ok: false, err: TransportError.io(.OutOfMemory, "oom") };
    };
    hdr.append(alloc, ' ') catch {
        return AuthHeaderResult { ok: false, err: TransportError.io(.OutOfMemory, "oom") };
    };
    hdr.appendSlice(alloc, credential) catch {
        return AuthHeaderResult { ok: false, err: TransportError.io(.OutOfMemory, "oom") };
    };
    const owned = hdr.toOwnedSlice(alloc) catch {
        return AuthHeaderResult { ok: false, err: TransportError.io(.OutOfMemory, "oom") };
    };
    return AuthHeaderResult { ok: true, header: owned, err: TransportError.ok() };
}

/// Validate that `raw_headers` contains `Content-Type: application/x-<service>-<kind>`
/// indicating a smart HTTP Git server (rejecting dumb HTTP with `ErrorClass.Unsupported`).
/// Mirrors `http::Transport::check_content_type`.
pub fn checkContentType(
    alloc: std.mem.Allocator,
    service: Service,
    kind: []const u8,
    raw_headers: []const u8,
): TransportUnitResult {
    let wanted = std.ArrayListUnmanaged(u8).empty;
    defer wanted.deinit(alloc);
    wanted.appendSlice(alloc, "application/x-") catch {
        return TransportUnitResult.fail(TransportError.io(.OutOfMemory, "oom"));
    };
    wanted.appendSlice(alloc, service.asStr()) catch {
        return TransportUnitResult.fail(TransportError.io(.OutOfMemory, "oom"));
    };
    wanted.append(alloc, '-') catch {
        return TransportUnitResult.fail(TransportError.io(.OutOfMemory, "oom"));
    };
    wanted.appendSlice(alloc, kind) catch {
        return TransportUnitResult.fail(TransportError.io(.OutOfMemory, "oom"));
    };

    if (ct := findHeaderValue(raw_headers, "content-type")) {
        if (std.mem.eql(u8, ct, wanted.items)) {
            return TransportUnitResult.success();
        }
    }

    return TransportUnitResult.fail(TransportError.http(
        "Didn't find expected smart-protocol Content-Type header, and 'dumb' protocol is not supported.",
        ErrorClass.Unsupported,
        IoErrorKind.Other,
        false,
    ));
}

/// Result of parsing an HTTP handshake response body (handling optional `# service=<name>` header).
pub struct HttpHandshakeResult {
    pub ok: bool = false;
    pub actual_protocol: Protocol = Protocol.V2;
    pub capabilities: Capabilities = Capabilities {};
    pub has_refs: bool = false;
    pub err: TransportError = TransportError {};

    /// Free owned capability and error memory.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.capabilities.deinit(alloc);
        _.err.deinit(alloc);
    }
}

/// Result of a simulated or real HTTP response (`headers`, `body`, `status_code`, optional `redirected_base_url`).
pub struct HttpRawResponse {
    pub status_code: u16 = 200;
    pub headers: []const u8 = "";
    pub body: []const u8 = "";
    pub redirected_base_url: ([]const u8)? = null;
}

/// Smart HTTP Git transport (`client::blocking_io::http::Transport`).
/// Manages URL state, protocol version negotiation, credentials, redirect credential policy,
/// request header construction, and response content-type + service announcement validation.
pub struct HttpTransport {
    pub alloc: std.mem.Allocator;
    pub url: []u8 = &.{};
    pub user_agent_header: []const u8 = DEFAULT_USER_AGENT_HEADER;
    pub desired_version: Protocol = Protocol.V2;
    pub actual_version: Protocol = Protocol.V2;
    pub service: Service? = null;
    pub credentials: Credentials? = null;
    pub options: HttpOptions = HttpOptions {};
    pub allow_insecure_credentials: bool = false;
    pub trace: bool = false;

    /// Construct a new `HttpTransport` from a parsed `gix-url` `Url`.
    pub static fn init(
        alloc: std.mem.Allocator,
        url: Url,
        desired_version: Protocol,
        trace: bool,
    ): HttpTransport? {
        const url_bytes = url.toBString(alloc) catch return null;
        const url_copy = alloc.dupe(u8, url_bytes) catch {
            alloc.free(url_bytes);
            return null;
        };
        alloc.free(url_bytes);

        let creds: Credentials? = null;
        if (u := url.getUser()) {
            if (p := url.getPassword()) {
                creds = Credentials.usernamePassword(u, p, null);
            }
        }

        return HttpTransport {
            alloc: alloc,
            url: url_copy,
            user_agent_header: DEFAULT_USER_AGENT_HEADER,
            desired_version: desired_version,
            actual_version: Protocol.V2,
            service: null,
            credentials: creds,
            options: HttpOptions.defaultOptions(),
            allow_insecure_credentials: false,
            trace: trace,
        };
    }

    /// Return the currently configured credentials, if any.
    pub fn getCredentials(): Credentials? {
        return _.credentials;
    }

    /// Set credentials to use for subsequent HTTP requests.
    pub fn setCredentials(*_, creds: Credentials): TransportUnitResult {
        _.credentials = creds;
        return TransportUnitResult.success();
    }

    /// Return the canonical URL of this HTTP transport.
    pub fn toUrl(): []const u8 {
        return _.url;
    }

    /// HTTP is stateless: connections do not persist across multiple requests.
    pub fn connectionPersistsAcrossMultipleRequests(): bool {
        return false;
    }

    /// Apply an accepted redirect base URL, clearing credentials if authority/scheme rules disallow reuse.
    /// Mirrors `http::Transport::sync_redirected_base_url_from`.
    pub fn syncRedirectedBaseUrl(*_, redirected_url: ([]const u8)?): bool {
        const redir = redirected_url ?? return true;
        if (std.mem.eql(u8, redir, _.url)) return true;

        if (!canReuseCredentials(_.alloc, redir, _.url)) {
            _.credentials = null;
        }
        const copy = _.alloc.dupe(u8, redir) catch return false;
        if (_.url.len > 0) _.alloc.free(_.url);
        _.url = copy;
        return true;
    }

    /// Build the handshake GET URL: `<base>/info/refs?service=<service>`.
    pub fn buildHandshakeUrl(service: Service): ([]u8)? {
        let suffix = std.ArrayListUnmanaged(u8).empty;
        defer suffix.deinit(_.alloc);
        suffix.appendSlice(_.alloc, "info/refs?service=") catch return null;
        suffix.appendSlice(_.alloc, service.asStr()) catch return null;
        return appendUrl(_.alloc, _.url, suffix.items);
    }

    /// Build the POST request URL: `<base>/<service>`.
    pub fn buildRequestUrl(service: Service): ([]u8)? {
        return appendUrl(_.alloc, _.url, service.asStr());
    }

    /// Build the HTTP headers for a handshake GET request (`User-Agent`, optional `Git-Protocol`, optional `Authorization`).
    pub fn buildHandshakeHeaders(
        extra_parameters: []const ExtraParam,
        out_headers: *HttpHeaderList,
    ): TransportUnitResult {
        if (!out_headers.push(_.alloc, _.user_agent_header)) {
            return TransportUnitResult.fail(TransportError.io(.OutOfMemory, "oom"));
        }

        if (_.desired_version != .V1 || extra_parameters.len > 0) {
            let hdr = std.ArrayListUnmanaged(u8).empty;
            defer hdr.deinit(_.alloc);
            hdr.appendSlice(_.alloc, "Git-Protocol: ") catch {
                return TransportUnitResult.fail(TransportError.io(.OutOfMemory, "oom"));
            };
            let need_colon = false;
            if (_.desired_version != .V1) {
                hdr.appendSlice(_.alloc, _.desired_version.asParamStr()) catch {
                    return TransportUnitResult.fail(TransportError.io(.OutOfMemory, "oom"));
                };
                need_colon = true;
            }
            for (param of extra_parameters) {
                if (need_colon) {
                    hdr.append(_.alloc, ':') catch {
                        return TransportUnitResult.fail(TransportError.io(.OutOfMemory, "oom"));
                    };
                }
                if (!param.appendTo(_.alloc, &hdr)) {
                    return TransportUnitResult.fail(TransportError.io(.OutOfMemory, "oom"));
                }
                need_colon = true;
            }
            if (!out_headers.push(_.alloc, hdr.items)) {
                return TransportUnitResult.fail(TransportError.io(.OutOfMemory, "oom"));
            }
        }

        if (creds := _.credentials) {
            let auth_res = buildAuthorizationHeader(_.alloc, _.url, creds, _.allow_insecure_credentials);
            defer auth_res.deinit(_.alloc);
            if (!auth_res.ok) {
                return TransportUnitResult.fail(auth_res.err);
            }
            if (h := auth_res.header) {
                if (!out_headers.push(_.alloc, h)) {
                    return TransportUnitResult.fail(TransportError.io(.OutOfMemory, "oom"));
                }
            }
        }

        return TransportUnitResult.success();
    }

    /// Build the HTTP headers for a POST request (`User-Agent`, `Content-Type`, `Accept`, optional `Authorization`, optional `Git-Protocol`).
    pub fn buildRequestHeaders(out_headers: *HttpHeaderList): TransportUnitResult {
        const service = _.service ?? return TransportUnitResult.fail(TransportError.missingHandshake());

        if (!out_headers.push(_.alloc, _.user_agent_header)) {
            return TransportUnitResult.fail(TransportError.io(.OutOfMemory, "oom"));
        }

        let ct = std.ArrayListUnmanaged(u8).empty;
        defer ct.deinit(_.alloc);
        ct.appendSlice(_.alloc, "Content-Type: application/x-") catch {
            return TransportUnitResult.fail(TransportError.io(.OutOfMemory, "oom"));
        };
        ct.appendSlice(_.alloc, service.asStr()) catch {
            return TransportUnitResult.fail(TransportError.io(.OutOfMemory, "oom"));
        };
        ct.appendSlice(_.alloc, "-request") catch {
            return TransportUnitResult.fail(TransportError.io(.OutOfMemory, "oom"));
        };
        if (!out_headers.push(_.alloc, ct.items)) {
            return TransportUnitResult.fail(TransportError.io(.OutOfMemory, "oom"));
        }

        let acc = std.ArrayListUnmanaged(u8).empty;
        defer acc.deinit(_.alloc);
        acc.appendSlice(_.alloc, "Accept: application/x-") catch {
            return TransportUnitResult.fail(TransportError.io(.OutOfMemory, "oom"));
        };
        acc.appendSlice(_.alloc, service.asStr()) catch {
            return TransportUnitResult.fail(TransportError.io(.OutOfMemory, "oom"));
        };
        acc.appendSlice(_.alloc, "-result") catch {
            return TransportUnitResult.fail(TransportError.io(.OutOfMemory, "oom"));
        };
        if (!out_headers.push(_.alloc, acc.items)) {
            return TransportUnitResult.fail(TransportError.io(.OutOfMemory, "oom"));
        }

        if (creds := _.credentials) {
            let auth_res = buildAuthorizationHeader(_.alloc, _.url, creds, _.allow_insecure_credentials);
            defer auth_res.deinit(_.alloc);
            if (!auth_res.ok) {
                return TransportUnitResult.fail(auth_res.err);
            }
            if (h := auth_res.header) {
                if (!out_headers.push(_.alloc, h)) {
                    return TransportUnitResult.fail(TransportError.io(.OutOfMemory, "oom"));
                }
            }
        }

        if (_.actual_version != .V1) {
            let gp = std.ArrayListUnmanaged(u8).empty;
            defer gp.deinit(_.alloc);
            gp.appendSlice(_.alloc, "Git-Protocol: ") catch {
                return TransportUnitResult.fail(TransportError.io(.OutOfMemory, "oom"));
            };
            gp.appendSlice(_.alloc, _.actual_version.asParamStr()) catch {
                return TransportUnitResult.fail(TransportError.io(.OutOfMemory, "oom"));
            };
            if (!out_headers.push(_.alloc, gp.items)) {
                return TransportUnitResult.fail(TransportError.io(.OutOfMemory, "oom"));
            }
        }

        return TransportUnitResult.success();
    }

    /// Process a raw HTTP GET handshake response (`status_code`, `headers`, `body`, `redirected_base_url`).
    /// Validates HTTP status (turning 401 into `Unauthenticated`), smart-HTTP `Content-Type`,
    /// optional `# service=<name>` announcement line + flush, and protocol V0/V1/V2 capabilities.
    pub fn processHandshakeResponse(
        *_,
        service: Service,
        response: HttpRawResponse,
    ): HttpHandshakeResult {
        * = _.syncRedirectedBaseUrl(response.redirected_base_url);

        if (response.status_code == 401) {
            return HttpHandshakeResult {
                ok: false,
                err: TransportError.http(
                    "Received HTTP status 401",
                    ErrorClass.Unauthenticated,
                    IoErrorKind.PermissionDenied,
                    false,
                ),
            };
        }

        if (response.status_code < 200 || response.status_code >= 300) {
            return HttpHandshakeResult {
                ok: false,
                err: TransportError.http(
                    "Received non-success HTTP status",
                    ErrorClass.Io,
                    IoErrorKind.Other,
                    false,
                ),
            };
        }

        const ct_check = checkContentType(_.alloc, service, "advertisement", response.headers);
        if (!ct_check.ok) {
            return HttpHandshakeResult { ok: false, err: ct_check.err };
        }

        let iter = StreamingPeekableIter(SliceReader).init(
            _.alloc,
            SliceReader.init(response.body),
            &V1_STOP_DELIMITERS,
            _.trace,
        ) catch |e| {
            return HttpHandshakeResult {
                ok: false,
                err: TransportError.lineDecode(@errorName(e)),
            };
        };
        defer iter.deinit();

        const first_opt = iter.peekLine() catch |e| {
            return HttpHandshakeResult {
                ok: false,
                err: TransportError.lineDecode(@errorName(e)),
            };
        };
        if (first_opt == null) {
            return HttpHandshakeResult {
                ok: false,
                err: TransportError.expectedLine("capabilities, version or service"),
            };
        }
        const first_line = first_opt.?;
        const first_text_opt = first_line.asText();
        if (first_text_opt == null) {
            return HttpHandshakeResult {
                ok: false,
                err: TransportError.expectedLine("text"),
            };
        }
        const first_text = first_text_opt.?;

        const prefix = "# service=";
        if (std.mem.startsWith(u8, first_text.asSlice(), prefix)) {
            const announced = first_text.asSlice()[prefix.len..];
            if (!std.mem.eql(u8, announced, service.asStr())) {
                return HttpHandshakeResult {
                    ok: false,
                    err: TransportError.http(
                        "Expected to see requested service in announcement, but got a different service",
                        ErrorClass.Corruption,
                        IoErrorKind.Other,
                        false,
                    ),
                };
            }
            // Drain the announcement line and its trailing flush packet.
            while (true) {
                const drained = iter.readLine() catch |e| {
                    return HttpHandshakeResult {
                        ok: false,
                        err: TransportError.lineDecode(@errorName(e)),
                    };
                };
                if (drained == null) break;
            }
            iter.reset();
        }

        const detected = detectHandshakeFromIter(SliceReader, _.alloc, &iter);
        if (!detected.ok) {
            return HttpHandshakeResult { ok: false, err: detected.err };
        }

        _.actual_version = detected.protocol;
        _.service = service;

        return HttpHandshakeResult {
            ok: true,
            actual_protocol: detected.protocol,
            capabilities: detected.capabilities,
            has_refs: detected.has_refs,
            err: TransportError.ok(),
        };
    }

    /// Validate a POST response's status code and `Content-Type: application/x-<service>-result`.
    pub fn validatePostResponse(*_, response: HttpRawResponse): TransportUnitResult {
        const service = _.service ?? return TransportUnitResult.fail(TransportError.missingHandshake());
        * = _.syncRedirectedBaseUrl(response.redirected_base_url);

        if (response.status_code == 401) {
            return TransportUnitResult.fail(TransportError.http(
                "Received HTTP status 401",
                ErrorClass.Unauthenticated,
                IoErrorKind.PermissionDenied,
                false,
            ));
        }
        if (response.status_code < 200 || response.status_code >= 300) {
            return TransportUnitResult.fail(TransportError.http(
                "Received non-success HTTP status",
                ErrorClass.Io,
                IoErrorKind.Other,
                false,
            ));
        }
        return checkContentType(_.alloc, service, "result", response.headers);
    }

    /// Free all owned resources of this `HttpTransport`.
    pub fn deinit(*_) {
        if (_.url.len > 0) {
            _.alloc.free(_.url);
            _.url = &.{};
        }
        _.options.deinit(_.alloc);
    }
}

/// Construct an `HttpTransport` for `url` with `desired_version` and `trace`.
/// Mirrors `client::blocking_io::http::connect`.
pub fn httpConnect(
    alloc: std.mem.Allocator,
    url: Url,
    desired_version: Protocol,
    trace: bool,
): HttpTransport? {
    return HttpTransport.init(alloc, url, desired_version, trace);
}
