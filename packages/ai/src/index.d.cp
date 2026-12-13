// Type definitions for CP

export enum AIErrorKind {
    AISDKError,
    APICallError,
    DownloadError,
    EmptyResponseBodyError,
    InvalidArgumentError,
    InvalidDataContentError,
    InvalidMessageRoleError,
    InvalidPromptError,
    InvalidResponseDataError,
    InvalidToolInputError,
    JSONParseError,
    LoadAPIKeyError,
    LoadSettingError,
    MessageConversionError,
    NoContentGeneratedError,
    NoImageGeneratedError,
    NoObjectGeneratedError,
    NoOutputGeneratedError,
    NoSpeechGeneratedError,
    NoSuchModelError,
    NoSuchProviderError,
    NoSuchToolError,
    NoTranscriptGeneratedError,
    NoVideoGeneratedError,
    RetryError,
    ToolCallRepairError,
    TooManyEmbeddingValuesForCallError,
    TypeValidationError,
    UnsupportedFunctionalityError,
    UnsupportedModelVersionError,
    AbortError,
    TimeoutError
}

export enum RetryErrorReason {
    MaxRetriesExceeded,
    ErrorNotRetryable,
    Abort
}

export enum ModelTypeKind {
    LanguageModel,
    TextEmbeddingModel,
    EmbeddingModel,
    ImageModel,
    SpeechModel,
    TranscriptionModel,
    VideoModel,
    RerankingModel,
    Unknown
}

export class ErrorHeader {
    name: string,
    value: string,
}

export class ErrorResponseSummary {
    id: string,
    timestamp_ms: i64,
    model_id: string,
    status_code: u16,
}

export class ErrorUsageSummary {
    input_tokens: u64,
    output_tokens: u64,
    total_tokens: u64,
}

export class AIError {
    kind: AIErrorKind,
    name: string,
    message: string,
    cause_message: string,
    url: string,
    request_body: string,
    status_code: u16?,
    response_headers: &[]ErrorHeader,
    response_body: string,
    is_retryable: bool,
    data: string,
    parameter_name: string,
    value_repr: string,
    text: string,
    prompt_repr: string,
    model_id: string,
    model_type: ModelTypeKind,
    provider_id: string,
    available_providers: &[]string,
    tool_name: string,
    available_tools: &[]string,
    tool_input: string,
    functionality: string,
    expected_version: string,
    actual_version: string,
    max_embeddings_per_call: usize,
    values_count: usize,
    retry_reason: RetryErrorReason,
    attempts_count: usize,
    last_error_message: string,
    finish_reason: string,
    response_summary: ErrorResponseSummary?,
    usage_summary: ErrorUsageSummary?,
    original_error_message: string,
    repair_error_message: string,
    env_var_name: string,
    setting_name: string,
    role: string,
    fn isKind(target: AIErrorKind): bool;
    fn errorMarker(): string;
    fn hasStatusCode(): bool;
    fn getStatusCode(): u16;
    fn isClientError(): bool;
    fn isServerError(): bool;
    fn isRateLimited(): bool;
    fn isAuthError(): bool;
    fn isNetworkOrTransient(): bool;
    fn getResponseHeader(header_name: string): string?;
    fn formatShort(allocator: std.mem.Allocator): !string;
    fn formatDetailed(allocator: std.mem.Allocator): !string;
    fn toJson(allocator: std.mem.Allocator): !string;
}

export class AIErrorChain {
    errors: std.ArrayListUnmanaged(AIError),
    fn init(): AIErrorChain;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn push(_: auto, allocator: std.mem.Allocator, e: AIError): !void;
    fn len(): usize;
    fn isEmpty(): bool;
    fn last(): AIError?;
    fn first(): AIError?;
    fn items(): &[]AIError;
    fn formatSummary(allocator: std.mem.Allocator): !string;
}

export fn errorKindName(kind: AIErrorKind): string;
export fn errorKindMarker(kind: AIErrorKind): string;
export fn retryReasonName(reason: RetryErrorReason): string;
export fn modelTypeName(mt: ModelTypeKind): string;
export fn isHttpStatusRetryable(status_code: u16): bool;
export fn aiSdkError(message: string, cause_message: string): AIError;
export class APICallErrorParams {
    message: string,
    url: string,
    request_body: string,
    status_code: u16?,
    response_headers: &[]ErrorHeader,
    response_body: string,
    cause_message: string,
    is_retryable: bool?,
    data: string,
}

export fn apiCallError(params: APICallErrorParams): AIError;
export fn downloadError(allocator: std.mem.Allocator, url: string, status_code: u16?, status_text: string, cause_message: string): !AIError;
export fn emptyResponseBodyError(message: string): AIError;
export fn invalidArgumentError(allocator: std.mem.Allocator, parameter_name: string, value_repr: string, message: string): !AIError;
export fn invalidDataContentError(allocator: std.mem.Allocator, content_repr: string, cause_message: string): !AIError;
export fn invalidMessageRoleError(allocator: std.mem.Allocator, role: string): !AIError;
export fn invalidPromptError(allocator: std.mem.Allocator, prompt_repr: string, message: string, cause_message: string): !AIError;
export fn invalidResponseDataError(allocator: std.mem.Allocator, data: string, message: string): !AIError;
export fn invalidToolInputError(allocator: std.mem.Allocator, tool_name: string, tool_input: string, cause_message: string): !AIError;
export fn jsonParseError(allocator: std.mem.Allocator, text: string, cause_message: string): !AIError;
export fn loadApiKeyError(allocator: std.mem.Allocator, api_key_name: string, env_var_name: string, description: string): !AIError;
export fn loadSettingError(allocator: std.mem.Allocator, setting_name: string, env_var_name: string, description: string): !AIError;
export fn messageConversionError(allocator: std.mem.Allocator, original_message: string, message: string): !AIError;
export fn noContentGeneratedError(message: string): AIError;
export fn noImageGeneratedError(message: string, cause_message: string): AIError;
export class NoObjectGeneratedParams {
    message: string,
    cause_message: string,
    text: string,
    response_summary: ErrorResponseSummary?,
    usage_summary: ErrorUsageSummary?,
    finish_reason: string,
}

export fn noObjectGeneratedError(params: NoObjectGeneratedParams): AIError;
export fn noOutputGeneratedError(message: string, cause_message: string): AIError;
export fn noSpeechGeneratedError(message: string): AIError;
export fn noTranscriptGeneratedError(message: string): AIError;
export fn noVideoGeneratedError(message: string): AIError;
export fn noSuchModelError(allocator: std.mem.Allocator, model_id: string, model_type: ModelTypeKind, extra_message: string): !AIError;
export fn noSuchProviderError(allocator: std.mem.Allocator, model_id: string, model_type: ModelTypeKind, provider_id: string, available_providers: &[]string): !AIError;
export fn noSuchToolError(allocator: std.mem.Allocator, tool_name: string, available_tools: &[]string): !AIError;
export fn retryError(allocator: std.mem.Allocator, message: string, reason: RetryErrorReason, attempts_count: usize, last_error_message: string): !AIError;
export fn toolCallRepairError(allocator: std.mem.Allocator, original_error_message: string, repair_error_message: string): !AIError;
export fn tooManyEmbeddingValuesError(allocator: std.mem.Allocator, provider_id: string, model_id: string, max_embeddings_per_call: usize, values_count: usize): !AIError;
export fn typeValidationError(allocator: std.mem.Allocator, value_repr: string, cause_message: string): !AIError;
export fn unsupportedFunctionalityError(allocator: std.mem.Allocator, functionality: string, extra_message: string): !AIError;
export fn unsupportedModelVersionError(allocator: std.mem.Allocator, provider_id: string, model_id: string, actual_version: string, expected_version: string): !AIError;
export fn abortError(message: string): AIError;
export fn timeoutError(allocator: std.mem.Allocator, timeout_ms: u64): !AIError;
export fn isAISDKError(e: AIError): bool;
export fn isAPICallError(e: AIError): bool;
export fn isDownloadError(e: AIError): bool;
export fn isEmptyResponseBodyError(e: AIError): bool;
export fn isInvalidArgumentError(e: AIError): bool;
export fn isInvalidDataContentError(e: AIError): bool;
export fn isInvalidMessageRoleError(e: AIError): bool;
export fn isInvalidPromptError(e: AIError): bool;
export fn isInvalidResponseDataError(e: AIError): bool;
export fn isInvalidToolInputError(e: AIError): bool;
export fn isJSONParseError(e: AIError): bool;
export fn isLoadAPIKeyError(e: AIError): bool;
export fn isLoadSettingError(e: AIError): bool;
export fn isMessageConversionError(e: AIError): bool;
export fn isNoContentGeneratedError(e: AIError): bool;
export fn isNoImageGeneratedError(e: AIError): bool;
export fn isNoObjectGeneratedError(e: AIError): bool;
export fn isNoOutputGeneratedError(e: AIError): bool;
export fn isNoSpeechGeneratedError(e: AIError): bool;
export fn isNoSuchModelError(e: AIError): bool;
export fn isNoSuchProviderError(e: AIError): bool;
export fn isNoSuchToolError(e: AIError): bool;
export fn isNoTranscriptGeneratedError(e: AIError): bool;
export fn isNoVideoGeneratedError(e: AIError): bool;
export fn isRetryError(e: AIError): bool;
export fn isToolCallRepairError(e: AIError): bool;
export fn isTooManyEmbeddingValuesError(e: AIError): bool;
export fn isTypeValidationError(e: AIError): bool;
export fn isUnsupportedFunctionalityError(e: AIError): bool;
export fn isUnsupportedModelVersionError(e: AIError): bool;
export fn isAbortError(e: AIError): bool;
export fn isTimeoutError(e: AIError): bool;
export fn isRetryableError(e: AIError): bool;
export fn getErrorMessage(e: AIError): string;
export fn hasErrorMarker(marker: string, expected: string): bool;
export { startsWith, endsWith } from "cap:ascii";
export class IdGeneratorOptions {
    prefix: string,
    separator: string,
    size: usize,
    alphabet: string,
    seed: u64?,
}

export class IdGenerator {
    prefix: string,
    separator: string,
    size: usize,
    alphabet: string,
    state: u64,
    counter: u64,
    fn init(opts: IdGeneratorOptions): IdGenerator;
    fn nextU64(_: auto): u64;
    fn next(_: auto, allocator: std.mem.Allocator): !string;
}

export fn createIdGenerator(opts: IdGeneratorOptions): IdGenerator;
export fn generateId(allocator: std.mem.Allocator): !string;
export fn generatePrefixedId(allocator: std.mem.Allocator, prefix: string, size: usize): !string;
export fn generateUuidV4(allocator: std.mem.Allocator, seed_opt: u64?): !string;
export fn encodeBase64(allocator: std.mem.Allocator, input: &[]u8): !string;
export fn encodeBase64Url(allocator: std.mem.Allocator, input: &[]u8): !string;
export fn decodeBase64(allocator: std.mem.Allocator, input: string): ![]u8;
export fn isValidBase64(input: string): bool;
export class ParsedDataUrl {
    media_type: string,
    is_base64: bool,
    data: string,
}

export fn parseDataUrl(url: string): ParsedDataUrl?;
export fn formatDataUrl(allocator: std.mem.Allocator, media_type: string, bytes: &[]u8): !string;
export fn detectMediaType(bytes: &[]u8): string;
export fn mediaTypeFromExtension(ext_raw: string): string;
export fn extensionFromMediaType(mt: string): string;
export class SseEvent {
    event: string,
    data: string,
    id: string,
    retry_ms: u64?,
}

export class SseParser {
    line_buf: std.ArrayListUnmanaged(u8),
    cur_event: std.ArrayListUnmanaged(u8),
    cur_data: std.ArrayListUnmanaged(u8),
    cur_id: std.ArrayListUnmanaged(u8),
    cur_retry: u64?,
    has_data: bool,
    events: std.ArrayListUnmanaged(SseEvent),
    fn init(): SseParser;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn feed(_: auto, allocator: std.mem.Allocator, chunk: string): !void;
    fn flush(_: auto, allocator: std.mem.Allocator): !void;
    fn processLine(_: auto, allocator: std.mem.Allocator, line: string): !void;
    fn dispatchEvent(_: auto, allocator: std.mem.Allocator): !void;
    fn items(): &[]SseEvent;
}

export fn parseSseStream(allocator: std.mem.Allocator, raw: string): ![]SseEvent;
export fn formatSseEvent(allocator: std.mem.Allocator, ev: SseEvent): !string;
export fn formatSseData(allocator: std.mem.Allocator, data: string): !string;
export fn formatSseComment(allocator: std.mem.Allocator, comment: string): !string;
export class StringStream {
    chunks: std.ArrayListUnmanaged(string),
    cursor: usize,
    closed: bool,
    fn init(): StringStream;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn push(_: auto, allocator: std.mem.Allocator, chunk: string): !void;
    fn close(_: auto);
    fn next(_: auto): string?;
    fn reset(_: auto);
    fn len(): usize;
    fn remaining(): usize;
    fn collectAll(allocator: std.mem.Allocator): !string;
    fn tee(_: auto, allocator: std.mem.Allocator): !StringStream;
}

export class HeaderPair {
    name: string,
    value: string,
}

export class HeadersMap {
    entries: std.ArrayListUnmanaged(HeaderPair),
    fn init(): HeadersMap;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn set(_: auto, allocator: std.mem.Allocator, name: string, value: string): !void;
    fn get(name: string): string?;
    fn has(name: string): bool;
    fn delete(_: auto, name: string): bool;
    fn len(): usize;
    fn items(): &[]HeaderPair;
}

export fn combineHeaders(allocator: std.mem.Allocator, base: &[]HeaderPair, override_headers: &[]HeaderPair): !HeadersMap;
export fn estimateTokens(text: string): u64;
export fn truncateToTokenBudget(text: string, max_tokens: u64): string;
export fn isHttpUrl(s: string): bool;
export fn isDataUrl(s: string): bool;
export fn joinUrl(allocator: std.mem.Allocator, base: string, path: string): !string;
export fn containsStr(haystack: string, needle: string): bool;
export fn indexOfChar(s: string, ch: u8): usize?;
export fn lastIndexOfChar(s: string, ch: u8): usize?;
export fn eqlIgnoreCase(a: string, b: string): bool;
export fn trimWhitespace(s: string): string;
export fn toLowerAlloc(allocator: std.mem.Allocator, s: string): !string;
export fn toUpperAlloc(allocator: std.mem.Allocator, s: string): !string;
export fn escapeJsonString(allocator: std.mem.Allocator, s: string): !string;
export fn appendEscapedJsonString(allocator: std.mem.Allocator, buf: &mut std.ArrayListUnmanaged(u8), s: string): !void;
export fn fnv1aHash64(data: &[]u8): u64;
export fn currentTimeMs(): i64;
export fn isUtf8Valid(bytes: &[]u8): bool;
export fn stripMarkdownCodeFence(s: string): string;
export enum LogLevel {
    Debug,
    Info,
    Warn,
    Error,
    Silent
}

export fn logLevelRank(level: LogLevel): u8;
export fn logLevelName(level: LogLevel): string;
export fn parseLogLevel(name: string): LogLevel;
export class LogField {
    key: string,
    value: string,
}

export class LogEntry {
    timestamp_ms: i64,
    level: LogLevel,
    namespace: string,
    message: string,
    fields: &[]LogField,
    fn formatText(allocator: std.mem.Allocator): !string;
    fn formatJson(allocator: std.mem.Allocator): !string;
}

export fn isSensitiveKey(key: string): bool;
export fn redactFieldValue(key: string, value: string): string;
export fn redactTextAlloc(allocator: std.mem.Allocator, text: string): !string;
export class LoggerOptions {
    level: LogLevel,
    namespace: string,
    redact_sensitive: bool,
    max_buffer_entries: usize,
    write_to_stderr: bool,
}

export class Logger {
    level: LogLevel,
    namespace: string,
    redact_sensitive: bool,
    max_buffer_entries: usize,
    write_to_stderr: bool,
    bound_fields: std.ArrayListUnmanaged(LogField),
    entries: std.ArrayListUnmanaged(LogEntry),
    owned_field_slices: std.ArrayListUnmanaged([]LogField),
    fn init(opts: LoggerOptions): Logger;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn isEnabled(target: LogLevel): bool;
    fn setLevel(_: auto, level: LogLevel);
    fn bindField(_: auto, allocator: std.mem.Allocator, key: string, value: string): !void;
    fn log(_: auto, allocator: std.mem.Allocator, level: LogLevel, message: string, fields: &[]LogField): !void;
    fn debug(_: auto, allocator: std.mem.Allocator, message: string, fields: &[]LogField): !void;
    fn info(_: auto, allocator: std.mem.Allocator, message: string, fields: &[]LogField): !void;
    fn warn(_: auto, allocator: std.mem.Allocator, message: string, fields: &[]LogField): !void;
    fn err(_: auto, allocator: std.mem.Allocator, message: string, fields: &[]LogField): !void;
    fn child(allocator: std.mem.Allocator, sub_namespace: string): !Logger;
    fn getEntries(): &[]LogEntry;
    fn countByLevel(target: LogLevel): usize;
    fn clear(_: auto);
}

export fn createLogger(opts: LoggerOptions): Logger;
export fn noopLogger(): Logger;
export fn memoryLogger(level: LogLevel): Logger;
export class AbortSignal {
    aborted: bool,
    reason: string,
    deadline_ms: i64?,
    fn none(): AbortSignal;
    fn withTimeout(timeout_ms: i64): AbortSignal;
    fn isAborted(): bool;
    fn getReason(): string;
    fn checkAborted(): !void;
}

export class AbortController {
    signal: AbortSignal,
    fn init(): AbortController;
    fn abort(_: auto, reason: string);
    fn isAborted(): bool;
    fn getSignal(): AbortSignal;
}

export fn combineAbortSignals(signals: &[]AbortSignal): AbortSignal;
export class RateLimitInfo {
    limit_requests: u64?,
    remaining_requests: u64?,
    reset_requests_ms: u64?,
    limit_tokens: u64?,
    remaining_tokens: u64?,
    reset_tokens_ms: u64?,
    retry_after_ms: u64?,
}

export fn parseRetryAfterMs(header_value: string): u64?;
export fn parseRateLimitHeaders(headers: &[]ErrorHeader): RateLimitInfo;
export enum BackoffStrategy {
    Exponential,
    Linear,
    Constant
}

export class RetryOptions {
    max_retries: usize,
    initial_delay_ms: u64,
    backoff_factor: f64,
    max_delay_ms: u64,
    strategy: BackoffStrategy,
    jitter_ratio: f64,
    abort_signal: AbortSignal?,
    sleep_enabled: bool,
}

export fn calculateBackoffDelay(opts: RetryOptions, attempt: usize, retry_after_ms: u64?): u64;
export fn delayMs(ms: u64, signal: AbortSignal?): !void;
export class RetryAttemptRecord {
    attempt: usize,
    delay_ms: u64,
    error_message: string,
    status_code: u16?,
    was_retryable: bool,
}

export class RetryOutcome {
    succeeded: bool,
    attempts: usize,
    total_delay_ms: u64,
    final_error: AIError?,
    history: std.ArrayListUnmanaged(RetryAttemptRecord),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn executeWithRetry(allocator: std.mem.Allocator, opts: RetryOptions, ctx: usize, attempt_fn: RetryAttemptFn): !RetryOutcome;
export fn shouldRetryHttpStatus(status_code: u16): bool;
export enum CircuitState {
    Closed,
    Open,
    HalfOpen
}

export class CircuitBreakerConfig {
    failure_threshold: usize,
    success_threshold: usize,
    reset_timeout_ms: i64,
}

export class CircuitBreaker {
    config: CircuitBreakerConfig,
    state: CircuitState,
    failure_count: usize,
    success_count: usize,
    last_failure_ms: i64,
    fn init(cfg: CircuitBreakerConfig): CircuitBreaker;
    fn allowRequest(_: auto, now_ms: i64): bool;
    fn recordSuccess(_: auto);
    fn recordFailure(_: auto, now_ms: i64);
    fn reset(_: auto);
}

export enum JSONKind {
    Null,
    Bool,
    Int,
    Float,
    String,
    Array,
    Object
}

export class JSONEntry {
    key: string,
    value: JSONValue,
}

export class JSONValue {
    kind: JSONKind,
    bool_val: bool,
    int_val: i64,
    float_val: f64,
    str_val: string,
    arr_val: &[]JSONValue,
    obj_val: &[]JSONEntry,
    fn nil(): JSONValue;
    fn fromBool(b: bool): JSONValue;
    fn fromInt(n: i64): JSONValue;
    fn fromFloat(n: f64): JSONValue;
    fn fromString(s: string): JSONValue;
    fn fromArray(items: &[]JSONValue): JSONValue;
    fn fromObject(entries: &[]JSONEntry): JSONValue;
    fn isNull(): bool;
    fn isBool(): bool;
    fn isInt(): bool;
    fn isFloat(): bool;
    fn isNumber(): bool;
    fn isString(): bool;
    fn isArray(): bool;
    fn isObject(): bool;
    fn asBool(): bool?;
    fn asInt(): i64?;
    fn asFloat(): f64?;
    fn asString(): string?;
    fn asArray(): (&[]JSONValue)?;
    fn asObject(): (&[]JSONEntry)?;
    fn getField(key: string): JSONValue?;
    fn hasField(key: string): bool;
    fn getStringField(key: string): string?;
    fn getIntField(key: string): i64?;
    fn getFloatField(key: string): f64?;
    fn getBoolField(key: string): bool?;
    fn getIndex(idx: usize): JSONValue?;
    fn len(): usize;
    fn eql(other: JSONValue): bool;
    fn stringify(allocator: std.mem.Allocator): !string;
    fn stringifyPretty(allocator: std.mem.Allocator, indent: usize): !string;
}

export fn jsonKindName(kind: JSONKind): string;
export fn jsonEqual(a: JSONValue, b: JSONValue): bool;
export fn cloneJson(allocator: std.mem.Allocator, val: JSONValue): !JSONValue;
export fn mergeJsonObjects(allocator: std.mem.Allocator, base: JSONValue, patch: JSONValue): !JSONValue;
export fn jsonGetPath(root: JSONValue, path: string): JSONValue?;
export fn stringifyJson(allocator: std.mem.Allocator, val: JSONValue): !string;
export fn stringifyJsonPretty(allocator: std.mem.Allocator, val: JSONValue, indent: usize): !string;
export fn parseJson(allocator: std.mem.Allocator, input: string): !JSONValue;
export enum FinishReason {
    Stop,
    Length,
    ContentFilter,
    ToolCalls,
    Error,
    Other,
    Unknown
}

export fn finishReasonName(r: FinishReason): string;
export fn parseFinishReason(s: string): FinishReason;
export class InputTokenDetails {
    no_cache_tokens: u64,
    cache_read_tokens: u64,
    cache_write_tokens: u64,
}

export class OutputTokenDetails {
    text_tokens: u64,
    reasoning_tokens: u64,
}

export class LanguageModelUsage {
    input_tokens: u64,
    output_tokens: u64,
    total_tokens: u64,
    reasoning_tokens: u64,
    cached_input_tokens: u64,
    input_details: InputTokenDetails,
    output_details: OutputTokenDetails,
    fn zero(): LanguageModelUsage;
    fn create(input: u64, output: u64): LanguageModelUsage;
    fn add(other: LanguageModelUsage): LanguageModelUsage;
    fn isEmpty(): bool;
}

export fn addLanguageModelUsage(a: LanguageModelUsage, b: LanguageModelUsage): LanguageModelUsage;
export class EmbeddingModelUsage {
    tokens: u64,
}

export enum CallWarningKind {
    UnsupportedSetting,
    UnsupportedTool,
    CompatibilityMode,
    Other
}

export class CallWarning {
    kind: CallWarningKind,
    setting: string,
    tool_name: string,
    feature: string,
    details: string,
    message: string,
    fn unsupportedSetting(setting: string, details: string): CallWarning;
    fn unsupportedTool(tool_name: string, details: string): CallWarning;
    fn other(message: string): CallWarning;
}

export class ProviderMetadataEntry {
    provider: string,
    data: JSONValue,
}

export class ProviderMetadata {
    entries: &[]ProviderMetadataEntry,
    fn empty(): ProviderMetadata;
    fn get(provider: string): JSONValue?;
    fn has(provider: string): bool;
}

export class ResponseMetadata {
    id: string,
    timestamp_ms: i64,
    model_id: string,
    headers: &[]HeaderPair,
}

export class RequestMetadata {
    body: string,
}

export enum SourceKind {
    Url,
    Document
}

export class Source {
    kind: SourceKind,
    id: string,
    url: string,
    title: string,
    media_type: string,
    filename: string,
    provider_metadata: ProviderMetadata,
}

export class GeneratedFile {
    base64_data: string,
    bytes: &[]u8,
    media_type: string,
    fn fromBytes(allocator: std.mem.Allocator, raw: &[]u8, media_type: string): !GeneratedFile;
    fn fromBase64(allocator: std.mem.Allocator, b64: string, media_type: string): !GeneratedFile;
    fn byteLen(): usize;
}

export class CallSettings {
    max_output_tokens: u64?,
    temperature: f64?,
    top_p: f64?,
    top_k: u64?,
    presence_penalty: f64?,
    frequency_penalty: f64?,
    stop_sequences: &[]string,
    seed: i64?,
    max_retries: usize,
    headers: &[]HeaderPair,
    timeout_ms: u64?,
}

export class ModelToolSpec {
    name: string,
    description: string,
    input_schema_json: string,
    strict: bool,
}

export enum ModelToolChoiceKind {
    Auto,
    None,
    Required,
    Tool
}

export class ModelToolChoice {
    kind: ModelToolChoiceKind,
    tool_name: string,
}

export enum ResponseFormatKind {
    Text,
    Json
}

export class ModelResponseFormat {
    kind: ResponseFormatKind,
    schema_json: string,
    name: string,
    description: string,
}

export class ModelPromptMessage {
    role: string,
    content: string,
    tool_call_id: string,
    tool_name: string,
    tool_input_json: string,
    tool_output_json: string,
    is_error: bool,
}

export class LanguageModelV2CallOptions {
    system: string,
    prompt_messages: &[]ModelPromptMessage,
    max_output_tokens: u64?,
    temperature: f64?,
    top_p: f64?,
    top_k: u64?,
    presence_penalty: f64?,
    frequency_penalty: f64?,
    stop_sequences: &[]string,
    seed: i64?,
    tools: &[]ModelToolSpec,
    tool_choice: ModelToolChoice,
    response_format: ModelResponseFormat,
    headers: &[]HeaderPair,
    provider_options: ProviderMetadata,
}

export enum ModelContentKind {
    Text,
    Reasoning,
    File,
    Source,
    ToolCall,
    ToolResult
}

export class ModelContentPart {
    kind: ModelContentKind,
    text: string,
    tool_call_id: string,
    tool_name: string,
    input_json: string,
    output_json: string,
    is_error: bool,
    provider_executed: bool,
    media_type: string,
    data: &[]u8,
    source: Source?,
}

export class LanguageModelV2GenerateResult {
    content: &[]ModelContentPart,
    finish_reason: FinishReason,
    usage: LanguageModelUsage,
    warnings: &[]CallWarning,
    request: RequestMetadata,
    response: ResponseMetadata,
    provider_metadata: ProviderMetadata,
    err_info: AIError?,
}

export enum ModelStreamPartKind {
    StreamStart,
    ResponseMetadata,
    TextStart,
    TextDelta,
    TextEnd,
    ReasoningStart,
    ReasoningDelta,
    ReasoningEnd,
    ToolInputStart,
    ToolInputDelta,
    ToolInputEnd,
    ToolCall,
    ToolResult,
    File,
    Source,
    Finish,
    Raw,
    Error
}

export class LanguageModelV2StreamPart {
    kind: ModelStreamPartKind,
    id: string,
    delta: string,
    tool_call_id: string,
    tool_name: string,
    input_json: string,
    output_json: string,
    is_error: bool,
    finish_reason: FinishReason,
    usage: LanguageModelUsage,
    warnings: &[]CallWarning,
    response_metadata: ResponseMetadata?,
    provider_metadata: ProviderMetadata,
    error_message: string,
    media_type: string,
    data: &[]u8,
    source: Source?,
}

export class LanguageModelV2StreamResult {
    parts: &[]LanguageModelV2StreamPart,
    request: RequestMetadata,
    response: ResponseMetadata,
    err_info: AIError?,
}

export class LanguageModelV2 {
    specification_version: string,
    provider: string,
    model_id: string,
    ctx_id: usize,
    do_generate: DoGenerateFn?,
    do_stream: DoStreamFn?,
    fn generate(allocator: std.mem.Allocator, opts: LanguageModelV2CallOptions): !LanguageModelV2GenerateResult;
    fn stream(allocator: std.mem.Allocator, opts: LanguageModelV2CallOptions): !LanguageModelV2StreamResult;
}

export class EmbeddingModelV2CallOptions {
    values: &[]string,
    headers: &[]HeaderPair,
    provider_options: ProviderMetadata,
}

export class EmbeddingModelV2Result {
    embeddings: &[]&[]f64,
    usage: EmbeddingModelUsage,
    warnings: &[]CallWarning,
    provider_metadata: ProviderMetadata,
    response: ResponseMetadata,
    err_info: AIError?,
}

export class EmbeddingModelV2 {
    specification_version: string,
    provider: string,
    model_id: string,
    max_embeddings_per_call: usize?,
    supports_parallel_calls: bool,
    ctx_id: usize,
    do_embed: DoEmbedFn?,
    fn embedBatch(allocator: std.mem.Allocator, opts: EmbeddingModelV2CallOptions): !EmbeddingModelV2Result;
}

export class ImageModelV2CallOptions {
    prompt: string,
    n: usize,
    size: string,
    aspect_ratio: string,
    seed: i64?,
    headers: &[]HeaderPair,
    provider_options: ProviderMetadata,
}

export class ImageModelV2Result {
    images_bytes: &[]&[]u8,
    images_base64: &[]string,
    media_type: string,
    warnings: &[]CallWarning,
    response: ResponseMetadata,
    provider_metadata: ProviderMetadata,
    err_info: AIError?,
}

export class ImageModelV2 {
    specification_version: string,
    provider: string,
    model_id: string,
    max_images_per_call: usize,
    ctx_id: usize,
    do_generate: DoGenerateImageFn?,
}

export class SpeechModelV2CallOptions {
    text: string,
    voice: string,
    output_format: string,
    instructions: string,
    speed: f64?,
    language: string,
    headers: &[]HeaderPair,
    provider_options: ProviderMetadata,
}

export class SpeechModelV2Result {
    audio_bytes: &[]u8,
    audio_base64: string,
    media_type: string,
    warnings: &[]CallWarning,
    response: ResponseMetadata,
    provider_metadata: ProviderMetadata,
    err_info: AIError?,
}

export class SpeechModelV2 {
    specification_version: string,
    provider: string,
    model_id: string,
    ctx_id: usize,
    do_generate: DoGenerateSpeechFn?,
}

export class TranscriptionModelV2CallOptions {
    audio_bytes: &[]u8,
    media_type: string,
    language: string,
    prompt: string,
    headers: &[]HeaderPair,
    provider_options: ProviderMetadata,
}

export class ModelTranscriptSegment {
    text: string,
    start_second: f64,
    end_second: f64,
}

export class TranscriptionModelV2Result {
    text: string,
    segments: &[]ModelTranscriptSegment,
    language: string,
    duration_in_seconds: f64?,
    warnings: &[]CallWarning,
    response: ResponseMetadata,
    provider_metadata: ProviderMetadata,
    err_info: AIError?,
}

export class TranscriptionModelV2 {
    specification_version: string,
    provider: string,
    model_id: string,
    ctx_id: usize,
    do_generate: DoTranscribeFn?,
}

export class VideoModelV2CallOptions {
    prompt: string,
    n: usize,
    aspect_ratio: string,
    resolution: string,
    duration_seconds: f64,
    fps: u32,
    seed: i64?,
    headers: &[]HeaderPair,
    provider_options: ProviderMetadata,
}

export class VideoModelV2Result {
    videos_bytes: &[]&[]u8,
    media_type: string,
    duration_seconds: f64,
    fps: u32,
    warnings: &[]CallWarning,
    response: ResponseMetadata,
    provider_metadata: ProviderMetadata,
    err_info: AIError?,
}

export class VideoModelV2 {
    specification_version: string,
    provider: string,
    model_id: string,
    ctx_id: usize,
    do_generate: DoGenerateVideoFn?,
}

export class RerankingModelV2CallOptions {
    query: string,
    documents: &[]string,
    top_n: usize?,
    headers: &[]HeaderPair,
    provider_options: ProviderMetadata,
}

export class ModelRankedItem {
    index: usize,
    relevance_score: f64,
}

export class RerankingModelV2Result {
    ranking: &[]ModelRankedItem,
    warnings: &[]CallWarning,
    response: ResponseMetadata,
    provider_metadata: ProviderMetadata,
    err_info: AIError?,
}

export class RerankingModelV2 {
    specification_version: string,
    provider: string,
    model_id: string,
    ctx_id: usize,
    do_rerank: DoRerankFn?,
}

export enum JsonSchemaType {
    Any,
    Null,
    Boolean,
    Integer,
    Number,
    String,
    Array,
    Object
}

export fn schemaTypeName(t: JsonSchemaType): string;
export class SchemaProperty {
    name: string,
    schema: &JsonSchema,
}

export class JsonSchema {
    schema_type: JsonSchemaType,
    title: string,
    description: string,
    nullable: bool,
    properties: &[]SchemaProperty,
    required: &[]string,
    additional_properties: bool,
    items: (&JsonSchema)?,
    min_items: usize?,
    max_items: usize?,
    min_length: usize?,
    max_length: usize?,
    minimum: f64?,
    maximum: f64?,
    exclusive_minimum: f64?,
    exclusive_maximum: f64?,
    format: string,
    enum_values: &[]string,
    const_value: JSONValue?,
    default_value: JSONValue?,
    any_of: &[]&JsonSchema,
    one_of: &[]&JsonSchema,
    all_of: &[]&JsonSchema,
    fn toJsonValue(allocator: std.mem.Allocator): !JSONValue;
    fn toJsonString(allocator: std.mem.Allocator): !string;
    fn validate(allocator: std.mem.Allocator, value: JSONValue): !ValidationResult;
}

export fn stringSchema(description: string): JsonSchema;
export fn numberSchema(description: string): JsonSchema;
export fn integerSchema(description: string): JsonSchema;
export fn booleanSchema(description: string): JsonSchema;
export fn nullSchema(): JsonSchema;
export fn anySchema(): JsonSchema;
export fn enumSchema(values: &[]string, description: string): JsonSchema;
export fn arraySchema(item_schema: &JsonSchema, description: string): JsonSchema;
export fn objectSchema(properties: &[]SchemaProperty, required: &[]string, description: string): JsonSchema;
export fn nullableSchema(inner: JsonSchema): JsonSchema;
export class Schema {
    json_schema: JsonSchema,
    raw_schema_json: string,
    has_custom_validator: bool,
    fn fromJsonSchema(s: JsonSchema): Schema;
    fn fromRawJson(raw_json: string): Schema;
    fn toJsonString(allocator: std.mem.Allocator): !string;
    fn validate(allocator: std.mem.Allocator, value: JSONValue): !ValidationResult;
}

export fn jsonSchema(s: JsonSchema): Schema;
export fn asSchema(s: Schema): Schema;
export fn schemaToJsonValue(allocator: std.mem.Allocator, s: JsonSchema): !JSONValue;
export class ValidationIssue {
    path: string,
    message: string,
    expected: string,
    received: string,
}

export class ValidationResult {
    valid: bool,
    issues: &[]ValidationIssue,
    fn formatIssues(allocator: std.mem.Allocator): !string;
}

export fn validateAgainstSchema(allocator: std.mem.Allocator, schema: JsonSchema, value: JSONValue): !ValidationResult;
export class SafeParseResult {
    success: bool,
    value: JSONValue,
    raw_value: JSONValue,
    err_info: AIError?,
}

export fn safeParseJSON(allocator: std.mem.Allocator, text: string, schema_opt: Schema?): !SafeParseResult;
export enum PartialJsonState {
    UndefinedInput,
    SuccessfulParse,
    RepairedParse,
    FailedParse
}

export class PartialJsonResult {
    value: JSONValue?,
    state: PartialJsonState,
    repaired_text: string,
}

export fn fixJson(allocator: std.mem.Allocator, input: string): !string;
export fn parsePartialJson(allocator: std.mem.Allocator, text_opt: string?): !PartialJsonResult;
export class RepairTextResult {
    repaired: string?,
}

export fn defaultRepairJsonText(allocator: std.mem.Allocator, text: string, err_val: AIError): !RepairTextResult;
export enum MessageRole {
    System,
    User,
    Assistant,
    Tool
}

export fn messageRoleName(role: MessageRole): string;
export fn parseMessageRole(s: string): MessageRole?;
export enum ContentPartKind {
    Text,
    Image,
    File,
    Reasoning,
    RedactedReasoning,
    ToolCall,
    ToolResult,
    ToolApprovalRequest,
    ToolApprovalResponse
}

export class ContentPart {
    kind: ContentPartKind,
    text: string,
    data_bytes: &[]u8,
    data_url: string,
    media_type: string,
    filename: string,
    signature: string,
    tool_call_id: string,
    tool_name: string,
    tool_input: JSONValue,
    tool_input_json: string,
    tool_output: JSONValue,
    tool_output_json: string,
    is_error: bool,
    approval_id: string,
    approved: bool,
    approval_reason: string,
    provider_options: ProviderMetadata,
    fn textPart(t: string): ContentPart;
    fn reasoningPart(t: string, sig: string): ContentPart;
    fn redactedReasoningPart(data: string): ContentPart;
    fn imageUrlPart(url: string, media_type: string): ContentPart;
    fn imageBytesPart(bytes: &[]u8, media_type: string): ContentPart;
    fn filePart(bytes: &[]u8, media_type: string, filename: string): ContentPart;
    fn toolCallPart(id: string, name: string, input: JSONValue, input_json: string): ContentPart;
    fn toolResultPart(id: string, name: string, output: JSONValue, output_json: string, is_err: bool): ContentPart;
}

export class CoreMessage {
    role: MessageRole,
    content_text: string,
    parts: &[]ContentPart,
    provider_options: ProviderMetadata,
    fn hasParts(): bool;
    fn isEmpty(): bool;
    fn extractText(allocator: std.mem.Allocator): !string;
    fn extractReasoning(allocator: std.mem.Allocator): !string;
    fn estimateTokenCount(): u64;
}

export fn systemMessage(text: string): CoreMessage;
export fn userMessage(text: string): CoreMessage;
export fn userPartsMessage(parts: &[]ContentPart): CoreMessage;
export fn assistantMessage(text: string): CoreMessage;
export fn assistantPartsMessage(parts: &[]ContentPart): CoreMessage;
export fn toolResultMessage(parts: &[]ContentPart): CoreMessage;
export class PromptInput {
    system: string?,
    prompt: string?,
    messages: &[]CoreMessage,
}

export enum PromptMode {
    Prompt,
    Messages
}

export class StandardizedPrompt {
    mode: PromptMode,
    system: string,
    messages: &[]CoreMessage,
}

export class PromptValidationResult {
    valid: bool,
    err_info: AIError?,
}

export fn validatePrompt(allocator: std.mem.Allocator, input: PromptInput): !PromptValidationResult;
export fn standardizePrompt(allocator: std.mem.Allocator, input: PromptInput): !StandardizedPrompt;
export fn convertToModelMessages(allocator: std.mem.Allocator, messages: &[]CoreMessage): ![]ModelPromptMessage;
export enum PruneStrategy {
    None,
    All,
    BeforeLastMessage
}

export class PruneMessagesOptions {
    reasoning: PruneStrategy,
    tool_calls: PruneStrategy,
    empty_messages: bool,
}

export fn pruneMessages(allocator: std.mem.Allocator, messages: &[]CoreMessage, opts: PruneMessagesOptions): ![]CoreMessage;
export fn appendResponseMessages(allocator: std.mem.Allocator, history: &[]CoreMessage, response_messages: &[]CoreMessage): ![]CoreMessage;
export fn extractAllTextFromMessages(allocator: std.mem.Allocator, messages: &[]CoreMessage): !string;
export fn estimatePromptTokens(system: string, messages: &[]CoreMessage): u64;
export fn cloneCoreMessage(allocator: std.mem.Allocator, msg: CoreMessage): !CoreMessage;
export enum ToolChoiceKind {
    Auto,
    None,
    Required,
    Tool
}

export class ToolChoice {
    kind: ToolChoiceKind,
    tool_name: string,
    fn auto(): ToolChoice;
    fn none(): ToolChoice;
    fn required(): ToolChoice;
    fn specific(name: string): ToolChoice;
    fn toModelToolChoice(): ModelToolChoice;
}

export class ToolExecutionOptions {
    tool_call_id: string,
    messages: &[]CoreMessage,
    abort_signal: AbortSignal?,
    ctx_id: usize,
}

export class ToolExecOutput {
    value: JSONValue,
    is_error: bool,
    error_message: string,
}

export class ToolInputExample {
    input_json: string,
    description: string,
}

export class ToolDefinition {
    name: string,
    description: string,
    input_schema: Schema?,
    output_schema: Schema?,
    execute: ToolExecuteFn?,
    needs_approval: bool,
    needs_approval_fn: ToolNeedsApprovalFn?,
    strict: bool,
    is_dynamic: bool,
    provider_defined: bool,
    input_examples: &[]ToolInputExample,
    ctx_id: usize,
    fn requiresApproval(input: JSONValue, opts: ToolExecutionOptions): bool;
    fn toModelToolSpec(allocator: std.mem.Allocator): !ModelToolSpec;
}

export fn defineTool(def: ToolDefinition): ToolDefinition;
export fn dynamicTool(name: string, description: string, input_schema: Schema?, execute_fn: ToolExecuteFn?): ToolDefinition;
export class ToolSet {
    tools: std.ArrayListUnmanaged(ToolDefinition),
    fn init(): ToolSet;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn add(_: auto, allocator: std.mem.Allocator, def: ToolDefinition): !void;
    fn remove(_: auto, name: string): bool;
    fn get(name: string): ToolDefinition?;
    fn has(name: string): bool;
    fn len(): usize;
    fn names(allocator: std.mem.Allocator): ![]string;
    fn toModelToolSpecs(allocator: std.mem.Allocator, active_tools: (&[]string)?): ![]ModelToolSpec;
}

export class ToolCall {
    tool_call_id: string,
    tool_name: string,
    input: JSONValue,
    raw_input: string,
    provider_executed: bool,
    dynamic: bool,
    invalid: bool,
    error_message: string,
}

export class ToolResult {
    tool_call_id: string,
    tool_name: string,
    input: JSONValue,
    output: JSONValue,
    output_json: string,
    is_error: bool,
    error_message: string,
    provider_executed: bool,
    dynamic: bool,
    preliminary: bool,
}

export enum ToolApprovalStatus {
    Pending,
    Approved,
    Denied
}

export class ToolApprovalRequest {
    approval_id: string,
    tool_call: ToolCall,
}

export class ToolApprovalResponse {
    approval_id: string,
    approved: bool,
    reason: string,
}

export class RepairToolCallContext {
    tool_call_id: string,
    tool_name: string,
    raw_input: string,
    err_info: AIError,
}

export class RepairedToolCall {
    repaired: bool,
    tool_name: string,
    raw_input: string,
}

export fn parseToolCall(allocator: std.mem.Allocator, tool_call_id: string, tool_name: string, raw_input: string, tools: &ToolSet, repair_fn: RepairToolCallFn?): !ToolCall;
export class ExecuteToolCallResult {
    tool_result: ToolResult?,
    approval_request: ToolApprovalRequest?,
}

export fn executeToolCall(allocator: std.mem.Allocator, call: ToolCall, tools: &ToolSet, messages: &[]CoreMessage, abort_signal: AbortSignal?, approvals: &[]ToolApprovalResponse): !ExecuteToolCallResult;
export class ToolSearchResult {
    tool_name: string,
    description: string,
    score: f64,
}

export fn toolSearch(allocator: std.mem.Allocator, tools: &ToolSet, query: string, max_results: usize): ![]ToolSearchResult;
export enum SpanStatusCode {
    Unset,
    Ok,
    Error
}

export enum SpanKind {
    Internal,
    Client,
    Server,
    Producer,
    Consumer
}

export fn spanStatusName(code: SpanStatusCode): string;
export fn spanKindName(kind: SpanKind): string;
export class TelemetryMetadataEntry {
    key: string,
    value: JSONValue,
}

export class TelemetrySettings {
    is_enabled: bool,
    record_inputs: bool,
    record_outputs: bool,
    function_id: string,
    metadata: &[]TelemetryMetadataEntry,
}

export class SpanAttribute {
    key: string,
    value: JSONValue,
}

export class SpanEvent {
    name: string,
    timestamp_ms: i64,
    attributes: &[]SpanAttribute,
}

export class SpanContext {
    trace_id: string,
    span_id: string,
    parent_span_id: string,
    trace_flags: u8,
}

export class Span {
    name: string,
    kind: SpanKind,
    context: SpanContext,
    start_time_ms: i64,
    end_time_ms: i64,
    ended: bool,
    status_code: SpanStatusCode,
    status_message: string,
    attributes: std.ArrayListUnmanaged(SpanAttribute),
    events: std.ArrayListUnmanaged(SpanEvent),
    fn start(allocator: std.mem.Allocator, name: string, kind: SpanKind, trace_id: string, parent_span_id: string): !Span;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn setAttribute(_: auto, allocator: std.mem.Allocator, key: string, value: JSONValue): !void;
    fn setStringAttribute(_: auto, allocator: std.mem.Allocator, key: string, value: string): !void;
    fn setIntAttribute(_: auto, allocator: std.mem.Allocator, key: string, value: i64): !void;
    fn setBoolAttribute(_: auto, allocator: std.mem.Allocator, key: string, value: bool): !void;
    fn getAttribute(key: string): JSONValue?;
    fn addEvent(_: auto, allocator: std.mem.Allocator, name: string, attrs: &[]SpanAttribute): !void;
    fn recordException(_: auto, allocator: std.mem.Allocator, err_name: string, err_message: string): !void;
    fn setStatus(_: auto, code: SpanStatusCode, message: string);
    fn end(_: auto);
    fn durationMs(): i64;
    fn toOtlpJson(allocator: std.mem.Allocator): !string;
}

export class Tracer {
    service_name: string,
    enabled: bool,
    spans: std.ArrayListUnmanaged(Span),
    fn init(service_name: string, enabled: bool): Tracer;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn startSpan(_: auto, allocator: std.mem.Allocator, name: string, kind: SpanKind, parent_span_id: string): !Span;
    fn recordFinishedSpan(_: auto, allocator: std.mem.Allocator, span: &mut Span): !void;
    fn spanCount(): usize;
    fn getSpans(): &[]Span;
    fn findSpanByName(name: string): Span?;
    fn exportOtlpJson(allocator: std.mem.Allocator): !string;
    fn clear(_: auto, allocator: std.mem.Allocator);
}

export fn assembleOperationName(allocator: std.mem.Allocator, operation_id: string, settings: TelemetrySettings): !string;
export fn getBaseTelemetryAttributes(allocator: std.mem.Allocator, operation_id: string, settings: TelemetrySettings): ![]SpanAttribute;
export fn selectTelemetryAttributes(allocator: std.mem.Allocator, settings: TelemetrySettings, is_input: bool, is_output: bool, candidates: &[]SpanAttribute): ![]SpanAttribute;
export class StepSummary {
    step_number: usize,
    text: string,
    reasoning_text: string,
    finish_reason: FinishReason,
    tool_calls: &[]ToolCall,
    tool_results: &[]ToolResult,
    usage: LanguageModelUsage,
    warnings: &[]CallWarning,
}

export enum StopConditionKind {
    StepCountIs,
    HasToolCall,
    MaxTotalTokens,
    FinishReasonIs,
    Custom
}

export class StopCondition {
    kind: StopConditionKind,
    step_count: usize,
    tool_name: string,
    max_tokens: u64,
    finish_reason: FinishReason,
    custom_fn: CustomStopFn?,
    fn evaluate(steps: &[]StepSummary): bool;
}

export fn stepCountIs(count: usize): StopCondition;
export fn hasToolCall(tool_name: string): StopCondition;
export fn maxTotalTokens(max_tokens: u64): StopCondition;
export fn finishReasonIs(reason: FinishReason): StopCondition;
export fn customStopCondition(func: CustomStopFn): StopCondition;
export fn isStopConditionMet(conditions: &[]StopCondition, steps: &[]StepSummary): bool;
export fn defaultStopConditions(): [1]StopCondition;
export fn defaultAgentStopConditions(): [1]StopCondition;
export class PrepareStepContext {
    step_number: usize,
    steps: &[]StepSummary,
    messages: &[]CoreMessage,
    model: LanguageModelV2,
}

export class PrepareStepResult {
    model: LanguageModelV2?,
    tool_choice: ToolChoice?,
    active_tools: (&[]string)?,
    system: string?,
    messages: (&[]CoreMessage)?,
    temperature: f64?,
    max_output_tokens: u64?,
}

export enum OutputSpecKind {
    Text,
    Object,
    Array,
    Choice,
    Json
}

export class OutputSpec {
    kind: OutputSpecKind,
    schema: Schema?,
    element_schema: (&JsonSchema)?,
    choice_options: &[]string,
    name: string,
    description: string,
    strict: bool,
    fn text(): OutputSpec;
    fn object(schema: Schema, name: string, description: string): OutputSpec;
    fn array(element_schema: &JsonSchema, name: string, description: string): OutputSpec;
    fn choice(options: &[]string, name: string, description: string): OutputSpec;
    fn json(name: string, description: string): OutputSpec;
    fn toResponseFormat(allocator: std.mem.Allocator): !ModelResponseFormat;
}

export class OutputParseResult {
    success: bool,
    value: JSONValue,
    text_value: string,
    err_info: AIError?,
}

export fn parseCompleteOutput(allocator: std.mem.Allocator, spec: OutputSpec, raw_text: string): !OutputParseResult;
export class PartialOutputParseResult {
    has_value: bool,
    value: JSONValue,
    state: PartialJsonState,
}

export fn parsePartialOutput(allocator: std.mem.Allocator, spec: OutputSpec, partial_text: string): !PartialOutputParseResult;
export fn injectJsonInstruction(allocator: std.mem.Allocator, system_prompt: string, schema_json: string, schema_prefix: string, schema_suffix: string): !string;
export class StepResult {
    step_number: usize,
    text: string,
    reasoning_text: string,
    files: &[]GeneratedFile,
    sources: &[]Source,
    tool_calls: &[]ToolCall,
    tool_results: &[]ToolResult,
    approval_requests: &[]ToolApprovalRequest,
    finish_reason: FinishReason,
    usage: LanguageModelUsage,
    warnings: &[]CallWarning,
    request: RequestMetadata,
    response: ResponseMetadata,
    provider_metadata: ProviderMetadata,
    duration_ms: i64,
    fn toSummary(): StepSummary;
    fn tokensPerSecond(): f64;
}

export class GenerateTextOptions {
    model: LanguageModelV2,
    system: string?,
    prompt: string?,
    messages: &[]CoreMessage,
    tools: (&ToolSet)?,
    tool_choice: ToolChoice,
    active_tools: (&[]string)?,
    stop_when: &[]StopCondition,
    prepare_step: PrepareStepFn?,
    repair_tool_call: RepairToolCallFn?,
    approvals: &[]ToolApprovalResponse,
    output: OutputSpec?,
    settings: CallSettings,
    provider_options: ProviderMetadata,
    abort_signal: AbortSignal?,
    telemetry: TelemetrySettings,
    tracer: (&mut Tracer)?,
    on_step_finish: OnStepFinishFn?,
    on_finish: OnGenerateFinishFn?,
    max_steps_guard: usize,
}

export class GenerateTextResult {
    text: string,
    reasoning_text: string,
    files: &[]GeneratedFile,
    sources: &[]Source,
    tool_calls: &[]ToolCall,
    tool_results: &[]ToolResult,
    approval_requests: &[]ToolApprovalRequest,
    finish_reason: FinishReason,
    usage: LanguageModelUsage,
    total_usage: LanguageModelUsage,
    warnings: &[]CallWarning,
    steps: &[]StepResult,
    response_messages: &[]CoreMessage,
    output: JSONValue?,
    request: RequestMetadata,
    response: ResponseMetadata,
    provider_metadata: ProviderMetadata,
    total_duration_ms: i64,
    err_info: AIError?,
    fn stepCount(): usize;
    fn hasToolCalls(): bool;
    fn hasPendingApprovals(): bool;
    fn tokensPerSecond(): f64;
}

export fn calculateTokensPerSecond(output_tokens: u64, duration_ms: i64): f64;
export fn generateText(allocator: std.mem.Allocator, opts: GenerateTextOptions): !GenerateTextResult;
export enum TextStreamPartKind {
    Start,
    StartStep,
    TextStart,
    TextDelta,
    TextEnd,
    ReasoningStart,
    ReasoningDelta,
    ReasoningEnd,
    ToolInputStart,
    ToolInputDelta,
    ToolInputEnd,
    ToolCall,
    ToolResult,
    ToolApprovalRequest,
    Source,
    File,
    FinishStep,
    Finish,
    Error,
    Abort,
    Raw
}

export fn textStreamPartKindName(kind: TextStreamPartKind): string;
export class TextStreamPart {
    kind: TextStreamPartKind,
    id: string,
    text: string,
    tool_call: ToolCall?,
    tool_result: ToolResult?,
    approval_request: ToolApprovalRequest?,
    source: Source?,
    file: GeneratedFile?,
    finish_reason: FinishReason,
    usage: LanguageModelUsage,
    total_usage: LanguageModelUsage,
    warnings: &[]CallWarning,
    response: ResponseMetadata?,
    provider_metadata: ProviderMetadata,
    error_message: string,
    raw_value: string,
    fn textDelta(id: string, delta: string): TextStreamPart;
    fn reasoningDelta(id: string, delta: string): TextStreamPart;
    fn finishStep(reason: FinishReason, usage: LanguageModelUsage): TextStreamPart;
    fn finish(reason: FinishReason, total_usage: LanguageModelUsage): TextStreamPart;
    fn errPart(message: string): TextStreamPart;
}

export enum SmoothChunkingMode {
    Word,
    Line,
    Sentence,
    Char
}

export class SmoothStreamOptions {
    chunking: SmoothChunkingMode,
    delay_in_ms: u64,
}

export class SmoothStream {
    mode: SmoothChunkingMode,
    delay_in_ms: u64,
    buffer: std.ArrayListUnmanaged(u8),
    output: std.ArrayListUnmanaged(string),
    fn init(opts: SmoothStreamOptions): SmoothStream;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn push(_: auto, allocator: std.mem.Allocator, delta: string): !void;
    fn flush(_: auto, allocator: std.mem.Allocator): !void;
    fn extractReadyChunks(_: auto, allocator: std.mem.Allocator): !void;
    fn chunks(): &[]string;
    fn transformParts(allocator: std.mem.Allocator, opts: SmoothStreamOptions, parts: &[]TextStreamPart): ![]TextStreamPart;
}

export fn collectTextFromStreamParts(allocator: std.mem.Allocator, parts: &[]TextStreamPart): !string;
export fn collectReasoningFromStreamParts(allocator: std.mem.Allocator, parts: &[]TextStreamPart): !string;
export fn filterTextDeltas(allocator: std.mem.Allocator, parts: &[]TextStreamPart): ![]string;
export class TextStreamResponse {
    status: u16,
    headers: &[]HeaderPair,
    body: string,
}

export fn createTextStreamResponse(allocator: std.mem.Allocator, parts: &[]TextStreamPart, status: u16): !TextStreamResponse;
export class StreamTextOptions {
    model: LanguageModelV2,
    system: string?,
    prompt: string?,
    messages: &[]CoreMessage,
    tools: (&ToolSet)?,
    tool_choice: ToolChoice,
    active_tools: (&[]string)?,
    stop_when: &[]StopCondition,
    prepare_step: PrepareStepFn?,
    repair_tool_call: RepairToolCallFn?,
    approvals: &[]ToolApprovalResponse,
    output: OutputSpec?,
    settings: CallSettings,
    provider_options: ProviderMetadata,
    abort_signal: AbortSignal?,
    smooth_stream: SmoothStreamOptions?,
    include_raw_chunks: bool,
    telemetry: TelemetrySettings,
    tracer: (&mut Tracer)?,
    on_chunk: OnStreamChunkFn?,
    on_error: OnStreamErrorFn?,
    on_step_finish: OnStepFinishFn?,
    on_finish: OnStreamFinishFn?,
    max_steps_guard: usize,
}

export class StreamTextResult {
    full_stream: &[]TextStreamPart,
    text_stream: &[]string,
    partial_output_stream: &[]JSONValue,
    text: string,
    reasoning_text: string,
    files: &[]GeneratedFile,
    sources: &[]Source,
    tool_calls: &[]ToolCall,
    tool_results: &[]ToolResult,
    approval_requests: &[]ToolApprovalRequest,
    finish_reason: FinishReason,
    usage: LanguageModelUsage,
    total_usage: LanguageModelUsage,
    warnings: &[]CallWarning,
    steps: &[]StepResult,
    response_messages: &[]CoreMessage,
    output: JSONValue?,
    total_duration_ms: i64,
    err_info: AIError?,
    fn toTextStreamResponse(allocator: std.mem.Allocator, status: u16): !TextStreamResponse;
    fn chunkCount(): usize;
    fn partCount(): usize;
}

export fn streamText(allocator: std.mem.Allocator, opts: StreamTextOptions): !StreamTextResult;
export enum ObjectOutputStrategy {
    Object,
    Array,
    Enum,
    NoSchema
}

export enum GenerateObjectMode {
    Auto,
    Json,
    Tool
}

export class GenerateObjectOptions {
    model: LanguageModelV2,
    output: ObjectOutputStrategy,
    mode: GenerateObjectMode,
    schema: Schema?,
    element_schema: (&JsonSchema)?,
    enum_values: &[]string,
    schema_name: string,
    schema_description: string,
    system: string?,
    prompt: string?,
    messages: &[]CoreMessage,
    settings: CallSettings,
    provider_options: ProviderMetadata,
    abort_signal: AbortSignal?,
    repair_text: RepairTextFn?,
}

export class GenerateObjectResult {
    object: JSONValue,
    raw_text: string,
    finish_reason: FinishReason,
    usage: LanguageModelUsage,
    warnings: &[]CallWarning,
    request: RequestMetadata,
    response: ResponseMetadata,
    provider_metadata: ProviderMetadata,
    duration_ms: i64,
    repaired: bool,
    err_info: AIError?,
}

export fn generateObject(allocator: std.mem.Allocator, opts: GenerateObjectOptions): !GenerateObjectResult;
export class StreamObjectResult {
    partial_objects: &[]JSONValue,
    element_stream: &[]JSONValue,
    text_stream: &[]string,
    object: JSONValue,
    raw_text: string,
    finish_reason: FinishReason,
    usage: LanguageModelUsage,
    warnings: &[]CallWarning,
    duration_ms: i64,
    err_info: AIError?,
}

export fn streamObject(allocator: std.mem.Allocator, opts: GenerateObjectOptions): !StreamObjectResult;
export class EmbedOptions {
    model: EmbeddingModelV2,
    value: string,
    max_retries: usize,
    headers: &[]HeaderPair,
    provider_options: ProviderMetadata,
    abort_signal: AbortSignal?,
}

export class EmbedResult {
    value: string,
    embedding: &[]f64,
    usage: EmbeddingModelUsage,
    warnings: &[]CallWarning,
    provider_metadata: ProviderMetadata,
    response: ResponseMetadata,
    err_info: AIError?,
}

export class EmbedManyOptions {
    model: EmbeddingModelV2,
    values: &[]string,
    max_retries: usize,
    max_parallel_calls: usize,
    headers: &[]HeaderPair,
    provider_options: ProviderMetadata,
    abort_signal: AbortSignal?,
}

export class EmbedManyResult {
    values: &[]string,
    embeddings: &[]&[]f64,
    usage: EmbeddingModelUsage,
    warnings: &[]CallWarning,
    provider_metadata: ProviderMetadata,
    responses: &[]ResponseMetadata,
    err_info: AIError?,
}

export fn embed(allocator: std.mem.Allocator, opts: EmbedOptions): !EmbedResult;
export fn embedMany(allocator: std.mem.Allocator, opts: EmbedManyOptions): !EmbedManyResult;
export fn dotProduct(a: &[]f64, b: &[]f64): !f64;
export fn l2Norm(v: &[]f64): f64;
export fn l1Norm(v: &[]f64): f64;
export fn cosineSimilarity(a: &[]f64, b: &[]f64): !f64;
export fn euclideanDistance(a: &[]f64, b: &[]f64): !f64;
export fn manhattanDistance(a: &[]f64, b: &[]f64): !f64;
export fn normalizeVector(allocator: std.mem.Allocator, v: &[]f64): ![]f64;
export fn meanPooling(allocator: std.mem.Allocator, vectors: &[]&[]f64): ![]f64;
export class SimilarItem {
    index: usize,
    score: f64,
}

export fn topKSimilar(allocator: std.mem.Allocator, query: &[]f64, candidates: &[]&[]f64, top_k: usize): ![]SimilarItem;
export class ImageSize {
    width: u32,
    height: u32,
    fn format(allocator: std.mem.Allocator): !string;
    fn aspectRatioValue(): f64;
    fn pixelCount(): u64;
}

export fn parseImageSize(s: string): ImageSize?;
export class AspectRatio {
    width_ratio: u32,
    height_ratio: u32,
    fn format(allocator: std.mem.Allocator): !string;
    fn toSizeForWidth(target_width: u32): ImageSize;
}

export fn parseAspectRatio(s: string): AspectRatio?;
export class GenerateImageOptions {
    model: ImageModelV2,
    prompt: string,
    n: usize,
    max_images_per_call: usize?,
    size: string,
    aspect_ratio: string,
    seed: i64?,
    max_retries: usize,
    headers: &[]HeaderPair,
    provider_options: ProviderMetadata,
    abort_signal: AbortSignal?,
}

export class GenerateImageResult {
    image: GeneratedFile?,
    images: &[]GeneratedFile,
    warnings: &[]CallWarning,
    responses: &[]ResponseMetadata,
    provider_metadata: ProviderMetadata,
    err_info: AIError?,
}

export fn generateImage(allocator: std.mem.Allocator, opts: GenerateImageOptions): !GenerateImageResult;
export enum AudioFormat {
    Mp3,
    Wav,
    Opus,
    Aac,
    Flac,
    Pcm,
    Ogg
}

export fn audioFormatName(fmt: AudioFormat): string;
export fn audioFormatMediaType(fmt: AudioFormat): string;
export fn parseAudioFormat(s: string): AudioFormat;
export class GeneratedAudioFile {
    base64_data: string,
    bytes: &[]u8,
    media_type: string,
    format: AudioFormat,
    sample_rate: u32,
    channels: u8,
    fn byteLen(): usize;
}

export class GenerateSpeechOptions {
    model: SpeechModelV2,
    text: string,
    voice: string,
    output_format: AudioFormat,
    instructions: string,
    speed: f64?,
    language: string,
    max_retries: usize,
    headers: &[]HeaderPair,
    provider_options: ProviderMetadata,
    abort_signal: AbortSignal?,
}

export class GenerateSpeechResult {
    audio: GeneratedAudioFile?,
    warnings: &[]CallWarning,
    responses: &[]ResponseMetadata,
    provider_metadata: ProviderMetadata,
    err_info: AIError?,
}

export fn generateSpeech(allocator: std.mem.Allocator, opts: GenerateSpeechOptions): !GenerateSpeechResult;
export fn estimateSpeechDurationMs(text: string, speed: f64): u64;
export class TranscriptionSegment {
    text: string,
    start_second: f64,
    end_second: f64,
    speaker: string,
    confidence: f64,
    fn durationSeconds(): f64;
}

export class TranscribeOptions {
    model: TranscriptionModelV2,
    audio_bytes: &[]u8,
    audio_base64: string,
    media_type: string,
    language: string,
    prompt: string,
    max_retries: usize,
    headers: &[]HeaderPair,
    provider_options: ProviderMetadata,
    abort_signal: AbortSignal?,
}

export class TranscriptionResult {
    text: string,
    segments: &[]TranscriptionSegment,
    language: string,
    duration_in_seconds: f64?,
    warnings: &[]CallWarning,
    responses: &[]ResponseMetadata,
    provider_metadata: ProviderMetadata,
    err_info: AIError?,
    fn toSrt(allocator: std.mem.Allocator): !string;
    fn toVtt(allocator: std.mem.Allocator): !string;
    fn findSegmentAt(second: f64): TranscriptionSegment?;
}

export fn transcribe(allocator: std.mem.Allocator, opts: TranscribeOptions): !TranscriptionResult;
export fn formatTimestamp(allocator: std.mem.Allocator, seconds: f64, decimal_sep: u8): !string;
export fn segmentsToSrt(allocator: std.mem.Allocator, segments: &[]TranscriptionSegment): !string;
export fn segmentsToVtt(allocator: std.mem.Allocator, segments: &[]TranscriptionSegment): !string;
export fn mergeAdjacentSegments(allocator: std.mem.Allocator, segments: &[]TranscriptionSegment, max_gap_seconds: f64): ![]TranscriptionSegment;
export class VideoResolution {
    width: u32,
    height: u32,
    fn format(allocator: std.mem.Allocator): !string;
}

export fn parseVideoResolution(s: string): VideoResolution?;
export class GeneratedVideoFile {
    base64_data: string,
    bytes: &[]u8,
    media_type: string,
    duration_seconds: f64,
    fps: u32,
    width: u32,
    height: u32,
    fn estimatedFrameCount(): u64;
    fn byteLen(): usize;
}

export class GenerateVideoOptions {
    model: VideoModelV2,
    prompt: string,
    n: usize,
    aspect_ratio: string,
    resolution: string,
    duration_seconds: f64,
    fps: u32,
    seed: i64?,
    max_retries: usize,
    headers: &[]HeaderPair,
    provider_options: ProviderMetadata,
    abort_signal: AbortSignal?,
}

export class GenerateVideoResult {
    video: GeneratedVideoFile?,
    videos: &[]GeneratedVideoFile,
    warnings: &[]CallWarning,
    responses: &[]ResponseMetadata,
    provider_metadata: ProviderMetadata,
    err_info: AIError?,
}

export fn generateVideo(allocator: std.mem.Allocator, opts: GenerateVideoOptions): !GenerateVideoResult;
export class RankedDocument {
    original_index: usize,
    score: f64,
    document: string,
}

export class RerankOptions {
    model: RerankingModelV2,
    query: string,
    documents: &[]string,
    top_n: usize?,
    max_retries: usize,
    headers: &[]HeaderPair,
    provider_options: ProviderMetadata,
    abort_signal: AbortSignal?,
}

export class RerankResult {
    ranking: &[]RankedDocument,
    original_documents: &[]string,
    reranked_documents: &[]string,
    warnings: &[]CallWarning,
    response: ResponseMetadata,
    provider_metadata: ProviderMetadata,
    err_info: AIError?,
}

export fn rerank(allocator: std.mem.Allocator, opts: RerankOptions): !RerankResult;
export fn sortRankedDocumentsDesc(items: []RankedDocument);
export fn minMaxNormalizeScores(allocator: std.mem.Allocator, items: &[]RankedDocument): ![]RankedDocument;
export fn reciprocalRankFusion(allocator: std.mem.Allocator, rankings: &[]&[]usize, doc_count: usize, k_constant: f64): ![]RankedDocument;
export class LanguageEntry {
    code: string,
    name: string,
}

export fn getLanguageName(code: string): string?;
export fn isValidLanguageCode(code: string): bool;
export class GlossaryEntry {
    source_term: string,
    target_term: string,
}

export class TranslateOptions {
    model: LanguageModelV2,
    text: string,
    source_language: string,
    target_language: string,
    tone: string,
    context: string,
    glossary: &[]GlossaryEntry,
    settings: CallSettings,
    abort_signal: AbortSignal?,
}

export class TranslateResult {
    text: string,
    source_language: string,
    target_language: string,
    usage: LanguageModelUsage,
    warnings: &[]CallWarning,
    err_info: AIError?,
}

export fn translate(allocator: std.mem.Allocator, opts: TranslateOptions): !TranslateResult;
export class TranslateManyResult {
    texts: &[]string,
    target_language: string,
    usage: LanguageModelUsage,
    err_info: AIError?,
}

export fn translateMany(allocator: std.mem.Allocator, model: LanguageModelV2, texts: &[]string, source_language: string, target_language: string): !TranslateManyResult;
export class ExtractExample {
    input: string,
    output_json: string,
}

export class ExtractOptions {
    model: LanguageModelV2,
    document: string,
    schema: Schema,
    instructions: string,
    examples: &[]ExtractExample,
    settings: CallSettings,
    abort_signal: AbortSignal?,
}

export class ExtractResult {
    data: JSONValue,
    raw_text: string,
    usage: LanguageModelUsage,
    warnings: &[]CallWarning,
    err_info: AIError?,
}

export fn extract(allocator: std.mem.Allocator, opts: ExtractOptions): !ExtractResult;
export class ExtractBatchResult {
    items: &[]JSONValue,
    usage: LanguageModelUsage,
    failed_count: usize,
}

export fn extractBatch(allocator: std.mem.Allocator, model: LanguageModelV2, documents: &[]string, schema: Schema, instructions: string): !ExtractBatchResult;
export fn chunkDocument(allocator: std.mem.Allocator, text: string, max_chunk_chars: usize, overlap_chars: usize): ![]string;
export class DecisionOption {
    id: string,
    label: string,
    description: string,
}

export class DecideOptions {
    model: LanguageModelV2,
    input: string,
    options: &[]DecisionOption,
    instructions: string,
    include_rationale: bool,
    min_confidence: f64,
    default_option_id: string?,
    settings: CallSettings,
    abort_signal: AbortSignal?,
}

export class DecideResult {
    selected_id: string,
    confidence: f64,
    rationale: string,
    is_fallback: bool,
    usage: LanguageModelUsage,
    warnings: &[]CallWarning,
    err_info: AIError?,
}

export fn decide(allocator: std.mem.Allocator, opts: DecideOptions): !DecideResult;
export enum BatchStatus {
    Pending,
    Validating,
    InProgress,
    Completed,
    Failed,
    Cancelled
}

export fn batchStatusName(s: BatchStatus): string;
export class BatchRequestItem {
    custom_id: string,
    system: string?,
    prompt: string?,
    messages: &[]CoreMessage,
    settings: CallSettings,
}

export class BatchResultItem {
    custom_id: string,
    succeeded: bool,
    text: string,
    error_message: string,
    usage: LanguageModelUsage,
    latency_ms: i64,
}

export class BatchProgress {
    total: usize,
    completed: usize,
    succeeded: usize,
    failed: usize,
    fn percentComplete(): f64;
}

export class BatchOptions {
    model: LanguageModelV2,
    requests: &[]BatchRequestItem,
    stop_on_error: bool,
    abort_signal: AbortSignal?,
    on_progress: OnBatchProgressFn?,
}

export class BatchJobResult {
    batch_id: string,
    status: BatchStatus,
    results: &[]BatchResultItem,
    progress: BatchProgress,
    total_usage: LanguageModelUsage,
    total_duration_ms: i64,
}

export fn runBatch(allocator: std.mem.Allocator, opts: BatchOptions): !BatchJobResult;
export fn serializeBatchRequestsJsonl(allocator: std.mem.Allocator, requests: &[]BatchRequestItem): !string;
export fn parseBatchResultsJsonl(allocator: std.mem.Allocator, jsonl: string): ![]BatchResultItem;
export enum RealtimeSessionState {
    Disconnected,
    Connecting,
    Connected,
    Reconnecting,
    Closing,
    Closed,
    Error
}

export fn realtimeStateName(s: RealtimeSessionState): string;
export enum TurnDetectionMode {
    None,
    ServerVad,
    SemanticVad
}

export fn turnDetectionModeName(m: TurnDetectionMode): string;
export class VadConfig {
    mode: TurnDetectionMode,
    threshold: f64,
    prefix_padding_ms: u32,
    silence_duration_ms: u32,
    create_response: bool,
    interrupt_response: bool,
    eagerness: string,
}

export enum RealtimeAudioFormat {
    Pcm16,
    G711Ulaw,
    G711Alaw
}

export fn realtimeAudioFormatName(f: RealtimeAudioFormat): string;
export class RealtimeSessionConfig {
    model: string,
    voice: string,
    instructions: string,
    enable_audio: bool,
    enable_text: bool,
    input_audio_format: RealtimeAudioFormat,
    output_audio_format: RealtimeAudioFormat,
    sample_rate_hz: u32,
    turn_detection: VadConfig,
    temperature: f64,
    max_response_output_tokens: u64?,
}

export enum RealtimeEventKind {
    SessionUpdate,
    SessionCreated,
    SessionUpdated,
    InputAudioBufferAppend,
    InputAudioBufferCommit,
    InputAudioBufferClear,
    InputAudioBufferCommitted,
    InputAudioBufferSpeechStarted,
    InputAudioBufferSpeechStopped,
    ConversationItemCreate,
    ConversationItemCreated,
    ConversationItemDelete,
    ResponseCreate,
    ResponseCancel,
    ResponseCreated,
    ResponseDone,
    ResponseTextDelta,
    ResponseTextDone,
    ResponseAudioDelta,
    ResponseAudioDone,
    ResponseAudioTranscriptDelta,
    ResponseFunctionCallArgumentsDelta,
    ResponseFunctionCallArgumentsDone,
    RateLimitsUpdated,
    Error
}

export fn realtimeEventName(k: RealtimeEventKind): string;
export fn parseRealtimeEventKind(name: string): RealtimeEventKind?;
export class RealtimeEvent {
    event_id: string,
    kind: RealtimeEventKind,
    item_id: string,
    response_id: string,
    role: string,
    delta: string,
    audio_base64: string,
    tool_call_id: string,
    tool_name: string,
    arguments_json: string,
    error_message: string,
    timestamp_ms: i64,
    fn toJson(allocator: std.mem.Allocator): !string;
}

export fn parseRealtimeEventJson(allocator: std.mem.Allocator, raw: string): !RealtimeEvent;
export class RealtimeConversationItem {
    id: string,
    role: string,
    text: string,
    audio_bytes_len: usize,
    is_complete: bool,
}

export class RealtimeSession {
    session_id: string,
    state: RealtimeSessionState,
    config: RealtimeSessionConfig,
    is_user_speaking: bool,
    is_response_active: bool,
    active_response_id: string,
    input_audio_buf: std.ArrayListUnmanaged(u8),
    output_audio_buf: std.ArrayListUnmanaged(u8),
    transcript_buf: std.ArrayListUnmanaged(u8),
    conversation: std.ArrayListUnmanaged(RealtimeConversationItem),
    outbound_events: std.ArrayListUnmanaged(RealtimeEvent),
    inbound_events: std.ArrayListUnmanaged(RealtimeEvent),
    last_error: string,
    fn init(allocator: std.mem.Allocator, cfg: RealtimeSessionConfig): !RealtimeSession;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn connect(_: auto, allocator: std.mem.Allocator): !void;
    fn updateConfig(_: auto, allocator: std.mem.Allocator, cfg: RealtimeSessionConfig): !void;
    fn appendInputAudio(_: auto, allocator: std.mem.Allocator, pcm_bytes: &[]u8): !void;
    fn commitInputAudio(_: auto, allocator: std.mem.Allocator): !void;
    fn clearInputAudio(_: auto, allocator: std.mem.Allocator): !void;
    fn sendUserText(_: auto, allocator: std.mem.Allocator, text: string): !void;
    fn createResponse(_: auto, allocator: std.mem.Allocator): !void;
    fn cancelResponse(_: auto, allocator: std.mem.Allocator): !void;
    fn handleServerEvent(_: auto, allocator: std.mem.Allocator, ev: RealtimeEvent): !void;
    fn disconnect(_: auto);
    fn currentTranscript(): string;
}

export fn computePcm16RmsEnergy(pcm_le_bytes: &[]u8): f64;
export fn isPcm16SpeechFrame(pcm_le_bytes: &[]u8, threshold: f64): bool;
export class AgentSettings {
    id: string,
    name: string,
    instructions: string,
    model: LanguageModelV2,
    tools: (&mut ToolSet)?,
    tool_choice: ToolChoice,
    active_tools: (&[]string)?,
    stop_when: &[]StopCondition,
    prepare_step: PrepareStepFn?,
    repair_tool_call: RepairToolCallFn?,
    output: OutputSpec?,
    settings: CallSettings,
    provider_options: ProviderMetadata,
    telemetry: TelemetrySettings,
    tracer: (&mut Tracer)?,
    max_history_messages: usize,
    max_history_tokens: u64,
}

export class AgentCallParameters {
    prompt: string?,
    messages: &[]CoreMessage,
    approvals: &[]ToolApprovalResponse,
    abort_signal: AbortSignal?,
    smooth_stream: SmoothStreamOptions?,
    on_step_finish: OnStepFinishFn?,
    on_finish: OnGenerateFinishFn?,
    on_stream_chunk: OnStreamChunkFn?,
    on_stream_error: OnStreamErrorFn?,
    on_stream_finish: OnStreamFinishFn?,
}

export class AgentMemory {
    messages: std.ArrayListUnmanaged(CoreMessage),
    max_messages: usize,
    max_tokens: u64,
    fn init(max_messages: usize, max_tokens: u64): AgentMemory;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn append(_: auto, allocator: std.mem.Allocator, msg: CoreMessage): !void;
    fn appendSlice(_: auto, allocator: std.mem.Allocator, msgs: &[]CoreMessage): !void;
    fn enforceBudget(_: auto);
    fn prune(_: auto, allocator: std.mem.Allocator, opts: PruneMessagesOptions): !void;
    fn clear(_: auto);
    fn items(): &[]CoreMessage;
    fn len(): usize;
}

export class ToolLoopAgent {
    id: string,
    name: string,
    settings: AgentSettings,
    memory: AgentMemory,
    default_stop: [1]StopCondition,
    fn init(allocator: std.mem.Allocator, settings: AgentSettings): !ToolLoopAgent;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn generate(_: auto, allocator: std.mem.Allocator, params: AgentCallParameters): !GenerateTextResult;
    fn stream(_: auto, allocator: std.mem.Allocator, params: AgentCallParameters): !StreamTextResult;
    fn chat(_: auto, allocator: std.mem.Allocator, user_text: string): !GenerateTextResult;
    fn clearMemory(_: auto);
    fn historyCount(): usize;
}

export enum UIMessageRole {
    System,
    User,
    Assistant
}

export fn uiMessageRoleName(role: UIMessageRole): string;
export enum UIMessagePartKind {
    Text,
    Reasoning,
    ToolInvocation,
    SourceUrl,
    SourceDocument,
    File,
    StepStart,
    Data
}

export enum ToolInvocationState {
    InputStreaming,
    InputAvailable,
    ApprovalRequested,
    ApprovalResponded,
    OutputAvailable,
    OutputError,
    OutputDenied
}

export fn toolInvocationStateName(s: ToolInvocationState): string;
export class UIMessagePart {
    kind: UIMessagePartKind,
    text: string,
    state_streaming: bool,
    tool_call_id: string,
    tool_name: string,
    tool_state: ToolInvocationState,
    input: JSONValue,
    output: JSONValue,
    error_text: string,
    approval_id: string,
    approved: bool?,
    url: string,
    title: string,
    media_type: string,
    filename: string,
    data_type: string,
    data: JSONValue,
    fn textPart(t: string): UIMessagePart;
    fn reasoningPart(t: string): UIMessagePart;
    fn stepStart(): UIMessagePart;
    fn toolPart(call_id: string, name: string, input: JSONValue): UIMessagePart;
    fn sourceUrlPart(url: string, title: string): UIMessagePart;
    fn dataPart(data_type: string, data: JSONValue): UIMessagePart;
}

export class UIMessage {
    id: string,
    role: UIMessageRole,
    parts: std.ArrayListUnmanaged(UIMessagePart),
    metadata: JSONValue,
    created_at_ms: i64,
    fn create(allocator: std.mem.Allocator, role: UIMessageRole, text: string): !UIMessage;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn appendPart(_: auto, allocator: std.mem.Allocator, part: UIMessagePart): !void;
    fn getText(allocator: std.mem.Allocator): !string;
    fn hasPendingToolCalls(): bool;
}

export enum ChatStatus {
    Ready,
    Submitted,
    Streaming,
    Error
}

export fn chatStatusName(s: ChatStatus): string;
export class Chat {
    id: string,
    status: ChatStatus,
    messages: std.ArrayListUnmanaged(UIMessage),
    error_message: string,
    fn init(allocator: std.mem.Allocator, id_opt: string?): !Chat;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn sendUserMessage(_: auto, allocator: std.mem.Allocator, text: string): !void;
    fn beginAssistantStream(_: auto, allocator: std.mem.Allocator, message_id_opt: string?): !void;
    fn appendAssistantTextDelta(_: auto, allocator: std.mem.Allocator, delta: string): !void;
    fn appendAssistantReasoningDelta(_: auto, allocator: std.mem.Allocator, delta: string): !void;
    fn addToolCall(_: auto, allocator: std.mem.Allocator, tool_call_id: string, tool_name: string, input: JSONValue): !void;
    fn addToolOutput(_: auto, tool_call_id: string, output: JSONValue, is_error: bool, error_text: string): bool;
    fn addToolApprovalResponse(_: auto, approval_id: string, approved: bool): bool;
    fn finishStream(_: auto);
    fn setError(_: auto, msg: string);
    fn clearError(_: auto);
    fn stop(_: auto);
    fn messageCount(): usize;
    fn lastAssistantMessageIsCompleteWithToolCalls(): bool;
}

export fn convertUIMessagesToCoreMessages(allocator: std.mem.Allocator, ui_messages: &[]UIMessage): ![]CoreMessage;
export class CompletionState {
    input: string,
    completion: std.ArrayListUnmanaged(u8),
    is_loading: bool,
    error_message: string,
    fn init(): CompletionState;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn start(_: auto, prompt: string);
    fn applyDelta(_: auto, allocator: std.mem.Allocator, delta: string): !void;
    fn finish(_: auto);
    fn fail(_: auto, msg: string);
    fn text(): string;
}

export class ExperimentalObjectState {
    object: JSONValue?,
    raw_buffer: std.ArrayListUnmanaged(u8),
    is_loading: bool,
    error_message: string,
    fn init(): ExperimentalObjectState;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn submit(_: auto);
    fn applyJsonDelta(_: auto, allocator: std.mem.Allocator, delta: string): !void;
    fn finish(_: auto);
    fn fail(_: auto, msg: string);
}

export enum UIMessageStreamPartKind {
    Start,
    StartStep,
    TextStart,
    TextDelta,
    TextEnd,
    ReasoningStart,
    ReasoningDelta,
    ReasoningEnd,
    SourceUrl,
    SourceDocument,
    File,
    ToolInputStart,
    ToolInputDelta,
    ToolInputAvailable,
    ToolInputError,
    ToolOutputAvailable,
    ToolOutputError,
    ToolOutputDenied,
    ToolApprovalRequest,
    Data,
    Error,
    FinishStep,
    Finish,
    Abort,
    MessageMetadata
}

export fn uiStreamPartKindName(kind: UIMessageStreamPartKind): string;
export fn parseUIStreamPartKind(s: string): UIMessageStreamPartKind?;
export class UIMessageStreamPart {
    kind: UIMessageStreamPartKind,
    id: string,
    message_id: string,
    delta: string,
    tool_call_id: string,
    tool_name: string,
    input: JSONValue,
    output: JSONValue,
    error_text: string,
    url: string,
    title: string,
    media_type: string,
    data: JSONValue,
    finish_reason: string,
}

export fn encodeUIMessageStreamPartJson(allocator: std.mem.Allocator, part: UIMessageStreamPart): !string;
export fn decodeUIMessageStreamPartJson(allocator: std.mem.Allocator, raw_json: string): !UIMessageStreamPart;
export class UIMessageStream {
    parts: std.ArrayListUnmanaged(UIMessageStreamPart),
    closed: bool,
    fn init(): UIMessageStream;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn write(_: auto, allocator: std.mem.Allocator, part: UIMessageStreamPart): !void;
    fn merge(_: auto, allocator: std.mem.Allocator, other_parts: &[]UIMessageStreamPart): !void;
    fn close(_: auto);
    fn toSseString(allocator: std.mem.Allocator): !string;
}

export fn createUIMessageStream(): UIMessageStream;
export fn parseUIMessageStreamSse(allocator: std.mem.Allocator, sse_raw: string): ![]UIMessageStreamPart;
export class UIMessageStreamResponse {
    status: u16,
    headers: &[]HeaderPair,
    body: string,
}

export fn createUIMessageStreamHeaders(allocator: std.mem.Allocator): ![]HeaderPair;
export fn createUIMessageStreamResponse(allocator: std.mem.Allocator, stream: &UIMessageStream, status: u16): !UIMessageStreamResponse;
export fn textStreamPartsToUIMessageStream(allocator: std.mem.Allocator, parts: &[]TextStreamPart, message_id: string): !UIMessageStream;
export class LanguageModelMiddleware {
    specification_version: string,
    name: string,
    ctx_id: usize,
    transform_params: TransformParamsFn?,
    post_generate: PostGenerateFn?,
    post_stream: PostStreamFn?,
    simulate_streaming: bool,
    simulate_chunk_size: usize,
}

export fn wrapLanguageModel(base_model: LanguageModelV2, middlewares: &[]LanguageModelMiddleware, model_id_override: string?, provider_id_override: string?): !LanguageModelV2;
export fn defaultSettingsMiddleware(defaults: CallSettings): LanguageModelMiddleware;
export class ExtractReasoningOptions {
    tag_name: string,
    separator: string,
}

export class ExtractedReasoning {
    reasoning: string,
    text: string,
}

export fn extractReasoningTags(allocator: std.mem.Allocator, input: string, tag_name: string): !ExtractedReasoning;
export fn extractReasoningMiddleware(opts: ExtractReasoningOptions): LanguageModelMiddleware;
export fn simulateStreamingMiddleware(chunk_size: usize): LanguageModelMiddleware;
export fn extractJsonMiddleware(): LanguageModelMiddleware;
export fn addToolInputExamplesMiddleware(): LanguageModelMiddleware;
export class NamedLanguageModel {
    id: string,
    model: LanguageModelV2,
}

export class NamedEmbeddingModel {
    id: string,
    model: EmbeddingModelV2,
}

export class NamedImageModel {
    id: string,
    model: ImageModelV2,
}

export class NamedSpeechModel {
    id: string,
    model: SpeechModelV2,
}

export class NamedTranscriptionModel {
    id: string,
    model: TranscriptionModelV2,
}

export class NamedVideoModel {
    id: string,
    model: VideoModelV2,
}

export class NamedRerankingModel {
    id: string,
    model: RerankingModelV2,
}

export class CustomProviderConfig {
    id: string,
    language_models: &[]NamedLanguageModel,
    embedding_models: &[]NamedEmbeddingModel,
    image_models: &[]NamedImageModel,
    speech_models: &[]NamedSpeechModel,
    transcription_models: &[]NamedTranscriptionModel,
    video_models: &[]NamedVideoModel,
    reranking_models: &[]NamedRerankingModel,
    fallback: (&ProviderV2)?,
}

export class ProviderV2 {
    id: string,
    language_models: &[]NamedLanguageModel,
    embedding_models: &[]NamedEmbeddingModel,
    image_models: &[]NamedImageModel,
    speech_models: &[]NamedSpeechModel,
    transcription_models: &[]NamedTranscriptionModel,
    video_models: &[]NamedVideoModel,
    reranking_models: &[]NamedRerankingModel,
    fallback: (&ProviderV2)?,
    fn languageModel(model_id: string): LanguageModelV2?;
    fn embeddingModel(model_id: string): EmbeddingModelV2?;
    fn imageModel(model_id: string): ImageModelV2?;
    fn speechModel(model_id: string): SpeechModelV2?;
    fn transcriptionModel(model_id: string): TranscriptionModelV2?;
    fn videoModel(model_id: string): VideoModelV2?;
    fn rerankingModel(model_id: string): RerankingModelV2?;
}

export fn customProvider(cfg: CustomProviderConfig): ProviderV2;
export class ParsedModelId {
    provider_id: string,
    model_id: string,
}

export fn parseRegistryModelId(full_id: string, separator: u8): ParsedModelId?;
export class ProviderRegistry {
    separator: u8,
    providers: std.ArrayListUnmanaged(ProviderV2),
    fn init(separator: u8): ProviderRegistry;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn registerProvider(_: auto, allocator: std.mem.Allocator, provider: ProviderV2): !void;
    fn getProvider(provider_id: string): ProviderV2?;
    fn languageModel(full_id: string): !LanguageModelV2;
    fn embeddingModel(full_id: string): !EmbeddingModelV2;
    fn imageModel(full_id: string): !ImageModelV2;
    fn speechModel(full_id: string): !SpeechModelV2;
    fn transcriptionModel(full_id: string): !TranscriptionModelV2;
    fn videoModel(full_id: string): !VideoModelV2;
    fn rerankingModel(full_id: string): !RerankingModelV2;
    fn providerCount(): usize;
}

export fn createProviderRegistry(allocator: std.mem.Allocator, providers: &[]ProviderV2, separator: u8): !ProviderRegistry;
export class UploadFileOptions {
    filename: string,
    data: &[]u8,
    media_type: string,
    purpose: string,
}

export class UploadFileResult {
    file_id: string,
    filename: string,
    media_type: string,
    byte_size: usize,
    purpose: string,
}

export fn prepareFileUpload(allocator: std.mem.Allocator, opts: UploadFileOptions): !UploadFileResult;
export class UploadSkillOptions {
    name: string,
    description: string,
    instructions: string,
}

export class UploadSkillResult {
    skill_id: string,
    name: string,
    description: string,
    instruction_bytes: usize,
}

export fn prepareSkillUpload(allocator: std.mem.Allocator, opts: UploadSkillOptions): !UploadSkillResult;
export class MockLanguageModelConfig {
    provider: string,
    model_id: string,
    generate_responses: &[]LanguageModelV2GenerateResult,
    stream_responses: &[]LanguageModelV2StreamResult,
}

export fn createMockLanguageModel(cfg: MockLanguageModelConfig): LanguageModelV2;
export fn mockTextResponse(allocator: std.mem.Allocator, text: string, input_toks: u64, output_toks: u64): !LanguageModelV2GenerateResult;
export fn mockToolCallResponse(allocator: std.mem.Allocator, tool_call_id: string, tool_name: string, input_json: string): !LanguageModelV2GenerateResult;
export fn mockStreamTextChunks(allocator: std.mem.Allocator, chunks: &[]string): !LanguageModelV2StreamResult;
export fn getMockLanguageModelGenerateCallCount(model: LanguageModelV2): usize;
export fn getMockLanguageModelLastTemperature(model: LanguageModelV2): f64?;
export fn createMockEmbeddingModel(dimensions: usize, max_per_call: usize?): EmbeddingModelV2;
export fn createMockImageModel(max_images_per_call: usize): ImageModelV2;
export fn createMockSpeechModel(): SpeechModelV2;
export fn createMockTranscriptionModel(): TranscriptionModelV2;
export fn createMockVideoModel(): VideoModelV2;
export fn createMockRerankingModel(): RerankingModelV2;
export fn createAgentUIStreamResponse(allocator: std.mem.Allocator, agent: &mut ToolLoopAgent, params: AgentCallParameters): !UIMessageStreamResponse;
export class PipelineStageTrace {
    agent_name: string,
    output_text: string,
    usage: LanguageModelUsage,
    duration_ms: i64,
}

export class SequentialPipelineResult {
    final_text: string,
    stages: &[]PipelineStageTrace,
    total_usage: LanguageModelUsage,
    total_duration_ms: i64,
}

export fn runSequentialAgentPipeline(allocator: std.mem.Allocator, agents: []&mut ToolLoopAgent, initial_prompt: string): !SequentialPipelineResult;
export class ToolBudgetGuard {
    max_total_calls: usize,
    max_calls_per_tool: usize,
    total_calls: usize,
    per_tool_names: std.ArrayListUnmanaged(string),
    per_tool_counts: std.ArrayListUnmanaged(usize),
    fn init(max_total_calls: usize, max_calls_per_tool: usize): ToolBudgetGuard;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn canCall(tool_name: string): bool;
    fn recordCall(_: auto, allocator: std.mem.Allocator, tool_name: string): !bool;
    fn remainingTotal(): usize;
}

export class AgentCheckpoint {
    agent_id: string,
    agent_name: string,
    saved_at_ms: i64,
    messages: &[]CoreMessage,
}

export fn serializeAgentCheckpoint(allocator: std.mem.Allocator, agent: &ToolLoopAgent): !string;
export fn restoreAgentCheckpoint(allocator: std.mem.Allocator, raw_json: string): !AgentCheckpoint;
export class DspAudioFormat {
    sample_rate: u32,
    channels: u8,
    bits_per_sample: u8,
    fn bytesPerSample(): usize;
    fn samplesPerMs(): usize;
    fn frameSamples(frame_ms: u32): usize;
    fn durationMs(num_frames: usize): f64;
}

export class AudioStats {
    sample_count: usize,
    peak: f32,
    rms: f32,
    rms_db: f64,
    peak_db: f64,
    dc_offset: f64,
    zero_crossing_rate: f64,
    clipping_samples: usize,
    duration_ms: f64,
}

export fn linearToDb(linear: f64): f64;
export fn dbToLinear(db: f64): f64;
export fn clampF32(v: f32, lo: f32, hi: f32): f32;
export fn clampF64(v: f64, lo: f64, hi: f64): f64;
export fn pcm16ToFloat32(allocator: std.mem.Allocator, pcm: &[]i16): ![]f32;
export fn float32ToPcm16(allocator: std.mem.Allocator, samples: &[]f32): ![]i16;
export fn floatSampleToI16(sample: f32): i16;
export fn pcm16BytesToFloat32(allocator: std.mem.Allocator, bytes_le: &[]u8): ![]f32;
export fn float32ToPcm16Bytes(allocator: std.mem.Allocator, samples: &[]f32): ![]u8;
export fn computeAudioStats(samples: &[]f32, sample_rate: u32): AudioStats;
export enum DownmixMode {
    Average,
    LeftOnly,
    RightOnly,
    EqualPower
}

export fn stereoToMono(allocator: std.mem.Allocator, stereo: &[]f32, mode: DownmixMode): ![]f32;
export fn monoToStereo(allocator: std.mem.Allocator, mono: &[]f32): ![]f32;
export fn monoToStereoPanned(allocator: std.mem.Allocator, mono: &[]f32, pan: f32): ![]f32;
export fn linearResample(allocator: std.mem.Allocator, samples: &[]f32, src_rate: u32, dst_rate: u32): ![]f32;
export fn removeDcOffset(samples: []f32): f64;
export class DcBlocker {
    r: f64,
    prev_x: f64,
    prev_y: f64,
    fn init(pole: f64): DcBlocker;
    fn reset(_: auto);
    fn processSample(_: auto, x: f32): f32;
    fn processBuffer(_: auto, samples: []f32);
}

export fn applyPreEmphasis(samples: []f32, coeff: f32);
export fn applyDeEmphasis(samples: []f32, coeff: f32);
export enum BiquadKind {
    LowPass,
    HighPass,
    BandPass,
    Notch
}

export class BiquadFilter {
    b0: f64,
    b1: f64,
    b2: f64,
    a1: f64,
    a2: f64,
    z1: f64,
    z2: f64,
    fn design(kind: BiquadKind, sample_rate: u32, freq_hz: f64, q: f64): BiquadFilter;
    fn reset(_: auto);
    fn processSample(_: auto, x: f32): f32;
    fn processBuffer(_: auto, samples: []f32);
}

export fn normalizePeak(samples: []f32, target_peak_db: f64): f64;
export fn normalizeRms(samples: []f32, target_rms_db: f64, max_gain_db: f64): f64;
export class AgcConfig {
    target_rms_db: f64,
    max_gain_db: f64,
    min_gain_db: f64,
    noise_gate_db: f64,
    attack_ms: f64,
    release_ms: f64,
    limiter_ceiling: f32,
    sample_rate: u32,
}

export class AutomaticGainControl {
    cfg: AgcConfig,
    current_gain: f64,
    envelope: f64,
    fn init(cfg: AgcConfig): AutomaticGainControl;
    fn reset(_: auto);
    fn currentGainDb(): f64;
    fn processFrame(_: auto, frame: []f32);
}

export class SilenceTrimConfig {
    threshold_db: f64,
    frame_ms: u32,
    pad_leading_ms: u32,
    pad_trailing_ms: u32,
}

export class SilenceTrimBounds {
    start_sample: usize,
    end_sample: usize,
    trimmed_leading_samples: usize,
    trimmed_trailing_samples: usize,
    speech_detected: bool,
}

export fn findSpeechBounds(samples: &[]f32, sample_rate: u32, cfg: SilenceTrimConfig): SilenceTrimBounds;
export fn trimSilence(allocator: std.mem.Allocator, samples: &[]f32, sample_rate: u32, cfg: SilenceTrimConfig): ![]f32;
export enum VadState {
    Silence,
    SpeechPending,
    Speech,
    Hangover
}

export enum VadEventKind {
    None,
    SpeechStart,
    SpeechContinue,
    SpeechEnd
}

export class DspVadConfig {
    sample_rate: u32,
    frame_ms: u32,
    energy_threshold_db: f64,
    adaptive_noise_floor: bool,
    snr_margin_db: f64,
    noise_floor_init_db: f64,
    noise_alpha: f64,
    zcr_min: f64,
    zcr_max: f64,
    speech_start_frames: u32,
    hangover_frames: u32,
}

export class VadFrameResult {
    event: VadEventKind,
    state: VadState,
    frame_index: u64,
    timestamp_ms: u64,
    energy_db: f64,
    noise_floor_db: f64,
    zcr: f64,
    raw_speech_flag: bool,
}

export class SpeechSegment {
    start_frame: u64,
    end_frame: u64,
    start_ms: u64,
    end_ms: u64,
    peak_energy_db: f64,
}

export class HybridVad {
    cfg: DspVadConfig,
    state: VadState,
    noise_floor_db: f64,
    frame_index: u64,
    consecutive_speech: u32,
    hangover_counter: u32,
    total_speech_frames: u64,
    fn init(cfg: DspVadConfig): HybridVad;
    fn reset(_: auto);
    fn processFrame(_: auto, frame: &[]f32): VadFrameResult;
    fn updateNoiseFloor(_: auto, energy_db: f64);
    fn extractSpeechSegments(_: auto, allocator: std.mem.Allocator, samples: &[]f32): ![]SpeechSegment;
}

export fn computeFrameEnergyDb(frame: &[]f32): f64;
export fn computeFrameZcr(frame: &[]f32): f64;
export class AudioFrame {
    frame_index: u64,
    timestamp_ms: u64,
    samples: []f32,
    padded: bool,
}

export class AudioFrameChunker {
    allocator: std.mem.Allocator,
    sample_rate: u32,
    frame_ms: u32,
    frame_samples: usize,
    buffer: std.ArrayListUnmanaged(f32),
    next_frame_index: u64,
    fn init(allocator: std.mem.Allocator, sample_rate: u32, frame_ms: u32): AudioFrameChunker;
    fn deinit(_: auto);
    fn reset(_: auto);
    fn bufferedSamples(): usize;
    fn pushFloat32(_: auto, input: &[]f32): ![]AudioFrame;
    fn pushPcm16(_: auto, pcm: &[]i16): ![]AudioFrame;
    fn drainReadyFrames(_: auto): ![]AudioFrame;
    fn flushPadded(_: auto): !AudioFrame?;
}

export fn freeAudioFrames(allocator: std.mem.Allocator, frames: []AudioFrame);
export fn generateSineWaveFloat32(allocator: std.mem.Allocator, freq_hz: f64, sample_rate: u32, duration_ms: u32, amplitude: f32): ![]f32;
export fn generateSineWavePcm16(allocator: std.mem.Allocator, freq_hz: f64, sample_rate: u32, duration_ms: u32, amplitude: f32): ![]i16;
export fn generateChirpPcm16(allocator: std.mem.Allocator, start_freq_hz: f64, end_freq_hz: f64, sample_rate: u32, duration_ms: u32, amplitude: f32): ![]i16;
export fn generateDualTonePcm16(allocator: std.mem.Allocator, freq1_hz: f64, freq2_hz: f64, sample_rate: u32, duration_ms: u32, amplitude: f32): ![]i16;
export fn generateWhiteNoiseFloat32(allocator: std.mem.Allocator, num_samples: usize, amplitude: f32, seed: u64): ![]f32;
export fn goertzelMagnitudeSq(samples: &[]f32, sample_rate: u32, target_freq_hz: f64): f64;
export fn goertzelPowerDb(samples: &[]f32, sample_rate: u32, target_freq_hz: f64): f64;
export class DtmfDetection {
    digit: u8?,
    row_freq_hz: f64,
    col_freq_hz: f64,
    row_power: f64,
    col_power: f64,
    total_energy: f64,
    snr_ratio: f64,
    valid: bool,
}

export fn detectDtmfTone(samples: &[]f32, sample_rate: u32): DtmfDetection;
export fn decodeDtmfSequence(allocator: std.mem.Allocator, samples: &[]f32, sample_rate: u32, frame_ms: u32): !string;
export fn generateDtmfTonePcm16(allocator: std.mem.Allocator, digit: u8, sample_rate: u32, duration_ms: u32, amplitude: f32): ![]i16;
export class VoicePipelineConfig {
    sample_rate: u32,
    enable_dc_blocker: bool,
    enable_pre_emphasis: bool,
    pre_emphasis_coeff: f32,
    enable_highpass: bool,
    highpass_hz: f64,
    enable_agc: bool,
    agc: AgcConfig,
    vad: DspVadConfig,
}

export class VoicePipelineResult {
    frames_processed: u64,
    speech_frames: u64,
    speech_start_events: u64,
    speech_end_events: u64,
    output_rms_db: f64,
}

export class VoiceDspPipeline {
    cfg: VoicePipelineConfig,
    dc_blocker: DcBlocker,
    highpass: BiquadFilter,
    agc: AutomaticGainControl,
    vad: HybridVad,
    fn init(cfg: VoicePipelineConfig): VoiceDspPipeline;
    fn reset(_: auto);
    fn processFrameInPlace(_: auto, frame: []f32): VadFrameResult;
    fn processBufferInPlace(_: auto, samples: []f32): VoicePipelineResult;
}

export enum WindowKind {
    Rectangular,
    Hann,
    Hamming,
    Blackman
}

export fn generateWindow(allocator: std.mem.Allocator, len: usize, kind: WindowKind): ![]f32;
export fn applyWindowInPlace(samples: []f32, kind: WindowKind);
export fn softClipTanh(samples: []f32, drive: f32);
export fn crossfadeConcat(allocator: std.mem.Allocator, a: &[]f32, b: &[]f32, overlap_samples: usize): ![]f32;
export class WavHeader {
    sample_rate: u32,
    channels: u16,
    bits_per_sample: u16,
    data_offset: usize,
    data_size: u32,
}

export fn encodeWavPcm16(allocator: std.mem.Allocator, pcm: &[]i16, sample_rate: u32, channels: u16): ![]u8;
export fn parseDspWavHeader(bytes: &[]u8): !WavHeader;
export enum BatchPriority {
    Low,
    Normal,
    High,
    Urgent
}

export fn priorityRank(p: BatchPriority): u8;
export class ScheduledBatchItem {
    request: BatchRequestItem,
    priority: BatchPriority,
    enqueued_at_ms: i64,
    attempts: usize,
    max_attempts: usize,
    content_hash: u64,
}

export class BatchPriorityQueue {
    items: std.ArrayListUnmanaged(ScheduledBatchItem),
    seen_hashes: std.ArrayListUnmanaged(u64),
    deduplicate: bool,
    dedup_skipped: usize,
    fn init(deduplicate: bool): BatchPriorityQueue;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn enqueue(_: auto, allocator: std.mem.Allocator, req: BatchRequestItem, priority: BatchPriority, max_attempts: usize): !bool;
    fn dequeue(_: auto): ScheduledBatchItem?;
    fn len(): usize;
    fn isEmpty(): bool;
}

export fn hashBatchRequest(req: BatchRequestItem): u64;
export class DeadLetterEntry {
    request: BatchRequestItem,
    last_error: string,
    attempts: usize,
    failed_at_ms: i64,
}

export class DeadLetterQueue {
    entries: std.ArrayListUnmanaged(DeadLetterEntry),
    fn init(): DeadLetterQueue;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn push(_: auto, allocator: std.mem.Allocator, req: BatchRequestItem, err_msg: string, attempts: usize): !void;
    fn len(): usize;
    fn clear(_: auto);
}

export class LatencyPercentiles {
    count: usize,
    min_ms: i64,
    max_ms: i64,
    mean_ms: f64,
    p50_ms: i64,
    p90_ms: i64,
    p95_ms: i64,
    p99_ms: i64,
}

export fn computeLatencyPercentiles(allocator: std.mem.Allocator, results: &[]BatchResultItem): !LatencyPercentiles;
export fn mapAnthropicStopReason(raw: string): FinishReason;
export fn parseAnthropicUsage(usage_opt: JSONValue?): LanguageModelUsage;
export fn parseAnthropicMessageResponse(allocator: std.mem.Allocator, raw_json: string): !LanguageModelV2GenerateResult;
export fn parseAnthropicSseStream(allocator: std.mem.Allocator, sse_raw: string): !LanguageModelV2StreamResult;
export fn mapGeminiFinishReason(raw: string): FinishReason;
export fn serializeToGeminiRequest(allocator: std.mem.Allocator, opts: LanguageModelV2CallOptions): !string;
export fn parseGeminiUsage(usage_opt: JSONValue?): LanguageModelUsage;
export fn parseGeminiResponse(allocator: std.mem.Allocator, raw_json: string): !LanguageModelV2GenerateResult;
export fn parseGeminiSseStream(allocator: std.mem.Allocator, sse_raw: string): !LanguageModelV2StreamResult;
export fn parseOpenAIChatResponse(allocator: std.mem.Allocator, raw_json: string): !LanguageModelV2GenerateResult;
export fn mapOpenAIFinishReason(raw: string): FinishReason;
export fn parseOpenAIUsage(usage_opt: JSONValue?): LanguageModelUsage;
export fn parseOpenAIChatSseStream(allocator: std.mem.Allocator, sse_raw: string): !LanguageModelV2StreamResult;
export fn parseOpenAIEmbeddingResponse(allocator: std.mem.Allocator, raw_json: string): !EmbeddingModelV2Result;
export class NodeMetadataEntry {
    key: string,
    value: string,
}

export class NodeMetadata {
    entries: std.ArrayListUnmanaged(NodeMetadataEntry),
    fn init(): NodeMetadata;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn set(_: auto, allocator: std.mem.Allocator, key: string, value: string): !void;
    fn get(key: string): string?;
    fn has(key: string): bool;
    fn remove(_: auto, key: string): bool;
    fn len(): usize;
    fn clone(allocator: std.mem.Allocator): !NodeMetadata;
}

export class ConversationNode {
    id: string,
    parent_id: string?,
    message: CoreMessage,
    children_ids: std.ArrayListUnmanaged(string),
    created_at_ms: i64,
    model_id: string,
    branch_label: string,
    pinned: bool,
    token_count: u64,
    metadata: NodeMetadata,
    fn init(id: string, parent_id: string?, message: CoreMessage, model_id: string, created_at_ms: i64): ConversationNode;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn childCount(): usize;
    fn isLeaf(): bool;
    fn isRoot(): bool;
    fn hasChild(child_id: string): bool;
    fn addChild(_: auto, allocator: std.mem.Allocator, child_id: string): !void;
    fn removeChild(_: auto, child_id: string): bool;
}

export class SiblingInfo {
    node_id: string,
    sibling_index: usize,
    total_siblings: usize,
    is_active_branch: bool,
    created_at_ms: i64,
    model_id: string,
    preview: string,
}

export class NodeSearchOptions {
    query: string,
    role_filter: MessageRole?,
    model_filter: string?,
    case_sensitive: bool,
    active_path_only: bool,
    max_results: usize,
}

export class NodeSearchHit {
    node_id: string,
    parent_id: string?,
    depth: usize,
    role: MessageRole,
    model_id: string,
    snippet: string,
    on_active_path: bool,
}

export enum BranchDiffKind {
    Common,
    Diverged,
    OnlyInLeft,
    OnlyInRight
}

export fn branchDiffKindName(k: BranchDiffKind): string;
export class BranchDiffEntry {
    depth: usize,
    kind: BranchDiffKind,
    left_node_id: string?,
    right_node_id: string?,
    left_role: MessageRole?,
    right_role: MessageRole?,
    left_preview: string,
    right_preview: string,
}

export class BranchDiffResult {
    lca_node_id: string?,
    left_tip_id: string,
    right_tip_id: string,
    common_prefix_len: usize,
    left_unique_count: usize,
    right_unique_count: usize,
    entries: []BranchDiffEntry,
}

export class PruneResult {
    removed_count: usize,
    new_active_id: string?,
}

export class TreeStats {
    total_nodes: usize,
    root_count: usize,
    leaf_count: usize,
    branch_point_count: usize,
    max_depth: usize,
    active_path_len: usize,
    total_tokens: u64,
    active_path_tokens: u64,
    system_messages: usize,
    user_messages: usize,
    assistant_messages: usize,
    tool_messages: usize,
}

export class TreeValidationResult {
    valid: bool,
    orphan_count: usize,
    broken_child_refs: usize,
    cycle_detected: bool,
    invalid_active_pointer: bool,
}

export class ConversationTree {
    tree_id: string,
    title: string,
    root_ids: std.ArrayListUnmanaged(string),
    active_node_id: string?,
    nodes: std.ArrayListUnmanaged(ConversationNode),
    next_seq: u64,
    created_at_ms: i64,
    updated_at_ms: i64,
    fn init(tree_id: string, title: string): ConversationTree;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clear(_: auto, allocator: std.mem.Allocator);
    fn allocNodeId(_: auto, allocator: std.mem.Allocator): !string;
    fn findNodeIndex(node_id: string): usize?;
    fn hasNode(node_id: string): bool;
    fn getNode(node_id: string): ConversationNode?;
    fn getActiveNode(): ConversationNode?;
    fn setNodeMetadata(_: auto, allocator: std.mem.Allocator, node_id: string, key: string, value: string): !void;
    fn setNodePinned(_: auto, node_id: string, pinned: bool): !void;
    fn setBranchLabel(_: auto, node_id: string, label: string): !void;
    fn appendChild(_: auto, allocator: std.mem.Allocator, parent_id_opt: string?, message: CoreMessage, model_id: string, set_active: bool): !string;
    fn appendToActive(_: auto, allocator: std.mem.Allocator, message: CoreMessage, model_id: string): !string;
    fn forkFromNode(_: auto, allocator: std.mem.Allocator, parent_node_id: string, message: CoreMessage, model_id: string): !string;
    fn editAndBranch(_: auto, allocator: std.mem.Allocator, target_node_id: string, edited_message: CoreMessage, model_id: string): !string;
    fn regenerateNode(_: auto, allocator: std.mem.Allocator, assistant_node_id: string, new_response: CoreMessage, model_id: string): !string;
    fn switchBranch(_: auto, target_node_id: string, descend_to_latest_leaf: bool): !string;
    fn switchToSibling(_: auto, node_id: string, delta: i32): !string;
    fn getPathToNode(allocator: std.mem.Allocator, node_id: string): ![]string;
    fn getActivePath(allocator: std.mem.Allocator): ![]string;
    fn toCoreMessagesForNode(allocator: std.mem.Allocator, node_id: string): ![]CoreMessage;
    fn toCoreMessages(allocator: std.mem.Allocator): ![]CoreMessage;
    fn toCoreMessagesWithinTokenBudget(allocator: std.mem.Allocator, max_tokens: u64, keep_system: bool): ![]CoreMessage;
    fn getSiblings(allocator: std.mem.Allocator, node_id: string): ![]SiblingInfo;
    fn getLeaves(allocator: std.mem.Allocator): ![]string;
    fn collectSubtreeIds(allocator: std.mem.Allocator, root_id: string, out: &mut std.ArrayListUnmanaged(string)): !void;
    fn pruneSubtree(_: auto, allocator: std.mem.Allocator, node_id: string): !PruneResult;
    fn compactToActivePath(_: auto, allocator: std.mem.Allocator): !usize;
    fn getDepth(node_id: string): usize;
    fn searchNodes(allocator: std.mem.Allocator, opts: NodeSearchOptions): ![]NodeSearchHit;
    fn findLowestCommonAncestor(allocator: std.mem.Allocator, left_id: string, right_id: string): !string?;
    fn diffBranches(allocator: std.mem.Allocator, left_node_id: string, right_node_id: string): !BranchDiffResult;
    fn nodeCount(): usize;
    fn maxDepth(): usize;
    fn computeStats(allocator: std.mem.Allocator): !TreeStats;
    fn validateTree(): TreeValidationResult;
    fn renderNodeRecursive(allocator: std.mem.Allocator, buf: &mut std.ArrayListUnmanaged(u8), node_id: string, prefix: string, is_last: bool, active_path: &[]string, max_preview: usize): !void;
    fn renderAsciiTree(allocator: std.mem.Allocator, max_preview: usize): !string;
    fn exportJson(allocator: std.mem.Allocator): !string;
    fn exportJsonPretty(allocator: std.mem.Allocator, indent: usize): !string;
    fn importJson(allocator: std.mem.Allocator, raw_json: string): !ConversationTree;
    fn cloneTree(allocator: std.mem.Allocator): !ConversationTree;
    fn graftActivePathFrom(_: auto, allocator: std.mem.Allocator, other: &ConversationTree, attach_parent_id: string?): !string?;
    fn listBranchPoints(allocator: std.mem.Allocator): ![]BranchPointInfo;
    fn exportMarkdownTranscript(allocator: std.mem.Allocator, node_id_opt: string?): !string;
}

export class BranchPointInfo {
    node_id: string,
    depth: usize,
    role: MessageRole,
    branch_count: usize,
    preview: string,
}

export fn formatBranchDiffReport(allocator: std.mem.Allocator, diff: BranchDiffResult): !string;
export enum FilterOp {
    Eq,
    Neq,
    Gt,
    Gte,
    Lt,
    Lte,
    Contains,
    StartsWith,
    Exists
}

export class MetadataPredicate {
    field: string,
    op: FilterOp,
    value: JSONValue,
    fn matches(metadata: JSONValue): bool;
}

export enum FilterCombinator {
    AllOf,
    AnyOf
}

export class MetadataFilter {
    combinator: FilterCombinator,
    predicates: &[]MetadataPredicate,
    fn matches(metadata: JSONValue): bool;
}

export enum DistanceMetric {
    Cosine,
    DotProduct,
    Euclidean
}

export class VectorRecord {
    id: string,
    text: string,
    vector: &[]f64,
    metadata: JSONValue,
    created_at_ms: i64,
}

export class VectorSearchHit {
    id: string,
    text: string,
    score: f64,
    metadata: JSONValue,
    record_index: usize,
}

export class VectorQueryOptions {
    top_k: usize,
    min_score: f64?,
    metric: DistanceMetric,
    filter: MetadataFilter?,
}

export class InMemoryVectorStore {
    dimensions: usize,
    records: std.ArrayListUnmanaged(VectorRecord),
    fn init(dimensions: usize): InMemoryVectorStore;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn upsert(_: auto, allocator: std.mem.Allocator, rec: VectorRecord): !void;
    fn upsertBatch(_: auto, allocator: std.mem.Allocator, recs: &[]VectorRecord): !void;
    fn get(id: string): VectorRecord?;
    fn delete(_: auto, id: string): bool;
    fn count(): usize;
    fn clear(_: auto);
    fn query(allocator: std.mem.Allocator, query_vec: &[]f64, opts: VectorQueryOptions): ![]VectorSearchHit;
    fn maximalMarginalRelevance(allocator: std.mem.Allocator, query_vec: &[]f64, top_k: usize, fetch_k: usize, lambda_mult: f64): ![]VectorSearchHit;
}

export class Bm25Document {
    id: string,
    text: string,
    tokens: &[]string,
    metadata: JSONValue,
}

export class Bm25Index {
    k1: f64,
    b: f64,
    docs: std.ArrayListUnmanaged(Bm25Document),
    total_tokens: usize,
    fn init(k1: f64, b: f64): Bm25Index;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addDocument(_: auto, allocator: std.mem.Allocator, id: string, text: string, metadata: JSONValue): !void;
    fn docCount(): usize;
    fn avgDocLen(): f64;
    fn search(allocator: std.mem.Allocator, query: string, top_k: usize): ![]VectorSearchHit;
}

export fn tokenizeForBm25(allocator: std.mem.Allocator, text: string): ![]string;
export fn hybridFuseSearchHits(allocator: std.mem.Allocator, dense_hits: &[]VectorSearchHit, sparse_hits: &[]VectorSearchHit, dense_weight: f64, sparse_weight: f64, rrf_k: f64, top_k: usize): ![]VectorSearchHit;
export class TextSplitOptions {
    chunk_size: usize,
    chunk_overlap: usize,
    keep_separator: bool,
}

export class TextChunk {
    index: usize,
    text: string,
    start_offset: usize,
    end_offset: usize,
}

export fn splitTextRecursive(allocator: std.mem.Allocator, text: string, opts: TextSplitOptions): ![]TextChunk;
export class CachedEmbeddingEntry {
    hash: u64,
    model_id: string,
    vector: &[]f64,
    last_access_ms: i64,
}

export class EmbeddingCache {
    max_entries: usize,
    entries: std.ArrayListUnmanaged(CachedEmbeddingEntry),
    hits: u64,
    misses: u64,
    fn init(max_entries: usize): EmbeddingCache;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn get(_: auto, model_id: string, text: string): (&[]f64)?;
    fn put(_: auto, allocator: std.mem.Allocator, model_id: string, text: string, vector: &[]f64): !void;
    fn hitRate(): f64;
    fn len(): usize;
}

export fn exactMatchScore(prediction: string, reference: string): f64;
export fn normalizedMatchScore(allocator: std.mem.Allocator, prediction: string, reference: string): !f64;
export fn normalizeEvalText(allocator: std.mem.Allocator, text: string): !string;
export fn levenshteinDistance(allocator: std.mem.Allocator, a: string, b: string): !usize;
export fn levenshteinSimilarity(allocator: std.mem.Allocator, a: string, b: string): !f64;
export class TokenF1Score {
    precision: f64,
    recall: f64,
    f1: f64,
}

export fn tokenF1Score(allocator: std.mem.Allocator, prediction: string, reference: string): !TokenF1Score;
export fn rougeLScore(allocator: std.mem.Allocator, prediction: string, reference: string): !TokenF1Score;
export class EvalCaseResult {
    name: string,
    passed: bool,
    score: f64,
    prediction: string,
    expected: string,
}

export class EvalSummary {
    total: usize,
    passed: usize,
    failed: usize,
    pass_rate: f64,
    mean_score: f64,
}

export fn summarizeEvalResults(results: &[]EvalCaseResult): EvalSummary;
export class ModelPricing {
    model_id: string,
    provider: string,
    input_usd_per_million: f64,
    output_usd_per_million: f64,
    cached_input_usd_per_million: f64,
    context_window_tokens: u64,
}

export fn lookupModelPricing(model_id: string): ModelPricing?;
export class CostEstimate {
    input_cost_usd: f64,
    cached_input_cost_usd: f64,
    output_cost_usd: f64,
    total_cost_usd: f64,
}

export fn estimateUsageCostUsd(model_id: string, usage: LanguageModelUsage): CostEstimate?;
export class GatewayOptions {
    base_url: string,
    api_key: string,
    headers: &[]HeaderPair,
    max_budget_usd: f64?,
}

export class GatewayProviderMetadata {
    gateway_request_id: string,
    routed_provider: string,
    routed_model: string,
    cost_usd: f64,
    cached: bool,
}

export class GatewayClient {
    options: GatewayOptions,
    registry: (&ProviderRegistry)?,
    spent_usd: f64,
    request_count: u64,
    fn init(opts: GatewayOptions, registry: (&ProviderRegistry)?): GatewayClient;
    fn resolveModel(gateway_model_id: string): !LanguageModelV2;
    fn recordSpend(_: auto, cost_usd: f64): !void;
    fn remainingBudgetUsd(): f64?;
}

export fn createGateway(opts: GatewayOptions, registry: (&ProviderRegistry)?): GatewayClient;
export enum GenerateEventKind {
    Start,
    StepStart,
    ModelCallStart,
    ModelCallFinish,
    ToolCallStart,
    ToolCallFinish,
    ToolApprovalRequested,
    ToolApprovalResolved,
    StepFinish,
    Finish,
    Error
}

export fn generateEventKindName(kind: GenerateEventKind): string;
export class GenerateLifecycleEvent {
    kind: GenerateEventKind,
    timestamp_ms: i64,
    step_number: usize,
    model_id: string,
    provider_id: string,
    tool_call_id: string,
    tool_name: string,
    finish_reason: FinishReason,
    usage: LanguageModelUsage,
    duration_ms: i64,
    success: bool,
    error_message: string,
    metadata: JSONValue,
}

export class GenerateEventBus {
    listeners: std.ArrayListUnmanaged(GenerateEventListenerFn),
    history: std.ArrayListUnmanaged(GenerateLifecycleEvent),
    record_history: bool,
    fn init(record_history: bool): GenerateEventBus;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn subscribe(_: auto, allocator: std.mem.Allocator, listener: GenerateEventListenerFn): !void;
    fn emit(_: auto, allocator: std.mem.Allocator, ev: GenerateLifecycleEvent): !void;
    fn emitStart(_: auto, allocator: std.mem.Allocator, provider_id: string, model_id: string): !void;
    fn emitStepStart(_: auto, allocator: std.mem.Allocator, step_number: usize, model_id: string): !void;
    fn emitToolCallStart(_: auto, allocator: std.mem.Allocator, step_number: usize, tc: ToolCall): !void;
    fn emitToolCallFinish(_: auto, allocator: std.mem.Allocator, step_number: usize, tr: ToolResult, duration_ms: i64): !void;
    fn emitStepFinish(_: auto, allocator: std.mem.Allocator, step: StepResult): !void;
    fn emitFinish(_: auto, allocator: std.mem.Allocator, finish_reason: FinishReason, total_usage: LanguageModelUsage, total_duration_ms: i64): !void;
    fn countByKind(kind: GenerateEventKind): usize;
    fn totalToolCallDurationMs(): i64;
    fn events(): &[]GenerateLifecycleEvent;
    fn clear(_: auto);
}

export fn extractTextContent(allocator: std.mem.Allocator, content: &[]ModelContentPart): !string;
export class ReasoningOutputPart {
    text: string,
    signature: string,
    is_redacted: bool,
}

export fn extractReasoningParts(allocator: std.mem.Allocator, content: &[]ModelContentPart): ![]ReasoningOutputPart;
export fn extractReasoningText(allocator: std.mem.Allocator, content: &[]ModelContentPart, separator: string): !string;
export fn extractFilesFromContent(allocator: std.mem.Allocator, content: &[]ModelContentPart): ![]GeneratedFile;
export fn extractSourcesFromContent(allocator: std.mem.Allocator, content: &[]ModelContentPart): ![]Source;
export fn isToolExecutionAllowedForFinishReason(reason: FinishReason): bool;
export fn filterActiveTools(allocator: std.mem.Allocator, tools: &ToolSet, active_names: (&[]string)?): ![]ToolDefinition;
export class CollectedToolApprovals {
    approved_calls: &[]ToolCall,
    denied_calls: &[]ToolCall,
    pending_calls: &[]ToolCall,
    denial_reasons: &[]string,
}

export fn collectToolApprovalsFromMessages(allocator: std.mem.Allocator, messages: &[]CoreMessage): ![]ToolApprovalResponse;
export fn partitionToolCallsByApproval(allocator: std.mem.Allocator, calls: &[]ToolCall, tools: &ToolSet, responses: &[]ToolApprovalResponse): !CollectedToolApprovals;
export class GenerationMetricsSummary {
    step_count: usize,
    total_input_tokens: u64,
    total_output_tokens: u64,
    total_reasoning_tokens: u64,
    total_cached_tokens: u64,
    total_tool_calls: usize,
    total_tool_errors: usize,
    total_duration_ms: i64,
    avg_step_duration_ms: f64,
    tokens_per_second: f64,
}

export fn summarizeGenerationSteps(steps: &[]StepResult): GenerationMetricsSummary;
export fn resolveGeneratedFileData(allocator: std.mem.Allocator, raw: &[]u8, base64_in: string, media_type_hint: string): !GeneratedFile;
export fn formatStepReport(allocator: std.mem.Allocator, steps: &[]StepResult): !string;
export class CallSettingsConstraints {
    provider_name: string,
    temp_min: f64,
    temp_max: f64,
    top_p_min: f64,
    top_p_max: f64,
    top_k_min: u64,
    top_k_max: u64,
    penalty_min: f64,
    penalty_max: f64,
    max_output_tokens_limit: u64,
    max_stop_sequences: usize,
    max_retries_limit: usize,
    supports_temperature: bool,
    supports_top_p: bool,
    supports_top_k: bool,
    supports_presence_penalty: bool,
    supports_frequency_penalty: bool,
    supports_seed: bool,
    supports_stop_sequences: bool,
    forbid_temp_and_top_p_together: bool,
    fn forOpenAI(): CallSettingsConstraints;
    fn forAnthropic(): CallSettingsConstraints;
    fn forGoogle(): CallSettingsConstraints;
    fn forReasoningModel(): CallSettingsConstraints;
}

export class PreparedCallSettings {
    settings: CallSettings,
    warnings: &[]CallWarning,
    was_clamped: bool,
    dropped_stop_sequences: usize,
    is_valid: bool,
    fatal_error: string,
}

export fn prepareCallSettings(allocator: std.mem.Allocator, raw: CallSettings, constraints: CallSettingsConstraints): !PreparedCallSettings;
export class MessageNormalizationOptions {
    merge_adjacent_assistant_text: bool,
    merge_adjacent_reasoning: bool,
    strip_empty_text_parts: bool,
    deduplicate_tool_calls: bool,
    synthesize_missing_tool_results: bool,
    drop_orphan_tool_results: bool,
    synthetic_missing_result_json: string,
}

export class MessageNormalizationStats {
    input_message_count: usize,
    output_message_count: usize,
    merged_text_parts: usize,
    merged_reasoning_parts: usize,
    removed_empty_parts: usize,
    deduplicated_tool_calls: usize,
    synthesized_tool_results: usize,
    dropped_orphan_tool_results: usize,
}

export class NormalizedMessagesResult {
    messages: &[]CoreMessage,
    stats: MessageNormalizationStats,
    warnings: &[]CallWarning,
}

export fn normalizeResponseMessages(allocator: std.mem.Allocator, messages: &[]CoreMessage, opts: MessageNormalizationOptions): !NormalizedMessagesResult;
export enum CacheProviderKind {
    Anthropic,
    OpenAI,
    GoogleGemini
}

export fn cacheProviderName(p: CacheProviderKind): string;
export enum CacheTtlKind {
    Default,
    FiveMinutes,
    OneHour
}

export fn cacheTtlName(t: CacheTtlKind): string;
export enum CacheBreakpointPlacement {
    SystemPrompt,
    ToolDefinitions,
    ConversationPrefix,
    LastUserMessage
}

export class CacheBreakpoint {
    placement: CacheBreakpointPlacement,
    provider: CacheProviderKind,
    message_index: usize?,
    estimated_prefix_tokens: u64,
    ttl: CacheTtlKind,
}

export class CacheInjectionOptions {
    provider: CacheProviderKind,
    ttl: CacheTtlKind,
    min_tokens_threshold: u64,
    max_breakpoints: usize,
    cache_system_prompt: bool,
    cache_tools: bool,
    cache_conversation_prefix: bool,
    lookback_turns: usize,
}

export class CacheInjectionResult {
    messages: &[]CoreMessage,
    breakpoints: &[]CacheBreakpoint,
    total_cacheable_tokens: u64,
    warnings: &[]CallWarning,
}

export fn injectPromptCacheBreakpoints(allocator: std.mem.Allocator, messages: &[]CoreMessage, system_prompt: string, tool_tokens_estimate: u64, opts: CacheInjectionOptions): !CacheInjectionResult;
export class ModelPricingRates {
    input_per_million_usd: f64,
    output_per_million_usd: f64,
    cached_input_per_million_usd: f64,
    cache_write_per_million_usd: f64,
    reasoning_per_million_usd: f64,
    fn computeCostUsd(usage: LanguageModelUsage): f64;
}

export class StepBudgetLimits {
    max_steps: usize,
    max_total_tokens: u64?,
    max_input_tokens: u64?,
    max_output_tokens: u64?,
    max_cost_usd: f64?,
    context_window_tokens: u64,
    warn_at_ratio: f64,
}

export class StepUsageSample {
    step_number: usize,
    usage: LanguageModelUsage,
    duration_ms: i64,
    cost_usd: f64,
}

export class BudgetProjection {
    steps_completed: usize,
    steps_remaining_by_limit: usize,
    estimated_remaining_steps_by_tokens: usize?,
    estimated_remaining_steps_by_cost: usize?,
    projected_next_step_tokens: u64,
    projected_next_step_cost_usd: f64,
    total_tokens_used: u64,
    total_cost_usd: f64,
    remaining_token_budget: u64?,
    remaining_cost_usd: f64?,
    context_utilization_ratio: f64,
    should_stop: bool,
    stop_reason: string,
    warning_message: string,
}

export class StepBudgetProjector {
    rates: ModelPricingRates,
    limits: StepBudgetLimits,
    samples: std.ArrayListUnmanaged(StepUsageSample),
    cumulative_usage: LanguageModelUsage,
    cumulative_cost_usd: f64,
    last_step_input_tokens: u64,
    fn init(rates: ModelPricingRates, limits: StepBudgetLimits): StepBudgetProjector;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn recordStep(_: auto, allocator: std.mem.Allocator, step_number: usize, usage: LanguageModelUsage, duration_ms: i64): !StepUsageSample;
    fn avgTokensPerStep(): u64;
    fn avgCostPerStepUsd(): f64;
    fn projectNextStep(): BudgetProjection;
    fn canAffordNextStep(): bool;
    fn toJsonReport(allocator: std.mem.Allocator): !string;
}

export enum SanitizeStatus {
    ValidAsIs,
    EmptyDefault,
    Repaired,
    FallbackWrapped,
    Unrecoverable
}

export fn sanitizeStatusName(s: SanitizeStatus): string;
export class SanitizedToolArguments {
    raw_input: string,
    sanitized_json: string,
    parsed_value: JSONValue,
    status: SanitizeStatus,
    repairs_applied: usize,
    was_repaired: bool,
    error_message: string,
}

export fn sanitizeToolArgumentsJson(allocator: std.mem.Allocator, raw: string): !SanitizedToolArguments;
export fn findMissingRequiredToolArgs(allocator: std.mem.Allocator, args_obj: JSONValue, required_keys: &[]string): !&[]string;
export fn coerceToolArgBool(val: JSONValue): bool?;
export fn coerceToolArgInt(val: JSONValue): i64?;
export fn coerceToolArgFloat(val: JSONValue): f64?;
export class ToolArgSanitizeBatchStats {
    total: usize,
    valid_as_is: usize,
    repaired: usize,
    fallback_wrapped: usize,
    empty_default: usize,
}

export class ToolArgSanitizeBatchResult {
    items: &[]SanitizedToolArguments,
    stats: ToolArgSanitizeBatchStats,
}

export fn sanitizeToolArgumentsBatch(allocator: std.mem.Allocator, raw_inputs: &[]string): !ToolArgSanitizeBatchResult;
export enum PiiKind {
    Email,
    Phone,
    Ssn,
    CreditCard,
    Ipv4,
    ApiKey,
    Jwt
}

export fn piiKindName(kind: PiiKind): string;
export fn piiKindRedactionTag(kind: PiiKind): string;
export fn piiKindSeverity(kind: PiiKind): f64;
export enum RedactionStrategy {
    Tag,
    MaskChars,
    PartialMask,
    HashToken,
    Remove
}

export class PiiMatch {
    kind: PiiKind,
    start: usize,
    end: usize,
    raw_text: string,
    confidence: f64,
    redacted_label: string,
    luhn_valid: bool,
    detail: string,
    fn length(): usize;
    fn overlaps(other: PiiMatch): bool;
}

export class PiiDetectionConfig {
    detect_email: bool,
    detect_phone: bool,
    detect_ssn: bool,
    detect_credit_card: bool,
    detect_ipv4: bool,
    detect_api_key: bool,
    detect_jwt: bool,
    require_luhn_for_cards: bool,
    ignore_private_ipv4: bool,
    min_confidence: f64,
    redaction_strategy: RedactionStrategy,
    mask_char: u8,
    preserve_last_n: usize,
    fn strict(): PiiDetectionConfig;
    fn relaxed(): PiiDetectionConfig;
}

export class PiiCountBreakdown {
    email: usize,
    phone: usize,
    ssn: usize,
    credit_card: usize,
    ipv4: usize,
    api_key: usize,
    jwt: usize,
    fn total(): usize;
    fn increment(_: auto, kind: PiiKind);
}

export class PiiRedactionResult {
    redacted_text: string,
    matches: []PiiMatch,
    counts: PiiCountBreakdown,
    had_pii: bool,
}

export fn validateLuhn(raw_digits: string): bool;
export fn detectCardNetwork(raw_digits: string): string;
export fn detectPii(allocator: std.mem.Allocator, text: string, config: PiiDetectionConfig): ![]PiiMatch;
export fn redactPii(allocator: std.mem.Allocator, text: string, config: PiiDetectionConfig): !PiiRedactionResult;
export enum InjectionRiskLevel {
    None,
    Low,
    Medium,
    High,
    Critical
}

export fn injectionRiskName(level: InjectionRiskLevel): string;
export enum InjectionCategory {
    InstructionOverride,
    RoleReassignment,
    PromptBoundaryEscape,
    SystemPromptProbe,
    EncodingObfuscation,
    InvisibleCharacters,
    PolicyBypassAttempt,
    ToolMisuseDirective
}

export fn injectionCategoryName(cat: InjectionCategory): string;
export class InjectionFinding {
    category: InjectionCategory,
    rule_id: string,
    description: string,
    matched_pattern: string,
    offset: usize,
    weight: f64,
}

export class InjectionScanConfig {
    low_threshold: f64,
    medium_threshold: f64,
    high_threshold: f64,
    critical_threshold: f64,
    block_at_level: InjectionRiskLevel,
    check_invisible_unicode: bool,
    check_delimiter_escapes: bool,
    check_encoding_hints: bool,
    check_excessive_repetition: bool,
}

export class InjectionScanResult {
    risk_level: InjectionRiskLevel,
    score: f64,
    findings: []InjectionFinding,
    blocked: bool,
    invisible_char_count: usize,
    delimiter_escape_count: usize,
}

export fn scanPromptInjection(allocator: std.mem.Allocator, input: string, config: InjectionScanConfig): !InjectionScanResult;
export enum TopicPolicyMode {
    Allowlist,
    Denylist,
    Hybrid
}

export enum TopicAction {
    Allow,
    Flag,
    Block
}

export class TopicRule {
    topic_id: string,
    label: string,
    keywords: &[]string,
    phrases: &[]string,
    keyword_weight: f64,
    phrase_weight: f64,
    min_score: f64,
    action: TopicAction,
    is_allowed: bool,
}

export class TopicMatch {
    topic_id: string,
    label: string,
    score: f64,
    keyword_hits: usize,
    phrase_hits: usize,
    action: TopicAction,
    is_allowed: bool,
}

export class TopicClassificationResult {
    allowed: bool,
    primary_topic: string,
    matches: []TopicMatch,
    blocked_count: usize,
    flagged_count: usize,
    reason: string,
}

export fn classifyTopics(allocator: std.mem.Allocator, text: string, rules: &[]TopicRule, mode: TopicPolicyMode): !TopicClassificationResult;
export class LexiconMatch {
    term: string,
    start: usize,
    end: usize,
}

export class LexiconFilterResult {
    filtered_text: string,
    matches: []LexiconMatch,
    replacement_count: usize,
    was_modified: bool,
}

export fn filterBlockedTerms(allocator: std.mem.Allocator, text: string, blocked_terms: &[]string, replacement: string, whole_word_only: bool): !LexiconFilterResult;
export enum ClaimSupportStatus {
    Supported,
    PartiallySupported,
    Unsupported
}

export fn claimSupportName(status: ClaimSupportStatus): string;
export class SentenceGrounding {
    sentence: string,
    overlap_ratio: f64,
    matched_tokens: usize,
    total_tokens: usize,
    numeric_matched: usize,
    numeric_total: usize,
    status: ClaimSupportStatus,
    best_source_index: usize?,
}

export class GroundingConfig {
    min_token_len: usize,
    supported_threshold: f64,
    partial_threshold: f64,
    overall_pass_threshold: f64,
    verify_numeric_claims: bool,
    ignore_stopwords: bool,
}

export class GroundingReport {
    overall_score: f64,
    supported_sentences: usize,
    partial_sentences: usize,
    unsupported_sentences: usize,
    total_sentences: usize,
    numeric_claims_verified: usize,
    numeric_claims_total: usize,
    is_grounded: bool,
    sentences: []SentenceGrounding,
}

export fn checkResponseGrounding(allocator: std.mem.Allocator, response: string, sources: &[]string, config: GroundingConfig): !GroundingReport;
export enum GuardrailVerdict {
    Pass,
    Warn,
    Redact,
    Block
}

export fn guardrailVerdictName(v: GuardrailVerdict): string;
export enum GuardrailStage {
    InputPii,
    InputInjection,
    InputTopic,
    InputLexicon,
    OutputPii,
    OutputTopic,
    OutputLexicon,
    OutputGrounding,
    Custom
}

export fn guardrailStageName(s: GuardrailStage): string;
export class GuardrailAuditEntry {
    entry_id: string,
    timestamp_ms: i64,
    trace_id: string,
    stage: GuardrailStage,
    verdict: GuardrailVerdict,
    risk_score: f64,
    hit_count: usize,
    summary: string,
    duration_us: u64,
    detail_json: string,
}

export class GuardrailAuditStats {
    total_entries: usize,
    pass_count: usize,
    warn_count: usize,
    redact_count: usize,
    block_count: usize,
    avg_risk_score: f64,
    max_risk_score: f64,
    total_hits: usize,
}

export class GuardrailAuditLog {
    entries: std.ArrayListUnmanaged(GuardrailAuditEntry),
    max_entries: usize,
    seq: u64,
    fn init(max_entries: usize): GuardrailAuditLog;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn record(_: auto, allocator: std.mem.Allocator, entry_in: GuardrailAuditEntry): !void;
    fn len(): usize;
    fn clear(_: auto);
    fn countByVerdict(verdict: GuardrailVerdict): usize;
    fn filterByTrace(allocator: std.mem.Allocator, trace_id: string): ![]GuardrailAuditEntry;
    fn computeStats(): GuardrailAuditStats;
    fn appendEntryJson(allocator: std.mem.Allocator, buf: &mut std.ArrayListUnmanaged(u8), e: GuardrailAuditEntry): !void;
    fn exportJson(allocator: std.mem.Allocator): !string;
    fn exportNdjson(allocator: std.mem.Allocator): !string;
}

export fn escapeJsonPointerToken(allocator: std.mem.Allocator, token: string): !string;
export fn unescapeJsonPointerToken(allocator: std.mem.Allocator, token: string): !string;
export fn splitJsonPointer(allocator: std.mem.Allocator, pointer: string): ![]string;
export fn resolveJsonPointer(allocator: std.mem.Allocator, root: JSONValue, pointer: string): !JSONValue?;
export enum JsonPatchOpKind {
    Add,
    Remove,
    Replace,
    Move,
    Copy,
    Test
}

export fn patchOpName(op: JsonPatchOpKind): string;
export class JsonPatchOp {
    op: JsonPatchOpKind,
    path: string,
    from: string,
    value: JSONValue,
}

export fn applyJsonPatch(allocator: std.mem.Allocator, doc: JSONValue, ops: &[]JsonPatchOp): !JSONValue;
export fn diffJson(allocator: std.mem.Allocator, before: JSONValue, after: JSONValue): ![]JsonPatchOp;
export fn applyJsonMergePatch(allocator: std.mem.Allocator, target: JSONValue, patch: JSONValue): !JSONValue;
export fn parseJsonSchemaFromValue(allocator: std.mem.Allocator, jv: JSONValue): !JsonSchema;
export fn parseJsonSchemaString(allocator: std.mem.Allocator, raw: string): !JsonSchema;
export fn toOpenAIStrictSchema(allocator: std.mem.Allocator, schema: JsonSchema): !JsonSchema;
export fn generateSampleFromSchema(allocator: std.mem.Allocator, schema: JsonSchema): !JSONValue;
export class JsonRpcRequest {
    id: i64,
    method: string,
    params: JSONValue,
    fn toJson(allocator: std.mem.Allocator): !string;
}

export class JsonRpcError {
    code: i64,
    message: string,
    data: JSONValue,
}

export class JsonRpcResponse {
    id: i64,
    result: JSONValue,
    rpc_error: JsonRpcError?,
    fn isError(): bool;
}

export fn parseJsonRpcResponse(allocator: std.mem.Allocator, raw: string): !JsonRpcResponse;
export class McpToolDescriptor {
    name: string,
    description: string,
    input_schema_json: string,
}

export class McpResourceDescriptor {
    uri: string,
    name: string,
    description: string,
    mime_type: string,
}

export class McpPromptDescriptor {
    name: string,
    description: string,
}

export class McpServerCapabilities {
    supports_tools: bool,
    supports_resources: bool,
    supports_prompts: bool,
    supports_logging: bool,
}

export class McpClient {
    client_name: string,
    client_version: string,
    next_id: i64,
    initialized: bool,
    server_name: string,
    server_version: string,
    capabilities: McpServerCapabilities,
    tools: std.ArrayListUnmanaged(McpToolDescriptor),
    resources: std.ArrayListUnmanaged(McpResourceDescriptor),
    prompts: std.ArrayListUnmanaged(McpPromptDescriptor),
    fn init(client_name: string, client_version: string): McpClient;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn buildInitializeRequest(_: auto, allocator: std.mem.Allocator): !string;
    fn handleInitializeResponse(_: auto, allocator: std.mem.Allocator, raw_json: string): !void;
    fn buildListToolsRequest(_: auto, allocator: std.mem.Allocator, cursor: string?): !string;
    fn handleListToolsResponse(_: auto, allocator: std.mem.Allocator, raw_json: string): !usize;
    fn buildCallToolRequest(_: auto, allocator: std.mem.Allocator, tool_name: string, arguments: JSONValue): !string;
    fn toToolSet(allocator: std.mem.Allocator, execute_bridge: ToolExecuteFn?): !ToolSet;
}

export enum MemoryKind {
    Observation,
    Reflection,
    Plan,
    Fact,
    ToolResult,
    UserPreference,
    Summary
}

export fn memoryKindName(kind: MemoryKind): string;
export fn parseMemoryKind(name: string): MemoryKind;
export class MemoryItem {
    id: string,
    kind: MemoryKind,
    content: string,
    actor_id: string,
    session_id: string,
    tags: []string,
    embedding: []f64,
    importance: f64,
    created_at_ms: i64,
    last_accessed_ms: i64,
    access_count: u64,
    decay_rate: f64,
    pinned: bool,
    superseded_by: string,
    content_hash: u64,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clone(allocator: std.mem.Allocator): !MemoryItem;
    fn hasTag(tag: string): bool;
    fn markAccessed(_: auto, now_ms: i64);
}

export class MemoryScoreWeights {
    recency_weight: f64,
    importance_weight: f64,
    relevance_weight: f64,
    access_boost_weight: f64,
    recency_half_life_hours: f64,
    min_score_threshold: f64,
}

export class MemoryScoreBreakdown {
    recency_score: f64,
    importance_score: f64,
    relevance_score: f64,
    access_boost: f64,
    total_score: f64,
}

export class ScoredMemoryHit {
    id: string,
    index: usize,
    breakdown: MemoryScoreBreakdown,
}

export fn clampUnit(v: f64): f64;
export fn exponentialRecencyDecay(age_ms: i64, half_life_hours: f64): f64;
export fn lexicalMemoryRelevance(allocator: std.mem.Allocator, query: string, content: string): !f64;
export fn scoreMemoryItem(allocator: std.mem.Allocator, item: MemoryItem, query_text: string, query_embedding: (&[]f64)?, now_ms: i64, weights: MemoryScoreWeights): !MemoryScoreBreakdown;
export class WorkingMemoryConfig {
    max_items: usize,
    max_tokens: u64,
    encoding: TokenizerEncoding,
}

export class WorkingMemory {
    allocator: std.mem.Allocator,
    config: WorkingMemoryConfig,
    items: std.ArrayListUnmanaged(MemoryItem),
    total_tokens: u64,
    evictions_count: u64,
    fn init(allocator: std.mem.Allocator, config: WorkingMemoryConfig): WorkingMemory;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn count(): usize;
    fn tokenCount(): u64;
    fn evictOneUnpinned(_: auto): bool;
    fn push(_: auto, item: MemoryItem): !void;
    fn setPinned(_: auto, id: string, pinned: bool): bool;
    fn remove(_: auto, id: string): bool;
    fn renderPromptSection(allocator: std.mem.Allocator): !string;
}

export class RecallOptions {
    top_k: usize,
    kind_filter: MemoryKind?,
    actor_filter: string,
    tag_filter: string,
    weights: MemoryScoreWeights,
    now_ms: i64,
    update_access_stats: bool,
    include_superseded: bool,
}

export class ConsolidationOptions {
    lexical_overlap_threshold: f64,
    embedding_cosine_threshold: f64,
    boost_importance_delta: f64,
}

export class ConsolidationReport {
    scanned_count: usize,
    merged_count: usize,
    exact_duplicates_removed: usize,
    near_duplicates_merged: usize,
    remaining_active_count: usize,
}

export class EpisodicMemoryStore {
    allocator: std.mem.Allocator,
    items: std.ArrayListUnmanaged(MemoryItem),
    fn init(allocator: std.mem.Allocator): EpisodicMemoryStore;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn count(): usize;
    fn activeCount(): usize;
    fn add(_: auto, item: MemoryItem): !void;
    fn get(id: string): MemoryItem?;
    fn remove(_: auto, id: string): bool;
    fn recallTopK(_: auto, allocator: std.mem.Allocator, query_text: string, query_embedding: (&[]f64)?, opts: RecallOptions): ![]ScoredMemoryHit;
    fn recallByTimeRange(allocator: std.mem.Allocator, start_ms: i64, end_ms: i64): ![]usize;
    fn pruneLowScore(_: auto, now_ms: i64, min_recency_x_importance: f64): usize;
    fn consolidateDuplicates(_: auto, opts: ConsolidationOptions): !ConsolidationReport;
}

export class SemanticFact {
    fact_id: string,
    category: string,
    key: string,
    value: string,
    confidence: f64,
    source_memory_id: string,
    updated_at_ms: i64,
    version: u32,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clone(allocator: std.mem.Allocator): !SemanticFact;
}

export class SemanticFactStore {
    allocator: std.mem.Allocator,
    facts: std.ArrayListUnmanaged(SemanticFact),
    fn init(allocator: std.mem.Allocator): SemanticFactStore;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn count(): usize;
    fn upsertFact(_: auto, category: string, key: string, value: string, confidence: f64, source_memory_id: string): !u32;
    fn getFact(category: string, key: string): SemanticFact?;
    fn removeFact(_: auto, category: string, key: string): bool;
    fn listByCategory(allocator: std.mem.Allocator, category: string): ![]SemanticFact;
    fn searchFacts(allocator: std.mem.Allocator, needle: string): ![]SemanticFact;
    fn pruneLowConfidence(_: auto, min_confidence: f64): usize;
}

export class KnowledgeGraphTriple {
    subject: string,
    predicate: string,
    object: string,
    confidence: f64,
    timestamp_ms: i64,
    source_id: string,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clone(allocator: std.mem.Allocator): !KnowledgeGraphTriple;
}

export class GraphNeighborNode {
    entity: string,
    depth: usize,
    via_predicate: string,
    from_entity: string,
    confidence: f64,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class GraphPathResult {
    allocator: std.mem.Allocator,
    found: bool,
    hops: usize,
    entities: []string,
    predicates: []string,
    min_confidence: f64,
    fn deinit(_: auto);
}

export class KnowledgeGraphStore {
    allocator: std.mem.Allocator,
    triples: std.ArrayListUnmanaged(KnowledgeGraphTriple),
    fn init(allocator: std.mem.Allocator): KnowledgeGraphStore;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn count(): usize;
    fn addTriple(_: auto, subject: string, predicate: string, object: string, confidence: f64, timestamp_ms: i64): !void;
    fn removeTriple(_: auto, subject: string, predicate: string, object: string): bool;
    fn findBySubject(allocator: std.mem.Allocator, subject: string): ![]KnowledgeGraphTriple;
    fn findByObject(allocator: std.mem.Allocator, object: string): ![]KnowledgeGraphTriple;
    fn findByPredicate(allocator: std.mem.Allocator, predicate: string): ![]KnowledgeGraphTriple;
    fn bfsNeighborhood(allocator: std.mem.Allocator, start_entity: string, max_depth: usize, min_confidence: f64, undirected: bool): ![]GraphNeighborNode;
    fn findShortestPath(allocator: std.mem.Allocator, start_entity: string, target_entity: string, max_depth: usize, min_confidence: f64, undirected: bool): !GraphPathResult;
    fn collectUniqueEntities(allocator: std.mem.Allocator): ![]string;
}

export fn serializeMemoryStoreJson(allocator: std.mem.Allocator, episodic: EpisodicMemoryStore, facts: SemanticFactStore, kg: KnowledgeGraphStore): !string;
export class MemoryImportStats {
    episodic_imported: usize,
    facts_imported: usize,
    triples_imported: usize,
}

export fn deserializeMemoryStoreJson(allocator: std.mem.Allocator, json_text: string, episodic: &mut EpisodicMemoryStore, facts: &mut SemanticFactStore, kg: &mut KnowledgeGraphStore): !MemoryImportStats;
export class AgentMemoryManager {
    allocator: std.mem.Allocator,
    working: WorkingMemory,
    episodic: EpisodicMemoryStore,
    facts: SemanticFactStore,
    graph: KnowledgeGraphStore,
    fn init(allocator: std.mem.Allocator, working_cfg: WorkingMemoryConfig): AgentMemoryManager;
    fn deinit(_: auto);
    fn remember(_: auto, item: MemoryItem, promote_to_long_term: bool): !void;
    fn buildAgentMemoryContext(_: auto, allocator: std.mem.Allocator, query_text: string, query_embedding: (&[]f64)?, top_k_episodic: usize, entity_focus: string): !string;
    fn exportJson(allocator: std.mem.Allocator): !string;
    fn importJson(_: auto, allocator: std.mem.Allocator, json_text: string): !MemoryImportStats;
    fn summary(allocator: std.mem.Allocator): !string;
}

export fn defaultInstructionsMiddleware(instructions: string): LanguageModelMiddleware;
export class CachedModelResponse {
    key_hash: u64,
    result: LanguageModelV2GenerateResult,
    inserted_at_ms: i64,
    last_access_ms: i64,
}

export class ResponseCache {
    max_entries: usize,
    ttl_ms: i64,
    entries: std.ArrayListUnmanaged(CachedModelResponse),
    hits: u64,
    misses: u64,
    fn init(max_entries: usize, ttl_ms: i64): ResponseCache;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn computeKey(model_id: string, opts: LanguageModelV2CallOptions): u64;
    fn get(_: auto, key_hash: u64, now_ms: i64): LanguageModelV2GenerateResult?;
    fn put(_: auto, allocator: std.mem.Allocator, key_hash: u64, res: LanguageModelV2GenerateResult, now_ms: i64): !void;
    fn hitRate(): f64;
}

export class TokenBucketLimiter {
    capacity: f64,
    tokens: f64,
    refill_per_second: f64,
    last_refill_ms: i64,
    fn init(capacity: f64, refill_per_second: f64, now_ms: i64): TokenBucketLimiter;
    fn refill(_: auto, now_ms: i64);
    fn tryAcquire(_: auto, cost: f64, now_ms: i64): bool;
    fn waitTimeMs(_: auto, cost: f64, now_ms: i64): u64;
}

export class GuardrailRule {
    name: string,
    blocked_substring: string,
    replacement: string,
}

export class GuardrailReport {
    passed: bool,
    triggered_rules: &[]string,
    sanitized_text: string,
}

export fn evaluateGuardrails(allocator: std.mem.Allocator, text: string, rules: &[]GuardrailRule): !GuardrailReport;
export class FailoverResult {
    result: LanguageModelV2GenerateResult,
    selected_model_index: usize,
    attempts: usize,
}

export fn generateWithFailover(allocator: std.mem.Allocator, models: &[]LanguageModelV2, opts: LanguageModelV2CallOptions): !FailoverResult;
export enum ModelModality {
    Text,
    Embedding,
    Image,
    Speech,
    Transcription,
    Video,
    Rerank,
    Realtime
}

export fn modelModalityName(m: ModelModality): string;
export enum ModelTier {
    Flagship,
    Balanced,
    Fast,
    Reasoning,
    OpenWeights,
    Specialized
}

export fn modelTierName(t: ModelTier): string;
export class ModelCapabilities {
    supports_tools: bool,
    supports_parallel_tools: bool,
    supports_structured_outputs: bool,
    supports_streaming: bool,
    supports_vision: bool,
    supports_audio_input: bool,
    supports_audio_output: bool,
    supports_pdf_input: bool,
    supports_video_input: bool,
    supports_reasoning: bool,
    supports_prompt_caching: bool,
    supports_web_search: bool,
    supports_code_execution: bool,
    supports_system_prompt: bool,
    supports_temperature: bool,
    supports_seed: bool,
    supports_logprobs: bool,
}

export class ModelCatalogEntry {
    id: string,
    provider: string,
    display_name: string,
    modality: ModelModality,
    tier: ModelTier,
    context_window: u64,
    max_output_tokens: u64,
    input_usd_per_million: f64,
    output_usd_per_million: f64,
    cached_input_usd_per_million: f64,
    batch_discount_ratio: f64,
    knowledge_cutoff: string,
    release_date: string,
    deprecated: bool,
    capabilities: ModelCapabilities,
    fn estimatedCallCost(input_tokens: u64, output_tokens: u64, cached_tokens: u64): f64;
    fn estimatedUsageCost(usage: LanguageModelUsage): f64;
    fn estimatedBatchCost(input_tokens: u64, output_tokens: u64): f64;
    fn matchesProvider(prov: string): bool;
    fn fullGatewayId(allocator: std.mem.Allocator): !string;
}

export fn findCatalogModel(model_id: string): ModelCatalogEntry?;
export class ModelQueryFilter {
    provider: string?,
    modality: ModelModality?,
    tier: ModelTier?,
    require_tools: bool,
    require_vision: bool,
    require_reasoning: bool,
    require_structured_outputs: bool,
    require_caching: bool,
    min_context_window: u64,
    max_input_usd_per_million: f64?,
    exclude_deprecated: bool,
}

export fn queryModelCatalog(allocator: std.mem.Allocator, filter: ModelQueryFilter): ![]ModelCatalogEntry;
export fn selectCheapestModel(filter: ModelQueryFilter): ModelCatalogEntry?;
export fn selectLargestContextModel(modality: ModelModality): ModelCatalogEntry?;
export class ModelCompatibilityReport {
    compatible: bool,
    warnings: &[]string,
}

export fn checkCallCompatibility(allocator: std.mem.Allocator, model_id: string, opts: LanguageModelV2CallOptions): !ModelCompatibilityReport;
export class ImageDimensions {
    width: u32,
    height: u32,
    media_type: string,
    bit_depth: u8,
    has_alpha: bool,
}

export fn parsePngDimensions(bytes: &[]u8): ImageDimensions?;
export fn parseGifDimensions(bytes: &[]u8): ImageDimensions?;
export fn parseJpegDimensions(bytes: &[]u8): ImageDimensions?;
export fn parseImageDimensions(bytes: &[]u8): ImageDimensions?;
export class ScaledDimensions {
    width: u32,
    height: u32,
    scale_factor: f64,
}

export fn fitDimensionsWithinBox(src_w: u32, src_h: u32, max_w: u32, max_h: u32): ScaledDimensions;
export fn parseSubtitleTimestampSeconds(ts_raw: string): f64?;
export fn parseSrtSubtitles(allocator: std.mem.Allocator, srt_text: string): ![]TranscriptionSegment;
export fn parseVttSubtitles(allocator: std.mem.Allocator, vtt_text: string): ![]TranscriptionSegment;
export class TraceParent {
    version: u8,
    trace_id: [16]u8,
    parent_id: [8]u8,
    trace_flags: u8,
    fn isSampled(): bool;
    fn isValid(): bool;
    fn traceIdHex(allocator: std.mem.Allocator): !string;
    fn parentIdHex(allocator: std.mem.Allocator): !string;
}

export fn parseTraceParent(header_raw: string): !TraceParent;
export fn formatTraceParent(allocator: std.mem.Allocator, tp: TraceParent): !string;
export fn generateTraceIdBytes(seed: u64): [16]u8;
export fn generateSpanIdBytes(seed: u64): [8]u8;
export fn createChildTraceParent(parent: TraceParent, child_seed: u64): TraceParent;
export class TraceStateEntry {
    key: string,
    value: string,
}

export class TraceState {
    entries: std.ArrayListUnmanaged(TraceStateEntry),
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn get(key: string): string?;
    fn set(_: auto, allocator: std.mem.Allocator, key: string, value: string): !void;
    fn remove(_: auto, key: string): bool;
}

export fn parseTraceState(allocator: std.mem.Allocator, header: string): !TraceState;
export fn formatTraceState(allocator: std.mem.Allocator, ts: &TraceState): !string;
export enum ObsSpanKind {
    Internal,
    Server,
    Client,
    Producer,
    Consumer
}

export enum SpanStatus {
    Unset,
    Ok,
    Error
}

export enum AttrValueKind {
    String,
    Int,
    Float,
    Bool
}

export class ObsSpanAttribute {
    key: string,
    kind: AttrValueKind,
    str_val: string,
    int_val: i64,
    float_val: f64,
    bool_val: bool,
    fn str(key: string, v: string): ObsSpanAttribute;
    fn int(key: string, v: i64): ObsSpanAttribute;
    fn float(key: string, v: f64): ObsSpanAttribute;
    fn boolean(key: string, v: bool): ObsSpanAttribute;
}

export class ObsSpanEvent {
    name: string,
    timestamp_ms: i64,
    detail: string,
}

export class TraceSpan {
    trace_id: string,
    span_id: string,
    parent_span_id: string,
    name: string,
    kind: ObsSpanKind,
    status: SpanStatus,
    status_message: string,
    start_ms: i64,
    end_ms: i64,
    model_id: string,
    tool_name: string,
    input_tokens: u64,
    output_tokens: u64,
    cost_usd: f64,
    attributes: &[]ObsSpanAttribute,
    events: &[]ObsSpanEvent,
    fn durationMs(): i64;
}

export class SpanNode {
    span_index: usize,
    parent_node: usize?,
    depth: u32,
    duration_ms: i64,
    self_time_ms: i64,
    subtree_critical_ms: i64,
    critical_child: usize?,
    on_critical_path: bool,
    children: std.ArrayListUnmanaged(usize),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class SpanTree {
    nodes: std.ArrayListUnmanaged(SpanNode),
    roots: std.ArrayListUnmanaged(usize),
    trace_start_ms: i64,
    trace_end_ms: i64,
    critical_path_ms: i64,
    critical_root: usize?,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn totalDurationMs(): i64;
}

export fn buildSpanTree(allocator: std.mem.Allocator, spans: &[]TraceSpan): !SpanTree;
export fn computeCriticalPathMs(tree: &SpanTree): i64;
export fn getCriticalPathSpanIds(allocator: std.mem.Allocator, tree: &SpanTree, spans: &[]TraceSpan): ![]string;
export class WaterfallOptions {
    bar_width: usize,
    name_width: usize,
    show_tokens: bool,
    show_cost: bool,
    highlight_critical_path: bool,
}

export fn renderTraceWaterfallAscii(allocator: std.mem.Allocator, tree: &SpanTree, spans: &[]TraceSpan, opts: WaterfallOptions): !string;
export fn renderTraceWaterfallJson(allocator: std.mem.Allocator, tree: &SpanTree, spans: &[]TraceSpan): !string;
export class ObsModelPricing {
    model_prefix: string,
    input_per_1m_usd: f64,
    output_per_1m_usd: f64,
}

export fn estimateModelCostUsd(model_id: string, input_tokens: u64, output_tokens: u64): f64;
export class ObsLatencyPercentiles {
    p50_ms: f64,
    p95_ms: f64,
    p99_ms: f64,
}

export class ModelStats {
    model_id: string,
    call_count: u64,
    error_count: u64,
    total_input_tokens: u64,
    total_output_tokens: u64,
    total_cost_usd: f64,
    min_latency_ms: f64,
    max_latency_ms: f64,
    sum_latency_ms: f64,
    latencies: std.ArrayListUnmanaged(f64),
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn avgLatencyMs(): f64;
    fn errorRate(): f64;
}

export class ToolStats {
    tool_name: string,
    call_count: u64,
    error_count: u64,
    min_duration_ms: f64,
    max_duration_ms: f64,
    sum_duration_ms: f64,
    durations: std.ArrayListUnmanaged(f64),
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn avgDurationMs(): f64;
    fn errorRate(): f64;
}

export class ObservabilityAggregator {
    allocator: std.mem.Allocator,
    models: std.ArrayListUnmanaged(ModelStats),
    tools: std.ArrayListUnmanaged(ToolStats),
    fn init(allocator: std.mem.Allocator): ObservabilityAggregator;
    fn deinit(_: auto);
    fn recordModelCall(_: auto, model_id: string, latency_ms: f64, input_tokens: u64, output_tokens: u64, cost_usd: f64, is_error: bool): !void;
    fn recordToolCall(_: auto, tool_name: string, duration_ms: f64, is_error: bool): !void;
    fn recordSpan(_: auto, sp: TraceSpan): !void;
    fn getModelStats(model_id: string): ModelStats?;
    fn getToolStats(tool_name: string): ToolStats?;
    fn totalCostUsd(): f64;
    fn summaryJson(allocator: std.mem.Allocator): !string;
}

export fn computeObsLatencyPercentiles(allocator: std.mem.Allocator, values: &[]f64): !ObsLatencyPercentiles;
export enum AnomalyKind {
    LatencySpike,
    ErrorBurst,
    TokenSpike
}

export enum AnomalySeverity {
    Warning,
    Critical
}

export class AnomalyConfig {
    latency_window_size: usize,
    min_baseline_samples: usize,
    z_score_warn: f64,
    z_score_critical: f64,
    error_window_size: usize,
    error_rate_warn: f64,
    error_rate_critical: f64,
    min_error_samples: usize,
}

export class AnomalyAlert {
    kind: AnomalyKind,
    severity: AnomalySeverity,
    source_name: string,
    observed_value: f64,
    baseline_mean: f64,
    baseline_stddev: f64,
    z_score: f64,
    timestamp_ms: i64,
    message: string,
}

export class AnomalyDetector {
    allocator: std.mem.Allocator,
    cfg: AnomalyConfig,
    latency_window: std.ArrayListUnmanaged(f64),
    error_window: std.ArrayListUnmanaged(bool),
    alerts: std.ArrayListUnmanaged(AnomalyAlert),
    fn init(allocator: std.mem.Allocator, cfg: AnomalyConfig): AnomalyDetector;
    fn deinit(_: auto);
    fn reset(_: auto);
    fn observeLatency(_: auto, source_name: string, latency_ms: f64, now_ms: i64): !AnomalyAlert?;
    fn observeOutcome(_: auto, source_name: string, is_error: bool, now_ms: i64): !AnomalyAlert?;
    fn observeSpan(_: auto, sp: TraceSpan): !usize;
}

export class OtlpResourceInfo {
    service_name: string,
    service_version: string,
    deployment_env: string,
    scope_name: string,
    scope_version: string,
}

export fn buildOtlpTracePayloadJson(allocator: std.mem.Allocator, resource: OtlpResourceInfo, spans: &[]TraceSpan): !string;
export fn bytesToHexLower(allocator: std.mem.Allocator, bytes: &[]u8): !string;
export class InMemorySpanCollector {
    allocator: std.mem.Allocator,
    spans: std.ArrayListUnmanaged(TraceSpan),
    fn init(allocator: std.mem.Allocator): InMemorySpanCollector;
    fn deinit(_: auto);
    fn record(_: auto, span: TraceSpan): !void;
    fn filterByTraceId(allocator: std.mem.Allocator, trace_id: string): ![]TraceSpan;
    fn clear(_: auto);
}

export enum SamplingDecision {
    Drop,
    RecordOnly,
    RecordAndSample
}

export class TraceIdRatioSampler {
    ratio: f64,
    threshold: u64,
    fn init(ratio_raw: f64): TraceIdRatioSampler;
    fn shouldSample(trace_id: [16]u8): SamplingDecision;
}

export class TailSamplingPolicy {
    always_sample_errors: bool,
    slow_trace_threshold_ms: i64,
    high_cost_threshold_usd: f64,
    fallback_ratio: f64,
}

export fn evaluateTailSampling(policy: TailSamplingPolicy, spans: &[]TraceSpan, trace_id: [16]u8): SamplingDecision;
export class BaggageMember {
    key: string,
    value: string,
}

export class W3CBaggage {
    members: std.ArrayListUnmanaged(BaggageMember),
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn get(key: string): string?;
    fn set(_: auto, allocator: std.mem.Allocator, key: string, value: string): !void;
}

export fn parseBaggage(allocator: std.mem.Allocator, header: string): !W3CBaggage;
export fn formatBaggage(allocator: std.mem.Allocator, bag: &W3CBaggage): !string;
export enum DataContentKind {
    Bytes,
    Base64,
    Url
}

export class NormalizedDataContent {
    kind: DataContentKind,
    bytes: &[]u8,
    base64: string,
    url: string,
    media_type: string,
}

export fn normalizeDataContentFromString(allocator: std.mem.Allocator, input: string, media_type_hint: string): !NormalizedDataContent;
export enum ToolModelOutputKind {
    Text,
    Json,
    ErrorText,
    ErrorJson,
    ExecutionDenied
}

export class ToolModelOutput {
    kind: ToolModelOutputKind,
    text_value: string,
    json_value: JSONValue,
    reason: string,
}

export fn createToolModelOutput(output: JSONValue, is_error: bool, error_message: string): ToolModelOutput;
export fn serializeToOpenAIChatRequest(allocator: std.mem.Allocator, model_id: string, opts: LanguageModelV2CallOptions, stream: bool): !string;
export fn serializeToAnthropicMessagesRequest(allocator: std.mem.Allocator, model_id: string, opts: LanguageModelV2CallOptions, stream: bool): !string;
export class TemplateVar {
    key: string,
    value: string,
}

export fn renderPromptTemplate(allocator: std.mem.Allocator, template: string, vars: &[]TemplateVar): !string;
export class FewShotExample {
    input: string,
    output: string,
}

export class SystemPromptBuilder {
    persona: string,
    rules: std.ArrayListUnmanaged(string),
    examples: std.ArrayListUnmanaged(FewShotExample),
    output_format: string,
    fn init(persona: string): SystemPromptBuilder;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addRule(_: auto, allocator: std.mem.Allocator, rule: string): !void;
    fn addExample(_: auto, allocator: std.mem.Allocator, input: string, output: string): !void;
    fn setOutputFormat(_: auto, fmt: string);
    fn build(allocator: std.mem.Allocator): !string;
}

export fn wrapInXmlDelimiter(allocator: std.mem.Allocator, tag: string, content: string): !string;
export enum OpenAIImageQuality {
    Auto,
    Low,
    Medium,
    High,
    Standard,
    Hd
}

export fn openAIImageQualityName(q: OpenAIImageQuality): string;
export enum OpenAIImageStyle {
    Vivid,
    Natural
}

export fn openAIImageStyleName(s: OpenAIImageStyle): string;
export enum OpenAIImageResponseFormat {
    B64Json,
    Url
}

export fn openAIImageResponseFormatName(f: OpenAIImageResponseFormat): string;
export enum OpenAIImageOutputFormat {
    Png,
    Jpeg,
    Webp
}

export fn openAIImageOutputFormatName(f: OpenAIImageOutputFormat): string;
export enum OpenAIImageBackground {
    Auto,
    Transparent,
    Opaque
}

export fn openAIImageBackgroundName(bg: OpenAIImageBackground): string;
export enum OpenAIImageModeration {
    Auto,
    Low
}

export fn openAIImageModerationName(m: OpenAIImageModeration): string;
export class OpenAIImageRequest {
    model: string,
    prompt: string,
    n: u32,
    size: string,
    quality: OpenAIImageQuality?,
    style: OpenAIImageStyle?,
    response_format: OpenAIImageResponseFormat?,
    output_format: OpenAIImageOutputFormat?,
    output_compression: u32?,
    background: OpenAIImageBackground?,
    moderation: OpenAIImageModeration?,
    partial_images: u32?,
    user: string,
}

export class OpenAIImageValidationIssue {
    field: string,
    message: string,
    is_fatal: bool,
}

export fn isGptImageModel(model: string): bool;
export fn validateOpenAIImageRequest(allocator: std.mem.Allocator, req: OpenAIImageRequest): !&[]OpenAIImageValidationIssue;
export fn serializeOpenAIImageRequest(allocator: std.mem.Allocator, req: OpenAIImageRequest): !string;
export class OpenAIImageItem {
    b64_json: string,
    url: string,
    revised_prompt: string,
}

export class OpenAIImageInputTokenDetails {
    text_tokens: u64,
    image_tokens: u64,
}

export class OpenAIImageUsage {
    input_tokens: u64,
    output_tokens: u64,
    total_tokens: u64,
    input_tokens_details: OpenAIImageInputTokenDetails,
}

export class OpenAIImageResponse {
    created: i64,
    data: &[]OpenAIImageItem,
    background: string,
    output_format: string,
    quality: string,
    size: string,
    usage: OpenAIImageUsage?,
    err_info: AIError?,
}

export fn parseOpenAIImageUsage(jv_opt: JSONValue?): OpenAIImageUsage?;
export fn parseOpenAIImageResponse(allocator: std.mem.Allocator, raw_json: string): !OpenAIImageResponse;
export fn extractOpenAIImageFiles(allocator: std.mem.Allocator, resp: OpenAIImageResponse): !&[]GeneratedFile;
export enum OpenAISpeechFormat {
    Mp3,
    Opus,
    Aac,
    Flac,
    Wav,
    Pcm
}

export fn openAISpeechFormatName(f: OpenAISpeechFormat): string;
export fn openAISpeechContentType(f: OpenAISpeechFormat): string;
export fn isKnownOpenAISpeechVoice(voice: string): bool;
export class OpenAISpeechRequest {
    model: string,
    input: string,
    voice: string,
    response_format: OpenAISpeechFormat,
    speed: f64?,
    instructions: string,
}

export fn validateOpenAISpeechRequest(req: OpenAISpeechRequest): string?;
export fn serializeOpenAISpeechRequest(allocator: std.mem.Allocator, req: OpenAISpeechRequest): !string;
export enum OpenAITranscriptionFormat {
    Json,
    VerboseJson,
    Text,
    Srt,
    Vtt
}

export fn openAITranscriptionFormatName(f: OpenAITranscriptionFormat): string;
export class OpenAITranscriptionRequest {
    model: string,
    language: string,
    prompt: string,
    response_format: OpenAITranscriptionFormat,
    temperature: f64?,
    include_word_timestamps: bool,
    include_segment_timestamps: bool,
    include_logprobs: bool,
}

export class FormField {
    name: string,
    value: string,
}

export fn buildOpenAITranscriptionFormFields(allocator: std.mem.Allocator, req: OpenAITranscriptionRequest): !&[]FormField;
export class OpenAITranscriptionWord {
    word: string,
    start: f64,
    end: f64,
}

export class OpenAITranscriptionSegment {
    id: i64,
    seek: i64,
    start: f64,
    end: f64,
    text: string,
    temperature: f64,
    avg_logprob: f64,
    compression_ratio: f64,
    no_speech_prob: f64,
}

export class OpenAITranscriptionUsage {
    usage_type: string,
    input_tokens: u64,
    output_tokens: u64,
    total_tokens: u64,
    seconds: f64,
}

export class OpenAITranscriptionResponse {
    task: string,
    language: string,
    duration: f64,
    text: string,
    words: &[]OpenAITranscriptionWord,
    segments: &[]OpenAITranscriptionSegment,
    usage: OpenAITranscriptionUsage?,
    err_info: AIError?,
}

export fn parseOpenAITranscriptionWords(allocator: std.mem.Allocator, jv_opt: JSONValue?): !&[]OpenAITranscriptionWord;
export fn parseOpenAITranscriptionSegments(allocator: std.mem.Allocator, jv_opt: JSONValue?): !&[]OpenAITranscriptionSegment;
export fn parseOpenAITranscriptionResponse(allocator: std.mem.Allocator, raw_json: string): !OpenAITranscriptionResponse;
export enum ElevenLabsOutputFormat {
    Mp3_22050_32,
    Mp3_44100_64,
    Mp3_44100_128,
    Mp3_44100_192,
    Pcm_16000,
    Pcm_22050,
    Pcm_24000,
    Pcm_44100,
    Ulaw_8000,
    Opus_48000_64,
    Opus_48000_128
}

export fn elevenLabsOutputFormatName(f: ElevenLabsOutputFormat): string;
export enum ElevenLabsTextNormalization {
    Auto,
    On,
    Off
}

export fn elevenLabsTextNormalizationName(n: ElevenLabsTextNormalization): string;
export class ElevenLabsVoiceSettings {
    stability: f64,
    similarity_boost: f64,
    style: f64?,
    use_speaker_boost: bool?,
    speed: f64?,
    fn validate(): string?;
    fn toJsonValue(allocator: std.mem.Allocator): !JSONValue;
}

export class ElevenLabsRequest {
    voice_id: string,
    text: string,
    model_id: string,
    language_code: string,
    voice_settings: ElevenLabsVoiceSettings?,
    seed: i64?,
    previous_text: string,
    next_text: string,
    previous_request_ids: &[]string,
    next_request_ids: &[]string,
    apply_text_normalization: ElevenLabsTextNormalization?,
    output_format: ElevenLabsOutputFormat,
    optimize_streaming_latency: u32?,
    with_timestamps: bool,
}

export fn buildElevenLabsEndpointUrl(allocator: std.mem.Allocator, base_url: string, req: ElevenLabsRequest): !string;
export fn serializeElevenLabsRequest(allocator: std.mem.Allocator, req: ElevenLabsRequest): !string;
export class ElevenLabsCharAlignment {
    character: string,
    start_seconds: f64,
    end_seconds: f64,
}

export class ElevenLabsWordTiming {
    word: string,
    start_seconds: f64,
    end_seconds: f64,
    char_start_index: usize,
    char_end_index: usize,
}

export class ElevenLabsAlignmentResult {
    characters: &[]ElevenLabsCharAlignment,
    words: &[]ElevenLabsWordTiming,
    total_duration_seconds: f64,
    full_text: string,
}

export class ElevenLabsWithTimestampsResponse {
    audio_base64: string,
    audio_bytes: &[]u8,
    alignment: ElevenLabsAlignmentResult,
    normalized_alignment: ElevenLabsAlignmentResult?,
    err_info: AIError?,
}

export fn parseElevenLabsAlignment(allocator: std.mem.Allocator, alignment_jv: JSONValue): !ElevenLabsAlignmentResult;
export fn groupElevenLabsCharsIntoWords(allocator: std.mem.Allocator, chars: &[]ElevenLabsCharAlignment): !&[]ElevenLabsWordTiming;
export fn parseElevenLabsWithTimestampsResponse(allocator: std.mem.Allocator, raw_json: string, decode_audio: bool): !ElevenLabsWithTimestampsResponse;
export class DeepgramListenOptions {
    model: string,
    language: string,
    detect_language: bool,
    punctuate: bool,
    smart_format: bool,
    diarize: bool,
    utterances: bool,
    utt_split: f64?,
    paragraphs: bool,
    filler_words: bool,
    profanity_filter: bool,
    multichannel: bool,
    numerals: bool,
    summarize: bool,
    topics: bool,
    sentiment: bool,
    intents: bool,
    keywords: &[]string,
    keyterm: &[]string,
    encoding: string,
    sample_rate: u32?,
    channels: u32?,
}

export fn buildDeepgramQueryUrl(allocator: std.mem.Allocator, base_url: string, opts: DeepgramListenOptions): !string;
export class DeepgramWord {
    word: string,
    punctuated_word: string,
    start: f64,
    end: f64,
    confidence: f64,
    speaker: i64?,
    speaker_confidence: f64?,
    language: string,
}

export class DeepgramAlternative {
    transcript: string,
    confidence: f64,
    words: &[]DeepgramWord,
    languages: &[]string,
}

export class DeepgramChannel {
    alternatives: &[]DeepgramAlternative,
    detected_language: string,
    language_confidence: f64,
}

export class DeepgramUtterance {
    id: string,
    start: f64,
    end: f64,
    confidence: f64,
    channel: i64,
    transcript: string,
    words: &[]DeepgramWord,
    speaker: i64?,
}

export class DeepgramMetadata {
    request_id: string,
    sha256: string,
    created: string,
    duration: f64,
    channels: u32,
    model_names: &[]string,
}

export class DeepgramResponse {
    metadata: DeepgramMetadata,
    channels: &[]DeepgramChannel,
    utterances: &[]DeepgramUtterance,
    summary_text: string,
    err_info: AIError?,
    fn primaryTranscript(): string;
    fn primaryConfidence(): f64;
    fn primaryWords(): &[]DeepgramWord;
}

export fn parseDeepgramWords(allocator: std.mem.Allocator, jv_opt: JSONValue?): !&[]DeepgramWord;
export fn parseDeepgramChannels(allocator: std.mem.Allocator, jv_opt: JSONValue?): !&[]DeepgramChannel;
export fn parseDeepgramUtterances(allocator: std.mem.Allocator, jv_opt: JSONValue?): !&[]DeepgramUtterance;
export fn parseDeepgramResponse(allocator: std.mem.Allocator, raw_json: string): !DeepgramResponse;
export fn formatDeepgramDiarizedTranscript(allocator: std.mem.Allocator, resp: DeepgramResponse): !string;
export enum AssemblyAIStatus {
    Queued,
    Processing,
    Completed,
    Error,
    Unknown
}

export fn assemblyAIStatusName(s: AssemblyAIStatus): string;
export fn parseAssemblyAIStatus(raw: string): AssemblyAIStatus;
export class AssemblyAITranscriptRequest {
    audio_url: string,
    speech_model: string,
    language_code: string,
    language_detection: bool,
    punctuate: bool,
    format_text: bool,
    speaker_labels: bool,
    speakers_expected: u32?,
    dual_channel: bool,
    auto_chapters: bool,
    auto_highlights: bool,
    entity_detection: bool,
    sentiment_analysis: bool,
    filter_profanity: bool,
    redact_pii: bool,
    redact_pii_policies: &[]string,
    word_boost: &[]string,
    boost_param: string,
    webhook_url: string,
    webhook_auth_header_name: string,
    webhook_auth_header_value: string,
    audio_start_from_ms: u64?,
    audio_end_at_ms: u64?,
}

export fn validateAssemblyAIRequest(req: AssemblyAITranscriptRequest): string?;
export fn serializeAssemblyAIRequest(allocator: std.mem.Allocator, req: AssemblyAITranscriptRequest): !string;
export class AssemblyAIWord {
    text: string,
    start_ms: u64,
    end_ms: u64,
    confidence: f64,
    speaker: string,
}

export class AssemblyAIUtterance {
    speaker: string,
    text: string,
    start_ms: u64,
    end_ms: u64,
    confidence: f64,
    words: &[]AssemblyAIWord,
}

export class AssemblyAITranscriptResponse {
    id: string,
    status: AssemblyAIStatus,
    audio_url: string,
    text: string,
    language_code: string,
    language_confidence: f64,
    confidence: f64,
    audio_duration_seconds: f64,
    words: &[]AssemblyAIWord,
    utterances: &[]AssemblyAIUtterance,
    error_message: string,
    err_info: AIError?,
}

export fn parseAssemblyAIWords(allocator: std.mem.Allocator, jv_opt: JSONValue?): !&[]AssemblyAIWord;
export fn parseAssemblyAIUtterances(allocator: std.mem.Allocator, jv_opt: JSONValue?): !&[]AssemblyAIUtterance;
export fn parseAssemblyAITranscriptResponse(allocator: std.mem.Allocator, raw_json: string): !AssemblyAITranscriptResponse;
export enum AssemblyAIPollAction {
    ContinuePolling,
    Complete,
    Failed,
    TimedOut
}

export class AssemblyAIPollPolicy {
    initial_interval_ms: u64,
    max_interval_ms: u64,
    backoff_multiplier: f64,
    max_attempts: usize,
    timeout_ms: u64,
}

export class AssemblyAIPollDecision {
    action: AssemblyAIPollAction,
    next_delay_ms: u64,
    reason: string,
}

export fn evaluateAssemblyAIPollStatus(resp: AssemblyAITranscriptResponse, attempt: usize, elapsed_ms: u64, policy: AssemblyAIPollPolicy): AssemblyAIPollDecision;
export class AssemblyAIWebhookPayload {
    transcript_id: string,
    status: AssemblyAIStatus,
    error_message: string,
    is_valid: bool,
}

export fn parseAssemblyAIWebhookPayload(allocator: std.mem.Allocator, raw_json: string): !AssemblyAIWebhookPayload;
export fn verifyAssemblyAIWebhookHeader(headers: &[]HeaderPair, expected_header_name: string, expected_header_value: string): bool;
export fn mapBedrockStopReason(raw: string): FinishReason;
export fn serializeToBedrockConverseRequest(allocator: std.mem.Allocator, opts: LanguageModelV2CallOptions): !string;
export fn parseBedrockUsage(usage_opt: JSONValue?): LanguageModelUsage;
export fn parseBedrockConverseResponse(allocator: std.mem.Allocator, raw_json: string): !LanguageModelV2GenerateResult;
export class EventStreamMessage {
    event_type: string,
    content_type: string,
    payload: &[]u8,
}

export fn decodeEventStreamFrame(raw: &[]u8): !EventStreamMessage;
export fn mapCohereFinishReason(raw: string): FinishReason;
export fn serializeToCohereChatV2Request(allocator: std.mem.Allocator, model_id: string, opts: LanguageModelV2CallOptions, stream: bool): !string;
export fn parseCohereChatV2Response(allocator: std.mem.Allocator, raw_json: string): !LanguageModelV2GenerateResult;
export fn serializeToCohereRerankRequest(allocator: std.mem.Allocator, model_id: string, opts: RerankingModelV2CallOptions): !string;
export fn parseCohereRerankResponse(allocator: std.mem.Allocator, raw_json: string): !RerankingModelV2Result;
export fn withoutTrailingSlash(url: string): string;
export fn percentEncodeUriComponent(allocator: std.mem.Allocator, input: string): !string;
export fn percentDecodeUriComponent(allocator: std.mem.Allocator, input: string): !string;
export class QueryParam {
    key: string,
    value: string,
}

export fn buildUrlWithQuery(allocator: std.mem.Allocator, base_url: string, params: &[]QueryParam): !string;
export class MultipartField {
    name: string,
    value: string,
    filename: string,
    content_type: string,
    file_bytes: &[]u8,
}

export class MultipartPayload {
    boundary: string,
    content_type_header: string,
    body: &[]u8,
}

export fn buildMultipartFormData(allocator: std.mem.Allocator, fields: &[]MultipartField): !MultipartPayload;
export class ResolvedSetting {
    value: string,
    err_info: AIError?,
}

export fn loadApiKey(allocator: std.mem.Allocator, explicit_key: string?, env_var_name: string, description: string): !ResolvedSetting;
export fn loadOptionalSetting(allocator: std.mem.Allocator, explicit_val: string?, env_var_name: string, default_val: string): string;
export class JsonEventStreamItem {
    success: bool,
    value: JSONValue,
    raw_data: string,
    event_name: string,
}

export fn parseJsonEventStream(allocator: std.mem.Allocator, sse_raw: string): ![]JsonEventStreamItem;
export class MistralFimRequest {
    model: string,
    prompt: string,
    suffix: string,
    max_tokens: u64?,
    temperature: f64?,
    top_p: f64?,
    stop: &[]string,
    random_seed: i64?,
}

export fn serializeMistralFimRequest(allocator: std.mem.Allocator, req: MistralFimRequest): !string;
export fn serializeMistralChatRequest(allocator: std.mem.Allocator, model_id: string, opts: LanguageModelV2CallOptions, stream: bool): !string;
export fn parseMistralChatResponse(allocator: std.mem.Allocator, raw_json: string): !LanguageModelV2GenerateResult;
export fn parseMistralSseStream(allocator: std.mem.Allocator, sse_raw: string): !LanguageModelV2StreamResult;
export class DeepSeekModelCapabilities {
    model_id: string,
    is_reasoner: bool,
    supports_prefix_completion: bool,
    supports_fim: bool,
    supports_tools: bool,
    supports_json_object: bool,
    supports_sampling_params: bool,
    max_context_tokens: u64,
    max_output_tokens: u64,
}

export fn isDeepSeekReasonerModel(model_id: string): bool;
export fn getDeepSeekModelCapabilities(model_id: string): DeepSeekModelCapabilities;
export class DeepSeekChatOptions {
    model: string,
    stream: bool,
    include_usage_in_stream: bool,
    enable_prefix_completion: bool,
    prefix_text: string,
    logprobs: bool,
    top_logprobs: u32?,
    beta_endpoint: bool,
}

export class DeepSeekSerializedRequest {
    body_json: string,
    endpoint_path: string,
    warnings: &[]CallWarning,
}

export fn serializeDeepSeekChatRequest(allocator: std.mem.Allocator, opts: LanguageModelV2CallOptions, ds_opts: DeepSeekChatOptions): !DeepSeekSerializedRequest;
export class DeepSeekFimRequest {
    model: string,
    prompt: string,
    suffix: string,
    max_tokens: u64,
    temperature: f64?,
    top_p: f64?,
    frequency_penalty: f64?,
    presence_penalty: f64?,
    stop: &[]string,
    echo: bool,
    stream: bool,
    logprobs: u32?,
}

export fn validateDeepSeekFimRequest(req: DeepSeekFimRequest): string?;
export fn serializeDeepSeekFimRequest(allocator: std.mem.Allocator, req: DeepSeekFimRequest): !string;
export class DeepSeekFimResponse {
    id: string,
    model: string,
    created: i64,
    text: string,
    finish_reason: FinishReason,
    usage: LanguageModelUsage,
    err_info: AIError?,
}

export fn parseDeepSeekFimResponse(allocator: std.mem.Allocator, raw_json: string): !DeepSeekFimResponse;
export class DeepSeekCacheMetrics {
    prompt_cache_hit_tokens: u64,
    prompt_cache_miss_tokens: u64,
    reasoning_tokens: u64,
    fn cacheHitRatio(): f64;
}

export fn extractDeepSeekCacheMetrics(usage_opt: JSONValue?): DeepSeekCacheMetrics;
export fn parseDeepSeekUsage(usage_opt: JSONValue?): LanguageModelUsage;
export fn parseDeepSeekChatResponse(allocator: std.mem.Allocator, raw_json: string): !LanguageModelV2GenerateResult;
export fn parseDeepSeekSseStream(allocator: std.mem.Allocator, raw_sse: string): !LanguageModelV2StreamResult;
export enum SearchMode {
    Auto,
    On,
    Off
}

export fn searchModeName(m: SearchMode): string;
export fn parseSearchMode(raw: string): SearchMode?;
export enum SearchSourceType {
    Web,
    X,
    News,
    Rss
}

export fn searchSourceTypeName(t: SearchSourceType): string;
export class SearchSource {
    source_type: SearchSourceType,
    country: string,
    excluded_websites: &[]string,
    allowed_websites: &[]string,
    safe_search: bool?,
    included_x_handles: &[]string,
    excluded_x_handles: &[]string,
    post_favorite_count: u64?,
    post_view_count: u64?,
    links: &[]string,
    fn validate(): string?;
    fn toJsonValue(allocator: std.mem.Allocator): !JSONValue;
}

export class SearchParameters {
    mode: SearchMode,
    return_citations: bool,
    from_date: string,
    to_date: string,
    max_search_results: u32?,
    sources: &[]SearchSource,
    fn validate(): string?;
    fn toJsonValue(allocator: std.mem.Allocator): !JSONValue;
}

export enum XaiReasoningEffort {
    Low,
    High
}

export fn xaiReasoningEffortName(e: XaiReasoningEffort): string;
export fn isXaiReasoningModel(model_id: string): bool;
export class XaiChatOptions {
    model: string,
    stream: bool,
    include_usage_in_stream: bool,
    deferred: bool,
    reasoning_effort: XaiReasoningEffort?,
    search_parameters: SearchParameters?,
    parallel_tool_calls: bool?,
    user: string,
}

export class XaiSerializedRequest {
    body_json: string,
    warnings: &[]CallWarning,
}

export fn serializeXaiChatRequest(allocator: std.mem.Allocator, opts: LanguageModelV2CallOptions, xai_opts: XaiChatOptions): !XaiSerializedRequest;
export enum XaiDeferredStatus {
    Pending,
    Completed,
    Expired,
    Failed
}

export class XaiDeferredInitResponse {
    request_id: string,
    err_info: AIError?,
}

export class XaiDeferredPollResult {
    status: XaiDeferredStatus,
    http_status: u16,
    result: LanguageModelV2GenerateResult?,
    retry_after_ms: u64,
    err_info: AIError?,
}

export fn buildXaiDeferredPollUrl(allocator: std.mem.Allocator, base_url: string, request_id: string): !string;
export fn parseXaiDeferredInitResponse(allocator: std.mem.Allocator, raw_json: string): !XaiDeferredInitResponse;
export fn parseXaiDeferredPollResponse(allocator: std.mem.Allocator, http_status: u16, raw_body: string, attempt: usize): !XaiDeferredPollResult;
export class XaiCitation {
    id: string,
    url: string,
    title: string,
    source_domain: string,
}

export fn extractXaiCitations(allocator: std.mem.Allocator, root: JSONValue): !&[]XaiCitation;
export fn xaiCitationsToSources(allocator: std.mem.Allocator, citations: &[]XaiCitation): !&[]Source;
export class XaiUsageMetrics {
    usage: LanguageModelUsage,
    num_sources_used: u64,
    reasoning_tokens: u64,
    cached_tokens: u64,
}

export fn parseXaiUsage(usage_opt: JSONValue?): XaiUsageMetrics;
export fn parseXaiChatResponse(allocator: std.mem.Allocator, raw_json: string): !LanguageModelV2GenerateResult;
export fn parseXaiSseStream(allocator: std.mem.Allocator, raw_sse: string): !LanguageModelV2StreamResult;
export class RagMetadataField {
    key: string,
    value: string,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class RagDocument {
    doc_id: string,
    title: string,
    source_url: string,
    content: string,
    content_type: string,
    author: string,
    created_at_ms: i64,
    content_hash: u64,
    token_count: u64,
    word_count: usize,
    char_count: usize,
    metadata: []RagMetadataField,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn getMeta(key: string): string?;
}

export enum RagChunkLevel {
    Parent,
    Child,
    Summary
}

export class RagChunk {
    chunk_id: string,
    doc_id: string,
    parent_id: string,
    section_heading: string,
    chunk_index: usize,
    total_siblings: usize,
    level: RagChunkLevel,
    raw_text: string,
    contextual_header: string,
    enriched_text: string,
    start_offset: usize,
    end_offset: usize,
    token_count: u64,
    content_hash: u64,
    title: string,
    source_url: string,
    fn effectiveText(): string;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clone(allocator: std.mem.Allocator): !RagChunk;
}

export class DocumentStats {
    char_count: usize,
    word_count: usize,
    line_count: usize,
    paragraph_count: usize,
    sentence_count: usize,
    token_count: u64,
    estimated_read_seconds: u64,
    has_code_blocks: bool,
    has_markdown_headings: bool,
}

export fn analyzeDocumentText(text: string, encoding: TokenizerEncoding): DocumentStats;
export fn extractLeadingMarkdownTitle(text: string): string?;
export fn ingestAndEnrichDocument(allocator: std.mem.Allocator, doc_id: string, title: string, source_url: string, content: string, content_type: string, encoding: TokenizerEncoding): !RagDocument;
export class MarkdownSection {
    heading: string,
    body: string,
    start_offset: usize,
    end_offset: usize,
}

export fn splitMarkdownSections(allocator: std.mem.Allocator, text: string): ![]MarkdownSection;
export class HierarchicalChunkOptions {
    parent_max_chars: usize,
    parent_overlap: usize,
    child_max_chars: usize,
    child_overlap: usize,
    min_chunk_chars: usize,
    respect_markdown_sections: bool,
    encoding: TokenizerEncoding,
}

export class HierarchicalChunkResult {
    allocator: std.mem.Allocator,
    parents: []RagChunk,
    children: []RagChunk,
    total_parent_tokens: u64,
    total_child_tokens: u64,
    fn deinit(_: auto);
    fn findParent(parent_id: string): RagChunk?;
    fn countChildrenForParent(parent_id: string): usize;
}

export class HierarchicalChunker {
    options: HierarchicalChunkOptions,
    fn init(options: HierarchicalChunkOptions): HierarchicalChunker;
    fn chunkDocument(allocator: std.mem.Allocator, doc: RagDocument): !HierarchicalChunkResult;
}

export class ContextualHeaderConfig {
    include_title: bool,
    include_source: bool,
    include_section: bool,
    include_position: bool,
    include_doc_summary: bool,
    max_summary_chars: usize,
    encoding: TokenizerEncoding,
}

export fn summarizeLeadingContext(text: string, max_chars: usize): string;
export fn buildContextualHeaderForChunk(allocator: std.mem.Allocator, doc: RagDocument, chunk: RagChunk, config: ContextualHeaderConfig): !string;
export fn injectContextualHeaders(allocator: std.mem.Allocator, doc: RagDocument, chunks: &mut []RagChunk, config: ContextualHeaderConfig): !void;
export fn stripContextualHeader(text: string): string;
export enum HydeStyle {
    ConciseAnswer,
    TechnicalPassage,
    DocumentationExcerpt,
    FaqEntry
}

export class HydePromptOptions {
    style: HydeStyle,
    domain_hint: string,
    max_words: usize,
    language: string,
}

export fn buildHydePrompt(allocator: std.mem.Allocator, query: string, opts: HydePromptOptions): !string;
export class MultiQueryOptions {
    num_variants: usize,
    include_keyword_variant: bool,
    include_step_back_variant: bool,
    domain_hint: string,
}

export fn buildMultiQueryPrompt(allocator: std.mem.Allocator, query: string, opts: MultiQueryOptions): !string;
export fn buildStepBackPrompt(allocator: std.mem.Allocator, query: string): !string;
export fn buildSubQuestionDecompositionPrompt(allocator: std.mem.Allocator, complex_query: string, max_sub_questions: usize): !string;
export fn parseExpandedQueries(allocator: std.mem.Allocator, llm_output: string, original_query: string, max_queries: usize): ![]string;
export enum ContextOrderingStrategy {
    RelevanceDesc,
    LostInTheMiddle,
    DocumentGrouped
}

export class RetrievedCandidate {
    chunk_id: string,
    doc_id: string,
    title: string,
    source_url: string,
    text: string,
    score: f64,
}

export class ContextPackOptions {
    max_tokens: u64,
    encoding: TokenizerEncoding,
    dedup_jaccard_threshold: f64,
    ordering: ContextOrderingStrategy,
    include_source_header: bool,
    max_chunks: usize,
    per_doc_limit: usize,
    snippet_max_chars: usize,
}

export class CitationSourceRef {
    citation_index: usize,
    chunk_id: string,
    doc_id: string,
    title: string,
    source_url: string,
    snippet: string,
    text: string,
    score: f64,
    token_count: u64,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class PackedContextResult {
    allocator: std.mem.Allocator,
    formatted_context: string,
    citations: []CitationSourceRef,
    included_count: usize,
    dropped_budget_count: usize,
    dropped_dedup_count: usize,
    dropped_per_doc_count: usize,
    total_tokens: u64,
    budget_utilization: f64,
    fn deinit(_: auto);
}

export fn jaccardTokenOverlap(allocator: std.mem.Allocator, a: string, b: string): !f64;
export fn reorderLostInTheMiddle(allocator: std.mem.Allocator, ranked: &[]RetrievedCandidate): ![]RetrievedCandidate;
export fn packRetrievedContext(allocator: std.mem.Allocator, candidates: &[]RetrievedCandidate, opts: ContextPackOptions): !PackedContextResult;
export fn buildGroundedRagPrompt(allocator: std.mem.Allocator, question: string, packed_ctx: PackedContextResult, system_persona: string): !string;
export class CitationSpan {
    citation_index: usize,
    start_offset: usize,
    end_offset: usize,
}

export fn extractCitationSpans(allocator: std.mem.Allocator, answer_text: string): ![]CitationSpan;
export fn extractCitationIndices(allocator: std.mem.Allocator, answer_text: string): ![]usize;
export class CitationClaimCheck {
    sentence: string,
    cited_indices: []usize,
    valid_count: usize,
    invalid_count: usize,
    lexical_support_score: f64,
    is_grounded: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class CitationVerificationReport {
    allocator: std.mem.Allocator,
    total_citations_found: usize,
    unique_citations_used: []usize,
    out_of_range_indices: []usize,
    unused_source_indices: []usize,
    claim_checks: []CitationClaimCheck,
    citation_precision: f64,
    citation_coverage: f64,
    grounding_score: f64,
    all_valid: bool,
    fn deinit(_: auto);
}

export fn verifyCitations(allocator: std.mem.Allocator, answer_text: string, sources: &[]CitationSourceRef, min_lexical_support: f64): !CitationVerificationReport;
export fn formatVerificationSummary(allocator: std.mem.Allocator, report: CitationVerificationReport): !string;
export class RagPipelineConfig {
    chunk_options: HierarchicalChunkOptions,
    header_config: ContextualHeaderConfig,
    pack_options: ContextPackOptions,
    expand_to_parent_chunks: bool,
    rrf_k: f64,
    vector_weight: f64,
    bm25_weight: f64,
}

export class RagPipeline {
    allocator: std.mem.Allocator,
    config: RagPipelineConfig,
    chunker: HierarchicalChunker,
    bm25: Bm25Index,
    vector_store: InMemoryVectorStore,
    parents: std.ArrayListUnmanaged(RagChunk),
    children: std.ArrayListUnmanaged(RagChunk),
    doc_count: usize,
    fn init(allocator: std.mem.Allocator, config: RagPipelineConfig): RagPipeline;
    fn deinit(_: auto);
    fn ingestDocument(_: auto, doc: RagDocument, child_embeddings: (&[]&[]f64)?): !usize;
    fn findChildChunk(chunk_id: string): RagChunk?;
    fn findParentChunk(parent_id: string): RagChunk?;
    fn retrieveAndPack(allocator: std.mem.Allocator, query_text: string, query_embedding: (&[]f64)?, top_k: usize): !PackedContextResult;
    fn statsSummary(allocator: std.mem.Allocator): !string;
}

export enum KeyPoolStrategy {
    RoundRobin,
    LeastLatency,
    Weighted,
    LeastUsed
}

export fn keyPoolStrategyName(s: KeyPoolStrategy): string;
export enum KeySlotState {
    Healthy,
    Degraded,
    CoolingDown,
    Disabled,
    Exhausted
}

export fn keySlotStateName(s: KeySlotState): string;
export enum ProviderTier {
    Free,
    Tier1,
    Tier2,
    Tier3,
    Enterprise,
    Custom
}

export fn providerTierName(t: ProviderTier): string;
export enum RateLimitErrorKind {
    Http429,
    Http500,
    Http502,
    Http503,
    Http504,
    Timeout,
    QuotaExceeded,
    AuthFailed,
    NetworkError
}

export fn rateLimitErrorName(k: RateLimitErrorKind): string;
export fn isTransientServerError(k: RateLimitErrorKind): bool;
export class CooldownPolicy {
    base_cooldown_ms: i64,
    max_cooldown_ms: i64,
    backoff_multiplier: f64,
    jitter_ratio: f64,
    honor_retry_after: bool,
    max_retry_after_ms: i64,
    server_error_base_ms: i64,
    disable_after_consecutive_auth_errors: u32,
    degrade_error_rate_threshold: f64,
    fn aggressive(): CooldownPolicy;
    fn conservative(): CooldownPolicy;
}

export fn computeExponentialCooldownMs(policy: CooldownPolicy, consecutive_hits: u32, is_rate_limit: bool, retry_after_ms_opt: i64?, jitter_seed: u64): i64;
export class WindowBucket {
    bucket_sec: i64,
    requests: u64,
    tokens: u64,
}

export class SlidingWindowTracker {
    buckets: [SLIDING_WINDOW_BUCKETS]WindowBucket,
    total_requests_lifetime: u64,
    total_tokens_lifetime: u64,
    last_recorded_ms: i64,
    fn init(): SlidingWindowTracker;
    fn reset(_: auto);
    fn record(_: auto, now_ms: i64, req_delta: u64, tok_delta: u64);
    fn adjustTokens(_: auto, now_ms: i64, est_tokens: u64, actual_tokens: u64);
    fn currentRpm(now_ms: i64): u64;
    fn currentTpm(now_ms: i64): u64;
    fn recentBurnRate(now_ms: i64, lookback_sec: i64): struct { rpm_rate: f64, tpm_rate: f64 };
    fn oldestActiveBucketExpireMs(now_ms: i64): i64;
}

export class EwmaHealthMetrics {
    alpha: f64,
    ewma_latency_ms: f64,
    ewma_latency_var: f64,
    ewma_error_rate: f64,
    min_latency_ms: f64,
    max_latency_ms: f64,
    sample_count: u64,
    total_successes: u64,
    total_errors: u64,
    total_rate_limits: u64,
    consecutive_errors: u32,
    consecutive_rate_limits: u32,
    consecutive_auth_errors: u32,
    consecutive_successes: u32,
    fn init(alpha: f64): EwmaHealthMetrics;
    fn recordSuccess(_: auto, latency_ms: f64);
    fn recordError(_: auto, kind: RateLimitErrorKind);
    fn estimatedP95LatencyMs(): f64;
    fn healthScore(): f64;
}

export class ApiKeySlotConfig {
    slot_id: string,
    provider: string,
    label: string,
    api_key: string,
    region: string,
    tier: ProviderTier,
    weight: u32,
    rpm_limit: u64,
    tpm_limit: u64,
    daily_token_limit: u64,
    max_concurrency: u32,
    ewma_alpha: f64,
    cooldown_policy: CooldownPolicy,
}

export fn maskApiKeyValue(allocator: std.mem.Allocator, raw_key: string): !string;
export class ApiKeySlot {
    slot_id: string,
    provider: string,
    label: string,
    api_key: string,
    region: string,
    tier: ProviderTier,
    weight: u32,
    rpm_limit: u64,
    tpm_limit: u64,
    daily_token_limit: u64,
    daily_tokens_used: u64,
    daily_window_start_ms: i64,
    max_concurrency: u32,
    active_inflight: u32,
    state: KeySlotState,
    enabled: bool,
    cooldown_until_ms: i64,
    last_used_ms: i64,
    last_error_kind: RateLimitErrorKind?,
    tracker: SlidingWindowTracker,
    metrics: EwmaHealthMetrics,
    cooldown_policy: CooldownPolicy,
    fn init(cfg: ApiKeySlotConfig, now_ms: i64): ApiKeySlot;
    fn refreshState(_: auto, now_ms: i64);
    fn currentRpm(now_ms: i64): u64;
    fn currentTpm(now_ms: i64): u64;
    fn remainingRpm(now_ms: i64): u64;
    fn remainingTpm(now_ms: i64): u64;
    fn rpmUtilization(now_ms: i64): f64;
    fn tpmUtilization(now_ms: i64): f64;
    fn maxUtilization(now_ms: i64): f64;
    fn canAccept(_: auto, now_ms: i64, est_tokens: u64): bool;
    fn nextAvailableMs(now_ms: i64): i64;
    fn recordAcquire(_: auto, now_ms: i64, est_tokens: u64);
    fn recordSuccess(_: auto, now_ms: i64, latency_ms: f64, est_tokens: u64, actual_tokens: u64);
    fn recordRateLimit(_: auto, now_ms: i64, retry_after_ms_opt: i64?);
    fn recordError(_: auto, now_ms: i64, kind: RateLimitErrorKind);
}

export class AcquiredKeyLease {
    slot_id: string,
    provider: string,
    api_key: string,
    region: string,
    estimated_tokens: u64,
    acquired_at_ms: i64,
    strategy_used: KeyPoolStrategy,
    slot_health_score: f64,
    slot_utilization: f64,
}

export class PoolSummary {
    total_keys: usize,
    healthy_keys: usize,
    degraded_keys: usize,
    cooling_down_keys: usize,
    disabled_keys: usize,
    exhausted_keys: usize,
    total_inflight: u32,
    total_rpm_used: u64,
    total_rpm_limit: u64,
    total_tpm_used: u64,
    total_tpm_limit: u64,
    avg_ewma_latency_ms: f64,
    avg_health_score: f64,
    rpm_utilization: f64,
    tpm_utilization: f64,
    strategy: KeyPoolStrategy,
}

export class RateLimitPool {
    strategy: KeyPoolStrategy,
    slots: std.ArrayListUnmanaged(ApiKeySlot),
    rr_cursor: usize,
    total_acquisitions: u64,
    total_rejections: u64,
    fn init(strategy: KeyPoolStrategy): RateLimitPool;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn setStrategy(_: auto, strategy: KeyPoolStrategy);
    fn addKey(_: auto, allocator: std.mem.Allocator, cfg: ApiKeySlotConfig): !void;
    fn removeKey(_: auto, slot_id: string): bool;
    fn setKeyEnabled(_: auto, slot_id: string, enabled: bool): bool;
    fn findSlotIndex(slot_id: string): usize?;
    fn getSlot(slot_id: string): ApiKeySlot?;
    fn matchesProvider(slot: ApiKeySlot, provider_opt: string?): bool;
    fn acquireKey(_: auto, provider_opt: string?, est_tokens: u64, now_ms_opt: i64?): AcquiredKeyLease?;
    fn acquireKeyWithFallback(_: auto, providers: &[]string, est_tokens: u64, now_ms_opt: i64?): AcquiredKeyLease?;
    fn recordSuccess(_: auto, slot_id: string, latency_ms: f64, est_tokens: u64, actual_tokens: u64, now_ms_opt: i64?): bool;
    fn recordRateLimit(_: auto, slot_id: string, retry_after_ms_opt: i64?, now_ms_opt: i64?): bool;
    fn recordError(_: auto, slot_id: string, kind: RateLimitErrorKind, now_ms_opt: i64?): bool;
    fn healthyKeyCount(_: auto, provider_opt: string?, now_ms_opt: i64?): usize;
    fn availableKeyCount(_: auto, provider_opt: string?, est_tokens: u64, now_ms_opt: i64?): usize;
    fn nextAvailableTimeMs(_: auto, provider_opt: string?, now_ms_opt: i64?): i64?;
    fn poolSummary(_: auto, provider_opt: string?, now_ms_opt: i64?): PoolSummary;
    fn exportStatusJson(_: auto, allocator: std.mem.Allocator, now_ms_opt: i64?): !string;
}

export class HedgePolicy {
    enable_hedging: bool,
    max_hedges: usize,
    p95_trigger_ms: f64,
    min_hedge_delay_ms: i64,
    max_hedge_delay_ms: i64,
    max_pool_utilization_for_hedge: f64,
    prefer_different_region: bool,
    prefer_different_provider: bool,
}

export class HedgeLeg {
    leg_index: usize,
    slot_id: string,
    provider: string,
    region: string,
    delay_ms: i64,
    expected_latency_ms: f64,
    health_score: f64,
    rationale: string,
}

export class HedgePlan {
    should_hedge: bool,
    legs: []HedgeLeg,
    estimated_tail_latency_ms: f64,
    estimated_extra_cost_ratio: f64,
    rationale: string,
}

export fn planHedgedRequest(allocator: std.mem.Allocator, pool: &mut RateLimitPool, provider_opt: string?, est_tokens: u64, now_ms: i64, policy: HedgePolicy): !HedgePlan;
export enum QuotaRiskLevel {
    Healthy,
    Watch,
    Warning,
    Critical
}

export fn quotaRiskLevelName(r: QuotaRiskLevel): string;
export enum QuotaBottleneck {
    None,
    Rpm,
    Tpm,
    DailyTokens,
    Concurrency
}

export fn quotaBottleneckName(b: QuotaBottleneck): string;
export class QuotaForecast {
    provider: string,
    current_rpm: u64,
    rpm_limit: u64,
    current_tpm: u64,
    tpm_limit: u64,
    rpm_burn_rate_per_min: f64,
    tpm_burn_rate_per_min: f64,
    daily_tokens_used: u64,
    daily_token_limit: u64,
    seconds_until_rpm_exhaustion: f64,
    seconds_until_tpm_exhaustion: f64,
    seconds_until_daily_exhaustion: f64,
    bottleneck: QuotaBottleneck,
    risk_level: QuotaRiskLevel,
    recommended_scale_factor: f64,
}

export fn forecastQuotaExhaustion(pool: &mut RateLimitPool, provider_opt: string?, now_ms: i64, lookback_sec: i64): QuotaForecast;
export class TokenBucketPacer {
    capacity: f64,
    tokens: f64,
    refill_per_sec: f64,
    last_refill_ms: i64,
    fn init(capacity: f64, refill_per_sec: f64, now_ms: i64): TokenBucketPacer;
    fn refill(_: auto, now_ms: i64);
    fn tryConsume(_: auto, cost: f64, now_ms: i64): bool;
    fn waitTimeMs(_: auto, cost: f64, now_ms: i64): i64;
}

export class ProviderBudgetShare {
    provider: string,
    allocated_tokens: u64,
    share_ratio: f64,
    healthy_slots: usize,
}

export fn allocateProviderTokenBudget(allocator: std.mem.Allocator, pool: &mut RateLimitPool, providers: &[]string, total_token_budget: u64, now_ms: i64): ![]ProviderBudgetShare;
export fn formatQuotaForecastJson(allocator: std.mem.Allocator, fc: QuotaForecast): !string;
export fn linearToUlaw(sample: i16): u8;
export fn ulawToLinear(ulaw_byte: u8): i16;
export fn encodePcm16ToUlaw(allocator: std.mem.Allocator, pcm_le: &[]u8): ![]u8;
export fn decodeUlawToPcm16(allocator: std.mem.Allocator, ulaw_bytes: &[]u8): ![]u8;
export fn linearToAlaw(sample: i16): u8;
export fn alawToLinear(alaw_byte: u8): i16;
export fn encodePcm16ToAlaw(allocator: std.mem.Allocator, pcm_le: &[]u8): ![]u8;
export fn decodeAlawToPcm16(allocator: std.mem.Allocator, alaw_bytes: &[]u8): ![]u8;
export fn resamplePcm16Mono(allocator: std.mem.Allocator, pcm_le: &[]u8, src_rate_hz: u32, dst_rate_hz: u32): ![]u8;
export class WavInfo {
    sample_rate: u32,
    channels: u16,
    bits_per_sample: u16,
    data_offset: usize,
    data_size: u32,
    fn durationSeconds(): f64;
}

export fn encodePcm16ToWav(allocator: std.mem.Allocator, pcm_le: &[]u8, sample_rate: u32, channels: u16): ![]u8;
export fn parseWavHeader(wav_bytes: &[]u8): !WavInfo;
export class TrackedRealtimeCommand {
    event_id: string,
    kind: RealtimeEventKind,
    sent_at_ms: i64,
    acknowledged: bool,
    ack_at_ms: i64,
}

export class RealtimeCommandTracker {
    commands: std.ArrayListUnmanaged(TrackedRealtimeCommand),
    fn init(): RealtimeCommandTracker;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn track(_: auto, allocator: std.mem.Allocator, event_id: string, kind: RealtimeEventKind): !void;
    fn acknowledge(_: auto, event_id: string): bool;
    fn pendingCount(): usize;
}

export class RealtimeSetupValidation {
    valid: bool,
    error_message: string,
}

export fn validateRealtimeSetup(cfg: RealtimeSessionConfig): RealtimeSetupValidation;
export class AudioPlaybackChunk {
    seq: u64,
    response_id: string,
    item_id: string,
    audio_base64: string,
    byte_len: usize,
    enqueued_ms: i64,
}

export class AudioPlaybackQueue {
    chunks: std.ArrayListUnmanaged(AudioPlaybackChunk),
    read_index: usize,
    next_seq: u64,
    total_bytes_enqueued: u64,
    total_bytes_dropped: u64,
    sample_rate_hz: u32,
    bytes_per_sample: u32,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn len(): usize;
    fn isEmpty(): bool;
    fn push(_: auto, allocator: std.mem.Allocator, response_id: string, item_id: string, audio_base64: string, ts_ms: i64): !u64;
    fn pop(_: auto): AudioPlaybackChunk?;
    fn bufferedBytes(): usize;
    fn bufferedDurationMs(): f64;
    fn clearOnBargeIn(_: auto): usize;
}

export class TranscriptEntry {
    id: string,
    role: string,
    text: string,
    timestamp_ms: i64,
    is_final: bool,
    is_audio_transcript: bool,
}

export class PendingToolCall {
    call_id: string,
    item_id: string,
    response_id: string,
    name: string,
    arguments_buf: std.ArrayListUnmanaged(u8),
    is_complete: bool,
    started_ms: i64,
    completed_ms: i64,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn argumentsJson(): string;
}

export class RateLimitEntry {
    name: string,
    limit: i64,
    remaining: i64,
    reset_seconds: f64,
    updated_ms: i64,
    fn utilizationRatio(): f64;
}

export class RealtimeErrorRecord {
    event_id: string,
    message: string,
    timestamp_ms: i64,
    during_response_id: string,
    during_turn_id: string,
}

export enum TurnStatus {
    Idle,
    Listening,
    Committed,
    Responding,
    Completed,
    Interrupted,
    Failed
}

export fn turnStatusName(s: TurnStatus): string;
export class TurnRecord {
    turn_id: string,
    sequence_number: u64,
    status: TurnStatus,
    user_item_id: string,
    response_id: string,
    user_transcript: string,
    assistant_transcript: string,
    speech_start_ms: i64,
    speech_end_ms: i64,
    committed_ms: i64,
    response_start_ms: i64,
    first_text_ms: i64,
    first_audio_ms: i64,
    completed_ms: i64,
    was_barge_in: bool,
    tool_calls_invoked: usize,
    input_audio_bytes: u64,
    output_audio_bytes: u64,
    fn speechDurationMs(): i64;
    fn timeToFirstTextMs(): i64;
    fn timeToFirstAudioMs(): i64;
    fn totalTurnDurationMs(): i64;
}

export class BargeInRecord {
    turn_id: string,
    cancelled_response_id: string,
    timestamp_ms: i64,
    buffered_audio_dropped_bytes: usize,
    assistant_chars_before_cut: usize,
}

export class TurnLatencyPercentiles {
    count: usize,
    min_ms: i64,
    p50_ms: i64,
    p90_ms: i64,
    p99_ms: i64,
    max_ms: i64,
    mean_ms: f64,
}

export fn computeTurnLatencyPercentiles(allocator: std.mem.Allocator, samples: &[]i64): !TurnLatencyPercentiles;
export class TurnHistory {
    records: std.ArrayListUnmanaged(TurnRecord),
    barge_ins: std.ArrayListUnmanaged(BargeInRecord),
    next_sequence: u64,
    max_records: usize,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn startTurn(_: auto, allocator: std.mem.Allocator, ts_ms: i64, was_barge_in: bool): !&mut TurnRecord;
    fn latestTurnPtr(_: auto): (&mut TurnRecord)?;
    fn findTurn(turn_id: string): TurnRecord?;
    fn recordBargeIn(_: auto, allocator: std.mem.Allocator, turn_id: string, cancelled_response_id: string, ts_ms: i64, dropped_bytes: usize, chars_before_cut: usize): !void;
    fn toJsonReport(allocator: std.mem.Allocator): !string;
    fn bargeInRate(): f64;
    fn firstAudioLatencyPercentiles(allocator: std.mem.Allocator): !TurnLatencyPercentiles;
    fn turnDurationPercentiles(allocator: std.mem.Allocator): !TurnLatencyPercentiles;
}

export enum ActiveResponseStatus {
    Idle,
    Created,
    StreamingText,
    StreamingAudio,
    StreamingToolCall,
    Completed,
    Cancelled,
    Failed
}

export fn activeResponseStatusName(s: ActiveResponseStatus): string;
export class ActiveTurnState {
    turn_id: string,
    item_id: string,
    is_active: bool,
    is_speaking: bool,
    speech_started_ms: i64,
    speech_stopped_ms: i64,
    committed_ms: i64,
    audio_bytes_buffered: u64,
    audio_chunks_buffered: usize,
    was_barge_in: bool,
}

export class ActiveResponseState {
    response_id: string,
    status: ActiveResponseStatus,
    started_ms: i64,
    first_text_ms: i64,
    first_audio_ms: i64,
    finished_ms: i64,
    text_buf: std.ArrayListUnmanaged(u8),
    transcript_buf: std.ArrayListUnmanaged(u8),
    audio_chunks_received: usize,
    audio_bytes_received: u64,
    is_cancelled: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn resetForNewResponse(_: auto, response_id: string, ts_ms: i64);
    fn isInFlight(): bool;
}

export class RealtimeSessionMetrics {
    total_events: u64,
    total_turns: u64,
    total_responses: u64,
    completed_responses: u64,
    cancelled_responses: u64,
    barge_in_count: u64,
    total_tool_calls: u64,
    total_errors: u64,
    total_input_audio_bytes: u64,
    total_output_audio_bytes: u64,
    cumulative_first_text_latency_ms: i64,
    first_text_latency_samples: u64,
    cumulative_first_audio_latency_ms: i64,
    first_audio_latency_samples: u64,
    last_event_ms: i64,
    fn avgFirstTextLatencyMs(): f64;
    fn avgFirstAudioLatencyMs(): f64;
}

export class RealtimeReducedState {
    session_id: string,
    status: RealtimeSessionState,
    config: RealtimeSessionConfig,
    active_turn: ActiveTurnState,
    active_response: ActiveResponseState,
    playback_queue: AudioPlaybackQueue,
    items: std.ArrayListUnmanaged(RealtimeConversationItem),
    transcripts: std.ArrayListUnmanaged(TranscriptEntry),
    pending_tool_calls: std.ArrayListUnmanaged(PendingToolCall),
    rate_limits: std.ArrayListUnmanaged(RateLimitEntry),
    error_log: std.ArrayListUnmanaged(RealtimeErrorRecord),
    turn_history: TurnHistory,
    metrics: RealtimeSessionMetrics,
    session_created_ms: i64,
    session_updated_count: u64,
    max_error_log: usize,
    max_transcripts: usize,
    fn init(config: RealtimeSessionConfig): RealtimeReducedState;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn findPendingToolCallPtr(_: auto, call_id: string): (&mut PendingToolCall)?;
    fn completedToolCallCount(): usize;
    fn upsertRateLimit(_: auto, allocator: std.mem.Allocator, name: string, limit: i64, remaining: i64, reset_seconds: f64, ts_ms: i64): !void;
    fn toSummaryJson(allocator: std.mem.Allocator): !string;
}

export enum RealtimeEventTopic {
    All,
    Session,
    InputAudio,
    Conversation,
    ResponseText,
    ResponseAudio,
    ToolCalls,
    RateLimits,
    Errors
}

export fn realtimeEventTopicName(t: RealtimeEventTopic): string;
export fn classifyEventTopic(kind: RealtimeEventKind): RealtimeEventTopic;
export class ReduceOutcome {
    previous_status: RealtimeSessionState,
    next_status: RealtimeSessionState,
    topic: RealtimeEventTopic,
    state_changed: bool,
    triggered_barge_in: bool,
    dropped_audio_bytes: usize,
    completed_response_id: string,
    ready_tool_call_id: string,
}

export fn reduceRealtimeEvent(allocator: std.mem.Allocator, state: &mut RealtimeReducedState, event: RealtimeEvent): !ReduceOutcome;
export fn reduceRealtimeEvents(allocator: std.mem.Allocator, state: &mut RealtimeReducedState, events: &[]RealtimeEvent): !&[]ReduceOutcome;
export class ChannelSubscriber {
    id: u64,
    topic: RealtimeEventTopic,
    kind_filter: RealtimeEventKind?,
    active: bool,
    ctx: usize,
    handler: ChannelHandlerFn?,
    delivered_count: u64,
    fn matches(topic: RealtimeEventTopic, kind: RealtimeEventKind): bool;
}

export class BufferedChannelEvent {
    seq: u64,
    topic: RealtimeEventTopic,
    event: RealtimeEvent,
}

export class RealtimeEventChannel {
    subscribers: std.ArrayListUnmanaged(ChannelSubscriber),
    ring: []BufferedChannelEvent,
    ring_capacity: usize,
    ring_head: usize,
    ring_count: usize,
    next_seq: u64,
    next_sub_id: u64,
    total_published: u64,
    total_delivered: u64,
    fn init(allocator: std.mem.Allocator, ring_capacity: usize): !RealtimeEventChannel;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn subscribe(_: auto, allocator: std.mem.Allocator, topic: RealtimeEventTopic, kind_filter: RealtimeEventKind?, ctx: usize, handler: ChannelHandlerFn?): !u64;
    fn unsubscribe(_: auto, subscriber_id: u64): bool;
    fn pruneInactiveSubscribers(_: auto): usize;
    fn activeSubscriberCount(): usize;
    fn publish(_: auto, event: RealtimeEvent): u64;
    fn latestSeq(): u64;
    fn replaySince(allocator: std.mem.Allocator, since_seq: u64, topic_filter: RealtimeEventTopic): !&[]BufferedChannelEvent;
    fn replayLast(allocator: std.mem.Allocator, max_count: usize, topic_filter: RealtimeEventTopic): !&[]BufferedChannelEvent;
    fn clearBuffer(_: auto);
}

export class StateValidationIssue {
    code: string,
    message: string,
    is_fatal: bool,
}

export fn validateReducedState(allocator: std.mem.Allocator, state: RealtimeReducedState): !&[]StateValidationIssue;
export class RealtimeSessionStore {
    state: RealtimeReducedState,
    channel: RealtimeEventChannel,
    fn init(allocator: std.mem.Allocator, config: RealtimeSessionConfig, ring_capacity: usize): !RealtimeSessionStore;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn dispatch(_: auto, allocator: std.mem.Allocator, event: RealtimeEvent): !ReduceOutcome;
    fn dispatchBatch(_: auto, allocator: std.mem.Allocator, events: &[]RealtimeEvent): !&[]ReduceOutcome;
    fn isHealthy(): bool;
}

export enum WsOpcode {
    Continuation,
    Text,
    Binary,
    Close,
    Ping,
    Pong
}

export fn wsOpcodeByte(op: WsOpcode): u8;
export fn parseWsOpcode(b: u8): WsOpcode?;
export class WsFrame {
    fin: bool,
    opcode: WsOpcode,
    masked: bool,
    mask_key: [4]u8,
    payload: &[]u8,
}

export fn encodeWsFrame(allocator: std.mem.Allocator, frame: WsFrame): ![]u8;
export class DecodedWsFrame {
    frame: WsFrame,
    bytes_consumed: usize,
}

export fn decodeWsFrame(allocator: std.mem.Allocator, raw: &[]u8): !DecodedWsFrame;
export class SdpSummary {
    version: string,
    session_name: string,
    has_audio: bool,
    has_data_channel: bool,
    ice_ufrag: string,
    fingerprint: string,
}

export fn parseSdpSummary(sdp: string): SdpSummary;
export class ReconnectPolicy {
    max_attempts: usize,
    base_delay_ms: u64,
    max_delay_ms: u64,
    attempts_used: usize,
    fn nextDelayMs(_: auto): u64?;
    fn reset(_: auto);
}

export fn getRealtimeToolDefinitionsJson(allocator: std.mem.Allocator, tools: &ToolSet): !string;
export enum JsonStreamTokenKind {
    ObjectStart,
    ObjectEnd,
    ArrayStart,
    ArrayEnd,
    Key,
    String,
    Number,
    Bool,
    Null,
    PartialString,
    Error,
    Eof
}

export fn tokenKindName(kind: JsonStreamTokenKind): string;
export enum JsonStreamErrorKind {
    None,
    UnexpectedByte,
    InvalidEscape,
    InvalidUnicode,
    InvalidSurrogate,
    InvalidNumber,
    InvalidLiteral,
    MaxDepthExceeded,
    BufferOverflow,
    UnexpectedEof,
    TrailingComma,
    MissingColon,
    MissingComma,
    UnterminatedString,
    UnterminatedComment
}

export fn errorKindMessage(err: JsonStreamErrorKind): string;
export class JsonStreamPosition {
    byte_offset: u64,
    line: u64,
    column: u64,
}

export class JsonStreamToken {
    kind: JsonStreamTokenKind,
    raw: string,
    text: string,
    number_val: f64,
    bool_val: bool,
    depth: usize,
    path: string,
    pos: JsonStreamPosition,
    error_kind: JsonStreamErrorKind,
    fn isScalar(): bool;
    fn isContainerBoundary(): bool;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export enum JsonContainerKind {
    Object,
    Array
}

export enum ContainerExpectation {
    KeyOrEnd,
    Colon,
    Value,
    CommaOrEnd,
    ArrayValueOrEnd
}

export class JsonContainerFrame {
    kind: JsonContainerKind,
    current_key: string,
    current_index: usize,
    element_count: usize,
    expectation: ContainerExpectation,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn hexDigitValue(ch: u8): u8?;
export fn parseHex4Bytes(buf: [4]u8): u16?;
export fn isHighSurrogate(code_unit: u16): bool;
export fn isLowSurrogate(code_unit: u16): bool;
export fn combineSurrogatePair(high: u16, low: u16): u21?;
export fn appendUtf8Codepoint(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), cp: u21): !void;
export fn decodeJsonStringContent(allocator: std.mem.Allocator, raw_inner: string): !string;
export enum ScannerLexState {
    Ready,
    InString,
    InStringEscape,
    InStringUnicode,
    InStringSurrogateBackslash,
    InStringSurrogateU,
    InStringSurrogateHex,
    InNumberSign,
    InNumberZero,
    InNumberInt,
    InNumberFracStart,
    InNumberFrac,
    InNumberExpSign,
    InNumberExpStart,
    InNumberExp,
    InLiteralTrue,
    InLiteralFalse,
    InLiteralNull,
    InSlashStart,
    InLineComment,
    InBlockComment,
    InBlockCommentStar,
    Failed
}

export class StreamScannerConfig {
    max_depth: usize,
    max_string_bytes: usize,
    max_number_bytes: usize,
    emit_partial_strings: bool,
    partial_emit_threshold: usize,
    allow_trailing_comma: bool,
    allow_comments: bool,
    track_paths: bool,
    allow_multiple_roots: bool,
}

export class ScannerStats {
    bytes_processed: u64,
    chunks_fed: u64,
    tokens_emitted: u64,
    objects_parsed: u64,
    arrays_parsed: u64,
    strings_parsed: u64,
    numbers_parsed: u64,
    bools_parsed: u64,
    nulls_parsed: u64,
    errors_encountered: u64,
    max_depth_seen: usize,
}

export class StreamJsonScanner {
    allocator: std.mem.Allocator,
    config: StreamScannerConfig,
    lex_state: ScannerLexState,
    pos: JsonStreamPosition,
    token_start_pos: JsonStreamPosition,
    stack: std.ArrayListUnmanaged(JsonContainerFrame),
    str_buf: std.ArrayListUnmanaged(u8),
    raw_buf: std.ArrayListUnmanaged(u8),
    hex_buf: [4]u8,
    hex_len: usize,
    pending_high_surrogate: u16,
    literal_index: usize,
    string_is_key: bool,
    partial_emitted_len: usize,
    root_completed: bool,
    root_started: bool,
    last_error: JsonStreamErrorKind,
    stats: ScannerStats,
    fn init(allocator: std.mem.Allocator, config: StreamScannerConfig): StreamJsonScanner;
    fn deinit(_: auto);
    fn reset(_: auto);
    fn currentDepth(): usize;
    fn isComplete(): bool;
    fn hasError(): bool;
    fn getStats(): ScannerStats;
    fn buildCurrentPath(): !string;
    fn advancePos(_: auto, b: u8);
    fn emitError(_: auto, out: &mut std.ArrayListUnmanaged(JsonStreamToken), err: JsonStreamErrorKind): !void;
    fn recordValueCompleted(_: auto);
    fn canStartValue(): bool;
    fn canStartKey(): bool;
    fn emitSimpleToken(_: auto, out: &mut std.ArrayListUnmanaged(JsonStreamToken), kind: JsonStreamTokenKind, raw_slice: string, text_slice: string, num_val: f64, bool_val: bool): !void;
    fn finishNumberToken(_: auto, out: &mut std.ArrayListUnmanaged(JsonStreamToken)): !void;
    fn finishStringToken(_: auto, out: &mut std.ArrayListUnmanaged(JsonStreamToken)): !void;
    fn maybeEmitPartialString(_: auto, out: &mut std.ArrayListUnmanaged(JsonStreamToken)): !void;
    fn handleReadyByte(_: auto, out: &mut std.ArrayListUnmanaged(JsonStreamToken), b: u8): !void;
    fn handleStringByte(_: auto, out: &mut std.ArrayListUnmanaged(JsonStreamToken), b: u8): !void;
    fn handleStringEscapeByte(_: auto, out: &mut std.ArrayListUnmanaged(JsonStreamToken), b: u8): !void;
    fn handleStringUnicodeByte(_: auto, out: &mut std.ArrayListUnmanaged(JsonStreamToken), b: u8): !void;
    fn handleSurrogateHexByte(_: auto, out: &mut std.ArrayListUnmanaged(JsonStreamToken), b: u8): !void;
    fn handleNumberByte(_: auto, out: &mut std.ArrayListUnmanaged(JsonStreamToken), b: u8): !bool;
    fn handleLiteralByte(_: auto, out: &mut std.ArrayListUnmanaged(JsonStreamToken), b: u8): !void;
    fn feed(_: auto, chunk: &[]u8): ![]JsonStreamToken;
    fn flush(_: auto): ![]JsonStreamToken;
}

export enum JsonPathSegmentKind {
    Root,
    Field,
    Index,
    Wildcard,
    RecursiveField
}

export class JsonPathSegment {
    kind: JsonPathSegmentKind,
    field: string,
    index: usize,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class CompiledJsonPath {
    allocator: std.mem.Allocator,
    raw_expr: string,
    segments: []JsonPathSegment,
    fn compile(allocator: std.mem.Allocator, expr_raw: string): !CompiledJsonPath;
    fn deinit(_: auto);
    fn matchesPath(actual_path: string): !bool;
}

export class ExtractedFieldEvent {
    rule_name: string,
    matched_path: string,
    token_kind: JsonStreamTokenKind,
    value: string,
    number_val: f64,
    bool_val: bool,
    is_partial: bool,
    byte_offset: u64,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class FieldWatchRule {
    name: string,
    path: CompiledJsonPath,
    emit_partials: bool,
    deduplicate: bool,
    match_count: u64,
    last_value: string,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class StreamFieldExtractor {
    allocator: std.mem.Allocator,
    scanner: StreamJsonScanner,
    rules: std.ArrayListUnmanaged(FieldWatchRule),
    events_emitted: u64,
    fn init(allocator: std.mem.Allocator, emit_partials: bool): StreamFieldExtractor;
    fn deinit(_: auto);
    fn reset(_: auto);
    fn addRule(_: auto, name: string, path_expr: string, emit_partials: bool, deduplicate: bool): !void;
    fn removeRule(_: auto, name: string): bool;
    fn getLatestValue(rule_name: string): string?;
    fn getMatchCount(rule_name: string): u64;
    fn processTokens(_: auto, tokens: &[]JsonStreamToken): ![]ExtractedFieldEvent;
    fn feed(_: auto, chunk: &[]u8): ![]ExtractedFieldEvent;
    fn flush(_: auto): ![]ExtractedFieldEvent;
}

export enum NdjsonErrorPolicy {
    SkipInvalid,
    EmitError,
    StopOnError
}

export enum NdjsonRecordKind {
    ValidJson,
    RawLine,
    ParseError,
    EmptyLine
}

export class NdjsonRecord {
    line_number: u64,
    byte_offset: u64,
    raw_line: string,
    kind: NdjsonRecordKind,
    error_message: string,
    token_count: usize,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class NdjsonStats {
    lines_processed: u64,
    valid_records: u64,
    error_records: u64,
    empty_lines_skipped: u64,
    bytes_processed: u64,
    max_line_bytes_seen: usize,
}

export class NdjsonConfig {
    max_line_bytes: usize,
    error_policy: NdjsonErrorPolicy,
    skip_empty_lines: bool,
    strip_utf8_bom: bool,
    trim_whitespace: bool,
    validate_json: bool,
}

export class NdjsonStreamParser {
    allocator: std.mem.Allocator,
    config: NdjsonConfig,
    line_buf: std.ArrayListUnmanaged(u8),
    line_number: u64,
    current_line_offset: u64,
    total_bytes: u64,
    bom_checked: bool,
    stopped: bool,
    overflow_dropping: bool,
    stats: NdjsonStats,
    fn init(allocator: std.mem.Allocator, config: NdjsonConfig): NdjsonStreamParser;
    fn deinit(_: auto);
    fn reset(_: auto);
    fn getStats(): NdjsonStats;
    fn isStopped(): bool;
    fn processCompletedLine(_: auto, out: &mut std.ArrayListUnmanaged(NdjsonRecord)): !void;
    fn feed(_: auto, chunk: &[]u8): ![]NdjsonRecord;
    fn flush(_: auto): ![]NdjsonRecord;
}

export class JsonLineValidation {
    valid: bool,
    token_count: usize,
    error_kind: JsonStreamErrorKind,
}

export fn validateSingleJsonLine(allocator: std.mem.Allocator, line: string): !JsonLineValidation;
export fn scanJsonComplete(allocator: std.mem.Allocator, input: &[]u8, config: StreamScannerConfig): ![]JsonStreamToken;
export fn scanJsonChunked(allocator: std.mem.Allocator, input: &[]u8, chunk_size: usize, config: StreamScannerConfig): ![]JsonStreamToken;
export fn parseNdjsonComplete(allocator: std.mem.Allocator, input: &[]u8, config: NdjsonConfig): ![]NdjsonRecord;
export fn formatNdjsonLines(allocator: std.mem.Allocator, json_lines: &[]string): !string;
export fn extractAllStringsAtPath(allocator: std.mem.Allocator, input: &[]u8, path_expr: string): ![]string;
export fn buildJsonStreamStatsReport(allocator: std.mem.Allocator, stats: ScannerStats): !string;
export fn isOutputStreamChunk(part: TextStreamPart): bool;
export fn isTextOrReasoningChunk(part: TextStreamPart): bool;
export fn isTerminalStreamChunk(part: TextStreamPart): bool;
export class StreamLatencyTracker {
    started_at_ms: i64,
    first_token_at_ms: i64?,
    last_token_at_ms: i64,
    finished_at_ms: i64?,
    text_chunk_count: usize,
    reasoning_chunk_count: usize,
    total_text_bytes: usize,
    total_reasoning_bytes: usize,
    tool_call_count: usize,
    max_inter_chunk_ms: i64,
    fn start(): StreamLatencyTracker;
    fn observePart(_: auto, part: TextStreamPart, now_ms: i64);
    fn timeToFirstTokenMs(): i64?;
    fn totalDurationMs(): i64;
    fn averageInterChunkMs(): f64;
    fn bytesPerSecond(): f64;
}

export class PendingToolInput {
    tool_call_id: string,
    tool_name: string,
    args_buf: std.ArrayListUnmanaged(u8),
    completed: bool,
}

export class ToolStreamAssembler {
    entries: std.ArrayListUnmanaged(PendingToolInput),
    fn init(): ToolStreamAssembler;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn startToolInput(_: auto, allocator: std.mem.Allocator, tool_call_id: string, tool_name: string): !void;
    fn appendDelta(_: auto, allocator: std.mem.Allocator, tool_call_id: string, delta: string): !void;
    fn finishToolInput(_: auto, allocator: std.mem.Allocator, tool_call_id: string): !ToolCall?;
    fn activeCount(): usize;
}

export class StreamPartBuffer {
    parts: std.ArrayListUnmanaged(TextStreamPart),
    max_capacity: usize,
    dropped_count: usize,
    read_cursor: usize,
    fn init(max_capacity: usize): StreamPartBuffer;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn push(_: auto, allocator: std.mem.Allocator, part: TextStreamPart): !void;
    fn next(_: auto): TextStreamPart?;
    fn peek(): TextStreamPart?;
    fn resetCursor(_: auto);
    fn len(): usize;
    fn remaining(): usize;
}

export class RecordedStreamFrame {
    offset_ms: i64,
    part: TextStreamPart,
}

export class StreamRecorder {
    started_at_ms: i64,
    frames: std.ArrayListUnmanaged(RecordedStreamFrame),
    fn start(): StreamRecorder;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn record(_: auto, allocator: std.mem.Allocator, part: TextStreamPart): !void;
    fn toJson(allocator: std.mem.Allocator): !string;
    fn frameCount(): usize;
}

export fn mergeTextStreams(allocator: std.mem.Allocator, stream_a: &[]TextStreamPart, stream_b: &[]TextStreamPart): ![]TextStreamPart;
export class ExtractedCodeBlock {
    language: string,
    code: string,
}

export fn extractMarkdownCodeBlocks(allocator: std.mem.Allocator, markdown: string): ![]ExtractedCodeBlock;
export class ExtractedXmlBlock {
    tag: string,
    content: string,
}

export fn extractXmlTaggedBlocks(allocator: std.mem.Allocator, input: string, tag_name: string): ![]ExtractedXmlBlock;
export class MarkdownHeading {
    level: u8,
    text: string,
}

export fn extractMarkdownHeadings(allocator: std.mem.Allocator, markdown: string): ![]MarkdownHeading;
export enum UIRole {
    System,
    User,
    Assistant,
    Tool,
    Data
}

export enum UIPartKind {
    Text,
    Reasoning,
    ToolCall,
    ToolResult,
    SourceUrl,
    File,
    StepStart,
    Data
}

export enum UIToolState {
    InputStreaming,
    InputAvailable,
    ApprovalRequested,
    ApprovalApproved,
    ApprovalDenied,
    OutputAvailable,
    OutputError
}

export enum UIMessageStatus {
    Optimistic,
    Streaming,
    Committed,
    Error,
    Aborted,
    Deleted
}

export class StoreUIMessagePart {
    part_id: string,
    kind: UIPartKind,
    text: string,
    tool_call_id: string,
    tool_name: string,
    tool_state: UIToolState,
    input_json: string,
    output_json: string,
    error_text: string,
    media_type: string,
    url: string,
    title: string,
    is_streaming: bool,
    step_index: u32,
    fn textPart(id: string, content: string): StoreUIMessagePart;
    fn toolCallPart(id: string, tool_call_id: string, tool_name: string, input_json: string): StoreUIMessagePart;
    fn fingerprint(): u64;
}

export class UIRevision {
    revision_num: u32,
    timestamp_ms: i64,
    reason: string,
    previous_text: string,
    previous_hash: u64,
}

export class StoreUIMessage {
    id: string,
    client_temp_id: string,
    role: UIRole,
    status: UIMessageStatus,
    parts: std.ArrayListUnmanaged(StoreUIMessagePart),
    revisions: std.ArrayListUnmanaged(UIRevision),
    created_at_ms: i64,
    updated_at_ms: i64,
    model_id: string,
    parent_id: string,
    branch_index: u32,
    input_tokens: u64,
    output_tokens: u64,
    pinned: bool,
    bookmarked: bool,
    error_message: string,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn primaryText(): string;
    fn contentHash(): u64;
    fn clone(allocator: std.mem.Allocator): !StoreUIMessage;
}

export enum PartDiffKind {
    Unchanged,
    Added,
    Removed,
    Modified
}

export class PartDiffEntry {
    kind: PartDiffKind,
    part_id: string,
    old_index: usize?,
    new_index: usize?,
    old_hash: u64,
    new_hash: u64,
}

export class StructuredPartDiff {
    entries: std.ArrayListUnmanaged(PartDiffEntry),
    added_count: usize,
    removed_count: usize,
    modified_count: usize,
    unchanged_count: usize,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn hasChanges(): bool;
}

export fn diffMessageParts(allocator: std.mem.Allocator, before: &[]StoreUIMessagePart, after: &[]StoreUIMessagePart): !StructuredPartDiff;
export enum OptimisticTxState {
    Pending,
    Committed,
    RolledBack
}

export class OptimisticTx {
    tx_id: u64,
    temp_message_id: string,
    committed_message_id: string,
    inserted_index: usize,
    created_at_ms: i64,
    state: OptimisticTxState,
    error_reason: string,
}

export enum StreamDeltaKind {
    TextDelta,
    ReasoningDelta,
    ToolCallStart,
    ToolInputDelta,
    ToolOutputAvailable,
    ToolOutputError,
    FileAttached,
    StepBoundary
}

export class StreamReconcileDelta {
    kind: StreamDeltaKind,
    part_id: string,
    text_delta: string,
    tool_call_id: string,
    tool_name: string,
    input_delta: string,
    output_json: string,
    error_text: string,
    media_type: string,
    url: string,
    title: string,
    step_index: u32,
}

export class ReconcileStats {
    parts_created: usize,
    parts_updated: usize,
    bytes_appended: usize,
    tool_transitions: usize,
}

export class RegeneratePlan {
    target_message_id: string,
    truncated_count: usize,
    prompt_message_count: usize,
    new_branch_index: u32,
}

export class StoreMetrics {
    total_messages: usize,
    active_messages: usize,
    optimistic_pending: usize,
    streaming_active: usize,
    total_parts: usize,
    total_revisions: usize,
    total_input_tokens: u64,
    total_output_tokens: u64,
    store_version: u64,
}

export class MessageFilter {
    role_filter: UIRole?,
    include_deleted: bool,
    only_pinned: bool,
    only_bookmarked: bool,
    search_query: string,
    limit: usize,
    offset: usize,
}

export class UIMessageStore {
    allocator: std.mem.Allocator,
    session_id: string,
    messages: std.ArrayListUnmanaged(StoreUIMessage),
    transactions: std.ArrayListUnmanaged(OptimisticTx),
    owned_strings: std.ArrayListUnmanaged([]u8),
    next_tx_id: u64,
    store_version: u64,
    max_revisions_per_msg: usize,
    fn init(allocator: std.mem.Allocator, session_id: string): UIMessageStore;
    fn deinit(_: auto);
    fn allocOwned(_: auto, text: string): !string;
    fn allocConcat(_: auto, a: string, b: string): !string;
    fn findIndexById(id: string): usize?;
    fn getMessage(id: string): StoreUIMessage?;
    fn appendCommitted(_: auto, id: string, role: UIRole, text: string, model_id: string): !usize;
    fn insertOptimistic(_: auto, temp_id: string, role: UIRole, text: string, parent_id: string): !u64;
    fn commitOptimistic(_: auto, tx_id: u64, server_message_id: string): !bool;
    fn rollbackOptimistic(_: auto, tx_id: u64, reason: string): !bool;
    fn pendingTxCount(): usize;
    fn editMessageContent(_: auto, message_id: string, new_text: string, reason: string): !bool;
    fn prepareRegeneration(_: auto, target_message_id: string): !RegeneratePlan;
    fn beginStreamMessage(_: auto, message_id: string, model_id: string, parent_id: string, branch_index: u32): !usize;
    fn applyStreamDelta(_: auto, message_id: string, delta: StreamReconcileDelta): !ReconcileStats;
    fn reconcileStreamParts(_: auto, message_id: string, incoming: &[]StoreUIMessagePart): !StructuredPartDiff;
    fn finalizeStreamMessage(_: auto, message_id: string, input_tokens: u64, output_tokens: u64): bool;
    fn computeMetrics(): StoreMetrics;
}

export enum ApprovalStatus {
    Pending,
    Approved,
    AutoApproved,
    Denied,
    Expired,
    Cancelled
}

export enum ApprovalRiskLevel {
    Low,
    Medium,
    High,
    Critical
}

export class DiffToolApprovalRequest {
    approval_id: string,
    message_id: string,
    tool_call_id: string,
    tool_name: string,
    input_json: string,
    risk_level: ApprovalRiskLevel,
    status: ApprovalStatus,
    created_at_ms: i64,
    expires_at_ms: i64,
    decided_at_ms: i64,
    decided_by: string,
    reason: string,
}

export class ApprovalPolicy {
    default_ttl_ms: i64,
    auto_approve_low_risk: bool,
    allowlisted_tools: &[]string,
    denylisted_tools: &[]string,
    max_pending_requests: usize,
}

export class BatchApprovalResult {
    requested_count: usize,
    approved_count: usize,
    skipped_count: usize,
    not_found_count: usize,
}

export class ApprovalAuditEntry {
    approval_id: string,
    tool_name: string,
    from_status: ApprovalStatus,
    to_status: ApprovalStatus,
    actor: string,
    reason: string,
    timestamp_ms: i64,
}

export class ApprovalQueueStats {
    total: usize,
    pending: usize,
    approved: usize,
    auto_approved: usize,
    denied: usize,
    expired: usize,
    cancelled: usize,
}

export class ToolApprovalQueue {
    allocator: std.mem.Allocator,
    policy: ApprovalPolicy,
    requests: std.ArrayListUnmanaged(DiffToolApprovalRequest),
    audit_log: std.ArrayListUnmanaged(ApprovalAuditEntry),
    fn init(allocator: std.mem.Allocator, policy: ApprovalPolicy): ToolApprovalQueue;
    fn deinit(_: auto);
    fn isToolInList(list: &[]string, tool_name: string): bool;
    fn enqueue(_: auto, approval_id: string, message_id: string, tool_call_id: string, tool_name: string, input_json: string, risk_level: ApprovalRiskLevel, now_ms: i64): !ApprovalStatus;
    fn decide(_: auto, approval_id: string, target: ApprovalStatus, actor: string, reason: string, now_ms: i64): !bool;
    fn approve(_: auto, approval_id: string, actor: string, reason: string, now_ms: i64): !bool;
    fn deny(_: auto, approval_id: string, actor: string, reason: string, now_ms: i64): !bool;
    fn expireStale(_: auto, now_ms: i64): !usize;
    fn batchApprove(_: auto, approval_ids: &[]string, actor: string, reason: string, now_ms: i64): !BatchApprovalResult;
    fn listPending(allocator: std.mem.Allocator): ![]DiffToolApprovalRequest;
    fn countByStatus(status: ApprovalStatus): usize;
    fn stats(): ApprovalQueueStats;
}

export enum ExportTheme {
    Light,
    Dark
}

export enum ExportFormat {
    Markdown,
    Html,
    PlainText,
    Json
}

export class ExportOptions {
    title: string,
    include_system: bool,
    include_timestamps: bool,
    include_tool_calls: bool,
    include_reasoning: bool,
    include_metadata: bool,
    include_frontmatter: bool,
    redact_secrets: bool,
    max_tool_output_chars: usize,
    theme: ExportTheme,
}

export fn escapeHtml(allocator: std.mem.Allocator, input: string): !string;
export fn redactSensitiveText(allocator: std.mem.Allocator, input: string): !string;
export fn exportChatToMarkdown(allocator: std.mem.Allocator, messages: &[]StoreUIMessage, opts: ExportOptions): !string;
export fn exportChatToHtml(allocator: std.mem.Allocator, messages: &[]StoreUIMessage, opts: ExportOptions): !string;
export fn exportChatToPlainText(allocator: std.mem.Allocator, messages: &[]StoreUIMessage, opts: ExportOptions): !string;
export fn exportChatToJson(allocator: std.mem.Allocator, messages: &[]StoreUIMessage, opts: ExportOptions): !string;
export class SessionTabState {
    tab_id: string,
    draft_input: string,
    scroll_offset_px: u32,
    active_model_id: string,
    last_heartbeat_ms: i64,
    is_focused: bool,
}

export class SessionSnapshot {
    schema_version: u32,
    session_id: string,
    title: string,
    store_version: u64,
    saved_at_ms: i64,
    tab_state: SessionTabState,
    messages: std.ArrayListUnmanaged(StoreUIMessage),
    pending_approvals: std.ArrayListUnmanaged(DiffToolApprovalRequest),
    checksum: u64,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn computeChecksum(): u64;
}

export fn captureSessionSnapshot(allocator: std.mem.Allocator, store: &UIMessageStore, queue: &ToolApprovalQueue, tab_state: SessionTabState, title: string): !SessionSnapshot;
export fn serializeSessionSnapshot(allocator: std.mem.Allocator, snap: &SessionSnapshot): !string;
export class DeserializedSnapshot {
    snapshot: SessionSnapshot,
    owned_strings: std.ArrayListUnmanaged([]u8),
    checksum_valid: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn deserializeSessionSnapshot(allocator: std.mem.Allocator, raw: string): !DeserializedSnapshot;
export fn evaluateJsonPath(allocator: std.mem.Allocator, root: JSONValue, path_raw: string): ![]JSONValue;
export fn stripJsonComments(allocator: std.mem.Allocator, input: string): !string;
export fn removeTrailingCommas(allocator: std.mem.Allocator, input: string): !string;
export fn repairJsonMultiPass(allocator: std.mem.Allocator, raw: string): !JSONValue;
export fn coerceValueToSchema(allocator: std.mem.Allocator, schema: JsonSchema, val: JSONValue): !JSONValue;
export fn attachGenAISemanticAttributes(allocator: std.mem.Allocator, span: &mut Span, provider: string, model_id: string, operation: string, usage: LanguageModelUsage, finish_reason: FinishReason): !void;
export fn redactSpanAttributes(allocator: std.mem.Allocator, attrs: &[]SpanAttribute): ![]SpanAttribute;
export class TracingChannelMessage {
    channel: string,
    event_name: string,
    timestamp_ms: i64,
    payload: JSONValue,
}

export class TracingChannel {
    name: string,
    subscribers: std.ArrayListUnmanaged(TracingSubscriberFn),
    published_count: u64,
    fn init(name: string): TracingChannel;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn subscribe(_: auto, allocator: std.mem.Allocator, cb: TracingSubscriberFn): !void;
    fn hasSubscribers(): bool;
    fn publish(_: auto, event_name: string, payload: JSONValue);
}

export class MetricCounter {
    name: string,
    value: u64,
}

export class MetricGauge {
    name: string,
    value: f64,
}

export class MetricHistogram {
    name: string,
    count: u64,
    sum: f64,
    min_val: f64,
    max_val: f64,
    fn observe(_: auto, val: f64);
    fn mean(): f64;
}

export class MetricsRegistry {
    counters: std.ArrayListUnmanaged(MetricCounter),
    gauges: std.ArrayListUnmanaged(MetricGauge),
    histograms: std.ArrayListUnmanaged(MetricHistogram),
    fn init(): MetricsRegistry;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn incCounter(_: auto, allocator: std.mem.Allocator, name: string, delta: u64): !void;
    fn getCounter(name: string): u64;
    fn setGauge(_: auto, allocator: std.mem.Allocator, name: string, val: f64): !void;
    fn observeHistogram(_: auto, allocator: std.mem.Allocator, name: string, val: f64): !void;
    fn exportPrometheusText(allocator: std.mem.Allocator): !string;
}

export enum ScenarioStepKind {
    TextResponse,
    ToolCall,
    ReasoningThenText,
    ReasoningThenToolCall,
    StreamedText
}

export class ScenarioStep {
    kind: ScenarioStepKind,
    response_id: string,
    text: string,
    reasoning_text: string,
    tool_call_id: string,
    tool_name: string,
    tool_input_json: string,
    finish_reason: FinishReason,
    input_tokens: u64,
    output_tokens: u64,
    stream_chunks: &[]string,
    timestamp_ms: i64,
}

export class BuiltScenarioModel {
    model: LanguageModelV2,
    generate_results: []LanguageModelV2GenerateResult,
    stream_results: []LanguageModelV2StreamResult,
    owned_content_slices: std.ArrayListUnmanaged([]ModelContentPart),
    owned_stream_slices: std.ArrayListUnmanaged([]LanguageModelV2StreamPart),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class ScenarioBuilder {
    allocator: std.mem.Allocator,
    provider: string,
    model_id: string,
    steps: std.ArrayListUnmanaged(ScenarioStep),
    fn init(allocator: std.mem.Allocator, provider: string, model_id: string): ScenarioBuilder;
    fn deinit(_: auto);
    fn stepCount(): usize;
    fn addStep(_: auto, step: ScenarioStep): !void;
    fn addTextTurn(_: auto, text: string, input_tokens: u64, output_tokens: u64): !void;
    fn addToolCallTurn(_: auto, tool_call_id: string, tool_name: string, tool_input_json: string, input_tokens: u64, output_tokens: u64): !void;
    fn addReasoningTurn(_: auto, reasoning_text: string, answer_text: string, input_tokens: u64, output_tokens: u64): !void;
    fn addReasoningToolTurn(_: auto, reasoning_text: string, tool_call_id: string, tool_name: string, tool_input_json: string): !void;
    fn addStreamedTextTurn(_: auto, chunks: &[]string, input_tokens: u64, output_tokens: u64): !void;
}

export fn buildMockModelFromScenario(allocator: std.mem.Allocator, builder: &ScenarioBuilder): !BuiltScenarioModel;
export enum FaultKind {
    None,
    MidStreamDisconnect,
    RateLimit429Burst,
    MalformedSseChunk,
    TimeoutDelay,
    DuplicateChunk,
    TruncatedPayload
}

export class FaultProfile {
    kind: FaultKind,
    trigger_at_chunk: usize,
    burst_count: u32,
    retry_after_ms: u64,
    delay_ms: u64,
    malformed_payload: string,
    truncate_keep_bytes: usize,
}

export class FaultInjectionEvent {
    chunk_index: usize,
    kind: FaultKind,
    http_status: u16,
    retry_after_ms: u64,
    injected_delay_ms: u64,
    detail: string,
}

export class FaultInjectedStream {
    chunks: std.ArrayListUnmanaged(string),
    events: std.ArrayListUnmanaged(FaultInjectionEvent),
    disconnected: bool,
    rate_limited_attempts: u32,
    total_injected_delay_ms: u64,
    http_status_override: u16,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn hadFault(): bool;
}

export fn injectStreamFaults(allocator: std.mem.Allocator, input_chunks: &[]string, profile: FaultProfile): !FaultInjectedStream;
export fn injectPartStreamFaults(allocator: std.mem.Allocator, parts: &[]LanguageModelV2StreamPart, profile: FaultProfile): ![]LanguageModelV2StreamPart;
export class SseFixtureOptions {
    id: string,
    model_id: string,
    created_sec: i64,
    text_chunks: &[]string,
    reasoning_chunks: &[]string,
    tool_call_id: string,
    tool_name: string,
    tool_args_chunks: &[]string,
    input_tokens: u64,
    output_tokens: u64,
    finish_reason: string,
    include_usage: bool,
}

export fn generateOpenAISseFixture(allocator: std.mem.Allocator, opts: SseFixtureOptions): !string;
export fn generateAnthropicSseFixture(allocator: std.mem.Allocator, opts: SseFixtureOptions): !string;
export fn generateGeminiSseFixture(allocator: std.mem.Allocator, opts: SseFixtureOptions): !string;
export fn generateUIV1SseFixture(allocator: std.mem.Allocator, opts: SseFixtureOptions): !string;
export enum DiffOpKind {
    Equal,
    Delete,
    Insert
}

export class DiffLine {
    op: DiffOpKind,
    old_line_no: usize,
    new_line_no: usize,
    text: string,
}

export class SnapshotCompareOptions {
    ignore_trailing_whitespace: bool,
    normalize_crlf: bool,
    context_lines: usize,
    old_label: string,
    new_label: string,
}

export class SnapshotDiff {
    equal: bool,
    added_lines: usize,
    removed_lines: usize,
    unchanged_lines: usize,
    similarity_ratio: f64,
    lines: std.ArrayListUnmanaged(DiffLine),
    unified_diff: string,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn compareSnapshots(allocator: std.mem.Allocator, expected: string, actual: string, opts: SnapshotCompareOptions): !SnapshotDiff;
export fn formatUnifiedDiff(allocator: std.mem.Allocator, old_label: string, new_label: string, lines: &[]DiffLine, context_lines: usize): !string;
export class GoldenEntry {
    name: string,
    expected: string,
    checksum: u64,
}

export class GoldenCheckResult {
    name: string,
    passed: bool,
    similarity: f64,
    added_lines: usize,
    removed_lines: usize,
    diff_text: string,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class GoldenFixtureRegistry {
    allocator: std.mem.Allocator,
    entries: std.ArrayListUnmanaged(GoldenEntry),
    fn init(allocator: std.mem.Allocator): GoldenFixtureRegistry;
    fn deinit(_: auto);
    fn register(_: auto, name: string, expected: string): !void;
    fn verify(name: string, actual: string, opts: SnapshotCompareOptions): !GoldenCheckResult;
    fn count(): usize;
}

export fn splitSseIntoChunkSlice(allocator: std.mem.Allocator, raw_sse: string): ![]string;
export class MockToolStub {
    tool_name: string,
    output_json: string,
    should_error: bool,
    error_message: string,
    call_count: usize,
}

export class ToolLoopTranscriptEntry {
    step_index: usize,
    tool_call_id: string,
    tool_name: string,
    input_json: string,
    output_json: string,
    is_error: bool,
}

export class ToolLoopRunResult {
    steps_executed: usize,
    tool_calls_executed: usize,
    tool_errors: usize,
    final_text: string,
    final_finish_reason: FinishReason,
    total_input_tokens: u64,
    total_output_tokens: u64,
    transcript: std.ArrayListUnmanaged(ToolLoopTranscriptEntry),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class DeterministicToolLoopHarness {
    allocator: std.mem.Allocator,
    tools: std.ArrayListUnmanaged(MockToolStub),
    max_steps: usize,
    fn init(allocator: std.mem.Allocator, max_steps: usize): DeterministicToolLoopHarness;
    fn deinit(_: auto);
    fn registerTool(_: auto, name: string, output_json: string): !void;
    fn registerFailingTool(_: auto, name: string, error_message: string): !void;
    fn getToolCallCount(name: string): usize;
    fn runScenario(_: auto, builder: &ScenarioBuilder): !ToolLoopRunResult;
    fn invokeMockTool(_: auto, step_idx: usize, tool_call_id: string, tool_name: string, input_json: string): ToolLoopTranscriptEntry;
}

export class SseValidationReport {
    valid: bool,
    frame_count: usize,
    data_line_count: usize,
    event_line_count: usize,
    done_marker_seen: bool,
    malformed_json_frames: usize,
    total_bytes: usize,
}

export fn validateSseStreamFormat(raw_sse: string): SseValidationReport;
export class ProviderFixtureMatrix {
    openai_sse: string,
    anthropic_sse: string,
    gemini_sse: string,
    ui_v1_sse: string,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn generateAllProviderFixtures(allocator: std.mem.Allocator, opts: SseFixtureOptions): !ProviderFixtureMatrix;
export fn normalizeVolatileTokens(allocator: std.mem.Allocator, raw: string): !string;
export enum TokenizerEncoding {
    Cl100kBase,
    O200kBase,
    Claude,
    Gemini,
    Llama3
}

export class ModelContextSpec {
    model_prefix: string,
    context_window: u64,
    max_output_tokens: u64,
    encoding: TokenizerEncoding,
    tokens_per_message: u64,
}

export fn lookupModelContextSpec(model_id: string): ModelContextSpec;
export class TokenSegment {
    text: string,
    is_special: bool,
    estimated_tokens: u64,
}

export fn countTokens(text: string, encoding: TokenizerEncoding): u64;
export fn countMessagesTokens(messages: &[]CoreMessage, system: string, model_id: string): u64;
export class TokenBudgetReport {
    context_window: u64,
    reserved_output_tokens: u64,
    available_input_tokens: u64,
    used_input_tokens: u64,
    remaining_input_tokens: u64,
    fits_in_window: bool,
}

export fn computeTokenBudget(model_id: string, system: string, messages: &[]CoreMessage, reserved_output: u64?): TokenBudgetReport;
export fn trimMessagesToTokenBudget(allocator: std.mem.Allocator, messages: &[]CoreMessage, system: string, model_id: string, max_input_tokens: u64, keep_min_recent: usize): ![]CoreMessage;
export enum SandboxEntryKind {
    File,
    Directory
}

export class SandboxFileStat {
    path: string,
    kind: SandboxEntryKind,
    size_bytes: usize,
    modified_at_ms: i64,
}

export class SandboxDirectoryEntry {
    name: string,
    kind: SandboxEntryKind,
}

export class SandboxSession {
    session_id: string,
    files: std.ArrayListUnmanaged(VirtualFile),
    closed: bool,
    fn init(session_id: string): SandboxSession;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn writeFile(_: auto, allocator: std.mem.Allocator, path: string, data: &[]u8): !void;
    fn readFile(path: string): !&[]u8;
    fn stat(path: string): !SandboxFileStat;
    fn deleteFile(_: auto, path: string): bool;
    fn listDir(allocator: std.mem.Allocator, dir_prefix: string): ![]SandboxDirectoryEntry;
    fn close(_: auto);
}

export class ToolResultCache {
    ttl_ms: i64,
    entries: std.ArrayListUnmanaged(CachedToolOutput),
    hits: u64,
    misses: u64,
    fn init(ttl_ms: i64): ToolResultCache;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn computeKey(tool_name: string, raw_input: string): u64;
    fn get(_: auto, tool_name: string, raw_input: string, now_ms: i64): ToolResult?;
    fn put(_: auto, allocator: std.mem.Allocator, tool_name: string, raw_input: string, res: ToolResult, now_ms: i64): !void;
}

export fn executeToolBatchWithCache(allocator: std.mem.Allocator, calls: &[]ToolCall, tools: &ToolSet, cache_opt: (&mut ToolResultCache)?): ![]ToolResult;
export enum MathTokenKind {
    Number,
    Ident,
    Plus,
    Minus,
    Star,
    Slash,
    Percent,
    Caret,
    LParen,
    RParen,
    Comma,
    Eof
}

export class MathToken {
    kind: MathTokenKind,
    text: string,
    number_val: f64,
    pos: usize,
}

export class MathVar {
    name: string,
    value: f64,
}

export class MathEvalOptions {
    max_depth: usize,
    max_steps: usize,
    allow_nan_inf: bool,
    variables: &[]MathVar,
}

export class MathEvalResult {
    value: f64,
    steps_used: usize,
    is_integer: bool,
    formatted: string,
}

export fn evalMathExpression(allocator: std.mem.Allocator, expr: string, opts: MathEvalOptions): !MathEvalResult;
export class SandboxGrepMatch {
    path: string,
    line_number: usize,
    column: usize,
    line_text: string,
}

export class SandboxGrepOptions {
    case_sensitive: bool,
    max_matches: usize,
    path_prefix: string,
}

export fn isSafeSandboxPath(path: string): bool;
export fn sandboxReadFile(allocator: std.mem.Allocator, session: &SandboxSession, path: string, start_line_opt: usize?, end_line_opt: usize?): !string;
export fn sandboxWriteFile(allocator: std.mem.Allocator, session: &mut SandboxSession, path: string, content: string, append_mode: bool): !usize;
export fn sandboxListDir(allocator: std.mem.Allocator, session: &SandboxSession, prefix: string): ![]SandboxDirectoryEntry;
export fn sandboxDeleteFile(session: &mut SandboxSession, path: string): !bool;
export fn sandboxGrepFiles(allocator: std.mem.Allocator, session: &SandboxSession, pattern: string, opts: SandboxGrepOptions): ![]SandboxGrepMatch;
export enum Weekday {
    Sunday,
    Monday,
    Tuesday,
    Wednesday,
    Thursday,
    Friday,
    Saturday
}

export fn weekdayName(w: Weekday): string;
export class IsoDateTime {
    year: i32,
    month: u8,
    day: u8,
    hour: u8,
    minute: u8,
    second: u8,
    millisecond: u16,
    tz_offset_minutes: i16,
}

export fn isLeapYear(year: i32): bool;
export fn daysInMonth(year: i32, month: u8): u8;
export fn daysFromCivil(year_in: i32, month: u8, day: u8): i64;
export class CivilDate {
    year: i32,
    month: u8,
    day: u8,
}

export fn civilFromDays(z_in: i64): CivilDate;
export fn parseIsoTimestamp(raw: string): !IsoDateTime;
export fn isoToUnixSeconds(dt: IsoDateTime): i64;
export fn unixSecondsToIso(epoch_sec: i64, tz_offset_minutes: i16): IsoDateTime;
export fn formatIsoTimestamp(allocator: std.mem.Allocator, dt: IsoDateTime): !string;
export fn addSeconds(dt: IsoDateTime, delta_seconds: i64): IsoDateTime;
export fn diffSeconds(a: IsoDateTime, b: IsoDateTime): i64;
export fn dayOfWeek(dt: IsoDateTime): Weekday;
export fn dayOfYear(dt: IsoDateTime): u16;
export class ScratchpadEntry {
    key: string,
    value: string,
    created_at_ms: i64,
    updated_at_ms: i64,
    ttl_ms: i64,
    version: u64,
    fn isExpired(now_ms: i64): bool;
}

export class ScratchpadStore {
    entries: std.ArrayListUnmanaged(ScratchpadEntry),
    max_entries: usize,
    fn init(max_entries: usize): ScratchpadStore;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn set(_: auto, allocator: std.mem.Allocator, key: string, value: string, ttl_ms: i64): !u64;
    fn get(_: auto, key: string): string?;
    fn has(_: auto, key: string): bool;
    fn delete(_: auto, key: string): bool;
    fn list(_: auto, allocator: std.mem.Allocator, prefix: string): ![]string;
    fn clear(_: auto);
    fn len(): usize;
    fn exportJson(_: auto, allocator: std.mem.Allocator): !string;
}

export class SandboxToolContext {
    session: (&mut SandboxSession)?,
    scratchpad: (&mut ScratchpadStore)?,
    in_use: bool,
}

export fn registerSandboxToolContext(session_opt: (&mut SandboxSession)?, scratchpad_opt: (&mut ScratchpadStore)?): !usize;
export fn unregisterSandboxToolContext(ctx_id: usize);
export fn registerBuiltInSandboxToolsWithContext(allocator: std.mem.Allocator, tool_set: &mut ToolSet, ctx_id: usize): !void;
export fn registerBuiltInSandboxTools(allocator: std.mem.Allocator, tool_set: &mut ToolSet): !void;
export enum UIMessageStreamOutcome {
    Finished,
    Aborted,
    Errored,
    Incomplete
}

export fn classifyUIMessageStreamOutcome(parts: &[]UIMessageStreamPart): UIMessageStreamOutcome;
export fn getResponseUIMessageId(allocator: std.mem.Allocator, original_messages: &[]UIMessage, explicit_id: string?): !string;
export fn getModelToolErrorText(error_message: string, fallback: string): string;
export class ReadUIStreamResult {
    message: UIMessage,
    outcome: UIMessageStreamOutcome,
    error_text: string,
    finish_reason: string,
    step_count: usize,
}

export fn readUIMessageStreamToMessage(allocator: std.mem.Allocator, parts: &[]UIMessageStreamPart, fallback_id: string): !ReadUIStreamResult;
export fn formatSseStreamWithKeepAlives(allocator: std.mem.Allocator, parts: &[]UIMessageStreamPart, keep_alive_every_n_parts: usize): !string;
export fn encodeLegacyDataStreamPart(allocator: std.mem.Allocator, part: UIMessageStreamPart): !string;
export fn decodeLegacyDataStreamLine(allocator: std.mem.Allocator, line: string): !UIMessageStreamPart?;
export class UIMessageValidationIssue {
    message_index: usize,
    part_index: usize?,
    message: string,
}

export class UIMessageValidationResult {
    valid: bool,
    issues: &[]UIMessageValidationIssue,
}

export fn validateUIMessages(allocator: std.mem.Allocator, messages: &[]UIMessage): !UIMessageValidationResult;
export fn processUIMessageStreamParts(allocator: std.mem.Allocator, chat: &mut Chat, parts: &[]UIMessageStreamPart): !void;
export fn processUIMessageSseString(allocator: std.mem.Allocator, chat: &mut Chat, sse_payload: string): !void;
export fn processTextStreamIntoChat(allocator: std.mem.Allocator, chat: &mut Chat, text_chunks: &[]string): !void;
export fn transformTextChunksToUIStreamParts(allocator: std.mem.Allocator, chunks: &[]string, message_id: string): ![]UIMessageStreamPart;
export enum ChatTransportKind {
    Direct,
    HttpSse,
    TextStream,
    WebSocket
}

export class HttpChatTransportConfig {
    api_url: string,
    headers: &[]HeaderPair,
    credentials: string,
    send_extra_body: JSONValue,
}

export class HttpChatRequestPayload {
    url: string,
    method: string,
    headers: &[]HeaderPair,
    body_json: string,
}

export fn buildHttpChatRequest(allocator: std.mem.Allocator, cfg: HttpChatTransportConfig, chat_id: string, messages: &[]UIMessage): !HttpChatRequestPayload;
export class DirectChatTransport {
    model: LanguageModelV2,
    system: string?,
    fn init(model: LanguageModelV2, system: string?): DirectChatTransport;
    fn sendMessages(allocator: std.mem.Allocator, chat: &mut Chat): !void;
}

export fn createUIApiCallError(url: string, status_code: u16, response_body: string): AIError;
export class XorShift64 {
    state: u64,
    fn init(seed: u64): XorShift64;
    fn nextU64(_: auto): u64;
    fn nextFloat01(_: auto): f64;
    fn nextIndex(_: auto, bound: usize): usize;
}

export fn vqClampF64(val: f64, lo: f64, hi: f64): f64;
export fn roundToI8(val: f64): i8;
export fn squaredL2Distance(a: &[]f64, b: &[]f64): !f64;
export fn vectorMeanSquareError(a: &[]f64, b: &[]f64): !f64;
export fn signalToQuantizationNoiseRatioDb(original: &[]f64, reconstructed: &[]f64): !f64;
export enum ScalarQuantMode {
    SymmetricGlobal,
    AsymmetricPerDimension,
    PercentileClipped
}

export class QuantizedVectorI8 {
    values: []i8,
    norm_sq: f64,
    scale_hint: f64,
    dim: usize,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn byteSize(): usize;
    fn clone(allocator: std.mem.Allocator): !QuantizedVectorI8;
}

export class ScalarQuantizer {
    allocator: std.mem.Allocator,
    dim: usize,
    mode: ScalarQuantMode,
    min_vals: []f64,
    max_vals: []f64,
    scales: []f64,
    offsets: []f64,
    global_scale: f64,
    fitted: bool,
    clip_margin: f64,
    fn init(allocator: std.mem.Allocator, mode: ScalarQuantMode): ScalarQuantizer;
    fn deinit(_: auto);
    fn fit(_: auto, vectors: &[]&[]f64): !void;
    fn quantize(allocator: std.mem.Allocator, vec: &[]f64): !QuantizedVectorI8;
    fn dequantize(allocator: std.mem.Allocator, qvec: QuantizedVectorI8): ![]f64;
    fn quantizeBatch(allocator: std.mem.Allocator, vectors: &[]&[]f64): ![]QuantizedVectorI8;
    fn asymmetricDot(query: &[]f64, qvec: QuantizedVectorI8): !f64;
    fn asymmetricSquaredL2(query: &[]f64, qvec: QuantizedVectorI8): !f64;
    fn compressionRatio(): f64;
}

export fn dotI8(a: &[]i8, b: &[]i8): !i64;
export fn cosineI8(a: &[]i8, b: &[]i8): !f64;
export fn l2DistanceI8(a: &[]i8, b: &[]i8): !f64;
export fn compressionRatio(original_bits_per_dim: usize, quantized_bits_per_dim: usize): f64;
export fn popcount(word: u64): u32;
export class BinaryVector {
    words: []u64,
    dim: usize,
    popcount_total: u32,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn byteSize(): usize;
    fn getBit(index: usize): bool;
    fn setBit(_: auto, index: usize, value: bool);
    fn clone(allocator: std.mem.Allocator): !BinaryVector;
    fn compressionRatioVsF64(): f64;
}

export fn quantizeBinary(allocator: std.mem.Allocator, vec: &[]f64, threshold: f64): !BinaryVector;
export fn quantizeBinaryMeanCentered(allocator: std.mem.Allocator, vec: &[]f64): !BinaryVector;
export fn quantizeBinaryPerDimThresholds(allocator: std.mem.Allocator, vec: &[]f64, thresholds: &[]f64): !BinaryVector;
export fn hammingDistance(a: BinaryVector, b: BinaryVector): !u32;
export fn hammingSimilarity(a: BinaryVector, b: BinaryVector): !f64;
export fn jaccardBinarySimilarity(a: BinaryVector, b: BinaryVector): !f64;
export fn reconstructFromBinary(allocator: std.mem.Allocator, bv: BinaryVector, scale: f64): ![]f64;
export fn truncateMatryoshka(allocator: std.mem.Allocator, vec: &[]f64, target_dim: usize, renormalize: bool): ![]f64;
export fn truncateMatryoshkaBatch(allocator: std.mem.Allocator, vectors: &[]&[]f64, target_dim: usize, renormalize: bool): ![][]f64;
export fn matryoshkaCompressionRatio(full_dim: usize, truncated_dim: usize): f64;
export fn evaluateMatryoshkaRetention(allocator: std.mem.Allocator, query: &[]f64, candidates: &[]&[]f64, target_dim: usize): !f64;
export class KMeansOptions {
    k: usize,
    max_iterations: usize,
    tolerance: f64,
    seed: u64,
    use_kmeans_plus_plus: bool,
}

export class KMeansResult {
    allocator: std.mem.Allocator,
    k: usize,
    dim: usize,
    centroids: [][]f64,
    assignments: []usize,
    cluster_sizes: []usize,
    inertia: f64,
    iterations_run: usize,
    converged: bool,
    fn deinit(_: auto);
    fn predictNearest(vec: &[]f64): !usize;
    fn averageDistortion(): f64;
}

export fn kMeansCluster(allocator: std.mem.Allocator, vectors: &[]&[]f64, opts: KMeansOptions): !KMeansResult;
export class PqConfig {
    num_subspaces: usize,
    centroids_per_subspace: usize,
    kmeans_iterations: usize,
    seed: u64,
}

export class PqCode {
    codes: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn byteSize(): usize;
    fn clone(allocator: std.mem.Allocator): !PqCode;
}

export class PqDistanceTable {
    allocator: std.mem.Allocator,
    num_subspaces: usize,
    centroids_per_subspace: usize,
    table: []f64,
    fn deinit(_: auto);
    fn lookup(subspace: usize, code: u8): f64;
    fn computeSquaredDistance(pq_code: PqCode): !f64;
    fn computeDistance(pq_code: PqCode): !f64;
}

export class PqCodebook {
    allocator: std.mem.Allocator,
    dim: usize,
    num_subspaces: usize,
    subspace_dim: usize,
    centroids_per_subspace: usize,
    centroids: []f64,
    trained: bool,
    fn init(allocator: std.mem.Allocator): PqCodebook;
    fn deinit(_: auto);
    fn train(_: auto, vectors: &[]&[]f64, config: PqConfig): !void;
    fn centroidSlice(subspace: usize, centroid_idx: usize): &[]f64;
    fn encode(allocator: std.mem.Allocator, vec: &[]f64): !PqCode;
    fn decode(allocator: std.mem.Allocator, pq_code: PqCode): ![]f64;
    fn buildAsymmetricDistanceTable(allocator: std.mem.Allocator, query: &[]f64): !PqDistanceTable;
    fn asymmetricDistance(query: &[]f64, pq_code: PqCode): !f64;
    fn symmetricDistance(a: PqCode, b: PqCode): !f64;
    fn compressionRatioVsF64(): f64;
}

export class QuantizedSearchHit {
    id: string,
    score: f64,
    distance: f64,
    index: usize,
}

export class ScalarQuantizedEntry {
    id: string,
    qvec: QuantizedVectorI8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class ScalarQuantizedIndex {
    allocator: std.mem.Allocator,
    quantizer: ScalarQuantizer,
    entries: std.ArrayListUnmanaged(ScalarQuantizedEntry),
    fn init(allocator: std.mem.Allocator, mode: ScalarQuantMode): ScalarQuantizedIndex;
    fn deinit(_: auto);
    fn build(_: auto, ids: &[]string, vectors: &[]&[]f64): !void;
    fn add(_: auto, id: string, vec: &[]f64): !void;
    fn count(): usize;
    fn memoryBytes(): usize;
    fn searchTopK(allocator: std.mem.Allocator, query: &[]f64, top_k: usize): ![]QuantizedSearchHit;
}

export class BinaryQuantizedEntry {
    id: string,
    bvec: BinaryVector,
    raw_vec: ([]f64)?,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class BinaryQuantizedIndex {
    allocator: std.mem.Allocator,
    threshold: f64,
    keep_raw_for_rescore: bool,
    entries: std.ArrayListUnmanaged(BinaryQuantizedEntry),
    fn init(allocator: std.mem.Allocator, threshold: f64, keep_raw: bool): BinaryQuantizedIndex;
    fn deinit(_: auto);
    fn add(_: auto, id: string, vec: &[]f64): !void;
    fn count(): usize;
    fn searchTopK(allocator: std.mem.Allocator, query: &[]f64, top_k: usize, oversample_factor: usize): ![]QuantizedSearchHit;
}

export class ProductQuantizedEntry {
    id: string,
    code: PqCode,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class ProductQuantizedIndex {
    allocator: std.mem.Allocator,
    codebook: PqCodebook,
    entries: std.ArrayListUnmanaged(ProductQuantizedEntry),
    fn init(allocator: std.mem.Allocator): ProductQuantizedIndex;
    fn deinit(_: auto);
    fn trainAndIndex(_: auto, ids: &[]string, vectors: &[]&[]f64, config: PqConfig): !void;
    fn searchTopK(allocator: std.mem.Allocator, query: &[]f64, top_k: usize): ![]QuantizedSearchHit;
    fn memoryBytes(): usize;
}

export class IvfPartition {
    ids: std.ArrayListUnmanaged(string),
    codes: std.ArrayListUnmanaged(PqCode),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class IvfPqIndex {
    allocator: std.mem.Allocator,
    coarse_centroids: [][]f64,
    codebook: PqCodebook,
    partitions: []IvfPartition,
    dim: usize,
    trained: bool,
    fn init(allocator: std.mem.Allocator): IvfPqIndex;
    fn deinit(_: auto);
    fn trainAndBuild(_: auto, ids: &[]string, vectors: &[]&[]f64, num_lists: usize, pq_config: PqConfig): !void;
    fn searchNProbe(allocator: std.mem.Allocator, query: &[]f64, top_k: usize, nprobe: usize): ![]QuantizedSearchHit;
}

export class QuantizationQualityReport {
    avg_mse: f64,
    avg_sqnr_db: f64,
    avg_cosine_fidelity: f64,
    compression_ratio: f64,
    original_bytes: usize,
    quantized_bytes: usize,
}

export fn evaluateScalarQuantizerQuality(allocator: std.mem.Allocator, quantizer: ScalarQuantizer, vectors: &[]&[]f64): !QuantizationQualityReport;
export fn computeRecallAtK(exact_ids: &[]string, approx_ids: &[]string, k: usize): f64;
export fn formatQuantizationReport(allocator: std.mem.Allocator, report: QuantizationQualityReport): !string;
export class ChainStage {
    name: string,
    system_prompt: string,
    prompt_template: string,
    model: LanguageModelV2,
    settings: CallSettings,
}

export class ChainStageOutput {
    stage_name: string,
    output_text: string,
    usage: LanguageModelUsage,
}

export class PromptChainResult {
    final_output: string,
    stages: &[]ChainStageOutput,
    total_usage: LanguageModelUsage,
}

export fn runPromptChain(allocator: std.mem.Allocator, stages: &[]ChainStage, initial_input: string): !PromptChainResult;
export class EvaluatorOptimizerOptions {
    generator_model: LanguageModelV2,
    evaluator_model: LanguageModelV2,
    task_prompt: string,
    generator_system: string,
    evaluator_system: string,
    max_iterations: usize,
}

export class EvaluatorOptimizerResult {
    final_answer: string,
    iterations: usize,
    accepted: bool,
    last_feedback: string,
    total_usage: LanguageModelUsage,
}

export fn runEvaluatorOptimizer(allocator: std.mem.Allocator, opts: EvaluatorOptimizerOptions): !EvaluatorOptimizerResult;
export class ConsensusResult {
    winner: string,
    winner_votes: usize,
    total_votes: usize,
    all_answers: &[]string,
    total_usage: LanguageModelUsage,
}

export fn runConsensusVote(allocator: std.mem.Allocator, models: &[]LanguageModelV2, system: string?, prompt: string): !ConsensusResult;
