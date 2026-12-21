const std = @import("std");
import { TrustProxyMode, TrustProxyConfig, ServerRequest } from "./types.cp";
import { FastURL } from "./url.cp";

pub fn ipv4FromMapped(address: []const u8): []const u8 {
    if (std.mem.startsWith(u8, address, "::ffff:") || std.mem.startsWith(u8, address, "::FFFF:")) {
        return address[7..];
    }
    return address;
}

pub fn isLoopbackAddress(address: []const u8): bool {
    const norm = ipv4FromMapped(address);
    return std.mem.eql(u8, norm, "127.0.0.1") ||
        std.mem.startsWith(u8, norm, "127.") ||
        std.mem.eql(u8, norm, "::1") ||
        std.mem.eql(u8, norm, "localhost");
}

pub fn isValidHostHeader(host: []const u8): bool {
    if (host.len == 0 || host.len > 255) return false;
    for (c of host) {
        const ok = (c >= 'a' && c <= 'z') ||
            (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') ||
            c == '.' || c == '-' || c == ':' || c == '[' || c == ']';
        if (!ok) return false;
    }
    return true;
}

pub fn forwardedHostHasPort(host: []const u8): bool {
    if (host.len == 0) return false;
    if (host[0] == '[') {
        const close_b = std.mem.indexOfScalar(u8, host, ']') ?? return false;
        return close_b + 1 < host.len && host[close_b + 1] == ':';
    }
    const colon = std.mem.lastIndexOfScalar(u8, host, ':') ?? return false;
    // Ensure it's not a bare IPv6 address (multiple colons)
    if (std.mem.indexOfScalar(u8, host, ':').? != colon) return false;
    return colon + 1 < host.len;
}

pub fn isTrustedProxy(cfg: TrustProxyConfig, remote_address: ([]const u8)?): bool {
    const addr = remote_address ?? return false;
    if (addr.len == 0) return false;
    const norm = ipv4FromMapped(addr);
    return switch (cfg.mode) {
        TrustProxyMode.Disabled => false,
        TrustProxyMode.All => true,
        TrustProxyMode.Loopback => isLoopbackAddress(norm),
        TrustProxyMode.AllowList => {
            for (allowed of cfg.allow_list) {
                if (std.mem.eql(u8, ipv4FromMapped(allowed), norm)) return true;
            }
            return false;
        },
    };
}

pub fn splitForwardedList(allocator: std.mem.Allocator, header_value: []const u8): !std.ArrayList([]const u8) {
    let out: std.ArrayList([]const u8) = .empty;
    errdefer out.deinit(allocator);
    let it = std.mem.splitScalar(u8, header_value, ',');
    while (part := it.next()) {
        const trimmed = std.mem.trim(u8, part, " \t");
        if (trimmed.len > 0) try out.append(allocator, trimmed);
    }
    return out;
}

pub fn trustedHops(
    allocator: std.mem.Allocator,
    cfg: TrustProxyConfig,
    peer: ([]const u8)?,
    forwarded_for: ([]const u8)?,
): !usize {
    if (!isTrustedProxy(cfg, peer)) return 0;
    const xff = forwarded_for ?? return 1;
    let list = try splitForwardedList(allocator, xff);
    defer list.deinit(allocator);
    if (list.items.len == 0) return 1;

    let hops: usize = 1;
    let idx: usize = list.items.len;
    while (idx > 0) {
        idx -= 1;
        if (isTrustedProxy(cfg, list.items[idx])) {
            hops += 1;
        } else {
            break;
        }
    }
    return hops;
}

pub fn forwardedHopValue(
    allocator: std.mem.Allocator,
    header_value: ([]const u8)?,
    hops: usize,
): !([]const u8)? {
    if (hops == 0) return null;
    const raw = header_value ?? return null;
    let list = try splitForwardedList(allocator, raw);
    defer list.deinit(allocator);
    if (list.items.len == 0) return null;
    if (hops >= list.items.len) return list.items[0];
    return list.items[list.items.len - hops];
}

pub fn resolveClientIP(
    allocator: std.mem.Allocator,
    cfg: TrustProxyConfig,
    peer: ([]const u8)?,
    forwarded_for: ([]const u8)?,
): !([]const u8)? {
    if (!isTrustedProxy(cfg, peer)) return peer;
    const hops = try trustedHops(allocator, cfg, peer, forwarded_for);
    if (ip := try forwardedHopValue(allocator, forwarded_for, hops)) {
        return ip;
    }
    return peer;
}

pub fn applyTrustedProxy(
    allocator: std.mem.Allocator,
    req: *ServerRequest,
    cfg: TrustProxyConfig,
): !void {
    if (cfg.mode == TrustProxyMode.Disabled) return;
    if (!isTrustedProxy(cfg, req.ip)) return;

    const xff = req.headers.get("x-forwarded-for");
    const hops = try trustedHops(allocator, cfg, req.ip, xff);

    if (client_ip := try resolveClientIP(allocator, cfg, req.ip, xff)) {
        try req.setIp(allocator, client_ip);
    }

    const xf_proto = try forwardedHopValue(allocator, req.headers.get("x-forwarded-proto"), hops);
    const xf_host = try forwardedHopValue(allocator, req.headers.get("x-forwarded-host"), hops);
    const xf_port = try forwardedHopValue(allocator, req.headers.get("x-forwarded-port"), hops);

    if (xf_proto == null && xf_host == null && xf_port == null) return;

    let parsed = FastURL.parse(allocator, req.url) catch return;
    defer parsed.deinit(allocator);

    let new_proto = parsed.protocol;
    if (p := xf_proto) {
        if (std.ascii.eqlIgnoreCase(p, "https")) {
            new_proto = "https:";
            req.protocol = "https";
        } else if (std.ascii.eqlIgnoreCase(p, "http")) {
            new_proto = "http:";
            req.protocol = "http";
        }
    }

    let new_host_buf: []u8 = [];
    defer if (new_host_buf.len > 0) unsafe { allocator.free(new_host_buf); }
    let new_host = parsed.host;

    if (h := xf_host) {
        if (isValidHostHeader(h)) {
            if (xf_port != null && !forwardedHostHasPort(h)) {
                const port_str = xf_port.?;
                const is_def = (std.mem.eql(u8, new_proto, "https:") && std.mem.eql(u8, port_str, "443")) ||
                    (std.mem.eql(u8, new_proto, "http:") && std.mem.eql(u8, port_str, "80"));
                if (!is_def) {
                    new_host_buf = try std.fmt.allocPrint(allocator, "{s}:{s}", .{ h, port_str });
                    new_host = new_host_buf;
                } else {
                    new_host = h;
                }
            } else {
                new_host = h;
            }
        }
    }

    const rebuilt = try std.fmt.allocPrint(allocator, "{s}//{s}{s}{s}{s}", .{
        new_proto,
        new_host,
        parsed.pathname,
        parsed.search,
        parsed.hash,
    });
    defer { unsafe { allocator.free(rebuilt); } }
    try req.setUrl(allocator, rebuilt);
}
