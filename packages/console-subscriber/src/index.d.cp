// Type definitions for CP

export class ContextId {
    id: u64,
    duplicate: bool,
    fn init(id: u64, duplicate: bool): ContextId;
    fn getId(): u64;
    fn isDuplicate(): bool;
    fn eql(other: ContextId): bool;
}

export class SpanStack {
    entries: std.ArrayList(ContextId),
    fn init(): SpanStack;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn len(): usize;
    fn isEmpty(): bool;
    fn push(_: auto, alloc: std.mem.Allocator, id: u64): !bool;
    fn pop(_: auto, expected_id: u64): bool;
    fn current(): u64?;
    fn contains(id: u64): bool;
    fn collectUniqueIds(alloc: std.mem.Allocator): ![]u64;
    fn items(): &[]ContextId;
    fn clear(_: auto);
    fn uniqueDepth(): usize;
    fn findInnermost(pred: &(u64) => bool): u64?;
    fn findOutermost(pred: &(u64) => bool): u64?;
    fn clone(alloc: std.mem.Allocator): !SpanStack;
}

export class Callsites {
    inline_ids: [INLINE_CALLSITE_CAPACITY]u64,
    inline_len: usize,
    spill: std.ArrayList(u64),
    has_spilled: bool,
    fn init(): Callsites;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn insert(_: auto, alloc: std.mem.Allocator, meta_id: u64): !bool;
    fn contains(meta_id: u64): bool;
    fn remove(_: auto, meta_id: u64): bool;
    fn len(): usize;
    fn isEmpty(): bool;
    fn didSpill(): bool;
    fn clear(_: auto);
    fn toSlice(alloc: std.mem.Allocator): ![]u64;
}

export class CallsiteRegistry {
    spawn_callsites: Callsites,
    waker_callsites: Callsites,
    resource_callsites: Callsites,
    async_op_callsites: Callsites,
    async_op_poll_callsites: Callsites,
    poll_op_callsites: Callsites,
    resource_state_update_callsites: Callsites,
    async_op_state_update_callsites: Callsites,
    fn init(): CallsiteRegistry;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn totalRegistered(): usize;
}

export enum UpdateOp {
    Add,
    Sub,
    Override
}

export class AttributeUpdate {
    name: &[]u8,
    value: FieldValue,
    meta_id: u64,
    op: UpdateOp?,
    unit: (&[]u8)?,
    inherit_child_attrs: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !AttributeUpdate;
}

export class StoredAttribute {
    meta_id: u64,
    name: []u8,
    value: FieldValue,
    unit: ([]u8)?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn toProto(alloc: std.mem.Allocator): !Attribute;
}

export class Attributes {
    entries: std.ArrayList(StoredAttribute),
    fn init(): Attributes;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn len(): usize;
    fn isEmpty(): bool;
    fn get(meta_id: u64, name: &[]u8): StoredAttribute?;
    fn update(_: auto, alloc: std.mem.Allocator, upd: AttributeUpdate): !void;
    fn toProtoList(alloc: std.mem.Allocator): !std.ArrayList(Attribute);
}

export class ShrinkPolicy {
    last_shrunk_ns: u64,
    shrink_interval_ns: u64,
    min_size_bytes: usize,
    shrink_count: u64,
    fn init(): ShrinkPolicy;
    fn withParams(interval_ns: u64, min_size_bytes: usize): ShrinkPolicy;
    fn shouldShrink(now_ns: u64, len: usize, capacity: usize, elem_size: usize): bool;
    fn recordShrink(_: auto, now_ns: u64);
    fn shrinkCount(): u64;
}

export class ShrinkIdEntry {
    id: u64,
    dirty: bool,
    closed_at_ns: u64?,
    payload_index: usize,
}

export class ShrinkVec {
    items_list: std.ArrayList(u64),
    policy: ShrinkPolicy,
    fn init(): ShrinkVec;
    fn withPolicy(policy: ShrinkPolicy): ShrinkVec;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn push(_: auto, alloc: std.mem.Allocator, value: u64): !void;
    fn len(): usize;
    fn capacity(): usize;
    fn items(): &[]u64;
    fn clear(_: auto);
    fn tryShrink(_: auto, alloc: std.mem.Allocator, now_ns: u64): bool;
    fn retainAndShrink(_: auto, alloc: std.mem.Allocator, now_ns: u64, pred: &(u64) => bool): usize;
}

export class ShrinkMapEntry {
    key: u64,
    value: u64,
}

export class ShrinkMap {
    entries: std.ArrayList(ShrinkMapEntry),
    policy: ShrinkPolicy,
    fn init(): ShrinkMap;
    fn withPolicy(policy: ShrinkPolicy): ShrinkMap;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn len(): usize;
    fn isEmpty(): bool;
    fn get(key: u64): u64?;
    fn contains(key: u64): bool;
    fn insert(_: auto, alloc: std.mem.Allocator, key: u64, value: u64): !u64?;
    fn remove(_: auto, key: u64): u64?;
    fn tryShrink(_: auto, alloc: std.mem.Allocator, now_ns: u64): bool;
}

export class RecordHeader {
    v: u8,
    start_time_secs: i64,
    start_time_nanos: i32,
    fn init(start_ts: Timestamp): RecordHeader;
    fn toJsonLine(alloc: std.mem.Allocator): ![]u8;
}

export enum RecordEventKind {
    Spawn,
    Resource,
    AsyncOp,
    PollOp,
    Enter,
    Exit,
    Close,
    Wake,
    WakerClone,
    WakerDrop,
    StateUpdate,
    Metadata
}

export class RecordedEvent {
    kind: RecordEventKind,
    at_ns: u64,
    entity_id: u64,
    meta_id: u64,
    detail: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn toJsonLine(alloc: std.mem.Allocator): ![]u8;
}

export class Recorder {
    header: RecordHeader,
    path: ([]u8)?,
    buffer: std.ArrayList(u8),
    event_count: u64,
    dropped_count: u64,
    max_buffer_bytes: usize,
    fn init(alloc: std.mem.Allocator, start_ts: Timestamp, path: (&[]u8)?): !Recorder;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn record(_: auto, alloc: std.mem.Allocator, kind: RecordEventKind, at_ns: u64, entity_id: u64, meta_id: u64, detail: &[]u8): !bool;
    fn bytes(): &[]u8;
    fn eventCount(): u64;
    fn droppedCount(): u64;
}

export enum WakeOp {
    Wake,
    WakeByRef,
    Clone,
    Drop
}

export class TimeAnchor {
    mono_ns: u64,
    sys_ts: Timestamp,
    fn init(mono_ns: u64, sys_ts: Timestamp): TimeAnchor;
    fn toTimestamp(instant_ns: u64): Timestamp;
    fn elapsedNanos(start_ns: u64, end_ns: u64): u64;
}

export class Histogram {
    counts: [HIST_BUCKETS]u64,
    max_value: u64,
    total_samples: u64,
    sum_ns: u128,
    min_ns: u64,
    max_observed_ns: u64,
    high_outliers: u64,
    highest_outlier: u64?,
    fn init(max_value_ns: u64): Histogram;
    fn recordDuration(_: auto, duration_ns: u64);
    fn meanNanos(): u64;
    fn percentileNanos(pct: f64): u64;
    fn toProto(alloc: std.mem.Allocator): !DurationHistogram;
}

export class PollStatsRecorder {
    polls: u64,
    current_polls: u64,
    first_poll_ns: u64?,
    last_poll_started_ns: u64?,
    last_poll_ended_ns: u64?,
    busy_time_ns: u64,
    dirty: bool,
    fn init(): PollStatsRecorder;
    fn startPoll(_: auto, at_ns: u64);
    fn endPoll(_: auto, at_ns: u64): u64?;
    fn isCurrentlyPolled(): bool;
    fn toProto(anchor: TimeAnchor): PollStats;
}

export class TaskStatsRecorder {
    created_at_ns: u64,
    dropped_at_ns: u64?,
    wakes: u64,
    self_wakes: u64,
    waker_clones: u64,
    waker_drops: u64,
    last_wake_ns: u64?,
    scheduled_time_ns: u64,
    poll_stats: PollStatsRecorder,
    poll_histogram: Histogram,
    scheduled_histogram: Histogram,
    dirty: bool,
    fn init(created_at_ns: u64, poll_max_ns: u64, scheduled_max_ns: u64): TaskStatsRecorder;
    fn recordWakeOp(_: auto, op: WakeOp, at_ns: u64, is_self_wake: bool);
    fn startPoll(_: auto, at_ns: u64);
    fn endPoll(_: auto, at_ns: u64);
    fn dropTask(_: auto, at_ns: u64);
    fn droppedAt(): u64?;
    fn isUnsent(): bool;
    fn takeUnsent(_: auto): bool;
    fn toProto(anchor: TimeAnchor): TaskStats;
    fn pollDurationHistogram(alloc: std.mem.Allocator): !DurationHistogram;
    fn scheduledDurationHistogram(alloc: std.mem.Allocator): !DurationHistogram;
}

export class ResourceStatsRecorder {
    created_at_ns: u64,
    dropped_at_ns: u64?,
    attributes: Attributes,
    inherit_child_attributes: bool,
    parent_id: u64?,
    dirty: bool,
    fn init(created_at_ns: u64, inherit_child_attributes: bool, parent_id: u64?): ResourceStatsRecorder;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn updateAttribute(_: auto, alloc: std.mem.Allocator, upd: AttributeUpdate): !void;
    fn dropResource(_: auto, at_ns: u64);
    fn droppedAt(): u64?;
    fn isUnsent(): bool;
    fn takeUnsent(_: auto): bool;
    fn toProto(alloc: std.mem.Allocator, anchor: TimeAnchor): !ResourceStats;
}

export class AsyncOpStatsRecorder {
    created_at_ns: u64,
    dropped_at_ns: u64?,
    task_id: u64?,
    poll_stats: PollStatsRecorder,
    attributes: Attributes,
    dirty: bool,
    fn init(created_at_ns: u64): AsyncOpStatsRecorder;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn setTaskId(_: auto, task_id: u64);
    fn startPoll(_: auto, at_ns: u64);
    fn endPoll(_: auto, at_ns: u64);
    fn updateAttribute(_: auto, alloc: std.mem.Allocator, upd: AttributeUpdate): !void;
    fn dropAsyncOp(_: auto, at_ns: u64);
    fn droppedAt(): u64?;
    fn isUnsent(): bool;
    fn takeUnsent(_: auto): bool;
    fn toProto(alloc: std.mem.Allocator, anchor: TimeAnchor): !AsyncOpStats;
}

export class VisitField {
    name: &[]u8,
    value: FieldValue,
}

export class LocationVisitor {
    file: ([]u8)?,
    line: u32?,
    column: u32?,
    fn init(): LocationVisitor;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn visit(_: auto, alloc: std.mem.Allocator, f: VisitField): !bool;
    fn intoLocation(_: auto): Location?;
}

export class FieldVisitor {
    meta_id: u64,
    fields: std.ArrayList(Field),
    fn init(meta_id: u64): FieldVisitor;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn record(_: auto, alloc: std.mem.Allocator, f: VisitField): !void;
    fn takeFields(_: auto): std.ArrayList(Field);
}

export class TaskVisitor {
    field_visitor: FieldVisitor,
    location_visitor: LocationVisitor,
    task_name: ([]u8)?,
    task_kind: ([]u8)?,
    task_id: u64?,
    fn init(meta_id: u64): TaskVisitor;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn visit(_: auto, alloc: std.mem.Allocator, f: VisitField): !void;
    fn isBlocking(): bool;
}

export class ResourceVisitorResult {
    concrete_type: []u8,
    kind: ResourceKind,
    location: Location?,
    is_internal: bool,
    inherit_child_attrs: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ResourceVisitor {
    concrete_type: ([]u8)?,
    kind: ResourceKind?,
    location_visitor: LocationVisitor,
    is_internal: bool,
    inherit_child_attrs: bool,
    fn init(): ResourceVisitor;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn visit(_: auto, alloc: std.mem.Allocator, f: VisitField): !void;
    fn result(_: auto, alloc: std.mem.Allocator): !ResourceVisitorResult?;
}

export class AsyncOpVisitor {
    source: ([]u8)?,
    inherit_child_attrs: bool,
    fn init(): AsyncOpVisitor;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn visit(_: auto, alloc: std.mem.Allocator, f: VisitField): !void;
    fn takeSource(_: auto): ([]u8)?;
}

export class WakerVisitor {
    task_id: u64?,
    op: WakeOp?,
    fn init(): WakerVisitor;
    fn visit(_: auto, f: VisitField);
}

export class PollOpVisitor {
    op_name: ([]u8)?,
    is_ready: bool?,
    fn init(): PollOpVisitor;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn visit(_: auto, alloc: std.mem.Allocator, f: VisitField): !void;
}

export class StateUpdateVisitor {
    meta_id: u64,
    op: UpdateOp?,
    unit: ([]u8)?,
    attr_name: ([]u8)?,
    attr_value: FieldValue?,
    inherit_child_attrs: bool,
    fn init(meta_id: u64): StateUpdateVisitor;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn visit(_: auto, alloc: std.mem.Allocator, f: VisitField): !void;
    fn intoUpdate(_: auto): AttributeUpdate?;
}

export enum ServerAddrKind {
    IpV4,
    IpV6,
    Unix
}

export class ServerAddr {
    kind: ServerAddrKind,
    host: &[]u8,
    port: u16,
    unix_path: &[]u8,
    fn defaultAddr(): ServerAddr;
    fn tcpV4(host: &[]u8, port: u16): ServerAddr;
    fn tcpV6(host: &[]u8, port: u16): ServerAddr;
    fn unix(path: &[]u8): ServerAddr;
    fn parse(raw: &[]u8): ServerAddr?;
    fn formatDisplay(alloc: std.mem.Allocator): ![]u8;
}

export class Builder {
    event_buffer_capacity: usize,
    client_buffer_capacity: usize,
    publish_interval_ms: u64,
    retention_ms: u64,
    server_addr: ServerAddr,
    recording_path: (&[]u8)?,
    filter_env_var: &[]u8,
    poll_duration_histogram_max_ns: u64,
    scheduled_duration_histogram_max_ns: u64,
    enable_self_trace: bool,
    enable_grpc_web: bool,
    fn init(): Builder;
    fn withEventBufferCapacity(_: auto, capacity: usize): &mut Builder;
    fn withClientBufferCapacity(_: auto, capacity: usize): &mut Builder;
    fn withPublishIntervalMs(_: auto, interval_ms: u64): &mut Builder;
    fn withRetentionMs(_: auto, retention_ms: u64): &mut Builder;
    fn withServerAddr(_: auto, addr: ServerAddr): &mut Builder;
    fn withRecordingPath(_: auto, path: &[]u8): &mut Builder;
    fn withFilterEnvVar(_: auto, env_var: &[]u8): &mut Builder;
    fn withPollDurationHistogramMaxNs(_: auto, max_ns: u64): &mut Builder;
    fn withScheduledDurationHistogramMaxNs(_: auto, max_ns: u64): &mut Builder;
    fn withSelfTrace(_: auto, enabled: bool): &mut Builder;
    fn withGrpcWeb(_: auto, enabled: bool): &mut Builder;
    fn applyEnvOverride(_: auto, key: &[]u8, value: &[]u8): bool;
    fn validate(): bool;
}

export enum Include {
    UpdatedOnly,
    All
}

export class EventCounts {
    tasks: u64,
    resources: u64,
    async_ops: u64,
    metadata: u64,
    fn init(): EventCounts;
    fn total(): u64;
    fn reset(_: auto);
}

export class TaskRecord {
    id: u64,
    meta_id: u64,
    kind: TaskKind,
    fields: std.ArrayList(Field),
    parents: std.ArrayList(u64),
    location: Location?,
    stats: TaskStatsRecorder,
    sent_new: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn toProtoTask(alloc: std.mem.Allocator): !ConsoleTask;
}

export class ResourceRecord {
    id: u64,
    meta_id: u64,
    concrete_type: []u8,
    kind: ResourceKind,
    location: Location?,
    parent_resource_id: u64?,
    is_internal: bool,
    stats: ResourceStatsRecorder,
    sent_new: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn toProtoResource(alloc: std.mem.Allocator): !Resource;
}

export class AsyncOpRecord {
    id: u64,
    meta_id: u64,
    source: []u8,
    parent_async_op_id: u64?,
    resource_id: u64?,
    stats: AsyncOpStatsRecorder,
    sent_new: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn toProtoAsyncOp(alloc: std.mem.Allocator): !AsyncOp;
}

export class PollOpRecord {
    meta_id: u64,
    resource_id: u64,
    name: []u8,
    task_id: u64,
    async_op_id: u64,
    is_ready: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn toProto(alloc: std.mem.Allocator): !PollOp;
}

export class Aggregator {
    anchor: TimeAnchor,
    retention_ns: u64,
    poll_max_ns: u64,
    scheduled_max_ns: u64,
    temporality: Temporality,
    tasks: std.ArrayList(TaskRecord),
    resources: std.ArrayList(ResourceRecord),
    async_ops: std.ArrayList(AsyncOpRecord),
    pending_poll_ops: std.ArrayList(PollOpRecord),
    dropped_counts: EventCounts,
    shrink_policy: ShrinkPolicy,
    publish_count: u64,
    fn init(anchor: TimeAnchor, retention_ms: u64, poll_max_ns: u64, scheduled_max_ns: u64): Aggregator;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn pause(_: auto);
    fn resumeLive(_: auto);
    fn isPaused(): bool;
    fn state(): State;
    fn taskCount(): usize;
    fn resourceCount(): usize;
    fn asyncOpCount(): usize;
    fn registerTask(_: auto, alloc: std.mem.Allocator, id: u64, meta_id: u64, kind: TaskKind, at_ns: u64, location: Location?): !void;
    fn findTask(_: auto, id: u64): (&mut TaskRecord)?;
    fn recordTaskWake(_: auto, id: u64, op: WakeOp, at_ns: u64, is_self_wake: bool): bool;
    fn recordTaskEnter(_: auto, id: u64, at_ns: u64): bool;
    fn recordTaskExit(_: auto, id: u64, at_ns: u64): bool;
    fn recordTaskClose(_: auto, id: u64, at_ns: u64): bool;
    fn registerResource(_: auto, alloc: std.mem.Allocator, id: u64, meta_id: u64, concrete_type: &[]u8, kind: ResourceKind, parent_id: u64?, is_internal: bool, inherit_child_attrs: bool, at_ns: u64): !void;
    fn findResource(_: auto, id: u64): (&mut ResourceRecord)?;
    fn updateResourceAttribute(_: auto, alloc: std.mem.Allocator, id: u64, upd: AttributeUpdate): !bool;
    fn recordResourceClose(_: auto, id: u64, at_ns: u64): bool;
    fn registerAsyncOp(_: auto, alloc: std.mem.Allocator, id: u64, meta_id: u64, source: &[]u8, parent_id: u64?, resource_id: u64?, at_ns: u64): !void;
    fn findAsyncOp(_: auto, id: u64): (&mut AsyncOpRecord)?;
    fn recordPollOp(_: auto, alloc: std.mem.Allocator, meta_id: u64, resource_id: u64, name: &[]u8, task_id: u64, async_op_id: u64, is_ready: bool): !void;
    fn buildUpdate(_: auto, alloc: std.mem.Allocator, now_ns: u64, include: Include): !Update;
    fn buildTaskDetails(_: auto, alloc: std.mem.Allocator, task_id: u64, now_ns: u64): !TaskDetails?;
    fn cleanupClosed(_: auto, alloc: std.mem.Allocator, now_ns: u64): usize;
}

export class CallsiteMeta {
    meta_id: u64,
    name: &[]u8,
    target: &[]u8,
    is_span: bool,
}

export enum SpanKind {
    Unknown,
    Task,
    Resource,
    AsyncOp,
    AsyncOpPoll
}

export class ActiveSpanEntry {
    span_id: u64,
    kind: SpanKind,
    parent_resource_id: u64?,
}

export class ConsoleLayer {
    callsites: CallsiteRegistry,
    span_stack: SpanStack,
    active_spans: std.ArrayList(ActiveSpanEntry),
    aggregator: Aggregator,
    recorder: Recorder?,
    config: Builder,
    next_span_id: u64,
    fn init(alloc: std.mem.Allocator, config: Builder, anchor: TimeAnchor): !ConsoleLayer;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn registerCallsite(_: auto, alloc: std.mem.Allocator, meta: CallsiteMeta): !bool;
    fn isSpawn(meta_id: u64): bool;
    fn isResource(meta_id: u64): bool;
    fn isAsyncOp(meta_id: u64): bool;
    fn lookupSpanKind(span_id: u64): SpanKind;
    fn currentTaskId(): u64?;
    fn currentResourceId(): u64?;
    fn currentAsyncOpId(): u64?;
    fn onNewSpan(_: auto, alloc: std.mem.Allocator, meta_id: u64, at_ns: u64, fields: &[]VisitField): !u64;
    fn onEnter(_: auto, alloc: std.mem.Allocator, span_id: u64, at_ns: u64): !void;
    fn onExit(_: auto, alloc: std.mem.Allocator, span_id: u64, at_ns: u64): !void;
    fn onClose(_: auto, alloc: std.mem.Allocator, span_id: u64, at_ns: u64): !void;
    fn onEvent(_: auto, alloc: std.mem.Allocator, meta_id: u64, at_ns: u64, fields: &[]VisitField): !void;
}

export class Server {
    addr: ServerAddr,
    grpc_config: InstrumentServerConfig,
    enable_grpc_web: bool,
    fn init(config: Builder): Server;
    fn bindAddr(): ServerAddr;
    fn routeRpc(path: &[]u8): InstrumentMethod?;
    fn handlePause(layer: &mut ConsoleLayer): State;
    fn handleResume(layer: &mut ConsoleLayer): State;
    fn handleWatchUpdates(layer: &mut ConsoleLayer, alloc: std.mem.Allocator, now_ns: u64, full: bool): !Update;
    fn handleWatchTaskDetails(layer: &mut ConsoleLayer, alloc: std.mem.Allocator, task_id: u64, now_ns: u64): !TaskDetails?;
}

export class IdDataEntry {
    id: u64,
    meta_id: u64,
    unsent_new: bool,
    dirty: bool,
    created_at_ns: u64,
    dropped_at_ns: u64?,
    tag: u32,
    fn init(id: u64, meta_id: u64, created_at_ns: u64, tag: u32): IdDataEntry;
    fn isClosed(): bool;
    fn markDirty(_: auto);
    fn markClosed(_: auto, at_ns: u64);
    fn takeUnsentNew(_: auto): bool;
    fn takeDirty(_: auto): bool;
}

export enum IdDataInclude {
    UpdatedOnly,
    All
}

export class IdDataSummary {
    total: usize,
    active: usize,
    closed: usize,
    dirty: usize,
    unsent_new: usize,
}

export class IdDataTable {
    entries: std.ArrayList(IdDataEntry),
    policy: ShrinkPolicy,
    total_inserted: u64,
    total_purged: u64,
    fn init(): IdDataTable;
    fn withPolicy(policy: ShrinkPolicy): IdDataTable;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn len(): usize;
    fn isEmpty(): bool;
    fn insert(_: auto, alloc: std.mem.Allocator, entry: IdDataEntry): !void;
    fn get(_: auto, id: u64): (&mut IdDataEntry)?;
    fn contains(id: u64): bool;
    fn markDirty(_: auto, id: u64): bool;
    fn markClosed(_: auto, id: u64, at_ns: u64): bool;
    fn sinceLastUpdate(_: auto, alloc: std.mem.Allocator): ![]u64;
    fn allIds(alloc: std.mem.Allocator): ![]u64;
    fn collectIds(_: auto, alloc: std.mem.Allocator, include: IdDataInclude): ![]u64;
    fn dropClosed(_: auto, alloc: std.mem.Allocator, now_ns: u64, retention_ns: u64): usize;
    fn summarize(): IdDataSummary;
}

export class SyncMutex {
    locked: bool,
    acquisitions: u64,
    contentions: u64,
    fn init(): SyncMutex;
    fn tryLock(_: auto): bool;
    fn unlock(_: auto);
    fn isLocked(): bool;
    fn acquisitionCount(): u64;
    fn contentionCount(): u64;
}

export class SyncRwLock {
    readers: u32,
    writer: bool,
    read_ops: u64,
    write_ops: u64,
    fn init(): SyncRwLock;
    fn tryRead(_: auto): bool;
    fn releaseRead(_: auto);
    fn tryWrite(_: auto): bool;
    fn releaseWrite(_: auto);
    fn activeReaders(): u32;
    fn hasWriter(): bool;
}

export class FlushSignal {
    triggered: bool,
    flush_count: u64,
    high_watermark_hits: u64,
    fn init(): FlushSignal;
    fn trigger(_: auto);
    fn takeTriggered(_: auto): bool;
    fn isPending(): bool;
    fn flushCount(): u64;
}

export enum AggregatorCommandTag {
    InstrumentWatch,
    TaskDetailsWatch,
    StateWatch,
    Pause,
    Resume
}

export class AggregatorCommand {
    tag: AggregatorCommandTag,
    subscriber_id: u64,
    target_task_id: u64,
    fn pause(): AggregatorCommand;
    fn resumeCmd(): AggregatorCommand;
    fn watchUpdates(subscriber_id: u64): AggregatorCommand;
    fn watchTaskDetails(subscriber_id: u64, task_id: u64): AggregatorCommand;
    fn watchState(subscriber_id: u64): AggregatorCommand;
}

export class CommandQueue {
    items_list: std.ArrayList(AggregatorCommand),
    capacity: usize,
    dropped: u64,
    fn init(capacity: usize): CommandQueue;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn push(_: auto, alloc: std.mem.Allocator, cmd: AggregatorCommand): !bool;
    fn pop(_: auto): AggregatorCommand?;
    fn len(): usize;
    fn isEmpty(): bool;
}

export enum LevelFilter {
    Off = 0,
    Error = 1,
    Warn = 2,
    Info = 3,
    Debug = 4,
    Trace = 5
}

export class FilterDirective {
    target: []u8,
    level: LevelFilter,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn matchesTarget(target: &[]u8): bool;
}

export class ConsoleFilter {
    directives: std.ArrayList(FilterDirective),
    default_level: LevelFilter,
    fn init(): ConsoleFilter;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn defaultConsole(alloc: std.mem.Allocator): !ConsoleFilter;
    fn parse(alloc: std.mem.Allocator, spec: &[]u8): !ConsoleFilter;
    fn addDirective(_: auto, alloc: std.mem.Allocator, target: &[]u8, level: LevelFilter): !void;
    fn ensureTokioTrace(_: auto, alloc: std.mem.Allocator): !void;
    fn isEnabled(target: &[]u8, level: LevelFilter): bool;
    fn directiveCount(): usize;
    fn toSpecString(alloc: std.mem.Allocator): ![]u8;
}

export enum BufferedEventKind {
    Metadata,
    Spawn,
    Resource,
    AsyncOp,
    PollOp,
    Enter,
    Exit,
    Close,
    Wake,
    StateUpdate
}

export class BufferedEvent {
    kind: BufferedEventKind,
    entity_id: u64,
    meta_id: u64,
    at_ns: u64,
    aux_u64: u64,
    aux_bool: bool,
}

export class EventRingBuffer {
    slots: []BufferedEvent,
    head: usize,
    tail: usize,
    count: usize,
    capacity: usize,
    high_watermark: usize,
    dropped_tasks: u64,
    dropped_resources: u64,
    dropped_async_ops: u64,
    dropped_other: u64,
    flush_signal: FlushSignal,
    fn init(alloc: std.mem.Allocator, capacity: usize): !EventRingBuffer;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn len(): usize;
    fn isEmpty(): bool;
    fn isFull(): bool;
    fn totalDropped(): u64;
    fn push(_: auto, ev: BufferedEvent): bool;
    fn pop(_: auto): BufferedEvent?;
    fn drainBatch(_: auto, out_buf: []BufferedEvent): usize;
}

export class UpdateSubscription {
    id: u64,
    capacity: usize,
    delivered_updates: u64,
    dropped_updates: u64,
    closed: bool,
    needs_initial_snapshot: bool,
    fn init(id: u64, capacity: usize): UpdateSubscription;
    fn markDelivered(_: auto);
    fn close(_: auto);
}

export class TaskDetailsSubscription {
    id: u64,
    task_id: u64,
    delivered: u64,
    closed: bool,
    fn init(id: u64, task_id: u64): TaskDetailsSubscription;
    fn close(_: auto);
}

export class StateSubscription {
    id: u64,
    last_temporality: Temporality,
    delivered: u64,
    closed: bool,
    fn init(id: u64, initial: Temporality): StateSubscription;
    fn notify(_: auto, current: Temporality): bool;
    fn close(_: auto);
}

export class WatchRegistry {
    next_sub_id: u64,
    update_subs: std.ArrayList(UpdateSubscription),
    detail_subs: std.ArrayList(TaskDetailsSubscription),
    state_subs: std.ArrayList(StateSubscription),
    fn init(): WatchRegistry;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn subscribeUpdates(_: auto, alloc: std.mem.Allocator, capacity: usize): !u64;
    fn subscribeTaskDetails(_: auto, alloc: std.mem.Allocator, task_id: u64): !u64;
    fn subscribeState(_: auto, alloc: std.mem.Allocator, initial: Temporality): !u64;
    fn unsubscribe(_: auto, sub_id: u64): bool;
    fn broadcastState(_: auto, current: Temporality): usize;
    fn recordUpdatePublish(_: auto): usize;
    fn pruneClosed(_: auto): usize;
    fn activeWatcherCount(): usize;
}

export class StoredMetadata {
    id: u64,
    name: []u8,
    target: []u8,
    module_path: []u8,
    file: ([]u8)?,
    line: u32?,
    column: u32?,
    kind: MetadataKind,
    level: MetadataLevel,
    field_names: std.ArrayList([]u8),
    sent_to_live: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn fieldIndex(name: &[]u8): u64?;
    fn toProtoNewMetadata(alloc: std.mem.Allocator): !NewMetadata;
}

export class MetadataInput {
    id: u64,
    name: &[]u8,
    target: &[]u8,
    module_path: &[]u8,
    file: (&[]u8)?,
    line: u32?,
    column: u32?,
    kind: MetadataKind,
    level: MetadataLevel,
    field_names: &[]&[]u8,
}

export class MetadataRegistry {
    entries: std.ArrayList(StoredMetadata),
    total_registrations: u64,
    duplicate_registrations: u64,
    fn init(): MetadataRegistry;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn len(): usize;
    fn isEmpty(): bool;
    fn contains(meta_id: u64): bool;
    fn get(_: auto, meta_id: u64): (&mut StoredMetadata)?;
    fn register(_: auto, alloc: std.mem.Allocator, input: MetadataInput): !bool;
    fn pendingCount(): usize;
    fn takePendingProto(_: auto, alloc: std.mem.Allocator): !RegisterMetadata;
    fn buildFullProto(alloc: std.mem.Allocator): !RegisterMetadata;
    fn findIdsByTarget(alloc: std.mem.Allocator, target: &[]u8): ![]u64;
    fn countByKind(kind: MetadataKind): usize;
}

