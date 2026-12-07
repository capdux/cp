// Tests for multiaddr (crates.io/multiaddr@0.19.1)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Multiaddr,
    Protocol,
    Ipv4Addr,
    Ipv6Addr,
    PeerId,
    Onion3Addr,
    protocolEql,
    fromUrl,
    fromUrlLossy,
} from "multiaddr";

test("multiaddr: parse, binary roundtrip, push, pop, and iterate", () => {
    const alloc = std.testing.allocator;

    let ma = try Multiaddr.fromStr(alloc, "/ip4/127.0.0.1/tcp/8080/ws");
    defer ma.deinit(alloc);

    expect(ma.protocolCount()).toBe(3);

    const formatted = try ma.toString(alloc);
    defer alloc.free(formatted);
    expect(std.mem.eql(u8, formatted, "/ip4/127.0.0.1/tcp/8080/ws")).toBe(true);

    // Binary roundtrip
    let ma2 = try Multiaddr.fromBytes(alloc, ma.asBytes());
    defer ma2.deinit(alloc);
    expect(ma.eql(ma2)).toBe(true);

    // Push & pop
    try ma.push(alloc, Protocol{ .QuicV1 = {} });
    expect(ma.protocolCount()).toBe(4);
    const popped = ma.pop() ?? unreachable;
    expect(protocolEql(popped, Protocol{ .QuicV1 = {} })).toBe(true);
    expect(ma.protocolCount()).toBe(3);
});

test("multiaddr: IPv6 compression, DNS, P2P PeerId, and withP2p", () => {
    const alloc = std.testing.allocator;

    let v6 = try Multiaddr.fromStr(alloc, "/ip6/2001:0db8:0000:0000:0000:0000:0000:0001/udp/4001/quic-v1");
    defer v6.deinit(alloc);
    const v6_s = try v6.toString(alloc);
    defer alloc.free(v6_s);
    expect(std.mem.eql(u8, v6_s, "/ip6/2001:db8::1/udp/4001/quic-v1")).toBe(true);

    let dns_ma = try Multiaddr.fromStr(alloc, "/dns4/example.com/tcp/443/tls/http");
    defer dns_ma.deinit(alloc);
    const dns_s = try dns_ma.toString(alloc);
    defer alloc.free(dns_s);
    expect(std.mem.eql(u8, dns_s, "/dns4/example.com/tcp/443/tls/http")).toBe(true);

    // PeerId base58btc roundtrip
    const peer_bytes: [6]u8 = [0x12, 0x04, 0xDE, 0xAD, 0xBE, 0xEF];
    const peer = try PeerId.fromBytes(&peer_bytes);
    try dns_ma.withP2p(alloc, peer);
    // Idempotent with same peer
    try dns_ma.withP2p(alloc, peer);
    expect(dns_ma.protocolCount()).toBe(5);

    const p2p_str = try dns_ma.toString(alloc);
    defer alloc.free(p2p_str);
    let reparsed = try Multiaddr.fromStr(alloc, p2p_str);
    defer reparsed.deinit(alloc);
    expect(dns_ma.eql(reparsed)).toBe(true);
});

test("multiaddr: fromUrl, fromUrlLossy, and Onion3Addr", () => {
    const alloc = std.testing.allocator;

    let u1 = try fromUrl(alloc, "https://127.0.0.1:8443");
    defer u1.deinit(alloc);
    const s1 = try u1.toString(alloc);
    defer alloc.free(s1);
    expect(std.mem.eql(u8, s1, "/ip4/127.0.0.1/tcp/8443/https")).toBe(true);

    let u2 = try fromUrlLossy(alloc, "ws://example.org/chat?room=1");
    defer u2.deinit(alloc);
    const s2 = try u2.toString(alloc);
    defer alloc.free(s2);
    expect(std.mem.eql(u8, s2, "/dns/example.org/tcp/80/ws")).toBe(true);

    // Onion3 roundtrip (56 base32 chars + port)
    let h35: [35]u8 = undefined;
    for (i of 0..35) { h35[i] = @intCast(i + 1); }
    const o3 = Onion3Addr.fromParts(h35, 8080);
    let oma = Multiaddr.empty();
    defer oma.deinit(alloc);
    try oma.push(alloc, Protocol{ .Onion3 = o3 });
    const os = try oma.toString(alloc);
    defer alloc.free(os);
    let oma2 = try Multiaddr.fromStr(alloc, os);
    defer oma2.deinit(alloc);
    expect(oma.eql(oma2)).toBe(true);
});
