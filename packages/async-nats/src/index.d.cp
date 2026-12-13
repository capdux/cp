// Type definitions for CP

export error NatsErr { InvalidSubject, InvalidHeader, InvalidProtocol, InvalidServerAddr, InvalidCredentials, InvalidNKey, ConnectionClosed, Disconnected, Timeout, NoResponders, MaxPayloadExceeded, SubscriptionClosed, StreamNotFound, StreamAlreadyExists, ConsumerNotFound, ConsumerAlreadyExists, MessageNotFound, WrongLastSequence, WrongLastMsgId, DuplicateMessage, BucketNotFound, KeyNotFound, KeyAlreadyExists, KeyWrongLastRevision, ObjectNotFound, DigestMismatch, BucketSealed, ServiceNotFound, EndpointNotFound, InvalidJson, BufferTooShort, OutOfMemory }

export class StatusCode {
    code: u16,
    fn fromU16(c: u16): StatusCode;
    fn asU16(): u16;
    fn isInformational(): bool;
    fn isSuccess(): bool;
    fn isClientError(): bool;
    fn isServerError(): bool;
    fn eql(other: StatusCode): bool;
    fn canonicalReason(): string;
}

export class JsErrorCode {
    code: u32,
    http_status: u16,
    description: string,
}

export class JetStreamError {
    http_code: u16,
    err_code: u32,
    description: string,
    fn init(http_code: u16, err_code: u32, desc: string): JetStreamError;
    fn isNotFound(): bool;
}

export class ServiceError {
    code: u16,
    status: string,
    fn init(code: u16, status: string): ServiceError;
}

export fn isValidPublishSubject(subject: string): bool;
export fn isValidSubscribeSubject(subject: string): bool;
export fn subjectMatches(pattern: string, subject: string): bool;
export class Subject {
    raw: []u8,
    fn init(alloc: std.mem.Allocator, s: string): !Subject;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn asStr(): string;
    fn matches(concrete: string): bool;
}

export class Nuid {
    prefix: [NUID_PREFIX_LEN]u8,
    seq: u64,
    inc: u64,
    fn init(): Nuid;
    fn randomizePrefix(_: auto);
    fn resetSequential(_: auto);
    fn next(_: auto): [NUID_TOTAL_LEN]u8;
    fn newInbox(_: auto, alloc: std.mem.Allocator, prefix: string): ![]u8;
}

export class HeaderEntry {
    name: []u8,
    value: []u8,
}

export class HeaderMap {
    alloc: std.mem.Allocator,
    entries: std.ArrayListUnmanaged(HeaderEntry),
    status: StatusCode?,
    description: ([]u8)?,
    fn init(alloc: std.mem.Allocator): HeaderMap;
    fn deinit(_: auto);
    fn clone(alloc: std.mem.Allocator): !HeaderMap;
    fn len(): usize;
    fn isEmpty(): bool;
    fn insert(_: auto, name: string, value: string): !void;
    fn append(_: auto, name: string, value: string): !void;
    fn get(name: string): string?;
    fn contains(name: string): bool;
    fn remove(_: auto, name: string): bool;
    fn encode(alloc: std.mem.Allocator): ![]u8;
    fn parse(alloc: std.mem.Allocator, raw: &[]u8): !HeaderMap;
}

export class ServerInfo {
    server_id: []u8,
    server_name: []u8,
    version: []u8,
    proto: i32,
    host: []u8,
    port: u16,
    headers: bool,
    max_payload: usize,
    jetstream: bool,
    tls_required: bool,
    auth_required: bool,
}

export class ConnectInfo {
    verbose: bool,
    pedantic: bool,
    tls_required: bool,
    lang: string,
    version: string,
    protocol: u8,
    echo: bool,
    headers: bool,
    no_responders: bool,
    name: string?,
    auth_token: string?,
    user: string?,
    pass: string?,
    fn encodeConnectOp(alloc: std.mem.Allocator): ![]u8;
}

export fn encodePub(alloc: std.mem.Allocator, subject: string, reply: string?, payload: &[]u8): ![]u8;
export fn encodeHPub(alloc: std.mem.Allocator, subject: string, reply: string?, headers: &HeaderMap, payload: &[]u8): ![]u8;
export fn encodeSub(alloc: std.mem.Allocator, subject: string, queue_group: string?, sid: u64): ![]u8;
export fn encodeUnsub(alloc: std.mem.Allocator, sid: u64, max_msgs: u64?): ![]u8;
export enum ServerOpKind {
    Info,
    Msg,
    HMsg,
    Ping,
    Pong,
    Ok,
    Err
}

export class ParsedServerOp {
    kind: ServerOpKind,
    consumed: usize,
    subject: &[]u8,
    sid: u64,
    reply: (&[]u8)?,
    headers_raw: &[]u8,
    payload: &[]u8,
    text: &[]u8,
}

export fn parseServerOp(buf: &[]u8): !ParsedServerOp?;
export class ServerAddr {
    scheme: []u8,
    host: []u8,
    port: u16,
    username: ([]u8)?,
    password: ([]u8)?,
    fn parse(alloc: std.mem.Allocator, input: string): !ServerAddr;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isTls(): bool;
}

export class NatsMessage {
    alloc: std.mem.Allocator,
    subject: []u8,
    reply: ([]u8)?,
    payload: []u8,
    headers: HeaderMap?,
    status: StatusCode?,
    description: ([]u8)?,
    length: usize,
    fn init(alloc: std.mem.Allocator, subject: string, reply: string?, payload: &[]u8, headers: HeaderMap?): !NatsMessage;
    fn deinit(_: auto);
    fn clone(alloc: std.mem.Allocator): !NatsMessage;
}

export class Statistics {
    in_bytes: u64,
    out_bytes: u64,
    in_messages: u64,
    out_messages: u64,
    reconnects: u64,
}

export class SubscriptionEntry {
    sid: u64,
    subject: []u8,
    queue_group: ([]u8)?,
    max_msgs: u64?,
    delivered: u64,
    active: bool,
    inbox: std.ArrayListUnmanaged(NatsMessage),
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Client {
    alloc: std.mem.Allocator,
    subs: std.ArrayListUnmanaged(SubscriptionEntry),
    next_sid: u64,
    queue_rr: u64,
    nuid: Nuid,
    stats: Statistics,
    max_payload: usize,
    closed: bool,
    fn connectLocal(alloc: std.mem.Allocator): Client;
    fn deinit(_: auto);
    fn close(_: auto);
    fn newInbox(_: auto, alloc: std.mem.Allocator): ![]u8;
    fn subscribe(_: auto, subject: string): !u64;
    fn queueSubscribe(_: auto, subject: string, queue_group: string?): !u64;
    fn unsubscribe(_: auto, sid: u64, max_msgs: u64?): !void;
    fn publish(_: auto, subject: string, payload: &[]u8): !void;
    fn publishWithReply(_: auto, subject: string, reply: string, payload: &[]u8): !void;
    fn publishWithHeaders(_: auto, subject: string, headers: &HeaderMap, payload: &[]u8): !void;
    fn publishFull(_: auto, subject: string, reply: string?, headers: (&HeaderMap)?, payload: &[]u8): !void;
    fn deliverToSub(_: auto, sub: &mut SubscriptionEntry, subject: string, reply: string?, headers: (&HeaderMap)?, payload: &[]u8): !void;
    fn nextMessage(_: auto, sid: u64): NatsMessage?;
    fn pendingCount(sid: u64): usize;
}

export enum RetentionPolicy {
    Limits,
    Interest,
    WorkQueue
}

export enum DiscardPolicy {
    Old,
    New
}

export enum StorageType {
    File,
    Memory
}

export enum CompressionKind {
    None,
    S2
}

export class StreamConfig {
    name: string,
    subjects: &[]string,
    retention: RetentionPolicy,
    discard: DiscardPolicy,
    storage: StorageType,
    compression: CompressionKind,
    max_messages: i64,
    max_messages_per_subject: i64,
    max_bytes: i64,
    max_age_ns: u64,
    max_msg_size: i32,
    num_replicas: usize,
    duplicate_window_ns: u64,
    allow_direct: bool,
    allow_rollup: bool,
    deny_delete: bool,
    deny_purge: bool,
    sealed: bool,
}

export class StreamState {
    messages: u64,
    bytes: u64,
    first_sequence: u64,
    last_sequence: u64,
    consumer_count: usize,
    deleted_count: u64,
}

export class PublishAck {
    stream: string,
    sequence: u64,
    domain: string,
    duplicate: bool,
}

export class StoredMessage {
    sequence: u64,
    subject: []u8,
    payload: []u8,
    headers: HeaderMap?,
    msg_id: ([]u8)?,
    timestamp_ns: i64,
    deleted: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class JetStreamStream {
    alloc: std.mem.Allocator,
    name: []u8,
    subjects: std.ArrayListUnmanaged([]u8),
    config: StreamConfig,
    messages: std.ArrayListUnmanaged(StoredMessage),
    msg_id_index: std.StringHashMapUnmanaged(u64),
    last_seq_by_subject: std.StringHashMapUnmanaged(u64),
    last_seq: u64,
    total_bytes: u64,
    live_count: u64,
    deleted_count: u64,
    fn init(alloc: std.mem.Allocator, cfg: StreamConfig): !JetStreamStream;
    fn deinit(_: auto);
    fn matchesSubject(subject: string): bool;
    fn state(): StreamState;
    fn publish(_: auto, subject: string, headers: (&HeaderMap)?, payload: &[]u8): !PublishAck;
    fn enforceLimits(_: auto);
    fn getMessage(sequence: u64): (&StoredMessage)?;
    fn getLastMessageForSubject(subject: string): (&StoredMessage)?;
    fn deleteMessage(_: auto, sequence: u64): !bool;
    fn purge(_: auto, filter_subject: string?): !u64;
    fn seal(_: auto);
}

export enum AckPolicy {
    Explicit,
    None,
    All
}

export enum DeliverPolicy {
    All,
    Last,
    New,
    ByStartSequence,
    LastPerSubject
}

export enum AckKind {
    Ack,
    Nak,
    Progress,
    Term
}

export class ConsumerConfig {
    durable_name: string?,
    filter_subject: string,
    ack_policy: AckPolicy,
    deliver_policy: DeliverPolicy,
    opt_start_seq: u64,
    max_deliver: i64,
    max_ack_pending: i64,
}

export class ConsumerInfo {
    stream_name: string,
    name: string,
    delivered_stream_seq: u64,
    ack_floor_stream_seq: u64,
    num_ack_pending: usize,
    num_redelivered: u64,
}

export class PullConsumer {
    alloc: std.mem.Allocator,
    name: []u8,
    config: ConsumerConfig,
    stream: &mut JetStreamStream,
    next_stream_seq: u64,
    delivered_seq: u64,
    ack_floor: u64,
    pending_acks: std.AutoHashMapUnmanaged(u64, u64),
    redeliver_queue: std.ArrayListUnmanaged(u64),
    num_redelivered: u64,
    fn init(alloc: std.mem.Allocator, stream: &mut JetStreamStream, cfg: ConsumerConfig): !PullConsumer;
    fn deinit(_: auto);
    fn fetch(_: auto, alloc: std.mem.Allocator, max_messages: usize): ![]&StoredMessage;
    fn ack(_: auto, stream_seq: u64, kind: AckKind): !void;
    fn info(): ConsumerInfo;
}

export enum KvOperation {
    Put,
    Delete,
    Purge
}

export class KvEntry {
    bucket: string,
    key: string,
    value: &[]u8,
    revision: u64,
    operation: KvOperation,
}

export class KvStore {
    alloc: std.mem.Allocator,
    bucket: []u8,
    prefix: []u8,
    stream: JetStreamStream,
    fn init(alloc: std.mem.Allocator, bucket: string): !KvStore;
    fn deinit(_: auto);
    fn keySubject(alloc: std.mem.Allocator, key: string): ![]u8;
    fn put(_: auto, key: string, value: &[]u8): !u64;
    fn create(_: auto, key: string, value: &[]u8): !u64;
    fn update(_: auto, key: string, value: &[]u8, last_revision: u64): !u64;
    fn delete(_: auto, key: string): !u64;
    fn entry(key: string): !KvEntry?;
    fn get(key: string): !(&[]u8)?;
}

export class ObjectInfo {
    name: []u8,
    bucket: []u8,
    size: usize,
    chunks: usize,
    digest_sha256: [32]u8,
    deleted: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ObjectStore {
    alloc: std.mem.Allocator,
    bucket: []u8,
    chunk_size: usize,
    metas: std.StringHashMapUnmanaged(ObjectInfo),
    blobs: std.StringHashMapUnmanaged([]u8),
    fn init(alloc: std.mem.Allocator, bucket: string, chunk_size: usize): !ObjectStore;
    fn deinit(_: auto);
    fn put(_: auto, name: string, data: &[]u8): !ObjectInfo;
    fn get(alloc: std.mem.Allocator, name: string): ![]u8;
    fn delete(_: auto, name: string): !void;
}

export class EndpointStats {
    name: []u8,
    subject: []u8,
    num_requests: u64,
    num_errors: u64,
    total_processing_ns: u64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn avgProcessingNs(): u64;
}

export class MicroService {
    alloc: std.mem.Allocator,
    name: []u8,
    version: []u8,
    description: []u8,
    endpoints: std.ArrayListUnmanaged(EndpointStats),
    fn init(alloc: std.mem.Allocator, name: string, version: string, description: string): !MicroService;
    fn deinit(_: auto);
    fn addEndpoint(_: auto, ep_name: string, subject: string): !void;
    fn recordCall(_: auto, ep_name: string, elapsed_ns: u64, is_err: bool);
    fn pingJson(alloc: std.mem.Allocator): ![]u8;
}

export class AccountLimits {
    max_memory: i64,
    max_storage: i64,
    max_streams: i64,
    max_consumers: i64,
    max_ack_pending: i64,
    memory_max_stream_bytes: i64,
    storage_max_stream_bytes: i64,
}

export class AccountInfo {
    memory: u64,
    storage: u64,
    streams: usize,
    consumers: usize,
    limits: AccountLimits,
}

export class JetStreamContext {
    alloc: std.mem.Allocator,
    prefix: []u8,
    streams: std.StringHashMapUnmanaged(*JetStreamStream),
    kv_stores: std.StringHashMapUnmanaged(*KvStore),
    obj_stores: std.StringHashMapUnmanaged(*ObjectStore),
    fn init(alloc: std.mem.Allocator, prefix: string): !JetStreamContext;
    fn default(alloc: std.mem.Allocator): !JetStreamContext;
    fn deinit(_: auto);
    fn createStream(_: auto, cfg: StreamConfig): !&mut JetStreamStream;
    fn getStream(name: string): !&mut JetStreamStream;
    fn deleteStream(_: auto, name: string): !void;
    fn publish(_: auto, subject: string, headers: (&HeaderMap)?, payload: &[]u8): !PublishAck;
    fn createKeyValue(_: auto, bucket: string): !&mut KvStore;
    fn getKeyValue(bucket: string): !&mut KvStore;
    fn createObjectStore(_: auto, bucket: string, chunk_size: usize): !&mut ObjectStore;
    fn getObjectStore(bucket: string): !&mut ObjectStore;
    fn accountInfo(): AccountInfo;
}

export enum AuthKind {
    None,
    Token,
    UserAndPassword,
    NKey,
    Jwt,
    Credentials
}

export class ConnectOptions {
    name: string?,
    auth_kind: AuthKind,
    token: string?,
    username: string?,
    password: string?,
    ping_interval_ms: u64,
    request_timeout_ms: u64,
    connection_timeout_ms: u64,
    max_reconnects: usize?,
    retry_on_initial_connect: bool,
    ignore_discovered_servers: bool,
    retain_servers_order: bool,
    tls_required: bool,
    echo: bool,
    inbox_prefix: string,
    fn init(): ConnectOptions;
    fn withName(_: auto, n: string): &mut ConnectOptions;
    fn withToken(_: auto, tok: string): &mut ConnectOptions;
    fn withUserAndPassword(_: auto, user: string, pass: string): &mut ConnectOptions;
    fn withPingIntervalMs(_: auto, ms: u64): &mut ConnectOptions;
    fn withRequestTimeoutMs(_: auto, ms: u64): &mut ConnectOptions;
    fn requireTls(_: auto, yes: bool): &mut ConnectOptions;
}

export fn calcReconnectDelayMs(attempt: usize, base_ms: u64, max_ms: u64): u64;
export class NatsDateTime {
    year: u16,
    month: u8,
    day: u8,
    hour: u8,
    minute: u8,
    second: u8,
    nanos: u32,
    fn parseRfc3339(s: string): !NatsDateTime;
    fn formatRfc3339(alloc: std.mem.Allocator): ![]u8;
}

export class JetStreamMessageInfo {
    domain: (&[]u8)?,
    acc_hash: (&[]u8)?,
    stream: &[]u8,
    consumer: &[]u8,
    delivered: u64,
    stream_sequence: u64,
    consumer_sequence: u64,
    published_ns: i64,
    pending: u64,
    fn parseReplySubject(reply: string): !JetStreamMessageInfo;
}

export fn buildJsApiSubject(alloc: std.mem.Allocator, prefix: string, suffix: string): ![]u8;
export fn buildConsumerNextSubject(alloc: std.mem.Allocator, prefix: string, stream: string, consumer: string): ![]u8;
export fn buildDirectGetSubject(alloc: std.mem.Allocator, prefix: string, stream: string, subject: string): ![]u8;
export fn crc16Nkey(data: &[]u8): u16;
export class ParsedCredentials {
    jwt: []u8,
    nkey_seed: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn parseNatsCredentials(alloc: std.mem.Allocator, content: string): !ParsedCredentials;
export fn applySubjectTransform(alloc: std.mem.Allocator, src_pattern: string, dest_template: string, subject: string): !([]u8)?;
export class ErrorCodeEntry {
    code: u32,
    name: string,
    retryable: bool,
}

export fn lookupJetStreamErrorName(code: u32): string?;
export fn isJetStreamErrorRetryable(code: u32): bool;
export class PlacementConfig {
    cluster: string,
    tag_primary: string,
    tag_secondary: string,
    region: string,
    zone: string,
    prefer_local: bool,
    fn init(): PlacementConfig;
    fn withCluster(_: auto, val: string): &mut PlacementConfig;
    fn withTagPrimary(_: auto, val: string): &mut PlacementConfig;
    fn withTagSecondary(_: auto, val: string): &mut PlacementConfig;
    fn withRegion(_: auto, val: string): &mut PlacementConfig;
    fn withZone(_: auto, val: string): &mut PlacementConfig;
    fn withPreferLocal(_: auto, val: bool): &mut PlacementConfig;
    fn eql(other: PlacementConfig): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class ExternalStreamConfig {
    api_prefix: string,
    deliver_prefix: string,
    domain: string,
    account: string,
    fn init(): ExternalStreamConfig;
    fn withApiPrefix(_: auto, val: string): &mut ExternalStreamConfig;
    fn withDeliverPrefix(_: auto, val: string): &mut ExternalStreamConfig;
    fn withDomain(_: auto, val: string): &mut ExternalStreamConfig;
    fn withAccount(_: auto, val: string): &mut ExternalStreamConfig;
    fn eql(other: ExternalStreamConfig): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class SourceConfig {
    source_name: string,
    opt_start_seq: u64,
    opt_start_time_ns: i64,
    filter_subject: string,
    external_api: string,
    external_deliver: string,
    domain: string,
    subject_transform_src: string,
    subject_transform_dest: string,
    fn init(): SourceConfig;
    fn withSourceName(_: auto, val: string): &mut SourceConfig;
    fn withOptStartSeq(_: auto, val: u64): &mut SourceConfig;
    fn withOptStartTimeNs(_: auto, val: i64): &mut SourceConfig;
    fn withFilterSubject(_: auto, val: string): &mut SourceConfig;
    fn withExternalApi(_: auto, val: string): &mut SourceConfig;
    fn withExternalDeliver(_: auto, val: string): &mut SourceConfig;
    fn withDomain(_: auto, val: string): &mut SourceConfig;
    fn withSubjectTransformSrc(_: auto, val: string): &mut SourceConfig;
    fn withSubjectTransformDest(_: auto, val: string): &mut SourceConfig;
    fn eql(other: SourceConfig): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class MirrorConfig {
    source_name: string,
    opt_start_seq: u64,
    opt_start_time_ns: i64,
    filter_subject: string,
    external_api: string,
    external_deliver: string,
    domain: string,
    max_pending: u64,
    fn init(): MirrorConfig;
    fn withSourceName(_: auto, val: string): &mut MirrorConfig;
    fn withOptStartSeq(_: auto, val: u64): &mut MirrorConfig;
    fn withOptStartTimeNs(_: auto, val: i64): &mut MirrorConfig;
    fn withFilterSubject(_: auto, val: string): &mut MirrorConfig;
    fn withExternalApi(_: auto, val: string): &mut MirrorConfig;
    fn withExternalDeliver(_: auto, val: string): &mut MirrorConfig;
    fn withDomain(_: auto, val: string): &mut MirrorConfig;
    fn withMaxPending(_: auto, val: u64): &mut MirrorConfig;
    fn eql(other: MirrorConfig): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class RepublishConfig {
    source: string,
    destination: string,
    headers_only: bool,
    fn init(): RepublishConfig;
    fn withSource(_: auto, val: string): &mut RepublishConfig;
    fn withDestination(_: auto, val: string): &mut RepublishConfig;
    fn withHeadersOnly(_: auto, val: bool): &mut RepublishConfig;
    fn eql(other: RepublishConfig): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class SubjectTransformConfig {
    source: string,
    destination: string,
    fn init(): SubjectTransformConfig;
    fn withSource(_: auto, val: string): &mut SubjectTransformConfig;
    fn withDestination(_: auto, val: string): &mut SubjectTransformConfig;
    fn eql(other: SubjectTransformConfig): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class StreamConsumerLimits {
    inactive_threshold_ns: u64,
    max_ack_pending: i64,
    max_deliver: i64,
    max_waiting: i64,
    fn init(): StreamConsumerLimits;
    fn withInactiveThresholdNs(_: auto, val: u64): &mut StreamConsumerLimits;
    fn withMaxAckPending(_: auto, val: i64): &mut StreamConsumerLimits;
    fn withMaxDeliver(_: auto, val: i64): &mut StreamConsumerLimits;
    fn withMaxWaiting(_: auto, val: i64): &mut StreamConsumerLimits;
    fn eql(other: StreamConsumerLimits): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class StreamPurgeRequest {
    filter: string,
    seq: u64,
    keep: u64,
    fn init(): StreamPurgeRequest;
    fn withFilter(_: auto, val: string): &mut StreamPurgeRequest;
    fn withSeq(_: auto, val: u64): &mut StreamPurgeRequest;
    fn withKeep(_: auto, val: u64): &mut StreamPurgeRequest;
    fn eql(other: StreamPurgeRequest): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class StreamPurgeResponse {
    success: bool,
    purged: u64,
    fn init(): StreamPurgeResponse;
    fn withSuccess(_: auto, val: bool): &mut StreamPurgeResponse;
    fn withPurged(_: auto, val: u64): &mut StreamPurgeResponse;
    fn eql(other: StreamPurgeResponse): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class StreamDirectGetRequest {
    seq: u64,
    last_by_subj: string,
    next_by_subj: string,
    batch: u64,
    max_bytes: u64,
    start_time_ns: i64,
    up_to_seq: u64,
    multi_last: bool,
    fn init(): StreamDirectGetRequest;
    fn withSeq(_: auto, val: u64): &mut StreamDirectGetRequest;
    fn withLastBySubj(_: auto, val: string): &mut StreamDirectGetRequest;
    fn withNextBySubj(_: auto, val: string): &mut StreamDirectGetRequest;
    fn withBatch(_: auto, val: u64): &mut StreamDirectGetRequest;
    fn withMaxBytes(_: auto, val: u64): &mut StreamDirectGetRequest;
    fn withStartTimeNs(_: auto, val: i64): &mut StreamDirectGetRequest;
    fn withUpToSeq(_: auto, val: u64): &mut StreamDirectGetRequest;
    fn withMultiLast(_: auto, val: bool): &mut StreamDirectGetRequest;
    fn eql(other: StreamDirectGetRequest): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class StreamInfoDto {
    name: string,
    created_ns: i64,
    messages: u64,
    bytes: u64,
    first_seq: u64,
    last_seq: u64,
    consumer_count: usize,
    num_subjects: usize,
    num_deleted: u64,
    sealed: bool,
    deny_delete: bool,
    deny_purge: bool,
    allow_direct: bool,
    allow_rollup: bool,
    allow_msg_ttl: bool,
    allow_atomic_publish: bool,
    fn init(): StreamInfoDto;
    fn withName(_: auto, val: string): &mut StreamInfoDto;
    fn withCreatedNs(_: auto, val: i64): &mut StreamInfoDto;
    fn withMessages(_: auto, val: u64): &mut StreamInfoDto;
    fn withBytes(_: auto, val: u64): &mut StreamInfoDto;
    fn withFirstSeq(_: auto, val: u64): &mut StreamInfoDto;
    fn withLastSeq(_: auto, val: u64): &mut StreamInfoDto;
    fn withConsumerCount(_: auto, val: usize): &mut StreamInfoDto;
    fn withNumSubjects(_: auto, val: usize): &mut StreamInfoDto;
    fn withNumDeleted(_: auto, val: u64): &mut StreamInfoDto;
    fn withSealed(_: auto, val: bool): &mut StreamInfoDto;
    fn withDenyDelete(_: auto, val: bool): &mut StreamInfoDto;
    fn withDenyPurge(_: auto, val: bool): &mut StreamInfoDto;
    fn withAllowDirect(_: auto, val: bool): &mut StreamInfoDto;
    fn withAllowRollup(_: auto, val: bool): &mut StreamInfoDto;
    fn withAllowMsgTtl(_: auto, val: bool): &mut StreamInfoDto;
    fn withAllowAtomicPublish(_: auto, val: bool): &mut StreamInfoDto;
    fn eql(other: StreamInfoDto): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class PullRequestPayload {
    batch: usize,
    expires_ns: u64,
    no_wait: bool,
    max_bytes: usize,
    idle_heartbeat_ns: u64,
    min_pending: u64,
    min_ack_pending: u64,
    priority_group: string,
    priority: u8,
    fn init(): PullRequestPayload;
    fn withBatch(_: auto, val: usize): &mut PullRequestPayload;
    fn withExpiresNs(_: auto, val: u64): &mut PullRequestPayload;
    fn withNoWait(_: auto, val: bool): &mut PullRequestPayload;
    fn withMaxBytes(_: auto, val: usize): &mut PullRequestPayload;
    fn withIdleHeartbeatNs(_: auto, val: u64): &mut PullRequestPayload;
    fn withMinPending(_: auto, val: u64): &mut PullRequestPayload;
    fn withMinAckPending(_: auto, val: u64): &mut PullRequestPayload;
    fn withPriorityGroup(_: auto, val: string): &mut PullRequestPayload;
    fn withPriority(_: auto, val: u8): &mut PullRequestPayload;
    fn eql(other: PullRequestPayload): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class FetchOptions {
    max_messages: usize,
    max_bytes: usize,
    expires_ms: u64,
    idle_heartbeat_ms: u64,
    no_wait: bool,
    min_pending: u64,
    fn init(): FetchOptions;
    fn withMaxMessages(_: auto, val: usize): &mut FetchOptions;
    fn withMaxBytes(_: auto, val: usize): &mut FetchOptions;
    fn withExpiresMs(_: auto, val: u64): &mut FetchOptions;
    fn withIdleHeartbeatMs(_: auto, val: u64): &mut FetchOptions;
    fn withNoWait(_: auto, val: bool): &mut FetchOptions;
    fn withMinPending(_: auto, val: u64): &mut FetchOptions;
    fn eql(other: FetchOptions): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class BatchOptions {
    max_messages: usize,
    max_bytes: usize,
    expires_ms: u64,
    idle_heartbeat_ms: u64,
    no_wait: bool,
    min_ack_pending: u64,
    fn init(): BatchOptions;
    fn withMaxMessages(_: auto, val: usize): &mut BatchOptions;
    fn withMaxBytes(_: auto, val: usize): &mut BatchOptions;
    fn withExpiresMs(_: auto, val: u64): &mut BatchOptions;
    fn withIdleHeartbeatMs(_: auto, val: u64): &mut BatchOptions;
    fn withNoWait(_: auto, val: bool): &mut BatchOptions;
    fn withMinAckPending(_: auto, val: u64): &mut BatchOptions;
    fn eql(other: BatchOptions): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class MessagesStreamOptions {
    max_messages: usize,
    max_bytes: usize,
    expires_ms: u64,
    idle_heartbeat_ms: u64,
    threshold_messages: usize,
    threshold_bytes: usize,
    max_missed_heartbeats: usize,
    fn init(): MessagesStreamOptions;
    fn withMaxMessages(_: auto, val: usize): &mut MessagesStreamOptions;
    fn withMaxBytes(_: auto, val: usize): &mut MessagesStreamOptions;
    fn withExpiresMs(_: auto, val: u64): &mut MessagesStreamOptions;
    fn withIdleHeartbeatMs(_: auto, val: u64): &mut MessagesStreamOptions;
    fn withThresholdMessages(_: auto, val: usize): &mut MessagesStreamOptions;
    fn withThresholdBytes(_: auto, val: usize): &mut MessagesStreamOptions;
    fn withMaxMissedHeartbeats(_: auto, val: usize): &mut MessagesStreamOptions;
    fn eql(other: MessagesStreamOptions): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class OrderedConsumerConfig {
    filter_subject: string,
    deliver_policy_code: u8,
    opt_start_seq: u64,
    opt_start_time_ns: i64,
    headers_only: bool,
    max_reset_attempts: usize,
    description: string,
    name_prefix: string,
    fn init(): OrderedConsumerConfig;
    fn withFilterSubject(_: auto, val: string): &mut OrderedConsumerConfig;
    fn withDeliverPolicyCode(_: auto, val: u8): &mut OrderedConsumerConfig;
    fn withOptStartSeq(_: auto, val: u64): &mut OrderedConsumerConfig;
    fn withOptStartTimeNs(_: auto, val: i64): &mut OrderedConsumerConfig;
    fn withHeadersOnly(_: auto, val: bool): &mut OrderedConsumerConfig;
    fn withMaxResetAttempts(_: auto, val: usize): &mut OrderedConsumerConfig;
    fn withDescription(_: auto, val: string): &mut OrderedConsumerConfig;
    fn withNamePrefix(_: auto, val: string): &mut OrderedConsumerConfig;
    fn eql(other: OrderedConsumerConfig): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class PullConsumerConfigDto {
    durable_name: string,
    name: string,
    description: string,
    filter_subject: string,
    ack_wait_ns: u64,
    max_deliver: i64,
    max_ack_pending: i64,
    max_waiting: i64,
    max_batch: i64,
    max_bytes: i64,
    max_expires_ns: u64,
    inactive_threshold_ns: u64,
    num_replicas: usize,
    memory_storage: bool,
    headers_only: bool,
    pause_until_ns: i64,
    priority_policy: string,
    fn init(): PullConsumerConfigDto;
    fn withDurableName(_: auto, val: string): &mut PullConsumerConfigDto;
    fn withName(_: auto, val: string): &mut PullConsumerConfigDto;
    fn withDescription(_: auto, val: string): &mut PullConsumerConfigDto;
    fn withFilterSubject(_: auto, val: string): &mut PullConsumerConfigDto;
    fn withAckWaitNs(_: auto, val: u64): &mut PullConsumerConfigDto;
    fn withMaxDeliver(_: auto, val: i64): &mut PullConsumerConfigDto;
    fn withMaxAckPending(_: auto, val: i64): &mut PullConsumerConfigDto;
    fn withMaxWaiting(_: auto, val: i64): &mut PullConsumerConfigDto;
    fn withMaxBatch(_: auto, val: i64): &mut PullConsumerConfigDto;
    fn withMaxBytes(_: auto, val: i64): &mut PullConsumerConfigDto;
    fn withMaxExpiresNs(_: auto, val: u64): &mut PullConsumerConfigDto;
    fn withInactiveThresholdNs(_: auto, val: u64): &mut PullConsumerConfigDto;
    fn withNumReplicas(_: auto, val: usize): &mut PullConsumerConfigDto;
    fn withMemoryStorage(_: auto, val: bool): &mut PullConsumerConfigDto;
    fn withHeadersOnly(_: auto, val: bool): &mut PullConsumerConfigDto;
    fn withPauseUntilNs(_: auto, val: i64): &mut PullConsumerConfigDto;
    fn withPriorityPolicy(_: auto, val: string): &mut PullConsumerConfigDto;
    fn eql(other: PullConsumerConfigDto): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class ConsumerInfoDto {
    stream_name: string,
    name: string,
    created_ns: i64,
    delivered_consumer_seq: u64,
    delivered_stream_seq: u64,
    ack_floor_consumer_seq: u64,
    ack_floor_stream_seq: u64,
    num_ack_pending: usize,
    num_redelivered: u64,
    num_waiting: usize,
    num_pending: u64,
    paused: bool,
    pause_remaining_ns: u64,
    fn init(): ConsumerInfoDto;
    fn withStreamName(_: auto, val: string): &mut ConsumerInfoDto;
    fn withName(_: auto, val: string): &mut ConsumerInfoDto;
    fn withCreatedNs(_: auto, val: i64): &mut ConsumerInfoDto;
    fn withDeliveredConsumerSeq(_: auto, val: u64): &mut ConsumerInfoDto;
    fn withDeliveredStreamSeq(_: auto, val: u64): &mut ConsumerInfoDto;
    fn withAckFloorConsumerSeq(_: auto, val: u64): &mut ConsumerInfoDto;
    fn withAckFloorStreamSeq(_: auto, val: u64): &mut ConsumerInfoDto;
    fn withNumAckPending(_: auto, val: usize): &mut ConsumerInfoDto;
    fn withNumRedelivered(_: auto, val: u64): &mut ConsumerInfoDto;
    fn withNumWaiting(_: auto, val: usize): &mut ConsumerInfoDto;
    fn withNumPending(_: auto, val: u64): &mut ConsumerInfoDto;
    fn withPaused(_: auto, val: bool): &mut ConsumerInfoDto;
    fn withPauseRemainingNs(_: auto, val: u64): &mut ConsumerInfoDto;
    fn eql(other: ConsumerInfoDto): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class HeartbeatMonitorState {
    interval_ms: u64,
    missed_count: usize,
    max_missed: usize,
    last_seen_ms: u64,
    total_received: u64,
    active: bool,
    fn init(): HeartbeatMonitorState;
    fn withIntervalMs(_: auto, val: u64): &mut HeartbeatMonitorState;
    fn withMissedCount(_: auto, val: usize): &mut HeartbeatMonitorState;
    fn withMaxMissed(_: auto, val: usize): &mut HeartbeatMonitorState;
    fn withLastSeenMs(_: auto, val: u64): &mut HeartbeatMonitorState;
    fn withTotalReceived(_: auto, val: u64): &mut HeartbeatMonitorState;
    fn withActive(_: auto, val: bool): &mut HeartbeatMonitorState;
    fn eql(other: HeartbeatMonitorState): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class PushConsumerConfigDto {
    durable_name: string,
    name: string,
    description: string,
    deliver_subject: string,
    deliver_group: string,
    filter_subject: string,
    ack_wait_ns: u64,
    max_deliver: i64,
    max_ack_pending: i64,
    rate_limit_bps: u64,
    flow_control: bool,
    idle_heartbeat_ns: u64,
    headers_only: bool,
    inactive_threshold_ns: u64,
    num_replicas: usize,
    memory_storage: bool,
    opt_start_seq: u64,
    fn init(): PushConsumerConfigDto;
    fn withDurableName(_: auto, val: string): &mut PushConsumerConfigDto;
    fn withName(_: auto, val: string): &mut PushConsumerConfigDto;
    fn withDescription(_: auto, val: string): &mut PushConsumerConfigDto;
    fn withDeliverSubject(_: auto, val: string): &mut PushConsumerConfigDto;
    fn withDeliverGroup(_: auto, val: string): &mut PushConsumerConfigDto;
    fn withFilterSubject(_: auto, val: string): &mut PushConsumerConfigDto;
    fn withAckWaitNs(_: auto, val: u64): &mut PushConsumerConfigDto;
    fn withMaxDeliver(_: auto, val: i64): &mut PushConsumerConfigDto;
    fn withMaxAckPending(_: auto, val: i64): &mut PushConsumerConfigDto;
    fn withRateLimitBps(_: auto, val: u64): &mut PushConsumerConfigDto;
    fn withFlowControl(_: auto, val: bool): &mut PushConsumerConfigDto;
    fn withIdleHeartbeatNs(_: auto, val: u64): &mut PushConsumerConfigDto;
    fn withHeadersOnly(_: auto, val: bool): &mut PushConsumerConfigDto;
    fn withInactiveThresholdNs(_: auto, val: u64): &mut PushConsumerConfigDto;
    fn withNumReplicas(_: auto, val: usize): &mut PushConsumerConfigDto;
    fn withMemoryStorage(_: auto, val: bool): &mut PushConsumerConfigDto;
    fn withOptStartSeq(_: auto, val: u64): &mut PushConsumerConfigDto;
    fn eql(other: PushConsumerConfigDto): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class OrderedPushConfigDto {
    deliver_subject: string,
    filter_subject: string,
    headers_only: bool,
    idle_heartbeat_ns: u64,
    opt_start_seq: u64,
    description: string,
    fn init(): OrderedPushConfigDto;
    fn withDeliverSubject(_: auto, val: string): &mut OrderedPushConfigDto;
    fn withFilterSubject(_: auto, val: string): &mut OrderedPushConfigDto;
    fn withHeadersOnly(_: auto, val: bool): &mut OrderedPushConfigDto;
    fn withIdleHeartbeatNs(_: auto, val: u64): &mut OrderedPushConfigDto;
    fn withOptStartSeq(_: auto, val: u64): &mut OrderedPushConfigDto;
    fn withDescription(_: auto, val: string): &mut OrderedPushConfigDto;
    fn eql(other: OrderedPushConfigDto): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class FlowControlState {
    fc_subject: string,
    sent_acks: u64,
    pending_bytes: u64,
    max_pending_bytes: u64,
    paused: bool,
    fn init(): FlowControlState;
    fn withFcSubject(_: auto, val: string): &mut FlowControlState;
    fn withSentAcks(_: auto, val: u64): &mut FlowControlState;
    fn withPendingBytes(_: auto, val: u64): &mut FlowControlState;
    fn withMaxPendingBytes(_: auto, val: u64): &mut FlowControlState;
    fn withPaused(_: auto, val: bool): &mut FlowControlState;
    fn eql(other: FlowControlState): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class AdvisoryConsumerMaxDeliveries {
    stream: string,
    consumer: string,
    stream_seq: u64,
    deliveries: u64,
    timestamp_ns: i64,
    fn init(): AdvisoryConsumerMaxDeliveries;
    fn withStream(_: auto, val: string): &mut AdvisoryConsumerMaxDeliveries;
    fn withConsumer(_: auto, val: string): &mut AdvisoryConsumerMaxDeliveries;
    fn withStreamSeq(_: auto, val: u64): &mut AdvisoryConsumerMaxDeliveries;
    fn withDeliveries(_: auto, val: u64): &mut AdvisoryConsumerMaxDeliveries;
    fn withTimestampNs(_: auto, val: i64): &mut AdvisoryConsumerMaxDeliveries;
    fn eql(other: AdvisoryConsumerMaxDeliveries): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class AdvisoryStreamAction {
    stream: string,
    action: string,
    domain: string,
    timestamp_ns: i64,
    fn init(): AdvisoryStreamAction;
    fn withStream(_: auto, val: string): &mut AdvisoryStreamAction;
    fn withAction(_: auto, val: string): &mut AdvisoryStreamAction;
    fn withDomain(_: auto, val: string): &mut AdvisoryStreamAction;
    fn withTimestampNs(_: auto, val: i64): &mut AdvisoryStreamAction;
    fn eql(other: AdvisoryStreamAction): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class KvBucketConfig {
    bucket: string,
    description: string,
    max_value_size: i32,
    history: i64,
    max_age_ns: u64,
    max_bytes: i64,
    storage_memory: bool,
    num_replicas: usize,
    compression: bool,
    limit_markers_ns: u64,
    placement_cluster: string,
    republish_src: string,
    republish_dest: string,
    fn init(): KvBucketConfig;
    fn withBucket(_: auto, val: string): &mut KvBucketConfig;
    fn withDescription(_: auto, val: string): &mut KvBucketConfig;
    fn withMaxValueSize(_: auto, val: i32): &mut KvBucketConfig;
    fn withHistory(_: auto, val: i64): &mut KvBucketConfig;
    fn withMaxAgeNs(_: auto, val: u64): &mut KvBucketConfig;
    fn withMaxBytes(_: auto, val: i64): &mut KvBucketConfig;
    fn withStorageMemory(_: auto, val: bool): &mut KvBucketConfig;
    fn withNumReplicas(_: auto, val: usize): &mut KvBucketConfig;
    fn withCompression(_: auto, val: bool): &mut KvBucketConfig;
    fn withLimitMarkersNs(_: auto, val: u64): &mut KvBucketConfig;
    fn withPlacementCluster(_: auto, val: string): &mut KvBucketConfig;
    fn withRepublishSrc(_: auto, val: string): &mut KvBucketConfig;
    fn withRepublishDest(_: auto, val: string): &mut KvBucketConfig;
    fn eql(other: KvBucketConfig): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class KvBucketStatus {
    bucket: string,
    values: u64,
    history: i64,
    ttl_ns: u64,
    bytes: u64,
    backing_store: string,
    is_compressed: bool,
    num_replicas: usize,
    fn init(): KvBucketStatus;
    fn withBucket(_: auto, val: string): &mut KvBucketStatus;
    fn withValues(_: auto, val: u64): &mut KvBucketStatus;
    fn withHistory(_: auto, val: i64): &mut KvBucketStatus;
    fn withTtlNs(_: auto, val: u64): &mut KvBucketStatus;
    fn withBytes(_: auto, val: u64): &mut KvBucketStatus;
    fn withBackingStore(_: auto, val: string): &mut KvBucketStatus;
    fn withIsCompressed(_: auto, val: bool): &mut KvBucketStatus;
    fn withNumReplicas(_: auto, val: usize): &mut KvBucketStatus;
    fn eql(other: KvBucketStatus): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class KvWatchOptions {
    key_pattern: string,
    include_history: bool,
    ignore_deletes: bool,
    meta_only: bool,
    updates_only: bool,
    resume_from_revision: u64,
    fn init(): KvWatchOptions;
    fn withKeyPattern(_: auto, val: string): &mut KvWatchOptions;
    fn withIncludeHistory(_: auto, val: bool): &mut KvWatchOptions;
    fn withIgnoreDeletes(_: auto, val: bool): &mut KvWatchOptions;
    fn withMetaOnly(_: auto, val: bool): &mut KvWatchOptions;
    fn withUpdatesOnly(_: auto, val: bool): &mut KvWatchOptions;
    fn withResumeFromRevision(_: auto, val: u64): &mut KvWatchOptions;
    fn eql(other: KvWatchOptions): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class KvPurgeOptions {
    key: string,
    expected_last_revision: u64,
    keep_marker: bool,
    marker_ttl_ns: u64,
    fn init(): KvPurgeOptions;
    fn withKey(_: auto, val: string): &mut KvPurgeOptions;
    fn withExpectedLastRevision(_: auto, val: u64): &mut KvPurgeOptions;
    fn withKeepMarker(_: auto, val: bool): &mut KvPurgeOptions;
    fn withMarkerTtlNs(_: auto, val: u64): &mut KvPurgeOptions;
    fn eql(other: KvPurgeOptions): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class KvEntryMeta {
    bucket: string,
    key: string,
    revision: u64,
    delta: u64,
    created_ns: i64,
    value_len: usize,
    is_delete: bool,
    is_purge: bool,
    fn init(): KvEntryMeta;
    fn withBucket(_: auto, val: string): &mut KvEntryMeta;
    fn withKey(_: auto, val: string): &mut KvEntryMeta;
    fn withRevision(_: auto, val: u64): &mut KvEntryMeta;
    fn withDelta(_: auto, val: u64): &mut KvEntryMeta;
    fn withCreatedNs(_: auto, val: i64): &mut KvEntryMeta;
    fn withValueLen(_: auto, val: usize): &mut KvEntryMeta;
    fn withIsDelete(_: auto, val: bool): &mut KvEntryMeta;
    fn withIsPurge(_: auto, val: bool): &mut KvEntryMeta;
    fn eql(other: KvEntryMeta): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class KvMirrorConfig {
    source_bucket: string,
    domain: string,
    external_api: string,
    opt_start_seq: u64,
    fn init(): KvMirrorConfig;
    fn withSourceBucket(_: auto, val: string): &mut KvMirrorConfig;
    fn withDomain(_: auto, val: string): &mut KvMirrorConfig;
    fn withExternalApi(_: auto, val: string): &mut KvMirrorConfig;
    fn withOptStartSeq(_: auto, val: u64): &mut KvMirrorConfig;
    fn eql(other: KvMirrorConfig): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class KvMetricsSnapshot {
    puts: u64,
    creates: u64,
    updates: u64,
    deletes: u64,
    purges: u64,
    gets: u64,
    cas_conflicts: u64,
    watch_events: u64,
    fn init(): KvMetricsSnapshot;
    fn withPuts(_: auto, val: u64): &mut KvMetricsSnapshot;
    fn withCreates(_: auto, val: u64): &mut KvMetricsSnapshot;
    fn withUpdates(_: auto, val: u64): &mut KvMetricsSnapshot;
    fn withDeletes(_: auto, val: u64): &mut KvMetricsSnapshot;
    fn withPurges(_: auto, val: u64): &mut KvMetricsSnapshot;
    fn withGets(_: auto, val: u64): &mut KvMetricsSnapshot;
    fn withCasConflicts(_: auto, val: u64): &mut KvMetricsSnapshot;
    fn withWatchEvents(_: auto, val: u64): &mut KvMetricsSnapshot;
    fn eql(other: KvMetricsSnapshot): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class ObjectStoreConfigDto {
    bucket: string,
    description: string,
    max_age_ns: u64,
    max_bytes: i64,
    storage_memory: bool,
    num_replicas: usize,
    compression: bool,
    chunk_size: usize,
    placement_cluster: string,
    fn init(): ObjectStoreConfigDto;
    fn withBucket(_: auto, val: string): &mut ObjectStoreConfigDto;
    fn withDescription(_: auto, val: string): &mut ObjectStoreConfigDto;
    fn withMaxAgeNs(_: auto, val: u64): &mut ObjectStoreConfigDto;
    fn withMaxBytes(_: auto, val: i64): &mut ObjectStoreConfigDto;
    fn withStorageMemory(_: auto, val: bool): &mut ObjectStoreConfigDto;
    fn withNumReplicas(_: auto, val: usize): &mut ObjectStoreConfigDto;
    fn withCompression(_: auto, val: bool): &mut ObjectStoreConfigDto;
    fn withChunkSize(_: auto, val: usize): &mut ObjectStoreConfigDto;
    fn withPlacementCluster(_: auto, val: string): &mut ObjectStoreConfigDto;
    fn eql(other: ObjectStoreConfigDto): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class ObjectMetaDto {
    name: string,
    description: string,
    chunk_size: usize,
    content_type: string,
    fn init(): ObjectMetaDto;
    fn withName(_: auto, val: string): &mut ObjectMetaDto;
    fn withDescription(_: auto, val: string): &mut ObjectMetaDto;
    fn withChunkSize(_: auto, val: usize): &mut ObjectMetaDto;
    fn withContentType(_: auto, val: string): &mut ObjectMetaDto;
    fn eql(other: ObjectMetaDto): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class ObjectLinkDto {
    name: string,
    bucket: string,
    fn init(): ObjectLinkDto;
    fn withName(_: auto, val: string): &mut ObjectLinkDto;
    fn withBucket(_: auto, val: string): &mut ObjectLinkDto;
    fn eql(other: ObjectLinkDto): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class ObjectInfoDto {
    name: string,
    bucket: string,
    nuid: string,
    size: usize,
    chunks: usize,
    modified_ns: i64,
    digest: string,
    deleted: bool,
    is_link: bool,
    fn init(): ObjectInfoDto;
    fn withName(_: auto, val: string): &mut ObjectInfoDto;
    fn withBucket(_: auto, val: string): &mut ObjectInfoDto;
    fn withNuid(_: auto, val: string): &mut ObjectInfoDto;
    fn withSize(_: auto, val: usize): &mut ObjectInfoDto;
    fn withChunks(_: auto, val: usize): &mut ObjectInfoDto;
    fn withModifiedNs(_: auto, val: i64): &mut ObjectInfoDto;
    fn withDigest(_: auto, val: string): &mut ObjectInfoDto;
    fn withDeleted(_: auto, val: bool): &mut ObjectInfoDto;
    fn withIsLink(_: auto, val: bool): &mut ObjectInfoDto;
    fn eql(other: ObjectInfoDto): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class ObjectWatchOptions {
    include_history: bool,
    ignore_deletes: bool,
    updates_only: bool,
    fn init(): ObjectWatchOptions;
    fn withIncludeHistory(_: auto, val: bool): &mut ObjectWatchOptions;
    fn withIgnoreDeletes(_: auto, val: bool): &mut ObjectWatchOptions;
    fn withUpdatesOnly(_: auto, val: bool): &mut ObjectWatchOptions;
    fn eql(other: ObjectWatchOptions): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class ObjectStoreStatus {
    bucket: string,
    description: string,
    size: u64,
    sealed: bool,
    ttl_ns: u64,
    storage_memory: bool,
    num_replicas: usize,
    is_compressed: bool,
    fn init(): ObjectStoreStatus;
    fn withBucket(_: auto, val: string): &mut ObjectStoreStatus;
    fn withDescription(_: auto, val: string): &mut ObjectStoreStatus;
    fn withSize(_: auto, val: u64): &mut ObjectStoreStatus;
    fn withSealed(_: auto, val: bool): &mut ObjectStoreStatus;
    fn withTtlNs(_: auto, val: u64): &mut ObjectStoreStatus;
    fn withStorageMemory(_: auto, val: bool): &mut ObjectStoreStatus;
    fn withNumReplicas(_: auto, val: usize): &mut ObjectStoreStatus;
    fn withIsCompressed(_: auto, val: bool): &mut ObjectStoreStatus;
    fn eql(other: ObjectStoreStatus): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class ObjectChunkProgress {
    object_name: string,
    chunk_index: usize,
    total_chunks: usize,
    bytes_transferred: usize,
    total_bytes: usize,
    completed: bool,
    fn init(): ObjectChunkProgress;
    fn withObjectName(_: auto, val: string): &mut ObjectChunkProgress;
    fn withChunkIndex(_: auto, val: usize): &mut ObjectChunkProgress;
    fn withTotalChunks(_: auto, val: usize): &mut ObjectChunkProgress;
    fn withBytesTransferred(_: auto, val: usize): &mut ObjectChunkProgress;
    fn withTotalBytes(_: auto, val: usize): &mut ObjectChunkProgress;
    fn withCompleted(_: auto, val: bool): &mut ObjectChunkProgress;
    fn eql(other: ObjectChunkProgress): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class ServiceConfigDto {
    name: string,
    version: string,
    description: string,
    queue_group: string,
    stats_enabled: bool,
    fn init(): ServiceConfigDto;
    fn withName(_: auto, val: string): &mut ServiceConfigDto;
    fn withVersion(_: auto, val: string): &mut ServiceConfigDto;
    fn withDescription(_: auto, val: string): &mut ServiceConfigDto;
    fn withQueueGroup(_: auto, val: string): &mut ServiceConfigDto;
    fn withStatsEnabled(_: auto, val: bool): &mut ServiceConfigDto;
    fn eql(other: ServiceConfigDto): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class EndpointConfigDto {
    name: string,
    subject: string,
    queue_group: string,
    description: string,
    fn init(): EndpointConfigDto;
    fn withName(_: auto, val: string): &mut EndpointConfigDto;
    fn withSubject(_: auto, val: string): &mut EndpointConfigDto;
    fn withQueueGroup(_: auto, val: string): &mut EndpointConfigDto;
    fn withDescription(_: auto, val: string): &mut EndpointConfigDto;
    fn eql(other: EndpointConfigDto): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class ServiceGroupConfig {
    name: string,
    queue_group: string,
    prefix: string,
    fn init(): ServiceGroupConfig;
    fn withName(_: auto, val: string): &mut ServiceGroupConfig;
    fn withQueueGroup(_: auto, val: string): &mut ServiceGroupConfig;
    fn withPrefix(_: auto, val: string): &mut ServiceGroupConfig;
    fn eql(other: ServiceGroupConfig): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class ServicePingResponse {
    service_type: string,
    name: string,
    id: string,
    version: string,
    fn init(): ServicePingResponse;
    fn withServiceType(_: auto, val: string): &mut ServicePingResponse;
    fn withName(_: auto, val: string): &mut ServicePingResponse;
    fn withId(_: auto, val: string): &mut ServicePingResponse;
    fn withVersion(_: auto, val: string): &mut ServicePingResponse;
    fn eql(other: ServicePingResponse): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class ServiceInfoResponse {
    service_type: string,
    name: string,
    id: string,
    version: string,
    description: string,
    endpoint_count: usize,
    fn init(): ServiceInfoResponse;
    fn withServiceType(_: auto, val: string): &mut ServiceInfoResponse;
    fn withName(_: auto, val: string): &mut ServiceInfoResponse;
    fn withId(_: auto, val: string): &mut ServiceInfoResponse;
    fn withVersion(_: auto, val: string): &mut ServiceInfoResponse;
    fn withDescription(_: auto, val: string): &mut ServiceInfoResponse;
    fn withEndpointCount(_: auto, val: usize): &mut ServiceInfoResponse;
    fn eql(other: ServiceInfoResponse): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class EndpointStatsDto {
    name: string,
    subject: string,
    queue_group: string,
    num_requests: u64,
    num_errors: u64,
    last_error: string,
    processing_time_ns: u64,
    average_processing_time_ns: u64,
    fn init(): EndpointStatsDto;
    fn withName(_: auto, val: string): &mut EndpointStatsDto;
    fn withSubject(_: auto, val: string): &mut EndpointStatsDto;
    fn withQueueGroup(_: auto, val: string): &mut EndpointStatsDto;
    fn withNumRequests(_: auto, val: u64): &mut EndpointStatsDto;
    fn withNumErrors(_: auto, val: u64): &mut EndpointStatsDto;
    fn withLastError(_: auto, val: string): &mut EndpointStatsDto;
    fn withProcessingTimeNs(_: auto, val: u64): &mut EndpointStatsDto;
    fn withAverageProcessingTimeNs(_: auto, val: u64): &mut EndpointStatsDto;
    fn eql(other: EndpointStatsDto): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class ServiceStatsResponse {
    service_type: string,
    name: string,
    id: string,
    version: string,
    started_ns: i64,
    total_requests: u64,
    total_errors: u64,
    fn init(): ServiceStatsResponse;
    fn withServiceType(_: auto, val: string): &mut ServiceStatsResponse;
    fn withName(_: auto, val: string): &mut ServiceStatsResponse;
    fn withId(_: auto, val: string): &mut ServiceStatsResponse;
    fn withVersion(_: auto, val: string): &mut ServiceStatsResponse;
    fn withStartedNs(_: auto, val: i64): &mut ServiceStatsResponse;
    fn withTotalRequests(_: auto, val: u64): &mut ServiceStatsResponse;
    fn withTotalErrors(_: auto, val: u64): &mut ServiceStatsResponse;
    fn eql(other: ServiceStatsResponse): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class TlsConfigDto {
    tls_required: bool,
    tls_first: bool,
    ca_cert_path: string,
    client_cert_path: string,
    client_key_path: string,
    server_name: string,
    danger_accept_invalid_certs: bool,
    fn init(): TlsConfigDto;
    fn withTlsRequired(_: auto, val: bool): &mut TlsConfigDto;
    fn withTlsFirst(_: auto, val: bool): &mut TlsConfigDto;
    fn withCaCertPath(_: auto, val: string): &mut TlsConfigDto;
    fn withClientCertPath(_: auto, val: string): &mut TlsConfigDto;
    fn withClientKeyPath(_: auto, val: string): &mut TlsConfigDto;
    fn withServerName(_: auto, val: string): &mut TlsConfigDto;
    fn withDangerAcceptInvalidCerts(_: auto, val: bool): &mut TlsConfigDto;
    fn eql(other: TlsConfigDto): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class ReconnectConfigDto {
    max_reconnects: usize,
    initial_delay_ms: u64,
    max_delay_ms: u64,
    jitter_ms: u64,
    retry_on_initial_connect: bool,
    retain_servers_order: bool,
    ignore_discovered_servers: bool,
    fn init(): ReconnectConfigDto;
    fn withMaxReconnects(_: auto, val: usize): &mut ReconnectConfigDto;
    fn withInitialDelayMs(_: auto, val: u64): &mut ReconnectConfigDto;
    fn withMaxDelayMs(_: auto, val: u64): &mut ReconnectConfigDto;
    fn withJitterMs(_: auto, val: u64): &mut ReconnectConfigDto;
    fn withRetryOnInitialConnect(_: auto, val: bool): &mut ReconnectConfigDto;
    fn withRetainServersOrder(_: auto, val: bool): &mut ReconnectConfigDto;
    fn withIgnoreDiscoveredServers(_: auto, val: bool): &mut ReconnectConfigDto;
    fn eql(other: ReconnectConfigDto): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class ServerPoolEntry {
    url: string,
    host: string,
    port: u16,
    discovered: bool,
    reconnect_attempts: usize,
    last_attempt_ms: u64,
    is_tls: bool,
    is_ws: bool,
    fn init(): ServerPoolEntry;
    fn withUrl(_: auto, val: string): &mut ServerPoolEntry;
    fn withHost(_: auto, val: string): &mut ServerPoolEntry;
    fn withPort(_: auto, val: u16): &mut ServerPoolEntry;
    fn withDiscovered(_: auto, val: bool): &mut ServerPoolEntry;
    fn withReconnectAttempts(_: auto, val: usize): &mut ServerPoolEntry;
    fn withLastAttemptMs(_: auto, val: u64): &mut ServerPoolEntry;
    fn withIsTls(_: auto, val: bool): &mut ServerPoolEntry;
    fn withIsWs(_: auto, val: bool): &mut ServerPoolEntry;
    fn eql(other: ServerPoolEntry): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class ConnectionMetrics {
    in_bytes: u64,
    out_bytes: u64,
    in_msgs: u64,
    out_msgs: u64,
    reconnects: u64,
    pings_sent: u64,
    pongs_received: u64,
    rtt_us: u64,
    flushes: u64,
    pending_bytes: usize,
    fn init(): ConnectionMetrics;
    fn withInBytes(_: auto, val: u64): &mut ConnectionMetrics;
    fn withOutBytes(_: auto, val: u64): &mut ConnectionMetrics;
    fn withInMsgs(_: auto, val: u64): &mut ConnectionMetrics;
    fn withOutMsgs(_: auto, val: u64): &mut ConnectionMetrics;
    fn withReconnects(_: auto, val: u64): &mut ConnectionMetrics;
    fn withPingsSent(_: auto, val: u64): &mut ConnectionMetrics;
    fn withPongsReceived(_: auto, val: u64): &mut ConnectionMetrics;
    fn withRttUs(_: auto, val: u64): &mut ConnectionMetrics;
    fn withFlushes(_: auto, val: u64): &mut ConnectionMetrics;
    fn withPendingBytes(_: auto, val: usize): &mut ConnectionMetrics;
    fn eql(other: ConnectionMetrics): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class ClientCapabilities {
    headers: bool,
    no_responders: bool,
    echo: bool,
    verbose: bool,
    pedantic: bool,
    jetstream: bool,
    max_payload: usize,
    protocol_version: u8,
    fn init(): ClientCapabilities;
    fn withHeaders(_: auto, val: bool): &mut ClientCapabilities;
    fn withNoResponders(_: auto, val: bool): &mut ClientCapabilities;
    fn withEcho(_: auto, val: bool): &mut ClientCapabilities;
    fn withVerbose(_: auto, val: bool): &mut ClientCapabilities;
    fn withPedantic(_: auto, val: bool): &mut ClientCapabilities;
    fn withJetstream(_: auto, val: bool): &mut ClientCapabilities;
    fn withMaxPayload(_: auto, val: usize): &mut ClientCapabilities;
    fn withProtocolVersion(_: auto, val: u8): &mut ClientCapabilities;
    fn eql(other: ClientCapabilities): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class SlowConsumerConfig {
    max_pending_msgs: usize,
    max_pending_bytes: usize,
    dropped_msgs: u64,
    dropped_bytes: u64,
    fn init(): SlowConsumerConfig;
    fn withMaxPendingMsgs(_: auto, val: usize): &mut SlowConsumerConfig;
    fn withMaxPendingBytes(_: auto, val: usize): &mut SlowConsumerConfig;
    fn withDroppedMsgs(_: auto, val: u64): &mut SlowConsumerConfig;
    fn withDroppedBytes(_: auto, val: u64): &mut SlowConsumerConfig;
    fn eql(other: SlowConsumerConfig): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class DrainState {
    draining: bool,
    subs_unsubscribed: usize,
    pending_flushed: bool,
    timeout_ms: u64,
    completed: bool,
    fn init(): DrainState;
    fn withDraining(_: auto, val: bool): &mut DrainState;
    fn withSubsUnsubscribed(_: auto, val: usize): &mut DrainState;
    fn withPendingFlushed(_: auto, val: bool): &mut DrainState;
    fn withTimeoutMs(_: auto, val: u64): &mut DrainState;
    fn withCompleted(_: auto, val: bool): &mut DrainState;
    fn eql(other: DrainState): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class WebSocketFrameConfig {
    mask_client_frames: bool,
    max_frame_size: usize,
    ping_interval_ms: u64,
    subprotocol: string,
    fn init(): WebSocketFrameConfig;
    fn withMaskClientFrames(_: auto, val: bool): &mut WebSocketFrameConfig;
    fn withMaxFrameSize(_: auto, val: usize): &mut WebSocketFrameConfig;
    fn withPingIntervalMs(_: auto, val: u64): &mut WebSocketFrameConfig;
    fn withSubprotocol(_: auto, val: string): &mut WebSocketFrameConfig;
    fn eql(other: WebSocketFrameConfig): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class PublishOptionsDto {
    subject: string,
    reply: string,
    msg_id: string,
    expected_stream: string,
    expected_last_seq: u64,
    expected_last_subject_seq: u64,
    expected_last_msg_id: string,
    ttl_secs: u64,
    double_ack: bool,
    fn init(): PublishOptionsDto;
    fn withSubject(_: auto, val: string): &mut PublishOptionsDto;
    fn withReply(_: auto, val: string): &mut PublishOptionsDto;
    fn withMsgId(_: auto, val: string): &mut PublishOptionsDto;
    fn withExpectedStream(_: auto, val: string): &mut PublishOptionsDto;
    fn withExpectedLastSeq(_: auto, val: u64): &mut PublishOptionsDto;
    fn withExpectedLastSubjectSeq(_: auto, val: u64): &mut PublishOptionsDto;
    fn withExpectedLastMsgId(_: auto, val: string): &mut PublishOptionsDto;
    fn withTtlSecs(_: auto, val: u64): &mut PublishOptionsDto;
    fn withDoubleAck(_: auto, val: bool): &mut PublishOptionsDto;
    fn eql(other: PublishOptionsDto): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class RequestOptionsDto {
    subject: string,
    timeout_ms: u64,
    inbox_prefix: string,
    has_headers: bool,
    max_retries: usize,
    fn init(): RequestOptionsDto;
    fn withSubject(_: auto, val: string): &mut RequestOptionsDto;
    fn withTimeoutMs(_: auto, val: u64): &mut RequestOptionsDto;
    fn withInboxPrefix(_: auto, val: string): &mut RequestOptionsDto;
    fn withHasHeaders(_: auto, val: bool): &mut RequestOptionsDto;
    fn withMaxRetries(_: auto, val: usize): &mut RequestOptionsDto;
    fn eql(other: RequestOptionsDto): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class SubscribeOptionsDto {
    subject: string,
    queue_group: string,
    max_messages: u64,
    buffer_capacity: usize,
    auto_unsubscribe: bool,
    fn init(): SubscribeOptionsDto;
    fn withSubject(_: auto, val: string): &mut SubscribeOptionsDto;
    fn withQueueGroup(_: auto, val: string): &mut SubscribeOptionsDto;
    fn withMaxMessages(_: auto, val: u64): &mut SubscribeOptionsDto;
    fn withBufferCapacity(_: auto, val: usize): &mut SubscribeOptionsDto;
    fn withAutoUnsubscribe(_: auto, val: bool): &mut SubscribeOptionsDto;
    fn eql(other: SubscribeOptionsDto): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class RequestMuxState {
    inbox_prefix: string,
    active_requests: usize,
    total_requests: u64,
    total_timeouts: u64,
    total_no_responders: u64,
    wildcard_sid: u64,
    fn init(): RequestMuxState;
    fn withInboxPrefix(_: auto, val: string): &mut RequestMuxState;
    fn withActiveRequests(_: auto, val: usize): &mut RequestMuxState;
    fn withTotalRequests(_: auto, val: u64): &mut RequestMuxState;
    fn withTotalTimeouts(_: auto, val: u64): &mut RequestMuxState;
    fn withTotalNoResponders(_: auto, val: u64): &mut RequestMuxState;
    fn withWildcardSid(_: auto, val: u64): &mut RequestMuxState;
    fn eql(other: RequestMuxState): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class AccountTierInfo {
    memory: u64,
    storage: u64,
    streams: usize,
    consumers: usize,
    max_memory: i64,
    max_storage: i64,
    max_streams: i64,
    max_consumers: i64,
    max_ack_pending: i64,
    fn init(): AccountTierInfo;
    fn withMemory(_: auto, val: u64): &mut AccountTierInfo;
    fn withStorage(_: auto, val: u64): &mut AccountTierInfo;
    fn withStreams(_: auto, val: usize): &mut AccountTierInfo;
    fn withConsumers(_: auto, val: usize): &mut AccountTierInfo;
    fn withMaxMemory(_: auto, val: i64): &mut AccountTierInfo;
    fn withMaxStorage(_: auto, val: i64): &mut AccountTierInfo;
    fn withMaxStreams(_: auto, val: i64): &mut AccountTierInfo;
    fn withMaxConsumers(_: auto, val: i64): &mut AccountTierInfo;
    fn withMaxAckPending(_: auto, val: i64): &mut AccountTierInfo;
    fn eql(other: AccountTierInfo): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class ApiStatsInfo {
    total: u64,
    errors: u64,
    level: u8,
    inflight: u64,
    fn init(): ApiStatsInfo;
    fn withTotal(_: auto, val: u64): &mut ApiStatsInfo;
    fn withErrors(_: auto, val: u64): &mut ApiStatsInfo;
    fn withLevel(_: auto, val: u8): &mut ApiStatsInfo;
    fn withInflight(_: auto, val: u64): &mut ApiStatsInfo;
    fn eql(other: ApiStatsInfo): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class JetStreamAccountInfoDto {
    domain: string,
    memory: u64,
    storage: u64,
    reserved_memory: u64,
    reserved_storage: u64,
    streams: usize,
    consumers: usize,
    api_total: u64,
    api_errors: u64,
    fn init(): JetStreamAccountInfoDto;
    fn withDomain(_: auto, val: string): &mut JetStreamAccountInfoDto;
    fn withMemory(_: auto, val: u64): &mut JetStreamAccountInfoDto;
    fn withStorage(_: auto, val: u64): &mut JetStreamAccountInfoDto;
    fn withReservedMemory(_: auto, val: u64): &mut JetStreamAccountInfoDto;
    fn withReservedStorage(_: auto, val: u64): &mut JetStreamAccountInfoDto;
    fn withStreams(_: auto, val: usize): &mut JetStreamAccountInfoDto;
    fn withConsumers(_: auto, val: usize): &mut JetStreamAccountInfoDto;
    fn withApiTotal(_: auto, val: u64): &mut JetStreamAccountInfoDto;
    fn withApiErrors(_: auto, val: u64): &mut JetStreamAccountInfoDto;
    fn eql(other: JetStreamAccountInfoDto): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class WireBufferStats {
    read_buf_cap: usize,
    write_buf_cap: usize,
    frames_parsed: u64,
    frames_encoded: u64,
    partial_reads: u64,
    protocol_errors: u64,
    fn init(): WireBufferStats;
    fn withReadBufCap(_: auto, val: usize): &mut WireBufferStats;
    fn withWriteBufCap(_: auto, val: usize): &mut WireBufferStats;
    fn withFramesParsed(_: auto, val: u64): &mut WireBufferStats;
    fn withFramesEncoded(_: auto, val: u64): &mut WireBufferStats;
    fn withPartialReads(_: auto, val: u64): &mut WireBufferStats;
    fn withProtocolErrors(_: auto, val: u64): &mut WireBufferStats;
    fn eql(other: WireBufferStats): bool;
    fn validate(): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export fn isStandardNatsHeader(name: string): bool;
export fn isValidHeaderName(name: string): bool;
export fn isValidHeaderValue(val: string): bool;
export class WsFrameHeader {
    fin: bool,
    opcode: u8,
    masked: bool,
    payload_len: u64,
    mask_key: u32,
    header_len: usize,
    fn init(): WsFrameHeader;
    fn setFin(_: auto, val: bool): &mut WsFrameHeader;
    fn getFin(): bool;
    fn setOpcode(_: auto, val: u8): &mut WsFrameHeader;
    fn getOpcode(): u8;
    fn setMasked(_: auto, val: bool): &mut WsFrameHeader;
    fn getMasked(): bool;
    fn setPayloadLen(_: auto, val: u64): &mut WsFrameHeader;
    fn getPayloadLen(): u64;
    fn setMaskKey(_: auto, val: u32): &mut WsFrameHeader;
    fn getMaskKey(): u32;
    fn setHeaderLen(_: auto, val: usize): &mut WsFrameHeader;
    fn getHeaderLen(): usize;
    fn reset(_: auto);
    fn eql(other: WsFrameHeader): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class WireParseMetrics {
    info_frames: u64,
    msg_frames: u64,
    hmsg_frames: u64,
    ping_frames: u64,
    pong_frames: u64,
    ok_frames: u64,
    err_frames: u64,
    bytes_consumed: u64,
    partial_waits: u64,
    fn init(): WireParseMetrics;
    fn setInfoFrames(_: auto, val: u64): &mut WireParseMetrics;
    fn getInfoFrames(): u64;
    fn setMsgFrames(_: auto, val: u64): &mut WireParseMetrics;
    fn getMsgFrames(): u64;
    fn setHmsgFrames(_: auto, val: u64): &mut WireParseMetrics;
    fn getHmsgFrames(): u64;
    fn setPingFrames(_: auto, val: u64): &mut WireParseMetrics;
    fn getPingFrames(): u64;
    fn setPongFrames(_: auto, val: u64): &mut WireParseMetrics;
    fn getPongFrames(): u64;
    fn setOkFrames(_: auto, val: u64): &mut WireParseMetrics;
    fn getOkFrames(): u64;
    fn setErrFrames(_: auto, val: u64): &mut WireParseMetrics;
    fn getErrFrames(): u64;
    fn setBytesConsumed(_: auto, val: u64): &mut WireParseMetrics;
    fn getBytesConsumed(): u64;
    fn setPartialWaits(_: auto, val: u64): &mut WireParseMetrics;
    fn getPartialWaits(): u64;
    fn reset(_: auto);
    fn eql(other: WireParseMetrics): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class WireEncodeMetrics {
    connect_ops: u64,
    pub_ops: u64,
    hpub_ops: u64,
    sub_ops: u64,
    unsub_ops: u64,
    ping_ops: u64,
    pong_ops: u64,
    bytes_written: u64,
    flushes: u64,
    fn init(): WireEncodeMetrics;
    fn setConnectOps(_: auto, val: u64): &mut WireEncodeMetrics;
    fn getConnectOps(): u64;
    fn setPubOps(_: auto, val: u64): &mut WireEncodeMetrics;
    fn getPubOps(): u64;
    fn setHpubOps(_: auto, val: u64): &mut WireEncodeMetrics;
    fn getHpubOps(): u64;
    fn setSubOps(_: auto, val: u64): &mut WireEncodeMetrics;
    fn getSubOps(): u64;
    fn setUnsubOps(_: auto, val: u64): &mut WireEncodeMetrics;
    fn getUnsubOps(): u64;
    fn setPingOps(_: auto, val: u64): &mut WireEncodeMetrics;
    fn getPingOps(): u64;
    fn setPongOps(_: auto, val: u64): &mut WireEncodeMetrics;
    fn getPongOps(): u64;
    fn setBytesWritten(_: auto, val: u64): &mut WireEncodeMetrics;
    fn getBytesWritten(): u64;
    fn setFlushes(_: auto, val: u64): &mut WireEncodeMetrics;
    fn getFlushes(): u64;
    fn reset(_: auto);
    fn eql(other: WireEncodeMetrics): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class ServerInfoDto {
    server_id: string,
    server_name: string,
    version: string,
    proto: i32,
    go_version: string,
    host: string,
    port: u16,
    headers: bool,
    max_payload: usize,
    client_id: u64,
    client_ip: string,
    cluster: string,
    jetstream: bool,
    tls_required: bool,
    tls_available: bool,
    tls_verify: bool,
    auth_required: bool,
    ldm: bool,
    nonce: string,
    domain: string,
    fn init(): ServerInfoDto;
    fn setServerId(_: auto, val: string): &mut ServerInfoDto;
    fn getServerId(): string;
    fn setServerName(_: auto, val: string): &mut ServerInfoDto;
    fn getServerName(): string;
    fn setVersion(_: auto, val: string): &mut ServerInfoDto;
    fn getVersion(): string;
    fn setProto(_: auto, val: i32): &mut ServerInfoDto;
    fn getProto(): i32;
    fn setGoVersion(_: auto, val: string): &mut ServerInfoDto;
    fn getGoVersion(): string;
    fn setHost(_: auto, val: string): &mut ServerInfoDto;
    fn getHost(): string;
    fn setPort(_: auto, val: u16): &mut ServerInfoDto;
    fn getPort(): u16;
    fn setHeaders(_: auto, val: bool): &mut ServerInfoDto;
    fn getHeaders(): bool;
    fn setMaxPayload(_: auto, val: usize): &mut ServerInfoDto;
    fn getMaxPayload(): usize;
    fn setClientId(_: auto, val: u64): &mut ServerInfoDto;
    fn getClientId(): u64;
    fn setClientIp(_: auto, val: string): &mut ServerInfoDto;
    fn getClientIp(): string;
    fn setCluster(_: auto, val: string): &mut ServerInfoDto;
    fn getCluster(): string;
    fn setJetstream(_: auto, val: bool): &mut ServerInfoDto;
    fn getJetstream(): bool;
    fn setTlsRequired(_: auto, val: bool): &mut ServerInfoDto;
    fn getTlsRequired(): bool;
    fn setTlsAvailable(_: auto, val: bool): &mut ServerInfoDto;
    fn getTlsAvailable(): bool;
    fn setTlsVerify(_: auto, val: bool): &mut ServerInfoDto;
    fn getTlsVerify(): bool;
    fn setAuthRequired(_: auto, val: bool): &mut ServerInfoDto;
    fn getAuthRequired(): bool;
    fn setLdm(_: auto, val: bool): &mut ServerInfoDto;
    fn getLdm(): bool;
    fn setNonce(_: auto, val: string): &mut ServerInfoDto;
    fn getNonce(): string;
    fn setDomain(_: auto, val: string): &mut ServerInfoDto;
    fn getDomain(): string;
    fn reset(_: auto);
    fn eql(other: ServerInfoDto): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export fn encodeWsBinaryFrame(alloc: std.mem.Allocator, payload: &[]u8, mask: [4]u8): ![]u8;
export fn decodeWsFramePayload(alloc: std.mem.Allocator, frame: &[]u8): ![]u8;
export class StreamCreateRequest {
    name: string,
    description: string,
    retention: string,
    discard: string,
    storage: string,
    compression: string,
    max_consumers: i64,
    max_msgs: i64,
    max_bytes: i64,
    max_age_ns: u64,
    max_msgs_per_subject: i64,
    max_msg_size: i32,
    num_replicas: usize,
    duplicate_window_ns: u64,
    allow_direct: bool,
    allow_rollup_hdrs: bool,
    deny_delete: bool,
    deny_purge: bool,
    sealed: bool,
    fn init(): StreamCreateRequest;
    fn setName(_: auto, val: string): &mut StreamCreateRequest;
    fn getName(): string;
    fn setDescription(_: auto, val: string): &mut StreamCreateRequest;
    fn getDescription(): string;
    fn setRetention(_: auto, val: string): &mut StreamCreateRequest;
    fn getRetention(): string;
    fn setDiscard(_: auto, val: string): &mut StreamCreateRequest;
    fn getDiscard(): string;
    fn setStorage(_: auto, val: string): &mut StreamCreateRequest;
    fn getStorage(): string;
    fn setCompression(_: auto, val: string): &mut StreamCreateRequest;
    fn getCompression(): string;
    fn setMaxConsumers(_: auto, val: i64): &mut StreamCreateRequest;
    fn getMaxConsumers(): i64;
    fn setMaxMsgs(_: auto, val: i64): &mut StreamCreateRequest;
    fn getMaxMsgs(): i64;
    fn setMaxBytes(_: auto, val: i64): &mut StreamCreateRequest;
    fn getMaxBytes(): i64;
    fn setMaxAgeNs(_: auto, val: u64): &mut StreamCreateRequest;
    fn getMaxAgeNs(): u64;
    fn setMaxMsgsPerSubject(_: auto, val: i64): &mut StreamCreateRequest;
    fn getMaxMsgsPerSubject(): i64;
    fn setMaxMsgSize(_: auto, val: i32): &mut StreamCreateRequest;
    fn getMaxMsgSize(): i32;
    fn setNumReplicas(_: auto, val: usize): &mut StreamCreateRequest;
    fn getNumReplicas(): usize;
    fn setDuplicateWindowNs(_: auto, val: u64): &mut StreamCreateRequest;
    fn getDuplicateWindowNs(): u64;
    fn setAllowDirect(_: auto, val: bool): &mut StreamCreateRequest;
    fn getAllowDirect(): bool;
    fn setAllowRollupHdrs(_: auto, val: bool): &mut StreamCreateRequest;
    fn getAllowRollupHdrs(): bool;
    fn setDenyDelete(_: auto, val: bool): &mut StreamCreateRequest;
    fn getDenyDelete(): bool;
    fn setDenyPurge(_: auto, val: bool): &mut StreamCreateRequest;
    fn getDenyPurge(): bool;
    fn setSealed(_: auto, val: bool): &mut StreamCreateRequest;
    fn getSealed(): bool;
    fn reset(_: auto);
    fn eql(other: StreamCreateRequest): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class StreamListRequest {
    offset: usize,
    subject_filter: string,
    fn init(): StreamListRequest;
    fn setOffset(_: auto, val: usize): &mut StreamListRequest;
    fn getOffset(): usize;
    fn setSubjectFilter(_: auto, val: string): &mut StreamListRequest;
    fn getSubjectFilter(): string;
    fn reset(_: auto);
    fn eql(other: StreamListRequest): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class StreamListResponse {
    total: usize,
    offset: usize,
    limit: usize,
    count: usize,
    fn init(): StreamListResponse;
    fn setTotal(_: auto, val: usize): &mut StreamListResponse;
    fn getTotal(): usize;
    fn setOffset(_: auto, val: usize): &mut StreamListResponse;
    fn getOffset(): usize;
    fn setLimit(_: auto, val: usize): &mut StreamListResponse;
    fn getLimit(): usize;
    fn setCount(_: auto, val: usize): &mut StreamListResponse;
    fn getCount(): usize;
    fn reset(_: auto);
    fn eql(other: StreamListResponse): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class StreamSnapshotRequest {
    deliver_subject: string,
    no_consumers: bool,
    chunk_size: usize,
    jsck: bool,
    fn init(): StreamSnapshotRequest;
    fn setDeliverSubject(_: auto, val: string): &mut StreamSnapshotRequest;
    fn getDeliverSubject(): string;
    fn setNoConsumers(_: auto, val: bool): &mut StreamSnapshotRequest;
    fn getNoConsumers(): bool;
    fn setChunkSize(_: auto, val: usize): &mut StreamSnapshotRequest;
    fn getChunkSize(): usize;
    fn setJsck(_: auto, val: bool): &mut StreamSnapshotRequest;
    fn getJsck(): bool;
    fn reset(_: auto);
    fn eql(other: StreamSnapshotRequest): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class StreamRestoreRequest {
    stream_name: string,
    state_messages: u64,
    state_bytes: u64,
    last_seq: u64,
    fn init(): StreamRestoreRequest;
    fn setStreamName(_: auto, val: string): &mut StreamRestoreRequest;
    fn getStreamName(): string;
    fn setStateMessages(_: auto, val: u64): &mut StreamRestoreRequest;
    fn getStateMessages(): u64;
    fn setStateBytes(_: auto, val: u64): &mut StreamRestoreRequest;
    fn getStateBytes(): u64;
    fn setLastSeq(_: auto, val: u64): &mut StreamRestoreRequest;
    fn getLastSeq(): u64;
    fn reset(_: auto);
    fn eql(other: StreamRestoreRequest): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class KvWatcherState {
    bucket: string,
    key_filter: string,
    last_revision: u64,
    initial_done: bool,
    events_emitted: u64,
    ignore_deletes: bool,
    include_history: bool,
    meta_only: bool,
    stopped: bool,
    fn init(): KvWatcherState;
    fn setBucket(_: auto, val: string): &mut KvWatcherState;
    fn getBucket(): string;
    fn setKeyFilter(_: auto, val: string): &mut KvWatcherState;
    fn getKeyFilter(): string;
    fn setLastRevision(_: auto, val: u64): &mut KvWatcherState;
    fn getLastRevision(): u64;
    fn setInitialDone(_: auto, val: bool): &mut KvWatcherState;
    fn getInitialDone(): bool;
    fn setEventsEmitted(_: auto, val: u64): &mut KvWatcherState;
    fn getEventsEmitted(): u64;
    fn setIgnoreDeletes(_: auto, val: bool): &mut KvWatcherState;
    fn getIgnoreDeletes(): bool;
    fn setIncludeHistory(_: auto, val: bool): &mut KvWatcherState;
    fn getIncludeHistory(): bool;
    fn setMetaOnly(_: auto, val: bool): &mut KvWatcherState;
    fn getMetaOnly(): bool;
    fn setStopped(_: auto, val: bool): &mut KvWatcherState;
    fn getStopped(): bool;
    fn reset(_: auto);
    fn eql(other: KvWatcherState): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class KvKeyStats {
    bucket: string,
    key: string,
    revisions: usize,
    latest_revision: u64,
    total_bytes: u64,
    is_deleted: bool,
    fn init(): KvKeyStats;
    fn setBucket(_: auto, val: string): &mut KvKeyStats;
    fn getBucket(): string;
    fn setKey(_: auto, val: string): &mut KvKeyStats;
    fn getKey(): string;
    fn setRevisions(_: auto, val: usize): &mut KvKeyStats;
    fn getRevisions(): usize;
    fn setLatestRevision(_: auto, val: u64): &mut KvKeyStats;
    fn getLatestRevision(): u64;
    fn setTotalBytes(_: auto, val: u64): &mut KvKeyStats;
    fn getTotalBytes(): u64;
    fn setIsDeleted(_: auto, val: bool): &mut KvKeyStats;
    fn getIsDeleted(): bool;
    fn reset(_: auto);
    fn eql(other: KvKeyStats): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export fn isValidKvKey(key: string): bool;
export fn isValidKvBucketName(bucket: string): bool;
export class ObjectChunkHeader {
    nuid: string,
    chunk_idx: usize,
    chunk_len: usize,
    total_chunks: usize,
    is_final: bool,
    fn init(): ObjectChunkHeader;
    fn setNuid(_: auto, val: string): &mut ObjectChunkHeader;
    fn getNuid(): string;
    fn setChunkIdx(_: auto, val: usize): &mut ObjectChunkHeader;
    fn getChunkIdx(): usize;
    fn setChunkLen(_: auto, val: usize): &mut ObjectChunkHeader;
    fn getChunkLen(): usize;
    fn setTotalChunks(_: auto, val: usize): &mut ObjectChunkHeader;
    fn getTotalChunks(): usize;
    fn setIsFinal(_: auto, val: bool): &mut ObjectChunkHeader;
    fn getIsFinal(): bool;
    fn reset(_: auto);
    fn eql(other: ObjectChunkHeader): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class ObjectStreamWriterState {
    bucket: string,
    name: string,
    nuid: string,
    chunk_size: usize,
    bytes_written: usize,
    chunks_written: usize,
    committed: bool,
    fn init(): ObjectStreamWriterState;
    fn setBucket(_: auto, val: string): &mut ObjectStreamWriterState;
    fn getBucket(): string;
    fn setName(_: auto, val: string): &mut ObjectStreamWriterState;
    fn getName(): string;
    fn setNuid(_: auto, val: string): &mut ObjectStreamWriterState;
    fn getNuid(): string;
    fn setChunkSize(_: auto, val: usize): &mut ObjectStreamWriterState;
    fn getChunkSize(): usize;
    fn setBytesWritten(_: auto, val: usize): &mut ObjectStreamWriterState;
    fn getBytesWritten(): usize;
    fn setChunksWritten(_: auto, val: usize): &mut ObjectStreamWriterState;
    fn getChunksWritten(): usize;
    fn setCommitted(_: auto, val: bool): &mut ObjectStreamWriterState;
    fn getCommitted(): bool;
    fn reset(_: auto);
    fn eql(other: ObjectStreamWriterState): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class ObjectStreamReaderState {
    bucket: string,
    name: string,
    nuid: string,
    expected_size: usize,
    expected_chunks: usize,
    bytes_read: usize,
    chunks_read: usize,
    digest_verified: bool,
    fn init(): ObjectStreamReaderState;
    fn setBucket(_: auto, val: string): &mut ObjectStreamReaderState;
    fn getBucket(): string;
    fn setName(_: auto, val: string): &mut ObjectStreamReaderState;
    fn getName(): string;
    fn setNuid(_: auto, val: string): &mut ObjectStreamReaderState;
    fn getNuid(): string;
    fn setExpectedSize(_: auto, val: usize): &mut ObjectStreamReaderState;
    fn getExpectedSize(): usize;
    fn setExpectedChunks(_: auto, val: usize): &mut ObjectStreamReaderState;
    fn getExpectedChunks(): usize;
    fn setBytesRead(_: auto, val: usize): &mut ObjectStreamReaderState;
    fn getBytesRead(): usize;
    fn setChunksRead(_: auto, val: usize): &mut ObjectStreamReaderState;
    fn getChunksRead(): usize;
    fn setDigestVerified(_: auto, val: bool): &mut ObjectStreamReaderState;
    fn getDigestVerified(): bool;
    fn reset(_: auto);
    fn eql(other: ObjectStreamReaderState): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export fn formatObjectDigest(alloc: std.mem.Allocator, sha256_bytes: [32]u8): ![]u8;
export class OrderedConsumerState {
    stream_name: string,
    current_consumer: string,
    expected_consumer_seq: u64,
    last_stream_seq: u64,
    reset_count: u64,
    max_resets: u64,
    missed_heartbeats: usize,
    active: bool,
    fn init(): OrderedConsumerState;
    fn setStreamName(_: auto, val: string): &mut OrderedConsumerState;
    fn getStreamName(): string;
    fn setCurrentConsumer(_: auto, val: string): &mut OrderedConsumerState;
    fn getCurrentConsumer(): string;
    fn setExpectedConsumerSeq(_: auto, val: u64): &mut OrderedConsumerState;
    fn getExpectedConsumerSeq(): u64;
    fn setLastStreamSeq(_: auto, val: u64): &mut OrderedConsumerState;
    fn getLastStreamSeq(): u64;
    fn setResetCount(_: auto, val: u64): &mut OrderedConsumerState;
    fn getResetCount(): u64;
    fn setMaxResets(_: auto, val: u64): &mut OrderedConsumerState;
    fn getMaxResets(): u64;
    fn setMissedHeartbeats(_: auto, val: usize): &mut OrderedConsumerState;
    fn getMissedHeartbeats(): usize;
    fn setActive(_: auto, val: bool): &mut OrderedConsumerState;
    fn getActive(): bool;
    fn reset(_: auto);
    fn eql(other: OrderedConsumerState): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class AckBatchState {
    max_batch: usize,
    pending_acks: usize,
    flushed_acks: u64,
    failed_acks: u64,
    flush_interval_ms: u64,
    double_ack: bool,
    fn init(): AckBatchState;
    fn setMaxBatch(_: auto, val: usize): &mut AckBatchState;
    fn getMaxBatch(): usize;
    fn setPendingAcks(_: auto, val: usize): &mut AckBatchState;
    fn getPendingAcks(): usize;
    fn setFlushedAcks(_: auto, val: u64): &mut AckBatchState;
    fn getFlushedAcks(): u64;
    fn setFailedAcks(_: auto, val: u64): &mut AckBatchState;
    fn getFailedAcks(): u64;
    fn setFlushIntervalMs(_: auto, val: u64): &mut AckBatchState;
    fn getFlushIntervalMs(): u64;
    fn setDoubleAck(_: auto, val: bool): &mut AckBatchState;
    fn getDoubleAck(): bool;
    fn reset(_: auto);
    fn eql(other: AckBatchState): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class RedeliveryPolicy {
    max_deliver: i64,
    base_backoff_ms: u64,
    max_backoff_ms: u64,
    jitter_pct: u8,
    ack_wait_ms: u64,
    fn init(): RedeliveryPolicy;
    fn setMaxDeliver(_: auto, val: i64): &mut RedeliveryPolicy;
    fn getMaxDeliver(): i64;
    fn setBaseBackoffMs(_: auto, val: u64): &mut RedeliveryPolicy;
    fn getBaseBackoffMs(): u64;
    fn setMaxBackoffMs(_: auto, val: u64): &mut RedeliveryPolicy;
    fn getMaxBackoffMs(): u64;
    fn setJitterPct(_: auto, val: u8): &mut RedeliveryPolicy;
    fn getJitterPct(): u8;
    fn setAckWaitMs(_: auto, val: u64): &mut RedeliveryPolicy;
    fn getAckWaitMs(): u64;
    fn reset(_: auto);
    fn eql(other: RedeliveryPolicy): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class FlowControlWindow {
    window_bytes: u64,
    in_flight_bytes: u64,
    in_flight_msgs: u64,
    max_in_flight_msgs: u64,
    fc_replies_sent: u64,
    throttled: bool,
    fn init(): FlowControlWindow;
    fn setWindowBytes(_: auto, val: u64): &mut FlowControlWindow;
    fn getWindowBytes(): u64;
    fn setInFlightBytes(_: auto, val: u64): &mut FlowControlWindow;
    fn getInFlightBytes(): u64;
    fn setInFlightMsgs(_: auto, val: u64): &mut FlowControlWindow;
    fn getInFlightMsgs(): u64;
    fn setMaxInFlightMsgs(_: auto, val: u64): &mut FlowControlWindow;
    fn getMaxInFlightMsgs(): u64;
    fn setFcRepliesSent(_: auto, val: u64): &mut FlowControlWindow;
    fn getFcRepliesSent(): u64;
    fn setThrottled(_: auto, val: bool): &mut FlowControlWindow;
    fn getThrottled(): bool;
    fn reset(_: auto);
    fn eql(other: FlowControlWindow): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class ServiceDiscoveryQuery {
    verb: string,
    service_name: string,
    instance_id: string,
    timeout_ms: u64,
    fn init(): ServiceDiscoveryQuery;
    fn setVerb(_: auto, val: string): &mut ServiceDiscoveryQuery;
    fn getVerb(): string;
    fn setServiceName(_: auto, val: string): &mut ServiceDiscoveryQuery;
    fn getServiceName(): string;
    fn setInstanceId(_: auto, val: string): &mut ServiceDiscoveryQuery;
    fn getInstanceId(): string;
    fn setTimeoutMs(_: auto, val: u64): &mut ServiceDiscoveryQuery;
    fn getTimeoutMs(): u64;
    fn reset(_: auto);
    fn eql(other: ServiceDiscoveryQuery): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class ServiceInstanceMeta {
    id: string,
    name: string,
    version: string,
    description: string,
    started_rfc3339: string,
    endpoint_count: usize,
    healthy: bool,
    fn init(): ServiceInstanceMeta;
    fn setId(_: auto, val: string): &mut ServiceInstanceMeta;
    fn getId(): string;
    fn setName(_: auto, val: string): &mut ServiceInstanceMeta;
    fn getName(): string;
    fn setVersion(_: auto, val: string): &mut ServiceInstanceMeta;
    fn getVersion(): string;
    fn setDescription(_: auto, val: string): &mut ServiceInstanceMeta;
    fn getDescription(): string;
    fn setStartedRfc3339(_: auto, val: string): &mut ServiceInstanceMeta;
    fn getStartedRfc3339(): string;
    fn setEndpointCount(_: auto, val: usize): &mut ServiceInstanceMeta;
    fn getEndpointCount(): usize;
    fn setHealthy(_: auto, val: bool): &mut ServiceInstanceMeta;
    fn getHealthy(): bool;
    fn reset(_: auto);
    fn eql(other: ServiceInstanceMeta): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class ServiceEndpointRoute {
    group_prefix: string,
    endpoint_name: string,
    full_subject: string,
    queue_group: string,
    enabled: bool,
    fn init(): ServiceEndpointRoute;
    fn setGroupPrefix(_: auto, val: string): &mut ServiceEndpointRoute;
    fn getGroupPrefix(): string;
    fn setEndpointName(_: auto, val: string): &mut ServiceEndpointRoute;
    fn getEndpointName(): string;
    fn setFullSubject(_: auto, val: string): &mut ServiceEndpointRoute;
    fn getFullSubject(): string;
    fn setQueueGroup(_: auto, val: string): &mut ServiceEndpointRoute;
    fn getQueueGroup(): string;
    fn setEnabled(_: auto, val: bool): &mut ServiceEndpointRoute;
    fn getEnabled(): bool;
    fn reset(_: auto);
    fn eql(other: ServiceEndpointRoute): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class ServiceLatencyStats {
    endpoint_name: string,
    count: u64,
    min_ns: u64,
    max_ns: u64,
    sum_ns: u64,
    errors: u64,
    fn init(): ServiceLatencyStats;
    fn setEndpointName(_: auto, val: string): &mut ServiceLatencyStats;
    fn getEndpointName(): string;
    fn setCount(_: auto, val: u64): &mut ServiceLatencyStats;
    fn getCount(): u64;
    fn setMinNs(_: auto, val: u64): &mut ServiceLatencyStats;
    fn getMinNs(): u64;
    fn setMaxNs(_: auto, val: u64): &mut ServiceLatencyStats;
    fn getMaxNs(): u64;
    fn setSumNs(_: auto, val: u64): &mut ServiceLatencyStats;
    fn getSumNs(): u64;
    fn setErrors(_: auto, val: u64): &mut ServiceLatencyStats;
    fn getErrors(): u64;
    fn reset(_: auto);
    fn eql(other: ServiceLatencyStats): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class ClusterNodeRecord {
    server_id: string,
    server_name: string,
    url: string,
    cluster_name: string,
    is_leaf: bool,
    is_gateway: bool,
    rtt_us: u64,
    consecutive_failures: usize,
    reachable: bool,
    fn init(): ClusterNodeRecord;
    fn setServerId(_: auto, val: string): &mut ClusterNodeRecord;
    fn getServerId(): string;
    fn setServerName(_: auto, val: string): &mut ClusterNodeRecord;
    fn getServerName(): string;
    fn setUrl(_: auto, val: string): &mut ClusterNodeRecord;
    fn getUrl(): string;
    fn setClusterName(_: auto, val: string): &mut ClusterNodeRecord;
    fn getClusterName(): string;
    fn setIsLeaf(_: auto, val: bool): &mut ClusterNodeRecord;
    fn getIsLeaf(): bool;
    fn setIsGateway(_: auto, val: bool): &mut ClusterNodeRecord;
    fn getIsGateway(): bool;
    fn setRttUs(_: auto, val: u64): &mut ClusterNodeRecord;
    fn getRttUs(): u64;
    fn setConsecutiveFailures(_: auto, val: usize): &mut ClusterNodeRecord;
    fn getConsecutiveFailures(): usize;
    fn setReachable(_: auto, val: bool): &mut ClusterNodeRecord;
    fn getReachable(): bool;
    fn reset(_: auto);
    fn eql(other: ClusterNodeRecord): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class FailoverPolicy {
    max_reconnects: usize,
    base_backoff_ms: u64,
    max_backoff_ms: u64,
    shuffle_servers: bool,
    prefer_same_zone: bool,
    zone_name: string,
    fn init(): FailoverPolicy;
    fn setMaxReconnects(_: auto, val: usize): &mut FailoverPolicy;
    fn getMaxReconnects(): usize;
    fn setBaseBackoffMs(_: auto, val: u64): &mut FailoverPolicy;
    fn getBaseBackoffMs(): u64;
    fn setMaxBackoffMs(_: auto, val: u64): &mut FailoverPolicy;
    fn getMaxBackoffMs(): u64;
    fn setShuffleServers(_: auto, val: bool): &mut FailoverPolicy;
    fn getShuffleServers(): bool;
    fn setPreferSameZone(_: auto, val: bool): &mut FailoverPolicy;
    fn getPreferSameZone(): bool;
    fn setZoneName(_: auto, val: string): &mut FailoverPolicy;
    fn getZoneName(): string;
    fn reset(_: auto);
    fn eql(other: FailoverPolicy): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class ClusterTopologySnapshot {
    cluster_name: string,
    known_servers: usize,
    discovered_servers: usize,
    active_server_idx: usize,
    failover_count: u64,
    topology_version: u64,
    fn init(): ClusterTopologySnapshot;
    fn setClusterName(_: auto, val: string): &mut ClusterTopologySnapshot;
    fn getClusterName(): string;
    fn setKnownServers(_: auto, val: usize): &mut ClusterTopologySnapshot;
    fn getKnownServers(): usize;
    fn setDiscoveredServers(_: auto, val: usize): &mut ClusterTopologySnapshot;
    fn getDiscoveredServers(): usize;
    fn setActiveServerIdx(_: auto, val: usize): &mut ClusterTopologySnapshot;
    fn getActiveServerIdx(): usize;
    fn setFailoverCount(_: auto, val: u64): &mut ClusterTopologySnapshot;
    fn getFailoverCount(): u64;
    fn setTopologyVersion(_: auto, val: u64): &mut ClusterTopologySnapshot;
    fn getTopologyVersion(): u64;
    fn reset(_: auto);
    fn eql(other: ClusterTopologySnapshot): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class BackpressureState {
    pending_write_bytes: usize,
    high_watermark_bytes: usize,
    low_watermark_bytes: usize,
    paused: bool,
    pause_events: u64,
    fn init(): BackpressureState;
    fn setPendingWriteBytes(_: auto, val: usize): &mut BackpressureState;
    fn getPendingWriteBytes(): usize;
    fn setHighWatermarkBytes(_: auto, val: usize): &mut BackpressureState;
    fn getHighWatermarkBytes(): usize;
    fn setLowWatermarkBytes(_: auto, val: usize): &mut BackpressureState;
    fn getLowWatermarkBytes(): usize;
    fn setPaused(_: auto, val: bool): &mut BackpressureState;
    fn getPaused(): bool;
    fn setPauseEvents(_: auto, val: u64): &mut BackpressureState;
    fn getPauseEvents(): u64;
    fn reset(_: auto);
    fn eql(other: BackpressureState): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class ServerVarzDto {
    server_id: string,
    server_name: string,
    version: string,
    proto: i32,
    cores: usize,
    mem_bytes: u64,
    connections: usize,
    total_connections: u64,
    routes: usize,
    remotes: usize,
    leafnodes: usize,
    in_msgs: u64,
    out_msgs: u64,
    in_bytes: u64,
    out_bytes: u64,
    slow_consumers: u64,
    subscriptions: u32,
    uptime_secs: u64,
    fn init(): ServerVarzDto;
    fn setServerId(_: auto, val: string): &mut ServerVarzDto;
    fn getServerId(): string;
    fn setServerName(_: auto, val: string): &mut ServerVarzDto;
    fn getServerName(): string;
    fn setVersion(_: auto, val: string): &mut ServerVarzDto;
    fn getVersion(): string;
    fn setProto(_: auto, val: i32): &mut ServerVarzDto;
    fn getProto(): i32;
    fn setCores(_: auto, val: usize): &mut ServerVarzDto;
    fn getCores(): usize;
    fn setMemBytes(_: auto, val: u64): &mut ServerVarzDto;
    fn getMemBytes(): u64;
    fn setConnections(_: auto, val: usize): &mut ServerVarzDto;
    fn getConnections(): usize;
    fn setTotalConnections(_: auto, val: u64): &mut ServerVarzDto;
    fn getTotalConnections(): u64;
    fn setRoutes(_: auto, val: usize): &mut ServerVarzDto;
    fn getRoutes(): usize;
    fn setRemotes(_: auto, val: usize): &mut ServerVarzDto;
    fn getRemotes(): usize;
    fn setLeafnodes(_: auto, val: usize): &mut ServerVarzDto;
    fn getLeafnodes(): usize;
    fn setInMsgs(_: auto, val: u64): &mut ServerVarzDto;
    fn getInMsgs(): u64;
    fn setOutMsgs(_: auto, val: u64): &mut ServerVarzDto;
    fn getOutMsgs(): u64;
    fn setInBytes(_: auto, val: u64): &mut ServerVarzDto;
    fn getInBytes(): u64;
    fn setOutBytes(_: auto, val: u64): &mut ServerVarzDto;
    fn getOutBytes(): u64;
    fn setSlowConsumers(_: auto, val: u64): &mut ServerVarzDto;
    fn getSlowConsumers(): u64;
    fn setSubscriptions(_: auto, val: u32): &mut ServerVarzDto;
    fn getSubscriptions(): u32;
    fn setUptimeSecs(_: auto, val: u64): &mut ServerVarzDto;
    fn getUptimeSecs(): u64;
    fn reset(_: auto);
    fn eql(other: ServerVarzDto): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class ServerConnInfoDto {
    cid: u64,
    kind: string,
    ip: string,
    port: u16,
    name: string,
    lang: string,
    version: string,
    account: string,
    in_msgs: u64,
    out_msgs: u64,
    in_bytes: u64,
    out_bytes: u64,
    pending_bytes: usize,
    subscriptions: u32,
    rtt_us: u64,
    fn init(): ServerConnInfoDto;
    fn setCid(_: auto, val: u64): &mut ServerConnInfoDto;
    fn getCid(): u64;
    fn setKind(_: auto, val: string): &mut ServerConnInfoDto;
    fn getKind(): string;
    fn setIp(_: auto, val: string): &mut ServerConnInfoDto;
    fn getIp(): string;
    fn setPort(_: auto, val: u16): &mut ServerConnInfoDto;
    fn getPort(): u16;
    fn setName(_: auto, val: string): &mut ServerConnInfoDto;
    fn getName(): string;
    fn setLang(_: auto, val: string): &mut ServerConnInfoDto;
    fn getLang(): string;
    fn setVersion(_: auto, val: string): &mut ServerConnInfoDto;
    fn getVersion(): string;
    fn setAccount(_: auto, val: string): &mut ServerConnInfoDto;
    fn getAccount(): string;
    fn setInMsgs(_: auto, val: u64): &mut ServerConnInfoDto;
    fn getInMsgs(): u64;
    fn setOutMsgs(_: auto, val: u64): &mut ServerConnInfoDto;
    fn getOutMsgs(): u64;
    fn setInBytes(_: auto, val: u64): &mut ServerConnInfoDto;
    fn getInBytes(): u64;
    fn setOutBytes(_: auto, val: u64): &mut ServerConnInfoDto;
    fn getOutBytes(): u64;
    fn setPendingBytes(_: auto, val: usize): &mut ServerConnInfoDto;
    fn getPendingBytes(): usize;
    fn setSubscriptions(_: auto, val: u32): &mut ServerConnInfoDto;
    fn getSubscriptions(): u32;
    fn setRttUs(_: auto, val: u64): &mut ServerConnInfoDto;
    fn getRttUs(): u64;
    fn reset(_: auto);
    fn eql(other: ServerConnInfoDto): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class JetStreamServerJszDto {
    server_id: string,
    cluster_name: string,
    memory_bytes: u64,
    storage_bytes: u64,
    reserved_memory: u64,
    reserved_storage: u64,
    accounts: usize,
    streams: usize,
    consumers: usize,
    messages: u64,
    bytes: u64,
    api_total: u64,
    api_errors: u64,
    ha_assets: usize,
    meta_leader: string,
    fn init(): JetStreamServerJszDto;
    fn setServerId(_: auto, val: string): &mut JetStreamServerJszDto;
    fn getServerId(): string;
    fn setClusterName(_: auto, val: string): &mut JetStreamServerJszDto;
    fn getClusterName(): string;
    fn setMemoryBytes(_: auto, val: u64): &mut JetStreamServerJszDto;
    fn getMemoryBytes(): u64;
    fn setStorageBytes(_: auto, val: u64): &mut JetStreamServerJszDto;
    fn getStorageBytes(): u64;
    fn setReservedMemory(_: auto, val: u64): &mut JetStreamServerJszDto;
    fn getReservedMemory(): u64;
    fn setReservedStorage(_: auto, val: u64): &mut JetStreamServerJszDto;
    fn getReservedStorage(): u64;
    fn setAccounts(_: auto, val: usize): &mut JetStreamServerJszDto;
    fn getAccounts(): usize;
    fn setStreams(_: auto, val: usize): &mut JetStreamServerJszDto;
    fn getStreams(): usize;
    fn setConsumers(_: auto, val: usize): &mut JetStreamServerJszDto;
    fn getConsumers(): usize;
    fn setMessages(_: auto, val: u64): &mut JetStreamServerJszDto;
    fn getMessages(): u64;
    fn setBytes(_: auto, val: u64): &mut JetStreamServerJszDto;
    fn getBytes(): u64;
    fn setApiTotal(_: auto, val: u64): &mut JetStreamServerJszDto;
    fn getApiTotal(): u64;
    fn setApiErrors(_: auto, val: u64): &mut JetStreamServerJszDto;
    fn getApiErrors(): u64;
    fn setHaAssets(_: auto, val: usize): &mut JetStreamServerJszDto;
    fn getHaAssets(): usize;
    fn setMetaLeader(_: auto, val: string): &mut JetStreamServerJszDto;
    fn getMetaLeader(): string;
    fn reset(_: auto);
    fn eql(other: JetStreamServerJszDto): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class RaftGroupStatusDto {
    group_name: string,
    leader: string,
    term: u64,
    commit_index: u64,
    applied_index: u64,
    peers: usize,
    quorum: bool,
    catching_up: bool,
    fn init(): RaftGroupStatusDto;
    fn setGroupName(_: auto, val: string): &mut RaftGroupStatusDto;
    fn getGroupName(): string;
    fn setLeader(_: auto, val: string): &mut RaftGroupStatusDto;
    fn getLeader(): string;
    fn setTerm(_: auto, val: u64): &mut RaftGroupStatusDto;
    fn getTerm(): u64;
    fn setCommitIndex(_: auto, val: u64): &mut RaftGroupStatusDto;
    fn getCommitIndex(): u64;
    fn setAppliedIndex(_: auto, val: u64): &mut RaftGroupStatusDto;
    fn getAppliedIndex(): u64;
    fn setPeers(_: auto, val: usize): &mut RaftGroupStatusDto;
    fn getPeers(): usize;
    fn setQuorum(_: auto, val: bool): &mut RaftGroupStatusDto;
    fn getQuorum(): bool;
    fn setCatchingUp(_: auto, val: bool): &mut RaftGroupStatusDto;
    fn getCatchingUp(): bool;
    fn reset(_: auto);
    fn eql(other: RaftGroupStatusDto): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class OperatorClaimsDto {
    iss: string,
    sub: string,
    name: string,
    iat: i64,
    exp: i64,
    system_account: string,
    strict_signing_key_usage: bool,
    version: u8,
    fn init(): OperatorClaimsDto;
    fn setIss(_: auto, val: string): &mut OperatorClaimsDto;
    fn getIss(): string;
    fn setSub(_: auto, val: string): &mut OperatorClaimsDto;
    fn getSub(): string;
    fn setName(_: auto, val: string): &mut OperatorClaimsDto;
    fn getName(): string;
    fn setIat(_: auto, val: i64): &mut OperatorClaimsDto;
    fn getIat(): i64;
    fn setExp(_: auto, val: i64): &mut OperatorClaimsDto;
    fn getExp(): i64;
    fn setSystemAccount(_: auto, val: string): &mut OperatorClaimsDto;
    fn getSystemAccount(): string;
    fn setStrictSigningKeyUsage(_: auto, val: bool): &mut OperatorClaimsDto;
    fn getStrictSigningKeyUsage(): bool;
    fn setVersion(_: auto, val: u8): &mut OperatorClaimsDto;
    fn getVersion(): u8;
    fn reset(_: auto);
    fn eql(other: OperatorClaimsDto): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class AccountClaimsDto {
    iss: string,
    sub: string,
    name: string,
    iat: i64,
    exp: i64,
    max_connections: i64,
    max_leaf_nodes: i64,
    max_data: i64,
    max_payload: i64,
    max_subscriptions: i64,
    max_imports: i64,
    max_exports: i64,
    allow_wildcard_exports: bool,
    disallow_bearer: bool,
    fn init(): AccountClaimsDto;
    fn setIss(_: auto, val: string): &mut AccountClaimsDto;
    fn getIss(): string;
    fn setSub(_: auto, val: string): &mut AccountClaimsDto;
    fn getSub(): string;
    fn setName(_: auto, val: string): &mut AccountClaimsDto;
    fn getName(): string;
    fn setIat(_: auto, val: i64): &mut AccountClaimsDto;
    fn getIat(): i64;
    fn setExp(_: auto, val: i64): &mut AccountClaimsDto;
    fn getExp(): i64;
    fn setMaxConnections(_: auto, val: i64): &mut AccountClaimsDto;
    fn getMaxConnections(): i64;
    fn setMaxLeafNodes(_: auto, val: i64): &mut AccountClaimsDto;
    fn getMaxLeafNodes(): i64;
    fn setMaxData(_: auto, val: i64): &mut AccountClaimsDto;
    fn getMaxData(): i64;
    fn setMaxPayload(_: auto, val: i64): &mut AccountClaimsDto;
    fn getMaxPayload(): i64;
    fn setMaxSubscriptions(_: auto, val: i64): &mut AccountClaimsDto;
    fn getMaxSubscriptions(): i64;
    fn setMaxImports(_: auto, val: i64): &mut AccountClaimsDto;
    fn getMaxImports(): i64;
    fn setMaxExports(_: auto, val: i64): &mut AccountClaimsDto;
    fn getMaxExports(): i64;
    fn setAllowWildcardExports(_: auto, val: bool): &mut AccountClaimsDto;
    fn getAllowWildcardExports(): bool;
    fn setDisallowBearer(_: auto, val: bool): &mut AccountClaimsDto;
    fn getDisallowBearer(): bool;
    fn reset(_: auto);
    fn eql(other: AccountClaimsDto): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class UserClaimsDto {
    iss: string,
    sub: string,
    name: string,
    iat: i64,
    exp: i64,
    issuer_account: string,
    max_subs: i64,
    max_data: i64,
    max_payload: i64,
    bearer_token: bool,
    proxy_required: bool,
    fn init(): UserClaimsDto;
    fn setIss(_: auto, val: string): &mut UserClaimsDto;
    fn getIss(): string;
    fn setSub(_: auto, val: string): &mut UserClaimsDto;
    fn getSub(): string;
    fn setName(_: auto, val: string): &mut UserClaimsDto;
    fn getName(): string;
    fn setIat(_: auto, val: i64): &mut UserClaimsDto;
    fn getIat(): i64;
    fn setExp(_: auto, val: i64): &mut UserClaimsDto;
    fn getExp(): i64;
    fn setIssuerAccount(_: auto, val: string): &mut UserClaimsDto;
    fn getIssuerAccount(): string;
    fn setMaxSubs(_: auto, val: i64): &mut UserClaimsDto;
    fn getMaxSubs(): i64;
    fn setMaxData(_: auto, val: i64): &mut UserClaimsDto;
    fn getMaxData(): i64;
    fn setMaxPayload(_: auto, val: i64): &mut UserClaimsDto;
    fn getMaxPayload(): i64;
    fn setBearerToken(_: auto, val: bool): &mut UserClaimsDto;
    fn getBearerToken(): bool;
    fn setProxyRequired(_: auto, val: bool): &mut UserClaimsDto;
    fn getProxyRequired(): bool;
    fn reset(_: auto);
    fn eql(other: UserClaimsDto): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class UserPermissionsDto {
    pub_allow: string,
    pub_deny: string,
    sub_allow: string,
    sub_deny: string,
    resp_max_msgs: i64,
    resp_ttl_ns: u64,
    fn init(): UserPermissionsDto;
    fn setPubAllow(_: auto, val: string): &mut UserPermissionsDto;
    fn getPubAllow(): string;
    fn setPubDeny(_: auto, val: string): &mut UserPermissionsDto;
    fn getPubDeny(): string;
    fn setSubAllow(_: auto, val: string): &mut UserPermissionsDto;
    fn getSubAllow(): string;
    fn setSubDeny(_: auto, val: string): &mut UserPermissionsDto;
    fn getSubDeny(): string;
    fn setRespMaxMsgs(_: auto, val: i64): &mut UserPermissionsDto;
    fn getRespMaxMsgs(): i64;
    fn setRespTtlNs(_: auto, val: u64): &mut UserPermissionsDto;
    fn getRespTtlNs(): u64;
    fn reset(_: auto);
    fn eql(other: UserPermissionsDto): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class BatchPublishConfigDto {
    batch_id: string,
    stream: string,
    max_messages: usize,
    expected_last_seq: u64,
    expected_last_msg_id: string,
    timeout_ms: u64,
    atomic: bool,
    fn init(): BatchPublishConfigDto;
    fn setBatchId(_: auto, val: string): &mut BatchPublishConfigDto;
    fn getBatchId(): string;
    fn setStream(_: auto, val: string): &mut BatchPublishConfigDto;
    fn getStream(): string;
    fn setMaxMessages(_: auto, val: usize): &mut BatchPublishConfigDto;
    fn getMaxMessages(): usize;
    fn setExpectedLastSeq(_: auto, val: u64): &mut BatchPublishConfigDto;
    fn getExpectedLastSeq(): u64;
    fn setExpectedLastMsgId(_: auto, val: string): &mut BatchPublishConfigDto;
    fn getExpectedLastMsgId(): string;
    fn setTimeoutMs(_: auto, val: u64): &mut BatchPublishConfigDto;
    fn getTimeoutMs(): u64;
    fn setAtomic(_: auto, val: bool): &mut BatchPublishConfigDto;
    fn getAtomic(): bool;
    fn reset(_: auto);
    fn eql(other: BatchPublishConfigDto): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class BatchPublishAckDto {
    stream: string,
    batch_id: string,
    batch_size: usize,
    last_seq: u64,
    domain: string,
    committed: bool,
    fn init(): BatchPublishAckDto;
    fn setStream(_: auto, val: string): &mut BatchPublishAckDto;
    fn getStream(): string;
    fn setBatchId(_: auto, val: string): &mut BatchPublishAckDto;
    fn getBatchId(): string;
    fn setBatchSize(_: auto, val: usize): &mut BatchPublishAckDto;
    fn getBatchSize(): usize;
    fn setLastSeq(_: auto, val: u64): &mut BatchPublishAckDto;
    fn getLastSeq(): u64;
    fn setDomain(_: auto, val: string): &mut BatchPublishAckDto;
    fn getDomain(): string;
    fn setCommitted(_: auto, val: bool): &mut BatchPublishAckDto;
    fn getCommitted(): bool;
    fn reset(_: auto);
    fn eql(other: BatchPublishAckDto): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class DirectBatchGetRequestDto {
    stream: string,
    subject_filter: string,
    start_seq: u64,
    batch: usize,
    max_bytes: usize,
    up_to_seq: u64,
    up_to_time_ns: i64,
    multi_last: bool,
    fn init(): DirectBatchGetRequestDto;
    fn setStream(_: auto, val: string): &mut DirectBatchGetRequestDto;
    fn getStream(): string;
    fn setSubjectFilter(_: auto, val: string): &mut DirectBatchGetRequestDto;
    fn getSubjectFilter(): string;
    fn setStartSeq(_: auto, val: u64): &mut DirectBatchGetRequestDto;
    fn getStartSeq(): u64;
    fn setBatch(_: auto, val: usize): &mut DirectBatchGetRequestDto;
    fn getBatch(): usize;
    fn setMaxBytes(_: auto, val: usize): &mut DirectBatchGetRequestDto;
    fn getMaxBytes(): usize;
    fn setUpToSeq(_: auto, val: u64): &mut DirectBatchGetRequestDto;
    fn getUpToSeq(): u64;
    fn setUpToTimeNs(_: auto, val: i64): &mut DirectBatchGetRequestDto;
    fn getUpToTimeNs(): i64;
    fn setMultiLast(_: auto, val: bool): &mut DirectBatchGetRequestDto;
    fn getMultiLast(): bool;
    fn reset(_: auto);
    fn eql(other: DirectBatchGetRequestDto): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class MessageTtlPolicyDto {
    stream: string,
    default_ttl_secs: u64,
    max_ttl_secs: u64,
    allow_per_msg_ttl: bool,
    delete_marker_ttl_secs: u64,
    fn init(): MessageTtlPolicyDto;
    fn setStream(_: auto, val: string): &mut MessageTtlPolicyDto;
    fn getStream(): string;
    fn setDefaultTtlSecs(_: auto, val: u64): &mut MessageTtlPolicyDto;
    fn getDefaultTtlSecs(): u64;
    fn setMaxTtlSecs(_: auto, val: u64): &mut MessageTtlPolicyDto;
    fn getMaxTtlSecs(): u64;
    fn setAllowPerMsgTtl(_: auto, val: bool): &mut MessageTtlPolicyDto;
    fn getAllowPerMsgTtl(): bool;
    fn setDeleteMarkerTtlSecs(_: auto, val: u64): &mut MessageTtlPolicyDto;
    fn getDeleteMarkerTtlSecs(): u64;
    fn reset(_: auto);
    fn eql(other: MessageTtlPolicyDto): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class SubjectMappingRule {
    source: string,
    destination: string,
    weight_pct: u8,
    cluster: string,
    partition_count: u32,
    partition_token_idx: usize,
    fn init(): SubjectMappingRule;
    fn setSource(_: auto, val: string): &mut SubjectMappingRule;
    fn getSource(): string;
    fn setDestination(_: auto, val: string): &mut SubjectMappingRule;
    fn getDestination(): string;
    fn setWeightPct(_: auto, val: u8): &mut SubjectMappingRule;
    fn getWeightPct(): u8;
    fn setCluster(_: auto, val: string): &mut SubjectMappingRule;
    fn getCluster(): string;
    fn setPartitionCount(_: auto, val: u32): &mut SubjectMappingRule;
    fn getPartitionCount(): u32;
    fn setPartitionTokenIdx(_: auto, val: usize): &mut SubjectMappingRule;
    fn getPartitionTokenIdx(): usize;
    fn reset(_: auto);
    fn eql(other: SubjectMappingRule): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class PartitionTransformRule {
    source_pattern: string,
    dest_pattern: string,
    num_partitions: u32,
    token_index: usize,
    hash_seed: u64,
    fn init(): PartitionTransformRule;
    fn setSourcePattern(_: auto, val: string): &mut PartitionTransformRule;
    fn getSourcePattern(): string;
    fn setDestPattern(_: auto, val: string): &mut PartitionTransformRule;
    fn getDestPattern(): string;
    fn setNumPartitions(_: auto, val: u32): &mut PartitionTransformRule;
    fn getNumPartitions(): u32;
    fn setTokenIndex(_: auto, val: usize): &mut PartitionTransformRule;
    fn getTokenIndex(): usize;
    fn setHashSeed(_: auto, val: u64): &mut PartitionTransformRule;
    fn getHashSeed(): u64;
    fn reset(_: auto);
    fn eql(other: PartitionTransformRule): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export fn computeSubjectPartition(token: string, num_partitions: u32): u32;
export class DirectGetBySeqReq {
    stream: string,
    seq: u64,
    include_headers: bool,
    fn init(): DirectGetBySeqReq;
    fn setStream(_: auto, val: string): &mut DirectGetBySeqReq;
    fn getStream(): string;
    fn setSeq(_: auto, val: u64): &mut DirectGetBySeqReq;
    fn getSeq(): u64;
    fn setIncludeHeaders(_: auto, val: bool): &mut DirectGetBySeqReq;
    fn getIncludeHeaders(): bool;
    fn reset(_: auto);
    fn eql(other: DirectGetBySeqReq): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class DirectGetLastBySubjectReq {
    stream: string,
    last_by_subj: string,
    include_headers: bool,
    fn init(): DirectGetLastBySubjectReq;
    fn setStream(_: auto, val: string): &mut DirectGetLastBySubjectReq;
    fn getStream(): string;
    fn setLastBySubj(_: auto, val: string): &mut DirectGetLastBySubjectReq;
    fn getLastBySubj(): string;
    fn setIncludeHeaders(_: auto, val: bool): &mut DirectGetLastBySubjectReq;
    fn getIncludeHeaders(): bool;
    fn reset(_: auto);
    fn eql(other: DirectGetLastBySubjectReq): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class StreamCursorState {
    stream: string,
    current_seq: u64,
    end_seq: u64,
    batch_size: usize,
    messages_read: u64,
    exhausted: bool,
    fn init(): StreamCursorState;
    fn setStream(_: auto, val: string): &mut StreamCursorState;
    fn getStream(): string;
    fn setCurrentSeq(_: auto, val: u64): &mut StreamCursorState;
    fn getCurrentSeq(): u64;
    fn setEndSeq(_: auto, val: u64): &mut StreamCursorState;
    fn getEndSeq(): u64;
    fn setBatchSize(_: auto, val: usize): &mut StreamCursorState;
    fn getBatchSize(): usize;
    fn setMessagesRead(_: auto, val: u64): &mut StreamCursorState;
    fn getMessagesRead(): u64;
    fn setExhausted(_: auto, val: bool): &mut StreamCursorState;
    fn getExhausted(): bool;
    fn reset(_: auto);
    fn eql(other: StreamCursorState): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class AdvisoryStreamLeaderElected {
    stream: string,
    leader: string,
    cluster: string,
    domain: string,
    replicas: usize,
    timestamp_ns: i64,
    fn init(): AdvisoryStreamLeaderElected;
    fn setStream(_: auto, val: string): &mut AdvisoryStreamLeaderElected;
    fn getStream(): string;
    fn setLeader(_: auto, val: string): &mut AdvisoryStreamLeaderElected;
    fn getLeader(): string;
    fn setCluster(_: auto, val: string): &mut AdvisoryStreamLeaderElected;
    fn getCluster(): string;
    fn setDomain(_: auto, val: string): &mut AdvisoryStreamLeaderElected;
    fn getDomain(): string;
    fn setReplicas(_: auto, val: usize): &mut AdvisoryStreamLeaderElected;
    fn getReplicas(): usize;
    fn setTimestampNs(_: auto, val: i64): &mut AdvisoryStreamLeaderElected;
    fn getTimestampNs(): i64;
    fn reset(_: auto);
    fn eql(other: AdvisoryStreamLeaderElected): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class AdvisoryConsumerPaused {
    stream: string,
    consumer: string,
    paused: bool,
    pause_until_ns: i64,
    domain: string,
    timestamp_ns: i64,
    fn init(): AdvisoryConsumerPaused;
    fn setStream(_: auto, val: string): &mut AdvisoryConsumerPaused;
    fn getStream(): string;
    fn setConsumer(_: auto, val: string): &mut AdvisoryConsumerPaused;
    fn getConsumer(): string;
    fn setPaused(_: auto, val: bool): &mut AdvisoryConsumerPaused;
    fn getPaused(): bool;
    fn setPauseUntilNs(_: auto, val: i64): &mut AdvisoryConsumerPaused;
    fn getPauseUntilNs(): i64;
    fn setDomain(_: auto, val: string): &mut AdvisoryConsumerPaused;
    fn getDomain(): string;
    fn setTimestampNs(_: auto, val: i64): &mut AdvisoryConsumerPaused;
    fn getTimestampNs(): i64;
    fn reset(_: auto);
    fn eql(other: AdvisoryConsumerPaused): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class AdvisoryStreamMsgDeleted {
    stream: string,
    sequence: u64,
    bytes: u64,
    reason: string,
    domain: string,
    timestamp_ns: i64,
    fn init(): AdvisoryStreamMsgDeleted;
    fn setStream(_: auto, val: string): &mut AdvisoryStreamMsgDeleted;
    fn getStream(): string;
    fn setSequence(_: auto, val: u64): &mut AdvisoryStreamMsgDeleted;
    fn getSequence(): u64;
    fn setBytes(_: auto, val: u64): &mut AdvisoryStreamMsgDeleted;
    fn getBytes(): u64;
    fn setReason(_: auto, val: string): &mut AdvisoryStreamMsgDeleted;
    fn getReason(): string;
    fn setDomain(_: auto, val: string): &mut AdvisoryStreamMsgDeleted;
    fn getDomain(): string;
    fn setTimestampNs(_: auto, val: i64): &mut AdvisoryStreamMsgDeleted;
    fn getTimestampNs(): i64;
    fn reset(_: auto);
    fn eql(other: AdvisoryStreamMsgDeleted): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

