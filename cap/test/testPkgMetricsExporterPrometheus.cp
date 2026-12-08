// cap/test/testPkgMetricsExporterPrometheus.cp — Comprehensive tests for `metrics-exporter-prometheus`
const std = @import("std");
import { expect } from "cap:test";
import {
    PrometheusBuilder,
    PrometheusRecorder,
    PrometheusHandle,
    Unit,
    Key,
    Label,
    Matcher,
    MetricKindMask,
    NativeHistogramConfig,
    NativeHistogram,
    frexp,
    computeBucketIndex,
    sanitizeMetricName,
    sanitizeLabelKey,
    sanitizeLabelValue,
    PROTOBUF_CONTENT_TYPE,
    TEXT_CONTENT_TYPE,
    IpCidr,
    HttpScrapeRequest,
    PushGatewayConfig,
} from "metrics-exporter-prometheus";

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Formatting & sanitization
    {
        const mn = sanitizeMetricName(alloc, "123http.req-total/sec")?;
        defer alloc.free(mn);
        expect(std.mem.eql(u8, mn, "_23http_req_total_sec"));

        const lk = sanitizeLabelKey(alloc, "0key-name.x")?;
        defer alloc.free(lk);
        expect(std.mem.eql(u8, lk, "_key_name_x"));

        const lv = sanitizeLabelValue(alloc, "a\"b\\c\nd")?;
        defer alloc.free(lv);
        expect(std.mem.eql(u8, lv, "a\\\"b\\\\c\\nd"));
    }

    // 2. NativeHistogram: frexp, bucket index, positive/negative/zero buckets, downscaling, snapshot
    {
        const fr = frexp(1.0);
        expect(fr.mantissa == 0.5 and fr.exponent == 1);
        const fr2 = frexp(0.5);
        expect(fr2.mantissa == 0.5 and fr2.exponent == 0);
        expect(computeBucketIndex(1.0, 0) == 0);
        expect(computeBucketIndex(2.0, 0) == 1);

        let nh = NativeHistogram.new(alloc, NativeHistogramConfig{
            .schema = 3,
            .zero_threshold = 0.001,
            .max_buckets = 4,
        });
        defer nh.deinit();

        nh.observe(0.0)?;
        nh.observe(0.0005)?;
        nh.observe(1.0)?;
        nh.observe(1.1)?;
        nh.observe(2.5)?;
        nh.observe(10.0)?;
        nh.observe(50.0)?;
        nh.observe(-3.0)?;

        expect(nh.count() == 8);
        expect(nh.zeroCount() == 2);
        // Automatic downscaling should keep populated buckets <= max_buckets (4)
        expect(nh.populatedBucketCount() <= 4);
        expect(nh.schema() <= 3);

        let snap = nh.snapshot(alloc)?;
        defer snap.deinit();
        expect(snap.count == 8);
        expect(snap.zero_count == 2);
        expect(snap.positive_spans.len >= 1);
        expect(snap.negative_spans.len == 1);
    }

    // 3. PrometheusBuilder + Recorder: counters, gauges, classic histogram, summary, native histogram, global labels, recommended naming
    {
        let builder = PrometheusBuilder.new(alloc)?;
        defer builder.deinit();
        * = builder.addGlobalLabel("service", "billing")?;
        * = builder.withRecommendedNaming(true);
        const classic_buckets: [3]f64 = [0.1, 0.5, 1.0];
        * = builder.setBucketsForMetric(Matcher.fromPrefix(alloc, "http_latency")?, &classic_buckets)?;
        * = builder.setNativeHistogramForMetric(Matcher.fromFull(alloc, "rpc_size")?, NativeHistogramConfig.default())?;
        * = builder.idleTimeout(MetricKindMask.COUNTER, 1_000_000_000); // 1s

        let rec = builder.buildRecorder(alloc)?;
        defer rec.deinit();

        rec.describeCounter("http_requests", .count, "Total HTTP requests")?;
        rec.describeGauge("memory_usage", .bytes, "Current memory usage")?;
        rec.describeHistogram("http_latency", .seconds, "Request latency")?;
        rec.describeHistogram("queue_wait", .seconds, "Queue wait time")?;

        const lbls: [1]Label = [Label.new("method", "GET")];
        rec.incrementCounter(Key.fromParts("http_requests", &lbls), 5, 100)?;
        rec.incrementCounter(Key.fromParts("http_requests", &lbls), 3, 200)?;
        rec.setGauge(Key.fromName("memory_usage"), 1024.0, 200)?;
        rec.incrementGauge(Key.fromName("memory_usage"), 256.0, 250)?;

        rec.recordHistogram(Key.fromName("http_latency"), 0.05, 200)?;
        rec.recordHistogram(Key.fromName("http_latency"), 0.3, 210)?;
        rec.recordHistogram(Key.fromName("http_latency"), 2.0, 220)?;

        rec.recordHistogram(Key.fromName("queue_wait"), 10.0, 200)?;
        rec.recordHistogram(Key.fromName("queue_wait"), 20.0, 210)?;
        rec.recordHistogram(Key.fromName("queue_wait"), 30.0, 220)?;

        rec.recordHistogram(Key.fromName("rpc_size"), 128.0, 200)?;
        rec.recordHistogram(Key.fromName("rpc_size"), 256.0, 210)?;

        const handle = rec.handle();
        const text = handle.render(alloc)?;
        defer alloc.free(text);

        expect(std.mem.indexOf(u8, text, "# HELP http_requests_total Total HTTP requests\n") != null);
        expect(std.mem.indexOf(u8, text, "# TYPE http_requests_total counter\n") != null);
        expect(std.mem.indexOf(u8, text, "http_requests_total{service=\"billing\",method=\"GET\"} 8\n") != null);
        expect(std.mem.indexOf(u8, text, "memory_usage_bytes{service=\"billing\"} 1280\n") != null);
        expect(std.mem.indexOf(u8, text, "http_latency_seconds_bucket{service=\"billing\",le=\"0.1\"} 1\n") != null);
        expect(std.mem.indexOf(u8, text, "http_latency_seconds_bucket{service=\"billing\",le=\"0.5\"} 2\n") != null);
        expect(std.mem.indexOf(u8, text, "http_latency_seconds_bucket{service=\"billing\",le=\"+Inf\"} 3\n") != null);
        expect(std.mem.indexOf(u8, text, "http_latency_seconds_count{service=\"billing\"} 3\n") != null);
        expect(std.mem.indexOf(u8, text, "# TYPE queue_wait_seconds summary\n") != null);
        expect(std.mem.indexOf(u8, text, "queue_wait_seconds{service=\"billing\",quantile=\"0.5\"} 20\n") != null);

        // Protobuf exposition output is non-empty and contains metric family names
        const pb = handle.renderProtobuf(alloc)?;
        defer alloc.free(pb);
        expect(pb.len > 40);
        expect(std.mem.indexOf(u8, pb, "http_requests_total") != null);
        expect(std.mem.indexOf(u8, pb, "rpc_size") != null);

        // Idle timeout eviction removes counter after 2s
        handle.runUpkeep(2_000_000_000)?;
        const text_after = handle.render(alloc)?;
        defer alloc.free(text_after);
        expect(std.mem.indexOf(u8, text_after, "http_requests_total") == null);
    }

    // 4. HTTP Exporter Handler (CIDR allowlist + Accept negotiation) & Push Gateway
    {
        let builder = PrometheusBuilder.new(alloc)?;
        defer builder.deinit();
        * = builder.withHttpListener("127.0.0.1", 9091)?;
        * = builder.addAllowedAddress("127.0.0.1/32")?;
        * = builder.addAllowedAddress("10.0.0.0/8")?;

        let rec = builder.buildRecorder(alloc)?;
        defer rec.deinit();
        rec.incrementCounter(Key.fromName("jobs_done"), 42, 100)?;

        let handler = builder.buildHttpHandler(alloc)?;
        defer handler.deinit();

        // Allowed IP, default text format
        let r1 = handler.handleScrape(alloc, &rec, HttpScrapeRequest{ .remote_ip = "10.1.2.3" })?;
        defer r1.deinit();
        expect(r1.status == 200);
        expect(std.mem.eql(u8, r1.content_type, TEXT_CONTENT_TYPE));
        expect(std.mem.indexOf(u8, r1.body, "jobs_done 42\n") != null);

        // Allowed IP, protobuf Accept header
        let r2 = handler.handleScrape(alloc, &rec, HttpScrapeRequest{
            .remote_ip = "127.0.0.1",
            .accept = PROTOBUF_CONTENT_TYPE,
        })?;
        defer r2.deinit();
        expect(r2.status == 200);
        expect(std.mem.eql(u8, r2.content_type, PROTOBUF_CONTENT_TYPE));
        expect(std.mem.indexOf(u8, r2.body, "jobs_done") != null);

        // Disallowed IP -> 403 Forbidden
        let r3 = handler.handleScrape(alloc, &rec, HttpScrapeRequest{ .remote_ip = "192.168.1.5" })?;
        defer r3.deinit();
        expect(r3.status == 403);

        // Push Gateway request with Basic Auth
        let pg = PushGatewayConfig.init(alloc, "http://pushgw.local:9091/metrics/job/batch", 5000, "prom", "secret", false)?;
        defer pg.deinit();
        const push_req = pg.buildPushRequest(alloc, &rec)?;
        defer alloc.free(push_req);
        expect(std.mem.startsWith(u8, push_req, "PUT /metrics/job/batch HTTP/1.1\r\n"));
        expect(std.mem.indexOf(u8, push_req, "Authorization: Basic ") != null);
        expect(std.mem.indexOf(u8, push_req, "jobs_done 42\n") != null);
    }
}
