// Type definitions for CP

export enum NodeKind {
    Empty,
    Literal,
    AnyChar,
    StartAnchor,
    EndAnchor,
    WordBoundary,
    NonWordBoundary,
    CharClassNode,
    Sequence,
    Alternation,
    Quantifier,
    Group
}

export fn regexIsMatch(alloc: std.mem.Allocator, pattern: &[]u8, text: &[]u8): !bool;
export fn escapeRegex(alloc: std.mem.Allocator, literal: &[]u8): ![]u8;
export enum Method {
    GET,
    HEAD,
    POST,
    PUT,
    DELETE,
    CONNECT,
    OPTIONS,
    TRACE,
    PATCH
}

export class HttpMockBytes {
    data: []u8,
    owned: bool,
    fn empty(): HttpMockBytes;
    fn fromSlice(alloc: std.mem.Allocator, bytes: &[]u8): !HttpMockBytes;
    fn fromOwned(bytes: []u8): HttpMockBytes;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !HttpMockBytes;
    fn asSlice(): &[]u8;
    fn len(): usize;
    fn isEmpty(): bool;
    fn isUtf8(): bool;
    fn toUtf8Lossy(alloc: std.mem.Allocator): ![]u8;
    fn toHexString(alloc: std.mem.Allocator): ![]u8;
    fn eq(other: HttpMockBytes): bool;
    fn eqSlice(other: &[]u8): bool;
    fn startsWith(prefix: &[]u8): bool;
    fn endsWith(suffix: &[]u8): bool;
    fn contains(needle: &[]u8): bool;
}

export class HttpMockRegex {
    compiled: CompiledRegex,
    fn init(alloc: std.mem.Allocator, pattern: &[]u8): !HttpMockRegex;
    fn deinit(_: auto);
    fn clone(alloc: std.mem.Allocator): !HttpMockRegex;
    fn asStr(): &[]u8;
    fn isMatch(text: &[]u8): bool;
    fn unmatchedLength(text: &[]u8): usize;
    fn eq(other: HttpMockRegex): bool;
    fn order(other: HttpMockRegex): std.math.Order;
}

export class KeyValuePair {
    key: []u8,
    value: []u8,
    fn init(alloc: std.mem.Allocator, k: &[]u8, v: &[]u8): !KeyValuePair;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !KeyValuePair;
    fn eq(other: KeyValuePair): bool;
}

export class KeyValuePatternPair {
    key: HttpMockRegex,
    value: HttpMockRegex,
    fn init(alloc: std.mem.Allocator, k_pat: &[]u8, v_pat: &[]u8): !KeyValuePatternPair;
    fn deinit(_: auto);
    fn clone(alloc: std.mem.Allocator): !KeyValuePatternPair;
}

export class KeyValuePatternCountTriple {
    key: HttpMockRegex,
    value: HttpMockRegex,
    count: usize,
    fn init(alloc: std.mem.Allocator, k_pat: &[]u8, v_pat: &[]u8, count: usize): !KeyValuePatternCountTriple;
    fn deinit(_: auto);
    fn clone(alloc: std.mem.Allocator): !KeyValuePatternCountTriple;
}

export class RequestUri {
    scheme: ([]u8)?,
    host: ([]u8)?,
    port: u16?,
    path: []u8,
    query: ([]u8)?,
    fn initPath(alloc: std.mem.Allocator, path: &[]u8): !RequestUri;
    fn parse(alloc: std.mem.Allocator, raw: &[]u8): !RequestUri;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !RequestUri;
    fn formatOriginForm(alloc: std.mem.Allocator): ![]u8;
    fn formatAbsoluteForm(alloc: std.mem.Allocator): ![]u8;
}

export class HttpMockRequest {
    uri: RequestUri,
    method: []u8,
    headers: std.ArrayListUnmanaged(KeyValuePair),
    body: HttpMockBytes,
    fn init(alloc: std.mem.Allocator, method_str: &[]u8, raw_uri: &[]u8): !HttpMockRequest;
    fn new(alloc: std.mem.Allocator, method: Method, raw_uri: &[]u8): !HttpMockRequest;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !HttpMockRequest;
    fn withHeader(_: auto, alloc: std.mem.Allocator, name: &[]u8, value: &[]u8): !void;
    fn setBody(_: auto, alloc: std.mem.Allocator, data: &[]u8): !void;
    fn setScheme(_: auto, alloc: std.mem.Allocator, scheme_val: &[]u8): !void;
    fn setHost(_: auto, alloc: std.mem.Allocator, host_val: &[]u8): !void;
    fn setPort(_: auto, port_val: u16);
    fn scheme(): (&[]u8)?;
    fn host(): (&[]u8)?;
    fn port(): u16?;
    fn methodStr(): &[]u8;
    fn path(): &[]u8;
    fn queryStr(): (&[]u8)?;
    fn bodyBytes(): &[]u8;
    fn headerValue(name: &[]u8): (&[]u8)?;
    fn queryParams(alloc: std.mem.Allocator): !std.ArrayListUnmanaged(KeyValuePair);
    fn formUrlencodedTuples(alloc: std.mem.Allocator): !std.ArrayListUnmanaged(KeyValuePair);
    fn cookies(alloc: std.mem.Allocator): !std.ArrayListUnmanaged(KeyValuePair);
}

export fn percentDecodeComponent(alloc: std.mem.Allocator, input: &[]u8, plus_as_space: bool): ![]u8;
export fn parseFormUrlencodedInto(alloc: std.mem.Allocator, raw: &[]u8, out: &mut std.ArrayListUnmanaged(KeyValuePair)): !void;
export fn parseCookieHeaderInto(alloc: std.mem.Allocator, raw: &[]u8, out: &mut std.ArrayListUnmanaged(KeyValuePair)): !void;
export fn trimAsciiSpaces(s: &[]u8): &[]u8;
export class HttpMockResponse {
    status: u16,
    headers: std.ArrayListUnmanaged(KeyValuePair),
    body: HttpMockBytes,
    fn ok(): HttpMockResponse;
    fn builder(alloc: std.mem.Allocator): HttpMockResponseBuilder;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !HttpMockResponse;
    fn statusCode(): u16;
    fn bodyBytes(): &[]u8;
    fn headerValue(name: &[]u8): (&[]u8)?;
}

export class HttpMockResponseBuilder {
    alloc: std.mem.Allocator,
    resp: HttpMockResponse,
    fn init(alloc: std.mem.Allocator): HttpMockResponseBuilder;
    fn deinit(_: auto);
    fn status(_: auto, code: u16): &mut HttpMockResponseBuilder;
    fn header(_: auto, name: &[]u8, value: &[]u8): !&mut HttpMockResponseBuilder;
    fn body(_: auto, data: &[]u8): !&mut HttpMockResponseBuilder;
    fn contentType(_: auto, mime: &[]u8): !&mut HttpMockResponseBuilder;
    fn build(_: auto): HttpMockResponse;
}

export fn evalRequestPredicate(pred: RequestPredicateFn, req: &HttpMockRequest): bool;
export class MockServerHttpResponse {
    status: u16?,
    headers: std.ArrayListUnmanaged(KeyValuePair),
    body: HttpMockBytes?,
    delay_ms: u64?,
    respond_with: ResponseCallbackFn?,
    fn init(): MockServerHttpResponse;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !MockServerHttpResponse;
    fn effectiveStatus(): u16;
    fn toHttpMockResponse(alloc: std.mem.Allocator, req: (&HttpMockRequest)?): !HttpMockResponse;
}

export class ErrorResponse {
    message: []u8,
    fn init(alloc: std.mem.Allocator, msg: &[]u8): !ErrorResponse;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export fn statusReasonPhrase(code: u16): &[]u8;
export enum JsonTag {
    Null,
    Bool,
    Int,
    Float,
    String,
    Array,
    Object
}

export class JsonField {
    key: []u8,
    value: JsonValue,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !JsonField;
}

export class JsonValue {
    tag: JsonTag,
    bool_val: bool,
    int_val: i64,
    float_val: f64,
    str_val: []u8,
    arr_val: std.ArrayListUnmanaged(JsonValue),
    obj_val: std.ArrayListUnmanaged(JsonField),
    fn makeNull(): JsonValue;
    fn makeBool(b: bool): JsonValue;
    fn makeInt(n: i64): JsonValue;
    fn makeFloat(f: f64): JsonValue;
    fn makeString(alloc: std.mem.Allocator, s: &[]u8): !JsonValue;
    fn makeArray(): JsonValue;
    fn makeObject(): JsonValue;
    fn parse(alloc: std.mem.Allocator, src: &[]u8): !JsonValue;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !JsonValue;
    fn objectGet(key: &[]u8): (&JsonValue)?;
    fn objectPut(_: auto, alloc: std.mem.Allocator, key: &[]u8, val: JsonValue): !void;
    fn arrayPush(_: auto, alloc: std.mem.Allocator, val: JsonValue): !void;
    fn equals(other: &JsonValue): bool;
    fn isIncludedIn(actual: &JsonValue): bool;
    fn stringify(alloc: std.mem.Allocator): ![]u8;
    fn stringifyPretty(alloc: std.mem.Allocator): ![]u8;
    fn writeInto(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), pretty: bool, indent: usize): !void;
}

export fn writeJsonEscapedString(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), s: &[]u8): !void;
export fn titleCase(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
export fn isNoneOrEmpty(opt: (&[]u8)?): bool;
export fn getTestResourceFilePath(alloc: std.mem.Allocator, relative_path: &[]u8): ![]u8;
export class ServerSlotPool {
    alloc: std.mem.Allocator,
    available: std.ArrayListUnmanaged(usize),
    next_id: usize,
    max_size: usize,
    fn init(alloc: std.mem.Allocator, max_size: usize): ServerSlotPool;
    fn deinit(_: auto);
    fn acquire(_: auto): !usize;
    fn release(_: auto, slot_id: usize): !void;
    fn availableCount(): usize;
    fn totalCreated(): usize;
}

export fn serializeHttp1Request(alloc: std.mem.Allocator, req: &HttpMockRequest): ![]u8;
export fn parseHttp1Request(alloc: std.mem.Allocator, raw: &[]u8): !HttpMockRequest;
export fn serializeHttp1Response(alloc: std.mem.Allocator, resp: &HttpMockResponse): ![]u8;
export fn parseHttp1Response(alloc: std.mem.Allocator, raw: &[]u8): !HttpMockResponse;
export class RequestRequirements {
    scheme: ([]u8)?,
    scheme_not: ([]u8)?,
    host: ([]u8)?,
    host_not: std.ArrayListUnmanaged([]u8),
    host_contains: std.ArrayListUnmanaged([]u8),
    host_excludes: std.ArrayListUnmanaged([]u8),
    host_prefix: std.ArrayListUnmanaged([]u8),
    host_suffix: std.ArrayListUnmanaged([]u8),
    host_prefix_not: std.ArrayListUnmanaged([]u8),
    host_suffix_not: std.ArrayListUnmanaged([]u8),
    host_matches: std.ArrayListUnmanaged(HttpMockRegex),
    port: u16?,
    port_not: std.ArrayListUnmanaged(u16),
    method: ([]u8)?,
    method_not: std.ArrayListUnmanaged([]u8),
    path: ([]u8)?,
    path_not: std.ArrayListUnmanaged([]u8),
    path_includes: std.ArrayListUnmanaged([]u8),
    path_excludes: std.ArrayListUnmanaged([]u8),
    path_prefix: std.ArrayListUnmanaged([]u8),
    path_suffix: std.ArrayListUnmanaged([]u8),
    path_prefix_not: std.ArrayListUnmanaged([]u8),
    path_suffix_not: std.ArrayListUnmanaged([]u8),
    path_matches: std.ArrayListUnmanaged(HttpMockRegex),
    query_param: std.ArrayListUnmanaged(KeyValuePair),
    query_param_not: std.ArrayListUnmanaged(KeyValuePair),
    query_param_exists: std.ArrayListUnmanaged([]u8),
    query_param_missing: std.ArrayListUnmanaged([]u8),
    query_param_includes: std.ArrayListUnmanaged(KeyValuePair),
    query_param_excludes: std.ArrayListUnmanaged(KeyValuePair),
    query_param_prefix: std.ArrayListUnmanaged(KeyValuePair),
    query_param_suffix: std.ArrayListUnmanaged(KeyValuePair),
    query_param_prefix_not: std.ArrayListUnmanaged(KeyValuePair),
    query_param_suffix_not: std.ArrayListUnmanaged(KeyValuePair),
    query_param_matches: std.ArrayListUnmanaged(KeyValuePatternPair),
    query_param_count: std.ArrayListUnmanaged(KeyValuePatternCountTriple),
    header: std.ArrayListUnmanaged(KeyValuePair),
    header_not: std.ArrayListUnmanaged(KeyValuePair),
    header_exists: std.ArrayListUnmanaged([]u8),
    header_missing: std.ArrayListUnmanaged([]u8),
    header_includes: std.ArrayListUnmanaged(KeyValuePair),
    header_excludes: std.ArrayListUnmanaged(KeyValuePair),
    header_prefix: std.ArrayListUnmanaged(KeyValuePair),
    header_suffix: std.ArrayListUnmanaged(KeyValuePair),
    header_prefix_not: std.ArrayListUnmanaged(KeyValuePair),
    header_suffix_not: std.ArrayListUnmanaged(KeyValuePair),
    header_matches: std.ArrayListUnmanaged(KeyValuePatternPair),
    header_count: std.ArrayListUnmanaged(KeyValuePatternCountTriple),
    cookie: std.ArrayListUnmanaged(KeyValuePair),
    cookie_not: std.ArrayListUnmanaged(KeyValuePair),
    cookie_exists: std.ArrayListUnmanaged([]u8),
    cookie_missing: std.ArrayListUnmanaged([]u8),
    cookie_includes: std.ArrayListUnmanaged(KeyValuePair),
    cookie_excludes: std.ArrayListUnmanaged(KeyValuePair),
    cookie_prefix: std.ArrayListUnmanaged(KeyValuePair),
    cookie_suffix: std.ArrayListUnmanaged(KeyValuePair),
    cookie_prefix_not: std.ArrayListUnmanaged(KeyValuePair),
    cookie_suffix_not: std.ArrayListUnmanaged(KeyValuePair),
    cookie_matches: std.ArrayListUnmanaged(KeyValuePatternPair),
    cookie_count: std.ArrayListUnmanaged(KeyValuePatternCountTriple),
    body: HttpMockBytes?,
    body_not: std.ArrayListUnmanaged(HttpMockBytes),
    body_includes: std.ArrayListUnmanaged(HttpMockBytes),
    body_excludes: std.ArrayListUnmanaged(HttpMockBytes),
    body_prefix: std.ArrayListUnmanaged(HttpMockBytes),
    body_suffix: std.ArrayListUnmanaged(HttpMockBytes),
    body_prefix_not: std.ArrayListUnmanaged(HttpMockBytes),
    body_suffix_not: std.ArrayListUnmanaged(HttpMockBytes),
    body_matches: std.ArrayListUnmanaged(HttpMockRegex),
    json_body: JsonValue?,
    json_body_not: JsonValue?,
    json_body_includes: std.ArrayListUnmanaged(JsonValue),
    json_body_excludes: std.ArrayListUnmanaged(JsonValue),
    form_urlencoded_tuple: std.ArrayListUnmanaged(KeyValuePair),
    form_urlencoded_tuple_not: std.ArrayListUnmanaged(KeyValuePair),
    form_urlencoded_tuple_exists: std.ArrayListUnmanaged([]u8),
    form_urlencoded_tuple_missing: std.ArrayListUnmanaged([]u8),
    form_urlencoded_tuple_includes: std.ArrayListUnmanaged(KeyValuePair),
    form_urlencoded_tuple_excludes: std.ArrayListUnmanaged(KeyValuePair),
    form_urlencoded_tuple_prefix: std.ArrayListUnmanaged(KeyValuePair),
    form_urlencoded_tuple_suffix: std.ArrayListUnmanaged(KeyValuePair),
    form_urlencoded_tuple_prefix_not: std.ArrayListUnmanaged(KeyValuePair),
    form_urlencoded_tuple_suffix_not: std.ArrayListUnmanaged(KeyValuePair),
    form_urlencoded_tuple_matches: std.ArrayListUnmanaged(KeyValuePatternPair),
    form_urlencoded_tuple_count: std.ArrayListUnmanaged(KeyValuePatternCountTriple),
    is_true: std.ArrayListUnmanaged(RequestPredicateFn),
    is_false: std.ArrayListUnmanaged(RequestPredicateFn),
    fn init(): RequestRequirements;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !RequestRequirements;
    fn isEmpty(): bool;
}

export class UpToNTimesConfig {
    up_to_n_times: usize,
}

export class MockDefinition {
    request: RequestRequirements,
    response: MockServerHttpResponse,
    up_to_n_times: usize?,
    fn init(): MockDefinition;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !MockDefinition;
}

export class ActiveMock {
    id: usize,
    call_counter: usize,
    definition: MockDefinition,
    is_static: bool,
    up_to_n_times: usize?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !ActiveMock;
    fn isExhausted(): bool;
}

export class ForwardingRuleConfig {
    target_base_url: []u8,
    request_requirements: RequestRequirements,
    request_header: std.ArrayListUnmanaged(KeyValuePair),
    fn init(alloc: std.mem.Allocator, target_base_url: &[]u8): !ForwardingRuleConfig;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !ForwardingRuleConfig;
}

export class ActiveForwardingRule {
    id: usize,
    config: ForwardingRuleConfig,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !ActiveForwardingRule;
}

export class ProxyRuleConfig {
    request_requirements: RequestRequirements,
    request_header: std.ArrayListUnmanaged(KeyValuePair),
    fn init(): ProxyRuleConfig;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !ProxyRuleConfig;
}

export class ActiveProxyRule {
    id: usize,
    config: ProxyRuleConfig,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !ActiveProxyRule;
}

export class RecordingRuleConfig {
    request_requirements: RequestRequirements,
    record_headers: std.ArrayListUnmanaged([]u8),
    record_response_delays: bool,
    fn init(): RecordingRuleConfig;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !RecordingRuleConfig;
}

export class ActiveRecording {
    id: usize,
    config: RecordingRuleConfig,
    mocks: std.ArrayListUnmanaged(MockDefinition),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !ActiveRecording;
}

export enum DiffKind {
    Same,
    Add,
    Rem
}

export class Diff {
    kind: DiffKind,
    text: []u8,
    fn init(alloc: std.mem.Allocator, kind: DiffKind, text: &[]u8): !Diff;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !Diff;
}

export enum Tokenizer {
    Line,
    Word,
    Character
}

export class DiffResult {
    differences: std.ArrayListUnmanaged(Diff),
    distance: f32,
    tokenizer: Tokenizer,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !DiffResult;
}

export enum KeyValueOperator {
    Equals,
    NotEquals,
    Contains,
    NotContains,
    Prefix,
    NotPrefix,
    Suffix,
    NotSuffix,
    Matches,
    Any
}

export enum MatchingStrategy {
    Required,
    Forbidden,
    ExactCount
}

export class KeyValueComparisonKeyValuePair {
    key: []u8,
    value: ([]u8)?,
    fn init(alloc: std.mem.Allocator, k: &[]u8, v: (&[]u8)?): !KeyValueComparisonKeyValuePair;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !KeyValueComparisonKeyValuePair;
}

export class KeyValueComparisonAttribute {
    operator: []u8,
    expected: []u8,
    actual: ([]u8)?,
    fn init(alloc: std.mem.Allocator, op: &[]u8, expected: &[]u8, actual: (&[]u8)?): !KeyValueComparisonAttribute;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !KeyValueComparisonAttribute;
}

export class KeyValueComparison {
    key: KeyValueComparisonAttribute?,
    value: KeyValueComparisonAttribute?,
    expected_count: usize?,
    actual_count: usize?,
    all: std.ArrayListUnmanaged(KeyValueComparisonKeyValuePair),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !KeyValueComparison;
}

export class FunctionComparison {
    index: usize,
}

export class SingleValueComparison {
    operator: []u8,
    expected: []u8,
    actual: []u8,
    fn init(alloc: std.mem.Allocator, op: &[]u8, expected: &[]u8, actual: &[]u8): !SingleValueComparison;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !SingleValueComparison;
}

export class Mismatch {
    entity: []u8,
    matcher_method: []u8,
    comparison: SingleValueComparison?,
    key_value_comparison: KeyValueComparison?,
    function_comparison: FunctionComparison?,
    matching_strategy: MatchingStrategy?,
    best_match: bool,
    diff: DiffResult?,
    fn init(alloc: std.mem.Allocator, entity: &[]u8, matcher_method: &[]u8): !Mismatch;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !Mismatch;
}

export class ClosestMatch {
    request_index: usize,
    mismatches: std.ArrayListUnmanaged(Mismatch),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !ClosestMatch;
}

export class NameValueStringPair {
    name: []u8,
    value: []u8,
    fn init(alloc: std.mem.Allocator, name: &[]u8, value: &[]u8): !NameValueStringPair;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class NameValuePatternPair {
    name: []u8,
    value: []u8,
    fn init(alloc: std.mem.Allocator, name: &[]u8, value: &[]u8): !NameValuePatternPair;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class StaticKeyValuePatternCountTriple {
    name: []u8,
    value: []u8,
    count: usize,
    fn init(alloc: std.mem.Allocator, name: &[]u8, value: &[]u8, count: usize): !StaticKeyValuePatternCountTriple;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class StaticRequestRequirements {
    scheme: ([]u8)?,
    scheme_not: ([]u8)?,
    host: ([]u8)?,
    host_not: std.ArrayListUnmanaged([]u8),
    host_contains: std.ArrayListUnmanaged([]u8),
    host_excludes: std.ArrayListUnmanaged([]u8),
    host_prefix: std.ArrayListUnmanaged([]u8),
    host_suffix: std.ArrayListUnmanaged([]u8),
    host_prefix_not: std.ArrayListUnmanaged([]u8),
    host_suffix_not: std.ArrayListUnmanaged([]u8),
    host_matches: std.ArrayListUnmanaged([]u8),
    port: u16?,
    port_not: std.ArrayListUnmanaged(u16),
    method: ([]u8)?,
    method_not: std.ArrayListUnmanaged([]u8),
    path: ([]u8)?,
    path_not: std.ArrayListUnmanaged([]u8),
    path_includes: std.ArrayListUnmanaged([]u8),
    path_excludes: std.ArrayListUnmanaged([]u8),
    path_prefix: std.ArrayListUnmanaged([]u8),
    path_suffix: std.ArrayListUnmanaged([]u8),
    path_prefix_not: std.ArrayListUnmanaged([]u8),
    path_suffix_not: std.ArrayListUnmanaged([]u8),
    path_matches: std.ArrayListUnmanaged([]u8),
    query_param: std.ArrayListUnmanaged(NameValueStringPair),
    query_param_not: std.ArrayListUnmanaged(NameValueStringPair),
    query_param_exists: std.ArrayListUnmanaged([]u8),
    query_param_missing: std.ArrayListUnmanaged([]u8),
    query_param_includes: std.ArrayListUnmanaged(NameValueStringPair),
    query_param_excludes: std.ArrayListUnmanaged(NameValueStringPair),
    query_param_prefix: std.ArrayListUnmanaged(NameValueStringPair),
    query_param_suffix: std.ArrayListUnmanaged(NameValueStringPair),
    query_param_prefix_not: std.ArrayListUnmanaged(NameValueStringPair),
    query_param_suffix_not: std.ArrayListUnmanaged(NameValueStringPair),
    query_param_matches: std.ArrayListUnmanaged(NameValuePatternPair),
    query_param_count: std.ArrayListUnmanaged(StaticKeyValuePatternCountTriple),
    header: std.ArrayListUnmanaged(NameValueStringPair),
    header_not: std.ArrayListUnmanaged(NameValueStringPair),
    header_exists: std.ArrayListUnmanaged([]u8),
    header_missing: std.ArrayListUnmanaged([]u8),
    header_includes: std.ArrayListUnmanaged(NameValueStringPair),
    header_excludes: std.ArrayListUnmanaged(NameValueStringPair),
    header_prefix: std.ArrayListUnmanaged(NameValueStringPair),
    header_suffix: std.ArrayListUnmanaged(NameValueStringPair),
    header_prefix_not: std.ArrayListUnmanaged(NameValueStringPair),
    header_suffix_not: std.ArrayListUnmanaged(NameValueStringPair),
    header_matches: std.ArrayListUnmanaged(NameValuePatternPair),
    header_count: std.ArrayListUnmanaged(StaticKeyValuePatternCountTriple),
    cookie: std.ArrayListUnmanaged(NameValueStringPair),
    cookie_not: std.ArrayListUnmanaged(NameValueStringPair),
    cookie_exists: std.ArrayListUnmanaged([]u8),
    cookie_missing: std.ArrayListUnmanaged([]u8),
    cookie_includes: std.ArrayListUnmanaged(NameValueStringPair),
    cookie_excludes: std.ArrayListUnmanaged(NameValueStringPair),
    cookie_prefix: std.ArrayListUnmanaged(NameValueStringPair),
    cookie_suffix: std.ArrayListUnmanaged(NameValueStringPair),
    cookie_prefix_not: std.ArrayListUnmanaged(NameValueStringPair),
    cookie_suffix_not: std.ArrayListUnmanaged(NameValueStringPair),
    cookie_matches: std.ArrayListUnmanaged(NameValuePatternPair),
    cookie_count: std.ArrayListUnmanaged(StaticKeyValuePatternCountTriple),
    body: ([]u8)?,
    body_base64: ([]u8)?,
    body_not: std.ArrayListUnmanaged([]u8),
    body_includes: std.ArrayListUnmanaged([]u8),
    body_excludes: std.ArrayListUnmanaged([]u8),
    body_prefix: std.ArrayListUnmanaged([]u8),
    body_suffix: std.ArrayListUnmanaged([]u8),
    body_prefix_not: std.ArrayListUnmanaged([]u8),
    body_suffix_not: std.ArrayListUnmanaged([]u8),
    body_matches: std.ArrayListUnmanaged([]u8),
    json_body: JsonValue?,
    json_body_not: JsonValue?,
    json_body_includes: std.ArrayListUnmanaged(JsonValue),
    json_body_excludes: std.ArrayListUnmanaged(JsonValue),
    form_urlencoded_tuple: std.ArrayListUnmanaged(NameValueStringPair),
    form_urlencoded_tuple_not: std.ArrayListUnmanaged(NameValueStringPair),
    form_urlencoded_tuple_exists: std.ArrayListUnmanaged([]u8),
    form_urlencoded_tuple_missing: std.ArrayListUnmanaged([]u8),
    form_urlencoded_tuple_includes: std.ArrayListUnmanaged(NameValueStringPair),
    form_urlencoded_tuple_excludes: std.ArrayListUnmanaged(NameValueStringPair),
    form_urlencoded_tuple_prefix: std.ArrayListUnmanaged(NameValueStringPair),
    form_urlencoded_tuple_suffix: std.ArrayListUnmanaged(NameValueStringPair),
    form_urlencoded_tuple_prefix_not: std.ArrayListUnmanaged(NameValueStringPair),
    form_urlencoded_tuple_suffix_not: std.ArrayListUnmanaged(NameValueStringPair),
    form_urlencoded_tuple_matches: std.ArrayListUnmanaged(NameValuePatternPair),
    form_urlencoded_tuple_count: std.ArrayListUnmanaged(StaticKeyValuePatternCountTriple),
    fn init(): StaticRequestRequirements;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class StaticHTTPResponse {
    status: u16?,
    header: std.ArrayListUnmanaged(NameValueStringPair),
    body: ([]u8)?,
    body_base64: ([]u8)?,
    body_file: ([]u8)?,
    delay_ms: u64?,
    fn init(): StaticHTTPResponse;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class StaticMockDefinition {
    when: StaticRequestRequirements,
    then: StaticHTTPResponse,
    up_to_n_times: usize?,
    fn init(): StaticMockDefinition;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn toMockDefinition(alloc: std.mem.Allocator): !MockDefinition;
    fn fromMockDefinition(alloc: std.mem.Allocator, def: &MockDefinition): !StaticMockDefinition;
    fn toYaml(alloc: std.mem.Allocator): ![]u8;
}

export fn parseStaticMocksYaml(alloc: std.mem.Allocator, yaml_content: &[]u8): !std.ArrayListUnmanaged(StaticMockDefinition);
export fn encodeBase64Alloc(alloc: std.mem.Allocator, data: &[]u8): ![]u8;
export fn decodeBase64Alloc(alloc: std.mem.Allocator, encoded: &[]u8): ![]u8;
export fn serializeStaticMockFullYaml(alloc: std.mem.Allocator, sd: &StaticMockDefinition): ![]u8;
export fn staticMockToJson(alloc: std.mem.Allocator, sd: &StaticMockDefinition): ![]u8;
export fn staticMockFromJson(alloc: std.mem.Allocator, json_str: &[]u8): !StaticMockDefinition;
export fn stringHasPrefix(case_sensitive: bool, negated: bool, expected: (&[]u8)?, actual: (&[]u8)?): bool;
export fn distanceForPrefix(alloc: std.mem.Allocator, case_sensitive: bool, negated: bool, expected: (&[]u8)?, actual: (&[]u8)?): !usize;
export fn stringHasSuffix(case_sensitive: bool, negated: bool, expected: (&[]u8)?, actual: (&[]u8)?): bool;
export fn distanceForSuffix(alloc: std.mem.Allocator, case_sensitive: bool, negated: bool, expected: (&[]u8)?, actual: (&[]u8)?): !usize;
export fn stringIncludes(case_sensitive: bool, negated: bool, expected: (&[]u8)?, actual: (&[]u8)?): bool;
export fn distanceForSubstring(case_sensitive: bool, negated: bool, expected: (&[]u8)?, actual: (&[]u8)?): usize;
export fn longestCommonSubstring(case_sensitive: bool, s1: &[]u8, s2: &[]u8): usize;
export fn stringEquals(case_sensitive: bool, negated: bool, expected: (&[]u8)?, actual: (&[]u8)?): bool;
export fn hostnameEquals(negated: bool, expected: (&[]u8)?, actual: (&[]u8)?): bool;
export fn stringDistance(alloc: std.mem.Allocator, case_sensitive: bool, expected: (&[]u8)?, actual: (&[]u8)?): !usize;
export fn levenshteinDistance(alloc: std.mem.Allocator, case_sensitive: bool, s1: &[]u8, s2: &[]u8): !usize;
export fn leadingWindow(text: &[]u8, max_bytes: usize): &[]u8;
export fn u16Equals(negated: bool, expected: u16?, actual: u16?): bool;
export fn u16Distance(expected: u16?, actual: u16?): usize;
export fn bytesEquals(negated: bool, expected: (&HttpMockBytes)?, actual: (&HttpMockBytes)?): bool;
export fn bytesIncludes(negated: bool, expected: (&HttpMockBytes)?, actual: (&HttpMockBytes)?): bool;
export fn bytesHasPrefix(negated: bool, expected: (&HttpMockBytes)?, actual: (&HttpMockBytes)?): bool;
export fn bytesHasSuffix(negated: bool, expected: (&HttpMockBytes)?, actual: (&HttpMockBytes)?): bool;
export fn bytesDistance(alloc: std.mem.Allocator, expected: &[]u8, actual: &[]u8): !usize;
export fn bytesAffixDistance(alloc: std.mem.Allocator, is_prefix: bool, negated: bool, expected: &[]u8, actual: &[]u8): !usize;
export fn regexUnmatchedLength(text: &[]u8, re: &HttpMockRegex): usize;
export fn stringMatchesRegex(negated: bool, expected: (&HttpMockRegex)?, actual: (&[]u8)?): bool;
export fn regexStringDistance(expected: (&HttpMockRegex)?, actual: (&[]u8)?): usize;
export fn diffStr(alloc: std.mem.Allocator, base: &[]u8, edit: &[]u8, tokenizer: Tokenizer): !DiffResult;
export class ComparatorMeta {
    name: &[]u8,
    case_sensitive: bool,
    negated: bool,
}

export class StringEqualsComparator {
    case_sensitive: bool,
    negated: bool,
    fn init(case_sensitive: bool, negated: bool): StringEqualsComparator;
    fn name(): &[]u8;
    fn matches(expected: (&[]u8)?, actual: (&[]u8)?): bool;
    fn distance(alloc: std.mem.Allocator, expected: (&[]u8)?, actual: (&[]u8)?): !usize;
}

export class StringIncludesComparator {
    case_sensitive: bool,
    negated: bool,
    fn init(case_sensitive: bool, negated: bool): StringIncludesComparator;
    fn name(): &[]u8;
    fn matches(expected: (&[]u8)?, actual: (&[]u8)?): bool;
    fn distance(expected: (&[]u8)?, actual: (&[]u8)?): usize;
}

export class StringPrefixComparator {
    case_sensitive: bool,
    negated: bool,
    fn init(case_sensitive: bool, negated: bool): StringPrefixComparator;
    fn name(): &[]u8;
    fn matches(expected: (&[]u8)?, actual: (&[]u8)?): bool;
    fn distance(alloc: std.mem.Allocator, expected: (&[]u8)?, actual: (&[]u8)?): !usize;
}

export class StringSuffixComparator {
    case_sensitive: bool,
    negated: bool,
    fn init(case_sensitive: bool, negated: bool): StringSuffixComparator;
    fn name(): &[]u8;
    fn matches(expected: (&[]u8)?, actual: (&[]u8)?): bool;
    fn distance(alloc: std.mem.Allocator, expected: (&[]u8)?, actual: (&[]u8)?): !usize;
}

export class HostEqualsComparator {
    negated: bool,
    fn init(negated: bool): HostEqualsComparator;
    fn name(): &[]u8;
    fn matches(expected: (&[]u8)?, actual: (&[]u8)?): bool;
    fn distance(alloc: std.mem.Allocator, expected: (&[]u8)?, actual: (&[]u8)?): !usize;
}

export class StringMatchesComparator {
    negated: bool,
    fn init(negated: bool): StringMatchesComparator;
    fn name(): &[]u8;
    fn matches(expected: (&HttpMockRegex)?, actual: (&[]u8)?): bool;
    fn distance(expected: (&HttpMockRegex)?, actual: (&[]u8)?): usize;
}

export class U16EqualsComparator {
    negated: bool,
    fn init(negated: bool): U16EqualsComparator;
    fn name(): &[]u8;
    fn matches(expected: u16?, actual: u16?): bool;
    fn distance(expected: u16?, actual: u16?): usize;
}

export class BytesEqualsComparator {
    negated: bool,
    fn init(negated: bool): BytesEqualsComparator;
    fn name(): &[]u8;
    fn matches(expected: (&HttpMockBytes)?, actual: (&HttpMockBytes)?): bool;
    fn distance(alloc: std.mem.Allocator, expected: (&HttpMockBytes)?, actual: (&HttpMockBytes)?): !usize;
}

export class BytesIncludesComparator {
    negated: bool,
    fn init(negated: bool): BytesIncludesComparator;
    fn name(): &[]u8;
    fn matches(expected: (&HttpMockBytes)?, actual: (&HttpMockBytes)?): bool;
    fn distance(expected: (&HttpMockBytes)?, actual: (&HttpMockBytes)?): usize;
}

export class BytesPrefixComparator {
    negated: bool,
    fn init(negated: bool): BytesPrefixComparator;
    fn name(): &[]u8;
    fn matches(expected: (&HttpMockBytes)?, actual: (&HttpMockBytes)?): bool;
    fn distance(alloc: std.mem.Allocator, expected: (&HttpMockBytes)?, actual: (&HttpMockBytes)?): !usize;
}

export class BytesSuffixComparator {
    negated: bool,
    fn init(negated: bool): BytesSuffixComparator;
    fn name(): &[]u8;
    fn matches(expected: (&HttpMockBytes)?, actual: (&HttpMockBytes)?): bool;
    fn distance(alloc: std.mem.Allocator, expected: (&HttpMockBytes)?, actual: (&HttpMockBytes)?): !usize;
}

export class BytesMatchesComparator {
    negated: bool,
    fn init(negated: bool): BytesMatchesComparator;
    fn name(): &[]u8;
    fn matches(expected: (&HttpMockRegex)?, actual: (&HttpMockBytes)?): bool;
    fn distance(expected: (&HttpMockRegex)?, actual: (&HttpMockBytes)?): usize;
}

export class JsonEqualsComparator {
    negated: bool,
    fn init(negated: bool): JsonEqualsComparator;
    fn name(): &[]u8;
    fn matches(expected: (&JsonValue)?, actual: (&JsonValue)?): bool;
    fn distance(alloc: std.mem.Allocator, expected: (&JsonValue)?, actual: (&JsonValue)?): !usize;
}

export class JsonIncludesComparator {
    negated: bool,
    fn init(negated: bool): JsonIncludesComparator;
    fn name(): &[]u8;
    fn matches(expected: (&JsonValue)?, actual: (&JsonValue)?): bool;
    fn distance(alloc: std.mem.Allocator, expected: (&JsonValue)?, actual: (&JsonValue)?): !usize;
}

export class AnyValueComparator {
    fn name(): &[]u8;
    fn matches(): bool;
    fn distance(): usize;
}

export class FunctionMatchesRequestComparator {
    negated: bool,
    fn init(negated: bool): FunctionMatchesRequestComparator;
    fn name(): &[]u8;
    fn matches(pred: RequestPredicateFn, req: &HttpMockRequest): bool;
    fn distance(pred: RequestPredicateFn, req: &HttpMockRequest): usize;
}

export class ExtractedKvList {
    items: std.ArrayListUnmanaged(KeyValuePair),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn len(): usize;
    fn slice(): &[]KeyValuePair;
}

export fn readRequestScheme(req: &HttpMockRequest): (&[]u8)?;
export fn readRequestHost(req: &HttpMockRequest): (&[]u8)?;
export fn readRequestPort(req: &HttpMockRequest): u16?;
export fn readRequestMethod(req: &HttpMockRequest): &[]u8;
export fn readRequestPath(req: &HttpMockRequest): &[]u8;
export fn readRequestBody(req: &HttpMockRequest): &HttpMockBytes;
export fn readRequestJsonBody(alloc: std.mem.Allocator, req: &HttpMockRequest): JsonValue?;
export fn readRequestHeaders(alloc: std.mem.Allocator, req: &HttpMockRequest): !ExtractedKvList;
export fn readRequestQueryParams(alloc: std.mem.Allocator, req: &HttpMockRequest): !ExtractedKvList;
export fn readRequestCookies(alloc: std.mem.Allocator, req: &HttpMockRequest): !ExtractedKvList;
export fn readRequestFormTuples(alloc: std.mem.Allocator, req: &HttpMockRequest): !ExtractedKvList;
export fn formatU16(alloc: std.mem.Allocator, v: u16?): ![]u8;
export fn formatOptStr(alloc: std.mem.Allocator, v: (&[]u8)?): ![]u8;
export fn formatBytesForMismatch(alloc: std.mem.Allocator, b: &HttpMockBytes): ![]u8;
export enum StringOp {
    Equals,
    NotEquals,
    HostEquals,
    HostNotEquals,
    Includes,
    Excludes,
    Prefix,
    PrefixNot,
    Suffix,
    SuffixNot
}

export enum BytesOp {
    Equals,
    NotEquals,
    Includes,
    Excludes,
    Prefix,
    PrefixNot,
    Suffix,
    SuffixNot
}

export fn evalStringOp(op: StringOp, case_sensitive: bool, expected: &[]u8, actual: (&[]u8)?): bool;
export fn distStringOp(alloc: std.mem.Allocator, op: StringOp, case_sensitive: bool, expected: &[]u8, actual: (&[]u8)?): !usize;
export fn matchSingleString(alloc: std.mem.Allocator, entity: &[]u8, matcher_method: &[]u8, op: StringOp, case_sensitive: bool, expected_opt: (&[]u8)?, actual: (&[]u8)?, with_diff: bool, tokenizer: Tokenizer, mismatches: (&mut std.ArrayListUnmanaged(Mismatch))?): !bool;
export fn matchStringList(alloc: std.mem.Allocator, entity: &[]u8, matcher_method: &[]u8, op: StringOp, case_sensitive: bool, expectations: &[][]u8, actual: (&[]u8)?, with_diff: bool, tokenizer: Tokenizer, mismatches: (&mut std.ArrayListUnmanaged(Mismatch))?): !bool;
export fn distStringList(alloc: std.mem.Allocator, op: StringOp, case_sensitive: bool, expectations: &[][]u8, actual: (&[]u8)?): !usize;
export fn matchRegexList(alloc: std.mem.Allocator, entity: &[]u8, matcher_method: &[]u8, expectations: &[]HttpMockRegex, actual: (&[]u8)?, mismatches: (&mut std.ArrayListUnmanaged(Mismatch))?): !bool;
export fn distRegexList(expectations: &[]HttpMockRegex, actual: (&[]u8)?): usize;
export fn matchSingleU16(alloc: std.mem.Allocator, entity: &[]u8, matcher_method: &[]u8, negated: bool, expected_opt: u16?, actual: u16?, mismatches: (&mut std.ArrayListUnmanaged(Mismatch))?): !bool;
export fn evalBytesOp(op: BytesOp, expected: &HttpMockBytes, actual: &HttpMockBytes): bool;
export fn distBytesOp(alloc: std.mem.Allocator, op: BytesOp, expected: &HttpMockBytes, actual: &HttpMockBytes): !usize;
export fn matchBytesExpectation(alloc: std.mem.Allocator, entity: &[]u8, matcher_method: &[]u8, op: BytesOp, expected: &HttpMockBytes, actual: &HttpMockBytes, with_diff: bool, mismatches: (&mut std.ArrayListUnmanaged(Mismatch))?): !bool;
export fn matchKvPairs(alloc: std.mem.Allocator, entity: &[]u8, matcher_method: &[]u8, key_case_sensitive: bool, val_op: StringOp, val_case_sensitive: bool, strategy: MatchingStrategy, expectations: &[]KeyValuePair, actual_pairs: &[]KeyValuePair, mismatches: (&mut std.ArrayListUnmanaged(Mismatch))?): !bool;
export fn distKvPairs(alloc: std.mem.Allocator, key_case_sensitive: bool, val_op: StringOp, val_case_sensitive: bool, strategy: MatchingStrategy, expectations: &[]KeyValuePair, actual_pairs: &[]KeyValuePair): !usize;
export fn matchKvKeyPresence(alloc: std.mem.Allocator, entity: &[]u8, matcher_method: &[]u8, key_case_sensitive: bool, must_exist: bool, expected_keys: &[][]u8, actual_pairs: &[]KeyValuePair, mismatches: (&mut std.ArrayListUnmanaged(Mismatch))?): !bool;
export fn distKvKeyPresence(alloc: std.mem.Allocator, key_case_sensitive: bool, must_exist: bool, expected_keys: &[][]u8, actual_pairs: &[]KeyValuePair): !usize;
export fn matchKvPatternPairs(alloc: std.mem.Allocator, entity: &[]u8, matcher_method: &[]u8, expectations: &[]KeyValuePatternPair, actual_pairs: &[]KeyValuePair, mismatches: (&mut std.ArrayListUnmanaged(Mismatch))?): !bool;
export fn distKvPatternPairs(expectations: &[]KeyValuePatternPair, actual_pairs: &[]KeyValuePair): usize;
export fn matchKvPatternCounts(alloc: std.mem.Allocator, entity: &[]u8, matcher_method: &[]u8, expectations: &[]KeyValuePatternCountTriple, actual_pairs: &[]KeyValuePair, mismatches: (&mut std.ArrayListUnmanaged(Mismatch))?): !bool;
export fn distKvPatternCounts(expectations: &[]KeyValuePatternCountTriple, actual_pairs: &[]KeyValuePair): usize;
export fn matchJsonExpectation(alloc: std.mem.Allocator, entity: &[]u8, matcher_method: &[]u8, partial: bool, negated: bool, expected: &JsonValue, actual: (&JsonValue)?, mismatches: (&mut std.ArrayListUnmanaged(Mismatch))?): !bool;
export fn matchPredicates(alloc: std.mem.Allocator, matcher_method: &[]u8, negated: bool, predicates: &[]RequestPredicateFn, req: &HttpMockRequest, mismatches: (&mut std.ArrayListUnmanaged(Mismatch))?): !bool;
export fn requestMatches(alloc: std.mem.Allocator, req: &HttpMockRequest, requirements: &RequestRequirements): !bool;
export fn getRequestMismatches(alloc: std.mem.Allocator, req: &HttpMockRequest, requirements: &RequestRequirements): !std.ArrayListUnmanaged(Mismatch);
export fn getRequestDistance(alloc: std.mem.Allocator, req: &HttpMockRequest, requirements: &RequestRequirements): !usize;
export class MockMatchResult {
    mock_id: usize,
    response: HttpMockResponse,
    delay_ms: u64?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ServerStats {
    active_mocks: usize,
    static_mocks: usize,
    recorded_history_len: usize,
    forwarding_rules: usize,
    proxy_rules: usize,
    active_recordings: usize,
}

export class HttpMockStateManager {
    alloc: std.mem.Allocator,
    mocks: std.ArrayListUnmanaged(ActiveMock),
    history: std.ArrayListUnmanaged(HttpMockRequest),
    forwarding_rules: std.ArrayListUnmanaged(ActiveForwardingRule),
    proxy_rules: std.ArrayListUnmanaged(ActiveProxyRule),
    recordings: std.ArrayListUnmanaged(ActiveRecording),
    next_mock_id: usize,
    next_forwarding_id: usize,
    next_proxy_id: usize,
    next_recording_id: usize,
    max_history_len: usize,
    fn init(alloc: std.mem.Allocator): HttpMockStateManager;
    fn deinit(_: auto);
    fn addMock(_: auto, definition: MockDefinition, is_static: bool): !usize;
    fn readMock(id: usize): ActiveMock?;
    fn getMockMut(_: auto, id: usize): (&mut ActiveMock)?;
    fn mockHits(id: usize): !usize;
    fn setMockUpToNTimes(_: auto, id: usize, count: usize): !void;
    fn deleteMock(_: auto, id: usize): bool;
    fn deleteAllMocks(_: auto);
    fn reset(_: auto);
    fn resetHistory(_: auto);
    fn recordHistory(_: auto, req: &HttpMockRequest): !void;
    fn matchRequest(_: auto, req: &HttpMockRequest): !MockMatchResult?;
    fn findClosestMatch(alloc: std.mem.Allocator, requirements: &RequestRequirements): !ClosestMatch?;
    fn verifyMock(alloc: std.mem.Allocator, id: usize): !ClosestMatch?;
    fn addForwardingRule(_: auto, config: ForwardingRuleConfig): !usize;
    fn deleteForwardingRule(_: auto, id: usize): bool;
    fn deleteAllForwardingRules(_: auto);
    fn matchForwardingRule(req: &HttpMockRequest): (&ActiveForwardingRule)?;
    fn addProxyRule(_: auto, config: ProxyRuleConfig): !usize;
    fn deleteProxyRule(_: auto, id: usize): bool;
    fn deleteAllProxyRules(_: auto);
    fn matchProxyRule(req: &HttpMockRequest): (&ActiveProxyRule)?;
    fn addRecordingRule(_: auto, config: RecordingRuleConfig): !usize;
    fn deleteRecordingRule(_: auto, id: usize): bool;
    fn deleteAllRecordings(_: auto);
    fn recordInteraction(_: auto, req: &HttpMockRequest, resp: &HttpMockResponse, elapsed_ms: u64?): !void;
    fn exportRecordingYaml(alloc: std.mem.Allocator, id: usize): ![]u8;
    fn recordingCount(id: usize): !usize;
    fn stats(): ServerStats;
}

export fn validateRequestRequirements(req: &RequestRequirements): !void;
export fn validateUpToNTimes(count: usize): !usize;
export fn buildRecordedMockDefinition(alloc: std.mem.Allocator, config: &RecordingRuleConfig, req: &HttpMockRequest, resp: &HttpMockResponse, elapsed_ms: u64?): !MockDefinition;
export fn serializeMockDefsToYaml(alloc: std.mem.Allocator, mocks: &[]MockDefinition): ![]u8;
export enum AdminRouteKind {
    NotAdmin,
    Ping,
    CreateMock,
    ReadMock,
    DeleteMock,
    DeleteAllMocks,
    DeleteHistory,
    VerifyMock,
    AddStaticMocks,
    DeleteForwardingRule,
    DeleteProxyRule,
    ExportRecording,
    DeleteRecording,
    ServerStats,
    UnknownAdminRoute
}

export class ParsedAdminRoute {
    kind: AdminRouteKind,
    id: usize?,
}

export fn invokeForwardTransport(f: ForwardTransportFn, alloc: std.mem.Allocator, target_url: &[]u8, req: &HttpMockRequest): HttpMockResponse ! AnyErr;
export class Handler {
    alloc: std.mem.Allocator,
    state: &mut HttpMockStateManager,
    forward_transport: ForwardTransportFn?,
    expose_admin_api: bool,
    fn init(alloc: std.mem.Allocator, state: &mut HttpMockStateManager): Handler;
    fn setForwardTransport(_: auto, transport: ForwardTransportFn);
    fn handle(_: auto, req: &HttpMockRequest): !HttpMockResponse;
    fn handleAdminRoute(_: auto, route: ParsedAdminRoute, req: &HttpMockRequest): !HttpMockResponse;
}

export fn matchAdminRoute(method: &[]u8, path: &[]u8): ParsedAdminRoute;
export fn loadStaticMocksFromYaml(alloc: std.mem.Allocator, yaml_content: &[]u8, state: &mut HttpMockStateManager): !usize;
export fn deserializeMockDefsFromYaml(alloc: std.mem.Allocator, yaml_content: &[]u8): !std.ArrayListUnmanaged(StaticMockDefinition);
export fn toOriginForm(alloc: std.mem.Allocator, req: &HttpMockRequest): ![]u8;
export fn toAbsoluteFormUri(alloc: std.mem.Allocator, req: &HttpMockRequest): ![]u8;
export fn buildForwardedTargetUrl(alloc: std.mem.Allocator, target_base_url: &[]u8, req: &HttpMockRequest): ![]u8;
export enum SanKind {
    DnsName,
    IpAddress
}

export class SanEntry {
    kind: SanKind,
    value: []u8,
    fn initDns(alloc: std.mem.Allocator, dns: &[]u8): !SanEntry;
    fn initIp(alloc: std.mem.Allocator, ip: &[]u8): !SanEntry;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !SanEntry;
    fn eq(other: SanEntry): bool;
}

export class CertCacheEntry {
    sni_host: []u8,
    subject_cn: []u8,
    serial_number: u64,
    sans: std.ArrayListUnmanaged(SanEntry),
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class GeneratingCertificateResolver {
    alloc: std.mem.Allocator,
    ca_cert_pem: []u8,
    ca_key_pem: []u8,
    extra_sans: std.ArrayListUnmanaged(SanEntry),
    cache: std.ArrayListUnmanaged(CertCacheEntry),
    next_serial: u64,
    fn init(alloc: std.mem.Allocator, ca_cert_pem: &[]u8, ca_key_pem: &[]u8): !GeneratingCertificateResolver;
    fn deinit(_: auto);
    fn addSanUnique(_: auto, entry: SanEntry): !void;
    fn resolveForSni(_: auto, sni_host: (&[]u8)?): !&CertCacheEntry;
    fn cachedCertCount(): usize;
}

export fn parseExtraSans(alloc: std.mem.Allocator, raw: &[]u8): !std.ArrayListUnmanaged(SanEntry);
export fn pushUniqueSan(alloc: std.mem.Allocator, target: &mut std.ArrayListUnmanaged(SanEntry), entry: SanEntry): !void;
export class MockServerHttpsConfig {
    ca_cert_pem: []u8,
    ca_key_pem: []u8,
    server_cert_pem: ([]u8)?,
    server_key_pem: ([]u8)?,
    require_client_cert: bool,
    extra_sans: std.ArrayListUnmanaged(SanEntry),
    fn init(): MockServerHttpsConfig;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !MockServerHttpsConfig;
}

export class HttpsConfigBuilder {
    alloc: std.mem.Allocator,
    cfg: MockServerHttpsConfig,
    fn init(alloc: std.mem.Allocator): HttpsConfigBuilder;
    fn deinit(_: auto);
    fn caCertPem(_: auto, pem: &[]u8): !&mut HttpsConfigBuilder;
    fn caKeyPem(_: auto, pem: &[]u8): !&mut HttpsConfigBuilder;
    fn serverCertAndKeyPem(_: auto, cert_pem: &[]u8, key_pem: &[]u8): !&mut HttpsConfigBuilder;
    fn requireClientCert(_: auto, required: bool): &mut HttpsConfigBuilder;
    fn addDnsSan(_: auto, dns: &[]u8): !&mut HttpsConfigBuilder;
    fn addIpSan(_: auto, ip: &[]u8): !&mut HttpsConfigBuilder;
    fn build(_: auto): MockServerHttpsConfig;
}

export class MockServerConfig {
    bind_host: []u8,
    port: u16,
    expose_admin_api: bool,
    max_history_len: usize,
    keep_alive: bool,
    https: MockServerHttpsConfig?,
    static_mocks_yaml: ([]u8)?,
    fn initDefault(alloc: std.mem.Allocator): !MockServerConfig;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isHttps(): bool;
    fn schemeStr(): &[]u8;
}

export class HttpMockServerBuilder {
    alloc: std.mem.Allocator,
    config: MockServerConfig,
    forward_transport: ForwardTransportFn?,
    fn init(alloc: std.mem.Allocator): !HttpMockServerBuilder;
    fn deinit(_: auto);
    fn host(_: auto, h: &[]u8): !&mut HttpMockServerBuilder;
    fn port(_: auto, p: u16): &mut HttpMockServerBuilder;
    fn exposeAdminApi(_: auto, expose: bool): &mut HttpMockServerBuilder;
    fn maxHistoryLen(_: auto, limit: usize): &mut HttpMockServerBuilder;
    fn httpsConfig(_: auto, cfg: MockServerHttpsConfig): &mut HttpMockServerBuilder;
    fn staticMocksYaml(_: auto, yaml: &[]u8): !&mut HttpMockServerBuilder;
    fn forwardTransport(_: auto, transport: ForwardTransportFn): &mut HttpMockServerBuilder;
    fn build(_: auto): !HttpMockServer;
}

export class HttpMockServer {
    alloc: std.mem.Allocator,
    config: MockServerConfig,
    state: HttpMockStateManager,
    cert_resolver: GeneratingCertificateResolver?,
    forward_transport: ForwardTransportFn?,
    assigned_port: u16,
    running: bool,
    fn initWithConfig(alloc: std.mem.Allocator, config: MockServerConfig, forward_transport: ForwardTransportFn?): !HttpMockServer;
    fn deinit(_: auto);
    fn host(): &[]u8;
    fn port(): u16;
    fn isHttps(): bool;
    fn address(alloc: std.mem.Allocator): ![]u8;
    fn baseUrl(alloc: std.mem.Allocator): ![]u8;
    fn url(alloc: std.mem.Allocator, path: &[]u8): ![]u8;
    fn handleRequest(_: auto, req: &HttpMockRequest): !HttpMockResponse;
    fn shutdown(_: auto);
}

export enum CliErrorKind {
    UnknownFlag,
    MissingValue,
    InvalidPort,
    InvalidNumber
}

export class StandaloneCliOptions {
    host: []u8,
    port: u16,
    expose: bool,
    static_mock_dir: ([]u8)?,
    disable_access_log: bool,
    enable_https: bool,
    ca_cert_path: ([]u8)?,
    ca_key_path: ([]u8)?,
    extra_sans: ([]u8)?,
    max_history_len: usize,
    show_help: bool,
    show_version: bool,
    fn initDefault(alloc: std.mem.Allocator): !StandaloneCliOptions;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn toServerConfig(alloc: std.mem.Allocator): !MockServerConfig;
}

export fn parseStandaloneCliArgs(alloc: std.mem.Allocator, args: &[]&[]u8): !StandaloneCliOptions;
export fn formatStandaloneHelp(): &[]u8;
export fn formatAccessLogLine(alloc: std.mem.Allocator, client_addr: &[]u8, req: &HttpMockRequest, resp: &HttpMockResponse, latency_ms: u64): ![]u8;
export fn formatAccessLogJson(alloc: std.mem.Allocator, client_addr: &[]u8, req: &HttpMockRequest, resp: &HttpMockResponse, latency_ms: u64): ![]u8;
export fn formatRequestDebug(alloc: std.mem.Allocator, req: &HttpMockRequest): ![]u8;
export fn formatResponseDebug(alloc: std.mem.Allocator, resp: &HttpMockResponse): ![]u8;
export fn dispatchAdminJsonRequest(alloc: std.mem.Allocator, state: &mut HttpMockStateManager, req: &HttpMockRequest): !HttpMockResponse;
export class RemoteAdminRequestBuilder {
    alloc: std.mem.Allocator,
    base_url: []u8,
    fn init(alloc: std.mem.Allocator, host_in: &[]u8, port_in: u16, https: bool): !RemoteAdminRequestBuilder;
    fn deinit(_: auto);
    fn createMockRequest(def: &MockDefinition): !HttpMockRequest;
    fn readMockRequest(id: usize): !HttpMockRequest;
    fn updateUpToNTimesRequest(id: usize, count: usize): !HttpMockRequest;
    fn deleteMockRequest(id: usize): !HttpMockRequest;
    fn createForwardingRuleRequest(cfg: &ForwardingRuleConfig): !HttpMockRequest;
    fn createProxyRuleRequest(cfg: &ProxyRuleConfig): !HttpMockRequest;
    fn createRecordingRuleRequest(cfg: &RecordingRuleConfig): !HttpMockRequest;
}

export fn parseCreatedIdFromResponse(alloc: std.mem.Allocator, resp: &HttpMockResponse): !usize;
export fn queryHistoryIndices(alloc: std.mem.Allocator, state: &HttpMockStateManager, requirements: &RequestRequirements): !std.ArrayListUnmanaged(usize);
export fn countHistoryMatching(alloc: std.mem.Allocator, state: &HttpMockStateManager, requirements: &RequestRequirements): !usize;
export fn cloneHistoryMatching(alloc: std.mem.Allocator, state: &HttpMockStateManager, requirements: &RequestRequirements): !std.ArrayListUnmanaged(HttpMockRequest);
export class MockCoverageEntry {
    mock_id: usize,
    hits: usize,
    is_static: bool,
    exhausted: bool,
}

export class CoverageReport {
    total_mocks: usize,
    matched_mocks: usize,
    unmatched_mocks: usize,
    total_hits: usize,
    history_requests: usize,
    entries: std.ArrayListUnmanaged(MockCoverageEntry),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn coverageRatio(): f64;
    fn allMocksHit(): bool;
}

export fn computeCoverageReport(alloc: std.mem.Allocator, state: &HttpMockStateManager): !CoverageReport;
export fn formatCoverageReport(alloc: std.mem.Allocator, rep: &CoverageReport): ![]u8;
export class PlaybackVerificationReport {
    total_documents: usize,
    passed: usize,
    failed: usize,
    fn allPassed(): bool;
}

export fn verifyRecordedYamlPlayback(alloc: std.mem.Allocator, server: &mut MockServer, yaml_content: &[]u8): !PlaybackVerificationReport;
export class ScenarioStep {
    required_state: []u8,
    next_state: ([]u8)?,
    requirements: RequestRequirements,
    response: MockServerHttpResponse,
    hit_count: usize,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class MockScenario {
    alloc: std.mem.Allocator,
    name: []u8,
    current_state: []u8,
    initial_state: []u8,
    steps: std.ArrayListUnmanaged(ScenarioStep),
    fn init(alloc: std.mem.Allocator, name: &[]u8, initial_state: &[]u8): !MockScenario;
    fn deinit(_: auto);
    fn stateName(): &[]u8;
    fn reset(_: auto): !void;
    fn addStep(_: auto, required_state: &[]u8, next_state: (&[]u8)?, requirements: RequestRequirements, response: MockServerHttpResponse): !void;
    fn handleRequest(_: auto, req: &HttpMockRequest): !HttpMockResponse?;
    fn totalHits(): usize;
}

export enum FaultKind {
    None,
    DelayOnly,
    ServiceUnavailable503,
    GatewayTimeout504,
    TooManyRequests429,
    TruncatedBody,
    CorruptJson
}

export class FaultInjector {
    kind: FaultKind,
    every_n_requests: usize,
    delay_ms: u64,
    counter: usize,
    fn init(kind: FaultKind, every_n: usize, delay_ms: u64): FaultInjector;
    fn reset(_: auto);
    fn maybeInject(_: auto, alloc: std.mem.Allocator): !HttpMockResponse?;
}

export class MockServerPool {
    alloc: std.mem.Allocator,
    idle: std.ArrayListUnmanaged(MockServer),
    next_port: u16,
    max_idle: usize,
    fn init(alloc: std.mem.Allocator, base_port: u16, max_idle: usize): MockServerPool;
    fn deinit(_: auto);
    fn checkout(_: auto): !MockServer;
    fn checkin(_: auto, server: MockServer): !void;
    fn idleCount(): usize;
}

export class HeaderWhen {
    alloc: std.mem.Allocator,
    req: &mut RequestRequirements,
    fn equals(_: auto, name: &[]u8, value: &[]u8): !&mut HeaderWhen;
    fn notEquals(_: auto, name: &[]u8, value: &[]u8): !&mut HeaderWhen;
    fn exists(_: auto, name: &[]u8): !&mut HeaderWhen;
    fn missing(_: auto, name: &[]u8): !&mut HeaderWhen;
    fn includes(_: auto, name: &[]u8, sub: &[]u8): !&mut HeaderWhen;
    fn excludes(_: auto, name: &[]u8, sub: &[]u8): !&mut HeaderWhen;
    fn prefix(_: auto, name: &[]u8, pfx: &[]u8): !&mut HeaderWhen;
    fn suffix(_: auto, name: &[]u8, sfx: &[]u8): !&mut HeaderWhen;
    fn prefixNot(_: auto, name: &[]u8, pfx: &[]u8): !&mut HeaderWhen;
    fn suffixNot(_: auto, name: &[]u8, sfx: &[]u8): !&mut HeaderWhen;
    fn matches(_: auto, name_pat: &[]u8, val_pat: &[]u8): !&mut HeaderWhen;
    fn count(_: auto, name_pat: &[]u8, val_pat: &[]u8, n: usize): !&mut HeaderWhen;
}

export class QueryParamWhen {
    alloc: std.mem.Allocator,
    req: &mut RequestRequirements,
    fn equals(_: auto, name: &[]u8, value: &[]u8): !&mut QueryParamWhen;
    fn notEquals(_: auto, name: &[]u8, value: &[]u8): !&mut QueryParamWhen;
    fn exists(_: auto, name: &[]u8): !&mut QueryParamWhen;
    fn missing(_: auto, name: &[]u8): !&mut QueryParamWhen;
    fn includes(_: auto, name: &[]u8, sub: &[]u8): !&mut QueryParamWhen;
    fn excludes(_: auto, name: &[]u8, sub: &[]u8): !&mut QueryParamWhen;
    fn prefix(_: auto, name: &[]u8, pfx: &[]u8): !&mut QueryParamWhen;
    fn suffix(_: auto, name: &[]u8, sfx: &[]u8): !&mut QueryParamWhen;
    fn matches(_: auto, name_pat: &[]u8, val_pat: &[]u8): !&mut QueryParamWhen;
    fn count(_: auto, name_pat: &[]u8, val_pat: &[]u8, n: usize): !&mut QueryParamWhen;
}

export class CookieWhen {
    alloc: std.mem.Allocator,
    req: &mut RequestRequirements,
    fn equals(_: auto, name: &[]u8, value: &[]u8): !&mut CookieWhen;
    fn notEquals(_: auto, name: &[]u8, value: &[]u8): !&mut CookieWhen;
    fn exists(_: auto, name: &[]u8): !&mut CookieWhen;
    fn missing(_: auto, name: &[]u8): !&mut CookieWhen;
    fn includes(_: auto, name: &[]u8, sub: &[]u8): !&mut CookieWhen;
    fn excludes(_: auto, name: &[]u8, sub: &[]u8): !&mut CookieWhen;
    fn matches(_: auto, name_pat: &[]u8, val_pat: &[]u8): !&mut CookieWhen;
    fn count(_: auto, name_pat: &[]u8, val_pat: &[]u8, n: usize): !&mut CookieWhen;
}

export class FormWhen {
    alloc: std.mem.Allocator,
    req: &mut RequestRequirements,
    fn equals(_: auto, name: &[]u8, value: &[]u8): !&mut FormWhen;
    fn notEquals(_: auto, name: &[]u8, value: &[]u8): !&mut FormWhen;
    fn exists(_: auto, name: &[]u8): !&mut FormWhen;
    fn missing(_: auto, name: &[]u8): !&mut FormWhen;
    fn includes(_: auto, name: &[]u8, sub: &[]u8): !&mut FormWhen;
    fn excludes(_: auto, name: &[]u8, sub: &[]u8): !&mut FormWhen;
    fn matches(_: auto, name_pat: &[]u8, val_pat: &[]u8): !&mut FormWhen;
    fn count(_: auto, name_pat: &[]u8, val_pat: &[]u8, n: usize): !&mut FormWhen;
}

export class When {
    alloc: std.mem.Allocator,
    requirements: RequestRequirements,
    fn init(alloc: std.mem.Allocator): When;
    fn deinit(_: auto);
    fn anyRequest(_: auto): &mut When;
    fn scheme(_: auto, s: &[]u8): !&mut When;
    fn schemeNot(_: auto, s: &[]u8): !&mut When;
    fn https(_: auto): !&mut When;
    fn http(_: auto): !&mut When;
    fn host(_: auto, h: &[]u8): !&mut When;
    fn hostNot(_: auto, h: &[]u8): !&mut When;
    fn hostContains(_: auto, sub: &[]u8): !&mut When;
    fn hostExcludes(_: auto, sub: &[]u8): !&mut When;
    fn hostPrefix(_: auto, pfx: &[]u8): !&mut When;
    fn hostSuffix(_: auto, sfx: &[]u8): !&mut When;
    fn hostPrefixNot(_: auto, pfx: &[]u8): !&mut When;
    fn hostSuffixNot(_: auto, sfx: &[]u8): !&mut When;
    fn hostMatches(_: auto, pattern: &[]u8): !&mut When;
    fn port(_: auto, p: u16): &mut When;
    fn portNot(_: auto, p: u16): !&mut When;
    fn method(_: auto, m: Method): !&mut When;
    fn methodStr(_: auto, m: &[]u8): !&mut When;
    fn methodNot(_: auto, m: Method): !&mut When;
    fn methodNotStr(_: auto, m: &[]u8): !&mut When;
    fn get(_: auto): !&mut When;
    fn post(_: auto): !&mut When;
    fn put(_: auto): !&mut When;
    fn delete(_: auto): !&mut When;
    fn patch(_: auto): !&mut When;
    fn head(_: auto): !&mut When;
    fn options(_: auto): !&mut When;
    fn path(_: auto, p: &[]u8): !&mut When;
    fn pathNot(_: auto, p: &[]u8): !&mut When;
    fn pathIncludes(_: auto, sub: &[]u8): !&mut When;
    fn pathExcludes(_: auto, sub: &[]u8): !&mut When;
    fn pathPrefix(_: auto, pfx: &[]u8): !&mut When;
    fn pathSuffix(_: auto, sfx: &[]u8): !&mut When;
    fn pathPrefixNot(_: auto, pfx: &[]u8): !&mut When;
    fn pathSuffixNot(_: auto, sfx: &[]u8): !&mut When;
    fn pathMatches(_: auto, pattern: &[]u8): !&mut When;
    fn headers(_: auto): HeaderWhen;
    fn header(_: auto, name: &[]u8, value: &[]u8): !&mut When;
    fn headerNot(_: auto, name: &[]u8, value: &[]u8): !&mut When;
    fn headerExists(_: auto, name: &[]u8): !&mut When;
    fn headerMissing(_: auto, name: &[]u8): !&mut When;
    fn headerIncludes(_: auto, name: &[]u8, sub: &[]u8): !&mut When;
    fn headerExcludes(_: auto, name: &[]u8, sub: &[]u8): !&mut When;
    fn headerPrefix(_: auto, name: &[]u8, pfx: &[]u8): !&mut When;
    fn headerSuffix(_: auto, name: &[]u8, sfx: &[]u8): !&mut When;
    fn headerPrefixNot(_: auto, name: &[]u8, pfx: &[]u8): !&mut When;
    fn headerSuffixNot(_: auto, name: &[]u8, sfx: &[]u8): !&mut When;
    fn headerMatches(_: auto, name_pat: &[]u8, val_pat: &[]u8): !&mut When;
    fn headerCount(_: auto, name_pat: &[]u8, val_pat: &[]u8, count: usize): !&mut When;
    fn authorizationBearer(_: auto, token: &[]u8): !&mut When;
    fn queryParams(_: auto): QueryParamWhen;
    fn queryParam(_: auto, name: &[]u8, value: &[]u8): !&mut When;
    fn queryParamNot(_: auto, name: &[]u8, value: &[]u8): !&mut When;
    fn queryParamExists(_: auto, name: &[]u8): !&mut When;
    fn queryParamMissing(_: auto, name: &[]u8): !&mut When;
    fn queryParamIncludes(_: auto, name: &[]u8, sub: &[]u8): !&mut When;
    fn queryParamExcludes(_: auto, name: &[]u8, sub: &[]u8): !&mut When;
    fn queryParamPrefix(_: auto, name: &[]u8, pfx: &[]u8): !&mut When;
    fn queryParamSuffix(_: auto, name: &[]u8, sfx: &[]u8): !&mut When;
    fn queryParamPrefixNot(_: auto, name: &[]u8, pfx: &[]u8): !&mut When;
    fn queryParamSuffixNot(_: auto, name: &[]u8, sfx: &[]u8): !&mut When;
    fn queryParamMatches(_: auto, name_pat: &[]u8, val_pat: &[]u8): !&mut When;
    fn queryParamCount(_: auto, name_pat: &[]u8, val_pat: &[]u8, count: usize): !&mut When;
    fn cookies(_: auto): CookieWhen;
    fn cookie(_: auto, name: &[]u8, value: &[]u8): !&mut When;
    fn cookieNot(_: auto, name: &[]u8, value: &[]u8): !&mut When;
    fn cookieExists(_: auto, name: &[]u8): !&mut When;
    fn cookieMissing(_: auto, name: &[]u8): !&mut When;
    fn cookieIncludes(_: auto, name: &[]u8, sub: &[]u8): !&mut When;
    fn cookieExcludes(_: auto, name: &[]u8, sub: &[]u8): !&mut When;
    fn cookiePrefix(_: auto, name: &[]u8, pfx: &[]u8): !&mut When;
    fn cookieSuffix(_: auto, name: &[]u8, sfx: &[]u8): !&mut When;
    fn cookiePrefixNot(_: auto, name: &[]u8, pfx: &[]u8): !&mut When;
    fn cookieSuffixNot(_: auto, name: &[]u8, sfx: &[]u8): !&mut When;
    fn cookieMatches(_: auto, name_pat: &[]u8, val_pat: &[]u8): !&mut When;
    fn cookieCount(_: auto, name_pat: &[]u8, val_pat: &[]u8, count: usize): !&mut When;
    fn form(_: auto): FormWhen;
    fn formUrlencodedTuple(_: auto, name: &[]u8, value: &[]u8): !&mut When;
    fn formUrlencodedTupleNot(_: auto, name: &[]u8, value: &[]u8): !&mut When;
    fn formUrlencodedTupleExists(_: auto, name: &[]u8): !&mut When;
    fn formUrlencodedTupleMissing(_: auto, name: &[]u8): !&mut When;
    fn formUrlencodedTupleIncludes(_: auto, name: &[]u8, sub: &[]u8): !&mut When;
    fn formUrlencodedTupleExcludes(_: auto, name: &[]u8, sub: &[]u8): !&mut When;
    fn formUrlencodedTuplePrefix(_: auto, name: &[]u8, pfx: &[]u8): !&mut When;
    fn formUrlencodedTupleSuffix(_: auto, name: &[]u8, sfx: &[]u8): !&mut When;
    fn formUrlencodedTuplePrefixNot(_: auto, name: &[]u8, pfx: &[]u8): !&mut When;
    fn formUrlencodedTupleSuffixNot(_: auto, name: &[]u8, sfx: &[]u8): !&mut When;
    fn formUrlencodedTupleMatches(_: auto, name_pat: &[]u8, val_pat: &[]u8): !&mut When;
    fn formUrlencodedTupleCount(_: auto, name_pat: &[]u8, val_pat: &[]u8, count: usize): !&mut When;
    fn body(_: auto, data: &[]u8): !&mut When;
    fn bodyNot(_: auto, data: &[]u8): !&mut When;
    fn bodyIncludes(_: auto, sub: &[]u8): !&mut When;
    fn bodyExcludes(_: auto, sub: &[]u8): !&mut When;
    fn bodyPrefix(_: auto, pfx: &[]u8): !&mut When;
    fn bodySuffix(_: auto, sfx: &[]u8): !&mut When;
    fn bodyPrefixNot(_: auto, pfx: &[]u8): !&mut When;
    fn bodySuffixNot(_: auto, sfx: &[]u8): !&mut When;
    fn bodyMatches(_: auto, pattern: &[]u8): !&mut When;
    fn jsonBodyStr(_: auto, json_str: &[]u8): !&mut When;
    fn jsonBody(_: auto, val: &JsonValue): !&mut When;
    fn jsonBodyNotStr(_: auto, json_str: &[]u8): !&mut When;
    fn jsonBodyNot(_: auto, val: &JsonValue): !&mut When;
    fn jsonBodyIncludesStr(_: auto, json_str: &[]u8): !&mut When;
    fn jsonBodyIncludes(_: auto, val: &JsonValue): !&mut When;
    fn jsonBodyExcludesStr(_: auto, json_str: &[]u8): !&mut When;
    fn jsonBodyExcludes(_: auto, val: &JsonValue): !&mut When;
    fn isTrue(_: auto, pred: RequestPredicateFn): !&mut When;
    fn isFalse(_: auto, pred: RequestPredicateFn): !&mut When;
    fn build(_: auto): RequestRequirements;
}

export class Then {
    alloc: std.mem.Allocator,
    response: MockServerHttpResponse,
    fn init(alloc: std.mem.Allocator): Then;
    fn deinit(_: auto);
    fn status(_: auto, code: u16): &mut Then;
    fn ok(_: auto): &mut Then;
    fn created(_: auto): &mut Then;
    fn accepted(_: auto): &mut Then;
    fn noContent(_: auto): &mut Then;
    fn badRequest(_: auto): &mut Then;
    fn unauthorized(_: auto): &mut Then;
    fn forbidden(_: auto): &mut Then;
    fn notFound(_: auto): &mut Then;
    fn conflict(_: auto): &mut Then;
    fn tooManyRequests(_: auto): &mut Then;
    fn internalServerError(_: auto): &mut Then;
    fn badGateway(_: auto): &mut Then;
    fn serviceUnavailable(_: auto): &mut Then;
    fn header(_: auto, name: &[]u8, value: &[]u8): !&mut Then;
    fn contentType(_: auto, mime: &[]u8): !&mut Then;
    fn cookie(_: auto, name: &[]u8, value: &[]u8): !&mut Then;
    fn redirect(_: auto, location: &[]u8): !&mut Then;
    fn redirectPermanent(_: auto, location: &[]u8): !&mut Then;
    fn body(_: auto, data: &[]u8): !&mut Then;
    fn text(_: auto, data: &[]u8): !&mut Then;
    fn html(_: auto, data: &[]u8): !&mut Then;
    fn jsonBodyStr(_: auto, json_str: &[]u8): !&mut Then;
    fn jsonBody(_: auto, val: &JsonValue): !&mut Then;
    fn delayMs(_: auto, ms: u64): &mut Then;
    fn delaySecs(_: auto, secs: u64): &mut Then;
    fn respondWith(_: auto, cb: ResponseCallbackFn): &mut Then;
    fn build(_: auto): MockServerHttpResponse;
}

export fn whenGet(w: &mut When, path: &[]u8): !&mut When;
export fn whenPost(w: &mut When, path: &[]u8): !&mut When;
export fn whenPut(w: &mut When, path: &[]u8): !&mut When;
export fn whenPatch(w: &mut When, path: &[]u8): !&mut When;
export fn whenDelete(w: &mut When, path: &[]u8): !&mut When;
export fn whenHead(w: &mut When, path: &[]u8): !&mut When;
export fn whenCorsPreflight(w: &mut When, path: &[]u8, origin: &[]u8, request_method: &[]u8): !&mut When;
export fn whenJsonContentType(w: &mut When): !&mut When;
export fn whenFormContentType(w: &mut When): !&mut When;
export fn whenAcceptsJson(w: &mut When): !&mut When;
export fn whenBasicAuth(w: &mut When, username: &[]u8, password: &[]u8): !&mut When;
export fn whenBearerAuth(w: &mut When, token: &[]u8): !&mut When;
export fn whenApiKey(w: &mut When, header_name: &[]u8, api_key: &[]u8): !&mut When;
export fn whenUserAgentIncludes(w: &mut When, substring: &[]u8): !&mut When;
export fn whenOrigin(w: &mut When, origin: &[]u8): !&mut When;
export fn whenRefererPrefix(w: &mut When, prefix: &[]u8): !&mut When;
export fn whenIfNoneMatch(w: &mut When, etag: &[]u8): !&mut When;
export fn whenHasRequestId(w: &mut When): !&mut When;
export fn whenHostAndPort(w: &mut When, host: &[]u8, port: u16): !&mut When;
export fn whenBodyEmpty(w: &mut When): !&mut When;
export fn whenBodyNonEmpty(w: &mut When): !&mut When;
export fn thenJsonOk(t: &mut Then, json_str: &[]u8): !&mut Then;
export fn thenJsonCreated(t: &mut Then, json_str: &[]u8, location: (&[]u8)?): !&mut Then;
export fn thenProblemJson(t: &mut Then, status: u16, title: &[]u8, detail: &[]u8): !&mut Then;
export fn thenCorsHeaders(t: &mut Then, allow_origin: &[]u8, allow_methods: &[]u8, allow_headers: &[]u8): !&mut Then;
export fn thenCacheHeaders(t: &mut Then, cache_control: &[]u8, etag: (&[]u8)?): !&mut Then;
export fn thenRateLimitHeaders(t: &mut Then, limit: u64, remaining: u64, reset_epoch: u64, retry_after_secs: u64?): !&mut Then;
export fn thenRateLimited(t: &mut Then, retry_after_secs: u64): !&mut Then;
export fn thenSetCookieWithAttrs(t: &mut Then, name: &[]u8, value: &[]u8, path: (&[]u8)?, http_only: bool, secure: bool, same_site: (&[]u8)?, max_age: i64?): !&mut Then;
export fn thenSseEvent(t: &mut Then, event_name: (&[]u8)?, event_id: (&[]u8)?, data: &[]u8): !&mut Then;
export fn formatAssertionFailure(alloc: std.mem.Allocator, actual_hits: usize, expected_hits: usize, closest_match: (&ClosestMatch)?): ![]u8;
export fn createMismatchOutput(alloc: std.mem.Allocator, idx: usize, mismatch: &Mismatch): ![]u8;
export fn createDiffResultOutput(alloc: std.mem.Allocator, dr: &DiffResult): ![]u8;
export fn timesStr(v: usize): &[]u8;
export fn quoteIfWhitespace(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
export fn removeTrailingLinebreak(s: &[]u8): &[]u8;
export fn mockDefinitionToJson(alloc: std.mem.Allocator, def: &MockDefinition): ![]u8;
export fn mockDefinitionFromJson(alloc: std.mem.Allocator, json_str: &[]u8): !MockDefinition;
export fn mockDefinitionFromJsonValue(alloc: std.mem.Allocator, root: &JsonValue): !MockDefinition;
export fn activeMockToJson(alloc: std.mem.Allocator, active: &ActiveMock): ![]u8;
export fn writeRequestRequirementsJson(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), req: &RequestRequirements): !void;
export fn requestRequirementsFromJsonValue(alloc: std.mem.Allocator, obj: &JsonValue): !RequestRequirements;
export fn writeMockResponseJson(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), resp: &MockServerHttpResponse): !void;
export fn mockResponseFromJsonValue(alloc: std.mem.Allocator, obj: &JsonValue): !MockServerHttpResponse;
export fn closestMatchToJson(alloc: std.mem.Allocator, cm: &ClosestMatch): ![]u8;
export fn forwardingRuleConfigToJson(alloc: std.mem.Allocator, cfg: &ForwardingRuleConfig): ![]u8;
export fn proxyRuleConfigToJson(alloc: std.mem.Allocator, cfg: &ProxyRuleConfig): ![]u8;
export fn recordingRuleConfigToJson(alloc: std.mem.Allocator, cfg: &RecordingRuleConfig): ![]u8;
export class LocalMockServerAdapter {
    alloc: std.mem.Allocator,
    server: HttpMockServer,
    fn initDefault(alloc: std.mem.Allocator): !LocalMockServerAdapter;
    fn initWithConfig(alloc: std.mem.Allocator, config: MockServerConfig): !LocalMockServerAdapter;
    fn deinit(_: auto);
    fn host(): &[]u8;
    fn port(): u16;
    fn isHttps(): bool;
    fn ping(): bool;
    fn createMock(_: auto, definition: MockDefinition): !usize;
    fn fetchMock(id: usize): ActiveMock?;
    fn mockHits(id: usize): !usize;
    fn setMockUpToNTimes(_: auto, id: usize, count: usize): !void;
    fn deleteMock(_: auto, id: usize): bool;
    fn deleteAllMocks(_: auto);
    fn resetHistory(_: auto);
    fn reset(_: auto);
    fn verify(alloc: std.mem.Allocator, id: usize): !ClosestMatch?;
    fn createForwardingRule(_: auto, config: ForwardingRuleConfig): !usize;
    fn deleteForwardingRule(_: auto, id: usize): bool;
    fn createProxyRule(_: auto, config: ProxyRuleConfig): !usize;
    fn deleteProxyRule(_: auto, id: usize): bool;
    fn createRecordingRule(_: auto, config: RecordingRuleConfig): !usize;
    fn deleteRecordingRule(_: auto, id: usize): bool;
    fn exportRecordingYaml(alloc: std.mem.Allocator, id: usize): ![]u8;
    fn loadStaticMocksYaml(_: auto, yaml: &[]u8): !usize;
    fn handleRequest(_: auto, req: &HttpMockRequest): !HttpMockResponse;
    fn stats(): ServerStats;
}

export class RemoteMockServerAdapter {
    alloc: std.mem.Allocator,
    host_str: []u8,
    port_num: u16,
    use_https: bool,
    shadow: HttpMockServer,
    fn init(alloc: std.mem.Allocator, host_in: &[]u8, port_in: u16, use_https: bool): !RemoteMockServerAdapter;
    fn deinit(_: auto);
    fn host(): &[]u8;
    fn port(): u16;
    fn isHttps(): bool;
    fn adminUrl(alloc: std.mem.Allocator, subpath: &[]u8): ![]u8;
    fn buildPingRequest(alloc: std.mem.Allocator): !HttpMockRequest;
    fn buildDeleteAllMocksRequest(alloc: std.mem.Allocator): !HttpMockRequest;
    fn buildDeleteMockRequest(alloc: std.mem.Allocator, id: usize): !HttpMockRequest;
}

export enum AdapterMode {
    Local,
    Remote
}

export class ServerAdapter {
    mode: AdapterMode,
    local: LocalMockServerAdapter?,
    remote: RemoteMockServerAdapter?,
    fn initLocal(alloc: std.mem.Allocator): !ServerAdapter;
    fn initLocalWithConfig(alloc: std.mem.Allocator, config: MockServerConfig): !ServerAdapter;
    fn initRemote(alloc: std.mem.Allocator, host_in: &[]u8, port_in: u16, use_https: bool): !ServerAdapter;
    fn deinit(_: auto);
    fn host(): &[]u8;
    fn port(): u16;
    fn isHttps(): bool;
    fn ping(): bool;
    fn createMock(_: auto, definition: MockDefinition): !usize;
    fn mockHits(id: usize): !usize;
    fn setMockUpToNTimes(_: auto, id: usize, count: usize): !void;
    fn deleteMock(_: auto, id: usize): bool;
    fn deleteAllMocks(_: auto);
    fn resetHistory(_: auto);
    fn reset(_: auto);
    fn verify(alloc: std.mem.Allocator, id: usize): !ClosestMatch?;
    fn createForwardingRule(_: auto, config: ForwardingRuleConfig): !usize;
    fn deleteForwardingRule(_: auto, id: usize): bool;
    fn createProxyRule(_: auto, config: ProxyRuleConfig): !usize;
    fn deleteProxyRule(_: auto, id: usize): bool;
    fn createRecordingRule(_: auto, config: RecordingRuleConfig): !usize;
    fn deleteRecordingRule(_: auto, id: usize): bool;
    fn exportRecordingYaml(alloc: std.mem.Allocator, id: usize): ![]u8;
    fn loadStaticMocksYaml(_: auto, yaml: &[]u8): !usize;
    fn handleRequest(_: auto, req: &HttpMockRequest): !HttpMockResponse;
    fn stats(): ServerStats;
}

export class ForwardingRule {
    id: usize,
    adapter: &mut ServerAdapter,
    fn ruleId(): usize;
    fn delete(_: auto): bool;
}

export class ForwardingRuleBuilder {
    alloc: std.mem.Allocator,
    config: ForwardingRuleConfig,
    fn init(alloc: std.mem.Allocator, target_base_url: &[]u8): !ForwardingRuleBuilder;
    fn deinit(_: auto);
    fn filter(_: auto, req: RequestRequirements): &mut ForwardingRuleBuilder;
    fn addRequestHeader(_: auto, name: &[]u8, value: &[]u8): !&mut ForwardingRuleBuilder;
    fn build(_: auto): ForwardingRuleConfig;
}

export class ProxyRule {
    id: usize,
    adapter: &mut ServerAdapter,
    fn ruleId(): usize;
    fn delete(_: auto): bool;
}

export class ProxyRuleBuilder {
    alloc: std.mem.Allocator,
    config: ProxyRuleConfig,
    fn init(alloc: std.mem.Allocator): ProxyRuleBuilder;
    fn deinit(_: auto);
    fn filter(_: auto, req: RequestRequirements): &mut ProxyRuleBuilder;
    fn addRequestHeader(_: auto, name: &[]u8, value: &[]u8): !&mut ProxyRuleBuilder;
    fn build(_: auto): ProxyRuleConfig;
}

export class Recording {
    id: usize,
    adapter: &mut ServerAdapter,
    fn recordingId(): usize;
    fn toYamlString(alloc: std.mem.Allocator): ![]u8;
    fn delete(_: auto): bool;
}

export class RecordingRuleBuilder {
    alloc: std.mem.Allocator,
    config: RecordingRuleConfig,
    fn init(alloc: std.mem.Allocator): RecordingRuleBuilder;
    fn deinit(_: auto);
    fn filter(_: auto, req: RequestRequirements): &mut RecordingRuleBuilder;
    fn recordRequestHeader(_: auto, header_name: &[]u8): !&mut RecordingRuleBuilder;
    fn recordResponseDelays(_: auto, enabled: bool): &mut RecordingRuleBuilder;
    fn build(_: auto): RecordingRuleConfig;
}

export class MockVerificationResult {
    passed: bool,
    actual_hits: usize,
    expected_hits: usize,
    failure_message: ([]u8)?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Mock {
    id: usize,
    adapter: &mut ServerAdapter,
    fn mockId(): usize;
    fn hits(): !usize;
    fn calls(): !usize;
    fn upToNTimes(_: auto, n: usize): !&mut Mock;
    fn checkHits(alloc: std.mem.Allocator, expected_hits: usize): !MockVerificationResult;
    fn assertCalledOnce(alloc: std.mem.Allocator): !void;
    fn assertHits(alloc: std.mem.Allocator, expected_hits: usize): !void;
    fn assertHitsAtLeast(min_hits: usize): !void;
    fn assertNotCalled(): !void;
    fn delete(_: auto): bool;
}

export class MockSet {
    alloc: std.mem.Allocator,
    mocks: std.ArrayListUnmanaged(Mock),
    fn init(alloc: std.mem.Allocator): MockSet;
    fn deinit(_: auto);
    fn add(_: auto, m: Mock): !void;
    fn len(): usize;
    fn isEmpty(): bool;
    fn totalHits(): !usize;
    fn assertAllCalledOnce(alloc: std.mem.Allocator): !void;
    fn assertAllHits(alloc: std.mem.Allocator, expected_hits: usize): !void;
    fn deleteAll(_: auto);
}

export fn invokeMockSpec(f: MockSpecFn, w: &mut When, t: &mut Then): void ! AnyErr;
export class MockServer {
    alloc: std.mem.Allocator,
    adapter: ServerAdapter,
    fn start(alloc: std.mem.Allocator): !MockServer;
    fn startWithConfig(alloc: std.mem.Allocator, config: MockServerConfig): !MockServer;
    fn startHttps(alloc: std.mem.Allocator, https_cfg: MockServerHttpsConfig): !MockServer;
    fn connect(alloc: std.mem.Allocator, host_in: &[]u8, port_in: u16): !MockServer;
    fn connectHttps(alloc: std.mem.Allocator, host_in: &[]u8, port_in: u16): !MockServer;
    fn deinit(_: auto);
    fn host(): &[]u8;
    fn port(): u16;
    fn isHttps(): bool;
    fn address(alloc: std.mem.Allocator): ![]u8;
    fn baseUrl(alloc: std.mem.Allocator): ![]u8;
    fn url(alloc: std.mem.Allocator, path: &[]u8): ![]u8;
    fn ping(): bool;
    fn mock(_: auto, spec_fn: MockSpecFn): !Mock;
    fn mockFromBuilders(_: auto, w: &mut When, t: &mut Then): !Mock;
    fn mockDefinition(_: auto, def: MockDefinition): !Mock;
    fn playbackFromYaml(_: auto, yaml_content: &[]u8): !usize;
    fn setForwardTransport(_: auto, transport: ForwardTransportFn);
    fn forwardTo(_: auto, config: ForwardingRuleConfig): !ForwardingRule;
    fn proxy(_: auto, config: ProxyRuleConfig): !ProxyRule;
    fn record(_: auto, config: RecordingRuleConfig): !Recording;
    fn handleRequest(_: auto, req: &HttpMockRequest): !HttpMockResponse;
    fn handleRawHttp1(_: auto, alloc: std.mem.Allocator, raw_request: &[]u8): ![]u8;
    fn reset(_: auto);
    fn deleteAllMocks(_: auto);
    fn resetHistory(_: auto);
    fn stats(): ServerStats;
}

