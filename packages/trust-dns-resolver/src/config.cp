// Source: crates.io/trust-dns-resolver@0.23.2 (src/config.rs)
// Resolver configuration types: ResolverConfig, ResolverOpts, NameServerConfig,
// NameServerConfigGroup, LookupIpStrategy, ServerOrderingStrategy, TlsClientConfig,
// and well-known public DNS provider presets (Google, Cloudflare, Quad9).

import { bytesEq } from "cap:bin";
import {
    Name,
    Protocol,
    DnsAddr,
    IpFamily,
    DNS_PORT_UDP,
    DNS_PORT_TCP,
    DNS_PORT_TLS,
    DNS_PORT_HTTPS,
    DNS_PORT_QUIC,
    fmtStrInto,
    fmtU64Into,
} from "trust-dns-proto";
import { ResolveErr } from "./error.cp";

const std = @import("std");

/// Maximum length of a TLS SNI / DNS hostname stored inline in `NameServerConfig`.
pub const MAX_TLS_DNS_NAME_LEN: usize = 128;

/// Default request timeout in milliseconds (5 seconds, matching `resolv.conf(5)`).
pub const DEFAULT_TIMEOUT_MS: u64 = 5000;
/// Default number of dots before a query is treated as an FQDN.
pub const DEFAULT_NDOTS: usize = 1;
/// Default number of lookup attempts before giving up.
pub const DEFAULT_ATTEMPTS: usize = 2;
/// Default LRU cache capacity in entries.
pub const DEFAULT_RESOLVER_CACHE_SIZE: usize = 32;
/// Default number of concurrent upstream requests per query.
pub const DEFAULT_NUM_CONCURRENT_REQS: usize = 2;

// ============================================================================
// Well-Known Public DNS Server IP Constants
// ============================================================================

/// Google Public DNS IPv4 primary (`8.8.8.8`).
pub const GOOGLE_V4_PRIMARY: [4]u8 = [8, 8, 8, 8];
/// Google Public DNS IPv4 secondary (`8.8.4.4`).
pub const GOOGLE_V4_SECONDARY: [4]u8 = [8, 8, 4, 4];
/// Google Public DNS IPv6 primary (`2001:4860:4860::8888`).
pub const GOOGLE_V6_PRIMARY: [16]u8 = [
    0x20, 0x01, 0x48, 0x60, 0x48, 0x60, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x88, 0x88,
];
/// Google Public DNS IPv6 secondary (`2001:4860:4860::8844`).
pub const GOOGLE_V6_SECONDARY: [16]u8 = [
    0x20, 0x01, 0x48, 0x60, 0x48, 0x60, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x88, 0x44,
];

/// Cloudflare DNS IPv4 primary (`1.1.1.1`).
pub const CLOUDFLARE_V4_PRIMARY: [4]u8 = [1, 1, 1, 1];
/// Cloudflare DNS IPv4 secondary (`1.0.0.1`).
pub const CLOUDFLARE_V4_SECONDARY: [4]u8 = [1, 0, 0, 1];
/// Cloudflare DNS IPv6 primary (`2606:4700:4700::1111`).
pub const CLOUDFLARE_V6_PRIMARY: [16]u8 = [
    0x26, 0x06, 0x47, 0x00, 0x47, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x11, 0x11,
];
/// Cloudflare DNS IPv6 secondary (`2606:4700:4700::1001`).
pub const CLOUDFLARE_V6_SECONDARY: [16]u8 = [
    0x26, 0x06, 0x47, 0x00, 0x47, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x01,
];

/// Quad9 DNS IPv4 primary (`9.9.9.9`).
pub const QUAD9_V4_PRIMARY: [4]u8 = [9, 9, 9, 9];
/// Quad9 DNS IPv4 secondary (`149.112.112.112`).
pub const QUAD9_V4_SECONDARY: [4]u8 = [149, 112, 112, 112];
/// Quad9 DNS IPv6 primary (`2620:fe::fe`).
pub const QUAD9_V6_PRIMARY: [16]u8 = [
    0x26, 0x20, 0x00, 0xfe, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xfe,
];
/// Quad9 DNS IPv6 secondary (`2620:fe::fe:9`).
pub const QUAD9_V6_SECONDARY: [16]u8 = [
    0x26, 0x20, 0x00, 0xfe, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xfe, 0x09,
];

/// Return the 4 Google Public DNS addresses at the given port.
pub fn googleAddrs(port: u16): [4]DnsAddr {
    const out: [4]DnsAddr = [
        DnsAddr.fromV4Bytes(GOOGLE_V4_PRIMARY, port),
        DnsAddr.fromV4Bytes(GOOGLE_V4_SECONDARY, port),
        DnsAddr.initV6(GOOGLE_V6_PRIMARY, port),
        DnsAddr.initV6(GOOGLE_V6_SECONDARY, port),
    ];
    return out;
}

/// Return the 4 Cloudflare DNS addresses at the given port.
pub fn cloudflareAddrs(port: u16): [4]DnsAddr {
    const out: [4]DnsAddr = [
        DnsAddr.fromV4Bytes(CLOUDFLARE_V4_PRIMARY, port),
        DnsAddr.fromV4Bytes(CLOUDFLARE_V4_SECONDARY, port),
        DnsAddr.initV6(CLOUDFLARE_V6_PRIMARY, port),
        DnsAddr.initV6(CLOUDFLARE_V6_SECONDARY, port),
    ];
    return out;
}

/// Return the 4 Quad9 DNS addresses at the given port.
pub fn quad9Addrs(port: u16): [4]DnsAddr {
    const out: [4]DnsAddr = [
        DnsAddr.fromV4Bytes(QUAD9_V4_PRIMARY, port),
        DnsAddr.fromV4Bytes(QUAD9_V4_SECONDARY, port),
        DnsAddr.initV6(QUAD9_V6_PRIMARY, port),
        DnsAddr.initV6(QUAD9_V6_SECONDARY, port),
    ];
    return out;
}

// ============================================================================
// LookupIpStrategy & ServerOrderingStrategy
// ============================================================================

/// Strategy controlling how A (IPv4) and AAAA (IPv6) queries are issued by `lookupIp`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum LookupIpStrategy: u8 {
    /// Only query for A (IPv4) records.
    Ipv4Only = 0,
    /// Only query for AAAA (IPv6) records.
    Ipv6Only = 1,
    /// Query for A and AAAA records and combine results.
    Ipv4AndIpv6 = 2,
    /// Query for AAAA first; if that fails or returns empty, query for A.
    Ipv6thenIpv4 = 3,
    /// Query for A first; if that fails or returns empty, query for AAAA (default).
    Ipv4thenIpv6 = 4,

    pub static fn default(): LookupIpStrategy {
        return LookupIpStrategy.Ipv4thenIpv6;
    }

    pub fn queriesV4(): bool {
        return _ != LookupIpStrategy.Ipv6Only;
    }

    pub fn queriesV6(): bool {
        return _ != LookupIpStrategy.Ipv4Only;
    }

    pub fn isDualStack(): bool {
        return _ == LookupIpStrategy.Ipv4AndIpv6
            || _ == LookupIpStrategy.Ipv6thenIpv4
            || _ == LookupIpStrategy.Ipv4thenIpv6;
    }

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Ipv4Only => "Ipv4Only",
            .Ipv6Only => "Ipv6Only",
            .Ipv4AndIpv6 => "Ipv4AndIpv6",
            .Ipv6thenIpv4 => "Ipv6thenIpv4",
            .Ipv4thenIpv6 => "Ipv4thenIpv6",
        };
    }

    pub static fn fromStr(s: []const u8): LookupIpStrategy? {
        if (bytesEq(s, "Ipv4Only") || bytesEq(s, "ipv4_only")) {
            return LookupIpStrategy.Ipv4Only;
        }
        if (bytesEq(s, "Ipv6Only") || bytesEq(s, "ipv6_only")) {
            return LookupIpStrategy.Ipv6Only;
        }
        if (bytesEq(s, "Ipv4AndIpv6") || bytesEq(s, "ipv4_and_ipv6")) {
            return LookupIpStrategy.Ipv4AndIpv6;
        }
        if (bytesEq(s, "Ipv6thenIpv4") || bytesEq(s, "ipv6_then_ipv4")) {
            return LookupIpStrategy.Ipv6thenIpv4;
        }
        if (bytesEq(s, "Ipv4thenIpv6") || bytesEq(s, "ipv4_then_ipv6")) {
            return LookupIpStrategy.Ipv4thenIpv6;
        }
        return null;
    }
}

/// Strategy for establishing the query order of upstream name servers in a pool.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ServerOrderingStrategy: u8 {
    /// Servers are ordered dynamically based on collected SRTT query statistics.
    QueryStatistics = 0,
    /// Servers are always queried in the user-provided configuration order.
    UserProvidedOrder = 1,

    pub static fn default(): ServerOrderingStrategy {
        return ServerOrderingStrategy.QueryStatistics;
    }

    pub fn asStr(): []const u8 {
        return switch (_) {
            .QueryStatistics => "QueryStatistics",
            .UserProvidedOrder => "UserProvidedOrder",
        };
    }

    pub static fn fromStr(s: []const u8): ServerOrderingStrategy? {
        if (bytesEq(s, "QueryStatistics") || bytesEq(s, "query_statistics")) {
            return ServerOrderingStrategy.QueryStatistics;
        }
        if (bytesEq(s, "UserProvidedOrder") || bytesEq(s, "user_provided_order")) {
            return ServerOrderingStrategy.UserProvidedOrder;
        }
        return null;
    }
}

// ============================================================================
// TlsClientConfig (Encrypted Transport Client Options)
// ============================================================================

/// TLS client configuration attached to DoT / DoH / DoQ name servers.
@[Copy, Clone, Debug]
pub struct TlsClientConfig {
    /// Enable server certificate chain verification (default true).
    verify_cert: bool = true;
    /// Enable TLS 1.3 early data (0-RTT) when supported.
    enable_early_data: bool = false;
    /// Optional SHA-256 SPKI pin for certificate pinning.
    has_spki_pin: bool = false;
    spki_pin_sha256: [32]u8 = [0; 32];
    /// ALPN protocol label (`dot`, `h2`, `doq`).
    alpn_buf: [16]u8 = [0; 16];
    alpn_len: usize = 0;

    pub static fn default(): TlsClientConfig {
        return TlsClientConfig {};
    }

    pub static fn withAlpn(alpn_proto: []const u8): TlsClientConfig {
        let cfg = TlsClientConfig {};
        const n = if (alpn_proto.len > 16) 16 else alpn_proto.len;
        let i: usize = 0;
        while (i < n) {
            cfg.alpn_buf[i] = alpn_proto[i];
            i += 1;
        }
        cfg.alpn_len = n;
        return cfg;
    }

    pub fn alpn(): []const u8 {
        return _.alpn_buf[0.._.alpn_len];
    }

    pub fn withSpkiPin(pin: [32]u8): TlsClientConfig {
        let next = _;
        next.has_spki_pin = true;
        next.spki_pin_sha256 = pin;
        return next;
    }

    pub fn equals(other: TlsClientConfig): bool {
        if (_.verify_cert != other.verify_cert
            || _.enable_early_data != other.enable_early_data
            || _.has_spki_pin != other.has_spki_pin
            || !bytesEq(_.alpn(), other.alpn()))
        {
            return false;
        }
        if (_.has_spki_pin) {
            return bytesEq(_.spki_pin_sha256[0..32], other.spki_pin_sha256[0..32]);
        }
        return true;
    }
}

// ============================================================================
// NameServerConfig
// ============================================================================

/// Configuration for a single upstream DNS NameServer endpoint.
@[Copy, Clone, Debug]
pub struct NameServerConfig {
    /// Socket address (`ip:port`) of the upstream NameServer.
    socket_addr: DnsAddr = DnsAddr.localhostV4(DNS_PORT_UDP);
    /// Transport protocol (`Udp`, `Tcp`, `Tls`, `Https`, `Quic`, `Mdns`).
    protocol: Protocol = Protocol.Udp;
    /// Optional TLS SNI / SPKI hostname (relevant for TLS, HTTPS, QUIC).
    tls_dns_name_buf: [MAX_TLS_DNS_NAME_LEN]u8 = [0; MAX_TLS_DNS_NAME_LEN];
    tls_dns_name_len: usize = 0;
    /// Whether to trust `NXDOMAIN` / empty `NOERROR` responses from this server.
    trust_negative_responses: bool = true;
    /// Optional TLS client configuration.
    tls_config: TlsClientConfig? = null;
    /// Optional local client address (`ip:port`) to bind when connecting.
    bind_addr: DnsAddr? = null;

    /// Construct a `NameServerConfig` with standard defaults (`trust_negative_responses = true`).
    pub static fn init(socket_addr: DnsAddr, protocol: Protocol): NameServerConfig {
        return NameServerConfig {
            socket_addr: socket_addr,
            protocol: protocol,
            trust_negative_responses: true,
            tls_config: null,
            bind_addr: null,
        };
    }

    /// Construct a UDP `NameServerConfig`.
    pub static fn udp(socket_addr: DnsAddr): NameServerConfig {
        return NameServerConfig.init(socket_addr, Protocol.Udp);
    }

    /// Construct a TCP `NameServerConfig`.
    pub static fn tcp(socket_addr: DnsAddr): NameServerConfig {
        return NameServerConfig.init(socket_addr, Protocol.Tcp);
    }

    /// Construct an encrypted (TLS / HTTPS / QUIC) `NameServerConfig` with SNI name.
    pub static fn encrypted(
        socket_addr: DnsAddr,
        protocol: Protocol,
        tls_dns_name: []const u8,
        trust_negative: bool,
    ): NameServerConfig {
        let cfg = NameServerConfig {
            socket_addr: socket_addr,
            protocol: protocol,
            trust_negative_responses: trust_negative,
            tls_config: null,
            bind_addr: null,
        };
        cfg.setTlsDnsName(tls_dns_name);
        return cfg;
    }

    pub fn setTlsDnsName(*_, name: []const u8) {
        const n = if (name.len > MAX_TLS_DNS_NAME_LEN) MAX_TLS_DNS_NAME_LEN else name.len;
        let i: usize = 0;
        while (i < n) {
            _.tls_dns_name_buf[i] = name[i];
            i += 1;
        }
        _.tls_dns_name_len = n;
    }

    pub fn tlsDnsName(): ([]const u8)? {
        if (_.tls_dns_name_len == 0) {
            return null;
        }
        return _.tls_dns_name_buf[0.._.tls_dns_name_len];
    }

    pub fn withTrustNegativeResponses(trust: bool): NameServerConfig {
        let next = _;
        next.trust_negative_responses = trust;
        return next;
    }

    pub fn withBindAddr(bind: DnsAddr?): NameServerConfig {
        let next = _;
        next.bind_addr = bind;
        return next;
    }

    pub fn withTlsConfig(tls_cfg: TlsClientConfig?): NameServerConfig {
        let next = _;
        next.tls_config = tls_cfg;
        return next;
    }

    pub fn getSocketAddr(): DnsAddr {
        return _.socket_addr;
    }

    pub fn getProtocol(): Protocol {
        return _.protocol;
    }

    pub fn isTrustNegativeResponses(): bool {
        return _.trust_negative_responses;
    }

    pub fn isDatagram(): bool {
        return _.protocol.isDatagram();
    }

    pub fn isStream(): bool {
        return _.protocol.isStream();
    }

    pub fn isEncrypted(): bool {
        return _.protocol.isEncrypted();
    }

    pub fn equals(other: NameServerConfig): bool {
        if (!_.socket_addr.equals(other.socket_addr)
            || _.protocol != other.protocol
            || _.trust_negative_responses != other.trust_negative_responses)
        {
            return false;
        }
        if (_.tls_dns_name_len != other.tls_dns_name_len) {
            return false;
        }
        if (_.tls_dns_name_len > 0
            && !bytesEq(
                _.tls_dns_name_buf[0.._.tls_dns_name_len],
                other.tls_dns_name_buf[0..other.tls_dns_name_len],
            ))
        {
            return false;
        }
        if (a := _.bind_addr) {
            if (b := other.bind_addr) {
                if (!a.equals(b)) {
                    return false;
                }
            } else {
                return false;
            }
        } else if (other.bind_addr != null) {
            return false;
        }
        return true;
    }

    /// Format as `<protocol>:[<tls_dns_name>@]<socket_addr>` matching upstream `Display`.
    pub fn formatInto(dst: []u8): ResolveErr![]const u8 {
        if (dst.len < 64) {
            return ResolveErr.BufferTooSmall;
        }
        let pos: usize = 0;
        pos = fmtStrInto(dst, pos, _.protocol.asStr());
        pos = fmtStrInto(dst, pos, ":");
        if (sni := _.tlsDnsName()) {
            pos = fmtStrInto(dst, pos, sni);
            pos = fmtStrInto(dst, pos, "@");
        }
        let addr_buf: [64]u8 = [0; 64];
        const addr_str = _.socket_addr.formatInto(addr_buf[0..]) catch {
            return ResolveErr.BufferTooSmall;
        };
        pos = fmtStrInto(dst, pos, addr_str);
        return dst[0..pos];
    }
}

// ============================================================================
// NameServerConfigGroup
// ============================================================================

/// A collection of `NameServerConfig` entries with optional shared `TlsClientConfig`.
pub struct NameServerConfigGroup {
    servers: std.ArrayListUnmanaged(NameServerConfig) = std.ArrayListUnmanaged(NameServerConfig).empty;
    tls_config: TlsClientConfig? = null;

    pub static fn init(): NameServerConfigGroup {
        return NameServerConfigGroup {};
    }

    pub static fn withCapacity(alloc: std.mem.Allocator, cap: usize): ResolveErr!NameServerConfigGroup {
        let g = NameServerConfigGroup {};
        g.servers.ensureTotalCapacity(alloc, cap) catch {
            return ResolveErr.OutOfMemory;
        };
        return g;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.servers.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): ResolveErr!NameServerConfigGroup {
        let out = NameServerConfigGroup.withCapacity(alloc, _.servers.items.len)?;
        out.tls_config = _.tls_config;
        let i: usize = 0;
        while (i < _.servers.items.len) {
            out.servers.append(alloc, _.servers.items[i]) catch {
                out.deinit(alloc);
                return ResolveErr.OutOfMemory;
            };
            i += 1;
        }
        return out;
    }

    pub fn push(*_, alloc: std.mem.Allocator, cfg: NameServerConfig): ResolveErr!void {
        _.servers.append(alloc, cfg) catch {
            return ResolveErr.OutOfMemory;
        };
    }

    pub fn slice(): []const NameServerConfig {
        return _.servers.items;
    }

    pub fn len(): usize {
        return _.servers.items.len;
    }

    pub fn isEmpty(): bool {
        return _.servers.items.len == 0;
    }

    pub fn clear(*_) {
        _.servers.clearRetainingCapacity();
    }

    /// Create UDP + TCP `NameServerConfig` pairs for each IP address at `port`.
    pub static fn fromIpsClear(
        alloc: std.mem.Allocator,
        addrs: []const DnsAddr,
        port: u16,
        trust_negative_responses: bool,
    ): ResolveErr!NameServerConfigGroup {
        let g = NameServerConfigGroup.withCapacity(alloc, addrs.len * 2)?;
        let i: usize = 0;
        while (i < addrs.len) {
            let addr = addrs[i];
            addr.setPort(port);
            let udp_cfg = NameServerConfig.init(addr, Protocol.Udp);
            udp_cfg.trust_negative_responses = trust_negative_responses;
            let tcp_cfg = NameServerConfig.init(addr, Protocol.Tcp);
            tcp_cfg.trust_negative_responses = trust_negative_responses;
            g.push(alloc, udp_cfg) catch {
                g.deinit(alloc);
                return ResolveErr.OutOfMemory;
            };
            g.push(alloc, tcp_cfg) catch {
                g.deinit(alloc);
                return ResolveErr.OutOfMemory;
            };
            i += 1;
        }
        return g;
    }

    /// Create encrypted `NameServerConfig` entries for each IP address at `port`.
    pub static fn fromIpsEncrypted(
        alloc: std.mem.Allocator,
        addrs: []const DnsAddr,
        port: u16,
        tls_dns_name: []const u8,
        protocol: Protocol,
        trust_negative_responses: bool,
    ): ResolveErr!NameServerConfigGroup {
        if (!protocol.isEncrypted()) {
            return ResolveErr.InvalidConfig;
        }
        let g = NameServerConfigGroup.withCapacity(alloc, addrs.len)?;
        let i: usize = 0;
        while (i < addrs.len) {
            let addr = addrs[i];
            addr.setPort(port);
            const cfg = NameServerConfig.encrypted(
                addr,
                protocol,
                tls_dns_name,
                trust_negative_responses,
            );
            g.push(alloc, cfg) catch {
                g.deinit(alloc);
                return ResolveErr.OutOfMemory;
            };
            i += 1;
        }
        return g;
    }

    pub static fn fromIpsTls(
        alloc: std.mem.Allocator,
        addrs: []const DnsAddr,
        port: u16,
        tls_dns_name: []const u8,
        trust_negative_responses: bool,
    ): ResolveErr!NameServerConfigGroup {
        return NameServerConfigGroup.fromIpsEncrypted(
            alloc,
            addrs,
            port,
            tls_dns_name,
            Protocol.Tls,
            trust_negative_responses,
        );
    }

    pub static fn fromIpsHttps(
        alloc: std.mem.Allocator,
        addrs: []const DnsAddr,
        port: u16,
        tls_dns_name: []const u8,
        trust_negative_responses: bool,
    ): ResolveErr!NameServerConfigGroup {
        return NameServerConfigGroup.fromIpsEncrypted(
            alloc,
            addrs,
            port,
            tls_dns_name,
            Protocol.Https,
            trust_negative_responses,
        );
    }

    pub static fn fromIpsQuic(
        alloc: std.mem.Allocator,
        addrs: []const DnsAddr,
        port: u16,
        tls_dns_name: []const u8,
        trust_negative_responses: bool,
    ): ResolveErr!NameServerConfigGroup {
        return NameServerConfigGroup.fromIpsEncrypted(
            alloc,
            addrs,
            port,
            tls_dns_name,
            Protocol.Quic,
            trust_negative_responses,
        );
    }

    // --- Public DNS provider presets ---

    pub static fn google(alloc: std.mem.Allocator): ResolveErr!NameServerConfigGroup {
        const addrs = googleAddrs(DNS_PORT_UDP);
        return NameServerConfigGroup.fromIpsClear(alloc, addrs[0..4], DNS_PORT_UDP, true);
    }

    pub static fn googleTls(alloc: std.mem.Allocator): ResolveErr!NameServerConfigGroup {
        const addrs = googleAddrs(DNS_PORT_TLS);
        return NameServerConfigGroup.fromIpsTls(alloc, addrs[0..4], DNS_PORT_TLS, "dns.google", true);
    }

    pub static fn googleHttps(alloc: std.mem.Allocator): ResolveErr!NameServerConfigGroup {
        const addrs = googleAddrs(DNS_PORT_HTTPS);
        return NameServerConfigGroup.fromIpsHttps(alloc, addrs[0..4], DNS_PORT_HTTPS, "dns.google", true);
    }

    pub static fn cloudflare(alloc: std.mem.Allocator): ResolveErr!NameServerConfigGroup {
        const addrs = cloudflareAddrs(DNS_PORT_UDP);
        return NameServerConfigGroup.fromIpsClear(alloc, addrs[0..4], DNS_PORT_UDP, true);
    }

    pub static fn cloudflareTls(alloc: std.mem.Allocator): ResolveErr!NameServerConfigGroup {
        const addrs = cloudflareAddrs(DNS_PORT_TLS);
        return NameServerConfigGroup.fromIpsTls(
            alloc,
            addrs[0..4],
            DNS_PORT_TLS,
            "cloudflare-dns.com",
            true,
        );
    }

    pub static fn cloudflareHttps(alloc: std.mem.Allocator): ResolveErr!NameServerConfigGroup {
        const addrs = cloudflareAddrs(DNS_PORT_HTTPS);
        return NameServerConfigGroup.fromIpsHttps(
            alloc,
            addrs[0..4],
            DNS_PORT_HTTPS,
            "cloudflare-dns.com",
            true,
        );
    }

    pub static fn quad9(alloc: std.mem.Allocator): ResolveErr!NameServerConfigGroup {
        const addrs = quad9Addrs(DNS_PORT_UDP);
        return NameServerConfigGroup.fromIpsClear(alloc, addrs[0..4], DNS_PORT_UDP, true);
    }

    pub static fn quad9Tls(alloc: std.mem.Allocator): ResolveErr!NameServerConfigGroup {
        const addrs = quad9Addrs(DNS_PORT_TLS);
        return NameServerConfigGroup.fromIpsTls(
            alloc,
            addrs[0..4],
            DNS_PORT_TLS,
            "dns.quad9.net",
            true,
        );
    }

    pub static fn quad9Https(alloc: std.mem.Allocator): ResolveErr!NameServerConfigGroup {
        const addrs = quad9Addrs(DNS_PORT_HTTPS);
        return NameServerConfigGroup.fromIpsHttps(
            alloc,
            addrs[0..4],
            DNS_PORT_HTTPS,
            "dns.quad9.net",
            true,
        );
    }

    /// Append all servers from `other` into this group.
    pub fn merge(*_, alloc: std.mem.Allocator, other: *const NameServerConfigGroup): ResolveErr!void {
        const items = other.servers.items;
        let i: usize = 0;
        while (i < items.len) {
            _.push(alloc, items[i])?;
            i += 1;
        }
    }

    /// Set client bind address on every server in this group.
    pub fn setBindAddr(*_, bind_addr: DnsAddr?) {
        let i: usize = 0;
        while (i < _.servers.items.len) {
            _.servers.items[i].bind_addr = bind_addr;
            i += 1;
        }
    }

    /// Attach a `TlsClientConfig` to this group and all its servers.
    pub fn setTlsConfig(*_, tls_cfg: TlsClientConfig?) {
        _.tls_config = tls_cfg;
        let i: usize = 0;
        while (i < _.servers.items.len) {
            _.servers.items[i].tls_config = tls_cfg;
            i += 1;
        }
    }

    pub fn equals(other: *const NameServerConfigGroup): bool {
        if (_.servers.items.len != other.servers.items.len) {
            return false;
        }
        let i: usize = 0;
        while (i < _.servers.items.len) {
            if (!_.servers.items[i].equals(other.servers.items[i])) {
                return false;
            }
            i += 1;
        }
        return true;
    }
}

// ============================================================================
// ResolverOpts
// ============================================================================

/// Behavioral options for `Resolver` / `AsyncResolver` (matching `resolv.conf(5)` defaults).
@[Copy, Clone, Debug]
pub struct ResolverOpts {
    /// Threshold of dots before a name is queried directly as an FQDN (default 1).
    ndots: usize = DEFAULT_NDOTS;
    /// Request timeout in milliseconds (default 5000 ms).
    timeout_ms: u64 = DEFAULT_TIMEOUT_MS;
    /// Number of retry attempts after lookup failure (default 2).
    attempts: usize = DEFAULT_ATTEMPTS;
    /// Rotate through resource records in a multi-record response (default false).
    rotate: bool = false;
    /// Validate names in responses (default true).
    check_names: bool = true;
    /// Enable EDNS0 extension records (default false).
    edns0: bool = false;
    /// Enable DNSSEC signature/chain validation (default false).
    validate: bool = false;
    /// Dual-stack IP lookup strategy (default `Ipv4thenIpv6`).
    ip_strategy: LookupIpStrategy = LookupIpStrategy.Ipv4thenIpv6;
    /// Maximum number of entries in the DNS LRU cache (default 32).
    cache_size: usize = DEFAULT_RESOLVER_CACHE_SIZE;
    /// Check `/etc/hosts` before issuing DNS queries (default true).
    use_hosts_file: bool = true;
    /// Optional minimum TTL in seconds for positive responses.
    positive_min_ttl_secs: u32? = null;
    /// Optional minimum TTL in seconds for negative responses.
    negative_min_ttl_secs: u32? = null;
    /// Optional maximum TTL in seconds for positive responses.
    positive_max_ttl_secs: u32? = null;
    /// Optional maximum TTL in seconds for negative responses.
    negative_max_ttl_secs: u32? = null;
    /// Number of concurrent upstream requests per query (default 2).
    num_concurrent_reqs: usize = DEFAULT_NUM_CONCURRENT_REQS;
    /// Preserve intermediate CNAME records in lookup results (default true).
    preserve_intermediates: bool = true;
    /// Retry queries over TCP if they fail over UDP (default false).
    try_tcp_on_error: bool = false;
    /// Ordering strategy for upstream name servers (default `QueryStatistics`).
    server_ordering_strategy: ServerOrderingStrategy = ServerOrderingStrategy.QueryStatistics;
    /// Set the RD (Recursion Desired) header flag on outgoing queries (default true).
    recursion_desired: bool = true;
    /// Set the AD (Authentic Data) header flag on outgoing queries (default false).
    authentic_data: bool = false;
    /// Shuffle DNS servers before each query (default false).
    shuffle_dns_servers: bool = false;

    pub static fn default(): ResolverOpts {
        return ResolverOpts {};
    }

    pub fn withNdots(ndots: usize): ResolverOpts {
        let next = _;
        next.ndots = ndots;
        return next;
    }

    pub fn withTimeoutMs(timeout_ms: u64): ResolverOpts {
        let next = _;
        next.timeout_ms = timeout_ms;
        return next;
    }

    pub fn withAttempts(attempts: usize): ResolverOpts {
        let next = _;
        next.attempts = attempts;
        return next;
    }

    pub fn withIpStrategy(strategy: LookupIpStrategy): ResolverOpts {
        let next = _;
        next.ip_strategy = strategy;
        return next;
    }

    pub fn withCacheSize(cache_size: usize): ResolverOpts {
        let next = _;
        next.cache_size = cache_size;
        return next;
    }

    pub fn withUseHostsFile(use_hosts: bool): ResolverOpts {
        let next = _;
        next.use_hosts_file = use_hosts;
        return next;
    }

    pub fn withValidate(validate: bool): ResolverOpts {
        let next = _;
        next.validate = validate;
        return next;
    }

    pub fn withEdns0(edns0: bool): ResolverOpts {
        let next = _;
        next.edns0 = edns0;
        return next;
    }

    pub fn withTryTcpOnError(try_tcp: bool): ResolverOpts {
        let next = _;
        next.try_tcp_on_error = try_tcp;
        return next;
    }

    pub fn withServerOrdering(strategy: ServerOrderingStrategy): ResolverOpts {
        let next = _;
        next.server_ordering_strategy = strategy;
        return next;
    }

    pub fn equals(other: ResolverOpts): bool {
        return _.ndots == other.ndots
            && _.timeout_ms == other.timeout_ms
            && _.attempts == other.attempts
            && _.rotate == other.rotate
            && _.check_names == other.check_names
            && _.edns0 == other.edns0
            && _.validate == other.validate
            && _.ip_strategy == other.ip_strategy
            && _.cache_size == other.cache_size
            && _.use_hosts_file == other.use_hosts_file
            && _.positive_min_ttl_secs == other.positive_min_ttl_secs
            && _.negative_min_ttl_secs == other.negative_min_ttl_secs
            && _.positive_max_ttl_secs == other.positive_max_ttl_secs
            && _.negative_max_ttl_secs == other.negative_max_ttl_secs
            && _.num_concurrent_reqs == other.num_concurrent_reqs
            && _.preserve_intermediates == other.preserve_intermediates
            && _.try_tcp_on_error == other.try_tcp_on_error
            && _.server_ordering_strategy == other.server_ordering_strategy
            && _.recursion_desired == other.recursion_desired
            && _.authentic_data == other.authentic_data
            && _.shuffle_dns_servers == other.shuffle_dns_servers;
    }
}

// ============================================================================
// ResolverConfig
// ============================================================================

/// Configuration for the upstream name servers, local domain, and search list.
pub struct ResolverConfig {
    domain: Name? = null;
    search: std.ArrayListUnmanaged(Name) = std.ArrayListUnmanaged(Name).empty;
    name_servers: NameServerConfigGroup = NameServerConfigGroup.init();

    pub static fn init(): ResolverConfig {
        return ResolverConfig {};
    }

    pub static fn default(alloc: std.mem.Allocator): ResolveErr!ResolverConfig {
        return ResolverConfig.google(alloc);
    }

    pub static fn google(alloc: std.mem.Allocator): ResolveErr!ResolverConfig {
        const ns = NameServerConfigGroup.google(alloc)?;
        return ResolverConfig {
            domain: null,
            search: std.ArrayListUnmanaged(Name).empty,
            name_servers: ns,
        };
    }

    pub static fn googleTls(alloc: std.mem.Allocator): ResolveErr!ResolverConfig {
        const ns = NameServerConfigGroup.googleTls(alloc)?;
        return ResolverConfig {
            domain: null,
            search: std.ArrayListUnmanaged(Name).empty,
            name_servers: ns,
        };
    }

    pub static fn googleHttps(alloc: std.mem.Allocator): ResolveErr!ResolverConfig {
        const ns = NameServerConfigGroup.googleHttps(alloc)?;
        return ResolverConfig {
            domain: null,
            search: std.ArrayListUnmanaged(Name).empty,
            name_servers: ns,
        };
    }

    pub static fn cloudflare(alloc: std.mem.Allocator): ResolveErr!ResolverConfig {
        const ns = NameServerConfigGroup.cloudflare(alloc)?;
        return ResolverConfig {
            domain: null,
            search: std.ArrayListUnmanaged(Name).empty,
            name_servers: ns,
        };
    }

    pub static fn cloudflareTls(alloc: std.mem.Allocator): ResolveErr!ResolverConfig {
        const ns = NameServerConfigGroup.cloudflareTls(alloc)?;
        return ResolverConfig {
            domain: null,
            search: std.ArrayListUnmanaged(Name).empty,
            name_servers: ns,
        };
    }

    pub static fn cloudflareHttps(alloc: std.mem.Allocator): ResolveErr!ResolverConfig {
        const ns = NameServerConfigGroup.cloudflareHttps(alloc)?;
        return ResolverConfig {
            domain: null,
            search: std.ArrayListUnmanaged(Name).empty,
            name_servers: ns,
        };
    }

    pub static fn quad9(alloc: std.mem.Allocator): ResolveErr!ResolverConfig {
        const ns = NameServerConfigGroup.quad9(alloc)?;
        return ResolverConfig {
            domain: null,
            search: std.ArrayListUnmanaged(Name).empty,
            name_servers: ns,
        };
    }

    pub static fn quad9Tls(alloc: std.mem.Allocator): ResolveErr!ResolverConfig {
        const ns = NameServerConfigGroup.quad9Tls(alloc)?;
        return ResolverConfig {
            domain: null,
            search: std.ArrayListUnmanaged(Name).empty,
            name_servers: ns,
        };
    }

    pub static fn quad9Https(alloc: std.mem.Allocator): ResolveErr!ResolverConfig {
        const ns = NameServerConfigGroup.quad9Https(alloc)?;
        return ResolverConfig {
            domain: null,
            search: std.ArrayListUnmanaged(Name).empty,
            name_servers: ns,
        };
    }

    pub static fn fromParts(
        alloc: std.mem.Allocator,
        domain: Name?,
        search_domains: []const Name,
        name_servers: NameServerConfigGroup,
    ): ResolveErr!ResolverConfig {
        let search_list = std.ArrayListUnmanaged(Name).empty;
        let i: usize = 0;
        while (i < search_domains.len) {
            search_list.append(alloc, search_domains[i]) catch {
                search_list.deinit(alloc);
                return ResolveErr.OutOfMemory;
            };
            i += 1;
        }
        return ResolverConfig {
            domain: domain,
            search: search_list,
            name_servers: name_servers,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.search.deinit(alloc);
        _.name_servers.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): ResolveErr!ResolverConfig {
        let cloned_ns = _.name_servers.clone(alloc)?;
        let cloned_search = std.ArrayListUnmanaged(Name).empty;
        let i: usize = 0;
        while (i < _.search.items.len) {
            cloned_search.append(alloc, _.search.items[i]) catch {
                cloned_search.deinit(alloc);
                cloned_ns.deinit(alloc);
                return ResolveErr.OutOfMemory;
            };
            i += 1;
        }
        return ResolverConfig {
            domain: _.domain,
            search: cloned_search,
            name_servers: cloned_ns,
        };
    }

    pub fn getDomain(): Name? {
        return _.domain;
    }

    /// Set the local domain and reset the search list to `[domain]`, matching upstream `set_domain`.
    pub fn setDomain(*_, alloc: std.mem.Allocator, domain: Name): ResolveErr!void {
        _.domain = domain;
        _.search.clearRetainingCapacity();
        _.search.append(alloc, domain) catch {
            return ResolveErr.OutOfMemory;
        };
    }

    pub fn searchSlice(): []const Name {
        return _.search.items;
    }

    pub fn addSearch(*_, alloc: std.mem.Allocator, search_domain: Name): ResolveErr!void {
        _.search.append(alloc, search_domain) catch {
            return ResolveErr.OutOfMemory;
        };
    }

    pub fn addNameServer(*_, alloc: std.mem.Allocator, ns: NameServerConfig): ResolveErr!void {
        _.name_servers.push(alloc, ns)?;
    }

    pub fn nameServersSlice(): []const NameServerConfig {
        return _.name_servers.slice();
    }

    pub fn getTlsClientConfig(): TlsClientConfig? {
        return _.name_servers.tls_config;
    }

    pub fn setTlsClientConfig(*_, tls_cfg: TlsClientConfig?) {
        _.name_servers.setTlsConfig(tls_cfg);
    }

    pub fn equals(other: *const ResolverConfig): bool {
        if (a := _.domain) {
            if (b := other.domain) {
                if (!a.eqIgnoreCase(b)) {
                    return false;
                }
            } else {
                return false;
            }
        } else if (other.domain != null) {
            return false;
        }
        if (_.search.items.len != other.search.items.len) {
            return false;
        }
        let i: usize = 0;
        while (i < _.search.items.len) {
            if (!_.search.items[i].eqIgnoreCase(other.search.items[i])) {
                return false;
            }
            i += 1;
        }
        return _.name_servers.equals(&other.name_servers);
    }
}
