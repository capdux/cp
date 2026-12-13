// Type definitions for CP

export class Error {
    kind: ErrorKind,
    context: (&[]u8)?,
    owns_context: bool,
    alloc: std.mem.Allocator?,
    fn new(kind: ErrorKind): Error;
    fn newWithContext(kind: ErrorKind, ctx: &[]u8): Error;
    fn newWithOwnedContext(alloc: std.mem.Allocator, kind: ErrorKind, ctx: &[]u8): !Error;
    fn deinit(_: auto);
    fn format(alloc: std.mem.Allocator): ![]u8;
}

export fn isValidHeaderName(name: &[]u8): bool;
export fn isValidStatusCode(code: u16): bool;
export class DiffLine {
    tag: DiffTag,
    text: &[]u8,
}

export fn normalizeLineEndings(alloc: std.mem.Allocator, input: &[]u8): ![]u8;
export fn computeLineDiff(alloc: std.mem.Allocator, expected_lines: &[]&[]u8, actual_lines: &[]&[]u8): ![]DiffLine;
export fn compare(alloc: std.mem.Allocator, expected: &[]u8, actual: &[]u8): ![]u8;
export fn compareWithOptions(alloc: std.mem.Allocator, expected: &[]u8, actual: &[]u8, colored: bool): ![]u8;
export class HeaderEntry {
    name: []u8,
    value: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !HeaderEntry;
}

export class Request {
    alloc: std.mem.Allocator,
    method_buf: []u8,
    path_and_query_buf: []u8,
    header_list: std.ArrayList(HeaderEntry),
    body_buf: ([]u8)?,
    fn init(alloc: std.mem.Allocator, method_str: &[]u8, path_and_query_str: &[]u8, body_bytes: (&[]u8)?): !Request;
    fn deinit(_: auto);
    fn clone(alloc: std.mem.Allocator): !Request;
    fn addHeader(_: auto, name: &[]u8, value: &[]u8): !void;
    fn setBody(_: auto, data: &[]u8): !void;
    fn method(): &[]u8;
    fn path(): &[]u8;
    fn query(): &[]u8;
    fn pathAndQuery(): &[]u8;
    fn header(alloc: std.mem.Allocator, header_name: &[]u8): ![]&[]u8;
    fn hasHeader(header_name: &[]u8): bool;
    fn headers(): &[]HeaderEntry;
    fn body(): !&[]u8;
    fn utf8Body(): !&[]u8;
    fn formatted(alloc: std.mem.Allocator): ![]u8;
    fn parseHttp1(alloc: std.mem.Allocator, raw: &[]u8): !Request;
}

export class BinaryBody {
    path: ([]u8)?,
    content: []u8,
    alloc: std.mem.Allocator,
    fn fromBytes(alloc: std.mem.Allocator, bytes: &[]u8): !BinaryBody;
    fn fromPath(alloc: std.mem.Allocator, file_path: &[]u8): !BinaryBody;
    fn deinit(_: auto);
    fn clone(alloc: std.mem.Allocator): !BinaryBody;
    fn eql(other: BinaryBody): bool;
}

export fn urlDecodeComponent(alloc: std.mem.Allocator, input: &[]u8): ![]u8;
export fn jsonValuesEqual(a: std.json.Value, b: std.json.Value): bool;
export fn jsonPartialMatch(actual: std.json.Value, expected: std.json.Value): bool;
export fn regexIsMatch(pattern: &[]u8, text: &[]u8): bool;
export class UrlEncodedPair {
    field: []u8,
    value: []u8,
}

export class ResponseHeaderEntry {
    name: []u8,
    value: ResponseHeaderValue,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !ResponseHeaderEntry;
}

export class ResolvedResponse {
    status: u16,
    headers: std.ArrayList(HeaderEntry),
    body: []u8,
    is_chunked: bool,
    alloc: std.mem.Allocator,
    fn deinit(_: auto);
    fn headerValue(name: &[]u8): (&[]u8)?;
    fn toHttp1Bytes(alloc: std.mem.Allocator): ![]u8;
}

export class Response {
    status: ResponseStatusCode,
    headers: std.ArrayList(ResponseHeaderEntry),
    body: ResponseBody,
    owns_body_empty: bool,
    alloc: std.mem.Allocator,
    fn init(alloc: std.mem.Allocator): !Response;
    fn deinit(_: auto);
    fn clone(alloc: std.mem.Allocator): !Response;
    fn setStatus(_: auto, code: u16): !void;
    fn setStatusFromRequest(_: auto, f: StatusCodeFn);
    fn setHeader(_: auto, name: &[]u8, value: &[]u8): !void;
    fn setHeaderFromRequest(_: auto, name: &[]u8, f: HeaderValueFn): !void;
    fn setBody(_: auto, data: &[]u8): !void;
    fn setBodyFromRequest(_: auto, f: BodyWithRequestFn);
    fn setChunkedBody(_: auto, chunks: &[]&[]u8): !void;
    fn resolve(alloc: std.mem.Allocator, req: &Request): !ResolvedResponse;
}

export fn statusReasonPhrase(code: u16): &[]u8;
export class HeaderMatcherEntry {
    name: []u8,
    matcher: Matcher,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !HeaderMatcherEntry;
}

export class InnerMock {
    id: []u8,
    method: []u8,
    path: PathAndQueryMatcher,
    headers: std.ArrayList(HeaderMatcherEntry),
    body: Matcher,
    request_matcher: RequestMatcherFn?,
    response: Response,
    hits: usize,
    expected_hits_at_least: usize?,
    expected_hits_at_most: usize?,
    alloc: std.mem.Allocator,
    fn init(alloc: std.mem.Allocator, id_str: &[]u8, method_str: &[]u8, path_matcher: Matcher): !InnerMock;
    fn deinit(_: auto);
    fn clone(alloc: std.mem.Allocator): !InnerMock;
    fn format(alloc: std.mem.Allocator): ![]u8;
}

export class RemoteMock {
    inner: InnerMock,
    fn new(inner: InnerMock): RemoteMock;
    fn deinit(_: auto);
    fn matches(alloc: std.mem.Allocator, req: &Request): bool;
    fn methodMatches(req: &Request): bool;
    fn pathMatches(alloc: std.mem.Allocator, req: &Request): bool;
    fn headersMatch(alloc: std.mem.Allocator, req: &Request): bool;
    fn bodyMatches(alloc: std.mem.Allocator, req: &Request): bool;
    fn requestMatches(req: &Request): bool;
    fn isMissingHits(): bool;
    fn hitsSatisfied(): bool;
}

export class AssertionReport {
    passed: bool,
    hits: usize,
    message: []u8,
    alloc: std.mem.Allocator,
    fn deinit(_: auto);
}

export fn buildAssertionReport(alloc: std.mem.Allocator, inner: &InnerMock, hits: usize, last_unmatched: (&[]u8)?): !AssertionReport;
export class ServerOpts {
    host: &[]u8,
    port: u16,
    assert_on_drop: bool,
    fn default(): ServerOpts;
}

export class ServerState {
    mutex: Mutex,
    mocks: std.ArrayList(RemoteMock),
    unmatched_requests: std.ArrayList(Request),
    next_id: u64,
    alloc: std.mem.Allocator,
    fn init(alloc: std.mem.Allocator): ServerState;
    fn deinit(_: auto);
    fn nextMockId(_: auto): ![]u8;
    fn registerMock(_: auto, inner: InnerMock): !void;
    fn getMockHits(_: auto, mock_id: &[]u8): usize?;
    fn removeMock(_: auto, mock_id: &[]u8): bool;
    fn getLastUnmatchedRequest(_: auto, alloc: std.mem.Allocator): !([]u8)?;
    fn unmatchedCount(_: auto): usize;
    fn mockCount(_: auto): usize;
    fn reset(_: auto);
    fn dispatch(_: auto, alloc: std.mem.Allocator, req: &Request): !ResolvedResponse;
}

export class Mock {
    state: &mut ServerState,
    inner: InnerMock,
    created: bool,
    assert_on_drop: bool,
    alloc: std.mem.Allocator,
    fn deinit(_: auto);
    fn matchHeader(_: auto, name: &[]u8, matcher: Matcher): !&mut Mock;
    fn matchHeaderExact(_: auto, name: &[]u8, value: &[]u8): !&mut Mock;
    fn matchBody(_: auto, matcher: Matcher): &mut Mock;
    fn matchBodyExact(_: auto, body: &[]u8): !&mut Mock;
    fn matchQuery(_: auto, query_matcher: Matcher): !&mut Mock;
    fn matchRequest(_: auto, predicate: RequestMatcherFn): &mut Mock;
    fn withStatus(_: auto, status: u16): !&mut Mock;
    fn withStatusFromRequest(_: auto, f: StatusCodeFn): &mut Mock;
    fn withHeader(_: auto, name: &[]u8, value: &[]u8): !&mut Mock;
    fn withHeaderFromRequest(_: auto, name: &[]u8, f: HeaderValueFn): !&mut Mock;
    fn withBody(_: auto, body: &[]u8): !&mut Mock;
    fn withBodyFromRequest(_: auto, f: BodyWithRequestFn): &mut Mock;
    fn withBodyFromFile(_: auto, file_path: &[]u8): !&mut Mock;
    fn withChunkedBody(_: auto, chunks: &[]&[]u8): !&mut Mock;
    fn expect(_: auto, expected_hits: usize): &mut Mock;
    fn expectAtLeast(_: auto, expected_hits: usize): &mut Mock;
    fn expectAtMost(_: auto, expected_hits: usize): &mut Mock;
    fn create(_: auto): !&mut Mock;
    fn hits(): usize;
    fn matched(): bool;
    fn assertReport(_: auto, alloc: std.mem.Allocator): !AssertionReport;
    fn assert(): !void;
    fn remove(_: auto): bool;
}

export class Server {
    alloc: std.mem.Allocator,
    opts: ServerOpts,
    state: &mut ServerState,
    bound_port: u16,
    fn new(alloc: std.mem.Allocator): !Server;
    fn newWithOpts(alloc: std.mem.Allocator, opts: ServerOpts): !Server;
    fn deinit(_: auto);
    fn url(alloc: std.mem.Allocator): ![]u8;
    fn hostWithPort(alloc: std.mem.Allocator): ![]u8;
    fn host(): &[]u8;
    fn port(): u16;
    fn mock(_: auto, method_str: &[]u8, path_matcher: Matcher): !Mock;
    fn mockExact(_: auto, method_str: &[]u8, path_str: &[]u8): !Mock;
    fn handleRequest(_: auto, alloc: std.mem.Allocator, req: &Request): !ResolvedResponse;
    fn handleRawHttp1(_: auto, alloc: std.mem.Allocator, raw_req: &[]u8): ![]u8;
    fn reset(_: auto);
    fn mockCount(): usize;
    fn unmatchedCount(): usize;
    fn hasUnmatchedRequests(): bool;
    fn lastUnmatchedRequest(alloc: std.mem.Allocator): !([]u8)?;
    fn mockRegex(_: auto, method_str: &[]u8, pattern: &[]u8): !Mock;
    fn mockAny(_: auto, method_str: &[]u8): !Mock;
    fn allMocksMatched(): bool;
    fn assertAll(): !void;
    fn handleRawHttp1Batch(_: auto, alloc: std.mem.Allocator, raw_reqs: &[]&[]u8): ![][]u8;
}

export class ServerGuard {
    pool: &mut ServerPool,
    server_opt: Server?,
    fn server(_: auto): &mut Server;
    fn release(_: auto);
    fn deinit(_: auto);
}

export class ServerPool {
    mutex: Mutex,
    free_list: std.ArrayList(Server),
    max_size: usize,
    active_count: usize,
    next_port: u16,
    alloc: std.mem.Allocator,
    fn init(alloc: std.mem.Allocator, max_size: usize): ServerPool;
    fn deinit(_: auto);
    fn acquire(_: auto): !ServerGuard;
    fn recycle(_: auto, srv: &mut Server);
    fn availableCount(_: auto): usize;
    fn activeCount(_: auto): usize;
    fn maxSize(): usize;
}

