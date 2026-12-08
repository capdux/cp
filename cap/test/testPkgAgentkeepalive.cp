import {
    AgentError,
    AgentOptions,
    HttpAgent,
    HttpsAgent,
    SchedulingPolicy,
    parseHumanDurationMs,
    normalizeAgentOptions,
} from "../../packages/agentkeepalive/src/index.cp";
const std = @import("std");

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Human duration parsing & option normalization
    try std.testing.expectEqual(@as(u64, 4000), try parseHumanDurationMs("4s"));
    try std.testing.expectEqual(@as(u64, 500), try parseHumanDurationMs("500ms"));
    try std.testing.expectEqual(@as(u64, 120000), try parseHumanDurationMs("2m"));
    try std.testing.expectEqual(@as(u64, 3600000), try parseHumanDurationMs("1h"));
    try std.testing.expectError(AgentError.InvalidDuration, parseHumanDurationMs("abc"));

    const norm = normalizeAgentOptions(AgentOptions{ .free_socket_timeout_ms = 2000 });
    try std.testing.expectEqual(@as(u64, 8000), norm.timeout_ms);
    const norm2 = normalizeAgentOptions(AgentOptions{ .free_socket_timeout_ms = 10000 });
    try std.testing.expectEqual(@as(u64, 20000), norm2.timeout_ms);

    // 2. HttpAgent acquire, reuse, cert-stripping name, TTL, and statusChanged telemetry
    let agent = HttpAgent.init(alloc, AgentOptions{
        .free_socket_timeout_ms = 4000,
        .timeout_ms = 10000,
        .socket_active_ttl_ms = 15000,
        .max_sockets = 2,
        .max_free_sockets = 2,
    });
    defer agent.deinit();

    try std.testing.expect(!agent.statusChanged());
    const key = "api.example.com:80:-----BEGIN CERTIFICATE-----abc";
    const s1 = try agent.acquireSocket(key, 1000);
    try std.testing.expect(s1.no_delay);
    try std.testing.expect(!s1.reused);
    try std.testing.expect(std.mem.indexOf(u8, s1.name, "-----BEGIN") == null);
    try std.testing.expect(agent.statusChanged());
    try std.testing.expect(!agent.statusChanged());

    // Release and reuse within TTL
    try std.testing.expect(agent.releaseSocket(s1, 2000));
    const s1_again = try agent.acquireSocket(key, 3000);
    try std.testing.expectEqual(s1.id, s1_again.id);
    try std.testing.expect(s1_again.reused);
    try std.testing.expectEqual(@as(u64, 2), s1_again.request_count);
    try std.testing.expectEqual(@as(u64, 10000), s1_again.timeout_ms);

    // Pool exhaustion when max_sockets=2 reached
    const s2 = try agent.acquireSocket(key, 3100);
    try std.testing.expectError(AgentError.PoolExhausted, agent.acquireSocket(key, 3200));

    // Release s1 after TTL (1000 + 15000 = 16000) -> destroyed instead of kept alive
    try std.testing.expect(!agent.releaseSocket(s1_again, 17000));
    try std.testing.expectEqual(@as(u64, 1), agent.getCurrentStatus().close_socket_count);

    // Active socket timeout with no request listener -> SocketTimeout
    try std.testing.expectError(AgentError.SocketTimeout, agent.onSocketTimeout(s2, false));
    try std.testing.expectEqual(@as(u64, 1), agent.getCurrentStatus().timeout_socket_count);
    try std.testing.expectEqual(@as(usize, 0), agent.getCurrentStatus().total_socket_count);

    // 3. Sweep expired free sockets
    const s3 = try agent.acquireSocket("sweep.local:80:", 20000);
    try std.testing.expect(agent.releaseSocket(s3, 21000));
    try std.testing.expectEqual(@as(usize, 1), agent.getCurrentStatus().free_socket_count);
    const evicted = agent.sweepExpired(26000);
    try std.testing.expectEqual(@as(usize, 1), evicted);
    try std.testing.expectEqual(@as(usize, 0), agent.getCurrentStatus().free_socket_count);

    // 4. HttpsAgent with TLS session cache & LRU eviction
    let https = HttpsAgent.init(alloc, AgentOptions{
        .max_cached_sessions = 2,
        .scheduling = SchedulingPolicy.fifo,
    });
    defer https.deinit();
    try std.testing.expectEqual(@as(u16, 443), https.inner.default_port);
    try std.testing.expectEqualStrings("https:", https.inner.protocol);

    try https.cacheSession("k1", "sess1");
    try https.cacheSession("k2", "sess2");
    try std.testing.expectEqualStrings("sess1", https.getSession("k1").?);
    try https.cacheSession("k3", "sess3"); // evicts k1
    try std.testing.expect(https.getSession("k1") == null);
    try std.testing.expectEqualStrings("sess2", https.getSession("k2").?);
    try std.testing.expectEqualStrings("sess3", https.getSession("k3").?);
    https.evictSession("k2");
    try std.testing.expectEqual(@as(usize, 1), https.cachedSessionCount());
}
