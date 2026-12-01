// Source: cp/lib/obs/index.cp (Unified Exports for cap:obs)
// Unified Public Exports for Observability, OpenMetrics, SIEM/Access Logs, Static Analysis/CI Reports, eBPF BTF & LLM Eval Metrics (cap:obs & cap.obs)

// --- OpenMetrics / Prometheus Exposition Format ---

export {
    isValidMetricName,
    isValidLabelName,
    scalarOmFindNeedEscape,
    simdOmFindNeedEscape,
    MetricType,
    Label,
    Sample,
    MetricFamily,
    MetricsDocument,
    parse,
} from "./openmetrics.cp";

// --- SIEM & HTTP Access Log Parsers (CEF, LEEF, NCSA CLF) ---

export {
    CEF_PREFIX,
    CefEvent,
    CefExtPair,
    CefExtIter,
    isCef,
    parseCefLine,
    findCefExt,
    unescapeCefHeader,
    unescapeCefExtValue,
    formatCefHeader,
} from "./cef.cp";

export {
    LEEF_PREFIX,
    LEEF_DEFAULT_DELIM,
    LeefEvent,
    LeefAttr,
    LeefAttrIter,
    isLeef,
    parseLeefLine,
    findLeefAttr,
    formatLeefHeader,
} from "./leef.cp";

export {
    ClfEntry,
    ClfStats,
    ClfIter,
    isClf,
    parseClfLine,
    summarizeClf,
} from "./clf.cp";

// --- Static Analysis, CI Test Reports & LLM Eval Metrics (SARIF, JUnit, TAP, Eval) ---

export {
    SarifLevel,
    SarifHeader,
    SarifRun,
    SarifResult,
    SarifStats,
    SarifRunIter,
    SarifResultIter,
    isSarif,
    parseSarifHeader,
    summarizeSarif,
} from "./sarif.cp";

export {
    JunitOutcome,
    JunitSuite,
    JunitCase,
    JunitSummary,
    JunitSuiteIter,
    JunitCaseIter,
    isJunitXml,
    summarizeJunit,
} from "./junit.cp";

export {
    TapEventKind,
    TapDirective,
    TapEvent,
    TapSummary,
    TapIter,
    summarizeTap,
} from "./tap.cp";

export {
    EvalError,
    MatchMode,
    EvalScorer,
} from "./evalMetrics.cp";

export {
    EvalCase,
    EvalSummary,
    RegressionDiff,
    EvalReport,
} from "./evalSuite.cp";

// --- Kernel eBPF BTF Type Graph Inspector ---

export {
    BTF_MAGIC,
    BTF_VERSION,
    BTF_HEADER_SIZE,
    BTF_TYPE_HEADER_SIZE,
    KIND_UNKN,
    KIND_INT,
    KIND_PTR,
    KIND_ARRAY,
    KIND_STRUCT,
    KIND_UNION,
    KIND_ENUM,
    KIND_FWD,
    KIND_TYPEDEF,
    KIND_VOLATILE,
    KIND_CONST,
    KIND_RESTRICT,
    KIND_FUNC,
    KIND_FUNC_PROTO,
    KIND_VAR,
    KIND_DATASEC,
    KIND_FLOAT,
    KIND_DECL_TAG,
    KIND_TYPE_TAG,
    KIND_ENUM64,
    INT_SIGNED,
    INT_CHAR,
    INT_BOOL,
    BtfHeader,
    BtfType,
    BtfIntInfo,
    BtfArray,
    BtfMember,
    BtfTypeIter,
    BtfSection,
    isBtf,
    parseBtf,
    parseBtfInt,
    parseBtfArray,
    btfMemberAt,
} from "./btf.cp";

// --- Zero-Alloc OTLP Span Exporter & Logarithmic Latency Histogram ---

export {
    HISTOGRAM_BUCKET_COUNT,
    LatencyBucketHistogram,
    OtlpSpanRecord,
    OtlpSpanBatch,
} from "./telemetry.cp";

// --- Zero-Alloc Structured Logger (JSONL / Logfmt + Trace Correlation) ---

export {
    OBS_LOG_MAX_FIELDS,
    ObsLogLevel,
    ObsLogFieldKind,
    ObsLogField,
    ObsLogRecord,
    ObsLogFormat,
    ObsLoggerConfig,
    ObsLoggerStats,
    ObsStructuredLogger,
} from "./structLog.cp";

// --- Zero-Alloc Online Welford/EWMA Anomaly Detector & Alert Cooldown Controller ---

export {
    AnomalyConfig,
    AnomalySeverity,
    AnomalyEval,
    AnomalyDetectorStats,
    OnlineAnomalyDetector,
} from "./anomaly.cp";

// --- Zero-Alloc HDR Log-Linear High-Dynamic-Range Latency Histogram ---

export {
    HDR_SUB_BUCKETS,
    HDR_NUM_SCALES,
    HDR_TOTAL_BUCKETS,
    HDR_MAX_SUPPORTED_VALUE,
    scalarHdrMergeBuckets,
    simdHdrMergeBuckets,
    scalarHdrSumBuckets,
    simdHdrSumBuckets,
    HdrQuantileSummary,
    HdrHistogram,
} from "./hdrHist.cp";

// --- Zero-Alloc OpenTelemetry Tail-Based Trace Sampler ---

export {
    TAIL_SAMPLER_MAX_TRACES,
    TailSampleReason,
    TailSamplerConfig,
    ActiveTraceSlot,
    TailSampleDecision,
    TailSamplerStats,
    TailTraceSampler,
} from "./traceSample.cp";

// --- Zero-Alloc Google SRE Multi-Window Multi-Burn-Rate SLO Monitor ---

export {
    SLO_RING_MINUTES,
    SloAlertSeverity,
    SloBurnConfig,
    SloWindowMetrics,
    SloBurnEvaluation,
    SloBurnMonitor,
} from "./sloBurn.cp";

// --- Zero-Alloc OpenTelemetry / Prometheus Histogram Exemplar Reservoir ---

export {
    EXEMPLAR_MAX_BOUNDS,
    EXEMPLAR_MAX_BUCKETS,
    EXEMPLAR_MAX_RESERVOIR_SLOTS,
    EXEMPLAR_FLAG_SAMPLED,
    ExemplarStrategy,
    ExemplarRecord,
    ExemplarBucketSummary,
    ExemplarReservoirStats,
    formatExemplarOpenMetrics,
    AlignedHistogramExemplarReservoir,
} from "./exemplar.cp";

// --- Zero-Alloc Prometheus / OpenTelemetry High-Cardinality Guard & __overflow__ Rollup ---

export {
    CARD_MAX_METRICS,
    CARD_MAX_SERIES,
    CARD_HLL_REGISTERS,
    CARD_OVERFLOW_LABEL,
    CardinalityOverflowPolicy,
    CardinalityDecision,
    MetricQuotaConfig,
    MetricCardinalitySnapshot,
    CardinalityGuardStats,
    fnv1aHash64,
    computeSeriesFingerprint,
    labelValueOrOverflow,
    CardinalityGuard,
} from "./cardinality.cp";

// --- Zero-Alloc Sampling Profiler Stack Aggregator & Brendan Gregg Folded Flamegraph Exporter ---

export {
    FLAME_MAX_SYMBOLS,
    FLAME_SYMBOL_POOL_BYTES,
    FLAME_MAX_STACKS,
    FLAME_MAX_DEPTH,
    FlameRecordStatus,
    FlameSymbolEntry,
    FlameStackEntry,
    FlameHotspot,
    FlameHotspotDiff,
    FlameFoldStats,
    FlameFoldProfiler,
    diffHotspots,
} from "./flameFold.cp";

// --- Zero-Alloc Distributed Tracing Flight Recorder / Ring Span Buffer ---

export {
    RING_TRACE_CAPACITY,
    RING_TRACE_FROZEN_CAPACITY,
    RING_TRACE_OP_MAX_LEN,
    RING_TRACE_TAG_MAX_LEN,
    RingSpanStatus,
    RingFreezeReason,
    RingSpan,
    SpanSelfTime,
    TraceAnalysis,
    RingTraceStats,
    RingTraceRecorder,
    analyzeTraceSpans,
    formatTraceSummary,
    formatChromeTraceEvent,
} from "./ringTrace.cp";

// --- Zero-Alloc Adaptive Structured Log Sampler & Storm Suppressor ---

export {
    LOG_SAMPLER_MAX_BUCKETS,
    LOG_SAMPLER_MAX_SUMMARIES,
    logSignatureHash,
    LogSampleLevel,
    LogSampleVerdict,
    LogSamplerConfig,
    LogSampleDecision,
    LogSuppressionSummary,
    LogSamplerStats,
    AdaptiveLogSampler,
} from "./logSample.cp";

// --- Zero-Alloc Prometheus-Style Alert Rules Evaluator & `for` Hysteresis FSM ---

export {
    ALERT_MAX_RULES,
    ALERT_MAX_SILENCES,
    ALERT_MAX_INHIBITIONS,
    ALERT_NAME_MAX_LEN,
    AlertCompareOp,
    AlertSeverity,
    AlertState,
    AlertNotifyKind,
    AlertSilenceTarget,
    AlertRuleSpec,
    AlertRuleEntry,
    AlertSilence,
    AlertInhibition,
    AlertEvalOutcome,
    FiringAlertSnapshot,
    AlertEngineStats,
    AlertRuleEngine,
} from "./alertRules.cp";

// --- Zero-Alloc Kayenta/Flagger-Style Canary Statistical Gate & Auto-Rollback Judge ---

export {
    CANARY_MAX_METRICS,
    CANARY_NAME_MAX_LEN,
    CANARY_BPS_SCALE,
    CanaryDirection,
    CanaryMetricStatus,
    CanaryVerdict,
    CanaryMetricSpec,
    CanaryMetricResult,
    CanaryGateConfig,
    CanaryJudgeReport,
    evaluateMetricSample,
    formatCanaryVerdict,
    formatCanaryReportJson,
    CanaryGateJudge,
} from "./canaryGate.cp";

// --- Zero-Alloc W3C Baggage Distributed Context Propagation & Redaction Engine ---

export {
    BAGGAGE_MAX_ENTRIES,
    BAGGAGE_SPEC_MAX_MEMBERS,
    BAGGAGE_MAX_HEADER_BYTES,
    BAGGAGE_MAX_MEMBER_BYTES,
    BAGGAGE_MAX_KEY_LEN,
    BAGGAGE_MAX_VALUE_LEN,
    BAGGAGE_MAX_PROPS_LEN,
    BaggageOpStatus,
    BaggageEntry,
    BaggageParseReport,
    BaggageMemberView,
    BaggageMemberIter,
    isValidBaggageKey,
    BaggageContext,
    parseBaggageHeader,
    formatBaggageHeader,
} from "./baggage.cp";

// --- Zero-Alloc W3C Trace Context Level 1/2 (traceparent & tracestate) ---

export {
    TRACEPARENT_HEADER_LEN,
    TRACE_FLAG_SAMPLED,
    TRACE_FLAG_RANDOM,
    TRACESTATE_MAX_ENTRIES,
    TRACESTATE_SPEC_MAX_HEADER_BYTES,
    TRACESTATE_KEY_MAX_LEN,
    TRACESTATE_VAL_MAX_LEN,
    TraceContextError,
    scalarIsLowerHex,
    simdIsLowerHex,
    scalarIsAllZero16,
    simdIsAllZero16,
    scalarHasControlByte,
    simdHasControlByte,
    TraceParent,
    TraceStateEntry,
    isValidTraceStateKey,
    TraceState,
} from "./traceParent.cp";

// === W29-Sync R5: Consolidated W3C TraceContext, LCOV, Crash Handler & Progress Tree ===
export {
    W3cTraceParent,
    W3cTraceStateEntry,
    TraceStateIter,
    findTraceState,
} from "./w3cTraceContext.cp";

export {
    LineHit,
    CoverageThresholds,
    FileCoverage,
    parseLcovRecord,
} from "./lcovReport.cp";

export {
    SignalKind,
    CrashReason,
    StackFrame,
    Breadcrumb,
    MetadataEntry,
    CrashReport,
    CrashReportBuilder,
    signalName,
    signalDescription,
    signalFromCode,
    reasonName,
    reasonSignal,
    reasonAddress,
} from "./crashTypes.cp";

export {
    FixedCrashWriter,
    BreadcrumbIter,
    BreadcrumbRing,
} from "./crashRing.cp";

export {
    formatCrashTextFixed,
    formatCrashText,
    formatCrashJson,
} from "./crashFormat.cp";

export {
    CPU_FEATURES_FORMAT_BUF_CAP,
    X86_BIT_SSE42,
    X86_BIT_POPCNT,
    X86_BIT_AVX,
    X86_BIT_AVX2,
    X86_BIT_AVX512,
    AARCH64_BIT_NEON,
    AARCH64_BIT_FP,
    AARCH64_BIT_AES,
    AARCH64_BIT_CRC32,
    AARCH64_BIT_ATOMICS,
    AARCH64_BIT_SVE,
    CpuFeaturesError,
    CpuArchKind,
    X86CpuFlags,
    Aarch64CpuFlags,
    CpuFeatures,
} from "./cpuFeatures.cp";

export {
    ProgressUnit,
    INVALID_NODE,
    ProgressNode,
    ProgressTree,
} from "./progressTree.cp";

// --- Chrome Trace Event Format Recorder (Perfetto / chrome://tracing) ---
export {
    ChromeTraceError,
    ChromeTracePhase,
    ChromeTraceEvent,
    ChromeTraceRecorder,
} from "./chromeTrace.cp";
