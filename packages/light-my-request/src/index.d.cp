// Type definitions for CP

export class QueryParam {
    key: &[]u8,
    value: &[]u8,
    fn init(key: &[]u8, value: &[]u8): QueryParam;
}

export class ParsedUrl {
    alloc: std.mem.Allocator,
    protocol: &[]u8,
    hostname: &[]u8,
    port: &[]u8,
    pathname: &[]u8,
    params: std.ArrayListUnmanaged(QueryParam),
    fn deinit(_: auto);
    fn hostHeader(alloc: std.mem.Allocator): ![]u8;
    fn pathWithQuery(alloc: std.mem.Allocator): ![]u8;
    fn setParam(_: auto, key: &[]u8, value: &[]u8): !void;
    fn appendParam(_: auto, key: &[]u8, value: &[]u8): !void;
    fn deleteParam(_: auto, key: &[]u8);
    fn getParam(key: &[]u8): (&[]u8)?;
}

export fn appendPercentEncoded(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), s: &[]u8): !void;
export fn percentDecode(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
export fn parseQueryStringInto(alloc: std.mem.Allocator, raw_query: &[]u8, out: &mut std.ArrayListUnmanaged(QueryParam)): !void;
export fn parseURL(alloc: std.mem.Allocator, raw_url: &[]u8, extra_query_str: (&[]u8)?, extra_params: &[]QueryParam): !ParsedUrl;
export class RequestCookie {
    name: &[]u8,
    value: &[]u8,
    path: (&[]u8)?,
    fn init(name: &[]u8, value: &[]u8): RequestCookie;
    fn withPath(name: &[]u8, value: &[]u8, path: &[]u8): RequestCookie;
}

export class ResponseCookie {
    name: &[]u8,
    value: &[]u8,
    path: (&[]u8)?,
    domain: (&[]u8)?,
    expires: (&[]u8)?,
    max_age: i64?,
    secure: bool,
    http_only: bool,
    same_site: (&[]u8)?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn cookiePathMatches(cookie_path_opt: (&[]u8)?, request_path: &[]u8): bool;
export fn encodeCookiesHeader(alloc: std.mem.Allocator, cookies: &[]RequestCookie, request_path: &[]u8): ![]u8;
export fn encodeCookies(alloc: std.mem.Allocator, cookies: &[]RequestCookie, request_path: &[]u8): ![][]u8;
export fn parseSetCookieHeader(alloc: std.mem.Allocator, header_val: &[]u8): !ResponseCookie?;
export fn parseSetCookieHeaders(alloc: std.mem.Allocator, headers: &[]&[]u8): ![]ResponseCookie;
export class FormDataEntry {
    name: &[]u8,
    value: &[]u8,
    filename: (&[]u8)?,
    content_type: (&[]u8)?,
    is_file: bool,
    fn text(name: &[]u8, value: &[]u8): FormDataEntry;
    fn file(name: &[]u8, filename: &[]u8, content_type: &[]u8, bytes: &[]u8): FormDataEntry;
}

export class FormData {
    alloc: std.mem.Allocator,
    entries: std.ArrayListUnmanaged(FormDataEntry),
    fn init(alloc: std.mem.Allocator): FormData;
    fn deinit(_: auto);
    fn append(_: auto, name: &[]u8, value: &[]u8): !void;
    fn appendFile(_: auto, name: &[]u8, filename: &[]u8, content_type: &[]u8, bytes: &[]u8): !void;
    fn set(_: auto, name: &[]u8, value: &[]u8): !void;
    fn delete(_: auto, name: &[]u8);
    fn has(name: &[]u8): bool;
    fn get(name: &[]u8): (&[]u8)?;
}

export class SerializedFormData {
    alloc: std.mem.Allocator,
    body: []u8,
    content_type: []u8,
    fn deinit(_: auto);
}

export fn normalizeLinefeeds(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
export fn escapeMultipartAttr(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
export fn serializeFormData(alloc: std.mem.Allocator, fd: &FormData, boundary_seed: u64): !SerializedFormData;
export class ValidationError {
    field: &[]u8,
    message: &[]u8,
}

export class ValidationResult {
    valid: bool,
    error_field: &[]u8,
    error_message: &[]u8,
    fn ok(): ValidationResult;
    fn fail(field: &[]u8, message: &[]u8): ValidationResult;
}

export fn isValidHttpMethod(method: &[]u8): bool;
export fn isValidHeaderName(name: &[]u8): bool;
export fn isValidHeaderValue(val: &[]u8): bool;
export fn validateInjectFields(url_opt: (&[]u8)?, path_opt: (&[]u8)?, method: &[]u8, header_names: &[]&[]u8, header_values: &[]&[]u8, remote_address_opt: (&[]u8)?): ValidationResult;
export fn isSingleValueHeader(lower_field: &[]u8): bool;
export fn toLowerAsciiAlloc(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
export fn toUpperAsciiAlloc(alloc: std.mem.Allocator, s: &[]u8): ![]u8;
export fn joinHeaderValues(alloc: std.mem.Allocator, lower_field: &[]u8, values: &[]&[]u8): ![]u8;
export class HeaderPair {
    name: &[]u8,
    value: &[]u8,
    fn init(name: &[]u8, value: &[]u8): HeaderPair;
}

export class HeaderMap {
    alloc: std.mem.Allocator,
    entries: std.ArrayListUnmanaged(HeaderPair),
    fn init(alloc: std.mem.Allocator): HeaderMap;
    fn deinit(_: auto);
    fn set(_: auto, name: &[]u8, value: &[]u8): !void;
    fn append(_: auto, name: &[]u8, value: &[]u8): !void;
    fn addIncoming(_: auto, name: &[]u8, value: &[]u8): !void;
    fn removeLower(_: auto, lower: &[]u8);
    fn remove(_: auto, name: &[]u8): !void;
    fn get(name: &[]u8): (&[]u8)?;
    fn has(name: &[]u8): bool;
    fn getAll(alloc: std.mem.Allocator, name: &[]u8): ![]&[]u8;
    fn clone(alloc: std.mem.Allocator): !HeaderMap;
    fn count(): usize;
}

export class SimulateOptions {
    end: bool,
    split: bool,
    error_event: bool,
    close_event: bool,
    fn defaults(): SimulateOptions;
}

export class MockSocket {
    remote_address: &[]u8,
    destroyed: bool,
    encrypted: bool,
    fn init(remote_address: &[]u8): MockSocket;
}

export class InjectOptions {
    url: (&[]u8)?,
    path: (&[]u8)?,
    method: &[]u8,
    headers: &[]HeaderPair,
    query_str: (&[]u8)?,
    query_params: &[]QueryParam,
    cookies: &[]RequestCookie,
    authority: (&[]u8)?,
    remote_address: &[]u8,
    payload: (&[]u8)?,
    is_json_payload: bool,
    form_data: (&FormData)?,
    simulate: SimulateOptions,
    validate: bool,
    auto_start: bool,
    payload_as_stream: bool,
    aborted: bool,
    fn fromUrl(url: &[]u8): InjectOptions;
}

export class InjectRequest {
    alloc: std.mem.Allocator,
    method: []u8,
    url: []u8,
    pathname: []u8,
    http_version: &[]u8,
    headers: HeaderMap,
    raw_headers: std.ArrayListUnmanaged([]u8),
    socket: MockSocket,
    payload: []u8,
    read_pos: usize,
    complete: bool,
    aborted: bool,
    destroyed: bool,
    simulate: SimulateOptions,
    payload_as_stream: bool,
    is_light_my_request: bool,
    fn build(alloc: std.mem.Allocator, opts: InjectOptions): !InjectRequest;
    fn deinit(_: auto);
    fn readChunk(_: auto, max_bytes: usize): (&[]u8)?;
    fn readAll(_: auto): &[]u8;
    fn destroy(_: auto);
}

export fn defaultStatusMessage(code: u16): &[]u8;
export class InjectResponse {
    alloc: std.mem.Allocator,
    status_code: u16,
    status_message: (&[]u8)?,
    headers: HeaderMap,
    trailers: HeaderMap,
    body_buf: std.ArrayListUnmanaged(u8),
    headers_sent: bool,
    finished: bool,
    destroyed: bool,
    destroy_error: (&[]u8)?,
    is_head_request: bool,
    is_light_my_request: bool,
    fn init(alloc: std.mem.Allocator, req: &InjectRequest): InjectResponse;
    fn deinit(_: auto);
    fn hasBody(): bool;
    fn setHeader(_: auto, name: &[]u8, value: &[]u8): !void;
    fn appendHeader(_: auto, name: &[]u8, value: &[]u8): !void;
    fn getHeader(name: &[]u8): (&[]u8)?;
    fn removeHeader(_: auto, name: &[]u8): !void;
    fn writeHead(_: auto, status_code: u16, reason: (&[]u8)?, hdrs: &[]HeaderPair): !void;
    fn write(_: auto, data: &[]u8): !bool;
    fn end(_: auto, data: (&[]u8)?): !void;
    fn addTrailers(_: auto, pairs: &[]HeaderPair): !void;
    fn destroy(_: auto, err_msg: (&[]u8)?);
}

export class CompletedResponse {
    alloc: std.mem.Allocator,
    status_code: u16,
    status_message: &[]u8,
    headers: HeaderMap,
    trailers: HeaderMap,
    raw_payload: []u8,
    cookies: []ResponseCookie,
    is_light_my_request: bool,
    fn fromInjectResponse(alloc: std.mem.Allocator, res: &InjectResponse): !CompletedResponse;
    fn deinit(_: auto);
    fn payload(): &[]u8;
    fn body(): &[]u8;
    fn header(name: &[]u8): (&[]u8)?;
    fn cookie(name: &[]u8): ResponseCookie?;
}

export error InjectError { InvalidOptions, AlreadyInvoked, RequestAborted, ConnectionReset }

export fn isInjectionRequest(req: &InjectRequest): bool;
export fn isInjectionResponse(res: &InjectResponse): bool;
export fn validateOptions(alloc: std.mem.Allocator, opts: InjectOptions): !void;
export fn doInject(alloc: std.mem.Allocator, dispatch: DispatchFn, ctx: &mut anyopaque, opts: InjectOptions): !CompletedResponse;
export class InjectChain {
    alloc: std.mem.Allocator,
    dispatch: DispatchFn,
    ctx: &mut anyopaque,
    url_val: (&[]u8)?,
    method_val: &[]u8,
    headers_list: std.ArrayListUnmanaged(HeaderPair),
    query_str_val: (&[]u8)?,
    query_list: std.ArrayListUnmanaged(QueryParam),
    cookies_list: std.ArrayListUnmanaged(RequestCookie),
    payload_val: (&[]u8)?,
    is_json_payload: bool,
    form_data_val: (&FormData)?,
    authority_val: (&[]u8)?,
    remote_addr_val: &[]u8,
    simulate_val: SimulateOptions,
    validate_val: bool,
    aborted_val: bool,
    has_invoked: bool,
    fn init(alloc: std.mem.Allocator, dispatch: DispatchFn, ctx: &mut anyopaque, base_opts: InjectOptions): !InjectChain;
    fn deinit(_: auto);
    fn setMethodUrl(_: auto, method: &[]u8, url: &[]u8): !&mut InjectChain;
    fn get(_: auto, url: &[]u8): !&mut InjectChain;
    fn post(_: auto, url: &[]u8): !&mut InjectChain;
    fn put(_: auto, url: &[]u8): !&mut InjectChain;
    fn delete(_: auto, url: &[]u8): !&mut InjectChain;
    fn patch(_: auto, url: &[]u8): !&mut InjectChain;
    fn head(_: auto, url: &[]u8): !&mut InjectChain;
    fn options(_: auto, url: &[]u8): !&mut InjectChain;
    fn trace(_: auto, url: &[]u8): !&mut InjectChain;
    fn header(_: auto, name: &[]u8, value: &[]u8): !&mut InjectChain;
    fn headers(_: auto, pairs: &[]HeaderPair): !&mut InjectChain;
    fn query(_: auto, query_str: &[]u8): !&mut InjectChain;
    fn queryParam(_: auto, key: &[]u8, value: &[]u8): !&mut InjectChain;
    fn payload(_: auto, data: &[]u8): !&mut InjectChain;
    fn body(_: auto, data: &[]u8): !&mut InjectChain;
    fn jsonBody(_: auto, json_str: &[]u8): !&mut InjectChain;
    fn formData(_: auto, fd: &FormData): !&mut InjectChain;
    fn cookie(_: auto, c: RequestCookie): !&mut InjectChain;
    fn cookies(_: auto, list: &[]RequestCookie): !&mut InjectChain;
    fn remoteAddress(_: auto, addr: &[]u8): !&mut InjectChain;
    fn authority(_: auto, auth: &[]u8): !&mut InjectChain;
    fn end(_: auto): !CompletedResponse;
}

export fn inject(alloc: std.mem.Allocator, dispatch: DispatchFn, ctx: &mut anyopaque, opts: InjectOptions): !InjectChain;
export class BoundInject {
    alloc: std.mem.Allocator,
    dispatch: DispatchFn,
    ctx: &mut anyopaque,
    defaults: InjectOptions,
    fn init(alloc: std.mem.Allocator, dispatch: DispatchFn, ctx: &mut anyopaque, defaults: InjectOptions): BoundInject;
    fn chain(): !InjectChain;
    fn run(override_opts: InjectOptions): !CompletedResponse;
}

export fn bindInject(alloc: std.mem.Allocator, dispatch: DispatchFn, ctx: &mut anyopaque, defaults: InjectOptions): BoundInject;
