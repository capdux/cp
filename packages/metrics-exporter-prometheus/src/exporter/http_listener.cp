// packages/metrics-exporter-prometheus/src/exporter/http_listener.cp
// HTTP scrape handler with IPv4 CIDR allowlist validation and Accept content negotiation (text vs protobuf).
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { PrometheusRecorder } from "../recorder.cp";
import pbMod from "../protobuf.cp";

/// IPv4 address + CIDR prefix length for scrape allowlisting (e.g. `127.0.0.1/32`, `10.0.0.0/8`).
pub struct IpCidr {
    pub network: u32,
    pub prefix_len: u8,

    /// Parse an IPv4 address (`a.b.c.d`) or CIDR (`a.b.c.d/len`).
    pub static fn parse(s: []const u8): !IpCidr {
        const slash = std.mem.indexOfScalar(u8, s, '/');
        const ip_part = if (idx := slash) s[0..idx] else s;
        let prefix: u8 = 32;
        if (idx := slash) {
            prefix = std.fmt.parseInt(u8, s[idx + 1 ..], 10) catch return error.InvalidAllowlistAddress;
            if (prefix > 32) return error.InvalidAllowlistAddress;
        }
        const addr = parseIpv4(ip_part)?;
        const mask: u32 = prefixMask(prefix);
        return IpCidr{
            .network = addr & mask,
            .prefix_len = prefix,
        };
    }

    pub fn contains(ip: u32): bool {
        const mask = prefixMask(_.prefix_len);
        return (ip & mask) == _.network;
    }

    pub fn containsStr(ip_str: []const u8): bool {
        const ip = parseIpv4(ip_str) catch return false;
        return _.contains(ip);
    }
}

pub fn parseIpv4(s: []const u8): !u32 {
    let it = std.mem.splitScalar(u8, s, '.');
    let octets: [4]u8 = [0, 0, 0, 0];
    let count: usize = 0;
    while (part := it.next()) {
        if (count >= 4) return error.InvalidAllowlistAddress;
        octets[count] = std.fmt.parseInt(u8, part, 10) catch return error.InvalidAllowlistAddress;
        count += 1;
    }
    if (count != 4) return error.InvalidAllowlistAddress;
    return (@as(u32, octets[0]) << 24) |
        (@as(u32, octets[1]) << 16) |
        (@as(u32, octets[2]) << 8) |
        @as(u32, octets[3]);
}

fn prefixMask(prefix_len: u8): u32 {
    if (prefix_len == 0) return 0;
    if (prefix_len >= 32) return 0xFFFFFFFF;
    const shift: u5 = @intCast(32 - prefix_len);
    return @as(u32, 0xFFFFFFFF) << shift;
}

/// Content format negotiated from the HTTP `Accept` header.
pub const ScrapeFormat = enum {
    text,
    protobuf,
};

/// Negotiate exposition format from an HTTP `Accept` header value.
pub fn negotiateAcceptFormat(accept_header: ([]const u8)?): ScrapeFormat {
    const hdr = accept_header orelse return .text;
    if (std.mem.indexOf(u8, hdr, "application/vnd.google.protobuf") != null) {
        return .protobuf;
    }
    return .text;
}

/// Incoming HTTP scrape request descriptor.
pub struct HttpScrapeRequest {
    pub method: []const u8 = "GET",
    pub path: []const u8 = "/metrics",
    pub remote_ip: []const u8 = "127.0.0.1",
    pub accept: ([]const u8)? = null,
}

/// HTTP scrape response returned by `HttpExporterHandler.handleScrape`.
pub struct HttpScrapeResponse {
    pub status: u16,
    pub content_type: []const u8,
    pub body: []u8,
    alloc: std.mem.Allocator,

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.body); }
    }

    /// Format as a complete HTTP/1.1 response message.
    pub fn toHttp1(alloc: std.mem.Allocator): ![]u8 {
        const reason: []const u8 = switch (_.status) {
            200 => "OK",
            403 => "Forbidden",
            405 => "Method Not Allowed",
            else => "Internal Server Error",
        };
        let out = OwnedBytes.init(alloc);
        const head = std.fmt.allocPrint(
            alloc,
            "HTTP/1.1 {d} {s}\r\nContent-Type: {s}\r\nContent-Length: {d}\r\nConnection: close\r\n\r\n",
            .{ _.status, reason, _.content_type, _.body.len },
        )?;
        defer { unsafe { alloc.free(head); } }
        out.appendSlice(head)?;
        out.appendSlice(_.body)?;
        return out.toOwnedSlice();
    }
}

/// HTTP exporter endpoint handler enforcing IP allowlist, HTTP method, and Accept negotiation.
pub struct HttpExporterHandler {
    pub listen_host: []u8,
    pub listen_port: u16,
    pub allowed_addresses: std.ArrayList(IpCidr),
    alloc: std.mem.Allocator,

    pub static fn init(alloc: std.mem.Allocator, host: []const u8, port: u16): !HttpExporterHandler {
        return HttpExporterHandler{
            .listen_host = unsafe { alloc.dupe(u8, host) }?,
            .listen_port = port,
            .allowed_addresses = .empty,
            .alloc = alloc,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.listen_host); }
        _.allowed_addresses.deinit(_.alloc);
    }

    pub fn addAllowedCidr(*_, cidr_str: []const u8): !void {
        const cidr = IpCidr.parse(cidr_str)?;
        _.allowed_addresses.append(_.alloc, cidr)?;
    }

    pub fn isAddressAllowed(remote_ip: []const u8): bool {
        if (_.allowed_addresses.items.len == 0) return true;
        for (cidr of _.allowed_addresses.items) {
            if (cidr.containsStr(remote_ip)) return true;
        }
        return false;
    }

    /// Handle an HTTP scrape request against `recorder`.
    pub fn handleScrape(
        alloc: std.mem.Allocator,
        recorder: *PrometheusRecorder,
        req: HttpScrapeRequest,
    ): !HttpScrapeResponse {
        if (!_.isAddressAllowed(req.remote_ip)) {
            return HttpScrapeResponse{
                .status = 403,
                .content_type = "text/plain; charset=utf-8",
                .body = unsafe { alloc.dupe(u8, "Forbidden\n") }?,
                .alloc = alloc,
            };
        }
        if (!std.ascii.eqlIgnoreCase(req.method, "GET") and !std.ascii.eqlIgnoreCase(req.method, "HEAD")) {
            return HttpScrapeResponse{
                .status = 405,
                .content_type = "text/plain; charset=utf-8",
                .body = unsafe { alloc.dupe(u8, "Method Not Allowed\n") }?,
                .alloc = alloc,
            };
        }
        const fmt_choice = negotiateAcceptFormat(req.accept);
        if (fmt_choice == .protobuf) {
            const payload = recorder.renderProtobuf(alloc)?;
            return HttpScrapeResponse{
                .status = 200,
                .content_type = pbMod.PROTOBUF_CONTENT_TYPE,
                .body = payload,
                .alloc = alloc,
            };
        }
        const text_payload = recorder.render(alloc)?;
        return HttpScrapeResponse{
            .status = 200,
            .content_type = pbMod.TEXT_CONTENT_TYPE,
            .body = text_payload,
            .alloc = alloc,
        };
    }
}
