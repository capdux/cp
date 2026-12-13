// Type definitions for CP

export error OAuthError { UnsupportedOperation, OperationProcessingError, ResponseBodyError, AuthorizationResponseError, WwwAuthenticateChallenge, JwtUserInfoExpected, ParseError, InvalidResponse, InvalidRequest, ResponseIsNotJson, ResponseIsNotConform, HttpRequestForbidden, RequestProtocolForbidden, JwtTimestampCheckFailed, JwtClaimComparisonFailed, JsonAttributeComparisonFailed, KeySelectionFailed, MissingServerMetadata, InvalidServerMetadata, InvalidSignature, InvalidState, InvalidNonce, OutOfMemory }

export class OAuthErrorDetail {
    code: &[]u8,
    message: &[]u8,
    status: u16,
    oauth_error: (&[]u8)?,
    error_description: (&[]u8)?,
    error_uri: (&[]u8)?,
}

export class AuthorizationServer {
    issuer: &[]u8,
    authorization_endpoint: (&[]u8)?,
    token_endpoint: (&[]u8)?,
    userinfo_endpoint: (&[]u8)?,
    jwks_uri: (&[]u8)?,
    registration_endpoint: (&[]u8)?,
    revocation_endpoint: (&[]u8)?,
    introspection_endpoint: (&[]u8)?,
    pushed_authorization_request_endpoint: (&[]u8)?,
    device_authorization_endpoint: (&[]u8)?,
    backchannel_authentication_endpoint: (&[]u8)?,
    authorization_response_iss_parameter_supported: bool,
    require_pushed_authorization_requests: bool,
    mtls_endpoint_aliases: MtlsEndpointAliases?,
}

export class ProtectedResourceMetadata {
    resource: &[]u8,
    authorization_servers: &[]&[]u8,
    jwks_uri: (&[]u8)?,
    scopes_supported: &[]&[]u8,
    bearer_methods_supported: &[]&[]u8,
}

export class Client {
    client_id: &[]u8,
    client_secret: (&[]u8)?,
    token_endpoint_auth_method: (&[]u8)?,
    id_token_signed_response_alg: (&[]u8)?,
    userinfo_signed_response_alg: (&[]u8)?,
    authorization_signed_response_alg: (&[]u8)?,
    clock_skew: i64,
    clock_tolerance: i64,
    default_max_age: i64?,
    require_auth_time: bool,
}

export class HttpHeader {
    name: []u8,
    value: []u8,
}

export class HttpRequest {
    method: &[]u8,
    url: []u8,
    headers: std.ArrayList(HttpHeader),
    body: ([]u8)?,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn setHeader(_: auto, allocator: std.mem.Allocator, name: &[]u8, value: &[]u8): !void;
    fn getHeader(name: &[]u8): (&[]u8)?;
}

export class HttpResponse {
    status: u16,
    content_type: &[]u8,
    www_authenticate: (&[]u8)?,
    dpop_nonce: (&[]u8)?,
    body: &[]u8,
}

export class ParamList {
    items: std.ArrayList(UrlParam),
    fn init(): ParamList;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn set(_: auto, allocator: std.mem.Allocator, key: &[]u8, value: &[]u8): !void;
    fn append(_: auto, allocator: std.mem.Allocator, key: &[]u8, value: &[]u8): !void;
    fn get(key: &[]u8): (&[]u8)?;
    fn has(key: &[]u8): bool;
    fn delete(_: auto, allocator: std.mem.Allocator, key: &[]u8);
    fn toQueryString(allocator: std.mem.Allocator): ![]u8;
    fn parseQueryString(allocator: std.mem.Allocator, raw: &[]u8): !ParamList;
}

export enum JwsAlg {
    HS256,
    HS384,
    HS512,
    RS256,
    RS384,
    RS512,
    PS256,
    PS384,
    PS512,
    ES256,
    ES384,
    ES512,
    EdDSA,
    Ed25519
}

export class Jwk {
    kty: &[]u8,
    kid: (&[]u8)?,
    alg: (&[]u8)?,
    use: (&[]u8)?,
    crv: (&[]u8)?,
    x: (&[]u8)?,
    y: (&[]u8)?,
    n: (&[]u8)?,
    e: (&[]u8)?,
    k: (&[]u8)?,
}

export class JwksCache {
    keys: std.ArrayList(Jwk),
    updated_at: i64,
    ttl_seconds: i64,
    fn init(ttl_seconds: i64): JwksCache;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn isFresh(now_epoch: i64): bool;
    fn setKeys(_: auto, allocator: std.mem.Allocator, new_keys: &[]Jwk, now_epoch: i64): !void;
    fn clear(_: auto);
    fn selectKey(header: JwtHeader): !Jwk;
}

export enum DiscoveryAlgorithm {
    oidc,
    oauth2
}

export error OpenIdClientError { InvalidConfiguration, InvalidClientAuth, InvalidResponse, InvalidState, InvalidNonce, InvalidSubject, InvalidIssuer, MissingEndpoint, MissingIdToken, MissingAccessToken, InsecureRequestForbidden, UnsupportedResponseMode, UnsupportedGrantType, DeviceAuthorizationPending, DeviceSlowDown, OutOfMemory }

export class ClientError {
    code: &[]u8,
    message: &[]u8,
    status: u16,
    oauth_error: (&[]u8)?,
    error_description: (&[]u8)?,
    cause_detail: (&[]u8)?,
    fn init(code: &[]u8, message: &[]u8): ClientError;
    fn fromOAuthDetail(detail: OAuthErrorDetail): ClientError;
    fn isOAuthResponseError(): bool;
    fn isServerError(): bool;
}

export enum ClientAuthKind {
    ClientSecretBasic,
    ClientSecretPost,
    ClientSecretJwt,
    PrivateKeyJwt,
    TlsClientAuth,
    None
}

export class ClientAuthMethod {
    kind: ClientAuthKind,
    client_secret: (&[]u8)?,
    jwt_alg: JwsAlg,
    kid: (&[]u8)?,
    private_key_material: (&[]u8)?,
    fn methodName(): &[]u8;
    fn toOAuthClientAuth(client: Client): !ClientAuth;
}

export fn ClientSecretPost(client_secret: (&[]u8)?): ClientAuthMethod;
export fn ClientSecretBasic(client_secret: (&[]u8)?): ClientAuthMethod;
export fn ClientSecretJwt(client_secret: (&[]u8)?, alg: JwsAlg): ClientAuthMethod;
export fn PrivateKeyJwt(private_key_material: &[]u8, kid: (&[]u8)?): ClientAuthMethod;
export fn TlsClientAuth(): ClientAuthMethod;
export fn None(): ClientAuthMethod;
export fn calculatePKCECodeChallenge(allocator: std.mem.Allocator, code_verifier: &[]u8): ![]u8;
export fn verifyPKCECodeChallenge(allocator: std.mem.Allocator, code_verifier: &[]u8, expected: &[]u8): !bool;
export fn randomPKCECodeVerifier(allocator: std.mem.Allocator): ![]u8;
export fn randomNonce(allocator: std.mem.Allocator): ![]u8;
export fn randomState(allocator: std.mem.Allocator): ![]u8;
export class DPoPKeyPair {
    public_jwk: Jwk,
    private_secret: &[]u8,
    alg: JwsAlg,
}

export class DPoPHandle {
    key_pair: DPoPKeyPair,
    cached_nonce: ([]u8)?,
    nonce_updates: usize,
    fn init(key_pair: DPoPKeyPair): DPoPHandle;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn updateNonceFromResponse(_: auto, allocator: std.mem.Allocator, resp: &HttpResponse): !bool;
    fn shouldRetryWithNonce(_: auto, allocator: std.mem.Allocator, resp: &HttpResponse): !bool;
    fn buildProof(allocator: std.mem.Allocator, method: &[]u8, url: &[]u8, access_token: (&[]u8)?, now_sec: i64): ![]u8;
    fn attachProof(allocator: std.mem.Allocator, req: &mut HttpRequest, access_token: (&[]u8)?, now_sec: i64): !void;
}

export class Configuration {
    server: AuthorizationServer,
    client: Client,
    client_auth: ClientAuthMethod,
    jwks_cache: JwksCache,
    allow_insecure_requests: bool,
    timeout_ms: u32,
    use_jwt_response_mode: bool,
    use_code_id_token_response_type: bool,
    use_id_token_response_type: bool,
    non_repudiation_checks: bool,
    detached_signature_checks: bool,
    decrypting_responses_enabled: bool,
    content_encryption_algs: &[]&[]u8,
    fn init(server: AuthorizationServer, client_id: &[]u8, client_secret: (&[]u8)?, client_auth: ClientAuthMethod?): Configuration;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn serverMetadata(_: auto): &AuthorizationServer;
    fn clientMetadata(_: auto): &Client;
    fn validateUrlSecurity(url: &[]u8): !void;
    fn defaultResponseType(): &[]u8;
    fn defaultResponseMode(): (&[]u8)?;
}

export fn allowInsecureRequests(config: &mut Configuration);
export fn setJwksCache(config: &mut Configuration, cache: JwksCache);
export fn getJwksCache(config: &Configuration): &JwksCache;
export fn enableNonRepudiationChecks(config: &mut Configuration);
export fn useJwtResponseMode(config: &mut Configuration);
export fn enableDetachedSignatureResponseChecks(config: &mut Configuration);
export fn useCodeIdTokenResponseType(config: &mut Configuration);
export fn useIdTokenResponseType(config: &mut Configuration);
export fn enableDecryptingResponses(config: &mut Configuration, content_encryption_algs: &[]&[]u8);
export fn getDPoPHandle(_: &Configuration, key_pair: DPoPKeyPair): DPoPHandle;
export class DiscoveryOptions {
    algorithm: DiscoveryAlgorithm,
    allow_insecure: bool,
    timeout_ms: u32,
}

export fn buildDiscoveryRequest(allocator: std.mem.Allocator, issuer: &[]u8, options: DiscoveryOptions): !HttpRequest;
export fn discoveryFromResponse(allocator: std.mem.Allocator, expected_issuer: &[]u8, response: &HttpResponse, client_id: &[]u8, client_secret: (&[]u8)?, client_auth: ClientAuthMethod?, options: DiscoveryOptions): !Configuration;
export fn buildDynamicClientRegistrationRequest(allocator: std.mem.Allocator, auth_server: &AuthorizationServer, metadata_json: &[]u8, initial_access_token: (&[]u8)?, allow_insecure: bool): !HttpRequest;
export fn dynamicClientRegistrationFromResponse(allocator: std.mem.Allocator, auth_server: AuthorizationServer, response: &HttpResponse, client_auth: ClientAuthMethod?): !Configuration;
export class AuthUrlParam {
    key: &[]u8,
    value: &[]u8,
}

export fn buildAuthorizationUrl(allocator: std.mem.Allocator, config: &Configuration, params: &[]AuthUrlParam): ![]u8;
export fn buildAuthorizationUrlWithJAR(allocator: std.mem.Allocator, config: &Configuration, params: &[]AuthUrlParam, signing_secret: &[]u8, alg: JwsAlg, now_sec: i64): ![]u8;
export fn buildPushedAuthorizationRequest(allocator: std.mem.Allocator, config: &Configuration, params: &[]AuthUrlParam, dpop: (&DPoPHandle)?, now_sec: i64): !HttpRequest;
export fn buildAuthorizationUrlFromPARResponse(allocator: std.mem.Allocator, config: &Configuration, par_response: &HttpResponse): ![]u8;
export fn buildEndSessionUrl(allocator: std.mem.Allocator, config: &Configuration, end_session_endpoint: &[]u8, params: &[]AuthUrlParam): ![]u8;
export class AuthCodeChecks {
    pkce_code_verifier: (&[]u8)?,
    expected_state: (&[]u8)?,
    expected_nonce: (&[]u8)?,
    id_token_expected: bool,
    max_age: i64?,
}

export class TokenEndpointResponse {
    access_token: []u8,
    token_type: []u8,
    expires_in: i64?,
    refresh_token: ([]u8)?,
    id_token: ([]u8)?,
    scope: ([]u8)?,
    received_at: i64,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn hasIdToken(): bool;
    fn hasRefreshToken(): bool;
    fn expiresIn(now_sec: i64): i64?;
    fn claimsSub(allocator: std.mem.Allocator): !([]u8)?;
}

export fn buildAuthorizationCodeGrantRequest(allocator: std.mem.Allocator, config: &Configuration, callback_url: &[]u8, redirect_uri: &[]u8, checks: AuthCodeChecks, extra_params: &[]AuthUrlParam, dpop: (&DPoPHandle)?, now_sec: i64): !HttpRequest;
export fn processTokenGrantResponse(allocator: std.mem.Allocator, config: &Configuration, response: &HttpResponse, checks: AuthCodeChecks, hmac_secret: (&[]u8)?, now_sec: i64): !TokenEndpointResponse;
export fn buildGenericGrantRequest(allocator: std.mem.Allocator, config: &Configuration, grant_type: &[]u8, params: &[]AuthUrlParam, dpop: (&DPoPHandle)?, now_sec: i64): !HttpRequest;
export fn buildRefreshTokenGrantRequest(allocator: std.mem.Allocator, config: &Configuration, refresh_token: &[]u8, extra_params: &[]AuthUrlParam, dpop: (&DPoPHandle)?, now_sec: i64): !HttpRequest;
export fn buildClientCredentialsGrantRequest(allocator: std.mem.Allocator, config: &Configuration, extra_params: &[]AuthUrlParam, dpop: (&DPoPHandle)?, now_sec: i64): !HttpRequest;
export fn buildDeviceAuthorizationRequest(allocator: std.mem.Allocator, config: &Configuration, params: &[]AuthUrlParam, now_sec: i64): !HttpRequest;
export fn buildBackchannelAuthRequest(allocator: std.mem.Allocator, config: &Configuration, params: &[]AuthUrlParam, now_sec: i64): !HttpRequest;
export fn buildDevicePollGrantRequest(allocator: std.mem.Allocator, config: &Configuration, device_code: &[]u8, dpop: (&DPoPHandle)?, now_sec: i64): !HttpRequest;
export fn buildBackchannelPollGrantRequest(allocator: std.mem.Allocator, config: &Configuration, auth_req_id: &[]u8, dpop: (&DPoPHandle)?, now_sec: i64): !HttpRequest;
export class ImplicitAuthResult {
    id_token: []u8,
    state: ([]u8)?,
    claims_json: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn implicitAuthentication(allocator: std.mem.Allocator, config: &Configuration, callback_url: &[]u8, expected_nonce: &[]u8, expected_state: (&[]u8)?, hmac_secret: (&[]u8)?): !ImplicitAuthResult;
export enum PollStatus {
    Ready,
    Pending,
    SlowDown
}

export fn classifyPollResponse(allocator: std.mem.Allocator, response: &HttpResponse): !PollStatus;
export fn buildUserInfoRequest(allocator: std.mem.Allocator, config: &Configuration, access_token: &[]u8, dpop: (&DPoPHandle)?, now_sec: i64): !HttpRequest;
export fn parseUserInfoResponse(allocator: std.mem.Allocator, response: &HttpResponse, expected_subject: &[]u8): ![]u8;
export fn buildTokenIntrospectionRequest(allocator: std.mem.Allocator, config: &Configuration, token: &[]u8, token_type_hint: (&[]u8)?, now_sec: i64): !HttpRequest;
export fn parseTokenIntrospectionResponse(allocator: std.mem.Allocator, response: &HttpResponse): !bool;
export fn buildTokenRevocationRequest(allocator: std.mem.Allocator, config: &Configuration, token: &[]u8, token_type_hint: (&[]u8)?, now_sec: i64): !HttpRequest;
export fn verifyTokenRevocationResponse(allocator: std.mem.Allocator, response: &HttpResponse): !void;
export fn buildProtectedResourceRequest(allocator: std.mem.Allocator, config: &Configuration, access_token: &[]u8, method: &[]u8, url: &[]u8, body: (&[]u8)?, dpop: (&DPoPHandle)?, now_sec: i64): !HttpRequest;
export class PassportRequest {
    protocol: &[]u8,
    host_header: (&[]u8)?,
    x_forwarded_host: (&[]u8)?,
    trust_proxy: bool,
    original_url: &[]u8,
}

export fn resolveRequestHost(req: &PassportRequest): (&[]u8)?;
export class PassportAuthOptions {
    scope: (&[]u8)?,
    prompt: (&[]u8)?,
    login_hint: (&[]u8)?,
    id_token_hint: (&[]u8)?,
    callback_url: (&[]u8)?,
    resource: (&[]u8)?,
    state: (&[]u8)?,
}

export class PassportSessionState {
    code_verifier: []u8,
    state: ([]u8)?,
    nonce: ([]u8)?,
    max_age: i64?,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn toAuthCodeChecks(): AuthCodeChecks;
}

export class PassportAuthorizationRedirect {
    redirect_url: []u8,
    session_state: PassportSessionState,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class PassportStrategyOptions {
    config: &Configuration,
    name: (&[]u8)?,
    session_key: (&[]u8)?,
    callback_url: (&[]u8)?,
    scope: (&[]u8)?,
    resource: (&[]u8)?,
    use_par: bool,
    use_jar: bool,
    pass_req_to_callback: bool,
}

export class PassportStrategy {
    name: &[]u8,
    session_key: &[]u8,
    config: &Configuration,
    callback_url: (&[]u8)?,
    scope: (&[]u8)?,
    resource: (&[]u8)?,
    use_par: bool,
    use_jar: bool,
    pass_req_to_callback: bool,
    fn init(options: PassportStrategyOptions): !PassportStrategy;
    fn currentUrl(allocator: std.mem.Allocator, req: &PassportRequest): ![]u8;
    fn buildAuthorizationRedirect(allocator: std.mem.Allocator, options: PassportAuthOptions): !PassportAuthorizationRedirect;
    fn isCallbackRequest(url: &[]u8): bool;
}

