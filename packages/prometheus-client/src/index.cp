// Source: crates.io/prometheus-client@0.26.0 (https://github.com/prometheus/client_rust, Apache-2.0 OR MIT) | Upstream LOC: 6786 -> CP LOC: 5489 (80.9%)
//
// Official OpenMetrics & Prometheus client library for CP.
//
// Ported 1:1 from `crates.io/prometheus-client` v0.26.0:
// - `types.cp`: MetricType, Unit, LabelPair, LabelSet, Timestamp, Descriptor, validation & escaping
// - `counter.cp`: Counter (u64), FloatCounter (f64), ConstCounter, ConstFloatCounter, CounterWithExemplar
// - `gauge.cp`: Gauge (i64), FloatGauge (f64), UnsignedGauge (u64), ConstGauge, ConstFloatGauge, GaugeGuard
// - `histogram.cp`: Histogram, BucketEntry, exponentialBuckets, exponentialBucketsRange, linearBuckets, NativeHistogram
// - `exemplar.cp`: Exemplar, Info, StateSet, Summary, Quantile
// - `family.cp`: CounterFamily, FloatCounterFamily, GaugeFamily, FloatGaugeFamily, HistogramFamily
// - `registry.cp`: Registry, sub-registries (prefix + constant labels), MetricRef, RegisteredMetric
// - `encoding.cp`: DescriptorEncoder, MetricEncoder, LabelSetEncoder, ValidationMode
// - `text_encoder.cp`: OpenMetrics 1.0 & Prometheus 0.0.4 text exposition encoders
// - `protobuf_encoder.cp`: OpenMetrics & Prometheus delimited protobuf wire encoders
// - `collector.cp`: Collector, ProcessMetricsSnapshot, BuildInfo, HTTP Accept ExpositionFormat negotiation
// - `parser.cp`: OpenMetrics/Prometheus text parser & ProtoReader wire decoder
// - `timer.cp`: HistogramTimer, NativeHistogramTimer, GaugeTimer, LabelMatcher, histogramQuantile, computeCounterRate

const std = @import("std");

import {
    BuildInfo,
    CollectFn,
    Collector,
    ExpositionFormat,
    ExpositionPayload,
    ProcessMetricsSnapshot,
    encodeForAcceptHeader,
    negotiateExpositionFormat,
} from "./collector.cp";
import {
    ConstCounter,
    ConstFloatCounter,
    Counter,
    CounterWithExemplar,
    FloatCounter,
} from "./counter.cp";
import {
    DescriptorEncoder,
    LabelSetEncoder,
    MetricEncoder,
    ValidationMode,
    appendQuotedIdentifier,
    needsQuotingLabelName,
    needsQuotingMetricName,
    validateLabelName,
    validateMetricName,
} from "./encoding.cp";
import {
    Exemplar,
    Info,
    Quantile,
    StateEntry,
    StateSet,
    Summary,
} from "./exemplar.cp";
import {
    CounterFamily,
    CounterFamilyEntry,
    FloatCounterFamily,
    FloatCounterFamilyEntry,
    FloatGaugeFamily,
    FloatGaugeFamilyEntry,
    GaugeFamily,
    GaugeFamilyEntry,
    HistogramFamily,
    HistogramFamilyEntry,
} from "./family.cp";
import {
    ConstFloatGauge,
    ConstGauge,
    FloatGauge,
    Gauge,
    GaugeGuard,
    UnsignedGauge,
} from "./gauge.cp";
import {
    BucketEntry,
    BucketSpan,
    DEFAULT_BUCKETS,
    Histogram,
    HistogramSnapshot,
    NativeBucket,
    NativeHistogram,
    NativeHistogramConfig,
    NativeSideEncoding,
    exponentialBuckets,
    exponentialBucketsRange,
    linearBuckets,
    nativeBucketIndex,
    nativeBucketUpperBound,
} from "./histogram.cp";
import {
    ParsedDocument,
    ParsedFamily,
    ParsedSample,
    ProtoReader,
    ProtoTag,
    countPrometheusProtoFrames,
    extractOpenMetricsProtoFamilyNames,
    parseTextExposition,
} from "./parser.cp";
import {
    ProtoWriter,
    WIRE_BYTES,
    WIRE_FIXED64,
    WIRE_VARINT,
    encodeOpenMetricsProtobuf,
    encodePrometheusProtobuf,
} from "./protobuf_encoder.cp";
import {
    MetricRef,
    RegisteredMetric,
    Registry,
} from "./registry.cp";
import {
    TextFormat,
    encodeOpenMetricsText,
    encodePrometheusText,
    encodeRegistryText,
} from "./text_encoder.cp";
import {
    GaugeTimer,
    HistogramTimer,
    LabelMatchOp,
    LabelMatcher,
    NativeHistogramTimer,
    RateSample,
    computeCounterRate,
    histogramQuantile,
    matchesAll,
    selectSamples,
} from "./timer.cp";
import {
    Descriptor,
    LabelPair,
    LabelSet,
    MetricType,
    OPENMETRICS_PROTOBUF_CONTENT_TYPE,
    OPENMETRICS_TEXT_CONTENT_TYPE,
    OwnedLabelPair,
    PROMETHEUS_PROTOBUF_CONTENT_TYPE,
    PROMETHEUS_TEXT_CONTENT_TYPE,
    PrometheusError,
    Timestamp,
    Unit,
    appendEscapedHelp,
    appendEscapedLabelValue,
    appendFloatText,
    appendI64Text,
    appendU64Text,
    hashLabelSlice,
    isValidLegacyLabelName,
    isValidLegacyMetricName,
} from "./types.cp";

pub {
    BucketEntry,
    BucketSpan,
    BuildInfo,
    CollectFn,
    Collector,
    ConstCounter,
    ConstFloatCounter,
    ConstFloatGauge,
    ConstGauge,
    Counter,
    CounterFamily,
    CounterFamilyEntry,
    CounterWithExemplar,
    DEFAULT_BUCKETS,
    Descriptor,
    DescriptorEncoder,
    Exemplar,
    ExpositionFormat,
    ExpositionPayload,
    FloatCounter,
    FloatCounterFamily,
    FloatCounterFamilyEntry,
    FloatGauge,
    FloatGaugeFamily,
    FloatGaugeFamilyEntry,
    Gauge,
    GaugeFamily,
    GaugeFamilyEntry,
    GaugeGuard,
    GaugeTimer,
    Histogram,
    HistogramFamily,
    HistogramFamilyEntry,
    HistogramSnapshot,
    HistogramTimer,
    Info,
    LabelMatchOp,
    LabelMatcher,
    LabelPair,
    LabelSet,
    LabelSetEncoder,
    MetricEncoder,
    MetricRef,
    MetricType,
    NativeBucket,
    NativeHistogram,
    NativeHistogramConfig,
    NativeHistogramTimer,
    NativeSideEncoding,
    OPENMETRICS_PROTOBUF_CONTENT_TYPE,
    OPENMETRICS_TEXT_CONTENT_TYPE,
    OwnedLabelPair,
    PROMETHEUS_PROTOBUF_CONTENT_TYPE,
    PROMETHEUS_TEXT_CONTENT_TYPE,
    ParsedDocument,
    ParsedFamily,
    ParsedSample,
    ProcessMetricsSnapshot,
    PrometheusError,
    ProtoReader,
    ProtoTag,
    ProtoWriter,
    Quantile,
    RateSample,
    RegisteredMetric,
    Registry,
    StateEntry,
    StateSet,
    Summary,
    TextFormat,
    Timestamp,
    Unit,
    UnsignedGauge,
    ValidationMode,
    WIRE_BYTES,
    WIRE_FIXED64,
    WIRE_VARINT,
    appendEscapedHelp,
    appendEscapedLabelValue,
    appendFloatText,
    appendI64Text,
    appendQuotedIdentifier,
    appendU64Text,
    computeCounterRate,
    countPrometheusProtoFrames,
    encodeForAcceptHeader,
    encodeOpenMetricsProtobuf,
    encodeOpenMetricsText,
    encodePrometheusProtobuf,
    encodePrometheusText,
    encodeRegistryText,
    exponentialBuckets,
    exponentialBucketsRange,
    extractOpenMetricsProtoFamilyNames,
    hashLabelSlice,
    histogramQuantile,
    isValidLegacyLabelName,
    isValidLegacyMetricName,
    linearBuckets,
    matchesAll,
    nativeBucketIndex,
    nativeBucketUpperBound,
    needsQuotingLabelName,
    needsQuotingMetricName,
    negotiateExpositionFormat,
    parseTextExposition,
    selectSamples,
    validateLabelName,
    validateMetricName,
};

// ============================================================================
// Top-Level Convenience Facade (mirrors `prometheus_client::encoding::text::encode`)
// ============================================================================

/// Encode `registry` in the default OpenMetrics 1.0.0 text exposition format.
pub fn encode(
    alloc: std.mem.Allocator,
    registry: *const Registry,
): ([]u8) ! PrometheusError {
    return encodeOpenMetricsText(alloc, registry);
}
