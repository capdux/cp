// Type definitions for CP

export error GoogleApiError { MissingRequiredParameter, InvalidUrlTemplate, InvalidDiscoveryDocument, UnknownApiVersion, UnsupportedMethod, HttpStatusError, InvalidMediaUpload, OutOfMemory }

export fn isBrowser(): bool;
export class HeaderEntry {
    name: []u8,
    value: []u8,
}

export class ParamEntry {
    key: []u8,
    value: []u8,
}

export class UserAgentDirective {
    product: &[]u8,
    version: &[]u8,
    comment: (&[]u8)?,
}

export class SchemaParameter {
    name: &[]u8,
    location: &[]u8,
    required: bool,
    repeated: bool,
    param_type: &[]u8,
}

export class SchemaMediaUpload {
    accept: &[]&[]u8,
    max_size: (&[]u8)?,
    simple_path: (&[]u8)?,
    resumable_path: (&[]u8)?,
}

export class SchemaMethod {
    id: &[]u8,
    path: &[]u8,
    flat_path: (&[]u8)?,
    http_method: &[]u8,
    description: (&[]u8)?,
    parameter_order: &[]&[]u8,
    supports_media_upload: bool,
    supports_media_download: bool,
    media_upload: SchemaMediaUpload?,
}

export class SchemaResource {
    name: &[]u8,
    methods: std.ArrayList(SchemaMethod),
    resources: std.ArrayList(SchemaResource),
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn findMethod(method_name: &[]u8): SchemaMethod?;
}

export class Schema {
    name: &[]u8,
    version: &[]u8,
    root_url: &[]u8,
    service_path: &[]u8,
    base_path: &[]u8,
    title: (&[]u8)?,
    methods: std.ArrayList(SchemaMethod),
    resources: std.ArrayList(SchemaResource),
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn fullBaseUrl(allocator: std.mem.Allocator): ![]u8;
}

export class MediaUploadInput {
    mime_type: (&[]u8)?,
    body: (&[]u8)?,
}

export class GlobalOptions {
    root_url: (&[]u8)?,
    api_key: (&[]u8)?,
    access_token: (&[]u8)?,
    user_agent_directives: &[]UserAgentDirective,
    timeout_ms: u32,
    retry: bool,
    http2: bool,
    quota_project_id: (&[]u8)?,
    universe_domain: &[]u8,
}

export class APIRequestParams {
    url: &[]u8,
    method: &[]u8,
    media_url: (&[]u8)?,
    path_params: &[]&[]u8,
    required_params: &[]&[]u8,
    params: &[]ParamEntry,
    headers: &[]HeaderEntry,
    request_body: (&[]u8)?,
    resource_body: (&[]u8)?,
    media: MediaUploadInput?,
    global_options: GlobalOptions,
    service_options: GlobalOptions,
    call_options: GlobalOptions,
}

export class PreparedRequest {
    method: &[]u8,
    url: []u8,
    headers: std.ArrayList(HeaderEntry),
    body: ([]u8)?,
    use_http2: bool,
    timeout_ms: u32,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn setHeader(_: auto, allocator: std.mem.Allocator, name: &[]u8, value: &[]u8): !void;
    fn getHeader(name: &[]u8): (&[]u8)?;
}

export class GaxiosResponse {
    status: u16,
    status_text: &[]u8,
    headers: std.ArrayList(HeaderEntry),
    data: &[]u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn isOk(): bool;
}

export class GaxiosError {
    message: &[]u8,
    status: u16,
    code: (&[]u8)?,
    fn init(message: &[]u8, status: u16): GaxiosError;
}

export fn encodeWithSlashes(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export fn encodeWithoutSlashes(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export enum WildcardKind {
    SingleSegment,
    MultiSegment
}

export class TemplateWildcard {
    name: []u8,
    kind: WildcardKind,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn extractWildcards(allocator: std.mem.Allocator, url_template: &[]u8): ![]TemplateWildcard;
export fn expandUrlTemplate(allocator: std.mem.Allocator, url_template: &[]u8, params: &[]ParamEntry): ![]u8;
export fn serializeQueryParams(allocator: std.mem.Allocator, params: &[]ParamEntry, exclude_keys: &[]&[]u8): ![]u8;
export fn headersToClassicHeaders(allocator: std.mem.Allocator, headers: &[]HeaderEntry): !std.ArrayList(HeaderEntry);
export fn formatUserAgent(allocator: std.mem.Allocator, directives: &[]UserAgentDirective): ![]u8;
export fn getMissingParams(allocator: std.mem.Allocator, params: &[]ParamEntry, required: &[]&[]u8): !([]&[]u8)?;
export fn mergeGlobalOptions(base: GlobalOptions, service: GlobalOptions, call: GlobalOptions): GlobalOptions;
export fn generateBoundary(allocator: std.mem.Allocator): ![]u8;
export class MultipartPayload {
    boundary: []u8,
    content_type: []u8,
    body: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn buildMultipartRelatedBody(allocator: std.mem.Allocator, metadata_json: &[]u8, media_mime: &[]u8, media_body: &[]u8): !MultipartPayload;
export fn createAPIRequest(allocator: std.mem.Allocator, parameters: APIRequestParams): !PreparedRequest;
export class DiscoveryOptions {
    debug: bool,
    include_private: bool,
}

export class Discovery {
    options: DiscoveryOptions,
    fn init(options: DiscoveryOptions): Discovery;
    fn parseSchemaJson(allocator: std.mem.Allocator, json_text: &[]u8): !Schema;
    fn discoverFromFile(allocator: std.mem.Allocator, file_path: &[]u8): !Schema;
}

export class Endpoint {
    options: GlobalOptions,
    fn init(options: GlobalOptions): Endpoint;
    fn resolveMethod(schema: &Schema, dotted_path: &[]u8): SchemaMethod?;
    fn makeMethodRequest(allocator: std.mem.Allocator, schema: &Schema, method: SchemaMethod, params: &[]ParamEntry, request_body: (&[]u8)?, media: MediaUploadInput?, call_options: GlobalOptions): !PreparedRequest;
}

export class ApiVersionEntry {
    api_name: &[]u8,
    version: &[]u8,
    root_url: &[]u8,
}

export class ApiIndex {
    entries: std.ArrayList(ApiVersionEntry),
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn register(_: auto, allocator: std.mem.Allocator, api_name: &[]u8, version: &[]u8, root_url: &[]u8): !void;
    fn getAPI(api_name: &[]u8, version: &[]u8): !ApiVersionEntry;
}

export fn validateStatus(status: u16): bool;
export class Http2Session {
    host: []u8,
    active_streams: usize,
    closed: bool,
    last_used_ms: i64,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class Http2SessionPool {
    sessions: std.ArrayList(Http2Session),
    idle_timeout_ms: i64,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn getOrCreateSession(_: auto, allocator: std.mem.Allocator, host: &[]u8, now_ms: i64): !&mut Http2Session;
    fn closeSession(_: auto, host: &[]u8): bool;
    fn activeSessionCount(): usize;
    fn evictIdle(_: auto, now_ms: i64): usize;
}

export fn buildHttp2Headers(allocator: std.mem.Allocator, req: &PreparedRequest, response_type: &[]u8): !std.ArrayList(HeaderEntry);
export enum AuthKind {
    None,
    ApiKey,
    OAuth2,
    JwtServiceAccount,
    ComputeMetadata,
    ExternalAccount
}

export class AuthPlus {
    kind: AuthKind,
    access_token: (&[]u8)?,
    api_key: (&[]u8)?,
    project_id: (&[]u8)?,
    quota_project_id: (&[]u8)?,
    scopes: &[]&[]u8,
    fn withOAuth2Token(token: &[]u8, project_id: (&[]u8)?): AuthPlus;
    fn withApiKey(api_key: &[]u8): AuthPlus;
    fn withServiceAccount(token: &[]u8, project_id: &[]u8, scopes: &[]&[]u8): AuthPlus;
    fn getRequestHeaders(allocator: std.mem.Allocator): !std.ArrayList(HeaderEntry);
}

