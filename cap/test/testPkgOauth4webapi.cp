import {
    WWW_AUTHENTICATE_CHALLENGE,
    RESPONSE_BODY_ERROR,
    OAuthErrorDetail,
    parseWwwAuthenticateChallenges,
    isDPoPNonceError,
    AuthorizationServer,
    Client,
    HttpResponse,
    ParamList,
    RequestOptions,
    Jwk,
    JwsAlg,
    generateRandomCodeVerifier,
    generateRandomState,
    generateRandomNonce,
    calculatePKCECodeChallenge,
    verifyPKCECodeChallenge,
    calculateJwkThumbprint,
    signJwtHmac,
    verifyJwtHmac,
    calculateIdTokenHash,
    idTokenHashMatches,
    parseJwtCompact,
    validateJwtAccessToken,
    JwksCache,
    ClientSecretBasic,
    ClientSecretPost,
    ClientSecretJwt,
    DPoPConfig,
    createDPoPProof,
    issueRequestObject,
    DiscoveryAlgorithm,
    StateExpectation,
    buildDiscoveryUrl,
    processDiscoveryResponse,
    buildResourceDiscoveryUrl,
    processResourceDiscoveryResponse,
    validateAuthResponse,
    authorizationCodeGrantRequest,
    processAuthorizationCodeResponse,
    pushedAuthorizationRequest,
    processPushedAuthorizationResponse,
    introspectionRequest,
    processIntrospectionResponse,
    revocationRequest,
    processRevocationResponse,
    protectedResourceRequest,
    userInfoRequest,
    processUserInfoResponse,
    deviceAuthorizationRequest,
    processDeviceAuthorizationResponse,
    backchannelAuthenticationRequest,
    processBackchannelAuthenticationResponse,
    dynamicClientRegistrationRequest,
    processDynamicClientRegistrationResponse,
} from "../../packages/oauth4webapi/src/index.cp";
const std = @import("std");

fn main(): !void {
    const alloc = std.heap.page_allocator;
    const now: i64 = 1700000000;

    // 1. PKCE S256 (RFC 7636 Appendix B test vector!)
    {
        const verifier = "dBjftJeZ4CVP-mB92K27uhbUJU1p1r_wW1gFWFOEjXk";
        const expected = "E9Melhoa2OwvFrEMTJguCHaoeK1t8URWbuGJSstw-cM";
        const calc = try calculatePKCECodeChallenge(alloc, verifier);
        defer alloc.free(calc);
        try std.testing.expectEqualStrings(expected, calc);
        try std.testing.expect(try verifyPKCECodeChallenge(alloc, verifier, expected));

        const rv = try generateRandomCodeVerifier(alloc);
        defer alloc.free(rv);
        try std.testing.expectEqual(@as(usize, 43), rv.len);
        const st = try generateRandomState(alloc);
        defer alloc.free(st);
        const nc = try generateRandomNonce(alloc);
        defer alloc.free(nc);
        try std.testing.expect(!std.mem.eql(u8, st, nc));
    }

    // 2. RFC 7638 JWK Thumbprint & OIDC at_hash
    {
        const jwk = Jwk{
            kty: "oct",
            k: "GawgguFyGrWKav7AX4VKUg",
            kid: "k1",
            alg: "HS256",
            use: "sig",
        };
        const thumb = try calculateJwkThumbprint(alloc, jwk);
        defer alloc.free(thumb);
        try std.testing.expectEqual(@as(usize, 43), thumb.len);

        const at_hash = try calculateIdTokenHash(alloc, "jHkWjgUXFm10ihhumxhLoQ", .HS256);
        defer alloc.free(at_hash);
        try std.testing.expect(try idTokenHashMatches(alloc, "jHkWjgUXFm10ihhumxhLoQ", at_hash, .HS256));
    }

    // 3. WWW-Authenticate challenge parsing & DPoP nonce error detection
    {
        const hdr = "Bearer realm=\"api\", error=\"invalid_token\", DPoP error=\"use_dpop_nonce\", algs=\"ES256\"";
        const challenges = try parseWwwAuthenticateChallenges(alloc, hdr);
        defer {
            for (*c of challenges) c.deinit(alloc);
            alloc.free(challenges);
        }
        try std.testing.expectEqual(@as(usize, 2), challenges.len);
        try std.testing.expectEqualStrings("bearer", challenges[0].scheme);
        try std.testing.expectEqualStrings("invalid_token", challenges[0].getParam("error").?);
        try std.testing.expectEqualStrings("dpop", challenges[1].scheme);
        try std.testing.expect(isDPoPNonceError(
            OAuthErrorDetail{ code: WWW_AUTHENTICATE_CHALLENGE, message: "challenge" },
            challenges,
        ));
    }

    // 4. Discovery URL construction (OIDC & RFC 8414 OAuth2 & RFC 9728 Resource)
    {
        const oidc_u = try buildDiscoveryUrl(alloc, "https://auth.example.com/tenant1/", .oidc, false);
        defer alloc.free(oidc_u);
        try std.testing.expectEqualStrings("https://auth.example.com/tenant1/.well-known/openid-configuration", oidc_u);

        const oa_u = try buildDiscoveryUrl(alloc, "https://auth.example.com/tenant1", .oauth2, false);
        defer alloc.free(oa_u);
        try std.testing.expectEqualStrings("https://auth.example.com/.well-known/oauth-authorization-server/tenant1", oa_u);

        const res_u = try buildResourceDiscoveryUrl(alloc, "https://api.example.com/v1", false);
        defer alloc.free(res_u);
        try std.testing.expectEqualStrings("https://api.example.com/.well-known/oauth-protected-resource/v1", res_u);

        const disc_resp = HttpResponse{
            status: 200,
            content_type: "application/json; charset=utf-8",
            body: "{\"issuer\":\"https://auth.example.com\",\"token_endpoint\":\"https://auth.example.com/token\",\"authorization_response_iss_parameter_supported\":true}",
        };
        const as_meta = try processDiscoveryResponse(alloc, "https://auth.example.com", disc_resp);
        try std.testing.expectEqualStrings("https://auth.example.com/token", as_meta.token_endpoint.?);
        try std.testing.expect(as_meta.authorization_response_iss_parameter_supported);
    }

    // 5. Full Auth Code + ID Token + DPoP + PAR + Introspection + UserInfo + Device + CIBA + DCR
    {
        const server = AuthorizationServer{
            issuer: "https://auth.example.com",
            authorization_endpoint: "https://auth.example.com/authorize",
            token_endpoint: "https://auth.example.com/token",
            userinfo_endpoint: "https://auth.example.com/userinfo",
            pushed_authorization_request_endpoint: "https://auth.example.com/par",
            introspection_endpoint: "https://auth.example.com/introspect",
            revocation_endpoint: "https://auth.example.com/revoke",
            device_authorization_endpoint: "https://auth.example.com/device",
            backchannel_authentication_endpoint: "https://auth.example.com/ciba",
            registration_endpoint: "https://auth.example.com/register",
            authorization_response_iss_parameter_supported: true,
        };
        const client = Client{
            client_id: "my-client",
            client_secret: "my-secret",
        };
        const opts = RequestOptions{ now_epoch: now };

        // Auth response validation
        let cb_params = try ParamList.parseQueryString(alloc, "?code=abc123&state=xyz&iss=https%3A%2F%2Fauth.example.com");
        defer cb_params.deinit(alloc);
        const code = try validateAuthResponse(server, cb_params, .match_expected, "xyz");
        try std.testing.expectEqualStrings("abc123", code);

        // Token request with Basic auth + DPoP proof
        const dpop_jwt = try createDPoPProof(
            alloc,
            DPoPConfig{ alg: .HS256, jwk: Jwk{ kty: "oct" }, signing_key: "dpop-key", nonce: "n-1" },
            "POST",
            "https://auth.example.com/token?ignored=1",
            null,
            now,
        );
        defer alloc.free(dpop_jwt);

        let token_req = try authorizationCodeGrantRequest(
            alloc,
            server,
            client,
            ClientSecretBasic("my-secret"),
            code,
            "https://app.example.com/cb",
            "verifier-123",
            RequestOptions{ dpop_proof: dpop_jwt, now_epoch: now },
        );
        defer token_req.deinit(alloc);
        try std.testing.expect(std.mem.startsWith(u8, token_req.getHeader("authorization").?, "Basic "));
        try std.testing.expectEqualStrings(dpop_jwt, token_req.getHeader("dpop").?);

        // Signed ID token & Authorization Code Response processing
        const id_jwt = try signJwtHmac(
            alloc,
            .HS256,
            "{\"alg\":\"HS256\",\"typ\":\"JWT\"}",
            "{\"iss\":\"https://auth.example.com\",\"sub\":\"user-42\",\"aud\":\"my-client\",\"nonce\":\"nonce-9\",\"iat\":1700000000,\"exp\":1700003600}",
            "my-secret",
        );
        defer alloc.free(id_jwt);

        const tok_body = try std.fmt.allocPrint(
            alloc,
            "{{\"access_token\":\"at-1\",\"token_type\":\"Bearer\",\"expires_in\":3600,\"id_token\":\"{s}\"}}",
            .{id_jwt},
        );
        defer alloc.free(tok_body);
        let tok_res = try processAuthorizationCodeResponse(
            alloc,
            server,
            client,
            HttpResponse{ status: 200, body: tok_body },
            "nonce-9",
            false,
            now,
        );
        defer tok_res.deinit(alloc);
        try std.testing.expectEqualStrings("at-1", tok_res.access_token);
        try std.testing.expectEqualStrings("bearer", tok_res.token_type);

        // RFC 9068 JWT Access Token validation
        const at_jwt = try signJwtHmac(
            alloc,
            .HS256,
            "{\"alg\":\"HS256\",\"typ\":\"application/at+jwt\"}",
            "{\"iss\":\"https://auth.example.com\",\"sub\":\"user-42\",\"aud\":\"https://api.example.com\",\"client_id\":\"my-client\",\"jti\":\"j1\",\"iat\":1700000000,\"exp\":1700003600}",
            "at-secret",
        );
        defer alloc.free(at_jwt);
        let parsed_at = try validateJwtAccessToken(alloc, server, at_jwt, "https://api.example.com", "at-secret", now, 30);
        defer parsed_at.deinit(alloc);
        try std.testing.expectEqualStrings("user-42", parsed_at.claims.sub.?);

        // PAR, Introspection, Revocation, UserInfo, Device, CIBA, DCR
        let par_res = try processPushedAuthorizationResponse(alloc, HttpResponse{
            status: 201,
            body: "{\"request_uri\":\"urn:ietf:params:oauth:request_uri:abc\",\"expires_in\":60}",
        });
        defer par_res.deinit(alloc);
        try std.testing.expectEqual(@as(i64, 60), par_res.expires_in);

        let intro = try processIntrospectionResponse(alloc, HttpResponse{
            status: 200,
            body: "{\"active\":true,\"sub\":\"user-42\",\"scope\":\"openid\"}",
        });
        defer intro.deinit(alloc);
        try std.testing.expect(intro.active);

        try processRevocationResponse(alloc, HttpResponse{ status: 200 });

        const ui_sub = try processUserInfoResponse(alloc, "user-42", HttpResponse{
            status: 200,
            body: "{\"sub\":\"user-42\",\"name\":\"Alice\"}",
        });
        defer alloc.free(ui_sub);
        try std.testing.expectEqualStrings("user-42", ui_sub);

        let dev = try processDeviceAuthorizationResponse(alloc, HttpResponse{
            status: 200,
            body: "{\"device_code\":\"dc1\",\"user_code\":\"WDJB-MJHT\",\"verification_uri\":\"https://auth.example.com/activate\",\"expires_in\":1800,\"interval\":5}",
        });
        defer dev.deinit(alloc);
        try std.testing.expectEqualStrings("WDJB-MJHT", dev.user_code);

        let ciba = try processBackchannelAuthenticationResponse(alloc, HttpResponse{
            status: 200,
            body: "{\"auth_req_id\":\"req-1\",\"expires_in\":120}",
        });
        defer ciba.deinit(alloc);
        try std.testing.expectEqualStrings("req-1", ciba.auth_req_id);

        const reg_cid = try processDynamicClientRegistrationResponse(alloc, HttpResponse{
            status: 201,
            body: "{\"client_id\":\"dyn-client-1\"}",
        });
        defer alloc.free(reg_cid);
        try std.testing.expectEqualStrings("dyn-client-1", reg_cid);

        // Request object (JAR) & JWKS cache
        let jar_params = ParamList.init();
        defer jar_params.deinit(alloc);
        try jar_params.set(alloc, "response_type", "code");
        const ro = try issueRequestObject(alloc, server, client, jar_params, .HS256, "my-secret", now);
        defer alloc.free(ro);
        try std.testing.expect(std.mem.indexOfScalar(u8, ro, '.') != null);

        let cache = JwksCache.init(300);
        defer cache.deinit(alloc);
        const keys: [1]Jwk = .{ Jwk{ kty: "oct", kid: "k1", alg: "HS256", use: "sig" } };
        try cache.setKeys(alloc, &keys, now);
        try std.testing.expect(cache.isFresh(now + 100));
        try std.testing.expect(!cache.isFresh(now + 400));
    }

    std.debug.print("testPkgOauth4webapi: PASS\n", .{});
}
