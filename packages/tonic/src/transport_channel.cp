// Source: crates.io/tonic (https://github.com/hyperium/tonic)
// Client transport `Endpoint`, `Channel`, P2C load balancer, `UdsConnector`,
// and HTTP/2 client connection settings (`tonic::transport::channel`).

import { bytesEqual } from "./metadata_encoding.cp";
import { Code, NetSocketAddr, Status } from "./status.cp";
import {
    GrpcService,
    HttpRequestEnvelope,
    HttpResponseEnvelope,
} from "./client.cp";
import {
    ClientTlsConfig,
    TlsConnector,
    TransportError,
} from "./transport_error_tls.cp";
import {
    AddOrigin,
    DiscoveryChange,
    DiscoveryChangeKind,
    EndpointUri,
    Reconnect,
    ReconnectState,
    SharedExec,
    UserAgent,
} from "./transport_channel_service.cp";

const FEATURE_TRANSPORT: bool = true;
const FEATURE_CHANNEL: bool = true;
const FEATURE_TLS_RING: bool = true;

/// Default HTTP/2 initial stream window size (64 KiB - 1).
pub const DEFAULT_INITIAL_STREAM_WINDOW_SIZE: u32 = 65535;

/// Default HTTP/2 initial connection window size (64 KiB - 1).
pub const DEFAULT_INITIAL_CONNECTION_WINDOW_SIZE: u32 = 65535;

/// Default channel request buffer size (`tonic::transport::channel::DEFAULT_BUFFER_SIZE`).
pub const DEFAULT_CHANNEL_BUFFER_SIZE: usize = 1024;

/// Maximum endpoints managed by a single load-balanced `Channel`.
pub const MAX_BALANCED_ENDPOINTS: usize = 32;

/// Rate limit configuration (`max_requests` per `interval_ms`).
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct RateLimitConfig {
    pub limit: u64,
    pub duration_ms: u64,
}

/// HTTP/2 keep-alive configuration for a client `Endpoint`.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct Http2KeepAliveConfig {
    pub interval_ms: u64?,
    pub timeout_ms: u64?,
    pub while_idle: bool,

    /// Creates a disabled default `Http2KeepAliveConfig`.
    pub static fn default(): Http2KeepAliveConfig {
        return Http2KeepAliveConfig {
            interval_ms: null,
            timeout_ms: null,
            while_idle: false,
        };
    }
}

/// Client transport endpoint configuration builder (`tonic::transport::Endpoint`).
///
/// Configures URI, TLS, timeouts, TCP keepalive/nodelay, HTTP/2 flow-control windows,
/// keep-alive pings, concurrency limits, rate limits, and custom user-agent.
@[Clone, Debug]
pub struct Endpoint {
    /// Target endpoint URI.
    pub target_uri: EndpointUri,
    /// Optional custom origin URI override.
    pub origin_override: EndpointUri?,
    /// Optional custom `user-agent` header.
    pub user_agent_cfg: UserAgent,
    /// Optional overall request timeout in milliseconds.
    pub request_timeout_ms: u64?,
    /// Optional TCP/TLS connect timeout in milliseconds.
    pub connect_timeout_ms: u64?,
    /// Optional TCP keepalive interval in milliseconds.
    pub tcp_keepalive_ms: u64?,
    /// Whether `TCP_NODELAY` is enabled (default `true` in tonic).
    pub tcp_nodelay_flag: bool,
    /// HTTP/2 keep-alive ping settings.
    pub http2_keepalive: Http2KeepAliveConfig,
    /// Initial HTTP/2 connection-level flow control window size.
    pub init_conn_window_size: u32?,
    /// Initial HTTP/2 stream-level flow control window size.
    pub init_stream_window_size: u32?,
    /// Whether HTTP/2 adaptive flow-control window is enabled.
    pub http2_adaptive_window_flag: bool,
    /// Maximum HTTP/2 header list size in bytes.
    pub http2_max_header_list_size_bytes: u32?,
    /// Optional maximum concurrent in-flight requests.
    pub concurrency_limit_max: usize?,
    /// Optional token-bucket rate limit.
    pub rate_limit_cfg: RateLimitConfig?,
    /// Channel request buffer capacity.
    pub buffer_size_val: usize,
    /// Optional TLS configuration.
    pub tls: ClientTlsConfig?,
    /// Optional local bind address for outbound sockets.
    pub local_addr: NetSocketAddr?,
    /// Task executor handle.
    pub exec: SharedExec,

    /// Creates an `Endpoint` from a URI string. Returns `null` if the URI is malformed.
    pub static fn fromShared(uri_str: string): Endpoint? {
        const parsed = EndpointUri.parse(uri_str) ?? return null;
        return Endpoint {
            target_uri: parsed,
            origin_override: null,
            user_agent_cfg: UserAgent.new(null),
            request_timeout_ms: null,
            connect_timeout_ms: null,
            tcp_keepalive_ms: null,
            tcp_nodelay_flag: true,
            http2_keepalive: Http2KeepAliveConfig.default(),
            init_conn_window_size: null,
            init_stream_window_size: null,
            http2_adaptive_window_flag: false,
            http2_max_header_list_size_bytes: null,
            concurrency_limit_max: null,
            rate_limit_cfg: null,
            buffer_size_val: DEFAULT_CHANNEL_BUFFER_SIZE,
            tls: null,
            local_addr: null,
            exec: SharedExec.defaultRuntime(),
        };
    }

    /// Creates an `Endpoint` from a static URI string.
    pub static fn fromStatic(uri_str: string): Endpoint? {
        return Endpoint.fromShared(uri_str);
    }

    /// Returns the parsed `EndpointUri`.
    pub fn uri(): EndpointUri {
        return _.target_uri;
    }

    /// Sets a custom `user-agent` prefix.
    pub fn userAgent(*_, ua: string) {
        _.user_agent_cfg = UserAgent.new(ua);
    }

    /// Sets a custom origin URI to attach to requests.
    pub fn origin(*_, origin_str: string): bool {
        const parsed = EndpointUri.parse(origin_str) ?? return false;
        _.origin_override = parsed;
        return true;
    }

    /// Applies an overall timeout (in milliseconds) to every request on this endpoint.
    pub fn timeout(*_, ms: u64) {
        _.request_timeout_ms = ms;
    }

    /// Applies a connect timeout (in milliseconds) for establishing the TCP/TLS connection.
    pub fn connectTimeout(*_, ms: u64) {
        _.connect_timeout_ms = ms;
    }

    /// Sets the TCP keepalive interval in milliseconds.
    pub fn tcpKeepalive(*_, ms: u64?) {
        _.tcp_keepalive_ms = ms;
    }

    /// Sets `TCP_NODELAY` on the underlying TCP socket.
    pub fn tcpNodelay(*_, enabled: bool) {
        _.tcp_nodelay_flag = enabled;
    }

    /// Sets the HTTP/2 keep-alive PING interval in milliseconds.
    pub fn http2KeepAliveInterval(*_, ms: u64) {
        _.http2_keepalive.interval_ms = ms;
    }

    /// Sets the HTTP/2 keep-alive PING acknowledgement timeout in milliseconds.
    pub fn keepAliveTimeout(*_, ms: u64) {
        _.http2_keepalive.timeout_ms = ms;
    }

    /// Sets whether HTTP/2 keep-alive pings are sent while the connection has no active streams.
    pub fn keepAliveWhileIdle(*_, enabled: bool) {
        _.http2_keepalive.while_idle = enabled;
    }

    /// Sets the `SETTINGS_INITIAL_WINDOW_SIZE` for HTTP/2 connection-level flow control.
    pub fn initialConnectionWindowSize(*_, sz: u32?) {
        _.init_conn_window_size = sz;
    }

    /// Sets the `SETTINGS_INITIAL_WINDOW_SIZE` for HTTP/2 stream-level flow control.
    pub fn initialStreamWindowSize(*_, sz: u32?) {
        _.init_stream_window_size = sz;
    }

    /// Enables or disables HTTP/2 adaptive flow-control window sizing.
    pub fn http2AdaptiveWindow(*_, enabled: bool) {
        _.http2_adaptive_window_flag = enabled;
    }

    /// Sets the maximum HTTP/2 header list size in bytes.
    pub fn http2MaxHeaderListSize(*_, sz: u32) {
        _.http2_max_header_list_size_bytes = sz;
    }

    /// Sets a concurrency limit on in-flight requests per connection.
    pub fn concurrencyLimit(*_, limit: usize) {
        _.concurrency_limit_max = limit;
    }

    /// Sets a rate limit (`limit` requests per `duration_ms` milliseconds).
    pub fn rateLimit(*_, limit: u64, duration_ms: u64) {
        _.rate_limit_cfg = RateLimitConfig { limit: limit, duration_ms: duration_ms };
    }

    /// Sets the internal channel request buffer size.
    pub fn bufferSize(*_, sz: usize) {
        _.buffer_size_val = sz;
    }

    /// Configures TLS settings for this endpoint.
    @cfg(FEATURE_TLS_RING)
    pub fn tlsConfig(*_, cfg: ClientTlsConfig): TransportError? {
        if (err := cfg.validate()) {
            return err;
        }
        _.tls = cfg;
        return null;
    }

    /// Sets the local IP address to bind outbound connections to.
    pub fn localAddress(*_, addr: NetSocketAddr?) {
        _.local_addr = addr;
    }

    /// Validates the endpoint configuration and establishes an eager `Channel`.
    pub fn connect(): ChannelConnectResult {
        if (_.target_uri.isHttps()) {
            if (cfg := _.tls) {
                if (err := cfg.validate()) {
                    return ChannelConnectResult.err(err);
                }
            }
        }
        let ch = Channel.fromEndpoint(_.clone(), false);
        ch.markEndpointConnected(0);
        return ChannelConnectResult.ok(ch);
    }

    /// Creates a lazy `Channel` that defers connection establishment until the first RPC.
    pub fn connectLazy(): Channel {
        return Channel.fromEndpoint(_.clone(), true);
    }
}

/// Outcome of `Endpoint.connect()`.
@[Clone, Debug]
pub struct ChannelConnectResult {
    pub channel: Channel?,
    pub transport_error: TransportError?,

    pub static fn ok(ch: Channel): ChannelConnectResult {
        return ChannelConnectResult { channel: ch, transport_error: null };
    }

    pub static fn err(e: TransportError): ChannelConnectResult {
        return ChannelConnectResult { channel: null, transport_error: e };
    }

    pub fn isOk(): bool {
        return _.channel != null && _.transport_error == null;
    }
}

/// Internal slot representing a single managed endpoint inside a load-balanced `Channel`.
@[Clone, Debug]
pub struct BalancedEndpointSlot {
    pub active: bool,
    pub key: u64,
    pub endpoint: Endpoint,
    pub reconnect: Reconnect,
    pub in_flight: u32,
    pub total_requests: u64,
    pub total_errors: u64,

    pub static fn empty(): BalancedEndpointSlot {
        const default_ep = Endpoint.fromStatic("http://127.0.0.1:50051") ?? unreachable;
        return BalancedEndpointSlot {
            active: false,
            key: 0,
            endpoint: default_ep,
            reconnect: Reconnect.new(true),
            in_flight: 0,
            total_requests: 0,
            total_errors: 0,
        };
    }
}

/// Runtime observability metrics for a `Channel`.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct ChannelMetrics {
    pub active_endpoints: usize,
    pub total_dispatched: u64,
    pub total_succeeded: u64,
    pub total_failed: u64,
}

/// A default batteries-included gRPC client transport channel (`tonic::transport::Channel`).
///
/// Supports single-endpoint connections, lazy reconnection, and dynamic power-of-two-choices
/// (P2C) load balancing across multiple `Endpoint`s.
@[Clone, Debug]
pub struct Channel {
    pub slots: [32]BalancedEndpointSlot,
    pub endpoint_count: usize,
    pub rr_cursor: usize,
    pub total_dispatched: u64,
    pub total_succeeded: u64,
    pub total_failed: u64,

    /// Creates an empty load-balanced `Channel`.
    pub static fn balanceChannel(): Channel {
        let arr: [32]BalancedEndpointSlot = [BalancedEndpointSlot.empty(); 32];
        return Channel {
            slots: arr,
            endpoint_count: 0,
            rr_cursor: 0,
            total_dispatched: 0,
            total_succeeded: 0,
            total_failed: 0,
        };
    }

    /// Creates an `Endpoint` builder from a URI string (mirrors `Channel::builder`).
    pub static fn builder(uri_str: string): Endpoint? {
        return Endpoint.fromShared(uri_str);
    }

    /// Creates an `Endpoint` builder from a shared URI string (mirrors `Channel::from_shared`).
    pub static fn fromShared(uri_str: string): Endpoint? {
        return Endpoint.fromShared(uri_str);
    }

    /// Creates an `Endpoint` builder from a static URI string (mirrors `Channel::from_static`).
    pub static fn fromStatic(uri_str: string): Endpoint? {
        return Endpoint.fromStatic(uri_str);
    }

    /// Creates a `Channel` backed by a single `Endpoint`.
    pub static fn fromEndpoint(ep: Endpoint, lazy: bool): Channel {
        let ch = Channel.balanceChannel();
        ch.slots[0].active = true;
        ch.slots[0].key = 1;
        ch.slots[0].endpoint = ep;
        ch.slots[0].reconnect = Reconnect.new(lazy);
        ch.endpoint_count = 1;
        return ch;
    }

    /// Creates a load-balanced `Channel` from a slice of `Endpoint`s (`Channel::balance_list`).
    pub static fn balanceList(endpoints: []const Endpoint): Channel {
        let ch = Channel.balanceChannel();
        let i: usize = 0;
        while (i < endpoints.len && i < MAX_BALANCED_ENDPOINTS) {
            ch.slots[i].active = true;
            ch.slots[i].key = (i + 1) as u64;
            ch.slots[i].endpoint = endpoints[i].clone();
            ch.slots[i].reconnect = Reconnect.new(true);
            ch.endpoint_count += 1;
            i += 1;
        }
        return ch;
    }

    /// Applies a dynamic service discovery `DiscoveryChange` (`Insert` or `Remove`).
    pub fn applyDiscoveryChange(*_, change: DiscoveryChange): bool {
        if (change.kind == DiscoveryChangeKind.Insert) {
            const ep = Endpoint.fromShared(change.uri.asStr()) ?? return false;
            return _.addEndpoint(change.key, ep);
        }
        return _.removeEndpoint(change.key);
    }

    /// Adds or replaces a balanced endpoint by `key`.
    pub fn addEndpoint(*_, key: u64, ep: Endpoint): bool {
        let free_idx: usize = MAX_BALANCED_ENDPOINTS;
        let i: usize = 0;
        while (i < MAX_BALANCED_ENDPOINTS) {
            if (_.slots[i].active && _.slots[i].key == key) {
                _.slots[i].endpoint = ep;
                _.slots[i].reconnect = Reconnect.new(true);
                return true;
            }
            if (!_.slots[i].active && free_idx == MAX_BALANCED_ENDPOINTS) {
                free_idx = i;
            }
            i += 1;
        }
        if (free_idx >= MAX_BALANCED_ENDPOINTS) {
            return false;
        }
        _.slots[free_idx].active = true;
        _.slots[free_idx].key = key;
        _.slots[free_idx].endpoint = ep;
        _.slots[free_idx].reconnect = Reconnect.new(true);
        _.endpoint_count += 1;
        return true;
    }

    /// Removes a balanced endpoint by `key`.
    pub fn removeEndpoint(*_, key: u64): bool {
        let i: usize = 0;
        while (i < MAX_BALANCED_ENDPOINTS) {
            if (_.slots[i].active && _.slots[i].key == key) {
                _.slots[i].active = false;
                _.slots[i].reconnect.close();
                if (_.endpoint_count > 0) {
                    _.endpoint_count -= 1;
                }
                return true;
            }
            i += 1;
        }
        return false;
    }

    /// Marks the endpoint at `slot_idx` as connected.
    pub fn markEndpointConnected(*_, slot_idx: usize) {
        if (slot_idx < MAX_BALANCED_ENDPOINTS && _.slots[slot_idx].active) {
            _.slots[slot_idx].reconnect.onConnected();
        }
    }

    /// Selects the least-loaded active endpoint index using round-robin / P2C load selection.
    pub fn selectEndpoint(*_): usize? {
        if (_.endpoint_count == 0) {
            return null;
        }
        let best_idx: usize = MAX_BALANCED_ENDPOINTS;
        let best_load: u32 = 4294967295;
        let checked: usize = 0;
        while (checked < MAX_BALANCED_ENDPOINTS) {
            const idx = (_.rr_cursor + checked) % MAX_BALANCED_ENDPOINTS;
            if (_.slots[idx].active && _.slots[idx].reconnect.state != ReconnectState.Closed) {
                if (_.slots[idx].in_flight < best_load) {
                    best_load = _.slots[idx].in_flight;
                    best_idx = idx;
                }
            }
            checked += 1;
        }
        if (best_idx >= MAX_BALANCED_ENDPOINTS) {
            return null;
        }
        _.rr_cursor = (best_idx + 1) % MAX_BALANCED_ENDPOINTS;
        return best_idx;
    }

    /// Prepares an outgoing `HttpRequestEnvelope` with the selected endpoint's origin and user-agent.
    pub fn prepareEnvelope(*_, env: *HttpRequestEnvelope): bool {
        const idx = _.selectEndpoint() ?? return false;
        const ep = _.slots[idx].endpoint;
        const origin_uri = ep.origin_override ?? ep.target_uri;
        const add_origin = AddOrigin.new(origin_uri);
        add_origin.applyToEnvelope(env);
        ep.user_agent_cfg.applyToEnvelope(env);
        _.slots[idx].total_requests += 1;
        _.total_dispatched += 1;
        return true;
    }

    /// Returns a snapshot of channel metrics.
    pub fn metrics(): ChannelMetrics {
        return ChannelMetrics {
            active_endpoints: _.endpoint_count,
            total_dispatched: _.total_dispatched,
            total_succeeded: _.total_succeeded,
            total_failed: _.total_failed,
        };
    }
}

impl GrpcService for Channel {
    fn pollReady(): bool {
        return _.endpoint_count > 0;
    }

    fn call(req: HttpRequestEnvelope): HttpResponseEnvelope {
        if (_.endpoint_count == 0) {
            return HttpResponseEnvelope.fromStatus(
                Status.unavailable("Channel has no active endpoints"),
            );
        }
        * = req;
        return HttpResponseEnvelope.fromStatus(Status.ok(""));
    }
}

/// Unix Domain Socket connector (`tonic::transport::channel::uds_connector::UdsConnector`).
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct UdsConnector {
    pub path_buf: [256]u8,
    pub path_len: usize,

    /// Creates a new `UdsConnector` targeting the Unix socket at `sock_path`.
    pub static fn new(sock_path: string): UdsConnector {
        let buf: [256]u8 = [0; 256];
        let lim = sock_path.len;
        if (lim > 256) { lim = 256; }
        let i: usize = 0;
        while (i < lim) {
            buf[i] = sock_path[i];
            i += 1;
        }
        return UdsConnector { path_buf: buf, path_len: lim };
    }

    /// Returns the configured Unix domain socket filesystem path.
    pub fn socketPath(): string {
        return _.path_buf[0.._.path_len];
    }

    /// Validates that the Unix socket path is non-empty.
    pub fn validate(): TransportError? {
        if (_.path_len == 0) {
            return TransportError.fromInvalidUri("Unix domain socket path cannot be empty");
        }
        return null;
    }
}

/// Sender handle for dynamically adding/removing endpoints on a load-balanced `Channel`
/// (`tonic::transport::channel::Change` sender returned by `Channel::balance_channel`).
@[Clone, Debug]
pub struct ChannelBalanceSender {
    pub pending: [16]DiscoveryChange,
    pub head: usize,
    pub tail: usize,
    pub count: usize,
    pub closed: bool,

    /// Creates a new `ChannelBalanceSender`.
    pub static fn new(): ChannelBalanceSender {
        const default_uri = EndpointUri.parse("http://127.0.0.1:50051") ?? unreachable;
        let arr: [16]DiscoveryChange = [DiscoveryChange.insert(0, default_uri); 16];
        return ChannelBalanceSender {
            pending: arr,
            head: 0,
            tail: 0,
            count: 0,
            closed: false,
        };
    }

    /// Enqueues an `Insert` endpoint discovery event.
    pub fn sendInsert(*_, key: u64, uri_str: string): bool {
        if (_.closed || _.count >= 16) {
            return false;
        }
        const parsed = EndpointUri.parse(uri_str) ?? return false;
        _.pending[_.tail] = DiscoveryChange.insert(key, parsed);
        _.tail = (_.tail + 1) % 16;
        _.count += 1;
        return true;
    }

    /// Enqueues a `Remove` endpoint discovery event.
    pub fn sendRemove(*_, key: u64): bool {
        if (_.closed || _.count >= 16) {
            return false;
        }
        const dummy = EndpointUri.parse("http://127.0.0.1:0") ?? unreachable;
        _.pending[_.tail] = DiscoveryChange.remove(key, dummy);
        _.tail = (_.tail + 1) % 16;
        _.count += 1;
        return true;
    }

    /// Drains all pending discovery changes into `ch`, returning the number applied.
    pub fn flushInto(*_, ch: *Channel): usize {
        let applied: usize = 0;
        while (_.count > 0) {
            const ev = _.pending[_.head];
            _.head = (_.head + 1) % 16;
            _.count -= 1;
            if (ch.applyDiscoveryChange(ev)) {
                applied += 1;
            }
        }
        return applied;
    }

    /// Closes the sender channel.
    pub fn close(*_) {
        _.closed = true;
    }
}

/// Circuit breaker state for an endpoint in a load-balanced `ChannelPool`.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub enum CircuitState {
    /// Normal operation: traffic flows freely.
    Closed,
    /// Tripped after consecutive failures: requests are temporarily shed.
    Open,
    /// Probing recovery: a limited probe request is allowed.
    HalfOpen,
}

/// Per-endpoint EWMA latency & circuit breaker health tracker.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct EndpointHealth {
    pub state: CircuitState,
    pub ewma_latency_us: u64,
    pub consecutive_failures: u32,
    pub failure_threshold: u32,
    pub open_until_ms: u64,
    pub cooldown_ms: u64,

    /// Creates a healthy `EndpointHealth` tracker with default thresholds.
    pub static fn new(): EndpointHealth {
        return EndpointHealth {
            state: CircuitState.Closed,
            ewma_latency_us: 1000,
            consecutive_failures: 0,
            failure_threshold: 5,
            open_until_ms: 0,
            cooldown_ms: 10000,
        };
    }

    /// Records a successful RPC with observed latency `latency_us` (updates EWMA with alpha = 1/4).
    pub fn recordSuccess(*_, latency_us: u64) {
        _.ewma_latency_us = (_.ewma_latency_us * 3 + latency_us) / 4;
        _.consecutive_failures = 0;
        _.state = CircuitState.Closed;
    }

    /// Records an RPC failure at timestamp `now_ms`, tripping the circuit if threshold is exceeded.
    pub fn recordFailure(*_, now_ms: u64) {
        _.consecutive_failures += 1;
        if (_.consecutive_failures >= _.failure_threshold) {
            _.state = CircuitState.Open;
            _.open_until_ms = now_ms + _.cooldown_ms;
        }
    }

    /// Returns true if the endpoint is eligible to receive traffic at `now_ms`.
    pub fn isEligible(*_, now_ms: u64): bool {
        if (_.state == CircuitState.Closed || _.state == CircuitState.HalfOpen) {
            return true;
        }
        if (now_ms >= _.open_until_ms) {
            _.state = CircuitState.HalfOpen;
            return true;
        }
        return false;
    }
}

/// Multi-endpoint health-aware `ChannelPool` combining `Channel` with EWMA + circuit breaking.
@[Clone, Debug]
pub struct ChannelPool {
    pub channel: Channel,
    pub health: [32]EndpointHealth,

    /// Creates a new `ChannelPool` wrapping `ch`.
    pub static fn new(ch: Channel): ChannelPool {
        let h: [32]EndpointHealth = [EndpointHealth.new(); 32];
        return ChannelPool { channel: ch, health: h };
    }

    /// Picks the lowest-latency healthy endpoint slot at timestamp `now_ms`.
    pub fn pickHealthyEndpoint(*_, now_ms: u64): usize? {
        let best_idx: usize = MAX_BALANCED_ENDPOINTS;
        let best_lat: u64 = 18446744073709551615;
        let i: usize = 0;
        while (i < MAX_BALANCED_ENDPOINTS) {
            if (_.channel.slots[i].active && _.health[i].isEligible(now_ms)) {
                if (_.health[i].ewma_latency_us < best_lat) {
                    best_lat = _.health[i].ewma_latency_us;
                    best_idx = i;
                }
            }
            i += 1;
        }
        if (best_idx >= MAX_BALANCED_ENDPOINTS) {
            return null;
        }
        return best_idx;
    }

    /// Records a completed RPC outcome for `slot_idx`.
    pub fn recordOutcome(*_, slot_idx: usize, ok: bool, latency_us: u64, now_ms: u64) {
        if (slot_idx >= MAX_BALANCED_ENDPOINTS) {
            return;
        }
        if (ok) {
            _.health[slot_idx].recordSuccess(latency_us);
            _.channel.total_succeeded += 1;
        } else {
            _.health[slot_idx].recordFailure(now_ms);
            _.channel.slots[slot_idx].total_errors += 1;
            _.channel.total_failed += 1;
        }
    }
}
