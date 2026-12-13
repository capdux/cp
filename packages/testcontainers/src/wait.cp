// Container and command readiness wait strategies (src/core/wait/*.rs).

const std = @import("std");
import { strEq } from "cap:ascii";
import { LogSource, LogStream } from "./logs.cp";
import { HealthStatus } from "./healthcheck.cp";
import { ContainerPort } from "./ports.cp";

/// Strategy that waits until a specific byte pattern appears `times` times on stdout/stderr.
pub struct LogWaitStrategy {
    source: LogSource = .StdOut,
    message: []u8 = [],
    times: usize = 1,

    pub static fn stdout(alloc: std.mem.Allocator, msg: []const u8): LogWaitStrategy! {
        return LogWaitStrategy{ source: .StdOut, message: alloc.dupe(u8, msg)?, times: 1 };
    }

    pub static fn stderr(alloc: std.mem.Allocator, msg: []const u8): LogWaitStrategy! {
        return LogWaitStrategy{ source: .StdErr, message: alloc.dupe(u8, msg)?, times: 1 };
    }

    pub static fn stdoutOrStderr(alloc: std.mem.Allocator, msg: []const u8): LogWaitStrategy! {
        return LogWaitStrategy{ source: .BothStd, message: alloc.dupe(u8, msg)?, times: 1 };
    }

    pub fn clone(alloc: std.mem.Allocator): LogWaitStrategy! {
        return LogWaitStrategy{
            source: _.source,
            message: alloc.dupe(u8, _.message)?,
            times: _.times,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.message.len > 0) { alloc.free(_.message); _.message = []; }
    }

    pub fn withTimes(*_, times: usize): *LogWaitStrategy {
        _.times = if (times == 0) 1 else times;
        return _;
    }

    pub fn isSatisfied(stream: LogStream): bool {
        return stream.countMatches(_.source, _.message) >= _.times;
    }
}

/// Strategy that waits until a container's Docker healthcheck reports `Healthy`.
pub struct HealthWaitStrategy {
    poll_interval_ms: u64 = 100,

    pub static fn init(): HealthWaitStrategy {
        return HealthWaitStrategy{};
    }

    pub fn withPollIntervalMs(*_, ms: u64): *HealthWaitStrategy {
        _.poll_interval_ms = if (ms == 0) 10 else ms;
        return _;
    }

    pub fn isSatisfied(status: HealthStatus): bool {
        return status == .Healthy;
    }
}

/// Strategy that waits until a container exits (optionally requiring a specific exit code).
pub struct ExitWaitStrategy {
    poll_interval_ms: u64 = 100,
    expected_code: i64? = null,

    pub static fn init(): ExitWaitStrategy {
        return ExitWaitStrategy{};
    }

    pub fn withPollIntervalMs(*_, ms: u64): *ExitWaitStrategy {
        _.poll_interval_ms = if (ms == 0) 10 else ms;
        return _;
    }

    pub fn withExitCode(*_, code: i64): *ExitWaitStrategy {
        _.expected_code = code;
        return _;
    }

    pub fn isSatisfied(exit_code: i64?): bool {
        const actual = exit_code orelse return false;
        if (exp := _.expected_code) {
            return actual == exp;
        }
        return true;
    }
}

/// HTTP header key/value matcher for `HttpWaitStrategy`.
pub struct HttpHeaderKV {
    name: []u8 = [],
    value: []u8 = [],

    pub static fn init(alloc: std.mem.Allocator, name: []const u8, value: []const u8): HttpHeaderKV! {
        const n = alloc.dupe(u8, name)?;
        errdefer alloc.free(n);
        return HttpHeaderKV{ name: n, value: alloc.dupe(u8, value)? };
    }

    pub fn clone(alloc: std.mem.Allocator): HttpHeaderKV! {
        return HttpHeaderKV.init(alloc, _.name, _.value);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) { alloc.free(_.name); _.name = []; }
        if (_.value.len > 0) { alloc.free(_.value); _.value = []; }
    }
}

/// Simulated or live HTTP response inspected by `HttpWaitStrategy`.
pub struct HttpProbeResponse {
    status_code: u16 = 200,
    body: []const u8 = "",
    headers: []const HttpHeaderKV = [],
}

/// Strategy that polls an HTTP endpoint on an exposed container port until status,
/// headers, and optional response body match (src/core/wait/http_strategy.rs).
pub struct HttpWaitStrategy {
    path: []u8 = [],
    port: ContainerPort? = null,
    method: []u8 = [],
    use_tls: bool = false,
    allow_insecure: bool = false,
    expected_status_code: u16? = 200,
    expected_status_min: u16? = null,
    expected_status_max: u16? = null,
    expected_body_contains: ([]u8)? = null,
    request_headers: std.ArrayList(HttpHeaderKV) = std.ArrayList(HttpHeaderKV).empty,
    expected_headers: std.ArrayList(HttpHeaderKV) = std.ArrayList(HttpHeaderKV).empty,
    poll_interval_ms: u64 = 100,

    pub static fn init(alloc: std.mem.Allocator, path: []const u8): HttpWaitStrategy! {
        const p = alloc.dupe(u8, path)?;
        errdefer alloc.free(p);
        return HttpWaitStrategy{
            path: p,
            method: alloc.dupe(u8, "GET")?,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.path.len > 0) { alloc.free(_.path); _.path = []; }
        if (_.method.len > 0) { alloc.free(_.method); _.method = []; }
        if (b := _.expected_body_contains) { alloc.free(b); _.expected_body_contains = null; }
        for (*h of _.request_headers.items) h.deinit(alloc);
        _.request_headers.deinit(alloc);
        for (*h of _.expected_headers.items) h.deinit(alloc);
        _.expected_headers.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): HttpWaitStrategy! {
        let out = HttpWaitStrategy{
            path: alloc.dupe(u8, _.path)?,
            port: _.port,
            method: alloc.dupe(u8, _.method)?,
            use_tls: _.use_tls,
            allow_insecure: _.allow_insecure,
            expected_status_code: _.expected_status_code,
            expected_status_min: _.expected_status_min,
            expected_status_max: _.expected_status_max,
            poll_interval_ms: _.poll_interval_ms,
        };
        errdefer out.deinit(alloc);
        if (b := _.expected_body_contains) out.expected_body_contains = alloc.dupe(u8, b)?;
        for (h of _.request_headers.items) out.request_headers.append(alloc, h.clone(alloc)?)?;
        for (h of _.expected_headers.items) out.expected_headers.append(alloc, h.clone(alloc)?)?;
        return out;
    }

    pub fn withPort(*_, port: ContainerPort): *HttpWaitStrategy { _.port = port; return _; }
    pub fn withTls(*_, enabled: bool): *HttpWaitStrategy { _.use_tls = enabled; return _; }
    pub fn withAllowInsecure(*_, allow: bool): *HttpWaitStrategy { _.allow_insecure = allow; return _; }
    pub fn withExpectedStatusCode(*_, code: u16): *HttpWaitStrategy { _.expected_status_code = code; return _; }
    pub fn withExpectedStatusRange(*_, min_code: u16, max_code: u16): *HttpWaitStrategy {
        _.expected_status_code = null;
        _.expected_status_min = min_code;
        _.expected_status_max = max_code;
        return _;
    }
    pub fn withPollIntervalMs(*_, ms: u64): *HttpWaitStrategy { _.poll_interval_ms = ms; return _; }

    pub fn setMethod(*_, alloc: std.mem.Allocator, method: []const u8): !void {
        if (_.method.len > 0) alloc.free(_.method);
        _.method = alloc.dupe(u8, method)?;
    }

    pub fn setExpectedBodyContains(*_, alloc: std.mem.Allocator, substr: []const u8): !void {
        if (old := _.expected_body_contains) alloc.free(old);
        _.expected_body_contains = alloc.dupe(u8, substr)?;
    }

    pub fn addRequestHeader(*_, alloc: std.mem.Allocator, name: []const u8, value: []const u8): !void {
        _.request_headers.append(alloc, HttpHeaderKV.init(alloc, name, value)?)?;
    }

    pub fn addExpectedHeader(*_, alloc: std.mem.Allocator, name: []const u8, value: []const u8): !void {
        _.expected_headers.append(alloc, HttpHeaderKV.init(alloc, name, value)?)?;
    }

    /// Evaluate whether `resp` satisfies status code, header, and body predicates.
    pub fn matchesResponse(resp: HttpProbeResponse): bool {
        if (code := _.expected_status_code) {
            if (resp.status_code != code) return false;
        } else {
            if (min_c := _.expected_status_min) {
                if (resp.status_code < min_c) return false;
            }
            if (max_c := _.expected_status_max) {
                if (resp.status_code > max_c) return false;
            }
        }
        if (sub := _.expected_body_contains) {
            if (std.mem.indexOf(u8, resp.body, sub) == null) return false;
        }
        for (exp_h of _.expected_headers.items) {
            let found = false;
            for (act_h of resp.headers) {
                if (strEq(act_h.name, exp_h.name) && strEq(act_h.value, exp_h.value)) {
                    found = true;
                    break;
                }
            }
            if (!found) return false;
        }
        return true;
    }

    pub fn buildUrl(alloc: std.mem.Allocator, host: []const u8, host_port: u16): ([]u8)! {
        const scheme = if (_.use_tls) "https" else "http";
        return std.fmt.allocPrint(alloc, "{s}://{s}:{d}{s}", .{ scheme, host, host_port, _.path });
    }
}

/// Tag for top-level `WaitFor` readiness condition (src/core/wait/mod.rs).
pub enum WaitForKind: u8 {
    Nothing,
    Log,
    DurationMs,
    Healthcheck,
    Http,
    Exit,
}

/// Unified container readiness condition.
pub struct WaitFor {
    kind: WaitForKind = .Nothing,
    log: LogWaitStrategy = LogWaitStrategy{},
    duration_ms: u64 = 0,
    health: HealthWaitStrategy = HealthWaitStrategy.init(),
    http: HttpWaitStrategy = HttpWaitStrategy{},
    exit_strat: ExitWaitStrategy = ExitWaitStrategy.init(),

    pub static fn nothing(): WaitFor { return WaitFor{ kind: .Nothing }; }
    pub static fn millis(ms: u64): WaitFor { return WaitFor{ kind: .DurationMs, duration_ms: ms }; }
    pub static fn seconds(secs: u64): WaitFor { return WaitFor{ kind: .DurationMs, duration_ms: secs * 1000 }; }
    pub static fn healthcheck(): WaitFor { return WaitFor{ kind: .Healthcheck, health: HealthWaitStrategy.init() }; }
    pub static fn exit(strat: ExitWaitStrategy): WaitFor { return WaitFor{ kind: .Exit, exit_strat: strat }; }

    pub static fn messageOnStdout(alloc: std.mem.Allocator, msg: []const u8): WaitFor! {
        return WaitFor{ kind: .Log, log: LogWaitStrategy.stdout(alloc, msg)? };
    }

    pub static fn messageOnStderr(alloc: std.mem.Allocator, msg: []const u8): WaitFor! {
        return WaitFor{ kind: .Log, log: LogWaitStrategy.stderr(alloc, msg)? };
    }

    pub static fn messageOnEitherStd(alloc: std.mem.Allocator, msg: []const u8): WaitFor! {
        return WaitFor{ kind: .Log, log: LogWaitStrategy.stdoutOrStderr(alloc, msg)? };
    }

    pub static fn httpStrategy(strat: HttpWaitStrategy): WaitFor {
        return WaitFor{ kind: .Http, http: strat };
    }

    pub fn clone(alloc: std.mem.Allocator): WaitFor! {
        return switch (_.kind) {
            .Nothing => WaitFor.nothing(),
            .DurationMs => WaitFor.millis(_.duration_ms),
            .Healthcheck => WaitFor{ kind: .Healthcheck, health: _.health },
            .Exit => WaitFor{ kind: .Exit, exit_strat: _.exit_strat },
            .Log => WaitFor{ kind: .Log, log: _.log.clone(alloc)? },
            .Http => WaitFor{ kind: .Http, http: _.http.clone(alloc)? },
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.kind) {
            .Log => _.log.deinit(alloc),
            .Http => _.http.deinit(alloc),
            else => {},
        }
    }
}

/// Command-level readiness condition used by `ExecCommand` (src/core/wait/cmd_wait.rs).
pub enum CmdWaitForKind: u8 {
    Nothing,
    StdOutMessage,
    StdErrMessage,
    Exit,
    ExitCode,
    DurationMs,
}

pub struct CmdWaitFor {
    kind: CmdWaitForKind = .Nothing,
    message: []u8 = [],
    exit_code: i64 = 0,
    duration_ms: u64 = 0,

    pub static fn nothing(): CmdWaitFor { return CmdWaitFor{ kind: .Nothing }; }
    pub static fn exit(): CmdWaitFor { return CmdWaitFor{ kind: .Exit }; }
    pub static fn exitCode(code: i64): CmdWaitFor { return CmdWaitFor{ kind: .ExitCode, exit_code: code }; }
    pub static fn durationMs(ms: u64): CmdWaitFor { return CmdWaitFor{ kind: .DurationMs, duration_ms: ms }; }

    pub static fn messageOnStdout(alloc: std.mem.Allocator, msg: []const u8): CmdWaitFor! {
        return CmdWaitFor{ kind: .StdOutMessage, message: alloc.dupe(u8, msg)? };
    }

    pub static fn messageOnStderr(alloc: std.mem.Allocator, msg: []const u8): CmdWaitFor! {
        return CmdWaitFor{ kind: .StdErrMessage, message: alloc.dupe(u8, msg)? };
    }

    pub fn clone(alloc: std.mem.Allocator): CmdWaitFor! {
        return CmdWaitFor{
            kind: _.kind,
            message: if (_.message.len > 0) alloc.dupe(u8, _.message)? else [],
            exit_code: _.exit_code,
            duration_ms: _.duration_ms,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.message.len > 0) { alloc.free(_.message); _.message = []; }
    }
}
