// Execution-scoped context propagation (Context & ContextStack).
// Port of crates.io/opentelemetry_api/src/context.rs.

import { Value } from "./common.cp";
import { Baggage } from "./baggage.cp";
import { SpanContext } from "./trace_ids.cp";

/// Custom key-value slot stored inside an OpenTelemetry `Context`.
pub struct ContextSlot {
    pub key: string,
    pub value: Value,
}

/// Immutable-style execution context carrying SpanContext, Baggage, and custom values.
pub struct Context {
    pub span_context: SpanContext?,
    pub has_remote_span_context: bool,
    pub baggage: Baggage,
    pub slots: std.ArrayListUnmanaged(ContextSlot),

    pub static fn empty(): Context {
        return Context {
            span_context: null,
            has_remote_span_context: false,
            baggage: Baggage.empty(),
            slots: std.ArrayListUnmanaged(ContextSlot).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.baggage.deinit(allocator);
        _.slots.deinit(allocator);
    }

    pub fn cloneContext(allocator: std.mem.Allocator): !Context {
        let bag = try _.baggage.cloneBaggage(allocator);
        errdefer bag.deinit(allocator);
        let slots = std.ArrayListUnmanaged(ContextSlot).empty;
        errdefer slots.deinit(allocator);
        let i: usize = 0;
        while (i < _.slots.items.len) : (i += 1) {
            try slots.append(allocator, _.slots.items[i]);
        }
        return Context {
            span_context: _.span_context,
            has_remote_span_context: _.has_remote_span_context,
            baggage: bag,
            slots: slots,
        };
    }

    /// Return a new Context with the given `SpanContext` attached.
    pub fn withSpanContext(allocator: std.mem.Allocator, sc: SpanContext): !Context {
        let next = try _.cloneContext(allocator);
        next.span_context = sc;
        next.has_remote_span_context = sc.is_remote;
        return next;
    }

    /// Return a new Context with a custom `(key, value)` attached.
    pub fn withValue(allocator: std.mem.Allocator, key: string, value: Value): !Context {
        let next = try _.cloneContext(allocator);
        let i: usize = 0;
        while (i < next.slots.items.len) : (i += 1) {
            if (std.mem.eql(u8, next.slots.items[i].key, key)) {
                next.slots.items[i].value = value;
                return next;
            }
        }
        try next.slots.append(allocator, ContextSlot { key: key, value: value });
        return next;
    }

    /// Return a new Context with a baggage entry added.
    pub fn withBaggageEntry(allocator: std.mem.Allocator, key: string, value: string): !Context {
        let next = try _.cloneContext(allocator);
        * = try next.baggage.insert(allocator, key, value);
        return next;
    }

    pub fn getValue(key: string): Value? {
        let i: usize = 0;
        while (i < _.slots.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.slots.items[i].key, key)) {
                return _.slots.items[i].value;
            }
        }
        return null;
    }

    pub fn hasActiveSpan(): bool {
        if (sc := _.span_context) {
            return sc.isValid();
        }
        return false;
    }

    pub fn activeSpanContext(): SpanContext {
        if (sc := _.span_context) {
            return sc;
        }
        return SpanContext.empty();
    }
}

/// Scoped stack managing the currently active `Context` (deterministic RAII equivalent of thread-local `ContextGuard`).
pub struct ContextStack {
    pub frames: std.ArrayListUnmanaged(Context),

    pub static fn init(): ContextStack {
        return ContextStack {
            frames: std.ArrayListUnmanaged(Context).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.frames.items.len) : (i += 1) {
            _.frames.items[i].deinit(allocator);
        }
        _.frames.deinit(allocator);
    }

    pub fn attach(*_, allocator: std.mem.Allocator, ctx: Context): !usize {
        let d: usize = _.frames.items.len;
        try _.frames.append(allocator, ctx);
        return d;
    }

    pub fn detach(*_, allocator: std.mem.Allocator): bool {
        if (_.frames.items.len == 0) {
            return false;
        }
        let last_idx: usize = _.frames.items.len - 1;
        _.frames.items[last_idx].deinit(allocator);
        _.frames.items.len -= 1;
        return true;
    }

    pub fn current(): Context? {
        if (_.frames.items.len == 0) {
            return null;
        }
        return _.frames.items[_.frames.items.len - 1];
    }

    pub fn depth(): usize {
        return _.frames.items.len;
    }
}
