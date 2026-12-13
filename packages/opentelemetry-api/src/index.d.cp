// Type definitions for CP

export class Key {
    name: string,
    fn new(name: string): Key;
    fn asStr(): string;
    fn isEmpty(): bool;
    fn eq(other: Key): bool;
    fn boolVal(v: bool): KeyValue;
    fn i64Val(v: i64): KeyValue;
    fn f64Val(v: f64): KeyValue;
    fn stringVal(v: string): KeyValue;
}

export enum ValueKind {
    Bool,
    I64,
    F64,
    String,
    BoolArray,
    I64Array,
    F64Array,
    StringArray
}

export class Value {
    kind: ValueKind,
    bool_val: bool,
    i64_val: i64,
    f64_val: f64,
    str_val: string,
    bool_arr: &[]bool,
    i64_arr: &[]i64,
    f64_arr: &[]f64,
    str_arr: &[]string,
    fn fromBool(v: bool): Value;
    fn fromI64(v: i64): Value;
    fn fromF64(v: f64): Value;
    fn fromString(v: string): Value;
    fn fromBoolArray(arr: &[]bool): Value;
    fn fromI64Array(arr: &[]i64): Value;
    fn fromF64Array(arr: &[]f64): Value;
    fn fromStringArray(arr: &[]string): Value;
    fn eq(other: Value): bool;
    fn formatAlloc(allocator: std.mem.Allocator): ![]u8;
}

export class KeyValue {
    key: Key,
    value: Value,
    fn new(key: string, value: Value): KeyValue;
    fn str(key: string, value: string): KeyValue;
    fn int(key: string, value: i64): KeyValue;
    fn float(key: string, value: f64): KeyValue;
    fn boolean(key: string, value: bool): KeyValue;
    fn eq(other: KeyValue): bool;
}

export class InstrumentationScope {
    name: string,
    version: string?,
    schema_url: string?,
    attributes: std.ArrayListUnmanaged(KeyValue),
    fn new(name: string): InstrumentationScope;
    fn withVersion(name: string, version: string, schema_url: string?): InstrumentationScope;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addAttribute(_: auto, allocator: std.mem.Allocator, kv: KeyValue): !void;
    fn eq(other: InstrumentationScope): bool;
}

export class AttributeSet {
    items: std.ArrayListUnmanaged(KeyValue),
    fn empty(): AttributeSet;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn set(_: auto, allocator: std.mem.Allocator, kv: KeyValue): !void;
    fn get(key: string): Value?;
    fn remove(_: auto, key: string): bool;
    fn len(): usize;
    fn isEmpty(): bool;
    fn clear(_: auto);
}

export class OrderMapEntry {
    key: Key,
    value: Value,
    hash: u64,
}

export fn hashKeyBytes(s: &[]u8): u64;
export class OrderMap {
    entries: std.ArrayListUnmanaged(OrderMapEntry),
    index: std.StringHashMapUnmanaged(usize),
    fn empty(): OrderMap;
    fn withCapacity(allocator: std.mem.Allocator, cap: usize): !OrderMap;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn len(): usize;
    fn isEmpty(): bool;
    fn clear(_: auto);
    fn containsKey(key: string): bool;
    fn getIndexOf(key: string): usize?;
    fn get(key: string): Value?;
    fn getIndex(idx: usize): OrderMapEntry?;
    fn insert(_: auto, allocator: std.mem.Allocator, key: string, value: Value): !Value?;
    fn swapRemove(_: auto, key: string): Value?;
    fn shiftRemove(_: auto, key: string): Value?;
    fn pop(_: auto): OrderMapEntry?;
    fn moveIndex(_: auto, from_idx: usize, to_idx: usize): bool;
    fn retainPrefix(_: auto, prefix: string);
    fn cloneMap(allocator: std.mem.Allocator): !OrderMap;
    fn eq(other: OrderMap): bool;
}

export class BaggageMetadata {
    raw: string,
    fn empty(): BaggageMetadata;
    fn from(raw: string): BaggageMetadata;
    fn asStr(): string;
    fn isEmpty(): bool;
    fn eq(other: BaggageMetadata): bool;
}

export class BaggageMember {
    key: string,
    value: string,
    metadata: BaggageMetadata,
    fn byteLen(): usize;
}

export class Baggage {
    members: std.ArrayListUnmanaged(BaggageMember),
    fn empty(): Baggage;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn len(): usize;
    fn isEmpty(): bool;
    fn totalEncodedBytes(): usize;
    fn get(key: string): string?;
    fn getWithMetadata(key: string): BaggageMember?;
    fn insertWithMetadata(_: auto, allocator: std.mem.Allocator, key: string, value: string, metadata: BaggageMetadata): !bool;
    fn insert(_: auto, allocator: std.mem.Allocator, key: string, value: string): !bool;
    fn remove(_: auto, key: string): bool;
    fn parseHeader(allocator: std.mem.Allocator, header: string): !Baggage;
    fn formatHeader(allocator: std.mem.Allocator): ![]u8;
    fn cloneBaggage(allocator: std.mem.Allocator): !Baggage;
}

export fn percentEncode(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export fn percentDecode(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export class ContextSlot {
    key: string,
    value: Value,
}

export class Context {
    span_context: SpanContext?,
    has_remote_span_context: bool,
    baggage: Baggage,
    slots: std.ArrayListUnmanaged(ContextSlot),
    fn empty(): Context;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn cloneContext(allocator: std.mem.Allocator): !Context;
    fn withSpanContext(allocator: std.mem.Allocator, sc: SpanContext): !Context;
    fn withValue(allocator: std.mem.Allocator, key: string, value: Value): !Context;
    fn withBaggageEntry(allocator: std.mem.Allocator, key: string, value: string): !Context;
    fn getValue(key: string): Value?;
    fn hasActiveSpan(): bool;
    fn activeSpanContext(): SpanContext;
}

export class ContextStack {
    frames: std.ArrayListUnmanaged(Context),
    fn init(): ContextStack;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn attach(_: auto, allocator: std.mem.Allocator, ctx: Context): !usize;
    fn detach(_: auto, allocator: std.mem.Allocator): bool;
    fn current(): Context?;
    fn depth(): usize;
}

export class TraceId {
    bytes: [16]u8,
    fn invalid(): TraceId;
    fn fromBytes(b: [16]u8): TraceId;
    fn fromU128(v: u128): TraceId;
    fn fromHex(hex: &[]u8): TraceId?;
    fn isValid(): bool;
    fn toHex(): [32]u8;
    fn eq(other: TraceId): bool;
}

export class SpanId {
    bytes: [8]u8,
    fn invalid(): SpanId;
    fn fromBytes(b: [8]u8): SpanId;
    fn fromU64(v: u64): SpanId;
    fn fromHex(hex: &[]u8): SpanId?;
    fn isValid(): bool;
    fn toHex(): [16]u8;
    fn eq(other: SpanId): bool;
}

export class TraceFlags {
    bits: u8,
    fn default(): TraceFlags;
    fn sampled(): TraceFlags;
    fn new(bits: u8): TraceFlags;
    fn isSampled(): bool;
    fn withSampled(s: bool): TraceFlags;
    fn toU8(): u8;
    fn eq(other: TraceFlags): bool;
}

export class TraceStateEntry {
    key: string,
    value: string,
}

export fn isValidTraceStateKey(key: string): bool;
export fn isValidTraceStateValue(val: string): bool;
export class TraceState {
    count: usize,
    entries: [TRACE_STATE_MAX_PAIRS]TraceStateEntry,
    fn empty(): TraceState;
    fn len(): usize;
    fn isEmpty(): bool;
    fn get(key: string): string?;
    fn insert(_: auto, key: string, value: string): bool;
    fn delete(_: auto, key: string): bool;
    fn fromHeader(header: string): TraceState;
    fn formatHeader(allocator: std.mem.Allocator): ![]u8;
}

export class SpanContext {
    trace_id: TraceId,
    span_id: SpanId,
    trace_flags: TraceFlags,
    is_remote: bool,
    trace_state: TraceState,
    fn empty(): SpanContext;
    fn new(trace_id: TraceId, span_id: SpanId, trace_flags: TraceFlags, is_remote: bool, trace_state: TraceState): SpanContext;
    fn isValid(): bool;
    fn isSampled(): bool;
    fn formatTraceparent(): [55]u8;
    fn parseTraceparent(header: string): SpanContext?;
    fn eq(other: SpanContext): bool;
}

export enum SpanKind {
    Internal,
    Server,
    Client,
    Producer,
    Consumer
}

export enum StatusCode {
    Unset,
    Ok,
    Error
}

export class Status {
    code: StatusCode,
    description: string,
    fn unset(): Status;
    fn ok(): Status;
    fn err(description: string): Status;
    fn isError(): bool;
}

export class SpanEvent {
    name: string,
    timestamp_ns: u64,
    attributes: std.ArrayListUnmanaged(KeyValue),
    dropped_attributes_count: u32,
    fn new(name: string, timestamp_ns: u64): SpanEvent;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class SpanLink {
    span_context: SpanContext,
    attributes: std.ArrayListUnmanaged(KeyValue),
    dropped_attributes_count: u32,
    fn new(span_context: SpanContext): SpanLink;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class SpanLimits {
    max_attributes_per_span: usize,
    max_events_per_span: usize,
    max_links_per_span: usize,
    max_attributes_per_event: usize,
    max_attributes_per_link: usize,
    fn default(): SpanLimits;
}

export class SpanBuilder {
    name: string,
    kind: SpanKind,
    trace_id: TraceId?,
    span_id: SpanId?,
    start_time_ns: u64,
    attributes: std.ArrayListUnmanaged(KeyValue),
    links: std.ArrayListUnmanaged(SpanLink),
    fn fromName(name: string): SpanBuilder;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn withKind(_: auto, kind: SpanKind);
    fn withStartTime(_: auto, start_time_ns: u64);
    fn withAttribute(_: auto, allocator: std.mem.Allocator, kv: KeyValue): !void;
    fn withLink(_: auto, allocator: std.mem.Allocator, link: SpanLink): !void;
}

export class Span {
    name: string,
    kind: SpanKind,
    span_context: SpanContext,
    parent_span_id: SpanId,
    start_time_ns: u64,
    end_time_ns: u64,
    status: Status,
    is_recording: bool,
    ended: bool,
    limits: SpanLimits,
    attributes: AttributeSet,
    dropped_attributes_count: u32,
    events: std.ArrayListUnmanaged(SpanEvent),
    dropped_events_count: u32,
    links: std.ArrayListUnmanaged(SpanLink),
    dropped_links_count: u32,
    fn newRecording(name: string, kind: SpanKind, span_context: SpanContext, parent_span_id: SpanId, start_time_ns: u64, limits: SpanLimits): Span;
    fn noop(): Span;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn setAttribute(_: auto, allocator: std.mem.Allocator, kv: KeyValue): !void;
    fn addEvent(_: auto, allocator: std.mem.Allocator, name: string, timestamp_ns: u64, attrs: &[]KeyValue): !void;
    fn recordError(_: auto, allocator: std.mem.Allocator, err_type: string, err_message: string, timestamp_ns: u64): !void;
    fn updateName(_: auto, new_name: string);
    fn setStatus(_: auto, status: Status);
    fn endWithTimestamp(_: auto, end_time_ns: u64);
    fn end(_: auto);
    fn durationNs(): u64;
}

export class Tracer {
    scope: InstrumentationScope,
    limits: SpanLimits,
    is_noop: bool,
    next_trace_seq: u128,
    next_span_seq: u64,
    recorded_spans_count: usize,
    fn new(scope: InstrumentationScope): Tracer;
    fn noop(): Tracer;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn genTraceId(_: auto): TraceId;
    fn genSpanId(_: auto): SpanId;
    fn startWithContext(_: auto, allocator: std.mem.Allocator, builder: SpanBuilder, parent_ctx: Context): !Span;
    fn start(_: auto, allocator: std.mem.Allocator, name: string, start_time_ns: u64): !Span;
}

export class TracerProvider {
    is_noop: bool,
    limits: SpanLimits,
    created_tracers: usize,
    fn new(): TracerProvider;
    fn noop(): TracerProvider;
    fn tracer(_: auto, name: string): Tracer;
    fn versionedTracer(_: auto, name: string, version: string, schema_url: string?): Tracer;
}

export error MetricsError { ConfigError, InvalidInstrumentName, InvalidUnit, NegativeCounterIncrement, HistogramNegativeValue, MetricAlreadyRegistered, ExportFailed }

export class Unit {
    raw: string,
    fn new(raw: string): Unit;
    fn dimensionless(): Unit;
    fn milliseconds(): Unit;
    fn bytes(): Unit;
    fn asStr(): string;
    fn isEmpty(): bool;
    fn eq(other: Unit): bool;
}

export enum InstrumentKind {
    Counter,
    UpDownCounter,
    Histogram,
    Gauge,
    ObservableCounter,
    ObservableUpDownCounter,
    ObservableGauge
}

export fn isValidInstrumentName(name: string): bool;
export class InstrumentDescriptor {
    name: string,
    description: string,
    unit: Unit,
    kind: InstrumentKind,
}

export class CounterU64 {
    desc: InstrumentDescriptor,
    total: u64,
    observations: u64,
    is_noop: bool,
    fn new(name: string, description: string, unit: Unit): CounterU64;
    fn noop(name: string): CounterU64;
    fn add(_: auto, val: u64, attrs: &[]KeyValue);
    fn value(): u64;
    fn reset(_: auto);
}

export class CounterF64 {
    desc: InstrumentDescriptor,
    total: f64,
    observations: u64,
    is_noop: bool,
    fn new(name: string, description: string, unit: Unit): CounterF64;
    fn add(_: auto, val: f64, attrs: &[]KeyValue): void ! MetricsError;
    fn value(): f64;
}

export class UpDownCounterI64 {
    desc: InstrumentDescriptor,
    total: i64,
    observations: u64,
    is_noop: bool,
    fn new(name: string, description: string, unit: Unit): UpDownCounterI64;
    fn add(_: auto, delta: i64, attrs: &[]KeyValue);
    fn value(): i64;
}

export class UpDownCounterF64 {
    desc: InstrumentDescriptor,
    total: f64,
    observations: u64,
    is_noop: bool,
    fn new(name: string, description: string, unit: Unit): UpDownCounterF64;
    fn add(_: auto, delta: f64, attrs: &[]KeyValue);
    fn value(): f64;
}

export class HistogramF64 {
    desc: InstrumentDescriptor,
    bounds: [15]f64,
    bucket_counts: [16]u64,
    count: u64,
    sum: f64,
    min_val: f64,
    max_val: f64,
    is_noop: bool,
    fn new(name: string, description: string, unit: Unit): HistogramF64;
    fn record(_: auto, value: f64, attrs: &[]KeyValue): void ! MetricsError;
    fn mean(): f64;
}

export class GaugeF64 {
    desc: InstrumentDescriptor,
    current: f64,
    has_value: bool,
    is_noop: bool,
    fn new(name: string, description: string, unit: Unit): GaugeF64;
    fn record(_: auto, val: f64, attrs: &[]KeyValue);
    fn value(): f64?;
}

export class Meter {
    scope: InstrumentationScope,
    is_noop: bool,
    created_instruments: usize,
    fn new(scope: InstrumentationScope): Meter;
    fn noop(): Meter;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn u64Counter(_: auto, name: string, description: string, unit: Unit): CounterU64 ! MetricsError;
    fn f64Counter(_: auto, name: string, description: string, unit: Unit): CounterF64 ! MetricsError;
    fn i64UpDownCounter(_: auto, name: string, description: string, unit: Unit): UpDownCounterI64 ! MetricsError;
    fn f64UpDownCounter(_: auto, name: string, description: string, unit: Unit): UpDownCounterF64 ! MetricsError;
    fn f64Histogram(_: auto, name: string, description: string, unit: Unit): HistogramF64 ! MetricsError;
    fn f64Gauge(_: auto, name: string, description: string, unit: Unit): GaugeF64 ! MetricsError;
}

export class MeterProvider {
    is_noop: bool,
    created_meters: usize,
    fn new(): MeterProvider;
    fn noop(): MeterProvider;
    fn meter(_: auto, name: string): Meter;
    fn versionedMeter(_: auto, name: string, version: string, schema_url: string?): Meter;
}

export class HistogramU64 {
    desc: InstrumentDescriptor,
    bounds: [15]u64,
    bucket_counts: [16]u64,
    count: u64,
    sum: u64,
    min_val: u64,
    max_val: u64,
    is_noop: bool,
    fn new(name: string, description: string, unit: Unit): HistogramU64;
    fn record(_: auto, value: u64, attrs: &[]KeyValue);
    fn mean(): f64;
    fn reset(_: auto);
}

export class GaugeU64 {
    desc: InstrumentDescriptor,
    current: u64,
    has_value: bool,
    is_noop: bool,
    fn new(name: string, description: string, unit: Unit): GaugeU64;
    fn record(_: auto, val: u64, attrs: &[]KeyValue);
    fn value(): u64?;
}

export class GaugeI64 {
    desc: InstrumentDescriptor,
    current: i64,
    has_value: bool,
    is_noop: bool,
    fn new(name: string, description: string, unit: Unit): GaugeI64;
    fn record(_: auto, val: i64, attrs: &[]KeyValue);
    fn value(): i64?;
}

export class ObservationU64 {
    value: u64,
    timestamp_ns: u64,
}

export class ObservationI64 {
    value: i64,
    timestamp_ns: u64,
}

export class ObservationF64 {
    value: f64,
    timestamp_ns: u64,
}

export class ObservableCounterU64 {
    desc: InstrumentDescriptor,
    last_value: u64,
    observation_count: u64,
    is_noop: bool,
    fn new(name: string, description: string, unit: Unit): ObservableCounterU64;
    fn observe(_: auto, value: u64, attrs: &[]KeyValue);
    fn latest(): u64;
}

export class ObservableCounterF64 {
    desc: InstrumentDescriptor,
    last_value: f64,
    observation_count: u64,
    is_noop: bool,
    fn new(name: string, description: string, unit: Unit): ObservableCounterF64;
    fn observe(_: auto, value: f64, attrs: &[]KeyValue);
    fn latest(): f64;
}

export class ObservableUpDownCounterI64 {
    desc: InstrumentDescriptor,
    last_value: i64,
    observation_count: u64,
    is_noop: bool,
    fn new(name: string, description: string, unit: Unit): ObservableUpDownCounterI64;
    fn observe(_: auto, value: i64, attrs: &[]KeyValue);
    fn latest(): i64;
}

export class ObservableUpDownCounterF64 {
    desc: InstrumentDescriptor,
    last_value: f64,
    observation_count: u64,
    is_noop: bool,
    fn new(name: string, description: string, unit: Unit): ObservableUpDownCounterF64;
    fn observe(_: auto, value: f64, attrs: &[]KeyValue);
    fn latest(): f64;
}

export class ObservableGaugeU64 {
    desc: InstrumentDescriptor,
    last_value: u64,
    observation_count: u64,
    is_noop: bool,
    fn new(name: string, description: string, unit: Unit): ObservableGaugeU64;
    fn observe(_: auto, value: u64, attrs: &[]KeyValue);
    fn latest(): u64;
}

export class ObservableGaugeI64 {
    desc: InstrumentDescriptor,
    last_value: i64,
    observation_count: u64,
    is_noop: bool,
    fn new(name: string, description: string, unit: Unit): ObservableGaugeI64;
    fn observe(_: auto, value: i64, attrs: &[]KeyValue);
    fn latest(): i64;
}

export class ObservableGaugeF64 {
    desc: InstrumentDescriptor,
    last_value: f64,
    observation_count: u64,
    is_noop: bool,
    fn new(name: string, description: string, unit: Unit): ObservableGaugeF64;
    fn observe(_: auto, value: f64, attrs: &[]KeyValue);
    fn latest(): f64;
}

export class InstrumentBuilder {
    name: string,
    description: string,
    unit: Unit,
    kind: InstrumentKind,
    fn new(name: string, kind: InstrumentKind): InstrumentBuilder;
    fn withDescription(desc: string): InstrumentBuilder;
    fn withUnit(unit: Unit): InstrumentBuilder;
    fn validate(): InstrumentDescriptor ! MetricsError;
}

export enum Temporality {
    Cumulative,
    Delta,
    LowMemory
}

export class MetricSnapshot {
    name: string,
    description: string,
    unit: string,
    kind: InstrumentKind,
    temporality: Temporality,
    timestamp_ns: u64,
    scalar_f64: f64,
    count: u64,
    min_val: f64,
    max_val: f64,
}

export class MetricRegistry {
    temporality: Temporality,
    snapshots: std.ArrayListUnmanaged(MetricSnapshot),
    fn init(temporality: Temporality): MetricRegistry;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn recordSnapshot(_: auto, allocator: std.mem.Allocator, snap: MetricSnapshot): !void;
    fn findByName(name: string): MetricSnapshot?;
    fn len(): usize;
    fn clear(_: auto);
}

export fn histogramQuantileF64(bucket_counts: [16]u64, total_count: u64, q: f64): f64;
export enum AggregationKind {
    Default,
    Drop,
    Sum,
    LastValue,
    ExplicitBucketHistogram,
    Base2ExponentialHistogram
}

export fn matchWildcard(pattern: string, text: string): bool;
export class InstrumentSelector {
    name_pattern: string?,
    kind: InstrumentKind?,
    unit_filter: string?,
    meter_name: string?,
    meter_version: string?,
    meter_schema_url: string?,
    fn any(): InstrumentSelector;
    fn byName(pattern: string): InstrumentSelector;
    fn byKind(kind: InstrumentKind): InstrumentSelector;
    fn matches(desc: InstrumentDescriptor, scope: InstrumentationScope): bool;
}

export enum AttributeFilterMode {
    AllowAll,
    AllowList,
    DenyList
}

export class AttributeKeyFilter {
    mode: AttributeFilterMode,
    keys: std.ArrayListUnmanaged(string),
    fn allowAll(): AttributeKeyFilter;
    fn allowList(): AttributeKeyFilter;
    fn denyList(): AttributeKeyFilter;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addKey(_: auto, allocator: std.mem.Allocator, key: string): !void;
    fn allows(key: string): bool;
    fn filterAttributes(allocator: std.mem.Allocator, input: &[]KeyValue): !std.ArrayListUnmanaged(KeyValue);
}

export class ViewStream {
    rename_to: string?,
    description_override: string?,
    unit_override: Unit?,
    aggregation: AggregationKind,
    attribute_filter: AttributeKeyFilter,
    cardinality_limit: usize,
    fn default(): ViewStream;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn applyToDescriptor(desc: InstrumentDescriptor): InstrumentDescriptor;
}

export class MetricView {
    selector: InstrumentSelector,
    stream: ViewStream,
    fn new(selector: InstrumentSelector, stream: ViewStream): MetricView;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class ResolvedStream {
    descriptor: InstrumentDescriptor,
    aggregation: AggregationKind,
    dropped: bool,
    cardinality_limit: usize,
}

export class ViewPipeline {
    views: std.ArrayListUnmanaged(MetricView),
    fn empty(): ViewPipeline;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addView(_: auto, allocator: std.mem.Allocator, view: MetricView): !void;
    fn resolve(allocator: std.mem.Allocator, desc: InstrumentDescriptor, scope: InstrumentationScope): !std.ArrayListUnmanaged(ResolvedStream);
}

export class ExpBuckets {
    offset: i32,
    counts: [160]u64,
    len: usize,
    fn empty(): ExpBuckets;
    fn totalCount(): u64;
}

export class ExponentialHistogram {
    name: string,
    scale: i32,
    max_buckets: usize,
    zero_count: u64,
    zero_threshold: f64,
    count: u64,
    sum: f64,
    min_val: f64,
    max_val: f64,
    positive: ExpBuckets,
    fn new(name: string, max_buckets: usize): ExponentialHistogram;
    fn mapToIndex(value: f64): i32;
    fn record(_: auto, value: f64);
    fn mean(): f64;
}

export enum Severity {
    Trace,
    Trace2,
    Trace3,
    Trace4,
    Debug,
    Debug2,
    Debug3,
    Debug4,
    Info,
    Info2,
    Info3,
    Info4,
    Warn,
    Warn2,
    Warn3,
    Warn4,
    Error,
    Error2,
    Error3,
    Error4,
    Fatal,
    Fatal2,
    Fatal3,
    Fatal4
}

export enum AnyValueKind {
    Empty,
    Int,
    Double,
    String,
    Boolean,
    Bytes
}

export class AnyValue {
    kind: AnyValueKind,
    int_val: i64,
    double_val: f64,
    str_val: string,
    bool_val: bool,
    bytes_val: &[]u8,
    fn empty(): AnyValue;
    fn fromInt(v: i64): AnyValue;
    fn fromDouble(v: f64): AnyValue;
    fn fromString(v: string): AnyValue;
    fn fromBool(v: bool): AnyValue;
    fn fromBytes(v: &[]u8): AnyValue;
}

export class LogAttribute {
    key: string,
    value: AnyValue,
}

export class LogTraceContext {
    trace_id: TraceId,
    span_id: SpanId,
    trace_flags: TraceFlags,
}

export class LogRecord {
    timestamp_ns: u64,
    observed_timestamp_ns: u64,
    severity_number: Severity?,
    severity_text: string?,
    body: AnyValue,
    trace_context: LogTraceContext?,
    attributes: std.ArrayListUnmanaged(LogAttribute),
    fn empty(): LogRecord;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addAttribute(_: auto, allocator: std.mem.Allocator, key: string, val: AnyValue): !void;
}

export class Logger {
    scope: InstrumentationScope,
    is_noop: bool,
    min_severity: Severity,
    emitted_records: std.ArrayListUnmanaged(LogRecord),
    fn new(scope: InstrumentationScope): Logger;
    fn noop(): Logger;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn emit(_: auto, allocator: std.mem.Allocator, record: LogRecord): !bool;
    fn recordCount(): usize;
}

export class LoggerProvider {
    is_noop: bool,
    default_min_severity: Severity,
    fn new(): LoggerProvider;
    fn noop(): LoggerProvider;
    fn logger(name: string): Logger;
}

export class LogRecordBuilder {
    record: LogRecord,
    fn new(): LogRecordBuilder;
    fn withTimestamp(_: auto, ts_ns: u64);
    fn withObservedTimestamp(_: auto, ts_ns: u64);
    fn withSeverity(_: auto, sev: Severity, text: string?);
    fn withBody(_: auto, body: AnyValue);
    fn withBodyString(_: auto, msg: string);
    fn withTraceContext(_: auto, sc: SpanContext);
    fn withAttribute(_: auto, allocator: std.mem.Allocator, key: string, val: AnyValue): !void;
    fn build(_: auto): LogRecord;
}

export class LogProcessorStats {
    received_count: u64,
    exported_count: u64,
    dropped_count: u64,
    filtered_count: u64,
    flush_count: u64,
    fn zero(): LogProcessorStats;
}

export class BatchLogProcessor {
    max_queue_size: usize,
    max_export_batch_size: usize,
    min_severity: Severity,
    shutdown_called: bool,
    queue: std.ArrayListUnmanaged(LogRecord),
    exported_bodies: std.ArrayListUnmanaged(string),
    stats: LogProcessorStats,
    fn init(max_queue_size: usize, max_export_batch_size: usize, min_severity: Severity): BatchLogProcessor;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn onEmit(_: auto, allocator: std.mem.Allocator, record: LogRecord): !bool;
    fn forceFlush(_: auto, allocator: std.mem.Allocator): !usize;
    fn shutdown(_: auto, allocator: std.mem.Allocator): !usize;
}

export class JaegerPropagator {
    fn new(): JaegerPropagator;
    fn injectContext(allocator: std.mem.Allocator, ctx: Context, carrier: &mut CarrierMap): !void;
    fn extractWithContext(allocator: std.mem.Allocator, base: Context, carrier: CarrierMap): !Context;
}

export class SimpleSpanProcessor {
    exporter: InMemorySpanExporter,
    started_count: u64,
    ended_count: u64,
    shutdown_called: bool,
    fn init(max_capacity: usize): SimpleSpanProcessor;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn onStart(_: auto, span: &mut Span, parent_ctx: Context);
    fn onEnd(_: auto, allocator: std.mem.Allocator, span: Span): !bool;
    fn shutdown(_: auto);
}

export class CarrierEntry {
    key: string,
    value: string,
}

export class CarrierMap {
    entries: std.ArrayListUnmanaged(CarrierEntry),
    owned_values: std.ArrayListUnmanaged([]u8),
    fn empty(): CarrierMap;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn set(_: auto, allocator: std.mem.Allocator, key: string, value: string): !void;
    fn setOwned(_: auto, allocator: std.mem.Allocator, key: string, owned_value: []u8): !void;
    fn get(key: string): string?;
    fn len(): usize;
}

export class TraceContextPropagator {
    fn new(): TraceContextPropagator;
    fn injectContext(allocator: std.mem.Allocator, ctx: Context, carrier: &mut CarrierMap): !void;
    fn extractWithContext(allocator: std.mem.Allocator, base: Context, carrier: CarrierMap): !Context;
}

export class BaggagePropagator {
    fn new(): BaggagePropagator;
    fn injectContext(allocator: std.mem.Allocator, ctx: Context, carrier: &mut CarrierMap): !void;
    fn extractWithContext(allocator: std.mem.Allocator, base: Context, carrier: CarrierMap): !Context;
}

export class TextMapCompositePropagator {
    enable_trace_context: bool,
    enable_baggage: bool,
    fn w3cDefault(): TextMapCompositePropagator;
    fn injectContext(allocator: std.mem.Allocator, ctx: Context, carrier: &mut CarrierMap): !void;
    fn extractWithContext(allocator: std.mem.Allocator, base: Context, carrier: CarrierMap): !Context;
}

export enum SamplingDecision {
    Drop,
    RecordOnly,
    RecordAndSample
}

export class SamplingResult {
    decision: SamplingDecision,
    trace_state: TraceState,
}

export enum SamplerKind {
    AlwaysOn,
    AlwaysOff,
    TraceIdRatioBased,
    ParentBasedAlwaysOn,
    ParentBasedAlwaysOff,
    ParentBasedRatio
}

export class Sampler {
    kind: SamplerKind,
    ratio: f64,
    fn alwaysOn(): Sampler;
    fn alwaysOff(): Sampler;
    fn traceIdRatioBased(ratio: f64): Sampler;
    fn parentBased(root_ratio: f64): Sampler;
    fn ratioSample(trace_id: TraceId): SamplingDecision;
    fn shouldSample(parent_ctx: Context, trace_id: TraceId, span_kind: SpanKind): SamplingResult;
}

export class B3Propagator {
    single_header: bool,
    fn singleHeader(): B3Propagator;
    fn multiHeader(): B3Propagator;
    fn injectContext(allocator: std.mem.Allocator, ctx: Context, carrier: &mut CarrierMap): !void;
    fn extractWithContext(allocator: std.mem.Allocator, base: Context, carrier: CarrierMap): !Context;
}

export class BatchSpanProcessorConfig {
    max_queue_size: usize,
    max_export_batch_size: usize,
    scheduled_delay_ms: u64,
    export_timeout_ms: u64,
    fn default(): BatchSpanProcessorConfig;
}

export class ExportedSpanSummary {
    name: string,
    kind: SpanKind,
    trace_id: TraceId,
    span_id: SpanId,
    parent_span_id: SpanId,
    start_time_ns: u64,
    end_time_ns: u64,
    attribute_count: usize,
    event_count: usize,
    link_count: usize,
    is_error: bool,
}

export class InMemorySpanExporter {
    spans: std.ArrayListUnmanaged(ExportedSpanSummary),
    max_capacity: usize,
    dropped_spans: usize,
    fn init(max_capacity: usize): InMemorySpanExporter;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn exportSpan(_: auto, allocator: std.mem.Allocator, span: Span): !bool;
    fn count(): usize;
    fn reset(_: auto);
}

export enum GlobalErrorKind {
    Trace,
    Metrics,
    Logs,
    Propagation,
    Other
}

export class GlobalErrorRecord {
    kind: GlobalErrorKind,
    message: string,
}

export enum ErrorHandlerPolicy {
    Record,
    Ignore
}

export class GlobalRegistry {
    tracer_provider: TracerProvider,
    meter_provider: MeterProvider,
    logger_provider: LoggerProvider,
    propagator: TextMapCompositePropagator,
    error_policy: ErrorHandlerPolicy,
    error_log: std.ArrayListUnmanaged(GlobalErrorRecord),
    fn init(): GlobalRegistry;
    fn noop(): GlobalRegistry;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn setTracerProvider(_: auto, provider: TracerProvider);
    fn setMeterProvider(_: auto, provider: MeterProvider);
    fn setLoggerProvider(_: auto, provider: LoggerProvider);
    fn setTextMapPropagator(_: auto, propagator: TextMapCompositePropagator);
    fn setErrorHandlerPolicy(_: auto, policy: ErrorHandlerPolicy);
    fn tracer(_: auto, name: string): Tracer;
    fn meter(_: auto, name: string): Meter;
    fn logger(name: string): Logger;
    fn handleError(_: auto, allocator: std.mem.Allocator, kind: GlobalErrorKind, message: string): !void;
    fn errorCount(): usize;
    fn clearErrors(_: auto);
}

export class Resource {
    schema_url: string?,
    attributes: AttributeSet,
    fn empty(): Resource;
    fn initService(allocator: std.mem.Allocator, service_name: string, service_version: string): !Resource;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn setAttribute(_: auto, allocator: std.mem.Allocator, kv: KeyValue): !void;
    fn get(key: string): Value?;
    fn len(): usize;
    fn merge(allocator: std.mem.Allocator, other: Resource): !Resource;
}

export fn httpServerAttributes(allocator: std.mem.Allocator, method: string, route: string, status_code: i64, server_addr: string, server_port: i64): !AttributeSet;
export fn dbQueryAttributes(allocator: std.mem.Allocator, db_system: string, db_name: string, operation: string, statement: string): !AttributeSet;
export fn rpcCallAttributes(allocator: std.mem.Allocator, rpc_system: string, service: string, method: string, grpc_status: i64): !AttributeSet;
export fn serializeSpanOtlpJson(allocator: std.mem.Allocator, span: Span): ![]u8;
export fn serializeMetricSnapshotJson(allocator: std.mem.Allocator, snap: MetricSnapshot): ![]u8;
export fn serializeLogRecordJson(allocator: std.mem.Allocator, rec: LogRecord): ![]u8;
export fn serializeResourceJson(allocator: std.mem.Allocator, res: Resource): ![]u8;
export error OtlpWireError { UnexpectedEof, VarintOverflow, InvalidWireType, LengthExceedsBuffer }

export class ProtoWriter {
    buf: std.ArrayListUnmanaged(u8),
    fn empty(): ProtoWriter;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn toOwnedSlice(_: auto, allocator: std.mem.Allocator): ![]u8;
    fn asSlice(): &[]u8;
    fn writeVarint(_: auto, allocator: std.mem.Allocator, value_in: u64): !void;
    fn writeTag(_: auto, allocator: std.mem.Allocator, field_number: u32, wire_type: u32): !void;
    fn writeFixed64(_: auto, allocator: std.mem.Allocator, value: u64): !void;
    fn writeFixed64Field(_: auto, allocator: std.mem.Allocator, field_number: u32, value: u64): !void;
    fn writeDoubleField(_: auto, allocator: std.mem.Allocator, field_number: u32, value: f64): !void;
    fn writeVarintField(_: auto, allocator: std.mem.Allocator, field_number: u32, value: u64): !void;
    fn writeBoolField(_: auto, allocator: std.mem.Allocator, field_number: u32, value: bool): !void;
    fn writeBytesField(_: auto, allocator: std.mem.Allocator, field_number: u32, data: &[]u8): !void;
    fn writeStringField(_: auto, allocator: std.mem.Allocator, field_number: u32, s: string): !void;
}

export class ProtoTag {
    field_number: u32,
    wire_type: u32,
}

export class ProtoReader {
    data: &[]u8,
    pos: usize,
    fn new(data: &[]u8): ProtoReader;
    fn remaining(): usize;
    fn isEof(): bool;
    fn readVarint(_: auto): u64 ! OtlpWireError;
    fn readTag(_: auto): ProtoTag ! OtlpWireError;
    fn readFixed64(_: auto): u64 ! OtlpWireError;
    fn readBytes(_: auto): &[]u8 ! OtlpWireError;
    fn skipField(_: auto, wire_type: u32): void ! OtlpWireError;
}

export fn encodeKeyValueProto(allocator: std.mem.Allocator, kv: KeyValue): ![]u8;
export fn encodeSpanProto(allocator: std.mem.Allocator, span: Span): ![]u8;
export fn encodeResourceProto(allocator: std.mem.Allocator, res: Resource): ![]u8;
export fn encodeLogRecordProto(allocator: std.mem.Allocator, rec: LogRecord): ![]u8;
export fn encodeMetricSnapshotProto(allocator: std.mem.Allocator, snap: MetricSnapshot): ![]u8;
export enum OtlpProtocol {
    Grpc,
    HttpProtobuf,
    HttpJson
}

export enum OtlpCompression {
    None,
    Gzip
}

export class OtelSdkConfig {
    service_name: string,
    otlp_endpoint: string,
    otlp_protocol: OtlpProtocol,
    otlp_compression: OtlpCompression,
    otlp_timeout_ms: u64,
    sdk_disabled: bool,
    sampler: Sampler,
    span_limits: SpanLimits,
    bsp_config: BatchSpanProcessorConfig,
    enable_tracecontext: bool,
    enable_baggage: bool,
    enable_b3: bool,
    enable_jaeger: bool,
    fn default(): OtelSdkConfig;
    fn applyEnvVar(_: auto, key: string, value: string);
    fn buildResource(allocator: std.mem.Allocator, raw_attrs: string): !Resource;
}

export class PeriodicReaderConfig {
    interval_ms: u64,
    timeout_ms: u64,
    temporality: Temporality,
    fn default(): PeriodicReaderConfig;
}

export class SumDataPoint {
    start_time_ns: u64,
    time_ns: u64,
    value_f64: f64,
    is_monotonic: bool,
    attribute_hash: u64,
    label_str: string,
}

export class SumAggregator {
    name: string,
    unit: Unit,
    is_monotonic: bool,
    temporality: Temporality,
    points: std.ArrayListUnmanaged(SumDataPoint),
    fn init(name: string, unit: Unit, is_monotonic: bool, temporality: Temporality): SumAggregator;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn add(_: auto, allocator: std.mem.Allocator, attr_hash: u64, label_str: string, delta: f64, ts_ns: u64): !void;
    fn totalAcrossSeries(): f64;
    fn resetForDelta(_: auto);
}

export class LastValuePoint {
    time_ns: u64,
    value_f64: f64,
    attribute_hash: u64,
    label_str: string,
}

export class LastValueAggregator {
    name: string,
    unit: Unit,
    points: std.ArrayListUnmanaged(LastValuePoint),
    fn init(name: string, unit: Unit): LastValueAggregator;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn set(_: auto, allocator: std.mem.Allocator, attr_hash: u64, label_str: string, value: f64, ts_ns: u64): !void;
    fn latest(attr_hash: u64): f64?;
}

export class HistogramSeriesPoint {
    attribute_hash: u64,
    label_str: string,
    count: u64,
    sum: f64,
    min_val: f64,
    max_val: f64,
    buckets: [16]u64,
}

export class ExplicitHistogramAggregator {
    name: string,
    unit: Unit,
    series: std.ArrayListUnmanaged(HistogramSeriesPoint),
    fn init(name: string, unit: Unit): ExplicitHistogramAggregator;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn record(_: auto, allocator: std.mem.Allocator, attr_hash: u64, label_str: string, value: f64): !void;
    fn totalCount(): u64;
}

export class ScopeMetrics {
    scope: InstrumentationScope,
    metrics: std.ArrayListUnmanaged(MetricSnapshot),
    fn init(scope: InstrumentationScope): ScopeMetrics;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addMetric(_: auto, allocator: std.mem.Allocator, snap: MetricSnapshot): !void;
}

export class ResourceMetrics {
    resource: Resource,
    scope_metrics: std.ArrayListUnmanaged(ScopeMetrics),
    fn init(resource: Resource): ResourceMetrics;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addScopeMetrics(_: auto, allocator: std.mem.Allocator, sm: ScopeMetrics): !void;
    fn totalMetricCount(): usize;
}

export class ManualMetricReader {
    temporality: Temporality,
    collect_count: u64,
    shutdown_called: bool,
    collected: std.ArrayListUnmanaged(MetricSnapshot),
    fn init(temporality: Temporality): ManualMetricReader;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn pushSnapshot(_: auto, allocator: std.mem.Allocator, snap: MetricSnapshot): !bool;
    fn collect(_: auto): usize;
    fn shutdown(_: auto);
}

export fn sanitizePrometheusName(allocator: std.mem.Allocator, name: string): ![]u8;
export fn formatPrometheusText(allocator: std.mem.Allocator, snapshots: &[]MetricSnapshot): ![]u8;
export class IdGenerator {
    deterministic: bool,
    seed_hi: u64,
    seed_lo: u64,
    fn random(): IdGenerator;
    fn seeded(seed: u64): IdGenerator;
    fn nextWord(_: auto): u64;
    fn newTraceId(_: auto): TraceId;
    fn newSpanId(_: auto): SpanId;
}

export class BatchSpanStats {
    enqueued_spans: u64,
    exported_spans: u64,
    dropped_spans: u64,
    batches_flushed: u64,
    fn zero(): BatchSpanStats;
}

export class BatchSpanProcessor {
    config: BatchSpanProcessorConfig,
    queue: std.ArrayListUnmanaged(ExportedSpanSummary),
    exporter: InMemorySpanExporter,
    stats: BatchSpanStats,
    shutdown_called: bool,
    fn init(config: BatchSpanProcessorConfig): BatchSpanProcessor;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn onStart(_: auto, span: &mut Span, parent_ctx: Context);
    fn onEnd(_: auto, allocator: std.mem.Allocator, span: Span): !bool;
    fn flushBatch(_: auto, allocator: std.mem.Allocator): !usize;
    fn forceFlush(_: auto, allocator: std.mem.Allocator): !usize;
    fn shutdown(_: auto, allocator: std.mem.Allocator): !usize;
}

export class TraceSummary {
    trace_id: TraceId,
    span_count: usize,
    root_count: usize,
    error_count: usize,
    min_start_ns: u64,
    max_end_ns: u64,
    total_self_duration_ns: u64,
    fn wallClockDurationNs(): u64;
}

export fn summarizeTrace(spans: &[]ExportedSpanSummary, trace_id: TraceId): TraceSummary;
export fn countChildSpans(spans: &[]ExportedSpanSummary, parent_span_id: SpanId): usize;
export fn findSlowestSpan(spans: &[]ExportedSpanSummary): ExportedSpanSummary?;
export class TestSpanRecord {
    name: string,
    kind: SpanKind,
    span_context: SpanContext,
    parent_span_id: SpanId,
    start_time_ns: u64,
    end_time_ns: u64,
    status: Status,
    attribute_count: usize,
    event_count: usize,
    link_count: usize,
    fn durationNs(): u64;
    fn isRoot(): bool;
}

export class TestTracerHarness {
    tracer: Tracer,
    clock_ns: u64,
    recorded: std.ArrayListUnmanaged(TestSpanRecord),
    fn init(name: string, start_clock_ns: u64): TestTracerHarness;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn advanceClock(_: auto, delta_ns: u64): u64;
    fn startSpan(_: auto, allocator: std.mem.Allocator, name: string, kind: SpanKind, parent_ctx: Context): !Span;
    fn finishAndRecord(_: auto, allocator: std.mem.Allocator, span: &mut Span): !void;
    fn findByName(name: string): TestSpanRecord?;
    fn countByKind(kind: SpanKind): usize;
    fn errorSpanCount(): usize;
    fn len(): usize;
    fn clear(_: auto);
}

export class TraceGraphReport {
    total_spans: usize,
    root_spans: usize,
    orphan_spans: usize,
    invalid_timestamps: usize,
    distinct_trace_ids: usize,
    fn isHealthy(): bool;
}

export fn validateTraceGraph(spans: &[]ExportedSpanSummary): TraceGraphReport;
export class PropagationCheckResult {
    trace_id_matched: bool,
    span_id_matched: bool,
    flags_matched: bool,
    baggage_count_matched: bool,
    all_passed: bool,
}

export fn verifyW3cPropagationRoundtrip(allocator: std.mem.Allocator, ctx: Context): !PropagationCheckResult;
export class TestLoggerHarness {
    logger: Logger,
    fn init(name: string, min_severity: Severity): TestLoggerHarness;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn logMessage(_: auto, allocator: std.mem.Allocator, sev: Severity, ts_ns: u64, msg: string, sc: SpanContext?): !bool;
    fn countAtLeast(sev: Severity): usize;
    fn totalEmitted(): usize;
}

export fn verifyBaggageRoundtrip(allocator: std.mem.Allocator, bag: Baggage): !bool;
export fn metricSnapshotsAligned(a: &[]MetricSnapshot, b: &[]MetricSnapshot): bool;
export fn contextWithSpan(allocator: std.mem.Allocator, base: Context, span: Span): !Context;
export fn contextWithRemoteSpanContext(allocator: std.mem.Allocator, base: Context, sc_in: SpanContext): !Context;
export fn activeTraceId(ctx: Context): TraceId;
export fn activeSpanId(ctx: Context): SpanId;
export fn isActiveTraceSampled(ctx: Context): bool;
export fn isActiveSpanRemote(ctx: Context): bool;
export fn startChildFromStack(allocator: std.mem.Allocator, tracer: &mut Tracer, stack: ContextStack, name: string, kind: SpanKind, start_time_ns: u64): !Span;
export fn pushSpanToStack(allocator: std.mem.Allocator, stack: &mut ContextStack, span: Span): !usize;
export fn injectStackTop(allocator: std.mem.Allocator, stack: ContextStack, carrier: &mut CarrierMap): !bool;
export fn extractAndPushToStack(allocator: std.mem.Allocator, stack: &mut ContextStack, carrier: CarrierMap): !usize;
export fn makeRootSpanContext(trace_u128: u128, span_u64: u64, sampled: bool): SpanContext;
