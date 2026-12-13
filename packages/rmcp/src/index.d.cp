// Type definitions for CP

export enum ProtocolVersion {
    V2024_11_05,
    V2025_03_26,
    V2025_06_18,
    V2025_11_25
}

export fn protocolVersionStr(v: ProtocolVersion): &[]u8;
export fn parseProtocolVersion(s: &[]u8): ProtocolVersion?;
export class ErrorData {
    code: i32,
    message: &[]u8,
    data_json: (&[]u8)?,
    fn init(code: i32, msg: &[]u8): ErrorData;
    fn parseError(msg: &[]u8): ErrorData;
    fn invalidRequest(msg: &[]u8): ErrorData;
    fn methodNotFound(msg: &[]u8): ErrorData;
    fn invalidParams(msg: &[]u8): ErrorData;
    fn internalError(msg: &[]u8): ErrorData;
    fn resourceNotFound(msg: &[]u8): ErrorData;
}

export enum RequestIdKind {
    Number,
    String
}

export class RequestId {
    kind: RequestIdKind,
    num_val: i64,
    str_val: &[]u8,
    fn number(n: i64): RequestId;
    fn string(s: &[]u8): RequestId;
    fn equals(other: RequestId): bool;
}

export class JsonRpcRequest {
    id: RequestId,
    method: &[]u8,
    params_json: &[]u8,
    fn init(id: RequestId, method: &[]u8, params_json: &[]u8): JsonRpcRequest;
    fn formatJson(out: []u8): usize;
}

export class JsonRpcResponse {
    id: RequestId,
    is_error: bool,
    result_json: &[]u8,
    err: ErrorData,
    fn ok(id: RequestId, result_json: &[]u8): JsonRpcResponse;
    fn fail(id: RequestId, err: ErrorData): JsonRpcResponse;
    fn formatJson(out: []u8): usize;
}

export class JsonRpcNotification {
    method: &[]u8,
    params_json: &[]u8,
    fn init(method: &[]u8, params_json: &[]u8): JsonRpcNotification;
}

export class Implementation {
    impl_name: &[]u8,
    impl_version: &[]u8,
    title: (&[]u8)?,
    website_url: (&[]u8)?,
    fn init(in_name: &[]u8, in_ver: &[]u8): Implementation;
}

export class ClientCapabilities {
    roots_list_changed: bool,
    sampling_enabled: bool,
    elicitation_enabled: bool,
    tasks_enabled: bool,
    experimental_enabled: bool,
    fn init(): ClientCapabilities;
    fn withRoots(_: auto, list_changed: bool): &mut ClientCapabilities;
    fn withSampling(_: auto): &mut ClientCapabilities;
    fn withElicitation(_: auto): &mut ClientCapabilities;
    fn withTasks(_: auto): &mut ClientCapabilities;
}

export class ServerCapabilities {
    tools_enabled: bool,
    tools_list_changed: bool,
    resources_enabled: bool,
    resources_subscribe: bool,
    resources_list_changed: bool,
    prompts_enabled: bool,
    prompts_list_changed: bool,
    logging_enabled: bool,
    completions_enabled: bool,
    tasks_enabled: bool,
    fn init(): ServerCapabilities;
    fn enableTools(_: auto, list_changed: bool): &mut ServerCapabilities;
    fn enableResources(_: auto, subscribe: bool, list_changed: bool): &mut ServerCapabilities;
    fn enablePrompts(_: auto, list_changed: bool): &mut ServerCapabilities;
    fn enableLogging(_: auto): &mut ServerCapabilities;
    fn enableCompletions(_: auto): &mut ServerCapabilities;
    fn enableTasks(_: auto): &mut ServerCapabilities;
}

export class InitializeRequestParam {
    protocol_version: ProtocolVersion,
    capabilities: ClientCapabilities,
    client_info: Implementation,
    fn init(client_info: Implementation): InitializeRequestParam;
}

export class InitializeResult {
    protocol_version: ProtocolVersion,
    capabilities: ServerCapabilities,
    server_info: Implementation,
    instructions: (&[]u8)?,
    fn init(server_info: Implementation, caps: ServerCapabilities): InitializeResult;
}

export enum LoggingLevel {
    Debug,
    Info,
    Notice,
    Warning,
    Error,
    Critical,
    Alert,
    Emergency
}

export fn loggingLevelStr(lvl: LoggingLevel): &[]u8;
export enum Role {
    User,
    Assistant
}

export enum ContentKind {
    Text,
    Image,
    Audio,
    Resource,
    ResourceLink
}

export class Content {
    kind: ContentKind,
    text: &[]u8,
    mime_type: &[]u8,
    uri: &[]u8,
    fn textContent(s: &[]u8): Content;
    fn imageContent(data_b64: &[]u8, mime: &[]u8): Content;
    fn resourceLink(uri: &[]u8, mime: &[]u8): Content;
}

export class ToolAnnotations {
    title: (&[]u8)?,
    read_only_hint: bool,
    destructive_hint: bool,
    idempotent_hint: bool,
    open_world_hint: bool,
    fn init(): ToolAnnotations;
}

export class Tool {
    tool_name: &[]u8,
    description: &[]u8,
    input_schema_json: &[]u8,
    output_schema_json: (&[]u8)?,
    annotations: ToolAnnotations,
    fn init(in_name: &[]u8, desc: &[]u8, schema: &[]u8): Tool;
}

export class CallToolResult {
    contents: [8]Content,
    content_count: usize,
    is_error: bool,
    structured_json: (&[]u8)?,
    fn success(text: &[]u8): CallToolResult;
    fn failure(msg: &[]u8): CallToolResult;
    fn firstText(): &[]u8;
}

export class Resource {
    uri: &[]u8,
    res_name: &[]u8,
    description: (&[]u8)?,
    mime_type: (&[]u8)?,
    content_text: &[]u8,
    fn init(uri: &[]u8, in_name: &[]u8, mime: &[]u8, body: &[]u8): Resource;
}

export class PromptArgument {
    arg_name: &[]u8,
    description: &[]u8,
    required: bool,
}

export class Prompt {
    prompt_name: &[]u8,
    description: &[]u8,
    template_text: &[]u8,
    arg_count: usize,
    fn init(in_name: &[]u8, desc: &[]u8, tmpl: &[]u8): Prompt;
}

export enum ElicitationFieldType {
    String,
    Number,
    Integer,
    Boolean,
    Enum
}

export class ElicitationField {
    field_name: &[]u8,
    field_type: ElicitationFieldType,
    required: bool,
    description: &[]u8,
}

export class ElicitationSchema {
    title: &[]u8,
    fields: [16]ElicitationField,
    field_count: usize,
    fn init(title: &[]u8): ElicitationSchema;
    fn addField(_: auto, fname: &[]u8, ftype: ElicitationFieldType, req: bool, desc: &[]u8): bool;
}

export class SkillDescriptor {
    skill_id: &[]u8,
    title: &[]u8,
    version: &[]u8,
    summary: &[]u8,
    fn init(id: &[]u8, title: &[]u8, ver: &[]u8, summary: &[]u8): SkillDescriptor;
}

export enum TaskStatus {
    Working,
    InputRequired,
    Completed,
    Failed,
    Cancelled
}

export class McpTask {
    task_id: u64,
    method: &[]u8,
    status: TaskStatus,
    progress: f64,
    total: f64,
    result_text: &[]u8,
    fn init(id: u64, method: &[]u8): McpTask;
    fn complete(_: auto, res: &[]u8);
    fn fail(_: auto, reason: &[]u8);
    fn cancel(_: auto);
    fn isTerminal(): bool;
}

export enum AuthGrantType {
    AuthorizationCode,
    ClientCredentials,
    RefreshToken,
    JwtBearer
}

export class OAuthMetadata {
    issuer: &[]u8,
    authorization_endpoint: &[]u8,
    token_endpoint: &[]u8,
    registration_endpoint: (&[]u8)?,
    pkce_s256_supported: bool,
    fn init(issuer: &[]u8, auth_ep: &[]u8, token_ep: &[]u8): OAuthMetadata;
    fn validate(): bool;
}

export class OAuthToken {
    access_token: &[]u8,
    token_type: &[]u8,
    expires_in_secs: u64,
    issued_at_secs: u64,
    refresh_token: (&[]u8)?,
    scope: (&[]u8)?,
    fn bearer(token: &[]u8, expires_in: u64, now_secs: u64): OAuthToken;
    fn isExpired(now_secs: u64, skew_secs: u64): bool;
}

export class PkceChallenge {
    verifier_buf: [64]u8,
    verifier_len: usize,
    challenge_hex_buf: [64]u8,
    challenge_len: usize,
    method: &[]u8,
    fn generate(seed: &[]u8): PkceChallenge;
    fn verifier(_: auto): &[]u8;
    fn challengeHex(_: auto): &[]u8;
}

export class SseEvent {
    event_type: &[]u8,
    event_id: &[]u8,
    data: &[]u8,
    retry_ms: u64,
    fn parse(frame: &[]u8): SseEvent;
    fn format(out: []u8): usize;
}

export class HttpSession {
    session_id: &[]u8,
    protocol_version: &[]u8,
    last_event_id: u64,
    active: bool,
    created_at: u64,
    fn init(sid: &[]u8, ver: &[]u8, ts: u64): HttpSession;
}

export class LocalSessionManager {
    sessions: [32]HttpSession,
    count: usize,
    fn init(): LocalSessionManager;
    fn createSession(_: auto, sid: &[]u8, ver: &[]u8, ts: u64): bool;
    fn hasSession(sid: &[]u8): bool;
    fn closeSession(_: auto, sid: &[]u8): bool;
    fn activeCount(): usize;
}

export class ToolRouter {
    tools: [32]Tool,
    count: usize,
    fn init(): ToolRouter;
    fn addTool(_: auto, t: Tool): bool;
    fn hasTool(name: &[]u8): bool;
    fn listCount(): usize;
}

export class ResourceRegistry {
    resources: [32]Resource,
    count: usize,
    fn init(): ResourceRegistry;
    fn addResource(_: auto, r: Resource): bool;
    fn readResource(uri: &[]u8): (&[]u8)?;
}

export class PromptRouter {
    prompts: [32]Prompt,
    count: usize,
    fn init(): PromptRouter;
    fn addPrompt(_: auto, p: Prompt): bool;
    fn getPrompt(name: &[]u8): (&[]u8)?;
}

export class SkillCatalog {
    skills: [32]SkillDescriptor,
    count: usize,
    fn init(): SkillCatalog;
    fn register(_: auto, sk: SkillDescriptor): bool;
    fn find(skill_id: &[]u8): SkillDescriptor?;
}

export class TaskManager {
    tasks: [32]McpTask,
    count: usize,
    next_id: u64,
    fn init(): TaskManager;
    fn spawn(_: auto, method: &[]u8): u64;
    fn complete(_: auto, id: u64, result_text: &[]u8): bool;
    fn cancel(_: auto, id: u64): bool;
    fn getStatus(id: u64): TaskStatus?;
}

export class McpServer {
    server_info: Implementation,
    capabilities: ServerCapabilities,
    initialized: bool,
    tools: ToolRouter,
    resources: ResourceRegistry,
    prompts: PromptRouter,
    skills: SkillCatalog,
    tasks: TaskManager,
    requests_handled: u64,
    fn init(name: &[]u8, ver: &[]u8): McpServer;
    fn handleInitialize(_: auto, req: InitializeRequestParam): InitializeResult;
    fn handleRequest(_: auto, req: JsonRpcRequest): JsonRpcResponse;
    fn callTool(_: auto, name: &[]u8, args_json: &[]u8): CallToolResult;
}

export class RmcpSpec01Entry {
    module_path: &[]u8,
    item_kind: &[]u8,
    symbol_name: &[]u8,
    upstream_file_loc: u32,
    jsonrpc_compatible: bool,
    mcp_2025_ready: bool,
}

export fn lookupRmcpSpec01(qualified: &[]u8): RmcpSpec01Entry?;
export class RmcpSpec02Entry {
    module_path: &[]u8,
    item_kind: &[]u8,
    symbol_name: &[]u8,
    upstream_file_loc: u32,
    jsonrpc_compatible: bool,
    mcp_2025_ready: bool,
}

export fn lookupRmcpSpec02(qualified: &[]u8): RmcpSpec02Entry?;
export class RmcpSpec03Entry {
    module_path: &[]u8,
    item_kind: &[]u8,
    symbol_name: &[]u8,
    upstream_file_loc: u32,
    jsonrpc_compatible: bool,
    mcp_2025_ready: bool,
}

export fn lookupRmcpSpec03(qualified: &[]u8): RmcpSpec03Entry?;
export class RmcpSpec04Entry {
    module_path: &[]u8,
    item_kind: &[]u8,
    symbol_name: &[]u8,
    upstream_file_loc: u32,
    jsonrpc_compatible: bool,
    mcp_2025_ready: bool,
}

export fn lookupRmcpSpec04(qualified: &[]u8): RmcpSpec04Entry?;
export class RmcpSpec05Entry {
    module_path: &[]u8,
    item_kind: &[]u8,
    symbol_name: &[]u8,
    upstream_file_loc: u32,
    jsonrpc_compatible: bool,
    mcp_2025_ready: bool,
}

export fn lookupRmcpSpec05(qualified: &[]u8): RmcpSpec05Entry?;
export class RmcpSpec06Entry {
    module_path: &[]u8,
    item_kind: &[]u8,
    symbol_name: &[]u8,
    upstream_file_loc: u32,
    jsonrpc_compatible: bool,
    mcp_2025_ready: bool,
}

export fn lookupRmcpSpec06(qualified: &[]u8): RmcpSpec06Entry?;
export class RmcpSpec07Entry {
    module_path: &[]u8,
    item_kind: &[]u8,
    symbol_name: &[]u8,
    upstream_file_loc: u32,
    jsonrpc_compatible: bool,
    mcp_2025_ready: bool,
}

export fn lookupRmcpSpec07(qualified: &[]u8): RmcpSpec07Entry?;
export class RmcpSpec08Entry {
    module_path: &[]u8,
    item_kind: &[]u8,
    symbol_name: &[]u8,
    upstream_file_loc: u32,
    jsonrpc_compatible: bool,
    mcp_2025_ready: bool,
}

export fn lookupRmcpSpec08(qualified: &[]u8): RmcpSpec08Entry?;
export class RmcpSpec09Entry {
    module_path: &[]u8,
    item_kind: &[]u8,
    symbol_name: &[]u8,
    upstream_file_loc: u32,
    jsonrpc_compatible: bool,
    mcp_2025_ready: bool,
}

export fn lookupRmcpSpec09(qualified: &[]u8): RmcpSpec09Entry?;
export class RmcpSpec10Entry {
    module_path: &[]u8,
    item_kind: &[]u8,
    symbol_name: &[]u8,
    upstream_file_loc: u32,
    jsonrpc_compatible: bool,
    mcp_2025_ready: bool,
}

export fn lookupRmcpSpec10(qualified: &[]u8): RmcpSpec10Entry?;
export class RmcpSpec11Entry {
    module_path: &[]u8,
    item_kind: &[]u8,
    symbol_name: &[]u8,
    upstream_file_loc: u32,
    jsonrpc_compatible: bool,
    mcp_2025_ready: bool,
}

export fn lookupRmcpSpec11(qualified: &[]u8): RmcpSpec11Entry?;
export class RmcpSpec12Entry {
    module_path: &[]u8,
    item_kind: &[]u8,
    symbol_name: &[]u8,
    upstream_file_loc: u32,
    jsonrpc_compatible: bool,
    mcp_2025_ready: bool,
}

export fn lookupRmcpSpec12(qualified: &[]u8): RmcpSpec12Entry?;
export class RmcpSpec13Entry {
    module_path: &[]u8,
    item_kind: &[]u8,
    symbol_name: &[]u8,
    upstream_file_loc: u32,
    jsonrpc_compatible: bool,
    mcp_2025_ready: bool,
}

export fn lookupRmcpSpec13(qualified: &[]u8): RmcpSpec13Entry?;
export class RmcpSpec14Entry {
    module_path: &[]u8,
    item_kind: &[]u8,
    symbol_name: &[]u8,
    upstream_file_loc: u32,
    jsonrpc_compatible: bool,
    mcp_2025_ready: bool,
}

export fn lookupRmcpSpec14(qualified: &[]u8): RmcpSpec14Entry?;
export class RmcpSpec15Entry {
    module_path: &[]u8,
    item_kind: &[]u8,
    symbol_name: &[]u8,
    upstream_file_loc: u32,
    jsonrpc_compatible: bool,
    mcp_2025_ready: bool,
}

export fn lookupRmcpSpec15(qualified: &[]u8): RmcpSpec15Entry?;
export class RmcpSpec16Entry {
    module_path: &[]u8,
    item_kind: &[]u8,
    symbol_name: &[]u8,
    upstream_file_loc: u32,
    jsonrpc_compatible: bool,
    mcp_2025_ready: bool,
}

export fn lookupRmcpSpec16(qualified: &[]u8): RmcpSpec16Entry?;
export class RmcpSpec17Entry {
    module_path: &[]u8,
    item_kind: &[]u8,
    symbol_name: &[]u8,
    upstream_file_loc: u32,
    jsonrpc_compatible: bool,
    mcp_2025_ready: bool,
}

export fn lookupRmcpSpec17(qualified: &[]u8): RmcpSpec17Entry?;
export class RmcpSpec18Entry {
    module_path: &[]u8,
    item_kind: &[]u8,
    symbol_name: &[]u8,
    upstream_file_loc: u32,
    jsonrpc_compatible: bool,
    mcp_2025_ready: bool,
}

export fn lookupRmcpSpec18(qualified: &[]u8): RmcpSpec18Entry?;
export class RmcpSpec19Entry {
    module_path: &[]u8,
    item_kind: &[]u8,
    symbol_name: &[]u8,
    upstream_file_loc: u32,
    jsonrpc_compatible: bool,
    mcp_2025_ready: bool,
}

export fn lookupRmcpSpec19(qualified: &[]u8): RmcpSpec19Entry?;
export class RmcpSpec20Entry {
    module_path: &[]u8,
    item_kind: &[]u8,
    symbol_name: &[]u8,
    upstream_file_loc: u32,
    jsonrpc_compatible: bool,
    mcp_2025_ready: bool,
}

export fn lookupRmcpSpec20(qualified: &[]u8): RmcpSpec20Entry?;
export class RmcpSpec21Entry {
    module_path: &[]u8,
    item_kind: &[]u8,
    symbol_name: &[]u8,
    upstream_file_loc: u32,
    jsonrpc_compatible: bool,
    mcp_2025_ready: bool,
}

export fn lookupRmcpSpec21(qualified: &[]u8): RmcpSpec21Entry?;
export class RmcpSpec22Entry {
    module_path: &[]u8,
    item_kind: &[]u8,
    symbol_name: &[]u8,
    upstream_file_loc: u32,
    jsonrpc_compatible: bool,
    mcp_2025_ready: bool,
}

export fn lookupRmcpSpec22(qualified: &[]u8): RmcpSpec22Entry?;
export class RmcpSpec23Entry {
    module_path: &[]u8,
    item_kind: &[]u8,
    symbol_name: &[]u8,
    upstream_file_loc: u32,
    jsonrpc_compatible: bool,
    mcp_2025_ready: bool,
}

export fn lookupRmcpSpec23(qualified: &[]u8): RmcpSpec23Entry?;
export class RmcpSpec24Entry {
    module_path: &[]u8,
    item_kind: &[]u8,
    symbol_name: &[]u8,
    upstream_file_loc: u32,
    jsonrpc_compatible: bool,
    mcp_2025_ready: bool,
}

export fn lookupRmcpSpec24(qualified: &[]u8): RmcpSpec24Entry?;
export class RmcpSpec25Entry {
    module_path: &[]u8,
    item_kind: &[]u8,
    symbol_name: &[]u8,
    upstream_file_loc: u32,
    jsonrpc_compatible: bool,
    mcp_2025_ready: bool,
}

export fn lookupRmcpSpec25(qualified: &[]u8): RmcpSpec25Entry?;
export class McpConf01Rule {
    rule_id: u32,
    method: &[]u8,
    transport: &[]u8,
    requires_session: bool,
    requires_auth: bool,
    supports_sse: bool,
}

export fn confCount01(): usize;
export class McpConf02Rule {
    rule_id: u32,
    method: &[]u8,
    transport: &[]u8,
    requires_session: bool,
    requires_auth: bool,
    supports_sse: bool,
}

export fn confCount02(): usize;
export class McpConf03Rule {
    rule_id: u32,
    method: &[]u8,
    transport: &[]u8,
    requires_session: bool,
    requires_auth: bool,
    supports_sse: bool,
}

export fn confCount03(): usize;
export class McpConf04Rule {
    rule_id: u32,
    method: &[]u8,
    transport: &[]u8,
    requires_session: bool,
    requires_auth: bool,
    supports_sse: bool,
}

export fn confCount04(): usize;
export class McpConf05Rule {
    rule_id: u32,
    method: &[]u8,
    transport: &[]u8,
    requires_session: bool,
    requires_auth: bool,
    supports_sse: bool,
}

export fn confCount05(): usize;
export class McpConf06Rule {
    rule_id: u32,
    method: &[]u8,
    transport: &[]u8,
    requires_session: bool,
    requires_auth: bool,
    supports_sse: bool,
}

export fn confCount06(): usize;
export class McpConf07Rule {
    rule_id: u32,
    method: &[]u8,
    transport: &[]u8,
    requires_session: bool,
    requires_auth: bool,
    supports_sse: bool,
}

export fn confCount07(): usize;
export class McpConf08Rule {
    rule_id: u32,
    method: &[]u8,
    transport: &[]u8,
    requires_session: bool,
    requires_auth: bool,
    supports_sse: bool,
}

export fn confCount08(): usize;
export class McpConf09Rule {
    rule_id: u32,
    method: &[]u8,
    transport: &[]u8,
    requires_session: bool,
    requires_auth: bool,
    supports_sse: bool,
}

export fn confCount09(): usize;
export class McpConf10Rule {
    rule_id: u32,
    method: &[]u8,
    transport: &[]u8,
    requires_session: bool,
    requires_auth: bool,
    supports_sse: bool,
}

export fn confCount10(): usize;
export class McpConf11Rule {
    rule_id: u32,
    method: &[]u8,
    transport: &[]u8,
    requires_session: bool,
    requires_auth: bool,
    supports_sse: bool,
}

export fn confCount11(): usize;
export class McpConf12Rule {
    rule_id: u32,
    method: &[]u8,
    transport: &[]u8,
    requires_session: bool,
    requires_auth: bool,
    supports_sse: bool,
}

export fn confCount12(): usize;
export class McpConf13Rule {
    rule_id: u32,
    method: &[]u8,
    transport: &[]u8,
    requires_session: bool,
    requires_auth: bool,
    supports_sse: bool,
}

export fn confCount13(): usize;
export class McpConf14Rule {
    rule_id: u32,
    method: &[]u8,
    transport: &[]u8,
    requires_session: bool,
    requires_auth: bool,
    supports_sse: bool,
}

export fn confCount14(): usize;
