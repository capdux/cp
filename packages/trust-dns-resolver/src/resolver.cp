// High-level stub DNS resolvers: AsyncResolver and synchronous Resolver facade
// Mirrors trust-dns-resolver::async_resolver and trust-dns-resolver::resolver.

const std = @import("std");
import {
    Name,
    DNSClass,
    RecordType,
    RData,
    Record,
    Query,
    A,
    AAAA,
} from "trust-dns-proto";
import {
    ResolveErr,
    ResolveError,
    ResolveErrorKind,
} from "./error.cp";
import {
    LookupIpStrategy,
    ResolverConfig,
    ResolverOpts,
} from "./config.cp";
import {
    IpAddress,
    Lookup,
    LookupIp,
    Ipv4Lookup,
    Ipv6Lookup,
    ReverseLookup,
    MxLookup,
    TxtLookup,
    SrvLookup,
    SoaLookup,
    NsLookup,
    TlsaLookup,
    CaaLookup,
    NaptrLookup,
    MAX_TTL,
    MAX_TTL_MS,
} from "./lookup.cp";
import { LruCacheStats } from "./dns_lru.cp";
import { Hosts } from "./hosts.cp";
import {
    MockUpstreamTable,
    NameServerPool,
} from "./name_server.cp";
import {
    SystemConfResult,
    readSystemConf,
    parseResolvConf,
    parseNameRelaxed,
} from "./system_conf.cp";
import {
    LookupOutcome,
    LookupIpOutcome,
    DnsSdTxtData,
    CachingClient,
} from "./caching_client.cp";

// ============================================================================
// Search Domain Expansion (ndots + domain + search list)
// ============================================================================

/// Count the number of internal dots in an ASCII hostname (excluding a trailing root dot).
pub fn countHostnameDots(host: []const u8): usize {
    let end: usize = host.len;
    while (end > 0 && host[end - 1] == '.') {
        end -= 1;
    }
    let dots: usize = 0;
    let i: usize = 0;
    while (i < end) {
        if (host[i] == '.') {
            dots += 1;
        }
        i += 1;
    }
    return dots;
}

/// Ordered candidate FQDN list produced by `buildSearchNames`.
pub struct SearchNameList {
    names: std.ArrayListUnmanaged(Name) = std.ArrayListUnmanaged(Name).empty;

    pub static fn init(): SearchNameList {
        return SearchNameList {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.names.deinit(alloc);
    }

    pub fn len(): usize {
        return _.names.items.len;
    }

    pub fn isEmpty(): bool {
        return _.names.items.len == 0;
    }

    pub fn slice(): []const Name {
        return _.names.items;
    }

    pub fn pushUnique(*_, alloc: std.mem.Allocator, name: Name): ResolveErr!void {
        let fqdn = name;
        fqdn.setFqdn(true);
        let i: usize = 0;
        while (i < _.names.items.len) {
            if (_.names.items[i].eqIgnoreCase(fqdn)) {
                return;
            }
            i += 1;
        }
        _.names.append(alloc, fqdn) catch {
            return ResolveErr.OutOfMemory;
        };
    }
}

/// Build the ordered list of candidate FQDNs to try for `host_str` given `config` and `opts.ndots`:
/// - If `host_str` already ends with `.`, only that FQDN is returned.
/// - If `dots >= opts.ndots`, the bare FQDN is tried first, then `domain` / `search` suffixes.
/// - If `dots < opts.ndots`, `domain` / `search` suffixes are tried first, then the bare FQDN.
pub fn buildSearchNames(
    alloc: std.mem.Allocator,
    host_str: []const u8,
    config: *const ResolverConfig,
    opts: ResolverOpts,
): ResolveErr!SearchNameList {
    let out = SearchNameList.init();
    errdefer out.deinit(alloc);

    if (host_str.len == 0) {
        return ResolveErr.InvalidName;
    }

    const base_name = parseNameRelaxed(host_str) orelse return ResolveErr.InvalidName;
    const is_explicit_fqdn = host_str[host_str.len - 1] == '.';
    if (is_explicit_fqdn) {
        out.pushUnique(alloc, base_name)?;
        return out;
    }

    const dots = countHostnameDots(host_str);
    const try_bare_first = dots >= opts.ndots;

    if (try_bare_first) {
        out.pushUnique(alloc, base_name)?;
    }

    // Append `domain` suffix if configured.
    if (dom := config.getDomain()) {
        if (combined := base_name.appendDomain(dom) catch null) {
            out.pushUnique(alloc, combined)?;
        }
    }

    // Append each `search` suffix in order.
    const searches = config.searchSlice();
    let i: usize = 0;
    while (i < searches.len) {
        if (combined := base_name.appendDomain(searches[i]) catch null) {
            out.pushUnique(alloc, combined)?;
        }
        i += 1;
    }

    if (!try_bare_first) {
        out.pushUnique(alloc, base_name)?;
    }

    return out;
}

/// Construct a synthetic `LookupIp` directly from a literal `IpAddress` without network I/O.
pub fn lookupIpFromLiteral(
    alloc: std.mem.Allocator,
    ip: IpAddress,
    now_ms: u64,
): ResolveErr!LookupIp {
    const qname = Name.root();
    const rtype = ip.toRecordType();
    const rdata = ip.toRData();
    const q = Query.query(qname, rtype);
    const rec = Record.fromRdata(qname, MAX_TTL, rdata);
    let recs: [1]Record = [rec];
    const lookup = Lookup.newWithDeadline(alloc, q, recs[0..1], now_ms + MAX_TTL_MS)?;
    return LookupIp.fromLookup(lookup);
}

// ============================================================================
// AsyncResolver (mirrors src/async_resolver.rs)
// ============================================================================

/// Full-featured stub DNS resolver supporting:
/// - `/etc/hosts` static overrides (`opts.use_hosts_file`)
/// - IP literal short-circuiting (`lookupIp("127.0.0.1")` / `"::1"`)
/// - `ndots` + `domain` + `search` suffix expansion
/// - Positive & negative TTL-clamped `DnsLru` caching
/// - SRTT-ranked `NameServerPool` with UDP/TCP failover & retries
/// - All typed record lookups (A, AAAA, PTR, MX, TXT, SRV, SOA, NS, TLSA, CAA, NAPTR, DNS-SD)
pub struct AsyncResolver {
    config: ResolverConfig;
    opts: ResolverOpts = ResolverOpts.default();
    client: CachingClient;
    hosts: Hosts? = null;
    clock_ms: u64 = 1000;
    last_error: ResolveError? = null;

    /// Create a new `AsyncResolver` from explicit `ResolverConfig` and `ResolverOpts`.
    pub static fn new(
        alloc: std.mem.Allocator,
        config: ResolverConfig,
        opts: ResolverOpts,
    ): ResolveErr!AsyncResolver {
        let client = CachingClient.fromConfig(alloc, &config, opts)?;
        const hosts_val: Hosts? = if (opts.use_hosts_file) Hosts.fromSystemFile(alloc) else null;
        return AsyncResolver {
            config: config,
            opts: opts,
            client: client,
            hosts: hosts_val,
            clock_ms: 1000,
            last_error: null,
        };
    }

    /// Create a new `AsyncResolver` with default Google DNS config and default options.
    pub static fn default(alloc: std.mem.Allocator): ResolveErr!AsyncResolver {
        const cfg = ResolverConfig.default(alloc)?;
        return AsyncResolver.new(alloc, cfg, ResolverOpts.default());
    }

    /// Create a new `AsyncResolver` configured from the host system's `/etc/resolv.conf`.
    pub static fn fromSystemConf(alloc: std.mem.Allocator): ResolveErr!AsyncResolver {
        let sys = readSystemConf(alloc)?;
        const cfg = sys.config.clone(alloc) catch |e| {
            sys.deinit(alloc);
            return e;
        };
        const opts = sys.opts;
        sys.deinit(alloc);
        return AsyncResolver.new(alloc, cfg, opts);
    }

    /// Create a new `AsyncResolver` from in-memory `resolv.conf` and optional `hosts` text
    /// (deterministic, zero-filesystem constructor ideal for testing and sandboxed environments).
    pub static fn fromResolvConfData(
        alloc: std.mem.Allocator,
        resolv_data: []const u8,
        hosts_data: ([]const u8)?,
    ): ResolveErr!AsyncResolver {
        let sys = parseResolvConf(alloc, resolv_data)?;
        const cfg = sys.config.clone(alloc) catch |e| {
            sys.deinit(alloc);
            return e;
        };
        let opts = sys.opts;
        sys.deinit(alloc);
        opts.use_hosts_file = hosts_data != null;
        let res = AsyncResolver.new(alloc, cfg, opts)?;
        errdefer res.deinit(alloc);
        if (hdata := hosts_data) {
            const parsed_hosts = Hosts.parseHostsConf(alloc, hdata)?;
            res.setHosts(alloc, parsed_hosts);
        }
        return res;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.client.deinit(alloc);
        _.config.deinit(alloc);
        if (_.hosts != null) {
            _.hosts.?.deinit(alloc);
            _.hosts = null;
        }
        if (_.last_error != null) {
            _.last_error.?.deinit(alloc);
            _.last_error = null;
        }
    }

    // --- Accessors & Runtime Controls ---

    pub fn configRef(*_): *const ResolverConfig {
        return &_.config;
    }

    pub fn options(): ResolverOpts {
        return _.opts;
    }

    pub fn clientMut(*_): *CachingClient {
        return &_.client;
    }

    pub fn clientRef(*_): *const CachingClient {
        return &_.client;
    }

    pub fn poolMut(*_): *NameServerPool {
        return _.client.poolMut();
    }

    pub fn backendMut(*_): *MockUpstreamTable {
        return _.client.backendMut();
    }

    pub fn cacheStats(): LruCacheStats {
        return _.client.cacheStats();
    }

    pub fn clearCache(*_, alloc: std.mem.Allocator) {
        _.client.clearCache(alloc);
    }

    pub fn setClockMs(*_, now_ms: u64) {
        _.clock_ms = now_ms;
    }

    pub fn advanceClockMs(*_, delta_ms: u64) {
        _.clock_ms += delta_ms;
    }

    pub fn nowMs(): u64 {
        return _.clock_ms;
    }

    pub fn setHosts(*_, alloc: std.mem.Allocator, hosts: Hosts?) {
        if (_.hosts != null) {
            _.hosts.?.deinit(alloc);
        }
        _.hosts = hosts;
    }

    pub fn hostsRef(*_): (*const Hosts)? {
        if (_.hosts != null) {
            return &_.hosts.?;
        }
        return null;
    }

    pub fn lastErrorRef(*_): (*const ResolveError)? {
        if (_.last_error != null) {
            return &_.last_error.?;
        }
        return null;
    }

    fn setLastError(*_, alloc: std.mem.Allocator, err: ResolveError) {
        if (_.last_error != null) {
            _.last_error.?.deinit(alloc);
        }
        _.last_error = err;
    }

    fn clearLastError(*_, alloc: std.mem.Allocator) {
        if (_.last_error != null) {
            _.last_error.?.deinit(alloc);
            _.last_error = null;
        }
    }

    // --- Hosts File Helper ---

    fn tryHostsLookup(
        *_,
        alloc: std.mem.Allocator,
        query: Query,
    ): ResolveErr!Lookup? {
        if (!_.opts.use_hosts_file) {
            return null;
        }
        if (_.hosts != null) {
            const hit_opt: Lookup? = _.hosts.?.lookupStaticHost(alloc, query) catch |e| return e;
            return hit_opt;
        }
        return null;
    }

    fn tryHostsLookupIp(
        *_,
        alloc: std.mem.Allocator,
        name: Name,
        strategy: LookupIpStrategy,
    ): ResolveErr!LookupIp? {
        if (!_.opts.use_hosts_file || _.hosts == null) {
            return null;
        }
        const q4 = Query.query(name, RecordType.A);
        const q6 = Query.query(name, RecordType.AAAA);

        switch (strategy) {
            .Ipv4Only => {
                const l4_opt: Lookup? = _.hosts.?.lookupStaticHost(alloc, q4) catch |e| return e;
                if (l4 := l4_opt) {
                    return LookupIp.fromLookup(l4);
                }
                return null;
            },
            .Ipv6Only => {
                const l6_opt: Lookup? = _.hosts.?.lookupStaticHost(alloc, q6) catch |e| return e;
                if (l6 := l6_opt) {
                    return LookupIp.fromLookup(l6);
                }
                return null;
            },
            .Ipv4thenIpv6 => {
                const l4_opt: Lookup? = _.hosts.?.lookupStaticHost(alloc, q4) catch |e| return e;
                if (l4 := l4_opt) {
                    return LookupIp.fromLookup(l4);
                }
                const l6_opt: Lookup? = _.hosts.?.lookupStaticHost(alloc, q6) catch |e| return e;
                if (l6 := l6_opt) {
                    return LookupIp.fromLookup(l6);
                }
                return null;
            },
            .Ipv6thenIpv4 => {
                const l6_opt: Lookup? = _.hosts.?.lookupStaticHost(alloc, q6) catch |e| return e;
                if (l6 := l6_opt) {
                    return LookupIp.fromLookup(l6);
                }
                const l4_opt: Lookup? = _.hosts.?.lookupStaticHost(alloc, q4) catch |e| return e;
                if (l4 := l4_opt) {
                    return LookupIp.fromLookup(l4);
                }
                return null;
            },
            .Ipv4AndIpv6 => {
                const l4_opt: Lookup? = _.hosts.?.lookupStaticHost(alloc, q4) catch |e| return e;
                const l6_opt: Lookup? = _.hosts.?.lookupStaticHost(alloc, q6) catch |e| return e;
                if (l4_val := l4_opt) {
                    if (l6_val := l6_opt) {
                        let l4 = l4_val;
                        let l6 = l6_val;
                        defer l4.deinit(alloc);
                        defer l6.deinit(alloc);
                        const merged = l4.append(alloc, &l6)?;
                        return LookupIp.fromLookup(merged);
                    }
                    return LookupIp.fromLookup(l4_val);
                }
                if (l6_val := l6_opt) {
                    return LookupIp.fromLookup(l6_val);
                }
                return null;
            },
        }
    }

    // --- Core Generic Lookup ---

    /// Generic lookup by hostname string and `RecordType`, applying `ndots` search expansion,
    /// `/etc/hosts` lookup (for A/AAAA/PTR), and `CachingClient` resolution.
    pub fn lookupWithOutcome(
        *_,
        alloc: std.mem.Allocator,
        host: []const u8,
        record_type: RecordType,
    ): ResolveErr!LookupOutcome {
        _.clearLastError(alloc);
        let candidates = buildSearchNames(alloc, host, &_.config, _.opts)?;
        defer candidates.deinit(alloc);

        let best_err: ResolveError? = null;
        const names = candidates.slice();
        let i: usize = 0;
        while (i < names.len) {
            const q = Query.query(names[i], record_type);

            // Check /etc/hosts first for A/AAAA/PTR queries.
            if (record_type.equals(RecordType.A)
                || record_type.equals(RecordType.AAAA)
                || record_type.equals(RecordType.PTR))
            {
                const h_opt: Lookup? = _.tryHostsLookup(alloc, q) catch |e| {
                    if (best_err != null) { best_err.?.deinit(alloc); }
                    return e;
                };
                if (hl := h_opt) {
                    if (best_err != null) { best_err.?.deinit(alloc); }
                    return LookupOutcome.ok(hl);
                }
            }

            let out = _.client.lookup(alloc, q, _.clock_ms) catch |e| {
                if (best_err != null) { best_err.?.deinit(alloc); }
                return e;
            };
            if (out.isOk()) {
                if (best_err != null) { best_err.?.deinit(alloc); }
                return out;
            }
            let err_opt: ResolveError? = out.takeError();
            if (err_opt != null) {
                if (best_err == null) {
                    best_err = err_opt;
                } else {
                    if (err_opt.?.cmpSpecificity(&best_err.?).isGreater()) {
                        best_err.?.deinit(alloc);
                        best_err = err_opt;
                    } else {
                        err_opt.?.deinit(alloc);
                    }
                }
            }
            out.deinit(alloc);
            i += 1;
        }

        if (e := best_err) {
            const stored_copy = e.clone(alloc) catch null;
            if (sc := stored_copy) {
                _.setLastError(alloc, sc);
            }
            return LookupOutcome.failure(e);
        }
        return LookupOutcome.failure(ResolveError.noConnections());
    }

    /// Generic lookup returning `ResolveErr!Lookup`.
    pub fn lookup(
        *_,
        alloc: std.mem.Allocator,
        host: []const u8,
        record_type: RecordType,
    ): ResolveErr!Lookup {
        let out = _.lookupWithOutcome(alloc, host, record_type)?;
        if (out.isOk()) {
            const l = out.takeLookup() orelse {
                out.deinit(alloc);
                return ResolveErr.NoRecordsFound;
            };
            out.deinit(alloc);
            return l;
        }
        const err_code = if (e := out.errorRef()) e.getKind().toResolveErr() else ResolveErr.NoRecordsFound;
        out.deinit(alloc);
        return err_code;
    }

    // --- IP Lookups (Dual-Stack Strategy + IP Literal + Hosts) ---

    /// Resolve `host` to IP addresses using `opts.ip_strategy` (returns rich `LookupIpOutcome`).
    pub fn lookupIpWithOutcome(
        *_,
        alloc: std.mem.Allocator,
        host: []const u8,
    ): ResolveErr!LookupIpOutcome {
        _.clearLastError(alloc);

        // 1. Short-circuit IP literals directly without querying DNS.
        if (lit_ip := IpAddress.parse(host)) {
            const lit_res = lookupIpFromLiteral(alloc, lit_ip, _.clock_ms)?;
            return LookupIpOutcome.ok(lit_res);
        }

        // 2. Expand search domains according to `ndots`.
        let candidates = buildSearchNames(alloc, host, &_.config, _.opts)?;
        defer candidates.deinit(alloc);

        let best_err: ResolveError? = null;
        const names = candidates.slice();
        let i: usize = 0;
        while (i < names.len) {
            // Check /etc/hosts first if enabled.
            const h_opt: LookupIp? = _.tryHostsLookupIp(alloc, names[i], _.opts.ip_strategy) catch |e| {
                if (best_err != null) { best_err.?.deinit(alloc); }
                return e;
            };
            if (hl := h_opt) {
                if (best_err != null) { best_err.?.deinit(alloc); }
                return LookupIpOutcome.ok(hl);
            }

            let out = _.client.lookupIp(alloc, names[i], _.opts.ip_strategy, _.clock_ms) catch |e| {
                if (best_err != null) { best_err.?.deinit(alloc); }
                return e;
            };
            if (out.isOk()) {
                if (best_err != null) { best_err.?.deinit(alloc); }
                return out;
            }
            let err_opt: ResolveError? = out.takeError();
            if (err_opt != null) {
                if (best_err == null) {
                    best_err = err_opt;
                } else {
                    if (err_opt.?.cmpSpecificity(&best_err.?).isGreater()) {
                        best_err.?.deinit(alloc);
                        best_err = err_opt;
                    } else {
                        err_opt.?.deinit(alloc);
                    }
                }
            }
            out.deinit(alloc);
            i += 1;
        }

        if (e := best_err) {
            const stored_copy = e.clone(alloc) catch null;
            if (sc := stored_copy) {
                _.setLastError(alloc, sc);
            }
            return LookupIpOutcome.failure(e);
        }
        return LookupIpOutcome.failure(ResolveError.noConnections());
    }

    /// Resolve `host` to IP addresses using `opts.ip_strategy`.
    pub fn lookupIp(
        *_,
        alloc: std.mem.Allocator,
        host: []const u8,
    ): ResolveErr!LookupIp {
        let out = _.lookupIpWithOutcome(alloc, host)?;
        if (out.isOk()) {
            const l = out.takeLookupIp() orelse {
                out.deinit(alloc);
                return ResolveErr.NoRecordsFound;
            };
            out.deinit(alloc);
            return l;
        }
        const err_code = if (e := out.errorRef()) e.getKind().toResolveErr() else ResolveErr.NoRecordsFound;
        out.deinit(alloc);
        return err_code;
    }

    /// Resolve IPv4 (`A`) records for `host`.
    pub fn ipv4Lookup(
        *_,
        alloc: std.mem.Allocator,
        host: []const u8,
    ): ResolveErr!Ipv4Lookup {
        const l = _.lookup(alloc, host, RecordType.A)?;
        return Ipv4Lookup.fromLookup(l);
    }

    /// Resolve IPv6 (`AAAA`) records for `host`.
    pub fn ipv6Lookup(
        *_,
        alloc: std.mem.Allocator,
        host: []const u8,
    ): ResolveErr!Ipv6Lookup {
        const l = _.lookup(alloc, host, RecordType.AAAA)?;
        return Ipv6Lookup.fromLookup(l);
    }

    /// Reverse DNS (`PTR`) lookup for an `IpAddress` (`in-addr.arpa.` / `ip6.arpa.`).
    pub fn reverseLookup(
        *_,
        alloc: std.mem.Allocator,
        ip: IpAddress,
    ): ResolveErr!ReverseLookup {
        const rev_name = ip.toReverseName();
        let buf: [260]u8 = [0; 260];
        const rev_str = rev_name.formatInto(buf[0..260]) catch {
            return ResolveErr.InvalidName;
        };
        const l = _.lookup(alloc, rev_str, RecordType.PTR)?;
        return ReverseLookup.fromLookup(l);
    }

    // --- Typed Record Lookups ---

    pub fn mxLookup(*_, alloc: std.mem.Allocator, host: []const u8): ResolveErr!MxLookup {
        const l = _.lookup(alloc, host, RecordType.MX)?;
        return MxLookup.fromLookup(l);
    }

    pub fn txtLookup(*_, alloc: std.mem.Allocator, host: []const u8): ResolveErr!TxtLookup {
        const l = _.lookup(alloc, host, RecordType.TXT)?;
        return TxtLookup.fromLookup(l);
    }

    pub fn srvLookup(*_, alloc: std.mem.Allocator, host: []const u8): ResolveErr!SrvLookup {
        const l = _.lookup(alloc, host, RecordType.SRV)?;
        return SrvLookup.fromLookup(l);
    }

    pub fn soaLookup(*_, alloc: std.mem.Allocator, host: []const u8): ResolveErr!SoaLookup {
        const l = _.lookup(alloc, host, RecordType.SOA)?;
        return SoaLookup.fromLookup(l);
    }

    pub fn nsLookup(*_, alloc: std.mem.Allocator, host: []const u8): ResolveErr!NsLookup {
        const l = _.lookup(alloc, host, RecordType.NS)?;
        return NsLookup.fromLookup(l);
    }

    pub fn tlsaLookup(*_, alloc: std.mem.Allocator, host: []const u8): ResolveErr!TlsaLookup {
        const l = _.lookup(alloc, host, RecordType.TLSA)?;
        return TlsaLookup.fromLookup(l);
    }

    pub fn caaLookup(*_, alloc: std.mem.Allocator, host: []const u8): ResolveErr!CaaLookup {
        const l = _.lookup(alloc, host, RecordType.CAA)?;
        return CaaLookup.fromLookup(l);
    }

    pub fn naptrLookup(*_, alloc: std.mem.Allocator, host: []const u8): ResolveErr!NaptrLookup {
        const l = _.lookup(alloc, host, RecordType.NAPTR)?;
        return NaptrLookup.fromLookup(l);
    }

    pub fn dnsSdTxtLookup(*_, alloc: std.mem.Allocator, host: []const u8): ResolveErr!DnsSdTxtData {
        let l = _.lookup(alloc, host, RecordType.TXT)?;
        defer l.deinit(alloc);
        return DnsSdTxtData.fromLookup(alloc, &l);
    }
}

// ============================================================================
// Synchronous Resolver Facade (mirrors src/resolver.rs)
// ============================================================================

/// Synchronous stub DNS resolver wrapping `AsyncResolver` (mirrors `trust_dns_resolver::Resolver`).
pub struct Resolver {
    inner: AsyncResolver;

    pub static fn new(
        alloc: std.mem.Allocator,
        config: ResolverConfig,
        opts: ResolverOpts,
    ): ResolveErr!Resolver {
        const inner = AsyncResolver.new(alloc, config, opts)?;
        return Resolver { inner: inner };
    }

    pub static fn default(alloc: std.mem.Allocator): ResolveErr!Resolver {
        const inner = AsyncResolver.default(alloc)?;
        return Resolver { inner: inner };
    }

    pub static fn fromSystemConf(alloc: std.mem.Allocator): ResolveErr!Resolver {
        const inner = AsyncResolver.fromSystemConf(alloc)?;
        return Resolver { inner: inner };
    }

    pub static fn fromResolvConfData(
        alloc: std.mem.Allocator,
        resolv_data: []const u8,
        hosts_data: ([]const u8)?,
    ): ResolveErr!Resolver {
        const inner = AsyncResolver.fromResolvConfData(alloc, resolv_data, hosts_data)?;
        return Resolver { inner: inner };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.inner.deinit(alloc);
    }

    pub fn asyncResolverMut(*_): *AsyncResolver {
        return &_.inner;
    }

    pub fn configRef(*_): *const ResolverConfig {
        return _.inner.configRef();
    }

    pub fn options(): ResolverOpts {
        return _.inner.options();
    }

    pub fn backendMut(*_): *MockUpstreamTable {
        return _.inner.backendMut();
    }

    pub fn cacheStats(): LruCacheStats {
        return _.inner.cacheStats();
    }

    pub fn clearCache(*_, alloc: std.mem.Allocator) {
        _.inner.clearCache(alloc);
    }

    pub fn setClockMs(*_, now_ms: u64) {
        _.inner.setClockMs(now_ms);
    }

    pub fn advanceClockMs(*_, delta_ms: u64) {
        _.inner.advanceClockMs(delta_ms);
    }

    pub fn nowMs(): u64 {
        return _.inner.nowMs();
    }

    pub fn setHosts(*_, alloc: std.mem.Allocator, hosts: Hosts?) {
        _.inner.setHosts(alloc, hosts);
    }

    pub fn lastErrorRef(*_): (*const ResolveError)? {
        return _.inner.lastErrorRef();
    }

    pub fn lookup(*_, alloc: std.mem.Allocator, host: []const u8, record_type: RecordType): ResolveErr!Lookup {
        return _.inner.lookup(alloc, host, record_type);
    }

    pub fn lookupIp(*_, alloc: std.mem.Allocator, host: []const u8): ResolveErr!LookupIp {
        return _.inner.lookupIp(alloc, host);
    }

    pub fn ipv4Lookup(*_, alloc: std.mem.Allocator, host: []const u8): ResolveErr!Ipv4Lookup {
        return _.inner.ipv4Lookup(alloc, host);
    }

    pub fn ipv6Lookup(*_, alloc: std.mem.Allocator, host: []const u8): ResolveErr!Ipv6Lookup {
        return _.inner.ipv6Lookup(alloc, host);
    }

    pub fn reverseLookup(*_, alloc: std.mem.Allocator, ip: IpAddress): ResolveErr!ReverseLookup {
        return _.inner.reverseLookup(alloc, ip);
    }

    pub fn mxLookup(*_, alloc: std.mem.Allocator, host: []const u8): ResolveErr!MxLookup {
        return _.inner.mxLookup(alloc, host);
    }

    pub fn txtLookup(*_, alloc: std.mem.Allocator, host: []const u8): ResolveErr!TxtLookup {
        return _.inner.txtLookup(alloc, host);
    }

    pub fn srvLookup(*_, alloc: std.mem.Allocator, host: []const u8): ResolveErr!SrvLookup {
        return _.inner.srvLookup(alloc, host);
    }

    pub fn soaLookup(*_, alloc: std.mem.Allocator, host: []const u8): ResolveErr!SoaLookup {
        return _.inner.soaLookup(alloc, host);
    }

    pub fn nsLookup(*_, alloc: std.mem.Allocator, host: []const u8): ResolveErr!NsLookup {
        return _.inner.nsLookup(alloc, host);
    }

    pub fn tlsaLookup(*_, alloc: std.mem.Allocator, host: []const u8): ResolveErr!TlsaLookup {
        return _.inner.tlsaLookup(alloc, host);
    }

    pub fn caaLookup(*_, alloc: std.mem.Allocator, host: []const u8): ResolveErr!CaaLookup {
        return _.inner.caaLookup(alloc, host);
    }

    pub fn naptrLookup(*_, alloc: std.mem.Allocator, host: []const u8): ResolveErr!NaptrLookup {
        return _.inner.naptrLookup(alloc, host);
    }

    pub fn dnsSdTxtLookup(*_, alloc: std.mem.Allocator, host: []const u8): ResolveErr!DnsSdTxtData {
        return _.inner.dnsSdTxtLookup(alloc, host);
    }
}
