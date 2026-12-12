// Source: crates.io/trust-dns-resolver@0.23.2 (src/name_server/*.rs)
// Upstream NameServer, NameServerState, NameServerStats (EWMA SRTT with time decay),
// NameServerPool (SRTT/UserProvided ordering, UDP->TCP failover, concurrent dispatch,
// retry policy, and pluggable transport/mock backend for deterministic testing).

import {
    Query,
    LowerQuery,
    Edns,
    DnsMessage,
    DnsRequest,
    DnsRequestOptions,
    DnsResponse,
    ResponseCode,
    Record,
    Protocol,
    DnsAddr,
} from "trust-dns-proto";
import {
    ResolveErr,
    ResolveError,
    ResolveErrorKind,
    ResolveIoKind,
    ErrorOrdering,
} from "./error.cp";
import {
    NameServerConfig,
    NameServerConfigGroup,
    ResolverConfig,
    ResolverOpts,
    ServerOrderingStrategy,
} from "./config.cp";

const std = @import("std");

/// Constant SRTT penalty added on connection failure (150 ms in microseconds).
pub const CONNECTION_FAILURE_PENALTY_US: u32 = 150000;
/// Maximum SRTT cap (5 seconds in microseconds).
pub const MAX_SRTT_MICROS: u32 = 5000000;
/// EWMA weight (in seconds) for incorporating fresh RTT measurements.
pub const SRTT_UPDATE_WEIGHT_SECS: f64 = 3.0;
/// Decay weight (in seconds) for downwards SRTT decay at server-ranking read time.
pub const SRTT_DECAY_WEIGHT_SECS: f64 = 180.0;

// ============================================================================
// NameServerState (Connection Health State Machine)
// ============================================================================

/// Internal connection state discriminant ordered by preference (`Established > Init > Failed`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum NameServerStateInner: u8 {
    /// Connection failed (e.g. timeout or socket error); must reconnect before reuse.
    Failed = 0,
    /// Initial state before first successful exchange; EDNS will be negotiated.
    Init = 1,
    /// Successful communication established with the remote server.
    Established = 2,

    pub fn priority(): u8 {
        return switch (_) {
            .Failed => 0,
            .Init => 1,
            .Established => 2,
        };
    }

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Failed => "Failed",
            .Init => "Init",
            .Established => "Established",
        };
    }
}

/// Tracks connection lifecycle and negotiated remote EDNS capabilities for a `NameServer`.
pub struct NameServerState {
    conn_state: NameServerStateInner = NameServerStateInner.Init,
    remote_edns: Edns? = null,
    last_failure_ms: u64 = 0,
    failure_count: u64 = 0,

    pub static fn init(): NameServerState {
        return NameServerState {
            conn_state: NameServerStateInner.Init,
            remote_edns: null,
            last_failure_ms: 0,
            failure_count: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.remote_edns != null) {
            _.remote_edns.?.deinit(alloc);
            _.remote_edns = null;
        }
    }

    pub fn reinit(*_) {
        _.conn_state = NameServerStateInner.Init;
    }

    pub fn establish(*_, alloc: std.mem.Allocator, remote_edns: Edns?) {
        if (remote_edns != null) {
            if (_.remote_edns != null) {
                _.remote_edns.?.deinit(alloc);
            }
            _.remote_edns = remote_edns;
        }
        _.conn_state = NameServerStateInner.Established;
    }

    pub fn fail(*_, when_ms: u64) {
        _.conn_state = NameServerStateInner.Failed;
        _.last_failure_ms = when_ms;
        _.failure_count += 1;
    }

    pub fn isFailed(): bool {
        return _.conn_state == NameServerStateInner.Failed;
    }

    pub fn isInit(): bool {
        return _.conn_state == NameServerStateInner.Init;
    }

    pub fn isEstablished(): bool {
        return _.conn_state == NameServerStateInner.Established;
    }

    pub fn getState(): NameServerStateInner {
        return _.conn_state;
    }

    pub fn getFailureCount(): u64 {
        return _.failure_count;
    }

    /// Compare two states by priority (`Established > Init > Failed`).
    pub fn cmp(other: *const NameServerState): ErrorOrdering {
        const a = _.conn_state.priority();
        const b = other.conn_state.priority();
        if (a < b) {
            return ErrorOrdering.Less;
        }
        if (a > b) {
            return ErrorOrdering.Greater;
        }
        return ErrorOrdering.Equal;
    }
}

// ============================================================================
// NameServerStats (EWMA Smoothed Round-Trip Time + Time-Based Decay)
// ============================================================================

/// Compute exponential decay factor `e^(-max(elapsed_secs, 1.0) / weight)`.
pub fn computeSrttFactor(elapsed_ms: u64, weight_secs: f64): f64 {
    const elapsed_secs_raw = (elapsed_ms as f64) / 1000.0;
    const clamped_secs = if (elapsed_secs_raw < 1.0) 1.0 else elapsed_secs_raw;
    const exponent = -clamped_secs / weight_secs;
    return @exp(exponent);
}

/// Performance statistics and EWMA SRTT tracker for a single upstream `NameServer`.
@[Copy, Clone, Debug]
pub struct NameServerStats {
    /// Smoothed round-trip time in microseconds.
    srtt_micros: u32 = 10,
    /// Whether `srtt_micros` has received at least one update.
    has_last_update: bool = false,
    /// Timestamp (ms) of the last SRTT update.
    last_update_ms: u64 = 0,
    /// Telemetry counters.
    queries_sent: u64 = 0,
    queries_succeeded: u64 = 0,
    queries_failed: u64 = 0,

    pub static fn init(initial_srtt_micros: u32): NameServerStats {
        const clamped = if (initial_srtt_micros == 0) 1 else initial_srtt_micros;
        return NameServerStats {
            srtt_micros: clamped,
            has_last_update: false,
            last_update_ms: 0,
            queries_sent: 0,
            queries_succeeded: 0,
            queries_failed: 0,
        };
    }

    /// Initialize with a deterministic low initial SRTT in `[1, 31]` microseconds derived from `seed`.
    pub static fn fromSeed(seed: u64): NameServerStats {
        const initial: u32 = ((seed % 31) + 1) as u32;
        return NameServerStats.init(initial);
    }

    /// Record a measured query RTT in microseconds at `now_ms`.
    pub fn recordRtt(*_, rtt_micros: u32, now_ms: u64) {
        _.queries_succeeded += 1;
        if (!_.has_last_update) {
            _.srtt_micros = if (rtt_micros > MAX_SRTT_MICROS) MAX_SRTT_MICROS else rtt_micros;
            _.has_last_update = true;
            _.last_update_ms = now_ms;
            return;
        }
        const elapsed_ms = if (now_ms > _.last_update_ms) now_ms - _.last_update_ms else 0;
        const factor = computeSrttFactor(elapsed_ms, SRTT_UPDATE_WEIGHT_SECS);
        const new_srtt_f = (1.0 - factor) * (rtt_micros as f64) + factor * (_.srtt_micros as f64);
        const rounded: u32 = if (new_srtt_f >= (MAX_SRTT_MICROS as f64))
            MAX_SRTT_MICROS
        else if (new_srtt_f <= 0.0)
            0
        else
            ((new_srtt_f + 0.5) as u32);
        _.srtt_micros = rounded;
        _.last_update_ms = now_ms;
    }

    /// Record a connection failure at `now_ms`, applying `CONNECTION_FAILURE_PENALTY_US`.
    pub fn recordConnectionFailure(*_, now_ms: u64) {
        _.queries_failed += 1;
        if (!_.has_last_update) {
            _.srtt_micros = CONNECTION_FAILURE_PENALTY_US;
            _.has_last_update = true;
            _.last_update_ms = now_ms;
            return;
        }
        const sum: u64 = (_.srtt_micros as u64) + (CONNECTION_FAILURE_PENALTY_US as u64);
        _.srtt_micros = if (sum > (MAX_SRTT_MICROS as u64)) MAX_SRTT_MICROS else (sum as u32);
        _.last_update_ms = now_ms;
    }

    pub fn srttMicros(): u32 {
        return _.srtt_micros;
    }

    /// Return the SRTT value after applying downwards time-based decay at `now_ms`.
    pub fn decayedSrtt(now_ms: u64): f64 {
        const srtt_f = _.srtt_micros as f64;
        if (!_.has_last_update) {
            return srtt_f;
        }
        const elapsed_ms = if (now_ms > _.last_update_ms) now_ms - _.last_update_ms else 0;
        return srtt_f * computeSrttFactor(elapsed_ms, SRTT_DECAY_WEIGHT_SECS);
    }

    /// Compare two `NameServerStats` by their decayed SRTT (lower SRTT is preferred -> `Less`).
    pub fn cmp(other: *const NameServerStats, now_ms: u64): ErrorOrdering {
        const a = _.decayedSrtt(now_ms);
        const b = other.decayedSrtt(now_ms);
        if (a < b) {
            return ErrorOrdering.Less;
        }
        if (a > b) {
            return ErrorOrdering.Greater;
        }
        return ErrorOrdering.Equal;
    }
}

// ============================================================================
// UpstreamResponse & Pluggable Mock/In-Process Transport Backend
// ============================================================================

/// Outcome returned by a single `NameServer.send` or `NameServerPool.send` exchange.
pub struct ExchangeOutcome {
    is_ok: bool = false;
    response: DnsResponse? = null;
    res_err: ResolveError? = null;
    rtt_micros: u32 = 0;

    pub static fn ok(resp: DnsResponse, rtt_micros: u32): ExchangeOutcome {
        return ExchangeOutcome {
            is_ok: true,
            response: resp,
            res_err: null,
            rtt_micros: rtt_micros,
        };
    }

    pub static fn failure(e: ResolveError): ExchangeOutcome {
        return ExchangeOutcome {
            is_ok: false,
            response: null,
            res_err: e,
            rtt_micros: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.response != null) {
            _.response.?.deinit(alloc);
            _.response = null;
        }
        if (_.res_err != null) {
            _.res_err.?.deinit(alloc);
            _.res_err = null;
        }
    }

    pub fn isOk(): bool {
        return _.is_ok && _.response != null;
    }

    pub fn takeResponse(*_): DnsResponse? {
        const r = _.response;
        _.response = null;
        return r;
    }

    pub fn takeError(*_): ResolveError? {
        const e = _.res_err;
        _.res_err = null;
        return e;
    }
}

/// Fault injection mode for a mock upstream server entry.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum UpstreamBehavior: u8 {
    /// Respond normally with the stored `DnsMessage`.
    Respond = 0,
    /// Simulate a request timeout.
    Timeout = 1,
    /// Simulate a connection-refused I/O error.
    ConnectionRefused = 2,
    /// Return a truncated (`TC=1`) response on UDP, full response on TCP.
    TruncateOnUdp = 3,
}

/// A mock DNS zone/response entry keyed by `LowerQuery` (and optionally scoped to a server address).
pub struct MockUpstreamEntry {
    query: LowerQuery = LowerQuery.fromQuery(Query.new());
    server_filter: DnsAddr? = null;
    protocol_filter: Protocol? = null;
    behavior: UpstreamBehavior = UpstreamBehavior.Respond;
    response_msg: DnsMessage? = null;
    simulated_rtt_micros: u32 = 1500;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.response_msg != null) {
            _.response_msg.?.deinit(alloc);
            _.response_msg = null;
        }
    }
}

/// Deterministic in-process upstream table used by `NameServerPool` for offline/unit/integration
/// resolution without requiring live internet access.
pub struct MockUpstreamTable {
    entries: std.ArrayListUnmanaged(MockUpstreamEntry) = std.ArrayListUnmanaged(MockUpstreamEntry).empty;
    default_rcode: ResponseCode = ResponseCode.NXDomain;
    total_queries: u64 = 0;
    udp_queries: u64 = 0;
    tcp_queries: u64 = 0;

    pub static fn init(): MockUpstreamTable {
        return MockUpstreamTable {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.entries.items[i].deinit(alloc);
            i += 1;
        }
        _.entries.deinit(alloc);
    }

    pub fn clear(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.entries.items[i].deinit(alloc);
            i += 1;
        }
        _.entries.clearRetainingCapacity();
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    /// Register a `DnsMessage` response for `query` (matching any server/protocol).
    pub fn addResponse(
        *_,
        alloc: std.mem.Allocator,
        query: Query,
        msg: DnsMessage,
        rtt_micros: u32,
    ): ResolveErr!void {
        _.entries.append(alloc, MockUpstreamEntry {
            query: query.toLower(),
            server_filter: null,
            protocol_filter: null,
            behavior: UpstreamBehavior.Respond,
            response_msg: msg,
            simulated_rtt_micros: rtt_micros,
        }) catch {
            return ResolveErr.OutOfMemory;
        };
    }

    /// Register a server-scoped behavior (e.g. `Timeout`, `ConnectionRefused`, `TruncateOnUdp`).
    pub fn addScopedEntry(
        *_,
        alloc: std.mem.Allocator,
        query: Query,
        server_filter: DnsAddr?,
        protocol_filter: Protocol?,
        behavior: UpstreamBehavior,
        msg: DnsMessage?,
        rtt_micros: u32,
    ): ResolveErr!void {
        _.entries.append(alloc, MockUpstreamEntry {
            query: query.toLower(),
            server_filter: server_filter,
            protocol_filter: protocol_filter,
            behavior: behavior,
            response_msg: msg,
            simulated_rtt_micros: rtt_micros,
        }) catch {
            return ResolveErr.OutOfMemory;
        };
    }

    /// Dispatch a query against this mock upstream table for a given server `(addr, protocol)`.
    pub fn dispatch(
        *_,
        alloc: std.mem.Allocator,
        addr: DnsAddr,
        protocol: Protocol,
        query: Query,
    ): ResolveErr!ExchangeOutcome {
        _.total_queries += 1;
        if (protocol.isDatagram()) {
            _.udp_queries += 1;
        } else {
            _.tcp_queries += 1;
        }

        const q_lower = query.toLower();
        // Search most-specific (server/protocol-filtered) entries first, then wildcard entries.
        let matched_idx: usize? = null;
        let i: usize = 0;
        while (i < _.entries.items.len) {
            const e = _.entries.items[i];
            if (e.query.equals(q_lower)) {
                let server_ok = true;
                if (sf := e.server_filter) {
                    server_ok = sf.equals(addr);
                }
                let proto_ok = true;
                if (pf := e.protocol_filter) {
                    proto_ok = pf == protocol;
                }
                if (server_ok && proto_ok) {
                    if (e.server_filter != null || e.protocol_filter != null) {
                        matched_idx = i;
                        break;
                    }
                    if (matched_idx == null) {
                        matched_idx = i;
                    }
                }
            }
            i += 1;
        }

        if (idx := matched_idx) {
            const entry = _.entries.items[idx];
            if (entry.behavior == UpstreamBehavior.Timeout) {
                return ExchangeOutcome.failure(ResolveError.timeout());
            }
            if (entry.behavior == UpstreamBehavior.ConnectionRefused) {
                return ExchangeOutcome.failure(
                    ResolveError.fromIo(ResolveIoKind.ConnectionRefused, "connection refused"),
                );
            }
            if (entry.response_msg != null) {
                let cloned_msg = entry.response_msg.?.clone(alloc) catch {
                    return ResolveErr.OutOfMemory;
                };
                if (entry.behavior == UpstreamBehavior.TruncateOnUdp && protocol.isDatagram()) {
                    cloned_msg.setTruncated(true);
                }
                const resp = DnsResponse.fromMessage(alloc, cloned_msg, addr, protocol) catch {
                    cloned_msg.deinit(alloc);
                    return ResolveErr.Proto;
                };
                return ExchangeOutcome.ok(resp, entry.simulated_rtt_micros);
            }
        }

        // Default NXDOMAIN response when no entry matches.
        let nx_msg = DnsMessage.new();
        nx_msg.setResponseCode(_.default_rcode);
        nx_msg.addQuery(alloc, query) catch {
            nx_msg.deinit(alloc);
            return ResolveErr.OutOfMemory;
        };
        const nx_resp = DnsResponse.fromMessage(alloc, nx_msg, addr, protocol) catch {
            nx_msg.deinit(alloc);
            return ResolveErr.Proto;
        };
        return ExchangeOutcome.ok(nx_resp, 1000);
    }
}

// ============================================================================
// NameServer (Single Upstream Endpoint with State & Stats)
// ============================================================================

/// Represents a single configured upstream DNS server, its connection state, and SRTT stats.
pub struct NameServer {
    config: NameServerConfig = NameServerConfig.udp(DnsAddr.localhostV4(53)),
    options: ResolverOpts = ResolverOpts.default(),
    state: NameServerState = NameServerState.init(),
    stats: NameServerStats = NameServerStats.init(10),

    pub static fn init(
        config: NameServerConfig,
        options: ResolverOpts,
        seed: u64,
    ): NameServer {
        return NameServer {
            config: config,
            options: options,
            state: NameServerState.init(),
            stats: NameServerStats.fromSeed(seed),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.state.deinit(alloc);
    }

    pub fn getConfig(): NameServerConfig {
        return _.config;
    }

    pub fn getState(*_): *const NameServerState {
        return &_.state;
    }

    pub fn getStats(*_): *const NameServerStats {
        return &_.stats;
    }

    pub fn isConnected(): bool {
        return !_.state.isFailed();
    }

    pub fn isTrustNegativeResponses(): bool {
        return _.config.trust_negative_responses;
    }

    /// Compare two `NameServer`s by decayed SRTT (for `ServerOrderingStrategy.QueryStatistics`).
    pub fn cmp(other: *const NameServer, now_ms: u64): ErrorOrdering {
        return _.stats.cmp(&other.stats, now_ms);
    }

    /// Send a DNS query through this `NameServer`, updating its `NameServerState` and `NameServerStats`.
    pub fn send(
        *_,
        alloc: std.mem.Allocator,
        query: Query,
        backend: *MockUpstreamTable,
        now_ms: u64,
    ): ResolveErr!ExchangeOutcome {
        _.stats.queries_sent += 1;
        if (_.state.isFailed()) {
            _.state.reinit();
        }

        let outcome = backend.dispatch(alloc, _.config.socket_addr, _.config.protocol, query)?;
        if (!outcome.isOk()) {
            _.state.fail(now_ms);
            _.stats.recordConnectionFailure(now_ms);
            return outcome;
        }

        // Evaluate response RCODE / empty-answer classification.
        const resp_ptr = &outcome.response.?;
        const classified: ResolveError? = ResolveError.classifyResponse(
            alloc,
            resp_ptr,
            _.config.trust_negative_responses,
        ) catch |e| return e;

        if (neg_err := classified) {
            // Note: server responded (not a connection failure), so state is Established,
            // unless it's a hard server error like ServFail/Refused.
            const rcode = neg_err.getResponseCode() ?? (ResponseCode.ServFail);
            const code_u16 = rcode.toU16();
            if (code_u16 == 0 || code_u16 == 3) {
                _.state.establish(alloc, null);
                _.stats.recordRtt(outcome.rtt_micros, now_ms);
            } else {
                _.stats.recordConnectionFailure(now_ms);
            }
            outcome.deinit(alloc);
            return ExchangeOutcome.failure(neg_err);
        }

        _.state.establish(alloc, null);
        _.stats.recordRtt(outcome.rtt_micros, now_ms);
        return outcome;
    }
}

// ============================================================================
// NameServerPool (Datagram + Stream Pool with Ordering, Failover & Retries)
// ============================================================================

/// Pool of upstream `NameServer`s partitioned into datagram (UDP/mDNS) and stream (TCP/TLS/HTTPS/QUIC)
/// connections, with SRTT ranking, concurrent dispatch batches, UDP->TCP truncation/error fallback,
/// and retry loop semantics.
pub struct NameServerPool {
    datagram_conns: std.ArrayListUnmanaged(NameServer) = std.ArrayListUnmanaged(NameServer).empty;
    stream_conns: std.ArrayListUnmanaged(NameServer) = std.ArrayListUnmanaged(NameServer).empty;
    options: ResolverOpts = ResolverOpts.default(),
    backend: MockUpstreamTable = MockUpstreamTable.init(),
    shuffle_counter: u64 = 0,
    tcp_fallbacks: u64 = 0,

    pub static fn fromConfig(
        alloc: std.mem.Allocator,
        config: *const ResolverConfig,
        options: ResolverOpts,
    ): ResolveErr!NameServerPool {
        return NameServerPool.fromServersSlice(alloc, config.nameServersSlice(), options);
    }

    pub static fn fromGroup(
        alloc: std.mem.Allocator,
        group: *const NameServerConfigGroup,
        options: ResolverOpts,
    ): ResolveErr!NameServerPool {
        return NameServerPool.fromServersSlice(alloc, group.slice(), options);
    }

    pub static fn fromServersSlice(
        alloc: std.mem.Allocator,
        servers: []const NameServerConfig,
        options: ResolverOpts,
    ): ResolveErr!NameServerPool {
        let pool = NameServerPool {
            datagram_conns: std.ArrayListUnmanaged(NameServer).empty,
            stream_conns: std.ArrayListUnmanaged(NameServer).empty,
            options: options,
            backend: MockUpstreamTable.init(),
            shuffle_counter: 0,
            tcp_fallbacks: 0,
        };

        let i: usize = 0;
        while (i < servers.len) {
            const ns = NameServer.init(servers[i], options, (i as u64) + 1);
            if (servers[i].isDatagram()) {
                pool.datagram_conns.append(alloc, ns) catch {
                    pool.deinit(alloc);
                    return ResolveErr.OutOfMemory;
                };
            } else {
                pool.stream_conns.append(alloc, ns) catch {
                    pool.deinit(alloc);
                    return ResolveErr.OutOfMemory;
                };
            }
            i += 1;
        }
        return pool;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.datagram_conns.items.len) {
            _.datagram_conns.items[i].deinit(alloc);
            i += 1;
        }
        _.datagram_conns.deinit(alloc);

        let j: usize = 0;
        while (j < _.stream_conns.items.len) {
            _.stream_conns.items[j].deinit(alloc);
            j += 1;
        }
        _.stream_conns.deinit(alloc);

        _.backend.deinit(alloc);
    }

    pub fn datagramCount(): usize {
        return _.datagram_conns.items.len;
    }

    pub fn streamCount(): usize {
        return _.stream_conns.items.len;
    }

    pub fn serverCount(): usize {
        return _.datagram_conns.items.len + _.stream_conns.items.len;
    }

    pub fn getTcpFallbacks(): u64 {
        return _.tcp_fallbacks;
    }

    pub fn backendMut(*_): *MockUpstreamTable {
        return &_.backend;
    }

    pub fn datagramServersSlice(): []const NameServer {
        return _.datagram_conns.items;
    }

    pub fn streamServersSlice(): []const NameServer {
        return _.stream_conns.items;
    }

    /// Compute the ordered index list for a slice of `NameServer`s according to
    /// `options.server_ordering_strategy` and `options.shuffle_dns_servers`.
    pub fn computeOrderedIndices(
        *_,
        alloc: std.mem.Allocator,
        servers: []const NameServer,
        now_ms: u64,
    ): ResolveErr!std.ArrayListUnmanaged(usize) {
        let indices = std.ArrayListUnmanaged(usize).empty;
        indices.ensureTotalCapacity(alloc, servers.len) catch {
            return ResolveErr.OutOfMemory;
        };
        let i: usize = 0;
        while (i < servers.len) {
            indices.appendAssumeCapacity(i);
            i += 1;
        }

        if (servers.len <= 1) {
            return indices;
        }

        if (_.options.shuffle_dns_servers) {
            _.shuffle_counter += 1;
            const shift = (_.shuffle_counter as usize) % servers.len;
            let k: usize = 0;
            while (k < servers.len) {
                indices.items[k] = (k + shift) % servers.len;
                k += 1;
            }
            return indices;
        }

        if (_.options.server_ordering_strategy == ServerOrderingStrategy.QueryStatistics) {
            // Insertion sort by decayed SRTT (ascending: lowest latency first).
            let a: usize = 1;
            while (a < indices.items.len) {
                const key_idx = indices.items[a];
                let b: usize = a;
                while (b > 0) {
                    const prev_idx = indices.items[b - 1];
                    const ord = servers[key_idx].cmp(&servers[prev_idx], now_ms);
                    if (ord.isLess()) {
                        indices.items[b] = prev_idx;
                        b -= 1;
                    } else {
                        break;
                    }
                }
                indices.items[b] = key_idx;
                a += 1;
            }
        }

        return indices;
    }

    /// Try sending `query` across a slice of `NameServer`s (datagram or stream) with
    /// ordering, `trust_negative_responses` short-circuiting, and error-specificity selection.
    fn trySendGroup(
        *_,
        alloc: std.mem.Allocator,
        servers: []NameServer,
        query: Query,
        now_ms: u64,
    ): ResolveErr!ExchangeOutcome {
        if (servers.len == 0) {
            return ExchangeOutcome.failure(ResolveError.noConnections());
        }

        let order = _.computeOrderedIndices(alloc, servers, now_ms)?;
        defer order.deinit(alloc);

        let best_err: ResolveError? = null;
        let idx_pos: usize = 0;
        while (idx_pos < order.items.len) {
            const srv_idx = order.items[idx_pos];
            let outcome = servers[srv_idx].send(alloc, query, &_.backend, now_ms)?;
            if (outcome.isOk()) {
                if (best_err != null) {
                    best_err.?.deinit(alloc);
                }
                return outcome;
            }

            if (cur_err := outcome.takeError()) {
                // Short-circuit on trusted negative response (authoritative NXDOMAIN/NODATA).
                if (cur_err.isNoRecordsFound() && cur_err.isTrustedNegative()) {
                    if (best_err != null) {
                        best_err.?.deinit(alloc);
                    }
                    outcome.deinit(alloc);
                    return ExchangeOutcome.failure(cur_err);
                }
                // Keep the most specific error across failed servers.
                if (best_err == null) {
                    best_err = cur_err;
                } else {
                    const ord = cur_err.cmpSpecificity(&best_err.?);
                    if (ord.isGreater()) {
                        best_err.?.deinit(alloc);
                        best_err = cur_err;
                    } else {
                        let drop_e = cur_err;
                        drop_e.deinit(alloc);
                    }
                }
            }
            outcome.deinit(alloc);
            idx_pos += 1;
        }

        if (e := best_err) {
            return ExchangeOutcome.failure(e);
        }
        return ExchangeOutcome.failure(ResolveError.noConnections());
    }

    /// Execute a single pool exchange: try datagram (UDP) servers first; fall back to stream (TCP)
    /// servers if no datagram servers exist, if the UDP response was truncated (`TC=1`), or if
    /// `options.try_tcp_on_error` is enabled and UDP failed.
    pub fn sendOnce(
        *_,
        alloc: std.mem.Allocator,
        query: Query,
        now_ms: u64,
    ): ResolveErr!ExchangeOutcome {
        if (_.datagram_conns.items.len == 0 && _.stream_conns.items.len == 0) {
            return ExchangeOutcome.failure(ResolveError.noConnections());
        }

        if (_.datagram_conns.items.len > 0) {
            let udp_out = _.trySendGroup(alloc, _.datagram_conns.items, query, now_ms)?;
            if (udp_out.isOk()) {
                if (!udp_out.response.?.isTruncated()) {
                    return udp_out;
                }
                // Truncated UDP response (TC=1): fall back to TCP stream servers if available.
                if (_.stream_conns.items.len > 0) {
                    udp_out.deinit(alloc);
                    _.tcp_fallbacks += 1;
                    return _.trySendGroup(alloc, _.stream_conns.items, query, now_ms);
                }
                return udp_out;
            }

            // UDP failed: fall back to TCP if `try_tcp_on_error` is true and error is not a trusted NX.
            const should_fallback = _.options.try_tcp_on_error
                && _.stream_conns.items.len > 0
                && !(udp_out.res_err != null && udp_out.res_err.?.isTrustedNegative());
            if (should_fallback) {
                udp_out.deinit(alloc);
                _.tcp_fallbacks += 1;
                return _.trySendGroup(alloc, _.stream_conns.items, query, now_ms);
            }
            return udp_out;
        }

        return _.trySendGroup(alloc, _.stream_conns.items, query, now_ms);
    }

    /// Execute a query with retry logic governed by `options.attempts` (mirrors `RetryDnsHandle`).
    pub fn sendWithRetries(
        *_,
        alloc: std.mem.Allocator,
        query: Query,
        now_ms: u64,
    ): ResolveErr!ExchangeOutcome {
        const max_attempts = if (_.options.attempts == 0) 1 else _.options.attempts;
        let attempt: usize = 0;
        let last_err: ResolveError? = null;

        while (attempt < max_attempts) {
            let out = _.sendOnce(alloc, query, now_ms + ((attempt as u64) * 10))?;
            if (out.isOk()) {
                if (last_err != null) {
                    last_err.?.deinit(alloc);
                }
                return out;
            }
            if (e := out.takeError()) {
                const retryable = e.shouldRetry();
                if (last_err != null) {
                    last_err.?.deinit(alloc);
                }
                last_err = e;
                out.deinit(alloc);
                if (!retryable) {
                    break;
                }
            } else {
                out.deinit(alloc);
                break;
            }
            attempt += 1;
        }

        if (e := last_err) {
            return ExchangeOutcome.failure(e);
        }
        return ExchangeOutcome.failure(ResolveError.noConnections());
    }
}
