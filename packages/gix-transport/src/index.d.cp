// Type definitions for CP

export enum Protocol {
    V0 = 0,
    V1 = 1,
    V2 = 2
}

export enum Service {
    UploadPack,
    ReceivePack
}

export enum WriteMode {
    Binary,
    OneLfTerminatedLinePerWriteCall
}

export enum MessageKindTag {
    Flush,
    Delimiter,
    ResponseEnd,
    Text
}

export union(enum) MessageKind {
    Flush: void,
    Delimiter: void,
    ResponseEnd: void,
    Text: &[]u8,
    fn flush(): MessageKind;
    fn delimiter(): MessageKind;
    fn responseEnd(): MessageKind;
    fn text(bytes: &[]u8): MessageKind;
    fn fromPacketLineRef(line: PacketLineRef): MessageKind?;
    fn toPacketLineRef(): PacketLineRef;
    fn eql(other: MessageKind): bool;
}

export class ExtraParam {
    key: &[]u8,
    value: (&[]u8)?,
    fn keyValue(key: &[]u8, value: &[]u8): ExtraParam;
    fn keyOnly(key: &[]u8): ExtraParam;
    fn appendTo(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8)): bool;
}

export enum ErrorClass {
    None,
    Validation,
    Unsupported,
    Corruption,
    Unauthenticated,
    Retryable,
    NotFound,
    ResourceExhausted,
    PermissionDenied,
    Io
}

export enum IoErrorKind {
    Other,
    Interrupted,
    UnexpectedEof,
    TimedOut,
    BrokenPipe,
    AddrInUse,
    ConnectionAborted,
    ConnectionReset,
    ConnectionRefused,
    OutOfMemory,
    NotFound,
    PermissionDenied,
    InvalidInput
}

export class AuthenticationRequired {
    www_authenticate: std.ArrayListUnmanaged([]u8),
    fn init(): AuthenticationRequired;
    fn addChallenge(_: auto, alloc: std.mem.Allocator, value: &[]u8): bool;
    fn len(): usize;
    fn isEmpty(): bool;
    fn get(idx: usize): (&[]u8)?;
    fn classification(): ErrorClass;
    fn display(): &[]u8;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum TransportErrorKind {
    None,
    MissingHandshake,
    Io,
    Capabilities,
    LineDecode,
    ExpectedLine,
    ExpectedDataLine,
    AuthenticationUnsupported,
    AuthenticationRefused,
    UnsupportedProtocolVersion,
    InvokeProgram,
    Http,
    SshInvocation,
    AmbiguousPath
}

export class TransportError {
    kind: TransportErrorKind,
    io_kind: IoErrorKind,
    class_override: ErrorClass,
    explicit_retryable: bool,
    message: &[]u8,
    detail: &[]u8,
    owned_message: ([]u8)?,
    owned_detail: ([]u8)?,
    fn ok(): TransportError;
    fn isOk(): bool;
    fn missingHandshake(): TransportError;
    fn io(io_kind: IoErrorKind, detail: &[]u8): TransportError;
    fn capabilities(detail: &[]u8, err_class: ErrorClass): TransportError;
    fn lineDecode(detail: &[]u8): TransportError;
    fn expectedLine(expected: &[]u8): TransportError;
    fn expectedDataLine(): TransportError;
    fn authenticationUnsupported(): TransportError;
    fn authenticationRefused(reason: &[]u8): TransportError;
    fn unsupportedProtocolVersion(version: &[]u8): TransportError;
    fn unsupportedProtocolVersionOwned(alloc: std.mem.Allocator, version: &[]u8): TransportError;
    fn invokeProgram(command: &[]u8, io_kind: IoErrorKind): TransportError;
    fn http(detail: &[]u8, err_class: ErrorClass, io_kind: IoErrorKind, retryable: bool): TransportError;
    fn sshInvocation(detail: &[]u8, err_class: ErrorClass): TransportError;
    fn ambiguousPath(path: &[]u8): TransportError;
    fn ambiguousPathOwned(alloc: std.mem.Allocator, path: &[]u8): TransportError;
    fn classification(): ErrorClass;
    fn isValidation(): bool;
    fn isUnsupported(): bool;
    fn isCorrupted(): bool;
    fn isUnauthenticated(): bool;
    fn isNotFound(): bool;
    fn isResourceExhausted(): bool;
    fn isRetryable(): bool;
    fn canRetry(): bool;
    fn canRetryLenient(): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class CapabilityValueIter {
    remaining: &[]u8,
    done: bool,
    fn init(val: &[]u8): CapabilityValueIter;
    fn next(_: auto): (&[]u8)?;
}

export class Capability {
    raw: &[]u8,
    fn init(raw: &[]u8): Capability;
    fn name(): &[]u8;
    fn value(): (&[]u8)?;
    fn values(): CapabilityValueIter?;
    fn supports(want: &[]u8): bool?;
    fn asBytes(): &[]u8;
    fn eql(other: Capability): bool;
}

export class CapabilityIter {
    remaining: &[]u8,
    value_sep: u8,
    done: bool,
    fn init(data: &[]u8, value_sep: u8): CapabilityIter;
    fn next(_: auto): Capability?;
}

export class CapabilitiesFromBytesResult {
    ok: bool,
    capabilities: Capabilities,
    delimiter_pos: usize,
    err: TransportError,
    fn success(caps: Capabilities, delimiter_pos: usize): CapabilitiesFromBytesResult;
    fn fail(err: TransportError): CapabilitiesFromBytesResult;
}

export class CapabilitiesParseResult {
    ok: bool,
    capabilities: Capabilities,
    err: TransportError,
    fn success(caps: Capabilities): CapabilitiesParseResult;
    fn fail(err: TransportError): CapabilitiesParseResult;
}

export class ExtractProtocolResult {
    ok: bool,
    protocol: Protocol,
    err: TransportError,
}

export class Capabilities {
    data: []u8,
    value_sep: u8,
    owned: bool,
    fn defaultMinimal(alloc: std.mem.Allocator): Capabilities;
    fn fromBytes(alloc: std.mem.Allocator, bytes: &[]u8): CapabilitiesFromBytesResult;
    fn fromLines(alloc: std.mem.Allocator, lines_buf: &[]u8): CapabilitiesParseResult;
    fn extractProtocol(alloc: std.mem.Allocator, capabilities_or_version: TextRef): ExtractProtocolResult;
    fn contains(feature: &[]u8): bool;
    fn capability(name: &[]u8): Capability?;
    fn iter(): CapabilityIter;
    fn count(): usize;
    fn clone(alloc: std.mem.Allocator): Capabilities?;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class DetectedHandshake {
    ok: bool,
    capabilities: Capabilities,
    protocol: Protocol,
    has_refs: bool,
    err: TransportError,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn detectHandshakeFromIter(comptime R: type, alloc: std.mem.Allocator, rd: &mut StreamingPeekableIter(R)): DetectedHandshake;
export class HandleProgress {
    ctx: (&mut anyopaque)?,
    callback: ProgressCallback?,
    fn init(ctx: (&mut anyopaque)?, callback: ProgressCallback): HandleProgress;
    fn none(): HandleProgress;
    fn isSet(): bool;
    fn invoke(is_error: bool, text: &[]u8): ProgressAction;
}

export class PeekDataLineResult {
    has_line: bool,
    ok: bool,
    data: &[]u8,
    err: TransportError,
    fn none(): PeekDataLineResult;
    fn some(data: &[]u8): PeekDataLineResult;
    fn fail(err: TransportError): PeekDataLineResult;
}

export class ReadlineOutcome {
    has_line: bool,
    ok: bool,
    line: PacketLineRef,
    err: TransportError,
    fn none(): ReadlineOutcome;
    fn some(line: PacketLineRef): ReadlineOutcome;
    fn fail(err: TransportError): ReadlineOutcome;
}

export fn ExtendedPacketReader(comptime R: type): type;
export fn SetServiceResponse(comptime R: type): type;
export fn RequestWriter(comptime W: type, comptime R: type): type;
export class TransportUnitResult {
    ok: bool,
    err: TransportError,
    fn success(): TransportUnitResult;
    fn fail(err: TransportError): TransportUnitResult;
}

export class CommandCapability {
    name: &[]u8,
    value: (&[]u8)?,
    fn flag(name: &[]u8): CommandCapability;
    fn withValue(name: &[]u8, value: &[]u8): CommandCapability;
    fn formatInto(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8)): bool;
}

export fn invokeV2WithWriter(comptime W: type, comptime R: type, alloc: std.mem.Allocator, writer: &mut RequestWriter(W, R), command: &[]u8, capabilities: &[]CommandCapability, arguments: (&[]&[]u8)?): ExtendedPacketReader(R) ! PacketLineError;
export fn isProtocolVersionSupported(supported_versions: &[]Protocol, actual_protocol: Protocol): bool;
export class TransportInfo {
    url: &[]u8,
    persistent: bool,
    supports_auth: bool,
    supported_versions: &[]Protocol,
    fn supportsVersion(version: Protocol): bool;
    fn connectionPersistsAcrossMultipleRequests(): bool;
}

export enum AsyncTransportPhase {
    Idle,
    Handshaking,
    Ready,
    WritingRequest,
    ReadingResponse,
    Closed
}

export class AsyncTransportState {
    phase: AsyncTransportPhase,
    desired_version: Protocol,
    actual_version: Protocol,
    service: Service?,
    persistent: bool,
    trace: bool,
    bytes_sent: u64,
    bytes_received: u64,
    fn init(desired_version: Protocol, persistent: bool, trace: bool): AsyncTransportState;
    fn beginHandshake(_: auto, service: Service);
    fn completeHandshake(_: auto, actual_version: Protocol);
    fn beginRequest(_: auto): TransportUnitResult;
    fn beginResponse(_: auto);
    fn finishResponse(_: auto);
    fn close(_: auto);
    fn recordSent(_: auto, n: usize);
    fn recordReceived(_: auto, n: usize);
}

export class TransportWithoutIOVTable {
    setCredentials: &(&mut anyopaque, Credentials) => TransportUnitResult,
    toUrl: &(&mut anyopaque) => &[]u8,
    supportedProtocolVersions: &(&mut anyopaque) => &[]Protocol,
    connectionPersists: &(&mut anyopaque) => bool,
}

export class DynTransportWithoutIO {
    ctx: &mut anyopaque,
    vtable: &TransportWithoutIOVTable,
    fn setCredentials(_: auto, creds: Credentials): TransportUnitResult;
    fn toUrl(): &[]u8;
    fn supportedProtocolVersions(): &[]Protocol;
    fn connectionPersistsAcrossMultipleRequests(): bool;
}

export fn defaultSetCredentialsUnsupported(_: Credentials): TransportUnitResult;
export enum ConnectMode {
    Daemon,
    Process
}

export class VirtualHost {
    host: []u8,
    port: u16?,
    owned: bool,
    fn borrowed(host: &[]u8, port: u16?): VirtualHost;
    fn init(alloc: std.mem.Allocator, host: &[]u8, port: u16?): VirtualHost?;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ParseHostResult {
    ok: bool,
    vhost: VirtualHost,
    err: TransportError,
}

export fn parseVirtualHost(alloc: std.mem.Allocator, input: &[]u8): ParseHostResult;
export class ConnectMessageResult {
    ok: bool,
    bytes: []u8,
    err: TransportError,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn gitMessageConnect(alloc: std.mem.Allocator, service: Service, desired_version: Protocol, path: &[]u8, virtual_host: VirtualHost?, extra_parameters: &[]ExtraParam): ConnectMessageResult;
export class ConnectionState {
    path: []u8,
    virtual_host: VirtualHost?,
    desired_version: Protocol,
    custom_url: ([]u8)?,
    mode: ConnectMode,
    fn init(alloc: std.mem.Allocator, repository_path: &[]u8, virtual_host: VirtualHost?, desired_version: Protocol, mode: ConnectMode): ConnectionState?;
    fn setCustomUrl(_: auto, alloc: std.mem.Allocator, url: (&[]u8)?): bool;
    fn toUrlAlloc(alloc: std.mem.Allocator): ([]u8)?;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn GitConnection(comptime R: type, comptime W: type): type;
export enum SshErrorKind {
    None,
    UnsupportedScheme,
    AmbiguousHostName,
    PrepareCommand
}

export class SshError {
    kind: SshErrorKind,
    detail: &[]u8,
    owned_detail: ([]u8)?,
    fn ok(): SshError;
    fn unsupportedScheme(alloc: std.mem.Allocator, url_str: &[]u8): SshError;
    fn ambiguousHostName(alloc: std.mem.Allocator, host: &[]u8): SshError;
    fn prepareCommand(detail: &[]u8): SshError;
    fn classification(): ErrorClass;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum SshInvocationErrorKind {
    None,
    AmbiguousUserName,
    AmbiguousHostName,
    Unsupported
}

export class SshInvocationError {
    kind: SshInvocationErrorKind,
    value: &[]u8,
    function: &[]u8,
    owned_value: ([]u8)?,
    fn ok(): SshInvocationError;
    fn ambiguousUserName(alloc: std.mem.Allocator, user: &[]u8): SshInvocationError;
    fn ambiguousHostName(alloc: std.mem.Allocator, host: &[]u8): SshInvocationError;
    fn unsupported(alloc: std.mem.Allocator, command: &[]u8, function: &[]u8): SshInvocationError;
    fn classification(): ErrorClass;
    fn toTransportError(): TransportError;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class EnvPair {
    key: []u8,
    value: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum StdioMode {
    Inherit,
    Piped,
    Null
}

export class PreparedCommand {
    program: []u8,
    args: std.ArrayListUnmanaged([]u8),
    envs: std.ArrayListUnmanaged(EnvPair),
    remove_envs: std.ArrayListUnmanaged([]const u8),
    use_shell: bool,
    stdin_mode: StdioMode,
    stdout_mode: StdioMode,
    stderr_mode: StdioMode,
    fn init(alloc: std.mem.Allocator, program: &[]u8): PreparedCommand?;
    fn pushArg(_: auto, alloc: std.mem.Allocator, arg: &[]u8): bool;
    fn setEnv(_: auto, alloc: std.mem.Allocator, key: &[]u8, value: &[]u8): bool;
    fn removeEnv(_: auto, alloc: std.mem.Allocator, key: &[]u8): bool;
    fn getEnv(key: &[]u8): (&[]u8)?;
    fn hasArg(arg: &[]u8): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class PrepareInvocationResult {
    ok: bool,
    command: PreparedCommand,
    err: SshInvocationError,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class StderrLineClassification {
    matched: bool,
    io_kind: IoErrorKind,
    line: &[]u8,
}

export enum ProgramKind {
    Ssh,
    Plink,
    Putty,
    TortoisePlink,
    Simple
}

export class SshConnectOptions {
    command: (&[]u8)?,
    disallow_shell: bool,
    kind: ProgramKind?,
    fn defaultOptions(): SshConnectOptions;
    fn sshCommand(): &[]u8;
}

export class FeatureCheckResult {
    ok: bool,
    command: PreparedCommand,
    err: SshError,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn buildClientFeatureCheckCommand(alloc: std.mem.Allocator, ssh_cmd: &[]u8, url: Url, disallow_shell: bool): FeatureCheckResult;
export fn determineClientKindStatic(known_kind: ProgramKind?, ssh_cmd: &[]u8): ProgramKind;
export class ConnectOptions {
    version: Protocol,
    ssh: SshConnectOptions,
    trace: bool,
    fn defaultOptions(): ConnectOptions;
}

export fn singleQuoteForShell(alloc: std.mem.Allocator, input: &[]u8): ([]u8)?;
export class PrepareSpawnCommandResult {
    ok: bool,
    command: PreparedCommand,
    ssh_kind: ProgramKind?,
    err: TransportError,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class SpawnProcessOnDemand {
    desired_version: Protocol,
    url: Url,
    path: []u8,
    ssh_cmd: ([]u8)?,
    ssh_kind: ProgramKind?,
    ssh_disallow_shell: bool,
    git_protocol_env: ([]u8)?,
    trace: bool,
    connected: bool,
    fn newLocal(alloc: std.mem.Allocator, path: &[]u8, desired_version: Protocol, trace: bool): SpawnProcessOnDemand?;
    fn newSsh(alloc: std.mem.Allocator, url: Url, program: &[]u8, path: &[]u8, ssh_kind: ProgramKind, ssh_disallow_shell: bool, desired_version: Protocol, trace: bool): SpawnProcessOnDemand?;
    fn isSsh(): bool;
    fn prepareCommand(alloc: std.mem.Allocator, service: Service): PrepareSpawnCommandResult;
    fn prepareFallbackCommand(alloc: std.mem.Allocator, service: Service): PrepareSpawnCommandResult;
    fn setCredentials(_: auto, creds: Credentials): TransportUnitResult;
    fn toUrlAlloc(alloc: std.mem.Allocator): (&[]u8)?;
    fn connectionPersistsAcrossMultipleRequests(): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class SshConnectResult {
    ok: bool,
    transport: SpawnProcessOnDemand,
    err: SshError,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn sshConnect(alloc: std.mem.Allocator, url: Url, desired_version: Protocol, options: SshConnectOptions, trace: bool): SshConnectResult;
export fn fileConnect(alloc: std.mem.Allocator, path: &[]u8, desired_version: Protocol, trace: bool): SpawnProcessOnDemand?;
export enum ResolvedTransportKind {
    File,
    Ssh,
    GitDaemon,
    Http,
    Https
}

export class ConnectPlanResult {
    ok: bool,
    kind: ResolvedTransportKind,
    url: Url,
    err: TransportError,
}

export fn resolveConnectPlan(alloc: std.mem.Allocator, url_str: &[]u8): ConnectPlanResult;
export enum RedirectAction {
    Follow,
    RejectConfiguredHeaders,
    Stop
}

export fn schemeIsSafe(alloc: std.mem.Allocator, redirect_url: &[]u8, original_url: &[]u8): bool;
export fn canReuseCredentials(alloc: std.mem.Allocator, redirect_url: &[]u8, original_url: &[]u8): bool;
export class BaseUrlResult {
    ok: bool,
    base_url: []u8,
    err: TransportError,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn reconcileBaseUrl(alloc: std.mem.Allocator, redirect_url: &[]u8, base_url: &[]u8, url: &[]u8): BaseUrlResult;
export fn swapTails(alloc: std.mem.Allocator, effective_base_url: (&[]u8)?, base_url: &[]u8, url: &[]u8): ([]u8)?;
export fn appendUrl(alloc: std.mem.Allocator, base: &[]u8, suffix: &[]u8): ([]u8)?;
export fn parseWwwAuthenticateHeaders(alloc: std.mem.Allocator, raw_headers: &[]u8): AuthenticationRequired;
export fn findHeaderValue(raw_headers: &[]u8, target_name: &[]u8): (&[]u8)?;
export enum FollowRedirects {
    Initial,
    All,
    None
}

export enum ProxyAuthMethod {
    AnyAuth,
    Basic,
    Digest,
    Negotiate,
    Ntlm
}

export enum SslVersion {
    Default = 0,
    TlsV1 = 1,
    SslV2 = 2,
    SslV3 = 3,
    TlsV1_0 = 4,
    TlsV1_1 = 5,
    TlsV1_2 = 6,
    TlsV1_3 = 7
}

export enum HttpVersion {
    V1_1,
    V2
}

export class SslVersionPair {
    min: SslVersion,
    max: SslVersion,
}

export class SslVersionRangeInclusive {
    min: SslVersion,
    max: SslVersion,
    fn init(min: SslVersion, max: SslVersion): SslVersionRangeInclusive;
    fn minMax(): SslVersionPair;
}

export class CurlOptions {
    schannel_check_revoke: bool?,
    fn defaultOptions(): CurlOptions;
}

export enum CurlErrorKind {
    CouldntConnect,
    CouldntResolveProxy,
    CouldntResolveHost,
    OperationTimedout,
    RecvError,
    SendError,
    Http2Error,
    Http2StreamError,
    SslConnectError,
    PartialFile,
    UrlMalformat,
    UnsupportedProtocol,
    SslCertProblem,
    TooManyRedirects,
    Other
}

export fn curlIsRetryable(err: CurlErrorKind): bool;
export class HttpOptions {
    extra_headers: std.ArrayListUnmanaged([]u8),
    follow_redirects: FollowRedirects,
    low_speed_limit_bytes_per_second: u32,
    low_speed_time_seconds: u64,
    proxy: ([]u8)?,
    no_proxy: ([]u8)?,
    proxy_auth_method: ProxyAuthMethod,
    user_agent: ([]u8)?,
    connect_timeout_ms: u64?,
    verbose: bool,
    ssl_ca_info: ([]u8)?,
    ssl_version: SslVersionRangeInclusive?,
    ssl_verify: bool,
    http_version: HttpVersion?,
    curl: CurlOptions,
    fn defaultOptions(): HttpOptions;
    fn addExtraHeader(_: auto, alloc: std.mem.Allocator, header: &[]u8): bool;
    fn setProxy(_: auto, alloc: std.mem.Allocator, proxy_url: (&[]u8)?): bool;
    fn setUserAgent(_: auto, alloc: std.mem.Allocator, ua: (&[]u8)?): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum PostBodyDataKind {
    BoundedAndFitsIntoMemory,
    Unbounded
}

export class HttpHeaderList {
    items: std.ArrayListUnmanaged([]u8),
    fn init(): HttpHeaderList;
    fn push(_: auto, alloc: std.mem.Allocator, line: &[]u8): bool;
    fn len(): usize;
    fn get(idx: usize): (&[]u8)?;
    fn findByName(name: &[]u8): (&[]u8)?;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn isValidAuthScheme(authtype: &[]u8): bool;
export fn isValidAuthCredential(credential: &[]u8): bool;
export class AuthHeaderResult {
    ok: bool,
    header: ([]u8)?,
    err: TransportError,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn buildAuthorizationHeader(alloc: std.mem.Allocator, url: &[]u8, credentials: Credentials, allow_insecure_credentials: bool): AuthHeaderResult;
export fn checkContentType(alloc: std.mem.Allocator, service: Service, kind: &[]u8, raw_headers: &[]u8): TransportUnitResult;
export class HttpHandshakeResult {
    ok: bool,
    actual_protocol: Protocol,
    capabilities: Capabilities,
    has_refs: bool,
    err: TransportError,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class HttpRawResponse {
    status_code: u16,
    headers: &[]u8,
    body: &[]u8,
    redirected_base_url: (&[]u8)?,
}

export class HttpTransport {
    alloc: std.mem.Allocator,
    url: []u8,
    user_agent_header: &[]u8,
    desired_version: Protocol,
    actual_version: Protocol,
    service: Service?,
    credentials: Credentials?,
    options: HttpOptions,
    allow_insecure_credentials: bool,
    trace: bool,
    fn init(alloc: std.mem.Allocator, url: Url, desired_version: Protocol, trace: bool): HttpTransport?;
    fn getCredentials(): Credentials?;
    fn setCredentials(_: auto, creds: Credentials): TransportUnitResult;
    fn toUrl(): &[]u8;
    fn connectionPersistsAcrossMultipleRequests(): bool;
    fn syncRedirectedBaseUrl(_: auto, redirected_url: (&[]u8)?): bool;
    fn buildHandshakeUrl(service: Service): ([]u8)?;
    fn buildRequestUrl(service: Service): ([]u8)?;
    fn buildHandshakeHeaders(extra_parameters: &[]ExtraParam, out_headers: &mut HttpHeaderList): TransportUnitResult;
    fn buildRequestHeaders(out_headers: &mut HttpHeaderList): TransportUnitResult;
    fn processHandshakeResponse(_: auto, service: Service, response: HttpRawResponse): HttpHandshakeResult;
    fn validatePostResponse(_: auto, response: HttpRawResponse): TransportUnitResult;
    fn deinit(_: auto);
}

export fn httpConnect(alloc: std.mem.Allocator, url: Url, desired_version: Protocol, trace: bool): HttpTransport?;
