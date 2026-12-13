// OpenTelemetry Trace API: SpanKind, Status, Event, Link, Span, SpanBuilder, Tracer, TracerProvider.
// Port of crates.io/opentelemetry_api/src/trace/{mod,span,tracer,tracer_provider,noop,context}.rs.

import { KeyValue, InstrumentationScope, AttributeSet } from "./common.cp";
import { TraceId, SpanId, TraceFlags, TraceState, SpanContext } from "./trace_ids.cp";
import { Context } from "./context.cp";

/// Role of a span within a distributed trace.
pub enum SpanKind {
    Internal,
    Server,
    Client,
    Producer,
    Consumer,

    pub fn name(): string {
        match (_) {
            .Internal => return "Internal",
            .Server => return "Server",
            .Client => return "Client",
            .Producer => return "Producer",
            .Consumer => return "Consumer",
        }
    }

    pub fn eq(other: SpanKind): bool {
        return @intFromEnum(_) == @intFromEnum(other);
    }
}

/// Canonical status code of a finished span.
pub enum StatusCode {
    Unset,
    Ok,
    Error,

    pub fn name(): string {
        match (_) {
            .Unset => return "Unset",
            .Ok => return "Ok",
            .Error => return "Error",
        }
    }

    pub fn eq(other: StatusCode): bool {
        return @intFromEnum(_) == @intFromEnum(other);
    }
}

/// Span completion status with optional error description.
pub struct Status {
    pub code: StatusCode,
    pub description: string,

    pub static fn unset(): Status {
        return Status { code: StatusCode.Unset, description: "" };
    }

    pub static fn ok(): Status {
        return Status { code: StatusCode.Ok, description: "" };
    }

    pub static fn err(description: string): Status {
        return Status { code: StatusCode.Error, description: description };
    }

    pub fn isError(): bool {
        return _.code.eq(StatusCode.Error);
    }
}

/// A timed event recorded during a span's lifetime.
pub struct SpanEvent {
    pub name: string,
    pub timestamp_ns: u64,
    pub attributes: std.ArrayListUnmanaged(KeyValue),
    pub dropped_attributes_count: u32,

    pub static fn new(name: string, timestamp_ns: u64): SpanEvent {
        return SpanEvent {
            name: name,
            timestamp_ns: timestamp_ns,
            attributes: std.ArrayListUnmanaged(KeyValue).empty,
            dropped_attributes_count: 0,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.attributes.deinit(allocator);
    }
}

/// Causal link from one span to another `SpanContext`.
pub struct SpanLink {
    pub span_context: SpanContext,
    pub attributes: std.ArrayListUnmanaged(KeyValue),
    pub dropped_attributes_count: u32,

    pub static fn new(span_context: SpanContext): SpanLink {
        return SpanLink {
            span_context: span_context,
            attributes: std.ArrayListUnmanaged(KeyValue).empty,
            dropped_attributes_count: 0,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.attributes.deinit(allocator);
    }
}

/// Limits enforced on recorded spans (per OpenTelemetry spec defaults).
pub struct SpanLimits {
    pub max_attributes_per_span: usize,
    pub max_events_per_span: usize,
    pub max_links_per_span: usize,
    pub max_attributes_per_event: usize,
    pub max_attributes_per_link: usize,

    pub static fn default(): SpanLimits {
        return SpanLimits {
            max_attributes_per_span: 128,
            max_events_per_span: 128,
            max_links_per_span: 128,
            max_attributes_per_event: 128,
            max_attributes_per_link: 128,
        };
    }
}

/// Builder configuring a span prior to starting it.
pub struct SpanBuilder {
    pub name: string,
    pub kind: SpanKind,
    pub trace_id: TraceId?,
    pub span_id: SpanId?,
    pub start_time_ns: u64,
    pub attributes: std.ArrayListUnmanaged(KeyValue),
    pub links: std.ArrayListUnmanaged(SpanLink),

    pub static fn fromName(name: string): SpanBuilder {
        return SpanBuilder {
            name: name,
            kind: SpanKind.Internal,
            trace_id: null,
            span_id: null,
            start_time_ns: 0,
            attributes: std.ArrayListUnmanaged(KeyValue).empty,
            links: std.ArrayListUnmanaged(SpanLink).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.attributes.deinit(allocator);
        let i: usize = 0;
        while (i < _.links.items.len) : (i += 1) {
            _.links.items[i].deinit(allocator);
        }
        _.links.deinit(allocator);
    }

    pub fn withKind(*_, kind: SpanKind) {
        _.kind = kind;
    }

    pub fn withStartTime(*_, start_time_ns: u64) {
        _.start_time_ns = start_time_ns;
    }

    pub fn withAttribute(*_, allocator: std.mem.Allocator, kv: KeyValue): !void {
        try _.attributes.append(allocator, kv);
    }

    pub fn withLink(*_, allocator: std.mem.Allocator, link: SpanLink): !void {
        try _.links.append(allocator, link);
    }
}

/// Active or completed OpenTelemetry Span with recording state, events, links, and status.
pub struct Span {
    pub name: string,
    pub kind: SpanKind,
    pub span_context: SpanContext,
    pub parent_span_id: SpanId,
    pub start_time_ns: u64,
    pub end_time_ns: u64,
    pub status: Status,
    pub is_recording: bool,
    pub ended: bool,
    pub limits: SpanLimits,
    pub attributes: AttributeSet,
    pub dropped_attributes_count: u32,
    pub events: std.ArrayListUnmanaged(SpanEvent),
    pub dropped_events_count: u32,
    pub links: std.ArrayListUnmanaged(SpanLink),
    pub dropped_links_count: u32,

    pub static fn newRecording(
        name: string,
        kind: SpanKind,
        span_context: SpanContext,
        parent_span_id: SpanId,
        start_time_ns: u64,
        limits: SpanLimits,
    ): Span {
        return Span {
            name: name,
            kind: kind,
            span_context: span_context,
            parent_span_id: parent_span_id,
            start_time_ns: start_time_ns,
            end_time_ns: 0,
            status: Status.unset(),
            is_recording: true,
            ended: false,
            limits: limits,
            attributes: AttributeSet.empty(),
            dropped_attributes_count: 0,
            events: std.ArrayListUnmanaged(SpanEvent).empty,
            dropped_events_count: 0,
            links: std.ArrayListUnmanaged(SpanLink).empty,
            dropped_links_count: 0,
        };
    }

    pub static fn noop(): Span {
        return Span {
            name: "",
            kind: SpanKind.Internal,
            span_context: SpanContext.empty(),
            parent_span_id: SpanId.invalid(),
            start_time_ns: 0,
            end_time_ns: 0,
            status: Status.unset(),
            is_recording: false,
            ended: true,
            limits: SpanLimits.default(),
            attributes: AttributeSet.empty(),
            dropped_attributes_count: 0,
            events: std.ArrayListUnmanaged(SpanEvent).empty,
            dropped_events_count: 0,
            links: std.ArrayListUnmanaged(SpanLink).empty,
            dropped_links_count: 0,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.attributes.deinit(allocator);
        let i: usize = 0;
        while (i < _.events.items.len) : (i += 1) {
            _.events.items[i].deinit(allocator);
        }
        _.events.deinit(allocator);
        let j: usize = 0;
        while (j < _.links.items.len) : (j += 1) {
            _.links.items[j].deinit(allocator);
        }
        _.links.deinit(allocator);
    }

    pub fn setAttribute(*_, allocator: std.mem.Allocator, kv: KeyValue): !void {
        if (!_.is_recording || _.ended) { return; }
        if (_.attributes.len() >= _.limits.max_attributes_per_span && _.attributes.get(kv.key.name) == null) {
            _.dropped_attributes_count += 1;
            return;
        }
        try _.attributes.set(allocator, kv);
    }

    pub fn addEvent(*_, allocator: std.mem.Allocator, name: string, timestamp_ns: u64, attrs: []const KeyValue): !void {
        if (!_.is_recording || _.ended) { return; }
        if (_.events.items.len >= _.limits.max_events_per_span) {
            _.dropped_events_count += 1;
            return;
        }
        let ev = SpanEvent.new(name, timestamp_ns);
        errdefer ev.deinit(allocator);
        let i: usize = 0;
        while (i < attrs.len) : (i += 1) {
            if (ev.attributes.items.len < _.limits.max_attributes_per_event) {
                try ev.attributes.append(allocator, attrs[i]);
            } else {
                ev.dropped_attributes_count += 1;
            }
        }
        try _.events.append(allocator, ev);
    }

    pub fn recordError(*_, allocator: std.mem.Allocator, err_type: string, err_message: string, timestamp_ns: u64): !void {
        let attrs: [2]KeyValue = [
            KeyValue.str("exception.type", err_type),
            KeyValue.str("exception.message", err_message),
        ];
        try _.addEvent(allocator, "exception", timestamp_ns, &attrs);
    }

    pub fn updateName(*_, new_name: string) {
        if (!_.is_recording || _.ended) { return; }
        _.name = new_name;
    }

    pub fn setStatus(*_, status: Status) {
        if (!_.is_recording || _.ended) { return; }
        // Per OTel spec: Ok overrides Unset/Error; Unset is ignored; Error ignored if already Ok.
        if (status.code.eq(StatusCode.Unset)) { return; }
        if (_.status.code.eq(StatusCode.Ok)) { return; }
        _.status = status;
    }

    pub fn endWithTimestamp(*_, end_time_ns: u64) {
        if (_.ended) { return; }
        _.end_time_ns = end_time_ns;
        _.ended = true;
        _.is_recording = false;
    }

    pub fn end(*_) {
        _.endWithTimestamp(_.start_time_ns);
    }

    pub fn durationNs(): u64 {
        if (_.end_time_ns <= _.start_time_ns) { return 0; }
        return _.end_time_ns - _.start_time_ns;
    }
}

/// Tracer responsible for creating spans under an `InstrumentationScope`.
pub struct Tracer {
    pub scope: InstrumentationScope,
    pub limits: SpanLimits,
    pub is_noop: bool,
    pub next_trace_seq: u128,
    pub next_span_seq: u64,
    pub recorded_spans_count: usize,

    pub static fn new(scope: InstrumentationScope): Tracer {
        return Tracer {
            scope: scope,
            limits: SpanLimits.default(),
            is_noop: false,
            next_trace_seq: 1,
            next_span_seq: 1,
            recorded_spans_count: 0,
        };
    }

    pub static fn noop(): Tracer {
        return Tracer {
            scope: InstrumentationScope.new(""),
            limits: SpanLimits.default(),
            is_noop: true,
            next_trace_seq: 0,
            next_span_seq: 0,
            recorded_spans_count: 0,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.scope.deinit(allocator);
    }

    fn genTraceId(*_): TraceId {
        let id = TraceId.fromU128(_.next_trace_seq);
        _.next_trace_seq += 1;
        return id;
    }

    fn genSpanId(*_): SpanId {
        let id = SpanId.fromU64(_.next_span_seq);
        _.next_span_seq += 1;
        return id;
    }

    /// Start a new root or child span from `parent_ctx` and `builder`.
    pub fn startWithContext(
        *_,
        allocator: std.mem.Allocator,
        builder: SpanBuilder,
        parent_ctx: Context,
    ): !Span {
        if (_.is_noop) {
            return Span.noop();
        }
        let parent_sc = parent_ctx.activeSpanContext();
        let trace_id: TraceId = TraceId.invalid();
        if (parent_sc.isValid()) {
            trace_id = parent_sc.trace_id;
        } else if (tid := builder.trace_id) {
            trace_id = tid;
        } else {
            trace_id = _.genTraceId();
        }
        let parent_span_id: SpanId = if (parent_sc.isValid()) { parent_sc.span_id } else { SpanId.invalid() };
        let span_id: SpanId = SpanId.invalid();
        if (sid := builder.span_id) {
            span_id = sid;
        } else {
            span_id = _.genSpanId();
        }
        let flags: TraceFlags = if (parent_sc.isValid()) { parent_sc.trace_flags } else { TraceFlags.sampled() };
        let ts: TraceState = if (parent_sc.isValid()) { parent_sc.trace_state } else { TraceState.empty() };

        let sc = SpanContext.new(trace_id, span_id, flags, false, ts);
        let span = Span.newRecording(builder.name, builder.kind, sc, parent_span_id, builder.start_time_ns, _.limits);
        errdefer span.deinit(allocator);

        let i: usize = 0;
        while (i < builder.attributes.items.len) : (i += 1) {
            try span.setAttribute(allocator, builder.attributes.items[i]);
        }
        let j: usize = 0;
        while (j < builder.links.items.len) : (j += 1) {
            if (span.links.items.len < _.limits.max_links_per_span) {
                try span.links.append(allocator, SpanLink.new(builder.links.items[j].span_context));
            } else {
                span.dropped_links_count += 1;
            }
        }
        _.recorded_spans_count += 1;
        return span;
    }

    pub fn start(*_, allocator: std.mem.Allocator, name: string, start_time_ns: u64): !Span {
        let b = SpanBuilder.fromName(name);
        b.withStartTime(start_time_ns);
        let empty_ctx = Context.empty();
        return try _.startWithContext(allocator, b, empty_ctx);
    }
}

/// Factory for creating `Tracer` instances scoped to instrumentation libraries.
pub struct TracerProvider {
    pub is_noop: bool,
    pub limits: SpanLimits,
    pub created_tracers: usize,

    pub static fn new(): TracerProvider {
        return TracerProvider {
            is_noop: false,
            limits: SpanLimits.default(),
            created_tracers: 0,
        };
    }

    pub static fn noop(): TracerProvider {
        return TracerProvider {
            is_noop: true,
            limits: SpanLimits.default(),
            created_tracers: 0,
        };
    }

    pub fn tracer(*_, name: string): Tracer {
        if (_.is_noop) { return Tracer.noop(); }
        _.created_tracers += 1;
        let t = Tracer.new(InstrumentationScope.new(name));
        t.limits = _.limits;
        return t;
    }

    pub fn versionedTracer(*_, name: string, version: string, schema_url: string?): Tracer {
        if (_.is_noop) { return Tracer.noop(); }
        _.created_tracers += 1;
        let t = Tracer.new(InstrumentationScope.withVersion(name, version, schema_url));
        t.limits = _.limits;
        return t;
    }
}
