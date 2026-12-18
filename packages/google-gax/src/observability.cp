// packages/google-gax/src/observability.cp
// Pure-CP port of `google-gax@6.18.0` `observability/`:
// LoggerHelper, TracerHelper, contextUtil (W3C traceparent), errorUtil, and sensitive-header redaction.

const std = @import("std");
import { eqIgnoreCase, trim } from "cap:ascii";
import { Status } from "./status.cp";

/// Structured log severity levels (`LoggerHelper.js`).
pub enum ObsSeverity {
    Debug = 0,
    Info = 1,
    Warn = 2,
    Error = 3,
}

pub fn obsSeverityName(s: ObsSeverity): string {
    return switch (s) {
        ObsSeverity.Debug => "DEBUG",
        ObsSeverity.Info => "INFO",
        ObsSeverity.Warn => "WARNING",
        ObsSeverity.Error => "ERROR",
    };
}

/// W3C Trace Context (`traceparent: 00-<32hex traceId>-<16hex spanId>-<2hex flags>`).
pub struct TraceContext {
    pub version: u8 = 0;
    pub traceId: string = "";
    pub spanId: string = "";
    pub traceFlags: u8 = 1;
    pub valid: bool = false;

    pub fn isSampled(): bool {
        return (_.traceFlags & 0x01) != 0;
    }

    /// Format as W3C `traceparent` HTTP header value.
    pub fn formatTraceparent(alloc: std.mem.Allocator): []u8! {
        return std.fmt.allocPrint(alloc, "{x:0>2}-{s}-{s}-{x:0>2}", .{ _.version, _.traceId, _.spanId, _.traceFlags });
    }
}

/// Parse a W3C `traceparent` header string (`observability/contextUtil.js`).
pub fn parseTraceparent(header: string): TraceContext {
    const s = trim(header);
    // Expected length: 2 + 1 + 32 + 1 + 16 + 1 + 2 = 55
    if (s.len != 55 || s[2] != '-' || s[35] != '-' || s[52] != '-') {
        return TraceContext{};
    }
    const ver = std.fmt.parseInt(u8, s[0..2], 16) catch return TraceContext{};
    const flags = std.fmt.parseInt(u8, s[53..55], 16) catch return TraceContext{};
    const tid = s[3..35];
    const sid = s[36..52];
    if (!isHexStr(tid) || !isHexStr(sid)) return TraceContext{};
    return TraceContext{
        version: ver,
        traceId: tid,
        spanId: sid,
        traceFlags: flags,
        valid: true,
    };
}

fn isHexStr(s: string): bool {
    let i: usize = 0;
    while (i < s.len) {
        const ch = s[i];
        const ok = (ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f') || (ch >= 'A' && ch <= 'F');
        if (!ok) return false;
        i += 1;
    }
    return s.len > 0;
}

/// OpenTelemetry semantic convention attribute key-value pair (`TracerHelper.js`).
pub struct SpanAttr {
    pub key: string = "";
    pub value: string = "";
}

/// Recorded OpenTelemetry RPC span (`TracerHelper.js`).
pub struct SpanRecord {
    pub name: string = "";
    pub rpcSystem: string = "grpc";
    pub rpcService: string = "";
    pub rpcMethod: string = "";
    pub serverAddress: string = "";
    pub serverPort: u16 = 443;
    pub statusCode: Status = Status.OK;
    pub startTimeMs: u64 = 0;
    pub endTimeMs: u64 = 0;
    pub ended: bool = false;
    pub errorMessage: string = "";
    pub attemptNumber: u32 = 1;
    pub attrs: std.ArrayListUnmanaged(SpanAttr) = .empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.attrs.deinit(alloc);
    }

    pub fn durationMs(): u64 {
        if (_.endTimeMs >= _.startTimeMs) return _.endTimeMs - _.startTimeMs;
        return 0;
    }
}

/// RPC & Attempt OpenTelemetry tracer (`TracerHelper` in `observability/TracerHelper.js`).
pub struct TracerHelper {
    pub enabled: bool;
    pub spans: std.ArrayListUnmanaged(SpanRecord);

    pub static fn init(enabled: bool): TracerHelper {
        return TracerHelper{
            enabled: enabled,
            spans: .empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.spans.items.len) {
            _.spans.items[i].deinit(alloc);
            i += 1;
        }
        _.spans.deinit(alloc);
    }

    pub fn startRpcSpan(
        *_,
        alloc: std.mem.Allocator,
        service: string,
        method: string,
        host: string,
        port: u16,
        nowMs: u64,
    ): usize! {
        try _.spans.append(alloc, SpanRecord{
            name: method,
            rpcSystem: "grpc",
            rpcService: service,
            rpcMethod: method,
            serverAddress: host,
            serverPort: port,
            startTimeMs: nowMs,
        });
        return _.spans.items.len - 1;
    }

    pub fn addSpanAttr(*_, alloc: std.mem.Allocator, spanIdx: usize, key: string, value: string): void! {
        if (spanIdx >= _.spans.items.len) return;
        try _.spans.items[spanIdx].attrs.append(alloc, SpanAttr{ key: key, value: value });
    }

    pub fn endSpan(*_, spanIdx: usize, status: Status, errMsg: string, nowMs: u64) {
        if (spanIdx >= _.spans.items.len) return;
        _.spans.items[spanIdx].statusCode = status;
        _.spans.items[spanIdx].errorMessage = errMsg;
        _.spans.items[spanIdx].endTimeMs = nowMs;
        _.spans.items[spanIdx].ended = true;
    }
}

/// Structured observability log record (`LoggerHelper.js`).
pub struct ObsLogRecord {
    pub severity: ObsSeverity = ObsSeverity.Info;
    pub subsystem: string = "gax";
    pub event: string = "";
    pub rpcService: string = "";
    pub rpcMethod: string = "";
    pub status: Status = Status.OK;
    pub traceId: string = "";
    pub message: string = "";
}

/// Structured GAX observability logger (`LoggerHelper`).
pub struct GaxLogger {
    pub minSeverity: ObsSeverity;
    pub enabled: bool;
    pub records: std.ArrayListUnmanaged(ObsLogRecord);

    pub static fn init(enabled: bool, minSeverity: ObsSeverity): GaxLogger {
        return GaxLogger{
            minSeverity: minSeverity,
            enabled: enabled,
            records: .empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.records.deinit(alloc);
    }

    pub fn log(*_, alloc: std.mem.Allocator, rec: ObsLogRecord): void! {
        if (!_.enabled) return;
        if (@intFromEnum(rec.severity) < @intFromEnum(_.minSeverity)) return;
        try _.records.append(alloc, rec);
    }
}

/// Check whether an HTTP/gRPC metadata header key contains sensitive credentials and must be redacted.
pub fn isSensitiveHeader(key: string): bool {
    if (eqIgnoreCase(key, "authorization")) return true;
    if (eqIgnoreCase(key, "proxy-authorization")) return true;
    if (eqIgnoreCase(key, "x-goog-api-key")) return true;
    if (eqIgnoreCase(key, "cookie")) return true;
    if (eqIgnoreCase(key, "set-cookie")) return true;
    if (eqIgnoreCase(key, "x-api-key")) return true;
    return false;
}

/// Return `"[REDACTED]"` if `key` is sensitive, otherwise return `value`.
pub fn redactHeaderValue(key: string, value: string): string {
    if (isSensitiveHeader(key)) return "[REDACTED]";
    return value;
}

/// Map gRPC `Status` to OpenTelemetry `error.type` string (`observability/errorUtil.js`).
pub fn otelErrorType(code: Status): string {
    return switch (code) {
        Status.OK => "",
        Status.CANCELLED => "CANCELLED",
        Status.DEADLINE_EXCEEDED => "DEADLINE_EXCEEDED",
        Status.NOT_FOUND => "NOT_FOUND",
        Status.PERMISSION_DENIED => "PERMISSION_DENIED",
        Status.RESOURCE_EXHAUSTED => "RESOURCE_EXHAUSTED",
        Status.UNAVAILABLE => "UNAVAILABLE",
        Status.UNAUTHENTICATED => "UNAUTHENTICATED",
        Status.INVALID_ARGUMENT => "INVALID_ARGUMENT",
        else => "INTERNAL",
    };
}
