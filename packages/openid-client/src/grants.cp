// openid-client/src/grants.cp — Authorization URLs (plain/JAR/PAR/EndSession) & OAuth2/OIDC Grants
const std = @import("std");
import { strEq } from "cap:ascii";
import {
    HttpRequest,
    HttpResponse,
    ParamList,
    RequestOptions,
    JwsAlg,
    StateExpectation,
    validateAuthResponse,
    authorizationCodeGrantRequest,
    processAuthorizationCodeResponse,
    pushedAuthorizationRequest,
    processPushedAuthorizationResponse,
    deviceAuthorizationRequest,
    processDeviceAuthorizationResponse,
    backchannelAuthenticationRequest,
    processBackchannelAuthenticationResponse,
    issueRequestObject,
    verifyJwtHmac,
    parseJwtCompact,
    idTokenHashMatches,
} from "../../oauth4webapi/src/index.cp";
import { skipStateCheck, DPoPHandle } from "./auth.cp";
import { Configuration } from "./config.cp";

pub struct AuthUrlParam {
    pub key: []const u8,
    pub value: []const u8,
}

pub fn buildAuthorizationUrl(
    allocator: std.mem.Allocator,
    config: *const Configuration,
    params: []const AuthUrlParam,
): ![]u8 {
    const endpoint = config.server.authorization_endpoint orelse return error.MissingEndpoint;
    try config.validateUrlSecurity(endpoint);

    let list = ParamList.init();
    defer list.deinit(allocator);
    try list.set(allocator, "client_id", config.client.client_id);
    try list.set(allocator, "response_type", config.defaultResponseType());
    if (rm := config.defaultResponseMode()) {
        try list.set(allocator, "response_mode", rm);
    }
    for (p of params) try list.set(allocator, p.key, p.value);
    const qs = try list.toQueryString(allocator);
    defer { unsafe { allocator.free(qs); } }

    const sep: []const u8 = if (std.mem.indexOfScalar(u8, endpoint, '?') != null) "&" else "?";
    return try std.fmt.allocPrint(allocator, "{s}{s}{s}", .{ endpoint, sep, qs });
}

pub fn buildAuthorizationUrlWithJAR(
    allocator: std.mem.Allocator,
    config: *const Configuration,
    params: []const AuthUrlParam,
    signing_secret: []const u8,
    alg: JwsAlg,
    now_sec: i64,
): ![]u8 {
    const endpoint = config.server.authorization_endpoint orelse return error.MissingEndpoint;
    try config.validateUrlSecurity(endpoint);

    let pl = ParamList.init();
    defer pl.deinit(allocator);
    try pl.set(allocator, "client_id", config.client.client_id);
    try pl.set(allocator, "response_type", config.defaultResponseType());
    for (p of params) try pl.set(allocator, p.key, p.value);
    const request_jwt = try issueRequestObject(allocator, config.server, config.client, pl, alg, signing_secret, now_sec);
    defer { unsafe { allocator.free(request_jwt); } }

    let out_params = ParamList.init();
    defer out_params.deinit(allocator);
    try out_params.set(allocator, "client_id", config.client.client_id);
    try out_params.set(allocator, "request", request_jwt);
    if (scope := pl.get("scope")) try out_params.set(allocator, "scope", scope);
    const qs = try out_params.toQueryString(allocator);
    defer { unsafe { allocator.free(qs); } }

    const sep: []const u8 = if (std.mem.indexOfScalar(u8, endpoint, '?') != null) "&" else "?";
    return try std.fmt.allocPrint(allocator, "{s}{s}{s}", .{ endpoint, sep, qs });
}

pub fn buildPushedAuthorizationRequest(
    allocator: std.mem.Allocator,
    config: *const Configuration,
    params: []const AuthUrlParam,
    dpop: (*const DPoPHandle)?,
    now_sec: i64,
): !HttpRequest {
    const par_ep = config.server.pushed_authorization_request_endpoint orelse return error.MissingEndpoint;
    try config.validateUrlSecurity(par_ep);

    let pl = ParamList.init();
    defer pl.deinit(allocator);
    try pl.set(allocator, "response_type", config.defaultResponseType());
    for (p of params) try pl.set(allocator, p.key, p.value);

    const auth = try config.client_auth.toOAuthClientAuth(config.client);
    let dpop_proof: ([]u8)? = null;
    defer if (p := dpop_proof) unsafe { allocator.free(p); }
    if (dp := dpop) dpop_proof = try dp.buildProof(allocator, "POST", par_ep, null, now_sec);

    const opts = RequestOptions{
        allow_insecure_requests: config.allow_insecure_requests,
        dpop_proof: dpop_proof,
        now_epoch: now_sec,
    };
    return try pushedAuthorizationRequest(allocator, config.server, config.client, auth, &pl, opts);
}

pub fn buildAuthorizationUrlFromPARResponse(
    allocator: std.mem.Allocator,
    config: *const Configuration,
    par_response: *const HttpResponse,
): ![]u8 {
    const endpoint = config.server.authorization_endpoint orelse return error.MissingEndpoint;
    let parsed = try processPushedAuthorizationResponse(allocator, par_response.*);
    defer parsed.deinit(allocator);

    let out_params = ParamList.init();
    defer out_params.deinit(allocator);
    try out_params.set(allocator, "client_id", config.client.client_id);
    try out_params.set(allocator, "request_uri", parsed.request_uri);
    const qs = try out_params.toQueryString(allocator);
    defer { unsafe { allocator.free(qs); } }
    const sep: []const u8 = if (std.mem.indexOfScalar(u8, endpoint, '?') != null) "&" else "?";
    return try std.fmt.allocPrint(allocator, "{s}{s}{s}", .{ endpoint, sep, qs });
}

pub fn buildEndSessionUrl(
    allocator: std.mem.Allocator,
    config: *const Configuration,
    end_session_endpoint: []const u8,
    params: []const AuthUrlParam,
): ![]u8 {
    try config.validateUrlSecurity(end_session_endpoint);
    let pl = ParamList.init();
    defer pl.deinit(allocator);
    try pl.set(allocator, "client_id", config.client.client_id);
    for (p of params) try pl.set(allocator, p.key, p.value);
    const qs = try pl.toQueryString(allocator);
    defer { unsafe { allocator.free(qs); } }
    const sep: []const u8 = if (std.mem.indexOfScalar(u8, end_session_endpoint, '?') != null) "&" else "?";
    return try std.fmt.allocPrint(allocator, "{s}{s}{s}", .{ end_session_endpoint, sep, qs });
}

pub struct AuthCodeChecks {
    pub pkce_code_verifier: ([]const u8)? = null,
    pub expected_state: ([]const u8)? = null,
    pub expected_nonce: ([]const u8)? = null,
    pub id_token_expected: bool = false,
    pub max_age: i64? = null,
}

pub struct TokenEndpointResponse {
    pub access_token: []u8,
    pub token_type: []u8,
    pub expires_in: i64? = null,
    pub refresh_token: ([]u8)? = null,
    pub id_token: ([]u8)? = null,
    pub scope: ([]u8)? = null,
    pub received_at: i64 = 0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.access_token); }
        unsafe { allocator.free(_.token_type); }
        if (rt := _.refresh_token) unsafe { allocator.free(rt); }
        if (it := _.id_token) unsafe { allocator.free(it); }
        if (sc := _.scope) unsafe { allocator.free(sc); }
    }

    pub fn hasIdToken(): bool { return _.id_token != null; }
    pub fn hasRefreshToken(): bool { return _.refresh_token != null; }

    pub fn expiresIn(now_sec: i64): i64? {
        const exp_in = _.expires_in orelse return null;
        const elapsed = now_sec - _.received_at;
        if (elapsed >= exp_in) return 0;
        return exp_in - elapsed;
    }

    pub fn claimsSub(allocator: std.mem.Allocator): !([]u8)? {
        const tok = _.id_token orelse return null;
        let parts = try parseJwtCompact(allocator, tok);
        defer parts.deinit(allocator);
        if (s := parts.claims.sub) return try unsafe { allocator.dupe(u8, s) };
        return null;
    }
}

pub fn buildAuthorizationCodeGrantRequest(
    allocator: std.mem.Allocator,
    config: *const Configuration,
    callback_url: []const u8,
    redirect_uri: []const u8,
    checks: AuthCodeChecks,
    extra_params: []const AuthUrlParam,
    dpop: (*const DPoPHandle)?,
    now_sec: i64,
): !HttpRequest {
    const token_ep = config.server.token_endpoint orelse return error.MissingEndpoint;
    let query_part: []const u8 = "";
    if (q := std.mem.indexOfScalar(u8, callback_url, '?')) {
        query_part = callback_url[q..];
    }
    let cb_params = try ParamList.parseQueryString(allocator, query_part);
    defer cb_params.deinit(allocator);

    let state_mode: StateExpectation = .expect_no_state;
    let state_val: ([]const u8)? = null;
    if (st := checks.expected_state) {
        if (strEq(st, skipStateCheck)) {
            state_mode = .skip_state_check;
        } else {
            state_mode = .match_expected;
            state_val = st;
        }
    }
    const code = try validateAuthResponse(config.server, cb_params, state_mode, state_val);

    const auth = try config.client_auth.toOAuthClientAuth(config.client);
    let dpop_proof: ([]u8)? = null;
    defer if (p := dpop_proof) unsafe { allocator.free(p); }
    if (dp := dpop) dpop_proof = try dp.buildProof(allocator, "POST", token_ep, null, now_sec);

    const opts = RequestOptions{
        allow_insecure_requests: config.allow_insecure_requests,
        dpop_proof: dpop_proof,
        now_epoch: now_sec,
    };
    let req = try authorizationCodeGrantRequest(
        allocator,
        config.server,
        config.client,
        auth,
        code,
        redirect_uri,
        checks.pkce_code_verifier,
        opts,
    );
    errdefer req.deinit(allocator);

    if (extra_params.len > 0) {
        if (old_body := req.body) {
            let pl = try ParamList.parseQueryString(allocator, old_body);
            defer pl.deinit(allocator);
            for (p of extra_params) try pl.set(allocator, p.key, p.value);
            unsafe { allocator.free(old_body); }
            req.body = try pl.toQueryString(allocator);
        }
    }
    return req;
}

pub fn processTokenGrantResponse(
    allocator: std.mem.Allocator,
    config: *const Configuration,
    response: *const HttpResponse,
    checks: AuthCodeChecks,
    hmac_secret: ([]const u8)?,
    now_sec: i64,
): !TokenEndpointResponse {
    const skip_nonce = checks.expected_nonce == null;
    let oauth_res = try processAuthorizationCodeResponse(
        allocator,
        config.server,
        config.client,
        response.*,
        checks.expected_nonce,
        skip_nonce,
        now_sec,
    );
    defer oauth_res.deinit(allocator);

    if (checks.id_token_expected && oauth_res.id_token == null) {
        return error.MissingIdToken;
    }

    if (id_tok := oauth_res.id_token) {
        let parsed_jwt = try parseJwtCompact(allocator, id_tok);
        defer parsed_jwt.deinit(allocator);
        if (secret := hmac_secret) {
            const ok = try verifyJwtHmac(allocator, .HS256, parsed_jwt.signing_input, parsed_jwt.signature_b64u, secret);
            if (!ok) return error.InvalidResponse;
        }

        if (at_hash_v := parsed_jwt.claims.at_hash) {
            const matched = try idTokenHashMatches(allocator, oauth_res.access_token, at_hash_v, .HS256);
            if (!matched) return error.InvalidResponse;
        }
    }

    let dup_rt: ([]u8)? = null;
    if (rt := oauth_res.refresh_token) dup_rt = try unsafe { allocator.dupe(u8, rt) };
    let dup_it: ([]u8)? = null;
    if (it := oauth_res.id_token) dup_it = try unsafe { allocator.dupe(u8, it) };
    let dup_sc: ([]u8)? = null;
    if (sc := oauth_res.scope) dup_sc = try unsafe { allocator.dupe(u8, sc) };

    return TokenEndpointResponse{
        access_token: try unsafe { allocator.dupe(u8, oauth_res.access_token) },
        token_type: try unsafe { allocator.dupe(u8, oauth_res.token_type) },
        expires_in: oauth_res.expires_in,
        refresh_token: dup_rt,
        id_token: dup_it,
        scope: dup_sc,
        received_at: now_sec,
    };
}

pub fn buildGenericGrantRequest(
    allocator: std.mem.Allocator,
    config: *const Configuration,
    grant_type: []const u8,
    params: []const AuthUrlParam,
    dpop: (*const DPoPHandle)?,
    now_sec: i64,
): !HttpRequest {
    const token_ep = config.server.token_endpoint orelse return error.MissingEndpoint;
    try config.validateUrlSecurity(token_ep);

    let req = HttpRequest{ method: "POST", url: try unsafe { allocator.dupe(u8, token_ep) } };
    errdefer req.deinit(allocator);
    try req.setHeader(allocator, "accept", "application/json");
    try req.setHeader(allocator, "content-type", "application/x-www-form-urlencoded");

    let body_params = ParamList.init();
    defer body_params.deinit(allocator);
    try body_params.set(allocator, "grant_type", grant_type);
    try body_params.set(allocator, "client_id", config.client.client_id);
    if (cs := config.client.client_secret) {
        try body_params.set(allocator, "client_secret", cs);
    }
    for (p of params) try body_params.set(allocator, p.key, p.value);
    req.body = try body_params.toQueryString(allocator);

    if (dp := dpop) try dp.attachProof(allocator, &req, null, now_sec);
    return req;
}

pub fn buildRefreshTokenGrantRequest(
    allocator: std.mem.Allocator,
    config: *const Configuration,
    refresh_token: []const u8,
    extra_params: []const AuthUrlParam,
    dpop: (*const DPoPHandle)?,
    now_sec: i64,
): !HttpRequest {
    let all: std.ArrayList(AuthUrlParam) = .empty;
    defer all.deinit(allocator);
    try all.append(allocator, AuthUrlParam{ key: "refresh_token", value: refresh_token });
    try all.appendSlice(allocator, extra_params);
    return try buildGenericGrantRequest(allocator, config, "refresh_token", all.items, dpop, now_sec);
}

pub fn buildClientCredentialsGrantRequest(
    allocator: std.mem.Allocator,
    config: *const Configuration,
    extra_params: []const AuthUrlParam,
    dpop: (*const DPoPHandle)?,
    now_sec: i64,
): !HttpRequest {
    return try buildGenericGrantRequest(allocator, config, "client_credentials", extra_params, dpop, now_sec);
}

pub fn buildDeviceAuthorizationRequest(
    allocator: std.mem.Allocator,
    config: *const Configuration,
    params: []const AuthUrlParam,
    now_sec: i64,
): !HttpRequest {
    let pl = ParamList.init();
    defer pl.deinit(allocator);
    for (p of params) try pl.set(allocator, p.key, p.value);
    const auth = try config.client_auth.toOAuthClientAuth(config.client);
    const opts = RequestOptions{ allow_insecure_requests: config.allow_insecure_requests, now_epoch: now_sec };
    return try deviceAuthorizationRequest(allocator, config.server, config.client, auth, &pl, opts);
}

pub fn buildBackchannelAuthRequest(
    allocator: std.mem.Allocator,
    config: *const Configuration,
    params: []const AuthUrlParam,
    now_sec: i64,
): !HttpRequest {
    let pl = ParamList.init();
    defer pl.deinit(allocator);
    for (p of params) try pl.set(allocator, p.key, p.value);
    const auth = try config.client_auth.toOAuthClientAuth(config.client);
    const opts = RequestOptions{ allow_insecure_requests: config.allow_insecure_requests, now_epoch: now_sec };
    return try backchannelAuthenticationRequest(allocator, config.server, config.client, auth, &pl, opts);
}

pub fn buildDevicePollGrantRequest(
    allocator: std.mem.Allocator,
    config: *const Configuration,
    device_code: []const u8,
    dpop: (*const DPoPHandle)?,
    now_sec: i64,
): !HttpRequest {
    const p: [1]AuthUrlParam = [AuthUrlParam{ key: "device_code", value: device_code }];
    return try buildGenericGrantRequest(allocator, config, "urn:ietf:params:oauth:grant-type:device_code", &p, dpop, now_sec);
}

pub fn buildBackchannelPollGrantRequest(
    allocator: std.mem.Allocator,
    config: *const Configuration,
    auth_req_id: []const u8,
    dpop: (*const DPoPHandle)?,
    now_sec: i64,
): !HttpRequest {
    const p: [1]AuthUrlParam = [AuthUrlParam{ key: "auth_req_id", value: auth_req_id }];
    return try buildGenericGrantRequest(allocator, config, "urn:openid:params:grant-type:ciba", &p, dpop, now_sec);
}

pub struct ImplicitAuthResult {
    pub id_token: []u8,
    pub state: ([]u8)? = null,
    pub claims_json: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.id_token); }
        if (s := _.state) unsafe { allocator.free(s); }
        unsafe { allocator.free(_.claims_json); }
    }
}

pub fn implicitAuthentication(
    allocator: std.mem.Allocator,
    config: *const Configuration,
    callback_url: []const u8,
    expected_nonce: []const u8,
    expected_state: ([]const u8)?,
    hmac_secret: ([]const u8)?,
): !ImplicitAuthResult {
    let query_str: []const u8 = "";
    if (hash_idx := std.mem.indexOfScalar(u8, callback_url, '#')) {
        query_str = callback_url[hash_idx + 1 ..];
    } else if (q_idx := std.mem.indexOfScalar(u8, callback_url, '?')) {
        query_str = callback_url[q_idx + 1 ..];
    }

    let id_token: ([]const u8)? = null;
    let state_param: ([]const u8)? = null;
    let it = std.mem.splitScalar(u8, query_str, '&');
    while (pair := it.next()) {
        if (pair.len == 0) continue;
        if (eq := std.mem.indexOfScalar(u8, pair, '=')) {
            const k = pair[0..eq];
            const v = pair[eq + 1 ..];
            if (strEq(k, "id_token")) {
                id_token = v;
            } else if (strEq(k, "state")) {
                state_param = v;
            } else if (strEq(k, "error")) {
                return error.InvalidResponse;
            }
        }
    }

    if (exp_st := expected_state) {
        if (!strEq(exp_st, skipStateCheck)) {
            const got_st = state_param orelse return error.InvalidState;
            if (!strEq(got_st, exp_st)) return error.InvalidState;
        }
    }

    const tok = id_token orelse return error.MissingIdToken;
    let parsed_jwt = try parseJwtCompact(allocator, tok);
    defer parsed_jwt.deinit(allocator);
    if (secret := hmac_secret) {
        const ok = try verifyJwtHmac(allocator, .HS256, parsed_jwt.signing_input, parsed_jwt.signature_b64u, secret);
        if (!ok) return error.InvalidResponse;
    }

    if (iss_v := parsed_jwt.claims.iss) {
        if (!strEq(iss_v, config.server.issuer)) return error.InvalidIssuer;
    } else {
        return error.InvalidIssuer;
    }

    if (nonce_v := parsed_jwt.claims.nonce) {
        if (!strEq(nonce_v, expected_nonce)) return error.InvalidNonce;
    } else {
        return error.InvalidNonce;
    }

    let dup_state: ([]u8)? = null;
    if (s := state_param) dup_state = try unsafe { allocator.dupe(u8, s) };
    let sub_str: []u8 = undefined;
    if (sub_v := parsed_jwt.claims.sub) {
        sub_str = try unsafe { allocator.dupe(u8, sub_v) };
    } else {
        sub_str = try unsafe { allocator.dupe(u8, "") };
    }
    return ImplicitAuthResult{
        id_token: try unsafe { allocator.dupe(u8, tok) },
        state: dup_state,
        claims_json: sub_str,
    };
}

pub enum PollStatus {
    Ready,
    Pending,
    SlowDown,
}

pub fn classifyPollResponse(allocator: std.mem.Allocator, response: *const HttpResponse): !PollStatus {
    if (response.status >= 200 && response.status <= 299) return .Ready;
    if (response.status == 400) {
        let doc = std.json.parseFromSlice(std.json.Value, allocator, response.body, .{}) catch return error.InvalidResponse;
        defer doc.deinit();
        if (doc.value == .object) {
            if (err_v := doc.value.object.get("error")) {
                if (err_v == .string) {
                    if (strEq(err_v.string, "authorization_pending")) return .Pending;
                    if (strEq(err_v.string, "slow_down")) return .SlowDown;
                }
            }
        }
    }
    return error.InvalidResponse;
}
