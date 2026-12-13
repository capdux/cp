// OpenTelemetry TraceContextExt & Context Propagation Helpers.
// Port of crates.io/opentelemetry_api/src/trace/context.rs.

import { TraceId, SpanId, TraceFlags, TraceState, SpanContext } from "./trace_ids.cp";
import { Context, ContextStack } from "./context.cp";
import { Span, SpanKind, SpanBuilder, Tracer } from "./trace_api.cp";
import { CarrierMap, TraceContextPropagator } from "./propagation.cp";

/// Attach a `Span`'s `SpanContext` into a cloned `Context`.
pub fn contextWithSpan(allocator: std.mem.Allocator, base: Context, span: Span): !Context {
    return try base.withSpanContext(allocator, span.span_context);
}

/// Attach a remote `SpanContext` into a cloned `Context`, forcing `is_remote = true`.
pub fn contextWithRemoteSpanContext(
    allocator: std.mem.Allocator,
    base: Context,
    sc_in: SpanContext,
): !Context {
    let sc = SpanContext.new(sc_in.trace_id, sc_in.span_id, sc_in.trace_flags, true, sc_in.trace_state);
    return try base.withSpanContext(allocator, sc);
}

/// Extract the active `TraceId` from a `Context` (or `TraceId.invalid()` if none).
pub fn activeTraceId(ctx: Context): TraceId {
    return ctx.activeSpanContext().trace_id;
}

/// Extract the active `SpanId` from a `Context` (or `SpanId.invalid()` if none).
pub fn activeSpanId(ctx: Context): SpanId {
    return ctx.activeSpanContext().span_id;
}

/// Return true if the `Context` contains a valid, sampled active span.
pub fn isActiveTraceSampled(ctx: Context): bool {
    let sc = ctx.activeSpanContext();
    return sc.isValid() && sc.isSampled();
}

/// Return true if the `Context` contains a valid remote span context.
pub fn isActiveSpanRemote(ctx: Context): bool {
    let sc = ctx.activeSpanContext();
    return sc.isValid() && sc.is_remote;
}

/// Convenience helper: start a child span from the top context on `stack`.
pub fn startChildFromStack(
    allocator: std.mem.Allocator,
    tracer: *Tracer,
    stack: ContextStack,
    name: string,
    kind: SpanKind,
    start_time_ns: u64,
): !Span {
    let b = SpanBuilder.fromName(name);
    b.withKind(kind);
    b.withStartTime(start_time_ns);
    if (cur := stack.current()) {
        return try tracer.startWithContext(allocator, b, cur);
    }
    let empty = Context.empty();
    return try tracer.startWithContext(allocator, b, empty);
}

/// Push a span's context onto `stack`, returning the new stack depth.
pub fn pushSpanToStack(
    allocator: std.mem.Allocator,
    stack: *ContextStack,
    span: Span,
): !usize {
    let next: Context = Context.empty();
    if (cur := stack.current()) {
        next = try cur.withSpanContext(allocator, span.span_context);
    } else {
        let base = Context.empty();
        next = try base.withSpanContext(allocator, span.span_context);
    }
    return try stack.attach(allocator, next);
}

/// Inject the top context on `stack` into `carrier` using W3C TraceContext format.
pub fn injectStackTop(
    allocator: std.mem.Allocator,
    stack: ContextStack,
    carrier: *CarrierMap,
): !bool {
    if (cur := stack.current()) {
        let prop = TraceContextPropagator.new();
        try prop.injectContext(allocator, cur, carrier);
        return true;
    }
    return false;
}

/// Extract a remote W3C TraceContext from `carrier` and push it onto `stack`.
pub fn extractAndPushToStack(
    allocator: std.mem.Allocator,
    stack: *ContextStack,
    carrier: CarrierMap,
): !usize {
    let base = Context.empty();
    defer base.deinit(allocator);
    let prop = TraceContextPropagator.new();
    let extracted = try prop.extractWithContext(allocator, base, carrier);
    return try stack.attach(allocator, extracted);
}

/// Create a synthetic valid `SpanContext` for tests or root trace initialization.
pub fn makeRootSpanContext(trace_u128: u128, span_u64: u64, sampled: bool): SpanContext {
    let flags = if (sampled) { TraceFlags.sampled() } else { TraceFlags.default() };
    return SpanContext.new(
        TraceId.fromU128(trace_u128),
        SpanId.fromU64(span_u64),
        flags,
        false,
        TraceState.empty(),
    );
}
