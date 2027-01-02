// packages/google-gax/src/observability_ext.cp
// Extended OpenTelemetry & Google Cloud Observability: W3C tracestate, Baggage, X-Cloud-Trace-Context,
// exponential latency histograms, Cloud Logging JSON formatter, and rate-limited trace sampling.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

import { trim, eqIgnoreCase } from "cap:ascii";
import { ObsSeverity, obsSeverityName, TraceContext } from "./observability.cp";
import { Status, statusName } from "./status.cp";

/// W3C `tracestate` vendor key-value pair (`vendor1=val1,vendor2=val2`).
pub struct TraceStateEntry {
    pub key: string = "";
    pub value: string = "";
}

/// W3C `tracestate` header container (`observability/contextUtil.js`).
pub struct TraceState {
    pub entries: ManagedVec<TraceStateEntry>? = null;

    pub static fn init(): TraceState {
        return TraceState{ entries: null };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.entries != null) {
            const v = &_.entries.?;
            v.deinit();
            _.entries = null;
        }
    }

    pub static fn parse(alloc: std.mem.Allocator, raw: string): TraceState! {
        let ts = TraceState.init();
        errdefer ts.deinit(alloc);
        let it = std.mem.splitScalar(u8, raw, ',');
        while (partRaw := it.next()) {
            const part = trim(partRaw);
            if (part.len == 0) continue;
            const eq = std.mem.indexOfScalar(u8, part, '=') orelse continue;
            const k = trim(part[0..eq]);
            const v = trim(part[eq + 1 ..]);
            if (k.len > 0) {
                if (ts.entries == null) {
                    ts.entries = ManagedVec<TraceStateEntry>.init(alloc);
                }
                const ev = &ts.entries.?;
                try ev.push(TraceStateEntry{ key: k, value: v });
            }
        }
        return ts;
    }

    pub fn get(key: string): string? {
        if (_.entries != null) {
            const v = &_.entries.?;
            const slice = v.asSlice();
            let i: usize = 0;
            while (i < slice.len) {
                if (std.mem.eql(u8, slice[i].key, key)) return slice[i].value;
                i += 1;
            }
        }
        return null;
    }

    pub fn set(*_, alloc: std.mem.Allocator, key: string, value: string): void! {
        if (_.entries == null) {
            _.entries = ManagedVec<TraceStateEntry>.init(alloc);
        }
        const v = &_.entries.?;
        const slice = v.asMutSlice();
        let i: usize = 0;
        while (i < slice.len) {
            if (std.mem.eql(u8, slice[i].key, key)) {
                slice[i].value = value;
                return;
            }
            i += 1;
        }
        try v.push(TraceStateEntry{ key: key, value: value });
    }

    pub fn format(alloc: std.mem.Allocator): []u8! {
        let out = OwnedBytes.init(alloc);
        if (_.entries != null) {
            const v = &_.entries.?;
            const slice = v.asSlice();
            let i: usize = 0;
            while (i < slice.len) {
                if (i > 0) try out.appendByte(',');
                try out.appendSlice(slice[i].key);
                try out.appendByte('=');
                try out.appendSlice(slice[i].value);
                i += 1;
            }
        }
        return out.toOwnedSlice();
    }
}

/// Google Cloud legacy `X-Cloud-Trace-Context: TRACE_ID/SPAN_ID;o=TRACE_TRUE` header.
pub struct CloudTraceContext {
    pub traceId: string = "";
    pub spanIdDecimal: u64 = 0;
    pub sampled: bool = false;
    pub valid: bool = false;

    pub fn format(alloc: std.mem.Allocator): []u8! {
        const flag: u8 = if (_.sampled) 1 else 0;
        return std.fmt.allocPrint(alloc, "{s}/{d};o={d}", .{ _.traceId, _.spanIdDecimal, flag });
    }
}

/// Parse `X-Cloud-Trace-Context` header value (`<32hex>/<u64>[;o=0|1]`).
pub fn parseCloudTraceContext(raw: string): CloudTraceContext {
    const s = trim(raw);
    const slash = std.mem.indexOfScalar(u8, s, '/') orelse return CloudTraceContext{};
    const traceId = s[0..slash];
    if (traceId.len != 32) return CloudTraceContext{};
    const rest = s[slash + 1 ..];
    let spanPart = rest;
    let sampled = false;
    if (semi := std.mem.indexOfScalar(u8, rest, ';')) {
        spanPart = rest[0..semi];
        const opt = rest[semi + 1 ..];
        if (std.mem.eql(u8, opt, "o=1")) sampled = true;
    }
    const spanId = std.fmt.parseInt(u64, spanPart, 10) catch return CloudTraceContext{};
    return CloudTraceContext{
        traceId: traceId,
        spanIdDecimal: spanId,
        sampled: sampled,
        valid: true,
    };
}

/// Format Google Cloud Logging structured JSON entry (`LoggerHelper.js`).
pub fn formatCloudLogJson(
    alloc: std.mem.Allocator,
    severity: ObsSeverity,
    projectId: string,
    traceCtx: TraceContext,
    rpcService: string,
    rpcMethod: string,
    status: Status,
    durationMs: u64,
    message: string,
): []u8! {
    let out = OwnedBytes.init(alloc);
    const head = try std.fmt.allocPrint(
        alloc,
        "{{\"severity\":\"{s}\",\"message\":\"{s}\",\"rpc.service\":\"{s}\",\"rpc.method\":\"{s}\",\"rpc.grpc.status_code\":\"{s}\",\"duration_ms\":{d}",
        .{ obsSeverityName(severity), message, rpcService, rpcMethod, statusName(status), durationMs },
    );
    defer { unsafe { alloc.free(head); } }
    try out.appendSlice(head);

    if (traceCtx.valid && projectId.len > 0) {
        const traceField = try std.fmt.allocPrint(
            alloc,
            ",\"logging.googleapis.com/trace\":\"projects/{s}/traces/{s}\",\"logging.googleapis.com/spanId\":\"{s}\"",
            .{ projectId, traceCtx.traceId, traceCtx.spanId },
        );
        defer { unsafe { alloc.free(traceField); } }
        try out.appendSlice(traceField);
    }
    try out.appendByte('}');
    return out.toOwnedSlice();
}

/// Fixed-bucket RPC latency histogram (`gcp.client.rpc.duration` in milliseconds).
/// Buckets: <=1, <=5, <=10, <=25, <=50, <=100, <=250, <=500, <=1000, <=2500, <=5000, <=10000, >10000 ms.
pub const LATENCY_BUCKET_BOUNDS: [12]u64 = [1, 5, 10, 25, 50, 100, 250, 500, 1000, 2500, 5000, 10000];

pub struct RpcLatencyHistogram {
    pub buckets: [13]u64;
    pub count: u64;
    pub sumMs: u64;
    pub minMs: u64;
    pub maxMs: u64;

    pub static fn init(): RpcLatencyHistogram {
        return RpcLatencyHistogram{
            buckets: [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
            count: 0,
            sumMs: 0,
            minMs: 0,
            maxMs: 0,
        };
    }

    pub fn observe(*_, latencyMs: u64) {
        if (_.count == 0 || latencyMs < _.minMs) _.minMs = latencyMs;
        if (latencyMs > _.maxMs) _.maxMs = latencyMs;
        _.count += 1;
        _.sumMs += latencyMs;

        let idx: usize = 0;
        while (idx < 12) {
            if (latencyMs <= LATENCY_BUCKET_BOUNDS[idx]) {
                _.buckets[idx] += 1;
                return;
            }
            idx += 1;
        }
        _.buckets[12] += 1;
    }

    pub fn meanMs(): f64 {
        if (_.count == 0) return 0.0;
        return f64(_.sumMs) / f64(_.count);
    }

    /// Estimate percentile upper bound (`p` in `[0.0, 1.0]`, e.g. 0.95).
    pub fn percentileBoundMs(p: f64): u64 {
        if (_.count == 0) return 0;
        const target = u64(@ceil(f64(_.count) * p));
        let cum: u64 = 0;
        let i: usize = 0;
        while (i < 12) {
            cum += _.buckets[i];
            if (cum >= target) return LATENCY_BUCKET_BOUNDS[i];
            i += 1;
        }
        return _.maxMs;
    }
}

/// Token-bucket rate-limited trace sampler (`RateLimitedSampler`).
pub struct TraceSampler {
    pub maxPerSecond: u32;
    pub windowStartMs: u64;
    pub emittedInWindow: u32;
    pub totalSampled: u64;
    pub totalDropped: u64;

    pub static fn init(maxPerSecond: u32): TraceSampler {
        return TraceSampler{
            maxPerSecond: if (maxPerSecond > 0) maxPerSecond else 10,
            windowStartMs: 0,
            emittedInWindow: 0,
            totalSampled: 0,
            totalDropped: 0,
        };
    }

    pub fn shouldSample(*_, nowMs: u64): bool {
        if (nowMs >= _.windowStartMs + 1000) {
            _.windowStartMs = nowMs;
            _.emittedInWindow = 0;
        }
        if (_.emittedInWindow < _.maxPerSecond) {
            _.emittedInWindow += 1;
            _.totalSampled += 1;
            return true;
        }
        _.totalDropped += 1;
        return false;
    }
}
