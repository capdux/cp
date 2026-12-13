// Type definitions for CP

export class MetricKindMask {
    bits: u8,
    fn contains(other: MetricKindMask): bool;
    fn unionWith(other: MetricKindMask): MetricKindMask;
}

export class Label {
    key: &[]u8,
    value: &[]u8,
    fn new(key: &[]u8, value: &[]u8): Label;
}

export class OwnedLabel {
    key: []u8,
    value: []u8,
    fn init(alloc: std.mem.Allocator, k: &[]u8, v: &[]u8): !OwnedLabel;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !OwnedLabel;
}

export class Key {
    name: &[]u8,
    labels: &[]Label,
    fn fromName(name: &[]u8): Key;
    fn fromParts(name: &[]u8, labels: &[]Label): Key;
}

export class LabelSet {
    labels: std.ArrayList(OwnedLabel),
    alloc: std.mem.Allocator,
    fn empty(alloc: std.mem.Allocator): LabelSet;
    fn fromKeyAndGlobal(alloc: std.mem.Allocator, key: Key, global_labels: &[]OwnedLabel): !LabelSet;
    fn deinit(_: auto);
    fn clone(alloc: std.mem.Allocator): !LabelSet;
    fn upsert(_: auto, k: &[]u8, v: &[]u8): !void;
    fn isEmpty(): bool;
    fn eql(other: &LabelSet): bool;
    fn canonicalKey(alloc: std.mem.Allocator): ![]u8;
}

export class DescriptionEntry {
    name: []u8,
    description: []u8,
    unit: Unit?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn validMetricNameStartChar(c: u8): bool;
export fn validMetricNameChar(c: u8): bool;
export fn validLabelKeyStartChar(c: u8): bool;
export fn validLabelKeyChar(c: u8): bool;
export fn sanitizeMetricName(alloc: std.mem.Allocator, name: &[]u8): ![]u8;
export fn sanitizeLabelKey(alloc: std.mem.Allocator, key: &[]u8): ![]u8;
export fn sanitizeLabelValue(alloc: std.mem.Allocator, val: &[]u8): ![]u8;
export fn sanitizeDescription(alloc: std.mem.Allocator, desc: &[]u8): ![]u8;
export fn appendMetricName(alloc: std.mem.Allocator, buf: &mut std.ArrayList(u8), name: &[]u8, unit: Unit?, suffix: (&[]u8)?): !void;
export fn writeHelpLine(alloc: std.mem.Allocator, buf: &mut std.ArrayList(u8), name: &[]u8, unit: Unit?, suffix: (&[]u8)?, desc: &[]u8): !void;
export fn writeTypeLine(alloc: std.mem.Allocator, buf: &mut std.ArrayList(u8), name: &[]u8, unit: Unit?, suffix: (&[]u8)?, metric_type: &[]u8): !void;
export fn formatPrometheusFloat(alloc: std.mem.Allocator, val: f64): ![]u8;
export fn writeMetricLineU64(alloc: std.mem.Allocator, buf: &mut std.ArrayList(u8), name: &[]u8, suffix: (&[]u8)?, labels: &LabelSet, extra_key: (&[]u8)?, extra_val: (&[]u8)?, value: u64, unit: Unit?): !void;
export fn writeMetricLineF64(alloc: std.mem.Allocator, buf: &mut std.ArrayList(u8), name: &[]u8, suffix: (&[]u8)?, labels: &LabelSet, extra_key: (&[]u8)?, extra_val: (&[]u8)?, value: f64, unit: Unit?): !void;
export class FrexpResult {
    mantissa: f64,
    exponent: i32,
}

export fn frexp(f: f64): FrexpResult;
export fn computeBucketIndex(v: f64, schema: i32): i32;
export class NativeHistogramConfig {
    schema: i32,
    zero_threshold: f64,
    max_buckets: u32,
    fn default(): NativeHistogramConfig;
    fn withMaxBuckets(max_buckets: u32, zero_threshold: f64): NativeHistogramConfig;
    fn clampSchema(): i32;
}

export class BucketSpan {
    offset: i32,
    length: u32,
}

export class BucketEntry {
    index: i32,
    count: u64,
}

export class NativeHistogramSnapshot {
    count: u64,
    sum: f64,
    schema: i32,
    zero_threshold: f64,
    zero_count: u64,
    positive_spans: []BucketSpan,
    positive_deltas: []i64,
    negative_spans: []BucketSpan,
    negative_deltas: []i64,
    alloc: std.mem.Allocator,
    fn deinit(_: auto);
}

export class NativeHistogram {
    alloc: std.mem.Allocator,
    schema_val: i32,
    zero_threshold: f64,
    max_buckets: u32,
    total_count: u64,
    total_sum: f64,
    zero_count_val: u64,
    positive_buckets: std.ArrayList(BucketEntry),
    negative_buckets: std.ArrayList(BucketEntry),
    fn new(alloc: std.mem.Allocator, config: NativeHistogramConfig): NativeHistogram;
    fn deinit(_: auto);
    fn clone(alloc: std.mem.Allocator): !NativeHistogram;
    fn count(): u64;
    fn sum(): f64;
    fn zeroCount(): u64;
    fn schema(): i32;
    fn zeroThreshold(): f64;
    fn populatedBucketCount(): usize;
    fn observe(_: auto, value: f64): !void;
    fn observeMany(_: auto, values: &[]f64): !void;
    fn downscale(_: auto, delta: i32): !void;
    fn reset(_: auto);
    fn merge(_: auto, other: &NativeHistogram): !void;
    fn bucketBounds(index: i32, schema_val: i32): BucketBounds;
    fn snapshot(alloc: std.mem.Allocator): !NativeHistogramSnapshot;
}

export class Quantile {
    value: f64,
    label: []u8,
    fn init(alloc: std.mem.Allocator, q: f64): !Quantile;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !Quantile;
}

export fn parseQuantiles(alloc: std.mem.Allocator, values: &[]f64): ![]Quantile;
export fn defaultQuantiles(alloc: std.mem.Allocator): ![]Quantile;
export class HistogramBucket {
    upper_bound: f64,
    count: u64,
}

export class ClassicHistogram {
    alloc: std.mem.Allocator,
    bounds: []f64,
    counts: []u64,
    total_count: u64,
    total_sum: f64,
    fn new(alloc: std.mem.Allocator, bounds_in: &[]f64): !ClassicHistogram;
    fn deinit(_: auto);
    fn clone(alloc: std.mem.Allocator): !ClassicHistogram;
    fn record(_: auto, value: f64);
    fn recordMany(_: auto, values: &[]f64);
    fn count(): u64;
    fn sum(): f64;
    fn buckets(alloc: std.mem.Allocator): ![]HistogramBucket;
}

export class RollingSummary {
    alloc: std.mem.Allocator,
    bucket_count: u32,
    bucket_duration_ns: u64,
    buckets: []std.ArrayList(f64),
    head: usize,
    last_rotate_ns: u64,
    total_count: u64,
    total_sum: f64,
    fn new(alloc: std.mem.Allocator, bucket_count: u32, bucket_duration_ns: u64): !RollingSummary;
    fn deinit(_: auto);
    fn clone(alloc: std.mem.Allocator): !RollingSummary;
    fn add(_: auto, value: f64, now_ns: u64): !void;
    fn maybeRotate(_: auto, now_ns: u64);
    fn count(): u64;
    fn sum(): f64;
    fn snapshotSorted(alloc: std.mem.Allocator): ![]f64;
    fn quantileFromSorted(sorted: &[]f64, q: f64): f64?;
}

export class SummaryDistribution {
    summary: RollingSummary,
    quantiles: []Quantile,
    alloc: std.mem.Allocator,
    fn deinit(_: auto);
    fn clone(alloc: std.mem.Allocator): !SummaryDistribution;
}

export class TimestampedSample {
    value: f64,
    timestamp_ns: u64,
}

export class BucketOverride {
    matcher: Matcher,
    buckets: []f64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class NativeHistogramOverride {
    matcher: Matcher,
    config: NativeHistogramConfig,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class DistributionBuilder {
    alloc: std.mem.Allocator,
    quantiles: []Quantile,
    global_buckets: ([]f64)?,
    bucket_duration_ns: u64,
    bucket_count: u32,
    bucket_overrides: std.ArrayList(BucketOverride),
    native_histogram_overrides: std.ArrayList(NativeHistogramOverride),
    fn init(alloc: std.mem.Allocator): !DistributionBuilder;
    fn deinit(_: auto);
    fn setQuantiles(_: auto, values: &[]f64): !void;
    fn setGlobalBuckets(_: auto, values: &[]f64): !void;
    fn setBucketDurationNs(_: auto, duration_ns: u64): !void;
    fn setBucketCount(_: auto, count: u32): !void;
    fn addBucketOverride(_: auto, matcher: Matcher, buckets: &[]f64): !void;
    fn addNativeHistogramOverride(_: auto, matcher: Matcher, cfg: NativeHistogramConfig): !void;
    fn getDistribution(alloc: std.mem.Allocator, name: &[]u8): !Distribution;
}

export class CounterEntry {
    name: []u8,
    labels: LabelSet,
    canonical_key: []u8,
    value: u64,
    generation: u64,
    last_seen_gen: u64,
    last_updated_ns: u64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class GaugeEntry {
    name: []u8,
    labels: LabelSet,
    canonical_key: []u8,
    value: f64,
    generation: u64,
    last_seen_gen: u64,
    last_updated_ns: u64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class HistogramEntry {
    name: []u8,
    labels: LabelSet,
    canonical_key: []u8,
    pending_samples: std.ArrayList(TimestampedSample),
    generation: u64,
    last_seen_gen: u64,
    last_updated_ns: u64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class GenerationalRegistry {
    mutex: Mutex,
    counters: std.ArrayList(CounterEntry),
    gauges: std.ArrayList(GaugeEntry),
    histograms: std.ArrayList(HistogramEntry),
    idle_timeout_ns: u64?,
    recency_mask: MetricKindMask,
    alloc: std.mem.Allocator,
    fn init(alloc: std.mem.Allocator): GenerationalRegistry;
    fn deinit(_: auto);
    fn incrementCounter(_: auto, name: &[]u8, labels: &LabelSet, delta: u64, now_ns: u64): !void;
    fn absoluteCounter(_: auto, name: &[]u8, labels: &LabelSet, val: u64, now_ns: u64): !void;
    fn setGauge(_: auto, name: &[]u8, labels: &LabelSet, val: f64, now_ns: u64): !void;
    fn incrementGauge(_: auto, name: &[]u8, labels: &LabelSet, delta: f64, now_ns: u64): !void;
    fn recordHistogram(_: auto, name: &[]u8, labels: &LabelSet, val: f64, now_ns: u64): !void;
    fn evictIdle(_: auto, now_ns: u64): usize;
    fn lock(_: auto);
    fn unlock(_: auto);
}

export fn writeVarint(alloc: std.mem.Allocator, buf: &mut std.ArrayList(u8), val_in: u64): !void;
export fn writeSint64(alloc: std.mem.Allocator, buf: &mut std.ArrayList(u8), val: i64): !void;
export fn writeSint32(alloc: std.mem.Allocator, buf: &mut std.ArrayList(u8), val: i32): !void;
export fn writeTag(alloc: std.mem.Allocator, buf: &mut std.ArrayList(u8), field_num: u32, wire_type: u32): !void;
export fn writeDoubleField(alloc: std.mem.Allocator, buf: &mut std.ArrayList(u8), field_num: u32, val: f64): !void;
export fn writeUint64Field(alloc: std.mem.Allocator, buf: &mut std.ArrayList(u8), field_num: u32, val: u64): !void;
export fn writeSint32Field(alloc: std.mem.Allocator, buf: &mut std.ArrayList(u8), field_num: u32, val: i32): !void;
export fn writeSint64Field(alloc: std.mem.Allocator, buf: &mut std.ArrayList(u8), field_num: u32, val: i64): !void;
export fn writeBytesField(alloc: std.mem.Allocator, buf: &mut std.ArrayList(u8), field_num: u32, data: &[]u8): !void;
export fn appendLengthDelimitedMessage(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), msg: &[]u8): !void;
export fn encodeLabelPairs(alloc: std.mem.Allocator, metric_buf: &mut std.ArrayList(u8), labels: &LabelSet): !void;
export fn encodeCounterMetric(alloc: std.mem.Allocator, labels: &LabelSet, val: u64): ![]u8;
export fn encodeGaugeMetric(alloc: std.mem.Allocator, labels: &LabelSet, val: f64): ![]u8;
export fn encodeDistributionMetric(alloc: std.mem.Allocator, labels: &LabelSet, dist: &Distribution): ![]u8;
export fn writeMetricFamily(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), name: &[]u8, help: (&[]u8)?, metric_type: u64, encoded_metrics: &[]&[]u8): !void;
export class DistributionSeries {
    name: []u8,
    labels: LabelSet,
    canonical_key: []u8,
    dist: Distribution,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class PrometheusRecorder {
    alloc: std.mem.Allocator,
    registry: GenerationalRegistry,
    dist_builder: DistributionBuilder,
    dist_mutex: Mutex,
    distributions: std.ArrayList(DistributionSeries),
    desc_mutex: Mutex,
    descriptions: std.ArrayList(DescriptionEntry),
    global_labels: std.ArrayList(OwnedLabel),
    enable_unit_suffix: bool,
    counter_suffix: (&[]u8)?,
    fn init(alloc: std.mem.Allocator): !PrometheusRecorder;
    fn deinit(_: auto);
    fn addGlobalLabel(_: auto, key: &[]u8, value: &[]u8): !void;
    fn describeMetric(_: auto, name: &[]u8, unit: Unit?, description: &[]u8): !void;
    fn describeCounter(_: auto, name: &[]u8, unit: Unit?, description: &[]u8): !void;
    fn describeGauge(_: auto, name: &[]u8, unit: Unit?, description: &[]u8): !void;
    fn describeHistogram(_: auto, name: &[]u8, unit: Unit?, description: &[]u8): !void;
    fn lookupDescription(_: auto, sanitized_name: &[]u8): DescriptionEntry?;
    fn incrementCounter(_: auto, key: Key, delta: u64, now_ns: u64): !void;
    fn absoluteCounter(_: auto, key: Key, val: u64, now_ns: u64): !void;
    fn setGauge(_: auto, key: Key, val: f64, now_ns: u64): !void;
    fn incrementGauge(_: auto, key: Key, delta: f64, now_ns: u64): !void;
    fn decrementGauge(_: auto, key: Key, delta: f64, now_ns: u64): !void;
    fn recordHistogram(_: auto, key: Key, val: f64, now_ns: u64): !void;
    fn runUpkeep(_: auto, now_ns: u64): !void;
    fn drainHistograms(_: auto): !void;
    fn render(_: auto, alloc: std.mem.Allocator): ![]u8;
    fn renderProtobuf(_: auto, alloc: std.mem.Allocator): ![]u8;
    fn handle(_: auto): PrometheusHandle;
}

export class PrometheusHandle {
    recorder: &mut PrometheusRecorder,
    fn render(alloc: std.mem.Allocator): ![]u8;
    fn renderProtobuf(alloc: std.mem.Allocator): ![]u8;
    fn runUpkeep(now_ns: u64): !void;
}

export class IpCidr {
    network: u32,
    prefix_len: u8,
    fn parse(s: &[]u8): !IpCidr;
    fn contains(ip: u32): bool;
    fn containsStr(ip_str: &[]u8): bool;
}

export fn parseIpv4(s: &[]u8): !u32;
export fn negotiateAcceptFormat(accept_header: (&[]u8)?): ScrapeFormat;
export class HttpScrapeRequest {
    method: &[]u8,
    path: &[]u8,
    remote_ip: &[]u8,
    accept: (&[]u8)?,
}

export class HttpScrapeResponse {
    status: u16,
    content_type: &[]u8,
    body: []u8,
    alloc: std.mem.Allocator,
    fn deinit(_: auto);
    fn toHttp1(alloc: std.mem.Allocator): ![]u8;
}

export class HttpExporterHandler {
    listen_host: []u8,
    listen_port: u16,
    allowed_addresses: std.ArrayList(IpCidr),
    alloc: std.mem.Allocator,
    fn init(alloc: std.mem.Allocator, host: &[]u8, port: u16): !HttpExporterHandler;
    fn deinit(_: auto);
    fn addAllowedCidr(_: auto, cidr_str: &[]u8): !void;
    fn isAddressAllowed(remote_ip: &[]u8): bool;
    fn handleScrape(alloc: std.mem.Allocator, recorder: &mut PrometheusRecorder, req: HttpScrapeRequest): !HttpScrapeResponse;
}

export class ParsedEndpoint {
    scheme: &[]u8,
    host: &[]u8,
    path: &[]u8,
}

export fn parsePushEndpoint(endpoint: &[]u8): !ParsedEndpoint;
export class PushGatewayConfig {
    endpoint: []u8,
    interval_ms: u64,
    username: ([]u8)?,
    password: ([]u8)?,
    use_http_post: bool,
    timeout_ms: u64,
    alloc: std.mem.Allocator,
    fn init(alloc: std.mem.Allocator, endpoint: &[]u8, interval_ms: u64, username: (&[]u8)?, password: (&[]u8)?, use_http_post: bool): !PushGatewayConfig;
    fn deinit(_: auto);
    fn buildPushRequest(alloc: std.mem.Allocator, recorder: &mut PrometheusRecorder): ![]u8;
}

export class PrometheusBuilder {
    alloc: std.mem.Allocator,
    mode: ExporterMode,
    listen_host: []u8,
    listen_port: u16,
    allowed_addresses: std.ArrayList(IpCidr),
    push_config: PushGatewayConfig?,
    quantiles: ([]f64)?,
    global_buckets: ([]f64)?,
    bucket_duration_ns: u64?,
    bucket_count: u32?,
    bucket_overrides: std.ArrayList(BucketOverride),
    native_histogram_overrides: std.ArrayList(NativeHistogramOverride),
    idle_timeout_ns: u64?,
    recency_mask: MetricKindMask,
    upkeep_timeout_ns: u64,
    global_labels: std.ArrayList(OwnedLabel),
    enable_recommended_naming: bool,
    enable_unit_suffix_flag: bool,
    fn new(alloc: std.mem.Allocator): !PrometheusBuilder;
    fn deinit(_: auto);
    fn withHttpListener(_: auto, host: &[]u8, port: u16): !&mut PrometheusBuilder;
    fn addAllowedAddress(_: auto, cidr_str: &[]u8): !&mut PrometheusBuilder;
    fn withPushGateway(_: auto, endpoint: &[]u8, interval_ms: u64, username: (&[]u8)?, password: (&[]u8)?, use_http_post: bool): !&mut PrometheusBuilder;
    fn setQuantiles(_: auto, quantiles: &[]f64): !&mut PrometheusBuilder;
    fn setBuckets(_: auto, buckets: &[]f64): !&mut PrometheusBuilder;
    fn setBucketsForMetric(_: auto, matcher: Matcher, buckets: &[]f64): !&mut PrometheusBuilder;
    fn setNativeHistogramForMetric(_: auto, matcher: Matcher, config: NativeHistogramConfig): !&mut PrometheusBuilder;
    fn setBucketDurationNs(_: auto, duration_ns: u64): !&mut PrometheusBuilder;
    fn setBucketCount(_: auto, count: u32): !&mut PrometheusBuilder;
    fn idleTimeout(_: auto, mask: MetricKindMask, timeout_ns: u64?): &mut PrometheusBuilder;
    fn upkeepTimeoutNs(_: auto, timeout_ns: u64): &mut PrometheusBuilder;
    fn addGlobalLabel(_: auto, key: &[]u8, value: &[]u8): !&mut PrometheusBuilder;
    fn withRecommendedNaming(_: auto, enabled: bool): &mut PrometheusBuilder;
    fn enableUnitSuffix(_: auto, enabled: bool): &mut PrometheusBuilder;
    fn buildRecorder(alloc: std.mem.Allocator): !PrometheusRecorder;
    fn buildHttpHandler(alloc: std.mem.Allocator): !HttpExporterHandler;
    fn buildPushRequest(alloc: std.mem.Allocator, recorder: &mut PrometheusRecorder): ![]u8;
}

