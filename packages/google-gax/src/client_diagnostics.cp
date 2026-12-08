// packages/google-gax/src/client_diagnostics.cp
// Client readiness, endpoint health probe summary, and diagnostic report generator.

const std = @import("std");
import { Status, statusName } from "./status.cp";
import { TransportMode } from "./grpc_fallback.cp";
import { CircuitState } from "./fallback_stub_engine.cp";

/// Result of a single endpoint connectivity probe.
pub struct EndpointProbeResult {
    pub endpoint: string = "";
    pub port: u16 = 443;
    pub reachable: bool = false;
    pub latencyMs: u64 = 0;
    pub status: Status = Status.OK;
}

/// Aggregated client readiness & diagnostic snapshot.
pub struct ClientDiagnosticSnapshot {
    pub serviceName: string = "";
    pub endpoint: string = "";
    pub transport: TransportMode = TransportMode.Grpc;
    pub universeDomain: string = "googleapis.com";
    pub circuitState: CircuitState = CircuitState.Closed;
    pub readySubchannels: usize = 0;
    pub totalCalls: u64 = 0;
    pub totalFailures: u64 = 0;
    pub meanLatencyMs: f64 = 0.0;
    pub p95LatencyMs: u64 = 0;
    pub activeWarnings: usize = 0;

    pub fn isHealthy(): bool {
        return _.circuitState != CircuitState.Open;
    }

    pub fn errorRatePercent(): f64 {
        if (_.totalCalls == 0) return 0.0;
        return (f64(_.totalFailures) / f64(_.totalCalls)) * 100.0;
    }

    /// Format a compact multi-line diagnostic report for logging/debugging.
    pub fn formatReport(alloc: std.mem.Allocator): []u8! {
        const trName = switch (_.transport) {
            TransportMode.Grpc => "grpc",
            TransportMode.FallbackProto => "fallback-proto",
            TransportMode.FallbackRest => "fallback-rest",
        };
        const cbName = switch (_.circuitState) {
            CircuitState.Closed => "CLOSED",
            CircuitState.Open => "OPEN",
            CircuitState.HalfOpen => "HALF_OPEN",
        };
        return std.fmt.allocPrint(
            alloc,
            "service={s} endpoint={s} transport={s} universe={s} circuit={s} subchannels={d} calls={d} failures={d} p95_ms={d} warnings={d}",
            .{
                _.serviceName,
                _.endpoint,
                trName,
                _.universeDomain,
                cbName,
                _.readySubchannels,
                _.totalCalls,
                _.totalFailures,
                _.p95LatencyMs,
                _.activeWarnings,
            },
        );
    }
}

/// Evaluate a list of endpoint probes and return the lowest-latency reachable endpoint.
pub fn selectFastestEndpoint(probes: []const EndpointProbeResult): EndpointProbeResult? {
    let best: EndpointProbeResult? = null;
    let i: usize = 0;
    while (i < probes.len) {
        const p = probes[i];
        if (p.reachable && p.status == Status.OK) {
            if (cur := best) {
                if (p.latencyMs < cur.latencyMs) best = p;
            } else {
                best = p;
            }
        }
        i += 1;
    }
    return best;
}

/// Count probes that failed with a given gRPC status.
pub fn countProbesByStatus(probes: []const EndpointProbeResult, status: Status): usize {
    let cnt: usize = 0;
    let i: usize = 0;
    while (i < probes.len) {
        if (probes[i].status == status) cnt += 1;
        i += 1;
    }
    return cnt;
}

/// Format a human-readable probe status line.
pub fn formatProbeLine(alloc: std.mem.Allocator, p: EndpointProbeResult): []u8! {
    return std.fmt.allocPrint(
        alloc,
        "{s}:{d} reachable={} status={s} latency_ms={d}",
        .{ p.endpoint, p.port, p.reachable, statusName(p.status), p.latencyMs },
    );
}
