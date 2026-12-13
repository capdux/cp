// Healthcheck polling state machine with start-period grace window and consecutive retry tracking.

const std = @import("std");
import { HealthStatus, Healthcheck } from "./healthcheck.cp";

/// Outcome of a single healthcheck poll tick.
pub enum HealthPollVerdict: u8 {
    StillStarting,
    Healthy,
    Unhealthy,
    TimedOut,
}

/// Deterministic healthcheck poll state machine implementing Docker's
/// `StartPeriod`, `Interval`, `Retries`, and `Timeout` semantics.
pub struct HealthcheckPoller {
    start_period_ms: u64 = 0,
    interval_ms: u64 = 1000,
    max_retries: u32 = 3,
    timeout_ms: u64 = 60_000,
    elapsed_ms: u64 = 0,
    consecutive_failures: u32 = 0,
    total_probes: u32 = 0,
    status: HealthStatus = .Starting,

    pub static fn fromHealthcheck(hc: *const Healthcheck, startup_timeout_ms: u64): HealthcheckPoller {
        let sp_ms: u64 = 0;
        if (sp := hc.start_period_ns) { sp_ms = @intCast(@divFloor(sp, 1_000_000)); }
        let iv_ms: u64 = 1000;
        if (iv := hc.interval_ns) { iv_ms = @intCast(@divFloor(iv, 1_000_000)); }
        let ret: u32 = 3;
        if (r := hc.retries) { ret = @intCast(r); }
        return HealthcheckPoller{
            start_period_ms: sp_ms,
            interval_ms: if (iv_ms == 0) 100 else iv_ms,
            max_retries: if (ret == 0) 1 else ret,
            timeout_ms: if (startup_timeout_ms == 0) 60_000 else startup_timeout_ms,
            status: .Starting,
        };
    }

    /// Record the result of a probe execution at `elapsed_ms` since container start.
    /// Failures during `start_period_ms` do not increment `consecutive_failures`,
    /// matching Docker Engine's healthcheck specification.
    pub fn recordProbeResult(*_, probe_exit_code: i64, elapsed_ms: u64): HealthPollVerdict {
        _.elapsed_ms = elapsed_ms;
        _.total_probes += 1;

        if (probe_exit_code == 0) {
            _.consecutive_failures = 0;
            _.status = .Healthy;
            return .Healthy;
        }

        if (elapsed_ms >= _.timeout_ms) {
            _.status = .Unhealthy;
            return .TimedOut;
        }

        // Failures within StartPeriod are ignored toward max_retries
        if (elapsed_ms < _.start_period_ms) {
            _.status = .Starting;
            return .StillStarting;
        }

        _.consecutive_failures += 1;
        if (_.consecutive_failures >= _.max_retries) {
            _.status = .Unhealthy;
            return .Unhealthy;
        }
        _.status = .Starting;
        return .StillStarting;
    }

    pub fn isHealthy(): bool { return _.status == .Healthy; }
    pub fn isUnhealthy(): bool { return _.status == .Unhealthy; }
    pub fn probeCount(): u32 { return _.total_probes; }
    pub fn failureStreak(): u32 { return _.consecutive_failures; }

    /// Format a human-readable health poll summary for diagnostics.
    pub fn formatStatus(alloc: std.mem.Allocator): ([]u8)! {
        return std.fmt.allocPrint(
            alloc,
            "health={s} probes={d} streak={d}/{d} elapsed={d}ms",
            .{ _.status.asStr(), _.total_probes, _.consecutive_failures, _.max_retries, _.elapsed_ms },
        );
    }

    /// Reset the poller for a restarted container instance.
    pub fn reset(*_) {
        _.elapsed_ms = 0;
        _.consecutive_failures = 0;
        _.total_probes = 0;
        _.status = .Starting;
    }

    /// Compute the remaining startup budget in milliseconds before `TimedOut`.
    pub fn remainingTimeoutMs(): u64 {
        if (_.elapsed_ms >= _.timeout_ms) return 0;
        return _.timeout_ms - _.elapsed_ms;
    }

    /// Check whether the container is still inside its `StartPeriod` grace window.
    pub fn inStartPeriod(): bool {
        return _.elapsed_ms < _.start_period_ms;
    }

    /// Return the recommended next poll timestamp in milliseconds.
    pub fn nextPollAtMs(): u64 {
        return _.elapsed_ms + _.interval_ms;
    }
}

/// Evaluates whether a container's health status transitions from Starting -> Healthy
/// across a sequence of probe exit codes separated by `interval_ms`.
pub fn simulateHealthSequence(poller: *HealthcheckPoller, exit_codes: []const i64): HealthPollVerdict {
    let t: u64 = 0;
    let last: HealthPollVerdict = .StillStarting;
    for (code of exit_codes) {
        t += poller.interval_ms;
        last = poller.recordProbeResult(code, t);
        if (last == .Healthy || last == .Unhealthy || last == .TimedOut) {
            return last;
        }
    }
    return last;
}
