// Tests for prometheus-client (crates.io/prometheus-client@0.26.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    BuildInfo,
    Counter,
    CounterFamily,
    CounterWithExemplar,
    DescriptorEncoder,
    ExpositionFormat,
    FloatCounter,
    FloatGauge,
    Gauge,
    GaugeFamily,
    Histogram,
    HistogramFamily,
    HistogramTimer,
    Info,
    LabelMatcher,
    LabelPair,
    MetricRef,
    NativeHistogram,
    NativeHistogramConfig,
    Registry,
    StateSet,
    Summary,
    Timestamp,
    Unit,
    computeCounterRate,
    countPrometheusProtoFrames,
    encode,
    encodeForAcceptHeader,
    encodeOpenMetricsProtobuf,
    encodeOpenMetricsText,
    encodePrometheusProtobuf,
    encodePrometheusText,
    exponentialBuckets,
    extractOpenMetricsProtoFamilyNames,
    histogramQuantile,
    linearBuckets,
    negotiateExpositionFormat,
    parseTextExposition,
    selectSamples,
} from "prometheus-client";

test("prometheus-client: Counter, FloatCounter, Gauge, FloatGauge, and GaugeGuard", () => {
    let c = Counter.init();
    expect(c.get() == 0);
    expect(c.inc() == 0);
    expect(c.incBy(41) == 1);
    expect(c.get() == 42);

    let fc = FloatCounter.init();
    expect((try fc.incBy(2.5)) == 0.0);
    expect(fc.inc() == 2.5);
    expect(fc.get() == 3.5);
    expect(std.meta.isError(fc.incBy(-1.0)));

    let g = Gauge.init();
    * = g.set(10);
    * = g.inc();
    * = g.decBy(3);
    expect(g.get() == 8);
    {
        let guard = g.trackInProgress();
        defer guard.deinit();
        expect(g.get() == 9);
    }
    expect(g.get() == 8);

    let fg = FloatGauge.initWithValue(1.5);
    * = fg.incBy(0.5);
    * = fg.decBy(0.25);
    expect(fg.get() == 1.75);
});

test("prometheus-client: Histogram, bucket generators, exemplars, quantile, and NativeHistogram", () => {
    const alloc = std.testing.allocator;

    const exp_b = try exponentialBuckets(alloc, 0.1, 2.0, 4);
    defer alloc.free(exp_b);
    expect(exp_b.len == 4 && exp_b[0] == 0.1 && exp_b[3] == 0.8);

    const lin_b = try linearBuckets(alloc, 1.0, 2.0, 3);
    defer alloc.free(lin_b);
    expect(lin_b.len == 3 && lin_b[0] == 1.0 && lin_b[2] == 5.0);

    let h = try Histogram.init(alloc, lin_b);
    defer h.deinit();
    h.observe(0.5);
    h.observe(2.5);
    const trace_lbls: [1]LabelPair = [ LabelPair.init("trace_id", "abc123") ];
    try h.observeWithExemplar(4.0, &trace_lbls, Timestamp.fromSeconds(1700000000));
    h.observe(10.0);

    expect(h.count() == 4);
    expect(h.sum() == 17.0);
    const buckets = h.getBuckets();
    expect(buckets.len == 4); // 1.0, 3.0, 5.0, +Inf
    expect(buckets[0].count == 1);
    expect(buckets[1].count == 2);
    expect(buckets[2].count == 3);
    expect(buckets[3].count == 4);

    const p50 = histogramQuantile(&h, 0.5);
    expect(p50 >= 2.9 && p50 <= 3.1);

    // Timer helper
    let timer = HistogramTimer.start(&h, 1_000_000_000);
    const dur = timer.stop(1_500_000_000);
    expect(dur == 0.5);
    expect(h.count() == 5);

    // Native exponential histogram
    let nh = try NativeHistogram.init(alloc, NativeHistogramConfig { schema: 2, zero_threshold: 1e-9, max_buckets: 16 });
    defer nh.deinit();
    try nh.observe(0.0);
    try nh.observe(1.0);
    try nh.observe(2.0);
    try nh.observe(-1.5);
    expect(nh.count() == 4);
    expect(nh.zero_count == 1);
    expect(nh.positive_buckets.items.len >= 1);
    expect(nh.negative_buckets.items.len == 1);
});

test("prometheus-client: Registry, sub-registries, Family, Info, OpenMetrics & Prometheus text + parser round-trip", () => {
    const alloc = std.testing.allocator;

    let reg = Registry.init(alloc);
    defer reg.deinit();

    let reqs = CounterFamily.init(alloc);
    defer reqs.deinit();
    const get_200: [2]LabelPair = [
        LabelPair.init("method", "GET"),
        LabelPair.init("status", "200"),
    ];
    const post_201: [2]LabelPair = [
        LabelPair.init("method", "POST"),
        LabelPair.init("status", "201"),
    ];
    * = (try reqs.getOrCreate(&get_200)).*.incBy(12);
    * = (try reqs.getOrCreate(&post_201)).*.incBy(3);
    try reg.registerCounterFamily("http_requests", "Total HTTP requests", &reqs);

    let sub = try reg.subRegistryWithPrefix("app");
    let sub_lbl = try sub.*.subRegistryWithLabel("env", "prod");
    const lat_b: [3]f64 = [ 0.1, 0.5, 1.0 ];
    let latency = try Histogram.init(alloc, &lat_b);
    defer latency.deinit();
    latency.observe(0.25);
    try sub_lbl.*.registerWithUnit("request_duration", "Request latency", Unit { .seconds = {} }, MetricRef { .histogram = &latency });

    const info_lbls: [1]LabelPair = [ LabelPair.init("version", "1.2.3") ];
    let info = try Info.init(alloc, &info_lbls);
    defer info.deinit(alloc);
    try reg.registerInfo("service", "Service build metadata", &info);

    expect(reg.metricCount() == 3);

    // OpenMetrics 1.0 text encoding
    const om_text = try encode(alloc, &reg);
    defer alloc.free(om_text);
    expect(std.mem.indexOf(u8, om_text, "# TYPE http_requests counter") != null);
    expect(std.mem.indexOf(u8, om_text, "http_requests_total{method=\"GET\",status=\"200\"} 12") != null);
    expect(std.mem.indexOf(u8, om_text, "# UNIT app_request_duration_seconds seconds") != null);
    expect(std.mem.indexOf(u8, om_text, "service_info{version=\"1.2.3\"} 1") != null);
    expect(std.mem.endsWith(u8, om_text, "# EOF\n"));

    // Parse back with TextParser and filter with LabelMatcher
    let parsed = try parseTextExposition(alloc, om_text);
    defer parsed.deinit(alloc);
    expect(parsed.saw_eof);
    expect(parsed.families.items.len == 3);

    const matchers: [1]LabelMatcher = [ LabelMatcher.equal("method", "GET") ];
    let matched = try selectSamples(alloc, &parsed, &matchers);
    defer matched.deinit(alloc);
    expect(matched.items.len == 1);
    expect(matched.items[0].*.value == 12.0);

    // Prometheus 0.0.4 text encoding (no # EOF, no # UNIT)
    const prom_text = try encodePrometheusText(alloc, &reg);
    defer alloc.free(prom_text);
    expect(std.mem.indexOf(u8, prom_text, "# EOF") == null);
    expect(std.mem.indexOf(u8, prom_text, "http_requests{method=\"GET\",status=\"200\"} 12") != null);

    // OpenMetrics Protobuf & Prometheus Delimited Protobuf encoding + wire inspection
    const om_proto = try encodeOpenMetricsProtobuf(alloc, &reg);
    defer alloc.free(om_proto);
    expect(om_proto.len > 0);
    let fam_names = try extractOpenMetricsProtoFamilyNames(alloc, om_proto);
    defer fam_names.deinit(alloc);
    expect(fam_names.items.len == 3);

    const prom_proto = try encodePrometheusProtobuf(alloc, &reg);
    defer alloc.free(prom_proto);
    expect((try countPrometheusProtoFrames(prom_proto)) == 3);

    // HTTP Accept header content negotiation
    expect(negotiateExpositionFormat("application/openmetrics-text; version=1.0.0") == .OpenMetricsText);
    expect(negotiateExpositionFormat("application/vnd.google.protobuf; q=0.9, text/plain; q=0.5") == .PrometheusProtobuf);
    let payload = try encodeForAcceptHeader(alloc, &reg, "application/openmetrics-text");
    defer payload.deinit(alloc);
    expect(payload.format == .OpenMetricsText);
    expect(payload.body.len == om_text.len);

    // Counter rate helper
    const rate = computeCounterRate("http_requests_total", 100.0, 160.0, 10.0);
    expect(!rate.counter_reset && rate.delta == 60.0 && rate.rate_per_second == 6.0);
});
