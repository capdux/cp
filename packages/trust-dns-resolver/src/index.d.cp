// Type definitions for CP

export error ResolveErr { Message, NoConnections, NoRecordsFound, Io, Proto, Timeout, InvalidName, InvalidConfig, ParseError, BufferTooSmall, OutOfMemory, DnssecFailed, MaxQueryDepth, UnsupportedRecordType, CacheMiss }

export enum ResolveErrorKind {
    Message = 0,
    NoConnections = 1,
    NoRecordsFound = 2,
    Io = 3,
    Proto = 4,
    Timeout = 5
}

export class NoRecordsFoundData {
    query: Query,
    soa: Record?,
    negative_ttl: u32?,
    response_code: ResponseCode,
    trusted: bool,
    fn init(query: Query, soa: Record?, negative_ttl: u32?, response_code: ResponseCode, trusted: bool): NoRecordsFoundData;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): NoRecordsFoundData ! ResolveErr;
    fn getQuery(): Query;
    fn hasSoa(): bool;
    fn getNegativeTtl(): u32?;
    fn setNegativeTtl(_: auto, ttl: u32?);
    fn getResponseCode(): ResponseCode;
    fn isTrusted(): bool;
    fn isNxDomain(): bool;
    fn isNoData(): bool;
}

export enum ErrorOrdering {
    Less = -1,
    Equal = 0,
    Greater = 1
}

export enum ResolveIoKind {
    Other = 0,
    NotFound = 1,
    PermissionDenied = 2,
    ConnectionRefused = 3,
    ConnectionReset = 4,
    ConnectionAborted = 5,
    NotConnected = 6,
    AddrInUse = 7,
    AddrNotAvailable = 8,
    BrokenPipe = 9,
    TimedOut = 10,
    Interrupted = 11,
    InvalidInput = 12,
    InvalidData = 13,
    UnexpectedEof = 14,
    WouldBlock = 15
}

export class ResolveError {
    kind: ResolveErrorKind,
    msg_buf: [MAX_RESOLVE_ERROR_MSG_LEN]u8,
    msg_len: usize,
    no_records: NoRecordsFoundData?,
    proto_kind: ProtoErrorKind?,
    io_kind: ResolveIoKind,
    fn fromMessage(msg: &[]u8): ResolveError;
    fn noConnections(): ResolveError;
    fn timeout(): ResolveError;
    fn nxError(query: Query, soa: Record?, negative_ttl: u32?, response_code: ResponseCode, trusted: bool): ResolveError;
    fn fromProtoError(proto_err: ProtoError): ResolveError;
    fn fromProtoErr(err: ProtoErr): ResolveError;
    fn fromIo(io_kind: ResolveIoKind, msg: &[]u8): ResolveError;
    fn fromResolveErr(err: ResolveErr): ResolveError;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): ResolveError ! ResolveErr;
    fn setMessageBytes(_: auto, msg: &[]u8);
    fn getKind(): ResolveErrorKind;
    fn message(): &[]u8;
    fn isNoConnections(): bool;
    fn isNoRecordsFound(): bool;
    fn isTimeout(): bool;
    fn isIo(): bool;
    fn isProto(): bool;
    fn getIoKind(): ResolveIoKind;
    fn getProtoKind(): ProtoErrorKind?;
    fn noRecordsData(_: auto): (&NoRecordsFoundData)?;
    fn getResponseCode(): ResponseCode?;
    fn getNegativeTtl(): u32?;
    fn setNegativeTtl(_: auto, ttl: u32?);
    fn isTrustedNegative(): bool;
    fn isNxDomain(): bool;
    fn classifyResponse(alloc: std.mem.Allocator, response: &DnsResponse, trust_nx: bool): ResolveError? ! ResolveErr;
    fn cmpSpecificity(other: &ResolveError): ErrorOrdering;
    fn shouldRetry(): bool;
    fn attempted(): bool;
    fn formatInto(dst: []u8): &[]u8 ! ResolveErr;
    fn equals(other: &ResolveError): bool;
}

export fn errorSpecificityRank(kind: ResolveErrorKind): u8;
export fn isRetryableRcode(rcode: ResponseCode): bool;
export fn googleAddrs(port: u16): [4]DnsAddr;
export fn cloudflareAddrs(port: u16): [4]DnsAddr;
export fn quad9Addrs(port: u16): [4]DnsAddr;
export enum LookupIpStrategy {
    Ipv4Only = 0,
    Ipv6Only = 1,
    Ipv4AndIpv6 = 2,
    Ipv6thenIpv4 = 3,
    Ipv4thenIpv6 = 4
}

export enum ServerOrderingStrategy {
    QueryStatistics = 0,
    UserProvidedOrder = 1
}

export class TlsClientConfig {
    verify_cert: bool,
    enable_early_data: bool,
    has_spki_pin: bool,
    spki_pin_sha256: [32]u8,
    alpn_buf: [16]u8,
    alpn_len: usize,
    fn default(): TlsClientConfig;
    fn withAlpn(alpn_proto: &[]u8): TlsClientConfig;
    fn alpn(): &[]u8;
    fn withSpkiPin(pin: [32]u8): TlsClientConfig;
    fn equals(other: TlsClientConfig): bool;
}

export class NameServerConfig {
    socket_addr: DnsAddr,
    protocol: Protocol,
    tls_dns_name_buf: [MAX_TLS_DNS_NAME_LEN]u8,
    tls_dns_name_len: usize,
    trust_negative_responses: bool,
    tls_config: TlsClientConfig?,
    bind_addr: DnsAddr?,
    fn init(socket_addr: DnsAddr, protocol: Protocol): NameServerConfig;
    fn udp(socket_addr: DnsAddr): NameServerConfig;
    fn tcp(socket_addr: DnsAddr): NameServerConfig;
    fn encrypted(socket_addr: DnsAddr, protocol: Protocol, tls_dns_name: &[]u8, trust_negative: bool): NameServerConfig;
    fn setTlsDnsName(_: auto, name: &[]u8);
    fn tlsDnsName(): (&[]u8)?;
    fn withTrustNegativeResponses(trust: bool): NameServerConfig;
    fn withBindAddr(bind: DnsAddr?): NameServerConfig;
    fn withTlsConfig(tls_cfg: TlsClientConfig?): NameServerConfig;
    fn getSocketAddr(): DnsAddr;
    fn getProtocol(): Protocol;
    fn isTrustNegativeResponses(): bool;
    fn isDatagram(): bool;
    fn isStream(): bool;
    fn isEncrypted(): bool;
    fn equals(other: NameServerConfig): bool;
    fn formatInto(dst: []u8): &[]u8 ! ResolveErr;
}

export class NameServerConfigGroup {
    servers: std.ArrayListUnmanaged(NameServerConfig),
    tls_config: TlsClientConfig?,
    fn init(): NameServerConfigGroup;
    fn withCapacity(alloc: std.mem.Allocator, cap: usize): NameServerConfigGroup ! ResolveErr;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): NameServerConfigGroup ! ResolveErr;
    fn push(_: auto, alloc: std.mem.Allocator, cfg: NameServerConfig): void ! ResolveErr;
    fn slice(): &[]NameServerConfig;
    fn len(): usize;
    fn isEmpty(): bool;
    fn clear(_: auto);
    fn fromIpsClear(alloc: std.mem.Allocator, addrs: &[]DnsAddr, port: u16, trust_negative_responses: bool): NameServerConfigGroup ! ResolveErr;
    fn fromIpsEncrypted(alloc: std.mem.Allocator, addrs: &[]DnsAddr, port: u16, tls_dns_name: &[]u8, protocol: Protocol, trust_negative_responses: bool): NameServerConfigGroup ! ResolveErr;
    fn fromIpsTls(alloc: std.mem.Allocator, addrs: &[]DnsAddr, port: u16, tls_dns_name: &[]u8, trust_negative_responses: bool): NameServerConfigGroup ! ResolveErr;
    fn fromIpsHttps(alloc: std.mem.Allocator, addrs: &[]DnsAddr, port: u16, tls_dns_name: &[]u8, trust_negative_responses: bool): NameServerConfigGroup ! ResolveErr;
    fn fromIpsQuic(alloc: std.mem.Allocator, addrs: &[]DnsAddr, port: u16, tls_dns_name: &[]u8, trust_negative_responses: bool): NameServerConfigGroup ! ResolveErr;
    fn google(alloc: std.mem.Allocator): NameServerConfigGroup ! ResolveErr;
    fn googleTls(alloc: std.mem.Allocator): NameServerConfigGroup ! ResolveErr;
    fn googleHttps(alloc: std.mem.Allocator): NameServerConfigGroup ! ResolveErr;
    fn cloudflare(alloc: std.mem.Allocator): NameServerConfigGroup ! ResolveErr;
    fn cloudflareTls(alloc: std.mem.Allocator): NameServerConfigGroup ! ResolveErr;
    fn cloudflareHttps(alloc: std.mem.Allocator): NameServerConfigGroup ! ResolveErr;
    fn quad9(alloc: std.mem.Allocator): NameServerConfigGroup ! ResolveErr;
    fn quad9Tls(alloc: std.mem.Allocator): NameServerConfigGroup ! ResolveErr;
    fn quad9Https(alloc: std.mem.Allocator): NameServerConfigGroup ! ResolveErr;
    fn merge(_: auto, alloc: std.mem.Allocator, other: &NameServerConfigGroup): void ! ResolveErr;
    fn setBindAddr(_: auto, bind_addr: DnsAddr?);
    fn setTlsConfig(_: auto, tls_cfg: TlsClientConfig?);
    fn equals(other: &NameServerConfigGroup): bool;
}

export class ResolverOpts {
    ndots: usize,
    timeout_ms: u64,
    attempts: usize,
    rotate: bool,
    check_names: bool,
    edns0: bool,
    validate: bool,
    ip_strategy: LookupIpStrategy,
    cache_size: usize,
    use_hosts_file: bool,
    positive_min_ttl_secs: u32?,
    negative_min_ttl_secs: u32?,
    positive_max_ttl_secs: u32?,
    negative_max_ttl_secs: u32?,
    num_concurrent_reqs: usize,
    preserve_intermediates: bool,
    try_tcp_on_error: bool,
    server_ordering_strategy: ServerOrderingStrategy,
    recursion_desired: bool,
    authentic_data: bool,
    shuffle_dns_servers: bool,
    fn default(): ResolverOpts;
    fn withNdots(ndots: usize): ResolverOpts;
    fn withTimeoutMs(timeout_ms: u64): ResolverOpts;
    fn withAttempts(attempts: usize): ResolverOpts;
    fn withIpStrategy(strategy: LookupIpStrategy): ResolverOpts;
    fn withCacheSize(cache_size: usize): ResolverOpts;
    fn withUseHostsFile(use_hosts: bool): ResolverOpts;
    fn withValidate(validate: bool): ResolverOpts;
    fn withEdns0(edns0: bool): ResolverOpts;
    fn withTryTcpOnError(try_tcp: bool): ResolverOpts;
    fn withServerOrdering(strategy: ServerOrderingStrategy): ResolverOpts;
    fn equals(other: ResolverOpts): bool;
}

export class ResolverConfig {
    domain: Name?,
    search: std.ArrayListUnmanaged(Name),
    name_servers: NameServerConfigGroup,
    fn init(): ResolverConfig;
    fn default(alloc: std.mem.Allocator): ResolverConfig ! ResolveErr;
    fn google(alloc: std.mem.Allocator): ResolverConfig ! ResolveErr;
    fn googleTls(alloc: std.mem.Allocator): ResolverConfig ! ResolveErr;
    fn googleHttps(alloc: std.mem.Allocator): ResolverConfig ! ResolveErr;
    fn cloudflare(alloc: std.mem.Allocator): ResolverConfig ! ResolveErr;
    fn cloudflareTls(alloc: std.mem.Allocator): ResolverConfig ! ResolveErr;
    fn cloudflareHttps(alloc: std.mem.Allocator): ResolverConfig ! ResolveErr;
    fn quad9(alloc: std.mem.Allocator): ResolverConfig ! ResolveErr;
    fn quad9Tls(alloc: std.mem.Allocator): ResolverConfig ! ResolveErr;
    fn quad9Https(alloc: std.mem.Allocator): ResolverConfig ! ResolveErr;
    fn fromParts(alloc: std.mem.Allocator, domain: Name?, search_domains: &[]Name, name_servers: NameServerConfigGroup): ResolverConfig ! ResolveErr;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): ResolverConfig ! ResolveErr;
    fn getDomain(): Name?;
    fn setDomain(_: auto, alloc: std.mem.Allocator, domain: Name): void ! ResolveErr;
    fn searchSlice(): &[]Name;
    fn addSearch(_: auto, alloc: std.mem.Allocator, search_domain: Name): void ! ResolveErr;
    fn addNameServer(_: auto, alloc: std.mem.Allocator, ns: NameServerConfig): void ! ResolveErr;
    fn nameServersSlice(): &[]NameServerConfig;
    fn getTlsClientConfig(): TlsClientConfig?;
    fn setTlsClientConfig(_: auto, tls_cfg: TlsClientConfig?);
    fn equals(other: &ResolverConfig): bool;
}

export class IpAddress {
    family: IpFamily,
    octets: [16]u8,
    fn v4(a: u8, b: u8, c: u8, d: u8): IpAddress;
    fn fromV4Bytes(bytes: [4]u8): IpAddress;
    fn fromA(a_rec: A): IpAddress;
    fn v6(bytes: [16]u8): IpAddress;
    fn fromAAAA(aaaa_rec: AAAA): IpAddress;
    fn localhostV4(): IpAddress;
    fn localhostV6(): IpAddress;
    fn parse(s: &[]u8): IpAddress?;
    fn isV4(): bool;
    fn isV6(): bool;
    fn v4Bytes(): [4]u8;
    fn v6Bytes(): [16]u8;
    fn toDnsAddr(port: u16): DnsAddr;
    fn toRData(): RData;
    fn toRecordType(): RecordType;
    fn toReverseName(): Name;
    fn isLoopback(): bool;
    fn equals(other: IpAddress): bool;
    fn formatInto(dst: []u8): &[]u8 ! ResolveErr;
}

export class Lookup {
    query: Query,
    records: std.ArrayListUnmanaged(Record),
    valid_until_ms: u64,
    fn empty(query: Query, valid_until_ms: u64): Lookup;
    fn fromRdata(alloc: std.mem.Allocator, query: Query, rdata: RData, now_ms: u64): Lookup ! ResolveErr;
    fn newWithMaxTtl(alloc: std.mem.Allocator, query: Query, recs: &[]Record, now_ms: u64): Lookup ! ResolveErr;
    fn newWithDeadline(alloc: std.mem.Allocator, query: Query, recs: &[]Record, valid_until_ms: u64): Lookup ! ResolveErr;
    fn fromOwnedRecords(query: Query, recs: std.ArrayListUnmanaged(Record), valid_until_ms: u64): Lookup;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): Lookup ! ResolveErr;
    fn getQuery(): Query;
    fn validUntilMs(): u64;
    fn isEmpty(): bool;
    fn len(): usize;
    fn recordsSlice(): &[]Record;
    fn iter(): LookupIter;
    fn recordIter(): LookupRecordIter;
    fn append(alloc: std.mem.Allocator, other: &Lookup): Lookup ! ResolveErr;
    fn rotateInPlace(_: auto, offset: usize);
    fn withUpdatedTtl(alloc: std.mem.Allocator, remaining_ttl_secs: u32, valid_until_ms: u64): Lookup ! ResolveErr;
}

export class LookupIter {
    records: &[]Record,
    index: usize,
    fn next(_: auto): RData?;
    fn reset(_: auto);
}

export class LookupRecordIter {
    records: &[]Record,
    index: usize,
    fn next(_: auto): (&Record)?;
    fn reset(_: auto);
}

export class LookupIp {
    inner: Lookup,
    fn fromLookup(lookup: Lookup): LookupIp;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): LookupIp ! ResolveErr;
    fn getQuery(): Query;
    fn validUntilMs(): u64;
    fn asLookup(_: auto): &Lookup;
    fn isEmpty(): bool;
    fn iter(): LookupIpIter;
    fn firstIp(): IpAddress?;
    fn countIps(): usize;
    fn collectIps(alloc: std.mem.Allocator): std.ArrayListUnmanaged(IpAddress) ! ResolveErr;
}

export class LookupIpIter {
    inner: LookupIter,
    fn next(_: auto): IpAddress?;
}

export class Ipv4Lookup {
    inner: Lookup,
    fn fromLookup(lookup: Lookup): Ipv4Lookup;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getQuery(): Query;
    fn validUntilMs(): u64;
    fn asLookup(_: auto): &Lookup;
    fn iter(): Ipv4LookupIter;
    fn first(): A?;
    fn count(): usize;
}

export class Ipv4LookupIter {
    inner: LookupIter,
    fn next(_: auto): A?;
}

export class Ipv6Lookup {
    inner: Lookup,
    fn fromLookup(lookup: Lookup): Ipv6Lookup;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getQuery(): Query;
    fn validUntilMs(): u64;
    fn asLookup(_: auto): &Lookup;
    fn iter(): Ipv6LookupIter;
    fn first(): AAAA?;
    fn count(): usize;
}

export class Ipv6LookupIter {
    inner: LookupIter,
    fn next(_: auto): AAAA?;
}

export class ReverseLookup {
    inner: Lookup,
    fn fromLookup(lookup: Lookup): ReverseLookup;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getQuery(): Query;
    fn validUntilMs(): u64;
    fn asLookup(_: auto): &Lookup;
    fn iter(): ReverseLookupIter;
    fn first(): PTR?;
    fn count(): usize;
}

export class ReverseLookupIter {
    inner: LookupIter,
    fn next(_: auto): PTR?;
}

export class MxLookup {
    inner: Lookup,
    fn fromLookup(lookup: Lookup): MxLookup;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getQuery(): Query;
    fn validUntilMs(): u64;
    fn asLookup(_: auto): &Lookup;
    fn iter(): MxLookupIter;
    fn first(): MX?;
    fn count(): usize;
}

export class MxLookupIter {
    inner: LookupIter,
    fn next(_: auto): MX?;
}

export class TxtLookup {
    inner: Lookup,
    fn fromLookup(lookup: Lookup): TxtLookup;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getQuery(): Query;
    fn validUntilMs(): u64;
    fn asLookup(_: auto): &Lookup;
    fn iter(): TxtLookupIter;
    fn count(): usize;
}

export class TxtLookupIter {
    records: &[]Record,
    index: usize,
    fn next(_: auto): (&TXT)?;
}

export class SrvLookup {
    inner: Lookup,
    fn fromLookup(lookup: Lookup): SrvLookup;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getQuery(): Query;
    fn validUntilMs(): u64;
    fn asLookup(_: auto): &Lookup;
    fn iter(): SrvLookupIter;
    fn ipIter(): LookupIpIter;
    fn first(): SRV?;
    fn count(): usize;
}

export class SrvLookupIter {
    inner: LookupIter,
    fn next(_: auto): SRV?;
}

export class SoaLookup {
    inner: Lookup,
    fn fromLookup(lookup: Lookup): SoaLookup;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getQuery(): Query;
    fn validUntilMs(): u64;
    fn asLookup(_: auto): &Lookup;
    fn iter(): SoaLookupIter;
    fn first(): SOA?;
    fn count(): usize;
}

export class SoaLookupIter {
    inner: LookupIter,
    fn next(_: auto): SOA?;
}

export class NsLookup {
    inner: Lookup,
    fn fromLookup(lookup: Lookup): NsLookup;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getQuery(): Query;
    fn validUntilMs(): u64;
    fn asLookup(_: auto): &Lookup;
    fn iter(): NsLookupIter;
    fn first(): NS?;
    fn count(): usize;
}

export class NsLookupIter {
    inner: LookupIter,
    fn next(_: auto): NS?;
}

export class TlsaLookup {
    inner: Lookup,
    fn fromLookup(lookup: Lookup): TlsaLookup;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getQuery(): Query;
    fn validUntilMs(): u64;
    fn asLookup(_: auto): &Lookup;
    fn iter(): TlsaLookupIter;
    fn count(): usize;
}

export class TlsaLookupIter {
    records: &[]Record,
    index: usize,
    fn next(_: auto): (&TLSA)?;
}

export class CaaLookup {
    inner: Lookup,
    fn fromLookup(lookup: Lookup): CaaLookup;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getQuery(): Query;
    fn validUntilMs(): u64;
    fn asLookup(_: auto): &Lookup;
    fn iter(): CaaLookupIter;
    fn count(): usize;
}

export class CaaLookupIter {
    records: &[]Record,
    index: usize,
    fn next(_: auto): (&CAA)?;
}

export class NaptrLookup {
    inner: Lookup,
    fn fromLookup(lookup: Lookup): NaptrLookup;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getQuery(): Query;
    fn validUntilMs(): u64;
    fn asLookup(_: auto): &Lookup;
    fn iter(): NaptrLookupIter;
    fn count(): usize;
}

export class NaptrLookupIter {
    records: &[]Record,
    index: usize,
    fn next(_: auto): (&NAPTR)?;
}

export class TtlConfig {
    positive_min_ttl_secs: u32?,
    negative_min_ttl_secs: u32?,
    positive_max_ttl_secs: u32?,
    negative_max_ttl_secs: u32?,
    fn default(): TtlConfig;
    fn fromOpts(opts: ResolverOpts): TtlConfig;
    fn effectivePositiveMin(): u32;
    fn effectiveNegativeMin(): u32;
    fn effectivePositiveMax(): u32;
    fn effectiveNegativeMax(): u32;
    fn clampPositiveTtl(raw_ttl_secs: u32): u32;
    fn clampNegativeTtl(raw_ttl_secs: u32): u32;
}

export enum LruOutcomeKind {
    Positive = 0,
    Negative = 1
}

export class LruValue {
    outcome: LruOutcomeKind,
    lookup: Lookup?,
    negative_error: ResolveError?,
    valid_until_ms: u64,
    fn positive(lookup: Lookup, valid_until_ms: u64): LruValue;
    fn negative(res_err: ResolveError, valid_until_ms: u64): LruValue;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isPositive(): bool;
    fn isNegative(): bool;
    fn isCurrent(now_ms: u64): bool;
    fn remainingTtlMs(now_ms: u64): u64;
    fn remainingTtlSecs(now_ms: u64): u32;
    fn toResultWithUpdatedTtl(alloc: std.mem.Allocator, now_ms: u64): LruLookupResult ! ResolveErr;
}

export class LruLookupResult {
    outcome: LruOutcomeKind,
    lookup: Lookup?,
    negative_error: ResolveError?,
    fn positive(lookup: Lookup): LruLookupResult;
    fn negative(res_err: ResolveError): LruLookupResult;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isPositive(): bool;
    fn isNegative(): bool;
    fn takeLookup(_: auto): Lookup?;
    fn takeNegativeError(_: auto): ResolveError?;
}

export class LruCacheStats {
    hits: u64,
    misses: u64,
    expired_evictions: u64,
    capacity_evictions: u64,
    positive_insertions: u64,
    negative_insertions: u64,
    fn hitRate(): f64;
}

export class LruCacheEntry {
    key: LowerQuery,
    value: LruValue,
    last_access: u64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class RecordWithTtl {
    record: Record,
    ttl: u32,
}

export class DnsLru {
    entries: std.ArrayListUnmanaged(LruCacheEntry),
    capacity: usize,
    ttl_config: TtlConfig,
    access_clock: u64,
    stats: LruCacheStats,
    fn init(capacity: usize, ttl_cfg: TtlConfig): DnsLru;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clear(_: auto, alloc: std.mem.Allocator);
    fn len(): usize;
    fn isEmpty(): bool;
    fn getCapacity(): usize;
    fn getTtlConfig(): TtlConfig;
    fn getStats(): LruCacheStats;
    fn nextClock(_: auto): u64;
    fn findIndex(key: LowerQuery): usize?;
    fn removeAt(_: auto, alloc: std.mem.Allocator, idx: usize);
    fn evictLeastRecentlyUsed(_: auto, alloc: std.mem.Allocator);
    fn putEntry(_: auto, alloc: std.mem.Allocator, key: LowerQuery, val: LruValue): void ! ResolveErr;
    fn insert(_: auto, alloc: std.mem.Allocator, query: Query, records: &[]Record, now_ms: u64): Lookup ! ResolveErr;
    fn insertRecords(_: auto, alloc: std.mem.Allocator, original_query: Query, records: &[]Record, now_ms: u64): Lookup? ! ResolveErr;
    fn duplicate(_: auto, alloc: std.mem.Allocator, query: Query, lookup: &Lookup, ttl_secs: u32, now_ms: u64): Lookup ! ResolveErr;
    fn negative(_: auto, alloc: std.mem.Allocator, query: Query, res_err: ResolveError, now_ms: u64): ResolveError ! ResolveErr;
    fn get(_: auto, alloc: std.mem.Allocator, query: Query, now_ms: u64): LruLookupResult? ! ResolveErr;
    fn containsValid(query: Query, now_ms: u64): bool;
    fn evictExpired(_: auto, alloc: std.mem.Allocator, now_ms: u64): usize;
}

export class HostsLookupEntry {
    key: LowerName,
    a_lookup: Lookup?,
    aaaa_lookup: Lookup?,
    canonical: Name?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): HostsLookupEntry ! ResolveErr;
}

export class HostsReverseEntry {
    ip: IpAddress,
    canonical: Name,
}

export class Hosts {
    entries: std.ArrayListUnmanaged(HostsLookupEntry),
    reverse_entries: std.ArrayListUnmanaged(HostsReverseEntry),
    parsed_lines: usize,
    skipped_lines: usize,
    fn init(): Hosts;
    fn fromSystemFile(alloc: std.mem.Allocator): Hosts;
    fn fromFile(alloc: std.mem.Allocator, path: &[]u8): Hosts ! ResolveErr;
    fn parseHostsConf(alloc: std.mem.Allocator, content: &[]u8): Hosts ! ResolveErr;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): Hosts ! ResolveErr;
    fn len(): usize;
    fn isEmpty(): bool;
    fn reverseLen(): usize;
    fn getParsedLines(): usize;
    fn getSkippedLines(): usize;
    fn readHostsConf(_: auto, alloc: std.mem.Allocator, content: &[]u8): void ! ResolveErr;
    fn parseLine(_: auto, alloc: std.mem.Allocator, raw_line: &[]u8): void ! ResolveErr;
    fn findEntryIndex(key: LowerName): usize?;
    fn insertReverse(_: auto, alloc: std.mem.Allocator, ip: IpAddress, canonical: Name): void ! ResolveErr;
    fn insertIp(_: auto, alloc: std.mem.Allocator, name: Name, ip: IpAddress): void ! ResolveErr;
    fn insertIpWithCanonical(_: auto, alloc: std.mem.Allocator, name: Name, ip: IpAddress, canonical: Name?): void ! ResolveErr;
    fn insert(_: auto, alloc: std.mem.Allocator, name: Name, record_type: RecordType, lookup: &Lookup): void ! ResolveErr;
    fn insertWithCanonical(_: auto, alloc: std.mem.Allocator, name: Name, record_type: RecordType, lookup: &Lookup, canonical: Name?): void ! ResolveErr;
    fn lookupStaticHost(alloc: std.mem.Allocator, query: Query): Lookup? ! ResolveErr;
    fn lookupReverseQuery(alloc: std.mem.Allocator, query: Query): Lookup? ! ResolveErr;
    fn canonicalName(alias_name: Name): Name?;
    fn contains(name: Name): bool;
}

export enum LastSearchDirective {
    None = 0,
    Domain = 1,
    Search = 2
}

export class ResolvConfData {
    nameservers: std.ArrayListUnmanaged(IpAddress),
    domain_buf: [256]u8,
    domain_len: usize,
    search_items: std.ArrayListUnmanaged(Name),
    last_search_directive: LastSearchDirective,
    ndots: usize,
    timeout_secs: u64,
    attempts: usize,
    rotate: bool,
    edns0: bool,
    trust_ad: bool,
    use_vc: bool,
    single_request: bool,
    no_tld_query: bool,
    fn init(): ResolvConfData;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getDomainStr(): (&[]u8)?;
    fn setDomainStr(_: auto, s: &[]u8);
    fn nameserversSlice(): &[]IpAddress;
    fn searchSlice(): &[]Name;
}

export class SystemConfResult {
    config: ResolverConfig,
    opts: ResolverOpts,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getConfig(_: auto): &ResolverConfig;
    fn getOpts(): ResolverOpts;
}

export fn readSystemConf(alloc: std.mem.Allocator): SystemConfResult ! ResolveErr;
export fn readResolvConf(alloc: std.mem.Allocator, path: &[]u8): SystemConfResult ! ResolveErr;
export fn parseResolvConf(alloc: std.mem.Allocator, data: &[]u8): SystemConfResult ! ResolveErr;
export fn parseResolvConfRaw(alloc: std.mem.Allocator, data: &[]u8): ResolvConfData ! ResolveErr;
export fn intoResolverConfig(alloc: std.mem.Allocator, raw: &ResolvConfData): SystemConfResult ! ResolveErr;
export fn parseNameRelaxed(s: &[]u8): Name?;
export enum NameServerStateInner {
    Failed = 0,
    Init = 1,
    Established = 2
}

export class NameServerState {
    conn_state: NameServerStateInner,
    remote_edns: Edns?,
    last_failure_ms: u64,
    failure_count: u64,
    fn init(): NameServerState;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn reinit(_: auto);
    fn establish(_: auto, alloc: std.mem.Allocator, remote_edns: Edns?);
    fn fail(_: auto, when_ms: u64);
    fn isFailed(): bool;
    fn isInit(): bool;
    fn isEstablished(): bool;
    fn getState(): NameServerStateInner;
    fn getFailureCount(): u64;
    fn cmp(other: &NameServerState): ErrorOrdering;
}

export fn computeSrttFactor(elapsed_ms: u64, weight_secs: f64): f64;
export class NameServerStats {
    srtt_micros: u32,
    has_last_update: bool,
    last_update_ms: u64,
    queries_sent: u64,
    queries_succeeded: u64,
    queries_failed: u64,
    fn init(initial_srtt_micros: u32): NameServerStats;
    fn fromSeed(seed: u64): NameServerStats;
    fn recordRtt(_: auto, rtt_micros: u32, now_ms: u64);
    fn recordConnectionFailure(_: auto, now_ms: u64);
    fn srttMicros(): u32;
    fn decayedSrtt(now_ms: u64): f64;
    fn cmp(other: &NameServerStats, now_ms: u64): ErrorOrdering;
}

export class ExchangeOutcome {
    is_ok: bool,
    response: DnsResponse?,
    res_err: ResolveError?,
    rtt_micros: u32,
    fn ok(resp: DnsResponse, rtt_micros: u32): ExchangeOutcome;
    fn failure(e: ResolveError): ExchangeOutcome;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isOk(): bool;
    fn takeResponse(_: auto): DnsResponse?;
    fn takeError(_: auto): ResolveError?;
}

export enum UpstreamBehavior {
    Respond = 0,
    Timeout = 1,
    ConnectionRefused = 2,
    TruncateOnUdp = 3
}

export class MockUpstreamEntry {
    query: LowerQuery,
    server_filter: DnsAddr?,
    protocol_filter: Protocol?,
    behavior: UpstreamBehavior,
    response_msg: DnsMessage?,
    simulated_rtt_micros: u32,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class MockUpstreamTable {
    entries: std.ArrayListUnmanaged(MockUpstreamEntry),
    default_rcode: ResponseCode,
    total_queries: u64,
    udp_queries: u64,
    tcp_queries: u64,
    fn init(): MockUpstreamTable;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clear(_: auto, alloc: std.mem.Allocator);
    fn len(): usize;
    fn addResponse(_: auto, alloc: std.mem.Allocator, query: Query, msg: DnsMessage, rtt_micros: u32): void ! ResolveErr;
    fn addScopedEntry(_: auto, alloc: std.mem.Allocator, query: Query, server_filter: DnsAddr?, protocol_filter: Protocol?, behavior: UpstreamBehavior, msg: DnsMessage?, rtt_micros: u32): void ! ResolveErr;
    fn dispatch(_: auto, alloc: std.mem.Allocator, addr: DnsAddr, protocol: Protocol, query: Query): ExchangeOutcome ! ResolveErr;
}

export class NameServer {
    config: NameServerConfig,
    options: ResolverOpts,
    state: NameServerState,
    stats: NameServerStats,
    fn init(config: NameServerConfig, options: ResolverOpts, seed: u64): NameServer;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getConfig(): NameServerConfig;
    fn getState(_: auto): &NameServerState;
    fn getStats(_: auto): &NameServerStats;
    fn isConnected(): bool;
    fn isTrustNegativeResponses(): bool;
    fn cmp(other: &NameServer, now_ms: u64): ErrorOrdering;
    fn send(_: auto, alloc: std.mem.Allocator, query: Query, backend: &mut MockUpstreamTable, now_ms: u64): ExchangeOutcome ! ResolveErr;
}

export class NameServerPool {
    datagram_conns: std.ArrayListUnmanaged(NameServer),
    stream_conns: std.ArrayListUnmanaged(NameServer),
    options: ResolverOpts,
    backend: MockUpstreamTable,
    shuffle_counter: u64,
    tcp_fallbacks: u64,
    fn fromConfig(alloc: std.mem.Allocator, config: &ResolverConfig, options: ResolverOpts): NameServerPool ! ResolveErr;
    fn fromGroup(alloc: std.mem.Allocator, group: &NameServerConfigGroup, options: ResolverOpts): NameServerPool ! ResolveErr;
    fn fromServersSlice(alloc: std.mem.Allocator, servers: &[]NameServerConfig, options: ResolverOpts): NameServerPool ! ResolveErr;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn datagramCount(): usize;
    fn streamCount(): usize;
    fn serverCount(): usize;
    fn getTcpFallbacks(): u64;
    fn backendMut(_: auto): &mut MockUpstreamTable;
    fn datagramServersSlice(): &[]NameServer;
    fn streamServersSlice(): &[]NameServer;
    fn computeOrderedIndices(_: auto, alloc: std.mem.Allocator, servers: &[]NameServer, now_ms: u64): std.ArrayListUnmanaged(usize) ! ResolveErr;
    fn trySendGroup(_: auto, alloc: std.mem.Allocator, servers: []NameServer, query: Query, now_ms: u64): ExchangeOutcome ! ResolveErr;
    fn sendOnce(_: auto, alloc: std.mem.Allocator, query: Query, now_ms: u64): ExchangeOutcome ! ResolveErr;
    fn sendWithRetries(_: auto, alloc: std.mem.Allocator, query: Query, now_ms: u64): ExchangeOutcome ! ResolveErr;
}

export class LookupOutcome {
    lookup: Lookup?,
    err: ResolveError?,
    fn ok(lookup: Lookup): LookupOutcome;
    fn failure(err: ResolveError): LookupOutcome;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isOk(): bool;
    fn isErr(): bool;
    fn takeLookup(_: auto): Lookup?;
    fn takeError(_: auto): ResolveError?;
    fn lookupRef(_: auto): (&Lookup)?;
    fn errorRef(_: auto): (&ResolveError)?;
}

export class LookupIpOutcome {
    lookup_ip: LookupIp?,
    err: ResolveError?,
    fn ok(lookup_ip: LookupIp): LookupIpOutcome;
    fn failure(err: ResolveError): LookupIpOutcome;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isOk(): bool;
    fn isErr(): bool;
    fn takeLookupIp(_: auto): LookupIp?;
    fn takeError(_: auto): ResolveError?;
    fn errorRef(_: auto): (&ResolveError)?;
}

export class DnsSdTxtEntry {
    key_buf: [MAX_DNS_SD_KEY_LEN]u8,
    key_len: usize,
    val_buf: [MAX_DNS_SD_VAL_LEN]u8,
    val_len: usize,
    has_value: bool,
    fn parse(raw: &[]u8): DnsSdTxtEntry?;
    fn key(): &[]u8;
    fn value(): (&[]u8)?;
    fn isBooleanFlag(): bool;
    fn keyEqualsIgnoreCase(other: &[]u8): bool;
}

export class DnsSdTxtData {
    entries: std.ArrayListUnmanaged(DnsSdTxtEntry),
    fn init(): DnsSdTxtData;
    fn fromLookup(alloc: std.mem.Allocator, lookup: &Lookup): DnsSdTxtData ! ResolveErr;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn len(): usize;
    fn isEmpty(): bool;
    fn slice(): &[]DnsSdTxtEntry;
    fn get(key: &[]u8): (&[]u8)?;
    fn containsKey(key: &[]u8): bool;
}

export fn dnsSdBrowseName(domain: Name): Name ! ResolveErr;
export class CachingClient {
    pool: NameServerPool,
    lru: DnsLru,
    opts: ResolverOpts,
    preserve_intermediates: bool,
    max_cname_depth: usize,
    total_queries: u64,
    upstream_queries: u64,
    cname_chases: u64,
    fn fromConfig(alloc: std.mem.Allocator, config: &ResolverConfig, opts: ResolverOpts): CachingClient ! ResolveErr;
    fn fromParts(pool: NameServerPool, lru: DnsLru, opts: ResolverOpts): CachingClient;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clearCache(_: auto, alloc: std.mem.Allocator);
    fn poolMut(_: auto): &mut NameServerPool;
    fn poolRef(_: auto): &NameServerPool;
    fn lruMut(_: auto): &mut DnsLru;
    fn lruRef(_: auto): &DnsLru;
    fn backendMut(_: auto): &mut MockUpstreamTable;
    fn cacheStats(): LruCacheStats;
    fn getOpts(): ResolverOpts;
    fn setPreserveIntermediates(_: auto, preserve: bool);
    fn setMaxCnameDepth(_: auto, depth: usize);
    fn getTotalQueries(): u64;
    fn getUpstreamQueries(): u64;
    fn getCnameChases(): u64;
    fn lookup(_: auto, alloc: std.mem.Allocator, query: Query, now_ms: u64): LookupOutcome ! ResolveErr;
    fn lookupWithDepth(_: auto, alloc: std.mem.Allocator, query: Query, now_ms: u64, depth: usize): LookupOutcome ! ResolveErr;
    fn lookupIp(_: auto, alloc: std.mem.Allocator, name: Name, strategy: LookupIpStrategy, now_ms: u64): LookupIpOutcome ! ResolveErr;
    fn lookupDnsSdTxt(_: auto, alloc: std.mem.Allocator, service_name: Name, now_ms: u64): DnsSdTxtData ! ResolveErr;
}

export fn countHostnameDots(host: &[]u8): usize;
export class SearchNameList {
    names: std.ArrayListUnmanaged(Name),
    fn init(): SearchNameList;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn len(): usize;
    fn isEmpty(): bool;
    fn slice(): &[]Name;
    fn pushUnique(_: auto, alloc: std.mem.Allocator, name: Name): void ! ResolveErr;
}

export fn buildSearchNames(alloc: std.mem.Allocator, host_str: &[]u8, config: &ResolverConfig, opts: ResolverOpts): SearchNameList ! ResolveErr;
export fn lookupIpFromLiteral(alloc: std.mem.Allocator, ip: IpAddress, now_ms: u64): LookupIp ! ResolveErr;
export class AsyncResolver {
    config: ResolverConfig,
    opts: ResolverOpts,
    client: CachingClient,
    hosts: Hosts?,
    clock_ms: u64,
    last_error: ResolveError?,
    fn new(alloc: std.mem.Allocator, config: ResolverConfig, opts: ResolverOpts): AsyncResolver ! ResolveErr;
    fn default(alloc: std.mem.Allocator): AsyncResolver ! ResolveErr;
    fn fromSystemConf(alloc: std.mem.Allocator): AsyncResolver ! ResolveErr;
    fn fromResolvConfData(alloc: std.mem.Allocator, resolv_data: &[]u8, hosts_data: (&[]u8)?): AsyncResolver ! ResolveErr;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn configRef(_: auto): &ResolverConfig;
    fn options(): ResolverOpts;
    fn clientMut(_: auto): &mut CachingClient;
    fn clientRef(_: auto): &CachingClient;
    fn poolMut(_: auto): &mut NameServerPool;
    fn backendMut(_: auto): &mut MockUpstreamTable;
    fn cacheStats(): LruCacheStats;
    fn clearCache(_: auto, alloc: std.mem.Allocator);
    fn setClockMs(_: auto, now_ms: u64);
    fn advanceClockMs(_: auto, delta_ms: u64);
    fn nowMs(): u64;
    fn setHosts(_: auto, alloc: std.mem.Allocator, hosts: Hosts?);
    fn hostsRef(_: auto): (&Hosts)?;
    fn lastErrorRef(_: auto): (&ResolveError)?;
    fn setLastError(_: auto, alloc: std.mem.Allocator, err: ResolveError);
    fn clearLastError(_: auto, alloc: std.mem.Allocator);
    fn tryHostsLookup(_: auto, alloc: std.mem.Allocator, query: Query): Lookup? ! ResolveErr;
    fn tryHostsLookupIp(_: auto, alloc: std.mem.Allocator, name: Name, strategy: LookupIpStrategy): LookupIp? ! ResolveErr;
    fn lookupWithOutcome(_: auto, alloc: std.mem.Allocator, host: &[]u8, record_type: RecordType): LookupOutcome ! ResolveErr;
    fn lookup(_: auto, alloc: std.mem.Allocator, host: &[]u8, record_type: RecordType): Lookup ! ResolveErr;
    fn lookupIpWithOutcome(_: auto, alloc: std.mem.Allocator, host: &[]u8): LookupIpOutcome ! ResolveErr;
    fn lookupIp(_: auto, alloc: std.mem.Allocator, host: &[]u8): LookupIp ! ResolveErr;
    fn ipv4Lookup(_: auto, alloc: std.mem.Allocator, host: &[]u8): Ipv4Lookup ! ResolveErr;
    fn ipv6Lookup(_: auto, alloc: std.mem.Allocator, host: &[]u8): Ipv6Lookup ! ResolveErr;
    fn reverseLookup(_: auto, alloc: std.mem.Allocator, ip: IpAddress): ReverseLookup ! ResolveErr;
    fn mxLookup(_: auto, alloc: std.mem.Allocator, host: &[]u8): MxLookup ! ResolveErr;
    fn txtLookup(_: auto, alloc: std.mem.Allocator, host: &[]u8): TxtLookup ! ResolveErr;
    fn srvLookup(_: auto, alloc: std.mem.Allocator, host: &[]u8): SrvLookup ! ResolveErr;
    fn soaLookup(_: auto, alloc: std.mem.Allocator, host: &[]u8): SoaLookup ! ResolveErr;
    fn nsLookup(_: auto, alloc: std.mem.Allocator, host: &[]u8): NsLookup ! ResolveErr;
    fn tlsaLookup(_: auto, alloc: std.mem.Allocator, host: &[]u8): TlsaLookup ! ResolveErr;
    fn caaLookup(_: auto, alloc: std.mem.Allocator, host: &[]u8): CaaLookup ! ResolveErr;
    fn naptrLookup(_: auto, alloc: std.mem.Allocator, host: &[]u8): NaptrLookup ! ResolveErr;
    fn dnsSdTxtLookup(_: auto, alloc: std.mem.Allocator, host: &[]u8): DnsSdTxtData ! ResolveErr;
}

export class Resolver {
    inner: AsyncResolver,
    fn new(alloc: std.mem.Allocator, config: ResolverConfig, opts: ResolverOpts): Resolver ! ResolveErr;
    fn default(alloc: std.mem.Allocator): Resolver ! ResolveErr;
    fn fromSystemConf(alloc: std.mem.Allocator): Resolver ! ResolveErr;
    fn fromResolvConfData(alloc: std.mem.Allocator, resolv_data: &[]u8, hosts_data: (&[]u8)?): Resolver ! ResolveErr;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn asyncResolverMut(_: auto): &mut AsyncResolver;
    fn configRef(_: auto): &ResolverConfig;
    fn options(): ResolverOpts;
    fn backendMut(_: auto): &mut MockUpstreamTable;
    fn cacheStats(): LruCacheStats;
    fn clearCache(_: auto, alloc: std.mem.Allocator);
    fn setClockMs(_: auto, now_ms: u64);
    fn advanceClockMs(_: auto, delta_ms: u64);
    fn nowMs(): u64;
    fn setHosts(_: auto, alloc: std.mem.Allocator, hosts: Hosts?);
    fn lastErrorRef(_: auto): (&ResolveError)?;
    fn lookup(_: auto, alloc: std.mem.Allocator, host: &[]u8, record_type: RecordType): Lookup ! ResolveErr;
    fn lookupIp(_: auto, alloc: std.mem.Allocator, host: &[]u8): LookupIp ! ResolveErr;
    fn ipv4Lookup(_: auto, alloc: std.mem.Allocator, host: &[]u8): Ipv4Lookup ! ResolveErr;
    fn ipv6Lookup(_: auto, alloc: std.mem.Allocator, host: &[]u8): Ipv6Lookup ! ResolveErr;
    fn reverseLookup(_: auto, alloc: std.mem.Allocator, ip: IpAddress): ReverseLookup ! ResolveErr;
    fn mxLookup(_: auto, alloc: std.mem.Allocator, host: &[]u8): MxLookup ! ResolveErr;
    fn txtLookup(_: auto, alloc: std.mem.Allocator, host: &[]u8): TxtLookup ! ResolveErr;
    fn srvLookup(_: auto, alloc: std.mem.Allocator, host: &[]u8): SrvLookup ! ResolveErr;
    fn soaLookup(_: auto, alloc: std.mem.Allocator, host: &[]u8): SoaLookup ! ResolveErr;
    fn nsLookup(_: auto, alloc: std.mem.Allocator, host: &[]u8): NsLookup ! ResolveErr;
    fn tlsaLookup(_: auto, alloc: std.mem.Allocator, host: &[]u8): TlsaLookup ! ResolveErr;
    fn caaLookup(_: auto, alloc: std.mem.Allocator, host: &[]u8): CaaLookup ! ResolveErr;
    fn naptrLookup(_: auto, alloc: std.mem.Allocator, host: &[]u8): NaptrLookup ! ResolveErr;
    fn dnsSdTxtLookup(_: auto, alloc: std.mem.Allocator, host: &[]u8): DnsSdTxtData ! ResolveErr;
}

