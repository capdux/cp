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

export class WwwAuthenticateParam {
    key: []u8,
    value: []u8,
}

export class WwwAuthenticateChallenge {
    scheme: []u8,
    parameters: std.ArrayList(WwwAuthenticateParam),
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn getParam(name: &[]u8): (&[]u8)?;
}

export fn parseWwwAuthenticateChallenges(allocator: std.mem.Allocator, header_val: &[]u8): ![]WwwAuthenticateChallenge;
export fn isDPoPNonceError(detail: OAuthErrorDetail, challenges: &[]WwwAuthenticateChallenge): bool;
export fn isValidOAuthErrorString(s: &[]u8): bool;
export fn errorCodeFor(e: OAuthError): &[]u8;
export class MtlsEndpointAliases {
    token_endpoint: (&[]u8)?,
    revocation_endpoint: (&[]u8)?,
    introspection_endpoint: (&[]u8)?,
    device_authorization_endpoint: (&[]u8)?,
    pushed_authorization_request_endpoint: (&[]u8)?,
    backchannel_authentication_endpoint: (&[]u8)?,
    userinfo_endpoint: (&[]u8)?,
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

export class UrlParam {
    key: []u8,
    value: []u8,
}

export fn formUrlEncode(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export fn formUrlDecode(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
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

export class RequestOptions {
    allow_insecure_requests: bool,
    use_mtls_alias: bool,
    dpop_proof: (&[]u8)?,
    now_epoch: i64,
}

export class TokenEndpointResponse {
    access_token: []u8,
    token_type: []u8,
    expires_in: i64?,
    refresh_token: ([]u8)?,
    scope: ([]u8)?,
    id_token: ([]u8)?,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class PushedAuthorizationResponse {
    request_uri: []u8,
    expires_in: i64,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class DeviceAuthorizationResponse {
    device_code: []u8,
    user_code: []u8,
    verification_uri: []u8,
    verification_uri_complete: ([]u8)?,
    expires_in: i64,
    interval: i64?,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class BackchannelAuthenticationResponse {
    auth_req_id: []u8,
    expires_in: i64,
    interval: i64?,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class IntrospectionResponse {
    active: bool,
    scope: ([]u8)?,
    client_id: ([]u8)?,
    username: ([]u8)?,
    token_type: ([]u8)?,
    sub: ([]u8)?,
    aud: ([]u8)?,
    iss: ([]u8)?,
    exp: i64?,
    iat: i64?,
    nbf: i64?,
    fn deinit(_: auto, allocator: std.mem.Allocator);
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

export fn parseJwsAlg(alg: &[]u8): JwsAlg?;
export fn jwsAlgName(alg: JwsAlg): &[]u8;
export fn isSupportedJwsAlg(alg: &[]u8): bool;
export fn jwsAlgHashBits(alg: JwsAlg): u16;
export fn b64uEncode(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export fn b64uDecode(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export fn fillRandomBytes(out: []u8);
export fn generateRandomToken(allocator: std.mem.Allocator, num_bytes: usize): ![]u8;
export fn generateRandomCodeVerifier(allocator: std.mem.Allocator): ![]u8;
export fn generateRandomState(allocator: std.mem.Allocator): ![]u8;
export fn generateRandomNonce(allocator: std.mem.Allocator): ![]u8;
export fn sha256Digest(data: &[]u8): [32]u8;
export fn sha384Digest(data: &[]u8): [48]u8;
export fn sha512Digest(data: &[]u8): [64]u8;
export fn calculatePKCECodeChallenge(allocator: std.mem.Allocator, code_verifier: &[]u8): ![]u8;
export fn verifyPKCECodeChallenge(allocator: std.mem.Allocator, code_verifier: &[]u8, expected_challenge: &[]u8): !bool;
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

export fn calculateJwkThumbprint(allocator: std.mem.Allocator, jwk: Jwk): ![]u8;
export fn hmacSign(allocator: std.mem.Allocator, alg: JwsAlg, secret: &[]u8, signing_input: &[]u8): ![]u8;
export fn signJwtHmac(allocator: std.mem.Allocator, alg: JwsAlg, header_json: &[]u8, payload_json: &[]u8, secret: &[]u8): ![]u8;
export fn verifyJwtHmac(allocator: std.mem.Allocator, alg: JwsAlg, signing_input: &[]u8, sig_b64u: &[]u8, secret: &[]u8): !bool;
export fn calculateIdTokenHash(allocator: std.mem.Allocator, value: &[]u8, alg: JwsAlg): ![]u8;
export fn idTokenHashMatches(allocator: std.mem.Allocator, value: &[]u8, actual_hash: &[]u8, alg: JwsAlg): !bool;
export class JwtHeader {
    alg: []u8,
    typ: ([]u8)?,
    kid: ([]u8)?,
    crit: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class JwtClaims {
    iss: ([]u8)?,
    sub: ([]u8)?,
    aud: std.ArrayList([]u8),
    azp: ([]u8)?,
    nonce: ([]u8)?,
    jti: ([]u8)?,
    client_id: ([]u8)?,
    scope: ([]u8)?,
    at_hash: ([]u8)?,
    c_hash: ([]u8)?,
    s_hash: ([]u8)?,
    exp: i64?,
    nbf: i64?,
    iat: i64?,
    auth_time: i64?,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class ParsedJwt {
    header: JwtHeader,
    claims: JwtClaims,
    signing_input: []u8,
    signature_b64u: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn normalizeTyp(allocator: std.mem.Allocator, raw_typ: &[]u8): ![]u8;
export fn jsonExtractString(allocator: std.mem.Allocator, json: &[]u8, field: &[]u8): !([]u8)?;
export fn jsonExtractInt(allocator: std.mem.Allocator, json: &[]u8, field: &[]u8): !i64?;
export fn jsonExtractBool(allocator: std.mem.Allocator, json: &[]u8, field: &[]u8): !bool?;
export fn parseJwtCompact(allocator: std.mem.Allocator, compact: &[]u8): !ParsedJwt;
export fn validateJwtTimestamps(claims: JwtClaims, now_epoch: i64, clock_skew: i64, clock_tolerance: i64): !void;
export fn validateIssuer(server: AuthorizationServer, claims: JwtClaims): !void;
export fn validateAudience(expected: &[]u8, claims: JwtClaims): !void;
export fn checkJwtType(allocator: std.mem.Allocator, expected: &[]u8, header: JwtHeader): !void;
export fn validateIdTokenNonce(claims: JwtClaims, expected_nonce: (&[]u8)?, expect_no_nonce: bool): !void;
export fn validateIdTokenAuthorizedParty(client: Client, claims: JwtClaims): !void;
export fn validateIdTokenAuthTime(client: Client, claims: JwtClaims, max_age: i64?, now_epoch: i64): !void;
export fn validateIdTokenClaims(server: AuthorizationServer, client: Client, claims: JwtClaims, expected_nonce: (&[]u8)?, expect_no_nonce: bool, max_age: i64?, now_epoch: i64): !void;
export fn validateJwtAccessToken(allocator: std.mem.Allocator, server: AuthorizationServer, compact_jwt: &[]u8, expected_audience: &[]u8, hmac_secret: (&[]u8)?, now_epoch: i64, clock_tolerance: i64): !ParsedJwt;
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

export enum ClientAuthMethod {
    client_secret_basic,
    client_secret_post,
    client_secret_jwt,
    private_key_jwt,
    tls_client_auth,
    none
}

export class ClientAuth {
    method: ClientAuthMethod,
    client_secret: (&[]u8)?,
    jwt_alg: JwsAlg,
    kid: (&[]u8)?,
}

export fn ClientSecretBasic(client_secret: &[]u8): ClientAuth;
export fn ClientSecretPost(client_secret: &[]u8): ClientAuth;
export fn ClientSecretJwt(client_secret: &[]u8, alg: JwsAlg): ClientAuth;
export fn PrivateKeyJwt(secret_or_key: &[]u8, alg: JwsAlg, kid: (&[]u8)?): ClientAuth;
export fn TlsClientAuth(): ClientAuth;
export fn None(): ClientAuth;
export fn encodeBasicCredentials(allocator: std.mem.Allocator, client_id: &[]u8, client_secret: &[]u8): ![]u8;
export fn buildClientAssertionJwt(allocator: std.mem.Allocator, server: AuthorizationServer, client: Client, alg: JwsAlg, secret: &[]u8, now_epoch: i64): ![]u8;
export fn applyClientAuth(allocator: std.mem.Allocator, server: AuthorizationServer, client: Client, auth: ClientAuth, req: &mut HttpRequest, body_params: &mut ParamList, now_epoch: i64): !void;
export class DPoPConfig {
    alg: JwsAlg,
    jwk: Jwk,
    signing_key: &[]u8,
    nonce: (&[]u8)?,
}

export fn createDPoPProof(allocator: std.mem.Allocator, cfg: DPoPConfig, http_method: &[]u8, http_uri: &[]u8, access_token: (&[]u8)?, now_epoch: i64): ![]u8;
export fn issueRequestObject(allocator: std.mem.Allocator, server: AuthorizationServer, client: Client, params: ParamList, alg: JwsAlg, signing_key: &[]u8, now_epoch: i64): ![]u8;
export enum DiscoveryAlgorithm {
    oidc,
    oauth2
}

export enum StateExpectation {
    match_expected,
    skip_state_check,
    expect_no_state
}

export enum EndpointKind {
    authorization,
    token,
    userinfo,
    jwks,
    registration,
    revocation,
    introspection,
    pushed_authorization_request,
    device_authorization,
    backchannel_authentication
}

export fn checkProtocol(url: &[]u8, enforce_https: bool): !void;
export fn resolveEndpoint(server: AuthorizationServer, kind: EndpointKind, use_mtls_alias: bool, enforce_https: bool): !&[]u8;
export fn getContentType(raw_ct: &[]u8): &[]u8;
export fn assertApplicationJson(response: HttpResponse): !void;
export fn checkOAuthBodyError(allocator: std.mem.Allocator, response: HttpResponse, expected_status: u16): !void;
export fn buildDiscoveryUrl(allocator: std.mem.Allocator, issuer: &[]u8, algo: DiscoveryAlgorithm, allow_insecure: bool): ![]u8;
export fn discoveryRequest(allocator: std.mem.Allocator, issuer: &[]u8, algo: DiscoveryAlgorithm, opts: RequestOptions): !HttpRequest;
export fn processDiscoveryResponse(allocator: std.mem.Allocator, expected_issuer: &[]u8, response: HttpResponse): !AuthorizationServer;
export fn buildResourceDiscoveryUrl(allocator: std.mem.Allocator, resource_id: &[]u8, allow_insecure: bool): ![]u8;
export fn processResourceDiscoveryResponse(allocator: std.mem.Allocator, expected_resource: &[]u8, response: HttpResponse): !ProtectedResourceMetadata;
export fn validateAuthResponse(server: AuthorizationServer, params: ParamList, state_mode: StateExpectation, expected_state: (&[]u8)?): !&[]u8;
export fn validateJwtAuthResponse(allocator: std.mem.Allocator, server: AuthorizationServer, client: Client, response_jwt: &[]u8, hmac_secret: (&[]u8)?, now_epoch: i64): !ParsedJwt;
export fn authorizationCodeGrantRequest(allocator: std.mem.Allocator, server: AuthorizationServer, client: Client, auth: ClientAuth, code: &[]u8, redirect_uri: &[]u8, code_verifier: (&[]u8)?, opts: RequestOptions): !HttpRequest;
export fn refreshTokenGrantRequest(allocator: std.mem.Allocator, server: AuthorizationServer, client: Client, auth: ClientAuth, refresh_token: &[]u8, scope: (&[]u8)?, opts: RequestOptions): !HttpRequest;
export fn clientCredentialsGrantRequest(allocator: std.mem.Allocator, server: AuthorizationServer, client: Client, auth: ClientAuth, scope: (&[]u8)?, opts: RequestOptions): !HttpRequest;
export fn deviceCodeGrantRequest(allocator: std.mem.Allocator, server: AuthorizationServer, client: Client, auth: ClientAuth, device_code: &[]u8, opts: RequestOptions): !HttpRequest;
export fn backchannelAuthenticationGrantRequest(allocator: std.mem.Allocator, server: AuthorizationServer, client: Client, auth: ClientAuth, auth_req_id: &[]u8, opts: RequestOptions): !HttpRequest;
export fn processGenericAccessTokenResponse(allocator: std.mem.Allocator, response: HttpResponse): !TokenEndpointResponse;
export fn processAuthorizationCodeResponse(allocator: std.mem.Allocator, server: AuthorizationServer, client: Client, response: HttpResponse, expected_nonce: (&[]u8)?, expect_no_nonce: bool, now_epoch: i64): !TokenEndpointResponse;
export fn pushedAuthorizationRequest(allocator: std.mem.Allocator, server: AuthorizationServer, client: Client, auth: ClientAuth, params: &mut ParamList, opts: RequestOptions): !HttpRequest;
export fn processPushedAuthorizationResponse(allocator: std.mem.Allocator, response: HttpResponse): !PushedAuthorizationResponse;
export fn revocationRequest(allocator: std.mem.Allocator, server: AuthorizationServer, client: Client, auth: ClientAuth, token: &[]u8, token_type_hint: (&[]u8)?, opts: RequestOptions): !HttpRequest;
export fn processRevocationResponse(allocator: std.mem.Allocator, response: HttpResponse): !void;
export fn introspectionRequest(allocator: std.mem.Allocator, server: AuthorizationServer, client: Client, auth: ClientAuth, token: &[]u8, token_type_hint: (&[]u8)?, opts: RequestOptions): !HttpRequest;
export fn processIntrospectionResponse(allocator: std.mem.Allocator, response: HttpResponse): !IntrospectionResponse;
export fn protectedResourceRequest(allocator: std.mem.Allocator, access_token: &[]u8, method: &[]u8, url: &[]u8, opts: RequestOptions): !HttpRequest;
export fn userInfoRequest(allocator: std.mem.Allocator, server: AuthorizationServer, access_token: &[]u8, opts: RequestOptions): !HttpRequest;
export fn processUserInfoResponse(allocator: std.mem.Allocator, expected_subject: (&[]u8)?, response: HttpResponse): ![]u8;
export fn deviceAuthorizationRequest(allocator: std.mem.Allocator, server: AuthorizationServer, client: Client, auth: ClientAuth, params: &mut ParamList, opts: RequestOptions): !HttpRequest;
export fn processDeviceAuthorizationResponse(allocator: std.mem.Allocator, response: HttpResponse): !DeviceAuthorizationResponse;
export fn backchannelAuthenticationRequest(allocator: std.mem.Allocator, server: AuthorizationServer, client: Client, auth: ClientAuth, params: &mut ParamList, opts: RequestOptions): !HttpRequest;
export fn processBackchannelAuthenticationResponse(allocator: std.mem.Allocator, response: HttpResponse): !BackchannelAuthenticationResponse;
export fn dynamicClientRegistrationRequest(allocator: std.mem.Allocator, server: AuthorizationServer, metadata_json: &[]u8, initial_access_token: (&[]u8)?, opts: RequestOptions): !HttpRequest;
export fn processDynamicClientRegistrationResponse(allocator: std.mem.Allocator, response: HttpResponse): ![]u8;
