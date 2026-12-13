// Type definitions for CP

export error WireErr { UnexpectedEof, VarintOverflow, InvalidWireType, InvalidEnumValue, OutOfMemory }

export enum WireType {
    Varint = 0,
    Fixed64 = 1,
    LengthDelimited = 2,
    StartGroup = 3,
    EndGroup = 4,
    Fixed32 = 5
}

export class WireTag {
    field_number: u32,
    wire_type: WireType,
}

export class Timestamp {
    seconds: i64,
    nanos: i32,
    fn zero(): Timestamp;
    fn fromNanos(total_nanos: i128): Timestamp;
    fn fromMillis(total_ms: i64): Timestamp;
    fn toNanos(): i128;
    fn eql(other: Timestamp): bool;
    fn encode(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator): !void;
    fn decode(data: &[]u8): !Timestamp;
}

export class Duration {
    seconds: i64,
    nanos: i32,
    fn zero(): Duration;
    fn fromNanos(total_nanos: u64): Duration;
    fn fromMillis(total_ms: u64): Duration;
    fn toNanos(): i128;
    fn eql(other: Duration): bool;
    fn encode(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator): !void;
    fn decode(data: &[]u8): !Duration;
}

export fn zigzagEncode64(v: i64): u64;
export fn zigzagDecode64(v: u64): i64;
export fn writeVarint(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator, value: u64): !void;
export fn writeTag(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator, field_number: u32, wire_type: WireType): !void;
export fn writeBytesField(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator, field_number: u32, bytes: &[]u8): !void;
export fn writeStringField(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator, field_number: u32, s: &[]u8): !void;
export fn writeU64Field(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator, field_number: u32, v: u64): !void;
export fn writeU32Field(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator, field_number: u32, v: u32): !void;
export fn writeI32Field(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator, field_number: u32, v: i32): !void;
export fn writeSint64Field(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator, field_number: u32, v: i64): !void;
export fn writeBoolField(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator, field_number: u32, v: bool): !void;
export class WireReader {
    data: &[]u8,
    pos: usize,
    fn init(data: &[]u8): WireReader;
    fn isEof(): bool;
    fn remaining(): usize;
    fn readVarint(_: auto): !u64;
    fn readTag(_: auto): !WireTag;
    fn readBytes(_: auto): !&[]u8;
    fn readBool(_: auto): !bool;
    fn readU32(_: auto): !u32;
    fn readI32(_: auto): !i32;
    fn readSint64(_: auto): !i64;
    fn skipField(_: auto, wire_type: WireType): !void;
}

export fn dupeStr(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
export class Id {
    id: u64,
    fn fromU64(id: u64): Id;
    fn intoU64(): u64;
    fn eql(other: Id): bool;
    fn encode(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator): !void;
    fn decode(data: &[]u8): !Id;
}

export class MetaId {
    id: u64,
    fn fromU64(id: u64): MetaId;
    fn eql(other: MetaId): bool;
    fn encode(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator): !void;
    fn decode(data: &[]u8): !MetaId;
}

export class SpanId {
    id: u64,
    fn fromU64(id: u64): SpanId;
    fn intoU64(): u64;
    fn eql(other: SpanId): bool;
    fn encode(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator): !void;
    fn decode(data: &[]u8): !SpanId;
}

export class Location {
    file: (&[]u8)?,
    module_path: (&[]u8)?,
    line: u32?,
    column: u32?,
    fn init(file: (&[]u8)?, module_path: (&[]u8)?, line: u32?, column: u32?): Location;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn formatDisplay(alloc: std.mem.Allocator): ![]u8;
    fn encode(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator): !void;
    fn decode(alloc: std.mem.Allocator, data: &[]u8): !Location;
}

export enum FieldNameTag {
    StrName = 1,
    NameIdx = 2
}

export class FieldName {
    tag: FieldNameTag,
    str_name: &[]u8,
    name_idx: u64,
    fn fromStr(s: &[]u8): FieldName;
    fn fromIdx(idx: u64): FieldName;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum FieldValueTag {
    DebugVal = 3,
    StrVal = 4,
    U64Val = 5,
    I64Val = 6,
    BoolVal = 7
}

export class FieldValue {
    tag: FieldValueTag,
    str_val: &[]u8,
    u64_val: u64,
    i64_val: i64,
    bool_val: bool,
    fn fromDebug(s: &[]u8): FieldValue;
    fn fromStr(s: &[]u8): FieldValue;
    fn fromU64(v: u64): FieldValue;
    fn fromI64(v: i64): FieldValue;
    fn fromBool(v: bool): FieldValue;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn formatDisplay(alloc: std.mem.Allocator): ![]u8;
}

export class Field {
    name: FieldName?,
    value: FieldValue?,
    metadata_id: MetaId?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn formatDisplay(alloc: std.mem.Allocator): ![]u8;
    fn encode(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator): !void;
    fn decode(alloc: std.mem.Allocator, data: &[]u8): !Field;
}

export class Span {
    id: SpanId?,
    metadata_id: MetaId?,
    fields: std.ArrayList(Field),
    at: Timestamp?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn encode(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator): !void;
    fn decode(alloc: std.mem.Allocator, data: &[]u8): !Span;
}

export enum MetadataKind {
    Span = 0,
    Event = 1
}

export enum MetadataLevel {
    Error = 0,
    Warn = 1,
    Info = 2,
    Debug = 3,
    Trace = 4
}

export class Metadata {
    name: &[]u8,
    target: &[]u8,
    module_path: &[]u8,
    location: Location?,
    kind: i32,
    level: i32,
    field_names: std.ArrayList([]const u8),
    fn kindEnum(): MetadataKind;
    fn levelEnum(): MetadataLevel;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn encode(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator): !void;
    fn decode(alloc: std.mem.Allocator, data: &[]u8): !Metadata;
}

export class NewMetadata {
    id: MetaId?,
    metadata: Metadata?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn encode(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator): !void;
    fn decode(alloc: std.mem.Allocator, data: &[]u8): !NewMetadata;
}

export class RegisterMetadata {
    metadata: std.ArrayList(NewMetadata),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn encode(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator): !void;
    fn decode(alloc: std.mem.Allocator, data: &[]u8): !RegisterMetadata;
}

export class PollStats {
    polls: u64,
    first_poll: Timestamp?,
    last_poll_started: Timestamp?,
    last_poll_ended: Timestamp?,
    busy_time: Duration?,
    fn encode(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator): !void;
    fn decode(data: &[]u8): !PollStats;
}

export class Attribute {
    field: Field?,
    unit: (&[]u8)?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn encode(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator): !void;
    fn decode(alloc: std.mem.Allocator, data: &[]u8): !Attribute;
}

export enum TaskKind {
    Spawn = 0,
    Blocking = 1
}

export class DurationHistogram {
    raw_histogram: &[]u8,
    max_value: u64,
    high_outliers: u64,
    highest_outlier: u64?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn encode(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator): !void;
    fn decode(alloc: std.mem.Allocator, data: &[]u8): !DurationHistogram;
}

export class TaskStats {
    created_at: Timestamp?,
    dropped_at: Timestamp?,
    wakes: u64,
    waker_clones: u64,
    waker_drops: u64,
    last_wake: Timestamp?,
    poll_stats: PollStats?,
    self_wakes: u64,
    scheduled_time: Duration?,
    fn encode(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator): !void;
    fn decode(data: &[]u8): !TaskStats;
}

export class ConsoleTask {
    id: Id?,
    metadata: MetaId?,
    kind: i32,
    fields: std.ArrayList(Field),
    parents: std.ArrayList(SpanId),
    location: Location?,
    fn kindEnum(): TaskKind;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn encode(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator): !void;
    fn decode(alloc: std.mem.Allocator, data: &[]u8): !ConsoleTask;
}

export enum PollTimesHistogramTag {
    LegacyHistogram = 3,
    Histogram = 4
}

export class PollTimesHistogram {
    tag: PollTimesHistogramTag,
    legacy_histogram: &[]u8,
    histogram: DurationHistogram,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class TaskDetails {
    task_id: Id?,
    now: Timestamp?,
    scheduled_times_histogram: DurationHistogram?,
    poll_times_histogram: PollTimesHistogram?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn encode(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator): !void;
    fn decode(alloc: std.mem.Allocator, data: &[]u8): !TaskDetails;
}

export class TaskStatsEntry {
    key: u64,
    value: TaskStats,
}

export class TaskUpdate {
    new_tasks: std.ArrayList(ConsoleTask),
    stats_update: std.ArrayList(TaskStatsEntry),
    dropped_events: u64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn encode(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator): !void;
    fn decode(alloc: std.mem.Allocator, data: &[]u8): !TaskUpdate;
}

export enum KnownResourceKind {
    Timer = 0
}

export enum ResourceKindTag {
    Known = 1,
    Other = 2
}

export class ResourceKind {
    tag: ResourceKindTag,
    known: i32,
    other: &[]u8,
    fn fromKnown(k: KnownResourceKind): ResourceKind;
    fn fromOther(s: &[]u8): ResourceKind;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn encode(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator): !void;
    fn decode(alloc: std.mem.Allocator, data: &[]u8): !ResourceKind;
}

export class ResourceStats {
    created_at: Timestamp?,
    dropped_at: Timestamp?,
    attributes: std.ArrayList(Attribute),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn encode(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator): !void;
    fn decode(alloc: std.mem.Allocator, data: &[]u8): !ResourceStats;
}

export class PollOp {
    metadata: MetaId?,
    resource_id: Id?,
    name: &[]u8,
    task_id: Id?,
    async_op_id: Id?,
    is_ready: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn encode(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator): !void;
    fn decode(alloc: std.mem.Allocator, data: &[]u8): !PollOp;
}

export class Resource {
    id: Id?,
    metadata: MetaId?,
    concrete_type: &[]u8,
    kind: ResourceKind?,
    location: Location?,
    parent_resource_id: Id?,
    is_internal: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn encode(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator): !void;
    fn decode(alloc: std.mem.Allocator, data: &[]u8): !Resource;
}

export class ResourceStatsEntry {
    key: u64,
    value: ResourceStats,
}

export class ResourceUpdate {
    new_resources: std.ArrayList(Resource),
    stats_update: std.ArrayList(ResourceStatsEntry),
    new_poll_ops: std.ArrayList(PollOp),
    dropped_events: u64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn encode(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator): !void;
    fn decode(alloc: std.mem.Allocator, data: &[]u8): !ResourceUpdate;
}

export class AsyncOpStats {
    created_at: Timestamp?,
    dropped_at: Timestamp?,
    task_id: Id?,
    poll_stats: PollStats?,
    attributes: std.ArrayList(Attribute),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn encode(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator): !void;
    fn decode(alloc: std.mem.Allocator, data: &[]u8): !AsyncOpStats;
}

export class AsyncOp {
    id: Id?,
    metadata: MetaId?,
    source: &[]u8,
    parent_async_op_id: Id?,
    resource_id: Id?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn encode(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator): !void;
    fn decode(alloc: std.mem.Allocator, data: &[]u8): !AsyncOp;
}

export class AsyncOpStatsEntry {
    key: u64,
    value: AsyncOpStats,
}

export class AsyncOpUpdate {
    new_async_ops: std.ArrayList(AsyncOp),
    stats_update: std.ArrayList(AsyncOpStatsEntry),
    dropped_events: u64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn encode(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator): !void;
    fn decode(alloc: std.mem.Allocator, data: &[]u8): !AsyncOpUpdate;
}

export enum Temporality {
    Live = 0,
    Paused = 1
}

export class InstrumentRequest {
    fn encode(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator): !void;
    fn decode(data: &[]u8): !InstrumentRequest;
}

export class TaskDetailsRequest {
    id: Id?,
    fn encode(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator): !void;
    fn decode(data: &[]u8): !TaskDetailsRequest;
}

export class PauseRequest {
    fn encode(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator): !void;
    fn decode(data: &[]u8): !PauseRequest;
}

export class ResumeRequest {
    fn encode(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator): !void;
    fn decode(data: &[]u8): !ResumeRequest;
}

export class StateRequest {
    fn encode(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator): !void;
    fn decode(data: &[]u8): !StateRequest;
}

export class State {
    temporality: i32,
    fn temporalityEnum(): Temporality;
    fn encode(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator): !void;
    fn decode(data: &[]u8): !State;
}

export class PauseResponse {
    fn encode(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator): !void;
    fn decode(data: &[]u8): !PauseResponse;
}

export class ResumeResponse {
    fn encode(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator): !void;
    fn decode(data: &[]u8): !ResumeResponse;
}

export class Update {
    now: Timestamp?,
    task_update: TaskUpdate?,
    resource_update: ResourceUpdate?,
    async_op_update: AsyncOpUpdate?,
    new_metadata: RegisterMetadata?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn encode(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator): !void;
    fn decode(alloc: std.mem.Allocator, data: &[]u8): !Update;
}

export enum InstrumentMethod {
    WatchUpdates,
    WatchTaskDetails,
    WatchState,
    Pause,
    Resume
}

export class InstrumentClientConfig {
    origin: &[]u8,
    max_decoding_message_size: usize?,
    max_encoding_message_size: usize?,
    accept_gzip: bool,
    send_gzip: bool,
    fn init(origin: &[]u8): InstrumentClientConfig;
    fn withMaxDecodingSize(_: auto, limit: usize): &mut InstrumentClientConfig;
    fn withMaxEncodingSize(_: auto, limit: usize): &mut InstrumentClientConfig;
}

export class InstrumentServerConfig {
    service_name: &[]u8,
    max_decoding_message_size: usize?,
    max_encoding_message_size: usize?,
    accept_gzip: bool,
    send_gzip: bool,
    fn init(): InstrumentServerConfig;
    fn routePath(path: &[]u8): InstrumentMethod?;
}

export class WatchRequest {
    filter: &[]u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn encode(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator): !void;
    fn decode(alloc: std.mem.Allocator, data: &[]u8): !WatchRequest;
}

export class ThreadNameEntry {
    thread_id: u64,
    name: &[]u8,
}

export class RegisterThreads {
    names: std.ArrayList(ThreadNameEntry),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn encode(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator): !void;
    fn decode(alloc: std.mem.Allocator, data: &[]u8): !RegisterThreads;
}

export class Enter {
    span_id: SpanId?,
    thread_id: u64,
    at: Timestamp?,
    fn encode(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator): !void;
    fn decode(data: &[]u8): !Enter;
}

export class Exit {
    span_id: SpanId?,
    thread_id: u64,
    at: Timestamp?,
    fn encode(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator): !void;
    fn decode(data: &[]u8): !Exit;
}

export class Close {
    span_id: SpanId?,
    at: Timestamp?,
    fn encode(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator): !void;
    fn decode(data: &[]u8): !Close;
}

export enum TraceEventTag {
    None = 0,
    RegisterThread = 1,
    RegisterMetadata = 2,
    NewSpan = 3,
    EnterSpan = 4,
    ExitSpan = 5,
    CloseSpan = 6
}

export class TraceEvent {
    tag: TraceEventTag,
    register_thread: RegisterThreads,
    register_metadata: RegisterMetadata,
    new_span: Span,
    enter_span: Enter,
    exit_span: Exit,
    close_span: Close,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn encode(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator): !void;
    fn decode(alloc: std.mem.Allocator, data: &[]u8): !TraceEvent;
}

export class TraceClientConfig {
    origin: &[]u8,
    max_decoding_message_size: usize?,
    max_encoding_message_size: usize?,
    fn init(origin: &[]u8): TraceClientConfig;
}

export class TraceServerConfig {
    service_name: &[]u8,
    max_decoding_message_size: usize?,
    max_encoding_message_size: usize?,
    fn init(): TraceServerConfig;
    fn isWatchPath(path: &[]u8): bool;
}

