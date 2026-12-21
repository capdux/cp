// TextMap Propagation API: CarrierMap, TraceContextPropagator, BaggagePropagator, CompositePropagator.
// Port of crates.io/opentelemetry_api/src/propagation/{mod,text_map_propagator}.rs.

import { Baggage } from "./baggage.cp";
import { TraceState, SpanContext } from "./trace_ids.cp";
import { Context } from "./context.cp";

pub const HEADER_TRACEPARENT: string = "traceparent";
pub const HEADER_TRACESTATE: string = "tracestate";
pub const HEADER_BAGGAGE: string = "baggage";

/// Key-value header entry in a `CarrierMap`.
pub struct CarrierEntry {
    pub key: string,
    pub value: string,
}

/// Case-insensitive HTTP/RPC header map serving as both Injector and Extractor.
pub struct CarrierMap {
    pub entries: std.ArrayListUnmanaged(CarrierEntry),
    pub owned_values: std.ArrayListUnmanaged([]u8),

    pub static fn empty(): CarrierMap {
        return CarrierMap {
            entries: std.ArrayListUnmanaged(CarrierEntry).empty,
            owned_values: std.ArrayListUnmanaged([]u8).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.owned_values.items.len) : (i += 1) {
            unsafe { allocator.free(_.owned_values.items[i]); }
        }
        _.owned_values.deinit(allocator);
        _.entries.deinit(allocator);
    }

    pub fn set(*_, allocator: std.mem.Allocator, key: string, value: string): !void {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (std.ascii.eqlIgnoreCase(_.entries.items[i].key, key)) {
                _.entries.items[i].value = value;
                return;
            }
        }
        try _.entries.append(allocator, CarrierEntry { key: key, value: value });
    }

    pub fn setOwned(*_, allocator: std.mem.Allocator, key: string, owned_value: []u8): !void {
        try _.owned_values.append(allocator, owned_value);
        try _.set(allocator, key, owned_value);
    }

    pub fn get(key: string): string? {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (std.ascii.eqlIgnoreCase(_.entries.items[i].key, key)) {
                return _.entries.items[i].value;
            }
        }
        return null;
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }
}

/// W3C Trace Context propagator (`traceparent` and `tracestate` headers).
pub struct TraceContextPropagator {
    pub static fn new(): TraceContextPropagator {
        return TraceContextPropagator {};
    }

    pub fn injectContext(allocator: std.mem.Allocator, ctx: Context, carrier: *CarrierMap): !void {
        let sc = ctx.activeSpanContext();
        if (!sc.isValid()) { return; }
        let tp_arr = sc.formatTraceparent();
        let tp_buf = try unsafe { allocator.alloc(u8, 55) };
        let i: usize = 0;
        while (i < 55) : (i += 1) { tp_buf[i] = tp_arr[i]; }
        try carrier.setOwned(allocator, HEADER_TRACEPARENT, tp_buf);

        if (!sc.trace_state.isEmpty()) {
            let ts_buf = try sc.trace_state.formatHeader(allocator);
            try carrier.setOwned(allocator, HEADER_TRACESTATE, ts_buf);
        }
    }

    pub fn extractWithContext(allocator: std.mem.Allocator, base: Context, carrier: CarrierMap): !Context {
        let tp_opt = carrier.get(HEADER_TRACEPARENT);
        if (tp_val := tp_opt) {
            if (sc_parsed := SpanContext.parseTraceparent(tp_val)) {
                let sc = sc_parsed;
                if (ts_val := carrier.get(HEADER_TRACESTATE)) {
                    sc.trace_state = TraceState.fromHeader(ts_val);
                }
                return try base.withSpanContext(allocator, sc);
            }
        }
        return try base.cloneContext(allocator);
    }
}

/// W3C Baggage propagator (`baggage` header).
pub struct BaggagePropagator {
    pub static fn new(): BaggagePropagator {
        return BaggagePropagator {};
    }

    pub fn injectContext(allocator: std.mem.Allocator, ctx: Context, carrier: *CarrierMap): !void {
        if (ctx.baggage.isEmpty()) { return; }
        let hdr = try ctx.baggage.formatHeader(allocator);
        try carrier.setOwned(allocator, HEADER_BAGGAGE, hdr);
    }

    pub fn extractWithContext(allocator: std.mem.Allocator, base: Context, carrier: CarrierMap): !Context {
        let next = try base.cloneContext(allocator);
        errdefer next.deinit(allocator);
        if (hdr := carrier.get(HEADER_BAGGAGE)) {
            let parsed = try Baggage.parseHeader(allocator, hdr);
            defer parsed.deinit(allocator);
            let i: usize = 0;
            while (i < parsed.members.items.len) : (i += 1) {
                let m = parsed.members.items[i];
                * = try next.baggage.insertWithMetadata(allocator, m.key, m.value, m.metadata);
            }
        }
        return next;
    }
}

/// Composite propagator running both W3C TraceContext and W3C Baggage propagation in sequence.
pub struct TextMapCompositePropagator {
    pub enable_trace_context: bool,
    pub enable_baggage: bool,

    pub static fn w3cDefault(): TextMapCompositePropagator {
        return TextMapCompositePropagator {
            enable_trace_context: true,
            enable_baggage: true,
        };
    }

    pub fn injectContext(allocator: std.mem.Allocator, ctx: Context, carrier: *CarrierMap): !void {
        if (_.enable_trace_context) {
            let tp = TraceContextPropagator.new();
            try tp.injectContext(allocator, ctx, carrier);
        }
        if (_.enable_baggage) {
            let bp = BaggagePropagator.new();
            try bp.injectContext(allocator, ctx, carrier);
        }
    }

    pub fn extractWithContext(allocator: std.mem.Allocator, base: Context, carrier: CarrierMap): !Context {
        let cur = try base.cloneContext(allocator);
        if (_.enable_trace_context) {
            let tp = TraceContextPropagator.new();
            let next = try tp.extractWithContext(allocator, cur, carrier);
            cur.deinit(allocator);
            cur = next;
        }
        if (_.enable_baggage) {
            let bp = BaggagePropagator.new();
            let next = try bp.extractWithContext(allocator, cur, carrier);
            cur.deinit(allocator);
            cur = next;
        }
        return cur;
    }
}
