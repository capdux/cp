import {
    PacProxyAgent,
    PacOptions,
    ProxyDirectiveKind,
    stripPacPrefix,
    isIpHost,
    resolveServername,
    sanitizeProxyResultCredentials,
    parsePacResult,
} from "../../packages/pac-proxy-agent/src/index.cp";
const std = @import("std");

fn main(): !void {
    const alloc = std.heap.page_allocator;

    try std.testing.expectEqualStrings("http://corp/wpad.dat", stripPacPrefix("pac+http://corp/wpad.dat"));
    try std.testing.expectEqualStrings("https://corp/a.pac", stripPacPrefix("PAC+https://corp/a.pac"));
    try std.testing.expect(isIpHost("127.0.0.1"));
    try std.testing.expect(isIpHost("::1"));
    try std.testing.expect(!isIpHost("example.com"));
    try std.testing.expect(resolveServername(null, "10.0.0.1") == null);
    try std.testing.expectEqualStrings("example.com", resolveServername(null, "example.com").?);

    const sanitized = try sanitizeProxyResultCredentials(alloc, "PROXY alice:secret@proxy.corp:8080; DIRECT");
    defer alloc.free(sanitized);
    try std.testing.expectEqualStrings("PROXY <credentials>@proxy.corp:8080; DIRECT", sanitized);

    let agent = try PacProxyAgent.init(alloc, "pac+http://proxy.corp/wpad.dat", PacOptions{ fallback_to_direct: true });
    defer agent.deinit(alloc);
    try std.testing.expectEqualStrings("http://proxy.corp/wpad.dat", agent.uri);

    // SHA-1 deduplication
    const script = "function FindProxyForURL(u, h) { return 'PROXY p:8080'; }";
    try std.testing.expect(try agent.updateScript(alloc, script));
    try std.testing.expect(!(try agent.updateScript(alloc, script)));
    try std.testing.expectEqual(@as(usize, 1), agent.reload_count);

    let dirs = try agent.resolveDirectives(alloc, "PROXY p:8080; SOCKS5 s:1080");
    defer {
        for (d of dirs.items) alloc.free(d.target);
        dirs.deinit(alloc);
    }
    try std.testing.expectEqual(@as(usize, 3), dirs.items.len);
    try std.testing.expectEqual(ProxyDirectiveKind.Proxy, dirs.items[0].kind);
    try std.testing.expectEqual(ProxyDirectiveKind.Socks5, dirs.items[1].kind);
    try std.testing.expectEqual(ProxyDirectiveKind.Direct, dirs.items[2].kind);

    let empty_dirs = try parsePacResult(alloc, "", false);
    defer {
        for (d of empty_dirs.items) alloc.free(d.target);
        empty_dirs.deinit(alloc);
    }
    try std.testing.expectEqual(ProxyDirectiveKind.Direct, empty_dirs.items[0].kind);
}
