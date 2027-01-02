// Container healthcheck specification and runtime status (src/core/healthcheck.rs).

const std = @import("std");
import { strEq } from "cap:ascii";
import { OwnedBytes, ManagedVec } from "cap:col";

fn dupeBytes(alloc: std.mem.Allocator, s: []const u8): ([]u8)! {
    let b = OwnedBytes.fromSlice(alloc, s)?;
    return b.toOwnedSlice();
}

fn freeBytes(alloc: std.mem.Allocator, s: []u8) {
    if (s.len == 0) return;
    let b = OwnedBytes{ alloc: alloc, buf: s, len: s.len, items: s };
    b.deinit();
}

/// Runtime health status reported by Docker inspect.
pub enum HealthStatus: u8 {
    None,
    Starting,
    Healthy,
    Unhealthy,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .None => "none",
            .Starting => "starting",
            .Healthy => "healthy",
            .Unhealthy => "unhealthy",
        };
    }

    pub static fn parse(s: []const u8): HealthStatus {
        if (strEq(s, "starting")) return .Starting;
        if (strEq(s, "healthy")) return .Healthy;
        if (strEq(s, "unhealthy")) return .Unhealthy;
        return .None;
    }
}

/// Container healthcheck test configuration (mirrors `Healthcheck` in src/core/healthcheck.rs).
pub struct Healthcheck {
    test_cmd: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    interval_ns: i64? = null,
    timeout_ns: i64? = null,
    retries: i64? = null,
    start_period_ns: i64? = null,
    start_interval_ns: i64? = null,

    pub static fn empty(): Healthcheck {
        return Healthcheck{};
    }

    pub static fn none(alloc: std.mem.Allocator): Healthcheck! {
        let hc = Healthcheck.empty();
        errdefer hc.deinit(alloc);
        hc.test_cmd.alloc = alloc;
        hc.test_cmd.push(dupeBytes(alloc, "NONE")?)?;
        return hc;
    }

    pub static fn cmdShell(alloc: std.mem.Allocator, shell_cmd: []const u8): Healthcheck! {
        let hc = Healthcheck.empty();
        errdefer hc.deinit(alloc);
        hc.test_cmd.alloc = alloc;
        hc.test_cmd.push(dupeBytes(alloc, "CMD-SHELL")?)?;
        hc.test_cmd.push(dupeBytes(alloc, shell_cmd)?)?;
        return hc;
    }

    pub static fn cmd(alloc: std.mem.Allocator, args: []const []const u8): Healthcheck! {
        let hc = Healthcheck.empty();
        errdefer hc.deinit(alloc);
        hc.test_cmd.alloc = alloc;
        hc.test_cmd.push(dupeBytes(alloc, "CMD")?)?;
        for (arg of args) {
            hc.test_cmd.push(dupeBytes(alloc, arg)?)?;
        }
        return hc;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (part of _.test_cmd.items) freeBytes(alloc, part);
        _.test_cmd.deinit();
    }

    pub fn clone(alloc: std.mem.Allocator): Healthcheck! {
        let out = Healthcheck{
            interval_ns: _.interval_ns,
            timeout_ns: _.timeout_ns,
            retries: _.retries,
            start_period_ns: _.start_period_ns,
            start_interval_ns: _.start_interval_ns,
        };
        errdefer out.deinit(alloc);
        for (part of _.test_cmd.items) {
            if (out.test_cmd.buf.len == 0) out.test_cmd.alloc = alloc;
            out.test_cmd.push(dupeBytes(alloc, part)?)?;
        }
        return out;
    }

    pub fn withIntervalMs(*_, ms: u64): *Healthcheck {
        _.interval_ns = @intCast(ms * 1_000_000);
        return _;
    }

    pub fn withTimeoutMs(*_, ms: u64): *Healthcheck {
        _.timeout_ns = @intCast(ms * 1_000_000);
        return _;
    }

    pub fn withRetries(*_, retries: u32): *Healthcheck {
        _.retries = @intCast(retries);
        return _;
    }

    pub fn withStartPeriodMs(*_, ms: u64): *Healthcheck {
        _.start_period_ns = @intCast(ms * 1_000_000);
        return _;
    }

    pub fn withStartIntervalMs(*_, ms: u64): *Healthcheck {
        _.start_interval_ns = @intCast(ms * 1_000_000);
        return _;
    }

    pub fn isDisabled(): bool {
        return _.test_cmd.items.len == 1 && strEq(_.test_cmd.items[0], "NONE");
    }

    pub fn toDockerJson(alloc: std.mem.Allocator): ([]u8)! {
        let buf = OwnedBytes.init(alloc);
        errdefer buf.deinit();
        buf.appendSlice("{\"Test\":[")?;
        for (i of 0.._.test_cmd.items.len) {
            if (i > 0) buf.appendByte(',')?;
            buf.appendFmt("\"{s}\"", .{_.test_cmd.items[i]})?;
        }
        buf.appendByte(']')?;
        if (iv := _.interval_ns) {
            buf.appendFmt(",\"Interval\":{d}", .{iv})?;
        }
        if (to := _.timeout_ns) {
            buf.appendFmt(",\"Timeout\":{d}", .{to})?;
        }
        if (r := _.retries) {
            buf.appendFmt(",\"Retries\":{d}", .{r})?;
        }
        if (sp := _.start_period_ns) {
            buf.appendFmt(",\"StartPeriod\":{d}", .{sp})?;
        }
        buf.appendByte('}')?;
        return buf.toOwnedSlice();
    }
}
