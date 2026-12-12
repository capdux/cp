// Comprehensive integration & unit tests for trust-dns-resolver@0.23.2
const std = @import("std");
import { bytesEq } from "cap:bin";
import {
    Name,
    DNSClass,
    RecordType,
    RData,
    Record,
    Query,
    OpCode,
    ResponseCode,
    DnsMessage,
    DnsResponse,
    A,
    AAAA,
    CNAME,
    MX,
    TXT,
    SRV,
    SOA,
    NS,
    PTR,
    Protocol,
    DnsAddr,
} from "trust-dns-proto";
import {
    // error
    ResolveErr,
    ResolveError,
    ResolveErrorKind,
    isRetryableRcode,
    // config
    LookupIpStrategy,
    ServerOrderingStrategy,
    TlsClientConfig,
    NameServerConfig,
    NameServerConfigGroup,
    ResolverOpts,
    ResolverConfig,
    // lookup
    IpAddress,
    Lookup,
    LookupIp,
    // dns_lru
    TtlConfig,
    LruLookupResult,
    DnsLru,
    // hosts
    Hosts,
    // system_conf
    parseResolvConf,
    // name_server
    NameServerState,
    NameServerStats,
    UpstreamBehavior,
    NameServerPool,
    // caching_client
    DnsSdTxtEntry,
    DnsSdTxtData,
    dnsSdBrowseName,
    CachingClient,
    // resolver
    countHostnameDots,
    buildSearchNames,
    AsyncResolver,
    Resolver,
} from "trust-dns-resolver";

fn expect(cond: bool): !void {
    if (!cond) {
        return error.TestAssertionFailed;
    }
}

fn makeAnswerResponse(
    alloc: std.mem.Allocator,
    q: Query,
    rcode: ResponseCode,
    records: []const Record,
): !DnsMessage {
    let msg = DnsMessage.errorMsg(0x1234, OpCode.Query, rcode);
    errdefer msg.deinit(alloc);
    msg.addQuery(alloc, q) catch |e| return e;
    let i: usize = 0;
    while (i < records.len) {
        const cloned = records[i].clone(alloc) catch |e| return e;
        msg.addAnswer(alloc, cloned) catch |e| return e;
        i += 1;
    }
    return msg;
}

pub fn main(): !void {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

    // =========================================================================
    // 1. Config, NameServerConfigGroup & ResolverOpts
    // =========================================================================
    {
        let gcfg = try ResolverConfig.google(alloc);
        defer gcfg.deinit(alloc);
        try expect(gcfg.nameServersSlice().len == 8); // 4 IPs x (UDP + TCP)

        let cf_tls = try ResolverConfig.cloudflareTls(alloc);
        defer cf_tls.deinit(alloc);
        try expect(cf_tls.nameServersSlice().len == 4);
        try expect(cf_tls.nameServersSlice()[0].isEncrypted());
        if (sni := cf_tls.nameServersSlice()[0].tlsDnsName()) {
            try expect(bytesEq(sni, "cloudflare-dns.com"));
        } else {
            return error.TestAssertionFailed;
        }

        const opts = ResolverOpts.default()
            .withNdots(2)
            .withAttempts(3)
            .withCacheSize(64)
            .withIpStrategy(LookupIpStrategy.Ipv4AndIpv6)
            .withServerOrdering(ServerOrderingStrategy.QueryStatistics);
        try expect(opts.ndots == 2);
        try expect(opts.attempts == 3);
        try expect(opts.cache_size == 64);
        try expect(opts.ip_strategy.isDualStack());
        try expect(isRetryableRcode(ResponseCode.ServFail));
        try expect(!isRetryableRcode(ResponseCode.NXDomain));
    }

    // =========================================================================
    // 2. system_conf: /etc/resolv.conf parser
    // =========================================================================
    {
        const resolv_text =
            "# Test resolv.conf\n" ++
            "nameserver 1.1.1.1\n" ++
            "nameserver 8.8.8.8\n" ++
            "search corp.example.com svc.local\n" ++
            "options ndots:2 timeout:3 attempts:4\n";
        let sys = try parseResolvConf(alloc, resolv_text);
        defer sys.deinit(alloc);

        const cfg = sys.getConfig();
        const opts = sys.getOpts();
        try expect(cfg.nameServersSlice().len >= 2);
        try expect(cfg.searchSlice().len == 2);
        try expect(opts.ndots == 2);
        try expect(opts.timeout_ms == 3000);
        try expect(opts.attempts == 4);

        try expect(countHostnameDots("api") == 0);
        try expect(countHostnameDots("api.internal") == 1);
        try expect(countHostnameDots("www.example.com.") == 2);

        // ndots=2: "api.internal" has 1 dot < 2 -> search suffixes tried BEFORE bare name
        let candidates = try buildSearchNames(alloc, "api.internal", cfg, opts);
        defer candidates.deinit(alloc);
        try expect(candidates.len() == 3);
        try expect(candidates.slice()[0].eqIgnoreCase(try Name.fromAscii("api.internal.corp.example.com.")));
        try expect(candidates.slice()[2].eqIgnoreCase(try Name.fromAscii("api.internal.")));
    }

    // =========================================================================
    // 3. Hosts: /etc/hosts parser & forward/reverse lookups
    // =========================================================================
    {
        const hosts_text =
            "127.0.0.1 localhost localhost.localdomain\n" ++
            "::1 ip6-localhost\n" ++
            "10.20.30.40 db.internal db\n";
        let hosts = try Hosts.parseHostsConf(alloc, hosts_text);
        defer hosts.deinit(alloc);
        try expect(hosts.len() >= 3);

        const q_db = Query.query(try Name.fromAscii("db."), RecordType.A);
        const h_opt: Lookup? = hosts.lookupStaticHost(alloc, q_db) catch |e| return e;
        if (hl_val := h_opt) {
            let hl = hl_val;
            defer hl.deinit(alloc);
            try expect(hl.len() == 1);
            let lip = LookupIp.fromLookup(try hl.clone(alloc));
            defer lip.deinit(alloc);
            let it = lip.iter();
            if (ip := it.next()) {
                try expect(ip.equals(IpAddress.v4(10, 20, 30, 40)));
            } else {
                return error.TestAssertionFailed;
            }
        } else {
            return error.TestAssertionFailed;
        }
    }

    // =========================================================================
    // 4. DnsLru: positive TTL clamping, TTL decrement, expiration, negative cache
    // =========================================================================
    {
        let ttl_cfg = TtlConfig.default();
        ttl_cfg.positive_min_ttl_secs = 10;
        ttl_cfg.positive_max_ttl_secs = 300;
        ttl_cfg.negative_min_ttl_secs = 5;
        ttl_cfg.negative_max_ttl_secs = 60;

        let lru = DnsLru.init(16, ttl_cfg);
        defer lru.deinit(alloc);

        const q = Query.query(try Name.fromAscii("cache.example.com."), RecordType.A);
        let recs: [1]Record = [
            Record.fromRdata(try Name.fromAscii("cache.example.com."), 120, RData { A: A.init(93, 184, 216, 34) }),
        ];
        let inserted = try lru.insert(alloc, q, recs[0..1], 1000);
        defer inserted.deinit(alloc);
        try expect(lru.len() == 1);

        // Hit after 30s -> TTL should decrement from 120 to ~90
        const hit_opt: LruLookupResult? = lru.get(alloc, q, 31000) catch |e| return e;
        if (h_val := hit_opt) {
            let h = h_val;
            defer h.deinit(alloc);
            try expect(h.isPositive());
            if (l := h.takeLookup()) {
                let lu = l;
                defer lu.deinit(alloc);
                try expect(lu.recordsSlice()[0].getTtl() == 90);
            } else {
                return error.TestAssertionFailed;
            }
        } else {
            return error.TestAssertionFailed;
        }

        // Expired after 125s -> miss & preemptive eviction
        const exp_opt: LruLookupResult? = lru.get(alloc, q, 126000) catch |e| return e;
        try expect(exp_opt == null);
        try expect(lru.isEmpty());

        // Negative cache entry
        const q_nx = Query.query(try Name.fromAscii("missing.example.com."), RecordType.A);
        const nx_err = ResolveError.nxError(q_nx, null, 20, ResponseCode.NXDomain, true);
        let stored_nx = try lru.negative(alloc, q_nx, nx_err, 5000);
        defer stored_nx.deinit(alloc);
        try expect(lru.containsValid(q_nx, 10000));
        try expect(!lru.containsValid(q_nx, 30000));
    }

    // =========================================================================
    // 5. NameServerState, NameServerStats (SRTT), NameServerPool failover
    // =========================================================================
    {
        let st = NameServerState.init();
        defer st.deinit(alloc);
        try expect(st.isInit());
        st.establish(alloc, null);
        try expect(st.isEstablished());
        st.fail(2000);
        try expect(st.isFailed());
        try expect(st.getFailureCount() == 1);

        let stats = NameServerStats.init(10000);
        stats.recordRtt(40000, 5000);
        try expect(stats.srttMicros() > 10000);
        const before_fail = stats.srttMicros();
        stats.recordConnectionFailure(6000);
        try expect(stats.srttMicros() > before_fail);
    }

    // =========================================================================
    // 6. CachingClient: CNAME chasing, loop detection, dual-stack IP strategy, DNS-SD
    // =========================================================================
    {
        let client_cfg = ResolverConfig.init();
        defer client_cfg.deinit(alloc);
        const ns_addr = DnsAddr.initV4(127, 0, 0, 53, 53);
        try client_cfg.addNameServer(alloc, NameServerConfig.udp(ns_addr));

        let opts = ResolverOpts.default().withCacheSize(32).withAttempts(1);
        opts.preserve_intermediates = true;

        let client = try CachingClient.fromConfig(alloc, &client_cfg, opts);
        defer client.deinit(alloc);

        // Seed CNAME chain: www.alias.test. -> target.alias.test. -> 203.0.113.10 + 2001:db8::10
        const alias_name = try Name.fromAscii("www.alias.test.");
        const target_name = try Name.fromAscii("target.alias.test.");
        const q_alias_a = Query.query(alias_name, RecordType.A);
        const q_target_a = Query.query(target_name, RecordType.A);
        const q_alias_aaaa = Query.query(alias_name, RecordType.AAAA);
        const q_target_aaaa = Query.query(target_name, RecordType.AAAA);

        let r_cname: [1]Record = [
            Record.fromRdata(alias_name, 60, RData { CNAME: CNAME.init(target_name) }),
        ];
        let r_a: [1]Record = [
            Record.fromRdata(target_name, 60, RData { A: A.init(203, 0, 113, 10) }),
        ];
        let v6_bytes: [16]u8 = [0x20, 0x01, 0x0d, 0xb8, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x10];
        let r_aaaa: [1]Record = [
            Record.fromRdata(target_name, 60, RData { AAAA: AAAA.fromOctets(v6_bytes) }),
        ];

        try client.backendMut().addResponse(alloc, q_alias_a, try makeAnswerResponse(alloc, q_alias_a, ResponseCode.NoError, r_cname[0..1]), 1500);
        try client.backendMut().addResponse(alloc, q_target_a, try makeAnswerResponse(alloc, q_target_a, ResponseCode.NoError, r_a[0..1]), 1200);
        try client.backendMut().addResponse(alloc, q_alias_aaaa, try makeAnswerResponse(alloc, q_alias_aaaa, ResponseCode.NoError, r_cname[0..1]), 1400);
        try client.backendMut().addResponse(alloc, q_target_aaaa, try makeAnswerResponse(alloc, q_target_aaaa, ResponseCode.NoError, r_aaaa[0..1]), 1300);

        // Dual-stack Ipv4AndIpv6 should chase both A & AAAA and return 2 IPs
        let ip_out = try client.lookupIp(alloc, alias_name, LookupIpStrategy.Ipv4AndIpv6, 1000);
        defer ip_out.deinit(alloc);
        try expect(ip_out.isOk());
        try expect(client.getCnameChases() >= 2);
        if (lip_val := ip_out.takeLookupIp()) {
            let lip = lip_val;
            defer lip.deinit(alloc);
            let it = lip.iter();
            let count: usize = 0;
            while (it.next() != null) {
                count += 1;
            }
            try expect(count == 2);
        } else {
            return error.TestAssertionFailed;
        }

        // Second lookup should hit cache (no extra upstream queries)
        const up_before = client.getUpstreamQueries();
        let ip_out2 = try client.lookupIp(alloc, alias_name, LookupIpStrategy.Ipv4Only, 2000);
        defer ip_out2.deinit(alloc);
        try expect(ip_out2.isOk());
        try expect(client.getUpstreamQueries() == up_before);

        // DNS-SD TXT entry parsing & browse name
        const sd_entry = DnsSdTxtEntry.parse("path=/api/v1") orelse return error.TestAssertionFailed;
        try expect(sd_entry.keyEqualsIgnoreCase("PATH"));
        if (v := sd_entry.value()) {
            try expect(bytesEq(v, "/api/v1"));
        } else {
            return error.TestAssertionFailed;
        }
        const sd_flag = DnsSdTxtEntry.parse("tls") orelse return error.TestAssertionFailed;
        try expect(sd_flag.isBooleanFlag());
        const browse = try dnsSdBrowseName(try Name.fromAscii("local."));
        try expect(browse.eqIgnoreCase(try Name.fromAscii("_services._dns-sd._udp.local.")));
    }

    // =========================================================================
    // 7. End-to-End Resolver & AsyncResolver (resolv.conf + hosts + typed lookups)
    // =========================================================================
    {
        const resolv_conf =
            "nameserver 127.0.0.53\n" ++
            "search prod.example.com\n" ++
            "options ndots:1\n";
        const hosts_conf =
            "127.0.0.1 localbox\n" ++
            "10.0.0.99 override.example.com\n";

        let res = try Resolver.fromResolvConfData(alloc, resolv_conf, hosts_conf);
        defer res.deinit(alloc);

        // 7a. IP literal short-circuit (no upstream query)
        let lit = try res.lookupIp(alloc, "198.51.100.7");
        defer lit.deinit(alloc);
        let lit_it = lit.iter();
        if (lit_ip := lit_it.next()) {
            try expect(lit_ip.equals(IpAddress.v4(198, 51, 100, 7)));
        } else {
            return error.TestAssertionFailed;
        }

        // 7b. /etc/hosts override
        let host_lu = try res.lookupIp(alloc, "override.example.com.");
        defer host_lu.deinit(alloc);
        let h_it = host_lu.iter();
        if (hip := h_it.next()) {
            try expect(hip.equals(IpAddress.v4(10, 0, 0, 99)));
        } else {
            return error.TestAssertionFailed;
        }

        // 7c. Search domain expansion: "web" -> "web.prod.example.com."
        const web_fqdn = try Name.fromAscii("web.prod.example.com.");
        const q_web = Query.query(web_fqdn, RecordType.A);
        let r_web: [1]Record = [
            Record.fromRdata(web_fqdn, 120, RData { A: A.init(192, 0, 2, 44) }),
        ];
        try res.backendMut().addResponse(alloc, q_web, try makeAnswerResponse(alloc, q_web, ResponseCode.NoError, r_web[0..1]), 800);

        let web_v4 = try res.ipv4Lookup(alloc, "web");
        defer web_v4.deinit(alloc);
        let w_it = web_v4.iter();
        if (a_rec := w_it.next()) {
            try expect(IpAddress.fromA(a_rec).equals(IpAddress.v4(192, 0, 2, 44)));
        } else {
            return error.TestAssertionFailed;
        }

        // 7d. Typed lookups: MX, TXT (+ DNS-SD), SRV, PTR (reverseLookup)
        const dom = try Name.fromAscii("mail.example.com.");
        const q_mx = Query.query(dom, RecordType.MX);
        let r_mx: [1]Record = [
            Record.fromRdata(dom, 300, RData { MX: MX.init(10, try Name.fromAscii("mx1.example.com.")) }),
        ];
        try res.backendMut().addResponse(alloc, q_mx, try makeAnswerResponse(alloc, q_mx, ResponseCode.NoError, r_mx[0..1]), 500);

        let mx_lu = try res.mxLookup(alloc, "mail.example.com.");
        defer mx_lu.deinit(alloc);
        let mx_it = mx_lu.iter();
        if (mx_rec := mx_it.next()) {
            try expect(mx_rec.getPreference() == 10);
            try expect(mx_rec.getExchange().eqIgnoreCase(try Name.fromAscii("mx1.example.com.")));
        } else {
            return error.TestAssertionFailed;
        }

        // TXT + DNS-SD
        const svc_name = try Name.fromAscii("_http._tcp.example.com.");
        const q_txt = Query.query(svc_name, RecordType.TXT);
        let txt_parts: [2][]const u8 = ["version=2", "region=us-west"];
        let txt_rd = try TXT.fromStrings(alloc, txt_parts[0..2]);
        let r_txt: [1]Record = [
            Record.fromRdata(svc_name, 120, RData { TXT: txt_rd }),
        ];
        defer r_txt[0].deinit(alloc);
        try res.backendMut().addResponse(alloc, q_txt, try makeAnswerResponse(alloc, q_txt, ResponseCode.NoError, r_txt[0..1]), 600);

        let sd_txt = try res.dnsSdTxtLookup(alloc, "_http._tcp.example.com.");
        defer sd_txt.deinit(alloc);
        try expect(sd_txt.len() == 2);
        if (ver := sd_txt.get("version")) {
            try expect(bytesEq(ver, "2"));
        } else {
            return error.TestAssertionFailed;
        }

        // Reverse PTR lookup
        const rev_ip = IpAddress.v4(192, 0, 2, 44);
        const rev_name = rev_ip.toReverseName();
        const q_ptr = Query.query(rev_name, RecordType.PTR);
        let r_ptr: [1]Record = [
            Record.fromRdata(rev_name, 300, RData { PTR: PTR.init(web_fqdn) }),
        ];
        try res.backendMut().addResponse(alloc, q_ptr, try makeAnswerResponse(alloc, q_ptr, ResponseCode.NoError, r_ptr[0..1]), 500);

        let ptr_lu = try res.reverseLookup(alloc, rev_ip);
        defer ptr_lu.deinit(alloc);
        let ptr_it = ptr_lu.iter();
        if (p_name := ptr_it.next()) {
            try expect(p_name.getName().eqIgnoreCase(web_fqdn));
        } else {
            return error.TestAssertionFailed;
        }

        res.clearCache(alloc);
        try expect(res.cacheStats().hits >= 0);
    }
}
