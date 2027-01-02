// packages/httpmock/src/server_builder_tls.cp
// Server builder, HTTPS/TLS configuration, dynamic SAN certificate resolver cache,
// and transport configuration for HttpMockServer.
// Mirrors crates.io/httpmock@0.9.0 src/server/{builder.rs, tls.rs, transport.rs}.
const std = @import("std");
import { ManagedVec } from "cap:col";
import { isSpace, isDigit } from "cap:ascii";
import { HttpMockRequest, HttpMockResponse } from "./common_types.cp";
import { HttpMockStateManager } from "./server_state.cp";
import { Handler, ForwardTransportFn, loadStaticMocksFromYaml } from "./server_handler.cp";

// ============================================================================
// TLS / SAN Certificate Resolver (mirrors server/tls.rs)
// ============================================================================

pub enum SanKind: u8 {
    DnsName,
    IpAddress,
}

pub struct SanEntry {
    kind: SanKind,
    value: []u8,

    pub static fn initDns(alloc: std.mem.Allocator, dns: []const u8): SanEntry! {
        return SanEntry { kind: SanKind.DnsName, value: try unsafe { alloc.dupe(u8, dns) } };
    }

    pub static fn initIp(alloc: std.mem.Allocator, ip: []const u8): SanEntry! {
        return SanEntry { kind: SanKind.IpAddress, value: try unsafe { alloc.dupe(u8, ip) } };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.value.len > 0) unsafe { alloc.free(_.value); }
        _.value = "";
    }

    pub fn clone(alloc: std.mem.Allocator): SanEntry! {
        return SanEntry { kind: _.kind, value: try unsafe { alloc.dupe(u8, _.value) } };
    }

    pub fn eq(other: SanEntry): bool {
        return _.kind == other.kind && std.ascii.eqlIgnoreCase(_.value, other.value);
    }
}

pub struct CertCacheEntry {
    sni_host: []u8,
    subject_cn: []u8,
    serial_number: u64,
    sans: ManagedVec<SanEntry> = ManagedVec<SanEntry>.init(std.heap.page_allocator),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.sni_host.len > 0) unsafe { alloc.free(_.sni_host); }
        if (_.subject_cn.len > 0) unsafe { alloc.free(_.subject_cn); }
        for (*s of _.sans.items) s.deinit(alloc);
        _.sans.deinit();
        _.sni_host = "";
        _.subject_cn = "";
    }
}

/// On-demand TLS server certificate resolver mirroring `GeneratingCertificateResolver`.
pub struct GeneratingCertificateResolver {
    alloc: std.mem.Allocator,
    ca_cert_pem: []u8 = "",
    ca_key_pem: []u8 = "",
    extra_sans: ManagedVec<SanEntry> = ManagedVec<SanEntry>.init(std.heap.page_allocator),
    cache: ManagedVec<CertCacheEntry> = ManagedVec<CertCacheEntry>.init(std.heap.page_allocator),
    next_serial: u64 = 1000,

    pub static fn init(
        alloc: std.mem.Allocator,
        ca_cert_pem: []const u8,
        ca_key_pem: []const u8,
    ): GeneratingCertificateResolver! {
        const cert_copy = try unsafe { alloc.dupe(u8, ca_cert_pem) };
        errdefer { unsafe { alloc.free(cert_copy); } }
        const key_copy = try unsafe { alloc.dupe(u8, ca_key_pem) };
        errdefer { unsafe { alloc.free(key_copy); } }

        let resolver = GeneratingCertificateResolver {
            alloc: alloc,
            ca_cert_pem: cert_copy,
            ca_key_pem: key_copy,
            extra_sans: ManagedVec<SanEntry>.init(alloc),
            cache: ManagedVec<CertCacheEntry>.init(alloc),
            next_serial: 1000,
        };
        errdefer resolver.deinit();

        // Always include localhost & loopback SANs by default
        try resolver.addSanUnique(try SanEntry.initDns(alloc, "localhost"));
        try resolver.addSanUnique(try SanEntry.initIp(alloc, "127.0.0.1"));
        try resolver.addSanUnique(try SanEntry.initIp(alloc, "::1"));
        return resolver;
    }

    pub fn deinit(*_) {
        if (_.ca_cert_pem.len > 0) unsafe { _.alloc.free(_.ca_cert_pem); }
        if (_.ca_key_pem.len > 0) unsafe { _.alloc.free(_.ca_key_pem); }
        for (*s of _.extra_sans.items) s.deinit(_.alloc);
        _.extra_sans.deinit();
        for (*c of _.cache.items) c.deinit(_.alloc);
        _.cache.deinit();
        _.ca_cert_pem = "";
        _.ca_key_pem = "";
    }

    pub fn addSanUnique(*_, entry: SanEntry): void! {
        for (existing of _.extra_sans.items) {
            if (existing.eq(entry)) {
                if (entry.value.len > 0) unsafe { _.alloc.free(entry.value); }
                return;
            }
        }
        try _.extra_sans.push(entry);
    }

    /// Resolve or synthesize a leaf certificate descriptor for the requested SNI host.
    pub fn resolveForSni(*_, sni_host: ([]const u8)?): (*const CertCacheEntry)! {
        const host = sni_host ?? "localhost";
        for (i of 0.._.cache.items.len) {
            if (std.ascii.eqlIgnoreCase(_.cache.items[i].sni_host, host)) {
                return &_.cache.items[i];
            }
        }

        let entry = CertCacheEntry {
            sni_host: try unsafe { _.alloc.dupe(u8, host) },
            subject_cn: try unsafe { _.alloc.dupe(u8, host) },
            serial_number: _.next_serial,
            sans: ManagedVec<SanEntry>.init(_.alloc),
        };
        errdefer entry.deinit(_.alloc);
        _.next_serial += 1;

        // Add requested host as DNS or IP SAN
        if (looksLikeIpAddress(host)) {
            try entry.sans.push(try SanEntry.initIp(_.alloc, host));
        } else {
            try entry.sans.push(try SanEntry.initDns(_.alloc, host));
        }
        for (extra of _.extra_sans.items) {
            let dup = false;
            for (cur of entry.sans.items) {
                if (cur.eq(extra)) {
                    dup = true;
                    break;
                }
            }
            if (!dup) {
                try entry.sans.push(try extra.clone(_.alloc));
            }
        }

        try _.cache.push(entry);
        return &_.cache.items[_.cache.items.len - 1];
    }

    pub fn cachedCertCount(): usize {
        return _.cache.items.len;
    }
}

/// Parse comma-separated SAN values (e.g. `DNS:example.com,IP:127.0.0.1,foo.local`).
pub fn parseExtraSans(
    alloc: std.mem.Allocator,
    raw: []const u8,
): ManagedVec<SanEntry>! {
    let out: ManagedVec<SanEntry> = ManagedVec<SanEntry>.init(std.heap.page_allocator);
    errdefer {
        for (*s of out.items) s.deinit(alloc);
        out.deinit(alloc);
    }
    let start: usize = 0;
    while (start < raw.len) {
        const comma = std.mem.indexOfScalarPos(u8, raw, start, ',') ?? raw.len;
        const tok = trimSanSpace(raw[start..comma]);
        if (tok.len > 0) {
            let entry: SanEntry = undefined;
            if (std.mem.startsWith(u8, tok, "DNS:") || std.mem.startsWith(u8, tok, "dns:")) {
                entry = try SanEntry.initDns(alloc, trimSanSpace(tok[4..]));
            } else if (std.mem.startsWith(u8, tok, "IP:") || std.mem.startsWith(u8, tok, "ip:")) {
                entry = try SanEntry.initIp(alloc, trimSanSpace(tok[3..]));
            } else if (looksLikeIpAddress(tok)) {
                entry = try SanEntry.initIp(alloc, tok);
            } else {
                entry = try SanEntry.initDns(alloc, tok);
            }
            try pushUniqueSan(alloc, &out, entry);
        }
        if (comma >= raw.len) break;
        start = comma + 1;
    }
    return out;
}

pub fn pushUniqueSan(
    alloc: std.mem.Allocator,
    target: *ManagedVec<SanEntry>,
    entry: SanEntry,
): void! {
    for (existing of target.items) {
        if (existing.eq(entry)) {
            if (entry.value.len > 0) unsafe { alloc.free(entry.value); }
            return;
        }
    }
    try target.push(entry);
}

fn looksLikeIpAddress(s: []const u8): bool {
    if (s.len == 0) return false;
    if (std.mem.indexOfScalar(u8, s, ':') != null) return true; // IPv6
    let dots: usize = 0;
    for (c of s) {
        if (c == '.') {
            dots += 1;
        } else if (!isDigit(c)) {
            return false;
        }
    }
    return dots == 3;
}

fn trimSanSpace(s: []const u8): []const u8 {
    let a: usize = 0;
    let b: usize = s.len;
    while (a < b && isSpace(s[a])) a += 1;
    while (b > a && isSpace(s[b - 1])) b -= 1;
    return s[a..b];
}

// ============================================================================
// HTTPS & Server Config Builders (mirrors server/builder.rs & server/transport.rs)
// ============================================================================

pub struct MockServerHttpsConfig {
    ca_cert_pem: []u8 = "",
    ca_key_pem: []u8 = "",
    server_cert_pem: ([]u8)? = null,
    server_key_pem: ([]u8)? = null,
    require_client_cert: bool = false,
    extra_sans: ManagedVec<SanEntry> = ManagedVec<SanEntry>.init(std.heap.page_allocator),

    pub static fn init(): MockServerHttpsConfig {
        return MockServerHttpsConfig {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.ca_cert_pem.len > 0) unsafe { alloc.free(_.ca_cert_pem); }
        if (_.ca_key_pem.len > 0) unsafe { alloc.free(_.ca_key_pem); }
        if (sc := _.server_cert_pem) unsafe { alloc.free(sc); }
        if (sk := _.server_key_pem) unsafe { alloc.free(sk); }
        for (*s of _.extra_sans.items) s.deinit(alloc);
        _.extra_sans.deinit();
        _.ca_cert_pem = "";
        _.ca_key_pem = "";
        _.server_cert_pem = null;
        _.server_key_pem = null;
    }

    pub fn clone(alloc: std.mem.Allocator): MockServerHttpsConfig! {
        let out = MockServerHttpsConfig {
            ca_cert_pem: if (_.ca_cert_pem.len > 0) try unsafe { alloc.dupe(u8, _.ca_cert_pem) } else "",
            ca_key_pem: if (_.ca_key_pem.len > 0) try unsafe { alloc.dupe(u8, _.ca_key_pem) } else "",
            server_cert_pem: if (sc := _.server_cert_pem) try unsafe { alloc.dupe(u8, sc) } else null,
            server_key_pem: if (sk := _.server_key_pem) try unsafe { alloc.dupe(u8, sk) } else null,
            require_client_cert: _.require_client_cert,
            extra_sans: ManagedVec<SanEntry>.init(alloc),
        };
        errdefer out.deinit(alloc);
        for (s of _.extra_sans.items) {
            try out.extra_sans.push(try s.clone(alloc));
        }
        return out;
    }
}

pub struct HttpsConfigBuilder {
    alloc: std.mem.Allocator,
    cfg: MockServerHttpsConfig,

    pub static fn init(alloc: std.mem.Allocator): HttpsConfigBuilder {
        return HttpsConfigBuilder {
            alloc: alloc,
            cfg: MockServerHttpsConfig.init(),
        };
    }

    pub fn deinit(*_) {
        _.cfg.deinit(_.alloc);
    }

    pub fn caCertPem(*_, pem: []const u8): (*HttpsConfigBuilder)! {
        const copy = try unsafe { _.alloc.dupe(u8, pem) };
        if (_.cfg.ca_cert_pem.len > 0) unsafe { _.alloc.free(_.cfg.ca_cert_pem); }
        _.cfg.ca_cert_pem = copy;
        return _;
    }

    pub fn caKeyPem(*_, pem: []const u8): (*HttpsConfigBuilder)! {
        const copy = try unsafe { _.alloc.dupe(u8, pem) };
        if (_.cfg.ca_key_pem.len > 0) unsafe { _.alloc.free(_.cfg.ca_key_pem); }
        _.cfg.ca_key_pem = copy;
        return _;
    }

    pub fn serverCertAndKeyPem(*_, cert_pem: []const u8, key_pem: []const u8): (*HttpsConfigBuilder)! {
        const cc = try unsafe { _.alloc.dupe(u8, cert_pem) };
        errdefer { unsafe { _.alloc.free(cc); } }
        const kc = try unsafe { _.alloc.dupe(u8, key_pem) };
        if (old := _.cfg.server_cert_pem) unsafe { _.alloc.free(old); }
        if (old := _.cfg.server_key_pem) unsafe { _.alloc.free(old); }
        _.cfg.server_cert_pem = cc;
        _.cfg.server_key_pem = kc;
        return _;
    }

    pub fn requireClientCert(*_, required: bool): *HttpsConfigBuilder {
        _.cfg.require_client_cert = required;
        return _;
    }

    pub fn addDnsSan(*_, dns: []const u8): (*HttpsConfigBuilder)! {
        try pushUniqueSan(_.alloc, &_.cfg.extra_sans, try SanEntry.initDns(_.alloc, dns));
        return _;
    }

    pub fn addIpSan(*_, ip: []const u8): (*HttpsConfigBuilder)! {
        try pushUniqueSan(_.alloc, &_.cfg.extra_sans, try SanEntry.initIp(_.alloc, ip));
        return _;
    }

    pub fn build(*_): MockServerHttpsConfig {
        const out = _.cfg;
        _.cfg = MockServerHttpsConfig.init();
        return out;
    }
}

pub struct MockServerConfig {
    bind_host: []u8 = "",
    port: u16 = 0,
    expose_admin_api: bool = true,
    max_history_len: usize = 1000,
    keep_alive: bool = true,
    https: MockServerHttpsConfig? = null,
    static_mocks_yaml: ([]u8)? = null,

    pub static fn initDefault(alloc: std.mem.Allocator): MockServerConfig! {
        return MockServerConfig {
            bind_host: try unsafe { alloc.dupe(u8, "127.0.0.1") },
            port: 0,
            expose_admin_api: true,
            max_history_len: 1000,
            keep_alive: true,
            https: null,
            static_mocks_yaml: null,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.bind_host.len > 0) unsafe { alloc.free(_.bind_host); }
        _.bind_host = "";
        if (_.https != null) {
            _.https.?.deinit(alloc);
            _.https = null;
        }
        if (y := _.static_mocks_yaml) {
            unsafe { alloc.free(y); }
            _.static_mocks_yaml = null;
        }
    }

    pub fn isHttps(): bool {
        return _.https != null;
    }

    pub fn schemeStr(): []const u8 {
        return if (_.https != null) "https" else "http";
    }
}

/// Server builder mirroring `httpmock::server::HttpMockServerBuilder`.
pub struct HttpMockServerBuilder {
    alloc: std.mem.Allocator,
    config: MockServerConfig,
    forward_transport: ForwardTransportFn? = null,

    pub static fn init(alloc: std.mem.Allocator): HttpMockServerBuilder! {
        return HttpMockServerBuilder {
            alloc: alloc,
            config: try MockServerConfig.initDefault(alloc),
            forward_transport: null,
        };
    }

    pub fn deinit(*_) {
        _.config.deinit(_.alloc);
    }

    pub fn host(*_, h: []const u8): (*HttpMockServerBuilder)! {
        const copy = try unsafe { _.alloc.dupe(u8, h) };
        if (_.config.bind_host.len > 0) unsafe { _.alloc.free(_.config.bind_host); }
        _.config.bind_host = copy;
        return _;
    }

    pub fn port(*_, p: u16): *HttpMockServerBuilder {
        _.config.port = p;
        return _;
    }

    pub fn exposeAdminApi(*_, expose: bool): *HttpMockServerBuilder {
        _.config.expose_admin_api = expose;
        return _;
    }

    pub fn maxHistoryLen(*_, limit: usize): *HttpMockServerBuilder {
        _.config.max_history_len = limit;
        return _;
    }

    pub fn httpsConfig(*_, cfg: MockServerHttpsConfig): *HttpMockServerBuilder {
        if (_.config.https != null) _.config.https.?.deinit(_.alloc);
        _.config.https = cfg;
        return _;
    }

    pub fn staticMocksYaml(*_, yaml: []const u8): (*HttpMockServerBuilder)! {
        const copy = try unsafe { _.alloc.dupe(u8, yaml) };
        if (old := _.config.static_mocks_yaml) unsafe { _.alloc.free(old); }
        _.config.static_mocks_yaml = copy;
        return _;
    }

    pub fn forwardTransport(*_, transport: ForwardTransportFn): *HttpMockServerBuilder {
        _.forward_transport = transport;
        return _;
    }

    pub fn build(*_): HttpMockServer! {
        let cfg = _.config;
        _.config = MockServerConfig {};
        return try HttpMockServer.initWithConfig(_.alloc, cfg, _.forward_transport);
    }
}

/// In-process runnable HTTP mock server core mirroring `httpmock::server::HttpMockServer`.
pub struct HttpMockServer {
    alloc: std.mem.Allocator,
    config: MockServerConfig,
    state: HttpMockStateManager,
    cert_resolver: GeneratingCertificateResolver? = null,
    forward_transport: ForwardTransportFn? = null,
    assigned_port: u16 = 0,
    running: bool = true,

    pub static fn initWithConfig(
        alloc: std.mem.Allocator,
        config: MockServerConfig,
        forward_transport: ForwardTransportFn?,
    ): HttpMockServer! {
        let cfg = config;

        let st = HttpMockStateManager.init(alloc);
        errdefer st.deinit();
        st.max_history_len = cfg.max_history_len;

        if (yaml := cfg.static_mocks_yaml) {
            * = try loadStaticMocksFromYaml(alloc, yaml, &st);
        }

        let resolver: GeneratingCertificateResolver? = null;
        if (https := cfg.https) {
            let r = try GeneratingCertificateResolver.init(alloc, https.ca_cert_pem, https.ca_key_pem);
            errdefer r.deinit();
            for (s of https.extra_sans.items) {
                try r.addSanUnique(try s.clone(alloc));
            }
            resolver = r;
        }

        const effective_port: u16 = if (cfg.port != 0) cfg.port else 8080;

        return HttpMockServer {
            alloc: alloc,
            config: cfg,
            state: st,
            cert_resolver: resolver,
            forward_transport: forward_transport,
            assigned_port: effective_port,
            running: true,
        };
    }

    pub fn deinit(*_) {
        _.running = false;
        if (_.cert_resolver != null) {
            _.cert_resolver.?.deinit();
            _.cert_resolver = null;
        }
        _.state.deinit();
        _.config.deinit(_.alloc);
    }

    pub fn host(): []const u8 {
        return if (_.config.bind_host.len > 0) _.config.bind_host else "127.0.0.1";
    }

    pub fn port(): u16 {
        return _.assigned_port;
    }

    pub fn isHttps(): bool {
        return _.config.isHttps();
    }

    pub fn address(alloc: std.mem.Allocator): []u8! {
        return try std.fmt.allocPrint(alloc, "{s}:{d}", .{ _.host(), _.assigned_port });
    }

    pub fn baseUrl(alloc: std.mem.Allocator): []u8! {
        return try std.fmt.allocPrint(alloc, "{s}://{s}:{d}", .{ _.config.schemeStr(), _.host(), _.assigned_port });
    }

    pub fn url(alloc: std.mem.Allocator, path: []const u8): []u8! {
        if (path.len > 0 && path[0] == '/') {
            return try std.fmt.allocPrint(alloc, "{s}://{s}:{d}{s}", .{ _.config.schemeStr(), _.host(), _.assigned_port, path });
        }
        return try std.fmt.allocPrint(alloc, "{s}://{s}:{d}/{s}", .{ _.config.schemeStr(), _.host(), _.assigned_port, path });
    }

    /// Dispatch an `HttpMockRequest` directly through the server's handler pipeline.
    pub fn handleRequest(*_, req: *const HttpMockRequest): HttpMockResponse! {
        let handler = Handler.init(_.alloc, &_.state);
        handler.expose_admin_api = _.config.expose_admin_api;
        if (ft := _.forward_transport) {
            handler.setForwardTransport(ft);
        }
        return try handler.handle(req);
    }

    pub fn shutdown(*_) {
        _.running = false;
    }
}
