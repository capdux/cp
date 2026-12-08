// Source: crates.io/metrics-exporter-prometheus@0.19.0 (https://github.com/metrics-rs/metrics, MIT AND Apache-2.0) | Upstream LOC: 3875 -> CP LOC: 3123 (80.6%)
//
// Prometheus metrics exporter & recorder in pure CP.
// Supports counters, gauges, classic histograms, rolling summaries, Prometheus native histograms
// (exponential buckets with automatic downscaling), text 0.0.4 & length-delimited protobuf rendering,
// HTTP scrape handler with CIDR allowlisting & Accept negotiation, and Push Gateway client.

export {
    BuildError,
    Unit,
    MetricKindMask,
    Label,
    OwnedLabel,
    Key,
    Matcher,
    LabelSet,
    DescriptionEntry,
} from "./common.cp";

export {
    validMetricNameStartChar,
    validMetricNameChar,
    validLabelKeyStartChar,
    validLabelKeyChar,
    sanitizeMetricName,
    sanitizeLabelKey,
    sanitizeLabelValue,
    sanitizeDescription,
    appendMetricName,
    writeHelpLine,
    writeTypeLine,
    formatPrometheusFloat,
    writeMetricLineU64,
    writeMetricLineF64,
} from "./formatting.cp";

export {
    MIN_SCHEMA,
    MAX_SCHEMA,
    DEFAULT_ZERO_THRESHOLD,
    DEFAULT_MAX_BUCKETS,
    FrexpResult,
    frexp,
    computeBucketIndex,
    NativeHistogramConfig,
    BucketSpan,
    BucketEntry,
    NativeHistogramSnapshot,
    NativeHistogram,
} from "./native_histogram.cp";

export {
    DEFAULT_SUMMARY_BUCKET_COUNT,
    DEFAULT_SUMMARY_BUCKET_DURATION_NS,
    Quantile,
    parseQuantiles,
    defaultQuantiles,
    HistogramBucket,
    ClassicHistogram,
    RollingSummary,
    SummaryDistribution,
    TimestampedSample,
    Distribution,
    BucketOverride,
    NativeHistogramOverride,
    DistributionBuilder,
} from "./distribution.cp";

export {
    CounterEntry,
    GaugeEntry,
    HistogramEntry,
    GenerationalRegistry,
} from "./registry.cp";

export {
    PROTOBUF_CONTENT_TYPE,
    TEXT_CONTENT_TYPE,
    PB_TYPE_COUNTER,
    PB_TYPE_GAUGE,
    PB_TYPE_SUMMARY,
    PB_TYPE_HISTOGRAM,
    writeVarint,
    writeSint64,
    writeSint32,
    writeTag,
    writeDoubleField,
    writeUint64Field,
    writeSint32Field,
    writeSint64Field,
    writeBytesField,
    appendLengthDelimitedMessage,
    encodeLabelPairs,
    encodeCounterMetric,
    encodeGaugeMetric,
    encodeDistributionMetric,
    writeMetricFamily,
} from "./protobuf.cp";

export {
    DistributionSeries,
    PrometheusRecorder,
    PrometheusHandle,
} from "./recorder.cp";

export {
    IpCidr,
    parseIpv4,
    ScrapeFormat,
    negotiateAcceptFormat,
    HttpScrapeRequest,
    HttpScrapeResponse,
    HttpExporterHandler,
} from "./exporter/http_listener.cp";

export {
    ParsedEndpoint,
    parsePushEndpoint,
    PushGatewayConfig,
} from "./exporter/push_gateway.cp";

export {
    ExporterMode,
    PrometheusBuilder,
} from "./exporter/builder.cp";
