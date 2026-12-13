// Verification suite for packages/opentelemetry-api (crates.io/opentelemetry_api@0.20.0)
import { test, expect } from "cap:test";
import {
    KeyValue,
    Value,
    OrderMap,
    Baggage,
    BaggageMetadata,
    percentEncode,
    percentDecode,
    Context,
    ContextStack,
    TraceId,
    SpanId,
    TraceFlags,
    TraceState,
    SpanContext,
    SpanKind,
    Status,
    SpanBuilder,
    TracerProvider,
    Unit,
    MeterProvider,
    HistogramU64,
    ExponentialHistogram,
    InstrumentSelector,
    ViewStream,
    MetricView,
    ViewPipeline,
    AggregationKind,
    Severity,
    AnyValue,
    LogRecordBuilder,
    BatchLogProcessor,
    CarrierMap,
    TextMapCompositePropagator,
    B3Propagator,
    JaegerPropagator,
    Sampler,
    SimpleSpanProcessor,
    GlobalRegistry,
    GlobalErrorKind,
    Resource,
    OtelSdkConfig,
    serializeSpanOtlpJson,
    encodeSpanProto,
    ProtoReader,
} from "opentelemetry-api";

pub fn main() {
    test("Common, OrderMap, Baggage & percent-encoding", () => {
        let alloc: std.mem.Allocator = std.heap.page_allocator;

        let map = OrderMap.empty();
        defer map.deinit(alloc);
        * = map.insert(alloc, "service.name", Value.fromString("checkout")) catch unreachable;
        * = map.insert(alloc, "http.status", Value.fromI64(200)) catch unreachable;
        * = map.insert(alloc, "sampled", Value.fromBool(true)) catch unreachable;
        expect(map.len() == 3).toBe(true);
        expect(map.get("http.status").?.i64_val == 200).toBe(true);
        * = map.shiftRemove("http.status");
        expect(map.len() == 2 && !map.containsKey("http.status")).toBe(true);

        let bag = Baggage.parseHeader(alloc, "userId=alice;tier=gold,region=us-west") catch unreachable;
        defer bag.deinit(alloc);
        expect(bag.len() == 2).toBe(true);
        expect(std.mem.eql(u8, bag.get("userId").?, "alice")).toBe(true);
        expect(std.mem.eql(u8, bag.getWithMetadata("userId").?.metadata.raw, "tier=gold")).toBe(true);

        let hdr = bag.formatHeader(alloc) catch unreachable;
        defer alloc.free(hdr);
        expect(std.mem.indexOf(u8, hdr, "userId=alice;tier=gold") != null).toBe(true);

        let enc = percentEncode(alloc, "a b/c") catch unreachable;
        defer alloc.free(enc);
        let dec_str = percentDecode(alloc, enc) catch unreachable;
        defer alloc.free(dec_str);
        expect(std.mem.eql(u8, dec_str, "a b/c")).toBe(true);
    });

    test("Trace API: TraceId/SpanId/TraceState, Span, Sampler, W3C/B3/Jaeger Propagation & OTLP", () => {
        let alloc: std.mem.Allocator = std.heap.page_allocator;

        let tp = TracerProvider.new();
        let tracer = tp.versionedTracer("api-server", "1.0.0", null);
        defer tracer.deinit(alloc);

        let root_span = tracer.start(alloc, "GET /orders", 1000) catch unreachable;
        defer root_span.deinit(alloc);
        root_span.setAttribute(alloc, KeyValue.int("http.response.status_code", 200)) catch unreachable;
        let ev_attrs: [1]KeyValue = [KeyValue.str("cache", "hit")];
        root_span.addEvent(alloc, "cache.lookup", 1200, &ev_attrs) catch unreachable;
        root_span.setStatus(Status.ok());
        root_span.endWithTimestamp(2500);
        expect(root_span.durationNs() == 1500).toBe(true);

        let ts = TraceState.empty();
        expect(ts.insert("congo", "t61rcWkgMzE")).toBe(true);
        expect(ts.insert("rojo", "00f067aa0ba902b7")).toBe(true);
        let sc = SpanContext.new(root_span.span_context.trace_id, root_span.span_context.span_id, TraceFlags.sampled(), false, ts);

        let ctx0 = Context.empty();
        defer ctx0.deinit(alloc);
        let ctx1 = ctx0.withSpanContext(alloc, sc) catch unreachable;
        defer ctx1.deinit(alloc);
        let ctx2 = ctx1.withBaggageEntry(alloc, "tenant", "acme") catch unreachable;
        defer ctx2.deinit(alloc);

        // W3C Composite propagation roundtrip
        let carrier = CarrierMap.empty();
        defer carrier.deinit(alloc);
        let prop = TextMapCompositePropagator.w3cDefault();
        prop.injectContext(alloc, ctx2, &carrier) catch unreachable;
        let extracted = prop.extractWithContext(alloc, ctx0, carrier) catch unreachable;
        defer extracted.deinit(alloc);
        expect(extracted.activeSpanContext().trace_id.eq(sc.trace_id)).toBe(true);
        expect(extracted.activeSpanContext().span_id.eq(sc.span_id)).toBe(true);
        expect(std.mem.eql(u8, extracted.baggage.get("tenant").?, "acme")).toBe(true);

        // B3 & Jaeger roundtrip
        let b3_carrier = CarrierMap.empty();
        defer b3_carrier.deinit(alloc);
        let b3 = B3Propagator.singleHeader();
        b3.injectContext(alloc, ctx2, &b3_carrier) catch unreachable;
        let b3_ext = b3.extractWithContext(alloc, ctx0, b3_carrier) catch unreachable;
        defer b3_ext.deinit(alloc);
        expect(b3_ext.activeSpanContext().trace_id.eq(sc.trace_id)).toBe(true);

        let j_carrier = CarrierMap.empty();
        defer j_carrier.deinit(alloc);
        let jaeger = JaegerPropagator.new();
        jaeger.injectContext(alloc, ctx2, &j_carrier) catch unreachable;
        let j_ext = jaeger.extractWithContext(alloc, ctx0, j_carrier) catch unreachable;
        defer j_ext.deinit(alloc);
        expect(j_ext.activeSpanContext().span_id.eq(sc.span_id)).toBe(true);

        // OTLP JSON & Protobuf serialization
        let json = serializeSpanOtlpJson(alloc, root_span) catch unreachable;
        defer alloc.free(json);
        expect(std.mem.indexOf(u8, json, "GET /orders") != null).toBe(true);

        let proto = encodeSpanProto(alloc, root_span) catch unreachable;
        defer alloc.free(proto);
        let reader = ProtoReader.new(proto);
        let tag1 = reader.readTag() catch unreachable;
        expect(tag1.field_number == 1).toBe(true);
        let tid_bytes = reader.readBytes() catch unreachable;
        expect(tid_bytes.len == 16).toBe(true);

        // SpanProcessor & Sampler
        let proc = SimpleSpanProcessor.init(64);
        defer proc.deinit(alloc);
        expect(proc.onEnd(alloc, root_span) catch unreachable).toBe(true);
        expect(proc.exporter.count() == 1).toBe(true);

        let sampler = Sampler.parentBased(1.0);
        let sres = sampler.shouldSample(ctx2, sc.trace_id, SpanKind.Server);
        expect(sres.decision.isSampled()).toBe(true);
    });

    test("Metrics, Views, Logs, Global Registry & SDK Config", () => {
        let alloc: std.mem.Allocator = std.heap.page_allocator;
        let reg = GlobalRegistry.init();
        defer reg.deinit(alloc);

        let meter = reg.meter("billing");
        defer meter.deinit(alloc);
        let counter = meter.u64Counter("requests.total", "Total requests", Unit.dimensionless()) catch unreachable;
        counter.add(5, &.{});
        counter.add(7, &.{});
        expect(counter.value() == 12).toBe(true);

        let ud = meter.i64UpDownCounter("queue.depth", "Queue depth", Unit.dimensionless()) catch unreachable;
        ud.add(10, &.{});
        ud.add(-3, &.{});
        expect(ud.value() == 7).toBe(true);

        let hist = meter.f64Histogram("http.duration", "Latency", Unit.milliseconds()) catch unreachable;
        hist.record(12.5, &.{}) catch unreachable;
        hist.record(47.5, &.{}) catch unreachable;
        expect(hist.count == 2 && hist.mean() == 30.0).toBe(true);

        let exp_h = ExponentialHistogram.new("rpc.latency", 32);
        exp_h.record(1.0);
        exp_h.record(4.0);
        exp_h.record(16.0);
        expect(exp_h.count == 3).toBe(true);

        // Metric View pipeline wildcard rename
        let vp = ViewPipeline.empty();
        defer vp.deinit(alloc);
        let vs = ViewStream.default();
        vs.rename_to = "renamed.requests";
        vs.aggregation = AggregationKind.Sum;
        vp.addView(alloc, MetricView.new(InstrumentSelector.byName("requests.*"), vs)) catch unreachable;
        let resolved = vp.resolve(alloc, counter.desc, meter.scope) catch unreachable;
        defer resolved.deinit(alloc);
        expect(std.mem.eql(u8, resolved.items[0].descriptor.name, "renamed.requests")).toBe(true);

        // Logs processor
        let lp = BatchLogProcessor.init(64, 16, Severity.Info);
        defer lp.deinit(alloc);
        let lb = LogRecordBuilder.new();
        lb.withTimestamp(5000);
        lb.withSeverity(Severity.Warn, null);
        lb.withBodyString("disk almost full");
        expect(lp.onEmit(alloc, lb.build()) catch unreachable).toBe(true);
        let flushed = lp.forceFlush(alloc) catch unreachable;
        expect(flushed == 1 && lp.stats.exported_count == 1).toBe(true);

        // SDK env config & Resource
        let cfg = OtelSdkConfig.default();
        cfg.applyEnvVar("OTEL_SERVICE_NAME", "payments-api");
        cfg.applyEnvVar("OTEL_PROPAGATORS", "tracecontext,baggage,b3");
        expect(cfg.enable_b3 && !cfg.enable_jaeger).toBe(true);
        let res = cfg.buildResource(alloc, "deployment.environment=prod,region=eu-west") catch unreachable;
        defer res.deinit(alloc);
        expect(std.mem.eql(u8, res.get("service.name").?.str_val, "payments-api")).toBe(true);

        reg.handleError(alloc, GlobalErrorKind.Trace, "test-err") catch unreachable;
        expect(reg.errorCount() == 1).toBe(true);
    });
}
