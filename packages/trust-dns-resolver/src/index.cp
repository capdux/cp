// Source: crates.io/trust-dns-resolver@0.23.2 (https://github.com/bluejekyll/trust-dns, MIT OR Apache-2.0) | Upstream LOC: 7187 -> CP LOC: 7121 (99.1%)
// Unified public entry point for trust-dns-resolver@0.23.2.

// --- error.cp ---
export {
    MAX_RESOLVE_ERROR_MSG_LEN,
    ResolveErr,
    ResolveErrorKind,
    NoRecordsFoundData,
    ErrorOrdering,
    ResolveIoKind,
    ResolveError,
    errorSpecificityRank,
    isRetryableRcode,
} from "./error.cp";

// --- config.cp ---
export {
    MAX_TLS_DNS_NAME_LEN,
    DEFAULT_TIMEOUT_MS,
    DEFAULT_NDOTS,
    DEFAULT_ATTEMPTS,
    DEFAULT_RESOLVER_CACHE_SIZE,
    DEFAULT_NUM_CONCURRENT_REQS,
    GOOGLE_V4_PRIMARY,
    GOOGLE_V4_SECONDARY,
    GOOGLE_V6_PRIMARY,
    GOOGLE_V6_SECONDARY,
    CLOUDFLARE_V4_PRIMARY,
    CLOUDFLARE_V4_SECONDARY,
    CLOUDFLARE_V6_PRIMARY,
    CLOUDFLARE_V6_SECONDARY,
    QUAD9_V4_PRIMARY,
    QUAD9_V4_SECONDARY,
    QUAD9_V6_PRIMARY,
    QUAD9_V6_SECONDARY,
    googleAddrs,
    cloudflareAddrs,
    quad9Addrs,
    LookupIpStrategy,
    ServerOrderingStrategy,
    TlsClientConfig,
    NameServerConfig,
    NameServerConfigGroup,
    ResolverOpts,
    ResolverConfig,
} from "./config.cp";

// --- lookup.cp ---
export {
    MAX_TTL,
    MAX_TTL_MS,
    IpAddress,
    Lookup,
    LookupIter,
    LookupRecordIter,
    LookupIp,
    LookupIpIter,
    Ipv4Lookup,
    Ipv4LookupIter,
    Ipv6Lookup,
    Ipv6LookupIter,
    ReverseLookup,
    ReverseLookupIter,
    MxLookup,
    MxLookupIter,
    TxtLookup,
    TxtLookupIter,
    SrvLookup,
    SrvLookupIter,
    SoaLookup,
    SoaLookupIter,
    NsLookup,
    NsLookupIter,
    TlsaLookup,
    TlsaLookupIter,
    CaaLookup,
    CaaLookupIter,
    NaptrLookup,
    NaptrLookupIter,
} from "./lookup.cp";

// --- dns_lru.cp ---
export {
    TtlConfig,
    LruOutcomeKind,
    LruValue,
    LruLookupResult,
    LruCacheStats,
    LruCacheEntry,
    RecordWithTtl,
    DnsLru,
} from "./dns_lru.cp";

// --- hosts.cp ---
export {
    DEFAULT_HOSTS_PATH,
    HostsLookupEntry,
    HostsReverseEntry,
    Hosts,
} from "./hosts.cp";

// --- system_conf.cp ---
export {
    DEFAULT_RESOLV_CONF_PATH,
    MAX_RESOLV_NDOTS,
    MAX_RESOLV_TIMEOUT_SECS,
    MAX_RESOLV_ATTEMPTS,
    DEFAULT_RESOLV_TIMEOUT_SECS,
    LastSearchDirective,
    ResolvConfData,
    SystemConfResult,
    readSystemConf,
    readResolvConf,
    parseResolvConf,
    parseResolvConfRaw,
    intoResolverConfig,
    parseNameRelaxed,
} from "./system_conf.cp";

// --- name_server.cp ---
export {
    CONNECTION_FAILURE_PENALTY_US,
    MAX_SRTT_MICROS,
    SRTT_UPDATE_WEIGHT_SECS,
    SRTT_DECAY_WEIGHT_SECS,
    NameServerStateInner,
    NameServerState,
    computeSrttFactor,
    NameServerStats,
    ExchangeOutcome,
    UpstreamBehavior,
    MockUpstreamEntry,
    MockUpstreamTable,
    NameServer,
    NameServerPool,
} from "./name_server.cp";

// --- caching_client.cp ---
export {
    DEFAULT_MAX_CNAME_DEPTH,
    MAX_CNAME_VISITED,
    MAX_DNS_SD_KEY_LEN,
    MAX_DNS_SD_VAL_LEN,
    LookupOutcome,
    LookupIpOutcome,
    DnsSdTxtEntry,
    DnsSdTxtData,
    dnsSdBrowseName,
    CachingClient,
} from "./caching_client.cp";

// --- resolver.cp ---
export {
    countHostnameDots,
    SearchNameList,
    buildSearchNames,
    lookupIpFromLiteral,
    AsyncResolver,
    Resolver,
} from "./resolver.cp";
