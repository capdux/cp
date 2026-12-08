import { ProxyAgent, AgentKind, ConnectMeta, isValidProtocol } from "../../packages/proxy-agent/src/index.cp";
const std = @import("std");

fn routeProxy(url: []const u8): []const u8 {
    if (std.mem.indexOf(u8, url, "direct.local") != null) return "";
    if (std.mem.indexOf(u8, url, "socks.local") != null) return "socks5://127.0.0.1:1080";
    if (std.mem.indexOf(u8, url, "pac.local") != null) return "pac+http://proxy.corp/wpad.dat";
    return "http://proxy.corp:8080";
}

fn main(): !void {
    const alloc = std.heap.page_allocator;
    try std.testing.expect(isValidProtocol("http"));
    try std.testing.expect(isValidProtocol("socks5h"));
    try std.testing.expect(isValidProtocol("pac+https"));
    try std.testing.expect(!isValidProtocol("ftp"));

    let agent = ProxyAgent.init(routeProxy);
    defer agent.deinit(alloc);

    const k1 = try agent.connect(alloc, ConnectMeta{ host: "direct.local", secure_endpoint: true });
    try std.testing.expectEqual(AgentKind.DirectHttps, k1);

    const k2 = try agent.connect(alloc, ConnectMeta{ host: "api.example.com", secure_endpoint: true });
    try std.testing.expectEqual(AgentKind.HttpsProxy, k2);
    try std.testing.expectEqual(@as(usize, 0), agent.cache_hits);

    // Second call hits cache
    const k3 = try agent.connect(alloc, ConnectMeta{ host: "api.example.com", secure_endpoint: true });
    try std.testing.expectEqual(AgentKind.HttpsProxy, k3);
    try std.testing.expectEqual(@as(usize, 1), agent.cache_hits);

    const k4 = try agent.connect(alloc, ConnectMeta{ host: "socks.local" });
    try std.testing.expectEqual(AgentKind.SocksProxy, k4);

    const k5 = try agent.connect(alloc, ConnectMeta{ host: "pac.local" });
    try std.testing.expectEqual(AgentKind.PacProxy, k5);

    agent.destroy(alloc);
    try std.testing.expectEqual(@as(usize, 0), agent.cache.items.len);
}
