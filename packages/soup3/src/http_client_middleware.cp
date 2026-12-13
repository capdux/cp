// packages/soup3/src/http_client_middleware.cp — Retry/Backoff, Token Bucket Rate Limiter, Circuit Breaker, W3C Traceparent & Robots.txt

const std = @import("std");
import { SoupErr } from "./enums_flags.cp";
import { appendSlice } from "./uri_functions.cp";

// Retry & Exponential Backoff Policy
pub struct RetryPolicy {
    pub max_retries: u32;
    pub base_delay_ms: u64;
    pub max_delay_ms: u64;
    pub retry_on_5xx: bool;
    pub retry_on_429: bool;
    pub retry_on_408: bool;

    pub static fn defaultPolicy(): RetryPolicy {
        return RetryPolicy {
            max_retries: 3,
            base_delay_ms: 200,
            max_delay_ms: 10000,
            retry_on_5xx: true,
            retry_on_429: true,
            retry_on_408: true,
        };
    }

    pub fn shouldRetry(attempt: u32, status_code: u32): bool {
        if (attempt >= _.max_retries) { return false; }
        if (_.retry_on_429 && status_code == 429) { return true; }
        if (_.retry_on_408 && status_code == 408) { return true; }
        if (_.retry_on_5xx && status_code >= 500 && status_code < 600 && status_code != 501) {
            return true;
        }
        return false;
    }

    pub fn backoffDelayMs(attempt: u32): u64 {
        const shift: u6 = if (attempt > 20) 20 else @intCast(attempt);
        const mult: u64 = @as(u64, 1) << shift;
        const raw = _.base_delay_ms * mult;
        return if (raw > _.max_delay_ms) _.max_delay_ms else raw;
    }
}

// Token Bucket Rate Limiter
pub struct RateLimiter {
    pub capacity: f64;
    pub tokens: f64;
    pub refill_per_sec: f64;
    pub last_refill_ms: i64;

    pub static fn init(capacity: f64, refill_per_sec: f64, now_ms: i64): RateLimiter {
        return RateLimiter {
            capacity: capacity,
            tokens: capacity,
            refill_per_sec: refill_per_sec,
            last_refill_ms: now_ms,
        };
    }

    pub fn refill(*_, now_ms: i64) {
        if (now_ms <= _.last_refill_ms) { return; }
        const elapsed_sec: f64 = @as(f64, @floatFromInt(now_ms - _.last_refill_ms)) / 1000.0;
        _.tokens = _.tokens + elapsed_sec * _.refill_per_sec;
        if (_.tokens > _.capacity) {
            _.tokens = _.capacity;
        }
        _.last_refill_ms = now_ms;
    }

    pub fn tryAcquire(*_, cost: f64, now_ms: i64): bool {
        _.refill(now_ms);
        if (_.tokens >= cost) {
            _.tokens = _.tokens - cost;
            return true;
        }
        return false;
    }

    pub fn availableTokens(): f64 {
        return _.tokens;
    }
}

// Circuit Breaker for upstream HTTP endpoints
pub enum CircuitState: u8 {
    Closed = 0,
    Open = 1,
    HalfOpen = 2,
}

pub struct CircuitBreaker {
    pub state: CircuitState;
    pub failure_count: u32;
    pub success_count: u32;
    pub failure_threshold: u32;
    pub recovery_timeout_ms: i64;
    pub opened_at_ms: i64;

    pub static fn init(failure_threshold: u32, recovery_timeout_ms: i64): CircuitBreaker {
        return CircuitBreaker {
            state: CircuitState.Closed,
            failure_count: 0,
            success_count: 0,
            failure_threshold: failure_threshold,
            recovery_timeout_ms: recovery_timeout_ms,
            opened_at_ms: 0,
        };
    }

    pub fn allowRequest(*_, now_ms: i64): bool {
        switch (_.state) {
            CircuitState.Closed => return true,
            CircuitState.HalfOpen => return true,
            CircuitState.Open => {
                if (now_ms - _.opened_at_ms >= _.recovery_timeout_ms) {
                    _.state = CircuitState.HalfOpen;
                    return true;
                }
                return false;
            },
        }
    }

    pub fn recordSuccess(*_) {
        _.failure_count = 0;
        _.success_count = _.success_count + 1;
        _.state = CircuitState.Closed;
    }

    pub fn recordFailure(*_, now_ms: i64) {
        _.failure_count = _.failure_count + 1;
        if (_.failure_count >= _.failure_threshold || _.state == CircuitState.HalfOpen) {
            _.state = CircuitState.Open;
            _.opened_at_ms = now_ms;
        }
    }

    pub fn getState(): CircuitState {
        return _.state;
    }
}

// W3C Trace Context `traceparent` parser & serializer (version-trace_id-parent_id-flags)
pub struct TraceParent {
    pub version: u8;
    pub trace_id: [32]u8;
    pub parent_id: [16]u8;
    pub trace_flags: u8;

    pub static fn init(trace_id_hex: []const u8, parent_id_hex: []const u8, sampled: bool): !TraceParent {
        if (trace_id_hex.len != 32 || parent_id_hex.len != 16) {
            return SoupErr.InvalidHeader;
        }
        let tp = TraceParent {
            version: 0,
            trace_id: std.mem.zeroes([32]u8),
            parent_id: std.mem.zeroes([16]u8),
            trace_flags: if (sampled) 0x01 else 0x00,
        };
        @memcpy(tp.trace_id[0..32], trace_id_hex);
        @memcpy(tp.parent_id[0..16], parent_id_hex);
        return tp;
    }

    pub static fn parse(header: []const u8): !TraceParent {
        const s = std.mem.trim(u8, header, " \t");
        // Format: "00-<32hex>-<16hex>-<2hex>" (length 55)
        if (s.len != 55 || s[2] != '-' || s[35] != '-' || s[52] != '-') {
            return SoupErr.InvalidHeader;
        }
        const ver = std.fmt.parseInt(u8, s[0..2], 16) catch return SoupErr.InvalidHeader;
        const fl = std.fmt.parseInt(u8, s[53..55], 16) catch return SoupErr.InvalidHeader;
        let tp = TraceParent {
            version: ver,
            trace_id: std.mem.zeroes([32]u8),
            parent_id: std.mem.zeroes([16]u8),
            trace_flags: fl,
        };
        @memcpy(tp.trace_id[0..32], s[3..35]);
        @memcpy(tp.parent_id[0..16], s[36..52]);
        return tp;
    }

    pub fn isSampled(): bool {
        return (_.trace_flags & 0x01) != 0;
    }

    pub fn format(buf: []u8): []const u8 {
        return std.fmt.bufPrint(
            buf,
            "{x:0>2}-{s}-{s}-{x:0>2}",
            .{ _.version, _.trace_id[0..32], _.parent_id[0..16], _.trace_flags },
        ) catch "";
    }
}

// RFC 9309 Robots.txt Parser & Path Matcher
pub const MAX_ROBOTS_RULES: usize = 64;

pub struct RobotsRule {
    pub allow: bool;
    pub path_prefix: []const u8;
}

pub struct RobotsTxt {
    pub rules: [MAX_ROBOTS_RULES]RobotsRule;
    pub rule_count: usize;
    pub crawl_delay_secs: (u32)?;
    pub sitemap: []const u8;

    pub static fn parse(content: []const u8, user_agent: []const u8): RobotsTxt {
        let rt = RobotsTxt {
            rules: undefined,
            rule_count: 0,
            crawl_delay_secs: null,
            sitemap: "",
        };
        let init_i: usize = 0;
        while (init_i < MAX_ROBOTS_RULES) {
            rt.rules[init_i] = RobotsRule { allow: true, path_prefix: "" };
            init_i = init_i + 1;
        }

        let section_matches = false;
        let pos: usize = 0;
        while (pos <= content.len) {
            const nl = std.mem.indexOfScalarPos(u8, content, pos, '\n') orelse content.len;
            let line = std.mem.trimEnd(u8, content[pos..nl], "\r");
            if (hash := std.mem.indexOfScalar(u8, line, '#')) {
                line = line[0..hash];
            }
            line = std.mem.trim(u8, line, " \t");
            if (line.len > 0) {
                if (colon := std.mem.indexOfScalar(u8, line, ':')) {
                    const key = std.mem.trim(u8, line[0..colon], " \t");
                    const val = std.mem.trim(u8, line[(colon + 1)..], " \t");
                    if (std.ascii.eqlIgnoreCase(key, "User-agent")) {
                        section_matches = std.mem.eql(u8, val, "*")
                            || std.ascii.eqlIgnoreCase(val, user_agent);
                    } else if (std.ascii.eqlIgnoreCase(key, "Sitemap")) {
                        rt.sitemap = val;
                    } else if (section_matches) {
                        if (std.ascii.eqlIgnoreCase(key, "Disallow") && val.len > 0 && rt.rule_count < MAX_ROBOTS_RULES) {
                            rt.rules[rt.rule_count] = RobotsRule { allow: false, path_prefix: val };
                            rt.rule_count = rt.rule_count + 1;
                        } else if (std.ascii.eqlIgnoreCase(key, "Allow") && val.len > 0 && rt.rule_count < MAX_ROBOTS_RULES) {
                            rt.rules[rt.rule_count] = RobotsRule { allow: true, path_prefix: val };
                            rt.rule_count = rt.rule_count + 1;
                        } else if (std.ascii.eqlIgnoreCase(key, "Crawl-delay")) {
                            rt.crawl_delay_secs = std.fmt.parseInt(u32, val, 10) catch null;
                        }
                    }
                }
            }
            if (nl >= content.len) { break; }
            pos = nl + 1;
        }
        return rt;
    }

    pub fn isAllowed(path: []const u8): bool {
        let best_len: usize = 0;
        let allowed = true;
        let i: usize = 0;
        while (i < _.rule_count) {
            const r = _.rules[i];
            if (std.mem.startsWith(u8, path, r.path_prefix)) {
                if (r.path_prefix.len > best_len || (r.path_prefix.len == best_len && r.allow)) {
                    best_len = r.path_prefix.len;
                    allowed = r.allow;
                }
            }
            i = i + 1;
        }
        return allowed;
    }
}

// Query String Builder & Parser Helper
pub struct QueryParam {
    pub key: []const u8;
    pub value: []const u8;
}

pub const MAX_QUERY_PARAMS: usize = 32;

pub struct QueryString {
    pub params: [MAX_QUERY_PARAMS]QueryParam;
    pub len: usize;

    pub static fn parse(query: []const u8): QueryString {
        let qs = QueryString { params: undefined, len: 0 };
        let i: usize = 0;
        while (i < MAX_QUERY_PARAMS) {
            qs.params[i] = QueryParam { key: "", value: "" };
            i = i + 1;
        }
        if (query.len == 0) { return qs; }
        let pos: usize = 0;
        while (pos <= query.len && qs.len < MAX_QUERY_PARAMS) {
            const amp = std.mem.indexOfScalarPos(u8, query, pos, '&') orelse query.len;
            const part = query[pos..amp];
            if (part.len > 0) {
                if (eq := std.mem.indexOfScalar(u8, part, '=')) {
                    qs.params[qs.len] = QueryParam { key: part[0..eq], value: part[(eq + 1)..] };
                } else {
                    qs.params[qs.len] = QueryParam { key: part, value: "" };
                }
                qs.len = qs.len + 1;
            }
            if (amp >= query.len) { break; }
            pos = amp + 1;
        }
        return qs;
    }

    pub fn get(key: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.len) {
            if (std.mem.eql(u8, _.params[i].key, key)) {
                return _.params[i].value;
            }
            i = i + 1;
        }
        return null;
    }

    pub fn has(key: []const u8): bool {
        return _.get(key) != null;
    }

    pub fn count(): usize {
        return _.len;
    }

    pub fn format(buf: []u8): []const u8 {
        let w: usize = 0;
        let i: usize = 0;
        while (i < _.len) {
            if (i > 0) { w = appendSlice(buf, w, "&"); }
            w = appendSlice(buf, w, _.params[i].key);
            if (_.params[i].value.len > 0) {
                w = appendSlice(buf, w, "=");
                w = appendSlice(buf, w, _.params[i].value);
            }
            i = i + 1;
        }
        return buf[0..w];
    }
}

// Basic User-Agent product/version extractor
pub struct UserAgentProduct {
    pub product: []const u8;
    pub version: []const u8;
}

pub fn parseUserAgentFirstProduct(ua: []const u8): UserAgentProduct {
    const trimmed = std.mem.trim(u8, ua, " \t");
    const sp = std.mem.indexOfScalar(u8, trimmed, ' ') orelse trimmed.len;
    const token = trimmed[0..sp];
    if (slash := std.mem.indexOfScalar(u8, token, '/')) {
        return UserAgentProduct { product: token[0..slash], version: token[(slash + 1)..] };
    }
    return UserAgentProduct { product: token, version: "" };
}

// Request/Response Size & Rate Metrics Aggregator
pub struct HttpTrafficStats {
    pub total_requests: u64;
    pub success_2xx: u64;
    pub redirect_3xx: u64;
    pub client_err_4xx: u64;
    pub server_err_5xx: u64;
    pub bytes_sent: u64;
    pub bytes_received: u64;
    pub total_latency_us: u64;

    pub static fn init(): HttpTrafficStats {
        return HttpTrafficStats {
            total_requests: 0,
            success_2xx: 0,
            redirect_3xx: 0,
            client_err_4xx: 0,
            server_err_5xx: 0,
            bytes_sent: 0,
            bytes_received: 0,
            total_latency_us: 0,
        };
    }

    pub fn record(*_, status_code: u32, sent: u64, recv: u64, latency_us: u64) {
        _.total_requests = _.total_requests + 1;
        _.bytes_sent = _.bytes_sent + sent;
        _.bytes_received = _.bytes_received + recv;
        _.total_latency_us = _.total_latency_us + latency_us;
        if (status_code >= 200 && status_code < 300) { _.success_2xx = _.success_2xx + 1; }
        else if (status_code >= 300 && status_code < 400) { _.redirect_3xx = _.redirect_3xx + 1; }
        else if (status_code >= 400 && status_code < 500) { _.client_err_4xx = _.client_err_4xx + 1; }
        else if (status_code >= 500 && status_code < 600) { _.server_err_5xx = _.server_err_5xx + 1; }
    }

    pub fn avgLatencyUs(): u64 {
        if (_.total_requests == 0) { return 0; }
        return _.total_latency_us / _.total_requests;
    }

    pub fn errorRate(): f64 {
        if (_.total_requests == 0) { return 0.0; }
        const errs = _.client_err_4xx + _.server_err_5xx;
        return @as(f64, @floatFromInt(errs)) / @as(f64, @floatFromInt(_.total_requests));
    }
}
