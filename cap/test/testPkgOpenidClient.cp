import {
    AuthorizationServer,
    HttpResponse,
    Jwk,
    JwsAlg,
    DiscoveryAlgorithm,
    skipStateCheck,
    skipSubjectCheck,
    ClientError,
    ClientSecretBasic,
    ClientSecretPost,
    ClientSecretJwt,
    None,
    calculatePKCECodeChallenge,
    verifyPKCECodeChallenge,
    randomPKCECodeVerifier,
    randomNonce,
    randomState,
    DPoPKeyPair,
    Configuration,
    allowInsecureRequests,
    useJwtResponseMode,
    useCodeIdTokenResponseType,
    getDPoPHandle,
    DiscoveryOptions,
    buildDiscoveryRequest,
    discoveryFromResponse,
    AuthUrlParam,
    buildAuthorizationUrl,
    buildAuthorizationUrlWithJAR,
    buildPushedAuthorizationRequest,
    buildAuthorizationUrlFromPARResponse,
    buildEndSessionUrl,
    AuthCodeChecks,
    buildAuthorizationCodeGrantRequest,
    processTokenGrantResponse,
    buildRefreshTokenGrantRequest,
    buildClientCredentialsGrantRequest,
    buildDevicePollGrantRequest,
    implicitAuthentication,
    PollStatus,
    classifyPollResponse,
    buildUserInfoRequest,
    parseUserInfoResponse,
    buildTokenIntrospectionRequest,
    parseTokenIntrospectionResponse,
    buildTokenRevocationRequest,
    verifyTokenRevocationResponse,
    buildProtectedResourceRequest,
    PassportRequest,
    resolveRequestHost,
    PassportAuthOptions,
    PassportStrategyOptions,
    PassportStrategy,
} from "../../packages/openid-client/src/index.cp";
import { signJwtHmac, calculateIdTokenHash } from "../../packages/oauth4webapi/src/index.cp";
const std = @import("std");

fn main(): !void {
    const allocator = std.heap.page_allocator;
    const now: i64 = 1700000000;

    // 1. Discovery request + Configuration creation
    let disc_req = try buildDiscoveryRequest(allocator, "https://op.example.com", DiscoveryOptions{});
    defer disc_req.deinit(allocator);
    try std.testing.expectEqualStrings("https://op.example.com/.well-known/openid-configuration", disc_req.url);

    const disc_body = "{\"issuer\":\"https://op.example.com\",\"authorization_endpoint\":\"https://op.example.com/authorize\",\"token_endpoint\":\"https://op.example.com/token\",\"userinfo_endpoint\":\"https://op.example.com/userinfo\",\"pushed_authorization_request_endpoint\":\"https://op.example.com/par\",\"introspection_endpoint\":\"https://op.example.com/introspect\",\"revocation_endpoint\":\"https://op.example.com/revoke\"}";
    const disc_resp = HttpResponse{ status: 200, body: disc_body };
    let cfg = try discoveryFromResponse(
        allocator,
        "https://op.example.com",
        &disc_resp,
        "client-123",
        "super-secret",
        ClientSecretBasic("super-secret"),
        DiscoveryOptions{},
    );
    defer cfg.deinit(allocator);
    try std.testing.expectEqualStrings("https://op.example.com", cfg.serverMetadata().issuer);
    try std.testing.expectEqualStrings("client-123", cfg.clientMetadata().client_id);

    // 2. PKCE & random helpers
    const verifier = try randomPKCECodeVerifier(allocator);
    defer allocator.free(verifier);
    const challenge = try calculatePKCECodeChallenge(allocator, verifier);
    defer allocator.free(challenge);
    try std.testing.expect(try verifyPKCECodeChallenge(allocator, verifier, challenge));

    const nonce = try randomNonce(allocator);
    defer allocator.free(nonce);
    const state = try randomState(allocator);
    defer allocator.free(state);
    try std.testing.expect(nonce.len >= 32);
    try std.testing.expect(state.len >= 32);

    // 3. Authorization URLs (plain, JAR, PAR, EndSession)
    const auth_params: [3]AuthUrlParam = [
        AuthUrlParam{ key: "redirect_uri", value: "https://rp.example.com/cb" },
        AuthUrlParam{ key: "scope", value: "openid profile" },
        AuthUrlParam{ key: "state", value: state },
    ];
    const auth_url = try buildAuthorizationUrl(allocator, &cfg, &auth_params);
    defer allocator.free(auth_url);
    try std.testing.expect(std.mem.indexOf(u8, auth_url, "client_id=client-123") != null);
    try std.testing.expect(std.mem.indexOf(u8, auth_url, "response_type=code") != null);

    const jar_url = try buildAuthorizationUrlWithJAR(allocator, &cfg, &auth_params, "jar-signing-key", JwsAlg.HS256, now);
    defer allocator.free(jar_url);
    try std.testing.expect(std.mem.indexOf(u8, jar_url, "request=") != null);

    let par_req = try buildPushedAuthorizationRequest(allocator, &cfg, &auth_params, null, now);
    defer par_req.deinit(allocator);
    try std.testing.expectEqualStrings("POST", par_req.method);
    try std.testing.expect(par_req.getHeader("Authorization") != null);

    const par_resp = HttpResponse{ status: 201, body: "{\"request_uri\":\"urn:ietf:params:oauth:request_uri:abc\",\"expires_in\":90}" };
    const par_url = try buildAuthorizationUrlFromPARResponse(allocator, &cfg, &par_resp);
    defer allocator.free(par_url);
    try std.testing.expect(std.mem.indexOf(u8, par_url, "request_uri=") != null);

    const end_params: [1]AuthUrlParam = [AuthUrlParam{ key: "post_logout_redirect_uri", value: "https://rp.example.com/" }];
    const end_url = try buildEndSessionUrl(allocator, &cfg, "https://op.example.com/logout", &end_params);
    defer allocator.free(end_url);
    try std.testing.expect(std.mem.indexOf(u8, end_url, "client_id=client-123") != null);

    // 4. DPoP handle + nonce caching
    const jwk = Jwk{ kty: "oct", k: "c2VjcmV0", alg: "HS256" };
    let dpop = getDPoPHandle(&cfg, DPoPKeyPair{ public_jwk: jwk, private_secret: "dpop-key" });
    defer dpop.deinit(allocator);
    const dpop_err_resp = HttpResponse{
        status: 401,
        www_authenticate: "DPoP error=\"use_dpop_nonce\"",
        dpop_nonce: "fresh-nonce-1",
    };
    try std.testing.expect(try dpop.shouldRetryWithNonce(allocator, &dpop_err_resp));
    try std.testing.expectEqualStrings("fresh-nonce-1", dpop.cached_nonce.?);

    // 5. Authorization Code Grant + ID Token validation (iss, nonce, at_hash)
    const cb_url = try std.fmt.allocPrint(allocator, "https://rp.example.com/cb?code=auth-code-99&state={s}", .{state});
    defer allocator.free(cb_url);
    let token_req = try buildAuthorizationCodeGrantRequest(
        allocator,
        &cfg,
        cb_url,
        "https://rp.example.com/cb",
        AuthCodeChecks{ pkce_code_verifier: verifier, expected_state: state },
        &.{},
        &dpop,
        now,
    );
    defer token_req.deinit(allocator);
    try std.testing.expect(token_req.getHeader("DPoP") != null);

    const access_tok = "at-xyz-123";
    const at_hash = try calculateIdTokenHash(allocator, access_tok, .HS256);
    defer allocator.free(at_hash);
    const id_payload = try std.fmt.allocPrint(
        allocator,
        "{{\"iss\":\"https://op.example.com\",\"sub\":\"user-42\",\"aud\":\"client-123\",\"nonce\":\"{s}\",\"at_hash\":\"{s}\",\"exp\":1700003600,\"iat\":1700000000}}",
        .{ nonce, at_hash },
    );
    defer allocator.free(id_payload);
    const id_jwt = try signJwtHmac(allocator, .HS256, "{\"alg\":\"HS256\",\"typ\":\"JWT\"}", id_payload, "id-signing-secret");
    defer allocator.free(id_jwt);

    const tok_body = try std.fmt.allocPrint(
        allocator,
        "{{\"access_token\":\"{s}\",\"token_type\":\"Bearer\",\"expires_in\":3600,\"refresh_token\":\"rt-1\",\"id_token\":\"{s}\"}}",
        .{ access_tok, id_jwt },
    );
    defer allocator.free(tok_body);
    const tok_resp = HttpResponse{ status: 200, body: tok_body };
    let parsed_tok = try processTokenGrantResponse(
        allocator,
        &cfg,
        &tok_resp,
        AuthCodeChecks{ expected_nonce: nonce, id_token_expected: true },
        "id-signing-secret",
        now,
    );
    defer parsed_tok.deinit(allocator);
    try std.testing.expect(parsed_tok.hasIdToken());
    try std.testing.expect(parsed_tok.hasRefreshToken());
    try std.testing.expectEqual(@as(i64, 3500), parsed_tok.expiresIn(now + 100).?);

    // 6. Implicit authentication & Device poll classification
    const imp_url = try std.fmt.allocPrint(allocator, "https://rp.example.com/cb#id_token={s}&state={s}", .{ id_jwt, state });
    defer allocator.free(imp_url);
    let imp_res = try implicitAuthentication(allocator, &cfg, imp_url, nonce, state, "id-signing-secret");
    defer imp_res.deinit(allocator);
    try std.testing.expectEqualStrings("user-42", imp_res.claims_json);

    const pend_resp = HttpResponse{ status: 400, body: "{\"error\":\"authorization_pending\"}" };
    try std.testing.expectEqual(PollStatus.Pending, try classifyPollResponse(allocator, &pend_resp));

    // 7. Refresh, ClientCredentials, UserInfo, Introspection, Revocation, Protected Resource
    let rf_req = try buildRefreshTokenGrantRequest(allocator, &cfg, "rt-1", &.{}, null, now);
    defer rf_req.deinit(allocator);
    try std.testing.expect(std.mem.indexOf(u8, rf_req.body.?, "grant_type=refresh_token") != null);

    let cc_req = try buildClientCredentialsGrantRequest(allocator, &cfg, &.{}, null, now);
    defer cc_req.deinit(allocator);
    try std.testing.expect(std.mem.indexOf(u8, cc_req.body.?, "grant_type=client_credentials") != null);

    let ui_req = try buildUserInfoRequest(allocator, &cfg, access_tok, &dpop, now);
    defer ui_req.deinit(allocator);
    try std.testing.expect(ui_req.getHeader("dpop") != null);
    const ui_resp = HttpResponse{ status: 200, body: "{\"sub\":\"user-42\",\"name\":\"Alice\"}" };
    const ui_sub = try parseUserInfoResponse(allocator, &ui_resp, "user-42");
    defer allocator.free(ui_sub);
    try std.testing.expectEqualStrings("user-42", ui_sub);

    let intro_req = try buildTokenIntrospectionRequest(allocator, &cfg, access_tok, null, now);
    defer intro_req.deinit(allocator);
    try std.testing.expect(try parseTokenIntrospectionResponse(allocator, &HttpResponse{ status: 200, body: "{\"active\":true}" }));

    let rev_req = try buildTokenRevocationRequest(allocator, &cfg, access_tok, null, now);
    defer rev_req.deinit(allocator);
    try verifyTokenRevocationResponse(allocator, &HttpResponse{ status: 200, body: "" });

    let pr_req = try buildProtectedResourceRequest(allocator, &cfg, access_tok, "GET", "https://api.example.com/me", null, &dpop, now);
    defer pr_req.deinit(allocator);
    try std.testing.expect(pr_req.getHeader("DPoP") != null);

    // 8. PassportStrategy
    let strat = try PassportStrategy.init(PassportStrategyOptions{
        config: &cfg,
        callback_url: "https://rp.example.com/auth/cb",
        scope: "openid email",
    });
    try std.testing.expectEqualStrings("op.example.com", strat.name);
    let redir = try strat.buildAuthorizationRedirect(allocator, PassportAuthOptions{ prompt: "consent" });
    defer redir.deinit(allocator);
    try std.testing.expect(std.mem.indexOf(u8, redir.redirect_url, "code_challenge_method=S256") != null);
    try std.testing.expect(strat.isCallbackRequest("https://rp.example.com/auth/cb?code=123"));

    const preq = PassportRequest{
        protocol: "https",
        host_header: "internal:3000",
        x_forwarded_host: "public.example.com, proxy.local",
        trust_proxy: true,
        original_url: "/auth/cb?code=123",
    };
    try std.testing.expectEqualStrings("public.example.com", resolveRequestHost(&preq).?);
    const cur_url = try strat.currentUrl(allocator, &preq);
    defer allocator.free(cur_url);
    try std.testing.expectEqualStrings("https://public.example.com/auth/cb?code=123", cur_url);

    // Config modifiers
    allowInsecureRequests(&cfg);
    useJwtResponseMode(&cfg);
    try std.testing.expectEqualStrings("jwt", cfg.defaultResponseMode().?);
    useCodeIdTokenResponseType(&cfg);
    try std.testing.expectEqualStrings("code id_token", cfg.defaultResponseType());

    const cerr = ClientError.init("ERR", "boom");
    try std.testing.expect(!cerr.isOAuthResponseError());
    * = skipStateCheck;
    * = skipSubjectCheck;
    * = ClientSecretPost;
    * = ClientSecretJwt;
    * = None;
    * = buildDevicePollGrantRequest;

    std.debug.print("PASS testPkgOpenidClient\n", .{});
}
