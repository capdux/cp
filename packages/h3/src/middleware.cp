import { eqIgnoreCase, trim } from "cap:ascii";
import { H3Event, setResponseHeader, setResponseStatus, getRequestIP } from "./event.cp";
import { sendJson } from "./response.cp";
const std = @import("std");

import { OwnedBytes, ManagedVec } from "cap:col";

// ============================================================================
// URL / Path Normalization Utilities (matching h3/dist/path.mjs & _utils.mjs)
// ============================================================================

pub fn withLeadingSlash(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    if (input.len == 0) return try unsafe { allocator.dupe(u8, "/") };
    if (input[0] == '/') return try unsafe { allocator.dupe(u8, input) };
    return try std.fmt.allocPrint(allocator, "/{s}", .{input});
}

pub fn withoutLeadingSlash(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    let i: usize = 0;
    while (i < input.len && input[i] == '/') i += 1;
    return try unsafe { allocator.dupe(u8, input[i..]) };
}

pub fn withTrailingSlash(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    if (input.len == 0) return try unsafe { allocator.dupe(u8, "/") };
    if (input[input.len - 1] == '/') return try unsafe { allocator.dupe(u8, input) };
    return try std.fmt.allocPrint(allocator, "{s}/", .{input});
}

pub fn withoutTrailingSlash(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    if (input.len <= 1) return try unsafe { allocator.dupe(u8, input) };
    let end = input.len;
    while (end > 1 && input[end - 1] == '/') end -= 1;
    return try unsafe { allocator.dupe(u8, input[0..end]) };
}

pub fn cleanDoubleSlashes(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    let out = OwnedBytes.init(allocator);
    let prev_slash = false;
    for (c of input) {
        if (c == '/') {
            if (!prev_slash) try out.appendByte('/');
            prev_slash = true;
        } else {
            try out.appendByte(c);
            prev_slash = false;
        }
    }
    return try out.toOwnedSlice();
}

pub fn joinUrlPath(allocator: std.mem.Allocator, base: []const u8, sub: []const u8): ![]u8 {
    if (base.len == 0) return try withLeadingSlash(allocator, sub);
    if (sub.len == 0) return try withLeadingSlash(allocator, base);
    const raw = try std.fmt.allocPrint(allocator, "{s}/{s}", .{ base, sub });
    defer { unsafe { allocator.free(raw); } }
    return try cleanDoubleSlashes(allocator, raw);
}

// ============================================================================
// W3C Trace Context (matching h3/dist/tracing.mjs)
// ============================================================================

pub struct TraceContext {
    pub version: []u8 = "",
    pub trace_id: []u8 = "",
    pub parent_id: []u8 = "",
    pub trace_flags: []u8 = "",

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.version.len > 0) unsafe { allocator.free(_.version); }
        if (_.trace_id.len > 0) unsafe { allocator.free(_.trace_id); }
        if (_.parent_id.len > 0) unsafe { allocator.free(_.parent_id); }
        if (_.trace_flags.len > 0) unsafe { allocator.free(_.trace_flags); }
    }

    pub fn isSampled(): bool {
        if (_.trace_flags.len == 0) return false;
        const val = std.fmt.parseInt(u8, _.trace_flags, 16) catch return false;
        return (val & 1) == 1;
    }

    pub fn format(allocator: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(allocator, "{s}-{s}-{s}-{s}", .{ _.version, _.trace_id, _.parent_id, _.trace_flags });
    }
}

pub fn parseTraceparent(allocator: std.mem.Allocator, header: []const u8): !TraceContext? {
    const trimmed = trim(header);
    let parts: [4][]const u8 = ["", "", "", ""];
    let count: usize = 0;
    let it = std.mem.splitScalar(u8, trimmed, '-');
    while (seg := it.next()) {
        if (count >= 4) return null;
        parts[count] = seg;
        count += 1;
    }
    if (count != 4) return null;
    if (parts[0].len != 2 || parts[1].len != 32 || parts[2].len != 16 || parts[3].len != 2) return null;
    return TraceContext{
        version: try unsafe { allocator.dupe(u8, parts[0]) },
        trace_id: try unsafe { allocator.dupe(u8, parts[1]) },
        parent_id: try unsafe { allocator.dupe(u8, parts[2]) },
        trace_flags: try unsafe { allocator.dupe(u8, parts[3]) },
    };
}

// ============================================================================
// Security Headers & In-Memory Rate Limiter Middleware
// ============================================================================

pub struct SecurityHeadersConfig {
    pub x_content_type_options: []const u8 = "nosniff",
    pub x_frame_options: []const u8 = "SAMEORIGIN",
    pub referrer_policy: []const u8 = "no-referrer",
    pub strict_transport_security: []const u8 = "",
    pub content_security_policy: []const u8 = "",
}

pub fn applySecurityHeaders(event: *H3Event, allocator: std.mem.Allocator, cfg: SecurityHeadersConfig): !void {
    if (cfg.x_content_type_options.len > 0) {
        try setResponseHeader(event, allocator, "x-content-type-options", cfg.x_content_type_options);
    }
    if (cfg.x_frame_options.len > 0) {
        try setResponseHeader(event, allocator, "x-frame-options", cfg.x_frame_options);
    }
    if (cfg.referrer_policy.len > 0) {
        try setResponseHeader(event, allocator, "referrer-policy", cfg.referrer_policy);
    }
    if (cfg.strict_transport_security.len > 0) {
        try setResponseHeader(event, allocator, "strict-transport-security", cfg.strict_transport_security);
    }
    if (cfg.content_security_policy.len > 0) {
        try setResponseHeader(event, allocator, "content-security-policy", cfg.content_security_policy);
    }
}

pub struct RateLimitBucket {
    pub key: []u8 = "",
    pub count: usize = 0,
    pub window_start: i64 = 0,
}

pub struct RateLimiter {
    pub max_requests: usize = 100,
    pub window_sec: i64 = 60,
    pub buckets: ManagedVec<RateLimitBucket>? = null,

    pub static fn init(max_requests: usize, window_sec: i64): RateLimiter {
        return RateLimiter{
            max_requests: if (max_requests == 0) 100 else max_requests,
            window_sec: if (window_sec <= 0) 60 else window_sec,
            buckets: null,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.buckets != null) {
            const buckets = &_.buckets.?;
            for (b of buckets.items) unsafe { allocator.free(b.key); }
            buckets.deinit();
            _.buckets = null;
        }
    }

    /// Check & increment rate limit for `key` at timestamp `now_sec`. Returns remaining quota or `null` if exceeded.
    pub fn check(*_, allocator: std.mem.Allocator, key: []const u8, now_sec: i64): !usize? {
        if (_.buckets == null) _.buckets = ManagedVec<RateLimitBucket>.init(allocator);
        const buckets = &_.buckets.?;
        for (i of 0..buckets.items.len) {
            const idx = @as(usize, @intCast(i));
            if (std.mem.eql(u8, buckets.items[idx].key, key)) {
                if (now_sec - buckets.items[idx].window_start >= _.window_sec) {
                    buckets.items[idx].count = 1;
                    buckets.items[idx].window_start = now_sec;
                    return _.max_requests - 1;
                }
                if (buckets.items[idx].count >= _.max_requests) return null;
                buckets.items[idx].count += 1;
                return _.max_requests - buckets.items[idx].count;
            }
        }
        try buckets.push(RateLimitBucket{
            key: try unsafe { allocator.dupe(u8, key) },
            count: 1,
            window_start: now_sec,
        });
        return _.max_requests - 1;
    }

    pub fn applyToEvent(*_, allocator: std.mem.Allocator, event: *H3Event, now_sec: i64): !bool {
        const ip = getRequestIP(event, true) orelse "anonymous";
        const limit_str = try std.fmt.allocPrint(allocator, "{d}", .{_.max_requests});
        defer { unsafe { allocator.free(limit_str); } }
        try setResponseHeader(event, allocator, "x-ratelimit-limit", limit_str);

        if (rem := try _.check(allocator, ip, now_sec)) {
            const rem_str = try std.fmt.allocPrint(allocator, "{d}", .{rem});
            defer { unsafe { allocator.free(rem_str); } }
            try setResponseHeader(event, allocator, "x-ratelimit-remaining", rem_str);
            return true;
        }
        try setResponseHeader(event, allocator, "x-ratelimit-remaining", "0");
        try sendJson(event, allocator, "{\"error\":true,\"status\":429,\"message\":\"Too Many Requests\"}", 429);
        return false;
    }
}

// ============================================================================
// CLI Serve Options Parser (matching bin/h3.mjs)
// ============================================================================

pub struct CliServeOptions {
    pub entry: []const u8 = "",
    pub host: []const u8 = "localhost",
    pub port: u16 = 3000,
    pub prod: bool = false,
}

pub fn parseCliServeArgs(args: []const []const u8): CliServeOptions {
    let opts = CliServeOptions{};
    let i: usize = 0;
    while (i < args.len) {
        const a = args[i];
        if ((std.mem.eql(u8, a, "--port") || std.mem.eql(u8, a, "-p")) && i + 1 < args.len) {
            i += 1;
            opts.port = std.fmt.parseInt(u16, args[i], 10) catch 3000;
        } else if ((std.mem.eql(u8, a, "--host") || std.mem.eql(u8, a, "-h")) && i + 1 < args.len) {
            i += 1;
            opts.host = args[i];
        } else if (std.mem.eql(u8, a, "--prod")) {
            opts.prod = true;
        } else if (a.len > 0 && a[0] != '-' && opts.entry.len == 0) {
            opts.entry = a;
        }
        i += 1;
    }
    return opts;
}
