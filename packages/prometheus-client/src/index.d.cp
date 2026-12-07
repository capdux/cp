// Type definitions for CP

import { BuildInfo, CollectFn, Collector, ExpositionFormat, ExpositionPayload, ProcessMetricsSnapshot, encodeForAcceptHeader, negotiateExpositionFormat } from "./collector.cp";
import { ConstCounter, ConstFloatCounter, Counter, CounterWithExemplar, FloatCounter } from "./counter.cp";
import { DescriptorEncoder, LabelSetEncoder, MetricEncoder, ValidationMode, appendQuotedIdentifier, needsQuotingLabelName, needsQuotingMetricName, validateLabelName, validateMetricName } from "./encoding.cp";
import { Exemplar, Info, Quantile, StateEntry, StateSet, Summary } from "./exemplar.cp";
import { CounterFamily, CounterFamilyEntry, FloatCounterFamily, FloatCounterFamilyEntry, FloatGaugeFamily, FloatGaugeFamilyEntry, GaugeFamily, GaugeFamilyEntry, HistogramFamily, HistogramFamilyEntry } from "./family.cp";
import { ConstFloatGauge, ConstGauge, FloatGauge, Gauge, GaugeGuard, UnsignedGauge } from "./gauge.cp";
import { BucketEntry, BucketSpan, DEFAULT_BUCKETS, Histogram, HistogramSnapshot, NativeBucket, NativeHistogram, NativeHistogramConfig, NativeSideEncoding, exponentialBuckets, exponentialBucketsRange, linearBuckets, nativeBucketIndex, nativeBucketUpperBound } from "./histogram.cp";
import { ParsedDocument, ParsedFamily, ParsedSample, ProtoReader, ProtoTag, countPrometheusProtoFrames, extractOpenMetricsProtoFamilyNames, parseTextExposition } from "./parser.cp";
import { ProtoWriter, WIRE_BYTES, WIRE_FIXED64, WIRE_VARINT, encodeOpenMetricsProtobuf, encodePrometheusProtobuf } from "./protobuf_encoder.cp";
import { MetricRef, RegisteredMetric, Registry } from "./registry.cp";
import { TextFormat, encodeOpenMetricsText, encodePrometheusText, encodeRegistryText } from "./text_encoder.cp";
import { GaugeTimer, HistogramTimer, LabelMatchOp, LabelMatcher, NativeHistogramTimer, RateSample, computeCounterRate, histogramQuantile, matchesAll, selectSamples } from "./timer.cp";
import { Descriptor, LabelPair, LabelSet, MetricType, OPENMETRICS_PROTOBUF_CONTENT_TYPE, OPENMETRICS_TEXT_CONTENT_TYPE, OwnedLabelPair, PROMETHEUS_PROTOBUF_CONTENT_TYPE, PROMETHEUS_TEXT_CONTENT_TYPE, PrometheusError, Timestamp, Unit, appendEscapedHelp, appendEscapedLabelValue, appendFloatText, appendI64Text, appendU64Text, hashLabelSlice, isValidLegacyLabelName, isValidLegacyMetricName } from "./types.cp";
export fn encode(alloc: std.mem.Allocator, registry: &Registry): []u8 ! PrometheusError;
