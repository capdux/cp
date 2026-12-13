// Type definitions for CP

export error CacheError { InvalidEndpoint, HttpFailure, NetworkFailure, AggregateWriteFailure, IoFailure, InvalidJson, InvalidKey, InvalidHex, OutOfMemory, Timeout }

export class HttpError {
    message: &[]u8,
    code: u16,
    fn init(message: &[]u8, code: u16): HttpError;
    fn isClientError(): bool;
    fn isServerError(): bool;
    fn isSuccess(): bool;
}

export class NetworkError {
    message: &[]u8,
    code: &[]u8,
    fn init(message: &[]u8, code: &[]u8): NetworkError;
    fn isTimeout(): bool;
    fn isParamsError(): bool;
}

export enum CacheValueKind {
    Binary,
    Json
}

export class CacheValue {
    kind: CacheValueKind,
    data: []u8,
    fn binary(allocator: std.mem.Allocator, bytes: &[]u8): !CacheValue;
    fn json(allocator: std.mem.Allocator, text: &[]u8): !CacheValue;
    fn clone(allocator: std.mem.Allocator): !CacheValue;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn isBinary(): bool;
    fn asString(): &[]u8;
}

export class CacheLogEntry {
    action_name: &[]u8,
    log_entry_label: []u8,
    action_result: &[]u8,
    duration_ms: i64,
}

export class CacheLogger {
    entries: std.ArrayList(CacheLogEntry),
    enabled: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn log(_: auto, allocator: std.mem.Allocator, action_name: &[]u8, label: &[]u8, result: &[]u8, duration_ms: i64): !void;
    fn count(): usize;
    fn clear(_: auto, allocator: std.mem.Allocator);
}

export class StoreWriteFailure {
    store_name: &[]u8,
    error_message: &[]u8,
}

export class AggregateWriteError {
    failures: std.ArrayList(StoreWriteFailure),
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn add(_: auto, allocator: std.mem.Allocator, store_name: &[]u8, error_message: &[]u8): !void;
    fn formatMessage(allocator: std.mem.Allocator): ![]u8;
}

export fn bytesToHex(allocator: std.mem.Allocator, bytes: &[]u8): ![]u8;
export fn hexNibble(c: u8): u8?;
export fn hexToBytes(allocator: std.mem.Allocator, hex: &[]u8): ![]u8;
export fn canonicalizeJson(allocator: std.mem.Allocator, json_text: &[]u8): ![]u8;
export fn stableHash(allocator: std.mem.Allocator, json_text: &[]u8): ![16]u8;
export fn stableHashHex(allocator: std.mem.Allocator, json_text: &[]u8): ![]u8;
export fn stableHashRaw(data: &[]u8): [16]u8;
export class FileStoreOptions {
    root: &[]u8,
}

export class FileStore {
    root: &[]u8,
    name: &[]u8,
    fn init(options: FileStoreOptions): FileStore;
    fn getFilePath(allocator: std.mem.Allocator, key: &[]u8): ![]u8;
    fn get(allocator: std.mem.Allocator, key: &[]u8): !CacheValue?;
    fn set(allocator: std.mem.Allocator, key: &[]u8, value: &CacheValue): !void;
    fn clear(allocator: std.mem.Allocator);
}

export class AutoCleanFileStoreOptions {
    root: &[]u8,
    interval_ms: u64,
    cleanup_threshold_ms: u64,
}

export class CleanupStats {
    scanned: usize,
    removed: usize,
    errors: usize,
}

export class AutoCleanFileStore {
    store: FileStore,
    interval_ms: u64,
    cleanup_threshold_ms: u64,
    warned: bool,
    name: &[]u8,
    fn init(options: AutoCleanFileStoreOptions): AutoCleanFileStore;
    fn get(allocator: std.mem.Allocator, key: &[]u8): !CacheValue?;
    fn set(allocator: std.mem.Allocator, key: &[]u8, value: &CacheValue): !void;
    fn clear(allocator: std.mem.Allocator);
    fn doCleanup(_: auto, allocator: std.mem.Allocator, now_ms: i64): !CleanupStats;
}

export class KeyValuePair {
    key: &[]u8,
    value: &[]u8,
}

export class HttpEndpointOptions {
    endpoint: &[]u8,
    timeout: u32,
    max_sockets: u32,
    max_attempts: u32,
    debug: bool,
    retry_network_errors: bool,
    headers: &[]KeyValuePair,
    params: &[]KeyValuePair,
    additional_success_statuses: &[]u16,
    retry_statuses: &[]u16,
    proxy: (&[]u8)?,
}

export class HttpEndpointConfig {
    scheme: &[]u8,
    host: &[]u8,
    port: u16,
    path: &[]u8,
    timeout: u32,
    max_sockets: u32,
    max_attempts: u32,
    debug: bool,
    retry_network_errors: bool,
    headers: &[]KeyValuePair,
    params: &[]KeyValuePair,
    additional_success_statuses: &[]u16,
    retry_statuses: &[]u16,
    proxy: (&[]u8)?,
    fn parse(options: HttpEndpointOptions): !HttpEndpointConfig;
    fn isAdditionalSuccessStatus(code: u16): bool;
    fn shouldRetryHttpStatus(code: u16): bool;
    fn buildRequestPath(allocator: std.mem.Allocator, key: &[]u8, extra_params: &[]KeyValuePair): ![]u8;
}

export class HttpResponseMock {
    status_code: u16,
    body: &[]u8,
    network_error: (&[]u8)?,
}

export fn encodeWirePayload(allocator: std.mem.Allocator, value: &CacheValue): ![]u8;
export fn decodeWirePayload(allocator: std.mem.Allocator, raw: &[]u8): !CacheValue;
export fn computeBackoffDelayMs(attempt: u32, base_delay_ms: u32, max_delay_ms: u32): u32;
export class HttpStoreOptions {
    endpoint: &[]u8,
    timeout: u32,
    max_sockets: u32,
    max_attempts: u32,
    debug: bool,
    retry_network_errors: bool,
    headers: &[]KeyValuePair,
    params: &[]KeyValuePair,
    additional_success_statuses: &[]u16,
    retry_statuses: &[]u16,
    get_options: HttpEndpointOptions?,
    set_options: HttpEndpointOptions?,
    max_in_flight_reads: usize,
}

export class HttpStore {
    get_endpoint: HttpEndpointConfig,
    set_endpoint: HttpEndpointConfig,
    name: &[]u8,
    last_http_error: HttpError?,
    last_network_error: NetworkError?,
    memory_backing: std.StringHashMapUnmanaged([]u8),
    fn init(options: HttpStoreOptions): !HttpStore;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn handleGetResponse(_: auto, allocator: std.mem.Allocator, res: HttpResponseMock): !CacheValue?;
    fn handleSetResponse(_: auto, res: HttpResponseMock): !void;
    fn get(allocator: std.mem.Allocator, key: &[]u8): !CacheValue?;
    fn set(_: auto, allocator: std.mem.Allocator, key: &[]u8, value: &CacheValue): !void;
    fn clear(_: auto, allocator: std.mem.Allocator);
}

export class HttpGetStore {
    store: HttpStore,
    warned: bool,
    max_in_flight_reads: usize,
    in_flight_reads: usize,
    warning_count: usize,
    name: &[]u8,
    fn init(options: HttpStoreOptions): !HttpGetStore;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn get(_: auto, allocator: std.mem.Allocator, key: &[]u8): !CacheValue?;
    fn set(_: auto, _: std.mem.Allocator, _: &[]u8, _: &CacheValue): !void;
    fn recordWarning(_: auto);
}

export enum StoreTag {
    File,
    AutoCleanFile,
    Http,
    HttpGet
}

export class StoreRef {
    tag: StoreTag,
    file_store: (&mut FileStore)?,
    auto_clean_store: (&mut AutoCleanFileStore)?,
    http_store: (&mut HttpStore)?,
    http_get_store: (&mut HttpGetStore)?,
    fn fromFileStore(s: &mut FileStore): StoreRef;
    fn fromAutoCleanFileStore(s: &mut AutoCleanFileStore): StoreRef;
    fn fromHttpStore(s: &mut HttpStore): StoreRef;
    fn fromHttpGetStore(s: &mut HttpGetStore): StoreRef;
    fn getName(): &[]u8;
    fn get(allocator: std.mem.Allocator, key: &[]u8): !CacheValue?;
    fn set(allocator: std.mem.Allocator, key: &[]u8, value: &CacheValue): !void;
}

export class Cache {
    stores: std.ArrayList(StoreRef),
    hits: std.StringHashMapUnmanaged(usize),
    logger: (&mut CacheLogger)?,
    fn init(allocator: std.mem.Allocator, stores: &[]StoreRef): !Cache;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn setLogger(_: auto, logger: (&mut CacheLogger)?);
    fn isDisabled(): bool;
    fn get(_: auto, allocator: std.mem.Allocator, key: &[]u8): !CacheValue?;
    fn stopIndex(key_hex: &[]u8): usize;
    fn set(_: auto, allocator: std.mem.Allocator, key: &[]u8, value: &CacheValue): !void;
}

