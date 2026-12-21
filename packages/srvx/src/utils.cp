const std = @import("std");
import { exists, readFileSync } from "cap:fs";
import { SrvxError, ServerOptions, TlsOptions } from "./types.cp";
import { FastURL } from "./url.cp";

pub fn ansiWrap(allocator: std.mem.Allocator, code: []const u8, text: []const u8, reset: []const u8): ![]u8 {
    return std.fmt.allocPrint(allocator, "\x1b[{s}m{s}\x1b[{s}m", .{ code, text, reset });
}

pub fn bold(allocator: std.mem.Allocator, text: []const u8): ![]u8 {
    return ansiWrap(allocator, "1", text, "22");
}

pub fn gray(allocator: std.mem.Allocator, text: []const u8): ![]u8 {
    return ansiWrap(allocator, "90", text, "39");
}

pub fn green(allocator: std.mem.Allocator, text: []const u8): ![]u8 {
    return ansiWrap(allocator, "32", text, "39");
}

pub fn red(allocator: std.mem.Allocator, text: []const u8): ![]u8 {
    return ansiWrap(allocator, "31", text, "39");
}

pub fn yellow(allocator: std.mem.Allocator, text: []const u8): ![]u8 {
    return ansiWrap(allocator, "33", text, "39");
}

pub fn blue(allocator: std.mem.Allocator, text: []const u8): ![]u8 {
    return ansiWrap(allocator, "34", text, "39");
}

pub fn cyan(allocator: std.mem.Allocator, text: []const u8): ![]u8 {
    return ansiWrap(allocator, "36", text, "39");
}

pub fn magenta(allocator: std.mem.Allocator, text: []const u8): ![]u8 {
    return ansiWrap(allocator, "35", text, "39");
}

pub fn ansiHyperlink(allocator: std.mem.Allocator, label: []const u8, href: []const u8): ![]u8 {
    return std.fmt.allocPrint(allocator, "\x1b]8;;{s}\x07{s}\x1b]8;;\x07", .{ href, label });
}

pub struct PortAndHost {
    pub port: u16 = 3000,
    pub hostname: []const u8 = "localhost",
}

pub fn resolvePortAndHost(port_opt: u16?, port_str_opt: ([]const u8)?, host_opt: ([]const u8)?): !PortAndHost {
    let port: u16 = 3000;
    if (p := port_opt) {
        port = p;
    } else if (ps := port_str_opt) {
        const trimmed = std.mem.trim(u8, ps, " \t\r\n");
        if (trimmed.len > 0) {
            const parsed = std.fmt.parseInt(i64, trimmed, 10) catch return SrvxError.InvalidCliArgument;
            if (parsed < 0 || parsed > 65535) return SrvxError.InvalidCliArgument;
            port = @intCast(parsed);
        }
    }
    let hostname: []const u8 = "localhost";
    if (h := host_opt) {
        if (h.len > 0) hostname = h;
    }
    return PortAndHost{ port: port, hostname: hostname };
}

pub fn fmtURL(allocator: std.mem.Allocator, host: []const u8, port: u16, secure: bool): !([]u8)? {
    if (host.len == 0 || port == 0) return null;
    const scheme = if (secure) "https" else "http";
    const has_colon = std.mem.indexOfScalar(u8, host, ':') != null;
    const is_bracketed = host.len >= 2 && host[0] == '[' && host[host.len - 1] == ']';
    if (has_colon && !is_bracketed) {
        return try std.fmt.allocPrint(allocator, "{s}://[{s}]:{d}/", .{ scheme, host, port });
    }
    return try std.fmt.allocPrint(allocator, "{s}://{s}:{d}/", .{ scheme, host, port });
}

pub fn formatListeningBanner(allocator: std.mem.Allocator, url: []const u8, use_color: bool): ![]u8 {
    let display_url: []const u8 = url;
    let display_buf: []u8 = [];
    defer if (display_buf.len > 0) unsafe { allocator.free(display_buf); }

    let extra: []const u8 = "";
    if (parsed_const := FastURL.parse(allocator, url) catch null) {
        let parsed = parsed_const;
        defer parsed.deinit(allocator);
        if (std.mem.eql(u8, parsed.hostname, "[::]") || std.mem.eql(u8, parsed.hostname, "0.0.0.0")) {
            if (parsed.port.len > 0) {
                display_buf = try std.fmt.allocPrint(allocator, "{s}//localhost:{s}{s}", .{
                    parsed.protocol,
                    parsed.port,
                    parsed.pathname,
                });
            } else {
                display_buf = try std.fmt.allocPrint(allocator, "{s}//localhost{s}", .{
                    parsed.protocol,
                    parsed.pathname,
                });
            }
            display_url = display_buf;
            extra = " (all interfaces)";
        }
    }

    if (use_color) {
        return std.fmt.allocPrint(
            allocator,
            "\x1b[32m\xe2\x9e\x9c Listening on:\x1b[0m \x1b[36m{s}\x1b[0m\x1b[2m{s}\x1b[0m",
            .{ display_url, extra },
        );
    }
    return std.fmt.allocPrint(allocator, "\xe2\x9e\x9c Listening on: {s}{s}", .{ display_url, extra });
}

pub struct ResolvedTls {
    pub cert: []const u8 = "",
    pub key: []const u8 = "",
    pub passphrase: []const u8 = "",
    pub owns_cert: bool = false,
    pub owns_key: bool = false,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.owns_cert && _.cert.len > 0) unsafe { allocator.free(_.cert); }
        if (_.owns_key && _.key.len > 0) unsafe { allocator.free(_.key); }
    }
}

pub fn resolveCertOrKey(allocator: std.mem.Allocator, value: []const u8): !([]u8)? {
    if (value.len == 0) return null;
    if (std.mem.startsWith(u8, value, "-----BEGIN ")) {
        return try unsafe { allocator.dupe(u8, value) };
    }
    if (!exists(value)) return SrvxError.EntryNotFound;
    const content = readFileSync(value);
    return try unsafe { allocator.dupe(u8, content) };
}

pub fn resolveTLSOptions(
    allocator: std.mem.Allocator,
    tls_opt: TlsOptions?,
    force_http: bool,
    require_https: bool,
): !ResolvedTls? {
    if (force_http) return null;
    const tls = tls_opt ?? {
        if (require_https) return SrvxError.InvalidCliArgument;
        return null;
    };
    const cert_opt = try resolveCertOrKey(allocator, tls.cert);
    errdefer if (c := cert_opt) unsafe { allocator.free(c); }
    const key_opt = try resolveCertOrKey(allocator, tls.key);
    errdefer if (k := key_opt) unsafe { allocator.free(k); }

    if (cert_opt == null && key_opt == null) {
        if (require_https) return SrvxError.InvalidCliArgument;
        return null;
    }
    if (cert_opt == null || key_opt == null) {
        return SrvxError.InvalidCliArgument;
    }
    return ResolvedTls{
        cert: cert_opt.?,
        key: key_opt.?,
        passphrase: tls.passphrase,
        owns_cert: true,
        owns_key: true,
    };
}

pub struct WaitUntilTracker {
    pub pending: usize = 0,
    pub completed: usize = 0,
    pub flushed: bool = false,

    pub fn track(*_) {
        _.pending += 1;
        _.flushed = false;
    }

    pub fn settleOne(*_) {
        if (_.pending > 0) {
            _.pending -= 1;
            _.completed += 1;
        }
    }

    pub fn waitAll(*_): usize {
        const count = _.pending;
        _.completed += _.pending;
        _.pending = 0;
        _.flushed = true;
        return count;
    }

    pub fn size(): usize {
        return _.pending;
    }
}

pub fn createWaitUntil(): WaitUntilTracker {
    return WaitUntilTracker{};
}
