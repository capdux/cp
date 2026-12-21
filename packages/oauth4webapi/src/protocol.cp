const std = @import("std");
import { endsWith, eqIgnoreCase, startsWith, strEq, trim } from "cap:ascii";
import { OAuthError } from "./errors.cp";
import {
    AuthorizationServer,
    BackchannelAuthenticationResponse,
    Client,
    DeviceAuthorizationResponse,
    HttpRequest,
    HttpResponse,
    IntrospectionResponse,
    ParamList,
    ProtectedResourceMetadata,
    PushedAuthorizationResponse,
    RequestOptions,
    TokenEndpointResponse,
} from "./types.cp";
import { ClientAuth, applyClientAuth } from "./client_auth.cp";
import {
    ParsedJwt,
    checkJwtType,
    jsonExtractBool,
    jsonExtractInt,
    jsonExtractString,
    parseJwtCompact,
    validateAudience,
    validateIdTokenClaims,
    validateIssuer,
    validateJwtTimestamps,
} from "./jwt.cp";
import { parseJwsAlg, verifyJwtHmac } from "./crypto_utils.cp";

pub enum DiscoveryAlgorithm {
    oidc,
    oauth2,
}

pub enum StateExpectation {
    match_expected,
    skip_state_check,
    expect_no_state,
}

pub enum EndpointKind {
    authorization,
    token,
    userinfo,
    jwks,
    registration,
    revocation,
    introspection,
    pushed_authorization_request,
    device_authorization,
    backchannel_authentication,
}

pub fn checkProtocol(url: []const u8, enforce_https: bool): !void {
    if (startsWith(url, "https://")) return;
    if (startsWith(url, "http://")) {
        if (enforce_https) return error.HttpRequestForbidden;
        return;
    }
    return error.RequestProtocolForbidden;
}

pub fn resolveEndpoint(server: AuthorizationServer, kind: EndpointKind, use_mtls_alias: bool, enforce_https: bool): ![]const u8 {
    let raw: ([]const u8)? = null;
    if (use_mtls_alias) {
        if (aliases := server.mtls_endpoint_aliases) {
            raw = switch (kind) {
                .token => aliases.token_endpoint,
                .revocation => aliases.revocation_endpoint,
                .introspection => aliases.introspection_endpoint,
                .device_authorization => aliases.device_authorization_endpoint,
                .pushed_authorization_request => aliases.pushed_authorization_request_endpoint,
                .backchannel_authentication => aliases.backchannel_authentication_endpoint,
                .userinfo => aliases.userinfo_endpoint,
                else => null,
            };
        }
    }
    if (raw == null) {
        raw = switch (kind) {
            .authorization => server.authorization_endpoint,
            .token => server.token_endpoint,
            .userinfo => server.userinfo_endpoint,
            .jwks => server.jwks_uri,
            .registration => server.registration_endpoint,
            .revocation => server.revocation_endpoint,
            .introspection => server.introspection_endpoint,
            .pushed_authorization_request => server.pushed_authorization_request_endpoint,
            .device_authorization => server.device_authorization_endpoint,
            .backchannel_authentication => server.backchannel_authentication_endpoint,
        };
    }
    const url = raw orelse return error.MissingServerMetadata;
    try checkProtocol(url, enforce_https);
    return url;
}

pub fn getContentType(raw_ct: []const u8): []const u8 {
    const semi = std.mem.indexOfScalar(u8, raw_ct, ';') orelse raw_ct.len;
    return trim(raw_ct[0..semi]);
}

pub fn assertApplicationJson(response: HttpResponse): !void {
    const ct = getContentType(response.content_type);
    if (!eqIgnoreCase(ct, "application/json")) return error.ResponseIsNotJson;
}

pub fn checkOAuthBodyError(allocator: std.mem.Allocator, response: HttpResponse, expected_status: u16): !void {
    if (response.status == expected_status) return;
    if (response.status >= 400 && response.status < 500) {
        if (err_val := try jsonExtractString(allocator, response.body, "error")) {
            unsafe { allocator.free(err_val); }
            return error.ResponseBodyError;
        }
        if (response.www_authenticate != null) {
            return error.WwwAuthenticateChallenge;
        }
    }
    return error.InvalidResponse;
}

// RFC 8414 / OIDC Discovery URL construction
pub fn buildDiscoveryUrl(allocator: std.mem.Allocator, issuer: []const u8, algo: DiscoveryAlgorithm, allow_insecure: bool): ![]u8 {
    try checkProtocol(issuer, !allow_insecure);
    const scheme_end = (std.mem.indexOf(u8, issuer, "://") orelse return error.InvalidRequest) + 3;
    const path_start = std.mem.indexOfScalarPos(u8, issuer, scheme_end, '/') orelse issuer.len;
    const origin = issuer[0..path_start];
    let path = issuer[path_start..];
    while (path.len > 0 && path[path.len - 1] == '/') {
        path = path[0 .. path.len - 1];
    }

    if (algo == .oidc) {
        return try std.fmt.allocPrint(allocator, "{s}{s}/.well-known/openid-configuration", .{ origin, path });
    }
    // RFC 8414: insert /.well-known/oauth-authorization-server between origin and path
    if (path.len > 0) {
        return try std.fmt.allocPrint(allocator, "{s}/.well-known/oauth-authorization-server{s}", .{ origin, path });
    }
    return try std.fmt.allocPrint(allocator, "{s}/.well-known/oauth-authorization-server", .{origin});
}

pub fn discoveryRequest(allocator: std.mem.Allocator, issuer: []const u8, algo: DiscoveryAlgorithm, opts: RequestOptions): !HttpRequest {
    const url = try buildDiscoveryUrl(allocator, issuer, algo, opts.allow_insecure_requests);
    let req = HttpRequest{ method: "GET", url: url };
    errdefer req.deinit(allocator);
    try req.setHeader(allocator, "accept", "application/json");
    return req;
}

pub fn processDiscoveryResponse(allocator: std.mem.Allocator, expected_issuer: []const u8, response: HttpResponse): !AuthorizationServer {
    if (response.status != 200) return error.InvalidResponse;
    try assertApplicationJson(response);
    const iss = (try jsonExtractString(allocator, response.body, "issuer")) orelse return error.InvalidServerMetadata;
    defer { unsafe { allocator.free(iss); } }
    if (!strEq(iss, expected_issuer)) return error.JsonAttributeComparisonFailed;

    return AuthorizationServer{
        issuer: expected_issuer,
        authorization_endpoint: try jsonExtractString(allocator, response.body, "authorization_endpoint"),
        token_endpoint: try jsonExtractString(allocator, response.body, "token_endpoint"),
        userinfo_endpoint: try jsonExtractString(allocator, response.body, "userinfo_endpoint"),
        jwks_uri: try jsonExtractString(allocator, response.body, "jwks_uri"),
        registration_endpoint: try jsonExtractString(allocator, response.body, "registration_endpoint"),
        revocation_endpoint: try jsonExtractString(allocator, response.body, "revocation_endpoint"),
        introspection_endpoint: try jsonExtractString(allocator, response.body, "introspection_endpoint"),
        pushed_authorization_request_endpoint: try jsonExtractString(allocator, response.body, "pushed_authorization_request_endpoint"),
        device_authorization_endpoint: try jsonExtractString(allocator, response.body, "device_authorization_endpoint"),
        backchannel_authentication_endpoint: try jsonExtractString(allocator, response.body, "backchannel_authentication_endpoint"),
        authorization_response_iss_parameter_supported: (try jsonExtractBool(allocator, response.body, "authorization_response_iss_parameter_supported")) orelse false,
        require_pushed_authorization_requests: (try jsonExtractBool(allocator, response.body, "require_pushed_authorization_requests")) orelse false,
    };
}

// RFC 9728 OAuth 2.0 Protected Resource Metadata discovery
pub fn buildResourceDiscoveryUrl(allocator: std.mem.Allocator, resource_id: []const u8, allow_insecure: bool): ![]u8 {
    try checkProtocol(resource_id, !allow_insecure);
    const scheme_end = (std.mem.indexOf(u8, resource_id, "://") orelse return error.InvalidRequest) + 3;
    const path_start = std.mem.indexOfScalarPos(u8, resource_id, scheme_end, '/') orelse resource_id.len;
    const origin = resource_id[0..path_start];
    let path = resource_id[path_start..];
    while (path.len > 0 && path[path.len - 1] == '/') path = path[0 .. path.len - 1];
    if (path.len > 0) {
        return try std.fmt.allocPrint(allocator, "{s}/.well-known/oauth-protected-resource{s}", .{ origin, path });
    }
    return try std.fmt.allocPrint(allocator, "{s}/.well-known/oauth-protected-resource", .{origin});
}

pub fn processResourceDiscoveryResponse(allocator: std.mem.Allocator, expected_resource: []const u8, response: HttpResponse): !ProtectedResourceMetadata {
    if (response.status != 200) return error.InvalidResponse;
    try assertApplicationJson(response);
    const res = (try jsonExtractString(allocator, response.body, "resource")) orelse return error.InvalidServerMetadata;
    defer { unsafe { allocator.free(res); } }
    if (!strEq(res, expected_resource)) return error.JsonAttributeComparisonFailed;
    return ProtectedResourceMetadata{
        resource: expected_resource,
        jwks_uri: try jsonExtractString(allocator, response.body, "jwks_uri"),
    };
}

// Validate OAuth 2.0 Authorization Response callback parameters (RFC 6749 + RFC 9207)
pub fn validateAuthResponse(
    server: AuthorizationServer,
    params: ParamList,
    state_mode: StateExpectation,
    expected_state: ([]const u8)?,
): ![]const u8 {
    // Reject unexpected token/id_token in query for auth code flow
    if (params.has("error")) return error.AuthorizationResponseError;

    // RFC 9207 issuer identification validation
    if (iss := params.get("iss")) {
        if (!strEq(iss, server.issuer)) return error.JsonAttributeComparisonFailed;
    } else if (server.authorization_response_iss_parameter_supported) {
        return error.InvalidResponse;
    }

    // State verification
    switch (state_mode) {
        .skip_state_check => {},
        .expect_no_state => {
            if (params.has("state")) return error.InvalidState;
        },
        .match_expected => {
            const exp = expected_state orelse return error.InvalidRequest;
            const actual = params.get("state") orelse return error.InvalidState;
            if (!strEq(actual, exp)) return error.InvalidState;
        },
    }

    return params.get("code") orelse return error.InvalidResponse;
}

// JARM (JWT-Secured Authorization Response Mode) validation
pub fn validateJwtAuthResponse(
    allocator: std.mem.Allocator,
    server: AuthorizationServer,
    client: Client,
    response_jwt: []const u8,
    hmac_secret: ([]const u8)?,
    now_epoch: i64,
): !ParsedJwt {
    let parsed = try parseJwtCompact(allocator, response_jwt);
    errdefer parsed.deinit(allocator);
    if (secret := hmac_secret) {
        const alg = parseJwsAlg(parsed.header.alg) orelse return error.UnsupportedOperation;
        if (!(try verifyJwtHmac(allocator, alg, parsed.signing_input, parsed.signature_b64u, secret))) {
            return error.InvalidSignature;
        }
    }
    if (parsed.claims.exp == null) return error.JwtClaimComparisonFailed;
    try validateIssuer(server, parsed.claims);
    try validateAudience(client.client_id, parsed.claims);
    try validateJwtTimestamps(parsed.claims, now_epoch, client.clock_skew, client.clock_tolerance);
    return parsed;
}

fn buildAuthenticatedFormRequest(
    allocator: std.mem.Allocator,
    server: AuthorizationServer,
    client: Client,
    auth: ClientAuth,
    endpoint_kind: EndpointKind,
    body_params: *ParamList,
    opts: RequestOptions,
): !HttpRequest {
    const endpoint = try resolveEndpoint(server, endpoint_kind, opts.use_mtls_alias, !opts.allow_insecure_requests);
    let req = HttpRequest{ method: "POST", url: try unsafe { allocator.dupe(u8, endpoint) } };
    errdefer req.deinit(allocator);
    try req.setHeader(allocator, "accept", "application/json");
    try req.setHeader(allocator, "content-type", "application/x-www-form-urlencoded");
    try applyClientAuth(allocator, server, client, auth, *req, body_params, opts.now_epoch);
    if (dpop := opts.dpop_proof) {
        try req.setHeader(allocator, "dpop", dpop);
    }
    req.body = try body_params.toQueryString(allocator);
    return req;
}

pub fn authorizationCodeGrantRequest(
    allocator: std.mem.Allocator,
    server: AuthorizationServer,
    client: Client,
    auth: ClientAuth,
    code: []const u8,
    redirect_uri: []const u8,
    code_verifier: ([]const u8)?,
    opts: RequestOptions,
): !HttpRequest {
    let params = ParamList.init();
    defer params.deinit(allocator);
    try params.set(allocator, "grant_type", "authorization_code");
    try params.set(allocator, "code", code);
    try params.set(allocator, "redirect_uri", redirect_uri);
    if (cv := code_verifier) {
        try params.set(allocator, "code_verifier", cv);
    }
    return try buildAuthenticatedFormRequest(allocator, server, client, auth, .token, *params, opts);
}

pub fn refreshTokenGrantRequest(
    allocator: std.mem.Allocator,
    server: AuthorizationServer,
    client: Client,
    auth: ClientAuth,
    refresh_token: []const u8,
    scope: ([]const u8)?,
    opts: RequestOptions,
): !HttpRequest {
    let params = ParamList.init();
    defer params.deinit(allocator);
    try params.set(allocator, "grant_type", "refresh_token");
    try params.set(allocator, "refresh_token", refresh_token);
    if (s := scope) try params.set(allocator, "scope", s);
    return try buildAuthenticatedFormRequest(allocator, server, client, auth, .token, *params, opts);
}

pub fn clientCredentialsGrantRequest(
    allocator: std.mem.Allocator,
    server: AuthorizationServer,
    client: Client,
    auth: ClientAuth,
    scope: ([]const u8)?,
    opts: RequestOptions,
): !HttpRequest {
    let params = ParamList.init();
    defer params.deinit(allocator);
    try params.set(allocator, "grant_type", "client_credentials");
    if (s := scope) try params.set(allocator, "scope", s);
    return try buildAuthenticatedFormRequest(allocator, server, client, auth, .token, *params, opts);
}

pub fn deviceCodeGrantRequest(
    allocator: std.mem.Allocator,
    server: AuthorizationServer,
    client: Client,
    auth: ClientAuth,
    device_code: []const u8,
    opts: RequestOptions,
): !HttpRequest {
    let params = ParamList.init();
    defer params.deinit(allocator);
    try params.set(allocator, "grant_type", "urn:ietf:params:oauth:grant-type:device_code");
    try params.set(allocator, "device_code", device_code);
    return try buildAuthenticatedFormRequest(allocator, server, client, auth, .token, *params, opts);
}

pub fn backchannelAuthenticationGrantRequest(
    allocator: std.mem.Allocator,
    server: AuthorizationServer,
    client: Client,
    auth: ClientAuth,
    auth_req_id: []const u8,
    opts: RequestOptions,
): !HttpRequest {
    let params = ParamList.init();
    defer params.deinit(allocator);
    try params.set(allocator, "grant_type", "urn:openid:params:grant-type:ciba");
    try params.set(allocator, "auth_req_id", auth_req_id);
    return try buildAuthenticatedFormRequest(allocator, server, client, auth, .token, *params, opts);
}

pub fn processGenericAccessTokenResponse(allocator: std.mem.Allocator, response: HttpResponse): !TokenEndpointResponse {
    try checkOAuthBodyError(allocator, response, 200);
    try assertApplicationJson(response);
    const access_token = (try jsonExtractString(allocator, response.body, "access_token")) orelse return error.ResponseIsNotConform;
    errdefer { unsafe { allocator.free(access_token); } }
    let raw_type = (try jsonExtractString(allocator, response.body, "token_type")) orelse return error.ResponseIsNotConform;
    errdefer { unsafe { allocator.free(raw_type); } }
    // Normalize token_type to lowercase (bearer / dpop)
    let ti: usize = 0;
    while (ti < raw_type.len) {
        if (raw_type[ti] >= 'A' && raw_type[ti] <= 'Z') raw_type[ti] += 32;
        ti += 1;
    }
    return TokenEndpointResponse{
        access_token: access_token,
        token_type: raw_type,
        expires_in: try jsonExtractInt(allocator, response.body, "expires_in"),
        refresh_token: try jsonExtractString(allocator, response.body, "refresh_token"),
        scope: try jsonExtractString(allocator, response.body, "scope"),
        id_token: try jsonExtractString(allocator, response.body, "id_token"),
    };
}

pub fn processAuthorizationCodeResponse(
    allocator: std.mem.Allocator,
    server: AuthorizationServer,
    client: Client,
    response: HttpResponse,
    expected_nonce: ([]const u8)?,
    expect_no_nonce: bool,
    now_epoch: i64,
): !TokenEndpointResponse {
    let tok = try processGenericAccessTokenResponse(allocator, response);
    errdefer tok.deinit(allocator);
    if (id_tok := tok.id_token) {
        let parsed = try parseJwtCompact(allocator, id_tok);
        defer parsed.deinit(allocator);
        try validateIdTokenClaims(server, client, parsed.claims, expected_nonce, expect_no_nonce, null, now_epoch);
    }
    return tok;
}

pub fn pushedAuthorizationRequest(
    allocator: std.mem.Allocator,
    server: AuthorizationServer,
    client: Client,
    auth: ClientAuth,
    params: *ParamList,
    opts: RequestOptions,
): !HttpRequest {
    return try buildAuthenticatedFormRequest(allocator, server, client, auth, .pushed_authorization_request, params, opts);
}

pub fn processPushedAuthorizationResponse(allocator: std.mem.Allocator, response: HttpResponse): !PushedAuthorizationResponse {
    try checkOAuthBodyError(allocator, response, 201);
    try assertApplicationJson(response);
    const req_uri = (try jsonExtractString(allocator, response.body, "request_uri")) orelse return error.ResponseIsNotConform;
    errdefer { unsafe { allocator.free(req_uri); } }
    const exp = (try jsonExtractInt(allocator, response.body, "expires_in")) orelse return error.ResponseIsNotConform;
    if (exp <= 0) return error.ResponseIsNotConform;
    return PushedAuthorizationResponse{ request_uri: req_uri, expires_in: exp };
}

pub fn revocationRequest(
    allocator: std.mem.Allocator,
    server: AuthorizationServer,
    client: Client,
    auth: ClientAuth,
    token: []const u8,
    token_type_hint: ([]const u8)?,
    opts: RequestOptions,
): !HttpRequest {
    let params = ParamList.init();
    defer params.deinit(allocator);
    try params.set(allocator, "token", token);
    if (hint := token_type_hint) try params.set(allocator, "token_type_hint", hint);
    return try buildAuthenticatedFormRequest(allocator, server, client, auth, .revocation, *params, opts);
}

pub fn processRevocationResponse(allocator: std.mem.Allocator, response: HttpResponse): !void {
    try checkOAuthBodyError(allocator, response, 200);
}

pub fn introspectionRequest(
    allocator: std.mem.Allocator,
    server: AuthorizationServer,
    client: Client,
    auth: ClientAuth,
    token: []const u8,
    token_type_hint: ([]const u8)?,
    opts: RequestOptions,
): !HttpRequest {
    let params = ParamList.init();
    defer params.deinit(allocator);
    try params.set(allocator, "token", token);
    if (hint := token_type_hint) try params.set(allocator, "token_type_hint", hint);
    return try buildAuthenticatedFormRequest(allocator, server, client, auth, .introspection, *params, opts);
}

pub fn processIntrospectionResponse(allocator: std.mem.Allocator, response: HttpResponse): !IntrospectionResponse {
    try checkOAuthBodyError(allocator, response, 200);
    try assertApplicationJson(response);
    const active = (try jsonExtractBool(allocator, response.body, "active")) orelse return error.ResponseIsNotConform;
    return IntrospectionResponse{
        active: active,
        scope: try jsonExtractString(allocator, response.body, "scope"),
        client_id: try jsonExtractString(allocator, response.body, "client_id"),
        username: try jsonExtractString(allocator, response.body, "username"),
        token_type: try jsonExtractString(allocator, response.body, "token_type"),
        sub: try jsonExtractString(allocator, response.body, "sub"),
        aud: try jsonExtractString(allocator, response.body, "aud"),
        iss: try jsonExtractString(allocator, response.body, "iss"),
        exp: try jsonExtractInt(allocator, response.body, "exp"),
        iat: try jsonExtractInt(allocator, response.body, "iat"),
        nbf: try jsonExtractInt(allocator, response.body, "nbf"),
    };
}

pub fn protectedResourceRequest(
    allocator: std.mem.Allocator,
    access_token: []const u8,
    method: []const u8,
    url: []const u8,
    opts: RequestOptions,
): !HttpRequest {
    try checkProtocol(url, !opts.allow_insecure_requests);
    let req = HttpRequest{ method: method, url: try unsafe { allocator.dupe(u8, url) } };
    errdefer req.deinit(allocator);
    if (dpop := opts.dpop_proof) {
        const auth_val = try std.fmt.allocPrint(allocator, "DPoP {s}", .{access_token});
        defer { unsafe { allocator.free(auth_val); } }
        try req.setHeader(allocator, "authorization", auth_val);
        try req.setHeader(allocator, "dpop", dpop);
    } else {
        const auth_val = try std.fmt.allocPrint(allocator, "Bearer {s}", .{access_token});
        defer { unsafe { allocator.free(auth_val); } }
        try req.setHeader(allocator, "authorization", auth_val);
    }
    return req;
}

pub fn userInfoRequest(
    allocator: std.mem.Allocator,
    server: AuthorizationServer,
    access_token: []const u8,
    opts: RequestOptions,
): !HttpRequest {
    const endpoint = try resolveEndpoint(server, .userinfo, opts.use_mtls_alias, !opts.allow_insecure_requests);
    let req = try protectedResourceRequest(allocator, access_token, "GET", endpoint, opts);
    errdefer req.deinit(allocator);
    try req.setHeader(allocator, "accept", "application/json");
    return req;
}

pub fn processUserInfoResponse(
    allocator: std.mem.Allocator,
    expected_subject: ([]const u8)?,
    response: HttpResponse,
): ![]u8 {
    if (response.status != 200) {
        if (response.www_authenticate != null) return error.WwwAuthenticateChallenge;
        return error.InvalidResponse;
    }
    try assertApplicationJson(response);
    const sub = (try jsonExtractString(allocator, response.body, "sub")) orelse return error.ResponseIsNotConform;
    errdefer { unsafe { allocator.free(sub); } }
    if (exp_sub := expected_subject) {
        if (!strEq(sub, exp_sub)) return error.JsonAttributeComparisonFailed;
    }
    return sub;
}

pub fn deviceAuthorizationRequest(
    allocator: std.mem.Allocator,
    server: AuthorizationServer,
    client: Client,
    auth: ClientAuth,
    params: *ParamList,
    opts: RequestOptions,
): !HttpRequest {
    return try buildAuthenticatedFormRequest(allocator, server, client, auth, .device_authorization, params, opts);
}

pub fn processDeviceAuthorizationResponse(allocator: std.mem.Allocator, response: HttpResponse): !DeviceAuthorizationResponse {
    try checkOAuthBodyError(allocator, response, 200);
    try assertApplicationJson(response);
    const dc = (try jsonExtractString(allocator, response.body, "device_code")) orelse return error.ResponseIsNotConform;
    errdefer { unsafe { allocator.free(dc); } }
    const uc = (try jsonExtractString(allocator, response.body, "user_code")) orelse return error.ResponseIsNotConform;
    errdefer { unsafe { allocator.free(uc); } }
    const vu = (try jsonExtractString(allocator, response.body, "verification_uri")) orelse return error.ResponseIsNotConform;
    errdefer { unsafe { allocator.free(vu); } }
    const exp = (try jsonExtractInt(allocator, response.body, "expires_in")) orelse return error.ResponseIsNotConform;
    return DeviceAuthorizationResponse{
        device_code: dc,
        user_code: uc,
        verification_uri: vu,
        verification_uri_complete: try jsonExtractString(allocator, response.body, "verification_uri_complete"),
        expires_in: exp,
        interval: try jsonExtractInt(allocator, response.body, "interval"),
    };
}

pub fn backchannelAuthenticationRequest(
    allocator: std.mem.Allocator,
    server: AuthorizationServer,
    client: Client,
    auth: ClientAuth,
    params: *ParamList,
    opts: RequestOptions,
): !HttpRequest {
    return try buildAuthenticatedFormRequest(allocator, server, client, auth, .backchannel_authentication, params, opts);
}

pub fn processBackchannelAuthenticationResponse(allocator: std.mem.Allocator, response: HttpResponse): !BackchannelAuthenticationResponse {
    try checkOAuthBodyError(allocator, response, 200);
    try assertApplicationJson(response);
    const ari = (try jsonExtractString(allocator, response.body, "auth_req_id")) orelse return error.ResponseIsNotConform;
    errdefer { unsafe { allocator.free(ari); } }
    const exp = (try jsonExtractInt(allocator, response.body, "expires_in")) orelse return error.ResponseIsNotConform;
    return BackchannelAuthenticationResponse{
        auth_req_id: ari,
        expires_in: exp,
        interval: try jsonExtractInt(allocator, response.body, "interval"),
    };
}

pub fn dynamicClientRegistrationRequest(
    allocator: std.mem.Allocator,
    server: AuthorizationServer,
    metadata_json: []const u8,
    initial_access_token: ([]const u8)?,
    opts: RequestOptions,
): !HttpRequest {
    const endpoint = try resolveEndpoint(server, .registration, false, !opts.allow_insecure_requests);
    let req = HttpRequest{ method: "POST", url: try unsafe { allocator.dupe(u8, endpoint) } };
    errdefer req.deinit(allocator);
    try req.setHeader(allocator, "accept", "application/json");
    try req.setHeader(allocator, "content-type", "application/json");
    if (tok := initial_access_token) {
        const hdr = try std.fmt.allocPrint(allocator, "Bearer {s}", .{tok});
        defer { unsafe { allocator.free(hdr); } }
        try req.setHeader(allocator, "authorization", hdr);
    }
    req.body = try unsafe { allocator.dupe(u8, metadata_json) };
    return req;
}

pub fn processDynamicClientRegistrationResponse(allocator: std.mem.Allocator, response: HttpResponse): ![]u8 {
    try checkOAuthBodyError(allocator, response, 201);
    try assertApplicationJson(response);
    return (try jsonExtractString(allocator, response.body, "client_id")) orelse return error.ResponseIsNotConform;
}
