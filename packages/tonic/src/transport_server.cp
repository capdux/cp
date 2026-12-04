// Source: crates.io/tonic (https://github.com/hyperium/tonic)
// Transport Server (`tonic::transport::Server`), `ServerRouter`, `Connected` trait,
// `TcpConnectInfo`, `UdsConnectInfo`, `TlsConnectInfo`, `TcpIncoming`, and `ServerIo`.

import { bytesEqual } from "./metadata_encoding.cp";
import { MetadataMap } from "./metadata_map.cp";
import { Code, Extensions, NetSocketAddr, Status } from "./status.cp";
import { HttpRequestEnvelope, HttpResponseEnvelope } from "./client.cp";
import { InterceptorLayer, RecoverErrorLayer, Routes, RoutesBuilder } from "./service.cp";
import {
    ServerTlsConfig,
    TlsAcceptor,
    TlsStreamInfo,
    TransportError,
} from "./transport_error_tls.cp";
import { GrpcTimeout } from "./transport_channel_service.cp";

const FEATURE_TRANSPORT: bool = true;
const FEATURE_SERVER: bool = true;
const FEATURE_ROUTER: bool = true;
const FEATURE_TLS_RING: bool = true;

/// Default maximum concurrent HTTP/2 streams per server connection.
pub const DEFAULT_MAX_CONCURRENT_STREAMS: u32 = 1024;

/// Default maximum HTTP/2 frame size (16 KiB, RFC 7540 Section 4.2).
pub const DEFAULT_MAX_FRAME_SIZE: u32 = 16384;

/// Trait that IO types can implement to provide connection metadata (remote/local addresses,
/// peer TLS certificates, Unix credentials) to gRPC request `Extensions`.
/// Mirrors `tonic::transport::server::Connected`.
pub trait Connected {
    /// Returns connection metadata for the accepted stream.
    fn connectInfo(): TcpConnectInfo;
}

/// Connection info for standard TCP streams (`tonic::transport::server::TcpConnectInfo`).
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct TcpConnectInfo {
    /// Local socket address that accepted the connection.
    pub local_addr_val: NetSocketAddr?,
    /// Remote peer socket address.
    pub remote_addr_val: NetSocketAddr?,

    /// Creates a new `TcpConnectInfo`.
    pub static fn new(local: NetSocketAddr?, remote: NetSocketAddr?): TcpConnectInfo {
        return TcpConnectInfo {
            local_addr_val: local,
            remote_addr_val: remote,
        };
    }

    /// Returns the local socket address if known.
    pub fn localAddr(): NetSocketAddr? {
        return _.local_addr_val;
    }

    /// Returns the remote peer socket address if known.
    pub fn remoteAddr(): NetSocketAddr? {
        return _.remote_addr_val;
    }

    /// Injects local and remote addresses into a request's `Extensions`.
    pub fn injectIntoExtensions(exts: *Extensions) {
        if (la := _.local_addr_val) {
            exts.insertLocalAddr(la);
        }
        if (ra := _.remote_addr_val) {
            exts.insertRemoteAddr(ra);
        }
    }
}

/// Connection info for Unix Domain Socket streams (`tonic::transport::server::UdsConnectInfo`).
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct UdsConnectInfo {
    /// Optional peer process ID (`SO_PEERCRED`).
    pub peer_pid: i32?,
    /// Peer user ID.
    pub peer_uid: u32,
    /// Peer group ID.
    pub peer_gid: u32,

    /// Creates a new `UdsConnectInfo`.
    pub static fn new(pid: i32?, uid: u32, gid: u32): UdsConnectInfo {
        return UdsConnectInfo {
            peer_pid: pid,
            peer_uid: uid,
            peer_gid: gid,
        };
    }
}

/// Connection info for TLS-wrapped streams (`tonic::transport::server::TlsConnectInfo<T>`).
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct TlsConnectInfo {
    /// Underlying TCP connection info.
    pub inner: TcpConnectInfo,
    /// Negotiated TLS session details.
    pub tls_info: TlsStreamInfo,

    /// Creates a new `TlsConnectInfo`.
    pub static fn new(tcp: TcpConnectInfo, tls: TlsStreamInfo): TlsConnectInfo {
        return TlsConnectInfo { inner: tcp, tls_info: tls };
    }

    /// Returns the underlying `TcpConnectInfo`.
    pub fn getRef(): TcpConnectInfo {
        return _.inner;
    }

    /// Returns the number of peer certificates presented during the TLS handshake.
    pub fn peerCertCount(): usize {
        return _.tls_info.peer_cert_count;
    }
}

/// TCP listener configuration and incoming connection stream (`tonic::transport::server::TcpIncoming`).
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct TcpIncoming {
    /// Local bind address.
    pub bind_addr: NetSocketAddr,
    /// Whether `TCP_NODELAY` is enabled on accepted sockets.
    pub nodelay: bool,
    /// Optional TCP keepalive time in milliseconds.
    pub keepalive_ms: u64?,
    /// Optional TCP keepalive probe interval in milliseconds.
    pub keepalive_interval_ms: u64?,
    /// Optional TCP keepalive retry count.
    pub keepalive_retries: u32?,
    /// Whether the listener is currently bound and accepting connections.
    pub bound: bool,
    /// Total accepted connections counter.
    pub accepted_count: u64,

    /// Binds a `TcpIncoming` listener to `addr`.
    pub static fn bind(addr: NetSocketAddr): TcpIncoming {
        return TcpIncoming {
            bind_addr: addr,
            nodelay: true,
            keepalive_ms: null,
            keepalive_interval_ms: null,
            keepalive_retries: null,
            bound: true,
            accepted_count: 0,
        };
    }

    /// Configures `TCP_NODELAY` on accepted sockets.
    pub fn withNodelay(*_, enabled: bool) {
        _.nodelay = enabled;
    }

    /// Configures TCP keepalive idle duration in milliseconds.
    pub fn withKeepalive(*_, ms: u64?) {
        _.keepalive_ms = ms;
    }

    /// Configures TCP keepalive probe interval in milliseconds.
    pub fn withKeepaliveInterval(*_, ms: u64?) {
        _.keepalive_interval_ms = ms;
    }

    /// Configures TCP keepalive probe retry count.
    pub fn withKeepaliveRetries(*_, retries: u32?) {
        _.keepalive_retries = retries;
    }

    /// Returns the local bound socket address.
    pub fn localAddr(): NetSocketAddr {
        return _.bind_addr;
    }

    /// Simulates accepting a peer connection and returns its `ServerIo` handle.
    pub fn acceptPeer(*_, peer: NetSocketAddr): ServerIo? {
        if (!_.bound) {
            return null;
        }
        _.accepted_count += 1;
        return ServerIo.tcp(TcpConnectInfo.new(_.bind_addr, peer));
    }

    /// Closes the listener.
    pub fn close(*_) {
        _.bound = false;
    }
}

/// Discriminant for `ServerIo` stream transport type.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub enum ServerIoKind {
    Tcp,
    Tls,
    Unix,
}

/// Unified server connection I/O wrapper (`tonic::transport::server::service::ServerIo`).
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct ServerIo {
    pub kind: ServerIoKind,
    pub tcp_info: TcpConnectInfo,
    pub tls_info: TlsStreamInfo?,
    pub open: bool,

    /// Creates a plain TCP `ServerIo`.
    pub static fn tcp(info: TcpConnectInfo): ServerIo {
        return ServerIo {
            kind: ServerIoKind.Tcp,
            tcp_info: info,
            tls_info: null,
            open: true,
        };
    }

    /// Creates a TLS-wrapped `ServerIo`.
    pub static fn tls(info: TcpConnectInfo, tls_data: TlsStreamInfo): ServerIo {
        return ServerIo {
            kind: ServerIoKind.Tls,
            tcp_info: info,
            tls_info: tls_data,
            open: true,
        };
    }

    /// Closes this server connection.
    pub fn shutdown(*_) {
        _.open = false;
    }
}

impl Connected for ServerIo {
    fn connectInfo(): TcpConnectInfo {
        return _.tcp_info;
    }
}

/// HTTP/2 server protocol tuning parameters.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct Http2ServerSettings {
    pub initial_stream_window_size: u32?,
    pub initial_connection_window_size: u32?,
    pub max_concurrent_streams: u32?,
    pub keepalive_interval_ms: u64?,
    pub keepalive_timeout_ms: u64?,
    pub adaptive_window: bool,
    pub max_pending_accept_reset_streams: usize?,
    pub max_header_list_size: u32?,
    pub max_frame_size: u32?,

    /// Returns default HTTP/2 server settings.
    pub static fn default(): Http2ServerSettings {
        return Http2ServerSettings {
            initial_stream_window_size: null,
            initial_connection_window_size: null,
            max_concurrent_streams: DEFAULT_MAX_CONCURRENT_STREAMS,
            keepalive_interval_ms: null,
            keepalive_timeout_ms: null,
            adaptive_window: false,
            max_pending_accept_reset_streams: null,
            max_header_list_size: null,
            max_frame_size: DEFAULT_MAX_FRAME_SIZE,
        };
    }
}

/// A default batteries-included gRPC transport server builder (`tonic::transport::Server`).
///
/// Configures TLS, HTTP/2 flow control & keep-alive, per-connection concurrency limits,
/// request timeouts, TCP socket options, HTTP/1.1 acceptance, and middleware layers.
@[Clone, Debug]
pub struct Server {
    /// Optional TLS configuration.
    pub tls: ServerTlsConfig?,
    /// Optional per-connection concurrency limit.
    pub concurrency_limit: usize?,
    /// Optional per-request timeout in milliseconds.
    pub request_timeout_ms: u64?,
    /// HTTP/2 protocol tuning parameters.
    pub http2: Http2ServerSettings,
    /// Optional TCP keepalive duration in milliseconds.
    pub tcp_keepalive_ms: u64?,
    /// Whether `TCP_NODELAY` is enabled (default `false` in tonic Server).
    pub tcp_nodelay_flag: bool,
    /// Whether to accept HTTP/1.1 requests (required for gRPC-Web).
    pub accept_http1_flag: bool,
    /// Optional interceptor middleware layer.
    pub interceptor_layer: InterceptorLayer?,
    /// Error recovery layer.
    pub recover_layer: RecoverErrorLayer,

    /// Creates a new default `Server` builder (`Server::builder()`).
    pub static fn builder(): Server {
        return Server {
            tls: null,
            concurrency_limit: null,
            request_timeout_ms: null,
            http2: Http2ServerSettings.default(),
            tcp_keepalive_ms: null,
            tcp_nodelay_flag: false,
            accept_http1_flag: false,
            interceptor_layer: null,
            recover_layer: RecoverErrorLayer.new(),
        };
    }

    /// Configures TLS for this server. Returns a `TransportError` if invalid.
    @cfg(FEATURE_TLS_RING)
    pub fn tlsConfig(*_, cfg: ServerTlsConfig): TransportError? {
        if (err := cfg.validate()) {
            return err;
        }
        _.tls = cfg;
        return null;
    }

    /// Sets the maximum number of concurrent requests per TCP connection.
    pub fn concurrencyLimitPerConnection(*_, limit: usize) {
        _.concurrency_limit = limit;
    }

    /// Sets a timeout (in milliseconds) applied to every inbound request.
    pub fn timeout(*_, ms: u64) {
        _.request_timeout_ms = ms;
    }

    /// Sets the `SETTINGS_INITIAL_WINDOW_SIZE` for HTTP/2 stream-level flow control.
    pub fn initialStreamWindowSize(*_, sz: u32?) {
        _.http2.initial_stream_window_size = sz;
    }

    /// Sets the `SETTINGS_INITIAL_WINDOW_SIZE` for HTTP/2 connection-level flow control.
    pub fn initialConnectionWindowSize(*_, sz: u32?) {
        _.http2.initial_connection_window_size = sz;
    }

    /// Sets the `SETTINGS_MAX_CONCURRENT_STREAMS` for HTTP/2 connections.
    pub fn maxConcurrentStreams(*_, max: u32?) {
        _.http2.max_concurrent_streams = max;
    }

    /// Sets the HTTP/2 keep-alive PING interval in milliseconds.
    pub fn http2KeepaliveInterval(*_, ms: u64?) {
        _.http2.keepalive_interval_ms = ms;
    }

    /// Sets the HTTP/2 keep-alive PING timeout in milliseconds.
    pub fn http2KeepaliveTimeout(*_, ms: u64?) {
        _.http2.keepalive_timeout_ms = ms;
    }

    /// Enables or disables HTTP/2 adaptive flow-control window sizing.
    pub fn http2AdaptiveWindow(*_, enabled: bool) {
        _.http2.adaptive_window = enabled;
    }

    /// Sets the maximum number of pending accept reset streams (CVE-2023-44487 mitigation).
    pub fn http2MaxPendingAcceptResetStreams(*_, max: usize?) {
        _.http2.max_pending_accept_reset_streams = max;
    }

    /// Sets the maximum HTTP/2 header list size in bytes.
    pub fn http2MaxHeaderListSize(*_, max: u32?) {
        _.http2.max_header_list_size = max;
    }

    /// Sets the maximum HTTP/2 frame size in bytes (16 KiB .. 16 MiB).
    pub fn maxFrameSize(*_, sz: u32?) {
        _.http2.max_frame_size = sz;
    }

    /// Sets the TCP keepalive interval in milliseconds.
    pub fn tcpKeepalive(*_, ms: u64?) {
        _.tcp_keepalive_ms = ms;
    }

    /// Sets `TCP_NODELAY` on accepted server TCP sockets.
    pub fn tcpNodelay(*_, enabled: bool) {
        _.tcp_nodelay_flag = enabled;
    }

    /// Configures whether the server accepts HTTP/1.1 requests (e.g. gRPC-Web).
    pub fn acceptHttp1(*_, accept: bool) {
        _.accept_http1_flag = accept;
    }

    /// Attaches an `InterceptorLayer` middleware to all services hosted by this server.
    pub fn layer(*_, ic: InterceptorLayer) {
        _.interceptor_layer = ic;
    }

    /// Adds a gRPC service by name and ID, returning a `ServerRouter`.
    pub fn addService(svc_name: string, service_id: u32): ServerRouter {
        let router = ServerRouter.new(_.clone());
        * = router.addService(svc_name, service_id);
        return router;
    }

    /// Conditionally adds a gRPC service if `svc_name` is non-null, returning a `ServerRouter`.
    pub fn addOptionalService(svc_name: string?, service_id: u32): ServerRouter {
        let router = ServerRouter.new(_.clone());
        router.addOptionalService(svc_name, service_id);
        return router;
    }

    /// Creates a `ServerRouter` initialized with an existing `Routes` table.
    pub fn addRoutes(r: Routes): ServerRouter {
        let router = ServerRouter.new(_.clone());
        router.routes = r;
        return router;
    }
}

/// Result of routing an inbound `HttpRequestEnvelope` through `ServerRouter`.
@[Clone, Debug]
pub struct ServerRouteMatch {
    /// Matched service ID if a route matched and middleware passed.
    pub service_id: u32?,
    /// Effective deadline in microseconds (`0` if unbounded).
    pub effective_timeout_us: u64,
    /// Immediate error response if routing failed (`Unimplemented`) or interceptor rejected.
    pub reject_response: HttpResponseEnvelope?,
}

/// Configured gRPC server with registered service routes (`tonic::transport::server::Router`).
@[Clone, Debug]
pub struct ServerRouter {
    /// Server transport configuration.
    pub server: Server,
    /// Registered gRPC service routes.
    pub routes: Routes,
    /// Total requests routed through this server.
    pub total_requests: u64,
    /// Whether the server is currently running.
    pub running: bool,

    /// Creates a new `ServerRouter` from a `Server` builder.
    pub static fn new(srv: Server): ServerRouter {
        return ServerRouter {
            server: srv,
            routes: Routes.new(),
            total_requests: 0,
            running: false,
        };
    }

    /// Registers an additional gRPC service on this router.
    pub fn addService(*_, svc_name: string, service_id: u32): bool {
        return _.routes.addService(svc_name, service_id);
    }

    /// Conditionally registers a gRPC service if `svc_name` is non-null.
    pub fn addOptionalService(*_, svc_name: string?, service_id: u32) {
        if (name := svc_name) {
            * = _.routes.addService(name, service_id);
        }
    }

    /// Routes an inbound `HttpRequestEnvelope`, applying configured interceptors and timeout
    /// resolution, and returning either the matched `service_id` or a rejection response.
    pub fn routeRequest(*_, env: HttpRequestEnvelope): ServerRouteMatch {
        _.total_requests += 1;

        const timeout_mgr = GrpcTimeout.new((_.server.request_timeout_ms ?? 0) * 1000);
        const eff_timeout = timeout_mgr.effectiveTimeoutMicros(env.headers);

        if (ic := _.server.interceptor_layer) {
            let check_req = env.headers.clone();
            * = check_req;
            if (ic.auth_enabled) {
                const auth_hdr = env.headers.get("authorization");
                if (auth_hdr == null) {
                    return ServerRouteMatch {
                        service_id: null,
                        effective_timeout_us: eff_timeout,
                        reject_response: HttpResponseEnvelope.fromStatus(
                            Status.unauthenticated("Missing authorization metadata"),
                        ),
                    };
                }
            }
        }

        const matched = _.routes.matchPath(env.path());
        if (sid := matched) {
            return ServerRouteMatch {
                service_id: sid,
                effective_timeout_us: eff_timeout,
                reject_response: null,
            };
        }
        return ServerRouteMatch {
            service_id: null,
            effective_timeout_us: eff_timeout,
            reject_response: Routes.unimplementedResponse(),
        };
    }

    /// Validates TLS & listener configuration and binds the server to `addr`.
    pub fn serve(*_, addr: NetSocketAddr): TransportError? {
        if (tls_cfg := _.server.tls) {
            if (err := tls_cfg.validate()) {
                return err;
            }
        }
        if (addr.host_len == 0) {
            return TransportError.fromBind("Server bind host cannot be empty");
        }
        _.routes.prepare();
        _.running = true;
        return null;
    }

    /// Gracefully stops the running server.
    pub fn shutdown(*_) {
        _.running = false;
    }

    /// Returns the number of registered services.
    pub fn serviceCount(): usize {
        return _.routes.serviceCount();
    }
}

/// Unix Domain Socket incoming listener (`tonic::transport::server::unix`).
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct UnixIncoming {
    pub path_buf: [256]u8,
    pub path_len: usize,
    pub bound: bool,
    pub accepted_count: u64,

    /// Binds a `UnixIncoming` listener to filesystem path `sock_path`.
    pub static fn bind(sock_path: string): UnixIncoming? {
        if (sock_path.len == 0 || sock_path.len > 256) {
            return null;
        }
        let buf: [256]u8 = [0; 256];
        let i: usize = 0;
        while (i < sock_path.len) {
            buf[i] = sock_path[i];
            i += 1;
        }
        return UnixIncoming {
            path_buf: buf,
            path_len: sock_path.len,
            bound: true,
            accepted_count: 0,
        };
    }

    /// Returns the bound Unix socket path.
    pub fn socketPath(): string {
        return _.path_buf[0.._.path_len];
    }

    /// Accepts a peer connection with `UdsConnectInfo` credentials.
    pub fn acceptPeer(*_, cred: UdsConnectInfo): ServerIo? {
        * = cred;
        if (!_.bound) {
            return null;
        }
        _.accepted_count += 1;
        return ServerIo {
            kind: ServerIoKind.Unix,
            tcp_info: TcpConnectInfo.new(null, null),
            tls_info: null,
            open: true,
        };
    }

    /// Closes the Unix domain socket listener.
    pub fn close(*_) {
        _.bound = false;
    }
}

/// Managed incoming connection stream with concurrency tracking and graceful shutdown
/// (`tonic::transport::server::io_stream::ServerIoConnectInfo` / `IoStream`).
@[Clone, Debug]
pub struct ServerIoStream {
    pub listener: TcpIncoming,
    pub active_connections: usize,
    pub max_connections: usize,
    pub shutting_down: bool,
    pub tls_acceptor: TlsAcceptor?,

    /// Creates a plain TCP `ServerIoStream` wrapping `listener`.
    pub static fn new(inc: TcpIncoming, max_conns: usize): ServerIoStream {
        return ServerIoStream {
            listener: inc,
            active_connections: 0,
            max_connections: max_conns,
            shutting_down: false,
            tls_acceptor: null,
        };
    }

    /// Attaches a `TlsAcceptor` to wrap incoming TCP connections with TLS.
    pub fn withTlsAcceptor(*_, acceptor: TlsAcceptor) {
        _.tls_acceptor = acceptor;
    }

    /// Accepts the next connection from `peer`, performing TLS verification if configured.
    pub fn acceptNext(*_, peer: NetSocketAddr, client_cert_fp: u64): ServerIo? {
        if (_.shutting_down || _.active_connections >= _.max_connections) {
            return null;
        }
        const raw_io = _.listener.acceptPeer(peer) ?? return null;
        if (acc := _.tls_acceptor) {
            const tls_info = acc.acceptHandshake(client_cert_fp) ?? return null;
            _.active_connections += 1;
            return ServerIo.tls(raw_io.tcp_info, tls_info);
        }
        _.active_connections += 1;
        return raw_io;
    }

    /// Releases a closed connection slot.
    pub fn releaseConnection(*_) {
        if (_.active_connections > 0) {
            _.active_connections -= 1;
        }
    }

    /// Initiates graceful shutdown, stopping new connection acceptance.
    pub fn beginShutdown(*_) {
        _.shutting_down = true;
        _.listener.close();
    }

    /// Returns true if all active connections have drained during shutdown.
    pub fn isDrained(): bool {
        return _.shutting_down && _.active_connections == 0;
    }
}

/// Per-connection HTTP/2 server state machine managing stream concurrency, reset-stream
/// flood mitigation (`http2MaxPendingAcceptResetStreams`), and graceful `GOAWAY` draining.
@[Copy, Clone, Debug, PartialEq, Eq]
pub struct ServerConnectionState {
    pub active_streams: u32,
    pub max_concurrent_streams: u32,
    pub pending_reset_streams: usize,
    pub max_pending_reset_streams: usize,
    pub last_processed_stream_id: u32,
    pub goaway_sent: bool,
    pub preface_validated: bool,
    pub total_requests_served: u64,

    /// Creates a new `ServerConnectionState` from `Http2ServerSettings`.
    pub static fn fromSettings(settings: Http2ServerSettings): ServerConnectionState {
        return ServerConnectionState {
            active_streams: 0,
            max_concurrent_streams: settings.max_concurrent_streams ?? DEFAULT_MAX_CONCURRENT_STREAMS,
            pending_reset_streams: 0,
            max_pending_reset_streams: settings.max_pending_accept_reset_streams ?? 20,
            last_processed_stream_id: 0,
            goaway_sent: false,
            preface_validated: false,
            total_requests_served: 0,
        };
    }

    /// Validates the 24-byte HTTP/2 client connection preface (`PRI * HTTP/2.0\r\n\r\nSM\r\n\r\n`).
    pub fn validateClientPreface(*_, data: []const u8): bool {
        const expected = "PRI * HTTP/2.0\r\n\r\nSM\r\n\r\n";
        if (data.len < expected.len) {
            return false;
        }
        if (!bytesEqual(data[0..expected.len], expected)) {
            return false;
        }
        _.preface_validated = true;
        return true;
    }

    /// Accepts a new inbound client HTTP/2 stream (must be odd and strictly monotonic).
    pub fn acceptStream(*_, stream_id: u32): bool {
        if (!_.preface_validated || _.goaway_sent) {
            return false;
        }
        if ((stream_id & 1) == 0 || stream_id <= _.last_processed_stream_id) {
            return false;
        }
        if (_.active_streams >= _.max_concurrent_streams) {
            return false;
        }
        _.last_processed_stream_id = stream_id;
        _.active_streams += 1;
        return true;
    }

    /// Completes an active stream and increments the served request counter.
    pub fn completeStream(*_) {
        if (_.active_streams > 0) {
            _.active_streams -= 1;
        }
        _.total_requests_served += 1;
    }

    /// Records a rapid client `RST_STREAM` frame; returns `false` if reset-stream limit exceeded.
    pub fn onClientResetStream(*_): bool {
        if (_.active_streams > 0) {
            _.active_streams -= 1;
        }
        _.pending_reset_streams += 1;
        if (_.pending_reset_streams > _.max_pending_reset_streams) {
            _.goaway_sent = true;
            return false;
        }
        return true;
    }

    /// Initiates graceful HTTP/2 `GOAWAY` shutdown, returning the last processed stream ID.
    pub fn initiateGoaway(*_): u32 {
        _.goaway_sent = true;
        return _.last_processed_stream_id;
    }
}
