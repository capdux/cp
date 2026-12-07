// URL-to-Multiaddr conversion for multiaddr (crates.io/multiaddr@0.19.1)
// Mirrors upstream `src/from_url.rs` (`from_url` and `from_url_lossy`).

const std = @import("std");
import { FromUrlError } from "./errors.cp";
import { Ipv4Addr, Ipv6Addr, parseU16Dec } from "./ip.cp";
import { Protocol, writeProtocolBytes } from "./protocol.cp";

/// Converts a URL string (`http://`, `https://`, `ws://`, `wss://`, `unix://`)
/// into a binary multiaddr byte slice. Rejects lossy URLs (queries, fragments, credentials).
pub fn fromUrlBytes(alloc: std.mem.Allocator, url_str: []const u8, lossy: bool): FromUrlError![]u8 {
    // Locate "://"
    let scheme_end: usize? = null;
    if (url_str.len >= 3) {
        for (i of 0..(url_str.len - 2)) {
            if (url_str[i] == ':' && url_str[i + 1] == '/' && url_str[i + 2] == '/') {
                scheme_end = i;
                break;
            }
        }
    }
    const se = scheme_end ?? return FromUrlError.BadUrl;
    const scheme = url_str[0..se];
    const after_scheme = url_str[se + 3 ..];

    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);

    if (std.mem.eql(u8, scheme, "unix")) {
        if (after_scheme.len == 0) return FromUrlError.BadUrl;
        writeProtocolBytes(Protocol{ .Unix = after_scheme }, &out, alloc) catch return FromUrlError.OutOfMemory;
        return out.toOwnedSlice(alloc) catch return FromUrlError.OutOfMemory;
    }

    const is_http = std.mem.eql(u8, scheme, "http");
    const is_https = std.mem.eql(u8, scheme, "https");
    const is_ws = std.mem.eql(u8, scheme, "ws");
    const is_wss = std.mem.eql(u8, scheme, "wss");
    if (!is_http && !is_https && !is_ws && !is_wss) {
        return FromUrlError.UnsupportedScheme;
    }

    // Split authority from path/query/fragment
    let path_start = after_scheme.len;
    for (i of 0..after_scheme.len) {
        if (after_scheme[i] == '/' || after_scheme[i] == '?' || after_scheme[i] == '#') {
            path_start = i;
            break;
        }
    }
    const authority = after_scheme[0..path_start];
    const tail = after_scheme[path_start..];

    if (!lossy) {
        // Reject userinfo (@), query (?), fragment (#), or non-root path
        for (i of 0..authority.len) {
            if (authority[i] == '@') return FromUrlError.InformationLoss;
        }
        if (tail.len > 0 && !std.mem.eql(u8, tail, "/")) {
            return FromUrlError.InformationLoss;
        }
    }

    // Strip optional userinfo in lossy mode
    let host_port = authority;
    for (i of 0..authority.len) {
        if (authority[i] == '@') {
            host_port = authority[i + 1 ..];
            break;
        }
    }
    if (host_port.len == 0) return FromUrlError.BadUrl;

    // Parse host and optional :port (handles [ipv6]:port)
    let host: []const u8 = host_port;
    let port_opt: u16? = null;
    if (host_port[0] == '[') {
        let close_idx: usize? = null;
        for (i of 1..host_port.len) {
            if (host_port[i] == ']') {
                close_idx = i;
                break;
            }
        }
        const ci = close_idx ?? return FromUrlError.BadUrl;
        host = host_port[1..ci];
        if (ci + 1 < host_port.len) {
            if (host_port[ci + 1] != ':') return FromUrlError.BadUrl;
            port_opt = parseU16Dec(host_port[ci + 2 ..]) catch return FromUrlError.InvalidPort;
        }
        const v6 = Ipv6Addr.parse(host) catch return FromUrlError.InvalidIpAddress;
        writeProtocolBytes(Protocol{ .Ip6 = v6 }, &out, alloc) catch return FromUrlError.OutOfMemory;
    } else {
        let colon_idx: usize? = null;
        for (i of 0..host_port.len) {
            if (host_port[i] == ':') {
                colon_idx = i;
                break;
            }
        }
        if (ci := colon_idx) {
            host = host_port[0..ci];
            port_opt = parseU16Dec(host_port[ci + 1 ..]) catch return FromUrlError.InvalidPort;
        }
        if (v4 := Ipv4Addr.parse(host) catch null) {
            writeProtocolBytes(Protocol{ .Ip4 = v4 }, &out, alloc) catch return FromUrlError.OutOfMemory;
        } else {
            writeProtocolBytes(Protocol{ .Dns = host }, &out, alloc) catch return FromUrlError.OutOfMemory;
        }
    }

    const default_port: u16 = if (is_https || is_wss) 443 else 80;
    const final_port: u16 = port_opt ?? default_port;
    writeProtocolBytes(Protocol{ .Tcp = final_port }, &out, alloc) catch return FromUrlError.OutOfMemory;

    if (is_http) {
        writeProtocolBytes(Protocol{ .Http = {} }, &out, alloc) catch return FromUrlError.OutOfMemory;
    } else if (is_https) {
        writeProtocolBytes(Protocol{ .Https = {} }, &out, alloc) catch return FromUrlError.OutOfMemory;
    } else if (is_ws) {
        writeProtocolBytes(Protocol{ .Ws = "/" }, &out, alloc) catch return FromUrlError.OutOfMemory;
    } else if (is_wss) {
        writeProtocolBytes(Protocol{ .Wss = "/" }, &out, alloc) catch return FromUrlError.OutOfMemory;
    }

    return out.toOwnedSlice(alloc) catch return FromUrlError.OutOfMemory;
}
