import {
    httpOverHttp, httpsOverHttp, httpOverHttps, httpsOverHttps,
    TunnelOptions, ProxyOptions, RequestTarget, ProxyConnectResponse,
    stripPort, isDebugEnabled, DEFAULT_HTTP_PORT, DEFAULT_HTTPS_PORT,
} from "../../packages/tunnel/src/index.cp";
const std = @import("std");

fn main(): !void {
    const alloc = std.heap.page_allocator;

    let agent = httpsOverHttp(alloc, TunnelOptions {
        proxy: ProxyOptions { host: "proxy.local", port: 8080, proxy_auth: "user:pass" },
        max_sockets: 1,
    });
    defer agent.deinit();

    try std.testing.expectEqual(DEFAULT_HTTPS_PORT, agent.default_port);
    try std.testing.expect(agent.usesSecureSocket());
    try std.testing.expect(!agent.usesHttpsProxy());

    let req = try agent.buildConnectRequest(RequestTarget { host: "example.com", port: 443 });
    defer req.deinit(alloc);
    const raw = try req.formatHttp(alloc);
    defer alloc.free(raw);
    try std.testing.expect(std.mem.indexOf(u8, raw, "CONNECT example.com:443 HTTP/1.1\r\n") != null);
    try std.testing.expect(std.mem.indexOf(u8, raw, "Proxy-Authorization: Basic dXNlcjpwYXNz\r\n") != null);

    const s1 = try agent.addRequest(RequestTarget { host: "example.com", port: 443, host_header: "api.example.com:443", request_id: 10 }, ProxyConnectResponse { status_code: 200 });
    try std.testing.expect(s1 > 0);
    const sock = agent.findSocket(s1).?;
    try std.testing.expect(sock.is_secure);
    try std.testing.expectEqualStrings("api.example.com", sock.servername);

    // Over max_sockets=1: queued
    const s2 = try agent.addRequest(RequestTarget { host: "example.com", port: 443, request_id: 20 }, ProxyConnectResponse { status_code: 200 });
    try std.testing.expectEqual(0 as u64, s2);
    try std.testing.expectEqual(1 as usize, agent.requests.items.len);

    // onFree reuses socket for same host:port
    try std.testing.expect(agent.onFree(s1));
    try std.testing.expectEqual(20 as u64, agent.findSocket(s1).?.assigned_request_id);
    try std.testing.expectEqual(1 as usize, agent.findSocket(s1).?.reuse_count);

    // Error paths: non-200 status and non-empty head
    let h_agent = httpOverHttps(alloc, TunnelOptions {});
    defer h_agent.deinit();
    try std.testing.expectEqual(DEFAULT_HTTP_PORT, h_agent.default_port);
    try std.testing.expect(h_agent.usesHttpsProxy());
    try std.testing.expectError(error.InvalidStatus, h_agent.createSocket(RequestTarget { host: "a.com", port: 80 }, ProxyConnectResponse { status_code: 407 }));
    try std.testing.expectError(error.IllegalProxyBody, h_agent.createSocket(RequestTarget { host: "a.com", port: 80 }, ProxyConnectResponse { status_code: 200, head: "bad" }));

    let hh = httpOverHttp(alloc, TunnelOptions {});
    defer hh.deinit();
    let ss = httpsOverHttps(alloc, TunnelOptions {});
    defer ss.deinit();
    try std.testing.expect(!hh.usesSecureSocket());
    try std.testing.expect(ss.usesSecureSocket() && ss.usesHttpsProxy());
    try std.testing.expectEqualStrings("example.com", stripPort("example.com:8443"));
    try std.testing.expect(isDebugEnabled("http,tunnel,net"));
    try std.testing.expect(!isDebugEnabled("http,net"));
}
