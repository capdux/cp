// OpenTelemetry Logs API: Severity, AnyValue, LogRecord, LogRecordBuilder, Logger, LoggerProvider.
// Port of crates.io/opentelemetry_api/src/logs/{mod,logger,noop,record}.rs.

import { InstrumentationScope } from "./common.cp";
import { TraceId, SpanId, TraceFlags } from "./trace_ids.cp";

/// OpenTelemetry log severity number (1..24 per OTel Logs Data Model).
pub enum Severity {
    Trace,
    Trace2,
    Trace3,
    Trace4,
    Debug,
    Debug2,
    Debug3,
    Debug4,
    Info,
    Info2,
    Info3,
    Info4,
    Warn,
    Warn2,
    Warn3,
    Warn4,
    Error,
    Error2,
    Error3,
    Error4,
    Fatal,
    Fatal2,
    Fatal3,
    Fatal4,

    pub fn number(): u8 {
        return @as(u8, @intFromEnum(_)) + 1;
    }

    pub fn asText(): string {
        match (_) {
            .Trace => return "TRACE",
            .Trace2 => return "TRACE2",
            .Trace3 => return "TRACE3",
            .Trace4 => return "TRACE4",
            .Debug => return "DEBUG",
            .Debug2 => return "DEBUG2",
            .Debug3 => return "DEBUG3",
            .Debug4 => return "DEBUG4",
            .Info => return "INFO",
            .Info2 => return "INFO2",
            .Info3 => return "INFO3",
            .Info4 => return "INFO4",
            .Warn => return "WARN",
            .Warn2 => return "WARN2",
            .Warn3 => return "WARN3",
            .Warn4 => return "WARN4",
            .Error => return "ERROR",
            .Error2 => return "ERROR2",
            .Error3 => return "ERROR3",
            .Error4 => return "ERROR4",
            .Fatal => return "FATAL",
            .Fatal2 => return "FATAL2",
            .Fatal3 => return "FATAL3",
            .Fatal4 => return "FATAL4",
        }
    }

    pub fn isAtLeast(min_sev: Severity): bool {
        return _.number() >= min_sev.number();
    }
}

pub fn severityName(s: Severity): string {
    return s.asText();
}

pub fn severityNumber(s: Severity): u8 {
    return s.number();
}

/// Discriminant for `AnyValue` used in OpenTelemetry log bodies and attributes.
pub enum AnyValueKind {
    Empty,
    Int,
    Double,
    String,
    Boolean,
    Bytes,
}

/// Structured value for OpenTelemetry log records.
pub struct AnyValue {
    pub kind: AnyValueKind,
    pub int_val: i64,
    pub double_val: f64,
    pub str_val: string,
    pub bool_val: bool,
    pub bytes_val: []const u8,

    pub static fn empty(): AnyValue {
        return AnyValue {
            kind: AnyValueKind.Empty,
            int_val: 0,
            double_val: 0.0,
            str_val: "",
            bool_val: false,
            bytes_val: &.{},
        };
    }

    pub static fn fromInt(v: i64): AnyValue {
        return AnyValue { kind: AnyValueKind.Int, int_val: v, double_val: 0.0, str_val: "", bool_val: false, bytes_val: &.{} };
    }

    pub static fn fromDouble(v: f64): AnyValue {
        return AnyValue { kind: AnyValueKind.Double, int_val: 0, double_val: v, str_val: "", bool_val: false, bytes_val: &.{} };
    }

    pub static fn fromString(v: string): AnyValue {
        return AnyValue { kind: AnyValueKind.String, int_val: 0, double_val: 0.0, str_val: v, bool_val: false, bytes_val: &.{} };
    }

    pub static fn fromBool(v: bool): AnyValue {
        return AnyValue { kind: AnyValueKind.Boolean, int_val: 0, double_val: 0.0, str_val: "", bool_val: v, bytes_val: &.{} };
    }

    pub static fn fromBytes(v: []const u8): AnyValue {
        return AnyValue { kind: AnyValueKind.Bytes, int_val: 0, double_val: 0.0, str_val: "", bool_val: false, bytes_val: v };
    }
}

/// Key-value attribute attached to a `LogRecord`.
pub struct LogAttribute {
    pub key: string,
    pub value: AnyValue,
}

/// Trace correlation context attached to a `LogRecord`.
pub struct LogTraceContext {
    pub trace_id: TraceId,
    pub span_id: SpanId,
    pub trace_flags: TraceFlags,
}

/// A single structured OpenTelemetry log record.
pub struct LogRecord {
    pub timestamp_ns: u64,
    pub observed_timestamp_ns: u64,
    pub severity_number: Severity?,
    pub severity_text: string?,
    pub body: AnyValue,
    pub trace_context: LogTraceContext?,
    pub attributes: std.ArrayListUnmanaged(LogAttribute),

    pub static fn empty(): LogRecord {
        return LogRecord {
            timestamp_ns: 0,
            observed_timestamp_ns: 0,
            severity_number: null,
            severity_text: null,
            body: AnyValue.empty(),
            trace_context: null,
            attributes: std.ArrayListUnmanaged(LogAttribute).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.attributes.deinit(allocator);
    }

    pub fn addAttribute(*_, allocator: std.mem.Allocator, key: string, val: AnyValue): !void {
        try _.attributes.append(allocator, LogAttribute { key: key, value: val });
    }
}

/// Logger emitting structured `LogRecord`s under an `InstrumentationScope`.
pub struct Logger {
    pub scope: InstrumentationScope,
    pub is_noop: bool,
    pub min_severity: Severity,
    pub emitted_records: std.ArrayListUnmanaged(LogRecord),

    pub static fn new(scope: InstrumentationScope): Logger {
        return Logger {
            scope: scope,
            is_noop: false,
            min_severity: Severity.Trace,
            emitted_records: std.ArrayListUnmanaged(LogRecord).empty,
        };
    }

    pub static fn noop(): Logger {
        return Logger {
            scope: InstrumentationScope.new(""),
            is_noop: true,
            min_severity: Severity.Fatal4,
            emitted_records: std.ArrayListUnmanaged(LogRecord).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.scope.deinit(allocator);
        let i: usize = 0;
        while (i < _.emitted_records.items.len) : (i += 1) {
            _.emitted_records.items[i].deinit(allocator);
        }
        _.emitted_records.deinit(allocator);
    }

    pub fn emit(*_, allocator: std.mem.Allocator, record: LogRecord): !bool {
        if (_.is_noop) {
            return false;
        }
        if (sev := record.severity_number) {
            if (!sev.isAtLeast(_.min_severity)) {
                return false;
            }
        }
        try _.emitted_records.append(allocator, record);
        return true;
    }

    pub fn recordCount(): usize {
        return _.emitted_records.items.len;
    }
}

/// Provider for creating `Logger` instances.
pub struct LoggerProvider {
    pub is_noop: bool,
    pub default_min_severity: Severity,

    pub static fn new(): LoggerProvider {
        return LoggerProvider { is_noop: false, default_min_severity: Severity.Trace };
    }

    pub static fn noop(): LoggerProvider {
        return LoggerProvider { is_noop: true, default_min_severity: Severity.Fatal4 };
    }

    pub fn logger(name: string): Logger {
        if (_.is_noop) { return Logger.noop(); }
        let l = Logger.new(InstrumentationScope.new(name));
        l.min_severity = _.default_min_severity;
        return l;
    }
}
