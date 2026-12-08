// packages/tiny-http/src/server.cp — HTTP/1.1 Server, ServerConfig, request dispatch, and graceful shutdown

const std = @import("std");
import { TinyHttpError } from "./common.cp";
import { SocketAddr, ConfigListenAddr, TcpListener, Connection } from "./connection.cp";
import { SslConfig, SslContext } from "./ssl.cp";
import { Request } from "./request.cp";
import { Response } from "./response.cp";
import { ClientConnection } from "./client.cp";

/// Configuration for creating a `Server` (mirrors `tiny_http::ServerConfig`).
pub struct ServerConfig {
    pub addr: ConfigListenAddr = ConfigListenAddr.fromIp(SocketAddr.localhost(0));
    pub ssl: SslConfig? = null;
    pub max_connections: usize = 1024;
    pub read_timeout_ms: i32 = 5000;

    pub static fn http(addr: SocketAddr): ServerConfig {
        return ServerConfig {
            addr: ConfigListenAddr.fromIp(addr),
            ssl: null,
            max_connections: 1024,
            read_timeout_ms: 5000,
        };
    }

    pub static fn https(addr: SocketAddr, ssl_cfg: SslConfig): ServerConfig {
        return ServerConfig {
            addr: ConfigListenAddr.fromIp(addr),
            ssl: ssl_cfg,
            max_connections: 1024,
            read_timeout_ms: 5000,
        };
    }
}

/// Callback type for handling an incoming `Request` and returning a `Response`.
pub type RequestHandlerFn = fn (std.mem.Allocator, *Request) anyerror!Response;

/// Main HTTP/1.1 server struct mirroring `tiny_http::Server`.
/// Listens on a TCP socket, accepts connections, parses HTTP/1.1 requests (including keep-alive
/// and chunked transfer encoding), and sends serialized responses.
pub struct Server {
    pub alloc: std.mem.Allocator;
    pub listener: TcpListener;
    pub ssl_ctx: SslContext? = null;
    pub unblocked: std.atomic.Value(bool) = std.atomic.Value(bool).init(false);
    pub total_requests: std.atomic.Value(usize) = std.atomic.Value(usize).init(0);

    /// Build a new plain HTTP server listening on `addr_str` (e.g. `"127.0.0.1:0"` or `"127.0.0.1:8080"`).
    pub static fn http(alloc: std.mem.Allocator, addr_str: []const u8): !Server {
        const addr = try SocketAddr.parse(addr_str);
        return Server.fromConfig(alloc, ServerConfig.http(addr));
    }

    /// Build a new HTTPS server listening on `addr_str` with validated `SslConfig`.
    pub static fn https(alloc: std.mem.Allocator, addr_str: []const u8, ssl_cfg: SslConfig): !Server {
        const addr = try SocketAddr.parse(addr_str);
        return Server.fromConfig(alloc, ServerConfig.https(addr, ssl_cfg));
    }

    /// Build a `Server` from a `ServerConfig`.
    pub static fn fromConfig(alloc: std.mem.Allocator, cfg: ServerConfig): !Server {
        let ssl_ctx: SslContext? = null;
        if (sc := cfg.ssl) {
            ssl_ctx = try SslContext.init(sc);
        }
        const listener = try TcpListener.bind(cfg.addr.ip_addr);
        return Server {
            alloc: alloc,
            listener: listener,
            ssl_ctx: ssl_ctx,
        };
    }

    /// Build a `Server` from an already-bound `TcpListener`.
    pub static fn fromListener(alloc: std.mem.Allocator, listener: TcpListener, ssl_cfg: SslConfig?): !Server {
        let ssl_ctx: SslContext? = null;
        if (sc := ssl_cfg) {
            ssl_ctx = try SslContext.init(sc);
        }
        return Server {
            alloc: alloc,
            listener: listener,
            ssl_ctx: ssl_ctx,
        };
    }

    /// Return the actual bound socket address (including resolved ephemeral port).
    pub fn serverAddr(): SocketAddr {
        return _.listener.getLocalAddr();
    }

    /// Return true if TLS/HTTPS is configured on this server.
    pub fn isSecure(): bool {
        if (ctx := _.ssl_ctx) return ctx.isSecure();
        return false;
    }

    /// Signal the server to stop accepting new connections.
    pub fn unblock(*_) {
        _.unblocked.store(true, .seq_cst);
    }

    pub fn isUnblocked(): bool {
        return _.unblocked.load(.seq_cst);
    }

    /// Return total number of HTTP requests served so far.
    pub fn requestsServed(): usize {
        return _.total_requests.load(.seq_cst);
    }

    /// Accept one TCP connection (waiting up to `timeout_ms`, or `-1` for blocking),
    /// read one or more keep-alive requests, invoke `handler`, and write the responses.
    /// Returns the number of requests handled on that connection (0 on timeout or unblock).
    pub fn handleOneConnection(*_, timeout_ms: i32, handler: RequestHandlerFn): !usize {
        if (_.isUnblocked()) return 0;
        const conn_opt = try _.listener.acceptTimeout(timeout_ms);
        const conn = conn_opt orelse return 0;

        let client = ClientConnection.init(_.alloc, conn, _.isSecure());
        defer client.deinit();

        let served: usize = 0;
        while (!client.closed and !_.isUnblocked()) {
            const req_opt = client.readNextRequest() catch (e) {
                if (e == TinyHttpError.UnexpectedEof) break;
                return e;
            };
            let req = req_opt orelse break;
            defer req.deinit();

            let resp = try handler(_.alloc, &req);
            defer resp.deinit();

            try req.respond(&resp);
            served += 1;
            * = _.total_requests.fetchAdd(1, .seq_cst);
        }
        return served;
    }

    /// Accept a single request with timeout (returns `null` if timed out or unblocked).
    /// Note: caller must call `deinit()` on the returned `ClientConnection` after responding.
    pub fn acceptClientTimeout(*_, timeout_ms: i32): !(ClientConnection?) {
        if (_.isUnblocked()) return null;
        const conn_opt = try _.listener.acceptTimeout(timeout_ms);
        const conn = conn_opt orelse return null;
        return ClientConnection.init(_.alloc, conn, _.isSecure());
    }

    pub fn deinit(*_) {
        _.unblock();
        _.listener.close();
    }
}
