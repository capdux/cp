// Type definitions for CP

export error OAuthErr { HttpError, HttpClientError, AuthError, JsonError, UserError, LowLevelError, MissingAccessToken, StorageError, CredentialSourceError, SigningError, InvalidConfig, OutOfMemory }

export enum AuthErrorCode {
    InvalidRequest,
    InvalidClient,
    InvalidGrant,
    UnauthorizedClient,
    UnsupportedGrantType,
    InvalidScope,
    AccessDenied,
    ExpiredToken,
    AuthorizationPending,
    SlowDown,
    Other
}

export class AuthError {
    error_code: AuthErrorCode,
    raw_code: []u8,
    error_description: ([]u8)?,
    error_uri: ([]u8)?,
    fn init(alloc: std.mem.Allocator, code_str: &[]u8, description: (&[]u8)?, uri: (&[]u8)?): !Self;
    fn fromJsonValue(alloc: std.mem.Allocator, val: std.json.Value): !AuthError?;
    fn fromJson(alloc: std.mem.Allocator, json_bytes: &[]u8): !AuthError?;
    fn codeStr(): &[]u8;
    fn clone(alloc: std.mem.Allocator): !Self;
    fn eql(other: AuthError): bool;
    fn format(alloc: std.mem.Allocator): ![]u8;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum SendErrorKind {
    Timeout,
    ConnectionFailed,
    InvalidUri,
    InvalidResponse,
    Transport
}

export class SendError {
    kind: SendErrorKind,
    detail: []u8,
    fn timeout(): SendError;
    fn init(alloc: std.mem.Allocator, kind: SendErrorKind, msg: &[]u8): !Self;
    fn format(alloc: std.mem.Allocator): ![]u8;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum TokenStorageErrorKind {
    Io,
    InvalidData,
    Serialization,
    Other
}

export class TokenStorageError {
    kind: TokenStorageErrorKind,
    message: []u8,
    fn init(alloc: std.mem.Allocator, kind: TokenStorageErrorKind, msg: &[]u8): !Self;
    fn format(alloc: std.mem.Allocator): ![]u8;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum CredentialSourceErrorKind {
    TextInvalid,
    JsonInvalid,
    MissingJsonField,
    InvalidJsonField,
    FileReadFailed,
    AwsMetadataFailed
}

export class CredentialSourceError {
    kind: CredentialSourceErrorKind,
    detail: []u8,
    fn init(alloc: std.mem.Allocator, kind: CredentialSourceErrorKind, detail: &[]u8): !Self;
    fn format(alloc: std.mem.Allocator): ![]u8;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum ErrorKind {
    HttpError,
    HttpClientError,
    AuthError,
    JsonError,
    UserError,
    LowLevelError,
    MissingAccessToken,
    StorageError,
    CredentialSourceError,
    SigningError
}

export class OAuthError {
    kind: ErrorKind,
    message: []u8,
    auth_error: AuthError?,
    http_status: u16,
    fn init(alloc: std.mem.Allocator, kind: ErrorKind, msg: &[]u8): !Self;
    fn httpError(alloc: std.mem.Allocator, status: u16, msg: &[]u8): !Self;
    fn fromAuthError(alloc: std.mem.Allocator, auth_err: AuthError): !Self;
    fn jsonError(alloc: std.mem.Allocator, msg: &[]u8): !Self;
    fn userError(alloc: std.mem.Allocator, msg: &[]u8): !Self;
    fn lowLevelError(alloc: std.mem.Allocator, msg: &[]u8): !Self;
    fn missingAccessToken(): OAuthError;
    fn storageError(alloc: std.mem.Allocator, msg: &[]u8): !Self;
    fn credentialSourceError(alloc: std.mem.Allocator, msg: &[]u8): !Self;
    fn signingError(alloc: std.mem.Allocator, msg: &[]u8): !Self;
    fn isAuthErrorCode(code: AuthErrorCode): bool;
    fn format(alloc: std.mem.Allocator): ![]u8;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum TokenType {
    Bearer,
    Unknown
}

export class RequestError {
    status_code: u16,
    body: []u8,
    auth_error: AuthError?,
    message: []u8,
    fn init(alloc: std.mem.Allocator, status_code: u16, body: &[]u8, msg: &[]u8): !Self;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class AccessToken {
    access_token: ([]u8)?,
    expires_at: i64?,
    fn init(alloc: std.mem.Allocator, token_str: (&[]u8)?, expires_at: i64?): !AccessToken;
    fn fromTokenInfo(alloc: std.mem.Allocator, info: TokenInfo): !AccessToken;
    fn token(): (&[]u8)?;
    fn expirationTime(): i64?;
    fn isExpiredAt(now_unix_sec: i64): bool;
    fn isExpired(): bool;
    fn clone(alloc: std.mem.Allocator): !AccessToken;
    fn eql(other: AccessToken): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class TokenParseOutcome {
    token: TokenInfo?,
    auth_error: AuthError?,
    err: OAuthError?,
    fn isOk(): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class TokenInfo {
    access_token: ([]u8)?,
    refresh_token: ([]u8)?,
    expires_at: i64?,
    id_token: ([]u8)?,
    fn init(alloc: std.mem.Allocator, access_token: (&[]u8)?, refresh_token: (&[]u8)?, expires_at: i64?, id_token: (&[]u8)?): !TokenInfo;
    fn parseFromJsonAt(alloc: std.mem.Allocator, json_data: &[]u8, now_unix_sec: i64): !TokenParseOutcome;
    fn parseFromJson(alloc: std.mem.Allocator, json_data: &[]u8): !TokenParseOutcome;
    fn fromJsonAt(alloc: std.mem.Allocator, json_data: &[]u8, now_unix_sec: i64): !TokenInfo;
    fn fromJson(alloc: std.mem.Allocator, json_data: &[]u8): !TokenInfo;
    fn fromJsonValue(alloc: std.mem.Allocator, val: std.json.Value): !TokenInfo;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
    fn isExpiredAt(now_unix_sec: i64): bool;
    fn isExpired(): bool;
    fn hasRefreshToken(): bool;
    fn setRefreshTokenIfMissing(_: auto, alloc: std.mem.Allocator, fallback: &[]u8): !void;
    fn clone(alloc: std.mem.Allocator): !TokenInfo;
    fn eql(other: TokenInfo): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ApplicationSecret {
    client_id: []u8,
    client_secret: []u8,
    token_uri: []u8,
    auth_uri: []u8,
    redirect_uris: [][]u8,
    project_id: ([]u8)?,
    client_email: ([]u8)?,
    auth_provider_x509_cert_url: ([]u8)?,
    client_x509_cert_url: ([]u8)?,
    fn fromJsonValue(alloc: std.mem.Allocator, val: std.json.Value): !ApplicationSecret;
    fn clone(alloc: std.mem.Allocator): !ApplicationSecret;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ConsoleApplicationSecret {
    web: ApplicationSecret?,
    installed: ApplicationSecret?,
    fn fromJson(alloc: std.mem.Allocator, json_bytes: &[]u8): !ConsoleApplicationSecret;
    fn intoApplicationSecret(_: auto, alloc: std.mem.Allocator): !ApplicationSecret;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class FormPair {
    key: &[]u8,
    value: &[]u8,
}

export class OwnedFormPair {
    key: []u8,
    value: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn joinStrings(alloc: std.mem.Allocator, pieces: &[]&[]u8, separator: &[]u8): ![]u8;
export fn normalizeScopes(alloc: std.mem.Allocator, scopes: &[]&[]u8): ![]&[]u8;
export fn isFormUrlSafe(b: u8): bool;
export fn appendFormEncoded(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), s: &[]u8): !void;
export fn formUrlEncodePairs(alloc: std.mem.Allocator, pairs: &[]FormPair): ![]u8;
export fn formUrlDecodeComponent(alloc: std.mem.Allocator, input: &[]u8): ![]u8;
export fn formUrlDecodePairs(alloc: std.mem.Allocator, query: &[]u8): ![]OwnedFormPair;
export fn percentEncodeQuerySet(alloc: std.mem.Allocator, input: &[]u8): ![]u8;
export fn jsonGetString(val: std.json.Value, key: &[]u8): (&[]u8)?;
export fn jsonGetI64(val: std.json.Value, key: &[]u8): i64?;
export fn jsonGetBool(val: std.json.Value, key: &[]u8): bool?;
export fn appendJsonEscapedString(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), s: &[]u8): !void;
export fn appendInt64(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), val: i64): !void;
export fn parseApplicationSecret(alloc: std.mem.Allocator, secret_bytes: &[]u8): !ApplicationSecret;
export fn readApplicationSecret(alloc: std.mem.Allocator, path: &[]u8): !ApplicationSecret;
export fn readFileBytes(alloc: std.mem.Allocator, path: &[]u8): ![]u8;
export fn writeFileBytes(path: &[]u8, data: &[]u8): !void;
export class DecodedPemKey {
    label: []u8,
    der: []u8,
    fn isPkcs8(): bool;
    fn isPkcs1Rsa(): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn nowUnixSec(): i64;
export fn parseRfc3339UnixSec(s: &[]u8): i64?;
export fn parsePemPrivateKey(alloc: std.mem.Allocator, pem_text: &[]u8): !DecodedPemKey;
export enum HttpMethod {
    Get,
    Post,
    Put,
    Delete
}

export class HttpHeader {
    name: []u8,
    value: []u8,
    fn init(alloc: std.mem.Allocator, name: &[]u8, value: &[]u8): !HttpHeader;
    fn clone(alloc: std.mem.Allocator): !HttpHeader;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class HttpRequest {
    method: HttpMethod,
    uri: []u8,
    headers: std.ArrayList(HttpHeader),
    body: []u8,
    fn get(alloc: std.mem.Allocator, uri: &[]u8): !HttpRequest;
    fn post(alloc: std.mem.Allocator, uri: &[]u8, body: &[]u8): !HttpRequest;
    fn postForm(alloc: std.mem.Allocator, uri: &[]u8, form_body: &[]u8): !HttpRequest;
    fn postJson(alloc: std.mem.Allocator, uri: &[]u8, json_body: &[]u8): !HttpRequest;
    fn addHeader(_: auto, alloc: std.mem.Allocator, name: &[]u8, value: &[]u8): !void;
    fn withBearerAuth(_: auto, alloc: std.mem.Allocator, token: &[]u8): !void;
    fn getHeader(name: &[]u8): (&[]u8)?;
    fn clone(alloc: std.mem.Allocator): !HttpRequest;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class HttpResponse {
    status: u16,
    headers: std.ArrayList(HttpHeader),
    body: []u8,
    fn init(alloc: std.mem.Allocator, status: u16, body: &[]u8): !HttpResponse;
    fn addHeader(_: auto, alloc: std.mem.Allocator, name: &[]u8, value: &[]u8): !void;
    fn isSuccess(): bool;
    fn getHeader(name: &[]u8): (&[]u8)?;
    fn clone(alloc: std.mem.Allocator): !HttpResponse;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class MockRoute {
    uri_prefix: []u8,
    status: u16,
    body: []u8,
    consumed: bool,
    repeatable: bool,
    simulate_timeout: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class MockHttpClient {
    routes: std.ArrayList(MockRoute),
    recorded_requests: std.ArrayList(HttpRequest),
    fn init(): MockHttpClient;
    fn enqueue(_: auto, alloc: std.mem.Allocator, uri_prefix: &[]u8, status: u16, body: &[]u8, repeatable: bool, timeout: bool): !void;
    fn enqueueResponse(_: auto, alloc: std.mem.Allocator, uri_prefix: &[]u8, status: u16, body: &[]u8): !void;
    fn enqueueRepeatable(_: auto, alloc: std.mem.Allocator, uri_prefix: &[]u8, status: u16, body: &[]u8): !void;
    fn enqueueTimeout(_: auto, alloc: std.mem.Allocator, uri_prefix: &[]u8): !void;
    fn requestCount(): usize;
    fn lastRequest(): HttpRequest?;
    fn send(_: auto, alloc: std.mem.Allocator, req: HttpRequest): !HttpResponse;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class HttpClient {
    timeout_ms: u64?,
    user_agent: &[]u8,
    mock: (&mut MockHttpClient)?,
    last_send_error: SendError?,
    fn initDefault(): HttpClient;
    fn withMock(mock: &mut MockHttpClient): HttpClient;
    fn setTimeoutMs(_: auto, timeout_ms: u64);
    fn withTimeout(_: auto, timeout_ms: u64): HttpClient;
    fn get(_: auto, alloc: std.mem.Allocator, uri: &[]u8): !HttpResponse;
    fn send(_: auto, alloc: std.mem.Allocator, req: HttpRequest): !HttpResponse;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class DefaultHyperClientBuilder {
    timeout_ms: u64?,
    fn init(): DefaultHyperClientBuilder;
    fn withTimeout(_: auto, timeout_ms: u64): DefaultHyperClientBuilder;
    fn buildHttpClient(): HttpClient;
}

export class CustomHyperClientBuilder {
    client: HttpClient,
    timeout_ms: u64?,
    fn fromClient(client: HttpClient): CustomHyperClientBuilder;
    fn withTimeout(_: auto, timeout_ms: u64): CustomHyperClientBuilder;
    fn buildHttpClient(): HttpClient;
}

export fn seahash64(buf: &[]u8): u64;
export class ScopeHash {
    value: u64,
    fn eql(other: ScopeHash): bool;
}

export enum FilterResponse {
    Maybe,
    No
}

export class ScopeFilter {
    bits: u64,
    fn isSubsetOf(other: ScopeFilter): FilterResponse;
    fn eql(other: ScopeFilter): bool;
}

export class ScopeSet {
    hash: ScopeHash,
    filter: ScopeFilter,
    scopes: &[]&[]u8,
    fn accumulateScope(h_acc: &mut u64, f_acc: &mut u64, scope: &[]u8);
    fn fromScopes(scopes: &[]&[]u8): ScopeSet;
    fn fromOwnedScopes(scopes: &[][]u8): ScopeSet;
}

export class JsonTokenEntry {
    scopes: [][]u8,
    token: TokenInfo,
    hash: ScopeHash,
    filter: ScopeFilter,
    fn init(alloc: std.mem.Allocator, scopes: &[]&[]u8, token: TokenInfo, hash: ScopeHash, filter: ScopeFilter): !JsonTokenEntry;
    fn containsAllScopes(requested: &[]&[]u8): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
    fn fromJsonValue(alloc: std.mem.Allocator, val: std.json.Value): !JsonTokenEntry;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class JsonTokens {
    entries: std.ArrayList(JsonTokenEntry),
    fn init(): JsonTokens;
    fn len(): usize;
    fn get(alloc: std.mem.Allocator, scope_set: ScopeSet): !TokenInfo?;
    fn set(_: auto, alloc: std.mem.Allocator, scope_set: ScopeSet, token: TokenInfo): !void;
    fn remove(_: auto, alloc: std.mem.Allocator, scope_set: ScopeSet): bool;
    fn invalidateExpired(_: auto, alloc: std.mem.Allocator, now_unix_sec: i64): usize;
    fn clear(_: auto, alloc: std.mem.Allocator);
    fn toJson(alloc: std.mem.Allocator): ![]u8;
    fn fromJson(alloc: std.mem.Allocator, json_bytes: &[]u8): !JsonTokens;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class MemoryStorage {
    tokens: JsonTokens,
    fn init(): MemoryStorage;
    fn get(alloc: std.mem.Allocator, scopes: &[]&[]u8): !TokenInfo?;
    fn set(_: auto, alloc: std.mem.Allocator, scopes: &[]&[]u8, token: TokenInfo): !void;
    fn remove(_: auto, alloc: std.mem.Allocator, scopes: &[]&[]u8): bool;
    fn invalidateExpired(_: auto, alloc: std.mem.Allocator, now_unix_sec: i64): usize;
    fn len(): usize;
    fn clear(_: auto, alloc: std.mem.Allocator);
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class DiskStorage {
    tokens: JsonTokens,
    filename: []u8,
    fn open(alloc: std.mem.Allocator, path: &[]u8): !DiskStorage;
    fn get(alloc: std.mem.Allocator, scopes: &[]&[]u8): !TokenInfo?;
    fn set(_: auto, alloc: std.mem.Allocator, scopes: &[]&[]u8, token: TokenInfo): !void;
    fn remove(_: auto, alloc: std.mem.Allocator, scopes: &[]&[]u8): !void;
    fn len(): usize;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum TokenStorageKind {
    Memory,
    Disk
}

export class TokenStorage {
    kind: TokenStorageKind,
    memory: MemoryStorage,
    disk: DiskStorage,
    fn initMemory(): TokenStorage;
    fn initDisk(alloc: std.mem.Allocator, path: &[]u8): !TokenStorage;
    fn get(alloc: std.mem.Allocator, scopes: &[]&[]u8): !TokenInfo?;
    fn set(_: auto, alloc: std.mem.Allocator, scopes: &[]&[]u8, token: TokenInfo): !void;
    fn invalidate(_: auto, alloc: std.mem.Allocator, scopes: &[]&[]u8): !void;
    fn len(): usize;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class DeviceAuthResponse {
    device_code: []u8,
    user_code: []u8,
    verification_uri: []u8,
    expires_at: i64,
    interval_secs: u64,
    fn fromJsonAt(alloc: std.mem.Allocator, json_data: &[]u8, now_unix_sec: i64): !DeviceAuthResponse;
    fn fromJson(alloc: std.mem.Allocator, json_data: &[]u8): !DeviceAuthResponse;
    fn isExpiredAt(now_unix_sec: i64): bool;
    fn isExpired(): bool;
    fn formatInstructions(alloc: std.mem.Allocator): ![]u8;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class DefaultDeviceFlowDelegate {
    silent: bool,
    fn init(): DefaultDeviceFlowDelegate;
    fn initSilent(): DefaultDeviceFlowDelegate;
    fn presentUserCode(alloc: std.mem.Allocator, resp: DeviceAuthResponse): ![]u8;
}

export class DeviceFlowDelegate {
    silent: bool,
    last_presented_code: ([]u8)?,
    last_presented_uri: ([]u8)?,
    present_count: usize,
    fn initDefault(): DeviceFlowDelegate;
    fn initVerbose(): DeviceFlowDelegate;
    fn presentUserCode(_: auto, alloc: std.mem.Allocator, resp: DeviceAuthResponse): !void;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class DefaultInstalledFlowDelegate {
    silent: bool,
    fn init(): DefaultInstalledFlowDelegate;
    fn redirectUri(): (&[]u8)?;
}

export class DefaultInstalledFlowDelegateWithRedirectUri {
    uri: []u8,
    fn init(alloc: std.mem.Allocator, uri: &[]u8): !DefaultInstalledFlowDelegateWithRedirectUri;
    fn redirectUri(): (&[]u8)?;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class InstalledFlowDelegate {
    custom_redirect_uri: ([]u8)?,
    canned_auth_code: ([]u8)?,
    last_presented_url: ([]u8)?,
    last_needed_code: bool,
    present_count: usize,
    silent: bool,
    fn initDefault(): InstalledFlowDelegate;
    fn withRedirectUri(alloc: std.mem.Allocator, uri: &[]u8): !InstalledFlowDelegate;
    fn withInteractiveCode(alloc: std.mem.Allocator, code: &[]u8): !InstalledFlowDelegate;
    fn redirectUri(): (&[]u8)?;
    fn setCustomRedirectUri(_: auto, alloc: std.mem.Allocator, uri: &[]u8): !void;
    fn setCannedAuthCode(_: auto, alloc: std.mem.Allocator, code: &[]u8): !void;
    fn presentUserUrl(_: auto, alloc: std.mem.Allocator, url: &[]u8, need_code: bool): ![]u8;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class AuthenticatorDelegate {
    device: DeviceFlowDelegate,
    installed: InstalledFlowDelegate,
    fn initDefault(): AuthenticatorDelegate;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class RefreshFlow {
    fn buildRefreshRequest(alloc: std.mem.Allocator, client_secret: ApplicationSecret, refresh_token: &[]u8): !HttpRequest;
    fn parseRefreshResponseAt(alloc: std.mem.Allocator, body: &[]u8, previous_refresh_token: &[]u8, now_unix_sec: i64): !TokenInfo;
    fn refreshTokenAt(alloc: std.mem.Allocator, client: &mut HttpClient, client_secret: ApplicationSecret, refresh_token: &[]u8, now_unix_sec: i64): !TokenInfo;
    fn refreshToken(alloc: std.mem.Allocator, client: &mut HttpClient, client_secret: ApplicationSecret, refresh_token: &[]u8): !TokenInfo;
}

export class AccessTokenFlow {
    access_token: []u8,
    fn init(alloc: std.mem.Allocator, access_token: &[]u8): !AccessTokenFlow;
    fn token(alloc: std.mem.Allocator, scopes: &[]&[]u8): !TokenInfo;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum InstalledFlowReturnMethodKind {
    Interactive,
    HttpRedirect,
    HttpPortRedirect
}

export class InstalledFlowReturnMethod {
    kind: InstalledFlowReturnMethodKind,
    port: u16,
    fn interactive(): InstalledFlowReturnMethod;
    fn httpRedirect(): InstalledFlowReturnMethod;
    fn httpPortRedirect(port: u16): InstalledFlowReturnMethod;
    fn effectivePort(): u16?;
    fn isInteractive(): bool;
}

export class InstalledFlowCallback {
    code: ([]u8)?,
    state: ([]u8)?,
    error_code: ([]u8)?,
    error_description: ([]u8)?,
    fn extractQuerySlice(url_or_target: &[]u8): &[]u8;
    fn parseFromUrl(alloc: std.mem.Allocator, url_or_target: &[]u8): !InstalledFlowCallback;
    fn buildHttpResponse(alloc: std.mem.Allocator): !HttpResponse;
    fn verifyState(expected_state: &[]u8): bool;
    fn hasCode(): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn authCodeFromUrl(alloc: std.mem.Allocator, url_or_target: &[]u8): !([]u8)?;
export fn buildAuthenticationRequestUrl(alloc: std.mem.Allocator, auth_uri: &[]u8, client_id: &[]u8, scopes: &[]&[]u8, redirect_uri: (&[]u8)?, force_account_selection: bool, state: (&[]u8)?, code_challenge: (&[]u8)?, code_challenge_method: (&[]u8)?): ![]u8;
export fn formatLocalhostRedirectUri(alloc: std.mem.Allocator, port: u16): ![]u8;
export class InstalledFlow {
    app_secret: ApplicationSecret,
    method: InstalledFlowReturnMethod,
    flow_delegate: InstalledFlowDelegate,
    force_account_selection: bool,
    pkce: PkcePair?,
    state: ([]u8)?,
    fn init(app_secret: ApplicationSecret, method: InstalledFlowReturnMethod): InstalledFlow;
    fn enablePkce(_: auto, alloc: std.mem.Allocator, method: PkceMethod): !void;
    fn setState(_: auto, alloc: std.mem.Allocator, state_val: &[]u8): !void;
    fn resolveRedirectUri(alloc: std.mem.Allocator, bound_port: u16?): ![]u8;
    fn buildAuthUrl(alloc: std.mem.Allocator, scopes: &[]&[]u8, bound_port: u16?): ![]u8;
    fn buildTokenExchangeRequest(alloc: std.mem.Allocator, auth_code: &[]u8, bound_port: u16?): !HttpRequest;
    fn exchangeAuthCodeAt(alloc: std.mem.Allocator, client: &mut HttpClient, auth_code: &[]u8, bound_port: u16?, now_unix_sec: i64): !TokenInfo;
    fn tokenAt(_: auto, alloc: std.mem.Allocator, client: &mut HttpClient, scopes: &[]&[]u8, now_unix_sec: i64): !TokenInfo;
    fn tokenFromRedirectCallbackAt(_: auto, alloc: std.mem.Allocator, client: &mut HttpClient, scopes: &[]&[]u8, callback_url: &[]u8, bound_port: u16?, now_unix_sec: i64): !TokenInfo;
    fn token(_: auto, alloc: std.mem.Allocator, client: &mut HttpClient, scopes: &[]&[]u8): !TokenInfo;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum DevicePollState {
    Authorized,
    AuthorizationPending,
    SlowDown,
    ExpiredToken,
    AccessDenied,
    OtherError
}

export class DevicePollOutcome {
    state: DevicePollState,
    token: TokenInfo?,
    next_interval_secs: u64,
    err: OAuthError?,
    fn isComplete(): bool;
    fn shouldContinuePolling(): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class DeviceFlow {
    app_secret: ApplicationSecret,
    device_code_url: []u8,
    grant_type: []u8,
    flow_delegate: DeviceFlowDelegate,
    max_poll_attempts: usize,
    fn init(alloc: std.mem.Allocator, app_secret: ApplicationSecret): !DeviceFlow;
    fn setDeviceCodeUrl(_: auto, alloc: std.mem.Allocator, url: &[]u8): !void;
    fn setGrantType(_: auto, alloc: std.mem.Allocator, grant_type: &[]u8): !void;
    fn buildDeviceCodeRequest(alloc: std.mem.Allocator, scopes: &[]&[]u8): !HttpRequest;
    fn buildPollTokenRequest(alloc: std.mem.Allocator, device_code: &[]u8): !HttpRequest;
    fn requestCodeAt(alloc: std.mem.Allocator, client: &mut HttpClient, scopes: &[]&[]u8, now_unix_sec: i64): !DeviceAuthResponse;
    fn stepPollAt(alloc: std.mem.Allocator, client: &mut HttpClient, device_code: &[]u8, current_interval_secs: u64, now_unix_sec: i64): !DevicePollOutcome;
    fn waitForDeviceTokenAt(alloc: std.mem.Allocator, client: &mut HttpClient, device_auth_resp: DeviceAuthResponse, start_unix_sec: i64): !TokenInfo;
    fn tokenAt(_: auto, alloc: std.mem.Allocator, client: &mut HttpClient, scopes: &[]&[]u8, now_unix_sec: i64): !TokenInfo;
    fn token(_: auto, alloc: std.mem.Allocator, client: &mut HttpClient, scopes: &[]&[]u8): !TokenInfo;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ServiceAccountKey {
    key_type: ([]u8)?,
    project_id: ([]u8)?,
    private_key_id: ([]u8)?,
    private_key: []u8,
    client_email: []u8,
    client_id: ([]u8)?,
    auth_uri: ([]u8)?,
    token_uri: []u8,
    auth_provider_x509_cert_url: ([]u8)?,
    client_x509_cert_url: ([]u8)?,
    fn fromJson(alloc: std.mem.Allocator, json_bytes: &[]u8): !ServiceAccountKey;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
    fn clone(alloc: std.mem.Allocator): !ServiceAccountKey;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn parseServiceAccountKey(alloc: std.mem.Allocator, key_bytes: &[]u8): !ServiceAccountKey;
export fn readServiceAccountKey(alloc: std.mem.Allocator, path: &[]u8): !ServiceAccountKey;
export class JwtClaims {
    iss: []u8,
    aud: []u8,
    exp: i64,
    iat: i64,
    subject: ([]u8)?,
    scope: []u8,
    fn initAt(alloc: std.mem.Allocator, key: ServiceAccountKey, scopes: &[]&[]u8, subject: (&[]u8)?, now_unix_sec: i64): !JwtClaims;
    fn init(alloc: std.mem.Allocator, key: ServiceAccountKey, scopes: &[]&[]u8, subject: (&[]u8)?): !JwtClaims;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class RsaKeyComponents {
    modulus_len: usize,
    has_valid_der: bool,
}

export fn inspectRsaDerKey(der: &[]u8): RsaKeyComponents;
export fn buildPkcs1v15Sha256Block(alloc: std.mem.Allocator, msg: &[]u8, k_bytes: usize): ![]u8;
export class JwtSigner {
    pem_key: DecodedPemKey,
    rsa_info: RsaKeyComponents,
    fn init(alloc: std.mem.Allocator, private_key_pem: &[]u8): !JwtSigner;
    fn encodeClaims(alloc: std.mem.Allocator, claims: JwtClaims): ![]u8;
    fn signBytes(alloc: std.mem.Allocator, signing_input: &[]u8): ![]u8;
    fn signClaims(alloc: std.mem.Allocator, claims: JwtClaims): ![]u8;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum FlowOptsKeyKind {
    Path,
    Key
}

export class ServiceAccountFlowOpts {
    key_kind: FlowOptsKeyKind,
    key_path: ([]u8)?,
    key: ServiceAccountKey?,
    subject: ([]u8)?,
    fn fromKey(key: ServiceAccountKey): ServiceAccountFlowOpts;
    fn fromPath(alloc: std.mem.Allocator, path: &[]u8): !ServiceAccountFlowOpts;
    fn setSubject(_: auto, alloc: std.mem.Allocator, subject: &[]u8): !void;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ServiceAccountFlow {
    key: ServiceAccountKey,
    subject: ([]u8)?,
    signer: JwtSigner,
    fn init(alloc: std.mem.Allocator, opts: &mut ServiceAccountFlowOpts): !ServiceAccountFlow;
    fn buildTokenRequestAt(alloc: std.mem.Allocator, scopes: &[]&[]u8, now_unix_sec: i64): !HttpRequest;
    fn tokenAt(alloc: std.mem.Allocator, client: &mut HttpClient, scopes: &[]&[]u8, now_unix_sec: i64): !TokenInfo;
    fn token(alloc: std.mem.Allocator, client: &mut HttpClient, scopes: &[]&[]u8): !TokenInfo;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn generateAccessTokenUri(alloc: std.mem.Allocator, email: &[]u8): ![]u8;
export fn generateIdTokenUri(alloc: std.mem.Allocator, email: &[]u8): ![]u8;
export class ImpersonationTokenResponse {
    access_token: []u8,
    expire_time: []u8,
    fn fromJson(alloc: std.mem.Allocator, json_bytes: &[]u8): !ImpersonationTokenResponse;
    fn toTokenInfo(alloc: std.mem.Allocator): !TokenInfo;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ImpersonationIdTokenResponse {
    token: []u8,
    fn fromJson(alloc: std.mem.Allocator, json_bytes: &[]u8): !ImpersonationIdTokenResponse;
    fn toTokenInfoAt(alloc: std.mem.Allocator, now_unix_sec: i64): !TokenInfo;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn buildImpersonationAccessRequest(alloc: std.mem.Allocator, uri: &[]u8, inner_token: &[]u8, scopes: &[]&[]u8, lifetime: &[]u8): !HttpRequest;
export fn buildImpersonationIdRequest(alloc: std.mem.Allocator, uri: &[]u8, inner_token: &[]u8, scopes: &[]&[]u8, include_email: bool): !HttpRequest;
export fn executeImpersonationTokenAt(alloc: std.mem.Allocator, client: &mut HttpClient, uri: &[]u8, access_token_mode: bool, inner_token: &[]u8, scopes: &[]&[]u8, now_unix_sec: i64): !TokenInfo;
export class ServiceAccountImpersonationFlow {
    access_token_mode: bool,
    inner_flow: AuthorizedUserFlow,
    service_account_email: []u8,
    fn init(alloc: std.mem.Allocator, user_secret: AuthorizedUserSecret, service_account_email: &[]u8): !ServiceAccountImpersonationFlow;
    fn setRequestIdToken(_: auto);
    fn tokenAt(alloc: std.mem.Allocator, client: &mut HttpClient, scopes: &[]&[]u8, now_unix_sec: i64): !TokenInfo;
    fn token(alloc: std.mem.Allocator, client: &mut HttpClient, scopes: &[]&[]u8): !TokenInfo;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class AuthorizedUserSecret {
    client_id: []u8,
    client_secret: []u8,
    refresh_token: []u8,
    key_type: []u8,
    fn init(alloc: std.mem.Allocator, client_id: &[]u8, client_secret: &[]u8, refresh_token: &[]u8, key_type: &[]u8): !AuthorizedUserSecret;
    fn fromJson(alloc: std.mem.Allocator, json_bytes: &[]u8): !AuthorizedUserSecret;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
    fn clone(alloc: std.mem.Allocator): !AuthorizedUserSecret;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn parseAuthorizedUserSecret(alloc: std.mem.Allocator, json_bytes: &[]u8): !AuthorizedUserSecret;
export fn readAuthorizedUserSecret(alloc: std.mem.Allocator, path: &[]u8): !AuthorizedUserSecret;
export class AuthorizedUserFlow {
    secret: AuthorizedUserSecret,
    token_uri: []u8,
    fn init(alloc: std.mem.Allocator, secret: AuthorizedUserSecret): !AuthorizedUserFlow;
    fn setTokenUri(_: auto, alloc: std.mem.Allocator, uri: &[]u8): !void;
    fn buildTokenRequest(alloc: std.mem.Allocator): !HttpRequest;
    fn tokenAt(alloc: std.mem.Allocator, client: &mut HttpClient, scopes: &[]&[]u8, now_unix_sec: i64): !TokenInfo;
    fn token(alloc: std.mem.Allocator, client: &mut HttpClient, scopes: &[]&[]u8): !TokenInfo;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ApplicationDefaultCredentialsFlowOpts {
    metadata_url: ([]u8)?,
    fn defaultOpts(): ApplicationDefaultCredentialsFlowOpts;
    fn withMetadataUrl(alloc: std.mem.Allocator, url: &[]u8): !ApplicationDefaultCredentialsFlowOpts;
    fn clone(alloc: std.mem.Allocator): !ApplicationDefaultCredentialsFlowOpts;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum AdcDiscoveryKind {
    ServiceAccountFile,
    InstanceMetadata
}

export class AdcDiscoveryResult {
    kind: AdcDiscoveryKind,
    credentials_path: ([]u8)?,
    fn isServiceAccount(): bool;
    fn isInstanceMetadata(): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn discoverAdcFromEnvValue(alloc: std.mem.Allocator, env_value: (&[]u8)?): !AdcDiscoveryResult;
export fn discoverAdcFromEnvironment(alloc: std.mem.Allocator): !AdcDiscoveryResult;
export class ApplicationDefaultCredentialsFlow {
    metadata_url: []u8,
    fn init(alloc: std.mem.Allocator, opts: ApplicationDefaultCredentialsFlowOpts): !ApplicationDefaultCredentialsFlow;
    fn buildMetadataRequest(alloc: std.mem.Allocator, scopes: &[]&[]u8): !HttpRequest;
    fn tokenAt(alloc: std.mem.Allocator, client: &mut HttpClient, scopes: &[]&[]u8, now_unix_sec: i64): !TokenInfo;
    fn token(alloc: std.mem.Allocator, client: &mut HttpClient, scopes: &[]&[]u8): !TokenInfo;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum UrlCredentialSourceFormatKind {
    Text,
    Json
}

export class UrlCredentialSourceFormat {
    kind: UrlCredentialSourceFormatKind,
    subject_token_field_name: ([]u8)?,
    fn text(): UrlCredentialSourceFormat;
    fn jsonField(alloc: std.mem.Allocator, field_name: &[]u8): !UrlCredentialSourceFormat;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class AwsCredentialSource {
    environment_id: []u8,
    region_url: ([]u8)?,
    url: ([]u8)?,
    regional_cred_verification_url: []u8,
    imdsv2_session_token_url: ([]u8)?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum CredentialSourceKind {
    File,
    Url,
    Aws
}

export class CredentialSource {
    kind: CredentialSourceKind,
    file: []u8,
    url: []u8,
    headers: std.ArrayList(HttpHeader),
    format: UrlCredentialSourceFormat,
    aws: AwsCredentialSource,
    fn fromFile(alloc: std.mem.Allocator, file_path: &[]u8): !CredentialSource;
    fn fromUrl(alloc: std.mem.Allocator, url: &[]u8, format: UrlCredentialSourceFormat): !CredentialSource;
    fn fromJsonValue(alloc: std.mem.Allocator, val: std.json.Value): !CredentialSource;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ExternalAccountSecret {
    audience: []u8,
    subject_token_type: []u8,
    service_account_impersonation_url: ([]u8)?,
    token_url: []u8,
    credential_source: CredentialSource,
    key_type: []u8,
    fn fromJson(alloc: std.mem.Allocator, json_bytes: &[]u8): !ExternalAccountSecret;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn parseExternalAccountSecret(alloc: std.mem.Allocator, json_bytes: &[]u8): !ExternalAccountSecret;
export fn readExternalAccountSecret(alloc: std.mem.Allocator, path: &[]u8): !ExternalAccountSecret;
export class ExternalAccountFlow {
    secret: ExternalAccountSecret,
    fn init(secret: ExternalAccountSecret): ExternalAccountFlow;
    fn resolveSubjectToken(alloc: std.mem.Allocator, client: &mut HttpClient): ![]u8;
    fn buildStsRequest(alloc: std.mem.Allocator, subject_token: &[]u8, scopes: &[]&[]u8): !HttpRequest;
    fn tokenAt(alloc: std.mem.Allocator, client: &mut HttpClient, scopes: &[]&[]u8, now_unix_sec: i64): !TokenInfo;
    fn token(alloc: std.mem.Allocator, client: &mut HttpClient, scopes: &[]&[]u8): !TokenInfo;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum AuthFlowKind {
    DeviceFlow,
    InstalledFlow,
    ServiceAccountFlow,
    ServiceAccountImpersonationFlow,
    ApplicationDefaultCredentialsFlow,
    AuthorizedUserFlow,
    ExternalAccountFlow,
    AccessTokenFlow
}

export class AuthFlow {
    kind: AuthFlowKind,
    device: DeviceFlow,
    installed: InstalledFlow,
    service_account: ServiceAccountFlow,
    impersonation: ServiceAccountImpersonationFlow,
    adc: ApplicationDefaultCredentialsFlow,
    authorized_user: AuthorizedUserFlow,
    external_account: ExternalAccountFlow,
    access_token: AccessTokenFlow,
    fn fromDevice(flow: DeviceFlow): AuthFlow;
    fn fromInstalled(flow: InstalledFlow): AuthFlow;
    fn fromServiceAccount(flow: ServiceAccountFlow): AuthFlow;
    fn fromImpersonation(flow: ServiceAccountImpersonationFlow): AuthFlow;
    fn fromAdc(flow: ApplicationDefaultCredentialsFlow): AuthFlow;
    fn fromAuthorizedUser(flow: AuthorizedUserFlow): AuthFlow;
    fn fromExternalAccount(flow: ExternalAccountFlow): AuthFlow;
    fn fromAccessToken(flow: AccessTokenFlow): AuthFlow;
    fn appSecret(): ApplicationSecret?;
    fn tokenAt(_: auto, alloc: std.mem.Allocator, client: &mut HttpClient, scopes: &[]&[]u8, now_unix_sec: i64): !TokenInfo;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class Authenticator {
    http_client: HttpClient,
    storage: TokenStorage,
    auth_flow: AuthFlow,
    fn tokenAt(_: auto, alloc: std.mem.Allocator, scopes: &[]&[]u8, now_unix_sec: i64): !AccessToken;
    fn token(_: auto, alloc: std.mem.Allocator, scopes: &[]&[]u8): !AccessToken;
    fn forceRefreshedTokenAt(_: auto, alloc: std.mem.Allocator, scopes: &[]&[]u8, now_unix_sec: i64): !AccessToken;
    fn forceToken(_: auto, alloc: std.mem.Allocator, scopes: &[]&[]u8): !AccessToken;
    fn forceRefreshedToken(_: auto, alloc: std.mem.Allocator, scopes: &[]&[]u8): !AccessToken;
    fn idTokenAt(_: auto, alloc: std.mem.Allocator, scopes: &[]&[]u8, now_unix_sec: i64): !([]u8)?;
    fn idToken(_: auto, alloc: std.mem.Allocator, scopes: &[]&[]u8): !([]u8)?;
    fn findTokenInfoAt(_: auto, alloc: std.mem.Allocator, scopes: &[]&[]u8, force_refresh: bool, now_unix_sec: i64): !TokenInfo;
    fn findTokenInfo(_: auto, alloc: std.mem.Allocator, scopes: &[]&[]u8, force_refresh: bool): !TokenInfo;
    fn invalidateCache(_: auto, alloc: std.mem.Allocator, scopes: &[]&[]u8): !void;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum StorageTypeKind {
    Memory,
    Disk
}

export class AuthenticatorBuilder {
    http_client: HttpClient,
    storage_kind: StorageTypeKind,
    disk_path: ([]u8)?,
    auth_flow: AuthFlow,
    built: bool,
    fn init(auth_flow: AuthFlow, client: HttpClient): AuthenticatorBuilder;
    fn withHttpClient(_: auto, client: HttpClient): &mut AuthenticatorBuilder;
    fn withTimeoutMs(_: auto, timeout_ms: u64): &mut AuthenticatorBuilder;
    fn persistTokensToDisk(_: auto, alloc: std.mem.Allocator, path: &[]u8): !&mut AuthenticatorBuilder;
    fn withDeviceFlowDelegate(_: auto, alloc: std.mem.Allocator, delegate: DeviceFlowDelegate): &mut AuthenticatorBuilder;
    fn withInstalledFlowDelegate(_: auto, alloc: std.mem.Allocator, delegate: InstalledFlowDelegate): &mut AuthenticatorBuilder;
    fn forceAccountSelection(_: auto, force: bool): &mut AuthenticatorBuilder;
    fn requestIdToken(_: auto): &mut AuthenticatorBuilder;
    fn build(_: auto, alloc: std.mem.Allocator): !Authenticator;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class InstalledFlowAuthenticator {
    fn builder(app_secret: ApplicationSecret, method: InstalledFlowReturnMethod): AuthenticatorBuilder;
    fn withClient(app_secret: ApplicationSecret, method: InstalledFlowReturnMethod, client: HttpClient): AuthenticatorBuilder;
}

export class DeviceFlowAuthenticator {
    fn builder(alloc: std.mem.Allocator, app_secret: ApplicationSecret): !AuthenticatorBuilder;
    fn withClient(alloc: std.mem.Allocator, app_secret: ApplicationSecret, client: HttpClient): !AuthenticatorBuilder;
}

export class ServiceAccountAuthenticator {
    fn builder(alloc: std.mem.Allocator, key: ServiceAccountKey): !AuthenticatorBuilder;
    fn withClient(alloc: std.mem.Allocator, key: ServiceAccountKey, client: HttpClient): !AuthenticatorBuilder;
    fn withClientAndSubject(alloc: std.mem.Allocator, key: ServiceAccountKey, subject: &[]u8, client: HttpClient): !AuthenticatorBuilder;
}

export class ServiceAccountImpersonationAuthenticator {
    fn builder(alloc: std.mem.Allocator, secret: AuthorizedUserSecret, email: &[]u8): !AuthenticatorBuilder;
    fn withClient(alloc: std.mem.Allocator, secret: AuthorizedUserSecret, email: &[]u8, client: HttpClient): !AuthenticatorBuilder;
}

export class ApplicationDefaultCredentialsAuthenticator {
    fn fromEnvironment(alloc: std.mem.Allocator): !AdcDiscoveryResult;
    fn builder(alloc: std.mem.Allocator, opts: ApplicationDefaultCredentialsFlowOpts): !AuthenticatorBuilder;
    fn withClient(alloc: std.mem.Allocator, opts: ApplicationDefaultCredentialsFlowOpts, client: HttpClient): !AuthenticatorBuilder;
}

export class AuthorizedUserAuthenticator {
    fn builder(alloc: std.mem.Allocator, secret: AuthorizedUserSecret): !AuthenticatorBuilder;
    fn withClient(alloc: std.mem.Allocator, secret: AuthorizedUserSecret, client: HttpClient): !AuthenticatorBuilder;
}

export class ExternalAccountAuthenticator {
    fn builder(secret: ExternalAccountSecret): AuthenticatorBuilder;
    fn withClient(secret: ExternalAccountSecret, client: HttpClient): AuthenticatorBuilder;
}

export class AccessTokenAuthenticator {
    fn builder(alloc: std.mem.Allocator, access_token: &[]u8): !AuthenticatorBuilder;
    fn withClient(alloc: std.mem.Allocator, access_token: &[]u8, client: HttpClient): !AuthenticatorBuilder;
}

