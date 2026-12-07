// gix-trace/src/level.cp — Tracing levels (`Level`, `EventLevel`), enabled/disabled `Span`, and `ScopeGuard`.
// Mirrors upstream `gix-trace/src/lib.rs`, `src/enabled.rs`, and `src/disabled.rs`.

import { Field, FieldSet, FieldValue } from "./field.cp";
import { CpuTime, SpanTimer, monotonicNowNs } from "./cpu.cp";

const std = @import("std");

/// Coarse vs Detail tracing granularity matching `gix_trace::Level`.
pub enum Level: u8 {
    /// Coarse-grained high-level spans (e.g. top-level commands, pack traversal, checkout).
    Coarse = 0,
    /// Fine-grained inner-loop / detail spans (e.g. per-object decode, per-entry stat).
    Detail = 1,

    /// Return `true` if this level is `Level.Coarse`.
    pub fn isCoarse(): bool {
        return _ == Level.Coarse;
    }

    /// Return `true` if this level is `Level.Detail`.
    pub fn isDetail(): bool {
        return _ == Level.Detail;
    }

    /// Return `true` if a span at this level is enabled under `max_level`.
    pub fn isEnabledUnder(max_level: Level): bool {
        return @intFromEnum(_) <= @intFromEnum(max_level);
    }

    /// Format level name as static string.
    pub fn toStr(): []const u8 {
        return switch (_) {
            .Coarse => "COARSE",
            .Detail => "DETAIL",
        };
    }

    /// Parse level from string (case-insensitive).
    pub static fn fromStr(s: []const u8): Level? {
        if (std.ascii.eqlIgnoreCase(s, "coarse")) return Level.Coarse;
        if (std.ascii.eqlIgnoreCase(s, "detail")) return Level.Detail;
        return null;
    }
}

/// Compile-time maximum enabled tracing level (`gix_trace::MAX_LEVEL`).
pub const MAX_LEVEL: Level = Level.Detail;

/// Event severity levels corresponding to `gix_trace::event` macros.
pub enum EventLevel: u8 {
    Error = 0,
    Warn = 1,
    Info = 2,
    Debug = 3,
    Trace = 4,

    /// Return static uppercase label.
    pub fn toStr(): []const u8 {
        return switch (_) {
            .Error => "ERROR",
            .Warn => "WARN",
            .Info => "INFO",
            .Debug => "DEBUG",
            .Trace => "TRACE",
        };
    }

    /// Return short 1-character badge.
    pub fn shortChar(): u8 {
        return switch (_) {
            .Error => 'E',
            .Warn => 'W',
            .Info => 'I',
            .Debug => 'D',
            .Trace => 'T',
        };
    }

    /// Return `true` if this event severity is at least as urgent as `max_sev`.
    pub fn isEnabledUnder(max_sev: EventLevel): bool {
        return @intFromEnum(_) <= @intFromEnum(max_sev);
    }

    /// Parse event level from string (case-insensitive).
    pub static fn fromStr(s: []const u8): EventLevel? {
        if (std.ascii.eqlIgnoreCase(s, "error")) return EventLevel.Error;
        if (std.ascii.eqlIgnoreCase(s, "warn")) return EventLevel.Warn;
        if (std.ascii.eqlIgnoreCase(s, "info")) return EventLevel.Info;
        if (std.ascii.eqlIgnoreCase(s, "debug")) return EventLevel.Debug;
        if (std.ascii.eqlIgnoreCase(s, "trace")) return EventLevel.Trace;
        return null;
    }
}

/// Zero-cost disabled span matching `gix_trace::disabled::Span`.
pub struct DisabledSpan {
    pub static fn coarse(name: []const u8): DisabledSpan {
        * = name;
        return DisabledSpan {};
    }

    pub static fn detail(name: []const u8): DisabledSpan {
        * = name;
        return DisabledSpan {};
    }

    pub fn record(key: []const u8, val: []const u8) {
        * = _;
        * = key;
        * = val;
    }

    pub fn recordU64(key: []const u8, val: u64) {
        * = _;
        * = key;
        * = val;
    }

    pub fn isEnabled(): bool {
        * = _;
        return false;
    }

    pub fn close() {
        * = _;
    }
}

/// Active tracing span matching `gix_trace::enabled::Span`.
/// Tracks name, target, granularity `Level`, attached key-value fields, and wall/CPU timing.
pub struct Span {
    id: u64 = 0,
    parent_id: u64 = 0,
    level: Level = Level.Coarse,
    name: []const u8 = "",
    target: []const u8 = "gix",
    enabled: bool = true,
    entered: bool = false,
    closed: bool = false,
    timer: SpanTimer = SpanTimer.zeroed(),
    fields: FieldSet = FieldSet.init(),

    /// Create a new coarse-level span.
    pub static fn coarse(span_name: []const u8): Span {
        return Span.initWithTarget(Level.Coarse, "gix", span_name);
    }

    /// Create a new detail-level span.
    pub static fn detail(span_name: []const u8): Span {
        return Span.initWithTarget(Level.Detail, "gix", span_name);
    }

    /// Create a span with explicit `Level`, `target`, and `name`.
    pub static fn initWithTarget(lvl: Level, tgt: []const u8, span_name: []const u8): Span {
        const is_on = lvl.isEnabledUnder(MAX_LEVEL);
        let s = Span {
            id: 0,
            parent_id: 0,
            level: lvl,
            name: span_name,
            target: tgt,
            enabled: is_on,
            entered: false,
            closed: false,
            timer: if (is_on) SpanTimer.start() else SpanTimer.zeroed(),
            fields: FieldSet.init(),
        };
        return s;
    }

    /// Create a disabled (no-op) span.
    pub static fn disabled(): Span {
        return Span {
            id: 0,
            parent_id: 0,
            level: Level.Coarse,
            name: "",
            target: "",
            enabled: false,
            entered: false,
            closed: true,
            timer: SpanTimer.zeroed(),
            fields: FieldSet.init(),
        };
    }

    /// Return whether this span is active/enabled.
    pub fn isEnabled(): bool {
        return _.enabled && !_.closed;
    }

    /// Return whether this span has been closed.
    pub fn isClosed(): bool {
        return _.closed;
    }

    /// Record a string field onto this span.
    pub fn record(*_, key: []const u8, val: []const u8) {
        if (!_.enabled || _.closed) return;
        * = _.fields.set(Field.fromStr(key, val));
    }

    /// Record a signed integer field onto this span.
    pub fn recordI64(*_, key: []const u8, val: i64) {
        if (!_.enabled || _.closed) return;
        * = _.fields.set(Field.fromI64(key, val));
    }

    /// Record an unsigned integer field onto this span.
    pub fn recordU64(*_, key: []const u8, val: u64) {
        if (!_.enabled || _.closed) return;
        * = _.fields.set(Field.fromU64(key, val));
    }

    /// Record a boolean field onto this span.
    pub fn recordBool(*_, key: []const u8, val: bool) {
        if (!_.enabled || _.closed) return;
        * = _.fields.set(Field.fromBool(key, val));
    }

    /// Record a generic `FieldValue` onto this span.
    pub fn recordValue(*_, key: []const u8, val: FieldValue) {
        if (!_.enabled || _.closed) return;
        * = _.fields.set(Field { key: key, value: val });
    }

    /// Mark span as entered (starts timing if not yet started).
    pub fn enter(*_) {
        if (!_.enabled || _.closed) return;
        if (!_.entered) {
            _.entered = true;
            if (!_.timer.started) {
                _.timer = SpanTimer.start();
            }
        }
    }

    /// Enter span and return a RAII `ScopeGuard` that stops the timer on `deinit()`.
    pub fn intoScope(*_): ScopeGuard {
        _.enter();
        return ScopeGuard { span: _ };
    }

    /// Finish timing and mark the span closed.
    pub fn close(*_) {
        if (_.closed) return;
        if (_.enabled) {
            _.timer.stop();
        }
        _.entered = false;
        _.closed = true;
    }

    /// Return elapsed wall-clock nanoseconds (live if open, final if closed).
    pub fn elapsedWallNs(): u64 {
        if (!_.enabled) return 0;
        return _.timer.elapsedWallNs();
    }

    /// Return elapsed CPU time for this span.
    pub fn elapsedCpu(): CpuTime {
        if (!_.enabled) return CpuTime.zero();
        return _.timer.elapsedCpu();
    }

    /// Return number of fields recorded on this span.
    pub fn fieldCount(): usize {
        return _.fields.len();
    }
}

/// Scoped guard returned by `Span.intoScope()`; closes the span on `deinit()`.
pub struct ScopeGuard {
    span: *Span,

    pub fn deinit(*_) {
        _.span.close();
    }
}

/// Structured trace event record emitted by event helpers.
pub struct EventRecord {
    level: EventLevel = EventLevel.Info,
    target: []const u8 = "gix",
    msg: []const u8 = "",
    timestamp_ns: u64 = 0,
    fields: FieldSet = FieldSet.init(),

    pub static fn init(lvl: EventLevel, tgt: []const u8, text: []const u8): EventRecord {
        return EventRecord {
            level: lvl,
            target: tgt,
            msg: text,
            timestamp_ns: monotonicNowNs(),
            fields: FieldSet.init(),
        };
    }

    pub fn withField(*_, f: Field): *EventRecord {
        * = _.fields.set(f);
        return _;
    }
}
